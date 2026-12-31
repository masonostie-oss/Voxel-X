/* ow-core Windows layer: one Win32 window with an OpenGL 1.1 context, keyboard and mouse state,
 * mouse-look capture, F11 full screen, dropped files and frame timing. Windows only; drawing stays
 * in each game. Build with -lopengl32 -lgdi32 -luser32 -lshell32.
 * SPDX-License-Identifier: MIT */
#ifndef OW_WIN_H
#define OW_WIN_H
#include <windows.h>
#include <stdint.h>

typedef struct {
    HWND hwnd;
    HDC  hdc;
    const char *title;
    int  w, h;                        /* client size in pixels */
    int  running, focused;
    int  captured;                    /* mouse-look on: cursor hidden and held in the middle */
    uint8_t held[256];                /* virtual keys down now (VK_LBUTTON, VK_RBUTTON, VK_MBUTTON too; Alt too) */
    uint8_t pressed[256];             /* keys that went down this frame, not counting auto-repeat;
                                         mouse buttons count only during mouse-look */
    int  wheel;                       /* wheel notches this frame, + = away from you */
    char typed;                       /* printable character typed this frame, else 0 */
    int  mouse_x, mouse_y;            /* pointer in client pixels */
    int  mouse_down, mouse_click;     /* left button outside mouse-look; click = went down this frame */
    int  mouse_moved;
    int  look_lost;                   /* the window lost focus during mouse-look this frame */
    char dropped[520];                /* file or folder dragged onto the window, '/' separators */
    void (*on_close)(void);           /* called on close and on Windows shutting down */
    int64_t qpc_freq, qpc_last;       /* qpc_last = the time handed out so far */
} OwWin;

/* makes the window (hidden) and its OpenGL context, vsync on. 1 = ready. */
int  ow_win_open(OwWin *w, HINSTANCE inst, const char *title, int width, int height, int accept_drops);
void ow_win_show(OwWin *w, int show);
void ow_win_alert(OwWin *w, const char *msg);
/* handles waiting messages; returns 0 once the window has been closed */
int  ow_win_pump(OwWin *w);
/* milliseconds since the last call that returned non-zero; if fewer than min_ms have passed it
 * sleeps the rest and returns 0 (pump again, then call again). The part of a millisecond left over counts towards
 * the next frame, so the milliseconds add up to the real time (ow_frame.h). */
int  ow_win_elapsed(OwWin *w, int min_ms);
/* mouse-look: want = 1 hides the cursor and reports movement since the last frame in *dx, *dy */
void ow_win_look(OwWin *w, int want, int *dx, int *dy);
/* clears the per-frame fields (pressed, wheel, typed, click, moved, look_lost, dropped) */
void ow_win_end_frame(OwWin *w);
void ow_win_swap(OwWin *w);
void ow_win_fullscreen_toggle(OwWin *w);
/* the exe's folder with '/' separators and a trailing '/'; also makes it the working folder */
void ow_win_exe_dir(char *out, int n);
unsigned ow_win_entropy(void);
#endif
