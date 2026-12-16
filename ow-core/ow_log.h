/* ow-core record logs: the building block of crash-safe saves.
 *
 * A log is a file of records appended one after another. Each record is
 *   0 magic u32 | 4 type u8 | 5 sub u8 | 6 zero u16 | 8 key a i32 | 12 key b i32 | 16 length u32 |
 *   20 payload | crc32 of everything before it, u32
 * so a reader can tell a whole record from a cut or damaged one. A game picks its own magic and
 * types, and builds its commit scheme on top (Voxel-X: region logs plus one commit log).
 * Writes go through ow_put, so tests can cut the power after any number of bytes.
 * SPDX-License-Identifier: MIT */
#ifndef OW_LOG_H
#define OW_LOG_H
#include <stdint.h>
#include <stdio.h>

#define OW_REC_HDR 20
#define OW_REC_OVER (OW_REC_HDR + 4)          /* bytes a record adds to its payload */

typedef struct {
    uint32_t magic;
    uint8_t *buf;                             /* OW_REC_OVER + pay_max bytes, owned by the game */
    uint32_t pay_max;
} OwLog;

/* the payload must already sit at buf + OW_REC_HDR; on success *off moves past the record */
int ow_rec_put(FILE *f, const OwLog *l, int type, int sub, int32_t a, int32_t b, uint32_t len, uint32_t *off);
/* reads the record at off into buf. 1 = ok, 0 = clean end of file (or limit), -1 = damaged */
int ow_rec_get(FILE *f, const OwLog *l, uint32_t off, uint32_t limit, uint32_t *total);
/* fields of the record in buf */
int      ow_rec_type(const OwLog *l);
int      ow_rec_sub(const OwLog *l);
int32_t  ow_rec_a(const OwLog *l);
int32_t  ow_rec_b(const OwLog *l);
uint32_t ow_rec_len(const OwLog *l);
static inline uint8_t *ow_rec_payload(const OwLog *l) { return l->buf + OW_REC_HDR; }

/* fwrite that honours ow_fail_after; 1 = all written */
int ow_put(FILE *f, const void *data, size_t n);
/* flush, sync to the card or disk, close; 1 = all reached the file */
int ow_flush_close(FILE *f);
/* test hook: when >= 0, ow_put writes only this many more bytes, then fails (a power cut) */
extern long ow_fail_after;
#endif
