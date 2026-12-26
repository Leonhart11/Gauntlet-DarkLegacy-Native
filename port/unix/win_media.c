/* Linux and Mac: the window, keyboard, mouse, OpenGL start-up, clipboard and sound behind the Windows names in
 * include/windows.h, with SDL2. SDL2 is loaded when the program starts (the system's own, else the one in lib/ beside the
 * program), as gamepad.c does on Windows. */
#include <windows.h>
#include <mmsystem.h>
#undef fopen
#undef freopen
#include <SDL2/SDL.h>
#include <dlfcn.h>
#include <pthread.h>
#include "unix_port.h"

#define SDL_LIST(X) \
    X(SDL_InitSubSystem) X(SDL_WasInit) X(SDL_GetError) X(SDL_SetHint) X(SDL_CreateWindow) X(SDL_DestroyWindow) \
    X(SDL_ShowWindow) X(SDL_RaiseWindow) X(SDL_SetWindowTitle) X(SDL_SetWindowFullscreen) X(SDL_SetWindowPosition) \
    X(SDL_SetWindowSize) X(SDL_GetWindowPosition) X(SDL_GetWindowSize) X(SDL_GetWindowFlags) X(SDL_GetWindowDisplayIndex) \
    X(SDL_GetNumVideoDisplays) X(SDL_GetDisplayBounds) X(SDL_GetDisplayUsableBounds) X(SDL_PollEvent) X(SDL_GetMouseState) \
    X(SDL_GL_SetAttribute) X(SDL_GL_CreateContext) X(SDL_GL_DeleteContext) X(SDL_GL_MakeCurrent) X(SDL_GL_GetProcAddress) \
    X(SDL_GL_SetSwapInterval) X(SDL_GL_SwapWindow) X(SDL_CreateRGBSurfaceFrom) X(SDL_FreeSurface) X(SDL_CreateColorCursor) \
    X(SDL_CreateSystemCursor) X(SDL_SetCursor) X(SDL_FreeCursor) X(SDL_ShowCursor) X(SDL_SetClipboardText) X(SDL_GetClipboardText) \
    X(SDL_free) X(SDL_OpenAudioDevice) X(SDL_PauseAudioDevice) X(SDL_ShowSimpleMessageBox) X(SDL_StartTextInput) X(SDL_StopTextInput) \
    X(SDL_HasScreenKeyboardSupport) X(SDL_GetWindowSurface) X(SDL_UpdateWindowSurface) X(SDL_GetKeyFromScancode) X(SDL_NumJoysticks) X(SDL_IsGameController) \
    X(SDL_GameControllerOpen) X(SDL_QuitSubSystem)
static struct {
#define X(f) __typeof__(&f) f;
    SDL_LIST(X)
#undef X
} S;
static void* s_lib;

