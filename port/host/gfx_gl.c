/* The PC renderer: the game window and OpenGL 3.3.
 * The game draws into an off-screen picture of the GameCube's 640x480 screen, scaled to the window's height (the
 * frame buffer, kept 4:3 as on the console); at the end of each frame it is shown in the window, letterboxed, and
 * cleared with the game's clear colour. One shader does the GameCube's colour combiner (TEV) for up to 4 stages
 * from uniforms. Textures are decoded from the GameCube formats once and kept until the game changes them. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gfx.h"
#include "chat.h"
#include "cols.h"
#include "hdart.h"
#include "host.h"
#include "tryout.h"
#include "lowmem.h"
#include "online.h"
#include "prompts.h"
#include "settings.h"
#include "coop.h"
#include "gamepad.h"
#include "perf.h"

/* ---- OpenGL 2.0+ functions, loaded at start-up ---- */
#define GL_FUNCS(X) \
    X(PFNGLGENBUFFERSPROC, glGenBuffers) X(PFNGLBINDBUFFERPROC, glBindBuffer) X(PFNGLBUFFERDATAPROC, glBufferData) \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) \
    X(PFNGLCREATESHADERPROC, glCreateShader) X(PFNGLSHADERSOURCEPROC, glShaderSource) X(PFNGLCOMPILESHADERPROC, glCompileShader) \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv) X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
    X(PFNGLATTACHSHADERPROC, glAttachShader) X(PFNGLLINKPROGRAMPROC, glLinkProgram) X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) X(PFNGLUSEPROGRAMPROC, glUseProgram) \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) X(PFNGLUNIFORM1IPROC, glUniform1i) X(PFNGLUNIFORM1IVPROC, glUniform1iv) \
    X(PFNGLUNIFORM4IVPROC, glUniform4iv) X(PFNGLUNIFORM4FVPROC, glUniform4fv) X(PFNGLUNIFORM2FVPROC, glUniform2fv) \
    X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv) X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
    X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers) X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer) \
    X(PFNGLRENDERBUFFERSTORAGEPROC, glRenderbufferStorage) X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer) \
    X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer) X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) \
    X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) X(PFNGLDELETERENDERBUFFERSPROC, glDeleteRenderbuffers) \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture) X(PFNGLBLENDEQUATIONPROC, glBlendEquation) \
    X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap) X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC, glRenderbufferStorageMultisample) \
    X(PFNGLUNIFORM2FPROC, glUniform2f) X(PFNGLUNIFORM4FPROC, glUniform4f) \
    X(PFNGLUNIFORM2IVPROC, glUniform2iv) X(PFNGLUNIFORM3IVPROC, glUniform3iv)
#define GL_DECL(type, name) static type p_##name;
GL_FUNCS(GL_DECL)
#define glGenBuffers p_glGenBuffers
#define glGenerateMipmap p_glGenerateMipmap
#define glRenderbufferStorageMultisample p_glRenderbufferStorageMultisample
#define glUniform2f p_glUniform2f
#define glUniform2iv p_glUniform2iv
#define glUniform3iv p_glUniform3iv
#define glUniform4f p_glUniform4f
#define glBindBuffer p_glBindBuffer
#define glBufferData p_glBufferData
#define glGenVertexArrays p_glGenVertexArrays
#define glBindVertexArray p_glBindVertexArray
#define glEnableVertexAttribArray p_glEnableVertexAttribArray
#define glVertexAttribPointer p_glVertexAttribPointer
#define glCreateShader p_glCreateShader
#define glShaderSource p_glShaderSource
#define glCompileShader p_glCompileShader
#define glGetShaderiv p_glGetShaderiv
#define glGetShaderInfoLog p_glGetShaderInfoLog
#define glCreateProgram p_glCreateProgram
#define glAttachShader p_glAttachShader
#define glLinkProgram p_glLinkProgram
#define glGetProgramiv p_glGetProgramiv
#define glGetProgramInfoLog p_glGetProgramInfoLog
#define glUseProgram p_glUseProgram
#define glGetUniformLocation p_glGetUniformLocation
#define glUniform1i p_glUniform1i
#define glUniform1iv p_glUniform1iv
#define glUniform4iv p_glUniform4iv
#define glUniform4fv p_glUniform4fv
#define glUniform2fv p_glUniform2fv
#define glUniformMatrix4fv p_glUniformMatrix4fv
#define glGenFramebuffers p_glGenFramebuffers
#define glBindFramebuffer p_glBindFramebuffer
#define glFramebufferTexture2D p_glFramebufferTexture2D
#define glGenRenderbuffers p_glGenRenderbuffers
#define glBindRenderbuffer p_glBindRenderbuffer
#define glRenderbufferStorage p_glRenderbufferStorage
#define glFramebufferRenderbuffer p_glFramebufferRenderbuffer
#define glBlitFramebuffer p_glBlitFramebuffer
#define glCheckFramebufferStatus p_glCheckFramebufferStatus
#define glDeleteFramebuffers p_glDeleteFramebuffers
#define glDeleteRenderbuffers p_glDeleteRenderbuffers
#define glActiveTexture p_glActiveTexture
#define glBlendEquation p_glBlendEquation

static HWND s_wnd;
static HDC s_dc;
static int s_ok, s_headless, s_focus = 1, s_fullscreen;
static int s_win_w, s_win_h;          /* window client size */
static int s_mouse_x, s_mouse_y, s_mouse_wheel, s_wheel_total, s_wheel_rest, s_cursor_on, s_cursor_colour, s_cursor_shape;
static unsigned s_mouse_moves;
static int s_fb_w, s_fb_h;            /* the frame buffer (the game's 640x480 screen, at the render scale) */
static int s_pic_x, s_pic_y, s_pic_w, s_pic_h; /* where the picture goes in the window (headless: the -res size) */
static float s_wide_k = 1;   /* widescreen: picture width / its 4:3 part's width; the game's 640x480 screen is the
                              * 4:3 part in the middle, and 3D (full-width viewports) is drawn wider around it */
static GLuint s_fbo, s_fb_color, s_fb_depth, s_prog, s_vao, s_vbo, s_white;
static GLuint s_ms_fbo, s_ms_color, s_ms_depth;   /* the multisampled frame buffer (MSAA), resolved into s_fbo */
static GLuint s_out_fbo, s_out_color;             /* headless: the finished picture, for the shots */
static GLuint s_draw_fbo;                         /* where the game draws: s_ms_fbo or s_fbo */
static int s_samples, s_max_fb = 4096, s_max_samples;
static unsigned s_fgen = 1;                       /* texture filter settings changed: set them again */
static GfxSettings s_applied;
static int s_last_valid;   /* the draw state below is what GL has */
static GLuint s_unit[GFX_MAPS];    /* the texture bound for each map, 0: not known */
static int s_unit_on;              /* the active one, -1: not known */
/* something else has set OpenGL's state or bound a texture */
static void state_lost(void) {
    s_last_valid = 0;
    memset(s_unit, 0, sizeof s_unit);
    s_unit_on = -1;
}
static void use_unit(int u) {
    if (s_unit_on != u) glActiveTexture(GL_TEXTURE0 + u);
    s_unit_on = u;
}
static void use_texture(int u, GLuint tex) {
    if (s_unit[u] == tex) return;
    use_unit(u);
    glBindTexture(GL_TEXTURE_2D, tex);
    s_unit[u] = tex;
}
typedef BOOL(WINAPI* SwapIntervalEXT)(int);
static SwapIntervalEXT s_si;
static WINDOWPLACEMENT s_place = {sizeof s_place};

/* ---- the window ---- */
typedef struct { int want, n; HMONITOR found; } MonFind;
static BOOL CALLBACK mon_cb(HMONITOR m, HDC dc, LPRECT r, LPARAM lp) {
    MonFind* q = (MonFind*)lp;
    (void)dc; (void)r;
    if (++q->n == q->want) { q->found = m; return FALSE; }
    return TRUE;
}
/* Monitor=N in graphics.ini (1 = the first Windows lists); 0 or a missing one: the window's monitor */
static HMONITOR pick_monitor(int use_setting) {
    if (use_setting && g_gfx.monitor > 0) {
        MonFind q = {g_gfx.monitor, 0, NULL};
        EnumDisplayMonitors(NULL, NULL, mon_cb, (LPARAM)&q);
        if (q.found) return q.found;
    }
    return MonitorFromWindow(s_wnd, MONITOR_DEFAULTTOPRIMARY);
}

static void set_fullscreen_on(int on, int use_setting) {
    DWORD style = GetWindowLongA(s_wnd, GWL_STYLE);
    if (on == s_fullscreen) return;
    s_fullscreen = on;
    if (on) {
        MONITORINFO mi = {sizeof mi};
        GetWindowPlacement(s_wnd, &s_place);
        GetMonitorInfoA(pick_monitor(use_setting), &mi);
        SetWindowLongA(s_wnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(s_wnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else {
        SetWindowLongA(s_wnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(s_wnd, &s_place);
        SetWindowPos(s_wnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}
static void set_fullscreen(int on) { set_fullscreen_on(on, 0); }

/* the window's inside size, centred on the chosen monitor's work area */
static void place_window(int use_setting) {
    MONITORINFO mi = {sizeof mi};
    RECT r = {0, 0, g_gfx.win_w, g_gfx.win_h};
    int w, h, x, y;
    GetMonitorInfoA(pick_monitor(use_setting), &mi);
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    w = r.right - r.left; h = r.bottom - r.top;
    x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - w) / 2;
    y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - h) / 2;
    if (x < mi.rcWork.left) x = mi.rcWork.left;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
    SetWindowPos(s_wnd, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOOWNERZORDER);
}

static unsigned char s_text[64];
static volatile unsigned s_text_head, s_text_tail;
int gfx_text_pop(void) {
    int c;
    if (s_text_tail == s_text_head) return 0;
    c = s_text[s_text_tail % sizeof s_text];
    s_text_tail++;
    return c;
}

/* the mouse pointer: 60 pixels on a 1080 line picture, in proportion on others (32 to 128) */
static int pointer_px(void) { return s_pic_h * 60 / 1080; }
static HCURSOR pointer_now(void) {
    HCURSOR c;
    if (!s_cursor_on) return NULL;
    if (s_cursor_shape != 0) return LoadCursor(NULL, s_cursor_shape == 1 ? IDC_SIZEALL : IDC_SIZENWSE);
    c = prompt_cursor(g_gfx.cursor, s_cursor_colour, pointer_px());
    return c ? c : LoadCursor(NULL, IDC_ARROW);
}

int pc_key_echo(int vk);    /* pad.c: a key that only repeats a button of a handheld */
static LRESULT CALLBACK wndproc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CLOSE:
        host_log("window closed, quitting\n");
        gamepad_rumble_all_off();
        game_settings_save();
        online_exit();
        ExitProcess(0);
    case WM_SIZE:
        if (LOWORD(lp) && HIWORD(lp)) { s_win_w = LOWORD(lp); s_win_h = HIWORD(lp); }
        return 0;
    case WM_MOUSEMOVE: {
        int lx = (short)LOWORD(lp), ly = (short)HIWORD(lp);
        if (s_pic_w > 0 && s_pic_h > 0) {   /* the game's 512x384 is the 4:3 part of the picture */
            int iw = (int)(s_pic_w / s_wide_k), ix = s_pic_x + (s_pic_w - iw) / 2;
            int vx = (lx - ix) * 512 / iw, vy = (ly - s_pic_y) * 384 / s_pic_h;
            if (vx != s_mouse_x || vy != s_mouse_y) {
                s_mouse_x = vx;
                s_mouse_y = vy;
                s_mouse_moves++;
            }
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {   /* smooth wheels send parts of a notch */
        int d = GET_WHEEL_DELTA_WPARAM(wp);
        if ((d > 0) != (s_wheel_rest > 0)) s_wheel_rest = 0;
        s_wheel_rest += d;
        s_mouse_wheel += s_wheel_rest / WHEEL_DELTA;
        s_wheel_total += s_wheel_rest / WHEEL_DELTA;
        s_wheel_rest %= WHEEL_DELTA;
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            SetCursor(pointer_now());
            return TRUE;
        }
        break;
    case WM_CHAR:
        if (wp > 0 && wp <= ' ' && pc_key_echo((int)wp)) return 0;   /* Enter, Esc, Tab, Space: the codes are the keys' own */
        if (wp > 0 && wp < 128 && s_text_head - s_text_tail < sizeof s_text) {
            s_text[s_text_head % sizeof s_text] = (unsigned char)wp;
            s_text_head++;
        }
        return 0;
    case WM_SETFOCUS: s_focus = 1; return 0;
    case WM_KILLFOCUS: s_focus = 0; return 0;
    case WM_SYSKEYDOWN:
        if (wp == VK_RETURN && (lp & (1 << 29)) && !pc_key_echo(VK_RETURN)) { set_fullscreen(!s_fullscreen); return 0; }
        break;
    case WM_KEYDOWN:
        if (wp == VK_F11) { set_fullscreen(!s_fullscreen); return 0; }
        break;
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_KEYMENU) return 0;   /* Alt does not open the (missing) menu */
        break;
    }
    return DefWindowProcA(w, m, wp, lp);
}

void gfx_pump(void) {
    MSG msg;
    if (!s_wnd) return;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}
int gfx_focused(void) { return s_wnd && s_focus && !s_headless; }
float gfx_wide_factor(void) { return s_ok ? s_wide_k : 1; }

/* ---- the frame buffer ---- */
/* where the picture goes: ScaleMode 0 the largest 4:3 that fits, 1 the largest whole multiple of 640x480 (4:3 fit
 * if the window is smaller), 2 the whole window */
static void pic_rect(int* x, int* y, int* w, int* h) {
    if (s_headless) {
        *x = *y = 0;
        *w = g_host.res_w > 0 ? g_host.res_w : 640;
        *h = g_host.res_h > 0 ? g_host.res_h : 480;
        return;
    }
    if (g_gfx.widescreen) {   /* the whole window, up to 32:9 */
        *w = s_win_w; *h = s_win_h;
        if (*w > *h * 32 / 9) *w = *h * 32 / 9;
        if (*w < *h * 4 / 3) *h = *w * 3 / 4;
    } else if (g_gfx.scale_mode == 2) { *w = s_win_w; *h = s_win_h; }
    else if (g_gfx.scale_mode == 1 && s_win_w >= 640 && s_win_h >= 480) {
        int k = s_win_w / 640 < s_win_h / 480 ? s_win_w / 640 : s_win_h / 480;
        *w = 640 * k; *h = 480 * k;
    } else {
        *h = s_win_h;
        *w = s_win_h * 4 / 3;
        if (*w > s_win_w) { *w = s_win_w; *h = s_win_w * 3 / 4; }
    }
    if (*w < 64 || *h < 48) { *w = 640; *h = 480; }
    *x = (s_win_w - *w) / 2;
    *y = (s_win_h - *h) / 2;
}

static void fb_size(int pw, int ph, int* w, int* h) {
    *w = (int)((double)pw * g_gfx.render_scale / 100 + 0.5);
    *h = (int)((double)ph * g_gfx.render_scale / 100 + 0.5);
    if (*w > s_max_fb) { *h = (int)((double)*h * s_max_fb / *w); *w = s_max_fb; }
    if (*h > s_max_fb) { *w = (int)((double)*w * s_max_fb / *h); *h = s_max_fb; }
    if (*w < 64) *w = 64;
    if (*h < 48) *h = 48;
}

static void color_texture(GLuint* tex, int w, int h) {
    glGenTextures(1, tex);
    glBindTexture(GL_TEXTURE_2D, *tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

static void make_fb(void) {
    pic_rect(&s_pic_x, &s_pic_y, &s_pic_w, &s_pic_h);
    fb_size(s_pic_w, s_pic_h, &s_fb_w, &s_fb_h);
    s_wide_k = g_gfx.widescreen ? (float)s_pic_w * 3 / ((float)s_pic_h * 4) : 1;
    if (s_wide_k < 1.01f) s_wide_k = 1;
    if (s_wide_k > 2.67f) s_wide_k = 2.67f;
    s_samples = g_gfx.msaa > s_max_samples ? s_max_samples : g_gfx.msaa;
    if (s_samples < 2) s_samples = 0;
    if (s_fbo) {
        glDeleteFramebuffers(1, &s_fbo);
        glDeleteTextures(1, &s_fb_color);
        if (s_fb_depth) glDeleteRenderbuffers(1, &s_fb_depth);
        s_fbo = s_fb_color = s_fb_depth = 0;
    }
    if (s_ms_fbo) {
        glDeleteFramebuffers(1, &s_ms_fbo);
        glDeleteRenderbuffers(1, &s_ms_color);
        glDeleteRenderbuffers(1, &s_ms_depth);
        s_ms_fbo = s_ms_color = s_ms_depth = 0;
    }
    if (s_out_fbo) {
        glDeleteFramebuffers(1, &s_out_fbo);
        glDeleteTextures(1, &s_out_color);
        s_out_fbo = s_out_color = 0;
    }
    glGenFramebuffers(1, &s_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, s_fbo);
    color_texture(&s_fb_color, s_fb_w, s_fb_h);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_fb_color, 0);
    if (!s_samples) {
        glGenRenderbuffers(1, &s_fb_depth);
        glBindRenderbuffer(GL_RENDERBUFFER, s_fb_depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, s_fb_w, s_fb_h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, s_fb_depth);
    }
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) host_log("gfx: frame buffer incomplete\n");
    s_draw_fbo = s_fbo;
    if (s_samples) {
        glGenFramebuffers(1, &s_ms_fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, s_ms_fbo);
        glGenRenderbuffers(1, &s_ms_color);
        glBindRenderbuffer(GL_RENDERBUFFER, s_ms_color);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, s_samples, GL_RGBA8, s_fb_w, s_fb_h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_ms_color);
        glGenRenderbuffers(1, &s_ms_depth);
        glBindRenderbuffer(GL_RENDERBUFFER, s_ms_depth);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, s_samples, GL_DEPTH_COMPONENT24, s_fb_w, s_fb_h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, s_ms_depth);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            host_log("gfx: %dx MSAA frame buffer incomplete, drawing without it\n", s_samples);
            g_gfx.msaa = 0;
            make_fb();
            return;
        }
        s_draw_fbo = s_ms_fbo;
    }
    if (s_headless) {
        glGenFramebuffers(1, &s_out_fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, s_out_fbo);
        color_texture(&s_out_color, s_pic_w, s_pic_h);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_out_color, 0);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, s_draw_fbo);
    glClearColor(0, 0, 0, 1);
    glClearDepth(1.0);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
    state_lost();
    host_log("gfx: frame buffer %dx%d (picture %dx%d at %d,%d, %dx MSAA, %.2fx wide)\n", s_fb_w, s_fb_h, s_pic_w,
             s_pic_h, s_pic_x, s_pic_y, s_samples, s_wide_k);
}

/* ---- the shader ---- */
static const char* VS =
    "#version 330 core\n"
    "invariant gl_Position;\n"      /* the same corner lands on the same spot in every program below */
    "layout(location=0) in vec3 aPos; layout(location=1) in vec4 aCol; layout(location=2) in vec4 aTc;\n"
    "uniform mat4 uProj, uPos; uniform vec2 uDepth;\n"
    "out vec4 vCol; out vec4 vTc;\n"
    "void main() {\n"
    "  vec4 c = uProj * (uPos * vec4(aPos, 1.0));\n"
    /* GameCube depth: far + (far - near) * z/w, with z/w in [-1, 0]; to GL's [-1, 1] range */
    "  c.z = 2.0 * (uDepth.x * c.w + uDepth.y * c.z) - c.w;\n"
    "  gl_Position = c; vCol = aCol; vTc = aTc;\n"
    "}\n";

