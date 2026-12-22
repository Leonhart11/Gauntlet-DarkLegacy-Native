/* code/game/auxanim.c: 0x80018350-0x80019090 (Xbox AUXANIM.OBJ). */
#include "types.h"
#include "code/game/auxanim.h"
#include "code/mb/ml_error.h"
#include "code/mb/mb_struct.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/game/clock.h"
#include "code/mb/mb_particle.h"

/* Texture-mod and object-animation subsystem: animates special (scrolling,
 * cycling, fading) textures and object animation lists. Function and data names
 * are the Xbox AUXANIM.OBJ ones; DoTexScrollSub, DoTexFadeSub and
 * DoTexScroll2Sub have no GC body (inlined below). */

/* Xbox AUXANIM.OBJ data names. .bss 0x8023DE18 holds the five 0x58-byte records,
 * .sbss 0x80344310 the two ints. */
static TEXMOD special_texmods[5];
static int special_texmod_num;
static int texmod_scrollidx;


float CalcTexScroll(float fframe, float mframe, float nframes, int iframe, float* scalep);

/* Byte-swap helpers: InitPsysData and InitOAnimList swap little-endian file
 * data, like the other loaders. The names are descriptive (inlined; no symbol). */
static inline u16 OAnimSwapHalf(u16 value)
{
    u8* bytes = (u8*)&value;

    return (u16)(bytes[0] | (bytes[1] << 8));
}

static inline u32 OAnimSwapWord(u32 value)
{
    u32 result;
    u8* source = (u8*)&value;
    u8* destination = (u8*)&result;

#ifdef PLATFORM_PC /* the PC is little-endian too: nothing to swap */
    return value;
#endif
    destination[0] = source[3];
    destination[1] = source[2];
    destination[2] = source[1];
    destination[3] = source[0];
    return result;
}

static inline float PsysSwapFloat(float value)
{
    u32 result = OAnimSwapWord(*(u32*)&value);

    return *(float*)&result;
}

/* Xbox signature and parameter/local names (PDB). The result is
 * MBNewWorldPsys's, still in r3 (PS2 v0) after the flag store; AtreeNodeInit
 * stores it in anode->data. The local holding it is not in the PDB. */
struct mbnode* InitPsysData(struct mbnode* parent, struct WORLDPSYS* wpsys, float* e_dir)
{
    float Tmp_e_dir[3];
    int i;
    struct mbnode* node;

    for (i = 0; i < 3; i++) {
        Tmp_e_dir[i] = PsysSwapFloat(e_dir[i]);
    }
    node = MBNewWorldPsys(0, parent, wpsys, 1, 0, Tmp_e_dir);
    parent->flags |= 1;
    return node;
}

void DoSpecialTexmods(void)
{
    int i;
    TEXMOD* tm;
    void* p;
    u32 rate;
    int tex;

#ifdef PLATFORM_PC
    /* above 30 fps AFrame stays the same for several frames: "AFrame % rate == 0" (or rate 0) would step the
       animation on each of them */
    if (!pc_aframe_stepped) {
        return;
    }
#endif
    for (i = 0; i < special_texmod_num; i++) {
        tm = &special_texmods[i];
        rate = tm->rate;
        if ((int)rate <= 0 || AFrame % rate == 0) {
            tex = tm->texidx;
            if (tex >= 0) {
                p = MBRomTexPtr(tm->sourceidx + tm->frame);
                MBSetRomTexture(tex, p);
            }
            if (++tm->frame >= tm->nframes) {
                tm->frame = 0;
            }
        }
    }
}

void DelSpecialTexmod(int idx)
{
    if (idx < 0) {
        return;
    }
    if (idx >= special_texmod_num) {
        return;
    }
    special_texmods[idx].texidx = -1;
}

