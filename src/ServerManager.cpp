#include "ServerManager.h"
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>
#include <iostream>
#include <vector>
#include <string.h>
#include <libgen.h>
#include <linux/limits.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <ifaddrs.h>
#include <thread>
#include <chrono>

ServerManager::ServerManager() : m_running(false), m_pid(-1), m_pipeFd(-1), m_sinkName("plug-j-sink") {}

ServerManager::~ServerManager() {
    stop();
}

bool ServerManager::start() {
    if (m_running) return false;

    // Kill any existing Java server on ports 8443/8444
    stop(); // Stop our own server if running
    system("pkill -f 'java.*HostServer' 2>/dev/null || true");
    system("pkill -f 'java.*HostServerPC' 2>/dev/null || true");
    
    // Check if ports are in use and kill processes using them
    system("fuser -k 8443/tcp 2>/dev/null || true");
    system("fuser -k 8444/tcp 2>/dev/null || true");

    // Small delay to ensure port is freed
    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    int pipefds[2];
    if (pipe(pipefds) == -1) return false;

    m_pid = fork();
    if (m_pid == 0) {
        // Child process
        close(pipefds[0]); // Close read end
        dup2(pipefds[1], STDOUT_FILENO);
        dup2(pipefds[1], STDERR_FILENO);
        close(pipefds[1]);

        // Create new process group to kill children later
        setpgid(0, 0);

        // Run the Java server
        // Add Java-WebSocket and slf4j jars to the classpath
        // Get the directory where the executable is located
        char exePath[PATH_MAX];
        ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
        std::string javaDir = ".";
        std::string appDir = ".";
        if (len != -1) {
            exePath[len] = '\0';
            char* dir = dirname(exePath);
            javaDir = std::string(dir);
            appDir = std::string(dir);
        }

        // Check if running from AppImage (usr/bin/j-micx)
        bool isAppImage = (javaDir.find("/usr/bin") != std::string::npos ||
                          javaDir.find("/AppDir") != std::string::npos);

        std::string cp, keystorePath;
        std::string javaCmd = "java";
        if (isAppImage) {
            // AppImage path: /usr/bin -> /usr/share/j-micx
            cp = javaDir + "/../share/j-micx/java:" + javaDir + "/../share/j-micx/java/Java-WebSocket-1.5.3.jar:" +
                 javaDir + "/../share/j-micx/java/slf4j-api-1.7.36.jar:" +
                 javaDir + "/../share/j-micx/java/slf4j-simple-1.7.36.jar";
            keystorePath = javaDir + "/../share/j-micx/config/keystore.jks";
            // Use bundled java-wrapper
            javaCmd = javaDir + "/java-wrapper";
        } else {
            // Standard path: bin/j-micx -> java/
            cp = javaDir + "/../java:java/Java-WebSocket-1.5.3.jar:java/slf4j-api-1.7.36.jar:java/slf4j-simple-1.7.36.jar";
            keystorePath = javaDir + "/../config/keystore.jks";
        }
        std::string sinkArg = "-DsinkName=" + m_sinkName;
        std::string keystoreArg = "-Dkeystore.path=" + keystorePath;

        char* args[] = {
            (char*)javaCmd.c_str(),
            (char*)keystoreArg.c_str(),
            (char*)sinkArg.c_str(),
            (char*)"-cp",
            (char*)cp.c_str(),
            (char*)"HostServer",
            NULL
        };

        execvp(javaCmd.c_str(), args);
        perror("execvp java");
        exit(1);
    } else if (m_pid > 0) {
        // Parent process
        close(pipefds[1]); // Close write end
        m_pipeFd = pipefds[0];
        
        // Set non-blocking read
        int flags = fcntl(m_pipeFd, F_GETFL, 0);
        fcntl(m_pipeFd, F_SETFL, flags | O_NONBLOCK);

        m_running = true;
        m_readThread = std::thread(&ServerManager::readProcessOutput, this);
        return true;
    }

    return false;
}

