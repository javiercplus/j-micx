#include "TrayManager.h"

#ifdef __linux__

#include "TrayDBusHelpers.h"
#include <SDL.h>
#include <SDL_image.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cmath>

using namespace tray_dbus;

TrayManager::TrayManager() = default;

TrayManager::~TrayManager() {
    shutdown();
}

TrayManager::Pixmap TrayManager::resizeRgbaToArgbPixmap(
    const uint8_t* rgba, int srcW, int srcH, int srcPitch, int dstW, int dstH)
{
    Pixmap pm;
    pm.width = dstW;
    pm.height = dstH;
    pm.argbData.resize(static_cast<size_t>(dstW) * static_cast<size_t>(dstH) * 4);

    for (int y = 0; y < dstH; ++y) {
        float srcYf = (dstH > 1) ? (static_cast<float>(y) + 0.5f) * srcH / dstH - 0.5f : 0.0f;
        int y0 = std::max(0, std::min(srcH - 1, static_cast<int>(std::floor(srcYf))));
        int y1 = std::max(0, std::min(srcH - 1, y0 + 1));
        float fy = std::max(0.0f, std::min(1.0f, srcYf - y0));

        const uint8_t* row0 = rgba + y0 * srcPitch;
        const uint8_t* row1 = rgba + y1 * srcPitch;

        for (int x = 0; x < dstW; ++x) {
            float srcXf = (dstW > 1) ? (static_cast<float>(x) + 0.5f) * srcW / dstW - 0.5f : 0.0f;
            int x0 = std::max(0, std::min(srcW - 1, static_cast<int>(std::floor(srcXf))));
            int x1 = std::max(0, std::min(srcW - 1, x0 + 1));
            float fx = std::max(0.0f, std::min(1.0f, srcXf - x0));

            const uint8_t* p00 = row0 + x0 * 4;
            const uint8_t* p10 = row0 + x1 * 4;
            const uint8_t* p01 = row1 + x0 * 4;
            const uint8_t* p11 = row1 + x1 * 4;

            float w00 = (1.0f - fx) * (1.0f - fy);
            float w10 = fx * (1.0f - fy);
            float w01 = (1.0f - fx) * fy;
            float w11 = fx * fy;

            uint8_t r = static_cast<uint8_t>(std::min(255.0f, std::max(0.0f, p00[0] * w00 + p10[0] * w10 + p01[0] * w01 + p11[0] * w11 + 0.5f)));
            uint8_t g = static_cast<uint8_t>(std::min(255.0f, std::max(0.0f, p00[1] * w00 + p10[1] * w10 + p01[1] * w01 + p11[1] * w11 + 0.5f)));
            uint8_t b = static_cast<uint8_t>(std::min(255.0f, std::max(0.0f, p00[2] * w00 + p10[2] * w10 + p01[2] * w01 + p11[2] * w11 + 0.5f)));
            uint8_t a = static_cast<uint8_t>(std::min(255.0f, std::max(0.0f, p00[3] * w00 + p10[3] * w10 + p01[3] * w01 + p11[3] * w11 + 0.5f)));

            size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(dstW) + static_cast<size_t>(x)) * 4;
            // StatusNotifierItem IconPixmap uses big-endian ARGB32 (network byte order)
            pm.argbData[idx + 0] = a;
            pm.argbData[idx + 1] = r;
            pm.argbData[idx + 2] = g;
            pm.argbData[idx + 3] = b;
        }
    }

    return pm;
}

