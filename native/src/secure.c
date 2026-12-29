// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#define _GNU_SOURCE
#include "secure.h"

#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

struct SecureBuf {
    unsigned char *data;
    size_t len;
    size_t cap;
    size_t map_size;
};

static size_t page_size_cached(void)
{
    static size_t cached = 0;
    if (cached == 0) {
        long value = sysconf(_SC_PAGESIZE);
        cached = value > 0 ? (size_t)value : 4096u;
    }
    return cached;
}

static gboolean round_up_size(size_t value, size_t *out)
{
    const size_t page = page_size_cached();
    if (value > SIZE_MAX - page)
        return FALSE;
    *out = (value + page - 1) & ~(page - 1);
    return TRUE;
}

static unsigned char *secure_map(size_t map_size)
{
    void *ptr = mmap(NULL, map_size, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ptr == MAP_FAILED)
        return NULL;

    (void)madvise(ptr, map_size, MADV_DONTDUMP);
#ifdef MADV_WIPEONFORK
    (void)madvise(ptr, map_size, MADV_WIPEONFORK);
#endif
    if (mlock(ptr, map_size) != 0) {
        (void)munmap(ptr, map_size);
        return NULL;
    }
    return ptr;
}

static void secure_unmap(unsigned char *ptr, size_t map_size)
{
    if (ptr == NULL)
        return;
    secure_wipe_memory(ptr, map_size);
    (void)munlock(ptr, map_size);
    (void)munmap(ptr, map_size);
}

void secure_wipe_memory(void *ptr, size_t len)
{
    if (ptr == NULL || len == 0)
        return;
    volatile unsigned char *bytes = (volatile unsigned char *)ptr;
    for (size_t i = 0; i < len; i++)
        bytes[i] = 0;
    __asm__ __volatile__("" : : "r"(ptr) : "memory");
}

gboolean secure_runtime_init(void)
{
    struct rlimit core_limit = {0, 0};
    (void)setrlimit(RLIMIT_CORE, &core_limit);
    (void)prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);
    (void)prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
    umask(077);
    return TRUE;
}

SecureBuf *secure_buf_new(size_t initial_capacity)
{
    if (initial_capacity == 0)
        initial_capacity = 4096;
    size_t map_size = 0;
    if (!round_up_size(initial_capacity, &map_size))
        return NULL;

    unsigned char *data = secure_map(map_size);
    if (data == NULL)
        return NULL;

    SecureBuf *buf = g_new0(SecureBuf, 1);
    buf->data = data;
    buf->len = 0;
    buf->cap = map_size;
    buf->map_size = map_size;
    return buf;
}

SecureBuf *secure_buf_from(const void *data, size_t len)
{
    if (data == NULL && len != 0)
        return NULL;
    SecureBuf *buf = secure_buf_new(len > 0 ? len : 4096);
    if (buf == NULL)
        return NULL;
    if (len > 0 && !secure_buf_append(buf, data, len)) {
        secure_buf_free(buf);
        return NULL;
    }
    return buf;
}

unsigned char *secure_buf_data(SecureBuf *buf)
{
    return buf != NULL ? buf->data : NULL;
}

const unsigned char *secure_buf_const_data(const SecureBuf *buf)
{
    return buf != NULL ? buf->data : NULL;
}

size_t secure_buf_len(const SecureBuf *buf)
{
    return buf != NULL ? buf->len : 0;
}

size_t secure_buf_capacity(const SecureBuf *buf)
{
    return buf != NULL ? buf->cap : 0;
}

gboolean secure_buf_reserve(SecureBuf *buf, size_t needed)
{
    if (buf == NULL)
        return FALSE;
    if (needed <= buf->cap)
        return TRUE;

    size_t new_cap = buf->cap;
    while (new_cap < needed) {
        if (new_cap > SIZE_MAX / 2)
            return FALSE;
        new_cap *= 2;
    }

    size_t new_map_size = 0;
    if (!round_up_size(new_cap, &new_map_size))
        return FALSE;

    unsigned char *new_data = secure_map(new_map_size);
    if (new_data == NULL)
        return FALSE;

    if (buf->len > 0)
        memcpy(new_data, buf->data, buf->len);

    secure_unmap(buf->data, buf->map_size);
    buf->data = new_data;
    buf->cap = new_map_size;
    buf->map_size = new_map_size;
    return TRUE;
}

gboolean secure_buf_append(SecureBuf *buf, const void *data, size_t len)
{
    if (buf == NULL || (data == NULL && len != 0))
        return FALSE;
    if (len > SIZE_MAX - buf->len)
        return FALSE;
    if (!secure_buf_reserve(buf, buf->len + len))
        return FALSE;
    if (len > 0) {
        memcpy(buf->data + buf->len, data, len);
        buf->len += len;
    }
    return TRUE;
}

void secure_buf_truncate(SecureBuf *buf, size_t new_len)
{
    if (buf == NULL || new_len >= buf->len)
        return;
    secure_wipe_memory(buf->data + new_len, buf->len - new_len);
    buf->len = new_len;
}

void secure_buf_wipe(SecureBuf *buf)
{
    if (buf == NULL || buf->data == NULL)
        return;
    secure_wipe_memory(buf->data, buf->map_size);
    buf->len = 0;
}

void secure_buf_free(SecureBuf *buf)
{
    if (buf == NULL)
        return;
    secure_unmap(buf->data, buf->map_size);
    secure_wipe_memory(buf, sizeof(*buf));
    g_free(buf);
}
