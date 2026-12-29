// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#define _GNU_SOURCE
#include "tray.h"
#include "secure.h"

#include <string.h>
#include <unistd.h>

#define TRAY_MAX_ENTRIES 8
#define ITEM_PATH "/StatusNotifierItem"
#define MENU_PATH "/MenuBar"
#define SNI_IFACE "org.kde.StatusNotifierItem"
#define MENU_IFACE "com.canonical.dbusmenu"
#define WATCHER_NAME "org.kde.StatusNotifierWatcher"
#define WATCHER_PATH "/StatusNotifierWatcher"
#define WATCHER_IFACE "org.kde.StatusNotifierWatcher"
#define ICON_BRAND "io.github.abismalmx.Forclip"

enum {
    ID_ROOT = 0,
    ID_HEADER = 1,
    ID_SEP1 = 2,
    ID_PRIVACY = 3,
    ID_SEP2 = 6,
    ID_EMPTY = 7,
    ID_MORE = 9,
    ID_CLEAR = 20,
    ID_SETTINGS = 21,
    ID_QUIT = 22,
    ID_ENTRY_BASE = 100,
};

typedef struct {
    guint id;
    char *label;
    gboolean image;
    guint8 *icon_data;
    gsize icon_data_len;
} TrayEntry;

struct ForclipTray {
    gint refcount;
    gboolean closing;
    GDBusConnection *bus;
    GCancellable *cancellable;
    ForclipTrayCallbacks callbacks;
    gpointer user_data;
    guint sni_registration_id;
    guint menu_registration_id;
    guint owner_id;
    guint watcher_watch_id;
    char *bus_name;
    gboolean name_acquired;
    gboolean watcher_present;
    gboolean registered;
    gboolean register_pending;
    guint32 revision;
    gboolean privacy;
    guint total_count;
    GPtrArray *entries;
};

static const char sni_xml[] =
    "<node>"
    " <interface name='org.kde.StatusNotifierItem'>"
    "  <property name='Category' type='s' access='read'/>"
    "  <property name='Id' type='s' access='read'/>"
    "  <property name='Title' type='s' access='read'/>"
    "  <property name='Status' type='s' access='read'/>"
    "  <property name='WindowId' type='i' access='read'/>"
    "  <property name='IconThemePath' type='s' access='read'/>"
    "  <property name='Menu' type='o' access='read'/>"
    "  <property name='ItemIsMenu' type='b' access='read'/>"
    "  <property name='IconName' type='s' access='read'/>"
    "  <property name='IconPixmap' type='a(iiay)' access='read'/>"
    "  <property name='OverlayIconName' type='s' access='read'/>"
    "  <property name='OverlayIconPixmap' type='a(iiay)' access='read'/>"
    "  <property name='AttentionIconName' type='s' access='read'/>"
    "  <property name='AttentionIconPixmap' type='a(iiay)' access='read'/>"
    "  <property name='AttentionMovieName' type='s' access='read'/>"
    "  <property name='ToolTip' type='(sa(iiay)ss)' access='read'/>"
    "  <method name='ContextMenu'>"
    "   <arg type='i' direction='in'/><arg type='i' direction='in'/>"
    "  </method>"
    "  <method name='Activate'>"
    "   <arg type='i' direction='in'/><arg type='i' direction='in'/>"
    "  </method>"
    "  <method name='ProvideXdgActivationToken'>"
    "   <arg type='s' direction='in'/>"
    "  </method>"
    "  <method name='SecondaryActivate'>"
    "   <arg type='i' direction='in'/><arg type='i' direction='in'/>"
    "  </method>"
    "  <method name='XAyatanaSecondaryActivate'>"
    "   <arg type='u' direction='in'/>"
    "  </method>"
    "  <method name='Scroll'>"
    "   <arg type='i' direction='in'/><arg type='s' direction='in'/>"
    "  </method>"
    "  <signal name='NewTitle'/>"
    "  <signal name='NewIcon'/>"
    "  <signal name='NewAttentionIcon'/>"
    "  <signal name='NewOverlayIcon'/>"
    "  <signal name='NewToolTip'/>"
    "  <signal name='NewStatus'><arg type='s'/></signal>"
    "  <signal name='NewMenu'/>"
    " </interface>"
    "</node>";

