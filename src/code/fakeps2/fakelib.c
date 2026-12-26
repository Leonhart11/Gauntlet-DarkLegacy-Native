/* code/fakeps2/fakelib.c (Xbox fakelib.obj), .text 0x800ADEAC-0x800AF574: PS2 SDK
 * shims, mostly stubs; libvu0 math on dolphin PSMTX/PSVEC, files go to the
 * DVD, pads to the G3D pad layer. */
#include "common.h"
#include "dolphin/dvd.h"
#include "code/fakeps2/fakelib.h"
#include "gc/sysservice.h"
#include "code/game/main.h"
#include "code/game/dcs_ps2.h"
#include "code/game/message.h"
#include "game/libc.h"
#include "code/game/mathfunc.h"
#include "dolphin/mtx.h"

/* An open sceOpen file: handle = (StreamEntry pointer) >> 1.  Reads go through a 32-byte aligned window
 * of buffer that holds file bytes [bufStart, diskPos). */
typedef struct {
    /* 0x00 */ u8 used;
    /* 0x01 */ u8 unk1;
    /* 0x02 */ u8 pad2[2];
    /* 0x04 */ u8 *buffer;
    /* 0x08 */ u32 bufAlign;    /* offset of the 32-byte aligned window in buffer */
    /* 0x0C */ u32 bufferSize;
    /* 0x10 */ u32 bufStart;    /* file offset of the window start */
    /* 0x14 */ u32 diskPos;     /* file offset of the next DVD read */
    /* 0x18 */ u32 pos;         /* seek position (sceLseek) */
    /* 0x1C */ DVDFileInfo fileInfo;
} StreamEntry;
#ifdef PC_PTR8 /* there a handle is the entry's number, from 1 */
#define STREAM_OF(fd) (&sStreams[(fd) - 1])
#define STREAMS 4
static StreamEntry sStreams[STREAMS];
#else
#define STREAM_OF(fd) ((StreamEntry *)((fd) * 2))
#endif

u8 sDvdBusy;                     /* .sbss */
/* shell3d/gcontrolpads.c functions as these PS2 shims call them: pointer pads,
 * u8 results and float rumble arguments, unlike the definitions in
 * shell3d/gcontrolpads.h (G3DSetRumble there takes two ints, and is called
 * with three arguments here), which this file cannot include. */
u8 G3DIsPadEnabled(s32*);
void G3DSetRumble(f32, f32, s32);
s32 G3DGetActivePadCount(void);
u8 G3DControlPadButtonPressed(void *padID, s32 buttonID);
void G3DGetControlPadAnalogStick(f32 *x, f32 *y, void *padID, s32 stickID);
f32 G3DGetControlPadAnalog(void *padID, s32 axisID);
ButtonMap sce_button_bits[16] = {
    {0x8000}, {0x2000}, {0x1000}, {0x4000}, {0x0040}, {0x0080}, {0x0020}, {0x0010},
    {0x0200}, {0x0008}, {0}, {0}, {0}, {0}, {0x0800}, {0x0400},
};
ButtonMap sce_pressure_ids[12] = {
    {1}, {0}, {2}, {3}, {7}, {6}, {4}, {5}, {10}, {12}, {11}, {13},
};

/* .text 0x800ADEAC-0x800AEA54: the empty libsd/libcdvd/thread stubs and the
 * libvu0 functions, in the reverse of the Xbox source order like the rest of
 * this file. The libvu0 bodies use dolphin PSMTX/PSVEC and mathfunc's
 * sceSamp0* functions. */

/* 0x800ADEAC */
s32 DelayThread(s32 usec)
{
    return 0;
}

/* 0x800ADEB4 */
void sceSdSetSwitch(s32 entry, u32 value)
{
}

/* 0x800ADEB8 */
void sceSdSetParam(s32 entry, s32 value)
{
}

/* 0x800ADEBC */
s32 sceCdMmode(s32 media)
{
    return 0;
}

/* 0x800ADEC4 */
s32 sceCdInit(s32 init_mode)
{
    return 0;
}

/* Unreferenced, so the linker strips it, but it is compiled first and puts
   1.0, 0.0, -1.0 at the start of .sdata2, before sceVu0NormalLightMatrix's epsilon;
   without it main.dol changes. */
