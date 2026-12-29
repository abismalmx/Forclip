// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#define _GNU_SOURCE

#include <adwaita.h>
#include <gdk/wayland/gdkwayland.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <glib-unix.h>
#include <errno.h>
#include <gtk/gtk.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#include "autocomplete.h"
#include "history.h"
#include "secure.h"
#include "settings.h"
#include "tray.h"
#include "util.h"

#define APP_ID "io.github.abismalmx.Forclip"
#define APP_VERSION "1.1.1"

#define MAX_TEXT_BYTES (1024u * 1024u)
#define MAX_IMAGE_BYTES (4u * 1024u * 1024u)
#define MAX_HISTORY_BYTES (64ull * 1024ull * 1024ull)
#define MAX_IMAGE_PIXELS (16u * 1024u * 1024u)
#define MAX_IMAGE_DIMENSION 32768u
#define DEFAULT_RETENTION_VALUE FORCLIP_SETTINGS_DEFAULT_RETENTION_VALUE
#define DEFAULT_RETENTION_UNIT FORCLIP_SETTINGS_DEFAULT_RETENTION_UNIT
#define DEFAULT_MAX_ITEMS FORCLIP_SETTINGS_DEFAULT_MAX_ITEMS
#define MAX_ITEMS FORCLIP_SETTINGS_MAX_ITEMS
#define THUMBNAIL_SIZE 64
#define PREVIEW_MAX_CHARS 120
#define TRAY_PREVIEW_MAX 8
#define READ_CHUNK 16384u
#define DEFAULT_PRIVACY_SECONDS FORCLIP_SETTINGS_DEFAULT_PRIVACY_SECONDS
#define DEFAULT_AUTOCOMPLETE_SECONDS FORCLIP_SETTINGS_DEFAULT_AUTOCOMPLETE_SECONDS
#define MIN_PRIVACY_SECONDS FORCLIP_SETTINGS_MIN_SECONDS
#define MAX_PRIVACY_SECONDS FORCLIP_SETTINGS_MAX_SECONDS
#define PRIVACY_BUS APP_ID ".Privacy"
#define PRIVACY_PATH "/io/github/abismalmx/Forclip/Privacy"
#define CLIPBOARD_PATH "/io/github/abismalmx/Forclip/Clipboard"
#define CLIPBOARD_IFACE APP_ID ".Clipboard"
#define EXTENSION_UUID "forclip@abismalmx.github"

typedef struct ForclipApp ForclipApp;
typedef struct CaptureCtx CaptureCtx;

struct CaptureCtx {
    ForclipApp *app;
    ForclipEntryType type;
    char *mime;
    GCancellable *cancellable;
    GInputStream *stream;
    SecureBuf *buf;
    SecureBuf *chunk;
    gboolean user_initiated;
    gboolean cancelled;
};

struct ForclipApp {
    AdwApplication *application;
    GtkWidget *window;

    GtkWidget *list_box;
    GtkWidget *history_stack;
    GtkWidget *privacy_banner;
    GtkWidget *capture_button;
    GtkLabel *status_label;
    GtkLabel *count_label;
    GtkLabel *limits_label;
    GtkLabel *retention_chip_label;
    GtkLabel *privacy_button_label;
    GtkLabel *empty_title_label;
    GtkLabel *empty_subtitle_label;
    GtkToggleButton *privacy_button;

    GtkWidget *settings_window;
    AdwSpinRow *retention_spin;
    AdwComboRow *unit_combo;
    AdwSpinRow *max_items_spin;
    AdwSwitchRow *privacy_switch;
    AdwSwitchRow *lock_switch;

    GdkClipboard *clipboard;
    gulong clipboard_changed_id;
    gulong window_active_id;
    gulong window_visible_id;

    History *history;
    gboolean privacy_mode;
    gboolean shell_privacy_active;
    gboolean clear_on_lock;
    gboolean syncing;
    gboolean shutting_down;
    guint owned_entry_id;
    guint prune_id;
    guint capture_source_id;
    guint privacy_clear_id;
    guint privacy_watch;
    guint privacy_seconds;
    gint64 private_copy_at;
    SecureBuf *autocomplete_copy;
    guint autocomplete_seconds;
    gint64 autocomplete_copied_at;
    gint64 autocomplete_expires_at;
    guint autocomplete_timer;
    guint autocomplete_sub;
    guint shell_pid;
    gboolean screen_locked;
    gboolean capture_source_user;
    CaptureCtx *capture;

    guint retention_value;
    ForclipRetentionUnit retention_unit;
    guint max_items;

    ForclipTray *tray;
    GDBusConnection *session_bus;
    guint screen_saver_sub;
    guint session_over_sub;
    guint clipboard_registration_id;
    GHashTable *tray_icons;
    gboolean extension_available;

    GSettings *interface_settings;
    gulong interface_settings_changed_id;
};

static const char forclip_css[] =
    "@define-color fc_teal #0F766E;\n"
    "@define-color fc_teal_soft #14B8A6;\n"
    "@define-color fc_teal_dark #0B5F59;\n"
    "@define-color fc_amber #D97706;\n"
    "@define-color fc_amber_soft #F59E0B;\n"
    "window.forclip-window {\n"
    "  background-color: @window_bg_color;\n"
    "  background-image: linear-gradient(155deg, alpha(@fc_teal, 0.14), alpha(@window_bg_color, 0) 48%),\n"
    "                    linear-gradient(25deg, alpha(@fc_amber, 0.07), alpha(@window_bg_color, 0) 42%);\n"
    "}\n"
    "window.forclip-settings {\n"
    "  background-color: @window_bg_color;\n"
    "  background-image: linear-gradient(155deg, alpha(@fc_teal, 0.10), alpha(@window_bg_color, 0) 45%);\n"
    "}\n"
    ".hero-card {\n"
    "  background-color: alpha(@card_bg_color, 0.92);\n"
    "  border: 1px solid alpha(@window_fg_color, 0.08);\n"
    "  border-radius: 22px;\n"
    "  padding: 18px;\n"
    "  box-shadow: 0 6px 20px alpha(black, 0.10);\n"
    "}\n"
    ".brand-tile {\n"
    "  background-color: alpha(@fc_teal, 0.14);\n"
    "  background-image: linear-gradient(145deg, alpha(@fc_teal_soft, 0.22), alpha(@fc_teal, 0.12));\n"
    "  border: 1px solid alpha(@fc_teal, 0.32);\n"
    "  border-radius: 20px;\n"
    "  padding: 9px;\n"
    "}\n"
    ".hero-title {\n"
    "  font-size: 26px;\n"
    "  font-weight: 800;\n"
    "  color: @window_fg_color;\n"
    "}\n"
    ".hero-subtitle {\n"
    "  font-size: 13px;\n"
    "  color: alpha(@window_fg_color, 0.68);\n"
    "}\n"
    ".chip {\n"
    "  background-color: alpha(@window_fg_color, 0.06);\n"
    "  border: 1px solid alpha(@window_fg_color, 0.07);\n"
    "  border-radius: 999px;\n"
    "  padding: 5px 11px;\n"
    "}\n"
    ".chip image {\n"
    "  color: @fc_teal;\n"
    "}\n"
    ".chip-label {\n"
    "  font-size: 12px;\n"
    "  font-weight: 600;\n"
    "  color: alpha(@window_fg_color, 0.82);\n"
    "}\n"
    ".pill-button {\n"
    "  border-radius: 999px;\n"
    "  padding: 9px 16px;\n"
    "  font-weight: 600;\n"
    "}\n"
    ".brand-action {\n"
    "  background-color: @fc_teal;\n"
    "  background-image: none;\n"
    "  color: white;\n"
    "  border: 1px solid alpha(@fc_teal_dark, 0.85);\n"
    "  box-shadow: 0 3px 10px alpha(@fc_teal, 0.30);\n"
    "}\n"
    ".brand-action:hover {\n"
    "  background-color: @fc_teal_dark;\n"
    "}\n"
    ".brand-action:active {\n"
    "  background-color: #094F4A;\n"
    "}\n"
    ".soft-action {\n"
    "  border-radius: 999px;\n"
    "  padding: 9px 16px;\n"
    "  font-weight: 600;\n"
    "  background-color: alpha(@window_fg_color, 0.06);\n"
    "  background-image: none;\n"
    "  border: 1px solid alpha(@window_fg_color, 0.08);\n"
    "  color: @window_fg_color;\n"
    "}\n"
    ".soft-action:hover {\n"
    "  background-color: alpha(@window_fg_color, 0.10);\n"
    "}\n"
    ".privacy-pill {\n"
    "  border-radius: 999px;\n"
    "  padding: 9px 15px;\n"
    "  font-weight: 600;\n"
    "  background-color: alpha(@window_fg_color, 0.06);\n"
    "  background-image: none;\n"
    "  border: 1px solid alpha(@window_fg_color, 0.08);\n"
    "  color: @window_fg_color;\n"
    "}\n"
    ".privacy-pill:hover {\n"
    "  background-color: alpha(@window_fg_color, 0.10);\n"
    "}\n"
    ".privacy-pill:checked {\n"
    "  background-color: alpha(@fc_amber, 0.22);\n"
    "  border-color: alpha(@fc_amber, 0.60);\n"
    "  color: @window_fg_color;\n"
    "}\n"
    ".privacy-pill:checked image {\n"
    "  color: @fc_amber;\n"
    "}\n"
    ".privacy-banner {\n"
    "  background-color: alpha(@fc_amber, 0.14);\n"
    "  border: 1px solid alpha(@fc_amber, 0.45);\n"
    "  border-radius: 16px;\n"
    "  padding: 12px 14px;\n"
    "}\n"
    ".privacy-banner-icon {\n"
    "  color: @fc_amber;\n"
    "}\n"
    ".banner-title {\n"
    "  font-weight: 700;\n"
    "  font-size: 13px;\n"
    "}\n"
    ".banner-subtitle {\n"
    "  font-size: 12px;\n"
    "  color: alpha(@window_fg_color, 0.74);\n"
    "}\n"
    ".section-title {\n"
    "  font-size: 15px;\n"
    "  font-weight: 700;\n"
    "}\n"
    ".section-meta {\n"
    "  font-size: 12px;\n"
    "  color: alpha(@window_fg_color, 0.58);\n"
    "}\n"
    ".history-card {\n"
    "  background-color: alpha(@card_bg_color, 0.94);\n"
    "  border: 1px solid alpha(@window_fg_color, 0.08);\n"
    "  border-radius: 16px;\n"
    "  padding: 12px;\n"
    "}\n"
    ".history-card:hover {\n"
    "  background-color: @card_bg_color;\n"
    "  border-color: alpha(@fc_teal, 0.45);\n"
    "}\n"
    ".entry-tile {\n"
    "  background-color: alpha(@fc_teal, 0.13);\n"
    "  border-radius: 12px;\n"
    "  color: @fc_teal;\n"
    "}\n"
    ".entry-tile-image {\n"
    "  background-color: alpha(@fc_teal_soft, 0.12);\n"
    "}\n"
    ".entry-preview {\n"
    "  font-size: 14px;\n"
    "  font-weight: 600;\n"
    "}\n"
    ".entry-meta {\n"
    "  font-size: 12px;\n"
    "  color: alpha(@window_fg_color, 0.60);\n"
    "}\n"
    ".restore-button {\n"
    "  padding: 7px 12px;\n"
    "  background-color: alpha(@fc_teal, 0.16);\n"
    "  background-image: none;\n"
    "  border: 1px solid alpha(@fc_teal, 0.35);\n"
    "  color: @window_fg_color;\n"
    "}\n"
    ".restore-button:hover {\n"
    "  background-color: alpha(@fc_teal, 0.26);\n"
    "  border-color: alpha(@fc_teal, 0.55);\n"
    "}\n"
    ".round-icon {\n"
    "  min-width: 34px;\n"
    "  min-height: 34px;\n"
    "  padding: 0;\n"
    "  border-radius: 999px;\n"
    "}\n"
    ".empty-state {\n"
    "  padding: 18px;\n"
    "}\n"
    ".empty-tile {\n"
    "  background-color: alpha(@fc_teal, 0.10);\n"
    "  border: 1px solid alpha(@fc_teal, 0.22);\n"
    "  border-radius: 999px;\n"
    "  padding: 18px;\n"
    "}\n"
    ".empty-title {\n"
    "  font-size: 20px;\n"
    "  font-weight: 700;\n"
    "}\n"
    ".empty-subtitle {\n"
    "  font-size: 13px;\n"
    "  color: alpha(@window_fg_color, 0.64);\n"
    "}\n"
    ".status-strip {\n"
    "  background-color: alpha(@window_fg_color, 0.045);\n"
    "  border: 1px solid alpha(@window_fg_color, 0.06);\n"
    "  border-radius: 12px;\n"
    "  padding: 8px 12px;\n"
    "}\n"
    ".status-strip image {\n"
    "  color: alpha(@window_fg_color, 0.60);\n"
    "}\n"
    ".status-text {\n"
    "  font-size: 12px;\n"
    "  color: alpha(@window_fg_color, 0.72);\n"
    "}\n"
    ".quote-box {\n"
    "  border-left: 3px solid alpha(@fc_teal, 0.75);\n"
    "  padding: 2px 0 2px 12px;\n"
    "}\n"
    ".quote-text {\n"
    "  font-style: italic;\n"
    "  font-size: 13px;\n"
    "  color: alpha(@window_fg_color, 0.66);\n"
    "}\n"
    "scrolledwindow.history-scroll,\n"
    "scrolledwindow.history-scroll viewport {\n"
    "  background-color: transparent;\n"
    "}\n";

static void refresh_all(ForclipApp *app);
static void rebuild_list(ForclipApp *app);
static void sync_controls(ForclipApp *app);
static void update_tray(ForclipApp *app);
static void request_capture(ForclipApp *app, gboolean user_initiated);
static void schedule_capture(ForclipApp *app, gboolean user_initiated);
static void cancel_capture(ForclipApp *app);
static void clear_history_now(ForclipApp *app, const char *message);
static void apply_privacy(ForclipApp *app, gboolean enabled);
static void restore_entry(ForclipApp *app, guint id);
static void remove_entry(ForclipApp *app, guint id);
static void open_settings_window(ForclipApp *app);
static void present_main_window(ForclipApp *app);
static void quit_app(ForclipApp *app);
static void build_main_window(ForclipApp *app);
static gboolean ensure_main_window(ForclipApp *app);
static gboolean uses_shell_privacy(ForclipApp *app);
static GBytes *build_tray_icon_png(const ForclipEntry *entry);

static void wipe_free_string(char *text)
{
    if (text == NULL)
        return;
    size_t len = strlen(text);
    if (len > 0)
        secure_wipe_memory(text, len);
    g_free(text);
}

