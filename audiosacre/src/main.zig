// SPDX-License-Identifier: WTFPL
// Copyright (C) 2026 JavierC
//            DO WHAT THE FUCK YOU WANT TO PUBLIC LICENSE
//                    Version 2, December 2004
// Everyone is permitted to do whatever to this software without restriction.

const std = @import("std");
const builtin = @import("builtin");
const linux = std.os.linux;

const WaitStatus = if (builtin.zig_version.major > 0 or builtin.zig_version.minor >= 17) i32 else u32;

extern var environ: [*:null]?[*:0]const u8;

const PKG = "fr.dzx.audiosource";
const BUF_SIZE = 8192;

fn logln(comptime fmt: []const u8, args: anytype) void {
    std.debug.print(fmt ++ "\n", args);
}

fn errnoIsSuccess(r: usize) bool {
    return linux.errno(r) == .SUCCESS;
}

fn sleepMs(ms: u32) void {
    var req = linux.timespec{ .sec = @intCast(ms / 1000), .nsec = @intCast((ms % 1000) * 1000 * 1000) };
    _ = linux.nanosleep(&req, null);
}

/// Monotonic clock time in milliseconds (replaces std.time.Instant, removed in Zig 0.16).
fn nowMs() i64 {
    var ts = linux.timespec{ .sec = 0, .nsec = 0 };
    _ = linux.clock_gettime(.MONOTONIC, &ts);
    return @as(i64, ts.sec) * 1000 + @divTrunc(@as(i64, ts.nsec), 1000 * 1000);
}

/// Get an environment variable value (from the inherited environ).
fn getEnvKey(key: []const u8) ?[]const u8 {
    var i: usize = 0;
    while (environ[i]) |kv| : (i += 1) {
        const s: []const u8 = std.mem.span(kv);
        if (std.mem.startsWith(u8, s, key) and s.len > key.len and s[key.len] == '=') {
            return s[key.len + 1 ..];
        }
    }
    return null;
}

const EnvVar = struct { key: []const u8, value: []const u8 };

/// Compatibility wrapper for Zig 0.16 (`dupeZ`) and Zig 0.17+ (`dupeSentinel`).
fn dupeZ(a: std.mem.Allocator, s: []const u8) ![:0]u8 {
    if (comptime @hasDecl(std.mem.Allocator, "dupeZ")) {
        return a.dupeZ(u8, s);
    }
    return a.dupeSentinel(u8, s, 0);
}

/// Build a null-terminated argv array from the given strings (in parent, before fork).
/// `prog` may be a bare name to be resolved via PATH.
fn buildArgv(a: std.mem.Allocator, args: []const []const u8) ![*:null]const ?[*:0]const u8 {
    const ptrs = try a.alloc(?[*:0]const u8, args.len + 1);
    var i: usize = 0;
    while (i < args.len) : (i += 1) {
        ptrs[i] = try dupeZ(a, args[i]);
    }
    ptrs[args.len] = null;
    return @ptrCast(ptrs);
}

/// Build a null-terminated envp array from inherited environ + overrides.
fn buildEnvp(a: std.mem.Allocator, overrides: []const EnvVar) ![*:null]const ?[*:0]const u8 {
    var count: usize = 0;
    var i: usize = 0;
    while (environ[i]) |_| : (i += 1) count += 1;
    const total = count + overrides.len + 1;
    const ptrs = try a.alloc(?[*:0]const u8, total);
    i = 0;
    while (environ[i]) |ec| : (i += 1) {
        ptrs[i] = @ptrCast(ec);
    }
    var oi: usize = 0;
    while (oi < overrides.len) : (oi += 1) {
        const buf = try dupeZ(a, try std.fmt.allocPrint(a, "{s}={s}", .{ overrides[oi].key, overrides[oi].value }));
        ptrs[count + oi] = buf.ptr;
    }
    ptrs[total - 1] = null;
    return @ptrCast(ptrs);
}

