/* Texture setup and GX TLUT region allocation: Xbox pb_texture.obj.
 * .text 0x800C6A10..0x800C79E4 (splits.txt). */
#include "common.h"
#include "game/ps2/ml_error.h"
#include "game/sys/ml_mem.h"
#include "game/mb/mb_struct.h"
#include "game/mb/mb_model.h"
#include "game/pb/pb_objregs.h"
#include "game/pbwindow.h"
#include "game/libc.h"

/* ---- types ---- */
typedef struct GXTlutRegion {
    u32 dummy[4]; /* Dolphin SDK GXTlutRegion */
} GXTlutRegion;
typedef GXTlutRegion *(*GXTlutRegionCallback)(u32 name);

/* 0x30-byte GX texture entry: GXTexObj + GXTlutObj + region selectors;
 * MODELHEADER.texinfo (game/mb/mb_model.h) points at one per texture */
typedef struct PbTextureObject {
    u8 object[0x20];
    u8 tlutObject[0xC];
    s8 region;
    s8 paletteRegion;
    u8 _pad2E[2];
} PbTextureObject;

/* View of PBGLOBAL_MODEL (game/pb/pb_model.h) in 16-byte steps from its base:
 * entry [i] is the word before info[i] (count, or info[i - 1].unready), then
 * info[i]'s header, geo_size and tex_size. pbSetupTextures indexes it so;
 * model_p->info[id].header changes the code (the +4 is added differently). */
typedef struct TEXDESCENT {
    s32 prev;
    MODELHEADER *header;
    u32 geo_size;
    u32 tex_size;
} TEXDESCENT;

typedef struct PbSpecialTlut {
    u8 object[0xC];
    s32 handle;
} PbSpecialTlut;

/* ---- sdata ---- */
s32 sCurrentWidth = 256;
s32 sCurrentHeight = 256;
/* PS2 pb_texture.c globals, same order and initial values (pb_default_tex_idx,
 * initialised 0, is in .sbss here); pbResetTextures and pbNextTexPage store
 * them in the PS2 order. */
s32 tex_load_page = -1;
s32 tex_draw_page = -1;
s32 tex_last_width = -1;
s32 tex_last_height = -1;
s32 pb_last_tex = -1;
s32 pb_last_drawmode = -1;

/* ---- rodata ---- */
const u64 sTlutRegionMasks[2] = { 0x000000000000FFFFULL, 0x00007FFFFFFF0000ULL };
const s32 sTlutRegionFirst[2] = { 0, 0x10 };
const s32 sTlutRegionEnd[2] = { 0x10, 0x2F };
const s32 sTlutTexFormats[2] = { 8, 9 };
const s32 sTlutNameBase[2] = { 0, 0x10 };

/* Dolphin SDK; no header in include/dolphin declares these */
void DCFlushRange(void *addr, u32 nBytes);
void GXInitTlutRegion(GXTlutRegion *region, s32 addr, s32 size);
GXTlutRegionCallback GXSetTlutRegionCallback(GXTlutRegionCallback cb);
void GXInitTexObj(void *obj, void *image, u16 w, u16 h, s32 fmt, s32 wrapS, s32 wrapT, u8 mipmap);
void GXInitTexObjCI(void *obj, void *image, u16 w, u16 h, s32 fmt, s32 wrapS, s32 wrapT, u8 mipmap, s32 tlut);
void GXInitTexObjUserData(void *obj, s32 arg);
void GXInitTexObjTlut(void *obj, s32 tlut);
void GXInitTlutObj(void *tlut, void *lut, s32 fmt, u16 n);
void GXLoadTlut(void *tlut, s32 region);
void GXLoadTexObj(u8 *, u8);
s32 pbAllocTlutRegion(u8 type, u32 id);
s32 pbLoadTex(u32 texidx);
void pbDeleteModelTextures(s32 model);
void pbInitTlutRegions(void);
void pbSetupTextures(s32 id);

/* Both read the header through the field's address; a plain
 * model_p->info[i].header changes the code (index scaling and the +4 are
 * computed in another order). */