static void load_sdl(void) {
    static int tried;
    char own[MAX_PATH + 40];
    if (tried) return;
    tried = 1;
#ifdef __APPLE__
    snprintf(own, sizeof own, "%s../Frameworks/libSDL2-2.0.0.dylib", unix_exe_dir());
    s_lib = dlopen(own, RTLD_NOW | RTLD_LOCAL);
    if (!s_lib) { snprintf(own, sizeof own, "%slib/libSDL2-2.0.0.dylib", unix_exe_dir()); s_lib = dlopen(own, RTLD_NOW | RTLD_LOCAL); }
    if (!s_lib) s_lib = dlopen("libSDL2-2.0.0.dylib", RTLD_NOW | RTLD_LOCAL);
#else
    s_lib = dlopen("libSDL2-2.0.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!s_lib) { snprintf(own, sizeof own, "%slib/libSDL2-2.0.so.0", unix_exe_dir()); s_lib = dlopen(own, RTLD_NOW | RTLD_LOCAL); }
#endif
#define X(f) if (s_lib) { S.f = (__typeof__(&f))dlsym(s_lib, #f); if (!S.f) { fprintf(stderr, "SDL2 is too old: no %s\n", #f); s_lib = NULL; } }
    SDL_LIST(X)
#undef X
    if (!s_lib) fprintf(stderr, "SDL2 was not found: %s\n", dlerror());
}
void* unix_sdl_symbol(const char* name) {
    load_sdl();
    return s_lib ? dlsym(s_lib, name) : NULL;
}

/* ---- the window ---- */
struct UnixWindow { SDL_Window* w; LONG style; int out_w, out_h; };

static struct UnixWindow s_win;
static WNDPROC s_proc;

static int video(void) {
    load_sdl();
    if (!s_lib) return 0;
    if (S.SDL_WasInit(SDL_INIT_VIDEO)) return 1;
    S.SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    S.SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    S.SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
    S.SDL_SetHint("SDL_VIDEO_X11_WMCLASS", "gauntlet-dl");
    S.SDL_SetHint("SDL_VIDEO_WAYLAND_WMCLASS", "gauntlet-dl");
    if (S.SDL_InitSubSystem(SDL_INIT_VIDEO)) { fprintf(stderr, "SDL2: %s\n", S.SDL_GetError()); return 0; }
    return 1;
}
ATOM RegisterClassA(const WNDCLASSA* c) { s_proc = c->lpfnWndProc; return 1; }
HWND CreateWindowA(LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID arg) {
    if (!video()) return NULL;
    S.SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    S.SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    S.SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#ifdef __APPLE__
    S.SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
    S.SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    s_win.w = S.SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
                                 SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE);
    if (!s_win.w) { fprintf(stderr, "SDL2: no window: %s\n", S.SDL_GetError()); return NULL; }
    s_win.style = (LONG)style;
    s_win.out_w = w;
    s_win.out_h = h;
    return &s_win;
}
BOOL ShowWindow(HWND w, int how) { S.SDL_ShowWindow(w->w); return TRUE; }
BOOL SetForegroundWindow(HWND w) { S.SDL_RaiseWindow(w->w); return TRUE; }
HWND GetForegroundWindow(void) { return s_win.w && (S.SDL_GetWindowFlags(s_win.w) & SDL_WINDOW_INPUT_FOCUS) ? &s_win : NULL; }
BOOL SetWindowTextA(HWND w, LPCSTR text) { S.SDL_SetWindowTitle(w->w, text); return TRUE; }
LONG GetWindowLongA(HWND w, int which) { return w->style; }
/* a window without its frame is the full screen here: gfx_gl.c takes the frame off for nothing else */
LONG SetWindowLongA(HWND w, int which, LONG v) {
    LONG old = w->style;
    w->style = v;
    if (!(old & WS_OVERLAPPEDWINDOW) && (v & WS_OVERLAPPEDWINDOW)) S.SDL_SetWindowFullscreen(w->w, 0);
    return old;
}
BOOL GetWindowPlacement(HWND w, WINDOWPLACEMENT* p) {
    int x, y, cx, cy;
    S.SDL_GetWindowPosition(w->w, &x, &y);
    S.SDL_GetWindowSize(w->w, &cx, &cy);
    p->rcNormalPosition.left = x;
    p->rcNormalPosition.top = y;
    p->rcNormalPosition.right = x + cx;
    p->rcNormalPosition.bottom = y + cy;
    return TRUE;
}
BOOL SetWindowPlacement(HWND w, const WINDOWPLACEMENT* p) {
    const RECT* r = &p->rcNormalPosition;
    S.SDL_SetWindowSize(w->w, r->right - r->left, r->bottom - r->top);
    S.SDL_SetWindowPosition(w->w, r->left, r->top);
    return TRUE;
}
BOOL SetWindowPos(HWND w, HWND after, int x, int y, int cx, int cy, UINT flags) {
    if (!(w->style & WS_OVERLAPPEDWINDOW)) {
        S.SDL_SetWindowPosition(w->w, x, y);        /* onto that monitor, which the full screen then takes */
        S.SDL_SetWindowFullscreen(w->w, SDL_WINDOW_FULLSCREEN_DESKTOP);
        return TRUE;
    }
    if (!(flags & SWP_NOSIZE)) S.SDL_SetWindowSize(w->w, cx, cy);
    if (!(flags & SWP_NOMOVE)) S.SDL_SetWindowPosition(w->w, x, y);
    return TRUE;
}
BOOL AdjustWindowRect(LPRECT r, DWORD style, BOOL menu) { return TRUE; }
BOOL GetClientRect(HWND w, LPRECT r) {
    int cx = 0, cy = 0;
    S.SDL_GetWindowSize(w->w, &cx, &cy);
    r->left = r->top = 0;
    r->right = cx;
    r->bottom = cy;
    return TRUE;
}
/* the pointer's place is already told within the window */
BOOL GetCursorPos(LPPOINT p) { int x, y; S.SDL_GetMouseState(&x, &y); p->x = x; p->y = y; return TRUE; }
BOOL ScreenToClient(HWND w, LPPOINT p) { return TRUE; }
BOOL PtInRect(const RECT* r, POINT p) { return p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom; }
HICON LoadIconA(HINSTANCE inst, LPCSTR name) { return NULL; }

