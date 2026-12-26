/* Animation playback: Xbox ANIM.OBJ. .text 0x8000E8E8..0x8000F628 (splits.txt);
 * anim_play.c follows from ZeroAnimData on. The Xbox object's AnimSeqType,
 * AnimCompressSetup, AnimateTreeFrameInterp2, FreezeAnim and UnFreezeAnim
 * have no GC copy; AnimateTreeFrame (Xbox: AnimateTreeFrameInterp(info, seq,
 * frame, frame, 0)) only exists inlined in AnimateATreeFrame. */
#include "code/mb/ml_error.h"
#include "code/game/anim.h"
#include "code/mb/ml_fmath.h"
#include "code/game/anim_play.h"
#include "types.h"
#include "code/game/enemy.h"
#include "code/game/clock.h"
#include "code/game/atree.h"
#include "game/libc.h"

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

f32 AnimTimeScale; /* Xbox ANIM.OBJ */
s32 InitAnim(f32 transtime, animinfo* info, s32 seq, s32 transframe, s32 active);
s32 CalcAnimInfo(animinfo* info);
s32 CalcAnimation();                   /* 0x8000F534 */

void AnimInit(void)
{
    AnimTimeScale = 0.033333335f;
    InitAnimInvDeltaTable();
}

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


/* SetupAnimHeader @0x8000E994 -- byte-swap the animheader's first 7 words
 * (loaded little-endian), then relocate its 5 section pointers to absolute
 * addresses in `newheader` (in place when newheader is NULL). */
static inline u32 swapw(u32 w)
{
#ifdef PLATFORM_PC /* the files are little-endian (PS2 tools), as the PC is: nothing to swap */
    return w;
#endif
    u32 out;
    u8* s = (u8*)&w;
    u8* d = (u8*)&out;
    d[0] = s[3];
    d[1] = s[2];
    d[2] = s[1];
    d[3] = s[0];
    return out;
}

#ifdef PC_PTR8
int* SetupAnimHeader(int* addr, int* newheader)
{
    uptr* p = pc_native_find(addr);
    int i;

    if (p == NULL) {
        p = pc_native_array(addr, 1, 7 * sizeof(uptr), 0x1C, "p7");
        for (i = 0; i < 5; i++) {
            p[i] += (uptr)addr;
        }
    }
    return (int*)p;
}
#else
int* SetupAnimHeader(int* addr, int* newheader)
{
    int* p = (int*)(int)addr;
    p[0] = swapw(p[0]);
    p[1] = swapw(p[1]);
    p[2] = swapw(p[2]);
    p[3] = swapw(p[3]);
    p[4] = swapw(p[4]);
    p[5] = swapw(p[5]);
    p[6] = swapw(p[6]);
    if (newheader == NULL) {
        newheader = p;
    }
    newheader[0] = p[0] + (int)addr;
    newheader[1] = p[1] + (int)addr;
    newheader[2] = p[2] + (int)addr;
    newheader[3] = p[3] + (int)addr;
    newheader[4] = p[4] + (int)addr;
    newheader[5] = p[5];
    newheader[6] = p[6];
    return newheader;
}
#endif

s32 AnimDone(animinfo* info)
{
    if ((info->stage & 0xFF) != 0) {
        return 1;
    }
    return 0;
}

/* AnimateTree @0x8000EB70 -- advance one animinfo, then restart it on `nextseq` if
 * `interrupt` says so (0: ended and nextseq differs, 1: ended, 2: ended or nextseq
 * differs, else always). Returns a mask: 1 restarted, 2 restarted and the sequence
 * had ended, 4 ended and (repeating or nextseq unchanged), 8 restarted from a sequence
 * whose fixpos bit 0 is set. */
