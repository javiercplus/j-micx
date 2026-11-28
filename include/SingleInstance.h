#ifndef SINGLE_INSTANCE_H
#define SINGLE_INSTANCE_H

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

/**
 * Single-instance guard using an exclusive flock() lock file plus a local
 * UNIX domain socket so a second launch wakes up / restores the running window
 * (e.g. when minimized to the system tray) and exits cleanly.
 */
class SingleInstance {
public:
    SingleInstance() = default;
    ~SingleInstance() { release(); }

    SingleInstance(const SingleInstance&) = delete;
    SingleInstance& operator=(const SingleInstance&) = delete;

    bool acquire(const std::string& appId = "j-micx") {
        std::string baseDir;
        const char* runtimeDir = std::getenv("XDG_RUNTIME_DIR");
        if (runtimeDir && runtimeDir[0] != '\0') {
            std::string candidate = std::string(runtimeDir) + "/" + appId + ".sock";
            struct sockaddr_un tmp = {};
            if (candidate.size() < sizeof(tmp.sun_path)) {
                baseDir = runtimeDir;
            }
        }

        if (!baseDir.empty()) {
            m_lockPath = baseDir + "/" + appId + ".lock";
            m_sockPath = baseDir + "/" + appId + ".sock";
        } else {
            std::string uidStr = std::to_string(getuid());
            m_lockPath = "/tmp/" + appId + "-" + uidStr + ".lock";
            m_sockPath = "/tmp/" + appId + "-" + uidStr + ".sock";
        }

        m_lockFd = open(m_lockPath.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
        if (m_lockFd < 0) {
            // If we cannot open the lock file at all, allow startup rather than hard-failing
            printf("[WARN] SingleInstance: Could not open lock file %s: %s\n",
                   m_lockPath.c_str(), std::strerror(errno));
            return true;
        }

        if (flock(m_lockFd, LOCK_EX | LOCK_NB) != 0) {
            int err = errno;
            close(m_lockFd);
            m_lockFd = -1;
            if (err == EWOULDBLOCK || err == EAGAIN) {
                notifyRunningInstance();
                return false;
            }
            printf("[WARN] SingleInstance: flock failed (%s), continuing\n", std::strerror(err));
            return true;
        }

        // Record our PID in the lock file for diagnostics
        if (ftruncate(m_lockFd, 0) == 0) {
            dprintf(m_lockFd, "%ld\n", static_cast<long>(getpid()));
        }

        setupListenerSocket();
        return true;
    }

    // Returns true if another instance attempted to launch and asked us to show our window.
    bool pollShowRequest() {
        if (m_sockFd < 0) return false;
        bool requested = false;
        while (true) {
            int clientFd = accept(m_sockFd, nullptr, nullptr);
            if (clientFd < 0) {
                break;
            }
            close(clientFd);
            requested = true;
        }
        return requested;
    }

    void release() {
        if (m_sockFd >= 0) {
            close(m_sockFd);
            m_sockFd = -1;
            if (!m_sockPath.empty()) {
                unlink(m_sockPath.c_str());
            }
        }
        if (m_lockFd >= 0) {
            // Intentionally do NOT unlink the flock file to avoid inode races
            close(m_lockFd);
            m_lockFd = -1;
        }
    }

private:
    void setupListenerSocket() {
        unlink(m_sockPath.c_str());

        int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
        if (fd < 0) return;

        struct sockaddr_un addr = {};
        addr.sun_family = AF_UNIX;
        if (m_sockPath.size() >= sizeof(addr.sun_path)) {
            close(fd);
            return;
        }
        std::strncpy(addr.sun_path, m_sockPath.c_str(), sizeof(addr.sun_path) - 1);

        if (bind(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) != 0) {
            close(fd);
            return;
        }
        chmod(m_sockPath.c_str(), 0600);

        if (listen(fd, 4) != 0) {
            close(fd);
            unlink(m_sockPath.c_str());
            return;
        }

        m_sockFd = fd;
    }

    void notifyRunningInstance() {
        if (m_sockPath.empty()) return;

        int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (fd < 0) return;

        struct sockaddr_un addr = {};
        addr.sun_family = AF_UNIX;
        if (m_sockPath.size() >= sizeof(addr.sun_path)) {
            close(fd);
            return;
        }
        std::strncpy(addr.sun_path, m_sockPath.c_str(), sizeof(addr.sun_path) - 1);

        if (connect(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) == 0) {
            const char msg[] = "SHOW\n";
            ssize_t ignored = write(fd, msg, sizeof(msg) - 1);
            (void)ignored;
        }
        close(fd);
    }

    std::string m_lockPath;
    std::string m_sockPath;
    int m_lockFd = -1;
    int m_sockFd = -1;
};

#endif // SINGLE_INSTANCE_H
