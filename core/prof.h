/* 1.9: the DSi speed test (Settings > World): how long each part of a frame took. prof_clock is set only while the
 * test runs, so otherwise each PROF is its statement and a test of one pointer */
#ifndef VX_PROF_H
#define VX_PROF_H
#include <stdint.h>
enum { P_LAND, P_LIGHT, P_TINT, P_MESH, P_SIM, P_SAVE, P_SCREENS, P_SCENE, P_DRAW, P_OTHER, P_N };
extern uint32_t (*prof_clock)(void);   /* microseconds; set by the speed test */
extern uint32_t prof_us[P_N];          /* this frame's so far */
#define PROF(k, stmt) do { uint32_t prof_t0_ = prof_clock ? prof_clock() : 0; stmt; \
                           if (prof_clock) prof_us[k] += prof_clock() - prof_t0_; } while (0)
#endif
