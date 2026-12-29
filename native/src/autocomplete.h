// SPDX-FileCopyrightText: 2026 abismalmx
// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef FORCLIP_AUTOCOMPLETE_H
#define FORCLIP_AUTOCOMPLETE_H

#include "secure.h"

SecureBuf *forclip_autocomplete_read(guint pid);
gboolean forclip_autocomplete_insert(guint pid, const SecureBuf *copy,
                                      gint64 expires_at);

#endif
