/* ow-core replay files: a game's start-state header, then one fixed-size input frame per tick,
 * written in chunks of up to 64 frames, then a trailer with the frame count and the game's
 * end-state digest, then a crc32 of everything before it.
 *   header | (u8 n, n frames)... | u8 0 | frames u32 | digest u32 | crc32 u32
 * The game encodes its own header and frames; ow-core only frames, checks and counts them.
 * SPDX-License-Identifier: MIT */
#ifndef OW_REPLAY_H
#define OW_REPLAY_H
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>

#define OW_FRAME_MAX 32               /* largest input frame, bytes */
#define OW_CHUNK     64               /* frames per chunk */

typedef struct {
    FILE    *f;
    int      frame, n, ok;
    uint32_t frames, crc;
    uint8_t  buf[1 + OW_CHUNK * OW_FRAME_MAX];
} OwRecorder;
int  ow_rec_start(OwRecorder *r, const char *path, int frame_bytes, const void *header, size_t header_len);
void ow_rec_frame(OwRecorder *r, const uint8_t *frame);
int  ow_rec_finish(OwRecorder *r, uint32_t digest);    /* 1 = file complete */

typedef struct {
    FILE    *f;
    int      frame;
    uint32_t crc;
    int      complete;                /* trailer found and its crc matched */
    uint32_t frames, digest;          /* from the trailer, when complete */
    uint8_t  chunk[OW_CHUNK * OW_FRAME_MAX];
} OwPlayer;
/* reads header_len bytes of header into header; 1 = opened */
int  ow_play_open(OwPlayer *p, const char *path, int frame_bytes, void *header, size_t header_len);
/* frames now in chunk (1..64), or 0 at the end of the file (complete says how it ended) */
int  ow_play_next(OwPlayer *p);
void ow_play_close(OwPlayer *p);
#endif