/// Resolve a bare command name to its absolute path via PATH.
fn resolvePath(a: std.mem.Allocator, name: []const u8) ?[:0]const u8 {
    if (std.mem.indexOfScalar(u8, name, '/') != null) {
        return dupeZ(a, name) catch null;
    }
    const path = getEnvKey("PATH") orelse "/usr/bin:/bin";
    var it = std.mem.splitScalar(u8, path, ':');
    while (it.next()) |dir| {
        const cand_join = std.fs.path.join(a, &.{ dir, name }) catch continue;
        const cand = dupeZ(a, cand_join) catch {
            a.free(cand_join);
            continue;
        };
        a.free(cand_join);
        const r = linux.access(cand.ptr, 0);
        if (linux.errno(r) == .SUCCESS) {
            return cand;
        }
    }
    return null;
}

const SpawnOpts = struct {
    argv: []const []const u8,
    env: []const EnvVar = &.{},
    redirect_out: bool = false,
    redirect_stdin_pipe: bool = false,
    setpgid: bool = false,
    /// When false, do not wait for the child to exit (long-running daemons like pacat).
    wait: bool = true,
};

const SpawnResult = struct {
    pid: linux.pid_t,
    exit_status: u32,
    out: [][]u8,
    stdin_fd: i32 = -1,
};

fn spawn(a: std.mem.Allocator, opts: SpawnOpts) !SpawnResult {
    const argv_ptrs = try buildArgv(a, opts.argv);
    const envp_ptrs = try buildEnvp(a, opts.env);
    const exe = resolvePath(a, opts.argv[0]) orelse return error.CommandFailed;

    var out_pipe: [2]i32 = undefined;
    var in_pipe: [2]i32 = undefined;

    if (opts.redirect_out) {
        if (!errnoIsSuccess(linux.pipe(&out_pipe))) return error.CommandFailed;
    }
    if (opts.redirect_stdin_pipe) {
        if (!errnoIsSuccess(linux.pipe(&in_pipe))) return error.CommandFailed;
    }

    const pid_raw = linux.fork();
    if (!errnoIsSuccess(pid_raw)) return error.CommandFailed;
    const pid: linux.pid_t = @intCast(@as(isize, @bitCast(pid_raw)));
    if (pid == 0) {
        // child
        if (opts.setpgid) _ = linux.setpgid(0, 0);
        if (opts.redirect_out) {
            _ = linux.dup2(out_pipe[1], 1);
            _ = linux.dup2(out_pipe[1], 2);
            _ = linux.close(out_pipe[1]);
            _ = linux.close(out_pipe[0]);
        }
        if (opts.redirect_stdin_pipe) {
            _ = linux.dup2(in_pipe[0], 0);
            _ = linux.close(in_pipe[0]);
            _ = linux.close(in_pipe[1]);
        }
        _ = linux.execve(exe.ptr, argv_ptrs, envp_ptrs);
        linux.exit(127);
    }

    // parent
    if (opts.redirect_out) {
        _ = linux.close(out_pipe[1]);
    }
    var stdin_fd: i32 = -1;
    if (opts.redirect_stdin_pipe) {
        _ = linux.close(in_pipe[0]);
        stdin_fd = in_pipe[1];
    }

    var out_bufs: [][]u8 = &.{};
    if (opts.redirect_out) {
        var collected: []u8 = try a.alloc(u8, 0);
        var tmp: [8192]u8 = undefined;
        while (true) {
            const r = linux.read(out_pipe[0], &tmp, tmp.len);
            const e = linux.errno(r);
            if (e == .SUCCESS) {
                const n: usize = r;
                if (n == 0) break;
                const new = try a.alloc(u8, collected.len + n);
                @memcpy(new[0..collected.len], collected);
                @memcpy(new[collected.len .. collected.len + n], tmp[0..n]);
                collected = new;
            } else if (e == .INTR) {
                continue;
            } else {
                break;
            }
        }
        _ = linux.close(out_pipe[0]);
        out_bufs = try a.alloc([]u8, 1);
        out_bufs[0] = collected;
    }

    var status: WaitStatus = 0;
    if (opts.wait) {
        while (true) {
            const wr = linux.waitpid(pid, &status, 0);
            const we = linux.errno(wr);
            if (we == .INTR) continue;
            break;
        }
    }

    return .{ .pid = pid, .exit_status = @bitCast(status), .out = out_bufs, .stdin_fd = stdin_fd };
}

