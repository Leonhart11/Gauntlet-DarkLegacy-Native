/* High-resolution copies of the interface's fonts, symbols and pictures: an optional download, never part of a release.
 * Read from every .pak in the "HD Assets" folder beside the program and its subfolders, then from ui_hd*.pak beside the
 * program (where 1.0.0-beta1 looks). A picture that is in two packs comes from the first. A texture is known by its size and the hash of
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
#define ART_DIR "HD Assets"
static char s_file[MAX_PACKS][MAX_PATH];
static int s_nfile, s_opened;
static Art* s_art;
static int s_nart;

static int known(const PackEntry* e) {
    int i;
    for (i = 0; i < s_nart; i++)
        if (s_art[i].e.hash == e->hash && s_art[i].e.w == e->w && s_art[i].e.h == e->h) return 1;
    return 0;
}

static void open_pack(const char* path) {
    FILE* f;
    unsigned head[2], i;
    int had = s_nart;
    Art* grown;
    if (s_nfile >= MAX_PACKS) {
        host_log("hd art: %s left out, more than %d packs\n", path, MAX_PACKS);
        return;
    }
    f = fopen(path, "rb");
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
        host_log("hd art: %s, %u pictures, %d new\n", path, i, s_nart - had);
        if (s_nart > had) strcpy(s_file[s_nfile++], path);
    }
    fclose(f);
}

/* the packs in dir (ends with a backslash) that match pat, then those in its subfolders, down to the given depth */
static void open_dir(const char* dir, const char* pat, int depth) {
    char path[MAX_PATH * 2];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int sub;
    for (sub = 0; sub <= (depth > 0); sub++) {
        snprintf(path, sizeof path, "%s%s", dir, sub ? "*" : pat);
        h = FindFirstFileA(path, &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            int is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (is_dir != sub || fd.cFileName[0] == '.') continue;
            snprintf(path, sizeof path, "%s%s%s", dir, fd.cFileName, sub ? "\\" : "");
            if (strlen(path) >= MAX_PATH) continue;
            if (sub) open_dir(path, pat, depth - 1);
            else open_pack(path);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
}

static void open_packs(void) {
    char dir[MAX_PATH], art[MAX_PATH + 16];
    s_opened = 1;
    host_exe_dir(dir, sizeof dir);
    snprintf(art, sizeof art, "%s" ART_DIR "\\", dir);
    open_dir(art, "*.pak", 3);
    open_dir(dir, "ui_hd*.pak", 0);
    if (!s_nart) host_log("hd art: no packs in \"" ART_DIR "\" or beside the program\n");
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
    f = fopen(s_file[s_art[index].file], "rb");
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