static const char menu_xml[] =
    "<node>"
    " <interface name='com.canonical.dbusmenu'>"
    "  <property name='Version' type='u' access='read'/>"
    "  <property name='TextDirection' type='s' access='read'/>"
    "  <property name='Status' type='s' access='read'/>"
    "  <property name='IconThemePath' type='as' access='read'/>"
    "  <method name='GetLayout'>"
    "   <arg type='i' name='parentId' direction='in'/>"
    "   <arg type='i' name='recursionDepth' direction='in'/>"
    "   <arg type='as' name='propertyNames' direction='in'/>"
    "   <arg type='u' name='revision' direction='out'/>"
    "   <arg type='(ia{sv}av)' name='layout' direction='out'/>"
    "  </method>"
    "  <method name='GetGroupProperties'>"
    "   <arg type='ai' name='ids' direction='in'/>"
    "   <arg type='as' name='propertyNames' direction='in'/>"
    "   <arg type='a(ia{sv})' name='properties' direction='out'/>"
    "  </method>"
    "  <method name='GetProperty'>"
    "   <arg type='i' name='id' direction='in'/>"
    "   <arg type='s' name='name' direction='in'/>"
    "   <arg type='v' name='value' direction='out'/>"
    "  </method>"
    "  <method name='Event'>"
    "   <arg type='i' name='id' direction='in'/>"
    "   <arg type='s' name='eventId' direction='in'/>"
    "   <arg type='v' name='data' direction='in'/>"
    "   <arg type='u' name='timestamp' direction='in'/>"
    "  </method>"
    "  <method name='EventGroup'>"
    "   <arg type='a(isvu)' name='events' direction='in'/>"
    "   <arg type='ai' name='idErrors' direction='out'/>"
    "  </method>"
    "  <method name='AboutToShow'>"
    "   <arg type='i' name='id' direction='in'/>"
    "   <arg type='b' name='needUpdate' direction='out'/>"
    "  </method>"
    "  <method name='AboutToShowGroup'>"
    "   <arg type='ai' name='ids' direction='in'/>"
    "   <arg type='ai' name='updatesNeeded' direction='out'/>"
    "   <arg type='ai' name='idErrors' direction='out'/>"
    "  </method>"
    "  <signal name='ItemsPropertiesUpdated'>"
    "   <arg type='a(ia{sv})' name='updatedProps'/>"
    "   <arg type='a(ias)' name='removedProps'/>"
    "  </signal>"
    "  <signal name='LayoutUpdated'>"
    "   <arg type='u' name='revision'/>"
    "   <arg type='i' name='parent'/>"
    "  </signal>"
    "  <signal name='ItemActivationRequested'>"
    "   <arg type='i' name='id'/>"
    "   <arg type='u' name='timestamp'/>"
    "  </signal>"
    " </interface>"
    "</node>";

static void wipe_free_string(char *text)
{
    if (text == NULL)
        return;
    secure_wipe_memory(text, strlen(text));
    g_free(text);
}

static void tray_entry_free(gpointer data)
{
    TrayEntry *entry = data;
    if (entry == NULL)
        return;
    wipe_free_string(entry->label);
    if (entry->icon_data != NULL) {
        secure_wipe_memory(entry->icon_data, entry->icon_data_len);
        g_free(entry->icon_data);
    }
    secure_wipe_memory(entry, sizeof(*entry));
    g_free(entry);
}

static void tray_finalize(ForclipTray *tray)
{
    if (tray == NULL)
        return;
    if (tray->entries != NULL) {
        g_ptr_array_free(tray->entries, TRUE);
        tray->entries = NULL;
    }
    g_clear_object(&tray->bus);
    g_clear_object(&tray->cancellable);
    g_free(tray->bus_name);
    tray->bus_name = NULL;
    secure_wipe_memory(tray, sizeof(*tray));
    g_free(tray);
}

static ForclipTray *tray_ref(ForclipTray *tray)
{
    if (tray != NULL)
        g_atomic_int_inc(&tray->refcount);
    return tray;
}

static void tray_unref(ForclipTray *tray)
{
    if (tray == NULL)
        return;
    if (g_atomic_int_dec_and_test(&tray->refcount))
        tray_finalize(tray);
}

static void emit_layout_updated(ForclipTray *tray)
{
    if (tray->closing || tray->bus == NULL ||
        tray->menu_registration_id == 0)
        return;
    GError *error = NULL;
    g_dbus_connection_emit_signal(
        tray->bus, NULL, MENU_PATH, MENU_IFACE, "LayoutUpdated",
        g_variant_new("(ui)", (guint32)tray->revision, (gint32)0), &error);
    g_clear_error(&error);
}

static void emit_sni_signal(ForclipTray *tray, const char *signal_name)
{
    if (tray->closing || tray->bus == NULL ||
        tray->sni_registration_id == 0)
        return;
    GError *error = NULL;
    g_dbus_connection_emit_signal(
        tray->bus, NULL, ITEM_PATH, SNI_IFACE, signal_name, NULL, &error);
    g_clear_error(&error);
}

static void props_add(GVariantBuilder *builder, const char *name,
                      GVariant *value)
{
    g_variant_builder_add(builder, "{sv}", name, value);
}