static void poolOrder(f32* v)
{
    v[0] = 1.0f;
    v[1] = 0.0f;
    v[2] = -1.0f;
}

/* 0x800ADECC */
void sceVu0ClampVector(f32* vOut, f32* vIn, f32 min, f32 max)
{
    memcpy(vOut, vIn, 0x10);
    if (vOut[0] < min) {
        vOut[0] = min;
    }
    if (vOut[1] < min) {
        vOut[1] = min;
    }
    if (vOut[2] < min) {
        vOut[2] = min;
    }
    if (vOut[0] > max) {
        vOut[0] = max;
    }
    if (vOut[1] > max) {
        vOut[1] = max;
    }
    if (vOut[2] > max) {
        vOut[2] = max;
    }
}

/* 0x800ADF74 */
void sceVu0LightColorMatrix(f32 (*m)[4], f32* c0, f32* c1, f32* c2, f32* a)
{
    memcpy(m[0], c0, 0x10);
    memcpy(m[1], c1, 0x10);
    memcpy(m[2], c2, 0x10);
    memcpy(m[3], a, 0x10);
}

/* needs opt_loop_invariants on: this file is built with -opt noloopinvariants
 * (for sceOpen, sceClose, sceFileSize); without the pragma transposeGuts (inlined
 * into sceVu0NormalLightMatrix) and sceVu0MulMatrix allocate their loop
 * registers differently; no pragma-free source found */
#pragma push
#pragma opt_loop_invariants on

/* In-place transpose: static and defined before sceVu0NormalLightMatrix, so -inline
   auto inlines it there (see the call). */
static void transposeGuts(f32 (*d)[4], f32 (*w)[4])
{
    int i, j;

    for (i = 0; i < 4; i++) {
        d[i][i] = w[i][i];
        for (j = i + 1; j < 4; j++) {
            f32 a = w[i][j];
            d[i][j] = w[j][i];
            d[j][i] = a;
        }
    }
}

/* 0x800ADFE0: negate the three basis rows, normalize each (guarded),
   assemble with 0,0,0,1 bottom row, then transpose in place. */
void sceVu0NormalLightMatrix(f32 (*m)[4], f32* l0, f32* l1, f32* l2)
{
    f32 t[4];
    f32 mt[4][4];
    u8 pad[8]; /* unused, matches original frame */
    f32 neg = -1.0f;

    t[0] = l0[0] * neg;
    t[1] = l0[1] * neg;
    t[2] = l0[2] * neg;
    t[3] = l0[3] * neg;
    if (t[0] * t[0] + t[1] * t[1] + t[2] * t[2] >= 0.00000000000001f) {
        PSVECNormalize((Vec*) t, (Vec*) mt[0]);
    } else {
        mt[0][2] = 0.0f;
        mt[0][1] = 0.0f;
        mt[0][0] = 0.0f;
    }
    mt[0][3] = t[3];

    t[0] = l1[0] * neg;
    t[1] = l1[1] * neg;
    t[2] = l1[2] * neg;
    t[3] = l1[3] * neg;
    if (t[0] * t[0] + t[1] * t[1] + t[2] * t[2] >= 0.00000000000001f) {
        PSVECNormalize((Vec*) t, (Vec*) mt[1]);
    } else {
        mt[1][2] = 0.0f;
        mt[1][1] = 0.0f;
        mt[1][0] = 0.0f;
    }
    mt[1][3] = t[3];

    t[0] = l2[0] * neg;
    t[1] = l2[1] * neg;
    t[2] = l2[2] * neg;
    t[3] = l2[3] * neg;
    if (t[0] * t[0] + t[1] * t[1] + t[2] * t[2] >= 0.00000000000001f) {
        PSVECNormalize((Vec*) t, (Vec*) mt[2]);
    } else {
        mt[2][2] = 0.0f;
        mt[2][1] = 0.0f;
        mt[2][0] = 0.0f;
    }
    mt[2][3] = t[3];

    mt[3][2] = 0.0f;
    mt[3][1] = 0.0f;
    mt[3][0] = 0.0f;
    mt[3][3] = 1.0f;

    /* Through the inlined helper: open-coding the same loop here puts i in
       r11 instead of r7 and shifts the address registers; main.dol changes. */
    transposeGuts(m, mt);
}

