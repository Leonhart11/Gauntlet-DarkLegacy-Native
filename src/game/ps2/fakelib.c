/* game/ps2/fakelib.c (Xbox fakelib.obj), .text 0x800AEA54-0x800AF574: PS2 SDK
 * shims, mostly stubs; files go to the DVD, pads to the G3D pad layer. */
#include "common.h"
#include "game/ps2/fakelib.h"
#include "game/sys/sysservice.h"
#include "game/sys/main.h"
#include "game/audio/dcs_ps2.h"
#include "game/ui/message.h"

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
    /* 0x1C */ u8 fileInfo[0x3C]; /* DVDFileInfo */
} StreamEntry;

/* DVDFileInfo (only the length is read here). */
typedef struct {
    /* 0x00 */ u8 pad[0x34];
    /* 0x34 */ s32 length;
    /* 0x38 */ u8 pad2[0x4];
} FileInfo;

s32 DVDConvertPathToEntrynum(void);
s32 DVDOpen(char *path, void *fileInfo);
s32 DVDClose(void *fileInfo);
void *memcpy(void *dst, const void *src, u32 n);
s32 DVDReadAsyncPrio(void *fileInfo, void *addr, s32 length, s32 offset, void (*callback)(s32, void *), s32 prio);
s32 DVDGetCommandBlockStatus(void *block);
u8 sDvdBusy;                     /* .sbss */
/* g3d/gcontrolpads.c functions as these PS2 shims call them: pointer pads,
 * u8 results and float rumble arguments, unlike the definitions in
 * game/g3d/gcontrolpads.h. Kept as the calls below were written. */
u8 G3DIsPadEnabled(s32*);
void G3DSetRumble(f32, f32, s32);
s32 G3DGetActivePadCount(void);
extern u8 G3DControlPadButtonPressed(void *padID, s32 buttonID);
extern void G3DGetControlPadAnalogStick(f32 *x, f32 *y, void *padID, s32 stickID);
extern f32 G3DGetControlPadAnalog(void *padID, s32 axisID);
ButtonMap sce_button_bits[16] = {
    {0x8000}, {0x2000}, {0x1000}, {0x4000}, {0x0040}, {0x0080}, {0x0020}, {0x0010},
    {0x0200}, {0x0008}, {0}, {0}, {0}, {0}, {0x0800}, {0x0400},
};
ButtonMap sce_pressure_ids[12] = {
    {1}, {0}, {2}, {3}, {7}, {6}, {4}, {5}, {10}, {12}, {11}, {13},
};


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

