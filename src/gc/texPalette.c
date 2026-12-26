/* gc/texPalette.c: 0x8010BDE0-0x8010C074. */
#include "types.h"
#ifdef PLATFORM_PC
#include <string.h>
#endif
#include "dolphin/os.h"
#include "dolphin/dvd.h"
#include "gc/registry.h"
#include "gc/texPalette.h"

/* Dolphin SDK charPipeline texPalette.c (the OSPanic file name; TPL version
 * 0x20AF30), built with the SDK compiler (GC/1.2.5n).  Loaded palettes are
 * cached in registry.c's gFileCacheRegistry (regFind/regAdd), which is also
 * built with GC/1.2.5n and has no Xbox PDB entry; whether it is the SDK's
 * own charPipeline cache under other names is not settled (the SDK source
 * is not on this machine). */

typedef char* Ptr;

static void LoadTexPalette(TEXPalettePtr* pal, char* name);
#ifndef PC_PTR8
static void UnpackTexPalette(TEXPalettePtr pal);
#endif
static void TexFreeFunc(void* pal);

#define PALETTE_VERSION 0x20AF30

void TEXGetPalette(TEXPalettePtr* pal, char* name)
{
    void* p = TexFreeFunc;

    if (gFileCacheEnabled) {
        *pal = (TEXPalettePtr) regFind(&gFileCacheRegistry, name);
    }
    if (!*pal) {
        LoadTexPalette(pal, name);
        if (gFileCacheEnabled) {
            regAdd(&gFileCacheRegistry, name, (uptr) *pal, p);
            regFind(&gFileCacheRegistry, name);
        }
    }
}

#ifdef PC_PTR8
/* 8-byte pointers: the file stays as it is, big-endian and with 4-byte offsets, behind native headers in one block.
 * The texels and palettes are only copied into the memory card's banner and icons. */
#define TPL_DESCRIPTORS 32
typedef struct TplNative {
    TEXPalette pal;
    TEXDescriptor desc[TPL_DESCRIPTORS];
    TEXHeader tex[TPL_DESCRIPTORS];
    CLUTHeader clut[TPL_DESCRIPTORS];
} TplNative;