int AddSpecialTexmod(int dstmodel, char* dest, int srcmodel, char* source, int nframes, int rate)
{
    TEXMOD* tm;
    int slot;

    for (slot = 0; slot < special_texmod_num; slot++) {
        if (special_texmods[slot].texidx < 0) {
            break;
        }
    }
    if (slot >= special_texmod_num) {
        if (special_texmod_num >= 5) {
            Errorf("> Max %d Special Texmods", special_texmod_num);
            return -1;
        }
        slot = special_texmod_num++;
    }
    tm = &special_texmods[slot];
    tm->texidx = MBOX_FindTexture_Sub(dest, 0, dstmodel, dstmodel, 1);
    tm->sourceidx = MBOX_FindTexture_Sub(source, 0, srcmodel, srcmodel, 1);
    tm->nframes = (short)nframes;
    tm->startframe = 0;
    tm->rate = rate;
    tm->frame = 0;
    return slot;
}

void InitTexMod(TEXMOD* texmod, int model)
{
    int tex;
    int mode;
    void* p;
    MBRomTexture* t;
    int scrIdx;

    if (texmod->sourceidx == -4 || texmod->sourceidx == -5) {
        texmod->texidx = 0;
    }
    if (texmod->texidx >= 0) {
        tex = (texmod->texidx & 0xffff) | (model << 16);
    } else {
        tex = MBOX_FindTexture_Sub(texmod->name, 0, model, model, 1);
    }
    if (tex == 0) {
        Errorf("TEXMOD with 0 texidx, tex:%s srx:%s", texmod->name, texmod->sourcename);
        texmod->texidx = -1;
    } else {
        texmod->texidx = tex;
        mode = texmod->sourceidx;
        if (mode < 0) {
            switch (mode) {
            case -6:
                MBRomTexPtr(tex);
                MBOX_FindTexture(texmod->sourcename, 0);
                break;
            case -1:
                model = MBOX_FindTexture(texmod->sourcename, 0);
                MBCopyTexture(model, tex);
                texmod->sourceidx = model;
                break;
            case -3:
            case -2:
                if (texmod->atree != -1) {
                    break;
                }
                t = MBRomTexPtr(tex);
                if ((t->flags & 0x40) != 0) {
                    texmod->seqidx = t->TexShiftIdx;
                } else {
                    if ((scrIdx = texmod_scrollidx) >= 0x40) {
                        Errorf("> Max %d scrolling textures", scrIdx);
                    } else {
                        texmod_scrollidx = scrIdx + 1;
                        t->flags |= 0x40;
                        t->TexShiftIdx = scrIdx;
                        MB_tex_shift_tex[scrIdx].y0 = 0.0f;
                        MB_tex_shift_tex[scrIdx].y1 = 0.0f;
                        MB_tex_shift_tex[scrIdx].x0 = 1.0f;
                        MB_tex_shift_tex[scrIdx].x1 = 1.0f;
                        texmod->seqidx = (short)scrIdx;
                    }
                }
                break;
            }
        } else {
            if ((mode & 0xffff0000) == 0) {
                texmod->sourceidx = mode & 0xffff | model << 0x10;
            }
            p = MBRomTexPtr(texmod->sourceidx);
            MBSetRomTexture(tex, p);
        }
    }
}

/* Xbox DoTexScroll2Sub, inlined into DoTexModSub; writes MB_tex_shift_tex[idx].
 * Parameters (texmod, iframe, idx, V) and locals fframe, mul, nframes as in
 * the Xbox PDB. */
static inline void DoTexScroll2Sub(TEXMOD* texmod, int iframe, int idx, int V)
{
    f32 fframe = (f32)(iframe - texmod->startframe);
    f32 nframes = (f32)texmod->nframes;
    f32 mul = 1.0f;

    if (nframes < 0.0f) {
        nframes = -nframes;
        mul = -1.0f;
    }
    nframes = mul * CalcTexScroll(fframe, 0.0f, nframes, iframe, (float*)0);
    if (V) {
        MB_tex_shift_tex[idx].y1 = nframes;
    } else {
        MB_tex_shift_tex[idx].y0 = nframes;
    }
}