/* 0x800AE244: x axis yd x zd, z axis zd, y axis z x x, translated by p, then
   inverted. Written out here: the unit matrix, the copy of m0 onto itself plus
   the row-3 add (what libvu0's sceVu0TransMatrix(m0, m0, p) does) and the
   rigid inverse into m (the code of sceVu0InversMatrix below). */
void sceVu0CameraMatrix(f32 (*m)[4], f32* p, f32* zd, f32* yd)
{
    f32 m0[4][4];
    u8 pad0[0x40]; /* unused, matches original frame */
    f32 xd[4];
    f32 t[4][4];
    u8 pad1[0x20]; /* unused, matches original frame */
    f32 sum;

    memset(m0, 0, 0x40);
    m0[3][3] = 1.0f;
    m0[2][2] = 1.0f;
    m0[1][1] = 1.0f;
    m0[0][0] = 1.0f;
    sceSamp0OuterProduct(xd, yd, zd);
    sceSamp0Normalize(m0[0], xd);
    sceSamp0Normalize(m0[2], zd);
    sceSamp0OuterProduct(m0[1], m0[2], m0[0]);
    PSMTXCopy((MtxPtr) m0, (MtxPtr) m0);
    memcpy(m0[3], m0[3], 0x10);
    m0[3][0] += p[0];
    m0[3][1] += p[1];
    m0[3][2] += p[2];
    m0[3][3] += p[3];
    sceSamp0CopyMatrix(t, m0);
    sceSamp0TransposeMatrix(m, m0);
    sum = t[3][0] * t[0][0] + t[3][1] * t[0][1] + t[3][2] * t[0][2];
    m[3][0] = -sum;
    sum = t[3][0] * t[1][0] + t[3][1] * t[1][1] + t[3][2] * t[1][2];
    m[3][1] = -sum;
    sum = t[3][0] * t[2][0] + t[3][1] * t[2][1] + t[3][2] * t[2][2];
    m[3][2] = -sum;
    m[2][3] = 0.0f;
    m[1][3] = 0.0f;
    m[0][3] = 0.0f;
    m[3][3] = 1.0f;
}

/* 0x800AE3E8: rigid-body inverse (transpose rotation, negated translation) */
void sceVu0InversMatrix(f32 (*mOut)[4], f32 (*mIn)[4])
{
    f32 m[4][4];
    u8 pad[0xA0]; /* unused, matches original frame */
    f32 sum;

    sceSamp0CopyMatrix(m, mIn);
    sceSamp0TransposeMatrix(mOut, mIn);
    sum = m[3][0] * m[0][0] + m[3][1] * m[0][1] + m[3][2] * m[0][2];
    mOut[3][0] = -sum;
    sum = m[3][0] * m[1][0] + m[3][1] * m[1][1] + m[3][2] * m[1][2];
    mOut[3][1] = -sum;
    sum = m[3][0] * m[2][0] + m[3][1] * m[2][1] + m[3][2] * m[2][2];
    mOut[3][2] = -sum;
    mOut[2][3] = 0.0f;
    mOut[1][3] = 0.0f;
    mOut[0][3] = 0.0f;
    mOut[3][3] = 1.0f;
}

/* 0x800AE4C4: mOut[i][j] = sum over k of mIn[i][k] * mTransf[k][j], through a copy of mIn */
void sceVu0MulMatrix(f32 (*mOut)[4], f32 (*mTransf)[4], f32 (*mIn)[4])
{
    f32 m[4][4];
    f32 pad0[4][4]; /* unused, matches original frame */
    f32 pad1[4][4];
    f32 pad2[4][4];
    int i, j;

    PSMTXCopy((MtxPtr) mIn, (MtxPtr) m);
    memcpy(m[3], mIn[3], 0x10);
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            mOut[i][j] = mTransf[0][j] * m[i][0] + mTransf[1][j] * m[i][1] + mTransf[2][j] * m[i][2] +
                         mTransf[3][j] * m[i][3];
        }
    }
}

#pragma pop

