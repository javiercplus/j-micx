#include "DeviceManager.h"
#include <cstdio>
#include <stdexcept>
#include <iostream>
#include <cstring>

DeviceManager::DeviceManager()
    : m_isActive(false), m_linkDevices(true), m_nullSinkId(-1), m_remapSourceId(-1)
{
    std::strncpy(m_sinkName, "plug-j-sink", sizeof(m_sinkName));
    std::strncpy(m_sourceName, "plug-j-mic", sizeof(m_sourceName));
}

DeviceManager::~DeviceManager() {
    if (m_isActive) {
        toggleDevice();
    }
}

std::string DeviceManager::execCmd(const char* cmd) {
    char buffer[128];
    std::string result = "";
    FILE* pipe = popen(cmd, "r");
    if (!pipe) throw std::runtime_error("popen() failed!");
    try {
        while (fgets(buffer, sizeof buffer, pipe) != NULL) {
            result += buffer;
        }
    } catch (...) {
        pclose(pipe);
        throw;
    }
    pclose(pipe);
    return result;
}

void DeviceManager::toggleDevice() {
    if (!m_isActive) {
        // Activate
        std::string cmdCreateSink = "pactl load-module module-null-sink sink_name=" + std::string(m_sinkName) + " sink_properties=device.description=\"" + std::string(m_sinkName) + "\"";
        std::string outSink = execCmd(cmdCreateSink.c_str());
        try {
             m_nullSinkId = std::stoi(outSink);
        } catch (...) {
             return;
        }

        // If linkDevices is true, create remap-source from sink.monitor
        // If false, create independent source
        std::string masterDevice;
        if (m_linkDevices) {
            masterDevice = std::string(m_sinkName) + ".monitor";
        } else {
            // Use a different master or create a separate null-sink for source
            masterDevice = std::string(m_sourceName) + ".monitor";
        }

        std::string cmdCreateSource = "pactl load-module module-remap-source master=" + masterDevice + " source_name=" + std::string(m_sourceName) + " source_properties=device.description=\"" + std::string(m_sourceName) + "\"";
        std::string outSource = execCmd(cmdCreateSource.c_str());
        try {
            m_remapSourceId = std::stoi(outSource);
        } catch (...) {
             std::string cmdUnloadSink = "pactl unload-module " + std::to_string(m_nullSinkId);
             execCmd(cmdUnloadSink.c_str());
             m_nullSinkId = -1;
             return;
        }

        // Set plug-j-mic as default source (NOT plug-j-sink as default sink)
        // This allows users to keep their original default sink
        std::string cmdSetDefaultSource = "pactl set-default-source " + std::string(m_sourceName);
        execCmd(cmdSetDefaultSource.c_str());
        std::cout << "[DeviceManager] Set " << m_sourceName << " as default source" << std::endl;

        m_isActive = true;
    } else {
        // Deactivate
        if (m_remapSourceId != -1) {
             std::string cmdUnloadSource = "pactl unload-module " + std::to_string(m_remapSourceId);
             execCmd(cmdUnloadSource.c_str());
             m_remapSourceId = -1;
        }
        if (m_nullSinkId != -1) {
             std::string cmdUnloadSink = "pactl unload-module " + std::to_string(m_nullSinkId);
             execCmd(cmdUnloadSink.c_str());
             m_nullSinkId = -1;
        }
        m_isActive = false;
    }
}

void DeviceManager::setLinkDevices(bool link) {
    if (m_linkDevices != link) {
        m_linkDevices = link;
        // If active, restart devices to apply change
        if (m_isActive) {
            toggleDevice(); // Deactivate
            toggleDevice(); // Activate with new setting
        }
    }
}
