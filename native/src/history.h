// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#ifndef FORCLIP_HISTORY_H
#define FORCLIP_HISTORY_H

#include <glib.h>
#include <stdint.h>

#include "secure.h"

typedef enum {
    FORCLIP_ENTRY_TEXT = 1,
    FORCLIP_ENTRY_IMAGE = 2,
} ForclipEntryType;

typedef struct {
    guint id;
    ForclipEntryType type;
    char *mime;
    SecureBuf *content;
    gint64 created_at_us;
} ForclipEntry;

typedef struct History History;

History *history_new(guint max_items, guint64 max_age_seconds,
                     guint64 max_bytes);
void history_free(History *history);
void history_set_limits(History *history, guint max_items,
                        guint64 max_age_seconds, guint64 max_bytes);
guint history_count(const History *history);
ForclipEntry *history_get(const History *history, guint index);
ForclipEntry *history_find(const History *history, guint id);
ForclipEntry *history_add(History *history, ForclipEntryType type,
                          const char *mime, SecureBuf *content,
                          gboolean *added);
guint history_prune(History *history, gint64 now_us);
gboolean history_remove(History *history, guint id);
gboolean history_drop_oldest(History *history);
void history_clear(History *history);
guint64 history_total_bytes(const History *history);
guint history_max_items(const History *history);
guint64 history_max_age_seconds(const History *history);

#endif
