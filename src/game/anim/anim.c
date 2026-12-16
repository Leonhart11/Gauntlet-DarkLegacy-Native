/* game/anim/anim.c: 0x8000E8E8-0x8000F628. From sabishii-bit's Gauntlet decomp (game/anim/anim.c), names mapped to this project's symbols. */
#include "game/ps2/ml_error.h"
#include "game/anim/anim.h"
#include "game/ps2/ml_fmath.h"
#include "game/anim/anim_play.h"
/*
 * anim.c -- GCN ANIM.OBJ scaffold.
 *
 * The front seam is AnimInit calling anim_play's InitAnimInvDeltaTable.  The
 * back seam is the ZeroAnimData body at 0x8000F628, which starts anim_play.
 *
 * .text       0x8000E8E8..0x8000F628
 * extab       0x80005548..0x80005580
 * extabindex  0x8000883C..0x80008890
 */

#include "types.h"
#include "game/enemy/enemy.h"
#include "game/game/clock.h"

f32 AnimTimeScale; /* Xbox ANIM.OBJ */
s32 InitAnim(f32 time, animinfo* info, s32 seq, s32 frame, s32 active);
f32 floorf(f32 x);                     /* 0x800EAA1C */
f32 fabsf(f32 x);
s32 CalcAnimInfo(animinfo* info);
s32 CalcAnimation();                   /* 0x8000F534 */

void AnimInit(void)
{
    AnimTimeScale = 0.033333335f;
    InitAnimInvDeltaTable();
}

#define STUB(address, name) void name(void) {}

void InitAnimInfo(animinfo* info, u8 flags)
{
    info->animseq = 0;
    info->numframes = 0;
    info->setpanim = 1;
    info->flags = flags;
    info->transfrac = 0.0f;
    info->frame = 0.0f;
    info->animseq0 = 0;
    info->active = 0;
    info->starttime = 0.0f;
    info->transtime = 0.0f;
    info->animscale = 1.0f;
    info->seqscale = 1.0f;
    info->atime = 0.0f;
    info->repeat = 0;
    info->stage = 0;
    if (info->animheader != NULL) {
        InitAnim(0.0f, info, 0, 0, 1);
    }
}

/* the sequence record completed for this TU; AnimateTree only needs fixpos,
 * the signed halfword at +0x26 tested at 8000ECD8 (PDB atreeseq.fixpos) */
typedef struct atreeseq {
    char name[0x20];
    s16 numframes;
    s16 framerate;
    s16 repeat;
    s16 fixpos;
    s16 ntexmods;
    s16 flags;
    void* texmods;
} SEQVIEW;

/* SetupAnimHeader @0x8000E994 -- byte-swap the animheader's first 7 words
 * (loaded little-endian), then relocate its 5 section pointers to absolute
 * addresses in `dst` (in place when dst is NULL). */
static inline u32 swapw(u32 w)
{
    u32 out;
    u8* s = (u8*)&w;
    u8* d = (u8*)&out;
    d[0] = s[3];
    d[1] = s[2];
    d[2] = s[1];
    d[3] = s[0];
    return out;
}

int* SetupAnimHeader(int* hdr, int* dst)
{
    int* p = (int*)(int)hdr;
    p[0] = swapw(p[0]);
    p[1] = swapw(p[1]);
    p[2] = swapw(p[2]);
    p[3] = swapw(p[3]);
    p[4] = swapw(p[4]);
    p[5] = swapw(p[5]);
    p[6] = swapw(p[6]);
    if (dst == NULL) {
        dst = p;
    }
    dst[0] = p[0] + (int)hdr;
    dst[1] = p[1] + (int)hdr;
    dst[2] = p[2] + (int)hdr;
    dst[3] = p[3] + (int)hdr;
    dst[4] = p[4] + (int)hdr;
    dst[5] = p[5];
    dst[6] = p[6];
    return dst;
}

s32 AnimDone(animinfo* anim)
{
    if ((anim->stage & 0xFF) != 0) {
        return 1;
    }
    return 0;
}

/* AnimateTree @0x8000EB70 -- per-frame drive of one animinfo: advance it, then
 * (re)start sequence `seq` if the `mode` policy calls for it, and report a bit
 * mask of what happened (1=restarted, 2=looped/finished, 4=holding, 8=event). */
