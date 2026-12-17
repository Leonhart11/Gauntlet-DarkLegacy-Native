/* game/sys/texPalette.c: 0x8010BDE0-0x8010C074. */
#include "types.h"
#include "dolphin/dvd.h"
#include "game/sys/registry.h"
#include "game/sys/texPalette.h"

/* Dolphin SDK charPipeline texPalette.c (the OSPanic file name; TPL version
 * 0x20AF30), built with the SDK compiler (GC/1.2.5n).  Loaded palettes are
 * cached in registry.c's gFileCacheRegistry (regFind/regAdd).  GUESS: that
 * registry.c is the SDK's own charPipeline file cache (from memory:
 * DODisplayCache / DOCacheInitialized, DSAddCacheNode / DSGetCacheObj, a
 * 0x18-byte node of link, free func, name, data, ref count, and the same
 * find / load / add / find-again sequence here), not a game replacement. The
 * SDK source is not available here to confirm it. */

typedef char* Ptr;

typedef s32 OSHeapHandle;
extern volatile OSHeapHandle __OSCurrHeap;
void* OSAllocFromHeap(OSHeapHandle heap, u32 size);
void OSFreeToHeap(OSHeapHandle heap, void* ptr);
void OSPanic(char* file, int line, char* msg, ...);

#define OSRoundUp32B(x) (((u32) (x) + 31) & ~31)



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

static void UnpackTexPalette(TEXPalettePtr pal)
{
    u16 i;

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
