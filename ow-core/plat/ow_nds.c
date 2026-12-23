/* SPDX-License-Identifier: MIT */
#include <nds.h>
#include <fat.h>
#include <dirent.h>
#include <stdio.h>
#include <time.h>
#include "ow_nds.h"

static volatile uint32_t vblanks;
static void on_vblank(void) { vblanks++; }

void ow_nds_boot(void)
{
    defaultExceptionHandler();
    if (isDSiMode()) setCpuClock(true);
    cpuStartTiming(0);
    irqSet(IRQ_VBLANK, on_vblank);
}

uint32_t ow_nds_vblanks(void) { return vblanks; }
/* 0.9.6: milliseconds from the vblank count at the DSi's real 59.8261 Hz, in 64 bits so it no longer wraps after
 * about 20 hours (it wraps after 49 days, and callers subtract, so even that is harmless) */
uint32_t ow_nds_ms(void) { return (uint32_t)((uint64_t)vblanks * 10000000u / 598261u); }

unsigned ow_nds_entropy(void)
{
    return cpuGetTiming() * 2654435761u ^ (unsigned)time(NULL) ^ vblanks;
}

int ow_nds_storage(char *root, int n)
{
    DIR *d;
    if (!root || n <= 0) return 0;                  /* 0.9.6: no buffer, no storage */
    if (!fatInitDefault()) return 0;
    snprintf(root, (size_t)n, "fat:/");
    if (isDSiMode() && (d = opendir("sd:/")) != NULL) {
        closedir(d);
        snprintf(root, (size_t)n, "sd:/");
    }
    return 1;
}

void ow_nds_fatal(const char *title, const char *msg)
{
    soundDisable();                                 /* 0.9.6: stop the sound and its timers before the message */
    TIMER_CR(2) = 0;
    TIMER_CR(3) = 0;
    consoleDemoInit();
    printf("\n %s\n\n %s\n", title, msg);
    for (;;) swiWaitForVBlank();
}

int ow_nds_lid_shut(uint32_t held)
{
    static int was;
    int shut = (held & KEY_LID) && !was;
    was = !!(held & KEY_LID);
    return shut;
}
