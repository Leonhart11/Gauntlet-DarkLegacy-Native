/* game/anim/anim_play.c: 0x8000F628-0x80010A4C. From sabishii-bit's Gauntlet decomp (game/anim/anim_play.c), names mapped to this project's symbols. */
/*
 * anim_play.c -- GCN anim_play.obj scaffold.
 *
 * Function identity is pinned by the Xbox PDB roster and direct call shape:
 * CalcAnimData is the wrapper around GetAnimAngXYZVal, while the final
 * function constructs the 256-entry inverse-delta table.
 *
 * .text       0x8000F628..0x80010A4C
 * extab       0x80005580..0x80005590
 * extabindex  0x80008890..0x800088A8
 */

#include "types.h"
#include "game/ps2/ml_fmath.h"


/*
 * Per-node anim channel state. Xbox: struct animdata (0xA0): three channel
 * groups (PYR, position, scale), each with the p(revious) and n(ext) keyframe
 * values and an x vector used as the transition source by CalcAnimation.
 * The u32 after each f32[3] is the unused fourth lane of the Xbox f32[4].
 */
typedef struct AnimData {
    u32 seq;          /* 0x00 */
    u32 used;          /* 0x04 */
    s16 pidx;         /* 0x08 */
    s16 nidx;        /* 0x0A */
    s32 keycount;         /* 0x0C */
    f32 ppyr[3];        /* 0x10 */
    u32 unk1C;          /* 0x1C */
    f32 npyr[3];        /* 0x20 */
    u32 unk2C;          /* 0x2C */
    f32 xpyr[3];       /* 0x30 */
    u32 unk3C;          /* 0x3C */
    f32 ppos[3];         /* 0x40 */
    u32 unk4C;          /* 0x4C */
    f32 npos[3];     /* 0x50 */
    u32 unk5C;          /* 0x5C */
    f32 xpos[3];       /* 0x60 */
    u32 unk6C;          /* 0x6C */
    f32 pscale[3];       /* 0x70 */
    u32 unk7C;          /* 0x7C */
    f32 nscale[3];   /* 0x80 */
    u32 unk8C;          /* 0x8C */
    f32 xscale[3];       /* 0x90 */
    u32 unk9C;          /* 0x9C */
} AnimData;

s32 GetAnimAngXYZVal(f32 frame, AnimData* data, f32* pose, u32* keydata, s32 flags, s32 keysize,
                     s32 numframes);

void ZeroAnimData(AnimData* data)
{
    f32 zero = 0.0f;

    data->xpyr[0] = zero;
    data->xpyr[1] = zero;
    data->xpyr[2] = zero;
    data->xpos[0] = zero;
    data->xpos[1] = zero;
    data->xpos[2] = zero;
    data->xscale[0] = gOneVector[0];
    data->xscale[1] = gOneVector[1];
    data->xscale[2] = gOneVector[2];
    data->pidx = -1;
    data->nidx = 0;
}

#define STUB(address, name) void name(void) {}

/* InitAnimData @0x8000F678 -- reset one node's anim-data block to defaults:
 * clear the pose channels to zero and the scale channels to gOneVector. */
void InitAnimData(AnimData* data, u32 arg)
{
    f32 zero;

    data->seq = arg;
    data->pidx = 0xFFFF;
    data->nidx = 0;
    data->keycount = 0xFFFFFFFF;
    zero = 0.0f;
    data->xpyr[0] = zero;
    data->xpyr[1] = zero;
    data->xpyr[2] = zero;
    data->npyr[0] = zero;
    data->npyr[1] = zero;
    data->npyr[2] = zero;
    data->ppyr[0] = zero;
    data->ppyr[1] = zero;
    data->ppyr[2] = zero;
    data->xpos[0] = zero;
    data->xpos[1] = zero;
    data->xpos[2] = zero;
    data->npos[0] = zero;
    data->npos[1] = zero;
    data->npos[2] = zero;
    data->ppos[0] = zero;
    data->ppos[1] = zero;
    data->ppos[2] = zero;
    data->xscale[0] = gOneVector[0];
    data->xscale[1] = gOneVector[1];
    data->xscale[2] = gOneVector[2];
    data->nscale[0] = gOneVector[0];
    data->nscale[1] = gOneVector[1];
    data->nscale[2] = gOneVector[2];
    data->pscale[0] = gOneVector[0];
    data->pscale[1] = gOneVector[1];
    data->pscale[2] = gOneVector[2];
}