static void set_accessible_label(GtkWidget *widget, const char *label)
{
    gtk_accessible_update_property(GTK_ACCESSIBLE(widget),
                                   GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
}

static GtkWidget *make_icon(const char *icon_name, int size)
{
    GtkWidget *image = gtk_image_new_from_icon_name(icon_name);
    gtk_image_set_pixel_size(GTK_IMAGE(image), size);
    return image;
}

static GtkWidget *make_icon_button(const char *icon_name,
                                   const char *accessible_label,
                                   const char *tooltip)
{
    GtkWidget *button = gtk_button_new_from_icon_name(icon_name);
    if (tooltip != NULL)
        gtk_widget_set_tooltip_text(button, tooltip);
    if (accessible_label != NULL)
        set_accessible_label(button, accessible_label);
    return button;
}

static GtkWidget *make_pill_content(const char *icon_name, const char *text,
                                    GtkLabel **label_out)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
    if (icon_name != NULL)
        gtk_box_append(GTK_BOX(box), make_icon(icon_name, 16));
    if (text != NULL) {
        GtkWidget *label = gtk_label_new(text);
        if (label_out != NULL)
            *label_out = GTK_LABEL(label);
        gtk_box_append(GTK_BOX(box), label);
    }
    return box;
}

static GtkWidget *make_pill_button(const char *icon_name, const char *text,
                                   const char *css_class)
{
    GtkWidget *button = gtk_button_new();
    gtk_widget_add_css_class(button, "pill-button");
    if (css_class != NULL)
        gtk_widget_add_css_class(button, css_class);
    gtk_button_set_child(GTK_BUTTON(button),
                         make_pill_content(icon_name, text, NULL));
    return button;
}

static GtkWidget *make_chip(const char *icon_name, const char *text,
                            GtkLabel **label_out)
{
    GtkWidget *chip = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_add_css_class(chip, "chip");
    gtk_widget_set_valign(chip, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(chip), make_icon(icon_name, 14));
    GtkWidget *label = gtk_label_new(text);
    gtk_widget_add_css_class(label, "chip-label");
    if (label_out != NULL)
        *label_out = GTK_LABEL(label);
    gtk_box_append(GTK_BOX(chip), label);
    return chip;
}

static void set_status(ForclipApp *app, const char *message)
{
    if (app->status_label != NULL && message != NULL)
        gtk_label_set_text(app->status_label, message);
}

static gboolean window_is_active(ForclipApp *app)
{
    return app->window != NULL &&
           gtk_window_is_active(GTK_WINDOW(app->window));
}

static gboolean extension_call_sync(ForclipApp *app, const char *method,
                                    GVariant *params,
                                    const GVariantType *reply_type,
                                    guint timeout_ms)
{
    if (app == NULL || app->session_bus == NULL)
        return FALSE;
    g_autoptr(GVariant) args = params != NULL ? g_variant_ref_sink(params)
                                              : NULL;
    g_autoptr(GVariant) reply = g_dbus_connection_call_sync(
        app->session_bus, PRIVACY_BUS, PRIVACY_PATH, PRIVACY_BUS, method,
        args, reply_type, G_DBUS_CALL_FLAGS_NO_AUTO_START, timeout_ms,
        NULL, NULL);
    return reply != NULL;
}

static void notify_own_clipboard_write(ForclipApp *app)
{
    (void)extension_call_sync(app, "MarkOwnClipboard", NULL,
                              G_VARIANT_TYPE_UNIT, 300);
}

static gboolean shell_clear_clipboard(ForclipApp *app)
{
    return extension_call_sync(app, "ClearClipboard", NULL,
                               G_VARIANT_TYPE_UNIT, 1000);
}

static gboolean shell_set_clipboard(ForclipApp *app, const char *mime,
                                    const unsigned char *data, size_t len)
{
    if (mime == NULL || data == NULL || len == 0)
        return FALSE;
    GVariant *bytes = g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE, data,
                                                len, 1);
    return extension_call_sync(app, "SetClipboard",
                               g_variant_new("(s@ay)", mime, bytes),
                               G_VARIANT_TYPE_UNIT, 1500);
}

static void empty_clipboard(ForclipApp *app)
{
    if (app == NULL)
        return;
    if (uses_shell_privacy(app) && shell_clear_clipboard(app))
        return;
    if (app->clipboard != NULL)
        gdk_clipboard_set_text(app->clipboard, "");
}

static void clear_clipboard_if_owned(ForclipApp *app, guint entry_id)
{
    if (entry_id != 0 && app->owned_entry_id == entry_id) {
        empty_clipboard(app);
        app->owned_entry_id = 0;
    }
}

static char *format_relative_time(gint64 created_us, gint64 now_us)
{
    gint64 diff = now_us - created_us;
    if (diff < 0)
        diff = 0;
    gint64 secs = diff / G_USEC_PER_SEC;
    if (secs < 5)
        return g_strdup("hace un momento");
    if (secs < 60)
        return g_strdup_printf("hace %" G_GINT64_FORMAT " s", secs);
    gint64 mins = secs / 60;
    if (mins < 60)
        return g_strdup_printf("hace %" G_GINT64_FORMAT " min", mins);
    gint64 hours = mins / 60;
    if (hours < 24)
        return g_strdup_printf("hace %" G_GINT64_FORMAT " h", hours);
    gint64 days = hours / 24;
    if (days == 1)
        return g_strdup("hace 1 día");
    return g_strdup_printf("hace %" G_GINT64_FORMAT " días", days);
}

static guint count_utf8_chars(const unsigned char *data, size_t len)
{
    if (data == NULL)
        return 0;
    guint count = 0;
    for (size_t i = 0; i < len; i++) {
        if ((data[i] & 0xC0) != 0x80)
            count++;
    }
    return count;
}

static gboolean image_is_png(const char *mime)
{
    return mime != NULL && g_ascii_strncasecmp(mime, "image/png", 9) == 0;
}

static char *format_entry_meta(const ForclipEntry *entry, gboolean owned,
                               gint64 now_us)
{
    size_t len = secure_buf_len(entry->content);
    const unsigned char *data = secure_buf_const_data(entry->content);
    char *detail = NULL;
    if (entry->type == FORCLIP_ENTRY_TEXT) {
        guint chars = count_utf8_chars(data, len);
        detail = g_strdup_printf("Texto · %u %s", chars,
                                 chars == 1 ? "carácter" : "caracteres");
    } else {
        guint w = 0;
        guint h = 0;
        const char *kind = image_is_png(entry->mime) ? "PNG" : "JPEG";
        if (forclip_image_dimensions(entry->mime, data, len, &w, &h))
            detail = g_strdup_printf("Imagen %s · %u × %u px", kind, w, h);
        else
            detail = g_strdup_printf("Imagen %s", kind);
    }
    char *rel = format_relative_time(entry->created_at_us, now_us);
    char *meta = g_strdup_printf("%s%s · %s",
                                 owned ? "En portapapeles · " : "",
                                 detail != NULL ? detail : "",
                                 rel != NULL ? rel : "");
    g_free(detail);
    g_free(rel);
    return meta;
}

static void update_tray(ForclipApp *app)
{
    if (app == NULL || app->tray == NULL)
        return;

    ForclipTrayEntry entries[TRAY_PREVIEW_MAX] = {{0}};
    char *labels[TRAY_PREVIEW_MAX] = {0};
    guint n = 0;
    guint total = app->history != NULL ? history_count(app->history) : 0;
    if (app->tray_icons == NULL) {
        app->tray_icons = g_hash_table_new_full(
            g_direct_hash, g_direct_equal, NULL, (GDestroyNotify)g_bytes_unref);
    }

    if (!app->privacy_mode && app->history != NULL) {
        for (guint i = 0; i < total && n < TRAY_PREVIEW_MAX; i++) {
            ForclipEntry *entry = history_get(app->history, i);
            if (entry == NULL || entry->content == NULL)
                continue;
            size_t len = secure_buf_len(entry->content);
            const unsigned char *data = secure_buf_const_data(entry->content);
            if (entry->type == FORCLIP_ENTRY_TEXT) {
                char *preview = forclip_make_preview(data, len, 44);
                if (preview == NULL || preview[0] == '\0') {
                    wipe_free_string(preview);
                    labels[n] = g_strdup("Texto copiado");
                } else {
                    labels[n] = preview;
                }
            } else {
                guint w = 0;
                guint h = 0;
                const char *kind = image_is_png(entry->mime) ? "PNG" : "JPEG";
                if (forclip_image_dimensions(entry->mime, data, len, &w, &h))
                    labels[n] = g_strdup_printf("Imagen %s · %u × %u px",
                                                kind, w, h);
                else
                    labels[n] = g_strdup_printf("Imagen %s", kind);

                GBytes *icon = g_hash_table_lookup(
                    app->tray_icons, GUINT_TO_POINTER(entry->id));
                if (icon == NULL) {
                    icon = build_tray_icon_png(entry);
                    if (icon != NULL) {
                        g_hash_table_insert(app->tray_icons,
                                            GUINT_TO_POINTER(entry->id), icon);
                    }
                }
                if (icon != NULL) {
                    gsize icon_len = 0;
                    entries[n].icon_data = g_bytes_get_data(icon, &icon_len);
                    entries[n].icon_data_len = icon_len;
                }
            }
            entries[n].id = entry->id;
            entries[n].label = labels[n];
            entries[n].image = entry->type == FORCLIP_ENTRY_IMAGE;
            n++;
        }
    }

    gboolean visible = app->window != NULL &&
                       gtk_widget_get_visible(app->window);
    forclip_tray_update(app->tray, app->privacy_mode, visible,
                        entries, n, total);

    /* Descartar miniaturas de entradas que ya no se muestran en la bandeja. */
    GHashTableIter iter;
    gpointer key;
    g_hash_table_iter_init(&iter, app->tray_icons);
    while (g_hash_table_iter_next(&iter, &key, NULL)) {
        guint id = GPOINTER_TO_UINT(key);
        gboolean keep = FALSE;
        for (guint i = 0; i < n; i++) {
            if (entries[i].id == id) {
                keep = TRUE;
                break;
            }
        }
        if (!keep)
            g_hash_table_iter_remove(&iter);
    }
    for (guint i = 0; i < n; i++)
        wipe_free_string(labels[i]);
}

static gboolean app_drop_oldest(ForclipApp *app)
{
    guint count = history_count(app->history);
    if (count == 0)
        return FALSE;

    ForclipEntry *oldest = history_get(app->history, count - 1);
    guint oldest_id = oldest != NULL ? oldest->id : 0;
    if (!history_drop_oldest(app->history))
        return FALSE;

    if (oldest_id != 0 && oldest_id == app->owned_entry_id) {
        empty_clipboard(app);
        app->owned_entry_id = 0;
    }
    refresh_all(app);
    return TRUE;
}

static SecureBuf *app_secure_new(ForclipApp *app, size_t capacity)
{
    for (;;) {
        SecureBuf *buf = secure_buf_new(capacity);
        if (buf != NULL)
            return buf;
        if (!app_drop_oldest(app))
            return NULL;
    }
}

static gboolean capture_reserve(CaptureCtx *ctx, size_t needed)
{
    while (!secure_buf_reserve(ctx->buf, needed)) {
        if (!app_drop_oldest(ctx->app))
            return FALSE;
    }
    return TRUE;
}

static void capture_free(CaptureCtx *ctx)
{
    if (ctx == NULL)
        return;
    if (ctx->app != NULL && ctx->app->capture == ctx)
        ctx->app->capture = NULL;
    if (ctx->stream != NULL) {
        g_object_unref(ctx->stream);
        ctx->stream = NULL;
    }
    if (ctx->cancellable != NULL) {
        g_object_unref(ctx->cancellable);
        ctx->cancellable = NULL;
    }
    if (ctx->buf != NULL) {
        secure_buf_free(ctx->buf);
        ctx->buf = NULL;
    }
    if (ctx->chunk != NULL) {
        secure_buf_free(ctx->chunk);
        ctx->chunk = NULL;
    }
    g_free(ctx->mime);
    ctx->mime = NULL;
    secure_wipe_memory(ctx, sizeof(*ctx));
    g_free(ctx);
}

static void cancel_capture(ForclipApp *app)
{
    if (app->capture_source_id != 0) {
        g_source_remove(app->capture_source_id);
        app->capture_source_id = 0;
    }
    app->capture_source_user = FALSE;
    if (app->capture != NULL) {
        app->capture->cancelled = TRUE;
        g_cancellable_cancel(app->capture->cancellable);
    }
}

static GdkPixbuf *load_thumbnail_pixbuf(const unsigned char *data, size_t len)
{
    GInputStream *stream =
        g_memory_input_stream_new_from_data(data, (gssize)len, NULL);
    if (stream == NULL)
        return NULL;
    GError *error = NULL;
    GdkPixbuf *pixbuf = gdk_pixbuf_new_from_stream_at_scale(
        stream, THUMBNAIL_SIZE, THUMBNAIL_SIZE, TRUE, NULL, &error);
    g_clear_error(&error);
    g_object_unref(stream);
    return pixbuf;
}

typedef struct {
    guchar *data;
    gsize len;
} TrayIconBuf;

static void tray_icon_buf_free(gpointer user_data)
{
    TrayIconBuf *buf = user_data;
    if (buf == NULL)
        return;
    if (buf->data != NULL) {
        secure_wipe_memory(buf->data, buf->len);
        g_free(buf->data);
    }
    g_free(buf);
}

static GBytes *build_tray_icon_png(const ForclipEntry *entry)
{
    if (entry == NULL || entry->content == NULL)
        return NULL;
    size_t len = secure_buf_len(entry->content);
    if (len == 0)
        return NULL;
    GdkPixbuf *pixbuf =
        load_thumbnail_pixbuf(secure_buf_const_data(entry->content), len);
    if (pixbuf == NULL)
        return NULL;
    gchar *buffer = NULL;
    gsize size = 0;
    gboolean saved = gdk_pixbuf_save_to_bufferv(pixbuf, &buffer, &size, "png",
                                                NULL, NULL, NULL);
    g_object_unref(pixbuf);
    if (!saved || buffer == NULL || size == 0) {
        if (buffer != NULL) {
            secure_wipe_memory(buffer, size);
            g_free(buffer);
        }
        return NULL;
    }
    TrayIconBuf *owner = g_new0(TrayIconBuf, 1);
    owner->data = (guchar *)buffer;
    owner->len = size;
    return g_bytes_new_with_free_func(buffer, size, tray_icon_buf_free, owner);
}

static gboolean validate_image(const char *mime, const unsigned char *data,
                               size_t len)
{
    guint width = 0;
    guint height = 0;
    if (!forclip_image_dimensions(mime, data, len, &width, &height))
        return FALSE;
    if (width == 0 || height == 0 ||
        width > MAX_IMAGE_DIMENSION || height > MAX_IMAGE_DIMENSION ||
        (guint64)width * (guint64)height > (guint64)MAX_IMAGE_PIXELS)
        return FALSE;
    GdkPixbuf *pixbuf = load_thumbnail_pixbuf(data, len);
    if (pixbuf == NULL)
        return FALSE;
    g_object_unref(pixbuf);
    return TRUE;
}