static void props_standard_visible(GVariantBuilder *builder, const char *label,
                                   gboolean enabled, const char *icon_name,
                                   gboolean visible)
{
    props_add(builder, "label", g_variant_new_string(label != NULL ? label : ""));
    props_add(builder, "enabled", g_variant_new_boolean(enabled));
    props_add(builder, "visible", g_variant_new_boolean(visible));
    props_add(builder, "type", g_variant_new_string("standard"));
    if (icon_name != NULL && *icon_name != '\0')
        props_add(builder, "icon-name", g_variant_new_string(icon_name));
}

static void props_standard(GVariantBuilder *builder, const char *label,
                           gboolean enabled, const char *icon_name)
{
    props_standard_visible(builder, label, enabled, icon_name, TRUE);
}

static void props_hidden(GVariantBuilder *builder)
{
    props_standard_visible(builder, "", FALSE, NULL, FALSE);
}

static void props_separator(GVariantBuilder *builder)
{
    props_add(builder, "label", g_variant_new_string(""));
    props_add(builder, "enabled", g_variant_new_boolean(TRUE));
    props_add(builder, "visible", g_variant_new_boolean(TRUE));
    props_add(builder, "type", g_variant_new_string("separator"));
}

static gboolean fill_menu_item_props(ForclipTray *tray, gint32 id,
                                     GVariantBuilder *builder)
{
    if (id == ID_HEADER) {
        props_standard(builder, "Forclip · Historial del portapapeles",
                       TRUE, ICON_BRAND);
        return TRUE;
    }
    if (id == ID_SEP1 || id == ID_SEP2) {
        props_separator(builder);
        return TRUE;
    }
    if (id == ID_PRIVACY) {
        props_standard(builder, "Modo privacidad", TRUE, NULL);
        props_add(builder, "toggle-type", g_variant_new_string("checkmark"));
        props_add(builder, "toggle-state",
                  g_variant_new_int32(tray->privacy ? 1 : 0));
        return TRUE;
    }
    if (id == ID_EMPTY) {
        if (!tray->privacy && tray->entries->len > 0) {
            props_hidden(builder);
            return TRUE;
        }
        if (tray->privacy) {
            props_standard(builder, "Modo privacidad activo", FALSE,
                           "changes-prevent-symbolic");
        } else {
            props_standard(builder, "El historial está vacío", FALSE,
                           "edit-paste-symbolic");
        }
        return TRUE;
    }
    if (id == ID_MORE) {
        guint shown = MIN(tray->entries->len, TRAY_MAX_ENTRIES);
        if (tray->privacy || tray->total_count <= shown) {
            props_hidden(builder);
            return TRUE;
        }
        char *label = g_strdup_printf("… y %u más", tray->total_count - shown);
        props_standard(builder, label, FALSE, NULL);
        g_free(label);
        return TRUE;
    }
    if (id == ID_CLEAR) {
        props_standard(builder, "Borrar historial", TRUE, "user-trash-symbolic");
        return TRUE;
    }
    if (id == ID_SETTINGS) {
        props_standard(builder, "Ajustes…", TRUE,
                       "preferences-system-symbolic");
        return TRUE;
    }
    if (id == ID_QUIT) {
        props_standard(builder, "Salir", TRUE, "application-exit-symbolic");
        return TRUE;
    }
    if (id >= ID_ENTRY_BASE &&
        id < ID_ENTRY_BASE + TRAY_MAX_ENTRIES) {
        guint index = (guint)(id - ID_ENTRY_BASE);
        if (tray->privacy || index >= tray->entries->len) {
            props_hidden(builder);
            return TRUE;
        }
        TrayEntry *entry = g_ptr_array_index(tray->entries, index);
        const char *label = entry->label;
        if (label == NULL || *label == '\0')
            label = entry->image ? "Imagen copiada" : "Texto copiado";
        if (entry->image && entry->icon_data != NULL &&
            entry->icon_data_len > 0) {
            props_standard_visible(builder, label, TRUE, NULL, TRUE);
            props_add(builder, "icon-name", g_variant_new_string(""));
            props_add(builder, "icon-data",
                      g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE,
                                                entry->icon_data,
                                                entry->icon_data_len, 1));
        } else {
            const char *icon = entry->image
                ? "image-x-generic-symbolic" : "edit-paste-symbolic";
            props_standard(builder, label, TRUE, icon);
        }
        return TRUE;
    }
    return FALSE;
}

static GVariant *empty_children(void)
{
    return g_variant_new_array(G_VARIANT_TYPE_VARIANT, NULL, 0);
}

static GVariant *build_item_layout(ForclipTray *tray, gint32 id,
                                   gboolean include_children,
                                   gint depth)
{
    (void)include_children;
    (void)depth;
    GVariantBuilder props;
    g_variant_builder_init(&props, G_VARIANT_TYPE("a{sv}"));
    if (!fill_menu_item_props(tray, id, &props))
        return NULL;
    GVariant *children = empty_children();
    return g_variant_new("(i@a{sv}@av)", id,
                         g_variant_builder_end(&props), children);
}

