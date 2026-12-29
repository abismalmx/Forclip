// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#ifndef FORCLIP_UTIL_H
#define FORCLIP_UTIL_H

#include <glib.h>
#include <stddef.h>

gboolean forclip_utf8_valid(const unsigned char *bytes, size_t len);
gboolean forclip_utf8_strip_bom(const unsigned char **bytes, size_t *len);
char *forclip_make_preview(const unsigned char *bytes, size_t len,
                           size_t max_chars);

gboolean forclip_mime_is_sensitive(const char *mime);
gboolean forclip_mime_is_text(const char *mime);
gboolean forclip_mime_is_image(const char *mime);

gboolean forclip_image_dimensions(const char *mime, const unsigned char *data,
                                  size_t len, guint *width, guint *height);

typedef enum {
    FORCLIP_RETENTION_SECONDS = 1,
    FORCLIP_RETENTION_MINUTES = 2,
} ForclipRetentionUnit;

void forclip_retention_range(ForclipRetentionUnit unit, guint *min_value,
                             guint *max_value);
guint64 forclip_retention_seconds(guint value, ForclipRetentionUnit unit);
char *forclip_format_retention(guint value, ForclipRetentionUnit unit);

#endif
