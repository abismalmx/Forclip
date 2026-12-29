// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0

#include "autocomplete.h"

#include <atspi/atspi.h>
#include <string.h>

#define MAX_TEXT_BYTES (64 * 1024)
#define MAX_SEARCH_NODES 1024u
#define MAX_SEARCH_DEPTH 48u
#define SEARCH_US (600 * G_TIME_SPAN_MILLISECOND)

static gboolean find_focus_state(AtspiAccessible *object, AtspiStateType state)
{
    AtspiStateSet *states = atspi_accessible_get_state_set(object);
    gboolean matches = states != NULL && atspi_state_set_contains(states, state);
    g_clear_object(&states);
    return matches;
}

static AtspiAccessible *find_focused(AtspiAccessible *object, guint depth,
                                    guint *nodes, gint64 until)
{
    if (depth >= MAX_SEARCH_DEPTH || *nodes == 0 ||
        g_get_monotonic_time() >= until)
        return NULL;
    (*nodes)--;
    if (find_focus_state(object, ATSPI_STATE_FOCUSED))
        return g_object_ref(object);
    if (depth + 1 == MAX_SEARCH_DEPTH)
        return NULL;

    gint count = atspi_accessible_get_child_count(object, NULL);
    for (gint i = 0; i < count && *nodes > 0 && g_get_monotonic_time() < until; i++) {
        AtspiAccessible *child = atspi_accessible_get_child_at_index(object, i, NULL);
        if (child == NULL) {
            (*nodes)--;
            continue;
        }
        AtspiAccessible *focused = find_focused(child, depth + 1, nodes, until);
        g_object_unref(child);
        if (focused != NULL)
            return focused;
    }
    return NULL;
}

static AtspiAccessible *focused_object(guint pid, gint64 until)
{
    atspi_set_timeout(300, 300);
    if (atspi_init() == 2)
        return NULL;

    AtspiAccessible *desktop = atspi_get_desktop(0);
    if (desktop == NULL)
        return NULL;

    AtspiAccessible *focused = NULL;
    gint count = atspi_accessible_get_child_count(desktop, NULL);
    for (gint i = 0; i < count && g_get_monotonic_time() < until; i++) {
        AtspiAccessible *application = atspi_accessible_get_child_at_index(desktop, i, NULL);
        if (application == NULL)
            continue;

        if (atspi_accessible_get_process_id(application, NULL) == pid) {
            guint nodes = MAX_SEARCH_NODES;
            focused = find_focused(application, 0, &nodes, until);
            g_object_unref(application);
            break;
        }
        g_object_unref(application);
    }
    g_object_unref(desktop);
    return focused;
}

SecureBuf *forclip_autocomplete_read(guint pid)
{
    AtspiAccessible *focused = focused_object(pid, g_get_monotonic_time() + SEARCH_US);
    if (focused == NULL)
        return NULL;
    AtspiText *text = atspi_accessible_get_text_iface(focused);
    if (text == NULL) {
        g_object_unref(focused);
        return NULL;
    }

    g_autoptr(GError) error = NULL;
    AtspiRange *range = atspi_text_get_selection(text, 0, &error);
    char *selected = NULL;
    if (error == NULL && range != NULL && range->start_offset >= 0 &&
        range->end_offset > range->start_offset &&
        range->end_offset - range->start_offset <= MAX_TEXT_BYTES &&
        find_focus_state(focused, ATSPI_STATE_FOCUSED))
        selected = atspi_text_get_text(text, range->start_offset, range->end_offset, &error);
    g_free(range);
    g_object_unref(focused);
    g_object_unref(text);

    if (selected == NULL)
        return NULL;
    size_t len = strlen(selected);
    SecureBuf *copy = NULL;
    if (error == NULL && len > 0 && len <= MAX_TEXT_BYTES &&
        g_utf8_validate(selected, len, NULL))
        copy = secure_buf_from(selected, len + 1);
    secure_wipe_memory(selected, len);
    g_free(selected);
    return copy;
}

gboolean forclip_autocomplete_insert(guint pid, const SecureBuf *copy,
                                      gint64 expires_at)
{
    AtspiAccessible *focused = focused_object(
        pid, MIN(expires_at, g_get_monotonic_time() + SEARCH_US));
    if (focused == NULL)
        return FALSE;
    AtspiText *text = atspi_accessible_get_text_iface(focused);
    AtspiEditableText *editable = atspi_accessible_get_editable_text_iface(focused);
    gint caret = text != NULL ? atspi_text_get_caret_offset(text, NULL) : -1;

    gboolean inserted = FALSE;
    if (editable != NULL && caret >= 0 &&
        find_focus_state(focused, ATSPI_STATE_EDITABLE) &&
        find_focus_state(focused, ATSPI_STATE_FOCUSED) &&
        g_get_monotonic_time() < expires_at) {
        inserted = atspi_editable_text_insert_text(
            editable, caret, (const char *)secure_buf_const_data(copy),
            secure_buf_len(copy) - 1, NULL);
    }
    g_clear_object(&editable);
    g_clear_object(&text);
    g_object_unref(focused);
    return inserted;
}
