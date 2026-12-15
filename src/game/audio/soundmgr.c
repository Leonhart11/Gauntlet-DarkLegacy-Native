/* game/audio/soundmgr.c: 0x8004239C-0x800433EC. From sabishii-bit's Gauntlet decomp (game/audio/soundmgr.c), names mapped to this project's symbols. */
/* ---- from types.h ---- */
#ifndef TYPES_H
#define TYPES_H

typedef signed char s8;
typedef signed short s16;
typedef signed long s32;
typedef signed long long s64;
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef unsigned long long u64;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile u64 vu64;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile s64 vs64;

typedef float f32;
typedef double f64;
typedef volatile f32 vf32;
typedef volatile f64 vf64;

typedef int BOOL;
typedef unsigned int uint;
typedef unsigned long size_t;

#define TRUE 1
#define FALSE 0

#ifndef NULL
#define NULL 0
#endif

#ifdef __MWERKS__
#define DECL_SECT(name) __declspec(section name)
#define WEAKFUNC __declspec(weak)
#define ASM asm
#else
#define DECL_SECT(name)
#define WEAKFUNC
#define ASM
#endif

#define SECTION_INIT DECL_SECT(".init")

#ifdef __MWERKS__
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

#endif

/* ---- end types.h ---- */
/* ---- from game/controls.h ---- */
#ifndef GAME_CONTROLS_H
#define GAME_CONTROLS_H

/* types.h: already included above */

/* Per-player assembled control state (Xbox shell3D.pdb struct PLAYERCONTROL,
 * type 0x6187, size 0x3C; every offset is verified by controls.c's own
 * accesses on the GameCube). The four records are `PlayerControl`. */
typedef struct PLAYERCONTROL {
    /* 0x00 */ u32 inactive;     /* clear/hold-off countdown */
    /* 0x04 */ s32 levels;       /* held buttons */
    /* 0x08 */ s32 edges;        /* new presses (new_* family reads) */
    /* 0x0C */ s32 repedges;     /* auto-repeat edges */
    /* 0x10 */ s32 specialdelay; /* special-move cooldown */
    /* 0x14 */ s32 special;      /* CheckSpecials result this frame */
    /* 0x18 */ s32 lastspecial;  /* last special id */
    /* 0x1C */ f32 joyang;       /* analog stick state */
    /* 0x20 */ f32 joymag;
    /* 0x24 */ f32 fireang;
    /* 0x28 */ f32 firemag;
    /* 0x2C */ s32 scheme;       /* enum CTRL_SCHEME: control scheme (SpecialData row) */
    /* 0x30 */ s32 rumble;       /* abHasActuator */
    /* 0x34 */ s32 autoaim;
    /* 0x38 */ s32 autoattack;
} PLAYERCONTROL;

extern PLAYERCONTROL PlayerControl[4];

#endif

/* ---- end game/controls.h ---- */
/* ---- from game/dcs.h ---- */
#ifndef GAME_DCS_H
#define GAME_DCS_H

/* types.h: already included above */

void dcsChannelPlay(s32 value);
s32 update_chinfo(u32 channels);
s32 dcsChannelSetVolPan(u32 channels, s16 pan);
s32 dcsChannelSetVolPan2(s32 channels, s32 volume);
void dcsAllocReset(s32* high, s32* current, s32* low);
s32 dcsBankQuery(s32 bank, s32* handle, s32* size);
s32 dcsVoiceStart(u32 sample, s32 volumePan, s32 priority);
s32 AudioStillLoading(void);
void dcsQuePoll(void);
s32 AudioQueUpdate(s32 bank);
s32 dcsBankLoad(void* bank, s32 mode);
void dcsRequestReset(void);
s32 dcsBankUnload(void* bank);
void dcsVoiceSetMaster(s32 channel, s32 left, s32 right);
void dcsVoiceUpdate(s32 channel);
s32 dcsVoiceInUse(s32 channel);
s32 dcsVoicePlay(s32 priority);
s32 dcsVoiceSetupAdpcm(s32 channel);
s32 dcsVoiceStartAx(s32 channel);
void dcsServiceQueue(void);
s32 dcsSampleStream(void* sample, u32 uploadArg);

void dcsAramReadTop(void* destination, u32 length);
void dcsAramWriteTop(void* source, u32 length);
void dcsAramWrite(void* source, u32 aramDestination, u32 length);
void dcsAramRead(u32 aramSource, void* destination, u32 length);