static const char* FS_ANY =          /* one program for everything: the combiner's settings are read for every pixel */
    "#version 330 core\n"
    "uniform int uN; uniform ivec4 uCI[4], uAI[4], uCO[4], uAO[4], uOrd[4]; uniform int uKA[4], uTG[8]; uniform ivec3 uACF;\n";
static const char* FS =
    "in vec4 vCol; in vec4 vTc; out vec4 oCol;\n"
    "uniform sampler2D uT0, uT1, uT2, uT3;\n"
    "uniform vec4 uK[4], uR[4]; uniform ivec2 uACRef;\n"
    "vec4 R[4];\n"
    "vec4 tex(int map, vec2 t) {\n"
    "  if (map == 0) return texture(uT0, t); if (map == 1) return texture(uT1, t);\n"
    "  if (map == 2) return texture(uT2, t); if (map == 3) return texture(uT3, t); return vec4(1.0);\n"
    "}\n"
    "vec3 kc(int s) {\n"
    "  if (s < 8) return vec3(float(8 - s) / 8.0);\n"
    "  if (s < 16) return uK[s - 12].rgb;\n"
    "  if (s < 20) return vec3(uK[s - 16].r); if (s < 24) return vec3(uK[s - 20].g);\n"
    "  if (s < 28) return vec3(uK[s - 24].b); return vec3(uK[s - 28].a);\n"
    "}\n"
    "float ka(int s) {\n"
    "  if (s < 8) return float(8 - s) / 8.0;\n"
    "  if (s < 20) return uK[s - 16].r; if (s < 24) return uK[s - 20].g;\n"
    "  if (s < 28) return uK[s - 24].b; return uK[s - 28].a;\n"
    "}\n"
    "vec3 carg(int i, vec4 t, vec4 r, vec3 k) {\n"
    "  if (i < 8) { vec4 v = R[i >> 1]; return (i & 1) != 0 ? vec3(v.a) : v.rgb; }\n"
    "  if (i == 8) return t.rgb; if (i == 9) return vec3(t.a); if (i == 10) return r.rgb; if (i == 11) return vec3(r.a);\n"
    "  if (i == 12) return vec3(1.0); if (i == 13) return vec3(0.5); if (i == 14) return k; return vec3(0.0);\n"
    "}\n"
    "float aarg(int i, vec4 t, vec4 r, float k) {\n"
    "  if (i < 4) return R[i].a; if (i == 4) return t.a; if (i == 5) return r.a; if (i == 6) return k; return 0.0;\n"
    "}\n"
    "float bias(int b) { return b == 1 ? 0.5 : b == 2 ? -0.5 : 0.0; }\n"
    "float scl(int s) { return s == 1 ? 2.0 : s == 2 ? 4.0 : s == 3 ? 0.5 : 1.0; }\n"
    "vec3 q8(vec3 v) { return floor(clamp(v, 0.0, 1.0) * 255.0 + 0.5); }\n"
    "bool cmpf(int f, float a, float r) {\n"
    "  if (f == 0) return false; if (f == 1) return a < r; if (f == 2) return a == r; if (f == 3) return a <= r;\n"
    "  if (f == 4) return a > r; if (f == 5) return a != r; if (f == 6) return a >= r; return true;\n"
    "}\n"
    "void main() {\n"
    "  R[0] = uR[0]; R[1] = uR[1]; R[2] = uR[2]; R[3] = uR[3];\n"
    "  for (int s = 0; s < uN; s++) {\n"
    "    ivec4 o = uOrd[s];\n"
    "    vec4 t = vec4(1.0);\n"
    "    if (o.y < 8) { int g = o.x < 8 ? uTG[o.x] : 0; t = tex(o.y, g == 1 ? vTc.zw : vTc.xy); }\n"
    "    vec4 r = (o.z == 0 || o.z == 2 || o.z == 4) ? vCol : vec4(0.0);\n"
    "    vec3 k = kc(o.w); float kalpha = ka(uKA[s]);\n"
    "    vec3 a = carg(uCI[s].x, t, r, k), b = carg(uCI[s].y, t, r, k), c = carg(uCI[s].z, t, r, k), d = carg(uCI[s].w, t, r, k);\n"
    "    float aa = aarg(uAI[s].x, t, r, kalpha), ab = aarg(uAI[s].y, t, r, kalpha), ac = aarg(uAI[s].z, t, r, kalpha), ad = aarg(uAI[s].w, t, r, kalpha);\n"
    "    ivec4 co = uCO[s], ao = uAO[s];\n"
    "    vec3 cv; float av;\n"
    "    if (co.x <= 1) { vec3 l = mix(a, b, c); cv = (d + (co.x == 1 ? -l : l) + bias(co.y)) * scl(co.z); }\n"
    "    else {\n"
    "      vec3 qa = q8(a), qb = q8(b); bool m; vec3 sel;\n"
    "      if (co.x == 8) sel = vec3(qa.r > qb.r); else if (co.x == 9) sel = vec3(qa.r == qb.r);\n"
    "      else if (co.x == 10) sel = vec3(qa.g * 256.0 + qa.r > qb.g * 256.0 + qb.r);\n"
    "      else if (co.x == 11) sel = vec3(qa.g * 256.0 + qa.r == qb.g * 256.0 + qb.r);\n"
    "      else if (co.x == 12) sel = vec3(dot(qa, vec3(1.0, 256.0, 65536.0)) > dot(qb, vec3(1.0, 256.0, 65536.0)));\n"
    "      else if (co.x == 13) sel = vec3(dot(qa, vec3(1.0, 256.0, 65536.0)) == dot(qb, vec3(1.0, 256.0, 65536.0)));\n"
    "      else if (co.x == 14) sel = vec3(greaterThan(qa, qb)); else sel = vec3(equal(qa, qb));\n"
    "      cv = d + sel * c;\n"
    "    }\n"
    "    if (ao.x <= 1) { float l = mix(aa, ab, ac); av = (ad + (ao.x == 1 ? -l : l) + bias(ao.y)) * scl(ao.z); }\n"
    "    else {\n"
    "      float qa = floor(clamp(aa, 0.0, 1.0) * 255.0 + 0.5), qb = floor(clamp(ab, 0.0, 1.0) * 255.0 + 0.5);\n"
    "      bool m = (ao.x & 1) == 0 ? qa > qb : qa == qb;\n"
    "      av = ad + (m ? ac : 0.0);\n"
    "    }\n"
    "    cv = (co.w & 1) != 0 ? clamp(cv, 0.0, 1.0) : clamp(cv, -4.0, 4.0);\n"
    "    av = (ao.w & 1) != 0 ? clamp(av, 0.0, 1.0) : clamp(av, -4.0, 4.0);\n"
    "    R[co.w >> 1].rgb = cv; R[ao.w >> 1].a = av;\n"
    "  }\n"
    "  vec4 res = clamp(R[0], 0.0, 1.0);\n"
    "  float a8 = floor(res.a * 255.0 + 0.5);\n"
    "  bool p0 = cmpf(uACF.x, a8, float(uACRef.x)), p1 = cmpf(uACF.z, a8, float(uACRef.y));\n"
    "  bool pass = uACF.y == 0 ? (p0 && p1) : uACF.y == 1 ? (p0 || p1) : uACF.y == 2 ? (p0 != p1) : (p0 == p1);\n"
    "  if (!pass) discard;\n"
    "  oCol = res;   /* the alpha feeds the blending; the frame buffer keeps none (colour mask) */\n"
    "}\n";

/* The settings of the colour combiner the shader runs, without the values that change from draw to draw */
typedef struct {
    int n, cin[GFX_STAGES][4], ain[GFX_STAGES][4], cop[GFX_STAGES][4], aop[GFX_STAGES][4], order[GFX_STAGES][4], kasel[GFX_STAGES];
    int texgen[8];
    int acf[3];                    /* alpha compare: comp0, op, comp1 */
} Combiner;
/* a program and what its uniforms hold now */
typedef struct {
    GLuint id;
    int state;                     /* 0 being made by the driver, 1 ready, -1 can't be used */
    unsigned hash;
    Combiner c;                    /* built in, or (s_any) what the uniforms hold */
    GLint u_proj, u_pos, u_depth, u_k, u_r, u_acref, u_n, u_ci, u_ai, u_co, u_ao, u_ord, u_ka, u_tg, u_acf;
    float proj[16], pos[16], depth[2], k[4][4], r[4][4];
    int acref[2], set;             /* set: the values above are in it */
} Prog;
static Prog s_any;
static void use_program(Prog* p);

static GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    GLint ok = 0;
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof log, NULL, log);
        host_log("gfx: shader compile failed: %s\n", log);
    }
    return s;
}

static GLuint start_program(const char* fs) {     /* the driver may go on with it on other threads */
    GLuint id = glCreateProgram(), v = glCreateShader(GL_VERTEX_SHADER), f = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(v, 1, &VS, NULL);
    glShaderSource(f, 1, &fs, NULL);
    glCompileShader(v);
    glCompileShader(f);
    glAttachShader(id, v);
    glAttachShader(id, f);
    glLinkProgram(id);
    return id;
}
static int finish_program(Prog* p) {
    GLint ok = 0;
    char name[8];
    int i;
    glGetProgramiv(p->id, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(p->id, sizeof log, NULL, log);
        host_log("gfx: shader link failed: %s\n", log);
        p->state = -1;
        return 0;
    }
#define U(field, name) p->field = glGetUniformLocation(p->id, name)
    U(u_proj, "uProj"); U(u_pos, "uPos"); U(u_depth, "uDepth"); U(u_k, "uK"); U(u_r, "uR"); U(u_acref, "uACRef");
    U(u_n, "uN"); U(u_ci, "uCI"); U(u_ai, "uAI"); U(u_co, "uCO"); U(u_ao, "uAO"); U(u_ord, "uOrd"); U(u_ka, "uKA"); U(u_tg, "uTG"); U(u_acf, "uACF");
#undef U
    glUseProgram(p->id);
    for (i = 0; i < GFX_MAPS; i++) {
        snprintf(name, sizeof name, "uT%d", i);
        glUniform1i(glGetUniformLocation(p->id, name), i);
    }
    if (s_prog) glUseProgram(s_prog);
    p->state = 1;
    return 1;
}
static int make_program(void) {
    static char src[16384];
    snprintf(src, sizeof src, "%s%s", FS_ANY, FS);
    s_any.id = start_program(src);
    if (!finish_program(&s_any)) return 0;
    s_prog = s_any.id;
    glUseProgram(s_prog);
    return 1;
}

/* ---- programs of their own for the few dozen settings the game uses, with the settings built in: a fraction of the work for
 * every pixel. While the driver makes one the program for everything draws, so play never waits for it. A driver that can't
 * tell when it is done (GL_KHR_parallel_shader_compile) makes at most one a frame. ---- */
#define PROGS 256
static Prog s_progs[PROGS];
static int s_nprogs, s_can_ask, s_made_now;

static void ask_parallel(void) {
    typedef const GLubyte*(APIENTRY* GetStringi)(GLenum, GLuint);
    GetStringi get = (GetStringi)wglGetProcAddress("glGetStringi");
    GLint n = 0, i;
    glGetIntegerv(GL_NUM_EXTENSIONS, &n);
    for (i = 0; get && i < n; i++) {
        const char* e = (const char*)get(GL_EXTENSIONS, i);
        if (e && (!strcmp(e, "GL_KHR_parallel_shader_compile") || !strcmp(e, "GL_ARB_parallel_shader_compile"))) s_can_ask = 1;
    }
}

static void combiner_of(Combiner* c, const GfxState* st) {
    int i, k;
    memset(c, 0, sizeof *c);
    c->n = st->nstages;
    for (i = 0; i < st->nstages; i++) {
        for (k = 0; k < 4; k++) {
            c->cin[i][k] = st->cin[i][k]; c->ain[i][k] = st->ain[i][k];
            c->cop[i][k] = st->cop[i][k]; c->aop[i][k] = st->aop[i][k];
            c->order[i][k] = st->order[i][k];
        }
        c->kasel[i] = st->kasel[i];
        if (st->order[i][0] >= 0 && st->order[i][0] < 8) c->texgen[st->order[i][0]] = st->texgen[st->order[i][0]];
    }
    c->acf[0] = st->ac[0]; c->acf[1] = st->ac[2]; c->acf[2] = st->ac[3];
}

static void put4(char* o, size_t size, const char* name, const int v[GFX_STAGES][4]) {
    size_t n = strlen(o);
    snprintf(o + n, size - n, "const ivec4 %s[4] = ivec4[4](ivec4(%d,%d,%d,%d), ivec4(%d,%d,%d,%d), ivec4(%d,%d,%d,%d), ivec4(%d,%d,%d,%d));\n", name,
             v[0][0], v[0][1], v[0][2], v[0][3], v[1][0], v[1][1], v[1][2], v[1][3], v[2][0], v[2][1], v[2][2], v[2][3], v[3][0], v[3][1], v[3][2], v[3][3]);
}

static Prog* program_for(const Combiner* c) {
    static char src[16384];
    static Prog* last;
    const unsigned* w = (const unsigned*)c;
    unsigned h = 2166136261u;
    size_t n;
    Prog* p = NULL;
    int i;
    if (g_host.oneshader) return &s_any;
    if (last && last->state == 1 && !memcmp(&last->c, c, sizeof *c)) return last;
    for (i = 0; i < (int)(sizeof *c / 4); i++) h = (h ^ w[i]) * 16777619u;
    for (i = 0; i < s_nprogs; i++)
        if (s_progs[i].hash == h && !memcmp(&s_progs[i].c, c, sizeof *c)) { p = &s_progs[i]; break; }
    if (!p) {
        if (s_nprogs == PROGS || (!s_can_ask && s_made_now)) return &s_any;
        s_made_now = 1;
        p = &s_progs[s_nprogs++];
        p->hash = h;
        p->c = *c;
        snprintf(src, sizeof src, "#version 330 core\nconst int uN = %d;\nconst int uKA[4] = int[4](%d,%d,%d,%d);\n"
                 "const int uTG[8] = int[8](%d,%d,%d,%d,%d,%d,%d,%d);\nconst ivec3 uACF = ivec3(%d,%d,%d);\n", c->n, c->kasel[0], c->kasel[1], c->kasel[2],
                 c->kasel[3], c->texgen[0], c->texgen[1], c->texgen[2], c->texgen[3], c->texgen[4], c->texgen[5], c->texgen[6], c->texgen[7],
                 c->acf[0], c->acf[1], c->acf[2]);
        put4(src, sizeof src, "uCI", c->cin); put4(src, sizeof src, "uAI", c->ain); put4(src, sizeof src, "uCO", c->cop);
        put4(src, sizeof src, "uAO", c->aop); put4(src, sizeof src, "uOrd", c->order);
        n = strlen(src);
        snprintf(src + n, sizeof src - n, "%s", FS);
        p->id = start_program(src);
        g_perf.programs++;
        if (s_can_ask) return &s_any;
    }
    if (p->state == 0) {
        GLint done = 1;
        if (s_can_ask) glGetProgramiv(p->id, 0x91B1 /* GL_COMPLETION_STATUS_KHR */, &done);
        if (!done) return &s_any;
        finish_program(p);
    }
    if (p->state < 0) return &s_any;
    return last = p;
}

static void use_program(Prog* p) {
    if (s_prog == p->id) return;
    s_prog = p->id;
    glUseProgram(s_prog);
}

/* the values that differ from what the program has */
static void set_values(Prog* p, const Combiner* c, const float proj[16], const GfxState* st) {
    int ref[2] = {st->ac[1], st->ac[4]}, all = !p->set;
#define NEW(have, want) ((all || memcmp(have, want, sizeof have)) && (memcpy(have, want, sizeof have), 1))
    if (NEW(p->proj, proj)) glUniformMatrix4fv(p->u_proj, 1, GL_TRUE, p->proj);
    if (NEW(p->pos, st->mvp_pos)) glUniformMatrix4fv(p->u_pos, 1, GL_TRUE, p->pos);
    if (NEW(p->depth, st->depth)) glUniform2fv(p->u_depth, 1, p->depth);
    if (NEW(p->k, st->kcol)) glUniform4fv(p->u_k, 4, &p->k[0][0]);
    if (NEW(p->r, st->treg)) glUniform4fv(p->u_r, 4, &p->r[0][0]);
    if (NEW(p->acref, ref)) glUniform2iv(p->u_acref, 1, p->acref);
#undef NEW
    if (p == &s_any && (all || memcmp(&p->c, c, sizeof *c))) {
        p->c = *c;
        glUniform1i(p->u_n, c->n);
        glUniform4iv(p->u_ci, GFX_STAGES, &c->cin[0][0]);
        glUniform4iv(p->u_ai, GFX_STAGES, &c->ain[0][0]);
        glUniform4iv(p->u_co, GFX_STAGES, &c->cop[0][0]);
        glUniform4iv(p->u_ao, GFX_STAGES, &c->aop[0][0]);
        glUniform4iv(p->u_ord, GFX_STAGES, &c->order[0][0]);
        glUniform1iv(p->u_ka, 4, c->kasel);
        glUniform1iv(p->u_tg, 8, c->texgen);
        glUniform3iv(p->u_acf, 1, c->acf);
    }
    p->set = 1;
}

/* ---- the last step: the frame buffer to the screen, scaled down (several taps when drawn larger) or up,
 * with brightness, contrast, saturation and gamma ---- */
static const char* POST_VS =
    "#version 330 core\n"
    "out vec2 vUv;\n"
    "void main() {\n"
    "  vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);\n"
    "  vUv = (p + 1.0) * 0.5;\n"
    "  gl_Position = vec4(p, 0.0, 1.0);\n"
    "}\n";
static const char* POST_FS =
    "#version 330 core\n"
    "in vec2 vUv; out vec4 oCol;\n"
    "uniform sampler2D uSrc; uniform vec2 uStep; uniform int uTaps; uniform vec4 uAdj;\n"
    "void main() {\n"
    "  vec3 c = vec3(0.0);\n"
    "  if (uTaps > 1) {\n"
    "    for (int j = 0; j < uTaps; j++) for (int i = 0; i < uTaps; i++)\n"
    "      c += texture(uSrc, vUv + ((vec2(i, j) + 0.5) / float(uTaps) - 0.5) * uStep).rgb;\n"
    "    c /= float(uTaps * uTaps);\n"
    "  } else c = texture(uSrc, vUv).rgb;\n"
    "  c *= uAdj.x;\n"
    "  c = (c - 0.5) * uAdj.y + 0.5;\n"
    "  c = mix(vec3(dot(c, vec3(0.299, 0.587, 0.114))), c, uAdj.z);\n"
    "  c = pow(clamp(c, 0.0, 1.0), vec3(uAdj.w));\n"
    "  oCol = vec4(c, 1.0);\n"
    "}\n";
static GLuint s_post;
static GLint u_post_step, u_post_taps, u_post_adj;

static int make_post(void) {
    GLint ok = 0;
    s_post = glCreateProgram();
    glAttachShader(s_post, compile(GL_VERTEX_SHADER, POST_VS));
    glAttachShader(s_post, compile(GL_FRAGMENT_SHADER, POST_FS));
    glLinkProgram(s_post);
    glGetProgramiv(s_post, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(s_post, sizeof log, NULL, log);
        host_log("gfx: post shader link failed: %s\n", log);
        return 0;
    }
    glUseProgram(s_post);
    glUniform1i(glGetUniformLocation(s_post, "uSrc"), 0);
    u_post_step = glGetUniformLocation(s_post, "uStep");
    u_post_taps = glGetUniformLocation(s_post, "uTaps");
    u_post_adj = glGetUniformLocation(s_post, "uAdj");
    glUseProgram(s_prog);
    return 1;
}