/* 0x800AE580 */
void sceVu0ApplyMatrix(f32* vOut, f32 (*m)[4], f32* vIn)
{
    u8 pad0[8]; /* unused, matches original frame */
    f32 v[3];
    u8 pad1[0x50]; /* unused, matches original frame */

    memcpy(v, vIn, 0xC);
    vOut[0] = m[0][0] * v[0] + m[1][0] * v[1] + m[2][0] * v[2] + m[3][0];
    vOut[1] = m[0][1] * v[0] + m[1][1] * v[1] + m[2][1] * v[2] + m[3][1];
    vOut[2] = m[0][2] * v[0] + m[1][2] * v[1] + m[2][2] * v[2] + m[3][2];
    vOut[3] = m[0][3] * v[0] + m[1][3] * v[1] + m[2][3] * v[2] + m[3][3];
}

/* 0x800AE67C */
void sceVu0CopyMatrix(f32 (*mOut)[4], f32 (*mIn)[4])
{
    PSMTXCopy((MtxPtr) mIn, (MtxPtr) mOut);
    memcpy(mOut[3], mIn[3], 0x10);
}

/* 0x800AE6C4 */
void sceVu0UnitMatrix(f32 (*m)[4])
{
    memset(m, 0, 0x40);
    m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.0f;
}

/* x*x + y*y + z*z; inlined, its result takes a frame slot */
static inline f32 lengthSquared3(f32* v)
{
    return v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
}

/* 0x800AE70C */
void sceVu0Normalize(f32* vOut, f32* vIn)
{
    if (lengthSquared3(vIn) >= 0.00000000000001f) {
        PSVECNormalize((Vec*) vIn, (Vec*) vOut);
    } else {
        vOut[0] = vOut[1] = vOut[2] = 0.0f;
    }
    vOut[3] = vIn[3];
}

/* 0x800AE790 */
void sceVu0OuterProduct(f32* vOut, f32* vIn1, f32* vIn2)
{
    f32 pad[4]; /* unused, matches original frame */

    PSVECCrossProduct((Vec*) vIn1, (Vec*) vIn2, (Vec*) vOut);
    vOut[3] = 0.0f;
}

/* 0x800AE7D0 */
f32 sceVu0InnerProduct(f32* vIn1, f32* vIn2)
{
    return vIn1[0] * vIn2[0] + vIn1[1] * vIn2[1] + vIn1[2] * vIn2[2];
}

/* 0x800AE7F8 */
void sceVu0DivVectorXYZ(f32* vOut, f32* vIn, f32 q)
{
    vOut[0] = vIn[0] / q;
    vOut[1] = vIn[1] / q;
    vOut[2] = vIn[2] / q;
}

/* 0x800AE820 */
void sceVu0DivVector(f32* vOut, f32* vIn, f32 q)
{
    vOut[0] = vIn[0] / q;
    vOut[1] = vIn[1] / q;
    vOut[2] = vIn[2] / q;
    vOut[3] = vIn[3] / q;
}

/* 0x800AE854 */
void sceVu0MulVectorXYZ(f32* vOut, f32* vIn1, f32* vIn2)
{
    vOut[0] = vIn1[0] * vIn2[0];
    vOut[1] = vIn1[1] * vIn2[1];
    vOut[2] = vIn1[2] * vIn2[2];
}

/* 0x800AE888 */
void sceVu0MulVector(f32* vOut, f32* vIn1, f32* vIn2)
{
    vOut[0] = vIn1[0] * vIn2[0];
    vOut[1] = vIn1[1] * vIn2[1];
    vOut[2] = vIn1[2] * vIn2[2];
    vOut[3] = vIn1[3] * vIn2[3];
}

/* 0x800AE8CC */
void sceVu0SubVector(f32* vOut, f32* vIn1, f32* vIn2)
{
    vOut[0] = vIn1[0] - vIn2[0];
    vOut[1] = vIn1[1] - vIn2[1];
    vOut[2] = vIn1[2] - vIn2[2];
    vOut[3] = vIn1[3] - vIn2[3];
}

/* 0x800AE910 */
void sceVu0AddVector(f32* vOut, f32* vIn1, f32* vIn2)
{
    vOut[0] = vIn1[0] + vIn2[0];
    vOut[1] = vIn1[1] + vIn2[1];
    vOut[2] = vIn1[2] + vIn2[2];
    vOut[3] = vIn1[3] + vIn2[3];
}

/* 0x800AE954 */
void sceVu0ScaleVectorXYZ(f32* vOut, f32* vIn, f32 s)
{
    vOut[0] = vIn[0] * s;
    vOut[1] = vIn[1] * s;
    vOut[2] = vIn[2] * s;
}

