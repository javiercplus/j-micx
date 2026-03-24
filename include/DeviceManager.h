#pragma once
#include <string>
#include <vector>

class DeviceManager {
public:
    DeviceManager();
    ~DeviceManager();

    void toggleDevice();
    bool isActive() const { return m_isActive; }
    
    // Getters for ImGui modification
    char* getSinkName() { return m_sinkName; }
    char* getSourceName() { return m_sourceName; }
    
    int getNullSinkId() const { return m_nullSinkId; }
    int getRemapSourceId() const { return m_remapSourceId; }

private:
    std::string execCmd(const char* cmd);

    bool m_isActive;
    char m_sinkName[128];
    char m_sourceName[128];
    int m_nullSinkId;
    int m_remapSourceId;
};
