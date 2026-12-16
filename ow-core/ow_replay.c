/* SPDX-License-Identifier: MIT */
#include "ow_replay.h"
#include "ow_bytes.h"
#include "ow_crc.h"
#include <string.h>

static int out(OwRecorder *r, const void *d, size_t n)
{
    if (!r->f || !r->ok) return 0;
    r->crc = ow_crc32(r->crc, d, n);
    if (fwrite(d, 1, n, r->f) != n) r->ok = 0;
    return r->ok;
}

int ow_rec_start(OwRecorder *r, const char *path, int frame_bytes, const void *header, size_t header_len)
{
    memset(r, 0, sizeof(*r));
    if (frame_bytes < 1 || frame_bytes > OW_FRAME_MAX) return 0;
    r->frame = frame_bytes;
    r->f = fopen(path, "wb");
    if (!r->f) return 0;
    r->ok = 1;
    return out(r, header, header_len);
}

static void flush(OwRecorder *r)
{
    if (!r->n) return;
    r->buf[0] = (uint8_t)r->n;
    out(r, r->buf, 1 + (size_t)r->n * (size_t)r->frame);
    r->n = 0;
}

void ow_rec_frame(OwRecorder *r, const uint8_t *frame)
{
    if (!r->f) return;
    memcpy(r->buf + 1 + r->n * r->frame, frame, (size_t)r->frame);
    r->frames++;
    if (++r->n == OW_CHUNK) flush(r);
}

int ow_rec_finish(OwRecorder *r, uint32_t digest)
{
    uint8_t t[9], c[4];
    int ok;
    if (!r->f) return 0;
    flush(r);
    t[0] = 0; ow_w32(t + 1, r->frames); ow_w32(t + 5, digest);
    out(r, t, sizeof(t));
    ow_w32(c, r->crc);
    if (r->ok && fwrite(c, 1, 4, r->f) != 4) r->ok = 0;
    ok = r->ok && fclose(r->f) == 0;
    if (!r->ok) fclose(r->f);
    r->f = NULL;
    return ok;
}

int ow_play_open(OwPlayer *p, const char *path, int frame_bytes, void *header, size_t header_len)
{
    memset(p, 0, sizeof(*p));
    if (frame_bytes < 1 || frame_bytes > OW_FRAME_MAX) return 0;
    p->frame = frame_bytes;
    p->f = fopen(path, "rb");
    if (!p->f) return 0;
    if (fread(header, 1, header_len, p->f) != header_len) { ow_play_close(p); return 0; }
    p->crc = ow_crc32(0, header, header_len);
    return 1;
}

int ow_play_next(OwPlayer *p)
{
    uint8_t n, tr[12];
    size_t bytes;
    if (!p->f || fread(&n, 1, 1, p->f) != 1) return 0;
    if (n == 0) {
        if (fread(tr, 1, 12, p->f) == 12) {
            p->crc = ow_crc32(ow_crc32(p->crc, &n, 1), tr, 8);
            p->complete = ow_r32(tr + 8) == p->crc;
            if (p->complete) { p->frames = ow_r32(tr); p->digest = ow_r32(tr + 4); }
        }
        return 0;
    }
    bytes = (size_t)n * (size_t)p->frame;
    if (n > OW_CHUNK || fread(p->chunk, 1, bytes, p->f) != bytes) return 0;
    p->crc = ow_crc32(ow_crc32(p->crc, &n, 1), p->chunk, bytes);
    return n;
}

void ow_play_close(OwPlayer *p)
{
    if (p->f) fclose(p->f);
    p->f = NULL;
}