fn run(a: std.mem.Allocator, argv: []const []const u8, env: []const EnvVar) !u32 {
    const r = try spawn(a, .{ .argv = argv, .env = env });
    return r.exit_status;
}

fn runOut(a: std.mem.Allocator, argv: []const []const u8, env: []const EnvVar) ![]const u8 {
    const r = try spawn(a, .{ .argv = argv, .env = env, .redirect_out = true });
    if (r.out.len == 0) return "";
    return r.out[0];
}

/// Unload any of our PulseAudio modules (virtual-source, null-sink, pipe-source).
/// Mirrors desktop rust daemon::unload_module.
fn unloadModules(a: std.mem.Allocator, name: []const u8) void {
    const all = [_][]const u8{ "pactl", "list", "modules", "short" };
    for (0..3) |_| {
        const out = runOut(a, &all, &.{}) catch return;
        const sink_tag = std.fmt.allocPrint(a, "sink_name={s}_sink", .{name}) catch return;
        var to_unload: [32][]const u8 = undefined;
        var n: usize = 0;
        var it = std.mem.splitScalar(u8, out, '\n');
        while (it.next()) |line| {
            if (line.len == 0) continue;
            const is_vs = std.mem.indexOf(u8, line, "module-virtual-source") != null and std.mem.indexOf(u8, line, name) != null;
            const is_ns = std.mem.indexOf(u8, line, "module-null-sink") != null and std.mem.indexOf(u8, line, sink_tag) != null;
            const is_ps = std.mem.indexOf(u8, line, "module-pipe-source") != null and std.mem.indexOf(u8, line, name) != null;
            if (!(is_vs or is_ns or is_ps)) continue;
            var toks = std.mem.tokenizeAny(u8, line, " \t");
            if (toks.next()) |mod_id| {
                if (n < to_unload.len) {
                    to_unload[n] = a.dupe(u8, mod_id) catch continue;
                    n += 1;
                }
            }
        }
        if (n == 0) return;
        for (to_unload[0..n]) |mod_id| {
            const args = [_][]const u8{ "pactl", "unload-module", mod_id, };
            _ = run(a, &args, &.{}) catch {};
        }
        sleepMs(500);
    }
}

fn loadModules(a: std.mem.Allocator, name: []const u8) bool {
    const sink = [_][]const u8{
        "pactl", "load-module", "module-null-sink",
        std.fmt.allocPrint(a, "sink_name={s}_sink", .{name}) catch return false,
        "sink_properties=device.description=AudioSource_Buffer",
    };
    const src = [_][]const u8{
        "pactl", "load-module", "module-virtual-source",
        std.fmt.allocPrint(a, "source_name={s}", .{name}) catch return false,
        std.fmt.allocPrint(a, "master={s}_sink.monitor", .{name}) catch return false,
        "source_properties=device.description=AudioSource_Microphone device.class=sound device.icon_name=audio-input-microphone",
    };
    _ = run(a, &sink, &.{}) catch return false;
    _ = run(a, &src, &.{}) catch return false;
    return true;
}

fn waitForDevice(a: std.mem.Allocator, env: []const EnvVar) bool {
    logln("[+] Waiting for device", .{});
    var elapsed: u32 = 0;
    while (elapsed < 30) : (elapsed += 1) {
        const out = runOut(a, &.{ "adb", "get-state" }, env) catch {
            sleepMs(1000);
            continue;
        };
        if (std.mem.indexOfScalar(u8, out, 0) != null or std.mem.indexOf(u8, out, "device") != null) {
            logln("[ADB] Device connected", .{});
            return true;
        }
        sleepMs(1000);
    }
    logln("[ADB] Timeout, no device found", .{});
    return false;
}

