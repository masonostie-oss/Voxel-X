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
uint32_t ow_nds_ms(void) { return vblanks * 1000u / 60u; }

unsigned ow_nds_entropy(void)
{
    return cpuGetTiming() * 2654435761u ^ (unsigned)time(NULL) ^ vblanks;
}

int ow_nds_storage(char *root, int n)
{
    DIR *d;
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