void DoTexModSub(TEXMOD* texmod)
{
    int mode;
    int tex;
    u32 rate;

    if (texmod->texidx < 0) {
        return;
    }
    rate = texmod->rate;
    if ((int)rate > 0 && AFrame % rate != 0) {
        return;
    }
#ifdef PLATFORM_PC
    if (!pc_aframe_stepped) {
        return;   /* see DoSpecialTexmods */
    }
#endif

    texmod->frame++;
    mode = texmod->nframes;
    if (mode < 0) {
        mode = -mode;
    }
    if (texmod->frame >= mode) {
        texmod->frame = 0;
    }

    mode = texmod->sourceidx;
    switch (mode) {
    case -2:
        DoTexScroll2Sub(texmod, texmod->frame, texmod->seqidx, 0);
        break;
    case -3:
        DoTexScroll2Sub(texmod, texmod->frame, texmod->seqidx, 1);
        break;
    case -6:
        break;
    default:
        tex = texmod->texidx;
        if (tex >= 0) {
            MBSetRomTexture(tex, MBRomTexPtr(mode + texmod->frame));
        }
        break;
    }
}


/* Xbox DoTexScrollSub, inlined into DoTexModSeqSub; parameters (node, texmod,
 * iframe, idx, V) and locals scale, scroll as in the Xbox PDB. ra/de/fr are not
 * PDB locals (passing the expressions directly changes main.dol). CalcTexScroll
 * runs as its own statement because it also writes `scale`, which the call
 * below reads. */
static inline void DoTexScrollSub(mbnode *node, TEXMOD* texmod, int iframe,
                                  int idx, int V)
{
    f32 scale;
    f32 scroll;
    f32 ra = (f32)texmod->rate;
    f32 de = (f32)(iframe - texmod->startframe);
    f32 fr = (f32)texmod->nframes;
    scroll = CalcTexScroll(de, ra, fr, iframe, &scale);
    if (V) {
        MBTreeSetUVScaleAdd(1.0f, 0.0f, scale, scroll, node, idx);
    } else {
        MBTreeSetUVScaleAdd(scale, scroll, 1.0f, 0.0f, node, idx);
    }
}

/* Xbox DoTexFadeSub, inlined into DoTexModSeqSub for both fade directions;
 * nframes ends up as the alpha (0..255). Parameters (node, texmod, iframe, idx,
 * fadeout) and locals fframe, nframes as in the Xbox PDB. idx (seqidx) is
 * unused: MBTreeSetAlpha always gets 1. */
static inline void DoTexFadeSub(mbnode *node, TEXMOD* texmod, int iframe,
                                int idx, int fadeout)
{
    f32 fframe = (f32)(iframe - texmod->startframe);
    f32 nframes = (f32)texmod->nframes;
    if (fframe <= 0.0f || nframes <= 0.0) {
        nframes = 0.0f;
    } else if (fframe >= nframes) {
        nframes = 1.0f;
    } else {
        nframes = fframe / nframes;
    }
    if (fadeout) {
        nframes = (f32)(1.0 - nframes);
    }
    nframes *= 255.0;
    MBTreeSetAlpha(node, (s32)nframes, 1);
}

void DoTexModSeqSub(mbnode *node, TEXMOD* texmod, int frame)
{
    s32 f;
    s32 d;

    if (texmod == NULL) {
        return;
    }
    switch (texmod->sourceidx) {
    case -2:
        DoTexScrollSub(node, texmod, frame, 1, 0);
        break;
    case -3:
        DoTexScrollSub(node, texmod, frame, 1, 1);
        break;
    case -4:
        DoTexFadeSub(node, texmod, frame, texmod->seqidx, 1);
        break;
    case -5:
        DoTexFadeSub(node, texmod, frame, texmod->seqidx, 0);
        break;
    case -6:
        break;
    default:
        d = frame - texmod->startframe;
        f = d;
        if (d < 0) {
            f = 0;
        } else {
            if (texmod->rate > 0) {
                f = f / texmod->rate;
            }
            if (f >= texmod->nframes) {
                f = texmod->nframes - 1;
            }
        }
        MBTreeSetAltTex(node, (u16)texmod->texidx, texmod->sourceidx + f, 1);
        break;
    }
}

