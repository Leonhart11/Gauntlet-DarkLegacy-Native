/*
 * code/game/anim_play.c: keyframe evaluation (Xbox anim_play.obj; same 9
 * functions, names by body: CalcAnimData is the wrapper around GetAnimAngXYZVal,
 * InitAnimInvDeltaTable fills the 256-entry invdelta table).
 *
 * .text       0x8000F628..0x80010A4C
 * extab       0x80005580..0x80005590
 * extabindex  0x80008890..0x800088A8
 */

#include "types.h"
#include "code/game/anim_play.h"
#include "code/mb/ml_fmath.h"


s32 GetAnimAngXYZVal(f32 frame, animdata* data, f32* tdata, u32* anim, s32 type, s32 count,
                     s32 numframes);

void ZeroAnimData(animdata* data)
{
    f32 zero = 0.0f;

    data->xpyr[0] = zero;
    data->xpyr[1] = zero;
    data->xpyr[2] = zero;
    data->xpos[0] = zero;
    data->xpos[1] = zero;
    data->xpos[2] = zero;
    data->xscale[0] = unitvector[0];
    data->xscale[1] = unitvector[1];
    data->xscale[2] = unitvector[2];
    data->pidx = -1;
    data->nidx = 0;
}

#define STUB(address, name) void name(void) {}

/* InitAnimData @0x8000F678 -- set seq, no keys (pidx -1, nidx 0, keycount -1),
 * the PYR and position channels to zero and the scale channels to unitvector. */
void InitAnimData(animdata* data, uptr animseq)
{
    f32 zero;

    data->seq = (void *)animseq;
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
    data->xscale[0] = unitvector[0];
    data->xscale[1] = unitvector[1];
    data->xscale[2] = unitvector[2];
    data->nscale[0] = unitvector[0];
    data->nscale[1] = unitvector[1];
    data->nscale[2] = unitvector[2];
    data->pscale[0] = unitvector[0];
    data->pscale[1] = unitvector[1];
    data->pscale[2] = unitvector[2];
}

/* CalcAnimData @0x8000F72C -- straight passthrough into GetAnimAngXYZVal. */
s32 CalcAnimData(f32 frame, animdata* data, f32* tdata, u32* anim, s32 type, s32 count,
                 s32 numframes)
{
    return GetAnimAngXYZVal(frame, data, tdata, anim, type, count, numframes);
}

/* InterpXYZ @0x8000F74C -- linear-interpolate a 3-vector by `frac`. */
void InterpXYZ(f32 frac, f32* xyz0, f32* xyz1, f32* res)
{
    s32 i;
    for (i = 0; i < 3; i++) {
        if (xyz0[i] != xyz1[i]) {
            res[i] = frac * (xyz1[i] - xyz0[i]) + xyz0[i];
        } else {
            res[i] = xyz0[i];
        }
    }
}

/* InterpPYR @0x8000F788 -- interpolate a 3-angle vector, wrapping each delta
 * into the shortest arc before blending. */
void InterpPYR(f32 frac, f32* pyr0, f32* pyr1, f32* res)
{
    s32 i;
    for (i = 0; i < 3; i++) {
        f32 av = pyr0[i];
        f32 bv = pyr1[i];

        if (av != bv) {
            bv = bv - av;
            if (bv > 3.141592654) {
                bv = bv - 6.283185308;
            }
            if (bv <= -3.141592654) {
                bv += 6.283185308;
            }
            res[i] = frac * bv + av;
        } else {
            res[i] = av;
        }
    }
}
/*
 * GetAnimAngXYZVal @0x8000F7F4 -- evaluate one node's anim channels at
 * `frame`, writing the PYR/XYZ/scale triples into `tdata`.  Channel records
 * are packed: a set bitmask in `type` (low 16 bits) selects which of the
 * nine channels carry data; TypeFlags maps channel slot to mask bit.
 * When the 0x2000 flag is set the records after key 0 hold per-channel byte
 * indices into the shared delta tables (CompressAng, CompressPos, CompressUnit) instead of
 * absolute floats.  The helpers GetPYR/GetXYZ/GetScale (+Comp variants), NextKey
 * and PrevKey are Xbox static functions of the same names (GetXYZDflt and
 * GetScaleDflt are not Xbox names).
 */

/* Xbox anim_play.obj: channel slot -> mask bit */
u32 TypeFlags[10] = {
    0x001, 0x002, 0x004, 0x010, 0x020, 0x040, 0x100, 0x200, 0x400, 0,
};
/* delta tables of the current anim header; .sbss is allocated in reverse
 * definition order (0x803441B8 down to 0x803441B0) */
f32* CompressAng;
f32* CompressPos;
f32* CompressUnit;
f32 invdelta[256]; /* Xbox anim_play.obj */

int PrevKey(u32* keys, s32 last, s32* keycount);
u32 NextKey(u32* keys, s32 first, s32 numframes);