u32 AnimateTree(f32 time, animinfo* info, s32 nextseq, s32 frame, s32 interrupt)
{
    s32 result = 0;
    s32 restart = 0;
    s32 animres;
    s32 curseq;
    s32 done;
    s32 repeat;
    u8 unused[8];

    CompressAng = ((f32 **)info->animheader)[0];
    CompressPos = ((f32 **)info->animheader)[1];
    CompressUnit = ((f32 **)info->animheader)[2];
    animres = CalcAnimInfo(info);
    curseq = info->animseq;
    done = ((info->stage & 0xFF) == 0xFF) ? 1 : 0;
    repeat = info->repeat;
    switch (interrupt) {
    case 0:
        if (done && nextseq != curseq) {
            restart = 1;
        }
        break;
    case 1:
        if (done) {
            restart = 1;
        }
        break;
    case 2:
        if (done || nextseq != curseq) {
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
        if ((initret = InitAnim(time, info, nextseq, frame, 1)) <= 0) {
            FatalErrorf("Init Anim Failed: %d NEXT: %d MAX: %d", initret, nextseq, info->numseqs);
        }
        if ((info->seqheader[curseq].fixpos & 1) != 0) {
            result |= 8;
        }
        result |= 1;
    }
    if (((result & 1) != 0 || animres == 0xF) && CalcAnimInfo(info) == 0xF) {
        CalcAnimInfo(info);
    }
    if (result != 0 && (done || (info->stage & 0xFF) == 0xFF)) {
        result |= 2;
    }
    if ((repeat != 0 || nextseq == curseq) && done) {
        result |= 4;
    }
    return result;
}
/* InitAnim @0x8000ED70 -- start playback of sequence `seq` on `info`, seeding
 * scale, frame, start/trans times.  Returns 0 if the tree has no sequences. */
s32 InitAnim(f32 transtime, animinfo* info, s32 seq, s32 transframe, s32 active)
{
    struct atreeseq* s;
    s16 nf;
    s16 rep;
    f32 sc;

    if (seq >= info->numseqs) {
        Errorf("Init Anim: seq %d > Max %d Using 0", seq, info->numseqs - 1);
        if (info->numseqs < 1) {
            return 0;
        }
        seq = 0;
    }
    info->atime = ATime;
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
    if (transframe > nf) {
        transframe = 0;
    }
    sc = info->seqscale * AnimTimeScale;
    info->frame = (f32)transframe;
    if (transtime) {
        info->starttime =
            (f32)((f64)-(info->frame * sc - info->atime) - 0.0333333333);
        info->transtime =
            (f32)((f64)(info->atime + transtime) - 0.0333333333);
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
/* fabsf as a bit mask through memory */
static inline f32 AnimFabs(f32 x)
{
    *(u32*)&x &= 0x7FFFFFFF;
    return x;
}

/* CalcAnimInfo @0x8000EF18 -- advance one animinfo along the game clock:
 * step/quantize the frame, honour looping/one-shot, and cross-fade the
 * transition fraction while the trans window is open. */
#ifdef PLATFORM_PC
int gfx_game_fps(void);

/* The GameCube looked at an animation 30 times a second: one was over at the first of those looks at which its last
 * half frame was reached, not in between. Above 30 fps the end came up to a look sooner, and every attack with it.
 * Returns the seconds after its start at which the GameCube saw the end. */
static f32 pc_anim_end(f32 nf, f32 timescale)
{
    return ceilf((nf - 0.5f) * timescale * 30.0f - 0.01f) / 30.0f;
}

/* the frame DoPlayerAction saw on the GameCube: the one of the look before */
f32 pc_anim_seen_frame(animinfo* info)
{
    f32 step, f;
    if (gfx_game_fps() == 30 || info->transtime > ATime) {
        return info->frame;
    }
    step = floorf((ATime - info->starttime) * 30.0f + 0.01f) - 1.0f;
    if (step < 0.0f) {
        return 0.0f;
    }
    f = floorf(0.5f + step / (30.0f * info->seqscale * AnimTimeScale));
    return f < info->frame ? f : info->frame;
}
#endif

s32 CalcAnimInfo(animinfo* info)
{
    f32 timescale;
    f32 inv;
    f32 frame;
    f32 fl;
    u8 unused[12];
    s32 nf;

    if (info == NULL) {
        return 0;
    }
    info->atime = ATime;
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
    nf = *(s16*)((u8*)info->seqheader + info->animseq * sizeof(struct atreeseq) + 0x20); /* seqheader[animseq].numframes gives add + lha 32 instead of addi + lhax */
    if (nf == 0) {
        info->active = 0;
        info->stage |= 0xFF;
        info->starttime = info->atime;
        return 0;
    }
    timescale = info->seqscale * AnimTimeScale;
    inv = (f32)(1.0 / (f64)timescale);
    if (info->transtime > info->atime) {
        info->transfrac = (info->atime - info->starttime) /
                          (info->transtime - info->starttime);
    } else {
    if (info->animseq0 != info->animseq) {
        info->starttime = -(info->frame * timescale - info->atime);
        info->transtime = 0.0f;
        info->transfrac = 0.0f;
        info->animseq0 = info->animseq;
        info->setpanim = 1;
    }
    fl = info->atime - info->starttime;
    frame = fl * inv;
    fl = floorf((f32)(0.5 + frame));
    if ((info->flags & 2) == 0 ||
        (f64)AnimFabs(frame - fl) < 0.125 ||
        timescale < AnimTimeScale) {
        frame = fl;
    }
#ifdef PLATFORM_PC
    if (gfx_game_fps() != 30 && (f64)frame >= 0.5 + (f64)(f32)(nf - 1) &&
        info->atime - info->starttime < pc_anim_end((f32)nf, timescale) - 0.0005f) {
        frame = (f32)(nf - 1);   /* stands at its last frame until the GameCube's next look */
    }
#endif
    if ((f64)frame >= 0.5 + (f64)(f32)(nf - 1)) {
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
    if (frame < 0.0f) {
        frame = 0.0f;
    }
    info->frame = frame;
    }
    return 1;
}
/* AnimateTreeFrameInterp @0x8000F184 -- put an animinfo on sequence `seq` at frame
 * frame0 + frac * (frame1 - frame0), clamped to the sequence, and load CompressAng,
 * CompressPos and CompressUnit from the animheader's first three words. */
s32 AnimateTreeFrameInterp(f32 frac, animinfo* info, s32 seq, s32 frame0, s32 frame1)
{
    if (seq >= info->numseqs) {
        return 0;
    }
    if (seq != info->animseq) {
        info->starttime = info->atime;
        info->animseq = seq;
    }
    info->numframes =
        *(s16*)((u8*)info->seqheader + info->animseq * sizeof(struct atreeseq) + 0x20); /* seqheader[animseq].numframes gives add + lha 32 instead of addi + lhax */
    info->transfrac = 0.0f;
    if (frame1 > frame0) {
        info->frame = frac * (f32)(frame1 - frame0) + (f32)frame0;
    } else {
        info->frame = (f32)frame0;
    }
    if (info->frame > (f32)(info->numframes - 1)) {
        info->frame = (f32)(info->numframes - 1);
    }
    frac = info->frame;
    if (frac < 0.0f) {
        info->frame = 0.0f;
    }
    info->transtime = 0.0f;
    info->setpanim = 1;
    CompressAng = ((f32 **)info->animheader)[0];
    CompressPos = ((f32 **)info->animheader)[1];
    CompressUnit = ((f32 **)info->animheader)[2];
    return 1;
}

/* byte-swapped halfword, read through a byte pointer */
static inline u16 swaph(u16 h)
{
    u8* b = (u8*)&h;
    return (u16)(b[0] | (b[1] << 8));
}

/* DoAnimation @0x8000F2D8 -- evaluate one tree node's animation for this
 * frame: locate the (byte-swapped) key data, blend the pose (tdata), and build the
 * output transform (or the identity when the node has no animation). */
u32 DoAnimation(int* animdata, animinfo* info, f32* mat, s32* scale,
                f32* initpos)
{
    animseqinfo* key;
    void* data;
    u32 type;
    u32 count;
    s32 tdata[12];

    if (*(uptr*)animdata == 0) {
        return 0;
    }
    key = (animseqinfo*)(*(sptr*)animdata + info->animseq * sizeof(animseqinfo));
    data = (void*)(((sptr*)info->animheader)[3] + swapw(key->animidx));
    type = swaph(key->type);
    count = swaph(key->size);
    if (info->setpanim != 0) {
        ((struct animdata*)animdata)->pidx = -1;
        ((struct animdata*)animdata)->nidx = 0;
        info->setpanim = 2;
    }
    if ((type & 0xFFF) == 0) {
        if (mat != NULL) {
            CopyMat3(unitmat, mat);
            if (initpos != NULL) {
                mat[0xC] = initpos[0];
                mat[0xD] = initpos[1];
                mat[0xE] = initpos[2];
            } else {
                mat[0xC] = 0.0f;
                mat[0xD] = 0.0f;
                mat[0xE] = 0.0f;
            }
        }
        ZeroAnimData((struct animdata*)animdata);
    } else if (CalcAnimation(animdata, tdata, data, info, type, count) != 0) {
        if (mat != NULL) {
            if ((type & 0x8000) != 0) {
                CreatePYRMatrix(mat, (f32*)tdata);
            } else {
                CreateRYPMatrix(mat, (f32*)tdata);
            }
            if (initpos != NULL) {
                mat[0xC] = *(f32*)&tdata[4] + initpos[0];
                mat[0xD] = *(f32*)&tdata[5] + initpos[1];
                mat[0xE] = *(f32*)&tdata[6] + initpos[2];
            } else {
                mat[0xC] = *(f32*)&tdata[4];
                mat[0xD] = *(f32*)&tdata[5];
                mat[0xE] = *(f32*)&tdata[6];
            }
            if (scale != NULL) {
                *(f32*)&scale[0] = *(f32*)&tdata[8];
                *(f32*)&scale[1] = *(f32*)&tdata[9];
                *(f32*)&scale[2] = *(f32*)&tdata[10];
            }
        }
        if (!info->transfrac) {
            ((struct animdata*)animdata)->xpyr[0] = *(f32*)&tdata[0];
            ((struct animdata*)animdata)->xpyr[1] = *(f32*)&tdata[1];
            ((struct animdata*)animdata)->xpyr[2] = *(f32*)&tdata[2];
            ((struct animdata*)animdata)->xpos[0] = *(f32*)&tdata[4];
            ((struct animdata*)animdata)->xpos[1] = *(f32*)&tdata[5];
            ((struct animdata*)animdata)->xpos[2] = *(f32*)&tdata[6];
            ((struct animdata*)animdata)->xscale[0] = *(f32*)&tdata[8];
            ((struct animdata*)animdata)->xscale[1] = *(f32*)&tdata[9];
            ((struct animdata*)animdata)->xscale[2] = *(f32*)&tdata[10];
        }
    }
    return type;
}

/* CalcAnimation @0x8000F534 -- evaluate the node's pose, blend its three
 * channels toward the stored pose by transfrac, then mirror it when the
 * animinfo's flags bit 0 is set. */
s32 CalcAnimation(u8* data, u8* tdata, u32* anim,
                  animinfo* info, u32 type, s32 count)
{
    s32 res;
    u8* poseLocal = tdata;
    u8* pyrMtx = data + offsetof(animdata, xpyr);
    f32* pyr = (f32*)(tdata + 16);
    u8* xyzMtx = data + offsetof(animdata, xpos);
    f32* xyz = (f32*)(tdata + 32);
    u8* xyzMtx2 = data + offsetof(animdata, xscale);
    f32 transfrac;

    transfrac = info->transfrac;
    res = GetAnimAngXYZVal(info->frame, (animdata*)data, (f32*)tdata, anim, type, count,
                          info->numframes);
    if (res != 0) {
        if (0.0 != (f64)transfrac) {
            InterpPYR(transfrac, (f32*)pyrMtx, (f32*)poseLocal, (f32*)poseLocal);
            InterpXYZ(transfrac, (f32*)xyzMtx, pyr, pyr);
            InterpXYZ(transfrac, (f32*)xyzMtx2, xyz, xyz);
        }
        if ((info->flags & 1) != 0) {
            ((f32*)poseLocal)[1] = -((f32*)poseLocal)[1];
            ((f32*)poseLocal)[2] = -((f32*)poseLocal)[2];
            *pyr = -*pyr;
            *xyz = -*xyz;
        }
    }
    return res;
}