static void post_pass(GLuint target, int x, int y, int w, int h) {
    float rx = (float)s_fb_w / w, ry = (float)s_fb_h / h, r = rx > ry ? rx : ry;
    int taps = r > 1.01f ? (int)ceilf(r / 2.0f - 0.01f) * 2 : 1;   /* each linear tap averages 2x2 texels */
    int nearest = r <= 1.01f && g_gfx.render_scale < 100 && g_gfx.upscale_filter == 1;   /* Scaling Filter: below 100% only */
    if (taps > 8) taps = 8;
    if (taps == 2 && r <= 2.01f) taps = 1;   /* exactly 2x: one linear tap between four texels is the box */
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glViewport(x, y, w, h);
    glUseProgram(s_post);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_fb_color);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
    glUniform2f(u_post_step, rx / s_fb_w, ry / s_fb_h);
    glUniform1i(u_post_taps, taps);
    glUniform4f(u_post_adj, g_gfx.brightness / 100.0f, g_gfx.contrast / 100.0f, g_gfx.saturation / 100.0f,
                100.0f / g_gfx.gamma);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glUseProgram(s_prog);
}

/* ---- the arrows to heroes out of view (party.c): the game's gold, lit from above, around a stone in the hero's color ---- */
static const char* MARK_VS =
    "#version 330 core\n"
    "uniform vec4 uAt;\n"    /* middle and half size, in clip space */
    "uniform vec4 uDir;\n"
    "out vec2 vP;\n"
    "void main() {\n"
    "  vec2 q = vec2((gl_VertexID & 1) * 2 - 1, (gl_VertexID & 2) - 1);\n"
    "  vP = q * 1.25;\n"
    "  gl_Position = vec4(uAt.xy + q * 1.25 * uAt.zw, 0.0, 1.0);\n"
    "}\n";
static const char* MARK_FS =
    "#version 330 core\n"
    "in vec2 vP;\n"
    "out vec4 oCol;\n"
    "uniform vec4 uDir;\n"   /* where it points (y up); alpha */
    "uniform vec4 uRgb;\n"
    "float seg(vec2 p, vec2 a, vec2 b) { vec2 e = b - a, w = p - a; return length(w - e * clamp(dot(w, e) / dot(e, e), 0.0, 1.0)); }\n"
    "float side(vec2 p, vec2 a, vec2 b) { vec2 e = b - a, w = p - a; return e.x * w.y - e.y * w.x; }\n"
    /* a barbed arrowhead: tip, barb, notch, mirrored; below 0 inside */
    "float head(vec2 p) {\n"
    "  p.y = abs(p.y);\n"
    "  vec2 t = vec2(1.0, 0.0), b = vec2(-0.80, 0.60), n = vec2(-0.48, 0.0);\n"
    "  float d = min(seg(p, t, b), seg(p, b, n));\n"
    "  bool in1 = side(p, t, b) > 0.0 && side(p, b, n) > 0.0;\n"
    "  return in1 ? -d : d;\n"
    "}\n"
    "void main() {\n"
    "  vec2 f = uDir.xy, p = vec2(dot(vP, f), dot(vP, vec2(-f.y, f.x)));\n"
    "  float d = head(p), aa = fwidth(d) + 0.001;\n"
    "  vec2 e = vec2(0.02, 0.0);\n"
    "  vec2 g = vec2(head(p + e.xy) - d, head(p + e.yx) - d) / 0.02;\n"   /* points outwards */
    "  vec2 gs = g.x * f + g.y * vec2(-f.y, f.x);\n"
    "  float lit = dot(gs, normalize(vec2(-0.45, 0.9)));\n"
    "  vec3 gold = mix(vec3(0.36, 0.20, 0.04), vec3(1.0, 0.86, 0.42), clamp(0.5 + 0.5 * lit, 0.0, 1.0));\n"
    "  float inner = smoothstep(-aa, aa, -(d + 0.17));\n"
    "  vec3 stone = uRgb.rgb * (0.55 + 0.45 * clamp(-(d + 0.17) * 4.0, 0.0, 1.0)) * (0.85 + 0.35 * clamp(vP.y, -1.0, 1.0));\n"
    "  stone += vec3(0.55) * pow(clamp(1.0 - length(p - vec2(0.05, 0.0) - 0.12 * vec2(dot(vec2(-0.5, 0.85), f), dot(vec2(-0.5, 0.85), vec2(-f.y, f.x)))) * 3.2, 0.0, 1.0), 2.0);\n"
    "  vec3 c = mix(gold, stone, inner);\n"
    "  float groove = 1.0 - smoothstep(0.0, 0.035 + aa, abs(d + 0.17));\n"
    "  c = mix(c, vec3(0.12, 0.06, 0.01), 0.75 * groove);\n"
    "  float body = smoothstep(aa, -aa, d), rim = smoothstep(0.10 + aa, 0.10 - aa, d);\n"
    "  float shade = 0.45 * (1.0 - smoothstep(0.08, 0.24, d));\n"
    "  c = mix(vec3(0.05, 0.03, 0.01), c, body);\n"
    "  oCol = vec4(c, max(rim, shade) * uDir.w);\n"
    "}\n";
static GLuint s_mark;
static GLint u_mark_at, u_mark_dir, u_mark_rgb;

static int make_mark(void) {
    GLint ok = 0;
    s_mark = glCreateProgram();
    glAttachShader(s_mark, compile(GL_VERTEX_SHADER, MARK_VS));
    glAttachShader(s_mark, compile(GL_FRAGMENT_SHADER, MARK_FS));
    glLinkProgram(s_mark);
    glGetProgramiv(s_mark, GL_LINK_STATUS, &ok);
    u_mark_at = glGetUniformLocation(s_mark, "uAt");
    u_mark_dir = glGetUniformLocation(s_mark, "uDir");
    u_mark_rgb = glGetUniformLocation(s_mark, "uRgb");
    if (!ok) host_log("gfx: the marker shader did not link\n");
    return ok;
}

/* the sides of a widescreen picture, black or the kept picture (sides_draw) */
static const char* SIDE_VS =
    "#version 330 core\n"
    "out vec2 vUv;\n"
    "void main() {\n"
    "  vUv = vec2(gl_VertexID & 1, gl_VertexID >> 1);\n"
    "  gl_Position = vec4(vUv * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";
static const char* SIDE_FS =
    "#version 330 core\n"
    "in vec2 vUv;\n"
    "out vec4 oCol;\n"
    "uniform sampler2D uPic;\n"
    "uniform vec4 uSide;\n"   /* how black, 1: growing, 1: the kept picture, the 4:3 part's share of the width */
    "void main() {\n"
    "  float s = (abs(vUv.x * 2.0 - 1.0) - uSide.w) / (1.0 - uSide.w);\n"   /* 0 at the 4:3 part, 1 at the picture's edge */
    "  float f = (1.0 - uSide.x) * 1.5;\n"
    "  float a = uSide.y > 0.5 ? smoothstep(f - 0.5, f, s) : uSide.x;\n"
    "  oCol = uSide.z > 0.5 ? vec4(texture(uPic, vUv).rgb * (1.0 - a), 1.0) : vec4(0.0, 0.0, 0.0, a);\n"
    "}\n";
static GLuint s_side_prog, s_side_tex;
static GLint u_side;

static int make_side(void) {
    GLint ok = 0;
    s_side_prog = glCreateProgram();
    glAttachShader(s_side_prog, compile(GL_VERTEX_SHADER, SIDE_VS));
    glAttachShader(s_side_prog, compile(GL_FRAGMENT_SHADER, SIDE_FS));
    glLinkProgram(s_side_prog);
    glGetProgramiv(s_side_prog, GL_LINK_STATUS, &ok);
    u_side = glGetUniformLocation(s_side_prog, "uSide");   /* uPic stays 0: the first texture unit */
    if (!ok) host_log("gfx: the shader for the sides did not link\n");
    return ok;
}

/* ---- start-up ---- */
typedef HGLRC(WINAPI* CreateCtxARB)(HDC, HGLRC, const int*);

int gfx_init(int headless) {
    WNDCLASSA wc;
    RECT r = {0, 0, 1280, 960};
    PIXELFORMATDESCRIPTOR pfd;
    HGLRC tmp, ctx;
    CreateCtxARB cc;
    GLint mx = 0;
    static const int attrs[] = {0x2091, 3, 0x2092, 3, 0x9126, 1, 0};   /* OpenGL 3.3 core */
    if (s_wnd) return s_ok;
    s_headless = headless;
    gfx_settings_load();
    coop_settings_load();
    s_applied = g_gfx;
    if (headless && g_host.nogl) { host_log("gfx: off (-nogl)\n"); return 0; }
    memset(&wc, 0, sizeof wc);
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = wndproc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(1));
    wc.lpszClassName = "GauntletDL";
    RegisterClassA(&wc);
    if (headless) { r.right = 640; r.bottom = 480; }
    else { r.right = g_gfx.win_w; r.bottom = g_gfx.win_h; }
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    s_wnd = CreateWindowA("GauntletDL", "Gauntlet Dark Legacy", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                          r.right - r.left, r.bottom - r.top, NULL, NULL, wc.hInstance, NULL);
    if (!s_wnd) { host_log("gfx: no window\n"); return 0; }
    s_dc = GetDC(s_wnd);
    memset(&pfd, 0, sizeof pfd);
    pfd.nSize = sizeof pfd;
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    SetPixelFormat(s_dc, ChoosePixelFormat(s_dc, &pfd), &pfd);
    low_report("before OpenGL");
    tmp = wglCreateContext(s_dc);
    wglMakeCurrent(s_dc, tmp);
    cc = (CreateCtxARB)wglGetProcAddress("wglCreateContextAttribsARB");
    ctx = cc ? cc(s_dc, NULL, attrs) : NULL;
    if (!ctx) {
        host_log("gfx: no OpenGL 3.3 (renderer %s); nothing will be drawn\n", (const char*)glGetString(GL_RENDERER));
        if (!headless) host_fatal("This computer's graphics driver has no OpenGL 3.3, which the game needs.");
        return 0;
    }
    wglMakeCurrent(s_dc, ctx);
    wglDeleteContext(tmp);
    low_report("after OpenGL");
#define GL_LOAD(type, name) p_##name = (type)wglGetProcAddress(#name); if (!p_##name) { host_log("gfx: missing %s\n", #name); return 0; }
    GL_FUNCS(GL_LOAD)
    host_log("gfx: OpenGL %s on %s\n", (const char*)glGetString(GL_VERSION), (const char*)glGetString(GL_RENDERER));
    {   /* 1 ms sleeps for the frame-rate pacing (Windows' default step is 15.6 ms) */
        typedef UINT(WINAPI * TimeBeginPeriod_t)(UINT);
        HMODULE wm = LoadLibraryA("winmm.dll");
        TimeBeginPeriod_t tbp = wm ? (TimeBeginPeriod_t)GetProcAddress(wm, "timeBeginPeriod") : NULL;
        if (tbp && (!headless || pc_tryout())) tbp(1);
    }
    s_si = (SwapIntervalEXT)wglGetProcAddress("wglSwapIntervalEXT");
    if (s_si) s_si(!headless && g_gfx.vsync);   /* the game paces its own frames (MBEndFrame); VSync only stops tearing */
    glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &mx);
    if (mx > 0 && mx < s_max_fb) s_max_fb = mx;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &mx);
    if (mx > 0 && mx < s_max_fb) s_max_fb = mx;
    glGetIntegerv(GL_MAX_SAMPLES, &s_max_samples);
    ask_parallel();
    if (!make_program() || !make_post()) return 0;
    glGenVertexArrays(1, &s_vao);
    glBindVertexArray(s_vao);
    glGenBuffers(1, &s_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(GfxVtx), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(GfxVtx), (void*)12);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(GfxVtx), (void*)16);
    {
        static const unsigned white = 0xFFFFFFFF;
        glGenTextures(1, &s_white);
        glBindTexture(GL_TEXTURE_2D, s_white);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &white);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    if (!headless) {
        place_window(1);
        if (g_gfx.display_mode == 1) set_fullscreen_on(1, 1);
    }
    GetClientRect(s_wnd, &r);
    s_win_w = r.right; s_win_h = r.bottom;
    make_fb();
    glFrontFace(GL_CW);
    glEnable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (!headless) {
        ShowWindow(s_wnd, SW_SHOWNORMAL);
        SetForegroundWindow(s_wnd);
    }
    s_ok = 1;
    return 1;
}

/* ---- textures: decoded from the GameCube's tiled formats to RGBA ---- */
typedef struct {
    const void* data; const void* tlut;
    int w, h, fmt, tlut_fmt, tlut_n, wrap_s, wrap_t, linear, le;
    unsigned hash, sample, gen;
    int sharp;             /* a font page drawn from a 4x sharpened copy; -1: the copy is being made */
    int prompt_key;        /* a button picture: which device's picture it holds (prompts.c), 0: the game's */
    int prompt_player;     /* ... and for which player: each has its own copy */
    int mips;              /* mipmaps made (TextureFilter 2) */
    unsigned fgen;         /* the filter settings it was given (s_fgen) */
    unsigned char* ink;    /* a page of letters: its own opacity, a byte a texel (letter_room) */
    unsigned seen;         /* its data was looked at in this frame (s_look) */
    int next;              /* in its bucket: index + 1 */
    GLuint tex;
} TexEntry;
#define TEX_CACHE 4096
static int s_bucket[8192];   /* index + 1 */
static unsigned s_look = 1;
static TexEntry s_tex[TEX_CACHE];
static int s_ntex;
static unsigned s_gen = 1;
static unsigned char* s_rgba;

void gfx_invalidate_textures(void) { gfx_flush(); s_gen++; }

/* ---- sharp text: the font pages are uploaded as a 4x copy with clean edges, so the original glyphs stay
 * crisp when the 512x384 screen is scaled up to the window. Same shapes, colours and fills. ---- */
#define SHARP_RANGES 64
static struct { const unsigned char *lo, *hi; } s_sharp[SHARP_RANGES];
static int s_nsharp;
void gfx_mark_text_texture(const void* start, int bytes) {
    int i;
    for (i = 0; i < s_nsharp; i++)
        if (s_sharp[i].lo == start) return;
    if (s_nsharp < SHARP_RANGES) {
        s_sharp[s_nsharp].lo = (const unsigned char*)start;
        /* only a texture that starts here (after its palette, if it has one), not the ones stored after it */
        s_sharp[s_nsharp].hi = (const unsigned char*)start + (bytes < 1100 ? bytes : 1100);
        s_nsharp++;
        s_gen++;
    }
}
/* the game's A/B/X/Y button pictures: they show the device in use (port/host/prompts.c) */
static const void* s_prompt_tex[PROMPT_COUNT];
void gfx_mark_prompt_texture(const void* data, int which) {
    if (which >= 0 && which < PROMPT_COUNT) s_prompt_tex[which] = data;
}
static int prompt_of(const void* data) {
    int i;
    for (i = 0; i < PROMPT_COUNT; i++)
        if (s_prompt_tex[i] && (const unsigned char*)data >= (const unsigned char*)s_prompt_tex[i] &&
            (const unsigned char*)data < (const unsigned char*)s_prompt_tex[i] + 1100)
            return i;
    return -1;
}
static int is_text_texture(const void* p) {
    int i;
    if (!g_gfx.sharp_text) return 0;
    for (i = 0; i < s_nsharp; i++)
        if ((const unsigned char*)p >= s_sharp[i].lo && (const unsigned char*)p < s_sharp[i].hi) return 1;
    return 0;
}
/* 4x: premultiplied Catmull-Rom, then the glyph outline made steeper (still anti-aliased). Only where the
 * source goes from solid to clear within a texel, so soft glows and worn patches inside letters stay soft.
 * At 4x the filter weights repeat every 4 output texels, so they are worked out once. */
static unsigned char* sharpen4(const unsigned char* src, int w, int h) {
    int W = w * 4, H = h * 4, x, y, i, k, c;
    float wt[4][4];
    float* pm = (float*)malloc(sizeof(float) * 4 * w * h);
    float* tmp = (float*)malloc(sizeof(float) * 4 * W * h);
    unsigned char* edge = (unsigned char*)malloc((size_t)w * h);
    unsigned char* out = (unsigned char*)malloc((size_t)W * H * 4);
    if (!pm || !tmp || !edge || !out) { free(pm); free(tmp); free(edge); free(out); return NULL; }
    for (k = 0; k < 4; k++) { /* output phase k sits at source offset f past texel floor(...) */
        float f = (k + 0.5f) / 4 - 0.5f, fr = f - floorf(f), sum = 0, t[4];
        t[0] = fr + 1; t[1] = fr; t[2] = 1 - fr; t[3] = 2 - fr;
        for (i = 0; i < 4; i++) {
            float a = t[i];
            wt[k][i] = a < 1 ? 1.5f * a * a * a - 2.5f * a * a + 1 : -0.5f * a * a * a + 2.5f * a * a - 4 * a + 2;
            sum += wt[k][i];
        }
        for (i = 0; i < 4; i++) wt[k][i] /= sum;
    }
    for (i = 0; i < w * h; i++) {
        float a = src[i * 4 + 3] * (1 / 255.f);
        for (c = 0; c < 3; c++) pm[i * 4 + c] = src[i * 4 + c] * (1 / 255.f) * a;
        pm[i * 4 + 3] = a;
    }
    for (y = 0; y < h; y++) /* the outline texels: clear and solid within the 3x3 around them */
        for (x = 0; x < w; x++) {
            int u, v, lo = 255, hi = 0;
            for (v = y - 1; v <= y + 1; v++)
                for (u = x - 1; u <= x + 1; u++) {
                    int sa = (u < 0 || v < 0 || u >= w || v >= h) ? 0 : src[(v * w + u) * 4 + 3];
                    lo = sa < lo ? sa : lo;
                    hi = sa > hi ? sa : hi;
                }
            edge[y * w + x] = lo < 20 && hi > 230;
        }
    for (y = 0; y < h; y++)
        for (x = 0; x < W; x++) {
            int k4 = x & 3, x0 = (int)floorf((x + 0.5f) / 4 - 0.5f);
            float acc[4] = {0, 0, 0, 0};
            for (i = 0; i < 4; i++) {
                int xi = x0 - 1 + i;
                const float* q;
                xi = xi < 0 ? 0 : xi >= w ? w - 1 : xi;
                q = &pm[(y * w + xi) * 4];
                for (c = 0; c < 4; c++) acc[c] += wt[k4][i] * q[c];
            }
            for (c = 0; c < 4; c++) tmp[(y * W + x) * 4 + c] = acc[c];
        }
    for (y = 0; y < H; y++) {
        int k4 = y & 3, y0 = (int)floorf((y + 0.5f) / 4 - 0.5f);
        for (x = 0; x < W; x++) {
            float acc[4] = {0, 0, 0, 0}, a;
            unsigned char* o = &out[((size_t)y * W + x) * 4];
            for (i = 0; i < 4; i++) {
                int yj = y0 - 1 + i;
                const float* q;
                yj = yj < 0 ? 0 : yj >= h ? h - 1 : yj;
                q = &tmp[((size_t)yj * W + x) * 4];
                for (c = 0; c < 4; c++) acc[c] += wt[k4][i] * q[c];
            }
            a = acc[3] < 0 ? 0 : acc[3] > 1 ? 1 : acc[3];
            if (edge[(y / 4) * w + x / 4]) { /* a hard outline: steeper, still anti-aliased */
                float t = (a - 0.5f) * 2.0f + 0.5f;
                a = t < 0 ? 0 : t > 1 ? 1 : t;
            }
            for (c = 0; c < 3; c++) {
                float v = acc[3] > 0.004f ? acc[c] / acc[3] : 0;
                o[c] = (unsigned char)(v < 0 ? 0 : v > 1 ? 255 : v * 255 + 0.5f);
            }
            o[3] = (unsigned char)(a * 255 + 0.5f);
        }
    }
    free(pm);
    free(tmp);
    free(edge);
    return out;
}

