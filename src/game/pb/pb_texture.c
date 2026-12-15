/* game/pb/pb_texture.c: 0x800c6ad4-0x800c79e4, merged from 17 single-function units. */
#include "common.h"

/* ---- types ---- */
typedef struct GXTlutRegion {
    s32 unk[4];
} GXTlutRegion;
typedef GXTlutRegion *(*GXTlutRegionCallback)(u32 name);

/* GC ROM texture record (0x10 bytes) */
typedef struct PbRomTexture {
    u8 format;
    s8 model;
    u16 flags;
    void *data;
    u16 _unk08;
    u16 width;
    u16 height;
    s16 index;
} PbRomTexture;

/* 0x30-byte GX texture entry: GXTexObj + GXTlutObj + region selectors */
typedef struct PbTextureObject {
    u8 object[0x20];
    u8 tlutObject[0xC];
    s8 region;
    s8 paletteRegion;
    u8 _pad2E[2];
} PbTextureObject;

typedef struct MODELHEADER {
    u8 _pad00[0x48];
    u32 romtex_cnt;
    u8 _pad4c[0x0c];
    PbRomTexture *romtexs;
    u8 _pad5c[0x14];
    s32 dataShift;
    u8 _pad74[4];
    u8 *texbits;
    u16 lmtex_first;
    u16 lmtex_num;
    PbTextureObject *texinfo;
} MODELHEADER;

typedef struct PBMODELINFO {
    MODELHEADER *header;
    s32 geo_size;
    s32 tex_size;
    s32 unready;
} PBMODELINFO;

typedef struct TEXDESCENT {
    u32 key;
    MODELHEADER *header;
    u32 unk8;
    u32 unkC;
} TEXDESCENT;

typedef struct PBGLOBAL_MODEL {
    s32 count;
    PBMODELINFO info[1];
} PBGLOBAL_MODEL;

typedef struct PBGLOBAL_TEXTURE {
    u8 _pad00[0x2b0];
    s32 last_tex;
    s32 mip_k;
    s32 mip_l;
    s32 mip_minfilter;
    s32 mip_magfilter;
    u8 _pad2c4[4];
} PBGLOBAL_TEXTURE;

typedef struct PBGLOBAL {
    u8 _pad00[0x30];
    PBGLOBAL_MODEL *model_p;
    u8 _pad34[0x0c];
    PBGLOBAL_TEXTURE *texture_p;
} PBGLOBAL;

typedef struct PbSpecialTlut {
    u8 object[0xC];
    s32 handle;
} PbSpecialTlut;

/* ---- externs ---- */
extern PBGLOBAL *gWinGlobals;
extern s32 texfmt[];  /* defined at the end: .data 0x801283C0 */
/* ---- sdata ---- */
s32 sCurrentWidth = 256;
s32 sCurrentHeight = 256;
s32 sTexPage = -1;
s32 sPrevTexPage = -1;
s32 lbl_80343F80 = -1;
s32 lbl_80343F84 = -1;
s32 lbl_80343F88 = -1;
s32 lbl_80343F8C = -1;
extern s32 mbox_num_models;
extern s32 mbox_locked_models[];

/* ---- data ---- */
extern s32 texfmt[];
const u64 sTlutRegionMasks[2] = { 0x000000000000FFFFULL, 0x00007FFFFFFF0000ULL };
const s32 sTlutRegionFirst[2] = { 0, 0x10 };
const s32 sTlutRegionEnd[2] = { 0x10, 0x2F };
const s32 sTlutTexFormats[2] = { 8, 9 };
const s32 sTlutNameBase[2] = { 0, 0x10 };

void DCFlushRange(void *addr, u32 nBytes);
void GXInitTlutRegion(GXTlutRegion *region, s32 addr, s32 size);
GXTlutRegionCallback GXSetTlutRegionCallback(GXTlutRegionCallback cb);
void GXInitTexObj(void *obj, void *image, u16 w, u16 h, s32 fmt, s32 wrapS, s32 wrapT, u8 mipmap);
void GXInitTexObjCI(void *obj, void *image, u16 w, u16 h, s32 fmt, s32 wrapS, s32 wrapT, u8 mipmap, s32 tlut);
void GXInitTexObjUserData(void *obj, s32 arg);
void GXInitTexObjTlut(void *obj, s32 tlut);
void GXInitTlutObj(void *tlut, void *lut, s32 fmt, u16 n);
void GXLoadTlut(void *tlut, s32 region);
void *AllocMem32(s32 size);
void *memset(void *, int, unsigned long);
void FatalErrorf(const char *fmt, ...);
void *MBRomTexPtr(s32);
void sSetTexture(s32 arg0, s32 arg1);
void pbTextureFormatTextureCache(s32);
s32 pbAllocTlutRegion(u8 type, u32 id);
s32 pbLoadTex(u32 id);
void pbDeleteModelTextures(s32 idx);
void pbInitTlutRegions(void);
void pbSetupTextures(s32 id);

