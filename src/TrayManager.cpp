#include "TrayManager.h"

#ifdef __linux__

#include <dbus/dbus.h>
#include <SDL.h>
#include <SDL_image.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cmath>

namespace {

constexpr const char* SNI_OBJ_PATH     = "/StatusNotifierItem";
constexpr const char* SNI_IFACE        = "org.kde.StatusNotifierItem";
constexpr const char* WATCHER_BUS_NAME = "org.kde.StatusNotifierWatcher";
constexpr const char* WATCHER_OBJ_PATH = "/StatusNotifierWatcher";
constexpr const char* WATCHER_IFACE    = "org.kde.StatusNotifierWatcher";

constexpr const char* MENU_OBJ_PATH    = "/MenuBar";
constexpr const char* MENU_IFACE       = "com.canonical.dbusmenu";

constexpr const char* PROPS_IFACE      = "org.freedesktop.DBus.Properties";
constexpr const char* INTROSPECT_IFACE = "org.freedesktop.DBus.Introspectable";

enum MenuItemId : int32_t {
    MENU_ID_ROOT          = 0,
    MENU_ID_TOGGLE_WINDOW = 1,
    MENU_ID_SEP_1         = 2,
    MENU_ID_TOGGLE_DRIVER = 3,
    MENU_ID_TOGGLE_SERVER = 4,
    MENU_ID_TOGGLE_ADB    = 5,
    MENU_ID_SEP_2         = 6,
    MENU_ID_QUIT          = 7
};

const char* SNI_INTROSPECT_XML =
    "<!DOCTYPE node PUBLIC \"-//freedesktop//DTD D-BUS Object Introspection 1.0//EN\"\n"
    "\"http://www.freedesktop.org/standards/dbus/1.0/introspect.dtd\">\n"
    "<node>\n"
    "  <interface name=\"org.freedesktop.DBus.Introspectable\">\n"
    "    <method name=\"Introspect\">\n"
    "      <arg name=\"xml_data\" type=\"s\" direction=\"out\"/>\n"
    "    </method>\n"
    "  </interface>\n"
    "  <interface name=\"org.freedesktop.DBus.Properties\">\n"
    "    <method name=\"Get\">\n"
    "      <arg name=\"interface_name\" type=\"s\" direction=\"in\"/>\n"
    "      <arg name=\"property_name\" type=\"s\" direction=\"in\"/>\n"
    "      <arg name=\"value\" type=\"v\" direction=\"out\"/>\n"
    "    </method>\n"
    "    <method name=\"GetAll\">\n"
    "      <arg name=\"interface_name\" type=\"s\" direction=\"in\"/>\n"
    "      <arg name=\"properties\" type=\"a{sv}\" direction=\"out\"/>\n"
    "    </method>\n"
    "    <method name=\"Set\">\n"
    "      <arg name=\"interface_name\" type=\"s\" direction=\"in\"/>\n"
    "      <arg name=\"property_name\" type=\"s\" direction=\"in\"/>\n"
    "      <arg name=\"value\" type=\"v\" direction=\"in\"/>\n"
    "    </method>\n"
    "  </interface>\n"
    "  <interface name=\"org.kde.StatusNotifierItem\">\n"
    "    <property name=\"Category\" type=\"s\" access=\"read\"/>\n"
    "    <property name=\"Id\" type=\"s\" access=\"read\"/>\n"
    "    <property name=\"Title\" type=\"s\" access=\"read\"/>\n"
    "    <property name=\"Status\" type=\"s\" access=\"read\"/>\n"
    "    <property name=\"WindowId\" type=\"u\" access=\"read\"/>\n"
    "    <property name=\"IconName\" type=\"s\" access=\"read\"/>\n"
    "    <property name=\"IconThemePath\" type=\"s\" access=\"read\"/>\n"
    "    <property name=\"IconPixmap\" type=\"a(iiay)\" access=\"read\"/>\n"
    "    <property name=\"OverlayIconName\" type=\"s\" access=\"read\"/>\n"
    "    <property name=\"OverlayIconPixmap\" type=\"a(iiay)\" access=\"read\"/>\n"
    "    <property name=\"AttentionIconName\" type=\"s\" access=\"read\"/>\n"
    "    <property name=\"AttentionIconPixmap\" type=\"a(iiay)\" access=\"read\"/>\n"
    "    <property name=\"AttentionMovieName\" type=\"s\" access=\"read\"/>\n"
    "    <property name=\"ToolTip\" type=\"(sa(iiay)ss)\" access=\"read\"/>\n"
    "    <property name=\"ItemIsMenu\" type=\"b\" access=\"read\"/>\n"
    "    <property name=\"Menu\" type=\"o\" access=\"read\"/>\n"
    "    <method name=\"ContextMenu\">\n"
    "      <arg name=\"x\" type=\"i\" direction=\"in\"/>\n"
    "      <arg name=\"y\" type=\"i\" direction=\"in\"/>\n"
    "    </method>\n"
    "    <method name=\"Activate\">\n"
    "      <arg name=\"x\" type=\"i\" direction=\"in\"/>\n"
    "      <arg name=\"y\" type=\"i\" direction=\"in\"/>\n"
    "    </method>\n"
    "    <method name=\"SecondaryActivate\">\n"
    "      <arg name=\"x\" type=\"i\" direction=\"in\"/>\n"
    "      <arg name=\"y\" type=\"i\" direction=\"in\"/>\n"
    "    </method>\n"
    "    <method name=\"Scroll\">\n"
    "      <arg name=\"delta\" type=\"i\" direction=\"in\"/>\n"
    "      <arg name=\"orientation\" type=\"s\" direction=\"in\"/>\n"
    "    </method>\n"
    "    <signal name=\"NewTitle\"/>\n"
    "    <signal name=\"NewIcon\"/>\n"
    "    <signal name=\"NewAttentionIcon\"/>\n"
    "    <signal name=\"NewOverlayIcon\"/>\n"
    "    <signal name=\"NewToolTip\"/>\n"
    "    <signal name=\"NewStatus\">\n"
    "      <arg name=\"status\" type=\"s\"/>\n"
    "    </signal>\n"
    "  </interface>\n"
    "</node>\n";

const char* MENU_INTROSPECT_XML =
    "<!DOCTYPE node PUBLIC \"-//freedesktop//DTD D-BUS Object Introspection 1.0//EN\"\n"
    "\"http://www.freedesktop.org/standards/dbus/1.0/introspect.dtd\">\n"
    "<node>\n"
    "  <interface name=\"org.freedesktop.DBus.Introspectable\">\n"
    "    <method name=\"Introspect\">\n"
    "      <arg name=\"xml_data\" type=\"s\" direction=\"out\"/>\n"
    "    </method>\n"
    "  </interface>\n"
    "  <interface name=\"org.freedesktop.DBus.Properties\">\n"
    "    <method name=\"Get\">\n"
    "      <arg name=\"interface_name\" type=\"s\" direction=\"in\"/>\n"
    "      <arg name=\"property_name\" type=\"s\" direction=\"in\"/>\n"
    "      <arg name=\"value\" type=\"v\" direction=\"out\"/>\n"
    "    </method>\n"
    "    <method name=\"GetAll\">\n"
    "      <arg name=\"interface_name\" type=\"s\" direction=\"in\"/>\n"
    "      <arg name=\"properties\" type=\"a{sv}\" direction=\"out\"/>\n"
    "    </method>\n"
    "  </interface>\n"
    "  <interface name=\"com.canonical.dbusmenu\">\n"
    "    <property name=\"Version\" type=\"u\" access=\"read\"/>\n"
    "    <property name=\"TextDirection\" type=\"s\" access=\"read\"/>\n"
    "    <property name=\"Status\" type=\"s\" access=\"read\"/>\n"
    "    <property name=\"IconThemePath\" type=\"as\" access=\"read\"/>\n"
    "    <method name=\"GetLayout\">\n"
    "      <arg name=\"parentId\" type=\"i\" direction=\"in\"/>\n"
    "      <arg name=\"recursionDepth\" type=\"i\" direction=\"in\"/>\n"
    "      <arg name=\"propertyNames\" type=\"as\" direction=\"in\"/>\n"
    "      <arg name=\"revision\" type=\"u\" direction=\"out\"/>\n"
    "      <arg name=\"layout\" type=\"(ia{sv}av)\" direction=\"out\"/>\n"
    "    </method>\n"
    "    <method name=\"GetGroupProperties\">\n"
    "      <arg name=\"ids\" type=\"ai\" direction=\"in\"/>\n"
    "      <arg name=\"propertyNames\" type=\"as\" direction=\"in\"/>\n"
    "      <arg name=\"properties\" type=\"a(ia{sv})\" direction=\"out\"/>\n"
    "    </method>\n"
    "    <method name=\"GetProperty\">\n"
    "      <arg name=\"id\" type=\"i\" direction=\"in\"/>\n"
    "      <arg name=\"name\" type=\"s\" direction=\"in\"/>\n"
    "      <arg name=\"value\" type=\"v\" direction=\"out\"/>\n"
    "    </method>\n"
    "    <method name=\"Event\">\n"
    "      <arg name=\"id\" type=\"i\" direction=\"in\"/>\n"
    "      <arg name=\"eventId\" type=\"s\" direction=\"in\"/>\n"
    "      <arg name=\"data\" type=\"v\" direction=\"in\"/>\n"
    "      <arg name=\"timestamp\" type=\"u\" direction=\"in\"/>\n"
    "    </method>\n"
    "    <method name=\"EventGroup\">\n"
    "      <arg name=\"events\" type=\"a(isvu)\" direction=\"in\"/>\n"
    "      <arg name=\"idErrors\" type=\"ai\" direction=\"out\"/>\n"
    "    </method>\n"
    "    <method name=\"AboutToShow\">\n"
    "      <arg name=\"id\" type=\"i\" direction=\"in\"/>\n"
    "      <arg name=\"needUpdate\" type=\"b\" direction=\"out\"/>\n"
    "    </method>\n"
    "    <method name=\"AboutToShowGroup\">\n"
    "      <arg name=\"ids\" type=\"ai\" direction=\"in\"/>\n"
    "      <arg name=\"updatesNeeded\" type=\"ai\" direction=\"out\"/>\n"
    "      <arg name=\"idErrors\" type=\"ai\" direction=\"out\"/>\n"
    "    </method>\n"
    "    <signal name=\"LayoutUpdated\">\n"
    "      <arg name=\"revision\" type=\"u\"/>\n"
    "      <arg name=\"parent\" type=\"i\"/>\n"
    "    </signal>\n"
    "    <signal name=\"ItemsPropertiesUpdated\">\n"
    "      <arg name=\"updatedProps\" type=\"a(ia{sv})\"/>\n"
    "      <arg name=\"removedProps\" type=\"a(ias)\"/>\n"
    "    </signal>\n"
    "  </interface>\n"
    "</node>\n";

// --- D-Bus append helpers ---

void appendVariantString(DBusMessageIter* iter, const char* value) {
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "s", &var);
    dbus_message_iter_append_basic(&var, DBUS_TYPE_STRING, &value);
    dbus_message_iter_close_container(iter, &var);
}

