// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#ifndef FORCLIP_AUTOCOMPLETE_H
#define FORCLIP_AUTOCOMPLETE_H

#include "secure.h"

SecureBuf *forclip_autocomplete_read(guint pid);
gboolean forclip_autocomplete_insert(guint pid, const SecureBuf *copy,
                                      gint64 expires_at);

#endif
