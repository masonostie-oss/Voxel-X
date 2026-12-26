/* 1.9: the DSi timing build (make -f Makefile.ds TIMING=1): how long each part of a frame took, shown on the top screen.
 * Without TIMING every PROF is just its statement */
#ifndef VX_PROF_H
#define VX_PROF_H
#include <stdint.h>
enum { P_LAND, P_LIGHT, P_TINT, P_MESH, P_SIM, P_SAVE, P_SCREENS, P_SCENE, P_DRAW, P_OTHER, P_N };
#ifdef TIMING
extern uint32_t (*prof_clock)(void);   /* microseconds; set by the platform */
extern uint32_t prof_us[P_N];          /* this frame's so far */
#define PROF(k, stmt) do { uint32_t prof_t0_ = prof_clock ? prof_clock() : 0; stmt; \
                           if (prof_clock) prof_us[k] += prof_clock() - prof_t0_; } while (0)
#else
#define PROF(k, stmt) do { stmt; } while (0)
#endif
#endif
