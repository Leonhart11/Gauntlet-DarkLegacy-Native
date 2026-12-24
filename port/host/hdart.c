/* High-resolution copies of the interface's fonts, symbols and pictures: an optional download, never part of a release.
 * Read from every .pak in one folder and its subfolders: the one named in graphics.ini ([Graphics] HDAssetsFolder, UTF-8, set on
 * the launcher's HD Extras page), or, when that is not set or has no packs (a drive that isn't there), "HD Assets" beside the
 * program. Then from ui_hd*.pak beside the program (where 1.0.0-beta1 looks). A picture that is in two packs comes from the first. A texture is known by its size and the hash of
 * its decoded pixels, so a changed or unknown texture is simply drawn as the game has it.
 *
 * Pack (little-endian): "GDHD", u32 count, then count entries of 32 bytes:
 *   u32 hash; u16 w, h (the game's size), W, H (the copy's); u32 kind (0 picture, 1 letters: alpha only);
 *   u32 colour offset, size (JPEG; none for letters), alpha offset, size (8-bit grey PNG; 0: solid). */
#define COBJMACROS
#include <windows.h>
#include <wincodec.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hdart.h"
#include "host.h"

typedef struct { unsigned hash; unsigned short w, h, bw, bh; unsigned kind, coff, csize, aoff, asize; } PackEntry;
typedef struct { PackEntry e; int file; } Art;
#define MAX_PACKS 64
#define ART_DIR L"HD Assets"
static wchar_t s_file[MAX_PACKS][MAX_PATH];
static int s_nfile, s_opened;
static Art* s_art;
static int s_nart;

static int known(const PackEntry* e) {
    int i;
    for (i = 0; i < s_nart; i++)
        if (s_art[i].e.hash == e->hash && s_art[i].e.w == e->w && s_art[i].e.h == e->h) return 1;
    return 0;
}

static const char* u8(const wchar_t* w) {   /* for the log */
    static char s[MAX_PATH * 3];
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, s, sizeof s, NULL, NULL)) s[0] = 0;
    return s;
}

static void open_pack(const wchar_t* path) {
    FILE* f;
    unsigned head[2], i;
    int had = s_nart;
    Art* grown;
    if (s_nfile >= MAX_PACKS) {
        host_log("hd art: %s left out, more than %d packs\n", u8(path), MAX_PACKS);
        return;
    }
    f = _wfopen(path, L"rb");
    if (!f) return;
    if (fread(head, 4, 2, f) == 2 && memcmp(head, "GDHD", 4) == 0 && head[1] < 65536 &&
        (grown = (Art*)realloc(s_art, (s_nart + head[1] + 1) * sizeof *s_art)) != NULL) {
        s_art = grown;
        for (i = 0; i < head[1]; i++) {
            PackEntry e;
            if (fread(&e, sizeof e, 1, f) != 1) break;
            if (known(&e)) continue;
            s_art[s_nart].e = e;
            s_art[s_nart++].file = s_nfile;
        }
        host_log("hd art: %s, %u pictures, %d new\n", u8(path), i, s_nart - had);
        if (s_nart > had) wcscpy(s_file[s_nfile++], path);
    }
    fclose(f);
}