#endif

/* ---- end game/dcs.h ---- */

/*
 * Sound / message-dispatch client (text 0x8004239C-0x800433EC).
 *
 * A set of small "screen/query" helpers that marshal a 32-byte parameter
 * block and dispatch a numeric command to the audio/resource server via
 * dcsHandleRequest.  Also owns a deferred-callback list and the sound-test AX
 * voice bank (14 voices).  Names describe observed behaviour; exact Midway
 * identifiers are unconfirmed.
 *
 * Matching does not certify the provenance of the existing volatile stack
 * reservations and address-carrier forms. Those remain reconstruction debt.
 * The preceding initializer belongs to CRITTER; the two empty hooks between
 * it and this client belong to DBMODES (PS2 functions and Xbox module records).
 */

void* memset(void* dst, int val, u32 n);
char* strncpy(char* dst, const char* src, u32 n);
u32 strlen(const char* s);

/* command dispatch to the sound/resource server: id + in/out param blocks */
s32 dcsHandleRequest(s32 id, void* in, void* out);   /* server message dispatch */
s32 adsPoll(void);                               /* ADSTREAM per-frame poll (adsPoll) */

/* GameCube audio (sndvoice.c / AX / AR) */
void sndVoiceStart(s32 voice);
void sndVoiceStop(s32 voice);
void sndVoiceUpdateAll(void);
void sndVoiceSetParams(s32 voice, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g);
s32 AXAcquireVoice(s32 prio, s32 cb, s32 ctx);
void AXRegisterCallback(void* cb);
void* ARGetBaseAddress(void);

typedef struct DcsResp { /* Xbox misc.h DcsResp (0x18); user/user2 at 0x10/0x14 unused here */
    /* 0x0 */ u32 handle;
    /* 0x4 */ u32 status;
    /* 0x8 */ u32 response;
    /* 0xC */ void (*complete)(struct DcsResp*);
} DcsResp;

/* module .bss (0x8024C0E0..0x8024CE00); MWCC addresses these through one
 * pool base once a function touches several of them */
static char gSndState[0x428]; /* GUESS: size (0x400..0x428 is never referenced) */
static DcsResp* sPendingNodes[0x20];
static s32 sDefer[0x100];
static s32 sCmdQueue[0x100];
static s32 sOut[8];
static s32 sIn[8];
s32 sVoice[14];

/* small state (sdata/sbss) */
/* .sbss 0x80344670..0x803446A0, allocated in reverse order of definition */
s32 sReset;
s32 sPending;
s32 sConfig;
s32 sFramePend;
s32 sInSync;
s32 sCount2;
s32 sCount1;
DcsResp* sFrameCb;
DcsResp* sHeldNode;
s32 sMode;
s32 sBankLock;
u8  sSndActive;
extern long long gControllerButtons; /* 64-bit word whose low half aliases sFlags */


s32 sndSysFlush(void);         /* sndSysFlush */
void sndSysClear(void);        /* sndSysClear */
void sndSysSync(void);         /* sndSysSync */
void sndTestAXCallback(void);  /* sndTestAXCallback */

/* 0x8004239C */
s32 sndSysFrameCallback(void)
{
    s32 pend = sConfig & 1;

    if (sFramePend != 0 && pend == 0) {
        if (sFrameCb != 0 && sFrameCb->complete != 0) {
            sFrameCb->complete(sFrameCb);
            sFrameCb = 0;
        }
    }
    sFramePend = pend;
    return pend;
}

/* 0x8004240C */
void sndSysSetBit1(s32 v)
{
    s32 b = v ? 2 : 0;
    sConfig = (sConfig & 1) | b;
}

/* 0x80042434 */
void sndSysSetBit0(s32 v)
{
    s32 b = v ? 1 : 0;
    sConfig = (sConfig & 2) | b;
}

/* 0x8004245C  cmd 0x17 */
s32 sndCmd17(s32 a, s32 b)
{
    volatile s32 _fpad[2];

    memset(sIn, 0, 0x20);
    sIn[0] = a;
    sIn[1] = b;
    if (sMode != 0) {
        return b;
    }
    sndSysSync();
    if (sMode != 0) {
        memset(sOut, 0, 0x20);
    } else {
        sndSysFlush();
        dcsHandleRequest(0x17, sIn, sOut);
    }
    return sOut[0];
}