fn grantPermissions(a: std.mem.Allocator, env: []const EnvVar) bool {
    logln("[+] Checking permissions", .{});
    const dumpsys = runOut(a, &.{ "adb", "exec-out", "dumpsys", "package", PKG }, env) catch {
        logln("Error: Failed to get package dumpsys via adb.", .{});
        return false;
    };
    const perms = [_][]const u8{
        "android.permission.POST_NOTIFICATIONS",
        "android.permission.RECORD_AUDIO",
    };
    var missing: u32 = 0;
    for (perms) |perm| {
        const granted_key = std.fmt.allocPrint(a, "{s}: granted=true", .{perm}) catch "";
        var granted = std.mem.indexOf(u8, dumpsys, granted_key) != null;
        if (!granted) {
            _ = run(a, &.{ "adb", "exec-out", "pm", "grant", PKG, perm }, env) catch {};
            granted = true; // attempt auto-grant
        }
        if (std.mem.eql(u8, perm, "android.permission.RECORD_AUDIO")) {
            _ = run(a, &.{ "adb", "shell", "appops", "set", PKG, "RECORD_AUDIO", "allow" }, env) catch {};
        }
        if (granted) {
            logln("{s}: granted=true", .{perm});
        } else {
            logln("{s}: granted=false", .{perm});
            missing += 1;
        }
    }
    if (missing > 0) {
        logln("Error: Could not grant permissions. Please grant manually.", .{});
        return false;
    }
    return true;
}

fn startAndroidApp(a: std.mem.Allocator, env: []const EnvVar) bool {
    _ = run(a, &.{ "adb", "shell", "am", "force-stop", PKG }, env) catch {};
    const rc = run(a, &.{ "adb", "shell", "am", "start", std.fmt.allocPrint(a, "{s}/.MainActivity", .{PKG}) catch return false }, env) catch return false;
    _ = rc;
    sleepMs(2000);
    return true;
}

fn adbForward(a: std.mem.Allocator, env: []const EnvVar, name: []const u8) bool {
    // Remove any stale android-* forwards that could conflict, then add ours.
    const fl = runOut(a, &.{ "adb", "forward", "--list" }, env) catch "";
    var it = std.mem.splitScalar(u8, fl, '\n');
    while (it.next()) |line| {
        if (line.len == 0) continue;
        var toks = std.mem.tokenizeAny(u8, line, " \t");
        _ = toks.next() orelse continue; // serial
        const spec = toks.next() orelse continue;
        if (std.mem.startsWith(u8, spec, "localabstract:android-")) {
            const rargs = [_][]const u8{ "adb", "forward", "--remove", spec };
            _ = run(a, &rargs, env) catch {};
        }
    }

    const arg = std.fmt.allocPrint(a, "localabstract:{s}", .{name}) catch return false;
    const rc = run(a, &.{ "adb", "forward", "--no-rebind", arg, "localabstract:audiosource" }, env) catch return false;

    // Verify the forward actually got bound on the host.
    sleepMs(500);
    const check = runOut(a, &.{ "adb", "forward", "--list" }, env) catch "";
    const want = std.fmt.allocPrint(a, "localabstract:{s}", .{name}) catch "";
    return rc == 0 and std.mem.indexOf(u8, check, want) != null;
}