/* 0x800AE97C */
void sceVu0ScaleVector(f32* vOut, f32* vIn, f32 s)
{
    vOut[0] = vIn[0] * s;
    vOut[1] = vIn[1] * s;
    vOut[2] = vIn[2] * s;
    vOut[3] = vIn[3] * s;
}

/* Unreferenced (stripped by the linker); its s32->f32 conversion puts the
 * magic double right after the constants above in .sdata2: without it
 * main.dol changes. */
void sceVu0ITOF0Vector(f32* vOut, s32* vIn)
{
    vOut[0] = vIn[0];
    vOut[1] = vIn[1];
    vOut[2] = vIn[2];
    vOut[3] = vIn[3];
}

/* 0x800AE9B0 */
void sceVu0FTOI0Vector(s32* vOut, f32* vIn)
{
    vOut[0] = (s32) vIn[0];
    vOut[1] = (s32) vIn[1];
    vOut[2] = (s32) vIn[2];
    vOut[3] = (s32) vIn[3];
}

/* 0x800AEA0C */
void sceVu0CopyVectorXYZ(f32* vOut, f32* vIn)
{
    memcpy(vOut, vIn, 0xC);
}

/* 0x800AEA30 */
void sceVu0CopyVector(f32* vOut, f32* vIn)
{
    memcpy(vOut, vIn, 0x10);
}

void sceSifInitRpc(s32 mode) {

}

s32 sceSifSyncIop(void) {
    return 1;
}

s32 sceSifRebootIop(const char* img) {
    return 1;
}

s32 sceSifLoadFileReset(void) {
    return 0;
}

s32 sceSifLoadModule(const char* filename, s32 args, void* argp) {
    return 0;
}

s32 sceSifInitIopHeap(void) {
    return 0;
}

s32 sceSifLoadElfPart(s32 name, s32 secname, s32 *data) {
    *data = 0;
    return 0;
}

s32 sceFsReset(void) {
    return 0;
}

u8 sceFileExists(const char* FileName) {
    return DVDConvertPathToEntrynum(FileName) >= 0;
}


s32 sceFileSize(char *FileName) {
    DVDFileInfo info;
    s32 off;
    s32 length;

    {
        u8 buf[0x40];
        s32 r;
        off = (u8 *)(((uptr)buf + 0x1F) & ~0x1F) - buf;
        do {
            r = DVDOpen(FileName, &info);
            if (r == 0) {
                sDvdReadSync(&gDvdScratchFileInfo, buf + off, 0x20, 0);
            }
        } while (r == 0);
    }
    length = info.length;
    {
        u8 buf[0x40];
        s32 r;
        off = (u8 *)(((uptr)buf + 0x1F) & ~0x1F) - buf;
        do {
            r = DVDClose(&info);
            if (r == 0) {
                sDvdReadSync(&gDvdScratchFileInfo, buf + off, 0x20, 0);
            }
        } while (r == 0);
    }
    return length;
}


s32 sceLseek(s32 fd, s32 offset, s32 whence) {
    s32 newPos;
    StreamEntry *entry;

    entry = STREAM_OF(fd);
    if (whence == 0) {
        entry->pos = offset;
    } else if (whence == 1) {
        entry->pos = (s32) (entry->pos + offset);
    } else {
        entry->pos = (s32) ((u32) entry->fileInfo.length + offset);
    }
    newPos = entry->pos;
    if (newPos < 0 || (u32)newPos > entry->fileInfo.length) {
        return -1;
    }
    return newPos;
}

s32 sceWrite(s32 fd, const void* buf, s32 nbyte) {
    return 0;
}

const char sStopWatchNames[11][16] = {
    "Stop Watch #0", "Stop Watch #1", "Stop Watch #2", "Stop Watch #3", "Stop Watch #4", "Stop Watch #5",
    "Stop Watch #6", "Stop Watch #7", "Stop Watch #8", "Stop Watch #9", "Stop Watch #10",
};

/* Xbox fakelib.obj names a local sDiskError next to its DiskErrorStr table; here
 * the messages are literals and the function is inlined into sDvdReadSync. */
