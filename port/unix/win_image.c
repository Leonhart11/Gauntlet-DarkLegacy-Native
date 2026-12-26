/* Linux and Mac: pictures in memory, letters on them and the PNG and JPEG reader behind the Windows names in
 * include/windows.h and include/wincodec.h, with stb_image and stb_truetype (third_party, public domain) and the font
 * beside the program. */
#include <windows.h>
#include <wincodec.h>
#undef fopen
#undef freopen
#include <math.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "third_party/stb_image.h"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "third_party/stb_truetype.h"
#pragma GCC diagnostic pop
#include "unix_port.h"

/* ---- drawing objects ---- */
enum { G_BITMAP = 1, G_FONT };
struct UnixBitmap { int kind; int w, h, bpp; unsigned char* bits; };
struct UnixFont { int kind; float size, stretch; };
struct UnixDC { HBITMAP bm; HFONT font; COLORREF color; };

unsigned char* unix_bits(HBITMAP b) { return b->bits; }
HDC CreateCompatibleDC(HDC dc) { return (HDC)calloc(1, sizeof(struct UnixDC)); }
BOOL DeleteDC(HDC dc) { free(dc); return TRUE; }
HBITMAP CreateBitmap(int w, int h, UINT planes, UINT bpp, const void* data) {
    HBITMAP b = (HBITMAP)calloc(1, sizeof *b);
    size_t n = (size_t)w * (size_t)h * (bpp == 32 ? 4 : 1);
    b->kind = G_BITMAP;
    b->w = w;
    b->h = h;
    b->bpp = (int)bpp;
    b->bits = (unsigned char*)calloc(1, n + 1);
    if (data) memcpy(b->bits, data, n);
    return b;
}
HBITMAP CreateDIBSection(HDC dc, const BITMAPINFO* bi, UINT use, void** bits, HANDLE section, DWORD off) {
    HBITMAP b = CreateBitmap(bi->bmiHeader.biWidth, abs(bi->bmiHeader.biHeight), 1, 32, NULL);     /* the port asks for top-down ones only */
    *bits = b->bits;
    return b;
}
HGDIOBJ SelectObject(HDC dc, HGDIOBJ o) {
    void* old = NULL;
    if (!o) return NULL;
    if (*(int*)o == G_BITMAP) { old = dc->bm; dc->bm = (HBITMAP)o; }
    else { old = dc->font; dc->font = (HFONT)o; }
    return old;
}
BOOL DeleteObject(HGDIOBJ o) {
    if (!o) return FALSE;
    if (*(int*)o == G_BITMAP) free(((HBITMAP)o)->bits);
    free(o);
    return TRUE;
}
int GetObjectA(HGDIOBJ o, int size, void* out) {
    BITMAP* bm = (BITMAP*)out;
    memset(bm, 0, sizeof *bm);
    bm->bmWidth = ((HBITMAP)o)->w;
    bm->bmHeight = ((HBITMAP)o)->h;
    bm->bmWidthBytes = bm->bmWidth * 4;
    return sizeof *bm;
}
BOOL GdiFlush(void) { return TRUE; }
int SetBkMode(HDC dc, int mode) { return 1; }
COLORREF SetTextColor(HDC dc, COLORREF c) { COLORREF old = dc->color; dc->color = c; return old; }

