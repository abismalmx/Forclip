// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "settings.h"

#include <errno.h>
#include <glib/gstdio.h>
#include <sys/stat.h>

#define SETTINGS_GROUP "Forclip"

void forclip_settings_defaults(ForclipSettings *settings)
{
    if (settings == NULL)
        return;
    settings->retention_value = FORCLIP_SETTINGS_DEFAULT_RETENTION_VALUE;
    settings->retention_unit = FORCLIP_SETTINGS_DEFAULT_RETENTION_UNIT;
    settings->max_items = FORCLIP_SETTINGS_DEFAULT_MAX_ITEMS;
    settings->privacy_seconds = FORCLIP_SETTINGS_DEFAULT_PRIVACY_SECONDS;
    settings->autocomplete_seconds =
        FORCLIP_SETTINGS_DEFAULT_AUTOCOMPLETE_SECONDS;
    settings->clear_on_lock = TRUE;
    settings->privacy_mode = FALSE;
}

char *forclip_settings_path(void)
{
    return g_build_filename(g_get_user_config_dir(), "forclip",
                            "settings.ini", NULL);
}

static gboolean read_uint(GKeyFile *keyfile, const char *key, guint *out)
{
    if (!g_key_file_has_key(keyfile, SETTINGS_GROUP, key, NULL))
        return FALSE;
    GError *error = NULL;
    int value = g_key_file_get_integer(keyfile, SETTINGS_GROUP, key, &error);
    if (error != NULL) {
        g_clear_error(&error);
        return FALSE;
    }
    if (value < 0)
        return FALSE;
    *out = (guint)value;
    return TRUE;
}

static gboolean read_bool(GKeyFile *keyfile, const char *key, gboolean *out)
{
    if (!g_key_file_has_key(keyfile, SETTINGS_GROUP, key, NULL))
        return FALSE;
    GError *error = NULL;
    gboolean value = g_key_file_get_boolean(keyfile, SETTINGS_GROUP, key,
                                            &error);
    if (error != NULL) {
        g_clear_error(&error);
        return FALSE;
    }
    *out = value;
    return TRUE;
}

gboolean forclip_settings_load(ForclipSettings *settings, const char *path)
{
    if (settings == NULL || path == NULL)
        return FALSE;

    g_autoptr(GKeyFile) keyfile = g_key_file_new();
    if (!g_key_file_load_from_file(keyfile, path, G_KEY_FILE_NONE, NULL))
        return FALSE;

    guint value = 0;
    if (read_uint(keyfile, "retention-value", &value))
        settings->retention_value = value;
    g_autofree char *unit = g_key_file_get_string(keyfile, SETTINGS_GROUP,
                                                  "retention-unit", NULL);
    if (g_strcmp0(unit, "seconds") == 0)
        settings->retention_unit = FORCLIP_RETENTION_SECONDS;
    else if (g_strcmp0(unit, "minutes") == 0)
        settings->retention_unit = FORCLIP_RETENTION_MINUTES;
    if (read_uint(keyfile, "max-items", &value))
        settings->max_items = value;
    if (read_uint(keyfile, "privacy-seconds", &value))
        settings->privacy_seconds = value;
    if (read_uint(keyfile, "autocomplete-seconds", &value))
        settings->autocomplete_seconds = value;

    gboolean flag = FALSE;
    if (read_bool(keyfile, "clear-on-lock", &flag))
        settings->clear_on_lock = flag;
    if (read_bool(keyfile, "privacy-mode", &flag))
        settings->privacy_mode = flag;

    guint min_value = 1;
    guint max_value = 1;
    forclip_retention_range(settings->retention_unit, &min_value, &max_value);
    settings->retention_value =
        CLAMP(settings->retention_value, min_value, max_value);
    settings->max_items = CLAMP(settings->max_items, 1u,
                                FORCLIP_SETTINGS_MAX_ITEMS);
    settings->privacy_seconds = CLAMP(settings->privacy_seconds,
                                      FORCLIP_SETTINGS_MIN_SECONDS,
                                      FORCLIP_SETTINGS_MAX_SECONDS);
    settings->autocomplete_seconds = CLAMP(settings->autocomplete_seconds,
                                           FORCLIP_SETTINGS_MIN_SECONDS,
                                           FORCLIP_SETTINGS_MAX_SECONDS);
    return TRUE;
}

gboolean forclip_settings_save(const ForclipSettings *settings,
                               const char *path, GError **error)
{
    g_return_val_if_fail(settings != NULL, FALSE);
    g_return_val_if_fail(path != NULL, FALSE);

    g_autofree char *directory = g_path_get_dirname(path);
    if (g_mkdir_with_parents(directory, 0700) < 0) {
        int saved_errno = errno;
        g_set_error(error, G_FILE_ERROR,
                    g_file_error_from_errno(saved_errno),
                    "No se pudo crear el directorio de ajustes: %s",
                    g_strerror(saved_errno));
        return FALSE;
    }

    g_autoptr(GKeyFile) keyfile = g_key_file_new();
    g_key_file_set_integer(keyfile, SETTINGS_GROUP, "retention-value",
                           (int)settings->retention_value);
    g_key_file_set_string(keyfile, SETTINGS_GROUP, "retention-unit",
                           settings->retention_unit == FORCLIP_RETENTION_SECONDS
                               ? "seconds" : "minutes");
    g_key_file_set_integer(keyfile, SETTINGS_GROUP, "max-items",
                           (int)settings->max_items);
    g_key_file_set_integer(keyfile, SETTINGS_GROUP, "privacy-seconds",
                           (int)settings->privacy_seconds);
    g_key_file_set_integer(keyfile, SETTINGS_GROUP, "autocomplete-seconds",
                           (int)settings->autocomplete_seconds);
    g_key_file_set_boolean(keyfile, SETTINGS_GROUP, "clear-on-lock",
                           settings->clear_on_lock);
    g_key_file_set_boolean(keyfile, SETTINGS_GROUP, "privacy-mode",
                           settings->privacy_mode);

    if (!g_key_file_save_to_file(keyfile, path, error))
        return FALSE;
    chmod(path, 0600);
    return TRUE;
}