bool TrayManager::loadIconPixmaps(const std::string& iconPath) {
    m_iconPixmaps.clear();
    if (iconPath.empty()) return false;

    SDL_Surface* raw = IMG_Load(iconPath.c_str());
    if (!raw) {
        printf("[WARN] TrayManager: Could not load icon %s: %s\n", iconPath.c_str(), IMG_GetError());
        return false;
    }

    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(raw);
    if (!rgba) {
        printf("[WARN] TrayManager: Could not convert icon to RGBA32: %s\n", SDL_GetError());
        return false;
    }

    const uint8_t* pixels = static_cast<const uint8_t*>(rgba->pixels);
    // Provide multiple sizes for crisp rendering on 1x and HiDPI system trays
    m_iconPixmaps.push_back(resizeRgbaToArgbPixmap(pixels, rgba->w, rgba->h, rgba->pitch, 24, 24));
    m_iconPixmaps.push_back(resizeRgbaToArgbPixmap(pixels, rgba->w, rgba->h, rgba->pitch, 32, 32));
    m_iconPixmaps.push_back(resizeRgbaToArgbPixmap(pixels, rgba->w, rgba->h, rgba->pitch, 64, 64));

    SDL_FreeSurface(rgba);
    printf("[INFO] TrayManager: Loaded tray icon pixmaps from %s\n", iconPath.c_str());
    return true;
}

bool TrayManager::init(const std::string& iconPath) {
    if (m_initialized) return true;

    loadIconPixmaps(iconPath);

    DBusError err;
    dbus_error_init(&err);

    m_conn = dbus_bus_get_private(DBUS_BUS_SESSION, &err);
    if (dbus_error_is_set(&err) || !m_conn) {
        printf("[WARN] TrayManager: Could not connect to D-Bus session bus: %s\n",
               dbus_error_is_set(&err) ? err.message : "unknown error");
        dbus_error_free(&err);
        m_conn = nullptr;
        return false;
    }

    dbus_connection_set_exit_on_disconnect(m_conn, FALSE);

    m_serviceName = "org.kde.StatusNotifierItem-" + std::to_string(getpid()) + "-1";
    int ret = dbus_bus_request_name(m_conn, m_serviceName.c_str(), DBUS_NAME_FLAG_DO_NOT_QUEUE, &err);
    if (dbus_error_is_set(&err) || ret != DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER) {
        printf("[WARN] TrayManager: Could not acquire bus name %s: %s\n",
               m_serviceName.c_str(), dbus_error_is_set(&err) ? err.message : "already owned");
        dbus_error_free(&err);
        dbus_connection_close(m_conn);
        dbus_connection_unref(m_conn);
        m_conn = nullptr;
        return false;
    }

    static DBusObjectPathVTable sniVTable = {};
    sniVTable.message_function = [](DBusConnection* c, DBusMessage* m, void* ud) -> DBusHandlerResult {
        return static_cast<DBusHandlerResult>(TrayManager::sniMessageCallback(c, m, ud));
    };

    static DBusObjectPathVTable menuVTable = {};
    menuVTable.message_function = [](DBusConnection* c, DBusMessage* m, void* ud) -> DBusHandlerResult {
        return static_cast<DBusHandlerResult>(TrayManager::menuMessageCallback(c, m, ud));
    };

    if (!dbus_connection_register_object_path(m_conn, SNI_OBJ_PATH, &sniVTable, this) ||
        !dbus_connection_register_object_path(m_conn, MENU_OBJ_PATH, &menuVTable, this)) {
        printf("[WARN] TrayManager: Failed to register D-Bus object paths\n");
        dbus_connection_close(m_conn);
        dbus_connection_unref(m_conn);
        m_conn = nullptr;
        return false;
    }

    // Watch for StatusNotifierWatcher restarts (e.g. Waybar/panel reload)
    const char* matchRule =
        "type='signal',interface='org.freedesktop.DBus',member='NameOwnerChanged',"
        "arg0='org.kde.StatusNotifierWatcher'";
    dbus_bus_add_match(m_conn, matchRule, &err);
    if (dbus_error_is_set(&err)) {
        dbus_error_free(&err);
    }

    dbus_connection_add_filter(
        m_conn,
        [](DBusConnection* c, DBusMessage* m, void* ud) -> DBusHandlerResult {
            return static_cast<DBusHandlerResult>(TrayManager::busFilterCallback(c, m, ud));
        },
        this,
        nullptr);

    m_watcherPresent = dbus_bus_name_has_owner(m_conn, WATCHER_BUS_NAME, &err) == TRUE;
    if (dbus_error_is_set(&err)) {
        dbus_error_free(&err);
        m_watcherPresent = false;
    }

    m_initialized = true;

    if (m_watcherPresent) {
        registerWithWatcher();
        printf("[INFO] TrayManager: Registered StatusNotifierItem (%s)\n", m_serviceName.c_str());
    } else {
        printf("[INFO] TrayManager: Waiting for org.kde.StatusNotifierWatcher...\n");
    }

    return true;
}