static void append_id(GArray *ids, gint32 id)
{
    g_array_append_val(ids, id);
}

static GArray *menu_child_ids(ForclipTray *tray)
{
    (void)tray;
    GArray *ids = g_array_new(FALSE, FALSE, sizeof(gint32));
    append_id(ids, ID_HEADER);
    append_id(ids, ID_SEP1);
    append_id(ids, ID_PRIVACY);
    for (gint32 i = 0; i < TRAY_MAX_ENTRIES; i++)
        append_id(ids, ID_ENTRY_BASE + i);
    append_id(ids, ID_EMPTY);
    append_id(ids, ID_MORE);
    append_id(ids, ID_SEP2);
    append_id(ids, ID_CLEAR);
    append_id(ids, ID_SETTINGS);
    append_id(ids, ID_QUIT);
    return ids;
}

static GVariant *build_root_layout(ForclipTray *tray, gint depth)
{
    GVariantBuilder root_props;
    g_variant_builder_init(&root_props, G_VARIANT_TYPE("a{sv}"));

    GVariantBuilder children;
    g_variant_builder_init(&children, G_VARIANT_TYPE("av"));
    if (depth != 0) {
        GArray *ids = menu_child_ids(tray);
        for (guint i = 0; i < ids->len; i++) {
            gint32 id = g_array_index(ids, gint32, i);
            GVariant *layout = build_item_layout(tray, id, FALSE, 0);
            if (layout != NULL)
                g_variant_builder_add_value(&children,
                                            g_variant_new_variant(layout));
        }
        g_array_free(ids, TRUE);
    }
    GVariant *children_variant = g_variant_builder_end(&children);
    return g_variant_new("(i@a{sv}@av)", (gint32)ID_ROOT,
                         g_variant_builder_end(&root_props),
                         children_variant);
}

static void menu_method_call(GDBusConnection *connection,
                             const gchar *sender,
                             const gchar *object_path,
                             const gchar *interface_name,
                             const gchar *method_name,
                             GVariant *parameters,
                             GDBusMethodInvocation *invocation,
                             gpointer user_data);
static GVariant *menu_get_property(GDBusConnection *connection,
                                   const gchar *sender,
                                   const gchar *object_path,
                                   const gchar *interface_name,
                                   const gchar *property_name,
                                   GError **error, gpointer user_data);

static void sni_method_call(GDBusConnection *connection,
                            const gchar *sender,
                            const gchar *object_path,
                            const gchar *interface_name,
                            const gchar *method_name,
                            GVariant *parameters,
                            GDBusMethodInvocation *invocation,
                            gpointer user_data);
static GVariant *sni_get_property(GDBusConnection *connection,
                                  const gchar *sender,
                                  const gchar *object_path,
                                  const gchar *interface_name,
                                  const gchar *property_name,
                                  GError **error, gpointer user_data);

static const GDBusInterfaceVTable sni_vtable = {
    .method_call = sni_method_call,
    .get_property = sni_get_property,
    .set_property = NULL,
};

static const GDBusInterfaceVTable menu_vtable = {
    .method_call = menu_method_call,
    .get_property = menu_get_property,
    .set_property = NULL,
};

static GVariant *menu_property_value(ForclipTray *tray,
                                     const gchar *property_name)
{
    (void)tray;
    if (g_strcmp0(property_name, "Version") == 0)
        return g_variant_new_uint32(3);
    if (g_strcmp0(property_name, "TextDirection") == 0)
        return g_variant_new_string("ltr");
    if (g_strcmp0(property_name, "Status") == 0)
        return g_variant_new_string("normal");
    if (g_strcmp0(property_name, "IconThemePath") == 0)
        return g_variant_new_array(G_VARIANT_TYPE_STRING, NULL, 0);
    return NULL;
}

static GVariant *menu_get_property(GDBusConnection *connection,
                                   const gchar *sender,
                                   const gchar *object_path,
                                   const gchar *interface_name,
                                   const gchar *property_name,
                                   GError **error, gpointer user_data)
{
    (void)connection; (void)sender; (void)object_path; (void)interface_name;
    (void)error;
    return menu_property_value(user_data, property_name);
}

static GVariant *empty_pixmaps(void)
{
    return g_variant_new_array(G_VARIANT_TYPE("(iiay)"), NULL, 0);
}

static char *tooltip_description(ForclipTray *tray)
{
    if (tray->privacy)
        return g_strdup("Modo privacidad activo");
    if (tray->total_count == 0)
        return g_strdup("Historial del portapapeles vacío");
    if (tray->total_count == 1)
        return g_strdup("1 elemento en memoria");
    return g_strdup_printf("%u elementos en memoria", tray->total_count);
}