static inline MODELHEADER *PbTexDescAt(PBGLOBAL *mgr, s32 i) {
    return *(MODELHEADER **)&mgr->model_p->info[i].header;
}

static inline MBRomTexture *PbRomTexAt(PBGLOBAL *mgr, u32 id) {
    s32 hi = id >> 16;
    s32 lo = id & 0xFFFF;
    return &(*(MODELHEADER **)&mgr->model_p->info[hi].header)->romtexs[lo];
}

static GXTlutRegion *sTlutRegionCallback(u32 name);

/* ---- sbss (reverse definition order) ---- */
u8 sTexCacheFormatted;
s32 sTexCacheLast;
s32 sSpecialTlutState;
s32 loading_lightmaps;
s32 sNum256EntryPalettes;
s32 sNum16EntryPalettes;
u8 sBlitTexChanged;
u32 tex_page_addr[2];
u32 tex_page_start[2];
s32 pb_default_tex_idx;
u16 *sSpecialTlut256;
u16 *sSpecialTlut16;
u64 sTlutRegionsLocked;
u64 sTlutRegionsUsed;

/* The module header comes after the definitions above: its unsized
 * tex_page_addr/tex_page_start declarations (see there) would otherwise move
 * the two u32[2] arrays from .sbss to .bss. */
#include "game/pb/pb_texture.h"

/* ---- bss ---- */
static u8 sTlutCounts[0x30];
static GXTlutRegion sTlutRegions[0x2F];
static u32 sTlutHandles[0x83];
static PbTextureObject *sTlutOwners[21];
static u16 sTlutKeys[21];
static PbSpecialTlut sTlutSpecial[2];
static PBGLOBAL_TEXTURE pb_global_texture __attribute__((aligned(8)));
static u8 sTextureCacheEntries[0x28]; /* Xbox int[3][3] (0x24, cleared by pbRemoveAllTextures) */

/* needs auto_inline off: sSetTexture and pbTextureFormatTextureCache are otherwise inlined into
 * their callers in this file (pbSetTexture, pbInitTexture); no pragma-free source found */
#pragma push
#pragma auto_inline off

/* sSetTexture (0x800C6A10) */

/* The headers are read through the field's address: a plain tbl->info[hi].header adds the +4
 * after the index (add + lwz 4) instead of before it (addi + lwzx). texinfo holds 0x30-byte GX
 * texture entries (pb_texture.c's PbTextureObject) whose start goes to GXLoadTexObj. */
void sSetTexture(s32 TexIndex, s32 Stage) {
    PBGLOBAL_MODEL *tbl = pbg->model_p;
    s16 hi = (u32)TexIndex >> 16;
    s16 lo = TexIndex & 0xFFFF;
    MODELHEADER *grp = *(MODELHEADER **)&tbl->info[hi].header;
    MBRomTexture *e = &grp->romtexs[lo];
    u8 *obj;
    MODELHEADER *owner;
    s16 idx;

    idx = e->index;
    if (idx != -1) {
        owner = *(MODELHEADER **)&tbl->info[e->model].header;
        obj = (u8 *)owner->texinfo;
        obj += idx * 0x30;
        pbLoadTex(TexIndex);
        GXLoadTexObj(obj, Stage);
        sCurrentWidth = e->width;
        sCurrentHeight = e->height;
    }
}

/* pbTextureFormatTextureCache (0x800C6AB4) */

void pbTextureFormatTextureCache(s32 Mode) {
    if ((s8) sTexCacheFormatted == 0) {
        sTexCacheLast = -1;
        sTexCacheFormatted = 1;
    }
}

#pragma pop

void pbInitTlutRegions(void) {
    s32 i;
    s32 addr;

    addr = 0xC0000;
    for (i = sTlutRegionFirst[0]; i < sTlutRegionEnd[0]; i++) {
        GXInitTlutRegion(&sTlutRegions[i], addr, 1);
        addr += 0x200;
    }
    for (; i < sTlutRegionEnd[1]; i++) {
        GXInitTlutRegion(&sTlutRegions[i], addr, 0x10);
        addr += 0x2000;
    }
    GXSetTlutRegionCallback(sTlutRegionCallback);
    for (i = 0; i < 0x2F; i++) {
        sTlutHandles[i] = -1;
    }
}