static GdkTexture *make_thumbnail_texture(const unsigned char *data, size_t len)
{
    GdkPixbuf *pixbuf = load_thumbnail_pixbuf(data, len);
    if (pixbuf == NULL)
        return NULL;
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    GdkTexture *texture = gdk_texture_new_for_pixbuf(pixbuf);
    G_GNUC_END_IGNORE_DEPRECATIONS
    g_object_unref(pixbuf);
    return texture;
}

static void secure_bytes_free(gpointer user_data)
{
    secure_buf_free((SecureBuf *)user_data);
}

static void restore_entry(ForclipApp *app, guint id)
{
    if (app == NULL || app->shutting_down || app->privacy_mode)
        return;
    ForclipEntry *entry = history_find(app->history, id);
    if (entry == NULL || entry->content == NULL) {
        set_status(app, "La entrada ya no está disponible.");
        return;
    }

    size_t len = secure_buf_len(entry->content);
    const unsigned char *data = secure_buf_const_data(entry->content);
    const char *stored_mime = entry->type == FORCLIP_ENTRY_TEXT
        ? "text/plain;charset=utf-8" : entry->mime;
    if (len > 0 && uses_shell_privacy(app) &&
        shell_set_clipboard(app, stored_mime, data, len)) {
        app->owned_entry_id = entry->id;
        set_status(app, "Entrada restaurada en el portapapeles.");
        refresh_all(app);
        return;
    }
    if (app->clipboard == NULL) {
        set_status(app, "No se pudo restaurar la entrada.");
        return;
    }
    notify_own_clipboard_write(app);

    if (entry->type == FORCLIP_ENTRY_TEXT) {
        char *temp = g_malloc(len + 1);
        memcpy(temp, secure_buf_const_data(entry->content), len);
        temp[len] = '\0';
        gdk_clipboard_set_text(app->clipboard, temp);
        secure_wipe_memory(temp, len + 1);
        g_free(temp);
    } else {
        SecureBuf *copy = secure_buf_from(secure_buf_const_data(entry->content),
                                          len);
        if (copy == NULL) {
            set_status(app, "Sin memoria bloqueada para restaurar la imagen.");
            return;
        }
        GBytes *bytes = g_bytes_new_with_free_func(
            secure_buf_const_data(copy), len, secure_bytes_free, copy);
        if (bytes == NULL) {
            secure_buf_free(copy);
            set_status(app, "No se pudo restaurar la imagen.");
            return;
        }
        GdkContentProvider *provider =
            gdk_content_provider_new_for_bytes(entry->mime, bytes);
        g_bytes_unref(bytes);
        if (provider == NULL) {
            set_status(app, "No se pudo restaurar la imagen.");
            return;
        }
        gdk_clipboard_set_content(app->clipboard, provider);
        g_object_unref(provider);
    }

    app->owned_entry_id = entry->id;
    set_status(app, "Entrada restaurada en el portapapeles.");
    refresh_all(app);
}

static void remove_entry(ForclipApp *app, guint id)
{
    if (app == NULL || app->shutting_down)
        return;
    if (history_find(app->history, id) == NULL)
        return;

    gboolean owned = app->owned_entry_id == id;
    if (!history_remove(app->history, id))
        return;
    if (owned)
        clear_clipboard_if_owned(app, id);
    refresh_all(app);
    set_status(app, "Entrada eliminada y búfer sobrescrito con ceros.");
}

static void clear_autocomplete(ForclipApp *app)
{
    g_clear_handle_id(&app->autocomplete_timer, g_source_remove);
    g_clear_pointer(&app->autocomplete_copy, secure_buf_free);
    app->autocomplete_copied_at = 0;
    app->autocomplete_expires_at = 0;
}

static gboolean expire_autocomplete(gpointer user_data)
{
    ForclipApp *app = user_data;
    app->autocomplete_timer = 0;
    clear_autocomplete(app);
    return G_SOURCE_REMOVE;
}

static void schedule_autocomplete_expiry(ForclipApp *app)
{
    g_clear_handle_id(&app->autocomplete_timer, g_source_remove);
    app->autocomplete_expires_at = app->autocomplete_copied_at +
        app->autocomplete_seconds * G_TIME_SPAN_SECOND;
    gint64 remaining = app->autocomplete_expires_at - g_get_monotonic_time();
    if (remaining <= 0)
        clear_autocomplete(app);
    else
        app->autocomplete_timer = g_timeout_add((remaining + 999) / 1000,
                                                expire_autocomplete, app);
}

static void clear_history_now(ForclipApp *app, const char *message)
{
    if (app == NULL || app->shutting_down)
        return;
    cancel_capture(app);
    clear_autocomplete(app);
    history_clear(app->history);
    app->owned_entry_id = 0;
    empty_clipboard(app);
    set_status(app, message != NULL
        ? message : "Historial borrado y portapapeles vaciado.");
    refresh_all(app);
}

static gboolean uses_shell_privacy(ForclipApp *app)
{
    return (app->clipboard != NULL &&
            GDK_IS_WAYLAND_DISPLAY(gdk_clipboard_get_display(app->clipboard))) ||
           g_strcmp0(g_getenv("XDG_SESSION_TYPE"), "wayland") == 0;
}

static gboolean set_shell_privacy(ForclipApp *app, gboolean enabled,
                                  guint seconds)
{
    if (app->session_bus == NULL)
        return FALSE;
    g_autoptr(GVariant) reply = g_dbus_connection_call_sync(
        app->session_bus, PRIVACY_BUS, PRIVACY_PATH, PRIVACY_BUS,
        "SetPrivacy", g_variant_new("(bu)", enabled, seconds), G_VARIANT_TYPE_UNIT,
        G_DBUS_CALL_FLAGS_NO_AUTO_START, 1000, NULL, NULL);
    return reply != NULL;
}

static void clear_privacy_timer(ForclipApp *app)
{
    if (app->privacy_clear_id != 0) {
        g_source_remove(app->privacy_clear_id);
        app->privacy_clear_id = 0;
    }
}

static gboolean expire_private_copy(gpointer user_data)
{
    ForclipApp *app = user_data;
    app->privacy_clear_id = 0;
    empty_clipboard(app);
    return G_SOURCE_REMOVE;
}

static void schedule_privacy_clear(ForclipApp *app, gint64 copied_at)
{
    clear_privacy_timer(app);
    if (app->clipboard == NULL)
        return;

    app->private_copy_at = copied_at;
    gint64 remaining = copied_at + app->privacy_seconds * G_USEC_PER_SEC
                     - g_get_monotonic_time();
    if (remaining <= 0) {
        expire_private_copy(app);
        return;
    }
    app->privacy_clear_id = g_timeout_add((remaining + 999) / 1000,
                                          expire_private_copy, app);
}

static void show_settings_error(ForclipApp *app, const char *title,
                                const char *message)
{
    GtkWidget *parent = app->settings_window;
    if (parent == NULL && app->window != NULL && gtk_widget_get_visible(app->window))
        parent = app->window;
    AdwDialog *dialog = adw_alert_dialog_new(title, message);
    adw_alert_dialog_add_response(ADW_ALERT_DIALOG(dialog), "close", "Cerrar");
    adw_dialog_present(dialog, parent);
}

static void save_settings(ForclipApp *app)
{
    if (app == NULL || app->shutting_down)
        return;
    ForclipSettings settings = {
        .retention_value = app->retention_value,
        .retention_unit = app->retention_unit,
        .max_items = app->max_items,
        .privacy_seconds = app->privacy_seconds,
        .autocomplete_seconds = app->autocomplete_seconds,
        .clear_on_lock = app->clear_on_lock,
        .privacy_mode = app->privacy_mode,
    };
    g_autofree char *path = forclip_settings_path();
    g_autoptr(GError) error = NULL;
    if (!forclip_settings_save(&settings, path, &error))
        show_settings_error(app, "No se pudieron guardar los ajustes",
                            error != NULL ? error->message
                                          : "Error desconocido.");
}

static void on_privacy_helper_appeared(GDBusConnection *connection,
                                       const char *name, const char *owner,
                                       gpointer user_data)
{
    (void)connection; (void)name; (void)owner;
    ForclipApp *app = user_data;
    app->extension_available = TRUE;
    if (!app->shutting_down && app->privacy_mode) {
        app->shell_privacy_active = set_shell_privacy(app, TRUE, app->privacy_seconds);
        sync_controls(app);
    }
}

static void on_privacy_helper_vanished(GDBusConnection *connection,
                                       const char *name, gpointer user_data)
{
    (void)connection; (void)name;
    ForclipApp *app = user_data;
    app->extension_available = FALSE;
    clear_autocomplete(app);
    app->shell_privacy_active = FALSE;
    if (!app->shutting_down && app->privacy_mode)
        sync_controls(app);
}

static void apply_privacy(ForclipApp *app, gboolean enabled)
{
    if (app == NULL || app->shutting_down)
        return;
    if (enabled == app->privacy_mode) {
        sync_controls(app);
        return;
    }
    if (uses_shell_privacy(app)) {
        if (!set_shell_privacy(app, enabled, app->privacy_seconds)) {
            show_settings_error(app, "Borrado del portapapeles no disponible",
                "Activa «Forclip — Privacidad del portapapeles» en Extensiones de GNOME y vuelve a intentarlo.");
            refresh_all(app);
            return;
        }
        app->shell_privacy_active = enabled;
    } else if (enabled) {
        schedule_privacy_clear(app, g_get_monotonic_time());
    } else {
        clear_privacy_timer(app);
        empty_clipboard(app);
    }

    app->privacy_mode = enabled;
    save_settings(app);
    if (enabled) {
        cancel_capture(app);
        history_clear(app->history);
        app->owned_entry_id = 0;
        set_status(app, "Modo privacidad activo. El historial está pausado.");
    } else {
        set_status(app, "Modo privacidad desactivado.");
    }
    refresh_all(app);
}

static void apply_limits(ForclipApp *app)
{
    if (app == NULL || app->history == NULL || app->shutting_down)
        return;
    guint64 seconds = forclip_retention_seconds(app->retention_value,
                                                app->retention_unit);
    history_set_limits(app->history, app->max_items, seconds, MAX_HISTORY_BYTES);
    if (app->owned_entry_id != 0 &&
        history_find(app->history, app->owned_entry_id) == NULL)
        clear_clipboard_if_owned(app, app->owned_entry_id);
    refresh_all(app);
}

static void sync_controls(ForclipApp *app)
{
    if (app == NULL || app->shutting_down)
        return;
    gboolean previous = app->syncing;
    app->syncing = TRUE;

    guint min_value = 1;
    guint max_value = 1;
    forclip_retention_range(app->retention_unit, &min_value, &max_value);
    if (app->retention_value < min_value)
        app->retention_value = min_value;
    if (app->retention_value > max_value)
        app->retention_value = max_value;
    if (app->max_items < 1)
        app->max_items = 1;
    if (app->max_items > MAX_ITEMS)
        app->max_items = MAX_ITEMS;

    char *ret = forclip_format_retention(app->retention_value,
                                         app->retention_unit);
    guint count = history_count(app->history);

    if (app->count_label != NULL) {
        char *text = g_strdup_printf("%u %s", count,
                                     count == 1 ? "elemento" : "elementos");
        gtk_label_set_text(app->count_label, text);
        g_free(text);
    }
    if (app->retention_chip_label != NULL)
        gtk_label_set_text(app->retention_chip_label, ret);
    if (app->limits_label != NULL) {
        char *text = g_strdup_printf("Máx. %u · %s", app->max_items, ret);
        gtk_label_set_text(app->limits_label, text);
        g_free(text);
    }
    if (app->privacy_button != NULL) {
        gtk_toggle_button_set_active(app->privacy_button, app->privacy_mode);
        if (app->privacy_button_label != NULL) {
            gtk_label_set_text(app->privacy_button_label,
                               app->privacy_mode ? "Privacidad activa"
                                                 : "Modo privacidad");
        }
        gtk_widget_set_tooltip_text(
            GTK_WIDGET(app->privacy_button),
            app->privacy_mode
                ? "Desactivar modo privacidad"
                : "Activar modo privacidad: borra el historial y deja de guardar copias");
    }
    if (app->capture_button != NULL)
        gtk_widget_set_sensitive(app->capture_button, !app->privacy_mode);
    if (app->privacy_banner != NULL)
        gtk_widget_set_visible(app->privacy_banner, app->privacy_mode);
    if (app->empty_title_label != NULL) {
        gtk_label_set_text(app->empty_title_label,
                           app->privacy_mode ? "Modo privacidad activo"
                                             : "Aún no hay nada guardado");
    }
    if (app->empty_subtitle_label != NULL) {
        const char *subtitle =
            "Copia texto o una imagen y aparecerá aquí. Todo se guarda solo en memoria y se borra al salir.";
        g_autofree char *countdown = NULL;
        if (app->privacy_mode) {
            if (uses_shell_privacy(app) && !app->shell_privacy_active) {
                subtitle = "La captura sigue pausada. Activa la extensión de Forclip para recuperar el borrado automático.";
            } else {
                countdown = g_strdup_printf(
                    "Cada copia caduca en %u %s.", app->privacy_seconds,
                    app->privacy_seconds == 1 ? "segundo" : "segundos");
                subtitle = countdown;
            }
        }
        gtk_label_set_text(app->empty_subtitle_label, subtitle);
    }

    if (app->settings_window != NULL) {
        if (app->retention_spin != NULL) {
            adw_spin_row_set_range(app->retention_spin,
                                   (double)min_value, (double)max_value);
            adw_spin_row_set_value(app->retention_spin,
                                   (double)app->retention_value);
            char *subtitle = g_strdup_printf(
                "Se conservan durante %s; después se borran automáticamente.",
                ret);
            adw_action_row_set_subtitle(ADW_ACTION_ROW(app->retention_spin),
                                        subtitle);
            g_free(subtitle);
        }
        if (app->unit_combo != NULL) {
            adw_combo_row_set_selected(app->unit_combo,
                app->retention_unit == FORCLIP_RETENTION_MINUTES ? 0u : 1u);
        }
        if (app->max_items_spin != NULL)
            adw_spin_row_set_value(app->max_items_spin,
                                   (double)app->max_items);
        if (app->privacy_switch != NULL)
            adw_switch_row_set_active(app->privacy_switch, app->privacy_mode);
        if (app->lock_switch != NULL)
            adw_switch_row_set_active(app->lock_switch, app->clear_on_lock);
    }

    g_free(ret);
    app->syncing = previous;
}

static void refresh_all(ForclipApp *app)
{
    if (app == NULL || app->shutting_down)
        return;
    sync_controls(app);
    rebuild_list(app);
    update_tray(app);
}

static void on_restore_clicked(GtkButton *button, gpointer user_data)
{
    ForclipApp *app = user_data;
    guint id = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(button), "entry-id"));
    restore_entry(app, id);
}

static void on_remove_clicked(GtkButton *button, gpointer user_data)
{
    ForclipApp *app = user_data;
    guint id = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(button), "entry-id"));
    remove_entry(app, id);
}

static void on_capture_clicked(GtkButton *button, gpointer user_data)
{
    (void)button;
    schedule_capture(user_data, TRUE);
}

