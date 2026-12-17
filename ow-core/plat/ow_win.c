/* SPDX-License-Identifier: MIT */
#include "ow_win.h"
#include <shellapi.h>
#include <GL/gl.h>
#include <direct.h>
#include <string.h>

static OwWin *the;                    /* one window per program */
static WINDOWPLACEMENT saved_place = { sizeof(saved_place), 0, 0, { 0, 0 }, { 0, 0 }, { 0, 0, 0, 0 } };

void ow_win_fullscreen_toggle(OwWin *w)
{
    DWORD style = GetWindowLong(w->hwnd, GWL_STYLE);
    if (style & WS_OVERLAPPEDWINDOW) {
        MONITORINFO mi = { sizeof(mi), { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, 0 };
        if (GetWindowPlacement(w->hwnd, &saved_place)
            && GetMonitorInfo(MonitorFromWindow(w->hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLong(w->hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(w->hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
    } else {
        SetWindowLong(w->hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(w->hwnd, &saved_place);
        SetWindowPos(w->hwnd, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}

static void mouse_button(OwWin *w, int vk, int down)
{
    w->held[vk] = (uint8_t)down;
    if (down && w->captured) w->pressed[vk] = 1;
}

static LRESULT CALLBACK wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    OwWin *w = the;
    if (!w) return DefWindowProc(h, msg, wp, lp);
    switch (msg) {
    case WM_CLOSE: if (w->on_close) w->on_close(); w->running = 0; return 0;
    case WM_QUERYENDSESSION: if (w->on_close) w->on_close(); return TRUE;
    case WM_SIZE:
        if (LOWORD(lp) && HIWORD(lp)) { w->w = LOWORD(lp); w->h = HIWORD(lp); }
        return 0;
    case WM_SETFOCUS: w->focused = 1; return 0;
    case WM_KILLFOCUS:
        w->focused = 0;
        memset(w->held, 0, sizeof(w->held));
        w->mouse_down = 0;
        if (w->captured) w->look_lost = 1;
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_F11 && !(lp & (1 << 30))) { ow_win_fullscreen_toggle(w); return 0; }
        w->held[wp & 255] = 1;
        if (!(lp & (1 << 30))) w->pressed[wp & 255] = 1;
        return 0;
    case WM_KEYUP: w->held[wp & 255] = 0; return 0;
    /* Alt (and F10, and any key while Alt is down) comes as a system key: kept like any other key, so it can be
     * bound, but Alt+F4 still goes to Windows to close the window. Letting the rest through would open the
     * window menu on Alt's release and freeze the game until another key */
    case WM_SYSKEYDOWN:
        if (wp == VK_F4 && (lp & (1 << 29))) return DefWindowProc(h, msg, wp, lp);
        w->held[wp & 255] = 1;
        if (!(lp & (1 << 30))) w->pressed[wp & 255] = 1;
        return 0;
    case WM_SYSKEYUP: w->held[wp & 255] = 0; return 0;
    case WM_SYSCHAR: return 0;                         /* no beep for Alt and a letter */
    case WM_CHAR: if (wp >= 32 && wp < 127) w->typed = (char)wp; return 0;
    case WM_MOUSEMOVE:
        w->mouse_x = (short)LOWORD(lp);
        w->mouse_y = (short)HIWORD(lp);
        w->mouse_moved = 1;
        return 0;
    case WM_LBUTTONDOWN:
        SetCapture(h);
        w->mouse_x = (short)LOWORD(lp);
        w->mouse_y = (short)HIWORD(lp);
        if (!w->captured) { w->mouse_down = 1; w->mouse_click = 1; }
        mouse_button(w, VK_LBUTTON, 1);
        return 0;
    case WM_LBUTTONUP: ReleaseCapture(); w->mouse_down = 0; mouse_button(w, VK_LBUTTON, 0); return 0;
    case WM_RBUTTONDOWN: mouse_button(w, VK_RBUTTON, 1); return 0;
    case WM_RBUTTONUP: mouse_button(w, VK_RBUTTON, 0); return 0;
    case WM_MBUTTONDOWN: mouse_button(w, VK_MBUTTON, 1); return 0;   /* the middle button, so it can be bound */
    case WM_MBUTTONUP: mouse_button(w, VK_MBUTTON, 0); return 0;
    case WM_MOUSEWHEEL: w->wheel += GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1; return 0;
    case WM_DROPFILES: {
        HDROP d = (HDROP)wp;
        if (DragQueryFileA(d, 0, w->dropped, sizeof(w->dropped) - 1)) {
            char *p;
            for (p = w->dropped; *p; p++) if (*p == '\\') *p = '/';
        }
        DragFinish(d);
        return 0;
    }
    default: return DefWindowProc(h, msg, wp, lp);
    }
}

int ow_win_open(OwWin *w, HINSTANCE inst, const char *title, int width, int height, int accept_drops)
{
    WNDCLASSA wc;
    PIXELFORMATDESCRIPTOR pfd;
    RECT r;
    LARGE_INTEGER q;
    typedef BOOL (WINAPI *swap_fn)(int);
    swap_fn swap_interval;

    memset(w, 0, sizeof(*w));
    w->title = title;
    w->w = width;
    w->h = height;
    w->running = 1;
    w->focused = 1;
    the = w;

    memset(&wc, 0, sizeof(wc));
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = title;
    RegisterClassA(&wc);
    r.left = 0; r.top = 0; r.right = width; r.bottom = height;
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    w->hwnd = CreateWindowA(title, title, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                            CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL);
    if (!w->hwnd) return 0;
    if (accept_drops) DragAcceptFiles(w->hwnd, TRUE);
    w->hdc = GetDC(w->hwnd);
    memset(&pfd, 0, sizeof(pfd));
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    SetPixelFormat(w->hdc, ChoosePixelFormat(w->hdc, &pfd), &pfd);
    if (!wglMakeCurrent(w->hdc, wglCreateContext(w->hdc))) return 0;
    swap_interval = (swap_fn)(void *)wglGetProcAddress("wglSwapIntervalEXT");
    if (swap_interval) swap_interval(1);
    QueryPerformanceFrequency(&q);
    w->qpc_freq = q.QuadPart;
    QueryPerformanceCounter(&q);
    w->qpc_last = q.QuadPart;
    return 1;
}

void ow_win_show(OwWin *w, int show) { ShowWindow(w->hwnd, show); }
void ow_win_alert(OwWin *w, const char *msg) { MessageBoxA(w->hwnd, msg, w->title, MB_ICONERROR); }
void ow_win_swap(OwWin *w) { SwapBuffers(w->hdc); }

int ow_win_pump(OwWin *w)
{
    MSG msg;
    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return w->running;
}

int ow_win_elapsed(OwWin *w, int min_ms)
{
    LARGE_INTEGER now;
    int ms;
    QueryPerformanceCounter(&now);
    ms = (int)((now.QuadPart - w->qpc_last) * 1000 / w->qpc_freq);
    if (ms < min_ms) { Sleep((DWORD)(min_ms - ms)); return 0; }
    w->qpc_last = now.QuadPart;
    return ms;
}

void ow_win_look(OwWin *w, int want, int *dx, int *dy)
{
    *dx = *dy = 0;
    if (want && w->focused) {
        POINT c, m;
        c.x = w->w / 2;
        c.y = w->h / 2;
        ClientToScreen(w->hwnd, &c);
        if (!w->captured) {
            ShowCursor(FALSE);
            w->captured = 1;
            SetCursorPos(c.x, c.y);
        } else if (GetCursorPos(&m)) {
            *dx = m.x - c.x;
            *dy = m.y - c.y;
            if (*dx || *dy) SetCursorPos(c.x, c.y);
        }
    } else if (w->captured) {
        ShowCursor(TRUE);
        w->captured = 0;
    }
}

void ow_win_end_frame(OwWin *w)
{
    memset(w->pressed, 0, sizeof(w->pressed));
    w->wheel = 0;
    w->typed = 0;
    w->mouse_click = 0;
    w->mouse_moved = 0;
    w->look_lost = 0;
    w->dropped[0] = 0;
}

void ow_win_exe_dir(char *out, int n)
{
    char *s;
    SetProcessDPIAware();
    GetModuleFileNameA(NULL, out, (DWORD)(n - 1));
    out[n - 1] = 0;
    for (s = out; *s; s++) if (*s == '\\') *s = '/';
    s = strrchr(out, '/');
    if (s) s[1] = 0;
    _chdir(out);
}

unsigned ow_win_entropy(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (unsigned)(t.QuadPart * 2654435761u) ^ GetTickCount();
}
