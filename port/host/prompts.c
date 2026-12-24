/* Button prompts for the device in use. The game draws its A/B/X/Y pictures (BUTTON_X, _TRI, _O, _SQ) in the
 * menu hint bars and in text; on PC those textures show the pictures of the controller family the player used
 * last (Xbox, PlayStation, Nintendo by position) or, on keyboard and mouse, the key or mouse button bound to it.
 * The pictures (port/assets/prompts.png, made by port/tools/gen_prompt_art.py) sit beside the program; key
 * labels are drawn here. The mouse pointer comes from the same file. */
#define COBJMACROS
#include <windows.h>
#include <wincodec.h>
#include <stdlib.h>
#include <string.h>
#include "gamepad.h"
#include "host.h"
#include "menu_pc.h"
#include "prompts.h"
#include "recolor.h"
extern const unsigned char pc_base_color[8];   /* player.c */

int pc_prompt_vk(int which);           /* port/sdk/pad.c: the key that presses this GameCube button (0 A .. 3 Y) on this screen */
int pc_player_style(int player);       /* port/sdk/pad.c: the device this player (1-8) plays with; 0: the one player 1 used last */
unsigned pc_prompt_pad(int which, int player);     /* ... and the controller button, a GP_ mask */
void pc_vk_name(int vk, char* out, int n);

#define CELL PROMPT_SIZE
#define ATLAS_W (CELL * 8)
#define ATLAS_H (CELL * 8)
enum { IC_XBOX = 0, IC_PS = 4, IC_NIN = 8, IC_KEYCAP = 12, IC_MOUSE_L, IC_MOUSE_R, IC_MOUSE_M, IC_MOUSE_4, IC_MOUSE_5, IC_POINTER = 24 };
static unsigned char* s_atlas;   /* RGBA */
static int s_tried;

static void load_atlas(void) {
    IWICImagingFactory* f = NULL;
    IWICBitmapDecoder* dec = NULL;
    IWICBitmapFrameDecode* fr = NULL;
    IWICFormatConverter* cv = NULL;
    char path[MAX_PATH];
    WCHAR wpath[MAX_PATH];
    UINT w = 0, h = 0;
    if (s_tried) return;
    s_tried = 1;
    host_exe_dir(path, sizeof path - 16);
    strcat(path, "prompts.png");
    MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, MAX_PATH);
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory,
                                (void**)&f)) ||
        FAILED(IWICImagingFactory_CreateDecoderFromFilename(f, wpath, NULL, GENERIC_READ,
                                                            WICDecodeMetadataCacheOnDemand, &dec)) ||
        FAILED(IWICBitmapDecoder_GetFrame(dec, 0, &fr)) || FAILED(IWICImagingFactory_CreateFormatConverter(f, &cv)) ||
        FAILED(IWICFormatConverter_Initialize(cv, (IWICBitmapSource*)fr, &GUID_WICPixelFormat32bppRGBA,
                                              WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(IWICBitmapSource_GetSize((IWICBitmapSource*)cv, &w, &h)) || w != ATLAS_W || h != ATLAS_H) {
        host_log("prompts: no prompts.png beside the program; the game's own button pictures are used\n");
    } else {
        s_atlas = (unsigned char*)malloc(ATLAS_W * ATLAS_H * 4);
        if (s_atlas && FAILED(IWICBitmapSource_CopyPixels((IWICBitmapSource*)cv, NULL, ATLAS_W * 4,
                                                          ATLAS_W * ATLAS_H * 4, s_atlas))) {
            free(s_atlas);
            s_atlas = NULL;
        }
        if (s_atlas) host_log("prompts: button pictures for Xbox, PlayStation, Nintendo, keyboard and mouse\n");
    }
    if (cv) IWICFormatConverter_Release(cv);
    if (fr) IWICBitmapFrameDecode_Release(fr);
    if (dec) IWICBitmapDecoder_Release(dec);
    if (f) IWICImagingFactory_Release(f);
}

