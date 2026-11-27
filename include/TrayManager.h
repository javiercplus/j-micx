#ifndef TRAY_MANAGER_H
#define TRAY_MANAGER_H

#include <cstdint>
#include <functional>
#include <queue>
#include <string>
#include <vector>

struct DBusConnection;
struct DBusMessage;

enum class TrayAction {
    ToggleWindow,
    ShowWindow,
    HideWindow,
    ToggleDriver,
    ToggleServer,
    ToggleAdb,
    Quit
};

struct TrayState {
    bool windowHidden = false;
    bool driverActive = false;
    bool serverRunning = false;
    bool adbRunning = false;

    bool operator==(const TrayState& other) const {
        return windowHidden == other.windowHidden &&
               driverActive == other.driverActive &&
               serverRunning == other.serverRunning &&
               adbRunning == other.adbRunning;
    }
    bool operator!=(const TrayState& other) const { return !(*this == other); }
};

class TrayManager {
public:
    TrayManager();
    ~TrayManager();

    TrayManager(const TrayManager&) = delete;
    TrayManager& operator=(const TrayManager&) = delete;

    // Initialize D-Bus StatusNotifierItem + DBusMenu tray icon.
    // iconPath points to a PNG image (e.g. logo.png) loaded via SDL_image.
    // Returns true if D-Bus session connection was established.
    bool init(const std::string& iconPath);

    // Cleanly unregister and close D-Bus connection.
    void shutdown();

    // Returns true if a StatusNotifierWatcher (system tray host) is currently active.
    bool isAvailable() const;

    // Process pending D-Bus messages (timeoutMs = 0 for non-blocking poll).
    void poll(int timeoutMs = 0);

    // Pop next queued action triggered by the user clicking the tray or its menu.
    bool popAction(TrayAction& outAction);

    // Update menu labels and tooltip when app state changes.
    void updateState(const TrayState& state);

private:
    struct Pixmap {
        int32_t width = 0;
        int32_t height = 0;
        std::vector<uint8_t> argbData; // Network byte order (big-endian ARGB32)
    };

    struct MenuItem {
        int32_t id = 0;
        bool isSeparator = false;
        std::string label;
        bool enabled = true;
        bool visible = true;
    };

    bool loadIconPixmaps(const std::string& iconPath);
    static Pixmap resizeRgbaToArgbPixmap(const uint8_t* rgba, int srcW, int srcH, int srcPitch, int dstW, int dstH);

    void registerWithWatcher();
    void emitLayoutUpdated();
    void emitNewToolTip();
    std::vector<MenuItem> buildMenuItems() const;
    std::string buildTooltipDescription() const;

    // D-Bus handlers (implemented in TrayManager.cpp)
    int handleSniMessage(DBusConnection* conn, DBusMessage* msg);
    int handleMenuMessage(DBusConnection* conn, DBusMessage* msg);
    int handleBusFilter(DBusConnection* conn, DBusMessage* msg);

    static int sniMessageCallback(DBusConnection* conn, DBusMessage* msg, void* userData);
    static int menuMessageCallback(DBusConnection* conn, DBusMessage* msg, void* userData);
    static int busFilterCallback(DBusConnection* conn, DBusMessage* msg, void* userData);

    DBusConnection* m_conn = nullptr;
    std::string m_serviceName;
    bool m_initialized = false;
    bool m_watcherPresent = false;
    uint32_t m_menuRevision = 1;

    TrayState m_state;
    std::vector<Pixmap> m_iconPixmaps;
    std::queue<TrayAction> m_actions;
};

#endif // TRAY_MANAGER_H
