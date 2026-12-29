// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#ifndef FORCLIP_TRAY_H
#define FORCLIP_TRAY_H

#include <gio/gio.h>

typedef struct ForclipTray ForclipTray;

typedef struct {
    guint id;
    const char *label;
    gboolean image;
    const unsigned char *icon_data;
    gsize icon_data_len;
} ForclipTrayEntry;

typedef struct {
    void (*open_window)(gpointer user_data);
    void (*capture_clipboard)(gpointer user_data);
    void (*set_privacy)(gboolean enabled, gpointer user_data);
    void (*clear_history)(gpointer user_data);
    void (*open_settings)(gpointer user_data);
    void (*restore_entry)(guint entry_id, gpointer user_data);
    void (*quit)(gpointer user_data);
} ForclipTrayCallbacks;

ForclipTray *forclip_tray_new(GDBusConnection *bus,
                              const ForclipTrayCallbacks *callbacks,
                              gpointer user_data);
void forclip_tray_free(ForclipTray *tray);
void forclip_tray_update(ForclipTray *tray, gboolean privacy_mode,
                         gboolean window_visible,
                         const ForclipTrayEntry *entries, guint n_entries,
                         guint total_count);

#endif