u32 AnimateTree(f32 time, animinfo* info, s32 seq, s32 frame, s32 mode)
{
    s32 result = 0;
    s32 restart = 0;
    s32 status;
    s32 curseq;
    s32 done;
    s32 rep;
    u8 unused[8];

    AnimPYRDeltas = ((f32 **)info->animheader)[0];
    AnimXYZDeltas = ((f32 **)info->animheader)[1];
    AnimScaleDeltas = ((f32 **)info->animheader)[2];
    status = CalcAnimInfo(info);
    curseq = info->animseq;
    done = ((info->stage & 0xFF) == 0xFF) ? 1 : 0;
    rep = info->repeat;
    switch (mode) {
    case 0:
        if (done && seq != curseq) {
            restart = 1;
        }
        break;
    case 1:
        if (done) {
            restart = 1;
        }
        break;
    case 2:
        if (done || seq != curseq) {
            restart = 1;
        }
        break;
    case 3:
    default:
        restart = 1;
        break;
    }
    if (restart) {
        s32 initret;

        if (!done ||
            (f64)info->starttime < (f64)info->atime - 0.0333333333) {
            info->starttime = (f32)((f64)info->atime - 0.0333333333);
        }
        if ((initret = InitAnim(time, info, seq, frame, 1)) <= 0) {
            FatalErrorf("Init Anim Failed: %d NEXT: %d MAX: %d", initret, seq, info->numseqs);
        }
        if ((info->seqheader[curseq].fixpos & 1) != 0) {
            result |= 8;
        }
        result |= 1;
    }
    if (((result & 1) != 0 || status == 0xF) && CalcAnimInfo(info) == 0xF) {
        CalcAnimInfo(info);
    }
    if (result != 0 && (done || (info->stage & 0xFF) == 0xFF)) {
        result |= 2;
    }
    if ((rep != 0 || seq == curseq) && done) {
        result |= 4;
    }
    return result;
}
/* InitAnim @0x8000ED70 -- start playback of sequence `seq` on `info`, seeding
 * scale, frame, start/trans times.  Returns 0 if the tree has no sequences. */
s32 InitAnim(f32 time, animinfo* info, s32 seq, s32 frame, s32 active)
{
    struct atreeseq* s;
    s16 nf;
    s16 rep;
    f32 sc;

    if (seq >= info->numseqs) {
        ErrorPrintf("Init Anim: seq %d > Max %d Using 0", seq, info->numseqs - 1);
        if (info->numseqs < 1) {
            return 0;
        }
        seq = 0;
    }
    info->atime = gClockTime;
    info->active = (s16)active;
    s = info->seqheader + seq;
    nf = s->numframes;
    rep = s->repeat;
    if (s->framerate > 0) {
        info->seqscale = (f32)((f64)s->framerate * 0.0333333333 *
                               (f64)info->animscale);
    } else {
        info->seqscale = info->animscale;
    }
    if (frame > nf) {
        frame = 0;
    }
    sc = info->seqscale * AnimTimeScale;
    info->frame = (f32)frame;
    if (time) {
        info->starttime =
            (f32)((f64)-(info->frame * sc - info->atime) - 0.0333333333);
        info->transtime =
            (f32)((f64)(info->atime + time) - 0.0333333333);
    } else {
        info->starttime = -(info->frame * sc - info->atime);
        info->transtime = 0.0f;
    }
    info->setpanim = 1;
    info->transfrac = 0.0f;
    info->animseq0 = info->animseq;
    info->animseq = seq;
    info->stage &= 0xFFFFF000;
    info->repeat = rep;
    info->numframes = nf;
    return 1;
}
/* CalcAnimInfo @0x8000EF18 -- advance one animinfo along the game clock:
 * step/quantize the frame, honour looping/one-shot, and cross-fade the
 * transition fraction while the trans window is open. */