/* Byte-swap a word through memory (anim data is little-endian). */
static inline u32 SwapWord(const u32* input)
{
#ifdef PLATFORM_PC /* the files are little-endian (PS2 tools), as the PC is: nothing to swap */
    return *input;
#endif
    union {
        u32 w;
        u8 b[4];
    } s, d;

    s.w = *input;
    d.b[0] = s.b[3];
    /* without the casts on these two lines GetAnimAngXYZVal's first inlined GetPYR
     * loop gets other registers */
    *(u8*)&d.b[1] = *(u8*)&s.b[2];
    *(u8*)&d.b[2] = s.b[1];
    d.b[3] = s.b[0];
    return d.w;
}

/* Byte swap through byte pointers: the two copies in PrevKey/NextKey keep their
 * loads and stores in order (the union form of SwapWord interleaves them). */
static inline u32 SwapKeyWord(const u32* input)
{
#ifdef PLATFORM_PC /* the files are little-endian (PS2 tools), as the PC is: nothing to swap */
    return *input;
#endif
    u32 s, d;
    u8* sp = (u8*)&s;
    u8* dp = (u8*)&d;

    s = *input;
    dp[0] = sp[3];
    dp[1] = sp[2];
    dp[2] = sp[1];
    dp[3] = sp[0];
    return d;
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
            dst[i] += SwapFloat(CompressAng[*src]);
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
            dst[i] += SwapFloat(CompressPos[*src]);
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
            dst[i] += SwapFloat(CompressUnit[*src]);
            n++;
            src++;
        }
    }
    return n;
}

s32 GetAnimAngXYZVal(f32 frame, animdata* data, f32* tdata, u32* anim, s32 type, s32 count,
                     s32 numframes)
{
    u8 unused0[4];
    s32 pidx = data->pidx;
    s32 nidx = data->nidx;
    s32 keycount = data->keycount;
    u32* keys = anim;
    u32* mask = TypeFlags;
    f32* cpyr = data->ppyr;
    f32* ppyr = data->npyr;
    f32* tpos = tdata + 4;
    f32* cxyz = data->ppos;
    f32* pxyz = data->npos;
    f32* tscale = tdata + 8;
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

    if (type & 0x4000) {
        n = GetPYR(tdata, (f32*)anim, type, 0, mask);
        n = GetXYZ(tpos, (f32*)anim, type, n, mask);
        GetScale(tscale, (f32*)anim, type, n, mask);
        data->pidx = 0;
        return 1;
    }
    if (0.0 == frame) {
        if (pidx != 0 || nidx != 0) {
        anim += (numframes + 31) >> 5;
        n = GetPYR(cpyr, (f32*)anim, type, 0, mask);
        tdata[0] = cpyr[0];
        tdata[1] = cpyr[1];
        tdata[2] = cpyr[2];
        ppyr[0] = cpyr[0];
        ppyr[1] = cpyr[1];
        ppyr[2] = cpyr[2];
        n = GetXYZ(cxyz, (f32*)anim, type, n, mask);
        tpos[0] = cxyz[0];
        tpos[1] = cxyz[1];
        tpos[2] = cxyz[2];
        pxyz[0] = cxyz[0];
        pxyz[1] = cxyz[1];
        pxyz[2] = cxyz[2];
        GetScale(cscale, (f32*)anim, type, n, mask);
        tscale[0] = cscale[0];
        tscale[1] = cscale[1];
        tscale[2] = cscale[2];
        pscale[0] = cscale[0];
        pscale[1] = cscale[1];
        pscale[2] = cscale[2];
        data->pidx = 0;
        data->nidx = 0;
        if (type & 0x2000) {
            data->keycount = -1;
        } else {
            data->keycount = 0;
        }
        return 1;
        }
    } else {
    anim += (numframes + 31) >> 5;
    if (pidx < 0) {
        n = GetPYR(cpyr, (f32*)anim, type, 0, mask);
        ppyr[0] = cpyr[0];
        ppyr[1] = cpyr[1];
        ppyr[2] = cpyr[2];
        n = GetXYZ(cxyz, (f32*)anim, type, n, mask);
        pxyz[0] = cxyz[0];
        pxyz[1] = cxyz[1];
        pxyz[2] = cxyz[2];
        GetScale(cscale, (f32*)anim, type, n, mask);
        pscale[0] = cscale[0];
        pscale[1] = cscale[1];
        pscale[2] = cscale[2];
        pidx = 0;
        nidx = 0;
        if (type & 0x2000) {
            keycount = -1;
        } else {
            keycount = 0;
        }
    }
    comp = type & 0x2000;
    if (comp) {
        anim += count;
    }
    {

        while (nidx < frame) {
        if (nidx > pidx) {
            cpyr[0] = ppyr[0];
            cpyr[1] = ppyr[1];
            cpyr[2] = ppyr[2];
            cxyz[0] = pxyz[0];
            cxyz[1] = pxyz[1];
            cxyz[2] = pxyz[2];
            cscale[0] = pscale[0];
            cscale[1] = pscale[1];
            cscale[2] = pscale[2];
            pidx = nidx;
        }
        next = NextKey(keys, nidx, numframes);
        if (next >= 0) {
            nidx = next;
            keycount++;
            if (comp) {
                rec = (u8*)anim + keycount * count;
                n = GetPYRComp(ppyr, rec, type, 0, mask);
                n = GetXYZComp(pxyz, rec + n, type, n, mask);
                GetScaleComp(pscale, rec + n, type, n, mask);
            } else {
                n = GetPYRDflt(ppyr, (f32*)anim + keycount * count, type, 0, mask, 0.0f);
                n = GetXYZDflt(pxyz, (f32*)anim + keycount * count, type, n, mask, 0.0f);
                GetScaleDflt(pscale, (f32*)anim + keycount * count, type, n, mask, 1.0f);
            }
        } else {
            frame = nidx;
        }
        }
    }
    {

        while (pidx > frame) {
        if (pidx < nidx) {
            ppyr[0] = cpyr[0];
            ppyr[1] = cpyr[1];
            ppyr[2] = cpyr[2];
            pxyz[0] = cxyz[0];
            pxyz[1] = cxyz[1];
            pxyz[2] = cxyz[2];
            pscale[0] = cscale[0];
            pscale[1] = cscale[1];
            pscale[2] = cscale[2];
            nidx = pidx;
        }
        next = PrevKey(keys, pidx, &keycount);
        if (next >= 0) {
            pidx = next;
            if (comp) {
                rec = (u8*)anim + keycount * count;
                n = GetPYRComp(cpyr, rec, type, 0, mask);
                n = GetXYZComp(cxyz, rec + n, type, n, mask);
                GetScaleComp(cscale, rec + n, type, n, mask);
            } else {
                n = GetPYRDflt(cpyr, (f32*)anim + keycount * count, type, 0, mask, 0.0f);
                n = GetXYZDflt(cxyz, (f32*)anim + keycount * count, type, n, mask, 0.0f);
                GetScaleDflt(cscale, (f32*)anim + keycount * count, type, n, mask, 1.0f);
            }
        } else {
            frame = pidx;
        }
        }
    }
    if (pidx < nidx && nidx - frame > 0.125) {
        diff = nidx - pidx;
        if (diff < 256) {
            t = (frame - pidx) * invdelta[diff];
        } else {
            t = (frame - pidx) / diff;
        }
        for (i = 0; i < 3; i++) {
            f32 dang = ppyr[i] - cpyr[i];

            if (dang > -1.570796327 && dang < 1.570796327) {
                tdata[i] = dang * t + cpyr[i];
            } else {
                tdata[i] = cpyr[i];
            }
        }
        for (i = 0; i < 3; i++) {
            tpos[i] = t * (pxyz[i] - cxyz[i]) + cxyz[i];
        }
        for (i = 0; i < 3; i++) {
            tscale[i] = t * (pscale[i] - cscale[i]) + cscale[i];
        }
    } else {
        tdata[0] = ppyr[0];
        tdata[1] = ppyr[1];
        tdata[2] = ppyr[2];
        tpos[0] = pxyz[0];
        tpos[1] = pxyz[1];
        tpos[2] = pxyz[2];
        tscale[0] = pscale[0];
        tscale[1] = pscale[1];
        tscale[2] = pscale[2];
    }
    {

        for (i = 0; i < 3; i++) {
        f64 v = tdata[i];

        if (v > 3.141592654) {
            v -= 6.283185308;
        } else {
            v = v <= -3.141592654 ? 6.283185308 + v : v;
        }
        tdata[i] = v;
        }
    }
    data->pidx = pidx;
    data->nidx = nidx;
    data->keycount = keycount;
    return 1;
    }
    return 0;
}
/* PrevKey @0x80010850 -- scan `last` bits of a byte-swapped bitfield; return
 * the index of the highest set bit and store the total set count via `keycount`. */