static GVariant *sni_get_property(GDBusConnection *connection,
                                  const gchar *sender,
                                  const gchar *object_path,
                                  const gchar *interface_name,
                                  const gchar *property_name,
                                  GError **error, gpointer user_data)
{
    (void)connection; (void)sender; (void)object_path; (void)interface_name;
    (void)error;
    ForclipTray *tray = user_data;
    if (g_strcmp0(property_name, "Category") == 0)
        return g_variant_new_string("ApplicationStatus");
    if (g_strcmp0(property_name, "Id") == 0)
        return g_variant_new_string("forclip");
    if (g_strcmp0(property_name, "Title") == 0)
        return g_variant_new_string("Forclip");
    if (g_strcmp0(property_name, "Status") == 0)
        return g_variant_new_string("Active");
    if (g_strcmp0(property_name, "WindowId") == 0)
        return g_variant_new_int32(0);
    if (g_strcmp0(property_name, "IconThemePath") == 0)
        return g_variant_new_string("");
    if (g_strcmp0(property_name, "Menu") == 0)
        return g_variant_new_object_path(MENU_PATH);
    if (g_strcmp0(property_name, "ItemIsMenu") == 0)
        return g_variant_new_boolean(FALSE);
    if (g_strcmp0(property_name, "IconName") == 0)
        return g_variant_new_string(ICON_BRAND);
    if (g_strcmp0(property_name, "IconPixmap") == 0 ||
        g_strcmp0(property_name, "OverlayIconPixmap") == 0 ||
        g_strcmp0(property_name, "AttentionIconPixmap") == 0)
        return empty_pixmaps();
    if (g_strcmp0(property_name, "OverlayIconName") == 0 ||
        g_strcmp0(property_name, "AttentionIconName") == 0 ||
        g_strcmp0(property_name, "AttentionMovieName") == 0)
        return g_variant_new_string("");
    if (g_strcmp0(property_name, "ToolTip") == 0) {
        char *description = tooltip_description(tray);
        GVariant *pixmaps = empty_pixmaps();
        GVariant *value = g_variant_new("(s@a(iiay)ss)", ICON_BRAND,
                                        pixmaps, "Forclip", description);
        g_free(description);
        return value;
    }
    return NULL;
}

static void tray_handle_event(ForclipTray *tray, gint32 id,
                              const char *event_id)
{
    if (tray->closing || g_strcmp0(event_id, "clicked") != 0)
        return;
    if (id >= ID_ENTRY_BASE &&
        id < ID_ENTRY_BASE + (gint32)tray->entries->len) {
        guint index = (guint)(id - ID_ENTRY_BASE);
        TrayEntry *entry = g_ptr_array_index(tray->entries, index);
        if (tray->callbacks.restore_entry != NULL)
            tray->callbacks.restore_entry(entry->id, tray->user_data);
        return;
    }
    switch (id) {
    case ID_HEADER:
        if (tray->callbacks.open_window != NULL)
            tray->callbacks.open_window(tray->user_data);
        break;
    case ID_PRIVACY:
        if (tray->callbacks.set_privacy != NULL)
            tray->callbacks.set_privacy(!tray->privacy, tray->user_data);
        break;
    case ID_CLEAR:
        if (tray->callbacks.clear_history != NULL)
            tray->callbacks.clear_history(tray->user_data);
        break;
    case ID_SETTINGS:
        if (tray->callbacks.open_settings != NULL)
            tray->callbacks.open_settings(tray->user_data);
        break;
    case ID_QUIT:
        if (tray->callbacks.quit != NULL)
            tray->callbacks.quit(tray->user_data);
        break;
    default:
        break;
    }
}

static gboolean tray_sender_is_host(ForclipTray *tray, const char *sender)
{
    if (tray == NULL || tray->bus == NULL || sender == NULL ||
        sender[0] == '\0')
        return FALSE;

    g_autoptr(GVariant) reply = g_dbus_connection_call_sync(
        tray->bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
        "org.freedesktop.DBus", "GetNameOwner",
        g_variant_new("(s)", "org.gnome.Shell"), G_VARIANT_TYPE("(s)"),
        G_DBUS_CALL_FLAGS_NONE, 500, NULL, NULL);
    if (reply == NULL)
        return FALSE;

    const char *owner = NULL;
    g_variant_get(reply, "(&s)", &owner);
    return g_strcmp0(owner, sender) == 0;
}