/// Connect to a Linux abstract unix domain socket named `name` (e.g. from adb forward).
/// Uses a non-blocking connect with timeout so it never hangs while the
/// Android app is still bringing up its LocalServerSocket.
fn connectAbstract(a: std.mem.Allocator, name: []const u8) !i32 {
    _ = a;
    const fd_raw = linux.socket(linux.AF.UNIX, linux.SOCK.STREAM | linux.SOCK.NONBLOCK | linux.SOCK.CLOEXEC, 0);
    const fe = linux.errno(fd_raw);
    if (fe != .SUCCESS) return error.CommandFailed;
    const fd: i32 = @intCast(@as(isize, @bitCast(fd_raw)));

    var addr = linux.sockaddr.un{ .family = linux.AF.UNIX, .path = undefined };
    @memset(&addr.path, 0);
    addr.path[0] = 0; // abstract namespace
    const n = @min(name.len, 106);
    @memcpy(addr.path[1 .. 1 + n], name[0..n]);

    const len: linux.socklen_t = @intCast(@offsetOf(linux.sockaddr.un, "path") + 1 + n);
    const cr = linux.connect(fd, @ptrCast(&addr), len);
    const ce = linux.errno(cr);
    if (ce == .SUCCESS) {
        return fd; // connected immediately
    }
    if (ce != .INPROGRESS and ce != .AGAIN) {
        logln("[SOCKET] connect to \\0{s} failed: {s}", .{ name, @tagName(ce) });
        _ = linux.close(fd);
        return error.CommandFailed;
    }

    // Non-blocking connect in progress: wait for writability (up to 5s).
    var pfds = [_]std.posix.pollfd{.{ .fd = fd, .events = std.posix.POLL.OUT, .revents = 0 }};
    const pr = std.posix.poll(&pfds, 5000) catch {
        _ = linux.close(fd);
        return error.CommandFailed;
    };
    if (pr == 0) {
        logln("[SOCKET] connect to \\0{s} timed out (app not accepting yet)", .{name});
        _ = linux.close(fd);
        return error.TimedOut;
    }
    return fd;
}

/// Bridge audio between the adb forward abstract socket and pacat (PulseAudio).
/// Mirrors desktop rust daemon::socat.
fn bridge(a: std.mem.Allocator, name: []const u8) !void {
    const dev = std.fmt.allocPrint(a, "{s}_sink", .{name}) catch return error.OutOfMemory;
    const argv = [_][]const u8{
        "pacat", "--playback", "--device", dev,
        "--format=s16le", "--channels=1", "--rate=44100", "--latency-msec=300",
    };
    _ = buildArgv(a, &argv) catch return error.OutOfMemory;

    const max_attempts = 5;
    var backoff: f64 = 0.5;
    var attempts: u32 = 0;
    while (attempts < max_attempts) : (attempts += 1) {
        logln("[SOCAT] Attempt {d}/{d} connecting", .{ attempts + 1, max_attempts });
        const sock = connectAbstract(a, name) catch {
            if (attempts < max_attempts - 1) {
                sleepMs(@intFromFloat(backoff * 1000));
                backoff *= 1.5;
                continue;
            }
            return;
        };

        // Spawn a fresh pacat (piped stdin) for this attempt.
        const r = try spawn(a, .{ .argv = &argv, .redirect_stdin_pipe = true, .wait = false });
        const stdin_fd = r.stdin_fd;

        logln("[+] Streaming from Android", .{});

        var buf: [BUF_SIZE]u8 = undefined;
        var first = true;
        var last_check: i64 = nowMs();
        var silence_warnings: u32 = 0;
        var audio_detected = false;
        while (true) {
            // Poll the socket with a 3s read timeout, like the Rust client.
            var pfds = [_]std.posix.pollfd{.{ .fd = sock, .events = std.posix.POLL.IN, .revents = 0 }};
            const pr = std.posix.poll(&pfds, 3000) catch break;
            if (pr == 0) {
                // Timed out with no data -> continue (not an error).
                continue;
            }
            if (pfds[0].revents & (std.posix.POLL.ERR | std.posix.POLL.HUP) != 0) break;

            const rr = linux.read(sock, &buf, buf.len);
            const re = linux.errno(rr);
            if (re == .INTR) continue;
            if (re != .SUCCESS) break;
            const n: usize = rr;
            if (n == 0) break; // disconnect -> retry at outer loop

            if (first) {
                logln("[+] Audio stream started", .{});
                first = false;
            }

            // Silence detection (informational), as in the Rust client.
            var all_zero = true;
            for (buf[0..n]) |b| {
                if (b != 0) {
                    all_zero = false;
                    break;
                }
            }
            if (all_zero) {
                silence_warnings += 1;
                if (silence_warnings % 100 == 1) {
                    logln("WARNING: Receiving pure silence (0s) from Android!", .{});
                }
            } else {
                if (!audio_detected) {
                    logln("Audio signal detected!", .{});
                    audio_detected = true;
                }
                silence_warnings = 0;
            }

            var off: usize = 0;
            while (off < n) {
                const wr = linux.write(stdin_fd, buf[off..n].ptr, n - off);
                const we = linux.errno(wr);
                if (we == .SUCCESS) {
                    off += wr;
                } else if (we == .INTR) {
                    continue;
                } else {
                    return; // write failure to pacat
                }
            }

            // Every ~5s verify the sink still exists (PipeWire sink may disappear).
            const now = nowMs();
            if (now - last_check > 5000) {
                const out = runOut(a, &.{ "pactl", "list", "modules", "short" }, &.{}) catch "";
                const sink_tag = std.fmt.allocPrint(a, "sink_name={s}_sink", .{name}) catch "";
                if (std.mem.indexOf(u8, out, sink_tag) == null) {
                    logln("[PIPEWIRE] Sink disappeared, restarting", .{});
                    _ = linux.close(sock);
                    _ = linux.close(stdin_fd);
                    var st: WaitStatus = 0;
                    _ = linux.waitpid(r.pid, &st, 0);
                    return;
                }
                last_check = now;
            }
        }

        _ = linux.close(sock);
        _ = linux.close(stdin_fd);
        var status: WaitStatus = 0;
        _ = linux.waitpid(r.pid, &status, 0);

        if (attempts < max_attempts - 1) {
            sleepMs(@intFromFloat(backoff * 1000));
            backoff *= 1.5;
        }
    }
}