/* monitors: their number in SDL's list + 1 */
BOOL EnumDisplayMonitors(HDC dc, const RECT* r, MONITORENUMPROC f, LPARAM arg) {
    int i, n = video() ? S.SDL_GetNumVideoDisplays() : 0;
    for (i = 0; i < n; i++) if (!f((HMONITOR)(intptr_t)(i + 1), NULL, NULL, arg)) break;
    return TRUE;
}
HMONITOR MonitorFromWindow(HWND w, DWORD flags) {
    int i = S.SDL_GetWindowDisplayIndex(w->w);
    return (HMONITOR)(intptr_t)((i < 0 ? 0 : i) + 1);
}
BOOL GetMonitorInfoA(HMONITOR m, MONITORINFO* mi) {
    SDL_Rect a = {0, 0, 1280, 800}, b;
    int i = (int)(intptr_t)m - 1;
    S.SDL_GetDisplayBounds(i, &a);
    if (S.SDL_GetDisplayUsableBounds(i, &b)) b = a;
    mi->rcMonitor.left = a.x; mi->rcMonitor.top = a.y; mi->rcMonitor.right = a.x + a.w; mi->rcMonitor.bottom = a.y + a.h;
    mi->rcWork.left = b.x; mi->rcWork.top = b.y; mi->rcWork.right = b.x + b.w; mi->rcWork.bottom = b.y + b.h;
    return TRUE;
}
int GetSystemMetrics(int which) {   /* swapped mouse buttons: the system has already swapped them */
    return which == SM_CMONITORS && video() ? S.SDL_GetNumVideoDisplays() : 0;
}