/* needs #pragma opt_lifetimes off: without it CalcTexScroll splits t/d5 live ranges (t - lo leaves f1, d5 moves from f6 to f5) ; no pragma-free source found */
#pragma opt_lifetimes off
float CalcTexScroll(float fframe, float mframe, float nframes, int iframe, float* scalep)
{
    u8 unused[16];
    float result;
    int gt;
    float ret;
    float d4;
    float d5;
    float span;
    float scaled;
    double dret;
    int ih;

    gt = 0;
    if (mframe > nframes) {
        mframe = nframes;
        gt = 1;
    }
    if (0.0 == mframe) {
        ih = (int)nframes;
        ret = (float)((float)(iframe % ih) / nframes);
        result = 0.0f;
    } else {
        if (fframe <= 0.0) {
            ret = 0.0f;
            d5 = ret;
        } else if (fframe < mframe) {
            d5 = 1.0f;
            mframe = (float)(1.0 / mframe);
            nframes = (float)(nframes * mframe);
            ret = (float)((float)(fframe * mframe) * ((1.0 - nframes) - 2.0 * -nframes) + 2.0 * -nframes);
        } else if (gt) {
            ret = 0.0f;
            d5 = 1.0f;
        } else if (fframe < nframes) {
            fframe = (float)(fframe - mframe);
            span = (float)(nframes - mframe);
            mframe = (float)(1.0 / mframe);
            scaled = (float)(nframes * mframe);
            d4 = fframe / span;
            dret = 1.0 - scaled;
            ret = (float)(d4 * -dret + dret);
            d5 = (float)(d4 * (scaled - 1.0) + 1.0);
        } else if (fframe < nframes + mframe) {
            mframe = (float)(1.0 / mframe);
            dret = (float)(mframe * (float)(fframe - nframes));
            ret = (float)dret;
            d5 = (float)(nframes * mframe);
        } else {
            ret = 1.0f;
            d5 = (float)(nframes * (float)(1.0 / mframe));
        }
        result = (float)(d5 - ret);
    }
    if (scalep != 0) {
        *scalep = result;
    }
    return ret;
}
#pragma opt_lifetimes reset

void ResetTexmods(void)
{
    texmod_scrollidx = 0;
    special_texmod_num = 0;
    MBClearTexscroll();
}

static inline u32 ObjAnimDefaultTex(OANIM* node, int start, int end)
{
    if (start == end) {
        return node->tex;
    }
    return 0;
}

void DoObjAnimation(OANIM* oanim, mbnode *node, int seq, int frame)
{
    int start;
    int end;
    u32 tex;

    oanim = &oanim[seq];
    if (oanim->tex < 0) {
        MBTreeSetFlags(node, 1, 0);
    } else {
        MBTreeClearFlags(node, 1, 0);
        start = oanim->start;
        end = start + oanim->frames - 1;
        if (frame < start || frame > end) {
            tex = ObjAnimDefaultTex(oanim, start, end);
        } else {
            tex = (oanim->tex + frame) - start;
        }
        MBSetObject((void*)node, tex);
    }
}

void InitOAnimList(OANIMHDR* header, int model)
{
    int i;
    OANIM* p;

    if (header == 0) {
        FatalErrorC("Bad header passed in to InitOAnimList.", 0x804060);
    }
    p = (OANIM*)((char*)header + header->oanims);
    for (i = 0; i < header->numoanims; i++) {
        p[i].tex = OAnimSwapWord(p[i].tex);
        p[i].frames = OAnimSwapHalf(p[i].frames);
        p[i].start = OAnimSwapHalf(p[i].start);
    }
    for (i = 0; i < header->numoanims; i++, p++) {
        if (p->name[0] != '\0') {
            p->tex = MBOX_FindObject_Sub(p->name, model, model, -1);
            if (p->tex == -1) {
                Errorf("InitOAnimList: Unable to find %s (%d)", p->name, i);
            }
        } else {
            p->tex = -1;
        }
    }
}