static u32 tpl_u32(const u8* p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static u16 tpl_u16(const u8* p) { return p[0] << 8 | p[1]; }

static void LoadTexPalette(TEXPalettePtr* pal, char* name)
{
    DVDFileInfo dfi;
    TplNative* n;
    u8* file;
    const u8* desc;
    const u8* h;
    u32 i, lod;

    DVDOpen(name, &dfi);
    n = OSAllocFromHeap(__OSCurrHeap, OSRoundUp32B(sizeof(TplNative)) + OSRoundUp32B(dfi.length));
    file = (u8*)n + OSRoundUp32B(sizeof(TplNative));
    DVDReadPrio(&dfi, file, OSRoundUp32B(dfi.length), 0, 2);
    DVDClose(&dfi);
    memset(n, 0, sizeof(*n));
    n->pal.versionNumber = tpl_u32(file);
    n->pal.numDescriptors = tpl_u32(file + 4);
    n->pal.descriptorArray = n->desc;
    if (n->pal.versionNumber != PALETTE_VERSION || n->pal.numDescriptors > TPL_DESCRIPTORS) {
        OSPanic("texPalette.c", 0x53, "invalid version number for texture palette");
    }
    desc = file + tpl_u32(file + 8);
    for (i = 0; i < n->pal.numDescriptors; i++, desc += 8) {
        if (tpl_u32(desc) != 0) {
            TEXHeader* t = n->desc[i].textureHeader = &n->tex[i];
            h = file + tpl_u32(desc);
            t->height = tpl_u16(h);
            t->width = tpl_u16(h + 2);
            t->format = tpl_u32(h + 4);
            t->data = (char*)file + tpl_u32(h + 8);
            t->wrapS = tpl_u32(h + 0xC);
            t->wrapT = tpl_u32(h + 0x10);
            t->minFilter = tpl_u32(h + 0x14);
            t->magFilter = tpl_u32(h + 0x18);
            lod = tpl_u32(h + 0x1C);
            memcpy(&t->LODBias, &lod, 4);
            t->edgeLODEnable = h[0x20];
            t->minLOD = h[0x21];
            t->maxLOD = h[0x22];
            t->unpacked = TRUE;
        }
        if (tpl_u32(desc + 4) != 0) {
            CLUTHeader* c = n->desc[i].CLUTHeader = &n->clut[i];
            h = file + tpl_u32(desc + 4);
            c->numEntries = tpl_u16(h);
            c->format = tpl_u32(h + 4);
            c->data = (char*)file + tpl_u32(h + 8);
            c->unpacked = TRUE;
        }
    }
    *pal = &n->pal;
}
#else
static void LoadTexPalette(TEXPalettePtr* pal, char* name)
{
    DVDFileInfo dfi;

    DVDOpen(name, &dfi);
    *pal = OSAllocFromHeap(__OSCurrHeap, OSRoundUp32B(dfi.length));
    DVDReadPrio(&dfi, *pal, OSRoundUp32B(dfi.length), 0, 2);
    DVDClose(&dfi);
    UnpackTexPalette(*pal);
}

#ifdef PLATFORM_PC
/* TPL files are big-endian (the GameCube's own format): swap the header words before use; the texels and
 * palettes stay as they are (they are only copied into the memory card's banner and icons). */
static u32 tp_sw32(u32 v) { return __builtin_bswap32(v); }
static u16 tp_sw16(u16 v) { return __builtin_bswap16(v); }
/* true when p was seen before (a header two descriptors share is swapped once) */
static int tp_seen(void** seen, int* n, void* p)
{
    int i;
    for (i = 0; i < *n; i++)
        if (seen[i] == p) return 1;
    if (*n < 64) seen[(*n)++] = p;
    return 0;
}
static void SwapTexPalette(TEXPalettePtr pal)
{
    void* seen[64];
    int nseen = 0;
    u32 i, n;
    TEXDescriptorPtr d;
    pal->versionNumber = tp_sw32(pal->versionNumber);
    pal->numDescriptors = tp_sw32(pal->numDescriptors);
    pal->descriptorArray = (TEXDescriptorPtr)tp_sw32((u32)pal->descriptorArray);
    d = (TEXDescriptorPtr)((Ptr)pal + (u32)pal->descriptorArray);
    n = pal->numDescriptors;
    for (i = 0; i < n; i++) {
        d[i].textureHeader = (TEXHeaderPtr)tp_sw32((u32)d[i].textureHeader);
        d[i].CLUTHeader = (CLUTHeaderPtr)tp_sw32((u32)d[i].CLUTHeader);
        if (d[i].textureHeader) {
            TEXHeaderPtr t = (TEXHeaderPtr)((Ptr)pal + (u32)d[i].textureHeader);
            if (!t->unpacked && !tp_seen(seen, &nseen, t)) {
                u32 lod;
                t->height = tp_sw16(t->height);
                t->width = tp_sw16(t->width);
                t->format = tp_sw32(t->format);
                t->data = (char*)tp_sw32((u32)t->data);
                t->wrapS = tp_sw32(t->wrapS);
                t->wrapT = tp_sw32(t->wrapT);
                t->minFilter = tp_sw32(t->minFilter);
                t->magFilter = tp_sw32(t->magFilter);
                memcpy(&lod, &t->LODBias, 4);
                lod = tp_sw32(lod);
                memcpy(&t->LODBias, &lod, 4);
            }
        }
        if (d[i].CLUTHeader) {
            CLUTHeaderPtr c = (CLUTHeaderPtr)((Ptr)pal + (u32)d[i].CLUTHeader);
            if (!c->unpacked && !tp_seen(seen, &nseen, c)) {
                c->numEntries = tp_sw16(c->numEntries);
                c->format = tp_sw32(c->format);
                c->data = (char*)tp_sw32((u32)c->data);
            }
        }
    }
}
#endif

static void UnpackTexPalette(TEXPalettePtr pal)
{
    u16 i;

#ifdef PLATFORM_PC
    if (pal->versionNumber != PALETTE_VERSION && __builtin_bswap32(pal->versionNumber) == PALETTE_VERSION) {
        SwapTexPalette(pal);
    }
#endif
    if (pal->versionNumber != PALETTE_VERSION) {
        OSPanic("texPalette.c", 0x53, "invalid version number for texture palette");
    }

    pal->descriptorArray = (TEXDescriptorPtr) ((Ptr) pal->descriptorArray + (u32) pal);
    for (i = 0; i < pal->numDescriptors; i++) {
        if (pal->descriptorArray[i].textureHeader) {
            pal->descriptorArray[i].textureHeader =
                (TEXHeaderPtr) ((Ptr) pal + (u32) pal->descriptorArray[i].textureHeader);
            if (!pal->descriptorArray[i].textureHeader->unpacked) {
                pal->descriptorArray[i].textureHeader->data =
                    (Ptr) pal + (u32) pal->descriptorArray[i].textureHeader->data;
                pal->descriptorArray[i].textureHeader->unpacked = TRUE;
            }
        }
        if (pal->descriptorArray[i].CLUTHeader) {
            pal->descriptorArray[i].CLUTHeader =
                (CLUTHeaderPtr) ((Ptr) pal + (u32) pal->descriptorArray[i].CLUTHeader);
            if (!pal->descriptorArray[i].CLUTHeader->unpacked) {
                pal->descriptorArray[i].CLUTHeader->data =
                    (Ptr) pal + (u32) pal->descriptorArray[i].CLUTHeader->data;
                pal->descriptorArray[i].CLUTHeader->unpacked = TRUE;
            }
        }
    }
}

#endif /* PC_PTR8 */

TEXDescriptorPtr TEXGet(TEXPalettePtr pal, u32 id)
{
    return &pal->descriptorArray[id];
}

static void TexFreeFunc(void* pal)
{
    OSFreeToHeap(__OSCurrHeap, pal);
}