/* needs exceptions on: emits the extab/extabindex entry for sceFileExists (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma push
#pragma exceptions on

u8 sceFileExists(const char* FileName) {
    return DVDConvertPathToEntrynum() >= 0;
}
#pragma pop

/* needs exceptions on: emits the extab/extabindex entry for sceFileSize (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma push
#pragma exceptions on

/* needs optimize_for_size on: without it sceFileSize saves/restores r28-r31 with 4 stw/lwz pairs instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
s32 sceFileSize(char *FileName) {
    FileInfo info;
    s32 off;
    s32 length;

    {
        u8 buf[0x40];
        s32 r;
        off = (u8 *)(((u32)buf + 0x1F) & ~0x1F) - buf;
        do {
            r = DVDOpen(FileName, &info);
            if (r == 0) {
                sDvdReadSync(gDvdScratchFileInfo, buf + off, 0x20, 0);
            }
        } while (r == 0);
    }
    length = info.length;
    {
        u8 buf[0x40];
        s32 r;
        off = (u8 *)(((u32)buf + 0x1F) & ~0x1F) - buf;
        do {
            r = DVDClose(&info);
            if (r == 0) {
                sDvdReadSync(gDvdScratchFileInfo, buf + off, 0x20, 0);
            }
        } while (r == 0);
    }
    return length;
}
#pragma pop


s32 sceLseek(s32 fd, s32 offset, s32 whence) {
    s32 newPos;
    StreamEntry *entry;

    entry = (StreamEntry *)(fd * 2);
    if (whence == 0) {
        entry->pos = offset;
    } else if (whence == 1) {
        entry->pos = (s32) (entry->pos + offset);
    } else {
        entry->pos = (s32) ((u32) ((FileInfo *)entry->fileInfo)->length + offset);
    }
    newPos = entry->pos;
    if ((newPos < 0) || ((u32) newPos > (u32) ((FileInfo *)entry->fileInfo)->length)) {
        return -1;
    }
    return newPos;
}

s32 sceWrite(s32 fd, const void* buf, s32 nbyte) {
    return 0;
}

/* needs exceptions on: emits the extab/extabindex entry for sDvdReadSync (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma push
#pragma exceptions on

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

s32 sDvdReadSync(void *fileInfo, void *addr, s32 length, s32 offset) {
    s32 status;

    gDiskErrorShown = 0;
    sDvdBusy = 0;
    if (DVDReadAsyncPrio(fileInfo, addr, length, offset, NULL, 2) == 0) {
        sDvdBusy = 1;
        sDiskError(DVDGetCommandBlockStatus(fileInfo));
    }
    do {
        status = DVDGetCommandBlockStatus(fileInfo);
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
#pragma pop

#pragma push


// How much of the request the buffer already holds past the current position.
static inline s32 StreamAvail(StreamEntry *e, s32 left) {
    s32 n = e->bufStart + e->bufferSize - e->pos;
    if (left < n) {
        n = left;
    }
    return n;
}


/* needs exceptions on: emits the extab/extabindex entry for sceRead (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma exceptions on
s32 sceRead(s32 fd, u8 *buf, s32 nbyte) {
    s32 toRead;
    s32 left;
    s32 n;
    StreamEntry *e;
    u32 pos;
    s32 head;

    e = (StreamEntry *)(fd << 1);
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
            if (chunk != sDvdReadSync(e->fileInfo, e->buffer + (e->bufAlign + pos - e->bufStart), len, e->diskPos)) {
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
        if (e->bufferSize != sDvdReadSync(e->fileInfo, e->buffer + e->bufAlign, e->bufferSize, e->diskPos)) {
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
        if (toRead != sDvdReadSync(e->fileInfo, e->buffer + e->bufAlign, toRead, e->diskPos)) {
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
#pragma pop

/* Unreferenced (Xbox fakelib.obj has it), so the linker strips the code;
 * its message stays at the end of this file's .rodata: without the function
 * main.dol changes. */
s32 sceIoctl(s32 fd, s32 req, void *p) {
    EmergencyMessageBox("Unsupported function.");
    return -1;
}

/* needs exceptions on: emits the extab/extabindex entry for sceClose (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma push
#pragma exceptions on

/* needs optimize_for_size on: without it sceClose saves/restores r28-r31 with 4 stw/lwz pairs instead of stmw/lmw ; no pragma-free source found */
#pragma push
#pragma optimize_for_size on
s32 sceClose(s32 fd) {
    u8 buf[0x4C];
    s32 off;
    s32 n;
    s32 p;

    n = fd * 2;
    off = (u8*)(((u32)buf + 0x1F) & ~0x1F) - buf;
    do {
        p = DVDClose(((StreamEntry *)n)->fileInfo);
        if (p == 0) {
            sDvdReadSync(gDvdScratchFileInfo, buf + off, 0x20, 0);
        }
    } while (p == 0);
    ((StreamEntry *)n)->used = 0;
    return 0;
}
#pragma pop
#pragma pop

#pragma push

/* DMAChannel: 0x5A0 bytes no code references, ahead of sStreams; without it
 * main.dol changes. Name from Xbox fakelib.obj, whose DMAChannel is 0x5A0 apart
 * from the next object (CurHandler) too. Element type unknown (no Xbox type). */
static u8 DMAChannel[0x5A0];
static StreamEntry sStreams[1];
static u8 sStreamBuffers[1][0x4020];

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

