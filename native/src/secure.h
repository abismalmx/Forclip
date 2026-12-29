// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#ifndef FORCLIP_SECURE_H
#define FORCLIP_SECURE_H

#include <glib.h>
#include <stddef.h>

typedef struct SecureBuf SecureBuf;

gboolean secure_runtime_init(void);

SecureBuf *secure_buf_new(size_t initial_capacity);
SecureBuf *secure_buf_from(const void *data, size_t len);
unsigned char *secure_buf_data(SecureBuf *buf);
const unsigned char *secure_buf_const_data(const SecureBuf *buf);
size_t secure_buf_len(const SecureBuf *buf);
size_t secure_buf_capacity(const SecureBuf *buf);
gboolean secure_buf_reserve(SecureBuf *buf, size_t needed);
gboolean secure_buf_append(SecureBuf *buf, const void *data, size_t len);
void secure_buf_truncate(SecureBuf *buf, size_t new_len);
void secure_buf_wipe(SecureBuf *buf);
void secure_buf_free(SecureBuf *buf);

void secure_wipe_memory(void *ptr, size_t len);

#endif
