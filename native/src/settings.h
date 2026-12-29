// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#ifndef FORCLIP_SETTINGS_H
#define FORCLIP_SETTINGS_H

#include <glib.h>

#include "util.h"

#define FORCLIP_SETTINGS_DEFAULT_RETENTION_VALUE 5u
#define FORCLIP_SETTINGS_DEFAULT_RETENTION_UNIT FORCLIP_RETENTION_MINUTES
#define FORCLIP_SETTINGS_DEFAULT_MAX_ITEMS 50u
#define FORCLIP_SETTINGS_MAX_ITEMS 500u
#define FORCLIP_SETTINGS_DEFAULT_PRIVACY_SECONDS 5u
#define FORCLIP_SETTINGS_DEFAULT_AUTOCOMPLETE_SECONDS 5u
#define FORCLIP_SETTINGS_MIN_SECONDS 1u
#define FORCLIP_SETTINGS_MAX_SECONDS 60u

typedef struct ForclipSettings {
    guint retention_value;
    ForclipRetentionUnit retention_unit;
    guint max_items;
    guint privacy_seconds;
    guint autocomplete_seconds;
    gboolean clear_on_lock;
    gboolean privacy_mode;
} ForclipSettings;

void forclip_settings_defaults(ForclipSettings *settings);
char *forclip_settings_path(void);
gboolean forclip_settings_load(ForclipSettings *settings, const char *path);
gboolean forclip_settings_save(const ForclipSettings *settings,
                               const char *path, GError **error);

#endif
