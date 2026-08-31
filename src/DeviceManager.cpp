#include "DeviceManager.h"
#include <cstdio>
#include <stdexcept>
#include <iostream>
#include <cstring>

// Legacy internal feed sink from an older build (plug-j-mic was fed from its
// monitor). It is no longer created; kept only to clean up leftovers so no
// extra device shows up in the user's audio settings.
static const char* LEGACY_FEED_SINK = "plug-j-mic-buffer";

DeviceManager::DeviceManager()
    : m_isActive(false), m_nullSinkId(-1), m_remapSourceId(-1)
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

bool DeviceManager::sinkExists(const char* name) {
    // Match the exact tab-delimited name field. grep -w would also match e.g.
    // "plug-j-mic-buffer" when looking for "plug-j-mic" (word boundaries split
    // on '-'), which would make the mic source never be created.
    std::string cmd = "pactl list sinks short | awk '$2 == \"" + std::string(name) + "\"'";
    return !execCmd(cmd.c_str()).empty();
}

bool DeviceManager::sourceExists(const char* name) {
    std::string cmd = "pactl list sources short | awk '$2 == \"" + std::string(name) + "\"'";
    return !execCmd(cmd.c_str()).empty();
}

bool DeviceManager::remapWiredToSink() {
    std::string cmd = std::string("pactl list modules short | grep module-remap-source | grep source_name=") + m_sourceName;
    std::string out = execCmd(cmd.c_str());
    if (out.empty()) return false;
    return out.find(std::string("master=") + m_sinkName + ".monitor") != std::string::npos;
}

// Unload every PulseAudio module that belongs to j-micx (by name, not by id),
// so teardown never leaves orphaned devices regardless of who created them
// (the GUI driver, the Java server, or a previous session). Includes the
// legacy feed sink name so upgrades remove the extra device automatically.
void DeviceManager::unloadAllModules() {
    std::string cmd = "pactl list modules short | grep -E \"(sink_name=" + std::string(m_sinkName) +
                      "|sink_name=" + std::string(LEGACY_FEED_SINK) +
                      "|source_name=" + std::string(m_sourceName) +
                      ")\" | awk '{print $1}' | xargs -n 1 pactl unload-module";
    execCmd(cmd.c_str());
    m_nullSinkId = -1;
    m_remapSourceId = -1;
}

void DeviceManager::toggleDevice() {
    if (!m_isActive) {
        // Activate. First remove any leftover legacy feed sink from an older
        // build (plug-j-mic-buffer) so no extra device shows in the UI.
        std::string cmdCleanLegacy = "pactl list modules short | grep module-null-sink | grep sink_name=" + std::string(LEGACY_FEED_SINK) + " | awk '{print $1}' | xargs -n 1 pactl unload-module";
        execCmd(cmdCleanLegacy.c_str());

        // 1. plug-j-sink: null sink. The phone mic PCM (played by ffmpeg) and
        //    (when sharing) desktop audio enter this sink; its monitor feeds
        //    the plug-j-mic source. It is never the default sink unless the
        //    user enables Share PC Audio.
        if (!sinkExists(m_sinkName)) {
            std::string cmdCreateSink = "pactl load-module module-null-sink sink_name=" + std::string(m_sinkName) + " sink_properties=device.description=\"" + std::string(m_sinkName) + "\"";
            std::string outSink = execCmd(cmdCreateSink.c_str());
            try {
                 m_nullSinkId = std::stoi(outSink);
            } catch (...) {
                 m_nullSinkId = -1;
            }
        } else {
            m_nullSinkId = -1; // already exists (e.g. created by the Java server)
        }

        // 2. plug-j-mic: virtual microphone source exposed to PC applications.
        //    It is a remap of plug-j-sink.monitor. If an older build left it
        //    wired to plug-j-mic-buffer.monitor, rewire it to plug-j-sink.monitor.
        if (sourceExists(m_sourceName) && !remapWiredToSink()) {
            std::string cmdUnloadStale = "pactl list modules short | grep module-remap-source | grep source_name=" + std::string(m_sourceName) + " | awk '{print $1}' | xargs -n 1 pactl unload-module";
            execCmd(cmdUnloadStale.c_str());
        }
        if (!sourceExists(m_sourceName)) {
            std::string masterDevice = std::string(m_sinkName) + ".monitor";
            std::string cmdCreateSource = "pactl load-module module-remap-source master=" + masterDevice + " source_name=" + std::string(m_sourceName) + " source_properties=device.description=\"" + std::string(m_sourceName) + "\"";
            std::string outSource = execCmd(cmdCreateSource.c_str());
            try {
                m_remapSourceId = std::stoi(outSource);
            } catch (...) {
                m_remapSourceId = -1;
            }
        } else {
            m_remapSourceId = -1;
        }

        // Set plug-j-mic as default source (NOT plug-j-sink as default sink)
        // This allows users to keep their original default sink
        std::string cmdSetDefaultSource = "pactl set-default-source " + std::string(m_sourceName);
        execCmd(cmdSetDefaultSource.c_str());
        std::cout << "[DeviceManager] Set " << m_sourceName << " as default source" << std::endl;

        m_isActive = true;
    } else {
        // Deactivate: unload ALL j-micx devices (plug-j-sink, plug-j-mic).
        // Pattern-based, so nothing is left orphaned.
        unloadAllModules();
        m_isActive = false;
    }
}