static void menu_method_call(GDBusConnection *connection,
                             const gchar *sender,
                             const gchar *object_path,
                             const gchar *interface_name,
                             const gchar *method_name,
                             GVariant *parameters,
                             GDBusMethodInvocation *invocation,
                             gpointer user_data)
{
    (void)connection; (void)object_path; (void)interface_name;
    ForclipTray *tray = user_data;
    if (!tray_sender_is_host(tray, sender)) {
        g_dbus_method_invocation_return_dbus_error(
            invocation, "org.freedesktop.DBus.Error.AccessDenied",
            "Solo el anfitrión de la bandeja de GNOME Shell puede usar este menú.");
        return;
    }

    if (g_strcmp0(method_name, "GetLayout") == 0) {
        gint32 parent_id = 0;
        gint32 depth = -1;
        GVariant *names = NULL;
        g_variant_get(parameters, "(ii@as)", &parent_id, &depth, &names);
        if (names != NULL)
            g_variant_unref(names);

        GVariant *layout = NULL;
        if (parent_id == ID_ROOT) {
            layout = build_root_layout(tray, depth);
        } else {
            layout = build_item_layout(tray, parent_id, FALSE, 0);
        }
        if (layout == NULL) {
            GVariantBuilder props;
            g_variant_builder_init(&props, G_VARIANT_TYPE("a{sv}"));
            props_standard(&props, "", FALSE, NULL);
            layout = g_variant_new("(i@a{sv}@av)", parent_id,
                                   g_variant_builder_end(&props),
                                   empty_children());
        }
        g_dbus_method_invocation_return_value(
            invocation, g_variant_new("(u@(ia{sv}av))",
                                      (guint32)tray->revision, layout));
        return;
    }

    if (g_strcmp0(method_name, "GetGroupProperties") == 0) {
        GVariant *ids = g_variant_get_child_value(parameters, 0);
        gsize n_ids = g_variant_n_children(ids);
        GVariantBuilder out;
        g_variant_builder_init(&out, G_VARIANT_TYPE("a(ia{sv})"));
        for (gsize i = 0; i < n_ids; i++) {
            gint32 id = 0;
            g_variant_get_child(ids, i, "i", &id);
            GVariantBuilder props;
            g_variant_builder_init(&props, G_VARIANT_TYPE("a{sv}"));
            if (fill_menu_item_props(tray, id, &props)) {
                g_variant_builder_add(&out, "(i@a{sv})", id,
                                      g_variant_builder_end(&props));
            } else {
                g_variant_builder_clear(&props);
            }
        }
        g_variant_unref(ids);
        g_dbus_method_invocation_return_value(
            invocation, g_variant_new("(@a(ia{sv}))",
                                      g_variant_builder_end(&out)));
        return;
    }

    if (g_strcmp0(method_name, "GetProperty") == 0) {
        gint32 id = 0;
        const char *name = NULL;
        g_variant_get(parameters, "(i&s)", &id, &name);
        GVariantBuilder props;
        g_variant_builder_init(&props, G_VARIANT_TYPE("a{sv}"));
        if (!fill_menu_item_props(tray, id, &props)) {
            g_variant_builder_clear(&props);
            g_dbus_method_invocation_return_dbus_error(
                invocation, "org.freedesktop.DBus.Error.InvalidArgs",
                "Propiedad desconocida");
            return;
        }
        GVariant *dict = g_variant_builder_end(&props);
        GVariant *value = g_variant_lookup_value(dict, name, NULL);
        g_variant_unref(dict);
        if (value == NULL) {
            g_dbus_method_invocation_return_dbus_error(
                invocation, "org.freedesktop.DBus.Error.InvalidArgs",
                "Propiedad desconocida");
            return;
        }
        g_dbus_method_invocation_return_value(
            invocation, g_variant_new("(v)", value));
        g_variant_unref(value);
        return;
    }

    if (g_strcmp0(method_name, "Event") == 0) {
        gint32 id = 0;
        const char *event_id = NULL;
        GVariant *data = NULL;
        guint32 timestamp = 0;
        g_variant_get(parameters, "(i&s@vu)", &id, &event_id, &data,
                      &timestamp);
        if (data != NULL)
            g_variant_unref(data);
        tray_handle_event(tray, id, event_id);
        g_dbus_method_invocation_return_value(invocation, NULL);
        return;
    }

    if (g_strcmp0(method_name, "EventGroup") == 0) {
        g_dbus_method_invocation_return_value(
            invocation,
            g_variant_new("(@ai)",
                          g_variant_new_array(G_VARIANT_TYPE("i"), NULL, 0)));
        return;
    }

    if (g_strcmp0(method_name, "AboutToShow") == 0) {
        g_dbus_method_invocation_return_value(invocation,
                                              g_variant_new("(b)", FALSE));
        return;
    }

    if (g_strcmp0(method_name, "AboutToShowGroup") == 0) {
        GVariant *empty1 = g_variant_new_array(G_VARIANT_TYPE("i"), NULL, 0);
        GVariant *empty2 = g_variant_new_array(G_VARIANT_TYPE("i"), NULL, 0);
        g_dbus_method_invocation_return_value(
            invocation, g_variant_new("(@ai@ai)", empty1, empty2));
        return;
    }

    g_dbus_method_invocation_return_dbus_error(
        invocation, "org.freedesktop.DBus.Error.UnknownMethod",
        "Método desconocido");
}

