/* ow-core DS / DSi layer (BlocksDS libnds): start-up, a vblank clock, the SD card, a fatal-error
 * screen and the lid. Drawing and key mapping stay in each game.
 * SPDX-License-Identifier: MIT */
#ifndef OW_NDS_H
#define OW_NDS_H
#include <stdint.h>

/* exception screen, full CPU speed on DSi, vblank counter and CPU timer */
void     ow_nds_boot(void);
uint32_t ow_nds_vblanks(void);        /* 60 per second */
uint32_t ow_nds_ms(void);             /* milliseconds since boot, from the vblank count */
unsigned ow_nds_entropy(void);
/* opens the SD card and writes the folder to use into root: "sd:/" on DSi when it is there,
 * else "fat:/". 1 = ok */
int      ow_nds_storage(char *root, int n);
/* shows title and msg on a text screen and stops */
void     ow_nds_fatal(const char *title, const char *msg);
/* 1 on the frame the lid shuts; pass keysHeld() after scanKeys() */
int      ow_nds_lid_shut(uint32_t held);
#endif