/* CalcAnimData @0x8000F740 -- straight passthrough into GetAnimAngXYZVal. */
s32 CalcAnimData(f32 frame, AnimData* data, f32* pose, u32* keydata, s32 flags, s32 keysize,
                 s32 numframes)
{
    return GetAnimAngXYZVal(frame, data, pose, keydata, flags, keysize, numframes);
}

/* InterpXYZ @0x8000F74C -- linear-interpolate a 3-vector by `frac`. */
void InterpXYZ(f32 frac, f32* a, f32* b, f32* out)
{
    s32 i;
    for (i = 0; i < 3; i++) {
        if (a[i] != b[i]) {
            out[i] = frac * (b[i] - a[i]) + a[i];
        } else {
            out[i] = a[i];
        }
    }
}

/* InterpPYR @0x8000F788 -- interpolate a 3-angle vector, wrapping each delta
 * into the shortest arc before blending. */
void InterpPYR(f32 frac, f32* a, f32* b, f32* out)
{
    s32 i;
    for (i = 0; i < 3; i++) {
        f32 av = a[i];
        f32 bv = b[i];

        if (av != bv) {
            bv = bv - av;
            if (bv > 3.141592654) {
                bv = bv - 6.283185308;
            }
            if (bv <= -3.141592654) {
                bv += 6.283185308;
            }
            out[i] = frac * bv + av;
        } else {
            out[i] = av;
        }
    }
}
/*
 * GetAnimAngXYZVal @0x8000F7F4 -- evaluate one node's anim channels at
 * `frame`, writing the PYR/XYZ/scale triples into `pose`.  Channel records
 * are packed: a set bitmask in `flags` (low 16 bits) selects which of the
 * nine channels carry data; TypeFlags maps channel slot to mask bit.
 * When the 0x2000 flag is set the records after key 0 hold per-channel byte
 * indices into the shared delta tables (AnimPYRDeltas/B4/B0) instead of
 * absolute floats.  Xbox locals: GetPYR/GetXYZ/GetScale (+Comp variants),
 * NextKey (NextKey) and PrevKey (PrevKey).
 */

/* Xbox anim_play.obj: channel slot -> mask bit */
u32 TypeFlags[10] = {
    0x001, 0x002, 0x004, 0x010, 0x020, 0x040, 0x100, 0x200, 0x400, 0,
};
/* delta tables of the current anim header; .sbss is allocated in reverse
 * definition order (0x803441B8 down to 0x803441B0) */
f32* AnimPYRDeltas;
f32* AnimXYZDeltas;
f32* AnimScaleDeltas;
f32 invdelta[256]; /* Xbox anim_play.obj */

int PrevKey(u32* bits, s32 n, s32* out);
u32 NextKey(u32* bits, s32 start, s32 total);

/* Byte-swap a word through memory (anim data is little-endian). */
static inline u32 SwapWord(const u32* input)
{
    union {
        u32 w;
        u8 b[4];
    } s, d;

    s.w = *input;
    *(volatile u8*)&d.b[0] = *(volatile u8*)&s.b[3];
    *(volatile u8*)&d.b[1] = *(volatile u8*)&s.b[2];
    *(volatile u8*)&d.b[2] = *(volatile u8*)&s.b[1];
    *(volatile u8*)&d.b[3] = *(volatile u8*)&s.b[0];
    return d.w;
}

static inline f32 SwapFloat(f32 v)
{
    u32 w;

    w = SwapWord((u32*)&v);
    return *(f32*)&w;
}

static inline s32 GetPYR(f32* dst, f32* src, s32 flags, s32 n, u32* mask)
{
    s32 i;

    for (i = 0; i < 3; i++) {
        if ((s16)flags & mask[i]) {
            dst[i] = SwapFloat(src[n]);
            n++;
        } else {
            dst[i] = 0.0f;
        }
    }
    return n;
}

static inline s32 GetPYRComp(f32* dst, u8* src, s32 flags, s32 n, u32* mask)
{
    s32 i;

    for (i = 0; i < 3; i++) {
        if ((s16)flags & mask[i]) {
            dst[i] += SwapFloat(AnimPYRDeltas[*src]);
            n++;
            src++;
        }
    }
    return n;
}