static unsigned be16(const unsigned char* p) { return (unsigned)p[0] << 8 | p[1]; }
static void rgb5a3(unsigned v, unsigned char* o) {
    if (v & 0x8000) {
        o[0] = (unsigned char)(((v >> 10) & 31) * 255 / 31); o[1] = (unsigned char)(((v >> 5) & 31) * 255 / 31);
        o[2] = (unsigned char)((v & 31) * 255 / 31); o[3] = 255;
    } else {
        o[0] = (unsigned char)(((v >> 8) & 15) * 17); o[1] = (unsigned char)(((v >> 4) & 15) * 17);
        o[2] = (unsigned char)((v & 15) * 17); o[3] = (unsigned char)(((v >> 12) & 7) * 255 / 7);
    }
}
static void rgb565(unsigned v, unsigned char* o) {
    o[0] = (unsigned char)(((v >> 11) & 31) * 255 / 31); o[1] = (unsigned char)(((v >> 5) & 63) * 255 / 63);
    o[2] = (unsigned char)((v & 31) * 255 / 31); o[3] = 255;
}
static void ia8(unsigned v, unsigned char* o) { o[0] = o[1] = o[2] = (unsigned char)(v & 255); o[3] = (unsigned char)(v >> 8); }
static void tlut_color(const GfxTex* t, unsigned idx, unsigned char* o) {
    unsigned v;
    if (!t->tlut || (t->tlut_n && idx >= (unsigned)t->tlut_n)) { o[0] = o[1] = o[2] = o[3] = 0; return; }
    v = be16((const unsigned char*)t->tlut + idx * 2);
    if (t->tlut_fmt == 0) ia8(v, o);
    else if (t->tlut_fmt == 1) rgb565(v, o);
    else rgb5a3(v, o);
}

static void fmt_block(int fmt, int* bw, int* bh, int* bpp) {
    switch (fmt) {
    case 0: case 8: case 14: *bw = 8; *bh = 8; *bpp = 4; break;    /* I4, C4, CMPR */
    case 1: case 2: case 9: *bw = 8; *bh = 4; *bpp = 8; break;     /* I8, IA4, C8 */
    case 6: *bw = 4; *bh = 4; *bpp = 32; break;                    /* RGBA8 */
    default: *bw = 4; *bh = 4; *bpp = 16; break;                   /* IA8, RGB565, RGB5A3, C14X2 */
    }
}
static int tex_bytes(const GfxTex* t) {
    int bw, bh, bpp;
    fmt_block(t->fmt, &bw, &bh, &bpp);
    return ((t->w + bw - 1) / bw * bw) * ((t->h + bh - 1) / bh * bh) * bpp / 8;
}

static void cmpr_sub(const unsigned char* b, unsigned char* out, int ox, int oy, int w, int h) {
    unsigned char pal[4][4];
    unsigned c0 = be16(b), c1 = be16(b + 2);
    int x, y, i;
    rgb565(c0, pal[0]);
    rgb565(c1, pal[1]);
    if (c0 > c1) {
        for (i = 0; i < 4; i++) {
            pal[2][i] = (unsigned char)((2 * pal[0][i] + pal[1][i]) / 3);
            pal[3][i] = (unsigned char)((pal[0][i] + 2 * pal[1][i]) / 3);
        }
    } else {
        for (i = 0; i < 4; i++) { pal[2][i] = (unsigned char)((pal[0][i] + pal[1][i]) / 2); pal[3][i] = 0; }
    }
    for (y = 0; y < 4; y++)
        for (x = 0; x < 4; x++) {
            int px = ox + x, py = oy + y, k = (b[4 + y] >> (6 - 2 * x)) & 3;
            if (px < w && py < h) memcpy(out + (py * w + px) * 4, pal[k], 4);
        }
}

static void decode(const GfxTex* t, unsigned char* out) {
    const unsigned char* src = (const unsigned char*)t->data;
    int bw, bh, bpp, bx, by, x, y, w = t->w, h = t->h;
    fmt_block(t->fmt, &bw, &bh, &bpp);
#define rd16(p) (t->le ? (unsigned)(p)[0] | (unsigned)(p)[1] << 8 : be16(p))
    for (by = 0; by < h; by += bh)
        for (bx = 0; bx < w; bx += bw) {
            const unsigned char* blk = src;
            src += bw * bh * bpp / 8;
            if (t->fmt == 14) {
                cmpr_sub(blk, out, bx, by, w, h);
                cmpr_sub(blk + 8, out, bx + 4, by, w, h);
                cmpr_sub(blk + 16, out, bx, by + 4, w, h);
                cmpr_sub(blk + 24, out, bx + 4, by + 4, w, h);
                continue;
            }
            for (y = 0; y < bh; y++)
                for (x = 0; x < bw; x++) {
                    int i = y * bw + x, px = bx + x, py = by + y;
                    unsigned char* o;
                    unsigned v;
                    if (px >= w || py >= h) continue;
                    o = out + (py * w + px) * 4;
                    switch (t->fmt) {
                    case 0: v = (blk[i >> 1] >> ((i & 1) ? 0 : 4)) & 15; o[0] = o[1] = o[2] = o[3] = (unsigned char)(v * 17); break;
                    case 1: o[0] = o[1] = o[2] = o[3] = blk[i]; break;
                    case 2: v = blk[i]; o[0] = o[1] = o[2] = (unsigned char)((v & 15) * 17); o[3] = (unsigned char)((v >> 4) * 17); break;
                    case 3: ia8(rd16(blk + i * 2), o); break;
                    case 4: rgb565(rd16(blk + i * 2), o); break;
                    case 5: rgb5a3(rd16(blk + i * 2), o); break;
                    case 6: o[3] = blk[i * 2]; o[0] = blk[i * 2 + 1]; o[1] = blk[32 + i * 2]; o[2] = blk[32 + i * 2 + 1]; break;
                    case 8: tlut_color(t, (blk[i >> 1] >> ((i & 1) ? 0 : 4)) & 15, o); break;
                    case 9: tlut_color(t, blk[i], o); break;
                    case 10: tlut_color(t, be16(blk + i * 2) & 0x3FFF, o); break;
                    default: o[0] = 255; o[1] = 0; o[2] = 255; o[3] = 255;
                    }
                }
        }
}

static unsigned hash_bytes(const void* p, int n, unsigned h) {
    const unsigned char* b = (const unsigned char*)p;
    int i;
    for (i = 0; i + 4 <= n; i += 4) { h ^= *(const unsigned*)(b + i); h *= 16777619u; h ^= h >> 15; }
    for (; i < n; i++) { h ^= b[i]; h *= 16777619u; }
    return h;
}
static unsigned hash_sample(const void* p, int n, unsigned h) {   /* 32 words spread over the data */
    const unsigned char* b = (const unsigned char*)p;
    int i;
    if (n < 256) return hash_bytes(p, n, h);
    for (i = 0; i < 32; i++) { h ^= *(const unsigned*)(b + (long long)(n - 4) * i / 31); h *= 16777619u; }
    return h;
}
static unsigned tex_hash(const GfxTex* t, int full) {
    int n = tex_bytes(t), pn = t->tlut ? (t->tlut_n ? t->tlut_n : 256) * 2 : 0;
    unsigned h = full ? hash_bytes(t->data, n, 2166136261u) : hash_sample(t->data, n, 2166136261u);
    if (pn) h = hash_bytes(t->tlut, pn, h);
    return h;
}

/* The sharp copies are made on a worker thread, so a menu never waits for them: a font page is drawn as it
 * is for the frame or two until its copy is ready, then from the copy. Copies are kept by content. */
typedef struct {
    unsigned hash; int w, h, hd;   /* hd: its copy in the art pack (hdart.c), or -1: sharpened here */
    int bw, bh, ch;                /* the copy: size, channels (1: letters, shape only) */
    unsigned char *src, *big;
    volatile LONG state;           /* 0 idle (a pack copy already used and freed) 1 queued 2 done */
} SharpJob;
#define SHARP_JOBS 1024
static SharpJob s_jobs[SHARP_JOBS];
static volatile LONG s_njobs;
static HANDLE s_sharp_wake;
static DWORD WINAPI sharp_worker(LPVOID arg) {
    (void)arg;
    for (;;) {
        int i, n = (int)s_njobs;
        WaitForSingleObject(s_sharp_wake, INFINITE);
        for (i = 0; i < n || i < (int)s_njobs; i++) {
            if (s_jobs[i].state != 1) continue;
            if (s_jobs[i].hd >= 0) {
                s_jobs[i].big = hdart_load(s_jobs[i].hd, &s_jobs[i].bw, &s_jobs[i].bh, &s_jobs[i].ch);
            } else {
                s_jobs[i].big = sharpen4(s_jobs[i].src, s_jobs[i].w, s_jobs[i].h);
                s_jobs[i].bw = s_jobs[i].w * 4;
                s_jobs[i].bh = s_jobs[i].h * 4;
                s_jobs[i].ch = 4;
                free(s_jobs[i].src);
                s_jobs[i].src = NULL;
            }
            InterlockedExchange(&s_jobs[i].state, 2);
        }
    }
    return 0;
}
static SharpJob* sharp_job(unsigned hash, int w, int h, const unsigned char* rgba, int hd) {
    int i;
    for (i = 0; i < (int)s_njobs; i++)
        if (s_jobs[i].hash == hash && s_jobs[i].w == w && s_jobs[i].h == h) {
            if (s_jobs[i].state == 0) { /* read it again: another texture shows the same picture */
                InterlockedExchange(&s_jobs[i].state, 1);
                SetEvent(s_sharp_wake);
            }
            return &s_jobs[i];
        }
    if (!rgba || s_njobs >= SHARP_JOBS) return NULL;
    if (!s_sharp_wake) {
        s_sharp_wake = CreateEventA(NULL, FALSE, FALSE, NULL);
        CloseHandle(CreateThread(NULL, 0, sharp_worker, NULL, 0, NULL));
    }
    i = (int)s_njobs;
    s_jobs[i].hash = hash;
    s_jobs[i].w = w;
    s_jobs[i].h = h;
    s_jobs[i].hd = hd;
    s_jobs[i].big = NULL;
    s_jobs[i].src = NULL;
    if (hd < 0) {
        s_jobs[i].src = (unsigned char*)malloc((size_t)w * h * 4);
        if (!s_jobs[i].src) return NULL;
        memcpy(s_jobs[i].src, rgba, (size_t)w * h * 4);
    }
    s_jobs[i].state = 1;
    InterlockedIncrement(&s_njobs);
    SetEvent(s_sharp_wake);
    return &s_jobs[i];
}
static void letter_swizzle(int on) {
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, on ? GL_ONE : GL_RED);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, on ? GL_ONE : GL_GREEN);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, on ? GL_ONE : GL_BLUE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, on ? GL_RED : GL_ALPHA);
}
/* the copy is ready: put it in the page's texture (bound) */
static void sharp_upload(TexEntry* e, SharpJob* j) {
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (j->ch == 1) { /* white letters: only the shape is kept */
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, j->bw, j->bh, 0, GL_RED, GL_UNSIGNED_BYTE, j->big);
        letter_swizzle(1);
    } else {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, j->bw, j->bh, 0, GL_RGBA, GL_UNSIGNED_BYTE, j->big);
    }
    glGenerateMipmap(GL_TEXTURE_2D);
    if (j->hd >= 0) {
        free(j->big);
        j->big = NULL;
        InterlockedExchange(&j->state, 0);
    }
    e->sharp = 1;
    e->wrap_s = e->wrap_t = e->linear = -1;
}

static TexEntry* s_last_tex;   /* what get_texture gave last */
/* ---- the pictures of the special items (itemicon.c) ---- */
#include "items_pc.h"
static GLuint s_icon_tex[ICON_MAX], s_icon_fbo, s_icon_color, s_icon_depth;
static int s_icon_w[ICON_MAX], s_icon_h[ICON_MAX];
void gfx_icon_picture_size(int which, int w, int h, const unsigned char* rgba) {
    if (!s_ok || which < 0 || which >= ICON_MAX) return;
    gfx_flush();
    state_lost();
    glActiveTexture(GL_TEXTURE0);
    if (!s_icon_tex[which]) glGenTextures(1, &s_icon_tex[which]);
    s_icon_w[which] = w;
    s_icon_h[which] = h;
    glBindTexture(GL_TEXTURE_2D, s_icon_tex[which]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

void gfx_icon_picture(int which, const unsigned char* rgba) { gfx_icon_picture_size(which, ICON_SIZE, ICON_SIZE, rgba); }

static int* tex_bucket(const GfxTex* t) {
    unsigned h = (unsigned)((size_t)t->data >> 4) * 2654435761u ^ (unsigned)((size_t)t->tlut >> 4) * 40503u ^ (unsigned)(t->w * 31 + t->h * 7 + t->fmt);
    return &s_bucket[(h ^ h >> 15) & 8191];
}
static GLuint get_texture(const GfxTex* t, int unit) {   /* for a map's unit: bound there */
    TexEntry* e = NULL;
    int i, which = prompt_of(t->data), whose = which < 0 ? 0 : t->prompt_player;
    unsigned sample;
    if (t->prompt_player >= ICON_BASE && t->prompt_player < ICON_BASE + ICON_MAX) return s_icon_tex[t->prompt_player - ICON_BASE] ? s_icon_tex[t->prompt_player - ICON_BASE] : s_white;
    if (!t->data || t->w <= 0 || t->h <= 0 || t->w > 1024 || t->h > 1024) return s_white;
    for (i = *tex_bucket(t); i; i = s_tex[i - 1].next) {
        TexEntry* c = &s_tex[i - 1];
        if (c->data == t->data && c->tlut == t->tlut && c->w == t->w && c->h == t->h && c->fmt == t->fmt &&
            c->tlut_fmt == t->tlut_fmt && c->tlut_n == t->tlut_n && c->le == t->le && c->prompt_player == whose) {
            e = c;
            break;
        }
    }
    if (e && which < 0 && e->seen == s_look && e->gen == s_gen && e->sharp != -1 && e->fgen == s_fgen && e->wrap_s == t->wrap_s &&
        e->wrap_t == t->wrap_t && e->linear == t->linear) {   /* as it was a moment ago */
        s_last_tex = e;
        use_texture(unit, e->tex);
        return e->tex;
    }
    sample = tex_hash(t, 0);
    if (e && e->sample == sample && (e->gen == s_gen || e->hash == tex_hash(t, 1)) &&
        (which < 0 || e->prompt_key == prompt_key(which, whose))) {
        e->gen = s_gen;
        if (e->sharp == -1 || e->wrap_s != t->wrap_s || e->wrap_t != t->wrap_t || e->linear != t->linear || e->fgen != s_fgen) gfx_flush();
        use_unit(unit);
    } else {
        if (e || s_ntex == TEX_CACHE) gfx_flush();    /* a waiting draw may use it */
        use_unit(unit);
        if (!e) {
            if (s_ntex == TEX_CACHE) {   /* full: start over */
                for (i = 0; i < s_ntex; i++) { glDeleteTextures(1, &s_tex[i].tex); free(s_tex[i].ink); }
                s_ntex = 0;
                memset(s_bucket, 0, sizeof s_bucket);
                memset(s_unit, 0, sizeof s_unit);
            }
            e = &s_tex[s_ntex++];
            memset(e, 0, sizeof *e);
            e->next = *tex_bucket(t);
            *tex_bucket(t) = s_ntex;
            glGenTextures(1, &e->tex);
            e->data = t->data; e->tlut = t->tlut; e->w = t->w; e->h = t->h; e->fmt = t->fmt;
            e->tlut_fmt = t->tlut_fmt; e->tlut_n = t->tlut_n; e->le = t->le;
            e->prompt_player = whose;
        }
        g_perf.textures++;
        e->hash = tex_hash(t, 1);
        e->sample = sample;
        e->gen = s_gen;
        if (!s_rgba) s_rgba = (unsigned char*)malloc(1024 * 1024 * 4);
        decode(t, s_rgba);
        glBindTexture(GL_TEXTURE_2D, e->tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        letter_swizzle(0);
        e->sharp = 0;
        e->prompt_key = 0;
        free(e->ink);
        e->ink = NULL;
        e->wrap_s = e->wrap_t = e->linear = -1;
        if (which >= 0) {
            static unsigned char pic[PROMPT_SIZE * PROMPT_SIZE * 4];
            e->prompt_key = prompt_key(which, whose);
            if (e->prompt_key && prompt_image(which, whose, pic)) {
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, PROMPT_SIZE, PROMPT_SIZE, 0, GL_RGBA, GL_UNSIGNED_BYTE, pic);
                glGenerateMipmap(GL_TEXTURE_2D);
                e->sharp = 1; /* drawn smooth, with mipmaps, like the sharp text */
            }
        } else {
            int hd = g_gfx.sharp_text ? hdart_find(s_rgba, t->w, t->h) : -1;
            SharpJob* j = hd >= 0 || is_text_texture(t->data) ? sharp_job(e->hash, t->w, t->h, s_rgba, hd) : NULL;
            if (j && j->state == 2 && j->big) sharp_upload(e, j);
            else if (j) e->sharp = -1;
            if (j && (is_text_texture(t->data) || (hd >= 0 && hdart_is_text(hd))) && (e->ink = (unsigned char*)malloc((size_t)t->w * t->h)))
                for (i = 0; i < t->w * t->h; i++) e->ink[i] = s_rgba[i * 4 + 3];
        }
        if (e->sharp != 1) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, s_rgba);
            e->mips = 0;
            if (g_gfx.tex_filter == 2) { glGenerateMipmap(GL_TEXTURE_2D); e->mips = 1; }
        }
    }
    e->seen = s_look;
    s_last_tex = e;
    glBindTexture(GL_TEXTURE_2D, e->tex);
    s_unit[unit] = e->tex;
    if (e->sharp == -1) {
        SharpJob* j = sharp_job(e->hash, t->w, t->h, NULL, -1);
        if (!j || (j->state == 2 && !j->big)) e->sharp = 0;
        else if (j->state == 2) sharp_upload(e, j);
    }
    if (e->wrap_s != t->wrap_s || e->wrap_t != t->wrap_t || e->linear != t->linear || e->fgen != s_fgen) {
        static const GLint wrap[3] = {GL_CLAMP_TO_EDGE, GL_REPEAT, GL_MIRRORED_REPEAT};
        int smooth = e->sharp == 1 || t->linear || g_gfx.tex_filter >= 1;
        e->wrap_s = t->wrap_s; e->wrap_t = t->wrap_t; e->linear = t->linear; e->fgen = s_fgen;
        if (g_gfx.tex_filter == 2 && e->sharp != 1 && !e->mips) { glGenerateMipmap(GL_TEXTURE_2D); e->mips = 1; }
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap[t->wrap_s % 3]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap[t->wrap_t % 3]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                        e->sharp == 1 || (g_gfx.tex_filter == 2 && e->mips) ? GL_LINEAR_MIPMAP_LINEAR
                        : smooth ? GL_LINEAR : GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
        glTexParameterf(GL_TEXTURE_2D, 0x84FE /* GL_TEXTURE_MAX_ANISOTROPY */,
                        (float)(g_gfx.tex_filter == 2 || e->sharp == 1 ? g_gfx.aniso : 1));
    }
    return e->tex;
}

/* ---- drawing ---- */
static GfxState s_last;
static int s_draws, s_verts;