static inline void sDiskError(s32 status) {
    char *msg = NULL;

    switch (status) {
    case -1:
        msg = "An error has occurred.\n\nTurn the power off and refer\nto the Nintendo GameCube TM\nInstruction Booklet\nfor further instructions.";
        break;
    case 5:
        msg = "Please close the Disc Cover.";
        break;
    case 4:
    case 6:
        msg = "Please insert the Gauntlet Dark Legacy Game Disc.";
        break;
    case 11:
        msg = "The Game Disc could not be read.\n\nPlease read the\nNintendo GameCube TM Instruction\nBooklet for more information.";
        break;
    }
    if (msg != NULL) {
        EmergencyMessageBox(msg);
    }
}

s32 sDvdReadSync(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset) {
    s32 status;

    gDiskErrorShown = 0;
    sDvdBusy = 0;
    if (DVDReadAsyncPrio(fileInfo, addr, length, offset, NULL, 2) == 0) {
        sDvdBusy = 1;
        sDiskError(DVDGetCommandBlockStatus(&fileInfo->cb));
    }
    do {
        status = DVDGetCommandBlockStatus(&fileInfo->cb);
        switch (status) {
        case 0:
        case 1:
        case 2:
            break;
        case 3:
            sDvdBusy = 1;
            break;
        default:
            sDvdBusy = 1;
            sDiskError(status);
            break;
        }
        sysHandleReset();
    } while (status != 0);
    if (gDiskErrorShown) {
        sndTestStartAll();
    }
    return length;
}


// How much of the request the buffer already holds past the current position.
static inline s32 StreamAvail(StreamEntry *e, s32 left) {
    s32 n = e->bufStart + e->bufferSize - e->pos;
    if (left < n) {
        n = left;
    }
    return n;
}


s32 sceRead(s32 fd, u8 *buf, s32 nbyte) {
    s32 toRead;
    s32 left;
    s32 n;
    StreamEntry *e;
    u32 pos;
    s32 head;

#ifdef PC_PTR8
    e = STREAM_OF(fd);
#else
    e = (StreamEntry *)(fd << 1);
#endif
    left = nbyte;
    pos = e->pos & ~0x1F;
    toRead = ((e->pos + left + 0x1F) & ~0x1F) - pos;
    if (pos < e->bufStart || pos >= e->bufStart + e->bufferSize) {
        e->bufStart = pos;
    } else {
        toRead -= e->diskPos - pos;
        pos = e->diskPos;
    }
    if (toRead > 0) {
        int avail = e->bufStart + e->bufferSize - pos;
        s32 chunk = (toRead < avail) ? toRead : avail;
        s32 len = chunk;
        if (pos != e->diskPos) {
            e->diskPos = pos;
        }
        if (chunk > 0) {
            if (chunk != sDvdReadSync(&e->fileInfo, e->buffer + (e->bufAlign + pos - e->bufStart), len, e->diskPos)) {
                return -1;
            }
        }
        toRead -= chunk;
        e->diskPos += chunk;
    }
    head = StreamAvail(e, nbyte);
    memcpy(buf, e->buffer + (e->bufAlign + e->pos - e->bufStart), head);
    n = head;
    e->pos += n;
    left -= n;
    while (toRead > e->bufferSize) {
        e->bufStart = e->diskPos;
        if (e->bufferSize != sDvdReadSync(&e->fileInfo, e->buffer + e->bufAlign, e->bufferSize, e->diskPos)) {
            return -1;
        }
        e->diskPos += e->bufferSize;
        e->pos += e->bufferSize;
        toRead -= e->bufferSize;
        memcpy(buf + n, e->buffer + e->bufAlign, e->bufferSize);
        left -= e->bufferSize;
        n += e->bufferSize;
    }
    if (toRead > 0) {
        e->bufStart = e->diskPos;
        if (toRead != sDvdReadSync(&e->fileInfo, e->buffer + e->bufAlign, toRead, e->diskPos)) {
            return -1;
        }
        e->diskPos += toRead;
        if (left > 0) {
            memcpy(buf + n, e->buffer + e->bufAlign, left);
            n += left;
            e->pos += left;
        }
    }
    return n;
}

/* Unreferenced (Xbox fakelib.obj has it), so the linker strips the code;
 * its message stays at the end of this file's .rodata: without the function
 * main.dol changes. */