/* ---- keys ---- */
static unsigned char s_down[256];
static int vk_of(SDL_Keysym k) {
    static const struct { SDL_Scancode sc; int vk; } fixed[] = {
        {SDL_SCANCODE_RETURN, VK_RETURN}, {SDL_SCANCODE_KP_ENTER, VK_RETURN}, {SDL_SCANCODE_ESCAPE, VK_ESCAPE}, {SDL_SCANCODE_BACKSPACE, VK_BACK},
        {SDL_SCANCODE_TAB, VK_TAB}, {SDL_SCANCODE_SPACE, VK_SPACE}, {SDL_SCANCODE_PAGEUP, VK_PRIOR}, {SDL_SCANCODE_PAGEDOWN, VK_NEXT},
        {SDL_SCANCODE_END, VK_END}, {SDL_SCANCODE_HOME, VK_HOME}, {SDL_SCANCODE_LEFT, VK_LEFT}, {SDL_SCANCODE_UP, VK_UP},
        {SDL_SCANCODE_RIGHT, VK_RIGHT}, {SDL_SCANCODE_DOWN, VK_DOWN}, {SDL_SCANCODE_INSERT, VK_INSERT}, {SDL_SCANCODE_DELETE, VK_DELETE},
        {SDL_SCANCODE_LSHIFT, VK_LSHIFT}, {SDL_SCANCODE_RSHIFT, VK_RSHIFT}, {SDL_SCANCODE_LCTRL, VK_LCONTROL}, {SDL_SCANCODE_RCTRL, VK_RCONTROL},
        {SDL_SCANCODE_LALT, VK_LMENU}, {SDL_SCANCODE_RALT, VK_RMENU}, {SDL_SCANCODE_LGUI, VK_LWIN}, {SDL_SCANCODE_RGUI, VK_RWIN},
        {SDL_SCANCODE_APPLICATION, VK_APPS}, {SDL_SCANCODE_CAPSLOCK, VK_CAPITAL}, {SDL_SCANCODE_SCROLLLOCK, VK_SCROLL},
        {SDL_SCANCODE_NUMLOCKCLEAR, VK_NUMLOCK}, {SDL_SCANCODE_PAUSE, VK_PAUSE}, {SDL_SCANCODE_PRINTSCREEN, VK_SNAPSHOT},
        {SDL_SCANCODE_KP_MULTIPLY, VK_MULTIPLY}, {SDL_SCANCODE_KP_PLUS, VK_ADD}, {SDL_SCANCODE_KP_MINUS, VK_SUBTRACT},
        {SDL_SCANCODE_KP_PERIOD, VK_DECIMAL}, {SDL_SCANCODE_KP_DIVIDE, VK_DIVIDE}, {SDL_SCANCODE_KP_0, VK_NUMPAD0},
        {SDL_SCANCODE_NONUSBACKSLASH, VK_OEM_102}};
    /* the rest by what the key types in the player's layout, as Windows numbers them */
    static const struct { int sym, vk; } typed[] = {
        {';', VK_OEM_1}, {'=', VK_OEM_PLUS}, {'+', VK_OEM_PLUS}, {',', VK_OEM_COMMA}, {'-', VK_OEM_MINUS}, {'.', VK_OEM_PERIOD}, {'/', VK_OEM_2},
        {'`', VK_OEM_3}, {'[', VK_OEM_4}, {'\\', VK_OEM_5}, {']', VK_OEM_6}, {'\'', VK_OEM_7}, {'#', VK_OEM_7}, {'<', VK_OEM_102}};
    int i;
    for (i = 0; i < (int)(sizeof fixed / sizeof fixed[0]); i++) if (fixed[i].sc == k.scancode) return fixed[i].vk;
    if (k.scancode >= SDL_SCANCODE_F1 && k.scancode <= SDL_SCANCODE_F12) return VK_F1 + (k.scancode - SDL_SCANCODE_F1);
    if (k.scancode >= SDL_SCANCODE_KP_1 && k.scancode <= SDL_SCANCODE_KP_9) return VK_NUMPAD0 + 1 + (k.scancode - SDL_SCANCODE_KP_1);
    if (k.sym >= 'a' && k.sym <= 'z') return 'A' + (k.sym - 'a');
    if (k.scancode >= SDL_SCANCODE_1 && k.scancode <= SDL_SCANCODE_9) return '1' + (k.scancode - SDL_SCANCODE_1);     /* also where they type signs without Shift */
    if (k.scancode == SDL_SCANCODE_0) return '0';
    for (i = 0; i < (int)(sizeof typed / sizeof typed[0]); i++) if (typed[i].sym == k.sym) return typed[i].vk;
    if (k.scancode >= SDL_SCANCODE_A && k.scancode <= SDL_SCANCODE_Z) return 'A' + (k.scancode - SDL_SCANCODE_A);     /* layouts without Latin letters */
    return 0;
}
SHORT GetAsyncKeyState(int vk) {
    int on = vk > 0 && vk < 256 && s_down[vk];
    if (vk == VK_SHIFT) on = s_down[VK_LSHIFT] || s_down[VK_RSHIFT];
    if (vk == VK_CONTROL) on = s_down[VK_LCONTROL] || s_down[VK_RCONTROL];
    if (vk == VK_MENU) on = s_down[VK_LMENU] || s_down[VK_RMENU];
    return on ? (SHORT)0x8000 : 0;
}
static const struct { unsigned char vk; char ch; const char* name; } s_names[] = {
    {VK_BACK, 8, "Backspace"}, {VK_TAB, 9, "Tab"}, {VK_RETURN, 13, "Enter"}, {VK_SHIFT, 0, "Shift"}, {VK_CONTROL, 0, "Ctrl"}, {VK_MENU, 0, "Alt"},
    {VK_PAUSE, 0, "Pause"}, {VK_CAPITAL, 0, "Caps Lock"}, {VK_ESCAPE, 27, "Esc"}, {VK_SPACE, ' ', "Space"}, {VK_PRIOR, 0, "Page Up"},
    {VK_NEXT, 0, "Page Down"}, {VK_END, 0, "End"}, {VK_HOME, 0, "Home"}, {VK_LEFT, 0, "Left"}, {VK_UP, 0, "Up"}, {VK_RIGHT, 0, "Right"},
    {VK_DOWN, 0, "Down"}, {VK_SNAPSHOT, 0, "Print Screen"}, {VK_INSERT, 0, "Insert"}, {VK_DELETE, 0, "Delete"}, {VK_LWIN, 0, "Left Super"},
    {VK_RWIN, 0, "Right Super"}, {VK_APPS, 0, "Menu"}, {VK_MULTIPLY, '*', "Num *"}, {VK_ADD, '+', "Num +"}, {VK_SUBTRACT, '-', "Num -"},
    {VK_DECIMAL, '.', "Num Del"}, {VK_DIVIDE, '/', "Num /"}, {VK_NUMLOCK, 0, "Num Lock"}, {VK_SCROLL, 0, "Scroll Lock"},
    {VK_LSHIFT, 0, "Shift"}, {VK_RSHIFT, 0, "Right Shift"}, {VK_LCONTROL, 0, "Ctrl"}, {VK_RCONTROL, 0, "Right Ctrl"}, {VK_LMENU, 0, "Alt"},
    {VK_RMENU, 0, "Right Alt"}, {VK_OEM_1, ';', ";"}, {VK_OEM_PLUS, '=', "="}, {VK_OEM_COMMA, ',', ","}, {VK_OEM_MINUS, '-', "-"},
    {VK_OEM_PERIOD, '.', "."}, {VK_OEM_2, '/', "/"}, {VK_OEM_3, '`', "`"}, {VK_OEM_4, '[', "["}, {VK_OEM_5, '\\', "\\"}, {VK_OEM_6, ']', "]"},
    {VK_OEM_7, '\'', "'"}, {VK_OEM_102, '<', "<"}};