static GLenum blend_factor(int f, int is_src) {
    switch (f) {
    case 0: return GL_ZERO;
    case 1: return GL_ONE;
    case 2: return is_src ? GL_DST_COLOR : GL_SRC_COLOR;
    case 3: return is_src ? GL_ONE_MINUS_DST_COLOR : GL_ONE_MINUS_SRC_COLOR;
    case 4: return GL_SRC_ALPHA;
    case 5: return GL_ONE_MINUS_SRC_ALPHA;
    case 6: return GL_ONE;    /* destination alpha: the frame buffer has none, reads as 1 */
    default: return GL_ZERO;
    }
}

/* fill: an untextured 2D quad over the whole 640x480 screen (a fade or flash), stretched over the widescreen
 * picture instead of only its 4:3 part */
static int s_last_fill;
static int s_hud_ok;   /* the game is showing its play screen this frame (gfx_hud_frame): the status panels scale */

static int s_hud_flushing;   /* the kept panel draws are being drawn (hud_flush) */
static int s_hud_menu;       /* a menu is up over the play screen (gfx_hud_menu) */
static int s_hud_covered;    /* ... and its scroll was drawn: 2D in the panel band in front of it is the menu's */
static float s_hud_cover_z;
static int s_cut;            /* a camera cut's bottom bar came this frame (is_cut_bar): it is left out, and so are the */
static float s_cut_z;        /* status panels it hides on the console; the cut's own text lies in front of it */

/* a 2D draw's depth (its first vertex), as the game's depth test compares it */
static float draw_depth(const GfxVtx* v, const GfxState* st) {
    const float* m = st->mvp_pos;
    const float* p = st->mvp_proj;
    float e[3], w;
    int r;
    for (r = 0; r < 3; r++) e[r] = m[r * 4] * v->pos[0] + m[r * 4 + 1] * v->pos[1] + m[r * 4 + 2] * v->pos[2] + m[r * 4 + 3];
    w = p[12] * e[0] + p[13] * e[1] + p[14] * e[2] + p[15];
    return (p[8] * e[0] + p[9] * e[1] + p[10] * e[2] + p[11]) / (w != 0 ? w : 1);
}
/* drawn after the menu's scroll: the menu's own hints lie in front of it, the panels' texts behind it */
static int menu_part(const GfxVtx* v, const GfxState* st) {
    float z;
    if (!s_hud_covered) return 0;
    z = draw_depth(v, st);
    return st->z_func == 6 || st->z_func == 4 ? z >= s_hud_cover_z : z <= s_hud_cover_z;
}

void gfx_hud_menu(void) { s_hud_menu = 2; }
void gfx_hud_frame(void) { s_hud_ok = 2; }   /* holds through this frame's present and the next */

/* Party Cameras (party.h): while a window is open, everything drawn goes into the rectangle s_sub, showing the game's
 * 640 wide, s_sub_lines high 3D view as high as the window and cut at the sides */
static int s_sub_on;
static float s_sub[4], s_sub_lines;   /* x, y (from the bottom), w, h in frame buffer pixels */

/* a full-width 3D view shorter than the screen (the game shortens it by 64 lines for the status panels, and moves
 * or shrinks it during camera cuts): drawn over the whole screen height anyway, behind the panels, with the picture
 * inside its own lines unchanged */
static int tall_view(const GfxState* st) {
    return st->vp[0] <= 0 && st->vp[2] >= 640 && st->vp[3] >= 160 && (st->vp[1] > 1 || st->vp[1] + st->vp[3] < 478) &&
           st->mvp_proj[15] == 0 && st->mvp_proj[14] != 0;
}

/* a 2D draw lying in the status panel band at the bottom of the play screen (UI Scale resizes it) */
#define HUD_TOP 372.0f
#define SUB_BOTTOM 384.0f   /* Party Cameras: the windows stand on this line, just above the panels */
/* 2D draw's screen lines (0 at the top, 480 at the bottom): lowest and highest */
static void draw_lines(const GfxVtx* v, int n, const GfxState* st, float* top, float* bot) {
    int i;
    *top = 1e9f;
    *bot = -1e9f;
    for (i = 0; i < n; i++) {
        const float* m = st->mvp_pos;
        const float* p = st->mvp_proj;
        float e[3], y, w, line;
        int r;
        for (r = 0; r < 3; r++) e[r] = m[r * 4] * v[i].pos[0] + m[r * 4 + 1] * v[i].pos[1] + m[r * 4 + 2] * v[i].pos[2] + m[r * 4 + 3];
        y = p[4] * e[0] + p[5] * e[1] + p[6] * e[2] + p[7];
        w = p[12] * e[0] + p[13] * e[1] + p[14] * e[2] + p[15];
        if (w != 0) y /= w;
        line = st->vp[1] + (1 - y) * 0.5f * st->vp[3];
        if (line < *top) *top = line;
        if (line > *bot) *bot = line;
    }
}

/* a 2D draw that belongs over the panels (a fade, a scroll or a menu): an upright rectangle, and not an additive one
 * unless it covers the whole screen (a flash). Weapon trails are 2D strips too, but slanted and additive: they are
 * attack effects and stay under the panels. */
static int covers_hud(const GfxVtx* v, int n, const GfxState* st) {
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, sx[64], sy[64];
    int i;
    if (n > 64) return 1;
    for (i = 0; i < n; i++) {
        const float* m = st->mvp_pos;
        const float* p = st->mvp_proj;
        float e[3], w;
        int r;
        for (r = 0; r < 3; r++) e[r] = m[r * 4] * v[i].pos[0] + m[r * 4 + 1] * v[i].pos[1] + m[r * 4 + 2] * v[i].pos[2] + m[r * 4 + 3];
        w = p[12] * e[0] + p[13] * e[1] + p[14] * e[2] + p[15];
        if (w == 0) w = 1;
        sx[i] = st->vp[0] + (1 + (p[0] * e[0] + p[1] * e[1] + p[2] * e[2] + p[3]) / w) * 0.5f * st->vp[2];
        sy[i] = st->vp[1] + (1 - (p[4] * e[0] + p[5] * e[1] + p[6] * e[2] + p[7]) / w) * 0.5f * st->vp[3];
        if (sx[i] < x0) x0 = sx[i];
        if (sx[i] > x1) x1 = sx[i];
        if (sy[i] < y0) y0 = sy[i];
        if (sy[i] > y1) y1 = sy[i];
    }
    for (i = 0; i < n; i++)
        if ((sx[i] > x0 + 0.5f && sx[i] < x1 - 0.5f) || (sy[i] > y0 + 0.5f && sy[i] < y1 - 0.5f)) return 0;
    return st->bl_dst != 1 || (x0 <= 2 && x1 >= 638 && y0 <= 2 && y1 >= 478);
}

static float sub_scale(void);
static int is_hud(const GfxVtx* v, int n, const GfxState* st) {
    int i;
    if (!s_hud_ok || (!s_hud_flushing && menu_part(v, st)) || g_gfx.ui_scale == 100 || st->mvp_proj[15] == 0 || n > 64) return 0;
    for (i = 0; i < n; i++) {
        const float* m = st->mvp_pos;
        const float* p = st->mvp_proj;
        float e[3], y, w;
        int r;
        for (r = 0; r < 3; r++) e[r] = m[r * 4] * v[i].pos[0] + m[r * 4 + 1] * v[i].pos[1] + m[r * 4 + 2] * v[i].pos[2] + m[r * 4 + 3];
        y = p[4] * e[0] + p[5] * e[1] + p[6] * e[2] + p[7];
        w = p[12] * e[0] + p[13] * e[1] + p[14] * e[2] + p[15];
        if (w != 0) y /= w;
        if (st->vp[1] + (1 - y) * 0.5f * st->vp[3] < HUD_TOP) return 0;   /* screen line, 0 at the top */
    }
    return 1;
}

/* places a draw's viewport inside the window: its screen position (0-640, 0-480 downwards) is carried over in clip
 * space */
static void sub_view(const GfxState* st, float proj[16]) {
    float s = s_sub[3] / s_sub_lines, hw = s_sub[2] / 2, hh = s_sub[3] / 2;
    float ax = st->vp[2] * 0.5f * s / hw, bx = (st->vp[0] + st->vp[2] * 0.5f - 320) * s / hw;
    float ay = st->vp[3] * 0.5f * s / hh, by = (s_sub_lines * 0.5f - st->vp[1] - st->vp[3] * 0.5f) * s / hh;
    int i;
    for (i = 0; i < 4; i++) {
        proj[i] = ax * proj[i] + bx * proj[12 + i];
        proj[4 + i] = ay * proj[4 + i] + by * proj[12 + i];
    }
    glViewport((GLint)s_sub[0], (GLint)s_sub[1], (GLsizei)s_sub[2], (GLsizei)s_sub[3]);
    glScissor((GLint)s_sub[0], (GLint)s_sub[1], (GLsizei)s_sub[2], (GLsizei)s_sub[3]);
}

static void apply(const GfxState* st, int fill) {
    float sy = s_fb_h / 480.0f, iw = s_fb_w / s_wide_k, ix = (s_fb_w - iw) / 2, sx = iw / 640.0f;
    int i, wide_vp, wide_sc, tall, hud = fill & 2;
    Combiner c;
    Prog* p;
    float proj[16], vy, vh, scy, sch;
    if (s_last_valid && fill == s_last_fill && !memcmp(st, &s_last, sizeof *st)) return;
    fill &= 1;
    /* widescreen: a full-width viewport (the 3D view, and 2D drawn over all of it) spans the whole picture, with
     * its x squeezed so the 4:3 part keeps its size and more shows at the sides; smaller ones stay in the 4:3 part */
    wide_vp = s_wide_k > 1 && st->vp[0] <= 0 && st->vp[2] >= 640;
    wide_sc = s_wide_k > 1 && st->sc[0] <= 0 && st->sc[2] >= 640;
    memcpy(proj, st->mvp_proj, sizeof proj);
    vy = (float)st->vp[1];
    vh = (float)st->vp[3];
    scy = (float)st->sc[1];
    sch = (float)st->sc[3];
    tall = !s_sub_on && tall_view(st);
    if (tall) {   /* the view becomes lines 0-480: clip y' = a y + b w keeps each of its own lines where it was */
        float a = vh / 480.0f, b = 1 - (2 * vy + vh) / 480.0f;
        for (i = 0; i < 4; i++) proj[4 + i] = a * proj[4 + i] + b * proj[12 + i];
        if (st->sc[1] <= st->vp[1] + 1 && st->sc[1] + st->sc[3] >= st->vp[1] + st->vp[3] - 1) {
            scy = 0;
            sch = 480;
        }
        vy = 0;
        vh = 480;
    }
    if (hud) {   /* UI Scale: about the bottom middle of the screen (clip y = -1, x = 0) */
        float k = sub_scale();
        for (i = 0; i < 4; i++) {
            proj[i] *= k;
            proj[4 + i] = k * proj[4 + i] - (1 - k) * proj[12 + i];
        }
    }
    if (s_sub_on) {
        sub_view(st, proj);
    } else if (wide_vp) {
        glViewport(0, (GLint)((480 - vy - vh) * sy), s_fb_w, (GLsizei)(vh * sy + 0.5f));
        if (!fill)
            for (i = 0; i < 4; i++) proj[i] /= s_wide_k;
    } else
        glViewport((GLint)(ix + st->vp[0] * sx), (GLint)((480 - vy - vh) * sy), (GLsizei)(st->vp[2] * sx + 0.5f),
                   (GLsizei)(vh * sy + 0.5f));
    if (s_sub_on) {
        /* set by sub_view */
    } else if (hud) {   /* the scaled panels may reach past the game's own scissor */
        glScissor(0, 0, s_fb_w, s_fb_h);
    } else if (wide_sc)
        glScissor(0, (GLint)((480 - scy - sch) * sy), s_fb_w, (GLsizei)(sch * sy + 0.5f));
    else
        glScissor((GLint)(ix + st->sc[0] * sx), (GLint)((480 - scy - sch) * sy), (GLsizei)(st->sc[2] * sx + 0.5f),
                  (GLsizei)(sch * sy + 0.5f));
    if (st->cull == 0) glDisable(GL_CULL_FACE);
    else {
        glEnable(GL_CULL_FACE);
        glCullFace(st->cull == 1 ? GL_FRONT : st->cull == 2 ? GL_BACK : GL_FRONT_AND_BACK);
    }
    if (st->z_on) {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_NEVER + st->z_func);
        glDepthMask(st->z_upd ? GL_TRUE : GL_FALSE);
    } else {
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
    }
    if (st->bl_type == 1) {
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFunc(blend_factor(st->bl_src, 1), blend_factor(st->bl_dst, 0));
    } else if (st->bl_type == 3) {
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
        glBlendFunc(GL_ONE, GL_ONE);
    } else {
        glDisable(GL_BLEND);
    }
    glColorMask(st->color_upd ? GL_TRUE : GL_FALSE, st->color_upd ? GL_TRUE : GL_FALSE, st->color_upd ? GL_TRUE : GL_FALSE, GL_FALSE);
    combiner_of(&c, st);
    p = program_for(&c);
    use_program(p);
    set_values(p, &c, proj, st);
    s_last = *st;
    s_last_fill = fill | hud;
    s_last_valid = 1;
}

/* an untextured 2D draw that covers the whole screen (see apply) */
static int is_fill(const GfxVtx* v, int n, const GfxState* st, int used) {
    float lo = 1e9f, hi = -1e9f;
    int i;
    if (s_wide_k <= 1 || used || n > 6 || st->mvp_proj[15] == 0) return 0;
    for (i = 0; i < n; i++) {
        const float* m = st->mvp_pos;
        const float* p = st->mvp_proj;
        float e[4], x, w;
        int r;
        for (r = 0; r < 3; r++) e[r] = m[r * 4] * v[i].pos[0] + m[r * 4 + 1] * v[i].pos[1] + m[r * 4 + 2] * v[i].pos[2] + m[r * 4 + 3];
        e[3] = 1;
        x = p[0] * e[0] + p[1] * e[1] + p[2] * e[2] + p[3] * e[3];
        w = p[12] * e[0] + p[13] * e[1] + p[14] * e[2] + p[15] * e[3];
        if (w != 0) x /= w;
        if (x < lo) lo = x;
        if (x > hi) hi = x;
    }
    return lo <= -0.98f && hi >= 0.98f;
}

/* the status panels are drawn before the attack effects; with the 3D view now reaching under them (tall_view) the
 * effects would cover them, so in play the panel band's 2D draws wait and are drawn last (before any later 2D that
 * reaches the band, such as a fade, so 2D keeps its own order) */
typedef struct {
    int prim, n;
    size_t voff;
    GfxState st;
    GfxTex tex[GFX_MAPS];
} HudRec;
static HudRec* s_hud;
static int s_hud_n, s_hud_cap;
static GfxVtx* s_hud_v;
static size_t s_hud_nv, s_hud_vcap;
/* our own pictures: the game leaves out half a texel of its texture at each side, which must not cut ours */
static const GfxVtx* whole_picture(const GfxVtx* v, int n, const GfxTex* t, int c) {
    static GfxVtx out[6];
    int i;
    if (n != 6 || c > 1 || t->w < 2 || t->h < 2) return v;
    for (i = 0; i < 6; i++) {
        out[i] = v[i];
        out[i].tc[c][0] = (v[i].tc[c][0] - 0.5f) * t->w / (t->w - 1) + 0.5f;
        out[i].tc[c][1] = (v[i].tc[c][1] - 0.5f) * t->h / (t->h - 1) + 0.5f;
    }
    return out;
}

static void render_draw(int prim, const GfxVtx* v, int n, const GfxState* st, const GfxTex tex[GFX_MAPS]);

static int behind_cut(const GfxVtx* v, const GfxState* st) {
    float z = draw_depth(v, st);
    return st->z_func == 6 || st->z_func == 4 ? z < s_cut_z : z > s_cut_z;
}

/* Widescreen: loading pictures, maps and the other 4:3 screens leave the sides black. The sides fade to black as such a
 * screen comes and grow back outwards from its edges when the 3D view returns, by time, so alike at every frame rate.
 * The game never waits for it. A screen that comes at once leaves nothing to fade, so the sides of the last 3D frame are
 * kept and fade out beside it. */
#define SIDE_CLOSE 0.5f   /* seconds */
#define SIDE_OPEN 0.8f
static float s_side;       /* 0 open, 1 black */
static int s_side_grow;    /* it was black and grows back; else it fades */
static int s_side_kept;    /* s_side_tex holds the last 3D frame */
static int s_side_drawn;   /* done for this frame */
static double s_frame_dt;
static int s_recording;

static void sides_step(float want) {   /* once a frame */
    static double last;
    double now = host_seconds(), dt = !s_headless ? now - last : gfx_game_fps() == 30 ? 0.034 : s_frame_dt;
    last = now;
    float was = s_side;
    if (dt > 0.05) dt = 0.05;   /* a long load: no jump */
    if (want > 1) want = 1;
    if (s_side < want) {
        s_side += (float)dt / SIDE_CLOSE;
        if (s_side > want) s_side = want;
    } else if (s_side > want) {
        s_side -= (float)dt / SIDE_OPEN;
        if (s_side < want) s_side = want;
    }
    if (s_side != was && (was <= 0 || was >= 1 || s_side <= 0 || s_side >= 1))
        host_log("sides: %s at frame %d\n", was <= 0 ? "going black" : was >= 1 ? "growing back" : s_side <= 0 ? "open" : "black", host_frame_number() + 1);
    if (s_side >= 1) s_side_grow = 1;
    if (s_side <= 0) s_side_grow = 0;
}

static void sides_draw(void) {
    static int made;
    float want = pc_side_cover(), c;
    int flat = want > 1, live;
    if (s_side_drawn || s_recording) return;
    s_side_drawn = 1;
    sides_step(want);
    if (!flat) s_side_kept = 0;
    if (s_wide_k <= 1) { s_side_kept = flat; return; }
    live = !flat;
    if (flat && s_side < 1 && !s_side_kept) {   /* the frame that changes to a 4:3 screen still shows the 3D view: keep it */
        if (!s_side_tex) color_texture(&s_side_tex, 1, 1);
        if (s_samples) {
            glDisable(GL_SCISSOR_TEST);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, s_ms_fbo);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_fbo);
            glBlitFramebuffer(0, 0, s_fb_w, s_fb_h, 0, 0, s_fb_w, s_fb_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glEnable(GL_SCISSOR_TEST);
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s_fbo);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s_side_tex);
        glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 0, 0, s_fb_w, s_fb_h, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, s_draw_fbo);
        state_lost();
        live = 1;
    }
    if (flat) s_side_kept = 1;
    if (s_side <= 0 || (!live && s_side >= 1)) return;
    if (!made) made = make_side() ? 1 : -1;
    if (made < 0) return;
    c = s_side * s_side * (3 - 2 * s_side);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    if (live) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    else glBlendFunc(GL_ONE, GL_ONE);   /* onto the black, and players 5 to 8 may have columns there */
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, live ? s_white : s_side_tex);
    glViewport(0, 0, s_fb_w, s_fb_h);
    glUseProgram(s_side_prog);
    glUniform4f(u_side, c, (float)s_side_grow, live ? 0.0f : 1.0f, 1 / s_wide_k);
    {
        int w = (int)((s_fb_w - s_fb_w / s_wide_k) / 2 + 0.5f);
        glScissor(0, 0, w, s_fb_h);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glScissor(s_fb_w - w, 0, w, s_fb_h);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    glUseProgram(s_prog);
    state_lost();
}