s32 sceIoctl(s32 fd, s32 req, void *p) {
    EmergencyMessageBox("Unsupported function.");
    return -1;
}

s32 sceClose(s32 fd) {
    u8 buf[0x4C];
    s32 off;
    s32 n;
    s32 p;

#ifdef PC_PTR8
#define CLOSING STREAM_OF(fd)
#else
#define CLOSING ((StreamEntry *)n)
    n = fd * 2;
#endif
    off = (u8*)(((uptr)buf + 0x1F) & ~0x1F) - buf;
    do {
        p = DVDClose(&CLOSING->fileInfo);
        if (p == 0) {
            sDvdReadSync(&gDvdScratchFileInfo, buf + off, 0x20, 0);
        }
    } while (p == 0);
    CLOSING->used = 0;
    return 0;
}

/* DMAChannel: 0x5A0 bytes no code references, ahead of sStreams; without it
 * main.dol changes. Name from Xbox fakelib.obj, whose DMAChannel is 0x5A0 apart
 * from the next object (CurHandler) too. Element type unknown (no Xbox type). */
static u8 DMAChannel[0x5A0];
#ifdef PC_PTR8
#elif defined(PLATFORM_PC)
#define STREAMS 4   /* a hero who joins loads at once, also while something else is loading in the background */
#else
#define STREAMS 1
#endif
#ifndef PC_PTR8
static StreamEntry sStreams[STREAMS];
#endif
static u8 sStreamBuffers[STREAMS][0x4020];

/* Stand-in PS2 memory no code here uses: two 8 KB scratchpad blocks
 * (pb_mem.c's spaddr_mem), the 16-byte target of the register pointers
 * below, and a 0x268-byte block no code references by name. MWCC places
 * them in reverse definition order. */
u8 fake_spr_mem1[0x2000];
u8 fake_spr_mem0[0x2000];
u32 fake_reg_dummy[4];
u8 fake_scratch[0x268];

/* .sdata: pointers named for PS2 hardware registers (timer, DMA, GS), all
 * aimed at fake_reg_dummy */
u32* fake_T0_MODE = fake_reg_dummy;
u32* fake_D2_CHCR = fake_reg_dummy;
u32* fake_D2_QWC = fake_reg_dummy;
u32* fake_D2_TADR = fake_reg_dummy;
u32* fake_D_STAT = fake_reg_dummy;
u32* fake_GS_SMODE2 = fake_reg_dummy;
u32* fake_GS_DISPFB1 = fake_reg_dummy;
u32* fake_GS_DISPLAY1 = fake_reg_dummy;
u32* fake_GS_DISPFB2 = fake_reg_dummy;
u32* fake_GS_DISPLAY2 = fake_reg_dummy;

s32 sceOpen(char *path, u32 flags, ...) {
    StreamEntry *e;
    s32 i;

    if (!(flags & 1)) {
        return -1;
    }
    for (i = 0; i < STREAMS; i++) {
        if (!sStreams[i].used) {
            break;
        }
    }
    if (i == STREAMS) {
        return -1;
    }
    *(StreamEntry **)&e = &sStreams[i];
    if ((uptr)e & 1) {
        return -1;
    }
    e->buffer = sStreamBuffers[i];
    {
        u8 buf[0x40];
        s32 r;
        void *info;
        s32 off;
        info = &e->fileInfo;
        off = (u8 *)(((uptr)buf + 0x1F) & ~0x1F) - buf;
        do {
            r = DVDOpen(path, info);
            if (r == 0) {
                sDvdReadSync(&gDvdScratchFileInfo, buf + off, 0x20, 0);
            }
        } while (r == 0);
    }
    e->unk1 = 1;
    e->used = 1;
    e->bufAlign = (((uptr)e->buffer + 0x1F) & ~0x1F) - (uptr)e->buffer;
    e->bufferSize = 0x4000;
    e->pos = 0;
    e->diskPos = 0;
    e->bufStart = 0;
#ifdef PC_PTR8
    return i + 1;
#else
    return (u32)e >> 1;
#endif
}


s32 WaitSema(s32 n) {
    return 0;
}

s32 SignalSema(s32 n) {
    return 0;
}

s32 CreateSema(void* p) {
    return 0;
}

s32 GetThreadId(void) {
    return 0;
}