static inline s32 GetXYZ(f32* dst, f32* src, s32 flags, s32 n, u32* mask)
{
    s32 i;

    for (i = 0; i < 3; i++) {
        if ((s16)flags & mask[i + 3]) {
            dst[i] = SwapFloat(src[n]);
            n++;
        } else {
            dst[i] = 0.0f;
        }
    }
    return n;
}

static inline s32 GetXYZComp(f32* dst, u8* src, s32 flags, s32 n, u32* mask)
{
    s32 i;

    for (i = 0; i < 3; i++) {
        if ((s16)flags & mask[i + 3]) {
            dst[i] += SwapFloat(AnimXYZDeltas[*src]);
            n++;
            src++;
        }
    }
    return n;
}

static inline s32 GetScale(f32* dst, f32* src, s32 flags, s32 n, u32* mask)
{
    s32 i;

    for (i = 0; i < 3; i++) {
        if ((s16)flags & mask[i + 6]) {
            dst[i] = SwapFloat(src[n]);
            n++;
        } else {
            dst[i] = 1.0f;
        }
    }
    return n;
}

static inline s32 GetPYRDflt(f32* dst, f32* src, s32 flags, s32 n, u32* mask, f32 dflt)
{
    s32 i;

    for (i = 0; i < 3; i++) {
        if ((s16)flags & mask[i]) {
            dst[i] = SwapFloat(src[n]);
            n++;
        } else {
            dst[i] = dflt;
        }
    }
    return n;
}

static inline s32 GetXYZDflt(f32* dst, f32* src, s32 flags, s32 n, u32* mask, f32 dflt)
{
    s32 i;

    for (i = 0; i < 3; i++) {
        if ((s16)flags & mask[i + 3]) {
            dst[i] = SwapFloat(src[n]);
            n++;
        } else {
            dst[i] = dflt;
        }
    }
    return n;
}

static inline s32 GetScaleDflt(f32* dst, f32* src, s32 flags, s32 n, u32* mask, f32 dflt)
{
    s32 i;

    for (i = 0; i < 3; i++) {
        if ((s16)flags & mask[i + 6]) {
            dst[i] = SwapFloat(src[n]);
            n++;
        } else {
            dst[i] = dflt;
        }
    }
    return n;
}

static inline s32 GetScaleComp(f32* dst, u8* src, s32 flags, s32 n, u32* mask)
{
    s32 i;

    for (i = 0; i < 3; i++) {
        if ((s16)flags & mask[i + 6]) {
            dst[i] += SwapFloat(AnimScaleDeltas[*src]);
            n++;
            src++;
        }
    }
    return n;
}

