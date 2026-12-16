/* Windows front end: Win32 window and input, OpenGL 1.1 drawing. No other libraries.
 * SPDX-License-Identifier: MIT */
#include <windows.h>
#include <shellapi.h>
#include <GL/gl.h>
#include <direct.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../app/app.h"

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#define MAX_RADIUS 11
#define CHUNKS     60000
#define CANVAS_H   192
#define CANVAS_MAX 512

static HWND hwnd;
static HDC hdc;
static int win_w = 1024, win_h = 768, running = 1, focused = 1, captured;
static uint32_t key_held, key_pressed;
static int wheel, slot_key, mouse_x, mouse_y, mouse_down, mouse_click, mouse_moved;
static char typed;
static char dropped[520];
static WINDOWPLACEMENT saved_place = { sizeof(saved_place), 0, 0, { 0, 0 }, { 0, 0 }, { 0, 0, 0, 0 } };

static GLuint tex[T_COUNT], icon_tex[I_END - I_STICK], overlay_tex, lists;
#define SLOTS ((2 * MAX_RADIUS + 1) * (2 * MAX_RADIUS + 1) * WORLD_SECS_Y)
static uint32_t cache_rev[SLOTS];
static uint16_t canvas_px[CANVAS_MAX * CANVAS_H];
static uint32_t canvas_rgba[CANVAS_MAX * CANVAS_H];
static Canvas canvas = { canvas_px, 256, CANVAS_H };

/* ---------------------------------------------------------------- input */
static uint32_t keybits(WPARAM k)
{
    switch (k) {
    case 'W': return K_UP;
    case 'S': return K_DOWN;
    case 'A': return K_LEFT;
    case 'D': return K_RIGHT;
    case VK_UP: return K_UP | K_MUP;
    case VK_DOWN: return K_DOWN | K_MDOWN;
    case VK_LEFT: return K_LEFT;
    case VK_RIGHT: return K_RIGHT;
    case VK_SPACE: return K_JUMP;
    case VK_SHIFT: return K_SNEAK;
    case VK_ESCAPE: return K_PAUSE | K_BACK;
    case VK_BACK: return K_BACK;
    case VK_RETURN: return K_OK;
    case VK_TAB: return K_MDOWN;
    case 'E': return K_CRAFT;
    case 'F': return K_FLY;
    default: return 0;
    }
}