static void on_clear_clicked(GtkButton *button, gpointer user_data)
{
    (void)button;
    clear_history_now(user_data, NULL);
}

static void on_quit_clicked(GtkButton *button, gpointer user_data)
{
    (void)button;
    quit_app(user_data);
}

static void on_settings_clicked(GtkButton *button, gpointer user_data)
{
    (void)button;
    open_settings_window(user_data);
}

static void on_privacy_button_toggled(GtkToggleButton *button,
                                      gpointer user_data)
{
    ForclipApp *app = user_data;
    if (app->syncing || app->shutting_down)
        return;
    gboolean active = gtk_toggle_button_get_active(button);
    if (active != app->privacy_mode)
        apply_privacy(app, active);
}

static GtkWidget *build_history_card(ForclipApp *app, ForclipEntry *entry,
                                     gint64 now_us)
{
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(card, "history-card");
    gtk_widget_set_hexpand(card, TRUE);
    gtk_widget_set_valign(card, GTK_ALIGN_START);

    size_t len = secure_buf_len(entry->content);
    const unsigned char *data = secure_buf_const_data(entry->content);

    GtkWidget *tile = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(tile, "entry-tile");
    gtk_widget_set_size_request(tile, 48, 48);
    gtk_widget_set_valign(tile, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(tile, GTK_ALIGN_START);
    gtk_widget_set_hexpand(tile, FALSE);

    char *title_text = NULL;
    if (entry->type == FORCLIP_ENTRY_TEXT) {
        GtkWidget *icon = make_icon("text-x-generic-symbolic", 22);
        gtk_widget_set_halign(icon, GTK_ALIGN_CENTER);
        gtk_widget_set_valign(icon, GTK_ALIGN_CENTER);
        gtk_widget_set_hexpand(icon, TRUE);
        gtk_widget_set_vexpand(icon, TRUE);
        gtk_box_append(GTK_BOX(tile), icon);

        char *preview = forclip_make_preview(data, len, PREVIEW_MAX_CHARS);
        title_text = g_strdup(preview != NULL && preview[0] != '\0'
                              ? preview : "Texto copiado");
        wipe_free_string(preview);
    } else {
        gtk_widget_add_css_class(tile, "entry-tile-image");
        GdkTexture *texture = make_thumbnail_texture(data, len);
        if (texture != NULL) {
            GtkWidget *picture =
                gtk_picture_new_for_paintable(GDK_PAINTABLE(texture));
            g_object_unref(texture);
            gtk_picture_set_content_fit(GTK_PICTURE(picture),
                                        GTK_CONTENT_FIT_CONTAIN);
            gtk_picture_set_can_shrink(GTK_PICTURE(picture), TRUE);
            gtk_widget_set_hexpand(picture, TRUE);
            gtk_widget_set_vexpand(picture, TRUE);
            gtk_widget_set_size_request(picture, 44, 44);
            gtk_box_append(GTK_BOX(tile), picture);
        } else {
            GtkWidget *icon = make_icon("image-x-generic-symbolic", 22);
            gtk_widget_set_halign(icon, GTK_ALIGN_CENTER);
            gtk_widget_set_valign(icon, GTK_ALIGN_CENTER);
            gtk_widget_set_hexpand(icon, TRUE);
            gtk_widget_set_vexpand(icon, TRUE);
            gtk_box_append(GTK_BOX(tile), icon);
        }
        title_text = g_strdup(image_is_png(entry->mime)
                              ? "Imagen PNG" : "Imagen JPEG");
    }
    gtk_box_append(GTK_BOX(card), tile);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_hexpand(content, TRUE);
    gtk_widget_set_valign(content, GTK_ALIGN_CENTER);

    GtkWidget *title = gtk_label_new(title_text != NULL ? title_text : "");
    wipe_free_string(title_text);
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
    gtk_label_set_wrap(GTK_LABEL(title), TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(title), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_lines(GTK_LABEL(title), 2);
    gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(title), 36);
    gtk_widget_add_css_class(title, "entry-preview");
    gtk_box_append(GTK_BOX(content), title);

    char *meta = format_entry_meta(entry, app->owned_entry_id == entry->id,
                                   now_us);
    GtkWidget *meta_label = gtk_label_new(meta);
    g_free(meta);
    gtk_label_set_xalign(GTK_LABEL(meta_label), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(meta_label), PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(meta_label, "entry-meta");
    gtk_box_append(GTK_BOX(content), meta_label);
    gtk_box_append(GTK_BOX(card), content);

    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_valign(actions, GTK_ALIGN_CENTER);

    GtkWidget *restore = gtk_button_new();
    gtk_widget_add_css_class(restore, "pill-button");
    gtk_widget_add_css_class(restore, "restore-button");
    gtk_widget_set_tooltip_text(restore,
                                "Copiar de nuevo al portapapeles");
    gtk_button_set_child(GTK_BUTTON(restore),
                         make_pill_content("edit-paste-symbolic",
                                           "Restaurar", NULL));
    g_object_set_data(G_OBJECT(restore), "entry-id",
                      GUINT_TO_POINTER(entry->id));
    g_signal_connect(restore, "clicked",
                     G_CALLBACK(on_restore_clicked), app);
    gtk_box_append(GTK_BOX(actions), restore);

    GtkWidget *remove = make_icon_button("window-close-symbolic",
                                         "Quitar entrada", "Quitar entrada");
    gtk_widget_add_css_class(remove, "round-icon");
    gtk_widget_set_valign(remove, GTK_ALIGN_CENTER);
    g_object_set_data(G_OBJECT(remove), "entry-id",
                      GUINT_TO_POINTER(entry->id));
    g_signal_connect(remove, "clicked",
                     G_CALLBACK(on_remove_clicked), app);
    gtk_box_append(GTK_BOX(actions), remove);

    gtk_box_append(GTK_BOX(card), actions);
    return card;
}

static void rebuild_list(ForclipApp *app)
{
    if (app == NULL || app->list_box == NULL || app->history_stack == NULL)
        return;

    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(app->list_box)) != NULL)
        gtk_box_remove(GTK_BOX(app->list_box), child);

    guint count = history_count(app->history);
    gint64 now_us = g_get_real_time();
    for (guint i = 0; i < count; i++) {
        ForclipEntry *entry = history_get(app->history, i);
        if (entry == NULL || entry->content == NULL)
            continue;
        GtkWidget *card = build_history_card(app, entry, now_us);
        gtk_box_append(GTK_BOX(app->list_box), card);
    }
    gtk_stack_set_visible_child_name(GTK_STACK(app->history_stack),
                                     count > 0 ? "list" : "empty");
}

static gboolean pick_clipboard_mime(GdkContentFormats *formats,
                                    ForclipEntryType *type_out,
                                    char **mime_out)
{
    gsize n_mimes = 0;
    const char *const *mimes =
        gdk_content_formats_get_mime_types(formats, &n_mimes);
    const char *best_text = NULL;
    int best_text_score = 0;
    const char *best_image = NULL;
    int best_image_score = 0;

    for (gsize i = 0; i < n_mimes; i++) {
        const char *mime = mimes[i];
        if (mime == NULL)
            continue;
        char *lower = g_ascii_strdown(mime, -1);
        if (forclip_mime_is_text(mime)) {
            int score = 1;
            if (g_str_has_prefix(lower, "text/plain"))
                score = strstr(lower, "utf-8") != NULL ? 3 : 2;
            if (score > best_text_score) {
                best_text = mime;
                best_text_score = score;
            }
        } else if (forclip_mime_is_image(mime)) {
            int score = 1;
            if (g_str_has_prefix(lower, "image/png"))
                score = 3;
            else if (g_str_has_prefix(lower, "image/jpeg"))
                score = 2;
            if (score > best_image_score) {
                best_image = mime;
                best_image_score = score;
            }
        }
        g_free(lower);
    }

    if (best_text != NULL) {
        *type_out = FORCLIP_ENTRY_TEXT;
        *mime_out = g_strdup(best_text);
        return TRUE;
    }
    if (best_image != NULL) {
        char *lower = g_ascii_strdown(best_image, -1);
        gboolean is_png = g_str_has_prefix(lower, "image/png");
        g_free(lower);
        *type_out = FORCLIP_ENTRY_IMAGE;
        *mime_out = g_strdup(is_png ? "image/png" : "image/jpeg");
        return TRUE;
    }
    return FALSE;
}

static gboolean formats_are_sensitive(GdkContentFormats *formats)
{
    gsize n_mimes = 0;
    const char *const *mimes =
        gdk_content_formats_get_mime_types(formats, &n_mimes);
    for (gsize i = 0; i < n_mimes; i++) {
        if (mimes[i] != NULL && forclip_mime_is_sensitive(mimes[i]))
            return TRUE;
    }
    return FALSE;
}

static void capture_read_next(CaptureCtx *ctx);

static void capture_complete(CaptureCtx *ctx)
{
    ForclipApp *app = ctx->app;
    if (ctx->cancelled || app->privacy_mode || app->shutting_down) {
        capture_free(ctx);
        return;
    }

    size_t len = secure_buf_len(ctx->buf);
    if (ctx->type == FORCLIP_ENTRY_TEXT) {
        const unsigned char *body = secure_buf_const_data(ctx->buf);
        size_t body_len = len;
        if (forclip_utf8_strip_bom(&body, &body_len)) {
            unsigned char *data = secure_buf_data(ctx->buf);
            if (body_len > 0) {
                memmove(data, body, body_len);
                secure_wipe_memory(data + body_len, len - body_len);
            }
            secure_buf_truncate(ctx->buf, body_len);
            len = body_len;
        }
        if (len == 0) {
            capture_free(ctx);
            return;
        }
        const unsigned char *data = secure_buf_const_data(ctx->buf);
        if (!forclip_utf8_valid(data, len) ||
            memchr(data, 0, len) != NULL) {
            if (ctx->user_initiated)
                set_status(app, "El texto no es UTF-8 válido; no se guardó.");
            capture_free(ctx);
            return;
        }
    } else {
        if (!validate_image(ctx->mime, secure_buf_const_data(ctx->buf), len)) {
            if (ctx->user_initiated)
                set_status(app, "No se pudo procesar la imagen copiada.");
            capture_free(ctx);
            return;
        }
    }

    const char *stored_mime = ctx->type == FORCLIP_ENTRY_TEXT
        ? "text/plain;charset=utf-8"
        : ctx->mime;
    gboolean added = FALSE;
    ForclipEntry *entry = history_add(app->history, ctx->type, stored_mime,
                                     ctx->buf, &added);
    ctx->buf = NULL;
    if (entry == NULL) {
        if (ctx->user_initiated)
            set_status(app, "No se pudo guardar la entrada.");
        capture_free(ctx);
        return;
    }

    if (added) {
        app->owned_entry_id = 0;
        set_status(app, "Copia capturada.");
    } else if (ctx->user_initiated) {
        set_status(app, "La copia ya era la más reciente.");
    }
    capture_free(ctx);
    refresh_all(app);
}

static void on_chunk_ready(GObject *source, GAsyncResult *result,
                           gpointer user_data)
{
    (void)source;
    CaptureCtx *ctx = user_data;
    ForclipApp *app = ctx->app;
    GError *error = NULL;
    gssize n = g_input_stream_read_finish(G_INPUT_STREAM(ctx->stream),
                                          result, &error);
    if (n < 0) {
        if (!g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED) &&
            ctx->user_initiated && !ctx->cancelled && app->capture == ctx)
            set_status(app, "No se pudo leer el portapapeles.");
        g_clear_error(&error);
        capture_free(ctx);
        return;
    }
    if (ctx->cancelled) {
        capture_free(ctx);
        return;
    }
    if (n == 0) {
        capture_complete(ctx);
        return;
    }

    size_t max_bytes = ctx->type == FORCLIP_ENTRY_TEXT
        ? MAX_TEXT_BYTES
        : MAX_IMAGE_BYTES;
    size_t current = secure_buf_len(ctx->buf);
    if (current > max_bytes || (size_t)n > max_bytes - current) {
        if (ctx->user_initiated)
            set_status(app, "Se omitió una copia demasiado grande.");
        capture_free(ctx);
        return;
    }

    size_t needed = current + (size_t)n;
    if (!capture_reserve(ctx, needed)) {
        set_status(app, "Sin memoria bloqueada disponible (límite mlock).");
        capture_free(ctx);
        return;
    }
    if (!secure_buf_append(ctx->buf, secure_buf_const_data(ctx->chunk),
                           (size_t)n)) {
        set_status(app, "No se pudo guardar la copia en memoria segura.");
        capture_free(ctx);
        return;
    }
    secure_buf_wipe(ctx->chunk);
    capture_read_next(ctx);
}

static void capture_read_next(CaptureCtx *ctx)
{
    if (ctx->cancelled) {
        capture_free(ctx);
        return;
    }
    unsigned char *chunk = secure_buf_data(ctx->chunk);
    g_input_stream_read_async(ctx->stream, chunk, READ_CHUNK,
                              G_PRIORITY_DEFAULT, ctx->cancellable,
                              on_chunk_ready, ctx);
}

static void on_read_ready(GObject *source, GAsyncResult *result,
                          gpointer user_data)
{
    CaptureCtx *ctx = user_data;
    ForclipApp *app = ctx->app;
    GError *error = NULL;
    const char *out_mime = NULL;
    GInputStream *stream = gdk_clipboard_read_finish(
        GDK_CLIPBOARD(source), result, &out_mime, &error);
    if (stream == NULL) {
        if (!g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED) &&
            ctx->user_initiated && !ctx->cancelled && app->capture == ctx)
            set_status(app, "No se pudo leer el portapapeles.");
        g_clear_error(&error);
        capture_free(ctx);
        return;
    }
    g_clear_error(&error);
    if (ctx->cancelled) {
        g_object_unref(stream);
        capture_free(ctx);
        return;
    }
    ctx->stream = stream;
    capture_read_next(ctx);
}