bool ServerManager::startWithPCAudio() {
    if (m_running) return false;

    // Kill any existing Java server on ports 8443/8444
    stop(); // Stop our own server if running
    system("pkill -f 'java.*HostServer' 2>/dev/null || true");
    system("pkill -f 'java.*HostServerPC' 2>/dev/null || true");
    
    // Check if ports are in use and kill processes using them
    system("fuser -k 8443/tcp 2>/dev/null || true");
    system("fuser -k 8444/tcp 2>/dev/null || true");

    // Small delay to ensure port is freed
    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    int pipefds[2];
    if (pipe(pipefds) == -1) return false;

    m_pid = fork();
    if (m_pid == 0) {
        // Child process
        close(pipefds[0]); // Close read end
        dup2(pipefds[1], STDOUT_FILENO);
        dup2(pipefds[1], STDERR_FILENO);
        close(pipefds[1]);

        // Create new process group to kill children later
        setpgid(0, 0);

        // Run the NEW Java server for PC audio sharing
        // Get the directory where the executable is located
        char exePath[PATH_MAX];
        ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
        std::string javaDir = ".";
        if (len != -1) {
            exePath[len] = '\0';
            char* dir = dirname(exePath);
            javaDir = std::string(dir);
        }
        
        // Check if running from AppImage (usr/bin/j-micx)
        bool isAppImage = (javaDir.find("/usr/bin") != std::string::npos ||
                          javaDir.find("/AppDir") != std::string::npos);

        std::string cp, keystorePath;
        std::string javaCmd = "java";
        if (isAppImage) {
            // AppImage path: /usr/bin -> /usr/share/j-micx
            cp = javaDir + "/../share/j-micx/java:" + javaDir + "/../share/j-micx/java/Java-WebSocket-1.5.3.jar:" +
                 javaDir + "/../share/j-micx/java/slf4j-api-1.7.36.jar:" +
                 javaDir + "/../share/j-micx/java/slf4j-simple-1.7.36.jar";
            keystorePath = javaDir + "/../share/j-micx/config/keystore.jks";
            // Use bundled java-wrapper
            javaCmd = javaDir + "/java-wrapper";
        } else {
            // Standard path: bin/j-micx -> java/
            cp = javaDir + "/../java:java/Java-WebSocket-1.5.3.jar:java/slf4j-api-1.7.36.jar:java/slf4j-simple-1.7.36.jar";
            keystorePath = javaDir + "/../config/keystore.jks";
        }
        std::string sinkArg = "-DsinkName=" + m_sinkName;
        std::string keystoreArg = "-Dkeystore.path=" + keystorePath;

        char* args[] = {
            (char*)javaCmd.c_str(),
            (char*)keystoreArg.c_str(),
            (char*)sinkArg.c_str(),
            (char*)"-cp",
            (char*)cp.c_str(),
            (char*)"HostServerPC",  // NEW class name
            NULL
        };

        execvp(javaCmd.c_str(), args);
        perror("execvp java");
        exit(1);
    } else if (m_pid > 0) {
        // Parent process
        close(pipefds[1]); // Close write end
        m_pipeFd = pipefds[0];

        // Set non-blocking read
        int flags = fcntl(m_pipeFd, F_GETFL, 0);
        fcntl(m_pipeFd, F_SETFL, flags | O_NONBLOCK);

        m_running = true;
        m_readThread = std::thread(&ServerManager::readProcessOutput, this);
        return true;
    }

    return false;
}

void ServerManager::stop() {
    if (!m_running) return;

    m_running = false;
    
    if (m_pid > 0) {
        // Kill the whole process group (negative pid kills the pgid)
        kill(-m_pid, SIGTERM);
        
        // Wait a bit and kill -9 if still alive
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        kill(-m_pid, SIGKILL);
        
        waitpid(m_pid, NULL, WNOHANG);
        m_pid = -1;
    }

    if (m_readThread.joinable()) {
        m_readThread.join();
    }

    if (m_pipeFd != -1) {
        close(m_pipeFd);
        m_pipeFd = -1;
    }
}

bool ServerManager::isRunning() const {
    return m_running;
}

void ServerManager::readProcessOutput() {
    char buffer[1024];
    std::string lineBuffer;
    while (m_running) {
        ssize_t bytesRead = read(m_pipeFd, buffer, sizeof(buffer) - 1);
        if (bytesRead > 0) {
            buffer[bytesRead] = '\0';
            std::lock_guard<std::mutex> lock(m_outputMutex);
            m_newOutput += buffer;
            lineBuffer += buffer;

            size_t pos;
            while ((pos = lineBuffer.find('\n')) != std::string::npos) {
                m_history.push_back(lineBuffer.substr(0, pos));
                lineBuffer.erase(0, pos + 1);
            }

            // Keep history manageable
            if (m_history.size() > 500) {
                m_history.erase(m_history.begin(), m_history.begin() + (m_history.size() - 500));
            }
        } else if (bytesRead == 0) {
            // EOF
            m_running = false;
            break;
        } else if (bytesRead < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                // Real error
                m_running = false;
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

std::string ServerManager::getOutput() {
    std::lock_guard<std::mutex> lock(m_outputMutex);
    std::string out = m_newOutput;
    m_newOutput.clear();
    return out;
}

const std::vector<std::string>& ServerManager::getHistory() const {
    std::lock_guard<std::mutex> lock(m_outputMutex);
    return m_history;
}

void ServerManager::setSinkName(const std::string& name) {
    m_sinkName = name;
}

std::string ServerManager::getLocalIP() const {
    // Get the local IP address by connecting to a remote host
    // This finds the primary network interface IP
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        return "127.0.0.1";
    }
    
    struct sockaddr_in remote;
    memset(&remote, 0, sizeof(remote));
    remote.sin_family = AF_INET;
    remote.sin_port = htons(80);
    remote.sin_addr.s_addr = inet_addr("8.8.8.8");
    
    // Connect to remote host (doesn't actually send data)
    if (connect(sock, (struct sockaddr*)&remote, sizeof(remote)) < 0) {
        close(sock);
        return "127.0.0.1";
    }
    
    // Get local address
    struct sockaddr_in local;
    socklen_t len = sizeof(local);
    if (getsockname(sock, (struct sockaddr*)&local, &len) < 0) {
        close(sock);
        return "127.0.0.1";
    }
    
    close(sock);
    return std::string(inet_ntoa(local.sin_addr));
}

std::string ServerManager::getServerURL() const {
    // Returns the HTTPS URL for browser access
    std::string ip = getLocalIP();
    return "https://" + ip + ":" + std::to_string(getHttpPort()) + "/";
}
