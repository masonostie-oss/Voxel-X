/* ow-core frame clock: how many whole milliseconds a frame gets, from a counter much finer than that.
 * last is the time handed out so far, not the time of the last frame: the part of a millisecond that doesn't fit in
 * this frame stays on the clock for the next one. Without that a game runs slow, by up to a millisecond
 * a frame (96% speed at 60 and 120 frames a second, 86% at 144).
 *     ms = ow_frame_ms(&last, counts_a_second, counter_now(), 8, &wait);
 *     if (!ms) { sleep(wait); try again; }
 * min_ms holds the frame rate down: 0 comes back until that long has passed. A quarter of a millisecond early is let
 * through, so 7 fits a 144 Hz screen (6.94 ms) instead of missing every other picture.
 * Integer only. SPDX-License-Identifier: MIT */
#ifndef OW_FRAME_H
#define OW_FRAME_H
#include <stdint.h>

static inline int ow_frame_ms(int64_t *last, int64_t freq, int64_t now, int min_ms, int *wait_ms)
{
    int64_t gone = now - *last;
    int ms = (int)(gone * 1000 / freq);
    *wait_ms = 0;
    if (ms < 1 || gone * 4000 < ((int64_t)min_ms * 4 - 1) * freq) {
        *wait_ms = min_ms > ms ? min_ms - ms : 1;
        return 0;
    }
    *last = now - (gone * 1000 - (int64_t)ms * freq + 500) / 1000;
    return ms;
}
#endif