static void request_capture(ForclipApp *app, gboolean user_initiated)
{
    if (app->shutting_down)
        return;
    if (app->privacy_mode) {
        if (user_initiated)
            set_status(app, "Modo privacidad activo: no se guardan copias.");
        return;
    }
    if (app->capture != NULL) {
        if (user_initiated)
            set_status(app, "Ya se está leyendo el portapapeles.");
        return;
    }
    if (app->clipboard == NULL)
        return;
    if (app->extension_available && app->owned_entry_id != 0) {
        if (user_initiated)
            set_status(app, "El portapapeles ya pertenece a Forclip.");
        return;
    }
    if (gdk_clipboard_is_local(app->clipboard)) {
        if (user_initiated)
            set_status(app, "El portapapeles ya pertenece a Forclip.");
        return;
    }

    /* transfer none: pertenece al portapapeles y no debe liberarse aquí */
    GdkContentFormats *formats = gdk_clipboard_get_formats(app->clipboard);
    if (formats == NULL) {
        if (user_initiated)
            set_status(app, "No hay contenido en el portapapeles.");
        return;
    }
    if (formats_are_sensitive(formats)) {
        if (user_initiated)
            set_status(app, "Contenido sensible: no se leyó ni se guardó.");
        return;
    }

    ForclipEntryType type;
    char *mime = NULL;
    if (!pick_clipboard_mime(formats, &type, &mime)) {
        if (user_initiated)
            set_status(app, "Formato no compatible.");
        return;
    }

    CaptureCtx *ctx = g_new0(CaptureCtx, 1);
    ctx->app = app;
    ctx->type = type;
    ctx->mime = mime;
    ctx->cancellable = g_cancellable_new();
    ctx->user_initiated = user_initiated;
    ctx->buf = app_secure_new(app, type == FORCLIP_ENTRY_TEXT ? 4096 : 65536);
    ctx->chunk = ctx->buf != NULL ? app_secure_new(app, READ_CHUNK) : NULL;
    if (ctx->buf == NULL || ctx->chunk == NULL) {
        set_status(app, "Sin memoria bloqueada disponible (límite mlock).");
        capture_free(ctx);
        return;
    }

    app->capture = ctx;
    const char *mimes[2] = {ctx->mime, NULL};
    gdk_clipboard_read_async(app->clipboard, mimes, G_PRIORITY_DEFAULT,
                             ctx->cancellable, on_read_ready, ctx);
}

static gboolean capture_idle_cb(gpointer user_data)
{
    ForclipApp *app = user_data;
    gboolean user_initiated = app->capture_source_user;
    app->capture_source_id = 0;
    app->capture_source_user = FALSE;
    request_capture(app, user_initiated);
    return G_SOURCE_REMOVE;
}

static void schedule_capture(ForclipApp *app, gboolean user_initiated)
{
    if (app->shutting_down || app->privacy_mode)
        return;
    if (app->capture_source_id != 0) {
        if (user_initiated)
            app->capture_source_user = TRUE;
        return;
    }
    app->capture_source_user = user_initiated;
    app->capture_source_id = g_idle_add(capture_idle_cb, app);
}

static void on_window_active_changed(GObject *object, GParamSpec *pspec,
                                     gpointer user_data)
{
    (void)pspec;
    ForclipApp *app = user_data;
    if (app->shutting_down || app->privacy_mode)
        return;
    if (gtk_window_is_active(GTK_WINDOW(object)))
        schedule_capture(app, FALSE);
}

static void on_window_visible_changed(GObject *object, GParamSpec *pspec,
                                      gpointer user_data)
{
    (void)object;
    (void)pspec;
    ForclipApp *app = user_data;
    if (app->shutting_down)
        return;
    update_tray(app);
}

static void on_clipboard_changed(GdkClipboard *clipboard, gpointer user_data)
{
    ForclipApp *app = user_data;
    if (app->shutting_down)
        return;
    /* La extensión posee el portapapeles al restaurar en Wayland. */
    if (app->extension_available && app->owned_entry_id != 0)
        return;
    if (app->privacy_mode) {
        if (!uses_shell_privacy(app) && !gdk_clipboard_is_local(clipboard))
            schedule_privacy_clear(app, g_get_monotonic_time());
        return;
    }
    if (gdk_clipboard_is_local(clipboard))
        return;
    app->owned_entry_id = 0;
    if (!window_is_active(app))
        return;
    schedule_capture(app, FALSE);
}

static gboolean prune_tick(gpointer user_data)
{
    ForclipApp *app = user_data;
    if (app->shutting_down)
        return G_SOURCE_REMOVE;
    guint removed = history_prune(app->history, g_get_real_time());
    if (removed > 0) {
        if (app->owned_entry_id != 0 &&
            history_find(app->history, app->owned_entry_id) == NULL)
            clear_clipboard_if_owned(app, app->owned_entry_id);
        refresh_all(app);
        if (history_count(app->history) == 0 && !app->privacy_mode)
            set_status(app, "El historial está vacío.");
    }
    return G_SOURCE_CONTINUE;
}

static gboolean on_close_request(GtkWindow *window, gpointer user_data)
{
    ForclipApp *app = user_data;
    if (app->shutting_down)
        return FALSE;
    gtk_widget_set_visible(GTK_WIDGET(window), FALSE);
    return TRUE;
}

static void on_main_window_destroy(GtkWidget *widget, gpointer user_data)
{
    (void)widget;
    ForclipApp *app = user_data;
    if (app == NULL)
        return;
    app->window = NULL;
    app->list_box = NULL;
    app->history_stack = NULL;
    app->privacy_banner = NULL;
    app->capture_button = NULL;
    app->status_label = NULL;
    app->count_label = NULL;
    app->limits_label = NULL;
    app->retention_chip_label = NULL;
    app->privacy_button_label = NULL;
    app->empty_title_label = NULL;
    app->empty_subtitle_label = NULL;
    app->privacy_button = NULL;
    app->window_active_id = 0;
    app->window_visible_id = 0;
}

static void on_settings_privacy_changed(GObject *object, GParamSpec *pspec,
                                        gpointer user_data)
{
    (void)pspec;
    ForclipApp *app = user_data;
    if (app->syncing || app->shutting_down)
        return;
    gboolean active = adw_switch_row_get_active(ADW_SWITCH_ROW(object));
    if (active != app->privacy_mode)
        apply_privacy(app, active);
}

static void on_settings_lock_changed(GObject *object, GParamSpec *pspec,
                                     gpointer user_data)
{
    (void)pspec;
    ForclipApp *app = user_data;
    if (app->syncing || app->shutting_down)
        return;
    app->clear_on_lock = adw_switch_row_get_active(ADW_SWITCH_ROW(object));
    save_settings(app);
    set_status(app, app->clear_on_lock
        ? "Borrado automático al bloquear: activado."
        : "Borrado automático al bloquear: desactivado.");
}

static void on_privacy_seconds_changed(GObject *object, GParamSpec *pspec,
                                       gpointer user_data)
{
    (void)pspec;
    ForclipApp *app = user_data;
    if (app->syncing || app->shutting_down)
        return;

    AdwSpinRow *row = ADW_SPIN_ROW(object);
    guint seconds = CLAMP((guint)(adw_spin_row_get_value(row) + 0.5),
                          MIN_PRIVACY_SECONDS, MAX_PRIVACY_SECONDS);
    if (seconds == app->privacy_seconds)
        return;

    if (app->privacy_mode && uses_shell_privacy(app) &&
        !set_shell_privacy(app, TRUE, seconds)) {
        adw_spin_row_set_value(row, app->privacy_seconds);
        show_settings_error(app, "No se pudo cambiar el plazo de privacidad",
            "Comprueba que «Forclip — Privacidad del portapapeles» esté activa en Extensiones de GNOME.");
        return;
    }

    app->privacy_seconds = seconds;
    save_settings(app);
    if (app->privacy_clear_id != 0)
        schedule_privacy_clear(app, app->private_copy_at);
    sync_controls(app);
}

static void on_autocomplete_seconds_changed(GObject *object, GParamSpec *pspec,
                                            gpointer user_data)
{
    (void)pspec;
    ForclipApp *app = user_data;
    if (app->shutting_down)
        return;

    guint seconds = CLAMP(
        (guint)(adw_spin_row_get_value(ADW_SPIN_ROW(object)) + 0.5),
        MIN_PRIVACY_SECONDS, MAX_PRIVACY_SECONDS);
    if (seconds == app->autocomplete_seconds)
        return;
    app->autocomplete_seconds = seconds;
    save_settings(app);
    if (app->autocomplete_copy != NULL)
        schedule_autocomplete_expiry(app);
}

static void on_retention_value_changed(GObject *object, GParamSpec *pspec,
                                       gpointer user_data)
{
    (void)pspec;
    ForclipApp *app = user_data;
    if (app->syncing || app->shutting_down)
        return;
    guint min_value = 1;
    guint max_value = 1;
    forclip_retention_range(app->retention_unit, &min_value, &max_value);
    double raw = adw_spin_row_get_value(ADW_SPIN_ROW(object));
    guint value = raw > 0 ? (guint)(raw + 0.5) : min_value;
    if (value < min_value)
        value = min_value;
    if (value > max_value)
        value = max_value;
    if (value == app->retention_value)
        return;
    app->retention_value = value;
    save_settings(app);
    apply_limits(app);
    char *ret = forclip_format_retention(app->retention_value,
                                         app->retention_unit);
    char *message = g_strdup_printf("Retención: %s (guardada).",
                                    ret != NULL ? ret : "");
    g_free(ret);
    set_status(app, message);
    g_free(message);
}

static void on_max_items_changed(GObject *object, GParamSpec *pspec,
                                 gpointer user_data)
{
    (void)pspec;
    ForclipApp *app = user_data;
    if (app->syncing || app->shutting_down)
        return;
    double raw = adw_spin_row_get_value(ADW_SPIN_ROW(object));
    guint value = raw > 0 ? (guint)(raw + 0.5) : 1;
    if (value < 1)
        value = 1;
    if (value > MAX_ITEMS)
        value = MAX_ITEMS;
    if (value == app->max_items)
        return;
    app->max_items = value;
    save_settings(app);
    apply_limits(app);
    char *message = g_strdup_printf("Máximo de entradas: %u (guardado).",
                                    app->max_items);
    set_status(app, message);
    g_free(message);
}

static void on_unit_selected(GObject *object, GParamSpec *pspec,
                             gpointer user_data)
{
    (void)pspec;
    ForclipApp *app = user_data;
    if (app->syncing || app->shutting_down)
        return;
    guint selected = adw_combo_row_get_selected(ADW_COMBO_ROW(object));
    ForclipRetentionUnit new_unit = selected == 1
        ? FORCLIP_RETENTION_SECONDS : FORCLIP_RETENTION_MINUTES;
    if (new_unit == app->retention_unit)
        return;

    guint new_value;
    if (new_unit == FORCLIP_RETENTION_SECONDS) {
        guint64 secs = (guint64)app->retention_value * 60u;
        if (secs < 1)
            secs = 1;
        if (secs > 86400)
            secs = 86400;
        new_value = (guint)secs;
    } else {
        guint64 mins = ((guint64)app->retention_value + 30u) / 60u;
        if (mins < 1)
            mins = 1;
        if (mins > 1440)
            mins = 1440;
        new_value = (guint)mins;
    }

    app->retention_unit = new_unit;
    app->retention_value = new_value;
    save_settings(app);
    apply_limits(app);
    char *ret = forclip_format_retention(app->retention_value,
                                         app->retention_unit);
    char *message = g_strdup_printf("Unidad de retención: %s (guardada).",
                                    ret != NULL ? ret : "");
    g_free(ret);
    set_status(app, message);
    g_free(message);
}

static void on_settings_destroy(GtkWidget *widget, gpointer user_data)
{
    (void)widget;
    ForclipApp *app = user_data;
    if (app == NULL)
        return;
    app->settings_window = NULL;
    app->retention_spin = NULL;
    app->unit_combo = NULL;
    app->max_items_spin = NULL;
    app->privacy_switch = NULL;
    app->lock_switch = NULL;
}

static GtkWidget *make_action_row(const char *title, const char *subtitle,
                                  const char *icon_name)
{
    GtkWidget *row = adw_action_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title);
    if (subtitle != NULL)
        adw_action_row_set_subtitle(ADW_ACTION_ROW(row), subtitle);
    if (icon_name != NULL)
        adw_action_row_add_prefix(ADW_ACTION_ROW(row),
                                  make_icon(icon_name, 16));
    return row;
}

static char *autostart_path(void)
{
    return g_build_filename(g_get_user_config_dir(), "autostart",
                            APP_ID ".desktop", NULL);
}

static gboolean autostart_enabled(const char *path)
{
    g_autoptr(GKeyFile) entry = g_key_file_new();
    return g_key_file_load_from_file(entry, path, G_KEY_FILE_NONE, NULL) &&
           !g_key_file_get_boolean(entry, "Desktop Entry", "Hidden", NULL);
}

static void on_autostart_changed(GObject *object, GParamSpec *pspec,
                                 gpointer user_data)
{
    (void)pspec;
    ForclipApp *app = user_data;
    if (app->syncing || app->shutting_down)
        return;

    AdwSwitchRow *row = ADW_SWITCH_ROW(object);
    g_autofree char *path = autostart_path();
    g_autofree char *directory = g_path_get_dirname(path);
    g_autoptr(GError) error = NULL;
    gboolean enabled = adw_switch_row_get_active(row);
    g_autoptr(GKeyFile) entry = g_key_file_new();
    g_key_file_set_string(entry, "Desktop Entry", "Type", "Application");
    g_key_file_set_string(entry, "Desktop Entry", "Name", "Forclip");
    g_key_file_set_string(entry, "Desktop Entry", "Exec", "forclip");
    g_key_file_set_string(entry, "Desktop Entry", "TryExec", "forclip");
    g_key_file_set_boolean(entry, "Desktop Entry", "Hidden", !enabled);
    if (g_mkdir_with_parents(directory, 0700) < 0) {
        int saved_errno = errno;
        g_set_error_literal(&error, G_FILE_ERROR,
                            g_file_error_from_errno(saved_errno),
                            g_strerror(saved_errno));
    } else if (g_key_file_save_to_file(entry, path, &error)) {
        return;
    }

    app->syncing = TRUE;
    adw_switch_row_set_active(row, autostart_enabled(path));
    app->syncing = FALSE;
    show_settings_error(app, "No se pudo guardar el inicio automático",
                        error->message);
}