void appendVariantObjectPath(DBusMessageIter* iter, const char* value) {
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "o", &var);
    dbus_message_iter_append_basic(&var, DBUS_TYPE_OBJECT_PATH, &value);
    dbus_message_iter_close_container(iter, &var);
}

void appendVariantUint32(DBusMessageIter* iter, uint32_t value) {
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "u", &var);
    dbus_message_iter_append_basic(&var, DBUS_TYPE_UINT32, &value);
    dbus_message_iter_close_container(iter, &var);
}

void appendVariantBool(DBusMessageIter* iter, bool value) {
    dbus_bool_t b = value ? TRUE : FALSE;
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "b", &var);
    dbus_message_iter_append_basic(&var, DBUS_TYPE_BOOLEAN, &b);
    dbus_message_iter_close_container(iter, &var);
}

void appendDictEntryString(DBusMessageIter* dictIter, const char* key, const char* value) {
    DBusMessageIter entry;
    dbus_message_iter_open_container(dictIter, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    appendVariantString(&entry, value);
    dbus_message_iter_close_container(dictIter, &entry);
}

void appendDictEntryBool(DBusMessageIter* dictIter, const char* key, bool value) {
    DBusMessageIter entry;
    dbus_message_iter_open_container(dictIter, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    appendVariantBool(&entry, value);
    dbus_message_iter_close_container(dictIter, &entry);
}

void appendDictEntryUint32(DBusMessageIter* dictIter, const char* key, uint32_t value) {
    DBusMessageIter entry;
    dbus_message_iter_open_container(dictIter, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    appendVariantUint32(&entry, value);
    dbus_message_iter_close_container(dictIter, &entry);
}

void appendDictEntryObjectPath(DBusMessageIter* dictIter, const char* key, const char* value) {
    DBusMessageIter entry;
    dbus_message_iter_open_container(dictIter, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    appendVariantObjectPath(&entry, value);
    dbus_message_iter_close_container(dictIter, &entry);
}

void appendEmptyStringArrayVariant(DBusMessageIter* iter) {
    DBusMessageIter var, arr;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "as", &var);
    dbus_message_iter_open_container(&var, DBUS_TYPE_ARRAY, "s", &arr);
    dbus_message_iter_close_container(&var, &arr);
    dbus_message_iter_close_container(iter, &var);
}

void appendEmptyPixmapArray(DBusMessageIter* iter) {
    DBusMessageIter arr;
    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY, "(iiay)", &arr);
    dbus_message_iter_close_container(iter, &arr);
}

void appendEmptyPixmapArrayVariant(DBusMessageIter* iter) {
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "a(iiay)", &var);
    appendEmptyPixmapArray(&var);
    dbus_message_iter_close_container(iter, &var);
}

template <typename PixmapVec>
void appendPixmapArray(DBusMessageIter* iter, const PixmapVec& pixmaps) {
    DBusMessageIter arr;
    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY, "(iiay)", &arr);
    for (const auto& pm : pixmaps) {
        if (pm.width <= 0 || pm.height <= 0 || pm.argbData.empty()) continue;
        DBusMessageIter st, bytes;
        dbus_message_iter_open_container(&arr, DBUS_TYPE_STRUCT, nullptr, &st);
        dbus_message_iter_append_basic(&st, DBUS_TYPE_INT32, &pm.width);
        dbus_message_iter_append_basic(&st, DBUS_TYPE_INT32, &pm.height);
        dbus_message_iter_open_container(&st, DBUS_TYPE_ARRAY, "y", &bytes);
        const uint8_t* ptr = pm.argbData.data();
        dbus_message_iter_append_fixed_array(&bytes, DBUS_TYPE_BYTE, &ptr, static_cast<int>(pm.argbData.size()));
        dbus_message_iter_close_container(&st, &bytes);
        dbus_message_iter_close_container(&arr, &st);
    }
    dbus_message_iter_close_container(iter, &arr);
}