UINT MapVirtualKeyA(UINT vk, UINT kind) {
    int i;
    if (kind == MAPVK_VK_TO_VSC) return vk < 256 ? vk : 0;
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) return vk;
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return '0' + vk - VK_NUMPAD0;
    for (i = 0; i < (int)(sizeof s_names / sizeof s_names[0]); i++) if (s_names[i].vk == vk) return (UINT)s_names[i].ch;
    return 0;
}
int GetKeyNameTextA(LONG lp, LPSTR out, int size) {
    int vk = (lp >> 16) & 0xFF, i;
    out[0] = 0;
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) snprintf(out, (size_t)size, "%c", vk);
    else if (vk >= VK_F1 && vk <= VK_F24) snprintf(out, (size_t)size, "F%d", vk - VK_F1 + 1);
    else if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) snprintf(out, (size_t)size, "Num %d", vk - VK_NUMPAD0);
    else for (i = 0; i < (int)(sizeof s_names / sizeof s_names[0]); i++) if (s_names[i].vk == vk) snprintf(out, (size_t)size, "%s", s_names[i].name);
    return (int)strlen(out);
}

/* ---- messages: SDL's events as the window procedure in gfx_gl.c knows them ---- */
static MSG s_q[256];
static unsigned s_head, s_tail;
static void post(UINT m, WPARAM wp, LPARAM lp) {
    MSG* q = &s_q[s_head % 256];
    if (s_head - s_tail >= 256) return;
    memset(q, 0, sizeof *q);
    q->hwnd = &s_win;
    q->message = m;
    q->wParam = wp;
    q->lParam = lp;
    s_head++;
}
static void mouse_button(int b, int down) {
    static const int vk[] = {0, VK_LBUTTON, VK_MBUTTON, VK_RBUTTON, VK_XBUTTON1, VK_XBUTTON2};
    if (b >= 1 && b <= 5) s_down[vk[b]] = (unsigned char)down;
}
static void on_event(const SDL_Event* e) {
    static float wheel;
    int vk;
    switch (e->type) {
    case SDL_QUIT: post(WM_CLOSE, 0, 0); break;
    case SDL_WINDOWEVENT:
        switch (e->window.event) {
        case SDL_WINDOWEVENT_SIZE_CHANGED: post(WM_SIZE, 0, MAKELPARAM(e->window.data1, e->window.data2)); break;
        case SDL_WINDOWEVENT_FOCUS_GAINED: post(WM_SETFOCUS, 0, 0); break;
        case SDL_WINDOWEVENT_FOCUS_LOST: memset(s_down, 0, sizeof s_down); post(WM_KILLFOCUS, 0, 0); break;
        }
        break;
    case SDL_MOUSEMOTION:
        post(WM_SETCURSOR, 0, HTCLIENT);
        post(WM_MOUSEMOVE, 0, MAKELPARAM(e->motion.x, e->motion.y));
        break;
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: mouse_button(e->button.button, e->type == SDL_MOUSEBUTTONDOWN); break;
    case SDL_MOUSEWHEEL: {
        int d;
        wheel += (e->wheel.preciseY != 0 ? e->wheel.preciseY : (float)e->wheel.y) * WHEEL_DELTA * (e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1);
        d = (int)wheel;
        wheel -= (float)d;
        if (d) post(WM_MOUSEWHEEL, (WPARAM)(DWORD)((DWORD)(WORD)(SHORT)d << 16), 0);
        break;
    }
    case SDL_TEXTINPUT: {
        const char* p;
        for (p = e->text.text; *p; p++) if (*p > 0) post(WM_CHAR, (WPARAM)*p, 0);
        break;
    }
    case SDL_KEYDOWN: case SDL_KEYUP:
        vk = vk_of(e->key.keysym);
        if (!vk) break;
        s_down[vk] = e->type == SDL_KEYDOWN;
        if (e->type == SDL_KEYUP) { post(WM_KEYUP, (WPARAM)vk, 0); break; }
        if (e->key.keysym.mod & KMOD_LALT) post(WM_SYSKEYDOWN, (WPARAM)vk, 1 << 29);
        else if (!e->key.repeat) post(WM_KEYDOWN, (WPARAM)vk, 0);
        /* the characters SDL doesn't send as text */
        if (vk == VK_BACK || vk == VK_TAB || vk == VK_RETURN || vk == VK_ESCAPE) post(WM_CHAR, MapVirtualKeyA((UINT)vk, 2), 0);
        else if ((e->key.keysym.mod & KMOD_CTRL) && !(e->key.keysym.mod & KMOD_ALT) && vk >= 'A' && vk <= 'Z') post(WM_CHAR, (WPARAM)(vk - 'A' + 1), 0);
        break;
    }
}
/* a Steam Deck has no keys: its on-screen keyboard comes up while the game waits for a name, a code or a chat line */
int pc_text_active(void);
int chat_takes_keys(void);
static void screen_keyboard(void) {
    static int shown;
    int want;
    if (!S.SDL_HasScreenKeyboardSupport()) return;
    want = pc_text_active() || chat_takes_keys();
    if (want == shown) return;
    shown = want;
    if (want) S.SDL_StartTextInput();
    else S.SDL_StopTextInput();
}
BOOL PeekMessageA(MSG* m, HWND w, UINT lo, UINT hi, UINT remove) {
    SDL_Event e;
    if (s_head == s_tail) screen_keyboard();
    while (s_head == s_tail) {
        if (!S.SDL_PollEvent(&e)) return FALSE;
        on_event(&e);
    }
    *m = s_q[s_tail++ % 256];
    return TRUE;
}
BOOL TranslateMessage(const MSG* m) { return TRUE; }
LRESULT DispatchMessageA(const MSG* m) { return s_proc(m->hwnd, m->message, m->wParam, m->lParam); }
LRESULT DefWindowProcA(HWND w, UINT m, WPARAM wp, LPARAM lp) { return 0; }