static void open_settings_window(ForclipApp *app)
{
    if (app == NULL || app->shutting_down)
        return;
    if (app->settings_window != NULL) {
        gtk_window_present(GTK_WINDOW(app->settings_window));
        return;
    }

    GtkWidget *window = adw_window_new();
    app->settings_window = window;
    gtk_window_set_title(GTK_WINDOW(window), "Ajustes — Forclip");
    gtk_window_set_default_size(GTK_WINDOW(window), 520, 680);
    gtk_widget_set_size_request(window, 380, 480);
    gtk_widget_add_css_class(window, "forclip-settings");
    g_signal_connect(window, "destroy",
                     G_CALLBACK(on_settings_destroy), app);

    GtkWidget *toolbar_view = adw_toolbar_view_new();
    GtkWidget *header = adw_header_bar_new();
    adw_header_bar_set_title_widget(ADW_HEADER_BAR(header),
        adw_window_title_new("Ajustes", "Forclip"));
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(toolbar_view), header);

    GtkWidget *page = adw_preferences_page_new();
    adw_preferences_page_set_title(ADW_PREFERENCES_PAGE(page), "Ajustes");
    adw_preferences_page_set_icon_name(ADW_PREFERENCES_PAGE(page),
                                       "preferences-system-symbolic");
    adw_preferences_page_set_description(ADW_PREFERENCES_PAGE(page),
        "Los ajustes se guardan para tu usuario y se restauran al reiniciar.");

    /* Historial en memoria */
    GtkWidget *group_history = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group_history),
                                    "Historial en memoria");
    adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(group_history),
        "El contenido se descarta automáticamente al superar el tiempo o el número de entradas.");

    app->retention_spin = ADW_SPIN_ROW(
        adw_spin_row_new_with_range(1, 1440, 1));
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(app->retention_spin),
                                  "Tiempo de retención");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(app->retention_spin),
                                "Se conservan durante 5 min; después se borran automáticamente.");
    adw_action_row_add_prefix(ADW_ACTION_ROW(app->retention_spin),
                              make_icon("alarm-symbolic", 16));
    adw_spin_row_set_numeric(app->retention_spin, TRUE);
    adw_spin_row_set_value(app->retention_spin,
                           (double)app->retention_value);

    app->unit_combo = ADW_COMBO_ROW(adw_combo_row_new());
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(app->unit_combo),
                                  "Unidad de retención");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(app->unit_combo),
                                "Minutos (1–1440) o segundos (1–86400).");
    adw_action_row_add_prefix(ADW_ACTION_ROW(app->unit_combo),
                              make_icon("document-open-recent-symbolic", 16));
    static const char *const unit_options[] = {"Minutos", "Segundos", NULL};
    GtkStringList *units = gtk_string_list_new(unit_options);
    adw_combo_row_set_model(app->unit_combo, G_LIST_MODEL(units));
    g_object_unref(units);
    adw_combo_row_set_selected(app->unit_combo,
        app->retention_unit == FORCLIP_RETENTION_MINUTES ? 0u : 1u);

    app->max_items_spin = ADW_SPIN_ROW(
        adw_spin_row_new_with_range(1, MAX_ITEMS, 1));
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(app->max_items_spin),
                                  "Entradas máximas");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(app->max_items_spin),
                                "Límite de elementos en memoria (de 1 a 500).");
    adw_action_row_add_prefix(ADW_ACTION_ROW(app->max_items_spin),
                              make_icon("edit-paste-symbolic", 16));
    adw_spin_row_set_numeric(app->max_items_spin, TRUE);
    adw_spin_row_set_value(app->max_items_spin, (double)app->max_items);

    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group_history),
                              GTK_WIDGET(app->retention_spin));
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group_history),
                              GTK_WIDGET(app->unit_combo));
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group_history),
                              GTK_WIDGET(app->max_items_spin));
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page),
                             ADW_PREFERENCES_GROUP(group_history));

    /* Privacidad */
    GtkWidget *group_privacy = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group_privacy),
                                    "Privacidad");
    app->privacy_switch = ADW_SWITCH_ROW(adw_switch_row_new());
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(app->privacy_switch),
                                  "Modo privacidad");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(app->privacy_switch),
                                "Vacía el historial, pausa la captura y borra cada copia al vencer el plazo.");
    adw_action_row_add_prefix(ADW_ACTION_ROW(app->privacy_switch),
                              make_icon("changes-prevent-symbolic", 16));
    adw_switch_row_set_active(app->privacy_switch, app->privacy_mode);

    AdwSpinRow *privacy_seconds = ADW_SPIN_ROW(adw_spin_row_new_with_range(
        MIN_PRIVACY_SECONDS, MAX_PRIVACY_SECONDS, 1));
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(privacy_seconds),
                                  "Borrar después de (segundos)");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(privacy_seconds),
                                "De 1 a 60 segundos desde cada copia.");
    adw_action_row_add_prefix(ADW_ACTION_ROW(privacy_seconds),
                              make_icon("alarm-symbolic", 16));
    adw_spin_row_set_numeric(privacy_seconds, TRUE);
    adw_spin_row_set_value(privacy_seconds, app->privacy_seconds);
    g_signal_connect(privacy_seconds, "notify::value",
                     G_CALLBACK(on_privacy_seconds_changed), app);

    app->lock_switch = ADW_SWITCH_ROW(adw_switch_row_new());
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(app->lock_switch),
                                  "Borrar al bloquear o cerrar sesión");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(app->lock_switch),
                                "Vacía el historial y el portapapeles cuando se bloquea la pantalla o se cierra la sesión.");
    adw_action_row_add_prefix(ADW_ACTION_ROW(app->lock_switch),
                              make_icon("security-high-symbolic", 16));
    adw_switch_row_set_active(app->lock_switch, app->clear_on_lock);

    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group_privacy),
                              GTK_WIDGET(app->privacy_switch));
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group_privacy),
                              GTK_WIDGET(privacy_seconds));
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group_privacy),
                              GTK_WIDGET(app->lock_switch));
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page),
                             ADW_PREFERENCES_GROUP(group_privacy));

    AdwPreferencesGroup *autocomplete = ADW_PREFERENCES_GROUP(adw_preferences_group_new());
    adw_preferences_group_set_title(autocomplete, "Autocompletado");
    adw_preferences_group_set_description(autocomplete,
        "Ctrl+Alt+C guarda la última selección y Ctrl+Alt+V la inserta una sola vez. Requiere la extensión de Forclip (se activa al iniciar).");
    AdwSpinRow *autocomplete_seconds = ADW_SPIN_ROW(adw_spin_row_new_with_range(
        MIN_PRIVACY_SECONDS, MAX_PRIVACY_SECONDS, 1));
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(autocomplete_seconds),
                                  "Borrar después de (segundos)");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(autocomplete_seconds),
                                "De 1 a 60 segundos desde la última copia.");
    adw_spin_row_set_numeric(autocomplete_seconds, TRUE);
    adw_spin_row_set_value(autocomplete_seconds, app->autocomplete_seconds);
    g_signal_connect(autocomplete_seconds, "notify::value",
                     G_CALLBACK(on_autocomplete_seconds_changed), app);
    adw_preferences_group_add(autocomplete, GTK_WIDGET(autocomplete_seconds));
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), autocomplete);

    AdwPreferencesGroup *startup = ADW_PREFERENCES_GROUP(adw_preferences_group_new());
    adw_preferences_group_set_title(startup, "Inicio automático");
    AdwSwitchRow *autostart = ADW_SWITCH_ROW(adw_switch_row_new());
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(autostart),
                                  "Abrir Forclip al iniciar sesión");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(autostart),
                                "Abre la ventana de Forclip al entrar a Fedora.");
    g_autofree char *startup_path = autostart_path();
    adw_switch_row_set_active(autostart, autostart_enabled(startup_path));
    g_signal_connect(autostart, "notify::active",
                     G_CALLBACK(on_autostart_changed), app);
    adw_preferences_group_add(startup, GTK_WIDGET(autostart));
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), startup);

    /* Acciones */
    GtkWidget *group_actions = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group_actions),
                                    "Acciones");

    GtkWidget *clear_row = make_action_row(
        "Borrar historial ahora",
        "Elimina todas las entradas y sobrescribe sus búferes con ceros.",
        "user-trash-symbolic");
    GtkWidget *clear_button = gtk_button_new_with_label("Borrar");
    gtk_widget_add_css_class(clear_button, "pill-button");
    gtk_widget_add_css_class(clear_button, "soft-action");
    gtk_widget_set_valign(clear_button, GTK_ALIGN_CENTER);
    g_signal_connect(clear_button, "clicked",
                     G_CALLBACK(on_clear_clicked), app);
    adw_action_row_add_suffix(ADW_ACTION_ROW(clear_row), clear_button);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group_actions), clear_row);

    GtkWidget *quit_row = make_action_row(
        "Salir de Forclip",
        "Cierra la aplicación, vacía el portapapeles y borra el historial de la memoria.",
        "application-exit-symbolic");
    GtkWidget *quit_button = gtk_button_new_with_label("Salir");
    gtk_widget_add_css_class(quit_button, "pill-button");
    gtk_widget_add_css_class(quit_button, "soft-action");
    gtk_widget_set_valign(quit_button, GTK_ALIGN_CENTER);
    g_signal_connect(quit_button, "clicked",
                     G_CALLBACK(on_quit_clicked), app);
    adw_action_row_add_suffix(ADW_ACTION_ROW(quit_row), quit_button);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group_actions), quit_row);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page),
                             ADW_PREFERENCES_GROUP(group_actions));

    /* Seguridad */
    GtkWidget *group_security = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group_security),
                                    "Seguridad y privacidad");
    adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(group_security),
        "Sin red, sin telemetría y sin registros. El contenido vive en memoria bloqueada (mlock), se excluye de volcados y se sobrescribe con ceros al liberarse. Las imágenes se procesan con glycin y bubblewrap. Solo los ajustes se guardan en ~/.config/forclip/settings.ini; el historial nunca se guarda en disco.");
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page),
                             ADW_PREFERENCES_GROUP(group_security));

    /* Créditos */
    GtkWidget *group_credit = adw_preferences_group_new();
    GtkWidget *credit_row = adw_action_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(credit_row),
                                  "“Creado por Anthony Rios Licea (abismalmx)”");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(credit_row),
                                "Forclip · historial temporal del portapapeles");
    adw_action_row_add_prefix(ADW_ACTION_ROW(credit_row),
                              make_icon(APP_ID, 24));
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(group_credit), credit_row);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page),
                             ADW_PREFERENCES_GROUP(group_credit));

    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(toolbar_view), page);
    adw_window_set_content(ADW_WINDOW(window), toolbar_view);

    g_signal_connect(app->retention_spin, "notify::value",
                     G_CALLBACK(on_retention_value_changed), app);
    g_signal_connect(app->unit_combo, "notify::selected",
                     G_CALLBACK(on_unit_selected), app);
    g_signal_connect(app->max_items_spin, "notify::value",
                     G_CALLBACK(on_max_items_changed), app);
    g_signal_connect(app->privacy_switch, "notify::active",
                     G_CALLBACK(on_settings_privacy_changed), app);
    g_signal_connect(app->lock_switch, "notify::active",
                     G_CALLBACK(on_settings_lock_changed), app);

    sync_controls(app);
    gtk_window_present(GTK_WINDOW(window));
}

static void present_main_window(ForclipApp *app)
{
    if (app == NULL || app->shutting_down)
        return;
    if (app->window == NULL && !ensure_main_window(app))
        return;
    gtk_widget_set_visible(app->window, TRUE);
    gtk_window_unminimize(GTK_WINDOW(app->window));
    gtk_window_present(GTK_WINDOW(app->window));
}

static void quit_app(ForclipApp *app)
{
    if (app == NULL || app->shutting_down)
        return;
    app->shutting_down = TRUE;
    cancel_capture(app);
    history_clear(app->history);
    app->owned_entry_id = 0;
    empty_clipboard(app);
    g_application_quit(G_APPLICATION(app->application));
}

static void tray_cb_open_window(gpointer user_data)
{
    present_main_window(user_data);
}

static void tray_cb_capture(gpointer user_data)
{
    ForclipApp *app = user_data;
    present_main_window(app);
    schedule_capture(app, TRUE);
}

static void tray_cb_set_privacy(gboolean enabled, gpointer user_data)
{
    apply_privacy(user_data, enabled);
}

static void tray_cb_clear(gpointer user_data)
{
    clear_history_now(user_data, NULL);
}

static void tray_cb_open_settings(gpointer user_data)
{
    open_settings_window(user_data);
}

static void tray_cb_restore(guint entry_id, gpointer user_data)
{
    restore_entry(user_data, entry_id);
}

static void tray_cb_quit(gpointer user_data)
{
    quit_app(user_data);
}

static void on_screen_saver_signal(GDBusConnection *connection,
                                   const gchar *sender,
                                   const gchar *object_path,
                                   const gchar *interface_name,
                                   const gchar *signal_name,
                                   GVariant *parameters,
                                   gpointer user_data)
{
    (void)connection; (void)sender; (void)object_path;
    (void)interface_name; (void)signal_name;
    ForclipApp *app = user_data;
    if (app->shutting_down)
        return;
    gboolean active = FALSE;
    if (parameters != NULL &&
        g_variant_is_of_type(parameters, G_VARIANT_TYPE("(b)")))
        g_variant_get(parameters, "(b)", &active);
    app->screen_locked = active;
    if (!active)
        return;
    clear_autocomplete(app);
    if (app->clear_on_lock)
        clear_history_now(app,
            "Pantalla bloqueada: historial y portapapeles borrados.");
}

static void on_session_over_signal(GDBusConnection *connection,
                                   const gchar *sender,
                                   const gchar *object_path,
                                   const gchar *interface_name,
                                   const gchar *signal_name,
                                   GVariant *parameters,
                                   gpointer user_data)
{
    (void)connection; (void)sender; (void)object_path;
    (void)interface_name; (void)signal_name; (void)parameters;
    ForclipApp *app = user_data;
    if (app->shutting_down)
        return;
    clear_autocomplete(app);
    if (app->clear_on_lock)
        clear_history_now(app,
            "Sesión finalizada: historial y portapapeles borrados.");
}

static guint shell_process_id(GDBusConnection *bus)
{
    if (bus == NULL)
        return 0;
    g_autoptr(GVariant) reply = g_dbus_connection_call_sync(
        bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
        "org.freedesktop.DBus", "GetConnectionUnixProcessID",
        g_variant_new("(s)", "org.gnome.Shell"), G_VARIANT_TYPE("(u)"),
        G_DBUS_CALL_FLAGS_NONE, 500, NULL, NULL);
    guint32 pid = 0;
    if (reply != NULL)
        g_variant_get(reply, "(u)", &pid);
    return pid;
}

static void on_autocomplete_requested(GDBusConnection *connection,
                                       const char *sender, const char *path,
                                       const char *interface, const char *signal,
                                       GVariant *parameters, gpointer user_data)
{
    (void)connection; (void)sender; (void)path; (void)interface; (void)signal;
    ForclipApp *app = user_data;
    if (app->shutting_down || app->screen_locked ||
        !g_variant_is_of_type(parameters, G_VARIANT_TYPE("(bux)")))
        return;

    gboolean paste;
    guint pid;
    gint64 requested_at;
    g_variant_get(parameters, "(bux)", &paste, &pid, &requested_at);
    gint64 now = g_get_monotonic_time();
    if (requested_at <= 0 || requested_at > now ||
        now - requested_at > G_TIME_SPAN_SECOND)
        return;

    const char *message;
    // Querying our own widgets through synchronous AT-SPI would block GTK.
    gboolean has_target = pid != 0 && pid != (guint)getpid() &&
        pid != app->shell_pid;
    if (paste) {
        if (app->autocomplete_copy == NULL || now >= app->autocomplete_expires_at) {
            clear_autocomplete(app);
            message = "No hay texto disponible para pegar.";
        } else if (!has_target) {
            message = "Enfoca una aplicación para insertar el texto.";
        } else {
            gint64 expires_at = app->autocomplete_expires_at;
            SecureBuf *copy = g_steal_pointer(&app->autocomplete_copy);
            clear_autocomplete(app);
            gboolean inserted =
                forclip_autocomplete_insert(pid, copy, expires_at);
            secure_buf_free(copy);
            message = inserted ? "Texto insertado. Copia de Forclip borrada."
                               : "No se confirmó la inserción. Copia de Forclip descartada.";
        }
    } else {
        clear_autocomplete(app);
        if (has_target)
            app->autocomplete_copy = forclip_autocomplete_read(pid);
        if (app->autocomplete_copy != NULL) {
            app->autocomplete_copied_at = requested_at;
            schedule_autocomplete_expiry(app);
            message = "Texto listo para insertar una vez.";
        } else if (has_target) {
            message = "No se pudo leer la selección. Selecciona texto en una aplicación accesible.";
        } else {
            message = "Abre una aplicación y selecciona texto para copiar.";
        }
    }

    g_autoptr(GNotification) notification = g_notification_new("Autocompletado de Forclip");
    g_notification_set_body(notification, message);
    g_application_send_notification(G_APPLICATION(app->application),
                                    "autocomplete", notification);
}