void TrayManager::shutdown() {
    if (!m_conn) return;

    dbus_connection_unregister_object_path(m_conn, SNI_OBJ_PATH);
    dbus_connection_unregister_object_path(m_conn, MENU_OBJ_PATH);

    DBusError err;
    dbus_error_init(&err);
    if (!m_serviceName.empty()) {
        dbus_bus_release_name(m_conn, m_serviceName.c_str(), &err);
        if (dbus_error_is_set(&err)) dbus_error_free(&err);
    }

    dbus_connection_close(m_conn);
    dbus_connection_unref(m_conn);
    m_conn = nullptr;
    m_initialized = false;
    m_watcherPresent = false;
}

bool TrayManager::isAvailable() const {
    return m_initialized && m_watcherPresent;
}

void TrayManager::registerWithWatcher() {
    if (!m_conn) return;

    DBusMessage* msg = dbus_message_new_method_call(
        WATCHER_BUS_NAME, WATCHER_OBJ_PATH, WATCHER_IFACE, "RegisterStatusNotifierItem");
    if (!msg) return;

    const char* service = m_serviceName.c_str();
    dbus_message_append_args(msg, DBUS_TYPE_STRING, &service, DBUS_TYPE_INVALID);

    // Send asynchronously so startup/re-registration never blocks the UI
    dbus_connection_send(m_conn, msg, nullptr);
    dbus_connection_flush(m_conn);
    dbus_message_unref(msg);
}

void TrayManager::poll(int timeoutMs) {
    if (!m_conn) return;

    dbus_connection_read_write_dispatch(m_conn, timeoutMs);
    while (dbus_connection_get_dispatch_status(m_conn) == DBUS_DISPATCH_DATA_REMAINS) {
        dbus_connection_dispatch(m_conn);
    }
}

bool TrayManager::popAction(TrayAction& outAction) {
    if (m_actions.empty()) return false;
    outAction = m_actions.front();
    m_actions.pop();
    return true;
}

void TrayManager::updateState(const TrayState& state) {
    if (m_state == state) return;
    m_state = state;
    if (!m_conn || !m_initialized) return;

    ++m_menuRevision;
    emitLayoutUpdated();
    emitNewToolTip();
}

void TrayManager::emitLayoutUpdated() {
    if (!m_conn) return;
    DBusMessage* sig = dbus_message_new_signal(MENU_OBJ_PATH, MENU_IFACE, "LayoutUpdated");
    if (!sig) return;

    uint32_t rev = m_menuRevision;
    int32_t parent = MENU_ID_ROOT;
    dbus_message_append_args(sig,
                             DBUS_TYPE_UINT32, &rev,
                             DBUS_TYPE_INT32, &parent,
                             DBUS_TYPE_INVALID);
    dbus_connection_send(m_conn, sig, nullptr);
    dbus_connection_flush(m_conn);
    dbus_message_unref(sig);
}

void TrayManager::emitNewToolTip() {
    if (!m_conn) return;
    DBusMessage* sig = dbus_message_new_signal(SNI_OBJ_PATH, SNI_IFACE, "NewToolTip");
    if (!sig) return;

    dbus_connection_send(m_conn, sig, nullptr);
    dbus_connection_flush(m_conn);
    dbus_message_unref(sig);
}

int TrayManager::busFilterCallback(DBusConnection* conn, DBusMessage* msg, void* userData) {
    return static_cast<TrayManager*>(userData)->handleBusFilter(conn, msg);
}

int TrayManager::sniMessageCallback(DBusConnection* conn, DBusMessage* msg, void* userData) {
    return static_cast<TrayManager*>(userData)->handleSniMessage(conn, msg);
}

