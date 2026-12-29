// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include <glib.h>
#include <glib/gstdio.h>
#include <string.h>

#include "history.h"
#include "secure.h"
#include "settings.h"
#include "util.h"

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { \
        g_printerr("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        failures++; \
    } \
} while (0)

static void test_secure_wipe(void)
{
    SecureBuf *buf = secure_buf_new(64);
    CHECK(buf != NULL);
    CHECK(secure_buf_append(buf, "secreto", 7));
    CHECK(secure_buf_len(buf) == 7);
    unsigned char *ptr = secure_buf_data(buf);
    size_t cap = secure_buf_capacity(buf);
    secure_buf_wipe(buf);
    CHECK(secure_buf_len(buf) == 0);
    for (size_t i = 0; i < cap; i++)
        CHECK(ptr[i] == 0);
    secure_buf_free(buf);

    SecureBuf *grow = secure_buf_from("abcdef", 6);
    CHECK(grow != NULL);
    CHECK(secure_buf_reserve(grow, 20000));
    CHECK(secure_buf_len(grow) == 6);
    CHECK(memcmp(secure_buf_const_data(grow), "abcdef", 6) == 0);
    secure_buf_truncate(grow, 3);
    CHECK(secure_buf_len(grow) == 3);
    CHECK(memcmp(secure_buf_const_data(grow), "abc", 3) == 0);
    secure_buf_free(grow);
}

static void test_utf8_and_preview(void)
{
    const unsigned char valid[] = {0x68, 0x6F, 0x6C, 0x61};
    const unsigned char unicode[] = "texto con ñ, á y 😀";
    const unsigned char overlong[] = {0xC0, 0xAF};
    const unsigned char surrogate[] = {0xED, 0xA0, 0x80};
    const unsigned char too_high[] = {0xF4, 0x90, 0x80, 0x80};
    const unsigned char truncated[] = {0xE2, 0x82};

    CHECK(forclip_utf8_valid(valid, sizeof(valid)));
    CHECK(forclip_utf8_valid(unicode, strlen((const char *)unicode)));
    CHECK(!forclip_utf8_valid(overlong, sizeof(overlong)));
    CHECK(!forclip_utf8_valid(surrogate, sizeof(surrogate)));
    CHECK(!forclip_utf8_valid(too_high, sizeof(too_high)));
    CHECK(!forclip_utf8_valid(truncated, sizeof(truncated)));

    const unsigned char bom[] = {0xEF, 0xBB, 0xBF, 0x68, 0x69};
    const unsigned char *body = bom;
    size_t body_len = sizeof(bom);
    CHECK(forclip_utf8_strip_bom(&body, &body_len));
    CHECK(body_len == 2 && body[0] == 0x68 && body[1] == 0x69);

    char *preview = forclip_make_preview((const unsigned char *)"  hola\n  mundo  ",
                                         strlen("  hola\n  mundo  "), 120);
    CHECK(g_strcmp0(preview, "hola mundo") == 0);
    g_free(preview);

    const char *long_text = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    preview = forclip_make_preview((const unsigned char *)long_text,
                                   strlen(long_text), 20);
    CHECK(preview != NULL);
    CHECK(strlen(preview) == 22);
    CHECK(strcmp(preview + 19, "\xE2\x80\xA6") == 0);
    g_free(preview);

    CHECK(forclip_mime_is_sensitive("X-KDE-PasswordManagerHint;foo=bar"));
    CHECK(forclip_mime_is_sensitive("x-kde-passwordmanagerhint"));
    CHECK(!forclip_mime_is_sensitive("text/plain"));
    CHECK(forclip_mime_is_text("text/plain;charset=utf-8"));
    CHECK(forclip_mime_is_text("UTF8_STRING"));
    CHECK(forclip_mime_is_image("image/jpeg"));
    CHECK(forclip_mime_is_image("image/jpg"));
    CHECK(!forclip_mime_is_image("text/html"));
}

static void test_image_dimensions(void)
{
    static const unsigned char png_header[24] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
        0x00, 0x00, 0x00, 0x0D, 'I', 'H', 'D', 'R',
        0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x60
    };
    guint w = 0, h = 0;
    CHECK(forclip_image_dimensions("image/png", png_header, sizeof(png_header),
                                   &w, &h));
    CHECK(w == 128 && h == 96);
    CHECK(forclip_image_dimensions("IMAGE/PNG;foo=bar", png_header,
                                   sizeof(png_header), &w, &h));
    CHECK(!forclip_image_dimensions("image/jpeg", png_header,
                                    sizeof(png_header), &w, &h));
    CHECK(!forclip_image_dimensions("image/png", png_header,
                                    sizeof(png_header) - 1, &w, &h));
    unsigned char bad_png[24];
    memcpy(bad_png, png_header, sizeof(bad_png));
    bad_png[0] = 0;
    CHECK(!forclip_image_dimensions("image/png", bad_png, sizeof(bad_png),
                                    &w, &h));
    memcpy(bad_png, png_header, sizeof(bad_png));
    bad_png[19] = 0;
    bad_png[23] = 0;
    CHECK(!forclip_image_dimensions("image/png", bad_png, sizeof(bad_png),
                                    &w, &h));

    static const unsigned char jpeg_header[] = {
        0xFF, 0xD8, 0xFF, 0xC0, 0x00, 0x11, 0x08, 0x00, 0x60, 0x00,
        0x80, 0x03, 0x01, 0x22, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01
    };
    CHECK(forclip_image_dimensions("image/jpeg", jpeg_header,
                                   sizeof(jpeg_header), &w, &h));
    CHECK(w == 128 && h == 96);
    CHECK(forclip_image_dimensions("image/jpg", jpeg_header,
                                   sizeof(jpeg_header), &w, &h));
    CHECK(!forclip_image_dimensions("image/png", jpeg_header,
                                    sizeof(jpeg_header), &w, &h));
    CHECK(!forclip_image_dimensions("image/jpeg", jpeg_header, 10, &w, &h));
    unsigned char bad_jpeg[sizeof(jpeg_header)];
    memcpy(bad_jpeg, jpeg_header, sizeof(bad_jpeg));
    bad_jpeg[5] = 0x05;
    CHECK(!forclip_image_dimensions("image/jpeg", bad_jpeg,
                                    sizeof(bad_jpeg), &w, &h));
    memcpy(bad_jpeg, jpeg_header, sizeof(bad_jpeg));
    bad_jpeg[3] = 0xDA;
    CHECK(!forclip_image_dimensions("image/jpeg", bad_jpeg,
                                    sizeof(bad_jpeg), &w, &h));
}

static void test_history(void)
{
    History *history = history_new(2, 10, 1024 * 1024);
    CHECK(history != NULL);

    SecureBuf *a = secure_buf_from("alpha", 5);
    SecureBuf *b = secure_buf_from("beta", 4);
    SecureBuf *c = secure_buf_from("gamma", 5);
    SecureBuf *dup = secure_buf_from("beta", 4);
    gboolean added = FALSE;

    ForclipEntry *ea = history_add(history, FORCLIP_ENTRY_TEXT,
                                   "text/plain;charset=utf-8", a, &added);
    CHECK(ea != NULL && added);
    guint id_a = ea != NULL ? ea->id : 0;
    ForclipEntry *eb = history_add(history, FORCLIP_ENTRY_TEXT,
                                   "text/plain;charset=utf-8", b, &added);
    CHECK(eb != NULL && added);
    guint id_b = eb != NULL ? eb->id : 0;
    CHECK(history_count(history) == 2);
    CHECK(history_get(history, 0)->id == id_b);
    CHECK(history_get(history, 1)->id == id_a);
    CHECK(history_total_bytes(history) == 9);

    ForclipEntry *edup = history_add(history, FORCLIP_ENTRY_TEXT,
                                     "text/plain;charset=utf-8", dup, &added);
    CHECK(edup != NULL && !added);
    CHECK(edup->id == id_b);
    CHECK(history_count(history) == 2);

    ForclipEntry *ec = history_add(history, FORCLIP_ENTRY_TEXT,
                                   "text/plain;charset=utf-8", c, &added);
    CHECK(ec != NULL && added);
    CHECK(history_count(history) == 2);
    CHECK(history_find(history, id_a) == NULL);
    CHECK(history_total_bytes(history) == 9);

    CHECK(history_remove(history, id_b));
    CHECK(history_find(history, id_b) == NULL);
    CHECK(history_count(history) == 1);

    CHECK(history_prune(history, g_get_real_time() + 11 * 1000000) == 1);
    CHECK(history_count(history) == 0);
    CHECK(history_total_bytes(history) == 0);

    History *tiny_history = history_new(5, 10, 4);
    CHECK(tiny_history != NULL);
    SecureBuf *big = secure_buf_from("12345", 5);
    CHECK(history_add(tiny_history, FORCLIP_ENTRY_IMAGE, "image/png", big, &added) == NULL);
    CHECK(!added);
    history_free(tiny_history);

    SecureBuf *small = secure_buf_from("1234", 4);
    ForclipEntry *es = history_add(history, FORCLIP_ENTRY_IMAGE, "image/png",
                                   small, &added);
    CHECK(es != NULL && added);
    history_set_limits(history, 1, 1, 4);
    CHECK(history_count(history) == 1);
    SecureBuf *tiny = secure_buf_from("x", 1);
    history_add(history, FORCLIP_ENTRY_TEXT, "text/plain", tiny, &added);
    CHECK(history_count(history) == 1);

    history_clear(history);
    CHECK(history_count(history) == 0);
    CHECK(history_total_bytes(history) == 0);
    history_free(history);
}

static void test_retention(void)
{
    guint min_v = 0, max_v = 0;
    forclip_retention_range(FORCLIP_RETENTION_MINUTES, &min_v, &max_v);
    CHECK(min_v == 1 && max_v == 1440);
    forclip_retention_range(FORCLIP_RETENTION_SECONDS, &min_v, &max_v);
    CHECK(min_v == 1 && max_v == 86400);
    CHECK(forclip_retention_seconds(5, FORCLIP_RETENTION_MINUTES) == 300);
    CHECK(forclip_retention_seconds(1, FORCLIP_RETENTION_MINUTES) == 60);
    CHECK(forclip_retention_seconds(45, FORCLIP_RETENTION_SECONDS) == 45);
    CHECK(forclip_retention_seconds(0, FORCLIP_RETENTION_MINUTES) == 60);
    CHECK(forclip_retention_seconds(99999, FORCLIP_RETENTION_MINUTES) == 86400);
    CHECK(forclip_retention_seconds(99999, FORCLIP_RETENTION_SECONDS) == 86400);
    char *fmt = forclip_format_retention(5, FORCLIP_RETENTION_MINUTES);
    CHECK(g_strcmp0(fmt, "5 min") == 0);
    g_free(fmt);
    fmt = forclip_format_retention(1, FORCLIP_RETENTION_SECONDS);
    CHECK(g_strcmp0(fmt, "1 s") == 0);
    g_free(fmt);
    fmt = forclip_format_retention(0, FORCLIP_RETENTION_MINUTES);
    CHECK(g_strcmp0(fmt, "1 min") == 0);
    g_free(fmt);
    fmt = forclip_format_retention(2000, FORCLIP_RETENTION_MINUTES);
    CHECK(g_strcmp0(fmt, "1440 min") == 0);
    g_free(fmt);
}

static void test_settings(void)
{
    ForclipSettings settings;
    forclip_settings_defaults(&settings);
    CHECK(settings.retention_value == 5);
    CHECK(settings.retention_unit == FORCLIP_RETENTION_MINUTES);
    CHECK(settings.max_items == 50);
    CHECK(settings.privacy_seconds == 5);
    CHECK(settings.autocomplete_seconds == 5);
    CHECK(settings.clear_on_lock == TRUE);
    CHECK(settings.privacy_mode == FALSE);

    GError *error = NULL;
    g_autofree char *tmp = g_dir_make_tmp("forclip-test-XXXXXX", &error);
    CHECK(tmp != NULL);
    if (tmp == NULL) {
        g_clear_error(&error);
        return;
    }
    g_autofree char *config_dir = g_build_filename(tmp, "forclip", NULL);
    g_autofree char *path = g_build_filename(config_dir, "settings.ini", NULL);

    CHECK(!forclip_settings_load(&settings, path));

    settings.retention_value = 37;
    settings.retention_unit = FORCLIP_RETENTION_SECONDS;
    settings.max_items = 123;
    settings.privacy_seconds = 17;
    settings.autocomplete_seconds = 42;
    settings.clear_on_lock = FALSE;
    settings.privacy_mode = TRUE;
    CHECK(forclip_settings_save(&settings, path, &error));
    CHECK(error == NULL);

    ForclipSettings loaded;
    forclip_settings_defaults(&loaded);
    CHECK(forclip_settings_load(&loaded, path));
    CHECK(loaded.retention_value == 37);
    CHECK(loaded.retention_unit == FORCLIP_RETENTION_SECONDS);
    CHECK(loaded.max_items == 123);
    CHECK(loaded.privacy_seconds == 17);
    CHECK(loaded.autocomplete_seconds == 42);
    CHECK(loaded.clear_on_lock == FALSE);
    CHECK(loaded.privacy_mode == TRUE);

    const char *bad =
        "[Forclip]\n"
        "retention-value=99999\n"
        "retention-unit=seconds\n"
        "max-items=9999\n"
        "privacy-seconds=0\n"
        "autocomplete-seconds=999\n"
        "clear-on-lock=maybe\n"
        "privacy-mode=true\n";
    CHECK(g_file_set_contents(path, bad, -1, &error));
    CHECK(error == NULL);
    forclip_settings_defaults(&loaded);
    CHECK(forclip_settings_load(&loaded, path));
    CHECK(loaded.retention_value == 86400);
    CHECK(loaded.retention_unit == FORCLIP_RETENTION_SECONDS);
    CHECK(loaded.max_items == 500);
    CHECK(loaded.privacy_seconds == 1);
    CHECK(loaded.autocomplete_seconds == 60);
    CHECK(loaded.clear_on_lock == TRUE);
    CHECK(loaded.privacy_mode == TRUE);

    g_remove(path);
    g_rmdir(config_dir);
    g_rmdir(tmp);
}

int main(void)
{
    test_secure_wipe();
    test_utf8_and_preview();
    test_image_dimensions();
    test_history();
    test_retention();
    test_settings();
    if (failures == 0) {
        g_print("ok - %d comprobaciones nativas pasaron\n", checks);
        return 0;
    }
    g_printerr("not ok - %d de %d comprobaciones fallaron\n", failures, checks);
    return 1;
}