static void sni_method_call(GDBusConnection *connection,
                            const gchar *sender,
                            const gchar *object_path,
                            const gchar *interface_name,
                            const gchar *method_name,
                            GVariant *parameters,
                            GDBusMethodInvocation *invocation,
                            gpointer user_data)
{
    (void)connection; (void)object_path; (void)interface_name;
    (void)parameters;
    ForclipTray *tray = user_data;
    if (tray->closing) {
        g_dbus_method_invocation_return_dbus_error(
            invocation, "org.freedesktop.DBus.Error.Failed",
            "Aplicación cerrándose");
        return;
    }
    if (!tray_sender_is_host(tray, sender)) {
        g_dbus_method_invocation_return_dbus_error(
            invocation, "org.freedesktop.DBus.Error.AccessDenied",
            "Solo el anfitrión de la bandeja de GNOME Shell puede usar este icono.");
        return;
    }

    if (g_strcmp0(method_name, "Activate") == 0 ||
        g_strcmp0(method_name, "SecondaryActivate") == 0 ||
        g_strcmp0(method_name, "XAyatanaSecondaryActivate") == 0) {
        if (tray->callbacks.open_window != NULL)
            tray->callbacks.open_window(tray->user_data);
        g_dbus_method_invocation_return_value(invocation, NULL);
        return;
    }
    if (g_strcmp0(method_name, "ContextMenu") == 0 ||
        g_strcmp0(method_name, "Scroll") == 0 ||
        g_strcmp0(method_name, "ProvideXdgActivationToken") == 0) {
        g_dbus_method_invocation_return_value(invocation, NULL);
        return;
    }
    g_dbus_method_invocation_return_dbus_error(
        invocation, "org.freedesktop.DBus.Error.UnknownMethod",
        "Método desconocido");
}

static void on_register_done(GObject *source_object, GAsyncResult *result,
                             gpointer user_data)
{
    ForclipTray *tray = user_data;
    GError *error = NULL;
    GVariant *reply = g_dbus_connection_call_finish(
        G_DBUS_CONNECTION(source_object), result, &error);
    if (reply != NULL)
        g_variant_unref(reply);
    if (error == NULL && !tray->closing) {
        tray->registered = TRUE;
    } else if (!tray->closing &&
               !g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
        /* El watcher puede no estar listo; se reintentará al aparecer. */
    }
    g_clear_error(&error);
    tray->register_pending = FALSE;
    tray_unref(tray);
}

static void tray_maybe_register(ForclipTray *tray)
{
    if (tray->closing || tray->bus == NULL || tray->name_acquired != TRUE ||
        tray->watcher_present != TRUE || tray->registered ||
        tray->register_pending || tray->bus_name == NULL)
        return;
    tray->register_pending = TRUE;
    g_dbus_connection_call(
        tray->bus, WATCHER_NAME, WATCHER_PATH, WATCHER_IFACE,
        "RegisterStatusNotifierItem",
        g_variant_new("(s)", tray->bus_name), NULL, G_DBUS_CALL_FLAGS_NONE,
        5000, tray->cancellable, on_register_done, tray_ref(tray));
}

static void on_watcher_appeared(GDBusConnection *connection,
                                const gchar *name, const gchar *name_owner,
                                gpointer user_data)
{
    (void)connection; (void)name; (void)name_owner;
    ForclipTray *tray = user_data;
    if (tray->closing)
        return;
    tray->watcher_present = TRUE;
    tray->registered = FALSE;
    tray_maybe_register(tray);
}

static void on_watcher_vanished(GDBusConnection *connection,
                                const gchar *name, gpointer user_data)
{
    (void)connection; (void)name;
    ForclipTray *tray = user_data;
    if (tray->closing)
        return;
    tray->watcher_present = FALSE;
    tray->registered = FALSE;
}

static void on_name_acquired(GDBusConnection *connection,
                             const gchar *name, gpointer user_data)
{
    (void)connection; (void)name;
    ForclipTray *tray = user_data;
    if (tray->closing)
        return;
    tray->name_acquired = TRUE;
    tray_maybe_register(tray);
}

static void on_name_lost(GDBusConnection *connection, const gchar *name,
                         gpointer user_data)
{
    (void)connection; (void)name;
    ForclipTray *tray = user_data;
    tray->name_acquired = FALSE;
    tray->registered = FALSE;
}

static char *escape_label(const char *label)
{
    GString *out = g_string_new(NULL);
    const char *text = label != NULL ? label : "";
    for (const char *p = text; *p != '\0'; p++) {
        if (*p == '_')
            g_string_append_c(out, '_');
        if (*p == '\n' || *p == '\r' || *p == '\t')
            g_string_append_c(out, ' ');
        else
            g_string_append_c(out, *p);
    }
    return g_string_free(out, FALSE);
}