static GXTlutRegion *sTlutRegionCallback(u32 name) {
    return &sTlutRegions[name];
}

s32 pbAllocTlutRegion(u8 type, u32 id) {
    s32 i;
    u64 used;
    u64 locked;
    s32 j;
    s32 best;
    u32 *slot;
    PBGLOBAL *mgr;
    s16 hi;
    u16 lo;

    for (i = sTlutRegionFirst[type]; i < sTlutRegionEnd[type]; i++) {
        if (sTlutCounts[i] < 0xFF) {
            sTlutCounts[i]++;
        }
    }
    used = sTlutRegionsUsed;
    if ((used & sTlutRegionMasks[type]) != sTlutRegionMasks[type]) {
        for (i = sTlutRegionFirst[type]; i < sTlutRegionEnd[type]; i++) {
            if ((used & (1ULL << i)) == 0) {
                break;
            }
        }
        sTlutRegionsUsed |= 1ULL << i;
        sTlutCounts[i] = 0;
        sTlutHandles[i] = id;
        return i;
    }
    i = sTlutRegionFirst[type];
    best = sTlutCounts[i];
    locked = sTlutRegionsLocked;
    for (j = i + 1; j < sTlutRegionEnd[type]; j++) {
        if ((locked & (1ULL << j)) == 0 && sTlutCounts[j] > best) {
            best = sTlutCounts[j];
            i = j;
        }
    }
    mgr = pbg;
    slot = &sTlutHandles[i];
    hi = *slot >> 16;
    lo = *slot;
    if (hi != -1) {
        PbTextureObject *e = &PbTexDescAt(mgr, hi)->texinfo[(s16)lo];
        e->paletteRegion = e->region = -1;
    } else {
        sTlutSpecial[(s16)lo].handle = -1;
    }
    sTlutCounts[i] = 0;
    *slot = id;
    return i;
}

