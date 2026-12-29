// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "util.h"

#include <string.h>

static gboolean mime_base_equals(const char *mime, const char *wanted)
{
    if (mime == NULL || wanted == NULL)
        return FALSE;

    const char *start = mime;
    const char *end = strchr(mime, ';');
    if (end == NULL)
        end = mime + strlen(mime);

    while (start < end && g_ascii_isspace(*start))
        start++;
    while (end > start && g_ascii_isspace(end[-1]))
        end--;

    size_t length = (size_t)(end - start);
    if (length != strlen(wanted))
        return FALSE;
    return g_ascii_strncasecmp(start, wanted, length) == 0;
}

gboolean forclip_mime_is_sensitive(const char *mime)
{
    return mime_base_equals(mime, "x-kde-passwordmanagerhint");
}

gboolean forclip_mime_is_text(const char *mime)
{
    return mime_base_equals(mime, "text/plain") ||
           mime_base_equals(mime, "utf8_string");
}

gboolean forclip_mime_is_image(const char *mime)
{
    return mime_base_equals(mime, "image/png") ||
           mime_base_equals(mime, "image/jpeg") ||
           mime_base_equals(mime, "image/jpg");
}

static guint read_be16(const unsigned char *p)
{
    return ((guint)p[0] << 8) | (guint)p[1];
}

static guint read_be32(const unsigned char *p)
{
    return ((guint)p[0] << 24) | ((guint)p[1] << 16) |
           ((guint)p[2] << 8) | (guint)p[3];
}

static gboolean png_dimensions(const unsigned char *data, size_t len,
                               guint *width, guint *height)
{
    static const unsigned char signature[8] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A
    };
    if (len < 24 || memcmp(data, signature, sizeof(signature)) != 0)
        return FALSE;
    if (read_be32(data + 8) != 13 || memcmp(data + 12, "IHDR", 4) != 0)
        return FALSE;
    guint w = read_be32(data + 16);
    guint h = read_be32(data + 20);
    if (w == 0 || h == 0 || w > 0x7FFFFFFFu || h > 0x7FFFFFFFu)
        return FALSE;
    *width = w;
    *height = h;
    return TRUE;
}

static gboolean jpeg_dimensions(const unsigned char *data, size_t len,
                                guint *width, guint *height)
{
    if (len < 4 || data[0] != 0xFF || data[1] != 0xD8)
        return FALSE;

    size_t pos = 2;
    while (pos < len) {
        if (data[pos] != 0xFF)
            return FALSE;
        while (pos < len && data[pos] == 0xFF)
            pos++;
        if (pos >= len)
            return FALSE;
        unsigned char marker = data[pos++];
        if (marker == 0x00 || marker == 0xD8 || marker == 0xD9 ||
            marker == 0xDA)
            return FALSE;
        if (marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7))
            continue;
        if (pos + 2 > len)
            return FALSE;
        size_t seg_len = ((size_t)data[pos] << 8) | (size_t)data[pos + 1];
        if (seg_len < 2 || pos + seg_len > len)
            return FALSE;
        gboolean is_sof =
            (marker >= 0xC0 && marker <= 0xC3) ||
            (marker >= 0xC5 && marker <= 0xC7) ||
            (marker >= 0xC9 && marker <= 0xCB) ||
            (marker >= 0xCD && marker <= 0xCF);
        if (is_sof) {
            if (seg_len < 8)
                return FALSE;
            guint h = read_be16(data + pos + 3);
            guint w = read_be16(data + pos + 5);
            if (w == 0 || h == 0)
                return FALSE;
            *width = w;
            *height = h;
            return TRUE;
        }
        pos += seg_len;
    }
    return FALSE;
}

gboolean forclip_image_dimensions(const char *mime, const unsigned char *data,
                                  size_t len, guint *width, guint *height)
{
    if (mime == NULL || data == NULL || width == NULL || height == NULL)
        return FALSE;
    if (mime_base_equals(mime, "image/png"))
        return png_dimensions(data, len, width, height);
    if (mime_base_equals(mime, "image/jpeg") ||
        mime_base_equals(mime, "image/jpg"))
        return jpeg_dimensions(data, len, width, height);
    return FALSE;
}