static const char clipboard_xml[] =
    "<node>"
    " <interface name='" CLIPBOARD_IFACE "'>"
    "  <method name='IngestClipboard'>"
    "   <arg type='s' name='mime' direction='in'/>"
    "   <arg type='ay' name='data' direction='in'/>"
    "  </method>"
    "  <method name='NoteExternalClipboard'/>"
    " </interface>"
    "</node>";

static gboolean session_name_owned_by(ForclipApp *app, const char *name,
                                      const char *sender)
{
    if (app == NULL || app->session_bus == NULL || name == NULL ||
        sender == NULL || *sender == '\0')
        return FALSE;
    g_autoptr(GVariant) reply = g_dbus_connection_call_sync(
        app->session_bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
        "org.freedesktop.DBus", "GetNameOwner", g_variant_new("(s)", name),
        G_VARIANT_TYPE("(s)"), G_DBUS_CALL_FLAGS_NONE, 500, NULL, NULL);
    if (reply == NULL)
        return FALSE;
    const char *owner = NULL;
    g_variant_get(reply, "(&s)", &owner);
    return g_strcmp0(owner, sender) == 0;
}

static gboolean clipboard_sender_is_extension(ForclipApp *app,
                                              const char *sender)
{
    return session_name_owned_by(app, PRIVACY_BUS, sender) &&
           session_name_owned_by(app, "org.gnome.Shell", sender);
}

static void ingest_external_clipboard(ForclipApp *app, const char *mime,
                                      const guchar *data, gsize len)
{
    if (app == NULL || app->shutting_down || app->privacy_mode ||
        app->screen_locked)
        return;
    if (mime == NULL || data == NULL || len == 0)
        return;
    if (forclip_mime_is_sensitive(mime))
        return;

    ForclipEntryType type;
    const char *stored_mime = NULL;
    SecureBuf *buf = NULL;

    if (forclip_mime_is_text(mime)) {
        if (len > MAX_TEXT_BYTES)
            return;
        const unsigned char *body = data;
        size_t body_len = len;
        forclip_utf8_strip_bom(&body, &body_len);
        if (body_len == 0 || !forclip_utf8_valid(body, body_len) ||
            memchr(body, 0, body_len) != NULL)
            return;
        buf = app_secure_new(app, body_len);
        if (buf == NULL)
            return;
        if (!secure_buf_append(buf, body, body_len)) {
            secure_buf_free(buf);
            return;
        }
        type = FORCLIP_ENTRY_TEXT;
        stored_mime = "text/plain;charset=utf-8";
    } else if (forclip_mime_is_image(mime)) {
        if (len > MAX_IMAGE_BYTES)
            return;
        char *lower = g_ascii_strdown(mime, -1);
        gboolean is_png = lower != NULL && g_str_has_prefix(lower, "image/png");
        g_free(lower);
        stored_mime = is_png ? "image/png" : "image/jpeg";
        if (!validate_image(stored_mime, data, len))
            return;
        buf = app_secure_new(app, len);
        if (buf == NULL)
            return;
        if (!secure_buf_append(buf, data, len)) {
            secure_buf_free(buf);
            return;
        }
        type = FORCLIP_ENTRY_IMAGE;
    } else {
        return;
    }

    gboolean added = FALSE;
    ForclipEntry *entry = history_add(app->history, type, stored_mime, buf,
                                      &added);
    if (entry == NULL)
        return;
    if (added) {
        app->owned_entry_id = 0;
        set_status(app, "Copia capturada.");
        refresh_all(app);
    }
}

static void clipboard_method_call(GDBusConnection *connection,
                                  const gchar *sender,
                                  const gchar *object_path,
                                  const gchar *interface_name,
                                  const gchar *method_name,
                                  GVariant *parameters,
                                  GDBusMethodInvocation *invocation,
                                  gpointer user_data)
{
    (void)connection; (void)object_path; (void)interface_name;
    ForclipApp *app = user_data;
    if (!clipboard_sender_is_extension(app, sender)) {
        g_dbus_method_invocation_return_dbus_error(
            invocation, "org.freedesktop.DBus.Error.AccessDenied",
            "Solo la extensión de Forclip puede enviar contenido.");
        return;
    }

    if (g_strcmp0(method_name, "NoteExternalClipboard") == 0) {
        if (app != NULL && !app->shutting_down && app->owned_entry_id != 0) {
            app->owned_entry_id = 0;
            refresh_all(app);
        }
        g_dbus_method_invocation_return_value(invocation, NULL);
        return;
    }

    if (g_strcmp0(method_name, "IngestClipboard") == 0) {
        const char *mime = NULL;
        GVariant *payload = NULL;
        g_variant_get(parameters, "(&s@ay)", &mime, &payload);
        if (payload != NULL) {
            gsize len = 0;
            const guchar *bytes = g_variant_get_fixed_array(payload, &len, 1);
            ingest_external_clipboard(app, mime, bytes, len);
            g_variant_unref(payload);
        }
        g_dbus_method_invocation_return_value(invocation, NULL);
        return;
    }

    g_dbus_method_invocation_return_dbus_error(
        invocation, "org.freedesktop.DBus.Error.UnknownMethod",
        "Método desconocido.");
}

static const GDBusInterfaceVTable clipboard_vtable = {
    .method_call = clipboard_method_call,
};

static void on_enable_extension_done(GObject *source, GAsyncResult *result,
                                     gpointer user_data)
{
    (void)user_data;
    GError *error = NULL;
    GVariant *reply = g_dbus_connection_call_finish(
        G_DBUS_CONNECTION(source), result, &error);
    if (reply != NULL)
        g_variant_unref(reply);
    g_clear_error(&error);
}

static void request_enable_extension(GDBusConnection *bus)
{
    if (bus == NULL)
        return;
    g_dbus_connection_call(
        bus, "org.gnome.Shell.Extensions", "/org/gnome/Shell/Extensions",
        "org.gnome.Shell.Extensions", "EnableExtension",
        g_variant_new("(s)", EXTENSION_UUID), G_VARIANT_TYPE("(b)"),
        G_DBUS_CALL_FLAGS_NONE, 3000, NULL, on_enable_extension_done, NULL);
}

static void setup_tray_and_signals(ForclipApp *app)
{
    if (app->session_bus != NULL)
        return;
    GDBusConnection *bus = g_application_get_dbus_connection(
        G_APPLICATION(app->application));
    if (bus == NULL)
        return;
    app->session_bus = g_object_ref(bus);
    app->shell_pid = shell_process_id(bus);
    app->privacy_watch = g_bus_watch_name_on_connection(
        bus, PRIVACY_BUS, G_BUS_NAME_WATCHER_FLAGS_NONE,
        on_privacy_helper_appeared, on_privacy_helper_vanished, app, NULL);
    app->autocomplete_sub = g_dbus_connection_signal_subscribe(
        bus, "org.gnome.Shell", PRIVACY_BUS, "AutocompleteRequested",
        PRIVACY_PATH, NULL, G_DBUS_SIGNAL_FLAGS_NONE,
        on_autocomplete_requested, app, NULL);

    app->screen_saver_sub = g_dbus_connection_signal_subscribe(
        bus, "org.gnome.ScreenSaver", "org.gnome.ScreenSaver",
        "ActiveChanged", "/org/gnome/ScreenSaver", NULL,
        G_DBUS_SIGNAL_FLAGS_NONE, on_screen_saver_signal, app, NULL);
    app->session_over_sub = g_dbus_connection_signal_subscribe(
        bus, "org.gnome.SessionManager", "org.gnome.SessionManager",
        "SessionOver", "/org/gnome/SessionManager", NULL,
        G_DBUS_SIGNAL_FLAGS_NONE, on_session_over_signal, app, NULL);

    if (app->clipboard_registration_id == 0) {
        GError *error = NULL;
        GDBusNodeInfo *node = g_dbus_node_info_new_for_xml(clipboard_xml,
                                                           &error);
        if (node != NULL) {
            app->clipboard_registration_id =
                g_dbus_connection_register_object(
                    bus, CLIPBOARD_PATH, node->interfaces[0],
                    &clipboard_vtable, app, NULL, &error);
            g_dbus_node_info_unref(node);
        }
        g_clear_error(&error);
    }

    request_enable_extension(bus);

    ForclipTrayCallbacks callbacks = {
        .open_window = tray_cb_open_window,
        .capture_clipboard = tray_cb_capture,
        .set_privacy = tray_cb_set_privacy,
        .clear_history = tray_cb_clear,
        .open_settings = tray_cb_open_settings,
        .restore_entry = tray_cb_restore,
        .quit = tray_cb_quit,
    };
    app->tray = forclip_tray_new(bus, &callbacks, app);
    update_tray(app);
}

static void build_main_window(ForclipApp *app)
{
    app->window = adw_application_window_new(
        GTK_APPLICATION(app->application));
    GtkWindow *window = GTK_WINDOW(app->window);
    gtk_window_set_title(window, "Forclip");
    gtk_window_set_default_size(window, 620, 760);
    gtk_widget_set_size_request(app->window, 440, 520);
    gtk_widget_add_css_class(app->window, "forclip-window");
    g_signal_connect(app->window, "close-request",
                     G_CALLBACK(on_close_request), app);

    GtkWidget *toolbar_view = adw_toolbar_view_new();
    GtkWidget *header = adw_header_bar_new();

    GtkWidget *title_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_valign(title_box, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(title_box), make_icon(APP_ID, 24));
    gtk_box_append(GTK_BOX(title_box),
                   adw_window_title_new("Forclip", "Historial del portapapeles"));
    adw_header_bar_set_title_widget(ADW_HEADER_BAR(header), title_box);

    GtkWidget *settings_button = make_icon_button(
        "preferences-system-symbolic", "Ajustes", "Ajustes");
    g_signal_connect(settings_button, "clicked",
                     G_CALLBACK(on_settings_clicked), app);
    adw_header_bar_pack_end(ADW_HEADER_BAR(header), settings_button);
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(toolbar_view), header);

    GtkWidget *clamp = adw_clamp_new();
    adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 720);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(root, "forclip-root");
    gtk_widget_set_vexpand(root, TRUE);
    gtk_widget_set_margin_top(root, 18);
    gtk_widget_set_margin_bottom(root, 16);
    gtk_widget_set_margin_start(root, 18);
    gtk_widget_set_margin_end(root, 18);

    /* Tarjeta hero con logo */
    GtkWidget *hero = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_add_css_class(hero, "hero-card");

    GtkWidget *hero_top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    GtkWidget *brand_tile = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(brand_tile, "brand-tile");
    gtk_widget_set_valign(brand_tile, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(brand_tile), make_icon(APP_ID, 64));
    gtk_box_append(GTK_BOX(hero_top), brand_tile);

    GtkWidget *hero_text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_widget_set_hexpand(hero_text, TRUE);
    gtk_widget_set_valign(hero_text, GTK_ALIGN_CENTER);

    GtkWidget *hero_title = gtk_label_new("Forclip");
    gtk_label_set_xalign(GTK_LABEL(hero_title), 0.0f);
    gtk_widget_add_css_class(hero_title, "hero-title");
    gtk_box_append(GTK_BOX(hero_text), hero_title);

    GtkWidget *hero_subtitle = gtk_label_new(
        "Tu portapapeles, con memoria segura y privada");
    gtk_label_set_xalign(GTK_LABEL(hero_subtitle), 0.0f);
    gtk_label_set_wrap(GTK_LABEL(hero_subtitle), TRUE);
    gtk_widget_add_css_class(hero_subtitle, "hero-subtitle");
    gtk_box_append(GTK_BOX(hero_text), hero_subtitle);

    GtkWidget *chips = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(chips),
        make_chip("text-x-generic-symbolic", "0 elementos",
                  &app->count_label));
    gtk_box_append(GTK_BOX(chips),
        make_chip("document-open-recent-symbolic", "5 min",
                  &app->retention_chip_label));
    gtk_box_append(GTK_BOX(hero_text), chips);
    gtk_box_append(GTK_BOX(hero_top), hero_text);
    gtk_box_append(GTK_BOX(hero), hero_top);

    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    app->capture_button = make_pill_button(
        "edit-paste-symbolic", "Capturar ahora", "brand-action");
    gtk_widget_set_tooltip_text(app->capture_button,
                                "Leer el portapapeles y guardarlo en memoria");
    g_signal_connect(app->capture_button, "clicked",
                     G_CALLBACK(on_capture_clicked), app);
    gtk_box_append(GTK_BOX(actions), app->capture_button);

    GtkWidget *clear_button = make_pill_button(
        "user-trash-symbolic", "Borrar historial", "soft-action");
    gtk_widget_set_tooltip_text(clear_button,
                                "Eliminar todas las entradas y vaciar el portapapeles");
    g_signal_connect(clear_button, "clicked",
                     G_CALLBACK(on_clear_clicked), app);
    gtk_box_append(GTK_BOX(actions), clear_button);

    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(actions), spacer);

    app->privacy_button = GTK_TOGGLE_BUTTON(gtk_toggle_button_new());
    gtk_widget_add_css_class(GTK_WIDGET(app->privacy_button), "privacy-pill");
    gtk_button_set_child(GTK_BUTTON(app->privacy_button),
        make_pill_content("changes-prevent-symbolic", "Modo privacidad",
                          &app->privacy_button_label));
    g_signal_connect(app->privacy_button, "toggled",
                     G_CALLBACK(on_privacy_button_toggled), app);
    gtk_box_append(GTK_BOX(actions), GTK_WIDGET(app->privacy_button));
    gtk_box_append(GTK_BOX(hero), actions);
    gtk_box_append(GTK_BOX(root), hero);

    /* Aviso de privacidad */
    app->privacy_banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(app->privacy_banner, "privacy-banner");
    GtkWidget *banner_icon = make_icon("changes-prevent-symbolic", 20);
    gtk_widget_add_css_class(banner_icon, "privacy-banner-icon");
    gtk_widget_set_valign(banner_icon, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(app->privacy_banner), banner_icon);
    GtkWidget *banner_text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_hexpand(banner_text, TRUE);
    GtkWidget *banner_title = gtk_label_new("Modo privacidad activo");
    gtk_label_set_xalign(GTK_LABEL(banner_title), 0.0f);
    gtk_widget_add_css_class(banner_title, "banner-title");
    GtkWidget *banner_subtitle = gtk_label_new(
        "Forclip deja de guardar copias mientras el modo privacidad está activo.");
    gtk_label_set_xalign(GTK_LABEL(banner_subtitle), 0.0f);
    gtk_label_set_wrap(GTK_LABEL(banner_subtitle), TRUE);
    gtk_widget_add_css_class(banner_subtitle, "banner-subtitle");
    gtk_box_append(GTK_BOX(banner_text), banner_title);
    gtk_box_append(GTK_BOX(banner_text), banner_subtitle);
    gtk_box_append(GTK_BOX(app->privacy_banner), banner_text);
    gtk_widget_set_visible(app->privacy_banner, FALSE);
    gtk_box_append(GTK_BOX(root), app->privacy_banner);

    /* Encabezado del historial */
    GtkWidget *section = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *section_title = gtk_label_new("Historial reciente");
    gtk_label_set_xalign(GTK_LABEL(section_title), 0.0f);
    gtk_widget_set_hexpand(section_title, TRUE);
    gtk_widget_add_css_class(section_title, "section-title");
    gtk_box_append(GTK_BOX(section), section_title);
    app->limits_label = GTK_LABEL(gtk_label_new("Máx. 50 · 5 min"));
    gtk_label_set_xalign(app->limits_label, 1.0f);
    gtk_widget_add_css_class(GTK_WIDGET(app->limits_label), "section-meta");
    gtk_box_append(GTK_BOX(section), GTK_WIDGET(app->limits_label));
    gtk_box_append(GTK_BOX(root), section);

    /* Contenido: vacío o lista */
    app->history_stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(app->history_stack),
                                  GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_widget_set_vexpand(app->history_stack, TRUE);

    GtkWidget *empty = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(empty, "empty-state");
    gtk_widget_set_valign(empty, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(empty, GTK_ALIGN_CENTER);
    gtk_widget_set_vexpand(empty, TRUE);
    gtk_widget_set_margin_top(empty, 16);
    gtk_widget_set_margin_bottom(empty, 16);

    GtkWidget *empty_tile = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(empty_tile, "empty-tile");
    gtk_widget_set_halign(empty_tile, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(empty_tile), make_icon(APP_ID, 84));
    gtk_box_append(GTK_BOX(empty), empty_tile);

    app->empty_title_label = GTK_LABEL(
        gtk_label_new("Aún no hay nada guardado"));
    gtk_label_set_justify(app->empty_title_label, GTK_JUSTIFY_CENTER);
    gtk_widget_add_css_class(GTK_WIDGET(app->empty_title_label),
                             "empty-title");
    gtk_box_append(GTK_BOX(empty), GTK_WIDGET(app->empty_title_label));

    app->empty_subtitle_label = GTK_LABEL(gtk_label_new(
        "Copia texto o una imagen y aparecerá aquí. Todo se guarda solo en memoria y se borra al salir."));
    gtk_label_set_wrap(app->empty_subtitle_label, TRUE);
    gtk_label_set_justify(app->empty_subtitle_label, GTK_JUSTIFY_CENTER);
    gtk_label_set_max_width_chars(app->empty_subtitle_label, 44);
    gtk_widget_add_css_class(GTK_WIDGET(app->empty_subtitle_label),
                             "empty-subtitle");
    gtk_box_append(GTK_BOX(empty), GTK_WIDGET(app->empty_subtitle_label));

    gtk_stack_add_named(GTK_STACK(app->history_stack), empty, "empty");

    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_widget_add_css_class(scrolled, "history-scroll");
    app->list_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_hexpand(app->list_box, TRUE);
    gtk_widget_set_valign(app->list_box, GTK_ALIGN_START);
    gtk_widget_set_margin_top(app->list_box, 2);
    gtk_widget_set_margin_bottom(app->list_box, 6);
    gtk_widget_set_margin_start(app->list_box, 1);
    gtk_widget_set_margin_end(app->list_box, 1);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled),
                                  app->list_box);
    gtk_stack_add_named(GTK_STACK(app->history_stack), scrolled, "list");

    gtk_box_append(GTK_BOX(root), app->history_stack);

    /* Barra de estado */
    GtkWidget *status_strip = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(status_strip, "status-strip");
    GtkWidget *status_icon = make_icon("dialog-information-symbolic", 16);
    gtk_widget_set_valign(status_icon, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(status_strip), status_icon);
    app->status_label = GTK_LABEL(gtk_label_new(
        "Listo para capturar. Al cerrar esta ventana, Forclip sigue en la barra superior."));
    gtk_label_set_xalign(app->status_label, 0.0f);
    gtk_label_set_wrap(app->status_label, TRUE);
    gtk_widget_set_hexpand(GTK_WIDGET(app->status_label), TRUE);
    gtk_widget_add_css_class(GTK_WIDGET(app->status_label), "status-text");
    gtk_box_append(GTK_BOX(status_strip), GTK_WIDGET(app->status_label));
    gtk_box_append(GTK_BOX(root), status_strip);

    /* Cita al pie */
    GtkWidget *quote = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(quote, "quote-box");
    gtk_widget_set_halign(quote, GTK_ALIGN_START);
    GtkWidget *quote_label = gtk_label_new("“Creado por Anthony Rios Licea (abismalmx)”");
    gtk_label_set_xalign(GTK_LABEL(quote_label), 0.0f);
    gtk_widget_add_css_class(quote_label, "quote-text");
    gtk_box_append(GTK_BOX(quote), quote_label);
    gtk_box_append(GTK_BOX(root), quote);

    adw_clamp_set_child(ADW_CLAMP(clamp), root);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(toolbar_view), clamp);
    adw_application_window_set_content(ADW_APPLICATION_WINDOW(app->window),
                                       toolbar_view);
}