void pbSetupTextures(s32 id) {
    u8* lookup;
    MODELHEADER* desc;
    PbTextureObject* obj;
    s32 i;
    u32 width;
    u32 height;
    u8* data;
    PbTextureObject* texObjs;
    s32 bitsPerPixel;
    s32 texOffset;
    s32 objOffset;
    s32 formatOffset;
    s32 format;
    s32 paletteEntries;
    u8 unused[12];

    lookup = (u8 *)texfmt; /* texfmt[10 + type]: GX format, [15 + type]: palette bytes before the pixels, [20 + subtype]: format of unpaletted types */
    i = 0;
    texOffset = 0;
    objOffset = 0;
    desc = ((TEXDESCENT *)pbg->model_p)[id].header;
    texObjs = desc->texinfo;

    while ((u32)i < desc->romtex_cnt) {
        MBRomTexture* tex;
        MBRomTexture* texBase;
        s32 previousOffset;
        u32 currentData;
        MBRomTexture* previous;
        s32 j;
        u8 found;

        obj = (PbTextureObject*)((u8*)texObjs + objOffset);
        obj->region = -1;
        found = 0;
        obj->paletteRegion = -1;
        tex = (MBRomTexture*)((u8*)(texBase = desc->romtexs) +
                              texOffset);

        if ((tex->flags & 0x100) == 0) {
            j = 0;
            previousOffset = 0;
            while ((u32)j < (u32)i && !found) {
                previous = desc->romtexs;
                if ((currentData = (u32)tex->data) ==
                    (u32)(previous = (MBRomTexture*)((u8*)previous + previousOffset))->data) {
                    s32 paletteIndex = previous->index;
                    found = 1;
                    tex->index = paletteIndex;
                }
                j++;
                previousOffset += 0x10;
            }

            if (!found) {
                s32 type;
                s32 subtype;

                tex->index = (s16)i;
                type = tex->format >> 4;
                width = tex->width;
                height = tex->height;
                data = tex->data;
                subtype = tex->format & 7;

                if ((type & 8) != 0) {
                    if (type == 8) {
                        format = 0x13;
                    } else {
                        format = 0x14;
                    }
                } else {
                    if (type > 0) {
                        s32 loadedFormat;

                        formatOffset = type * 4;
                        {
                            u8* entry = lookup;
                            entry += formatOffset;
                            loadedFormat = ((s32*)entry)[10];
                        }
                        paletteEntries = 0x100;
                        format = loadedFormat;
                        if (loadedFormat == 0x14) {
                            paletteEntries = 0x10;
                        }
                        DCFlushRange(data, paletteEntries << 1);
                        GXInitTlutObj(&obj->tlutObject, data, 2,
                                     (u16)paletteEntries);
                        {
                            u8* entry = lookup;
                            entry += formatOffset;
                            data += ((s32*)entry)[15];
                        }
                    } else {
                        u8* subtypeEntry = lookup;
                        subtypeEntry += subtype * 4;
                        format = ((s32*)subtypeEntry)[20];
                    }
                }

                switch (format) {
                case 0x14:
                    bitsPerPixel = 4;
                    break;
                case 0x13:
                case 0x1B:
                    bitsPerPixel = 8;
                    break;
                case 2:
                    bitsPerPixel = 0x10;
                    break;
                }

                {
                    s32 imageBits = width * height;
                    s32 imageBytes;
                    imageBits = bitsPerPixel * imageBits;
                    imageBytes = imageBits / 8;
                    DCFlushRange(data, imageBytes);
                }
                if (bitsPerPixel <= 8) {
                    s32 paletteClass = 0;
                    if (bitsPerPixel == 8) {
                        paletteClass = 1;
                    }
                    GXInitTexObjCI(&obj->object, data, (u16)width, (u16)height,
                                   sTlutTexFormats[paletteClass], 1, 1, 0,
                                   sTlutNameBase[paletteClass]);
                } else {
                    GXInitTexObj(&obj->object, data, (u16)width, (u16)height, 5,
                                 1, 1, 0);
                }
                GXInitTexObjUserData(&obj->object, -1);
            }
        }
        i++;
        texOffset += 0x10;
        objOffset += 0x30;
    }
}

void pbResetTextures(void) {
    PBGLOBAL *obj;
    s32 i;

    obj = pbg;
    for (i = 0; i < obj->model_p->count; i++) {
        PBMODELINFO *e = &obj->model_p->info[i];
        if (e->unready == 0) {
            memset(e->header->texbits, 0, (e->header->romtex_cnt + 7) & ~7);
        }
    }
    tex_load_page = -1;
    tex_draw_page = -1;
    pb_last_tex = -1;
    pb_last_drawmode = -1;
    tex_last_width = -1;
    tex_last_height = -1;
}

void pbDeleteTexture(s32 texidx) {

}

void pbDeleteModelTextures(s32 model) {
    PBMODELINFO *ent = &pbg->model_p->info[model];
    MODELHEADER *obj;
    PbTextureObject *elems;
    u32 i;
    s32 slot;
    s32 s;

    if (ent->unready == 0) {
        obj = ent->header;
        elems = obj->texinfo;
        if (elems != NULL) {
            for (i = 0; i < obj->romtex_cnt; i++) {
                slot = s = elems[i].paletteRegion;
                if (s != -1) {
                    sTlutRegionsUsed &= ~(1ULL << slot);
                    sTlutRegionsLocked &= ~(1ULL << slot);
                    sTlutHandles[slot] = -1;
                }
            }
            for (i = 0; i < 21; i++) {
                if (sTlutOwners[i] >= elems && sTlutOwners[i] <= &elems[obj->romtex_cnt - 1]) {
                    sTlutOwners[i] = NULL;
                    sTlutKeys[i] = 0xFFFF;
                }
            }
        }
    }
}