gboolean forclip_utf8_valid(const unsigned char *bytes, size_t len)
{
    size_t i = 0;
    while (i < len) {
        unsigned char b0 = bytes[i];
        if (b0 < 0x80) {
            i += 1;
            continue;
        }
        if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= len || (bytes[i + 1] & 0xC0) != 0x80)
                return FALSE;
            i += 2;
            continue;
        }
        if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 2 >= len)
                return FALSE;
            unsigned char b1 = bytes[i + 1];
            unsigned char b2 = bytes[i + 2];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80)
                return FALSE;
            if (b0 == 0xE0 && b1 < 0xA0)
                return FALSE;
            if (b0 == 0xED && b1 >= 0xA0)
                return FALSE;
            i += 3;
            continue;
        }
        if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 3 >= len)
                return FALSE;
            unsigned char b1 = bytes[i + 1];
            unsigned char b2 = bytes[i + 2];
            unsigned char b3 = bytes[i + 3];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 ||
                (b3 & 0xC0) != 0x80)
                return FALSE;
            if (b0 == 0xF0 && b1 < 0x90)
                return FALSE;
            if (b0 == 0xF4 && b1 > 0x8F)
                return FALSE;
            i += 4;
            continue;
        }
        return FALSE;
    }
    return TRUE;
}

gboolean forclip_utf8_strip_bom(const unsigned char **bytes, size_t *len)
{
    if (bytes == NULL || *bytes == NULL || len == NULL)
        return FALSE;
    if (*len >= 3 && (*bytes)[0] == 0xEF && (*bytes)[1] == 0xBB &&
        (*bytes)[2] == 0xBF) {
        *bytes += 3;
        *len -= 3;
        return TRUE;
    }
    return FALSE;
}

static gboolean ascii_is_space(unsigned char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' ||
           c == '\f';
}

static size_t utf8_char_length(const unsigned char *p, size_t remaining)
{
    if (remaining == 0)
        return 0;
    if (p[0] < 0x80)
        return 1;
    if ((p[0] & 0xE0) == 0xC0)
        return remaining >= 2 ? 2 : 0;
    if ((p[0] & 0xF0) == 0xE0)
        return remaining >= 3 ? 3 : 0;
    if ((p[0] & 0xF8) == 0xF0)
        return remaining >= 4 ? 4 : 0;
    return 0;
}

char *forclip_make_preview(const unsigned char *bytes, size_t len,
                           size_t max_chars)
{
    if (max_chars == 0)
        return g_strdup("");
    if (bytes == NULL || len == 0 || !forclip_utf8_valid(bytes, len))
        return g_strdup("");

    size_t out_cap = max_chars * 4 + 8;
    if (out_cap < 32)
        out_cap = 32;
    char *out = g_malloc0(out_cap);
    size_t out_len = 0;
    size_t chars = 0;
    size_t last_char_start = 0;
    gboolean pending_space = FALSE;
    gboolean truncated = FALSE;

    size_t i = 0;
    while (i < len) {
        size_t clen = utf8_char_length(bytes + i, len - i);
        if (clen == 0)
            break;

        if (clen == 1 && ascii_is_space(bytes[i])) {
            if (chars > 0)
                pending_space = TRUE;
            i++;
            continue;
        }

        if (pending_space) {
            if (chars >= max_chars) {
                truncated = TRUE;
                break;
            }
            out[out_len++] = ' ';
            chars++;
            pending_space = FALSE;
        }

        if (chars >= max_chars) {
            truncated = TRUE;
            break;
        }

        last_char_start = out_len;
        memcpy(out + out_len, bytes + i, clen);
        out_len += clen;
        chars++;
        i += clen;
    }

    if (truncated) {
        out_len = last_char_start;
        memcpy(out + out_len, "\xE2\x80\xA6", 3);
        out_len += 3;
    }
    out[out_len] = '\0';
    return out;
}

void forclip_retention_range(ForclipRetentionUnit unit, guint *min_value,
                             guint *max_value)
{
    if (unit == FORCLIP_RETENTION_MINUTES) {
        if (min_value != NULL)
            *min_value = 1;
        if (max_value != NULL)
            *max_value = 1440;
    } else {
        if (min_value != NULL)
            *min_value = 1;
        if (max_value != NULL)
            *max_value = 86400;
    }
}

guint64 forclip_retention_seconds(guint value, ForclipRetentionUnit unit)
{
    guint min_value = 1;
    guint max_value = 86400;
    forclip_retention_range(unit, &min_value, &max_value);
    if (value < min_value)
        value = min_value;
    if (value > max_value)
        value = max_value;
    if (unit == FORCLIP_RETENTION_MINUTES)
        return (guint64)value * 60u;
    return (guint64)value;
}

char *forclip_format_retention(guint value, ForclipRetentionUnit unit)
{
    guint min_value = 1;
    guint max_value = 86400;
    forclip_retention_range(unit, &min_value, &max_value);
    if (value < min_value)
        value = min_value;
    if (value > max_value)
        value = max_value;
    if (unit == FORCLIP_RETENTION_MINUTES) {
        return g_strdup_printf(value == 1 ? "%u min" : "%u min", value);
    }
    return g_strdup_printf("%u s", value);
}