/* ---- OpenGL ---- */
HDC GetDC(HWND w) { return CreateCompatibleDC(NULL); }
int ReleaseDC(HWND w, HDC dc) { return DeleteDC(dc); }
int ChoosePixelFormat(HDC dc, const PIXELFORMATDESCRIPTOR* p) { return 1; }
BOOL SetPixelFormat(HDC dc, int format, const PIXELFORMATDESCRIPTOR* p) { return TRUE; }
HGLRC wglCreateContext(HDC dc) {       /* already an OpenGL 3.3 core one */
    SDL_GLContext c = S.SDL_GL_CreateContext(s_win.w);
    if (!c) fprintf(stderr, "SDL2: no OpenGL 3.3: %s\n", S.SDL_GetError());
    return (HGLRC)c;
}
static HGLRC create_again(HDC dc, HGLRC share, const int* attrs) { return wglCreateContext(dc); }
static BOOL swap_interval(int n) { return S.SDL_GL_SetSwapInterval(n) == 0; }
BOOL wglMakeCurrent(HDC dc, HGLRC c) { return c && S.SDL_GL_MakeCurrent(s_win.w, (SDL_GLContext)c) == 0; }
BOOL wglDeleteContext(HGLRC c) { if (c) S.SDL_GL_DeleteContext((SDL_GLContext)c); return TRUE; }
FARPROC wglGetProcAddress(LPCSTR name) {
    if (!strcmp(name, "wglCreateContextAttribsARB")) return (FARPROC)create_again;
    if (!strcmp(name, "wglSwapIntervalEXT")) return (FARPROC)swap_interval;
    return (FARPROC)S.SDL_GL_GetProcAddress(name);
}
BOOL SwapBuffers(HDC dc) { S.SDL_GL_SwapWindow(s_win.w); return TRUE; }