s32 CalcAnimInfo(animinfo* info)
{
    f32 scf;
    f32 inv;
    f32 t;
    f32 fl;
    u8 unused1[16];
    f32 d;
    u8 unused2[8];
    s32 nf;

    if (info == NULL) {
        return 0;
    }
    info->atime = gClockTime;
    if (info->setpanim == 2) {
        info->setpanim = 0;
    }
    if ((info->stage & 0xFF) == 0xFF) {
        if ((info->stage & 0x100) != 0) {
            info->stage = info->stage & 0xFFFFFF00;
        } else {
            return 0;
        }
    }
    if (info->active == 0) {
        return 0;
    }
    nf = *(s16*)((u8*)info->seqheader + info->animseq * 0x30 + 0x20); /* cast view kept: typed form changes codegen */
    if (nf == 0) {
        info->active = 0;
        info->stage |= 0xFF;
        info->starttime = info->atime;
        return 0;
    }
    scf = info->seqscale * AnimTimeScale;
    inv = (f32)(1.0 / (f64)scf);
    if (info->transtime > info->atime) {
        info->transfrac = (info->atime - info->starttime) /
                          (info->transtime - info->starttime);
    } else {
    if (info->animseq0 != info->animseq) {
        info->starttime = -(info->frame * scf - info->atime);
        info->transtime = 0.0f;
        info->transfrac = 0.0f;
        info->animseq0 = info->animseq;
        info->setpanim = 1;
    }
    fl = info->atime - info->starttime;
    t = fl * inv;
    fl = floorf((f32)(0.5 + t));
    if ((info->flags & 2) == 0 ||
        (d = t - fl, *(u32*)&d &= 0x7FFFFFFF, (f64)d < 0.125) ||
        scf < AnimTimeScale) {
        t = fl;
    }
    if ((f64)t >= 0.5 + (f64)(f32)(nf - 1)) {
        info->stage |= 0xFF;
        info->frame = (f32)(nf - 1);
        if (info->repeat != 0) {
            info->starttime = info->atime;
            info->stage |= 0x100;
            info->setpanim = 1;
            return 15;
        }
        info->stage &= 0xFFFFFEFF;
        info->transfrac = 0.0f;
        return 0;
    }
    if (t < 0.0f) {
        t = 0.0f;
    }
    info->frame = t;
    }
    return 1;
}
/* SetupAnimHeader @0x8000F184 -- snap an animinfo to sequence `seq`, frame
 * interpolated across [lo,hi], and cache the animheader's first three words. */
s32 AnimateTreeFrame(f32 time, animinfo* info, s32 seq, s32 lo, s32 hi)
{
    if (seq >= info->numseqs) {
        return 0;
    }
    if (seq != info->animseq) {
        info->starttime = info->atime;
        info->animseq = seq;
    }
    info->numframes =
        *(s16*)((u8*)info->seqheader + info->animseq * 0x30 + 0x20); /* cast view kept: typed form changes codegen */
    info->transfrac = 0.0f;
    if (hi > lo) {
        info->frame = time * (f32)(hi - lo) + (f32)lo;
    } else {
        info->frame = (f32)lo;
    }
    if (info->frame > (f32)(info->numframes - 1)) {
        info->frame = (f32)(info->numframes - 1);
    }
    time = info->frame;
    if (time < 0.0f) {
        info->frame = 0.0f;
    }
    info->transtime = 0.0f;
    info->setpanim = 1;
    AnimPYRDeltas = ((f32 **)info->animheader)[0];
    AnimXYZDeltas = ((f32 **)info->animheader)[1];
    AnimScaleDeltas = ((f32 **)info->animheader)[2];
    return 1;
}

/* DoAnimation @0x8000F2D8 -- evaluate one tree node's animation for this
 * frame: locate the (byte-swapped) key data, blend the pose, and build the
 * output transform (or the identity when the node has no animation). */
