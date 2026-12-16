/* ow-core fixed-point math: 20.12 fx32 and 65,536-step angles. Integer only.
 * SPDX-License-Identifier: MIT */
#ifndef OW_FX_H
#define OW_FX_H
#include <stdint.h>

typedef int32_t fx32;                 /* 20.12 fixed point */
#define FX_ONE   4096
#define FXI(i)   ((fx32)(i) * FX_ONE)

/* floor(a / 2^s) for any sign, without right-shifting a negative value */
static inline int32_t floor_shift(int32_t a, int s)
{
    return a >= 0 ? (a >> s) : -(int32_t)((((uint32_t)(-(a + 1))) >> s) + 1u);
}
static inline int32_t fx_floor(fx32 a) { return floor_shift(a, 12); }
/* both round toward zero, as C integer division does */
static inline fx32 fx_mul(fx32 a, fx32 b) { return (fx32)(((int64_t)a * b) / FX_ONE); }
static inline fx32 fx_div(fx32 a, fx32 b) { return (fx32)(((int64_t)a * FX_ONE) / b); }
fx32 fx_sin(uint16_t angle);          /* 65536 = one turn; table of 1024 steps */
fx32 fx_cos(uint16_t angle);
#endif