/* 0x800424F8  cmd 0x16 */
s32 sndCmd16(s32 a)
{

    memset(sIn, 0, 0x20);
    if (a <= 0) {
        return -1;
    }
    sIn[0] = a;
    sndSysSync();
    if (sMode != 0) {
        memset(sOut, 0, 0x20);
    } else {
        sndSysFlush();
        dcsHandleRequest(0x16, sIn, sOut);
    }
    return sOut[0];
}

/* 0x80042588  register a deferred slot */
s32 sndDeferSlot(s32 a)
{
    sCmdQueue[sCount2++] = 0x55ab;
    sCmdQueue[sCount2++] = a | 0xffff0000;
    sndSysFlush();
    return 0;
}

/* 0x800425EC  cmd 0xb */
s32 sndCmdB(void)
{

    memset(sIn, 0, 0x20);
    sndSysSync();
    if (sMode != 0) {
        memset(sOut, 0, 0x20);
    } else {
        sndSysFlush();
        dcsHandleRequest(0xb, sIn, sOut);
    }
    return 0;
}

/* 0x80042664  cmd 0xa, arms a frame callback */
s32 sndCmdA(s32 a, s32 b, s32 c, DcsResp* cb)
{
    s32 r;

    memset(sIn, 0, 0x20);
    if (cb == 0) {
        return -3;
    }
    sIn[0] = a;
    sIn[1] = b;
    sIn[2] = c;
    sndSysSync();
    if (sMode != 0) {
        memset(sOut, 0, 0x20);
    } else {
        sndSysFlush();
        dcsHandleRequest(0xa, sIn, sOut);
    }
    {
        s32 r2 = sOut[0];
        *(DcsResp* volatile*)&sFrameCb = cb;
        r = r2;
    }
    return r;
}

/* 0x8004270C  cmd 0x8, by name */
s32 sndCmd8(char* name, s32 b, s32 c)
{
    s32 rv = -4;

    memset(sIn, 0, 0x20);
    if (name == 0) {
        rv = -1;
    } else if (sBankLock == 0) {
        strncpy(gSndState, name, 0x3ff);
        sIn[0] = (s32)gSndState;
        sIn[1] = strlen(gSndState) + 1;
        sIn[2] = b;
        sIn[3] = c;
        sndSysSync();
        if (sMode != 0) {
            memset(sOut, 0, 0x20);
        } else {
            sndSysFlush();
            dcsHandleRequest(0x8, sIn, sOut);
        }
        rv = sOut[0];
    }
    return rv;
}

/* 0x800427E0  cmd 0xc */
s32 sndCmdC(void)
{
    volatile s32 _fpad[2];

    memset(sIn, 0, 0x20);
    sndSysSync();
    if (sMode != 0) {
        memset(sOut, 0, 0x20);
    } else {
        sndSysFlush();
        dcsHandleRequest(0xc, sIn, sOut);
    }
    return sOut[0];
}

/* 0x80042858  cmd 0xd, then clear pending callbacks */
s32 sndCmdD(void)
{
    volatile s32 _fpad[2];

    memset(sIn, 0, 0x20);
    sndSysSync();
    if (sMode != 0) {
        memset(sOut, 0, 0x20);
    } else {
        sndSysFlush();
        dcsHandleRequest(0xd, sIn, sOut);
    }
    memset(sCmdQueue, 0, 0x400);
    sCount2 = 0;
    while (sCount1-- > 0) {
        DcsResp* node;
        node = sPendingNodes[sCount1];
        sPendingNodes[sCount1] = 0;
        node->status = 0;
        node->response = 0;
        node->complete(node);
    }
    sCount1 = 0;
    memset(sDefer, 0, 0x400);
    return 0;
}

/* 0x80042940  register callback pair */
s32 sndRegisterPair(s32* items, s32 count, s32 tag)
{
    s32 i;

    if (sCount2 >= 0x100) {
        return 0;
    }
    if (sCount1 >= 0x20) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        sCmdQueue[sCount2++] = items[i];
    }
    ((s32*)sPendingNodes)[sCount1++] = tag;
    sndSysFlush();
    return count;
}