static gboolean ensure_main_window(ForclipApp *app)
{
    if (app == NULL || app->shutting_down)
        return FALSE;
    if (app->window != NULL)
        return TRUE;

    build_main_window(app);
    g_signal_connect(app->window, "destroy",
                     G_CALLBACK(on_main_window_destroy), app);

    GdkDisplay *display = gtk_widget_get_display(app->window);
    if (app->clipboard == NULL)
        app->clipboard = gdk_display_get_clipboard(display);
    if (app->clipboard != NULL && app->clipboard_changed_id == 0) {
        app->clipboard_changed_id = g_signal_connect(
            app->clipboard, "changed", G_CALLBACK(on_clipboard_changed), app);
    }
    app->window_active_id = g_signal_connect(
        app->window, "notify::is-active",
        G_CALLBACK(on_window_active_changed), app);
    app->window_visible_id = g_signal_connect(
        app->window, "notify::visible",
        G_CALLBACK(on_window_visible_changed), app);
    if (app->prune_id == 0)
        app->prune_id = g_timeout_add_seconds(1, prune_tick, app);
    setup_tray_and_signals(app);
    refresh_all(app);
    return TRUE;
}

static void forclip_activate(GApplication *gapplication, gpointer user_data)
{
    (void)gapplication;
    ForclipApp *app = user_data;
    if (app->shutting_down)
        return;
    if (!ensure_main_window(app))
        return;
    present_main_window(app);
    schedule_capture(app, FALSE);
}

static void forclip_shutdown(GApplication *gapplication, gpointer user_data)
{
    (void)gapplication;
    ForclipApp *app = user_data;
    app->shutting_down = TRUE;
    clear_privacy_timer(app);
    clear_autocomplete(app);
    if (app->privacy_watch != 0) {
        g_bus_unwatch_name(app->privacy_watch);
        app->privacy_watch = 0;
    }
    if (app->privacy_mode) {
        if (uses_shell_privacy(app))
            set_shell_privacy(app, FALSE, app->privacy_seconds);
        else if (app->clipboard != NULL)
            gdk_clipboard_set_text(app->clipboard, "");
    }

    if (app->capture_source_id != 0) {
        g_source_remove(app->capture_source_id);
        app->capture_source_id = 0;
    }
    if (app->prune_id != 0) {
        g_source_remove(app->prune_id);
        app->prune_id = 0;
    }
    if (app->clipboard != NULL && app->clipboard_changed_id != 0) {
        g_signal_handler_disconnect(app->clipboard, app->clipboard_changed_id);
        app->clipboard_changed_id = 0;
    }
    if (app->window != NULL) {
        if (app->window_active_id != 0) {
            g_signal_handler_disconnect(app->window, app->window_active_id);
            app->window_active_id = 0;
        }
        if (app->window_visible_id != 0) {
            g_signal_handler_disconnect(app->window, app->window_visible_id);
            app->window_visible_id = 0;
        }
    }
    if (app->capture != NULL) {
        app->capture->cancelled = TRUE;
        g_cancellable_cancel(app->capture->cancellable);
    }
    if (app->tray != NULL) {
        forclip_tray_free(app->tray);
        app->tray = NULL;
    }
    if (app->session_bus != NULL) {
        if (app->clipboard_registration_id != 0) {
            g_dbus_connection_unregister_object(
                app->session_bus, app->clipboard_registration_id);
            app->clipboard_registration_id = 0;
        }
        if (app->autocomplete_sub != 0)
            g_dbus_connection_signal_unsubscribe(app->session_bus,
                                                 app->autocomplete_sub);
        if (app->screen_saver_sub != 0) {
            g_dbus_connection_signal_unsubscribe(app->session_bus,
                                                 app->screen_saver_sub);
            app->screen_saver_sub = 0;
        }
        if (app->session_over_sub != 0) {
            g_dbus_connection_signal_unsubscribe(app->session_bus,
                                                 app->session_over_sub);
            app->session_over_sub = 0;
        }
        g_clear_object(&app->session_bus);
    }
    g_clear_pointer(&app->tray_icons, g_hash_table_unref);
    history_clear(app->history);

    if (app->settings_window != NULL) {
        GtkWidget *settings = app->settings_window;
        app->settings_window = NULL;
        app->retention_spin = NULL;
        app->unit_combo = NULL;
        app->max_items_spin = NULL;
        app->privacy_switch = NULL;
        app->lock_switch = NULL;
        g_signal_handlers_disconnect_by_data(settings, app);
        gtk_window_destroy(GTK_WINDOW(settings));
    }
    if (app->window != NULL) {
        GtkWidget *window = app->window;
        app->window = NULL;
        gtk_window_destroy(GTK_WINDOW(window));
    }
}

static void forclip_app_free(ForclipApp *app)
{
    if (app == NULL)
        return;
    if (app->capture != NULL)
        capture_free(app->capture);
    if (app->tray != NULL) {
        forclip_tray_free(app->tray);
        app->tray = NULL;
    }
    if (app->session_bus != NULL)
        g_clear_object(&app->session_bus);
    g_clear_pointer(&app->tray_icons, g_hash_table_unref);
    if (app->interface_settings != NULL) {
        if (app->interface_settings_changed_id != 0)
            g_clear_signal_handler(&app->interface_settings_changed_id,
                                   app->interface_settings);
        g_clear_object(&app->interface_settings);
    }
    if (app->history != NULL) {
        history_clear(app->history);
        history_free(app->history);
    }
    secure_wipe_memory(app, sizeof(*app));
    g_free(app);
}

static gboolean on_unix_signal(gpointer user_data)
{
    GApplication *gapplication = user_data;
    g_application_quit(gapplication);
    return G_SOURCE_REMOVE;
}

static void apply_system_color_scheme(ForclipApp *app)
{
    if (app == NULL || app->interface_settings == NULL)
        return;
    char *scheme = g_settings_get_string(app->interface_settings,
                                         "color-scheme");
    AdwStyleManager *manager = adw_style_manager_get_default();
    if (scheme != NULL && g_strcmp0(scheme, "prefer-dark") == 0)
        adw_style_manager_set_color_scheme(manager, ADW_COLOR_SCHEME_FORCE_DARK);
    else
        adw_style_manager_set_color_scheme(manager, ADW_COLOR_SCHEME_FORCE_LIGHT);
    g_free(scheme);
}

static void on_system_color_scheme_changed(GSettings *settings, const char *key,
                                           gpointer user_data)
{
    (void)settings;
    (void)key;
    ForclipApp *app = user_data;
    if (app == NULL || app->shutting_down)
        return;
    apply_system_color_scheme(app);
}

static void forclip_startup(GApplication *application, gpointer user_data)
{
    (void)application;
    ForclipApp *app = user_data;
    GdkDisplay *display = gdk_display_get_default();
    if (display == NULL)
        return;
    if (app != NULL) {
        GSettingsSchemaSource *source = g_settings_schema_source_get_default();
        GSettingsSchema *schema = source != NULL
            ? g_settings_schema_source_lookup(
                  source, "org.gnome.desktop.interface", TRUE)
            : NULL;
        if (schema != NULL) {
            g_settings_schema_unref(schema);
            app->interface_settings =
                g_settings_new("org.gnome.desktop.interface");
            apply_system_color_scheme(app);
            app->interface_settings_changed_id = g_signal_connect(
                app->interface_settings, "changed::color-scheme",
                G_CALLBACK(on_system_color_scheme_changed), app);
        } else {
            adw_style_manager_set_color_scheme(
                adw_style_manager_get_default(), ADW_COLOR_SCHEME_DEFAULT);
        }
    }
    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(provider, forclip_css);
    gtk_style_context_add_provider_for_display(
        display, GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
}

int main(int argc, char **argv)
{
    if (argc == 2 && (strcmp(argv[1], "--version") == 0)) {
        g_print("Forclip %s\n", APP_VERSION);
        return 0;
    }

    secure_runtime_init();

    ForclipSettings saved;
    forclip_settings_defaults(&saved);
    g_autofree char *settings_path = forclip_settings_path();
    forclip_settings_load(&saved, settings_path);

    ForclipApp *app = g_new0(ForclipApp, 1);
    app->retention_value = saved.retention_value;
    app->privacy_seconds = saved.privacy_seconds;
    app->autocomplete_seconds = saved.autocomplete_seconds;
    app->retention_unit = saved.retention_unit;
    app->max_items = saved.max_items;
    app->clear_on_lock = saved.clear_on_lock;
    app->privacy_mode = saved.privacy_mode;
    app->tray_icons = g_hash_table_new_full(
        g_direct_hash, g_direct_equal, NULL, (GDestroyNotify)g_bytes_unref);
    app->history = history_new(
        app->max_items,
        forclip_retention_seconds(app->retention_value, app->retention_unit),
        MAX_HISTORY_BYTES);

    app->application = adw_application_new(APP_ID,
                                           G_APPLICATION_DEFAULT_FLAGS);
    GApplication *gapplication = G_APPLICATION(app->application);
    g_signal_connect(gapplication, "startup",
                     G_CALLBACK(forclip_startup), app);
    g_signal_connect(gapplication, "activate",
                     G_CALLBACK(forclip_activate), app);
    g_signal_connect(gapplication, "shutdown",
                     G_CALLBACK(forclip_shutdown), app);
    g_unix_signal_add(SIGINT, on_unix_signal, gapplication);
    g_unix_signal_add(SIGTERM, on_unix_signal, gapplication);
    g_unix_signal_add(SIGHUP, on_unix_signal, gapplication);

    int status = g_application_run(gapplication, argc, argv);
    g_object_unref(app->application);
    forclip_app_free(app);
    return status;
}