template <typename PixmapVec>
void appendPixmapArrayVariant(DBusMessageIter* iter, const PixmapVec& pixmaps) {
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "a(iiay)", &var);
    appendPixmapArray(&var, pixmaps);
    dbus_message_iter_close_container(iter, &var);
}

void appendToolTipVariant(DBusMessageIter* iter, const char* title, const char* description) {
    DBusMessageIter var, st;
    const char* emptyStr = "";
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "(sa(iiay)ss)", &var);
    dbus_message_iter_open_container(&var, DBUS_TYPE_STRUCT, nullptr, &st);
    dbus_message_iter_append_basic(&st, DBUS_TYPE_STRING, &emptyStr);
    appendEmptyPixmapArray(&st);
    dbus_message_iter_append_basic(&st, DBUS_TYPE_STRING, &title);
    dbus_message_iter_append_basic(&st, DBUS_TYPE_STRING, &description);
    dbus_message_iter_close_container(&var, &st);
    dbus_message_iter_close_container(iter, &var);
}

} // namespace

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

std::vector<TrayManager::MenuItem> TrayManager::buildMenuItems() const {
    std::vector<MenuItem> items;
    items.push_back({
        MENU_ID_TOGGLE_WINDOW,
        false,
        m_state.windowHidden ? "Show Window" : "Hide to Tray",
        true,
        true
    });
    items.push_back({ MENU_ID_SEP_1, true, "", true, true });
    items.push_back({
        MENU_ID_TOGGLE_DRIVER,
        false,
        m_state.driverActive ? "Audio Driver: ON (Stop)" : "Audio Driver: OFF (Start)",
        true,
        true
    });
    items.push_back({
        MENU_ID_TOGGLE_SERVER,
        false,
        m_state.serverRunning ? "Host Server: Running (Stop)" : "Host Server: Stopped (Start)",
        true,
        true
    });
    items.push_back({
        MENU_ID_TOGGLE_ADB,
        false,
        m_state.adbRunning ? "USB ADB: Active (Stop)" : "USB ADB: Stopped (Start)",
        true,
        true
    });
    items.push_back({ MENU_ID_SEP_2, true, "", true, true });
    items.push_back({ MENU_ID_QUIT, false, "Quit", true, true });
    return items;
}