void pbSetupTexture(s32 model) {
    PBMODELINFO *slot;
    s32 off;
    s8 id;
    MODELHEADER *obj;
    MBRomTexture *e;
    s32 add;
    u32 i;

    slot = &pbg->model_p->info[model];
    obj = slot->header;
    if (slot->unready > 7) {
        return;
    }
    add = (s32)obj->tex_start;
    id = model;
    for (i = 0; i < obj->romtex_cnt; i++) {
        off = i * sizeof(MBRomTexture);
        e = &obj->romtexs[i];
        e->index = -1;
        e->model = id;
        if (e->width < 1 || e->height < 1 || (e->flags & 0x100)) {
            e->flags |= 0x100;
            e->data = 0;
        } else {
            e->data = (void *)(add + (s32)e->data);
        }
    }
    pbSetupTextures(model);
}

void pbLoadLightMaps(void) {
    PBGLOBAL *pbg_p;
    s32 i;
    s32 found;
    PBMODELINFO *entry;
    s32 j;
    u16 base;

    found = 0;
    pbg_p = pbg;
    loading_lightmaps = 1;
    for (i = 0; i < pbg_p->model_p->count; i++) {
        entry = &pbg_p->model_p->info[i];
        if (entry->unready == 0 && entry->header->lmtex_num != 0) {
            base = entry->header->lmtex_first;
            for (j = 0; j < entry->header->lmtex_num; j++) {
                if (pbLoadTex((i << 16) | (u16)(base + j)) == 0) {
                    FatalErrorf("Lightmaps > %dK, %d/%d: %s", 0x200, j + 1, entry->header->lmtex_num, pbg_p->model_p->info[i].header);
                }
                found++;
            }
        }
    }
    if (found == 0) {
        pbLoadTex(0);
    }
    loading_lightmaps = 0;
}

void pbLoadPalettes(void) {
    s32 i;
    s32 *slot;

    if (sSpecialTlutState == 1) {
        DCFlushRange(sSpecialTlut16, 4);
        GXInitTlutObj(sTlutSpecial[0].object, sSpecialTlut16, 2, 0x10);
        DCFlushRange(sSpecialTlut256, 4);
        GXInitTlutObj(sTlutSpecial[1].object, sSpecialTlut256, 2, 0x100);
        sSpecialTlutState = 2;
    }
    if (sSpecialTlutState == 2 && *(slot = &sTlutSpecial[0].handle) == -1) {
        s32 id;
        *slot = pbAllocTlutRegion(0, 0xFFFF0000);
        id = *slot;
        sTlutRegionsLocked |= 1ULL << id;
        sNum16EntryPalettes++;
        GXLoadTlut(sTlutSpecial[0].object, id);
    }
    if (sSpecialTlutState == 0) {
        sSpecialTlut16 = AllocMem32(0x20);
        sSpecialTlut256 = AllocMem32(0x200);
        for (i = 0; i < 0x10; i++) {
            sSpecialTlut16[i] = (i << 11) | 0xFFF;
        }
        for (i = 0; i < 0x100; i++) {
            sSpecialTlut256[i] = (i << 7) | 0xFFF;
        }
        sTlutSpecial[1].handle = -1;
        sTlutSpecial[0].handle = -1;
        sSpecialTlutState = 1;
    }
}