u32 DoAnimation(int* node, animinfo* info, f32* outmtx, s32* outrot,
                f32* posoff)
{
    animseqinfo* key;
    void* data;
    u32 flags;
    u32 next;
    s32 pose[12];
    union WordBytes {
        u32 w;
        u8 b[4];
    };
    volatile union WordBytes sd;
    volatile union WordBytes so;
    u16 flagRaw;
    u16 nextRaw;
    u8* bytes;
    u8 unused[16];

    if (*(u32*)node == 0) {
        return 0;
    }
    key = (animseqinfo*)(*node + info->animseq * sizeof(animseqinfo));
    so.w = key->animidx;
    sd.b[0] = so.b[3];
    sd.b[1] = so.b[2];
    sd.b[2] = so.b[1];
    sd.b[3] = so.b[0];
    data = (void*)(((s32*)info->animheader)[3] + sd.w);
    flagRaw = key->type;
    bytes = (u8*)&flagRaw;
    flags = (u16)(bytes[0] | (bytes[1] << 8));
    nextRaw = key->size;
    bytes = (u8*)&nextRaw;
    next = (u16)(bytes[0] | (bytes[1] << 8));
    if (info->setpanim != 0) {
        ((AnimData*)node)->pidx = -1;
        ((AnimData*)node)->nidx = 0;
        info->setpanim = 2;
    }
    if ((flags & 0xFFF) == 0) {
        if (outmtx != NULL) {
            CopyMat3(gIdentityMatrix, outmtx);
            if (posoff != NULL) {
                outmtx[0xC] = posoff[0];
                outmtx[0xD] = posoff[1];
                outmtx[0xE] = posoff[2];
            } else {
                outmtx[0xC] = 0.0f;
                outmtx[0xD] = 0.0f;
                outmtx[0xE] = 0.0f;
            }
        }
        ZeroAnimData((AnimData*)node);
    } else if (CalcAnimation(node, pose, data, info, flags, next) != 0) {
        if (outmtx != NULL) {
            if ((flags & 0x8000) != 0) {
                CreatePYRMatrix(outmtx, (f32*)pose);
            } else {
                CreateRYPMatrix(outmtx, (f32*)pose);
            }
            if (posoff != NULL) {
                outmtx[0xC] = *(f32*)&pose[4] + posoff[0];
                outmtx[0xD] = *(f32*)&pose[5] + posoff[1];
                outmtx[0xE] = *(f32*)&pose[6] + posoff[2];
            } else {
                outmtx[0xC] = *(f32*)&pose[4];
                outmtx[0xD] = *(f32*)&pose[5];
                outmtx[0xE] = *(f32*)&pose[6];
            }
            if (outrot != NULL) {
                *(f32*)&outrot[0] = *(f32*)&pose[8];
                *(f32*)&outrot[1] = *(f32*)&pose[9];
                *(f32*)&outrot[2] = *(f32*)&pose[10];
            }
        }
        if (!info->transfrac) {
            *(f32*)&node[0xC] = *(f32*)&pose[0];
            *(f32*)&node[0xD] = *(f32*)&pose[1];
            *(f32*)&node[0xE] = *(f32*)&pose[2];
            *(f32*)&node[0x18] = *(f32*)&pose[4];
            *(f32*)&node[0x19] = *(f32*)&pose[5];
            *(f32*)&node[0x1A] = *(f32*)&pose[6];
            *(f32*)&node[0x24] = *(f32*)&pose[8];
            *(f32*)&node[0x25] = *(f32*)&pose[9];
            *(f32*)&node[0x26] = *(f32*)&pose[10];
        }
    }
    return flags;
}

/* CalcAnimation @0x8000F534 -- evaluate the atree pose, blending the three
 * transform channels by transfrac, then mirror if the seq's flag bit is set. */
s32 CalcAnimation(register u8* mtx, register u8* pose, u32* p3,
                  register animinfo* info, u32 p5, s32 p6)
{
    s32 ok;
    register u8* poseLocal = pose;
    register u8* pyrMtx = mtx + 48;
    register f32* pyr = (f32*)(pose + 16);
    register u8* xyzMtx = mtx + 96;
    register f32* xyz = (f32*)(pose + 32);
    register u8* xyzMtx2 = mtx + 144;
    f32 tf;

    tf = info->transfrac;
    ok = GetAnimAngXYZVal(info->frame, (AnimData*)mtx, (f32*)pose, p3, p5, p6,
                          info->numframes);
    if (ok != 0) {
        if (0.0 != (f64)tf) {
            InterpPYR(tf, (f32*)pyrMtx, (f32*)poseLocal, (f32*)poseLocal);
            InterpXYZ(tf, (f32*)xyzMtx, pyr, pyr);
            InterpXYZ(tf, (f32*)xyzMtx2, xyz, xyz);
        }
        if ((info->flags & 1) != 0) {
            ((f32*)poseLocal)[1] = -((f32*)poseLocal)[1];
            ((f32*)poseLocal)[2] = -((f32*)poseLocal)[2];
            *pyr = -*pyr;
            *xyz = -*xyz;
        }
    }
    return ok;
}

#undef STUB