std::string TrayManager::buildTooltipDescription() const {
    std::string desc = m_state.windowHidden ? "Minimized to tray" : "Window visible";
    desc += " | Driver: ";
    desc += m_state.driverActive ? "ON" : "OFF";
    desc += " | Server: ";
    desc += m_state.serverRunning ? "ON" : "OFF";
    if (m_state.adbRunning) {
        desc += " | USB ADB: ON";
    }
    return desc;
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
            dbus_message_append_args(reply, DBUS_TYPE_STRING, &SNI_INTROSPECT_XML, DBUS_TYPE_INVALID);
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

int TrayManager::handleMenuMessage(DBusConnection* conn, DBusMessage* msg) {
    // Introspect
    if (dbus_message_is_method_call(msg, INTROSPECT_IFACE, "Introspect")) {
        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (reply) {
            dbus_message_append_args(reply, DBUS_TYPE_STRING, &MENU_INTROSPECT_XML, DBUS_TYPE_INVALID);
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

        std::string p = prop ? prop : "";
        bool found = true;
        if (p == "Version") {
            appendVariantUint32(&iter, 3);
        } else if (p == "TextDirection") {
            appendVariantString(&iter, "ltr");
        } else if (p == "Status") {
            appendVariantString(&iter, "normal");
        } else if (p == "IconThemePath") {
            appendEmptyStringArrayVariant(&iter);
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

        appendDictEntryUint32(&dict, "Version", 3);
        appendDictEntryString(&dict, "TextDirection", "ltr");
        appendDictEntryString(&dict, "Status", "normal");
        {
            DBusMessageIter entry;
            const char* k = "IconThemePath";
            dbus_message_iter_open_container(&dict, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
            dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &k);
            appendEmptyStringArrayVariant(&entry);
            dbus_message_iter_close_container(&dict, &entry);
        }

        dbus_message_iter_close_container(&iter, &dict);
        dbus_connection_send(conn, reply, nullptr);
        dbus_message_unref(reply);
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    auto appendMenuItemProps = [](DBusMessageIter* parentIter, const MenuItem& item) {
        DBusMessageIter dict;
        dbus_message_iter_open_container(parentIter, DBUS_TYPE_ARRAY, "{sv}", &dict);
        if (item.id == MENU_ID_ROOT) {
            appendDictEntryString(&dict, "children-display", "submenu");
        } else if (item.isSeparator) {
            appendDictEntryString(&dict, "type", "separator");
            appendDictEntryBool(&dict, "visible", item.visible);
        } else {
            appendDictEntryString(&dict, "label", item.label.c_str());
            appendDictEntryBool(&dict, "enabled", item.enabled);
            appendDictEntryBool(&dict, "visible", item.visible);
        }
        dbus_message_iter_close_container(parentIter, &dict);
    };

    // GetLayout(i parentId, i recursionDepth, as propertyNames) -> (u revision, (ia{sv}av) layout)
    if (dbus_message_is_method_call(msg, MENU_IFACE, "GetLayout")) {
        DBusMessageIter inIter;
        int32_t parentId = MENU_ID_ROOT;
        int32_t recursionDepth = -1;
        if (dbus_message_iter_init(msg, &inIter)) {
            if (dbus_message_iter_get_arg_type(&inIter) == DBUS_TYPE_INT32) {
                dbus_message_iter_get_basic(&inIter, &parentId);
                dbus_message_iter_next(&inIter);
            }
            if (dbus_message_iter_get_arg_type(&inIter) == DBUS_TYPE_INT32) {
                dbus_message_iter_get_basic(&inIter, &recursionDepth);
            }
        }

        auto items = buildMenuItems();

        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (!reply) return DBUS_HANDLER_RESULT_NEED_MEMORY;

        DBusMessageIter outIter;
        dbus_message_iter_init_append(reply, &outIter);
        dbus_message_iter_append_basic(&outIter, DBUS_TYPE_UINT32, &m_menuRevision);

        DBusMessageIter layoutStruct;
        dbus_message_iter_open_container(&outIter, DBUS_TYPE_STRUCT, nullptr, &layoutStruct);

        if (parentId == MENU_ID_ROOT) {
            MenuItem rootItem;
            rootItem.id = MENU_ID_ROOT;
            dbus_message_iter_append_basic(&layoutStruct, DBUS_TYPE_INT32, &rootItem.id);
            appendMenuItemProps(&layoutStruct, rootItem);

            DBusMessageIter childrenArr;
            dbus_message_iter_open_container(&layoutStruct, DBUS_TYPE_ARRAY, "v", &childrenArr);
            if (recursionDepth != 0) {
                for (const auto& item : items) {
                    DBusMessageIter childVar, childStruct, grandChildren;
                    dbus_message_iter_open_container(&childrenArr, DBUS_TYPE_VARIANT, "(ia{sv}av)", &childVar);
                    dbus_message_iter_open_container(&childVar, DBUS_TYPE_STRUCT, nullptr, &childStruct);
                    dbus_message_iter_append_basic(&childStruct, DBUS_TYPE_INT32, &item.id);
                    appendMenuItemProps(&childStruct, item);
                    dbus_message_iter_open_container(&childStruct, DBUS_TYPE_ARRAY, "v", &grandChildren);
                    dbus_message_iter_close_container(&childStruct, &grandChildren);
                    dbus_message_iter_close_container(&childVar, &childStruct);
                    dbus_message_iter_close_container(&childrenArr, &childVar);
                }
            }
            dbus_message_iter_close_container(&layoutStruct, &childrenArr);
        } else {
            // Requested a specific child item
            MenuItem foundItem;
            foundItem.id = parentId;
            for (const auto& item : items) {
                if (item.id == parentId) {
                    foundItem = item;
                    break;
                }
            }
            dbus_message_iter_append_basic(&layoutStruct, DBUS_TYPE_INT32, &foundItem.id);
            appendMenuItemProps(&layoutStruct, foundItem);
            DBusMessageIter emptyChildren;
            dbus_message_iter_open_container(&layoutStruct, DBUS_TYPE_ARRAY, "v", &emptyChildren);
            dbus_message_iter_close_container(&layoutStruct, &emptyChildren);
        }

        dbus_message_iter_close_container(&outIter, &layoutStruct);
        dbus_connection_send(conn, reply, nullptr);
        dbus_message_unref(reply);
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    // GetGroupProperties(ai ids, as propertyNames) -> a(ia{sv})
    if (dbus_message_is_method_call(msg, MENU_IFACE, "GetGroupProperties")) {
        std::vector<int32_t> requestedIds;
        DBusMessageIter inIter;
        if (dbus_message_iter_init(msg, &inIter) &&
            dbus_message_iter_get_arg_type(&inIter) == DBUS_TYPE_ARRAY) {
            DBusMessageIter arrIter;
            dbus_message_iter_recurse(&inIter, &arrIter);
            while (dbus_message_iter_get_arg_type(&arrIter) == DBUS_TYPE_INT32) {
                int32_t id = 0;
                dbus_message_iter_get_basic(&arrIter, &id);
                requestedIds.push_back(id);
                dbus_message_iter_next(&arrIter);
            }
        }

        auto items = buildMenuItems();
        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (!reply) return DBUS_HANDLER_RESULT_NEED_MEMORY;

        DBusMessageIter outIter, arrOut;
        dbus_message_iter_init_append(reply, &outIter);
        dbus_message_iter_open_container(&outIter, DBUS_TYPE_ARRAY, "(ia{sv})", &arrOut);

        for (const auto& item : items) {
            bool include = requestedIds.empty() ||
                           std::find(requestedIds.begin(), requestedIds.end(), item.id) != requestedIds.end();
            if (!include) continue;

            DBusMessageIter st;
            dbus_message_iter_open_container(&arrOut, DBUS_TYPE_STRUCT, nullptr, &st);
            dbus_message_iter_append_basic(&st, DBUS_TYPE_INT32, &item.id);
            appendMenuItemProps(&st, item);
            dbus_message_iter_close_container(&arrOut, &st);
        }

        dbus_message_iter_close_container(&outIter, &arrOut);
        dbus_connection_send(conn, reply, nullptr);
        dbus_message_unref(reply);
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    // GetProperty(i id, s name) -> v
    if (dbus_message_is_method_call(msg, MENU_IFACE, "GetProperty")) {
        int32_t id = 0;
        const char* name = nullptr;
        if (!dbus_message_get_args(msg, nullptr,
                                   DBUS_TYPE_INT32, &id,
                                   DBUS_TYPE_STRING, &name,
                                   DBUS_TYPE_INVALID)) {
            return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
        }

        auto items = buildMenuItems();
        const MenuItem* target = nullptr;
        for (const auto& item : items) {
            if (item.id == id) {
                target = &item;
                break;
            }
        }

        DBusMessage* reply = nullptr;
        if (target && name) {
            reply = dbus_message_new_method_return(msg);
            if (reply) {
                DBusMessageIter iter;
                dbus_message_iter_init_append(reply, &iter);
                std::string n = name;
                if (n == "label") {
                    appendVariantString(&iter, target->label.c_str());
                } else if (n == "enabled") {
                    appendVariantBool(&iter, target->enabled);
                } else if (n == "visible") {
                    appendVariantBool(&iter, target->visible);
                } else if (n == "type") {
                    appendVariantString(&iter, target->isSeparator ? "separator" : "standard");
                } else {
                    dbus_message_unref(reply);
                    reply = dbus_message_new_error(msg, DBUS_ERROR_UNKNOWN_PROPERTY, "Unknown menu property");
                }
            }
        } else {
            reply = dbus_message_new_error(msg, DBUS_ERROR_INVALID_ARGS, "Unknown menu item id");
        }

        if (reply) {
            dbus_connection_send(conn, reply, nullptr);
            dbus_message_unref(reply);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    auto dispatchClick = [this](int32_t id, const char* eventId) {
        if (!eventId || std::strcmp(eventId, "clicked") != 0) return;
        switch (id) {
            case MENU_ID_TOGGLE_WINDOW:
                m_actions.push(TrayAction::ToggleWindow);
                break;
            case MENU_ID_TOGGLE_DRIVER:
                m_actions.push(TrayAction::ToggleDriver);
                break;
            case MENU_ID_TOGGLE_SERVER:
                m_actions.push(TrayAction::ToggleServer);
                break;
            case MENU_ID_TOGGLE_ADB:
                m_actions.push(TrayAction::ToggleAdb);
                break;
            case MENU_ID_QUIT:
                m_actions.push(TrayAction::Quit);
                break;
            default:
                break;
        }
    };

    // Event(i id, s eventId, v data, u timestamp)
    if (dbus_message_is_method_call(msg, MENU_IFACE, "Event")) {
        DBusMessageIter inIter;
        int32_t id = 0;
        const char* eventId = nullptr;
        if (dbus_message_iter_init(msg, &inIter)) {
            if (dbus_message_iter_get_arg_type(&inIter) == DBUS_TYPE_INT32) {
                dbus_message_iter_get_basic(&inIter, &id);
                dbus_message_iter_next(&inIter);
            }
            if (dbus_message_iter_get_arg_type(&inIter) == DBUS_TYPE_STRING) {
                dbus_message_iter_get_basic(&inIter, &eventId);
            }
        }
        dispatchClick(id, eventId);

        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (reply) {
            dbus_connection_send(conn, reply, nullptr);
            dbus_message_unref(reply);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    // EventGroup(a(isvu) events) -> ai idErrors
    if (dbus_message_is_method_call(msg, MENU_IFACE, "EventGroup")) {
        DBusMessageIter inIter;
        if (dbus_message_iter_init(msg, &inIter) &&
            dbus_message_iter_get_arg_type(&inIter) == DBUS_TYPE_ARRAY) {
            DBusMessageIter arrIter;
            dbus_message_iter_recurse(&inIter, &arrIter);
            while (dbus_message_iter_get_arg_type(&arrIter) == DBUS_TYPE_STRUCT) {
                DBusMessageIter stIter;
                dbus_message_iter_recurse(&arrIter, &stIter);
                int32_t id = 0;
                const char* eventId = nullptr;
                if (dbus_message_iter_get_arg_type(&stIter) == DBUS_TYPE_INT32) {
                    dbus_message_iter_get_basic(&stIter, &id);
                    dbus_message_iter_next(&stIter);
                }
                if (dbus_message_iter_get_arg_type(&stIter) == DBUS_TYPE_STRING) {
                    dbus_message_iter_get_basic(&stIter, &eventId);
                }
                dispatchClick(id, eventId);
                dbus_message_iter_next(&arrIter);
            }
        }

        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (reply) {
            DBusMessageIter outIter, emptyArr;
            dbus_message_iter_init_append(reply, &outIter);
            dbus_message_iter_open_container(&outIter, DBUS_TYPE_ARRAY, "i", &emptyArr);
            dbus_message_iter_close_container(&outIter, &emptyArr);
            dbus_connection_send(conn, reply, nullptr);
            dbus_message_unref(reply);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    // AboutToShow(i id) -> b needUpdate
    if (dbus_message_is_method_call(msg, MENU_IFACE, "AboutToShow")) {
        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (reply) {
            dbus_bool_t needUpdate = FALSE;
            dbus_message_append_args(reply, DBUS_TYPE_BOOLEAN, &needUpdate, DBUS_TYPE_INVALID);
            dbus_connection_send(conn, reply, nullptr);
            dbus_message_unref(reply);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }

    // AboutToShowGroup(ai ids) -> (ai updatesNeeded, ai idErrors)
    if (dbus_message_is_method_call(msg, MENU_IFACE, "AboutToShowGroup")) {
        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (reply) {
            DBusMessageIter outIter, arr1, arr2;
            dbus_message_iter_init_append(reply, &outIter);
            dbus_message_iter_open_container(&outIter, DBUS_TYPE_ARRAY, "i", &arr1);
            dbus_message_iter_close_container(&outIter, &arr1);
            dbus_message_iter_open_container(&outIter, DBUS_TYPE_ARRAY, "i", &arr2);
            dbus_message_iter_close_container(&outIter, &arr2);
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
