#include "AdbManager.h"
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>
#include <iostream>
#include <sstream>
#include <cstring>
#include <chrono>

AdbManager::AdbManager()
    : m_running(false), m_pid(-1), m_pipeFd(-1),
      m_adbAvailable(false), m_audiosacreAvailable(false)
{
    std::strncpy(m_serial, "", sizeof(m_serial));
    initAvailable();
}

AdbManager::~AdbManager() {
    stop();
}

void AdbManager::initAvailable() {
    m_adbAvailable = (system("command -v adb >/dev/null 2>&1") == 0);
    m_audiosacreAvailable = (system("command -v audiosacre >/dev/null 2>&1") == 0);
}

std::string AdbManager::execCmd(const char* cmd) {
    char buffer[256];
    std::string result = "";
    FILE* pipe = popen(cmd, "r");
    if (!pipe) return result;
    while (fgets(buffer, sizeof buffer, pipe) != NULL) {
        result += buffer;
    }
    pclose(pipe);
    return result;
}

std::string AdbManager::getSourceName() {
    // audiosacre derives its PulseAudio source name as android-<hash>
    std::string serial = std::string(m_serial);
    std::string cmd = "echo -n \"" + serial + "\" | sha256sum | cut -c 1-7";
    std::string hash = execCmd(cmd.c_str());
    // trim trailing newline/whitespace
    while (!hash.empty() && (hash.back() == '\n' || hash.back() == '\r' || hash.back() == ' ')) {
        hash.pop_back();
    }
    if (hash.empty()) return "android-";
    return "android-" + hash;
}

bool AdbManager::isAdbAvailable() const {
    return m_adbAvailable;
}

bool AdbManager::isAudiosacreAvailable() const {
    return m_audiosacreAvailable;
}

std::vector<AdbDevice> AdbManager::listDevices() {
    std::vector<AdbDevice> devices;
    if (!m_adbAvailable) return devices;

    std::string out = execCmd("adb devices 2>/dev/null");
    std::istringstream iss(out);
    std::string line;
    bool first = true;
    while (std::getline(iss, line)) {
        if (first) { first = false; continue; } // skip header "List of devices attached"
        if (line.empty()) continue;
        if (line.find("List of devices") != std::string::npos) continue;
        std::istringstream lss(line);
        std::string serial, state;
        lss >> serial >> state;
        if (serial.empty()) continue;
        // Skip "* daemon" lines
        if (serial[0] == '*') continue;
        AdbDevice d;
        d.serial = serial;
        d.state = state.empty() ? "unknown" : state;
        devices.push_back(d);
    }
    return devices;
}

bool AdbManager::start() {
    if (m_running) return false;
    if (!m_audiosacreAvailable) {
        // audiosacre native helper not installed
        return false;
    }

    // Ensure no previous audiosacre/forwarding is left running
    stop();
    system("pkill -f 'audiosacre.*run' 2>/dev/null || true");

    // Restart the ADB server to ensure a clean connection
    if (m_adbAvailable) {
        system("adb kill-server >/dev/null 2>&1 || true");
        system("adb start-server >/dev/null 2>&1 || true");
    }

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

        // Run audiosacre with optional serial selection
        if (m_serial[0] != '\0') {
            char* args[] = {
                (char*)"audiosacre",
                (char*)"-s", m_serial,
                (char*)"run",
                NULL
            };
            execvp("audiosacre", args);
        } else {
            char* args[] = {
                (char*)"audiosacre",
                (char*)"run",
                NULL
            };
            execvp("audiosacre", args);
        }
        perror("execvp audiosacre");
        _exit(1);
    } else if (m_pid > 0) {
        // Parent process
        close(pipefds[1]); // Close write end
        m_pipeFd = pipefds[0];

        int flags = fcntl(m_pipeFd, F_GETFL, 0);
        fcntl(m_pipeFd, F_SETFL, flags | O_NONBLOCK);

        m_running = true;
        m_readThread = std::thread(&AdbManager::readProcessOutput, this);
        return true;
    }

    return false;
}

void AdbManager::stop() {
    m_running = false;

    if (m_pid > 0) {
        kill(-m_pid, SIGTERM);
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

bool AdbManager::isRunning() const {
    return m_running;
}

void AdbManager::setSerial(const std::string& serial) {
    std::strncpy(m_serial, serial.c_str(), sizeof(m_serial) - 1);
    m_serial[sizeof(m_serial) - 1] = '\0';
}

std::string AdbManager::getSerial() const {
    return std::string(m_serial);
}

void AdbManager::readProcessOutput() {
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

            if (m_history.size() > 500) {
                m_history.erase(m_history.begin(), m_history.begin() + (m_history.size() - 500));
            }
        } else if (bytesRead == 0) {
            m_running = false;
            break;
        } else if (bytesRead < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                m_running = false;
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

std::string AdbManager::getOutput() {
    std::lock_guard<std::mutex> lock(m_outputMutex);
    std::string out = m_newOutput;
    m_newOutput.clear();
    return out;
}

const std::vector<std::string>& AdbManager::getHistory() const {
    std::lock_guard<std::mutex> lock(m_outputMutex);
    return m_history;
}

bool AdbManager::setVolume(int level) {
    std::ostringstream oss;
    oss << level;
    std::string cmd;
    if (m_serial[0] != '\0') {
        cmd = "audiosacre -s " + std::string(m_serial) + " volume " + oss.str();
    } else {
        cmd = "audiosacre volume " + oss.str();
    }
    int rc = system(cmd.c_str());
    (void)rc;
    return true;
}