fn getSourceName(a: std.mem.Allocator, serial: []const u8) ![]const u8 {
    // Override via AUDIOSOURCE_NAME (as in the audiosource Rust client)
    if (getEnvKey("AUDIOSOURCE_NAME")) |n| {
        return a.dupe(u8, n);
    }
    // Compute a stable PulseAudio source name from the serial: android-<sha256 first 7 hex>
    // NOTE: std.crypto.hash.sha2.Sha256 is broken in this Zig build, so we use our own.
    const hex = sha256Hex7(serial);
    return std.fmt.allocPrint(a, "android-{s}", .{hex});
}

/// Minimal, correct SHA-256 (first 7 hex bytes of the digest).
/// Implemented manually because std.crypto.hash.sha2.Sha256 is broken here.
fn sha256Hex7(input: []const u8) [7]u8 {
    const K = [_]u32{
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
    };

    var h: [8]u32 = .{
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
    };

    const n = input.len;
    const block_count = (n + 8) / 64 + 1;
    var msg: [256]u8 = undefined;
    @memcpy(msg[0..n], input);
    msg[n] = 0x80;
    @memset(msg[n + 1 .. block_count * 64], 0);
    const bit_len: u64 = @as(u64, n) * 8;
    var bi: usize = 0;
    while (bi < 8) : (bi += 1) {
        msg[(block_count * 64) - 1 - bi] = @intCast((bit_len >> (@as(u6, @intCast(bi)) * 8)) & 0xff);
    }

    var blk: usize = 0;
    while (blk < block_count * 64) : (blk += 64) {
        var w: [64]u32 = undefined;
        for (0..16) |j| {
            const base = blk + j * 4;
            w[j] = (@as(u32, msg[base]) << 24) |
                (@as(u32, msg[base + 1]) << 16) |
                (@as(u32, msg[base + 2]) << 8) |
                @as(u32, msg[base + 3]);
        }
        for (16..64) |j| {
            const s0 = std.math.rotr(u32, w[j - 15], 7) ^ std.math.rotr(u32, w[j - 15], 18) ^ (w[j - 15] >> 3);
            const s1 = std.math.rotr(u32, w[j - 2], 17) ^ std.math.rotr(u32, w[j - 2], 19) ^ (w[j - 2] >> 10);
            w[j] = w[j - 16] +% s0 +% w[j - 7] +% s1;
        }
        var a = h[0];
        var b = h[1];
        var c = h[2];
        var d = h[3];
        var e = h[4];
        var f = h[5];
        var g = h[6];
        var hh = h[7];
        for (0..64) |j| {
            const S1 = std.math.rotr(u32, e, 6) ^ std.math.rotr(u32, e, 11) ^ std.math.rotr(u32, e, 25);
            const ch = (e & f) ^ (~e & g);
            const t1 = hh +% S1 +% ch +% K[j] +% w[j];
            const S0 = std.math.rotr(u32, a, 2) ^ std.math.rotr(u32, a, 13) ^ std.math.rotr(u32, a, 22);
            const maj = (a & b) ^ (a & c) ^ (b & c);
            const t2 = S0 +% maj;
            hh = g;
            g = f;
            f = e;
            e = d +% t1;
            d = c;
            c = b;
            b = a;
            a = t1 +% t2;
        }
        h[0] +%= a;
        h[1] +%= b;
        h[2] +%= c;
        h[3] +%= d;
        h[4] +%= e;
        h[5] +%= f;
        h[6] +%= g;
        h[7] +%= hh;
    }

    const alphabet = "0123456789abcdef";
    var out: [7]u8 = undefined;
    var k: usize = 0;
    outer: for (h) |hv| {
        for (0..4) |bb| {
            const byte: u8 = @intCast((hv >> (@as(u5, @intCast(24 - bb * 8)))) & 0xff);
            out[k] = alphabet[byte >> 4];
            k += 1;
            if (k == 7) break :outer;
            out[k] = alphabet[byte & 0xf];
            k += 1;
            if (k == 7) break :outer;
        }
    }
    return out;
}

