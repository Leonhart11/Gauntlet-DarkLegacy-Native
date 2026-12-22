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
static void UnpackTexPalette(TEXPalettePtr pal);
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
            regAdd(&gFileCacheRegistry, name, (u32) *pal, p);
            regFind(&gFileCacheRegistry, name);
        }
    }
}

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

TEXDescriptorPtr TEXGet(TEXPalettePtr pal, u32 id)
{
    return &pal->descriptorArray[id];
}

static void TexFreeFunc(void* pal)
{
    OSFreeToHeap(__OSCurrHeap, pal);
}