/* ---- letters ---- */
static stbtt_fontinfo s_font;
static int font_ready(void) {
    static int tried, ok;
    char path[MAX_PATH + 40];
    unsigned char* d;
    long n;
    FILE* f;
    if (tried) return ok;
    tried = 1;
    snprintf(path, sizeof path, "%sInter-Bold.ttf", unix_exe_dir());
    f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    d = (unsigned char*)malloc((size_t)n);
    ok = fread(d, 1, (size_t)n, f) == (size_t)n && stbtt_InitFont(&s_font, d, stbtt_GetFontOffsetForIndex(d, 0));
    fclose(f);
    return ok;
}
HFONT CreateFontA(int h, int w, int esc, int orient, int weight, DWORD italic, DWORD under, DWORD strike, DWORD charset, DWORD prec,
                  DWORD clip, DWORD quality, DWORD pitch, LPCSTR face) {
    HFONT f = (HFONT)calloc(1, sizeof *f);
    f->kind = G_FONT;
    f->size = (float)abs(h);
    f->stretch = 1;
    if (w > 0 && font_ready()) {            /* the wished average width of a letter */
        int adv, lsb;
        stbtt_GetCodepointHMetrics(&s_font, 'x', &adv, &lsb);
        f->stretch = (float)w / ((float)adv * stbtt_ScaleForMappingEmToPixels(&s_font, f->size));
        if (f->stretch > 1) f->stretch = 1;
    }
    return f;
}
BOOL GetTextMetricsA(HDC dc, TEXTMETRICA* tm) {
    int adv, lsb;
    if (!font_ready() || !dc->font) return FALSE;
    stbtt_GetCodepointHMetrics(&s_font, 'x', &adv, &lsb);
    tm->tmHeight = (LONG)(dc->font->size * 1.2f);
    tm->tmAveCharWidth = (LONG)((float)adv * stbtt_ScaleForMappingEmToPixels(&s_font, dc->font->size) + 0.5f);
    return TRUE;
}
static float text_width(HFONT f, LPCSTR s, int n) {
    float k = stbtt_ScaleForMappingEmToPixels(&s_font, f->size) * f->stretch, w = 0;
    int i, adv, lsb;
    for (i = 0; i < n; i++) {
        stbtt_GetCodepointHMetrics(&s_font, (unsigned char)s[i], &adv, &lsb);
        w += (float)adv * k;
    }
    return w;
}
BOOL GetTextExtentPoint32A(HDC dc, LPCSTR s, int n, SIZE* out) {
    if (!font_ready() || !dc->font) return FALSE;
    out->cx = (LONG)ceilf(text_width(dc->font, s, n));
    out->cy = (LONG)(dc->font->size * 1.2f);
    return TRUE;
}
/* one line on a 32-bit picture, added to what is there; DT_CENTER and DT_VCENTER as asked */
int DrawTextA(HDC dc, LPCSTR s, int n, LPRECT r, UINT flags) {
    HBITMAP bm = dc->bm;
    float ky, kx, x, base;
    int i, asc, desc, gap, cap0, cap1, d;
    if (n < 0) n = (int)strlen(s);
    if (!font_ready() || !dc->font || !bm) return 0;
    ky = stbtt_ScaleForMappingEmToPixels(&s_font, dc->font->size);
    kx = ky * dc->font->stretch;
    stbtt_GetFontVMetrics(&s_font, &asc, &desc, &gap);
    x = (float)r->left;
    if (flags & DT_CENTER) x += ((float)(r->right - r->left) - text_width(dc->font, s, n)) / 2;
    base = (float)r->top + (float)asc * ky;
    if (flags & DT_VCENTER) {               /* the capitals stand in the middle */
        stbtt_GetCodepointBox(&s_font, 'H', &d, &cap0, &d, &cap1);
        base = (float)(r->top + r->bottom) / 2 + (float)cap1 * ky / 2;
    }
    for (i = 0; i < n; i++) {
        int adv, lsb, x0, y0, x1, y1, px, py, w, h;
        unsigned char* g;
        stbtt_GetCodepointHMetrics(&s_font, (unsigned char)s[i], &adv, &lsb);
        stbtt_GetCodepointBitmapBoxSubpixel(&s_font, (unsigned char)s[i], kx, ky, x - floorf(x), base - floorf(base), &x0, &y0, &x1, &y1);
        w = x1 - x0;
        h = y1 - y0;
        if (w > 0 && h > 0) {
            g = (unsigned char*)malloc((size_t)w * (size_t)h);
            stbtt_MakeCodepointBitmapSubpixel(&s_font, g, w, h, w, kx, ky, x - floorf(x), base - floorf(base), (unsigned char)s[i]);
            for (py = 0; py < h; py++)
                for (px = 0; px < w; px++) {
                    int tx = (int)floorf(x) + x0 + px, ty = (int)floorf(base) + y0 + py, a = g[py * w + px], c;
                    unsigned char* o;
                    if (tx < 0 || ty < 0 || tx >= bm->w || ty >= bm->h) continue;
                    o = bm->bits + (ty * bm->w + tx) * 4;
                    for (c = 0; c < 3; c++) {       /* the picture is blue, green, red */
                        int want = dc->color >> (16 - 8 * c) & 255;
                        o[c] = (unsigned char)(o[c] + (want - o[c]) * a / 255);
                    }
                }
            free(g);
        }
        x += (float)adv * kx;
    }
    return (int)(dc->font->size * 1.2f);
}

