// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "history.h"

#include <string.h>

struct History {
    GPtrArray *entries;
    guint next_id;
    guint max_items;
    guint64 max_age_seconds;
    guint64 max_bytes;
    guint64 total_bytes;
};

static void entry_free(ForclipEntry *entry)
{
    if (entry == NULL)
        return;
    if (entry->content != NULL)
        secure_buf_free(entry->content);
    g_free(entry->mime);
    secure_wipe_memory(entry, sizeof(*entry));
    g_free(entry);
}

static gboolean data_equal(const ForclipEntry *entry, ForclipEntryType type,
                           const char *mime, const SecureBuf *content)
{
    if (entry == NULL || entry->type != type)
        return FALSE;
    if (strcmp(entry->mime, mime) != 0)
        return FALSE;
    size_t a_len = secure_buf_len(entry->content);
    size_t b_len = secure_buf_len(content);
    if (a_len != b_len)
        return FALSE;
    if (a_len == 0)
        return TRUE;
    return memcmp(secure_buf_const_data(entry->content),
                  secure_buf_const_data(content), a_len) == 0;
}

static void remove_at(History *history, guint index)
{
    ForclipEntry *entry = g_ptr_array_steal_index(history->entries, index);
    if (entry == NULL)
        return;
    guint64 size = secure_buf_len(entry->content);
    history->total_bytes = history->total_bytes >= size
        ? history->total_bytes - size
        : 0;
    entry_free(entry);
}

static void enforce_limits(History *history)
{
    while (history->entries->len > history->max_items)
        remove_at(history, history->entries->len - 1);
    while (history->entries->len > 0 &&
           history->total_bytes > history->max_bytes)
        remove_at(history, history->entries->len - 1);
}

History *history_new(guint max_items, guint64 max_age_seconds,
                     guint64 max_bytes)
{
    History *history = g_new0(History, 1);
    history->entries = g_ptr_array_new();
    history->next_id = 1;
    history->max_items = max_items;
    history->max_age_seconds = max_age_seconds;
    history->max_bytes = max_bytes;
    return history;
}

void history_free(History *history)
{
    if (history == NULL)
        return;
    history_clear(history);
    g_ptr_array_free(history->entries, TRUE);
    secure_wipe_memory(history, sizeof(*history));
    g_free(history);
}

void history_set_limits(History *history, guint max_items,
                        guint64 max_age_seconds, guint64 max_bytes)
{
    if (history == NULL)
        return;
    if (max_items < 1)
        max_items = 1;
    if (max_items > 500)
        max_items = 500;
    if (max_age_seconds < 1)
        max_age_seconds = 1;
    if (max_age_seconds > 86400)
        max_age_seconds = 86400;
    if (max_bytes < 1)
        max_bytes = 1;
    history->max_items = max_items;
    history->max_age_seconds = max_age_seconds;
    history->max_bytes = max_bytes;
    (void)history_prune(history, g_get_real_time());
    enforce_limits(history);
}

guint history_count(const History *history)
{
    return history != NULL ? history->entries->len : 0;
}

ForclipEntry *history_get(const History *history, guint index)
{
    if (history == NULL || index >= history->entries->len)
        return NULL;
    return g_ptr_array_index(history->entries, index);
}

ForclipEntry *history_find(const History *history, guint id)
{
    if (history == NULL || id == 0)
        return NULL;
    for (guint i = 0; i < history->entries->len; i++) {
        ForclipEntry *entry = g_ptr_array_index(history->entries, i);
        if (entry->id == id)
            return entry;
    }
    return NULL;
}

ForclipEntry *history_add(History *history, ForclipEntryType type,
                          const char *mime, SecureBuf *content,
                          gboolean *added)
{
    if (added != NULL)
        *added = FALSE;
    if (history == NULL || mime == NULL || content == NULL ||
        secure_buf_len(content) == 0) {
        if (content != NULL)
            secure_buf_free(content);
        return NULL;
    }

    guint64 size = secure_buf_len(content);
    if (size > history->max_bytes) {
        secure_buf_free(content);
        return NULL;
    }

    ForclipEntry *newest = history_count(history) > 0
        ? history_get(history, 0)
        : NULL;
    if (data_equal(newest, type, mime, content)) {
        secure_buf_free(content);
        return newest;
    }

    while (history_count(history) > 0 &&
           (history_count(history) >= history->max_items ||
            history->total_bytes + size > history->max_bytes))
        remove_at(history, history->entries->len - 1);

    ForclipEntry *entry = g_new0(ForclipEntry, 1);
    entry->id = history->next_id++;
    entry->type = type;
    entry->mime = g_strdup(mime);
    entry->content = content;
    entry->created_at_us = g_get_real_time();
    g_ptr_array_insert(history->entries, 0, entry);
    history->total_bytes += size;
    if (added != NULL)
        *added = TRUE;
    return entry;
}

guint history_prune(History *history, gint64 now_us)
{
    if (history == NULL || history_count(history) == 0)
        return 0;
    guint removed = 0;
    gint64 max_age_us = (gint64)history->max_age_seconds * 1000000;
    for (gint i = (gint)history->entries->len - 1; i >= 0; i--) {
        ForclipEntry *entry = g_ptr_array_index(history->entries, (guint)i);
        if (now_us - entry->created_at_us >= max_age_us) {
            remove_at(history, (guint)i);
            removed++;
        }
    }
    return removed;
}

gboolean history_remove(History *history, guint id)
{
    if (history == NULL)
        return FALSE;
    for (guint i = 0; i < history->entries->len; i++) {
        ForclipEntry *entry = g_ptr_array_index(history->entries, i);
        if (entry->id == id) {
            remove_at(history, i);
            return TRUE;
        }
    }
    return FALSE;
}

gboolean history_drop_oldest(History *history)
{
    if (history == NULL || history_count(history) == 0)
        return FALSE;
    remove_at(history, history->entries->len - 1);
    return TRUE;
}

void history_clear(History *history)
{
    if (history == NULL)
        return;
    while (history->entries->len > 0)
        remove_at(history, history->entries->len - 1);
    history->total_bytes = 0;
}

guint64 history_total_bytes(const History *history)
{
    return history != NULL ? history->total_bytes : 0;
}

guint history_max_items(const History *history)
{
    return history != NULL ? history->max_items : 0;
}

guint64 history_max_age_seconds(const History *history)
{
    return history != NULL ? history->max_age_seconds : 0;
}