static inline MODELHEADER *PbTexDescAt(PBGLOBAL *mgr, s32 i) {
    return *(MODELHEADER **)((u8 *)mgr->model_p + i * 16 + 4);
}

static inline PbRomTexture *PbRomTexAt(PBGLOBAL *mgr, u32 id) {
    s32 hi = id >> 16;
    s32 lo = id & 0xFFFF;
    return &(*(MODELHEADER **)((u8 *)mgr->model_p + hi * 16 + 4))->romtexs[lo];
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
u32 sTexPageCur[2];
u32 sTexPageStart[2];
s32 sDefaultTexIndex;
u16 *sSpecialTlut256;
u16 *sSpecialTlut16;
u64 sTlutRegionsLocked;
u64 sTlutRegionsUsed;

/* ---- bss ---- */
static u8 sTlutCounts[0x30];
static GXTlutRegion sTlutRegions[0x2F];
static u32 sTlutHandles[0x83];
static PbTextureObject *sTlutOwners[21];
static u16 sTlutKeys[21];
static PbSpecialTlut sTlutSpecial[2];
static PBGLOBAL_TEXTURE sDefaultCtx __attribute__((aligned(8)));
static u8 sScratch[0x28];

/* ===== 0x800C6AD4 ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
#pragma opt_loop_invariants off
#pragma opt_strength_reduction on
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
#pragma pop

/* ===== 0x800C6BA0 ===== */
static GXTlutRegion *sTlutRegionCallback(u32 name) {
    return &sTlutRegions[name];
}

/* ===== 0x800C6BB4 ===== */
#pragma push
#pragma optimize_for_size on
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
    mgr = gWinGlobals;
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
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x800C6DC8 ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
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

    lookup = (u8 *)texfmt;
    i = 0;
    texOffset = 0;
    objOffset = 0;
    desc = ((TEXDESCENT *)gWinGlobals->model_p)[id].header;
    texObjs = desc->texinfo;

    while ((u32)i < desc->romtex_cnt) {
        PbRomTexture* tex;
        PbRomTexture* texBase;
        s32 previousOffset;
        u32 currentData;
        PbRomTexture* previous;
        s32 j;
        u8 found;

        obj = (PbTextureObject*)((u8*)texObjs + objOffset);
        obj->region = -1;
        found = 0;
        obj->paletteRegion = -1;
        tex = (PbRomTexture*)((u8*)(texBase = desc->romtexs) +
                              texOffset);

        if ((tex->flags & 0x100) == 0) {
            j = 0;
            previousOffset = 0;
            while ((u32)j < (u32)i && !found) {
                previous = desc->romtexs;
                if ((currentData = (u32)tex->data) ==
                    (u32)(previous = (PbRomTexture*)((u8*)previous + previousOffset))->data) {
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
                            loadedFormat = *(s32*)(entry + 0x28);
                        }
                        paletteEntries = 0x100;
                        if ((format = loadedFormat, loadedFormat == 0x14)) {
                            paletteEntries = 0x10;
                        }
                        DCFlushRange(data, paletteEntries << 1);
                        GXInitTlutObj(&obj->tlutObject, data, 2,
                                     (u16)paletteEntries);
                        {
                            u8* entry = lookup;
                            entry += formatOffset;
                            data += *(s32*)(entry + 0x3C);
                        }
                    } else {
                        u8* subtypeEntry = lookup;
                        subtypeEntry += subtype * 4;
                        format = *(s32*)(subtypeEntry + 0x50);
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
                    s32 paletteClass;
                    paletteClass = 0;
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
#pragma pop

/* ===== 0x800C702C ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void pbResetTextures(void) {
    PBGLOBAL *obj;
    s32 i;

    obj = gWinGlobals;
    for (i = 0; i < obj->model_p->count; i++) {
        PBMODELINFO *e = &obj->model_p->info[i];
        if (e->unready == 0) {
            memset(e->header->texbits, 0, (e->header->romtex_cnt + 7) & ~7);
        }
    }
    sTexPage = -1;
    sPrevTexPage = -1;
    lbl_80343F88 = -1;
    lbl_80343F8C = -1;
    lbl_80343F80 = -1;
    lbl_80343F84 = -1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x800C70C4 ===== */
void pbDeleteTexture(void) {

}

/* ===== 0x800C70C8 ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void pbDeleteModelTextures(s32 idx) {
    PBMODELINFO *ent = &gWinGlobals->model_p->info[idx];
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
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x800C7214 ===== */
#pragma push
#pragma exceptions on
#pragma opt_strength_reduction off
void pbSetupTexture(s32 idx) {
    PBMODELINFO *slot;
    s32 off;
    s8 id;
    MODELHEADER *obj;
    PbRomTexture *e;
    s32 add;
    u32 i;

    slot = &gWinGlobals->model_p->info[idx];
    obj = slot->header;
    if (slot->unready > 7) {
        return;
    }
    add = obj->dataShift;
    id = idx;
    for (i = 0; i < obj->romtex_cnt; i++) {
        off = i * sizeof(PbRomTexture);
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
    pbSetupTextures(idx);
}
#pragma opt_strength_reduction reset
#pragma pop

/* ===== 0x800C72DC ===== */
#pragma push
#pragma exceptions on
#pragma opt_strength_reduction off
void pbLoadLightMaps(void) {
    PBGLOBAL *mgr;
    s32 i;
    s32 found;
    PBMODELINFO *entry;
    s32 j;
    u16 base;

    found = 0;
    mgr = gWinGlobals;
    loading_lightmaps = 1;
    for (i = 0; i < mgr->model_p->count; i++) {
        entry = &mgr->model_p->info[i];
        if (entry->unready == 0 && entry->header->lmtex_num != 0) {
            base = entry->header->lmtex_first;
            for (j = 0; j < entry->header->lmtex_num; j++) {
                if (pbLoadTex((i << 16) | (u16)(base + j)) == 0) {
                    FatalErrorf("Lightmaps > %dK, %d/%d: %s", 0x200, j + 1, entry->header->lmtex_num, mgr->model_p->info[i].header);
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
#pragma opt_strength_reduction reset
#pragma pop

/* ===== 0x800C73E0 ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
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
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x800C7558 ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 pbLoadTex(u32 id) {
    PBGLOBAL *mgr = gWinGlobals;
    u32 hi = id >> 16;
    u32 lo = id & 0xFFFF;
    u8 flag = 1;
    u8 dirty;
    PbRomTexture *item;
    PbTextureObject *elem;
    PbSpecialTlut *res;
    s32 type;
    s32 idx;
    s32 sub;
    s32 k;
    s32 i;
    s32 end;

    item = PbRomTexAt(mgr, id);
    if (mgr->model_p->info[hi].unready != 0 || (item->flags & 0x100)) {
        hi = 0;
        lo = 0;
        item = MBRomTexPtr(0);
    }
    if (loading_lightmaps == 0) {
        mgr->model_p->info[hi].header->texbits[lo] |= 1 << sTexPage;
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
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x800C780C ===== */
#pragma push
#pragma optimize_for_size on
s32 pbTexLoaded(s32 arg0, s32 arg1, s32 arg2) {
    s32 i;
    s32 bit;
    arg2 &= gWinGlobals->model_p->info[arg0].header->texbits[arg1];
    if (arg2 != 0) {
        i = 0;
        bit = 1;
        while (i < 2) {
            if (arg2 & bit) {
                return i + 1;
            }
            bit <<= 1;
            i++;
        }
    }
    return 0;
}
#pragma optimize_for_size reset
#pragma pop
void MBSetTexMipK(s32 arg0) {
    gWinGlobals->texture_p->mip_k = arg0;
}

s32 MBGetTexMipK(void) {
    return gWinGlobals->texture_p->mip_k;
}

/* ===== 0x800C7884 ===== */
#pragma push
#pragma optimize_for_size on
#pragma exceptions on
void pbRemoveAllTextures(s32 arg0) {
    PBGLOBAL *p = gWinGlobals;

    sNum16EntryPalettes = 0;
    sNum256EntryPalettes = 0;
    memset(sScratch, 0, 0x24);
    for (mbox_num_models = mbox_locked_models[arg0]; p->model_p->count > mbox_num_models; mbox_num_models++) {
        pbDeleteModelTextures(mbox_num_models);
    }
}
#pragma pop

/* ===== 0x800C7914 ===== */
void pbGetCurrentTextureDim(s32 *arg0, s32 *arg1) {
    *arg0 = sCurrentWidth;
    *arg1 = sCurrentHeight;
}

/* ===== 0x800C7928 ===== */
void pbSetTexture(s32 arg0, s32 arg1) {
    sSetTexture(arg0, arg1);
}

/* ===== 0x800C7948 ===== */
void pbResetTexture(void) {
    PBGLOBAL *p = gWinGlobals;
    if (p->texture_p == NULL) {
        p->texture_p = &sDefaultCtx;
    }
    p->texture_p->last_tex = -1;
}

/* ===== 0x800C7974 ===== */
void pbInitTexture(void) {
    PBGLOBAL *p = gWinGlobals;
    p->texture_p = &sDefaultCtx;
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