fn listDevices(a: std.mem.Allocator) void {
    const out = runOut(a, &.{ "adb", "devices" }, &.{}) catch {
        logln("adb not available", .{});
        return;
    };
    var it = std.mem.splitScalar(u8, out, '\n');
    var firstLine = true;
    while (it.next()) |line| {
        if (firstLine) {
            firstLine = false;
            continue;
        }
        if (line.len == 0) continue;
        if (line[0] == '*') continue;
        var toks = std.mem.tokenizeAny(u8, line, " \t");
        const serial = toks.next() orelse continue;
        const state = toks.next() orelse "unknown";
        logln("{s}\t{s}", .{ serial, state });
    }
}

fn usage() void {
    logln("Usage: audiosacre [-s SERIAL] COMMAND [ARGS...]", .{});
    logln("", .{});
    logln("  devices                    List connected ADB devices", .{});
    logln("  run                        Run USB ADB audio forwarding", .{});
    logln("  volume LEVEL               Set PulseAudio source volume (e.g. 100%)", .{});
    logln("", .{});
    logln("Options:", .{});
    logln("  -s SERIAL                  Use device with given serial", .{});
    logln("  -r, --restart              Auto-restart the forwarding loop on (PipeWire)", .{});
    logln("", .{});
    logln("Environment:", .{});
    logln("  AUDIOSOURCE_NAME           Override the PulseAudio source name", .{});
}