/* 0x800429F4 */
s32 sndRegisterList(s32* items, s32 count)
{
    volatile s32 _fpad[2];
    s32 i;

    for (i = 0; i < count; i++) {
        sCmdQueue[sCount2++] = items[i];
    }
    sndSysFlush();
    return count;
}

/* 0x80042A5C  cmd 0x4, by name */
s32 sndCmd4(char* name, s32 b, s32 c, DcsResp* outp)
{
    volatile s32 _fpad[2];

    if (sHeldNode != 0) {
        return -1;
    }
    memset(sIn, 0, 0x20);
    strncpy(gSndState, name, 0x3ff);
    sIn[0] = (s32)gSndState;
    sIn[1] = strlen(gSndState) + 1;
    sIn[2] = b;
    sIn[3] = c;
    sndSysSync();
    if (sMode != 0) {
        memset(sOut, 0, 0x20);
    } else {
        sndSysFlush();
        dcsHandleRequest(0x4, sIn, sOut);
    }
    {
        u32 value = sOut[0];
        s32 r = value;
        if ((s32)value >= 0) {
            outp->status = sOut[1];
            sHeldNode = outp;
        }
        return r;
    }
}

/* 0x80042B3C  cmd 0x7 */
s32 sndCmd7(s32 a, u16* w1, u16* w2)
{

    memset(sIn, 0, 0x20);
    sIn[0] = a;
    if (sMode == 0) {
        s32 r;
        sndSysSync();
        if (sMode != 0) {
            memset(sOut, 0, 0x20);
        } else {
            sndSysFlush();
            dcsHandleRequest(0x7, sIn, sOut);
        }
        r = sOut[0];
        *w1 = sOut[1];
        *w2 = sOut[2];
        return r;
    }
    *w1 = 0;
    *w2 = 0;
    return -1;
}

/* 0x80042BF4  cmd 0x6 */
s32 sndCmd6(void)
{

    memset(sIn, 0, 0x20);
    sndSysSync();
    if (sMode != 0) {
        memset(sOut, 0, 0x20);
    } else {
        sndSysFlush();
        dcsHandleRequest(0x6, sIn, sOut);
    }
    return 0;
}

/* 0x80042C6C  cmd 0x18 */
s32 sndCmd18(s32 a)
{

    memset(sIn, 0, 0x20);
    sIn[0] = a;
    if (sMode == 0) {
        sndSysSync();
        if (sMode != 0) {
            memset(sOut, 0, 0x20);
        } else {
            sndSysFlush();
            dcsHandleRequest(0x18, sIn, sOut);
        }
        return sOut[0];
    }
    return 0;
}

/* 0x80042D00  cmd 0x1, then clear pending callbacks */
s32 sndCmd1(void)
{
    volatile s32 _fpad[2];

    sPending = -2;
    memset(sIn, 0, 0x20);
    sIn[0] = 1;
    sndSysSync();
    if (sMode != 0) {
        memset(sOut, 0, 0x20);
    } else {
        sndSysFlush();
        dcsHandleRequest(0x1, sIn, sOut);
    }
    memset(sCmdQueue, 0, 0x400);
    sCount2 = 0;
    while (sCount1-- > 0) {
        DcsResp* node;
        node = sPendingNodes[sCount1];
        sPendingNodes[sCount1] = 0;
        node->status = 0;
        node->response = 0;
        node->complete(node);
    }
    sCount1 = 0;
    memset(sDefer, 0, 0x400);
    return 0;
}

/* 0x80042DF8  per-frame poll / cmd 0x2 */
s32 sndSysUpdate(void)
{
    volatile s32 _fpad[2];

    adsPoll();
    if (sReset != 0) {
        DcsResp* held = sHeldNode;
        sHeldNode = 0;
        if (sReset < 0) {
            held->status = 2;
            held->response = 0;
        } else {
            held->status = 0;
            held->response = sReset;
        }
        sReset = 0;
        held->complete(held);
    }
    if (sPending > 0) {
        sCmdQueue[sCount2++] = 0x55af;
        sCmdQueue[sCount2++] = PlayerControl[0].levels;
        if (sndSysFlush() == 0) {
            memset(sIn, 0, 0x20);
            sndSysSync();
            if (sMode != 0) {
                memset(sOut, 0, 0x20);
            } else {
                sndSysFlush();
                dcsHandleRequest(0x2, sIn, sOut);
            }
        }
    }
    return sPending;
}