static void fullscreen_toggle(void)
{
    DWORD style = GetWindowLong(hwnd, GWL_STYLE);
    if (style & WS_OVERLAPPEDWINDOW) {
        MONITORINFO mi = { sizeof(mi), { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, 0 };
        if (GetWindowPlacement(hwnd, &saved_place)
            && GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLong(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
    } else {
        SetWindowLong(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd, &saved_place);
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}

static void mouse_button(uint32_t bit, int down)
{
    if (down) { key_held |= bit; if (captured) key_pressed |= bit; }
    else key_held &= ~bit;
}

static LRESULT CALLBACK wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CLOSE: app_suspend(); running = 0; return 0;
    case WM_QUERYENDSESSION: app_suspend(); return TRUE;
    case WM_SIZE:
        if (LOWORD(lp) && HIWORD(lp)) { win_w = LOWORD(lp); win_h = HIWORD(lp); }
        return 0;
    case WM_SETFOCUS: focused = 1; return 0;
    case WM_KILLFOCUS:
        focused = 0;
        key_held = 0;
        mouse_down = 0;
        if (captured) key_pressed |= K_PAUSE;
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_F11 && !(lp & (1 << 30))) { fullscreen_toggle(); return 0; }
        key_held |= keybits(wp);
        if (!(lp & (1 << 30))) {
            key_pressed |= keybits(wp);
            if (wp >= '1' && wp <= '9') slot_key = (int)(wp - '0');
            if (wp == '0') slot_key = 10;
            if (wp == VK_OEM_MINUS) slot_key = 11;
            if (wp == VK_OEM_PLUS) slot_key = 12;
        }
        return 0;
    case WM_KEYUP: key_held &= ~keybits(wp); return 0;
    case WM_CHAR: if (wp >= 32 && wp < 127) typed = (char)wp; return 0;
    case WM_MOUSEMOVE:
        mouse_x = (short)LOWORD(lp);
        mouse_y = (short)HIWORD(lp);
        mouse_moved = 1;
        return 0;
    case WM_LBUTTONDOWN:
        SetCapture(h);
        mouse_x = (short)LOWORD(lp);
        mouse_y = (short)HIWORD(lp);
        if (!captured) { mouse_down = 1; mouse_click = 1; }
        mouse_button(K_BREAK, 1);
        return 0;
    case WM_LBUTTONUP: ReleaseCapture(); mouse_down = 0; mouse_button(K_BREAK, 0); return 0;
    case WM_RBUTTONDOWN: mouse_button(K_PLACE, 1); return 0;
    case WM_RBUTTONUP: mouse_button(K_PLACE, 0); return 0;
    case WM_MOUSEWHEEL: wheel += GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1; return 0;
    case WM_DROPFILES: {
        HDROP d = (HDROP)wp;
        if (DragQueryFileA(d, 0, dropped, sizeof(dropped) - 1)) {
            char *p;
            for (p = dropped; *p; p++) if (*p == '\\') *p = '/';
        }
        DragFinish(d);
        return 0;
    }
    default: return DefWindowProc(h, msg, wp, lp);
    }
}

/* ---------------------------------------------------------------- drawing */
static void gl_setup(void)
{
    int t, i;
    glGenTextures(T_COUNT, tex);
    glGenTextures(I_END - I_STICK, icon_tex);
    for (t = 0; t < T_COUNT + I_END - I_STICK; t++) {
        uint16_t px[256];
        uint8_t rgba[256 * 4];
        if (t < T_COUNT) tex_generate(t, px);
        else item_icon((item_t)(I_STICK + t - T_COUNT), px);
        for (i = 0; i < 256; i++) {
            int r = px[i] & 31, g = (px[i] >> 5) & 31, b = (px[i] >> 10) & 31;
            rgba[i * 4] = (uint8_t)(r * 255 / 31);
            rgba[i * 4 + 1] = (uint8_t)(g * 255 / 31);
            rgba[i * 4 + 2] = (uint8_t)(b * 255 / 31);
            rgba[i * 4 + 3] = (uint8_t)((px[i] & 0x8000) ? (t == T_WATER ? 170 : 255) : 0);
        }
        glBindTexture(GL_TEXTURE_2D, t < T_COUNT ? tex[t] : icon_tex[t - T_COUNT]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    glGenTextures(1, &overlay_tex);
    glBindTexture(GL_TEXTURE_2D, overlay_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, CANVAS_MAX, 256, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    lists = glGenLists(SLOTS * 2);
}

static void compile(const SecSlot *s, GLuint list, int water, int dark)
{
    static const float shade[6] = { 0.80f, 0.80f, 1.00f, 0.50f, 0.65f, 0.65f };
    const MeshChunk *c;
    int t, i, k;
    glNewList(list, GL_COMPILE);
    for (t = 0; t < T_COUNT; t++) {
        int open = 0;
        if ((t == T_WATER) != water) continue;
        for (c = s->mesh; c; c = c->next) for (i = 0; i < c->n; i++) {
            const Quad *q = &c->q[i];
            uint8_t pos[4][3], uv[4][2];
            float l;
            if (q->tex != t) continue;
            if (!open) {
                glBindTexture(GL_TEXTURE_2D, tex[t]);
                glBegin(GL_QUADS);
                open = 1;
            }
            l = (0.07f + 0.93f * powf((float)QUAD_LIGHT(q->light, dark) / 15.0f, 1.4f)) * shade[QUAD_FACE(q)];
            glColor3f(l, l, l);
            quad_corners(q, pos, uv);
            for (k = 0; k < 4; k++) {
                glTexCoord2f(uv[k][0] * 0.25f, uv[k][1] * 0.25f);   /* quarter blocks */
                glVertex3f(pos[k][0] * 0.25f, pos[k][1] * 0.25f, pos[k][2] * 0.25f);
            }
        }
        if (open) glEnd();
    }
    glEndList();
}

/* items on the ground: block items as small spinning cubes, other items as a spinning flat icon */
static void draw_drops(const Scene *sc, float ex, float ey, float ez)
{
    static const signed char cube[6][4][3] = {
        { {0,0,0},{0,1,0},{1,1,0},{1,0,0} }, { {0,0,1},{1,0,1},{1,1,1},{0,1,1} },
        { {0,1,0},{0,1,1},{1,1,1},{1,1,0} }, { {0,0,0},{1,0,0},{1,0,1},{0,0,1} },
        { {0,0,0},{0,0,1},{0,1,1},{0,1,0} }, { {1,0,0},{1,1,0},{1,1,1},{1,0,1} } };
    static const float uvs[4][2] = { {0,1},{0,0},{1,0},{1,1} };
    int i, f, v;
    if (!sc->drops) return;
    glDisable(GL_CULL_FACE);
    for (i = 0; i < DROP_MAX; i++) {
        const Drop *d = &sc->drops[i];
        int t, l;
        float b;
        if (!d->k.count) continue;
        l = QUAD_LIGHT(world_light(sc->w, fx_floor(d->x), fx_floor(d->y + FX_ONE / 4), fx_floor(d->z)), sc->dark);
        b = 0.07f + 0.93f * powf((float)l / 15.0f, 1.4f);
        t = item_icon_tex(d->k.item);
        glPushMatrix();
        glTranslatef(d->x / 4096.0f - ex, d->y / 4096.0f - ey + 0.13f, d->z / 4096.0f - ez);
        glRotatef((float)(d->age % 120) * 3.0f, 0, 1, 0);
        if (t >= 0) {
            glBindTexture(GL_TEXTURE_2D, tex[t]);
            glScalef(0.25f, 0.25f, 0.25f);
            glTranslatef(-0.5f, -0.5f, -0.5f);
            glBegin(GL_QUADS);
            for (f = 0; f < 6; f++) {
                float sh = f == 2 ? 1.0f : f == 3 ? 0.5f : 0.75f;
                glColor3f(b * sh, b * sh, b * sh);
                for (v = 0; v < 4; v++) {
                    glTexCoord2f(uvs[v][0], uvs[v][1]);
                    glVertex3f(cube[f][v][0], cube[f][v][1], cube[f][v][2]);
                }
            }
            glEnd();
        } else if (d->k.item >= I_STICK && d->k.item < I_END) {
            glBindTexture(GL_TEXTURE_2D, icon_tex[d->k.item - I_STICK]);
            glColor3f(b, b, b);
            glBegin(GL_QUADS);
            glTexCoord2f(0, 1); glVertex3f(-0.2f, -0.13f, 0);
            glTexCoord2f(1, 1); glVertex3f(0.2f, -0.13f, 0);
            glTexCoord2f(1, 0); glVertex3f(0.2f, 0.27f, 0);
            glTexCoord2f(0, 0); glVertex3f(-0.2f, 0.27f, 0);
            glEnd();
        }
        glPopMatrix();
    }
    glColor3f(1, 1, 1);
    glEnable(GL_CULL_FACE);
}

static void draw_world(const Scene *sc, int *quads)
{
    static int visible[SLOTS];
    World *w = sc->w;
    int n = 0, i, sy, pass;
    float ex = sc->ex / 4096.0f, ey = sc->ey / 4096.0f, ez = sc->ez / 4096.0f;
    float aspect = (float)win_w / (float)win_h, top = 0.05f * tanf(35.0f * 3.14159265f / 180.0f);
    fx32 tan_y = 2868, tan_x = (fx32)(2868 * aspect);
    float far_d = (float)((w->radius - 1) * 16);
    float night = sc->dark / 11.0f;
    GLfloat fog[4];
    static int list_dark = -1;

    /* the sky goes from day blue to night blue; lit faces were baked for one darkness, so rebuild them */
    fog[0] = 0.55f + (0.02f - 0.55f) * night;
    fog[1] = 0.72f + (0.03f - 0.72f) * night;
    fog[2] = 0.95f + (0.08f - 0.95f) * night;
    fog[3] = 1.0f;
    if (list_dark != sc->dark) {
        memset(cache_rev, 0, sizeof(cache_rev));
        list_dark = sc->dark;
    }

    if (sc->underground) { fog[0] = 0.02f; fog[1] = 0.02f; fog[2] = 0.03f; }
    if (sc->in_water) { fog[0] = 0.05f; fog[1] = 0.15f; fog[2] = 0.40f; }
    glClearColor(fog[0], fog[1], fog[2], 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-top * aspect, top * aspect, -top, top, 0.05, 600.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotatef(-sc->pitch * 360.0f / 65536.0f, 1, 0, 0);
    glRotatef(180.0f - sc->yaw * 360.0f / 65536.0f, 0, 1, 0);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.3f);
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, sc->in_water ? 2.0f : far_d * 0.6f);
    glFogf(GL_FOG_END, sc->in_water ? 24.0f : far_d * 1.15f);
    glFogfv(GL_FOG_COLOR, fog);

    *quads = 0;
    for (i = 0; i < w->dim * w->dim; i++) {
        Column *c = &w->cols[i];
        if (!c->loaded) continue;
        for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            SecSlot *s = &c->sec[sy];
            int id = i * WORLD_SECS_Y + sy;
            if (!s->quads) continue;
            if (!view_visible(FXI(c->cx * 16 + 8) - sc->ex, FXI(sy * 16 + 8) - sc->ey,
                              FXI(c->cz * 16 + 8) - sc->ez, sc->yaw, sc->pitch, tan_x, tan_y))
                continue;
            if (cache_rev[id] != s->rev) {
                compile(s, lists + id * 2, 0, sc->dark);
                compile(s, lists + id * 2 + 1, 1, sc->dark);
                cache_rev[id] = s->rev;
            }
            visible[n++] = id;
            *quads += s->quads;
        }
    }
    for (pass = 0; pass < 2; pass++) {
        if (pass) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
        for (i = 0; i < n; i++) {
            Column *c = &w->cols[visible[i] / WORLD_SECS_Y];
            glPushMatrix();
            glTranslatef(c->cx * 16 - ex, (visible[i] % WORLD_SECS_Y) * 16 - ey, c->cz * 16 - ez);
            glCallList(lists + visible[i] * 2 + pass);
            glPopMatrix();
        }
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    draw_drops(sc, ex, ey, ez);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_FOG);

    if (sc->has_target) {
        float a = -0.003f, b = 1.003f;
        static const int edge[12][2] = { {0,1},{1,3},{3,2},{2,0},{4,5},{5,7},{7,6},{6,4},{0,4},{1,5},{2,6},{3,7} };
        glColor3f(0.05f, 0.05f, 0.05f);
        glLineWidth(2.0f);
        glBegin(GL_LINES);
        for (i = 0; i < 24; i++) {
            int v = edge[i / 2][i % 2];
            glVertex3f(sc->tx - ex + ((v & 1) ? b : a), sc->ty - ey + ((v & 2) ? b : a),
                       sc->tz - ez + ((v & 4) ? b : a));
        }
        glEnd();
    }
}

static void draw_overlay(void)
{
    int i, n = canvas.w * CANVAS_H;
    float u = (float)canvas.w / CANVAS_MAX, v = (float)CANVAS_H / 256;
    for (i = 0; i < n; i++) {
        uint16_t p = canvas_px[i];
        uint32_t r = (p & 31) * 255 / 31, g = ((p >> 5) & 31) * 255 / 31, b = ((p >> 10) & 31) * 255 / 31;
        canvas_rgba[i] = (p & 0x8000) ? (0xFF000000u | (b << 16) | (g << 8) | r) : 0;
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, overlay_tex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, canvas.w, CANVAS_H, GL_RGBA, GL_UNSIGNED_BYTE, canvas_rgba);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    glColor3f(1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(0, v); glVertex2f(-1, -1);
    glTexCoord2f(u, v); glVertex2f(1, -1);
    glTexCoord2f(u, 0); glVertex2f(1, 1);
    glTexCoord2f(0, 0); glVertex2f(-1, 1);
    glEnd();
}

/* ---------------------------------------------------------------- main */
static unsigned drives(void) { return GetLogicalDrives(); }
static unsigned entropy(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (unsigned)(t.QuadPart * 2654435761u) ^ GetTickCount();
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    WNDCLASSA wc;
    PIXELFORMATDESCRIPTOR pfd;
    RECT r = { 0, 0, 1024, 768 };
    Platform p;
    LARGE_INTEGER freq, last, now;
    char exe[256], *s;
    int frames = 0, fps_ms = 0, quads = 0;
    typedef BOOL (WINAPI *swap_fn)(int);
    swap_fn swap_interval;
    (void)prev; (void)cmd;

    SetProcessDPIAware();
    GetModuleFileNameA(NULL, exe, sizeof(exe) - 1);
    exe[sizeof(exe) - 1] = 0;
    for (s = exe; *s; s++) if (*s == '\\') *s = '/';
    s = strrchr(exe, '/');
    if (s) s[1] = 0;
    _chdir(exe);

    memset(&wc, 0, sizeof(wc));
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "Voxel X";
    RegisterClassA(&wc);
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    hwnd = CreateWindowA("Voxel X", "Voxel X", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                         CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL);
    DragAcceptFiles(hwnd, TRUE);
    hdc = GetDC(hwnd);
    memset(&pfd, 0, sizeof(pfd));
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    SetPixelFormat(hdc, ChoosePixelFormat(hdc, &pfd), &pfd);
    if (!wglMakeCurrent(hdc, wglCreateContext(hdc))) {
        MessageBoxA(hwnd, "Could not start OpenGL.", "Voxel X", MB_ICONERROR);
        return 1;
    }
    swap_interval = (swap_fn)(void *)wglGetProcAddress("wglSwapIntervalEXT");
    if (swap_interval) swap_interval(1);
    gl_setup();

    memset(&p, 0, sizeof(p));
    strcpy(p.data_dir, ".");
    snprintf(p.browse_start, sizeof(p.browse_start), "%s", exe);
    p.max_radius = MAX_RADIUS;
    p.chunks = CHUNKS;
    p.world_mem = malloc(world_mem_size(MAX_RADIUS, CHUNKS));
    p.drives = drives;
    p.entropy = entropy;
    if (!p.world_mem) {
        MessageBoxA(hwnd, "Not enough memory.", "Voxel X", MB_ICONERROR);
        return 1;
    }
    app_init(&p);

    ShowWindow(hwnd, show);
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);

    while (running) {
        MSG msg;
        Input in;
        Scene sc;
        int ms, want;
        float scale;

        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (!running) break;
        QueryPerformanceCounter(&now);
        ms = (int)((now.QuadPart - last.QuadPart) * 1000 / freq.QuadPart);
        if (ms < 8) { Sleep(8 - ms); continue; }
        last = now;

        canvas.w = CANVAS_H * win_w / win_h;
        if (canvas.w < 256) canvas.w = 256;
        if (canvas.w > CANVAS_MAX) canvas.w = CANVAS_MAX;
        scale = (float)canvas.w / (float)win_w;

        memset(&in, 0, sizeof(in));
        in.held = key_held;
        in.pressed = key_pressed;
        in.wheel = wheel;
        in.slot = slot_key;
        in.ch = typed;
        /* a click shorter than one frame still counts */
        in.ptr_down = mouse_down || mouse_click;
        in.ptr_x = (int)(mouse_x * scale);
        in.ptr_y = mouse_y * CANVAS_H / win_h;
        in.ptr_moved = mouse_moved;
        in.dropped = dropped[0] ? dropped : NULL;

        want = app_wants_mouse() && focused;
        if (want) {
            POINT c, m;
            c.x = win_w / 2;
            c.y = win_h / 2;
            ClientToScreen(hwnd, &c);
            if (!captured) {
                ShowCursor(FALSE);
                captured = 1;
                SetCursorPos(c.x, c.y);
            } else if (GetCursorPos(&m)) {
                in.look_dx = m.x - c.x;
                in.look_dy = m.y - c.y;
                if (in.look_dx || in.look_dy) SetCursorPos(c.x, c.y);
            }
            in.ptr_down = 0;
            in.ptr_moved = 0;
        } else if (captured) {
            ShowCursor(TRUE);
            captured = 0;
        }

        key_pressed = 0;
        wheel = slot_key = 0;
        typed = 0;
        mouse_click = 0;
        mouse_moved = 0;

        if (!app_frame(&in, ms, &canvas, &canvas)) running = 0;
        dropped[0] = 0;

        glViewport(0, 0, win_w, win_h);
        app_scene(&sc);
        if (sc.draw3d) draw_world(&sc, &quads);
        else glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        draw_overlay();
        SwapBuffers(hdc);

        frames++;
        fps_ms += ms;
        if (fps_ms >= 500) {
            app_set_fps(frames * 1000 / fps_ms, quads);
            frames = fps_ms = 0;
        }
    }
    app_suspend();
    return 0;
}