/* ---- the pointer ---- */
struct UnixCursor { SDL_Cursor* c; int w, h, hx, hy; unsigned char* px; };
static HCURSOR s_cursor;
HCURSOR CreateIconIndirect(ICONINFO* ii) {
    HCURSOR c = (HCURSOR)calloc(1, sizeof *c);
    BITMAP bm;
    GetObjectA(ii->hbmColor, sizeof bm, &bm);
    c->w = bm.bmWidth;
    c->h = bm.bmHeight;
    c->hx = (int)ii->xHotspot;
    c->hy = (int)ii->yHotspot;
    c->px = (unsigned char*)malloc((size_t)c->w * (size_t)c->h * 4);
    memcpy(c->px, unix_bits(ii->hbmColor), (size_t)c->w * (size_t)c->h * 4);
    if (video()) {
        SDL_Surface* s = S.SDL_CreateRGBSurfaceFrom(c->px, c->w, c->h, 32, c->w * 4, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
        if (s) { c->c = S.SDL_CreateColorCursor(s, c->hx, c->hy); S.SDL_FreeSurface(s); }
    }
    return c;
}
BOOL GetIconInfo(HCURSOR c, ICONINFO* ii) {
    memset(ii, 0, sizeof *ii);
    ii->xHotspot = (DWORD)c->hx;
    ii->yHotspot = (DWORD)c->hy;
    ii->hbmColor = CreateBitmap(c->w, c->h, 1, 32, c->px);
    ii->hbmMask = CreateBitmap(c->w, c->h, 1, 1, NULL);
    return TRUE;
}
BOOL DestroyCursor(HCURSOR c) {
    if (c == s_cursor) SetCursor(NULL);
    if (c->c) S.SDL_FreeCursor(c->c);
    free(c->px);
    free(c);
    return TRUE;
}
HCURSOR LoadCursorA(HINSTANCE inst, LPCSTR name) {
    static struct UnixCursor made[4];
    static const SDL_SystemCursor kind[4] = {SDL_SYSTEM_CURSOR_ARROW, SDL_SYSTEM_CURSOR_ARROW, SDL_SYSTEM_CURSOR_SIZEALL, SDL_SYSTEM_CURSOR_SIZENWSE};
    int i = (int)(uintptr_t)name & 3;
    if (!made[i].c && video()) made[i].c = S.SDL_CreateSystemCursor(kind[i]);
    return &made[i];
}
HCURSOR SetCursor(HCURSOR c) {
    HCURSOR old = s_cursor;
    static int known;
    if (known && c == old) return old;
    known = 1;
    s_cursor = c;
    if (!s_win.w) return old;
    if (c && c->c) S.SDL_SetCursor(c->c);
    S.SDL_ShowCursor(c && c->c ? SDL_ENABLE : SDL_DISABLE);
    return old;
}
HCURSOR GetCursor(void) { return s_cursor; }

/* ---- the clipboard ---- */
HGLOBAL GlobalAlloc(UINT flags, SIZE_T size) { return calloc(1, size + 1); }
LPVOID GlobalLock(HGLOBAL g) { return g; }
BOOL GlobalUnlock(HGLOBAL g) { return TRUE; }
HGLOBAL GlobalFree(HGLOBAL g) { free(g); return NULL; }
BOOL OpenClipboard(HWND w) { return video(); }
BOOL CloseClipboard(void) { return TRUE; }
BOOL EmptyClipboard(void) { return TRUE; }
HANDLE SetClipboardData(UINT format, HANDLE h) {
    if (S.SDL_SetClipboardText((const char*)h)) return NULL;
    free(h);            /* it belongs to the clipboard from here on */
    return (HANDLE)1;
}
HANDLE GetClipboardData(UINT format) {
    static char text[4096];
    char* t = S.SDL_GetClipboardText();
    snprintf(text, sizeof text, "%s", t ? t : "");
    S.SDL_free(t);
    return text[0] ? text : NULL;
}

/* ---- sound: the queued buffers, handed to SDL as it asks ---- */
struct UnixWaveOut { SDL_AudioDeviceID dev; HANDLE event; pthread_mutex_t lock; WAVEHDR *first, **end; DWORD at; };
static void SDLCALL audio_wants(void* arg, Uint8* out, int len) {
    HWAVEOUT w = (HWAVEOUT)arg;
    int done = 0;
    pthread_mutex_lock(&w->lock);
    while (len > 0 && w->first) {
        WAVEHDR* h = w->first;
        DWORD n = h->dwBufferLength - w->at;
        if (n > (DWORD)len) n = (DWORD)len;
        memcpy(out, h->lpData + w->at, n);
        out += n;
        len -= (int)n;
        w->at += n;
        if (w->at == h->dwBufferLength) {
            w->first = h->lpNext;
            if (!w->first) w->end = &w->first;
            w->at = 0;
            __atomic_or_fetch(&h->dwFlags, WHDR_DONE, __ATOMIC_SEQ_CST);
            done = 1;
        }
    }
    pthread_mutex_unlock(&w->lock);
    if (len > 0) memset(out, 0, (size_t)len);
    if (done) SetEvent(w->event);
}
UINT waveOutOpen(HWAVEOUT* out, UINT dev, const WAVEFORMATEX* wf, DWORD_PTR event, DWORD_PTR inst, DWORD flags) {
    SDL_AudioSpec want;
    HWAVEOUT w;
    load_sdl();
    if (!s_lib || S.SDL_InitSubSystem(SDL_INIT_AUDIO)) return 1;
    w = (HWAVEOUT)calloc(1, sizeof *w);
    w->event = (HANDLE)event;
    w->end = &w->first;
    pthread_mutex_init(&w->lock, NULL);
    memset(&want, 0, sizeof want);
    want.freq = (int)wf->nSamplesPerSec;
    want.format = AUDIO_S16SYS;
    want.channels = (Uint8)wf->nChannels;
    want.samples = 512;
    want.callback = audio_wants;
    want.userdata = w;
    w->dev = S.SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (!w->dev) { fprintf(stderr, "SDL2: no sound: %s\n", S.SDL_GetError()); free(w); return 1; }
    S.SDL_PauseAudioDevice(w->dev, 0);
    *out = w;
    return MMSYSERR_NOERROR;
}
UINT waveOutPrepareHeader(HWAVEOUT w, WAVEHDR* h, UINT size) { return 0; }
UINT waveOutWrite(HWAVEOUT w, WAVEHDR* h, UINT size) {
    pthread_mutex_lock(&w->lock);
    h->lpNext = NULL;
    *w->end = h;
    w->end = &h->lpNext;
    pthread_mutex_unlock(&w->lock);
    return 0;
}

int MessageBoxA(HWND w, LPCSTR text, LPCSTR title, UINT type) {
    fprintf(stderr, "%s: %s\n", title, text);
    if (video()) S.SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, text, s_win.w);
    return 1;
}