void FlushCache(s32 n) {

}

void sceGsSyncPath(s32 mode) {

}

s32 DIntr(void) {
    return 0;
}

s32 EIntr(void) {
    return 0;
}

s32 scePadEnterPressMode(s32 port, s32 slot) {
    return 1;
}

s32 scePadInfoPressMode(s32 port, s32 slot) {
    return 0;
}

s32 scePadSetMainMode(s32 port, s32 slot, s32 offs, s32 lock) {
    return 0;
}

s32 scePadGetReqState(s32 port, s32 slot) {
    return 0;
}

s32 scePadGetState(s32 port, s32* slot) {
    if (G3DIsPadEnabled(&slot[port]) != 0) {
        return 6;
    }
    return 0;
}


s32 scePadSetActAlign(s32 port, s32 slot, u8* data) {
    return 1;
}

s32 scePadSetActDirect(s32 port, s32 slot, u8 *data) {
#ifdef PLATFORM_PC
    {
        void pc_pad_rumble_level(int chan, float level);
        pc_pad_rumble_level(slot + port * 4, data[1] / 255.0f);
    }
#endif
    G3DSetRumble(data[0] != 0, data[1] / 255.0f, slot + port * 4);
    return 1;
}


s32 scePadInfoMode(s32 port, s32 slot, s32 term, s32 offs) {
    return 7;
}

s32 scePadInfoAct(s32 port, s32 slot, s32 actno, s32 term) {
    return 0;
}


s32 scePadRead(s32 port, s32 *slot, u8 *rdata) {
    f32 StickX;
    f32 StickY;
    s32 *pad;
    s32 buttons;
    s32 i;

    buttons = 0;
    rdata[0] = 0;
    pad = &slot[port];
    rdata[1] = 0x74;
    for (i = 0; i < 16; i++) {
        if (G3DControlPadButtonPressed(pad, i)) {
            buttons |= sce_button_bits[i].mask;
        }
    }
    rdata[2] = ~buttons;
    rdata[3] = ~(buttons >> 8);
    G3DGetControlPadAnalogStick(&StickX, &StickY, pad, 0);
    rdata[4] = -127.0f * G3DGetControlPadAnalog(pad, 2) + 128.0f;
    rdata[5] = -127.0f * G3DGetControlPadAnalog(pad, 3) + 128.0f;
    rdata[6] = 127.0f * StickX + 128.0f;
    rdata[7] = -127.0f * StickY + 128.0f;
    for (i = 8; i < 20; i++) {
        rdata[i] = G3DControlPadButtonPressed(pad, sce_pressure_ids[i - 8].mask) ? 0xFF : 0;
    }
    return 0x20;
}

BOOL scePadPortOpen(s32 port, s32 slot, void* addr) {
    s32 offset = slot + port * 4;
    s32 size = G3DGetActivePadCount();

    if (offset < size) {
        return TRUE;
    }
    return FALSE;
}


s32 scePadPortClose(s32 port) {
    return 1;
}

BOOL sceMtapPortOpen(s32 port) {
    if (port * 4 < G3DGetActivePadCount()) {
        return TRUE;
    }
    return FALSE;
}

BOOL sceMtapGetConnection(s32 port) {
    if (port * 4 < G3DGetActivePadCount()) {
        return TRUE;
    }
    return FALSE;
}


s32 sceMtapInit(void) {
    return 1;
}

void sceGsSetDefDBuffDc(void* db, s16 psm, s16 w, s16 h, s32 ztest, s16 zpsm, s32 clear) {

}

s32 sceGsExecLoadImage(void* lp, void* srcaddr) {
    return 0;
}

s32 sceGsSetDefLoadImage(void* lp, s16 dbp, s16 dbw, s16 dpsm, s16 x, s16 y, s16 w, s16 h) {
    return 0;
}

s32 Deci2Call(s32 call, u16 flags, void* data) {
    return 1;
}

s32 sceGsSyncV(s32 mode) {
    return 1;
}

void sceGsSwapDBuff(void* db) {

}

void sceGsSetDefDBuff(void* dp, s32 psm, s16 w, s16 h, s32 ztest, s32 zpsm) {

}

void sceGsResetPath(void) {

}

void sceGsResetGraph(s32 mode, s16 inter, s16 omode, s16 ffmode) {

}