static void copy_icon(int idx, unsigned char* out) {
    int y, ax = (idx % 8) * CELL, ay = (idx / 8) * CELL;
    for (y = 0; y < CELL; y++) memcpy(out + y * CELL * 4, s_atlas + ((ay + y) * ATLAS_W + ax) * 4, CELL * 4);
}

static const char* key_label(int vk, char* buf) {
    switch (vk) {
    case VK_RETURN: return "ENTER";
    case VK_ESCAPE: return "ESC";
    case VK_SPACE: return "SPACE";
    case VK_TAB: return "TAB";
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: return "SHIFT";
    case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: return "CTRL";
    case VK_MENU: case VK_LMENU: case VK_RMENU: return "ALT";
    case VK_BACK: return "BKSP";
    case VK_UP: return "UP";
    case VK_DOWN: return "DOWN";
    case VK_LEFT: return "LEFT";
    case VK_RIGHT: return "RIGHT";
    }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        buf[0] = (char)vk;
        buf[1] = 0;
        return buf;
    }
    if (vk >= VK_F1 && vk <= VK_F12) {
        wsprintfA(buf, "F%d", vk - VK_F1 + 1);
        return buf;
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) {
        wsprintfA(buf, "N%d", vk - VK_NUMPAD0);
        return buf;
    }
    pc_vk_name(vk, buf, 16);
    return buf;
}

/* a button other than A, B, X and Y (the player moved the job there), by each controller family's name for it */
static const char* pad_label(int style, unsigned bit) {
    static const struct { unsigned bit; const char* name[3]; } n[] = {
        {GP_LB, {"LB", "L1", "L"}}, {GP_RB, {"RB", "R1", "R"}}, {GP_LT, {"LT", "L2", "ZL"}}, {GP_RT, {"RT", "R2", "ZR"}},
        {GP_LS, {"LS", "L3", "LS"}}, {GP_RS, {"RS", "R3", "RS"}}, {GP_BACK, {"VIEW", "SHARE", "-"}},
        {GP_START, {"MENU", "OPT", "+"}}, {GP_DUP, {"UP", "UP", "UP"}}, {GP_DDOWN, {"DOWN", "DOWN", "DOWN"}},
        {GP_DLEFT, {"LEFT", "LEFT", "LEFT"}}, {GP_DRIGHT, {"RIGHT", "RIGHT", "RIGHT"}}};
    int i;
    for (i = 0; i < (int)(sizeof n / sizeof n[0]); i++)
        if (n[i].bit == bit) return n[i].name[style - PAD_STYLE_XBOX];
    return "";
}