/* needs exceptions on: emits the extab/extabindex entry for sceOpen (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma exceptions on
s32 sceOpen(char *path, u32 flags, ...) {
    StreamEntry *e;
    s32 i;

    if (!(flags & 1)) {
        return -1;
    }
    for (i = 0; i < 1; i++) {
        if (!sStreams[i].used) {
            break;
        }
    }
    if (i == 1) {
        return -1;
    }
    *(StreamEntry **)&e = &sStreams[i];
    if ((u32)e & 1) {
        return -1;
    }
    e->buffer = sStreamBuffers[i];
    {
        u8 buf[0x40];
        s32 r;
        void *info;
        s32 off;
        info = e->fileInfo;
        off = (u8 *)(((u32)buf + 0x1F) & ~0x1F) - buf;
        do {
            r = DVDOpen(path, info);
            if (r == 0) {
                sDvdReadSync(gDvdScratchFileInfo, buf + off, 0x20, 0);
            }
        } while (r == 0);
    }
    e->unk1 = 1;
    e->used = 1;
    e->bufAlign = (((u32)e->buffer + 0x1F) & ~0x1F) - (u32)e->buffer;
    e->bufferSize = 0x4000;
    e->pos = 0;
    e->diskPos = 0;
    e->bufStart = 0;
    return (u32)e >> 1;
}
#pragma pop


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

/* Unreferenced PS2 VU0 helper (Xbox fakelib.obj has it), stripped by the
 * linker; its s32->f32 conversion puts the magic double first in .sdata2:
 * without it main.dol changes. */
void sceVu0ITOF0Vector(f32 *vOut, s32 *vIn) {
    vOut[0] = vIn[0];
    vOut[1] = vIn[1];
    vOut[2] = vIn[2];
    vOut[3] = vIn[3];
}

/* needs exceptions on: emits the extab/extabindex entry for scePadGetState (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma push
#pragma exceptions on

s32 scePadGetState(s32 port, s32* slot) {
    if (G3DIsPadEnabled(&slot[port]) != 0) {
        return 6;
    }
    return 0;
}
#pragma pop


s32 scePadSetActAlign(s32 port, s32 slot, u8* data) {
    return 1;
}

/* needs exceptions on: emits the extab/extabindex entry for scePadSetActDirect (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma push
#pragma exceptions on

s32 scePadSetActDirect(s32 port, s32 slot, u8 *data) {
    G3DSetRumble(data[0] != 0, data[1] / 255.0f, slot + port * 4);
    return 1;
}
#pragma pop


s32 scePadInfoMode(s32 port, s32 slot, s32 term, s32 offs) {
    return 7;
}

s32 scePadInfoAct(s32 port, s32 slot, s32 actno, s32 term) {
    return 0;
}

/* needs exceptions on: emits the extab/extabindex entry for scePadRead (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma push
#pragma exceptions on

/* needs opt_strength_reduction off: without it scePadRead walks sce_button_bits/sce_pressure_ids with a pointer instead of base + i*4 offset registers ; no pragma-free source found */
#pragma opt_strength_reduction off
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
#pragma pop

/* needs exceptions on: emits the extab/extabindex entry for scePadPortOpen (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma push
#pragma exceptions on
/* needs optimize_for_size on: without it scePadPortOpen saves/restores r30-r31 with 2 stw/lwz pairs instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
BOOL scePadPortOpen(s32 port, s32 slot, void* addr) {
    s32 offset = slot + port * 4;
    s32 size = G3DGetActivePadCount();

    if (offset < size) {
        return TRUE;
    }
    return FALSE;
}
#pragma pop


s32 scePadPortClose(s32 port) {
    return 1;
}

/* needs exceptions on: emits the extab/extabindex entry for sceMtapPortOpen (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma push
#pragma exceptions on

BOOL sceMtapPortOpen(s32 port) {
    if (port * 4 < G3DGetActivePadCount()) {
        return TRUE;
    }
    return FALSE;
}
#pragma pop

/* needs exceptions on: emits the extab/extabindex entry for sceMtapGetConnection (exception tables only, no source construct controls them) ; no pragma-free source found */
#pragma push
#pragma exceptions on
BOOL sceMtapGetConnection(s32 port) {
    if (port * 4 < G3DGetActivePadCount()) {
        return TRUE;
    }
    return FALSE;
}
#pragma pop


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