/* ---- a plain picture before the game has its window (unix_setup.c) ---- */
static SDL_Window* s_screen;
int unix_screen_open(int* w, int* h) {
    SDL_Surface* s;
    if (!s_screen) {
        SDL_Rect a = {0, 0, 0, 0};
        int i, small;
        if (!video()) return 0;
        S.SDL_GetDisplayBounds(0, &a);
        small = a.h <= 800;         /* a Steam Deck: the whole screen */
        s_screen = S.SDL_CreateWindow("Gauntlet Dark Legacy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, small ? a.w : 1024, small ? a.h : 640,
                                      small ? SDL_WINDOW_BORDERLESS : 0);
        if (!s_screen) return 0;
        if (!S.SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER))
            for (i = 0; i < S.SDL_NumJoysticks(); i++) if (S.SDL_IsGameController(i)) S.SDL_GameControllerOpen(i);
    }
    s = S.SDL_GetWindowSurface(s_screen);
    if (!s || s->format->BytesPerPixel != 4) return 0;
    *w = s->w;
    *h = s->h;
    return 1;
}
int unix_screen_show(const void* bgrx) {
    SDL_Surface* s = S.SDL_GetWindowSurface(s_screen);
    SDL_Event e;
    int y, go = 1;
    if (s) {
        for (y = 0; y < s->h; y++) memcpy((char*)s->pixels + y * s->pitch, (const char*)bgrx + (size_t)y * (size_t)s->w * 4, (size_t)s->w * 4);
        S.SDL_UpdateWindowSurface(s_screen);
    }
    while (S.SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) go = 0;
        if (e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button == SDL_CONTROLLER_BUTTON_B) go = 0;
    }
    return go;
}
void unix_screen_close(void) {
    if (!s_screen) return;
    S.SDL_DestroyWindow(s_screen);
    s_screen = NULL;
    S.SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
}