int TrayManager::menuMessageCallback(DBusConnection* conn, DBusMessage* msg, void* userData) {
    return static_cast<TrayManager*>(userData)->handleMenuMessage(conn, msg);
}

int TrayManager::handleBusFilter(DBusConnection* /*conn*/, DBusMessage* msg) {
    if (dbus_message_is_signal(msg, "org.freedesktop.DBus", "NameOwnerChanged")) {
        const char* name = nullptr;
        const char* oldOwner = nullptr;
        const char* newOwner = nullptr;
        if (dbus_message_get_args(msg, nullptr,
                                  DBUS_TYPE_STRING, &name,
                                  DBUS_TYPE_STRING, &oldOwner,
                                  DBUS_TYPE_STRING, &newOwner,
                                  DBUS_TYPE_INVALID)) {
            if (name && std::strcmp(name, WATCHER_BUS_NAME) == 0) {
                if (newOwner && newOwner[0] != '\0') {
                    m_watcherPresent = true;
                    registerWithWatcher();
                    printf("[INFO] TrayManager: StatusNotifierWatcher appeared, re-registered tray icon\n");
                } else {
                    m_watcherPresent = false;
                    printf("[INFO] TrayManager: StatusNotifierWatcher vanished\n");
                }
            }
        }
    }
    return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
}

