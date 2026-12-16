/* SPDX-License-Identifier: MIT */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE) && !defined(_DEFAULT_SOURCE)
#define _POSIX_C_SOURCE 200112L       /* fsync and fileno */
#endif
#include "ow_log.h"
#include "ow_bytes.h"
#include "ow_crc.h"
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

long ow_fail_after = -1;

int ow_put(FILE *f, const void *data, size_t n)
{
    if (ow_fail_after >= 0) {                         /* simulated power cut */
        if ((long)n > ow_fail_after) {
            if (ow_fail_after) fwrite(data, 1, (size_t)ow_fail_after, f);
            ow_fail_after = 0;
            return 0;
        }
        ow_fail_after -= (long)n;
    }
    return fwrite(data, 1, n, f) == n;
}

int ow_flush_close(FILE *f)
{
    int ok = fflush(f) == 0;
#ifndef _WIN32
    if (ok) fsync(fileno(f));
#else
    if (ok) _commit(fileno(f));
#endif
    return (fclose(f) == 0) && ok;
}

int ow_rec_put(FILE *f, const OwLog *l, int type, int sub, int32_t a, int32_t b, uint32_t len, uint32_t *off)
{
    uint8_t *p = l->buf;
    uint32_t total = OW_REC_OVER + len;
    ow_w32(p, l->magic);
    p[4] = (uint8_t)type;
    p[5] = (uint8_t)sub;
    ow_w16(p + 6, 0);
    ow_w32(p + 8, (uint32_t)a);
    ow_w32(p + 12, (uint32_t)b);
    ow_w32(p + 16, len);
    ow_w32(p + OW_REC_HDR + len, ow_crc32(0, p, OW_REC_HDR + len));
    if (!ow_put(f, p, total)) return 0;
    *off += total;
    return 1;
}

int ow_rec_get(FILE *f, const OwLog *l, uint32_t off, uint32_t limit, uint32_t *total)
{
    uint8_t *p = l->buf;
    uint32_t len;
    size_t got;
    if (off >= limit || fseek(f, (long)off, SEEK_SET)) return 0;
    got = fread(p, 1, OW_REC_HDR, f);
    if (got == 0) return 0;
    if (got != OW_REC_HDR || ow_r32(p) != l->magic) return -1;
    len = ow_r32(p + 16);
    if (len > l->pay_max || (uint64_t)off + OW_REC_OVER + len > limit) return -1;
    if (fread(p + OW_REC_HDR, 1, len + 4, f) != len + 4) return -1;
    if (ow_r32(p + OW_REC_HDR + len) != ow_crc32(0, p, OW_REC_HDR + len)) return -1;
    *total = OW_REC_OVER + len;
    return 1;
}

int      ow_rec_type(const OwLog *l) { return l->buf[4]; }
int      ow_rec_sub(const OwLog *l)  { return l->buf[5]; }
int32_t  ow_rec_a(const OwLog *l)    { return (int32_t)ow_r32(l->buf + 8); }
int32_t  ow_rec_b(const OwLog *l)    { return (int32_t)ow_r32(l->buf + 12); }
uint32_t ow_rec_len(const OwLog *l)  { return ow_r32(l->buf + 16); }