s32 GetAnimAngXYZVal(f32 frame, AnimData* data, f32* pose, u32* keydata, s32 flags, s32 keysize,
                     s32 numframes)
{
    u8 unused0[4];
    s32 curkey = data->pidx;
    s32 prevkey = data->nidx;
    s32 keynum = data->keycount;
    u32* bits = keydata;
    u32* mask = TypeFlags;
    f32* cpyr = data->ppyr;
    f32* ppyr = data->npyr;
    f32* oxyz = pose + 4;
    f32* cxyz = data->ppos;
    f32* pxyz = data->npos;
    f32* oscale = pose + 8;
    f32* cscale = data->pscale;
    f32* pscale = data->nscale;
    s32 comp;
    u8* rec;
    s32 n;
    s32 next;
    s32 diff;
    s32 i;
    f32 t;
    u8 unused[16];

    if (flags & 0x4000) {
        n = GetPYR(pose, (f32*)keydata, flags, 0, mask);
        n = GetXYZ(oxyz, (f32*)keydata, flags, n, mask);
        GetScale(oscale, (f32*)keydata, flags, n, mask);
        data->pidx = 0;
        return 1;
    }
    if (0.0 == frame) {
        if (curkey != 0 || prevkey != 0) {
        keydata += (numframes + 31) >> 5;
        n = GetPYR(cpyr, (f32*)keydata, flags, 0, mask);
        pose[0] = cpyr[0];
        pose[1] = cpyr[1];
        pose[2] = cpyr[2];
        ppyr[0] = cpyr[0];
        ppyr[1] = cpyr[1];
        ppyr[2] = cpyr[2];
        n = GetXYZ(cxyz, (f32*)keydata, flags, n, mask);
        oxyz[0] = cxyz[0];
        oxyz[1] = cxyz[1];
        oxyz[2] = cxyz[2];
        pxyz[0] = cxyz[0];
        pxyz[1] = cxyz[1];
        pxyz[2] = cxyz[2];
        GetScale(cscale, (f32*)keydata, flags, n, mask);
        oscale[0] = cscale[0];
        oscale[1] = cscale[1];
        oscale[2] = cscale[2];
        pscale[0] = cscale[0];
        pscale[1] = cscale[1];
        pscale[2] = cscale[2];
        data->pidx = 0;
        data->nidx = 0;
        if (flags & 0x2000) {
            data->keycount = -1;
        } else {
            data->keycount = 0;
        }
        return 1;
        }
    } else {
    keydata += (numframes + 31) >> 5;
    if (curkey < 0) {
        n = GetPYR(cpyr, (f32*)keydata, flags, 0, mask);
        ppyr[0] = cpyr[0];
        ppyr[1] = cpyr[1];
        ppyr[2] = cpyr[2];
        n = GetXYZ(cxyz, (f32*)keydata, flags, n, mask);
        pxyz[0] = cxyz[0];
        pxyz[1] = cxyz[1];
        pxyz[2] = cxyz[2];
        GetScale(cscale, (f32*)keydata, flags, n, mask);
        pscale[0] = cscale[0];
        pscale[1] = cscale[1];
        pscale[2] = cscale[2];
        curkey = 0;
        prevkey = 0;
        if (flags & 0x2000) {
            keynum = -1;
        } else {
            keynum = 0;
        }
    }
    comp = flags & 0x2000;
    if (comp) {
        keydata += keysize;
    }
    {

        while (prevkey < frame) {
        if (prevkey > curkey) {
            cpyr[0] = ppyr[0];
            cpyr[1] = ppyr[1];
            cpyr[2] = ppyr[2];
            cxyz[0] = pxyz[0];
            cxyz[1] = pxyz[1];
            cxyz[2] = pxyz[2];
            cscale[0] = pscale[0];
            cscale[1] = pscale[1];
            cscale[2] = pscale[2];
            curkey = prevkey;
        }
        next = NextKey(bits, prevkey, numframes);
        if (next >= 0) {
            prevkey = next;
            keynum++;
            if (comp) {
                rec = (u8*)keydata + keynum * keysize;
                n = GetPYRComp(ppyr, rec, flags, 0, mask);
                n = GetXYZComp(pxyz, rec + n, flags, n, mask);
                GetScaleComp(pscale, rec + n, flags, n, mask);
            } else {
                n = GetPYRDflt(ppyr, (f32*)keydata + keynum * keysize, flags, 0, mask, 0.0f);
                n = GetXYZDflt(pxyz, (f32*)keydata + keynum * keysize, flags, n, mask, 0.0f);
                GetScaleDflt(pscale, (f32*)keydata + keynum * keysize, flags, n, mask, 1.0f);
            }
        } else {
            frame = prevkey;
        }
        }
    }
    {

        while (curkey > frame) {
        if (curkey < prevkey) {
            ppyr[0] = cpyr[0];
            ppyr[1] = cpyr[1];
            ppyr[2] = cpyr[2];
            pxyz[0] = cxyz[0];
            pxyz[1] = cxyz[1];
            pxyz[2] = cxyz[2];
            pscale[0] = cscale[0];
            pscale[1] = cscale[1];
            pscale[2] = cscale[2];
            prevkey = curkey;
        }
        next = PrevKey(bits, curkey, &keynum);
        if (next >= 0) {
            curkey = next;
            if (comp) {
                rec = (u8*)keydata + keynum * keysize;
                n = GetPYRComp(cpyr, rec, flags, 0, mask);
                n = GetXYZComp(cxyz, rec + n, flags, n, mask);
                GetScaleComp(cscale, rec + n, flags, n, mask);
            } else {
                n = GetPYRDflt(cpyr, (f32*)keydata + keynum * keysize, flags, 0, mask, 0.0f);
                n = GetXYZDflt(cxyz, (f32*)keydata + keynum * keysize, flags, n, mask, 0.0f);
                GetScaleDflt(cscale, (f32*)keydata + keynum * keysize, flags, n, mask, 1.0f);
            }
        } else {
            frame = curkey;
        }
        }
    }
    if (curkey < prevkey && prevkey - frame > 0.125) {
        diff = prevkey - curkey;
        if (diff < 256) {
            t = (frame - curkey) * invdelta[diff];
        } else {
            t = (frame - curkey) / diff;
        }
        for (i = 0; i < 3; i++) {
            f32 d = ppyr[i] - cpyr[i];

            if (d > -1.570796327 && d < 1.570796327) {
                pose[i] = d * t + cpyr[i];
            } else {
                pose[i] = cpyr[i];
            }
        }
        for (i = 0; i < 3; i++) {
            oxyz[i] = t * (pxyz[i] - cxyz[i]) + cxyz[i];
        }
        for (i = 0; i < 3; i++) {
            oscale[i] = t * (pscale[i] - cscale[i]) + cscale[i];
        }
    } else {
        pose[0] = ppyr[0];
        pose[1] = ppyr[1];
        pose[2] = ppyr[2];
        oxyz[0] = pxyz[0];
        oxyz[1] = pxyz[1];
        oxyz[2] = pxyz[2];
        oscale[0] = pscale[0];
        oscale[1] = pscale[1];
        oscale[2] = pscale[2];
    }
    {

        for (i = 0; i < 3; i++) {
        f64 v = pose[i];

        if (v > 3.141592654) {
            v -= 6.283185308;
        } else {
            v = v <= -3.141592654 ? 6.283185308 + v : v;
        }
        pose[i] = v;
        }
    }
    data->pidx = curkey;
    data->nidx = prevkey;
    data->keycount = keynum;
    return 1;
    }
    return 0;
}
/* PrevKey @0x80010850 -- scan `n` bits of a byte-swapped bitfield; return
 * the index of the highest set bit and store the total set count via `out`. */
