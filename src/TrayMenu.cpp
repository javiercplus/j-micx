#include "TrayManager.h"

#ifdef __linux__

#include "TrayDBusHelpers.h"
#include <algorithm>
#include <cstring>

using namespace tray_dbus;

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

int TrayManager::handleMenuMessage(DBusConnection* conn, DBusMessage* msg) {
    // Introspect
    if (dbus_message_is_method_call(msg, INTROSPECT_IFACE, "Introspect")) {
        DBusMessage* reply = dbus_message_new_method_return(msg);
        if (reply) {
            const char* xml = menuIntrospectXml();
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
            case MENU_ID_TOGGLE_WINDOW: m_actions.push(TrayAction::ToggleWindow); break;
            case MENU_ID_TOGGLE_DRIVER: m_actions.push(TrayAction::ToggleDriver); break;
            case MENU_ID_TOGGLE_SERVER: m_actions.push(TrayAction::ToggleServer); break;
            case MENU_ID_TOGGLE_ADB:    m_actions.push(TrayAction::ToggleAdb); break;
            case MENU_ID_QUIT:          m_actions.push(TrayAction::Quit); break;
            default: break;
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

#endif // __linux__
