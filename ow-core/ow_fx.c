/* SPDX-License-Identifier: MIT */
#include "ow_fx.h"
#include "ow_sintab.h"

fx32 fx_sin(uint16_t a) { return SINTAB[a >> 6]; }
fx32 fx_cos(uint16_t a) { return SINTAB[(uint16_t)(a + 16384u) >> 6]; }