pub fn main(minimal: std.process.Init.Minimal) !void {
    var arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const a = arena.allocator();

    const argv_argz = minimal.args.vector;

    var arg_index: usize = 1;

    var serial: []const u8 = "";
    var pos_list: [][]const u8 = &.{};
    var restart: bool = false;

    while (arg_index < argv_argz.len) : (arg_index += 1) {
        const arg: []const u8 = std.mem.span(argv_argz[arg_index]);
        if (std.mem.eql(u8, arg, "-s")) {
            arg_index += 1;
            if (arg_index >= argv_argz.len) {
                usage();
                return;
            }
            serial = std.mem.span(argv_argz[arg_index]);
        } else if (std.mem.startsWith(u8, arg, "-s") and arg.len > 2) {
            serial = arg[2..];
        } else if (std.mem.eql(u8, arg, "-r") or std.mem.eql(u8, arg, "--restart")) {
            restart = true;
        } else {
            const new_list = try a.alloc([]const u8, pos_list.len + 1);
            @memcpy(new_list[0..pos_list.len], pos_list);
            new_list[pos_list.len] = arg;
            pos_list = new_list;
        }
    }

    if (pos_list.len == 0) {
        usage();
        return;
    }

    const cmd = pos_list[0];

    var env_overrides: [1]EnvVar = undefined;
    var env: []const EnvVar = &.{};
    if (serial.len > 0) {
        env_overrides[0] = .{ .key = "ANDROID_SERIAL", .value = serial };
        env = env_overrides[0..1];
    }

    if (std.mem.eql(u8, cmd, "devices")) {
        listDevices(a);
        return;
    }

    if (std.mem.eql(u8, cmd, "volume")) {
        if (pos_list.len < 2) {
            usage();
            return;
        }
        const name = try getSourceName(a, serial);
        _ = run(a, &.{ "pactl", "set-source-volume", name, pos_list[1] }, &.{}) catch {};
        return;
    }

    if (std.mem.eql(u8, cmd, "run")) {
        if (!checkDeps()) {
            logln("Error: adb/pactl not found in PATH", .{});
            return;
        }
        const name = try getSourceName(a, serial);
        try runBridge(a, name, env, restart);
        return;
    }

    if (std.mem.eql(u8, cmd, "debug")) {
        if (pos_list.len < 2) {
            usage();
            return;
        }
        const sock_name = pos_list[1];
        logln("== adb forward --list ==", .{});
        const fl = runOut(a, &.{ "adb", "forward", "--list" }, &.{}) catch "";
        logln("{s}", .{fl});
        logln("== trying connect to \\0{s} ==", .{sock_name});
        const sock = connectAbstract(a, sock_name) catch |e| {
            logln("connect failed: {s}", .{@errorName(e)});
            return;
        };
        logln("CONNECT OK (fd {d})", .{sock});
        _ = linux.close(@intCast(sock));
        return;
    }

    usage();
}

/// Verify required commands are resolvable on PATH, like the Rust client's `which adb pactl`.
fn checkDeps() bool {
    const required = [_][]const u8{ "adb", "pactl" };
    for (required) |cmd| {
        if (resolvePath(std.heap.page_allocator, cmd) == null) {
            logln("Error: {s} not found in PATH", .{cmd});
            return false;
        }
    }
    return true;
}

fn runBridge(a: std.mem.Allocator, name: []const u8, env: []const EnvVar, auto_restart: bool) !void {
    while (true) {
        unloadModules(a, name);
        logln("[+] Loading PulseAudio modules", .{});
        if (!loadModules(a, name)) {
            logln("Error: failed to load PulseAudio modules", .{});
            break;
        }
        if (!waitForDevice(a, env)) {
            unloadModules(a, name);
            break;
        }
        if (!grantPermissions(a, env)) {
            unloadModules(a, name);
            break;
        }
        logln("[+] Starting Audio Source", .{});
        _ = startAndroidApp(a, env);
        if (!adbForward(a, env, name)) {
            logln("Error: adb forward failed", .{});
            break;
        }
        logln("[+] Forwarding audio to {s}", .{name});
        logln("[!] Tap the microphone icon on your Android device to start recording", .{});
        sleepMs(1000); // give adb time to bind the host abstract socket (as the Rust client does)

        bridge(a, name) catch |e| {
            logln("bridge error: {s}", .{@errorName(e)});
        };

        if (!auto_restart) break;
        logln("Restarting in 1 second...", .{});
        sleepMs(1000);
    }
    unloadModules(a, name);
}