/* 0x80042F18  cmd 0x3 */
s32 sndCmd3(s32 a)
{

    memset(sIn, 0, 0x20);
    sIn[0] = a;
    sndSysSync();
    if (sMode != 0) {
        memset(sOut, 0, 0x20);
    } else {
        sndSysFlush();
        dcsHandleRequest(0x3, sIn, sOut);
    }
    return 0;
}

/* 0x80042F98 */
void sndTestStartAll(void)
{
    s32 i;

    if (sSndActive != 0) {
        for (i = 0; i < 14; i++) {
            sndVoiceStart(sVoice[i]);
        }
    }
}

/* 0x80042FF4 */
void sndTestStopAll(void)
{
    s32 i;

    if (sSndActive != 0) {
        for (i = 0; i < 14; i++) {
            sndVoiceStop(sVoice[i]);
        }
    }
}

/* 0x80043050 */
s32 sndTestAcquire(void)
{
    volatile s32 _fpad[2];

    s32 i;

    if (sSndActive == 0) {
        sSndActive = 1;
        ARGetBaseAddress();
        for (i = 0; i < 14; i++) {
            s32 voice = AXAcquireVoice(0x1f, 0, 0);

            sVoice[i] = voice;
            sndVoiceSetParams(sVoice[i], 0, 0, -0x3e8, -0x3e8,
                              0x40, 0x40, 0);
        }
        AXRegisterCallback(sndTestAXCallback);
    }
    sReset = 0;
    sPending = 0;
    memset(sIn, 0, 0x20);
    sIn[1] = 0x40000;
    sIn[2] = 0x18000;
    sIn[3] = 0x100;
    sndSysSync();
    if (sMode != 0) {
        memset(sOut, 0, 0x20);
    } else {
        sndSysFlush();
        dcsHandleRequest(0x13, sIn, sOut);
    }
    return 0;
}

/* 0x80043168 */
void sndTestAXCallback(void)
{
    sndVoiceUpdateAll();
    dcsServiceQueue();
}

/* 0x8004318C  flush the deferred callback list */
s32 sndSysFlush(void)
{
    s32 ret = 0;
    s32 i;
    s32 n;
    s32* e = sDefer;
    volatile s32 _fpad[2];

    if (sCount2 > 0) {
        sCmdQueue[sCount2] = 0;
        dcsHandleRequest(0x11, sCmdQueue, e);
        sCount2 = 0;
        ret = 1;
        n = e[0];
        e++;
        for (i = 0; i < n; i++) {
            DcsResp* node;
            node = sPendingNodes[i];
            sPendingNodes[i] = 0;
            node->status = e[1];
            node->response = e[2];
            node->complete(node);
            e += 3;
        }
        sCount1 = 0;
    }
    return ret;
}

/* 0x80043250  clear the deferred callback list */
#pragma dont_inline on
void sndSysClear(void)
{

    memset(sCmdQueue, 0, 0x400);
    sCount2 = 0;
    while (sCount1-- > 0) {
        DcsResp* node;
        node = sPendingNodes[sCount1];
        sPendingNodes[sCount1] = 0;
        node->status = 0;
        node->response = 0;
        node->complete(node);
    }
    sCount1 = 0;
    memset(sDefer, 0, 0x400);
}
#pragma dont_inline off

/* 0x800432EC  synchronise: emit begin/end commands (0xc, 0xd) */
#pragma opt_strength_reduction off
void sndSysSync(void)
{
    volatile s32 _fpad[4];
    s32 want = gControllerButtons & 0x20;

    if (sInSync != 0) {
        return;
    }
    if (want != 0 && sMode == 0) {
        sInSync = 1;
        /* command 0xc */
        memset(sIn, 0, 0x20);
        sndSysSync();
        if (sMode != 0) {
            memset(sOut, 0, 0x20);
        } else {
            sndSysFlush();
            dcsHandleRequest(0xc, sIn, sOut);
        }
        /* command 0xd */
        memset(sIn, 0, 0x20);
        sndSysSync();
        if (sMode != 0) {
            memset(sOut, 0, 0x20);
        } else {
            sndSysFlush();
            dcsHandleRequest(0xd, sIn, sOut);
        }
        sndSysClear();
        sInSync = 0;
    }
    sMode = want;
}
#pragma opt_strength_reduction reset
