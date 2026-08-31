#ifndef ADB_MANAGER_H
#define ADB_MANAGER_H

#include <string>
#include <vector>
#include <mutex>
#include <thread>
#include <atomic>

struct AdbDevice {
    std::string serial;
    std::string state;
};

class AdbManager {
public:
    AdbManager();
    ~AdbManager();

    bool start();          // Start audiosacre USB ADB forwarding
    void stop();
    bool isRunning() const;

    void setSerial(const std::string& serial);
    std::string getSerial() const;
    const char* getSerialCStr() const { return m_serial; }
    char* getSerialMut() { return m_serial; }

    std::string getOutput();
    const std::vector<std::string>& getHistory() const;

    // ADB device listing
    std::vector<AdbDevice> listDevices();
    bool isAdbAvailable() const;
    bool isAudiosacreAvailable() const;

    // Volume
    bool setVolume(int level);

    // Audio source name reported by audiosacre (android-<hash>)
    std::string getSourceName();

private:
    void readProcessOutput();
    std::string execCmd(const char* cmd);
    void initAvailable();

    std::atomic<bool> m_running;
    pid_t m_pid;
    std::thread m_readThread;

    mutable std::mutex m_outputMutex;
    std::vector<std::string> m_history;
    std::string m_newOutput;

    int m_pipeFd;
    char m_serial[64];
    bool m_adbAvailable;
    bool m_audiosacreAvailable;
};

#endif // ADB_MANAGER_H