/* a key cap with its label, drawn with Windows' own bold font into the cap */
static void key_icon(const char* label, unsigned char* out) {
    int len = (int)strlen(label), x, y, size = len == 1 ? CELL * 34 / 64 : CELL * 22 / 64;
    BITMAPINFO bi;
    void* bits = NULL;
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP bm;
    HFONT font, old;
    RECT rc = {0, 0, CELL, CELL - CELL * 6 / 64};
    copy_icon(IC_KEYCAP, out);
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = CELL;
    bi.bmiHeader.biHeight = -CELL;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!dc || !bm || !bits) {
        if (bm) DeleteObject(bm);
        if (dc) DeleteDC(dc);
        return;
    }
    SelectObject(dc, bm);
    memset(bits, 0, CELL * CELL * 4);
    font = CreateFontA(-size, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, VARIABLE_PITCH, "Arial");
    old = (HFONT)SelectObject(dc, font);
    { /* long labels (ENTER, SHIFT...) keep their height and are narrowed to fit the cap */
        SIZE ext;
        TEXTMETRICA tm;
        if (GetTextExtentPoint32A(dc, label, len, &ext) && ext.cx > CELL * 50 / 64 && GetTextMetricsA(dc, &tm)) {
            int w = tm.tmAveCharWidth * (CELL * 50 / 64) / ext.cx;
            SelectObject(dc, old);
            DeleteObject(font);
            font = CreateFontA(-size, w < 1 ? 1 : w, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS,
                               CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, "Arial");
            old = (HFONT)SelectObject(dc, font);
        }
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    DrawTextA(dc, label, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
    DeleteObject(font);
    GdiFlush();
    for (y = 0; y < CELL; y++) /* dark engraved letters with a pale edge below right, as on the game's buttons */
        for (x = 0; x < CELL; x++) {
            unsigned char* o = out + (y * CELL + x) * 4;
            int m = ((unsigned char*)bits)[(y * CELL + x) * 4 + 1];
            int e = (x >= CELL / 64 && y >= CELL / 64) ? ((unsigned char*)bits)[((y - CELL / 64) * CELL + x - CELL / 64) * 4 + 1] : 0;
            if (e > m) {
                int t = (e - m) * 110 / 255, c;
                for (c = 0; c < 3; c++) o[c] = (unsigned char)(o[c] + (255 - o[c]) * t / 255);
            }
            if (m) {
                int c;
                for (c = 0; c < 3; c++) o[c] = (unsigned char)(o[c] + (28 - o[c]) * m / 255);
            }
        }
    DeleteObject(bm);
    DeleteDC(dc);
}

int prompt_key(int which, int player) {
    int style = pc_player_style(player);
    load_atlas();
    if (!s_atlas || style == PAD_STYLE_GAMECUBE) return 0;
    if (style == PAD_STYLE_KEYBOARD) return 0x1000 | pc_prompt_vk(which);
    return style << 24 | pc_prompt_pad(which, player);
}

int prompt_image(int which, int player, unsigned char* rgba) {
    int style = pc_player_style(player), vk, i;
    char buf[32];
    load_atlas();
    if (!s_atlas || which < 0 || which >= PROMPT_COUNT) return 0;
    if (style == PAD_STYLE_KEYBOARD) {
        vk = pc_prompt_vk(which);
        host_log("prompts: frame %d button %c shows key %d%s\n", host_frame_number(), "ABXY"[which], vk, pc_menu_mouse_owned() ? " (menu)" : "");
    }
    switch (style) {
    case PAD_STYLE_XBOX:
    case PAD_STYLE_PLAYSTATION:
    case PAD_STYLE_NINTENDO: {
        static const unsigned face[4] = {GP_A, GP_B, GP_X, GP_Y};
        unsigned bit = pc_prompt_pad(which, player);
        for (i = 0; i < 4; i++)
            if (bit == face[i]) {
                copy_icon((style == PAD_STYLE_XBOX ? IC_XBOX : style == PAD_STYLE_PLAYSTATION ? IC_PS : IC_NIN) + i, rgba);
                return 1;
            }
        key_icon(pad_label(style, bit), rgba);
        return 1;
    }
    case PAD_STYLE_KEYBOARD:
        vk = pc_prompt_vk(which);
        switch (vk) {
        case VK_LBUTTON: copy_icon(IC_MOUSE_L, rgba); return 1;
        case VK_RBUTTON: copy_icon(IC_MOUSE_R, rgba); return 1;
        case VK_MBUTTON: copy_icon(IC_MOUSE_M, rgba); return 1;
        case VK_XBUTTON1: copy_icon(IC_MOUSE_4, rgba); return 1;
        case VK_XBUTTON2: copy_icon(IC_MOUSE_5, rgba); return 1;
        }
        key_icon(key_label(vk, buf), rgba);
        return 1;
    }
    return 0;
}

const char* prompt_start_name(int player) {
    switch (pc_player_style(player)) {
    case PAD_STYLE_XBOX: return "MENU";
    case PAD_STYLE_PLAYSTATION: return "OPTIONS";
    case PAD_STYLE_NINTENDO: return "PLUS"; /* the game fonts have no "+" glyph */
    case PAD_STYLE_KEYBOARD: return "ENTER";
    }
    return NULL;
}

/* The mouse pointer: a gauntlet with the hero's colour, atlas cells 24-63 (port/tools/gen_cursor_art.py): 4 styles, each
   5 colours simplified for small sizes, then 5 in full detail. Reduced to px x px. The fingertip, at POINT, POINT of the
   128x128 cell, is the spot that clicks and aims. */
#define POINT 6
#define SMALL_PX 80
static HCURSOR make_cursor(int style, int colour, int px) {
    ICONINFO ii;
    BITMAPV5HEADER bh;
    void* bits = NULL;
    HDC dc;
    HBITMAP color, mask;
    HCURSOR cur;
    /* colours 5 to 8 (players 5 to 8) are recoloured from one of 1 to 4, as the heroes are */
    int x, y, cell = IC_POINTER + style * 10 + (px > SMALL_PX) * 5 + (colour > 4 ? pc_base_color[colour - 1] + 1 : colour), ax = (cell % 8) * CELL, ay = (cell / 8) * CELL;
    memset(&bh, 0, sizeof bh);
    bh.bV5Size = sizeof bh;
    bh.bV5Width = px;
    bh.bV5Height = -px;
    bh.bV5Planes = 1;
    bh.bV5BitCount = 32;
    bh.bV5Compression = BI_BITFIELDS;
    bh.bV5RedMask = 0x00FF0000;
    bh.bV5GreenMask = 0x0000FF00;
    bh.bV5BlueMask = 0x000000FF;
    bh.bV5AlphaMask = 0xFF000000;
    dc = GetDC(NULL);
    color = CreateDIBSection(dc, (BITMAPINFO*)&bh, DIB_RGB_COLORS, &bits, NULL, 0);
    ReleaseDC(NULL, dc);
    if (!color || !bits) return NULL;
    for (y = 0; y < px; y++)
        for (x = 0; x < px; x++) { /* the average of the cell's pixels under this one, weighted by their overlap */
            float sum[4] = {0, 0, 0, 0}, step = (float)CELL / px, area = step * step;
            float x0 = x * step, x1 = x0 + step, y0 = y * step, y1 = y0 + step;
            unsigned char* d = (unsigned char*)bits + (y * px + x) * 4;
            int sx, sy, c;
            for (sy = (int)y0; sy < CELL && sy < y1; sy++)
                for (sx = (int)x0; sx < CELL && sx < x1; sx++) {
                    const unsigned char* s = s_atlas + ((ay + sy) * ATLAS_W + ax + sx) * 4;
                    float wx = (x1 < sx + 1 ? x1 : sx + 1) - (x0 > sx ? x0 : sx);
                    float w = wx * ((y1 < sy + 1 ? y1 : sy + 1) - (y0 > sy ? y0 : sy)) * s[3];
                    unsigned char rgb[3] = {s[0], s[1], s[2]};
                    if (colour > 4) recolor_rgb(colour - 1, rgb);
                    for (c = 0; c < 3; c++) sum[c] += rgb[c] * w;
                    sum[3] += w;
                }
            for (c = 0; c < 3; c++) d[2 - c] = (unsigned char)(sum[3] > 0 ? sum[c] / sum[3] + 0.5f : 0); /* BGRA */
            d[3] = (unsigned char)(sum[3] / area + 0.5f);
        }
    mask = CreateBitmap(px, px, 1, 1, NULL);
    memset(&ii, 0, sizeof ii);
    ii.fIcon = FALSE;
    ii.xHotspot = ii.yHotspot = POINT * px / CELL;
    ii.hbmMask = mask;
    ii.hbmColor = color;
    cur = (HCURSOR)CreateIconIndirect(&ii);
    DeleteObject(mask);
    DeleteObject(color);
    return cur;
}

HCURSOR prompt_cursor(int style, int colour, int px) {
    static HCURSOR made[9];
    static int made_as[9];   /* size and style */
    HCURSOR old;
    load_atlas();
    if (!s_atlas) return NULL;
    if (colour < 0 || colour > 8) colour = 0;
    if (px < 32) px = 32;
    if (px > CELL) px = CELL;
    if (style < 0 || style > 3) style = 0;
    if (made[colour] && made_as[colour] == px * 4 + style) return made[colour];
    old = made[colour];
    made[colour] = make_cursor(style, colour, px);
    made_as[colour] = px * 4 + style;
    if (old) { /* the window was resized, or another style picked */
        if (GetCursor() == old) SetCursor(made[colour]);
        DestroyCursor(old);
    }
    return made[colour];
}