static void hud_flush(void) {
    int i;
    float k = sub_scale();
    if (!s_hud_n) return;
    if (k * pc_cols_panels() > 1) sides_draw();   /* the row of panels reaches into the sides: it lies over the black */
    /* the effects drawn before them left depth in the panels' band (trails lie at the front) and would cut holes in
     * them: back to the frame's own clear depth there */
    glScissor(0, 0, s_fb_w, (GLsizei)((480 - HUD_TOP) * k * s_fb_h / 480.0f + 1));
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    state_lost();   /* apply() sets the scissor and depth mask again */
    s_hud_flushing = 1;
    for (i = 0; i < s_hud_n; i++) {
        if (s_cut && behind_cut(s_hud_v + s_hud[i].voff, &s_hud[i].st)) continue;
        render_draw(s_hud[i].prim, s_hud_v + s_hud[i].voff, s_hud[i].n, &s_hud[i].st, s_hud[i].tex);
    }
    s_hud_flushing = 0;
    s_hud_n = 0;
    s_hud_nv = 0;
}

/* returns 1 if the draw was kept for later */
static int hud_defer(int prim, const GfxVtx* v, int n, const GfxState* st, const GfxTex tex[GFX_MAPS]) {
    float top, bot;
    HudRec* d;
    if (s_hud_flushing || st->mvp_proj[15] == 0) return 0;   /* 3D: drawn now, under the panels */
    if (!s_hud_ok) {
        if (s_hud_n) hud_flush();
        return 0;
    }
    draw_lines(v, n, st, &top, &bot);
    if (bot < HUD_TOP) return 0;   /* 2D above the panels: its order with them does not matter */
    if (top < HUD_TOP || n > 64) {   /* 2D reaching into the band from above (a fade): the panels go first */
        int covers = (s_hud_n || s_hud_menu) && covers_hud(v, n, st);
        /* a letter of a hero's "1/250" (player.c show_crystals): kept in order with the panels, or the next hero's texts
         * would come after a flush and lie over what covers them */
        if (s_hud_n && covers && !s_hud_menu && !s_hud_covered && n <= 64 && bot - top <= 32) goto keep;
        if (s_hud_n && covers) hud_flush();
        if (s_hud_menu && covers && !s_hud_covered && bot - top > 150) {
            s_hud_covered = 1;
            s_hud_cover_z = draw_depth(v, st);
        }
        return 0;
    }
    if (s_hud_covered) return 0;   /* after the menu's scroll: drawn now, the depth test sorts them */
keep:
    if (s_hud_n == s_hud_cap) {
        s_hud_cap = s_hud_cap ? s_hud_cap * 2 : 256;
        s_hud = (HudRec*)realloc(s_hud, s_hud_cap * sizeof *s_hud);
    }
    while (s_hud_nv + n > s_hud_vcap) {
        s_hud_vcap = s_hud_vcap ? s_hud_vcap * 2 : 8192;
        s_hud_v = (GfxVtx*)realloc(s_hud_v, s_hud_vcap * sizeof *s_hud_v);
    }
    d = &s_hud[s_hud_n++];
    d->prim = prim;
    d->n = n;
    d->voff = s_hud_nv;
    d->st = *st;
    memcpy(d->tex, tex, sizeof d->tex);
    memcpy(s_hud_v + s_hud_nv, v, n * sizeof *v);
    s_hud_nv += n;
    return 1;
}

/* the two black bars the game puts at the top and bottom of a camera cut (player.c "black_bar", an 8x8 picture, lines
 * 0-60 and 380-480): the 3D view fills the whole screen here (tall_view), so in widescreen they would only be black
 * boxes over its 4:3 middle, and are left out. In 4:3 they stay, as on the console. */
static int is_cut_bar(const GfxVtx* v, int n, const GfxState* st, const GfxTex tex[GFX_MAPS]) {
    float top, bot, lo = 1e9f, hi = -1e9f;
    int i;
    if (s_wide_k <= 1 || n != 6 || st->mvp_proj[15] == 0 || st->nstages != 1 || st->order[0][1] >= GFX_MAPS) return 0;
    if (tex[st->order[0][1]].w != 8 || tex[st->order[0][1]].h != 8) return 0;
    for (i = 0; i < n; i++) {
        if (v[i].col[0] > 1 || v[i].col[1] > 1 || v[i].col[2] > 1 || v[i].col[3] != 255) return 0;
        if (v[i].pos[0] < lo) lo = v[i].pos[0];
        if (v[i].pos[0] > hi) hi = v[i].pos[0];
    }
    if (lo > -0.99f || hi < 0.99f) return 0;
    draw_lines(v, n, st, &top, &bot);
    if (bot >= 479 && top >= 360) {
        s_cut = 1;
        s_cut_z = draw_depth(v, st);
        return 1;
    }
    return top <= 1 && bot <= 120;
}

/* The game draws a letter from the middle of its first texel to the middle of its last, which cuts half a texel off a side
 * the letter touches: fine with the blocky original, but on a sharp copy the smooth outline is there ("10/15" lost its
 * top). So such a side moves out to the letter's true edge, and by LETTER_ROOM more unless another letter is behind it. */
#define LETTER_ROOM 0.75f
static int ink_line(const TexEntry* e, int x, int y, int dx, int dy, int n) {
    int m = 0;
    if (x < 0 || y < 0 || x + dx * (n - 1) >= e->w || y + dy * (n - 1) >= e->h) return -1;
    for (; n > 0; n--, x += dx, y += dy)
        if (e->ink[y * e->w + x] > m) m = e->ink[y * e->w + x];
    return m;
}
static const GfxVtx* letter_room(const GfxVtx* v, int n, const TexEntry* e, int c) {
    static GfxVtx out[6];
    float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f, au, av, bu, bv, det, gu[4];
    int i, k, x0, x1, y0, y1;
    if (n != 6) return v;
    for (i = 0; i < 6; i++) {
        float a = v[i].tc[c][0], b = v[i].tc[c][1];
        if (a < u0) u0 = a;
        if (a > u1) u1 = a;
        if (b < v0) v0 = b;
        if (b > v1) v1 = b;
    }
    x0 = (int)floorf(u0 * e->w + 0.05f); x1 = (int)ceilf(u1 * e->w - 0.05f);
    y0 = (int)floorf(v0 * e->h + 0.05f); y1 = (int)ceilf(v1 * e->h - 0.05f);
    if (x0 < 0 || y0 < 0 || x1 > e->w || y1 > e->h || x1 <= x0 || y1 <= y0) return v;
    for (i = 0; i < 6; i++)   /* only plain boxes */
        if ((v[i].tc[c][0] != u0 && v[i].tc[c][0] != u1) || (v[i].tc[c][1] != v0 && v[i].tc[c][1] != v1)) return v;
#define SIDE(edge, in, past) (ink_line in <= 64 ? 0 : (edge) + ((k = ink_line past) >= 0 && k < 16 ? LETTER_ROOM : 0))
    gu[0] = -SIDE(u0 * e->w - x0, (e, x0, y0, 0, 1, y1 - y0), (e, x0 - 1, y0, 0, 1, y1 - y0)) / e->w;
    gu[1] = SIDE(x1 - u1 * e->w, (e, x1 - 1, y0, 0, 1, y1 - y0), (e, x1, y0, 0, 1, y1 - y0)) / e->w;
    gu[2] = -SIDE(v0 * e->h - y0, (e, x0, y0, 1, 0, x1 - x0), (e, x0, y0 - 1, 1, 0, x1 - x0)) / e->h;
    gu[3] = SIDE(y1 - v1 * e->h, (e, x0, y1 - 1, 1, 0, x1 - x0), (e, x0, y1, 1, 0, x1 - x0)) / e->h;
#undef SIDE
    if (e->h <= 16) gu[0] = gu[1] = 0;   /* the health digits are set side by side with no space to spare */
    if (gu[0] == 0 && gu[1] == 0 && gu[2] == 0 && gu[3] == 0) return v;
    au = v[1].tc[c][0] - v[0].tc[c][0]; av = v[1].tc[c][1] - v[0].tc[c][1];
    bu = v[2].tc[c][0] - v[0].tc[c][0]; bv = v[2].tc[c][1] - v[0].tc[c][1];
    det = au * bv - av * bu;
    if (det == 0) return v;
    for (i = 0; i < 6; i++) {
        float du = v[i].tc[c][0] == u0 ? gu[0] : gu[1], dv = v[i].tc[c][1] == v0 ? gu[2] : gu[3];
        float s = (du * bv - dv * bu) / det, t = (dv * au - du * av) / det;
        out[i] = v[i];
        out[i].tc[c][0] += du;
        out[i].tc[c][1] += dv;
        for (k = 0; k < 3; k++) out[i].pos[k] += s * (v[1].pos[k] - v[0].pos[k]) + t * (v[2].pos[k] - v[0].pos[k]);
    }
    return out;
}

static void render_draw(int prim, const GfxVtx* v, int n, const GfxState* st, const GfxTex tex[GFX_MAPS]) {
    int i, used = 0, hud, letters;
    const TexEntry* page = NULL;
    GfxState soft;
    if (!s_sub_on) {
        if (is_cut_bar(v, n, st, tex)) return;
        if (hud_defer(prim, v, n, st, tex)) return;
    }
    for (i = 0; i < st->nstages; i++)
        if (st->order[i][1] < GFX_MAPS) used |= 1 << st->order[i][1];
    for (i = 0; i < GFX_MAPS; i++) {
        s_last_tex = NULL;
        use_texture(i, (used & (1 << i)) ? get_texture(&tex[i], i) : s_white);
        if (used == (1 << i)) page = s_last_tex;
    }
    use_unit(0);
    hud = s_sub_on ? 0 : is_fill(v, n, st, used) | (is_hud(v, n, st) ? 2 : 0);
    letters = page && page->ink && page->sharp == 1 && prim == GFX_TRIS && st->mvp_proj[15] != 0 && st->order[0][0] < 2;
    if (tex[0].prompt_player >= ICON_BASE && tex[0].prompt_player < ICON_BASE + ICON_MAX && prim == GFX_TRIS) v = whole_picture(v, n, &tex[0], st->order[0][0]);
    if (letters) v = letter_room(v, n, page, st->order[0][0]);
    /* a glow drawn behind the letters afterwards (hero stats) must reach under their soft edge: that edge leaves no depth */
    letters = letters && st->z_on && st->z_upd;
    if (letters) {
        soft = *st;
        soft.z_upd = 0;
    }
    apply(letters ? &soft : st, hud);
    glBufferData(GL_ARRAY_BUFFER, n * sizeof(GfxVtx), v, GL_STREAM_DRAW);
    glDrawArrays(prim == GFX_TRIS ? GL_TRIANGLES : prim == GFX_LINES ? GL_LINES : GL_POINTS, 0, n);
    if (letters) {   /* the solid part's depth: alpha >= 160 */
        soft = *st;
        soft.color_upd = 0;
        soft.ac[0] = 6; soft.ac[1] = 160; soft.ac[2] = 0; soft.ac[3] = 7; soft.ac[4] = 0;
        apply(&soft, hud);
        glDrawArrays(GL_TRIANGLES, 0, n);
    }
    s_draws++;
    s_verts += n;
    g_perf.batches++;
}

/* ---- frame rates above the game's own 30: the game still runs (and moves things) 30 times a second; each of its
 * frames is recorded, and the screen shows in-between pictures blended from the last two frames: each draw is
 * paired with the same draw (same textures, state and size) in the frame before, and its matrices and vertex
 * positions are blended. A draw with no pair, or one that jumped across the screen, is shown as it is. The picture
 * is one game frame (34 ms) behind. ---- */
typedef struct {
    int prim, n;
    unsigned key;
    size_t voff;
    GfxState st;
    GfxTex tex[GFX_MAPS];
} DrawRec;
typedef struct {
    DrawRec* d;
    int nd, cap;
    GfxVtx* v;
    size_t nv, vcap;
    unsigned char clear[4];
    unsigned clear_z;
} FrameRec;
static FrameRec s_fr[2];
static int s_cur, s_recording, s_have_prev;
static int* s_pair;
static int s_pair_cap;
static GfxVtx* s_tmpv;
static size_t s_tmpv_cap;

static unsigned draw_key(int prim, int n, const GfxState* st, const GfxTex* tex) {
    unsigned h = 2166136261u;
    int i;
#define MIX(x) (h = (h ^ (unsigned)(x)) * 16777619u)
    MIX(prim); MIX(n); MIX(st->nstages); MIX(st->bl_type); MIX(st->bl_src); MIX(st->bl_dst); MIX(st->z_on);
    MIX(st->mvp_proj[15] != 0);
    for (i = 0; i < GFX_MAPS; i++) { MIX((size_t)tex[i].data); MIX(tex[i].w); MIX(tex[i].prompt_player); }
    for (i = 0; i < st->nstages; i++) { MIX(st->order[i][1]); MIX(st->cin[i][0]); MIX(st->cin[i][3]); }
#undef MIX
    return h;
}

static void record_draw(int prim, const GfxVtx* v, int n, const GfxState* st, const GfxTex tex[GFX_MAPS]) {
    FrameRec* f = &s_fr[s_cur];
    DrawRec* d;
    if (f->nd == f->cap) {
        f->cap = f->cap ? f->cap * 2 : 1024;
        f->d = (DrawRec*)realloc(f->d, f->cap * sizeof *f->d);
    }
    if (f->nv + n > f->vcap) {
        while (f->nv + n > f->vcap) f->vcap = f->vcap ? f->vcap * 2 : 65536;
        f->v = (GfxVtx*)realloc(f->v, f->vcap * sizeof *f->v);
    }
    d = &f->d[f->nd++];
    d->prim = prim;
    d->n = n;
    d->st = *st;
    memcpy(d->tex, tex, sizeof d->tex);
    d->key = draw_key(prim, n, st, tex);
    d->voff = f->nv;
    memcpy(f->v + f->nv, v, n * sizeof *v);
    f->nv += n;
}

/* ---- the draws of the 3D view are gathered: a level's view is some thousand strips and particles, and every single call
 * costs the driver a few microseconds. Those with the same state and textures become one, and the corners of all go over at
 * once. The order stays as it is. Whatever else uses OpenGL (or changes a texture that is waiting) calls gfx_flush first. ---- */
#define BATCH_CORNERS 131072
#define BATCHES 4096
typedef struct { int first, n, st; GLuint tex[GFX_MAPS]; } Batch;     /* tex 0: that map isn't used */
static GfxVtx s_batch_v[BATCH_CORNERS];
static Batch s_batch[BATCHES];
static GfxState s_batch_st[BATCHES];
static int s_batch_nv, s_batch_n, s_batch_nst, s_batch_open;

void gfx_flush(void) {
    int i, k, n = s_batch_n;
    s_batch_open = 0;
    if (!n) return;
    s_batch_n = 0;                 /* first: nothing below may come back here */
    glBufferData(GL_ARRAY_BUFFER, s_batch_nv * sizeof(GfxVtx), s_batch_v, GL_STREAM_DRAW);
    for (i = 0; i < n; i++) {
        const Batch* b = &s_batch[i];
        for (k = 0; k < GFX_MAPS; k++)
            if (b->tex[k]) use_texture(k, b->tex[k]);
        apply(&s_batch_st[b->st], 0);
        glDrawArrays(GL_TRIANGLES, b->first, b->n);
    }
    use_unit(0);
    g_perf.batches += n;
    s_batch_nv = s_batch_nst = 0;
}

static int batch_draw(const GfxVtx* v, int n, const GfxState* st, const GfxTex tex[GFX_MAPS], int same) {
    Batch* b;
    if (!same || !s_batch_open) {
        GLuint t[GFX_MAPS] = {0};
        int i, used = 0;
        if (st->mvp_proj[14] != -1 || st->mvp_proj[15] != 0 || n > BATCH_CORNERS) return 0;    /* 2D: render_draw has a lot to look at */
        for (i = 0; i < st->nstages; i++)
            if ((unsigned)st->order[i][1] < GFX_MAPS) used |= 1 << st->order[i][1];
        if ((used & 1) && tex[0].prompt_player >= ICON_BASE) return 0;
        for (i = 0; i < GFX_MAPS; i++)
            if (used & 1 << i) t[i] = get_texture(&tex[i], i);      /* now: its data may be gone later */
        if (s_batch_n == BATCHES) gfx_flush();
        if (!s_batch_n || memcmp(&s_batch_st[s_batch_nst - 1], st, sizeof *st)) s_batch_st[s_batch_nst++] = *st;
        b = &s_batch[s_batch_n++];
        b->first = s_batch_nv;
        b->n = 0;
        b->st = s_batch_nst - 1;
        memcpy(b->tex, t, sizeof t);
        s_batch_open = 1;
    }
    if (s_batch_nv + n > BATCH_CORNERS) {      /* full: this one goes on in a new list */
        Batch now = s_batch[s_batch_n - 1];
        GfxState keep = *st;
        gfx_flush();
        s_batch_st[0] = keep;
        s_batch_nst = s_batch_n = 1;
        now.first = now.n = now.st = 0;
        s_batch[0] = now;
        s_batch_open = 1;
    }
    memcpy(s_batch_v + s_batch_nv, v, n * sizeof *v);
    s_batch_nv += n;
    s_batch[s_batch_n - 1].n += n;
    s_draws++;
    s_verts += n;
    return 1;
}

void gfx_draw(int prim, const GfxVtx* v, int n, const GfxState* st, const GfxTex tex[GFX_MAPS], int same) {
    if (!s_ok) return;
    if (prim != GFX_TRIS) same = 0;
    if (same && s_batch_open && !s_recording && s_batch_nv + n <= BATCH_CORNERS) {     /* one more for the open batch: most draws */
        g_perf.draws++;
        g_perf.corners += n;
        batch_draw(v, n, st, tex, 1);
        return;
    }
    int was = perf_in(PERF_GL);
    g_perf.draws++;
    g_perf.corners += n;
    if (s_recording) record_draw(prim, v, n, st, tex);
    else if (prim != GFX_TRIS || !batch_draw(v, n, st, tex, same)) {
        gfx_flush();
        render_draw(prim, v, n, st, tex);
    }
    perf_in(was);
}

/* where the draw's first vertex lands on screen (-1..1), to tell a small move from a jump */
static void draw_ndc(const DrawRec* d, const GfxVtx* v, float out[2]) {
    const float *m = d->st.mvp_pos, *p = d->st.mvp_proj;
    float e[4], x, y, w;
    int r;
    for (r = 0; r < 3; r++) e[r] = m[r * 4] * v->pos[0] + m[r * 4 + 1] * v->pos[1] + m[r * 4 + 2] * v->pos[2] + m[r * 4 + 3];
    e[3] = 1;
    x = p[0] * e[0] + p[1] * e[1] + p[2] * e[2] + p[3];
    y = p[4] * e[0] + p[5] * e[1] + p[6] * e[2] + p[7];
    w = p[12] * e[0] + p[13] * e[1] + p[14] * e[2] + p[15];
    if (w < 1e-4f && w > -1e-4f) w = 1e-4f;
    out[0] = x / w;
    out[1] = y / w;
}

/* pair each draw of frame b with the same draw in frame a (in order, looking a little ahead) */
static void pair_frames(const FrameRec* a, const FrameRec* b) {
    int i, j, c = 0;
    if (b->nd > s_pair_cap) {
        s_pair_cap = b->nd * 2;
        s_pair = (int*)realloc(s_pair, s_pair_cap * sizeof *s_pair);
    }
    for (i = 0; i < b->nd; i++) {
        s_pair[i] = -1;
        if (!s_have_prev) continue;
        for (j = c; j < a->nd && j < c + 48; j++) {
            if (a->d[j].key == b->d[i].key) {
                float pa[2], pb[2];
                draw_ndc(&a->d[j], a->v + a->d[j].voff, pa);
                draw_ndc(&b->d[i], b->v + b->d[i].voff, pb);
                if (fabsf(pa[0] - pb[0]) < 0.4f && fabsf(pa[1] - pb[1]) < 0.4f) s_pair[i] = j;
                c = j + 1;
                break;
            }
        }
    }
}