/* the packs in dir (ends with a backslash) that match pat, then those in its subfolders, down to the given depth */
static void open_dir(const wchar_t* dir, const wchar_t* pat, int depth) {
    wchar_t path[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE h;
    int sub;
    for (sub = 0; sub <= (depth > 0); sub++) {
        if (wcslen(dir) + wcslen(pat) >= MAX_PATH) return;
        wcscpy(path, dir);
        wcscat(path, sub ? L"*" : pat);
        h = FindFirstFileW(path, &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            int is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (is_dir != sub || fd.cFileName[0] == '.') continue;
            if (wcslen(dir) + wcslen(fd.cFileName) + 1 >= MAX_PATH) continue;
            wcscpy(path, dir);
            wcscat(path, fd.cFileName);
            if (sub) wcscat(path, L"\\");
            if (sub) open_dir(path, pat, depth - 1);
            else open_pack(path);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
}

/* the player's own folder from graphics.ini, ending with a backslash; 0 when there is none. Read here and not with
 * GetPrivateProfileString, which would take the UTF-8 for this PC's own code page */
static int own_dir(const wchar_t* exe, wchar_t* out) {
    static const char key[] = "HDAssetsFolder";
    wchar_t path[MAX_PATH + 16];
    char line[1200], *p, *e;
    int in = 0, n, found = 0;
    FILE* f;
    wcscpy(path, exe);
    wcscat(path, L"graphics.ini");
    f = _wfopen(path, L"rb");
    if (!f) return 0;
    while (!found && fgets(line, sizeof line, f)) {
        p = line + strspn(line, " \t");
        if (*p == '[') { in = !_strnicmp(p, "[Graphics]", 10); continue; }
        if (!in || _strnicmp(p, key, sizeof key - 1)) continue;
        p += sizeof key - 1;
        p += strspn(p, " \t");
        if (*p++ != '=') continue;
        p += strspn(p, " \t\"");
        e = p + strlen(p);
        while (e > p && strchr(" \t\r\n\"", e[-1])) *--e = 0;
        found = 1;
        n = *p ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, p, -1, out, MAX_PATH - 1) : 0;
    }
    fclose(f);
    if (!found || !n) return 0;
    for (n = 0; out[n]; n++) if (out[n] == '/') out[n] = '\\';
    if (out[n - 1] != '\\') wcscpy(out + n, L"\\");
    return 1;
}

static void open_packs(void) {
    wchar_t exe[MAX_PATH], art[MAX_PATH + 16], *slash;
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    UINT mode = SetErrorMode(SEM_FAILCRITICALERRORS);   /* no "insert a disk" window for a drive that is gone */
    s_opened = 1;
    if (n >= MAX_PATH) n = 0;
    exe[n] = 0;
    slash = wcsrchr(exe, '\\');
    if (slash) slash[1] = 0; else exe[0] = 0;
    if (own_dir(exe, art)) {
        open_dir(art, L"*.pak", 3);
        if (!s_nart) host_log("hd art: no packs in %s, looking beside the program\n", u8(art));
    }
    if (!s_nart) {
        wcscpy(art, exe);
        wcscat(art, ART_DIR L"\\");
        open_dir(art, L"*.pak", 3);
    }
    open_dir(exe, L"ui_hd*.pak", 0);
    SetErrorMode(mode);
    if (!s_nart) host_log("hd art: no packs in \"HD Assets\" or beside the program\n");
}

int hdart_find(const unsigned char* rgba, int w, int h) {
    unsigned hash = 2166136261u;
    int i, n, hashed = 0;
    if (!s_opened) open_packs();
    for (i = 0; i < s_nart; i++) {
        if (s_art[i].e.w != w || s_art[i].e.h != h) continue;
        if (!hashed) {
            const unsigned* p = (const unsigned*)rgba;
            for (n = 0; n < w * h; n++) { hash ^= p[n]; hash *= 16777619u; hash ^= hash >> 15; }
            hashed = 1;
        }
        if (s_art[i].e.hash == hash) return i;
    }
    return -1;
}

int hdart_is_text(int index) { return s_art[index].e.kind == 1; }

/* one JPEG or PNG in memory -> pixels in the given format; the size must be the one the pack says */
static int decode_blob(IWICImagingFactory* wic, unsigned char* blob, unsigned size, const GUID* fmt, int bpp, int w, int h,
                       unsigned char* out) {
    IWICStream* st = NULL;
    IWICBitmapDecoder* dec = NULL;
    IWICBitmapFrameDecode* fr = NULL;
    IWICFormatConverter* cv = NULL;
    UINT iw = 0, ih = 0;
    int ok = SUCCEEDED(IWICImagingFactory_CreateStream(wic, &st)) &&
             SUCCEEDED(IWICStream_InitializeFromMemory(st, blob, size)) &&
             SUCCEEDED(IWICImagingFactory_CreateDecoderFromStream(wic, (IStream*)st, NULL, WICDecodeMetadataCacheOnDemand, &dec)) &&
             SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, 0, &fr)) &&
             SUCCEEDED(IWICImagingFactory_CreateFormatConverter(wic, &cv)) &&
             SUCCEEDED(IWICFormatConverter_Initialize(cv, (IWICBitmapSource*)fr, fmt, WICBitmapDitherTypeNone, NULL, 0,
                                                      WICBitmapPaletteTypeCustom)) &&
             SUCCEEDED(IWICBitmapSource_GetSize((IWICBitmapSource*)cv, &iw, &ih)) && (int)iw == w && (int)ih == h &&
             SUCCEEDED(IWICBitmapSource_CopyPixels((IWICBitmapSource*)cv, NULL, w * bpp, w * h * bpp, out));
    if (cv) IWICFormatConverter_Release(cv);
    if (fr) IWICBitmapFrameDecode_Release(fr);
    if (dec) IWICBitmapDecoder_Release(dec);
    if (st) IWICStream_Release(st);
    return ok;
}

static unsigned char* read_blob(FILE* f, unsigned off, unsigned size) {
    unsigned char* b = (unsigned char*)malloc(size ? size : 1);
    if (b && (fseek(f, (long)off, SEEK_SET) != 0 || fread(b, 1, size, f) != size)) { free(b); b = NULL; }
    return b;
}

unsigned char* hdart_load(int index, int* w, int* h, int* channels) {
    static IWICImagingFactory* wic;
    const PackEntry* e = &s_art[index].e;
    int n = e->bw * e->bh, i, ok = 1, ch = e->kind == 1 ? 1 : 4;
    FILE* f;
    unsigned char *px = NULL, *alpha = NULL, *blob;
    if (!wic) {
        CoInitializeEx(NULL, COINIT_MULTITHREADED);
        if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void**)&wic))) {
            wic = NULL;
            return NULL;
        }
    }
    f = _wfopen(s_file[s_art[index].file], L"rb");
    if (!f) return NULL;
    if (e->asize) {
        alpha = (unsigned char*)malloc(n);
        blob = read_blob(f, e->aoff, e->asize);
        ok = alpha && blob && decode_blob(wic, blob, e->asize, &GUID_WICPixelFormat8bppGray, 1, e->bw, e->bh, alpha);
        free(blob);
    }
    if (ok && ch == 4) {
        px = (unsigned char*)malloc((size_t)n * 4);
        blob = read_blob(f, e->coff, e->csize);
        ok = px && blob && decode_blob(wic, blob, e->csize, &GUID_WICPixelFormat32bppRGBA, 4, e->bw, e->bh, px);
        free(blob);
        if (ok && alpha) for (i = 0; i < n; i++) px[i * 4 + 3] = alpha[i];
        free(alpha);
        alpha = NULL;
    } else {
        px = alpha;
    }
    fclose(f);
    if (!ok || !px) {
        host_log("hd art: picture %d can't be read\n", index);
        free(px);
        return NULL;
    }
    *w = e->bw;
    *h = e->bh;
    *channels = ch;
    return px;
}
