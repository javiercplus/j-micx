#ifndef APP_UI_H
#define APP_UI_H

#include "imgui.h"
#include "AppStyle.h"
#include "DeviceManager.h"
#include "ServerManager.h"
#include "AdbManager.h"
#include "TrayManager.h"
#include <functional>
#include <string>

struct AppUIContext {
    DeviceManager& deviceManager;
    ServerManager& serverManager;
    AdbManager& adbManager;
    TrayManager& trayManager;
    ImFont* fontBold = nullptr;

    bool scrollToBottom = true;
    bool shareSound = false;
    std::string savedDefaultSink;
    bool defaultSinkSaved = false;
    bool minimizeToTray = true;

    AppTheme currentTheme = AppTheme::Light;
    std::function<void(AppTheme)> onThemeChange;

    std::function<void()> onHideToTray;
};

// Restore original PulseAudio default sink if Share PC Audio changed it.
void restoreDefaultSinkIfSaved(AppUIContext& ctx);

// Render the full J-micx ImGui interface for the current frame.
void renderMainUI(AppUIContext& ctx, const ImVec2& displaySize);

#endif // APP_UI_H