/* frame b drawn as it was t of the way from frame a (t = 1: b itself) */
static void render_blend(const FrameRec* a, const FrameRec* b, float t) {
    int i, k;
    glBindFramebuffer(GL_FRAMEBUFFER, s_draw_fbo);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClearColor(b->clear[0] / 255.f, b->clear[1] / 255.f, b->clear[2] / 255.f, 1);
    glClearDepth((b->clear_z & 0xFFFFFF) / 16777215.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
    state_lost();
    for (i = 0; i < b->nd; i++) {
        const DrawRec* db = &b->d[i];
        const GfxVtx* vb = b->v + db->voff;
        if (s_pair[i] < 0 || t >= 1) {
            render_draw(db->prim, vb, db->n, &db->st, db->tex);
        } else {
            const DrawRec* da = &a->d[s_pair[i]];
            const GfxVtx* va = a->v + da->voff;
            GfxState st = db->st;
            float u = 1 - t;
            for (k = 0; k < 16; k++) {
                st.mvp_pos[k] = da->st.mvp_pos[k] * u + db->st.mvp_pos[k] * t;
                st.mvp_proj[k] = da->st.mvp_proj[k] * u + db->st.mvp_proj[k] * t;
            }
            if (memcmp(va, vb, db->n * sizeof *vb)) {   /* moved by the CPU (particles, 2D): blend the positions */
                if ((size_t)db->n > s_tmpv_cap) {
                    s_tmpv_cap = db->n * 2;
                    s_tmpv = (GfxVtx*)realloc(s_tmpv, s_tmpv_cap * sizeof *s_tmpv);
                }
                for (k = 0; k < db->n; k++) {
                    s_tmpv[k] = vb[k];
                    s_tmpv[k].pos[0] = va[k].pos[0] * u + vb[k].pos[0] * t;
                    s_tmpv[k].pos[1] = va[k].pos[1] * u + vb[k].pos[1] * t;
                    s_tmpv[k].pos[2] = va[k].pos[2] * u + vb[k].pos[2] * t;
                }
                vb = s_tmpv;
            }
            render_draw(db->prim, vb, db->n, &st, db->tex);
        }
    }
}

/* ---- the end of a frame ---- */
/* the finished picture (after scaling and the colour settings), from the window's back buffer or the headless one */
static void write_bmp(const char* path, GLuint fbo, int x0, int y0, int w, int h) {
    int row = w * 3, pad = (4 - row % 4) % 4, size = (row + pad) * h, y;
    unsigned char hdr[54] = {'B', 'M'};
    unsigned char* px = (unsigned char*)malloc((size_t)w * h * 4);
    FILE* f = fopen(path, "wb");
    if (!f || !px) { if (f) fclose(f); free(px); return; }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glReadBuffer(fbo ? GL_COLOR_ATTACHMENT0 : GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(x0, y0, w, h, GL_BGR, GL_UNSIGNED_BYTE, px);
    *(unsigned*)(hdr + 2) = 54 + size;
    hdr[10] = 54; hdr[14] = 40;
    *(int*)(hdr + 18) = w; *(int*)(hdr + 22) = h;
    hdr[26] = 1; hdr[28] = 24;
    *(unsigned*)(hdr + 34) = size;
    fwrite(hdr, 1, 54, f);
    for (y = 0; y < h; y++) {   /* bottom-up, as BMP keeps it and GL reads it */
        static const unsigned char zero[4];
        fwrite(px + y * row, 1, row, f);
        fwrite(zero, 1, pad, f);
    }
    fclose(f);
    free(px);
}

static int shot_wanted(int frame) {
    const char* p = g_host.shots;
    while (*p) {
        char* end;
        long v = strtol(p, &end, 10);
        if (end == p) break;
        if (v == frame) return 1;
        p = (*end == ',' || *end == '+') ? end + 1 : end;
    }
    return 0;
}

/* ---- ShowFPS: the pictures really shown per second, small in the picture's upper right corner (upper left while the chat
 * window stands there). Drawn last over the finished picture, so it is as sharp at every render scale and no menu, movie or
 * loading picture covers it. ---- */
#define FPS_W 16   /* a sign's cell */
#define FPS_H 24
/* how far each of a cell's points is from the sign's edge (made from Inter Bold): 0 three points outside, F three inside */
static const char* const FPS_SIGNS[13] = {   /* 0-9, F, P, S */
    /* 0 */
    "0000122222210000001234555543210001346777776643101356899AA99865312568ABBAABBA8642468ACA9889ACA864"
    "579BA876678AB97568AC97533579CA8669BB86412468BB8679BA86311368AB9779CA85300358AC9779CA85300358AC97"
    "79CA85300358AC9779CA85300358AC9779BA86311368BB9768BB96422469BB8658AC9754457ACA85579BB976679BB974"
    "468ABA9889BBA86324689BBBBBB986421346789999876431013456777765421000123444444320000000112222100000",
    /* 1 */
    "00000012222210000000023444444200000124577777531000134679999863100135689BCCB8631002478AB99BB86310"
    "02479A979BB86310024798769BB86310024786569BB86310024654469BB86310013432469BB86310001111469BB86310"
    "000001469BB86310000001469BB86310000001469BB86310000001469BB86310000001469BB86310000001469BB86310"
    "000001469BB86310000001469BB863100000014699986310000001366666530000000023444432000000000111111000",
    /* 2 */
    "000012222221000000123455554321000235677777664310135789AAA99865313579ABBAABBA8642468AB98888ACA863"
    "579CA865578AB97458AA9743357AC97457777641257AC97445555432468AB96422222223579BA8530000023579BA8642"
    "000024579AA9753100024579AA9753100024679BA9753200124679BA9753211124679BA9754444434689BB9766666665"
    "579BDB999999998557ABBBBBBBBBBA855799999999999985466666666666666534444444444444431111111111111111",
    /* 3 */
    "0000122222210000001234555543210002346777777643101357899AA99875313579ABBAABBA8753468AB98888ACA864"
    "579BA865568AB97458888743357AC97456666543357AC97433333555678BA8640111468889A987530001469ABB876542"
    "000146999AA9876412224677779AB975444444444579CA86677776322469BB86689996444579BB8658ACA876678ACA86"
    "479ABA9889ACB9753579ABBBBBBA97532457889999887542023456777765432000123444444321000000112222110000",
    /* 4 */
    "000000012222221000000024444444310000013577777641000002479999964100002468ACCB964100013579BBCB9641"
    "0002468BA9AB9641001468AB97AB9641013579B977AB964102468AA867AB96411358AB9757AB96413579BA8557AB9641"
    "468AA86457AB9642579B975457AB964479BA877777AB977779CB999999BCA99779BBBBBBBBCDBBA77888888888AB9887"
    "5666666668AB96663333333358AB96431111111358999641000000025666664100000001344444200000000011111100",
    /* 5 */
    "0122222222222210134444444444444225777777777777532579999999999853358ACBBBBBBBA853358AB98888888853"
    "358AA86666666653368BA85444433331368BA75666654310469BA77899886531469B98ABBBBA8642479ABA9889ACA864"
    "47888866678AB975355566433579CA85344444212469BA85577776411469BA85589997533579CA85579CA866678AB974"
    "468ABA9889ABA8633578ABBBBBB986421356889999876431013456777765421000123444444320000000112222100000",
    /* 6 */
    "0000112222210000000234455544310000245677777653200246789AAA98754214679BBBBBBA97533579BB9889ABA864"
    "468AB976668ABA75579BA8544468888658AB97566666666568BB86788988753368BA879ABBBA975369BA899889ABA874"
    "69BBA976678ACA8569BCA7543569BB8668BB97421368AB9668AB97421368AB9657AC97543469BB86469BB976668ACA75"
    "3579BA9889ABA86424689ABBBBBA87530246789999886531012456677765431000023344444321000000012222110000",
    /* 7 */
    "122222222222222134444444444444434777777777777775579999999999997557ABBBBBBBBCCA7557888888888ACA75"
    "46666666668AB97423333333579BA8530111111468AB97420000003579BA8531000001468AB97420000003579BA85310"
    "00002468AB97420000003579CA8531000002468AB97420000003579CA8531000002468AB97420000013579CA85310000"
    "02468AB96420000013579BA8531000001468999642000000146666653100000002444443200000000011111100000000",
    /* 8 */
    "0000122222210000001234555543210002356777777653201357899AA99875313579ABAAAABA9753468AB987789BA864"
    "479CA865568AC97457ACA753357ACA75479BA753357AB974468AA876678BA86435789A9889AA8753245679BAAB976542"
    "35789A9999A98753579BA977779AA97568AB97544579BA8669BB86422468BB9669BB96433469BB9668AC9865568ACA86"
    "579BB988889BB9754679ABAAABBA97642457899999987542023566777765432000123444444321000000112222110000",
    /* 9 */
    "000012222221000000134455554321000235677777654310245789AAA98864313579ABAAABB98642479BB98889ABA853"
    "58AC9865578AB97468BB86433579CA7569BA85312469BA8669BA86312479BB8668BB9754468ACB9657ACA8767899BB96"
    "468ACA999A98AB9635789ABAA878BB86445678887668BA86566666665479BA8568999754468AB974579BA876689BA863"
    "468ACA999ABA97523578ABBBBBA975311356899999875320013456777665320000123444443210000000112222100000",
    /* F */
    "0122222222222221244444444444444335777777777777743589999999999975358ACBBBBBBBBA75358AC98888888875"
    "358AB96666666664358AB96433333332358AB96411111110358AB96444444431358AB96666666652358AC99999999853"
    "358ADCBBBBBBA853358AC99999999853358AB96666666652358AB96444444431358AB96411111110358AB96410000000"
    "358AB96410000000358AB964100000003589996410000000356666641000000023444442000000000111111000000000",
    /* P */
    "122222222211000034444444444321005777777777665320589999999998764258ACBBBBBBBA976358ACA88889ABB975"
    "58AC9766678ACA8658AC97434579BB9658AC97421368BB9758AC97421368BB9758AC97444579BB9658AC9766678ACA86"
    "58ACA99999ACA97458ACCBBBBBBA975358ACA9999988754258AC97666665432058AC97444443210058AC974211110000"
    "58AC97420000000058AB9742000000005899974200000000566666420000000034444431000000001111110000000000",
    /* S */
    "0000122222210000001234555544320002356777777654202457899AAA9876423579ABBBABBA9864469BBA98889BB975"
    "57ACA8666679BA8658AC97433468998658AC97543356666557ACA97765544443468ACBA98876543135789ABBBA988653"
    "23567899ABCB986433345667889BBA86555554455679BB96788885323458AC9769AA86444468AB9768AB98766789BB86"
    "579BBA9889ABB9754679ABBBBBBA98642467899999987642023566777766542100123444444331000000112222210000",
};
static const char* FPS_VS =
    "#version 330 core\n"
    "uniform vec4 uAt;\n"     /* lower left corner and size, in clip space */
    "uniform vec4 uSign;\n"   /* which one; 1: the dark edge around it */
    "out vec2 vUv;\n"
    "void main() {\n"
    "  vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1);\n"
    "  vUv = vec2((uSign.x + q.x) / 13.0, 1.0 - q.y);\n"
    "  gl_Position = vec4(uAt.xy + q * uAt.zw, 0.0, 1.0);\n"
    "}\n";
static const char* FPS_FS =
    "#version 330 core\n"
    "in vec2 vUv;\n"
    "out vec4 oCol;\n"
    "uniform sampler2D uPic;\n"
    "uniform vec4 uSign;\n"
    "void main() {\n"
    "  float d = texture(uPic, vUv).r, aa = clamp(fwidth(d), 0.02, 0.4) * 0.7;\n"
    "  if (uSign.y > 0.5) oCol = vec4(0.0, 0.0, 0.0, 0.75 * smoothstep(0.05, 0.5, d));\n"
    "  else oCol = vec4(1.0, 0.95, 0.8, 0.9 * smoothstep(0.5 - aa, 0.5 + aa, d));\n"
    "}\n";
static GLuint s_fps_prog, s_fps_tex;
static GLint u_fps_at, u_fps_sign;

static int make_fps(void) {
    static unsigned char px[FPS_H][13 * FPS_W][4];
    GLint ok = 0;
    int s, i, k;
    s_fps_prog = glCreateProgram();
    glAttachShader(s_fps_prog, compile(GL_VERTEX_SHADER, FPS_VS));
    glAttachShader(s_fps_prog, compile(GL_FRAGMENT_SHADER, FPS_FS));
    glLinkProgram(s_fps_prog);
    glGetProgramiv(s_fps_prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        host_log("gfx: the shader for the frame rate did not link\n");
        return 0;
    }
    u_fps_at = glGetUniformLocation(s_fps_prog, "uAt");   /* uPic stays 0: the first texture unit */
    u_fps_sign = glGetUniformLocation(s_fps_prog, "uSign");
    for (s = 0; s < 13; s++)
        for (i = 0; i < FPS_W * FPS_H; i++) {
            int c = FPS_SIGNS[s][i], v = (c <= '9' ? c - '0' : c - 'A' + 10) * 17;
            for (k = 0; k < 4; k++) px[i / FPS_W][s * FPS_W + i % FPS_W][k] = (unsigned char)v;
        }
    glGenTextures(1, &s_fps_tex);
    glBindTexture(GL_TEXTURE_2D, s_fps_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 13 * FPS_W, FPS_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return 1;
}

/* the frames shown per second, twice a second anew; -1: not known yet */
static int fps_count(void) {
    static double t0, last;
    static int n, fps = -1;
    double t = host_seconds();
    if (!g_gfx.show_fps || last == 0 || t - last > 1.0) {   /* just switched on, or a long load: that is no frame rate */
        t0 = t;
        n = 0;
        if (!g_gfx.show_fps) fps = -1;
    } else if (n++, t - t0 >= 0.5) {
        fps = (int)(n / (t - t0) + 0.5);
        if (fps > 9999) fps = 9999;
        t0 = t;
        n = 0;
    }
    last = g_gfx.show_fps ? t : 0;
    return fps;
}

/* into the picture at ox, oy (from the bottom), w x h pixels of the target */
static void draw_fps(GLuint target, int ox, int oy, int w, int h) {
    static int made;
    int fps = fps_count(), sign[8], n = 0, digits, i, pass;
    float high = h / 45.0f, wide, x, y, total;
    char num[8];
    if (fps < 0 || pc_tryout()) return;
    if (!made) made = make_fps() ? 1 : -1;
    if (made < 0) return;
    if (high < 14) high = 14;   /* readable in a small window too */
    wide = high * FPS_W / FPS_H;
    snprintf(num, sizeof num, "%d", fps);
    for (digits = 0; num[digits]; digits++) sign[n++] = num[digits] - '0';
    for (i = 10; i < 13; i++) sign[n++] = i;
    total = wide * (digits + 0.25f + 3 * 0.7f);
    x = chat_right_corner(w > 0 ? total / w : 0, high * 1.5f / h) ? high * 0.4f : w - high * 0.4f - total;
    y = h - high * 1.4f;
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glViewport(ox, oy, w, h);
    glUseProgram(s_fps_prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_fps_tex);
    for (pass = 0; pass < 2; pass++) {   /* the dark edges first, so none lies over the sign beside it */
        float at = x;
        for (i = 0; i < n; i++) {
            float k = i < digits ? 1 : 0.7f;   /* the letters smaller, on the same line: a sign stands 3 of 24 above its cell's bottom */
            if (i == digits) at += wide * 0.25f;
            glUniform4f(u_fps_at, at * 2 / w - 1, (y + high * (1 - k) * 3 / FPS_H) * 2 / h - 1, wide * k * 2 / w, high * k * 2 / h);
            glUniform4f(u_fps_sign, (float)sign[i], pass ? 0.0f : 1.0f, 0, 0);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            at += wide * k;
        }
    }
    glDisable(GL_BLEND);
    glUseProgram(s_prog);
    state_lost();
}

/* the frame buffer to the screen: MSAA resolve, scaling and colour (post_pass), the shot, the swap */
/* the hero on the bind screen (heroview.c) */
int g_view_w = 1280, g_view_h = 960;
static int s_view_size[2];
static GLuint s_view_fbo[2], s_view_color[2], s_view_depth;   /* 0: drawn into, 1: upside down for that, the finished picture */
/* how long the graphics chip works on a frame, for perf.c: asked for a few frames later, so that nothing waits */
#define CLOCKS 5
static GLuint s_clock[CLOCKS];
static int s_clock_at, s_clock_on, s_clock_busy[CLOCKS], s_clock_ok;
static PFNGLBEGINQUERYPROC p_begin_query;
static PFNGLENDQUERYPROC p_end_query;
static PFNGLGETQUERYOBJECTUIVPROC p_query_ready;
static PFNGLGETQUERYOBJECTUI64VPROC p_query_time;
static void clock_start(void) {
    if (!s_clock_ok) {
        PFNGLGENQUERIESPROC gen = (PFNGLGENQUERIESPROC)wglGetProcAddress("glGenQueries");
        p_begin_query = (PFNGLBEGINQUERYPROC)wglGetProcAddress("glBeginQuery");
        p_end_query = (PFNGLENDQUERYPROC)wglGetProcAddress("glEndQuery");
        p_query_ready = (PFNGLGETQUERYOBJECTUIVPROC)wglGetProcAddress("glGetQueryObjectuiv");
        p_query_time = (PFNGLGETQUERYOBJECTUI64VPROC)wglGetProcAddress("glGetQueryObjectui64v");
        s_clock_ok = gen && p_begin_query && p_end_query && p_query_ready && p_query_time ? 1 : -1;
        if (s_clock_ok > 0) gen(CLOCKS, s_clock);
    }
    if (s_clock_ok < 0 || s_clock_on) return;
    if (s_clock_busy[s_clock_at]) {
        GLuint ready = 0;
        GLuint64 ns = 0;
        p_query_ready(s_clock[s_clock_at], GL_QUERY_RESULT_AVAILABLE, &ready);
        if (!ready) return;
        p_query_time(s_clock[s_clock_at], GL_QUERY_RESULT, &ns);
        s_clock_busy[s_clock_at] = 0;
        perf_gpu(ns * 1e-9);
    }
    p_begin_query(GL_TIME_ELAPSED, s_clock[s_clock_at]);
    s_clock_on = 1;
}
static void clock_stop(void) {
    if (!s_clock_on) return;
    p_end_query(GL_TIME_ELAPSED);
    s_clock_busy[s_clock_at] = 1;
    s_clock_at = (s_clock_at + 1) % CLOCKS;
    s_clock_on = 0;
}

static void show_frame(int frame, const char* suffix) {
    GLuint out = s_headless ? s_out_fbo : 0;
    int ox = s_headless ? 0 : s_pic_x, oy = s_headless ? 0 : s_win_h - s_pic_y - s_pic_h;
    glDisable(GL_SCISSOR_TEST);
    if (s_samples) {   /* MSAA: resolve into the plain frame buffer */
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s_ms_fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_fbo);
        glBlitFramebuffer(0, 0, s_fb_w, s_fb_h, 0, 0, s_fb_w, s_fb_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    if (!s_headless) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glClearColor(0, 0, 0, 1);
        glViewport(0, 0, s_win_w, s_win_h);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    post_pass(out, ox, oy, s_pic_w, s_pic_h);
    draw_fps(out, ox, oy, s_pic_w, s_pic_h);
    if (frame >= 0 && g_host.shots[0] && shot_wanted(frame)) {
        char path[MAX_PATH], *p;
        GetModuleFileNameA(NULL, path, sizeof path);
        p = strrchr(path, '\\');
        snprintf(p ? p + 1 : path, sizeof path - (p ? (p + 1 - path) : 0), "shot_%05d%s.bmp", frame, suffix);
        write_bmp(path, out, ox, oy, s_pic_w, s_pic_h);
        host_log("frame %d%s: picture saved (%d draws, %d vertices)\n", frame, suffix, s_draws, s_verts);
    }
    if (pc_tryout() && s_pic_w == TRY_W && s_pic_h == TRY_H) {
        static unsigned px[TRY_W * TRY_H];
        if (s_icon_tex[ICON_HERO]) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, out);
            glReadBuffer(GL_COLOR_ATTACHMENT0);
            glPixelStorei(GL_PACK_ALIGNMENT, 4);
            glReadPixels(0, 0, TRY_W, TRY_H, GL_BGRA, GL_UNSIGNED_BYTE, px);
            tryout_picture(px);
        }
    }
    s_draws = s_verts = 0;
    if (!s_headless) {
        int x, y, w, h, fw, fh;
        int was;
        clock_stop();
        was = perf_in(PERF_SHOW);
        SwapBuffers(s_dc);
        perf_in(was);
        /* the window changed size: a frame buffer to match */
        pic_rect(&x, &y, &w, &h);
        fb_size(w, h, &fw, &fh);
        if (fw != s_fb_w || fh != s_fb_h) make_fb();
        else { s_pic_x = x; s_pic_y = y; s_pic_w = w; s_pic_h = h; }
    }
}

static void clear_for_next(const unsigned char clear_rgba[4], unsigned clear_z) {
    /* the copy to the screen clears the frame buffer, as the GameCube's copy does */
    glBindFramebuffer(GL_FRAMEBUFFER, s_draw_fbo);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClearColor(clear_rgba[0] / 255.f, clear_rgba[1] / 255.f, clear_rgba[2] / 255.f, 1);
    glClearDepth((clear_z & 0xFFFFFF) / 16777215.0);
    clock_stop();
    clock_start();
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
    state_lost();
}

static double s_loop_end, s_work = 0.006;   /* when the blending loop gave the game back its turn; how long the game's turn takes */
static double s_next_game = 0;              /* when the game's next frame should be shown */
int gfx_paces_frames(void) { return s_recording && !s_headless; }

static int interp_wanted(void) {   /* blended frames: only the -interp test */
    return s_headless && g_host.interp_test;
}

/* real frames: the game runs this many frames a second (30 = the GameCube's own 34 ms) */
int gfx_game_fps(void) {   /* the FrameRate setting: 30 (GameCube timing), 60-1000, 0 = unlimited */
    return g_gfx.frame_rate;
}

/* ---- Party Cameras' windows (party.h) ---- */
void gx_pc_end_frame(void);   /* gx.c: finishes the open draw */

static float sub_scale(void) {   /* the status panels' size: UI Scale, but never wider than the picture */
    float k = g_gfx.ui_scale / 100.0f, most = s_wide_k / pc_cols_panels();
    return k > most ? most : k;
}

float gfx_panel_scale(void) { return sub_scale(); }

static void sub_rect(int right, float at, float width, float open, float r[4]) {
    float k = sub_scale(), one = s_fb_w / s_wide_k / 4 * k, cx;
    float w = one * width, h = w * 0.75f, bottom = (480 - SUB_BOTTOM + pc_items_lift()) * k * s_fb_h / 480.0f, m = s_fb_h / 120.0f;
    if (bottom + h > s_fb_h - m) bottom = s_fb_h - m - h > 0 ? s_fb_h - m - h : 0;
    cx = m + at * one + w / 2;
    if (right) cx = s_fb_w - cx;
    w *= open;
    h *= open;
    r[0] = (float)(int)(cx - w / 2);
    r[1] = (float)(int)bottom;
    r[2] = (float)(int)w;
    r[3] = (float)(int)h;
}

int gfx_subview_begin(int right, float at, float width, float open, float lines) {
    if (!s_ok || s_recording) return 0;
    gx_pc_end_frame();
    sub_rect(right, at, width, open, s_sub);
    if (s_sub[2] < 8 || s_sub[3] < 8) return 0;
    s_sub_lines = lines < 160 ? 160 : lines > 480 ? 480 : lines;
    s_sub_on = 1;
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_SCISSOR_TEST);
    glScissor((GLint)s_sub[0], (GLint)s_sub[1], (GLsizei)s_sub[2], (GLsizei)s_sub[3]);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);   /* the frame's own clear depth is still set */
    state_lost();
    return 1;
}