int PrevKey(u32* keys, s32 last, s32* keycount)
{
    u32 word;
    s32 lastidx = 0;
    s32 i = 0;
    s32 count = 0;
    s32 bit = 0;

    word = SwapKeyWord(keys);
    while (1) {
        if (i >= last) {
            break;
        }
        if ((word & (1 << bit)) != 0) {
            count++;
            lastidx = i;
        }
        bit++;
        if (bit >= 32) {
            keys++;
            word = SwapKeyWord(keys);
            bit = 0;
        }
        i++;
    }
    *keycount = count;
    return lastidx;
}

/* NextKey @0x80010904 -- return the index of the next set bit strictly
 * after `first` in the byte-swapped bitfield, or -1 if none within `numframes`. */
u32 NextKey(u32* keys, s32 first, s32 numframes)
{
    u32 word;
    u32 result;
    u32 bit;

    bit = first + 1;
    result = bit;
    if ((s32)bit >= numframes) {
        return 0xFFFFFFFF;
    }
    {
        while ((s32)bit >= 32) {
            keys++;
            bit -= 0x20;
            numframes -= 0x20;
        }
        word = SwapKeyWord(keys);
        while (1) {
            if ((word & (1 << bit)) != 0) {
                return result;
            }
            bit++;
            if ((s32)bit >= numframes) {
                return 0xFFFFFFFF;
            }
            if ((s32)bit >= 32) {
                keys++;
                bit -= 0x20;
                numframes -= 0x20;
                word = SwapKeyWord(keys);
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