s32 pbLoadTex(u32 texidx) {
    PBGLOBAL *mgr = pbg;
    u32 hi = texidx >> 16;
    u32 lo = texidx & 0xFFFF;
    u8 flag = 1;
    u8 dirty;
    MBRomTexture *item;
    PbTextureObject *elem;
    PbSpecialTlut *res;
    s32 type;
    s32 idx;
    s32 sub;
    s32 k;
    s32 i;
    s32 end;

    item = PbRomTexAt(mgr, texidx);
    if (mgr->model_p->info[hi].unready != 0 || (item->flags & 0x100)) {
        hi = 0;
        lo = 0;
        item = MBRomTexPtr(0);
    }
    if (loading_lightmaps == 0) {
        mgr->model_p->info[hi].header->texbits[lo] |= 1 << tex_load_page;
    }
    type = item->format >> 4;
    if (!(type & 8) && type <= 0) {
        return 1;
    }
    idx = item->model;
    sub = item->index;
    elem = PbTexDescAt(mgr, idx)->texinfo;
    elem += sub;
    if (type & 8) {
        dirty = 1;
        k = 1;
        if (type != 8) {
            k = 0;
            flag = 0;
        }
        res = &sTlutSpecial[k];
        if (res->handle == -1) {
            if (!flag) {
                sNum16EntryPalettes++;
            } else {
                sNum256EntryPalettes++;
            }
            res->handle = pbAllocTlutRegion(flag, 0xFFFF0000 | (u16)k);
            GXLoadTlut(res, res->handle);
            dirty = 0;
        }
        if (elem->region != res->handle) {
            GXInitTexObjTlut(elem, res->handle);
            elem->region = res->handle;
        }
    } else {
        dirty = 1;
        if (texfmt[type] == 0x14) {
            flag = 0;
        }
        if (elem->paletteRegion == -1) {
            if (!flag) {
                sNum16EntryPalettes++;
            } else {
                sNum256EntryPalettes++;
            }
            elem->paletteRegion = elem->region = pbAllocTlutRegion(flag, (u16)sub | (idx << 16));
            GXLoadTlut(elem->tlutObject, elem->paletteRegion);
            GXInitTexObjTlut(elem, elem->paletteRegion);
            dirty = 0;
        }
    }
    if (dirty) {
        i = sTlutRegionFirst[flag];
        end = sTlutRegionEnd[flag];
        for (; i < end; i++) {
            if (sTlutCounts[i] < 0xFF) {
                sTlutCounts[i]++;
            }
        }
        sTlutCounts[elem->region] = 0;
    }
    return 1;
}

s32 pbTexLoaded(s32 model, s32 index, s32 mask) {
    s32 i;
    s32 bit;
    mask &= pbg->model_p->info[model].header->texbits[index];
    if (mask != 0) {
        i = 0;
        bit = 1;
        while (i < 2) {
            if (mask & bit) {
                return i + 1;
            }
            bit <<= 1;
            i++;
        }
    }
    return 0;
}
void MBSetTexMipK(s32 k) {
    pbg->texture_p->mip_k = k;
}

s32 MBGetTexMipK(void) {
    return pbg->texture_p->mip_k;
}

void pbRemoveAllTextures(s32 level) {
    PBGLOBAL *p = pbg;

    sNum16EntryPalettes = 0;
    sNum256EntryPalettes = 0;
    memset(sTextureCacheEntries, 0, 0x24);
    for (model_count = lock_model_count[level]; p->model_p->count > model_count; model_count++) {
        pbDeleteModelTextures(model_count);
    }
}

void pbGetCurrentTextureDim(s32 *Width, s32 *Height) {
    *Width = sCurrentWidth;
    *Height = sCurrentHeight;
}

void pbSetTexture(s32 texidx, s32 Stage) {
    sSetTexture(texidx, Stage);
}

void pbResetTexture(void) {
    PBGLOBAL *p = pbg;
    if (p->texture_p == NULL) {
        p->texture_p = &pb_global_texture;
    }
    p->texture_p->last_tex = -1;
}

void pbInitTexture(void) {
    PBGLOBAL *p = pbg;
    p->texture_p = &pb_global_texture;
    p->texture_p->last_tex = -1;
    p->texture_p->mip_k = 0;
    p->texture_p->mip_l = 0;
    p->texture_p->mip_minfilter = 5;
    p->texture_p->mip_magfilter = 1;
    pbInitTlutRegions();
    pbTextureFormatTextureCache(0);
}

/* ---- .data ---- */
s32 texfmt[26] = {
    0, 0x14, 0x14, 0x13, 0x13,
    0, 2, 0, 2, 0,
    0, 0x14, 0x14, 0x13, 0x13,
    0, 0x20, 0x40, 0x200, 0x400,
    2, 2, 0, 1, 0, 0,
};