int TrayManager::handleSniMessage(DBusConnection* conn, DBusMessage* msg) {
    // Introspect
    if (dbus_message_is_method_call(msg, INTROSPECT_IFACE, "Introspect")) {
        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (reply) {
            const char* xml = sniIntrospectXml();
            dbus_message_append_args(reply, DBUS_TYPE_STRING, &xml, DBUS_TYPE_INVALID);
            dbus_connection_send(conn, reply, nullptr);
            dbus_message_unref(reply);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    // Properties.Get
    if (dbus_message_is_method_call(msg, PROPS_IFACE, "Get")) {
        const char* iface = nullptr;
        const char* prop = nullptr;
        if (!dbus_message_get_args(msg, nullptr,
                                   DBUS_TYPE_STRING, &iface,
                                   DBUS_TYPE_STRING, &prop,
                                   DBUS_TYPE_INVALID)) {
            return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
        }

        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (!reply) return DBUS_HANDLER_RESULT_NEED_MEMORY;

        DBusMessageIter iter;
        dbus_message_iter_init_append(reply, &iter);

        bool found = true;
        std::string p = prop ? prop : "";
        if (p == "Category") {
            appendVariantString(&iter, "ApplicationStatus");
        } else if (p == "Id") {
            appendVariantString(&iter, "j-micx");
        } else if (p == "Title") {
            appendVariantString(&iter, "J-micx Manager");
        } else if (p == "Status") {
            appendVariantString(&iter, "Active");
        } else if (p == "WindowId") {
            appendVariantUint32(&iter, 0);
        } else if (p == "ItemIsMenu") {
            appendVariantBool(&iter, false);
        } else if (p == "Menu") {
            appendVariantObjectPath(&iter, MENU_OBJ_PATH);
        } else if (p == "IconName") {
            appendVariantString(&iter, m_iconPixmaps.empty() ? "audio-input-microphone" : "");
        } else if (p == "IconThemePath") {
            appendVariantString(&iter, "");
        } else if (p == "IconPixmap") {
            appendPixmapArrayVariant(&iter, m_iconPixmaps);
        } else if (p == "OverlayIconName") {
            appendVariantString(&iter, "");
        } else if (p == "OverlayIconPixmap") {
            appendEmptyPixmapArrayVariant(&iter);
        } else if (p == "AttentionIconName") {
            appendVariantString(&iter, "");
        } else if (p == "AttentionIconPixmap") {
            appendEmptyPixmapArrayVariant(&iter);
        } else if (p == "AttentionMovieName") {
            appendVariantString(&iter, "");
        } else if (p == "ToolTip") {
            std::string desc = buildTooltipDescription();
            appendToolTipVariant(&iter, "J-micx Manager", desc.c_str());
        } else {
            found = false;
        }

        if (!found) {
            dbus_message_unref(reply);
            reply = dbus_message_new_error(msg, DBUS_ERROR_UNKNOWN_PROPERTY, "Unknown property");
        }
        if (reply) {
            dbus_connection_send(conn, reply, nullptr);
            dbus_message_unref(reply);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    // Properties.GetAll
    if (dbus_message_is_method_call(msg, PROPS_IFACE, "GetAll")) {
        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (!reply) return DBUS_HANDLER_RESULT_NEED_MEMORY;

        DBusMessageIter iter, dict;
        dbus_message_iter_init_append(reply, &iter);
        dbus_message_iter_open_container(&iter, DBUS_TYPE_ARRAY, "{sv}", &dict);

        appendDictEntryString(&dict, "Category", "ApplicationStatus");
        appendDictEntryString(&dict, "Id", "j-micx");
        appendDictEntryString(&dict, "Title", "J-micx Manager");
        appendDictEntryString(&dict, "Status", "Active");
        appendDictEntryUint32(&dict, "WindowId", 0);
        appendDictEntryBool(&dict, "ItemIsMenu", false);
        appendDictEntryObjectPath(&dict, "Menu", MENU_OBJ_PATH);
        appendDictEntryString(&dict, "IconName", m_iconPixmaps.empty() ? "audio-input-microphone" : "");
        appendDictEntryString(&dict, "IconThemePath", "");

        {
            DBusMessageIter entry;
            const char* k = "IconPixmap";
            dbus_message_iter_open_container(&dict, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
            dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &k);
            appendPixmapArrayVariant(&entry, m_iconPixmaps);
            dbus_message_iter_close_container(&dict, &entry);
        }

        appendDictEntryString(&dict, "OverlayIconName", "");
        {
            DBusMessageIter entry;
            const char* k = "OverlayIconPixmap";
            dbus_message_iter_open_container(&dict, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
            dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &k);
            appendEmptyPixmapArrayVariant(&entry);
            dbus_message_iter_close_container(&dict, &entry);
        }

        appendDictEntryString(&dict, "AttentionIconName", "");
        {
            DBusMessageIter entry;
            const char* k = "AttentionIconPixmap";
            dbus_message_iter_open_container(&dict, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
            dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &k);
            appendEmptyPixmapArrayVariant(&entry);
            dbus_message_iter_close_container(&dict, &entry);
        }

        appendDictEntryString(&dict, "AttentionMovieName", "");
        {
            DBusMessageIter entry;
            const char* k = "ToolTip";
            std::string desc = buildTooltipDescription();
            dbus_message_iter_open_container(&dict, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
            dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &k);
            appendToolTipVariant(&entry, "J-micx Manager", desc.c_str());
            dbus_message_iter_close_container(&dict, &entry);
        }

        dbus_message_iter_close_container(&iter, &dict);
        dbus_connection_send(conn, reply, nullptr);
        dbus_message_unref(reply);
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    // SNI methods
    if (dbus_message_is_method_call(msg, SNI_IFACE, "Activate") ||
        dbus_message_is_method_call(msg, SNI_IFACE, "SecondaryActivate")) {
        m_actions.push(TrayAction::ToggleWindow);
        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (reply) {
            dbus_connection_send(conn, reply, nullptr);
            dbus_message_unref(reply);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    if (dbus_message_is_method_call(msg, SNI_IFACE, "ContextMenu") ||
        dbus_message_is_method_call(msg, SNI_IFACE, "Scroll")) {
        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (reply) {
            dbus_connection_send(conn, reply, nullptr);
            dbus_message_unref(reply);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
}

#else // !__linux__

TrayManager::TrayManager() = default;
TrayManager::~TrayManager() = default;
bool TrayManager::init(const std::string&) { return false; }
void TrayManager::shutdown() {}
bool TrayManager::isAvailable() const { return false; }
void TrayManager::poll(int) {}
bool TrayManager::popAction(TrayAction&) { return false; }
void TrayManager::updateState(const TrayState&) {}

#endif // __linux__