/* ---- PNG and JPEG ---- */
struct UnixPicture { int refs, w, h, channels; const unsigned char* file; int size; unsigned char* px; };
const GUID CLSID_WICImagingFactory = {1}, IID_IWICImagingFactory = {2}, GUID_WICPixelFormat8bppGray = {3}, GUID_WICPixelFormat32bppRGBA = {4};
HRESULT CoInitializeEx(void* p, DWORD how) { return S_OK; }
HRESULT CoCreateInstance(const GUID* cls, void* outer, DWORD ctx, const GUID* iid, void** out) { return unix_pic_new((IWICImagingFactory**)out); }
HRESULT unix_pic_new(IWICImagingFactory** out) {
    *out = (IWICImagingFactory*)calloc(1, sizeof **out);
    if (!*out) return E_FAIL;
    (*out)->refs = 1;
    return S_OK;
}
HRESULT unix_pic_memory(IWICStream* s, const unsigned char* data, unsigned size) { s->file = data; s->size = (int)size; return S_OK; }
HRESULT unix_pic_decode(IWICStream* s, IWICBitmapDecoder** out) { return unix_pic_same(s, out); }
HRESULT unix_pic_same(IWICBitmapDecoder* d, IWICBitmapFrameDecode** out) { d->refs++; *out = d; return S_OK; }
HRESULT unix_pic_file(const wchar_t* path, IWICBitmapDecoder** out) {
    FILE* f = _wfopen(path, L"rb");
    IWICBitmapDecoder* p;
    if (!f) return E_FAIL;
    unix_pic_new(&p);
    p->px = stbi_load_from_file(f, &p->w, &p->h, &p->channels, 4);
    p->channels = 4;
    fclose(f);
    if (!p->px) { unix_pic_release(p); return E_FAIL; }
    *out = p;
    return S_OK;
}
HRESULT unix_pic_convert(IWICFormatConverter* c, IWICBitmapSource* from, const GUID* fmt) {
    int n;
    c->channels = fmt == &GUID_WICPixelFormat8bppGray ? 1 : 4;
    if (from->px) {         /* only prompts.png comes this way, already as RGBA */
        if (c->channels != 4) return E_FAIL;
        c->w = from->w;
        c->h = from->h;
        c->px = (unsigned char*)malloc((size_t)c->w * (size_t)c->h * 4);
        memcpy(c->px, from->px, (size_t)c->w * (size_t)c->h * 4);
        return S_OK;
    }
    c->px = stbi_load_from_memory(from->file, from->size, &c->w, &c->h, &n, c->channels);
    return c->px ? S_OK : E_FAIL;
}
HRESULT unix_pic_size(IWICBitmapSource* s, UINT* w, UINT* h) { *w = (UINT)s->w; *h = (UINT)s->h; return S_OK; }
HRESULT unix_pic_pixels(IWICBitmapSource* s, UINT stride, UINT size, unsigned char* out) {
    int y;
    for (y = 0; y < s->h; y++) memcpy(out + (size_t)y * stride, s->px + (size_t)y * (size_t)s->w * (size_t)s->channels, (size_t)s->w * (size_t)s->channels);
    return S_OK;
}
void unix_pic_release(IWICImagingFactory* p) {
    if (--p->refs) return;
    free(p->px);
    free(p);
}
