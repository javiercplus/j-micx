#ifndef SERVER_MANAGER_H
#define SERVER_MANAGER_H

#include <string>
#include <vector>
#include <mutex>
#include <thread>
#include <atomic>

class ServerManager {
public:
    ServerManager();
    ~ServerManager();

    bool start();
    void stop();
    bool isRunning() const;

    std::string getOutput();
    const std::vector<std::string>& getHistory() const;

    void setSinkName(const std::string& name);
    
    // PC Audio Sharing
    bool isSharingAudio() const { return m_sharingAudio; }
    void toggleShareAudio();
    void setShareAudio(bool share);
    
    // Server info
    std::string getLocalIP() const;
    int getHttpPort() const { return 8443; }
    std::string getServerURL() const;

private:
    void readProcessOutput();

    std::atomic<bool> m_running;
    std::atomic<bool> m_sharingAudio;
    pid_t m_pid;
    std::thread m_readThread;

    mutable std::mutex m_outputMutex;
    std::vector<std::string> m_history;
    std::string m_newOutput;

    int m_pipeFd;
    std::string m_sinkName;
};

#endif // SERVER_MANAGER_H