ForclipTray *forclip_tray_new(GDBusConnection *bus,
                              const ForclipTrayCallbacks *callbacks,
                              gpointer user_data)
{
    if (bus == NULL || callbacks == NULL)
        return NULL;

    ForclipTray *tray = g_new0(ForclipTray, 1);
    tray->refcount = 1;
    tray->bus = g_object_ref(bus);
    tray->cancellable = g_cancellable_new();
    tray->callbacks = *callbacks;
    tray->user_data = user_data;
    tray->entries = g_ptr_array_new_with_free_func(tray_entry_free);
    tray->revision = 1;

    GError *error = NULL;
    GDBusNodeInfo *sni_node =
        g_dbus_node_info_new_for_xml(sni_xml, &error);
    if (sni_node == NULL) {
        g_clear_error(&error);
        forclip_tray_free(tray);
        return NULL;
    }
    tray->sni_registration_id = g_dbus_connection_register_object(
        bus, ITEM_PATH, sni_node->interfaces[0], &sni_vtable, tray,
        NULL, &error);
    g_dbus_node_info_unref(sni_node);
    if (tray->sni_registration_id == 0) {
        g_clear_error(&error);
        forclip_tray_free(tray);
        return NULL;
    }

    GDBusNodeInfo *menu_node =
        g_dbus_node_info_new_for_xml(menu_xml, &error);
    if (menu_node == NULL) {
        g_clear_error(&error);
        forclip_tray_free(tray);
        return NULL;
    }
    tray->menu_registration_id = g_dbus_connection_register_object(
        bus, MENU_PATH, menu_node->interfaces[0], &menu_vtable, tray,
        NULL, &error);
    g_dbus_node_info_unref(menu_node);
    if (tray->menu_registration_id == 0) {
        g_clear_error(&error);
        forclip_tray_free(tray);
        return NULL;
    }

    tray->bus_name = g_strdup_printf("org.kde.StatusNotifierItem-%u-1",
                                     (guint)getpid());
    tray->owner_id = g_bus_own_name_on_connection(
        bus, tray->bus_name, G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE,
        on_name_acquired, on_name_lost, tray, NULL);
    tray->watcher_watch_id = g_bus_watch_name_on_connection(
        bus, WATCHER_NAME, G_BUS_NAME_WATCHER_FLAGS_NONE,
        on_watcher_appeared, on_watcher_vanished, tray, NULL);
    return tray;
}

void forclip_tray_update(ForclipTray *tray, gboolean privacy_mode,
                         gboolean window_visible,
                         const ForclipTrayEntry *entries, guint n_entries,
                         guint total_count)
{
    (void)window_visible;
    if (tray == NULL || tray->closing)
        return;
    tray->privacy = privacy_mode;
    tray->total_count = total_count;

    if (tray->entries->len > 0)
        g_ptr_array_set_size(tray->entries, 0);

    if (!privacy_mode && entries != NULL) {
        guint limit = MIN(n_entries, TRAY_MAX_ENTRIES);
        for (guint i = 0; i < limit; i++) {
            TrayEntry *entry = g_new0(TrayEntry, 1);
            entry->id = entries[i].id;
            entry->image = entries[i].image;
            entry->label = escape_label(entries[i].label);
            if (entries[i].icon_data != NULL && entries[i].icon_data_len > 0) {
                entry->icon_data = g_memdup2(entries[i].icon_data,
                                             entries[i].icon_data_len);
                entry->icon_data_len = entry->icon_data != NULL
                    ? entries[i].icon_data_len : 0;
            }
            g_ptr_array_add(tray->entries, entry);
        }
    }

    tray->revision++;
    if (tray->revision == 0)
        tray->revision = 1;
    emit_layout_updated(tray);
    emit_sni_signal(tray, "NewToolTip");
}

void forclip_tray_free(ForclipTray *tray)
{
    if (tray == NULL)
        return;
    if (tray->closing) {
        tray_unref(tray);
        return;
    }
    tray->closing = TRUE;
    if (tray->bus != NULL) {
        if (tray->sni_registration_id != 0) {
            g_dbus_connection_unregister_object(
                tray->bus, tray->sni_registration_id);
            tray->sni_registration_id = 0;
        }
        if (tray->menu_registration_id != 0) {
            g_dbus_connection_unregister_object(
                tray->bus, tray->menu_registration_id);
            tray->menu_registration_id = 0;
        }
    }
    if (tray->owner_id != 0) {
        g_bus_unown_name(tray->owner_id);
        tray->owner_id = 0;
    }
    if (tray->watcher_watch_id != 0) {
        g_bus_unwatch_name(tray->watcher_watch_id);
        tray->watcher_watch_id = 0;
    }
    if (tray->cancellable != NULL)
        g_cancellable_cancel(tray->cancellable);
    tray_unref(tray);
}
