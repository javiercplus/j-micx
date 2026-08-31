# j-micx

Turn your Android phone into a high-quality **PC microphone** — over Wi-Fi or USB — and manage virtual audio devices.

## Features

- **Virtual Loopback** — Create virtual microphone/speaker devices for OBS, Reaper, etc.
- **Mic-J Server** — HTTPS/WebSocket server to stream audio from your phone browser to the PC.
- **USB ADB** — Use your Android device as a USB microphone via ADB forwarding.

## Requirements

| Component | Dependencies |
|-----------|--------------|
| **GUI (C++)** | SDL2, SDL2_image, OpenGL 3.0, libqrencode, `pulseaudio-utils` (`pactl`) |
| **Java Server** | JDK 8+ (bundled in the AppImage), OpenSSL, `ffmpeg` (for PCM → PulseAudio playback) |
| **USB ADB** | `adb`, `zig` (to build `audiosacre`) |
| **Build** | GCC/G++, pkg-config, GNU Make |

## Build

```bash
make          # build GUI + Java server + audiosacre
./bin/j-micx  # run
```

> The `audiosacre` component (ADB/USB audio forwarding, written in Zig) is built as part of `make`. It requires `zig` in your `PATH`.

### AppImage (portable)

```bash
make appimage
chmod +x j-micx.AppImage
./j-micx.AppImage
```

Creates a self-contained AppImage with the JRE bundled — runs on any Linux distribution with no installation.

### With Nix

```bash
nix develop   # enter dev shell with all dependencies
make          # build
nix run       # build and run
```

## Usage

| Mode | How |
|------|-----|
| **Virtual audio device** | Open the `Audio Driver` tab, give it a name, toggle it on |
| **Wi-Fi streaming (Mic-J)** | Start the server, open the URL/QR on your phone, accept the cert, press Start |
| **USB microphone (ADB)** | Install the AudioSource app on your phone from F-Droid, enable USB debugging, plug it in, go to the `USB ADB` tab, press **START USB AUDIO**. See [ADB.md](ADB.md) |

> ⚠️ To access Android devices over USB you must be in the `plugdev` group:
>
> ```bash
> sudo usermod -aG plugdev $USER
> ```

## Project Structure

```
j-micx/
├── src/            # C++ GUI source
├── include/        # Headers
├── java/           # Java server (Mic-J)
├── config/         # SSL certificates and keystore
├── audiosacre/     # Zig ADB/USB audio forwarding helper
├── appimage/       # AppImage build script
├── resources/      # Fonts, logo, brand assets
├── bin/            # Build output
├── build/          # Compiled objects
├── jre/            # Bundled JRE (for packaging)
├── flake.nix       # Nix flake (reproducible builds)
└── Makefile
```

## Makefile Targets

| Target | Description |
|--------|-------------|
| `make` | Build GUI + Java server + audiosacre (default) |
| `make java_server` | Build only the Java server |
| `make audiosacre` | Build only the Zig ADB helper |
| `make appimage` | Build the portable AppImage |
| `make install` | Install to PREFIX (default: `/usr/local`) |
| `make uninstall` | Remove installed files |
| `make setup` | Clone ImGui repository |
| `make clean` | Remove all build artifacts |
| `make help` | Show all available targets |

Variables: `PREFIX` — installation prefix (e.g. `make PREFIX=/opt/local install`).

## License

Dual licensing:

- **HostServer (Java)** — BSD 3-Clause License
- **j-micx (GUI, Drivers, Tools)** — WTFPL v2

Copyright (C) 2026 JavierC
