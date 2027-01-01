/* ow-core limits: one game on machines of every size. The rules, the content and the saves are shared; how many creatures
 * there are, how much land is alive and how far you see is one short list of numbers for each machine:
 *     #define GAME_LIMITS(L) \
 *         L(creatures,  24,   48,   100, OW_RULES, "Creatures at once") \
 *         L(view,        3,    8,    32, OW_DRAW,  "Columns of land in sight, each way")
 *     OW_LIMITS(GAME_LIMITS)            in a header, and OW_LIMITS_TABLE(GAME_LIMITS) in one .c file
 * The columns are a DSi, something in between (a 3DS, a phone, an old laptop) and a PC. OW_RULES is a number that changes
 * how a run comes out, OW_DRAW one that only changes what is shown.
 *     Mob mob[OW_MOST(creatures)];                      room for the biggest list this program can use
 *     for (i = 0; i < OW_LIMIT(machine, creatures); i++)
 * A program for one machine is built with OW_ONE_MACHINE (the DS build sets it by itself): there every limit is a plain
 * constant, so the list costs it no bytes and no time. A PC program holds every list and picks one as it runs, so it can
 * also play by the DSi's. Integer only. SPDX-License-Identifier: MIT */
#ifndef OW_LIMITS_H
#define OW_LIMITS_H
#include <stdint.h>

#define OW_DSI      0
#define OW_MIDDLE   1
#define OW_PC       2
#define OW_MACHINES 3
#define OW_RULES    0
#define OW_DRAW     1

#if !defined(OW_ONE_MACHINE) && defined(__NDS__) && defined(ARM9)
#define OW_ONE_MACHINE OW_DSI
#endif

/* the number of machine m, from a row's three */
#define OW_OF_(m, dsi, mid, pc) ((m) == OW_DSI ? (dsi) : (m) == OW_MIDDLE ? (mid) : (pc))
#define OW_LARGER_(a, b) ((a) > (b) ? (a) : (b))

typedef struct { const char *name, *what; int32_t of[OW_MACHINES]; uint8_t kind; } OwLimitRow;   /* a list's row, for tools to show */

#define OW_L_DSI_(n, d, m, p, k, w)   ow_dsi_##n = (d),
#define OW_L_MID_(n, d, m, p, k, w)   ow_middle_##n = (m),
#define OW_L_PC_(n, d, m, p, k, w)    ow_pc_##n = (p),
#define OW_L_ROW_(n, d, m, p, k, w)   { #n, w, { (d), (m), (p) }, (k) },
#define OW_L_SAME_(n, d, m, p, k, w)  && ((k) != OW_RULES || OW_OF_(a, d, m, p) == OW_OF_(b, d, m, p))
#ifdef OW_ONE_MACHINE
#define OW_L_MOST_(n, d, m, p, k, w)  ow_most_##n = OW_OF_(OW_ONE_MACHINE, d, m, p),
#define OW_LIMIT(machine, n)          ((void)(machine), (int32_t)ow_most_##n)
#define OW_L_STRUCT_(LIST)
#define OW_L_LISTS_(LIST)
#else
#define OW_L_MOST_(n, d, m, p, k, w)  ow_most_##n = OW_LARGER_(OW_LARGER_(d, m), p),
#define OW_L_FIELD_(n, d, m, p, k, w) int32_t n;
#define OW_L_D_(n, d, m, p, k, w)     (d),
#define OW_L_M_(n, d, m, p, k, w)     (m),
#define OW_L_P_(n, d, m, p, k, w)     (p),
#define OW_LIMIT(machine, n)          (ow_limits[machine].n)
#define OW_L_STRUCT_(LIST)            typedef struct { LIST(OW_L_FIELD_) } OwLimits; extern const OwLimits ow_limits[OW_MACHINES];
#define OW_L_LISTS_(LIST)             const OwLimits ow_limits[OW_MACHINES] = { { LIST(OW_L_D_) }, { LIST(OW_L_M_) }, { LIST(OW_L_P_) } };
#endif
#define OW_MOST(n) ow_most_##n

#define OW_LIMITS(LIST) \
    enum { LIST(OW_L_DSI_) LIST(OW_L_MID_) LIST(OW_L_PC_) LIST(OW_L_MOST_) ow_limits_end_ }; \
    OW_L_STRUCT_(LIST) \
    extern const OwLimitRow ow_limit_rows[]; extern const int ow_limit_count; \
    static inline int ow_same_rules(int a, int b) { return a == b || (1 LIST(OW_L_SAME_)); }   /* a run comes out the same on both lists */
#define OW_LIMITS_TABLE(LIST) \
    OW_L_LISTS_(LIST) \
    const OwLimitRow ow_limit_rows[] = { LIST(OW_L_ROW_) }; \
    const int ow_limit_count = (int)(sizeof(ow_limit_rows) / sizeof(ow_limit_rows[0]));
#endif