int PrevKey(u32* bits, s32 n, s32* out)
{
    u32 word;
    s32 last = 0;
    s32 i = 0;
    s32 count = 0;
    s32 bit = 0;
    volatile union {
        u32 w;
        u8 b[4];
    } d0, s0, d1, s1;
    u8 unused[16];

    s0.w = *bits;
    d0.b[0] = s0.b[3];
    d0.b[1] = s0.b[2];
    d0.b[2] = s0.b[1];
    d0.b[3] = s0.b[0];
    word = d0.w;
    while (1) {
        if (i >= n) {
            break;
        }
        if ((word & (1 << bit)) != 0) {
            count++;
            last = i;
        }
        bit++;
        if (bit >= 32) {
            bits++;
            s1.w = *bits;
            d1.b[0] = s1.b[3];
            d1.b[1] = s1.b[2];
            d1.b[2] = s1.b[1];
            d1.b[3] = s1.b[0];
            word = d1.w;
            bit = 0;
        }
        i++;
    }
    *out = count;
    return last;
}

/* NextKey @0x80010904 -- return the index of the next set bit strictly
 * after `start` in the byte-swapped bitfield, or -1 if none within `total`. */
u32 NextKey(u32* bits, s32 start, s32 total)
{
    u32 word;
    u32 result;
    u32 bit;
    volatile union {
        u32 w;
        u8 b[4];
    } d0, s0, d1, s1;
    u8 unused[16];

    bit = start + 1;
    result = bit;
    if ((s32)bit >= total) {
        return 0xFFFFFFFF;
    }
    {
        while ((s32)bit >= 32) {
            bits++;
            bit -= 0x20;
            total -= 0x20;
        }
        s0.w = *bits;
        d0.b[0] = s0.b[3];
        d0.b[1] = s0.b[2];
        d0.b[2] = s0.b[1];
        d0.b[3] = s0.b[0];
        word = d0.w;
        while (1) {
            if ((word & (1 << bit)) != 0) {
                return result;
            }
            bit++;
            if ((s32)bit >= total) {
                return 0xFFFFFFFF;
            }
            if ((s32)bit >= 32) {
                bits++;
                bit -= 0x20;
                total -= 0x20;
                s1.w = *bits;
                d1.b[0] = s1.b[3];
                d1.b[1] = s1.b[2];
                d1.b[2] = s1.b[1];
                d1.b[3] = s1.b[0];
                word = d1.w;
            }
            result++;
        }
    }
}

#undef STUB

void InitAnimInvDeltaTable(void)
{
    s32 i;

    invdelta[0] = 0.0f;
    for (i = 1; i < 256; i++) {
        invdelta[i] = 1.0 / (f32)i;
    }
}