/* a picture of its own for one item, drawn as in a window of Party Cameras (itemicon.c) */
int gfx_icon_begin(int white) {
    if (!s_ok || s_recording) return 0;
    gx_pc_end_frame();
    s_look++;    /* these pictures are kept: from the data as it is now */
    if (!s_icon_fbo) {
        glGenFramebuffers(1, &s_icon_fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, s_icon_fbo);
        color_texture(&s_icon_color, ICON_PX, ICON_PX);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_icon_color, 0);
        glGenRenderbuffers(1, &s_icon_depth);
        glBindRenderbuffer(GL_RENDERBUFFER, s_icon_depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, ICON_PX, ICON_PX);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, s_icon_depth);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, s_icon_fbo);
    s_sub[0] = s_sub[1] = 0;
    s_sub[2] = s_sub[3] = ICON_PX;
    s_sub_lines = 480;
    s_sub_on = 1;
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClearColor(white, white, white, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
    state_lost();
    return 1;
}
void gfx_icon_end(unsigned char* rgba) {
    gx_pc_end_frame();
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, ICON_PX, ICON_PX, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glBindFramebuffer(GL_FRAMEBUFFER, s_draw_fbo);
    s_sub_on = 0;
    state_lost();
}

/* the hero on the bind screen: the same, and it stays on the graphics card */
int gfx_view_begin(int back) {
    int i;
    if (!s_ok || s_recording || back < 0 || back >= ICON_MAX || !s_icon_tex[back]) return 0;
    gx_pc_end_frame();
    glActiveTexture(GL_TEXTURE0);
    if (s_view_fbo[0] && (s_view_size[0] != g_view_w || s_view_size[1] != g_view_h)) {   /* another page shows it, in another shape */
        glDeleteFramebuffers(2, s_view_fbo);
        glDeleteRenderbuffers(1, &s_view_depth);
        glDeleteTextures(2, s_view_color);
        s_view_fbo[0] = s_icon_tex[ICON_HERO] = 0;
    }
    if (!s_view_fbo[0]) {
        s_view_size[0] = g_view_w;
        s_view_size[1] = g_view_h;
        glGenFramebuffers(2, s_view_fbo);
        glGenRenderbuffers(1, &s_view_depth);
        glBindRenderbuffer(GL_RENDERBUFFER, s_view_depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, g_view_w, g_view_h);
        for (i = 0; i < 2; i++) {
            glBindFramebuffer(GL_FRAMEBUFFER, s_view_fbo[i]);
            color_texture(&s_view_color[i], g_view_w, g_view_h);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_view_color[i], 0);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, s_view_fbo[0]);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, s_view_depth);
    }
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glBindFramebuffer(GL_FRAMEBUFFER, s_view_fbo[1]);   /* the room goes in through the second one */
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_icon_tex[back], 0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, s_view_fbo[1]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_view_fbo[0]);
    glBlitFramebuffer(0, 0, s_icon_w[back], s_icon_h[back], 0, g_view_h, g_view_w, 0, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, s_view_fbo[1]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_view_color[1], 0);
    glBindFramebuffer(GL_FRAMEBUFFER, s_view_fbo[0]);
    glClear(GL_DEPTH_BUFFER_BIT);   /* the frame's own clear depth is still set */
    s_sub[0] = s_sub[1] = 0;
    s_sub[2] = g_view_w;
    s_sub[3] = g_view_h;
    s_sub_lines = 480;
    s_sub_on = 1;
    glEnable(GL_SCISSOR_TEST);
    state_lost();
    return 1;
}
void gfx_view_end(int which) {
    gx_pc_end_frame();
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, s_view_fbo[0]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_view_fbo[1]);
    glBlitFramebuffer(0, 0, g_view_w, g_view_h, 0, g_view_h, g_view_w, 0, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    s_icon_tex[which] = s_view_color[1];
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_view_color[1]);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, s_draw_fbo);
    glEnable(GL_SCISSOR_TEST);
    s_sub_on = 0;
    state_lost();
}

/* closes the window with a frame in the hero's color, dark on the outside */
void gfx_subview_end(const unsigned char* rgb) {
    int b = s_fb_h / 240 > 1 ? s_fb_h / 240 : 1, pass;
    gx_pc_end_frame();
    s_sub_on = 0;
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    for (pass = 0; pass < 2; pass++) {
        int o = pass ? 0 : b, x = (int)s_sub[0] - o, y = (int)s_sub[1] - o, w = (int)s_sub[2] + 2 * o, h = (int)s_sub[3] + 2 * o;
        float c = pass ? 1 / 255.f : 0;
        glClearColor(rgb[0] * c, rgb[1] * c, rgb[2] * c, 1);
        glScissor(x, y, w, b); glClear(GL_COLOR_BUFFER_BIT);
        glScissor(x, y + h - b, w, b); glClear(GL_COLOR_BUFFER_BIT);
        glScissor(x, y, b, h); glClear(GL_COLOR_BUFFER_BIT);
        glScissor(x + w - b, y, b, h); glClear(GL_COLOR_BUFFER_BIT);
    }
    state_lost();
}

void gfx_subview_center(int right, float at, float width, float* x, float* y) {
    float r[4], iw = s_fb_w / s_wide_k;
    sub_rect(right, at, width, 1, r);
    *x = (r[0] + r[2] / 2 - (s_fb_w - iw) / 2) * 512 / iw;
    *y = (s_fb_h - r[1] - r[3] / 2) * 384 / s_fb_h;
}

void gfx_marker(float x, float y, float dx, float dy, const unsigned char* rgb, float alpha, float size) {
    static int made;
    float r = s_fb_h / 20.0f * size, len = __builtin_sqrtf(dx * dx + dy * dy);
    if (!s_ok || s_recording || len <= 0) return;
    if (!made) made = make_mark() ? 1 : -1;
    if (made < 0) return;
    gx_pc_end_frame();
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glViewport(0, 0, s_fb_w, s_fb_h);
    glUseProgram(s_mark);
    glUniform4f(u_mark_at, x, y, 2 * r / s_fb_w, 2 * r / s_fb_h);
    glUniform4f(u_mark_dir, dx / len, dy / len, 0, alpha);
    glUniform4f(u_mark_rgb, rgb[0] / 255.f, rgb[1] / 255.f, rgb[2] / 255.f, 1);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glUseProgram(s_prog);
    state_lost();
}
float gfx_aspect(void) { return s_fb_h > 0 ? (float)s_fb_w / s_fb_h : 4.0f / 3; }

static double s_frame_dt = 1.0 / 60;

/* seconds the frame that just ended took (frame start to frame start); headless runs use the set rate so they
   are repeatable (unlimited counts as 240) */
double gfx_frame_dt(void) {
    return s_frame_dt;
}

/* MBEndFrame's wait for the next frame (instead of its 34 ms one, when above 30) */
void gfx_frame_wait(void) {
    static double next, last;
    int fps = gfx_game_fps();
    double now = host_seconds(), interval = fps > 0 ? 1.0 / fps : 0.0;
    if (s_headless && !pc_tryout()) {   /* (the launcher's small window runs in real time, also where the graphics are too slow for its rate) */
        s_frame_dt = fps > 0 ? interval : 1.0 / 240;
        if (!g_host.pace) return;
    }
    if (interval > 0) {
        if (next == 0 || now - next > 0.1) next = now;   /* start, or after a long load */
        while (now < next) {
            if (next - now > 0.002) Sleep(1);
            now = host_seconds();
        }
        next += interval;
    }
    if (!s_headless || pc_tryout()) {
        double dt = last > 0 ? now - last : interval;
        /* a paced frame that ran on time counts exactly one interval (no jitter in the game's clock) */
        if (interval > 0 && dt > interval * 0.9 && dt < interval * 1.1) dt = interval;
        s_frame_dt = dt < 0.0005 ? 0.0005 : dt;
    }
    last = now;
}

void gfx_present(const unsigned char clear_rgba[4], unsigned clear_z, int frame) {
    FrameRec *A, *B;
    double now, start, interval;
    int shown = 0;
    gfx_pump();
    if (!s_ok) return;
    s_look++;
    s_made_now = 0;
    sides_draw();
    if (s_hud_n) hud_flush();
    s_side_drawn = 0;
    if (s_hud_ok > 0) s_hud_ok--;   /* the game marks each play frame again */
    if (s_hud_menu > 0) s_hud_menu--;
    s_hud_covered = 0;
    s_cut = 0;
    if (!s_recording) {
        show_frame(frame, "");
        clear_for_next(clear_rgba, clear_z);
        if (interp_wanted()) {   /* from the next frame on: record */
            s_recording = 1;
            s_have_prev = 0;
            s_fr[s_cur].nd = 0;
            s_fr[s_cur].nv = 0;
            memcpy(s_fr[s_cur].clear, clear_rgba, 4);
            s_fr[s_cur].clear_z = clear_z;
            s_next_game = 0;
        }
        return;
    }
    B = &s_fr[s_cur];
    A = &s_fr[!s_cur];
    pair_frames(A, B);
    now = host_seconds();
    if (s_loop_end > 0) {   /* the game's turn: logic and drawing */
        double w = now - s_loop_end;
        if (w > 0 && w < 0.05) s_work = s_work * 0.8 + w * 0.2;
    }
    if (s_next_game == 0 || now - s_next_game > 0.1) s_next_game = now;   /* start, or after a long load */
    start = s_next_game;
    s_next_game += 0.034;   /* the game's own frame time (MBEndFrame: 34 ms) */
    if (s_headless) {   /* -interp test: a halfway picture, then the frame itself */
        render_blend(A, B, 0.5f);
        show_frame(frame, "_half");
        render_blend(A, B, 1);
        show_frame(frame, "");
    } else {
        interval = g_gfx.frame_rate > 0 ? 1.0 / g_gfx.frame_rate : 0;
        for (;;) {
            double t = (host_seconds() - start) / 0.034, next;
            render_blend(A, B, t < 0 ? 0 : t > 1 ? 1 : (float)t);
            show_frame(shown == 0 ? frame : -1, "");
            shown++;
            gfx_pump();
            next = host_seconds() + interval;
            if (next > s_next_game - s_work - 0.001) break;
            while (host_seconds() < next) {
                if (next - host_seconds() > 0.002) Sleep(1);
            }
        }
        while (host_seconds() < s_next_game - s_work - 0.001) {   /* the game's next frame starts on time */
            if (s_next_game - s_work - host_seconds() > 0.002) Sleep(1);
        }
    }
    s_loop_end = host_seconds();
    /* frame b becomes the one before; record the next */
    s_have_prev = 1;
    s_cur = !s_cur;
    s_fr[s_cur].nd = 0;
    s_fr[s_cur].nv = 0;
    memcpy(s_fr[s_cur].clear, clear_rgba, 4);
    s_fr[s_cur].clear_z = clear_z;
    if (!interp_wanted()) {   /* switched back to 30: draw straight away again */
        s_recording = 0;
        s_loop_end = 0;
        clear_for_next(clear_rgba, clear_z);
    }
}

void gfx_kick(void) {
    int was;
    if (!s_ok || s_recording) return;
    was = perf_in(PERF_GL);
    gx_pc_end_frame();
    glFlush();
    perf_in(was);
}

/* the in-game graphics page changed g_gfx: put it into effect and keep it */
static void pointer_refresh(void);
void gfx_settings_apply(void) {
    GfxSettings old = s_applied;
    gfx_flush();
    gfx_settings_clamp(&g_gfx);
    s_applied = g_gfx;
    if (!s_ok) return;
    if (!s_headless) {
        if (g_gfx.display_mode != old.display_mode || (g_gfx.display_mode == 1 && g_gfx.monitor != old.monitor)) {
            if (s_fullscreen && g_gfx.display_mode == 1) set_fullscreen_on(0, 1);   /* other monitor: out, then in */
            set_fullscreen_on(g_gfx.display_mode == 1, 1);
        }
        if (!s_fullscreen && (g_gfx.win_w != old.win_w || g_gfx.win_h != old.win_h || g_gfx.monitor != old.monitor))
            place_window(1);
        if (s_si && g_gfx.vsync != old.vsync) s_si(g_gfx.vsync);
    }
    if (g_gfx.tex_filter != old.tex_filter || g_gfx.aniso != old.aniso) s_fgen++;
    if (g_gfx.sharp_text != old.sharp_text || (g_gfx.tex_filter == 2) != (old.tex_filter == 2)) s_gen++;   /* upload again */
    if (g_gfx.render_scale != old.render_scale || g_gfx.msaa != old.msaa || g_gfx.scale_mode != old.scale_mode ||
        g_gfx.widescreen != old.widescreen) {
        RECT r;
        GetClientRect(s_wnd, &r);
        if (!s_headless && r.right && r.bottom) { s_win_w = r.right; s_win_h = r.bottom; }
        make_fb();
    }
    if (g_gfx.cursor != old.cursor) pointer_refresh();
    gfx_settings_save();
    host_log("gfx settings applied\n");
}

int gfx_wheel_total(void) { return s_wheel_total; }
void gfx_mouse(GfxMouse* m) {
    m->x = s_mouse_x;
    m->y = s_mouse_y;
    m->moves = s_mouse_moves;
    m->wheel = s_mouse_wheel;
    s_mouse_wheel = 0;
}
/* show, hide or recolour the pointer now if it is over the game, not only at the next move */
static void pointer_refresh(void) {
    POINT pt;
    RECT rc;
    if (g_host.headless) { /* no window: build it and say what it is, for tests */
        static const char* const names[9] = {"steel", "yellow", "blue", "red", "green", "teal", "purple", "orange", "white"};
        ICONINFO ii;
        BITMAP bm;
        HCURSOR c = prompt_cursor(g_gfx.cursor, s_cursor_colour, pointer_px());
        memset(&bm, 0, sizeof bm);
        if (c && GetIconInfo(c, &ii)) {
            GetObject(ii.hbmColor, sizeof bm, &bm);
            DeleteObject(ii.hbmColor);
            DeleteObject(ii.hbmMask);
            host_log("pointer: %s, style %d, %ldx%ld, points at %lu,%lu\n", names[s_cursor_colour], g_gfx.cursor, bm.bmWidth,
                     bm.bmHeight, ii.xHotspot, ii.yHotspot);
        } else {
            host_log("pointer: %s, style %d FAILED\n", names[s_cursor_colour], g_gfx.cursor);
        }
        return;
    }
    if (!s_wnd) return;
    if (GetCursorPos(&pt) && ScreenToClient(s_wnd, &pt) && GetClientRect(s_wnd, &rc) && PtInRect(&rc, pt) &&
        GetForegroundWindow() == s_wnd)
        SetCursor(pointer_now());
}
void gfx_cursor_visible(int on) {
    if (on == s_cursor_on || !s_wnd) return;
    s_cursor_on = on;
    pointer_refresh();
}
void gfx_cursor_shape(int shape) {
    if (shape == s_cursor_shape) return;
    s_cursor_shape = shape;
    pointer_refresh();
}
void gfx_cursor_colour(int colour) {
    if (colour == s_cursor_colour) return;
    s_cursor_colour = colour;
    pointer_refresh();
}
