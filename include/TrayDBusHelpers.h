#ifndef TRAY_DBUS_HELPERS_H
#define TRAY_DBUS_HELPERS_H

#ifdef __linux__

#include <dbus/dbus.h>
#include <cstdint>

namespace tray_dbus {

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

inline const char* sniIntrospectXml() {
    return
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
}

inline const char* menuIntrospectXml() {
    return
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
}

inline void appendVariantString(DBusMessageIter* iter, const char* value) {
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "s", &var);
    dbus_message_iter_append_basic(&var, DBUS_TYPE_STRING, &value);
    dbus_message_iter_close_container(iter, &var);
}

inline void appendVariantObjectPath(DBusMessageIter* iter, const char* value) {
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "o", &var);
    dbus_message_iter_append_basic(&var, DBUS_TYPE_OBJECT_PATH, &value);
    dbus_message_iter_close_container(iter, &var);
}

inline void appendVariantUint32(DBusMessageIter* iter, uint32_t value) {
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "u", &var);
    dbus_message_iter_append_basic(&var, DBUS_TYPE_UINT32, &value);
    dbus_message_iter_close_container(iter, &var);
}

inline void appendVariantBool(DBusMessageIter* iter, bool value) {
    dbus_bool_t b = value ? TRUE : FALSE;
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "b", &var);
    dbus_message_iter_append_basic(&var, DBUS_TYPE_BOOLEAN, &b);
    dbus_message_iter_close_container(iter, &var);
}

inline void appendDictEntryString(DBusMessageIter* dictIter, const char* key, const char* value) {
    DBusMessageIter entry;
    dbus_message_iter_open_container(dictIter, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    appendVariantString(&entry, value);
    dbus_message_iter_close_container(dictIter, &entry);
}

inline void appendDictEntryBool(DBusMessageIter* dictIter, const char* key, bool value) {
    DBusMessageIter entry;
    dbus_message_iter_open_container(dictIter, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    appendVariantBool(&entry, value);
    dbus_message_iter_close_container(dictIter, &entry);
}

inline void appendDictEntryUint32(DBusMessageIter* dictIter, const char* key, uint32_t value) {
    DBusMessageIter entry;
    dbus_message_iter_open_container(dictIter, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    appendVariantUint32(&entry, value);
    dbus_message_iter_close_container(dictIter, &entry);
}

inline void appendDictEntryObjectPath(DBusMessageIter* dictIter, const char* key, const char* value) {
    DBusMessageIter entry;
    dbus_message_iter_open_container(dictIter, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    appendVariantObjectPath(&entry, value);
    dbus_message_iter_close_container(dictIter, &entry);
}

inline void appendEmptyStringArrayVariant(DBusMessageIter* iter) {
    DBusMessageIter var, arr;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "as", &var);
    dbus_message_iter_open_container(&var, DBUS_TYPE_ARRAY, "s", &arr);
    dbus_message_iter_close_container(&var, &arr);
    dbus_message_iter_close_container(iter, &var);
}

inline void appendEmptyPixmapArray(DBusMessageIter* iter) {
    DBusMessageIter arr;
    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY, "(iiay)", &arr);
    dbus_message_iter_close_container(iter, &arr);
}

inline void appendEmptyPixmapArrayVariant(DBusMessageIter* iter) {
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "a(iiay)", &var);
    appendEmptyPixmapArray(&var);
    dbus_message_iter_close_container(iter, &var);
}

template <typename PixmapVec>
inline void appendPixmapArray(DBusMessageIter* iter, const PixmapVec& pixmaps) {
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
inline void appendPixmapArrayVariant(DBusMessageIter* iter, const PixmapVec& pixmaps) {
    DBusMessageIter var;
    dbus_message_iter_open_container(iter, DBUS_TYPE_VARIANT, "a(iiay)", &var);
    appendPixmapArray(&var, pixmaps);
    dbus_message_iter_close_container(iter, &var);
}

inline void appendToolTipVariant(DBusMessageIter* iter, const char* title, const char* description) {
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

} // namespace tray_dbus

#endif // __linux__

#endif // TRAY_DBUS_HELPERS_H
