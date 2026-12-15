/* game/pb/pb_diag.c: 0x800a573c-0x800a87c8, merged from 13 single-function units. */
#include "types.h"
#include "game/ml_text.h"
#include "game/mbobject.h"

/* ===== auto/text_800A573C.c ===== */
#pragma push
#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* GDL diagnostic / debug HUD overlay (GCN PB_DIAG.OBJ region,
 * 0x800A573C-0x800A87C8). The Xbox shell3D PDB stubs this module out
 * (pbDiagMenu/pbDiagMenuDraw are 1-byte no-ops there), so most GCN names
 * are provisional/descriptive. This module draws the audio/frame/object/
 * texture diagnostic screens and a debug menu, driven by pad input via the
 * `buttons` control-state block. pbDiagCtrlInt / pbDiagCtrlFloat adjust a
 * menu value from D-pad/stick input with key-repeat + wrap.
 *
 * Status (2026-09-13, stock GC 1.2.5): all 15 function bodies are present;
 * 8 have byte-exact native instruction bodies. Audio, SoundRow, Info,
 * Texture, Object, Menu and Reset retain code residuals. The TU remains
 * NonMatching: data ownership/placement and complete native equivalence
 * are still open; the default link uses the extracted fallback object. */


/* ---- shared record types ---- */

/* one 0x30-byte animation/list row (name at +0, playback rate at +0x22) */
typedef struct atreeseq {
    char name[0x22];
    s16 framerate;               /* 0x22 */
    u8 _pad24[0xC];
} atreeseq;             /* 0x30 */

/* anim-list header: row array at +0, row count at +0x14 */
typedef struct atreeheader {
    atreeseq* seq;
    u8 _pad4[0x10];
    s32 numseqs;              /* 0x14 */
} atreeheader;

typedef struct atreeinfo {
    char name[0x20];
    s32 offset;             /* 0x20: byte offset of this item's atreeheader from the menu */
} atreeinfo;             /* 0x24 */

typedef struct atreelist {
    s16 natrees;
    u8 _pad2[2];
    atreeinfo* atreeinfo;    /* 0x04 */
} atreelist;

/* string-row object view (wg->f30 entries point at these) */
typedef struct OBJDEF {       /* 24-byte string row */
    char name[22];
    s16  nframes;
} OBJDEF;

typedef struct MODELHEADER {
    u8   _pad00[32];
    char ModelName[40];          /* 0x20 */
    u32  romtex_cnt;            /* 0x48 */
    u32  objdef_cnt;             /* 0x4C */
    u8   _pad50[8];
    u8*  romtexs;              /* 0x58: 16-byte texdef records */
    OBJDEF* objdefs;          /* 0x5C: 24-byte objdefs */
} MODELHEADER;

/* wg->f30 object-view entry: 16-byte stride, view ptr at +4 */
typedef struct ObjEnt {
    s32 a;
    MODELHEADER* header;
    s32 c;
    s32 d;
} ObjEnt;

typedef struct PBGLOBAL {
    u8 _pad0[0x30];
    ObjEnt* model_p;
} PBGLOBAL;

typedef struct atree {
    s32* root;
    atreeseq* seqheader;
    u8 unk8[0xC];
    s16 numframes;
    u8 unk16[6];
    f32 frame;
    u8 unk20[0x18];
    s16 repeat;
    u8 unk3A[0xE];
} atree;                 /* atree, 0x48 */

typedef struct DiagBgColor {
    s32 r;
    s32 g;
    s32 b;
} DiagBgColor;   /* 0x0C */

typedef struct DiagMenuEntry {
    char name[8];
    s32 (*fn)(void);
} DiagMenuEntry;

/* gDiagData (.data, 0x170 bytes) */
typedef struct DiagData {
    DiagBgColor bg[9];      /* 0x00 */
    s32 bgColor[9];         /* 0x6C */
    f32 pos[3];             /* 0x90 */
    DiagMenuEntry menu[5];  /* 0x9C */
    s16 tilePos[56];        /* 0xD8 */
    s16 tileSize[12];       /* 0x148 */
    char* filterNames[4];   /* 0x160 */
} DiagData;

/* pad/state block at buttons */
/* pad/state area at buttons (.bss, 0x620 bytes) */
typedef struct DiagState {
    /* 0x000 */ u32 pad[12];            /* held[4], pressed[4], released[4] per port */
    /* 0x030 */ s32 btnsB8[16];         /* per-object row cursor (gDiagBtns_B8) */
    /* 0x070 */ s32 btnsF8[16];         /* per-bank texture cursor (gDiagBtns_F8) */
    /* 0x0B0 */ s32 menuList[24];       /* per-menu list highlight (gDiagMenuList) */
    /* 0x110 */ s32 menuSub[24];        /* per-menu anim row */
    /* 0x170 */ f32 rot[3];
    /* 0x17C */ f32 pos[3];
    /* 0x188 */ s32 blits[8];
    /* 0x1A8 */ s32 f1A8;
    u8 unk1AC[0x1C];
    /* 0x1C8 */ atree anim;
    /* 0x210 */ s32 frames[0x100];
    /* 0x610 */ f32 savedPos[3];
    u8 unk61C[4];
} DiagState;


/* OBJECT_NODE preview sub-record (MBObject.data.romobj) */
typedef struct ROMOBJECT {
    f32 InvRad;
    f32 BndRad;
    u8 unk8[0x18];
    s32 VertCount;
    s32 TriCount;
    s32 IDnum;
    OBJDEF* ObjDef;
} ROMOBJECT;

/* texture-screen views */
typedef struct BtnView {
    u8  _pad0[112];
    s32 cursors[70];        /* 0x70 */
    u32 blits[8];           /* 0x188 */
    u32 f424;               /* 0x1A8 */
} BtnView;

typedef struct DiagModelInfo {
    MODELHEADER* header;
    u8 _pad04[8];
    s32 unready;            /* 0x0C */
} DiagModelInfo;

typedef struct DiagTexDef {
    u8  _pad0[2];
    u16 flags;              /* 0x02 */
    u8  _pad4[12];
} DiagTexDef;               /* 0x10 */

/* ---- data ---- */
extern PBGLOBAL* gWinGlobals;
extern u32 pad_repedges[4];
extern u32 pad_edges[4];
extern u32 pad_levels[4];
extern f32 gIdentityMatrix[];
extern s32 gDiag_DE8;
extern s32 gDiag_DEC;
extern s32 gDiag_F00;
extern s32 gGameBusy;
extern f32 gClockFrameStep;
extern u64 gControllerButtons;
extern s32 natreelists;
extern atreelist* whichatree[];
extern s32 atree_handles[];
extern u8 atree_scroll[][0x10];
extern s32 sAudioQueBusy;
extern s32 sAudioMute;
extern f32 gGameTime;

/* ---- functions ---- */
extern int strlen(const char* s);
extern int sprintf(char* dst, const char* fmt, ...);
extern int printf(const char* fmt, ...);
extern void audio_init(void);
extern void AudioEmptyCb2(void);
extern s32 RandInt(s32 range);
extern f32 Random(f32 range);
extern void AudioClearTracks(void);
extern s32 AudioBankQueueName(u8* snd, u8* name, int a);
extern s32 sndFxStartVoice(s32 slot, u32 id, s32 volA, s32 a, s32 volB, s32 pan);
extern s32 AudioSetMode(u8* bank);
extern void AudioKillMask(u32 mask);
extern void sndFxResetVoices(void);
extern void AudioStopSelect(void);
extern void AudioSelectReset(void);
extern void DebugCamInit(void);
extern void MBTreeInit(void);
extern void MBSetAmbient(f32 intensity, s32 rgb);
extern void MBAddLight(s32 dir, s32 color, f32 intensity);
extern void MBWindowViewport(f32 a, f32 b, f32 c, f32 d);
extern void MBSetBGColor(s32 r, s32 g, s32 b);
extern MBObject* MBOX_NewObject(char* name, f32* mtx, s32 a, s32 b);
extern s32 MBOX_FindTexture_Err(char* name, s32 a, s32 b);
extern s32 MBOX_FindTexture(void* name, s32 arg);
extern s32 MBCreateBlit(s32 a, s32 tex, s32 b, s32 c, s32 d, s32 e);
extern void mbBlitCvtCoord(u32 blit, f32 v);
extern void MBBlitSetColor(u32 blit, s32 color);
extern void MBSetObject(MBObject* obj, s32 id);
extern void MBTreeSetAltTex(MBObject* obj, s32 idx, s32 tex, s32 a);
extern void MBTreeSetAmbientAdd(s32 node, s32 amount, s32 a);
extern void MBNodeSetParent(s32 node, MBObject* parent);
extern void CreatePYRMatrix(MBObject* obj, f32* pyr);
extern s32 MBOX_ReallyFindObject(OBJDEF* entry, s32 a, s32 b, s32 c);
extern void InitTexMods(atreelist* menu, s32 arg);
extern void DoTexMods(atreelist* menu);
extern void AtreeDelete(atree* slot);
extern s32* AtreeInit(atreeheader* list, atree* slot, void* params, s32 a);
extern void DoAnimateTreeFrame(atree* slot, s32 sel, s32 frame, s32 mode);
extern void* MBOX_GetTexDef(u32 id);
extern void MBSetTexMipK(int a);
extern void mbBlitUpdateEntry(u32 blit, int idx, u32 flags);
extern void MBRemoveBlit(u32 blit);
extern void mbInitBlitEntry(u32 blit, u32 id, int a);
extern void mbBlitCalcRect(u32 blit, s32* x, s32* y, int a);
extern void mbBlitCalcWidth(u32 blit, s32 x, s32 y, f32 v);
extern s32 mbBlitStub343C(u32 blit);
f32 pbDiagCtrlFloat(s32 axis, s32 pad, f32 val, f32 inc, f32 min, f32 max);
s32 pbDiagCtrlInt(s32 axis, s32 pad, s32 val, s32 inc, s32 min, s32 max);
void pbDiagDrawColorBars(void);
void pbDiagDrawStrRow(MODELHEADER* p);
void pbDiagDrawSoundRow(void);
void pbDiagDrawMenuA(atreeheader* list);
void pbDiagDrawMenuB(atreelist* menu);
void pbDiagDrawTexLabel(MODELHEADER* tb, s32 bank);
void pbInitDiagMenu(void);
s32 pbDiagDrawObject(void);
s32 pbDiagDrawTexture(void);
s32 pbDiagDrawInfo(void);
s32 pbDiagDrawAudio(void);
s32 pbDiagExit(void);

/* ---- .data ---- */
static DiagBgColor sDiagBgColors[9] = {
    { 0, 0, 0 }, { 0x40, 0x40, 0x40 }, { 0x7F, 0, 0 }, { 0, 0x7F, 0 }, { 0, 0, 0x7F },
    { 0xFF, 0, 0 }, { 0, 0xFF, 0 }, { 0, 0, 0xFF }, { 0xC8, 0xC8, 0xC8 },
};
static s32 sDiagBlitColors[9] = {
    0x000000, 0x202020, 0x300000, 0x003000, 0x000030, 0xFF0000, 0x00FF00, 0x0000FF, 0xC8C8C8,
};
static f32 sDiagDefaultPos[3] = { 0.0f, -3.0f, -15.0f };
static DiagMenuEntry sDiagMenu[5] = {
    { "Objects", pbDiagDrawObject },
    { "Texture", pbDiagDrawTexture },
    { "Anims", pbDiagDrawInfo },
    { "Audio", pbDiagDrawAudio },
    { "Exit", pbDiagExit },
};
static s16 sDiagTilePos[56] = {
    0x100, 0x000, 0x1FF, 0x000, 0x1FF, 0x0FF, 0x100, 0x0FF,
    0x100, 0x100, 0x17F, 0x100, 0x17F, 0x17F, 0x100, 0x17F,
    0x180, 0x100, 0x1BF, 0x100, 0x1BF, 0x13F, 0x180, 0x13F,
    0x1C0, 0x100, 0x1DF, 0x100, 0x1DF, 0x11F, 0x1C0, 0x11F,
    0x1C0, 0x120, 0x1CF, 0x120, 0x1CF, 0x12F, 0x1C0, 0x12F,
    0x1C0, 0x130, 0x1C7, 0x130, 0x1C7, 0x137, 0x1C0, 0x137,
    0x1C0, 0x138, 0x1C3, 0x138, 0x1C3, 0x13B, 0x1C0, 0x13B,
};
static s16 sDiagTileSize[12] = { 0x100, 0x100, 0x80, 0x80, 0x40, 0x40, 0x20, 0x20, 0x10, 0x10, 0x8, 0x8 };
static char* sDiagFilterNames[4] = { "WRAP", "CLAMP S", "CLAMP T", "CLAMP ST" };
static char* sDiagTrackNames[8] = {
    "DYNAMIC", "TRACK0 ", "TRACK1 ", "TRACK2 ", "TRACK3 ", "TRACK4 ", "TRACK5 ", NULL,
};

/* ---- .bss ---- */
static u32 sPadHeld[4];
static u32 sPadDown[4];
static u32 sPadUp[4];
static s32 gDiagBtns_B8[16];
static s32 gDiagBtns_F8[16];
static s32 gDiagMenuList[24];
static s32 gDiagMenuSub[24];
static f32 sDiagRot[3];
static f32 sDiagPos[3];
static s32 sDiagBlits[8];
static s32 sDiagBlitFlags[8];
static atree sDiagAnim;
static s32 sDiagFrames[0x100];
static f32 sDiagSavedPos[3];

/* ---- .sdata ---- */
static s32 gDiagTurbo = 1;
static s32 gDiagMenuIdx = 1;
static f32 gDiag_E68 = 1.0f;
static s32 gDiag_E6C = -1;
static s32 gDiag_E70 = -1;

/* ---- .sbss ---- */
static s32 gDiagWhiteObj;
static s32 gDiag_D4;
static u32 gDiag_D8;
static s32 gDiag_DC;
static s32 gDiag_E0;
static s32 gDiag_E4;
static s32 gDiagRepeatDelay;
static s32 gDiagRepeatRate;
static s32 gDiag_F0;
static s32 gDiag_F4;
static s32 sDiagTreeListCount;
static MBObject* gDiag_FC;
static u32 gDiag_D00;
static u32 gDiag_D04;
static s32 gDiag_D08;
static s32 gDiag_D0C;
static s32 gDiag_D10;
static u8* gDiag_D14;
static s32 gDiagListSel;
static atreeheader* gDiag_D1C;
static f32 gDiag_D20;
static f32 gDiag_D24;
static s32 gDiag_D28;
static s32 gDiag_D2C;
static s32 gDiag_D30;
static s32 gDiag_D34;
static s32 gDiag_D38;
static s32 gDiag_D3C;
static s32 gDiag_D40;
static s32 gDiag_D44;
static s32 gDiag_D48;
static s32 gDiag_D4C;
static s32 gDiag_D50;
static s32 gDiag_D54;
static s32 gDiag_D58;
static f32 gDiag_D5C;
static u16 gDiag_D60;

/* ---- .data (owned by another unit) ---- */

/* audio browser: bank/sound/voice playback console over the sound driver.
 * Layout cross-verified against game/audio/audio.c's independently
 * reconstructed AudioRomRoot/AudioRomModeBankEntry/AudioRomBankEntry (same
 * audatps2.rom data, loaded once via AudioLoadRom): this TU's
 * `sAudioBankTable->banks` (stride 9364) is audio.c's `AudioRomRoot.modes`,
 * an array of "mode" records (name[16] + bankCount + 32 SndSlots entries);
 * `sAudioBankTable->subs` (stride 44) is audio.c's `AudioRomRoot.banks`
 * (AudioRomBankEntry); the local field names below predate the
 * cross-reference and are kept for source-diff stability. `numParts` and
 * `soundCount` name two fields AudioLoadRom's byte-swap pass touches but
 * never itself reads (its own comments leave them unnamed "_014/_018"
 * style); the names here come from this TU's own loop-bound usage. */
typedef struct SndSlots {
    char name[20];   /* 0x00: bank/part name (24-byte field overlapping f014) */
    s32 f014;        /* 0x14 (20): matches audio.c's own unnamed field at
                       * this exact offset in AudioRomModeBankEntry (also
                       * byte-swapped by AudioLoadRom but never itself
                       * interpreted there); this TU's case-2 voice-row
                       * cursor bound reads it (pbDiagDrawAudio) but the
                       * value's real meaning is unconfirmed. */
    s32 numParts;    /* 0x18 (24): valid slots[] entries (loop bound) */
    s32 slots[64];   /* 0x1C (28): ROM sub-bank ids, one per part */
    s32 loadedPart;  /* 0x11C (284): currently-loaded part index */
    s32 loadedHandle;/* 0x120 (288) */
} SndSlots;            /* 0x124 (292): one of AudioRomMode.banks[32] */

/* sAudioBankTable->banks[] element (9364-byte stride: name + count + 32
 * SndSlots entries, verified by AudioLoadRom's 9364-byte mode stride). */
typedef struct AudioRomMode {
    char     name[16];  /* 0x00 */
    s32      bankCount; /* 0x10 (16): valid banks[] entries */
    SndSlots banks[32]; /* 0x14 (20) */
} AudioRomMode;          /* 0x2494 (9364) */

/* sAudioBankTable->subs[] element (44-byte stride, audio.c's
 * AudioRomBankEntry: firstSound@38/loadState@40/handle@42 verified there;
 * soundCount@36 sits in what audio.c leaves as unread padding but this
 * TU's D30-windowing loops (pbDiagDrawAudio/pbDiagDrawSoundRow) both read
 * it as the voice[]-range count owned by this sub-bank entry). */
typedef struct AudioSubEntry {
    u8  _pad0[16];
    char name[20];   /* 0x10 */
    s16 soundCount;  /* 0x24 (36): voice[] entries owned by this sub-bank */
    s16 firstSound;  /* 0x26 (38): first voice[] index */
    s16 loadState;   /* 0x28 (40) */
    u16 handle;      /* 0x2A (42) */
} AudioSubEntry;       /* 0x2C (44) */

typedef struct VoiceRec {
    char name[20];
    f32 dur;        /* 0x14 */
    u8  _pad18[4];
} VoiceRec;         /* 28-byte voice record */
typedef struct AudioBankTable {
    s32 count;
    u8  _pad04[8];
    AudioRomMode* banks;
    AudioSubEntry* subs;
    VoiceRec* voices;
} AudioBankTable;
extern AudioBankTable* sAudioBankTable;



/* Small inline helpers used by pbDiagDrawAudio. Each inlined call that
 * returns a value keeps its own (dead) stack slot for the result, which is
 * what gives the function its 0xc0 frame; DiagCtrl's copied `cur` argument
 * also shapes the register allocator's graph (rodata/bss bases r30/r31). */
static inline s32 DiagCtrl(s32 row, s32 pad, s32 cur, s32 max)
{
    return pbDiagCtrlInt(row, pad, cur, 1, 0, max);
}

static inline u32 CurVoiceId(void)
{
    return gDiag_D30 | (sAudioBankTable->banks[gDiag_D28].banks[gDiag_D2C].slots[gDiag_D34] << 16);
}

static inline f64 DiagMin(f64 a, f64 b)
{
    return (a < b) ? a : b;
}

static inline AudioRomMode* CurAudioMode(void)
{
    return sAudioBankTable->banks + gDiag_D28;
}

s32 pbDiagDrawAudio(void)
{
    char buf[76];
    VoiceRec* f;
    SndSlots* seq;
    AudioSubEntry* e;
    AudioRomMode* grp;
    s32 v;
    u32 id;
    u32 w;
    f32 dur;

    if (gDiag_E4 != gDiag_E0) {
        v = 0;
        gDiag_D34 = v;
        gDiag_D30 = v;
        gDiag_D2C = v;
        gDiag_D28 = v;
        gDiag_D38 = 2;
        gDiag_D3C = v;
        gDiag_D40 = 127;
        gDiag_D44 = 127;
        gDiag_D48 = -1;
        gDiag_D4C = -1;
        gDiag_D50 = v;
        gDiag_D54 = v;
        gDiag_D58 = v;
        audio_init();
        AudioEmptyCb2();
        gDiag_D60 = v;
        gDiag_D5C = 0.0f;
    }
    xyechofc(0x0000FF00, -1, 1, "AUDIO VIEW");
    xyechofc(0x00FF0000, 2, 4, "MODE    PART/BANK      Sound NAME         NUM       LENGTH");
    pbDiagDrawSoundRow();
    grp = CurAudioMode();
    seq = &grp->banks[gDiag_D2C];
    e = sAudioBankTable->subs + seq->slots[gDiag_D34];
    f = sAudioBankTable->voices + e->firstSound;
    v = gDiag_D58;
    if (v != 0 && gGameTime >= gDiag_D5C) {
        if (v >= 2 && v <= 4) {
            gDiag_D30 = gDiag_D30 + 1;
        } else if (v > 4) {
            gDiag_D30 += RandInt(v) + 1;
        }
        while (gDiag_D30 >= e->soundCount) {
            gDiag_D30 = gDiag_D30 - e->soundCount;
            if (gDiag_D34 < seq->numParts - 1) {
                gDiag_D34 = gDiag_D34 + 1;
            } else {
                v = (gDiag_D2C + 1) % grp->bankCount;
                gDiag_D34 = 0;
                gDiag_D2C = v;
            }
            seq = &grp->banks[gDiag_D2C];
            e = sAudioBankTable->subs +
                grp->banks[gDiag_D2C].slots[gDiag_D34];
        }
        f = sAudioBankTable->voices + e->firstSound;
        if (f[gDiag_D30].dur > 0.0) {
            if (seq->loadedPart != gDiag_D34) {
                AudioClearTracks();
                gDiag_D60 = AudioBankQueueName((u8*)seq, (u8*)e + 16, 0);
            }
            id = gDiag_D30 | (sAudioBankTable->banks[gDiag_D28].banks[gDiag_D2C].slots[gDiag_D34] << 16);
            v = sndFxStartVoice(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
            gDiag_D60 = v;
            gDiag_D54 = (v >> 8) & 0xFF;
            if (gDiag_D58 <= 2) {
                dur = f[gDiag_D30].dur;
                gDiag_D5C = (f32)(gGameTime + DiagMin(10.0, dur));
            } else if (gDiag_D58 == 4) {
                gDiag_D5C = (f32)(0.1 + gGameTime);
            } else {
                gDiag_D5C = (f32)(1.0 + gGameTime + Random(2.0f));
            }
        }
    }
    sprintf(buf, "VOL:%03d", gDiag_D40);
    xyechofc((gDiag_D3C == 0) ? 0x0000FF00 : 0x00FFFFFF, 2, 37, buf);
    sprintf(buf, "PAN:%03d", gDiag_D44);
    xyechofc((gDiag_D3C == 1) ? 0x0000FF00 : 0x00FFFFFF, 16, 37, buf);
    sprintf(buf, "MASTERVOL:%03d", gDiag_D48);
    xyechofc((gDiag_D3C == 2) ? 0x0000FF00 : 0x00FFFFFF, 26, 37, buf);
    sprintf(buf, "TESTMODE:%2d  ", gDiag_D58);
    xyechofc(0x00FF0000, 45, 37, buf);
    sprintf(buf, "TRACK:%s", sDiagTrackNames[gDiag_D4C + 1]);
    xyechofc((gDiag_D3C == 3) ? 0x0000FF00 : 0x00FFFFFF, 2, 38, buf);
    sprintf(buf, "PRI:%03d", gDiag_D50);
    xyechofc((gDiag_D3C == 4) ? 0x0000FF00 : 0x00FFFFFF, 16, 38, buf);
    switch (gDiag_D38 = DiagCtrl(0, 0, gDiag_D38, 3)) {
    case 0:
        v = DiagCtrl(1, 0, gDiag_D28, sAudioBankTable->count);
        if (v != gDiag_D28) {
            gDiag_D28 = v;
            gDiag_D30 = 0;
            gDiag_D34 = 0;
            gDiag_D2C = 0;
            gDiag_D60 = AudioSetMode((u8*)(sAudioBankTable->banks + v));
        }
        break;
    case 1:
        if (gDiagRepeatDelay != 0) {
            break;
        }
        w = sPadHeld[0];
        if (w & 0xC0) {
            gDiagRepeatDelay = gDiagRepeatRate;
            if (gDiag_D34 < seq->numParts - 1) {
                gDiag_D34 = gDiag_D34 + 1;
                e = sAudioBankTable->subs + seq->slots[gDiag_D34];
            } else {
                gDiag_D2C = (gDiag_D2C + 1) % grp->bankCount;
                gDiag_D34 = 0;
                seq = &grp->banks[gDiag_D2C];
                e = sAudioBankTable->subs + seq->slots[0];
            }
        } else if (w & 0x30) {
            gDiagRepeatDelay = gDiagRepeatRate;
            if (gDiag_D34 > 0) {
                gDiag_D34 = gDiag_D34 - 1;
                e = sAudioBankTable->subs + seq->slots[gDiag_D34];
            } else {
                gDiag_D2C = gDiag_D2C - 1;
                if (gDiag_D2C < 0) {
                    gDiag_D2C = grp->bankCount - 1;
                }
                seq = &grp->banks[gDiag_D2C];
                gDiag_D34 = seq->numParts - 1;
                e = sAudioBankTable->subs + seq->slots[gDiag_D34];
            }
        } else {
            break;
        }
        gDiag_D30 = 0;
        if (seq->loadedPart != gDiag_D34) {
            AudioClearTracks();
            gDiag_D60 = AudioBankQueueName((u8*)seq, (u8*)e + 16, 0);
        }
        break;
    case 2:
        w = seq->f014;
        v = DiagCtrl(1, 0, gDiag_D30, w);
        if (v != gDiag_D30) {
            gDiag_D30 = v;
            if (sPadHeld[0] & 0x02000000) {
                id = CurVoiceId();
                v = sndFxStartVoice(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
                gDiag_D60 = v;
                gDiag_D54 = (v >> 8) & 0xFF;
                dur = f[gDiag_D30].dur;
                if (dur > 0.0) {
                    gDiag_D5C = (f32)(gGameTime + DiagMin(10.0, dur));
                } else {
                    gDiag_D5C = 10.0f + gGameTime;
                }
            }
        }
        break;
    }
    if ((sPadDown[0] & 0x02000000) ||
        ((sPadHeld[0] & 0x02000000) && gGameTime >= gDiag_D5C)) {
        id = CurVoiceId();
        v = sndFxStartVoice(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
        gDiag_D60 = v;
        gDiag_D54 = (v >> 8) & 0xFF;
        dur = f[gDiag_D30].dur;
        if (dur > 0.0) {
            gDiag_D5C = (f32)(gGameTime + DiagMin(10.0, dur));
        } else {
            gDiag_D5C = 10.0f + gGameTime;
        }
    }
    if (sPadDown[0] & 0x04000000) {
        if (gDiag_D4C < 0) {
            AudioKillMask(gDiag_D54);
        } else {
            AudioKillMask(1 << gDiag_D4C);
        }
        sAudioQueBusy = 0;
        gDiag_D5C = 0.0f;
    }
    if (sPadDown[0] & 0x01000000) {
        sndFxResetVoices();
        gDiag_D58 = 0;
    }
    switch (gDiag_D3C = DiagCtrl(0, 1, gDiag_D3C, 5)) {
    case 0:
        gDiag_D40 = DiagCtrl(1, 1, gDiag_D40, 255);
        break;
    case 1:
        gDiag_D44 = DiagCtrl(1, 1, gDiag_D44, 255);
        break;
    case 2:
        v = DiagCtrl(1, 1, gDiag_D48, 255);
        if (v != gDiag_D48 && sAudioMute == 0) {
            gDiag_D48 = v;
            AudioEmptyCb2();
            sAudioQueBusy = 0;
        }
        break;
    case 3:
        gDiag_D4C = pbDiagCtrlInt(1, 1, gDiag_D4C, 1, -1, 5);
        break;
    case 4:
        gDiag_D50 = DiagCtrl(1, 1, gDiag_D50, 127);
        break;
    }
    if (sPadDown[1] & 0x04000000) {
        switch (gDiag_D3C) {
        case 0:
            gDiag_D40 = 127;
            break;
        case 1:
            gDiag_D44 = 127;
            break;
        case 2:
            if (gDiag_D48 != 127 && sAudioMute == 0) {
                gDiag_D48 = 127;
                AudioEmptyCb2();
                sAudioQueBusy = 0;
            }
            break;
        case 3:
            gDiag_D4C = -1;
            break;
        case 4:
            gDiag_D50 = 0;
            break;
        }
    }
    if ((sPadDown[1] & 0x02000000) ||
        ((sPadHeld[1] & 0x02000000) && gGameTime >= gDiag_D5C)) {
        id = CurVoiceId();
        v = sndFxStartVoice(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
        gDiag_D60 = v;
        gDiag_D54 = (v >> 8) & 0xFF;
        dur = f[gDiag_D30].dur;
        if (dur > 0.0) {
            gDiag_D5C = (f32)(gGameTime + DiagMin(10.0, dur));
        } else {
            gDiag_D5C = 10.0f + gGameTime;
        }
    }
    if (sPadDown[1] & 0x01000000) {
        switch (gDiag_D58) {
        case 0:
            gDiag_D58 = 1;
            break;
        case 1:
            gDiag_D58 = 2;
            break;
        case 2:
            gDiag_D58 = 3;
            break;
        case 3:
            gDiag_D58 = 4;
            break;
        case 4:
            gDiag_D58 = 16;
            break;
        case 16:
            gDiag_D58 = 64;
            break;
        case 64:
        default:
            gDiag_D58 = 0;
            break;
        }
        gDiag_D5C = 0.0f;
    }
    sprintf(buf, "ACK: 0x%04x ", gDiag_D60);
    xyechofc(0x00FF0000, 2, 39, buf);
    if (sPadHeld[0] & 0x08000000) {
        sndFxResetVoices();
        return 1;
    }
    return 0;
}
#pragma pop

/* ===== auto/text_800A6418.c ===== */
#pragma push
#pragma exceptions on
#pragma opt_strength_reduction off
void pbDiagDrawSoundRow(void)
{
  s32 m;
  s32 selB;
  s32 selC;
  s32 cnt;
  char buf[128];
  s32 j;
  s32 k;
  s32 color;
  s32 i;
  AudioRomMode *a;
  SndSlots *b;
  s32 end;
  s32 start;
  s32 sel;
  s32 n;
  AudioSubEntry *c;
  color = (gDiag_D38 == 0) ? (0xFFFF00) : (0xFF00);
  for (i = 0; i < sAudioBankTable->count; i++)
  {
    sprintf(buf, "%-19s", sAudioBankTable->banks[i].name);
    xyechofc((i == gDiag_D28) ? (color) : (0xFFFFFF), 2, i + 5, buf);
  }

  a = &sAudioBankTable->banks[gDiag_D28];
  color = (gDiag_D38 == 1) ? (0xFFFF00) : (0xFF00);
  selB = gDiag_D2C;
  sel = -1;
  selC = gDiag_D34;
  cnt = a->bankCount;
  for (k = 0, n = 0; k < cnt; k++, n++)
  {
    for (m = 0; m < a->banks[k].numParts; m++, n++)
    {
      if ((k == selB) && (m == selC))
      {
        sel = n;
      }
    }

  }

  start = ((sel - 15) > 0) ? (sel - 15) : (0);
  end = start + 29;
  if (end >= n)
  {
    end = n - 1;
    start = ((end - 29) > 0) ? (end - 29) : (0);
  }
  n = 0;
  for (i = n; i < a->bankCount; i++)
  {
    b = &a->banks[i];
    if ((n >= start) && (n <= end))
    {
      sprintf(buf, "%-19s", b->name);
      xyechofc((i == gDiag_D2C) ? (color) : (0xFFFFFF), 10, (n + 5) - start, buf);
    }
    n++;
    for (j = 0; j < b->numParts; j++)
    {
      c = &sAudioBankTable->subs[b->slots[j]];
      if ((n >= start) && (n <= end))
      {
        sprintf(buf, "  %-17s", c->name);
        xyechofc(((i == gDiag_D2C) && (j == gDiag_D34)) ? (color) : (0xFFFFFF), 10, (n + 5) - start, buf);
      }
      n++;
    }

  }

  for (; n < 30; n++)
  {
    xyechofc(0xFFFFFF, 10, n + 5, "                    ");
  }

  {
    SndSlots *b = &sAudioBankTable->banks[gDiag_D28].banks[gDiag_D2C];
    AudioSubEntry *c = &sAudioBankTable->subs[b->slots[gDiag_D34]];
    s32 j;
    VoiceRec *d = &sAudioBankTable->voices[c->firstSound];
    s32 end;
    s32 count;
    color = (gDiag_D38 == 2) ? (0xFFFF00) : (0xFF00);
    start = ((start = gDiag_D30 - 15) > 0) ? (start) : (0);
    end = start + 29;
    count = c->soundCount;
    if (end >= count)
    {
      end = count - 1;
      if ((end - 29) > 0)
      {
        start = end - 29;
      }
      else
      {
        start = 0;
      }
    }
    n = 0;
    for (j = 0; j < c->soundCount; j++)
    {
      if ((n >= start) && (n <= end))
      {
        sprintf(buf, "%-18s 0x%06x  %05.2Lf  ", d[j].name, ((b->slots[gDiag_D34] & 0x7FFF) << 16) | j, d[j].dur);
        xyechofc((j == gDiag_D30) ? (color) : (0xFFFFFF), 25, (n + 5) - start, buf);
      }
      n++;
    }

    for (; n < 30; n++)
    {
      xyechofc(0xFFFFFF, 25, n + 5, "                                     ");
    }

  }
}
#pragma opt_strength_reduction reset
#pragma pop

/* ===== auto/text_800A6884.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
#define DBG_SEQ() ((atreeheader *)((u8 *)list + list->atreeinfo[work->menuList[gDiagMenuIdx]].offset))

static inline void DbgClearFrames(void)
{
    s32 i;

    for (i = 0; i < 0x100; i++) {
        sDiagFrames[i] = 0;
    }
}
static inline atreeheader *DbgGetSeq(atreelist *list, DiagState *work)
{
    return DBG_SEQ();
}

static inline s32 DiagListCount(atreeheader *seq)
{
    return seq->numseqs;
}

static inline void DbgNextItem(DiagState *work, atreelist *list)
{
    s32 *item = (s32 *)((u8 *)work + gDiagMenuIdx * 4);

    if (++*(item += 0xB0 / 4) >= list->natrees) {
        *item = 0;
    }
}

static inline void DbgPrevItem(DiagState *work, atreelist *list)
{
    s32 *item = (s32 *)((u8 *)work + gDiagMenuIdx * 4);

    if (--*(item += 0xB0 / 4) < 0) {
        *item = list->natrees - 1;
    }
}

#pragma optimize_for_size on

static inline s32 DbgMenu(s32 row, s32 cur, s32 max)
{
    return pbDiagCtrlInt(row, 0, cur, 1, 0, max);
}

#pragma optimize_for_size on
s32 pbDiagDrawInfo(void)
{
  char sp64[0x44];
  char sp10[0x54];
  DiagData *data = (DiagData *)sDiagBgColors;
  DiagState *work = (DiagState *)sPadHeld;
  f32 *posZ;
  f32 *posY;
  s32 y = 0;
  atreelist *list;
  atreeheader *seq;
  s32 prev;
  s32 sel;
  s32 color;
  s32 i;
  s32 changed;
  s32 buttons;
  if (gDiag_FC == ((void *) 0))
  {
    MBSetAmbient(0.8f, 0);
    MBAddLight(0, 0, 1.0f);
    gDiag_D20 = 0.0f;
    gDiag_FC = MBOX_NewObject("AAANULLOBJ", gIdentityMatrix, 0, 0);
    gDiag_D8 = 1;
    sDiagTreeListCount = natreelists;
    gDiagMenuIdx = 1;
    gDiagListSel = 0;
    gDiag_D1C = (void *) 0;
    sDiagAnim.root = (void *) 0;
    sDiagSavedPos[0] = sDiagDefaultPos[0];
    sDiagSavedPos[1] = sDiagDefaultPos[1];
    sDiagSavedPos[2] = sDiagDefaultPos[2];
    sDiagPos[0] = sDiagSavedPos[0];
    sDiagPos[1] = sDiagSavedPos[1];
    sDiagPos[2] = sDiagSavedPos[2];
    gDiag_D24 = -1.0f;
    DbgClearFrames();
  }
  if (gDiag_D00 == 0)
  {
    s32 tex = MBOX_FindTexture_Err("AAAWHITE", 0, 1);
    gDiag_D00 = MBCreateBlit(gDiag_DEC, tex, 0, 0, 0x200, 0x180);
    mbBlitCvtCoord(gDiag_D00, -1.0f);
  }
  if (gDiag_D00 != 0)
  {
    MBBlitSetColor(gDiag_D00, data->bgColor[gDiag_D8]);
  }
  MBSetBGColor(data->bg[gDiag_D8].r, data->bg[gDiag_D8].g, data->bg[gDiag_D8].b);
  prev = gDiagMenuIdx;
  sel = pbDiagCtrlInt(0, 0, prev, 1, 0, sDiagTreeListCount);
  gDiagMenuIdx = sel;
  list = whichatree[sel];
  if ((sel != prev) && (list != ((void *) 0)))
  {
    gDiagListSel = work->menuSub[sel];
    if ((atree_handles[sel] >= 0) && (list->natrees != 0))
    {
      InitTexMods(list, atree_handles[gDiagMenuIdx]);
    }
    gDiag_D24 = -1.0f;
    printf("ATREE %s\n", &list->atreeinfo[work->menuList[gDiagMenuIdx]]);
    gDiag_D0C = 0;
  }
  if ((list == ((void *) 0)) || (list->natrees == 0))
  {
    work->menuList[gDiagMenuIdx] = 0;
    seq = (void *) 0;
  }
  else
  {
    s32 frame;
    if (list->atreeinfo != ((void *) 0))
    {
      s32 cur = gDiagListSel;

      seq = DbgGetSeq(list, work);
      gDiagListSel = DbgMenu(1, cur, DiagListCount(seq));
    }
    else
    {
      gDiagListSel = 0;
      seq = (void *) 0;
    }
    frame = gDiagListSel;
    if (frame != work->menuSub[gDiagMenuIdx])
    {
      work->menuSub[gDiagMenuIdx] = frame;
      gDiag_D24 = work->frames[frame];
    }
  }
  if ((list != ((void *) 0)) && (seq != ((void *) 0)))
  {
    changed = 0;
    buttons = work->pad[8];
    if (buttons & 0x01000000)
    {
      DbgNextItem(work, list);
      changed = 1;
    }
    if (buttons & 0x04000000)
    {
      DbgPrevItem(work, list);
      changed = 1;
    }
    if (changed)
    {
      seq = (atreeheader *) (((u8 *) list) + list->atreeinfo[work->menuList[gDiagMenuIdx]].offset);
      if (gDiagListSel >= seq->numseqs)
      {
        gDiagListSel = 0;
        work->menuSub[gDiagMenuIdx] = 0;
        gDiag_D24 = work->frames[0];
      }
    }
  }
  if ((work->anim.root == ((void *) 0)) || (seq != gDiag_D1C))
  {
    if (work->anim.root != ((void *) 0))
    {
      AtreeDelete(&work->anim);
    }
    if (seq != ((void *) 0))
    {
      s32 old = gDiag_F00;
      if (gControllerButtons & 1)
      {
        work->anim.root = AtreeInit(seq, &work->anim, (void *) 0, 0);
      }
      else
      {
        work->anim.root = AtreeInit(seq, &work->anim, atree_scroll[gDiagMenuIdx], 0);
      }
      if (gDiag_F00 != 0)
      {
        gDiag_F00 = old;
      }
      MBNodeSetParent(*work->anim.root, gDiag_FC);
    }
    else
    {
      work->anim.root = (void *) 0;
    }
    gDiag_D1C = seq;
    gDiag_D24 = -1.0f;
  }
  if (seq != ((void *) 0))
  {
    if (gGameBusy == 0)
    {
      s16 rate = work->anim.seqheader[gDiagListSel].framerate;
      if (rate > 0)
      {
        gDiag_D24 += (30.0 / rate) * (30.0 * gClockFrameStep);
      }
      else
      {
        gDiag_D24 += 30.0 * gClockFrameStep;
      }
      if (gDiag_D24 < 0.0)
      {
        gDiag_D24 = 0.0f;
      }
    }
    work->anim.repeat = 1;
    if (gDiag_D24 >= work->anim.numframes)
    {
      gDiag_D24 = 0.0f;
    }
    if (gDiag_D24 >= 0.0)
    {
      DoAnimateTreeFrame(&work->anim, gDiagListSel, gDiag_D24, 2);
    }
    MBTreeSetAmbientAdd(*work->anim.root, 255.0 * gDiag_D20, 1);
    if (list != ((void *) 0))
    {
      DoTexMods(list);
    }
  }
  work->frames[gDiagListSel] = gDiag_D24;
  pbDiagDrawColorBars();
  CreatePYRMatrix(gDiag_FC, work->rot);
  posY = &work->pos[1];
  posZ = &work->pos[2];
  gDiag_FC->mat[3][0] = work->pos[0];
  gDiag_FC->mat[3][1] = *posY;
  gDiag_FC->mat[3][2] = *posZ;
  {
    s32 held = work->pad[8];
    if (held & 0x400000)
    {
      gDiag_D20 += 0.05;
    }
    if (held & 0x800000)
    {
      gDiag_D20 -= 0.05;
    }
  }
  if (gControllerButtons & 1)
  {
    MBTreeSetAltTex(gDiag_FC, -2, gDiagWhiteObj, 1);
    gDiag_D4 = 1;
  }
  else
    if (gDiag_D4 != 0)
  {
    MBTreeSetAltTex(gDiag_FC, -1, 0, 1);
    gDiag_D4 = 0;
  }
  for (i = 0; i < sDiagTreeListCount; i++)
  {
    sprintf(sp64, "%d ", i);
    xyechofc((i == gDiagMenuIdx) ? (0xFFFF00) : (0xFFFFFF), y, 2, sp64);
    y += 3;
  }

  color = text_set_color(0xFFFFFF);
  if (seq != ((void *) 0))
  {
    char *name = (char *) gWinGlobals->model_p[gDiag_F4].header;
    if (name[0x20] != 0)
    {
      xyechofc(0xFFFF00, 0x3D - strlen(name + 0x20), 3, name + 0x20);
    }
  }
  {
    s32 rate;
    if (seq != ((void *) 0))
    {
      rate = seq->seq[gDiagListSel].framerate;
    }
    else
    {
      rate = 0;
    }
    sprintf(sp10, "FRAME: %02.1Lf MAX: %02d RATE:%02d  ", work->anim.numframes - 1, rate, work->anim.frame);
  }
  xyechof(2, 0x2B, sp10);
  sprintf(sp10, "POS: %.2Lf %.2Lf %.2Lf  PYR: %.2Lf %.2Lf %.2Lf   ", work->pos[0], *posY, *posZ, work->rot[0], work->rot[1], work->rot[2]);
  xyechof(2, 0x2C, sp10);
  text_set_color(color);
  if (list != ((void *) 0))
  {
    pbDiagDrawMenuB(list);
  }
  if (seq != ((void *) 0))
  {
    pbDiagDrawMenuA(seq);
  }
  if (work->pad[0] & 0x08000000)
  {
    MBTreeInit();
    gDiag_FC = (void *) 0;
    gDiag_D00 = 0;
    return 1;
  }
  return 0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A7164.c ===== */
#pragma push

static inline s32 GetListStart(s32 count, s32 *end) {
    s32 start;

    if (count < 0x26) {
        *end = count;
        start = 0;
    } else {
        s32 last = gDiagListSel + 0x13;
        *end = last;
        if (last < 0x26) {
            *end = 0x26;
        }
        if (*end >= count) {
            *end = count;
        }
        start = *end - 0x26;
    }
    return start;
}

static inline void DrawTextLine(atreeheader *list, s32 i, s32 y) {
    if (i == gDiagListSel) {
        xyechofc(0xFFFF00, 0x12, y, list->seq[i].name);
    } else {
        xyechofc(0xFFFFFF, 0x12, y, list->seq[i].name);
    }
}


#pragma inline_depth(8)
void pbDiagDrawMenuA(atreeheader *list) {
    s32 off;
    s32 colorBase;
    s32 i;
    s32 y;
    s32 count;
    s32 end;

    y = 3;
    count = list->numseqs;
    off = (i = GetListStart(count, &end)) * 48;
    colorBase = 0x01000000;
    for (; i < end;) {
        if (i == gDiagListSel) {
            xyechofc(colorBase - 0x100, 18, y, (char *)list->seq + off);
        } else {
            xyechofc(colorBase - 1, 18, y, (char *)list->seq + off);
        }
        y++;
        i++;
        off += 48;
    }
}
#pragma inline_depth(smart)
#pragma pop

/* ===== auto/text_800A7240.c ===== */
#pragma push
// Finds the range of list items to show (38 lines at most); returns the first.
static inline s32 GetListWindow(atreelist *list, s32 *count, s32 *end) {
    s32 total;

    *count = total = list->natrees;
    if (total < 38) {
        total = 0;
        *end = *count;
    } else {
        total = gDiagMenuList[gDiagMenuIdx] + 19;
        *end = total;
        if (total < 38) {
            *end = 38;
        }
        if (*end >= *count) {
            *end = *count;
        }
        total = *end - 38;
    }
    return total;
}

#pragma exceptions on
#pragma optimize_for_size on
void pbDiagDrawMenuB(atreelist *list) {
    s32 line = 3;
    s32 i;
    s32 start;
    s32 end;
    s32 count;

    start = GetListWindow(list, &count, &end);
    if (list != NULL && list->atreeinfo != NULL) {
        for (i = start; i < end; i++) {
            if (i == gDiagMenuList[gDiagMenuIdx]) {
                xyechofc(0xFFFF00, 1, line, list->atreeinfo[i].name);
                strlen(list->atreeinfo[i].name);
            } else {
                xyechofc(0xFFFFFF, 1, line, list->atreeinfo[i].name);
            }
            line++;
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A7364.c ===== */
#pragma push
s32 pbDiagDrawTexture(void)
{
  char buf[60];
  register s32 *gdi = (s32 *) sDiagBgColors;
  u32 *b = sPadHeld;
  register BtnView *bv = (BtnView *) sPadHeld;
  register u8 *texdef;
  register PBGLOBAL *wg;
  register int x;
  register MODELHEADER *tb;
  register f32 *gd;
  register int i;
  register s32 old;
  register s32 old2;
  register s32 v;
  register u32 saved;
  register s32 tex;
  register u32 *bp;
  register u32 w;
  u8 _spare[52];
  s32 rectX;
  s32 rectY;
  u8 _spare2[8];
  register s16 tw;
  register s16 th;
  register u32 blit;
  register u32 *cp;
  gd = (f32 *) gdi;
  wg = gWinGlobals;
  x = 0;
  texdef = 0;
  if (gDiag_D00 == 0)
  {
    tex = MBOX_FindTexture_Err("AAAWHITE", 0, 1);
    gDiag_D00 = MBCreateBlit(gDiag_DEC, tex, 0, 0, 512, 384);
    mbBlitCvtCoord(gDiag_D00, -1.0f);
  }
  if (gDiag_D00 != 0)
  {
    MBBlitSetColor(gDiag_D00, (&gdi[gDiag_D8])[27]);
  }
  if (gDiag_D14 != 0)
  {
    *((u16 *) (gDiag_D14 + ((u32) (&((DiagTexDef *) 0)->flags)))) &= ~2;
  }
  if (gDiag_D10 >= 2)
  {
    if (((u32) (&b[0])[98]) == 0)
    {
      MBSetTexMipK(0);
      for (i = 0; i < 6; i++)
      {
        u32 *bp;
        tw = ((s16 *) (&gd[i]))[164];
        th = ((s16 *) (&gd[i]))[165];
        blit = MBCreateBlit(gDiag_DE8, 0, ((s16 *) (&gd[i * 4]))[108], ((s16 *) (&gd[i * 4]))[109], tw, th);
        bp = &b[i];
        bp[98] = blit;
        mbBlitUpdateEntry(bp[98], -1, 0x01000200);
      }

    }
    if (gDiag_D04 != 0)
    {
      MBRemoveBlit(gDiag_D04);
      gDiag_D04 = 0;
    }
  }
  else
  {
    if (gDiag_D04 == 0)
    {
      gDiag_D04 = MBCreateBlit(gDiag_DE8, 0, 256, 64, -2, -2);
      mbBlitUpdateEntry(gDiag_D04, -1, 0x01000000);
      gDiag_D8 = 0;
    }
    if (((u32) (&b[0])[98]) != 0)
    {
      for (i = 0; i < 6; i++)
      {
        bp = &b[i];
        MBRemoveBlit(bp[98]);
      }

      (&b[0])[98] = 0;
    }
  }
  old = *((s32 *) ((((u8 *) gd) + (gDiag_D8 * 12)) + ((u32) (&((DiagBgColor *) 0)->g))));
  MBSetBGColor(*((s32 *) ((((u32) gd) + (gDiag_D8 * 12)) + ((u32) (&((DiagBgColor *) 0)->r)))), old, *((s32 *) ((((u8 *) gd) + (gDiag_D8 * 12)) + ((u32) (&((DiagBgColor *) 0)->b)))));
  old2 = gDiag_F0;
  v = pbDiagCtrlInt(0, 0, gDiag_F4, 1, 0, old2);
  gDiag_F4 = v;
  tb = ((DiagModelInfo *) ((u8 *) wg->model_p + 4))[v].header;
  old = (s32) (&b[v])[28];
  if (((DiagModelInfo *) ((u8 *) wg->model_p + 4))[v].unready == 0)
  {
    old2 = pbDiagCtrlInt(1, 0, old, 1, 0, tb->romtex_cnt);
    v = gDiag_F4;
    (&b[v])[28] = old2;
    old2 = pbDiagCtrlInt(4, 0, (&b[v])[28], 10, 0, tb->romtex_cnt);
    v = gDiag_F4;
    (&b[v])[28] = old2;
    if (old != ((s32) (&b[v])[28]))
    {
      printf("TEX %s\n", MBOX_GetTexDef(((u16) (&b[v])[28]) | (v << 16)));
      gDiag_D0C = 0;
    }
    if (gDiag_D10 >= 2)
    {
      for (i = 0; i < 6; i++)
      {
        bp = &b[i];
        cp = &b[gDiag_F4];
        mbInitBlitEntry(bp[98], ((u16) cp[28]) | (gDiag_F4 << 16), 0);
      }

    }
    else
      if (gDiag_D04 != 0)
    {
      mbInitBlitEntry(gDiag_D04, ((u16) (&b[gDiag_F4])[28]) | (gDiag_F4 << 16), 0);
    }
  }
  for (i = 0; i < gDiag_F0; i++)
  {
    sprintf(buf, "M%d ", i);
    xyechofc((i == gDiag_F4) ? (0x00FFFF00) : (0x00FFFFFF), x, 2, buf);
    x += 4;
  }

  if ((*((s8 *) tb->ModelName)) != 0)
  {
    xyechofc(0x00FFFF00, 61 - strlen(tb->ModelName), 3, tb->ModelName);
  }
  if (((DiagModelInfo *) ((u8 *) wg->model_p + 4))[gDiag_F4].unready == 0)
  {
    pbDiagDrawTexLabel(tb, gDiag_F4);
    saved = text_set_color(0x00FFFFFF);
    if (tb->romtex_cnt != 0)
    {
      texdef = tb->romtexs + ((&b[gDiag_F4])[28] * 16);
    }
    else
    {
      texdef = 0;
    }
    if ((texdef != 0) && (gDiag_D14 != 0))
    {
      text_set_color(0x00FF0000);
      xyechof(30, 43, "VIEWING ALHA CHANNEL");
    }
    text_set_color(saved);
  }
  if (gDiag_D04 != 0)
  {
    mbBlitCalcRect(gDiag_D04, &rectX, &rectY, 0);
    w = b[1];
    if (w & 3)
    {
      rectX = rectX - 1;
    }
    if (w & 0xC)
    {
      rectX = rectX + 1;
    }
    if (w & 0x30)
    {
      rectY = rectY + 1;
    }
    if (w & 0xC0)
    {
      rectY = rectY - 1;
    }
    mbBlitCalcWidth(gDiag_D04, rectX, rectY, -1.0f);
  }
  if (b[0] & 0x01000000)
  {
    if (gDiag_D10 == 1)
    {
      gDiag_D10 = 2;
    }
    else
      if (gDiag_D10 == 3)
    {
      gDiag_D10 = 0;
    }
  }
  else
    if (gDiag_D10 == 0)
  {
    gDiag_D10 = 1;
  }
  else
    if (gDiag_D10 == 2)
  {
    gDiag_D10 = 3;
  }
  bp = &b[5];
  if (b[5] & 0x04000000)
  {
    if (gDiag_D04 != 0)
    {
      mbBlitUpdateEntry(gDiag_D04, -1, mbBlitStub343C(gDiag_D04) ^ 256);
    }
  }
  if ((*bp) & 0x02000000)
  {
    if (gDiag_D14 != 0)
    {
      gDiag_D14 = 0;
    }
    else
    {
      gDiag_D14 = texdef;
    }
  }
  if (b[0] & 0x08000000)
  {
    MBTreeInit();
    gDiag_D04 = 0;
    gDiag_D00 = 0;
    (&b[0])[106] = 0;
    (&b[0])[98] = 0;
    gDiag_D14 = 0;
    return 1;
  }
  if (gDiag_D14 != 0)
  {
    gDiag_D14 = texdef;
    *((u16 *) (texdef + ((u32) (&((DiagTexDef *) 0)->flags)))) |= 2;
  }
  return 0;
}





/* object-browser screen: spawn/manage the preview object, columns, HSV */
#pragma opt_lifetimes off

#pragma opt_propagation reset
#pragma opt_lifetimes reset


/* animate/adjust the diag color-bar HSV values from pad input */
#pragma opt_propagation off

#pragma opt_propagation reset






extern u32 pad_edges[4];
extern u32 pad_repedges[4];

/* top-level diag menu: latch pads, draw/step the 5 entries, dispatch the
 * active entry's handler */
#pragma opt_lifetimes off
#pragma opt_propagation off

#pragma opt_lifetimes reset
#pragma pop

/* ===== auto/text_800A7968.c ===== */
#pragma push
#pragma exceptions on

void pbDiagDrawTexLabel(MODELHEADER *arg0, s32 arg1) {
    s32 line;
    s32 id;
    s32 i;
    s32 end;
    s32 start;
    s32 t;

    /* Texture-format names. The retail .rodata keeps these 17 strings between
     * pbDiagDrawTexture's and pbDiagDrawObject's, but no code or data refers
     * to them: their only use was a value the compiler discarded (they do not
     * come from an emitted-then-stripped function or table: this link keeps
     * unreferenced statics). */
    (void)"ABGR_1555";
    (void)"_BGR__555";
    (void)"ABGR_8888";
    (void)"_BGR__888";
    (void)"IDX_4_ABGR_1555";
    (void)"IDX_4__BGR__555";
    (void)"IDX_4_ABGR_8888";
    (void)"IDX_4__BGR__888";
    (void)"IDX_8_ABGR_1555";
    (void)"IDX_8__BGR__555";
    (void)"IDX_8_ABGR_8888";
    (void)"IDX_8__BGR__888";
    (void)"IDX_8_A_8";
    (void)"IDX_8_I_8";
    (void)"IDX_4_A_4";
    (void)"IDX_4_I_4";
    (void)"<UNKNOWN>";
    line = 3;
    if (*(u32 *)((u8 *)arg0 + 0x48) < 38) {
        end = *(u32 *)((u8 *)arg0 + 0x48);
        start = 0;
    } else {
        t = gDiagBtns_F8[gDiag_F4] + 19;
        end = t;
        if (t < 38) {
            end = 38;
        }
        if (end >= *(u32 *)((u8 *)arg0 + 0x48)) {
            end = *(u32 *)((u8 *)arg0 + 0x48);
        }
        start = end - 38;
    }
    for (i = start; i < end; i++) {
        register id = (u16)i | (arg1 << 16);
        xyechofc(i == gDiagBtns_F8[gDiag_F4] ? 0xFFFF00 : 0xFFFFFF, 1, line, "%04d %s", i, MBOX_GetTexDef(id));
        line++;
    }
}
#pragma pop

/* ===== auto/text_800A7A5C.c ===== */
#pragma push
#pragma push
#pragma optimize_for_size on
#pragma opt_propagation off
s32 pbDiagDrawObject(void) {
    char buf[0x40];
    char pad[4];
    PBGLOBAL *list;
    s32 col;
    MODELHEADER *model;
    s32 i;
    s32 frame;
    s32 oldColour;
    s32 index;
    s32 sel;
    s32 max;
    ROMOBJECT *anim;
    col = 0;
    list = gWinGlobals;
    if (gDiag_FC == NULL) {
        char *tex;

        MBSetAmbient(0.8f, 0);
        MBAddLight(0, 0, 1.0f);
        MBWindowViewport(0.0f, 0.0f, 0.0f, 0.0f);
        gDiag_FC = MBOX_NewObject("AAANULLOBJ", gIdentityMatrix, 0, 0);
        gDiag_D8 = 1;
        gDiag_D0C = 0;
        tex = (char *)MBOX_FindTexture_Err("AAAWHITE", 0, 1);
        gDiag_D00 = MBCreateBlit(gDiag_DEC, (s32)tex, 0, 0, 0x200, 0x180);
        mbBlitCvtCoord(gDiag_D00, -1.0f);
    }
    MBSetBGColor(sDiagBgColors[gDiag_D8].r, sDiagBgColors[gDiag_D8].g,
                sDiagBgColors[gDiag_D8].b);
    if (gDiag_D00 != NULL) {
        MBBlitSetColor(gDiag_D00, sDiagBlitColors[gDiag_D8]);
    }
    max = gDiag_F0;
    sel = pbDiagCtrlInt(0, 0, gDiag_F4, 1, 0, max);
    gDiag_F4 = sel;
    model = list->model_p[sel].header;
    i = gDiagBtns_B8[sel];
    gDiagBtns_B8[gDiag_F4] = pbDiagCtrlInt(1, 0, gDiagBtns_B8[gDiag_F4], 1, 0, model->objdef_cnt);
    gDiagBtns_B8[gDiag_F4] = pbDiagCtrlInt(4, 0, gDiagBtns_B8[gDiag_F4], 10, 0, model->objdef_cnt);
    if (i != gDiagBtns_B8[gDiag_F4]) {
        printf("OBJ %s\n", &model->objdefs[gDiagBtns_B8[gDiag_F4]]);
        gDiag_D0C = 0;
    }
    frame = MBOX_ReallyFindObject(&model->objdefs[gDiagBtns_B8[gDiag_F4]], gDiag_F4, gDiag_F4, 1);
    frame += gDiag_D0C;
    if (gDiag_F4 != gDiag_E6C || gDiag_E70 != gDiagBtns_B8[gDiag_F4]) {
        gDiag_E6C = gDiag_F4;
        gDiag_E70 = gDiagBtns_B8[gDiag_F4];
    }
    MBSetObject(gDiag_FC, frame);
    if (gControllerButtons & 1) {
        MBTreeSetAltTex(gDiag_FC, -2, gDiagWhiteObj, 1);
        gDiag_D4 = 1;
    } else if (gDiag_D4 != 0) {
        MBTreeSetAltTex(gDiag_FC, -1, 0, 1);
        gDiag_D4 = 0;
    }
    if (sPadUp[0] & 0x1000000) {
        if (++gDiag_D0C > model->objdefs[gDiagBtns_B8[gDiag_F4]].nframes) {
            gDiag_D0C = 0;
        }
    }
    pbDiagDrawColorBars();
    CreatePYRMatrix(gDiag_FC, sDiagRot);
    gDiag_FC->mat[3][0] = sDiagPos[0];
    gDiag_FC->mat[3][1] = sDiagPos[1];
    gDiag_FC->mat[3][2] = sDiagPos[2];
    for (i = 0; i < gDiag_F0; col += 4, i++) {
        sprintf(buf, "M%d ", i);
        xyechofc(i == gDiag_F4 ? 0xFFFF00 : 0xFFFFFF, col, 2, buf);
    }
    oldColour = text_set_color(0xFFFFFF);
    if (model->ModelName[0] != 0) {
        xyechofc(0xFFFF00, 0x39 - strlen(model->ModelName), 3, "%s M%d", model->ModelName, gDiag_F4);
    }
    anim = (ROMOBJECT *)gDiag_FC->data.romobj;
    if (anim->ObjDef != NULL) {
        index = anim->ObjDef - model->objdefs;
    } else {
        index = -1;
    }
    xyechof(2, 0x2B, "RAD:%6.2f VERTS:%-3d TRIS:%-3d OBJ:%-3d DEF:%-3d IDnum:%-4d", anim->BndRad, anim->VertCount, anim->TriCount, (u16)gDiag_FC->index, index,
                anim->IDnum);
    xyechof(2, 0x2C, "POS:%7.2f %7.2f %7.2f  PYR:%7.2f %7.2f %7.2f", sDiagPos[0], sDiagPos[1], sDiagPos[2], sDiagRot[0],
                sDiagRot[1], sDiagRot[2]);
    text_set_color(oldColour);
    pbDiagDrawStrRow(model);
    if (sPadHeld[0] & 0x08000000) {
        MBTreeInit();
        gDiag_FC = NULL;
        gDiag_D00 = NULL;
        return 1;
    }
    return 0;
}
#pragma pop
#pragma pop

/* ===== auto/text_800A7F10.c ===== */
#pragma push
#pragma optimize_for_size on
void pbDiagDrawColorBars(void) {
    f32 step;

    if (pad_levels[1] != 0) {
        gDiag_E68 += 0.05;
    } else {
        gDiag_E68 = 1.0f;
    }
    if (sPadDown[1] & 0x40000) {
        sDiagRot[2] = sDiagRot[1] = sDiagRot[0] = 0.0f;
        sDiagPos[0] = sDiagDefaultPos[0];
        sDiagPos[1] = sDiagDefaultPos[1];
        sDiagPos[2] = sDiagDefaultPos[2];
        return;
    }
    step = 0.017453292522222223 * gDiag_E68;
    if (step > 0.17453292522222225) {
        step = 0.17453292f;
    }
    sDiagRot[0] = pbDiagCtrlFloat(1, 1, sDiagRot[0], -step, -6.2831855f, 6.2831855f);
    sDiagRot[0] = sDiagRot[0] > 3.141592654 ? sDiagRot[0] - 6.283185308
            : sDiagRot[0] <= -3.141592654 ? 6.283185308 + sDiagRot[0] : sDiagRot[0];
    sDiagRot[1] = pbDiagCtrlFloat(0, 1, sDiagRot[1], step, -6.2831855f, 6.2831855f);
    sDiagRot[1] = sDiagRot[1] > 3.141592654 ? sDiagRot[1] - 6.283185308
            : sDiagRot[1] <= -3.141592654 ? 6.283185308 + sDiagRot[1] : sDiagRot[1];
    sDiagPos[0] = pbDiagCtrlFloat(3, 1, sDiagPos[0], -0.1 * gDiag_E68, -1e+04f, 1e+04f);
    sDiagPos[1] = pbDiagCtrlFloat(4, 1, sDiagPos[1], 0.1 * gDiag_E68, -1e+04f, 1e+04f);
    sDiagPos[2] = pbDiagCtrlFloat(2, 1, sDiagPos[2], 0.1 * gDiag_E68, -1e+04f, 1e+04f);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A8120.c ===== */
#pragma push
// Finds the range of list entries to show (38 lines at most); returns the first.
static inline s32 GetListWindow_800A8120(MODELHEADER *list, u32 *count, s32 *end) {
    s32 total;

    if ((*count = list->objdef_cnt) < 38) {
        total = 0;
        *end = *count;
    } else {
        total = gDiagBtns_B8[gDiag_F4] + 19;
        *end = total;
        if (total < 38) {
            *end = 38;
        }
        if (*end >= *count) {
            *end = *count;
        }
        total = *end - 38;
    }
    return total;
}

#pragma exceptions on
#pragma optimize_for_size on
void pbDiagDrawStrRow(MODELHEADER *arg0) {
    s32 i;
    s32 line = 3;
    s32 start;
    s32 end;
    u32 count;

    start = GetListWindow_800A8120(arg0, &count, &end);
    for (i = start; i < end; i++) {
        if (i == gDiagBtns_B8[gDiag_F4]) {
            xyechofc(0xFFFF00, 1, line, arg0->objdefs[i].name);
            start = strlen(arg0->objdefs[i].name) + 3;
            if (arg0->objdefs[i].nframes > 0) {
                xyechofc(0xFFFF00, start, line, "%3d  ", gDiag_D0C);
            }
        } else {
            xyechofc(0xFFFFFF, 1, line, arg0->objdefs[i].name);
        }
        line++;
    }
}
#pragma optimize_for_size reset
#pragma exceptions reset
#pragma pop

/* ===== auto/text_800A825C.c ===== */
#pragma push
typedef struct DiagPadSet {
    u32 btn[3][4];
} DiagPadSet;

static inline u32 getPadHeld(s32 i) {
    return pad_levels[i];
}

static inline u32 getPadDown(s32 i) {
    return pad_edges[i];
}

static inline u32 getPadUp(s32 i) {
    return pad_repedges[i];
}

static inline void drawMainMenu_800A825C(void) {
    s32 i;
    s32 y;

    y = 0;
    for (i = y; i < sizeof(sDiagMenu) / sizeof(sDiagMenu[0]); i++) {
        xyechofc(i == gDiag_DC ? 0xFFFF00 : 0xFFFFFF, y, 2, sDiagMenu[i].name);
        y += 8;
    }
}

#pragma exceptions on
#pragma optimize_for_size on
s32 pbDiagDrawMenu(void)
{
  s32 i;
  s32 ret;
  int new_var;
  s32 old;
  new_var = 0;
  text_clear();
  if (gDiagRepeatDelay > new_var)
  {
    gDiagRepeatDelay--;
    gDiagRepeatRate = 2;
  }
  else
  {
    gDiagRepeatDelay = 0;
    gDiagRepeatRate = 8;
  }
  for (i = new_var; i < 4; i++)
  {
    sPadHeld[i] = pad_levels[i];
    sPadDown[i] = getPadDown(i);
    sPadUp[i] = getPadUp(i);
  }

  if (gDiag_E0 < new_var)
  {
    MBSetBGColor(new_var, new_var, 0);
    old = gDiag_DC;
    ret = pbDiagCtrlInt(new_var, 0, old, 1, 0, 5);
    gDiag_DC = ret;
    if (ret != old)
    {
      printf("MenuSelect = %s\n", sDiagMenu[gDiag_DC].name);
    }
    drawMainMenu_800A825C();
    if ((gDiagRepeatDelay == 0) && (sPadDown[0] & 0x2000000))
    {
      gDiag_E0 = gDiag_DC;
      printf("MenuActive = %s\n", sDiagMenu[gDiag_E0].name);
    }
  }
  else
  {
    ret = sDiagMenu[gDiag_E0].fn();
    if (ret == 1)
    {
      gDiag_E0 = -1;
      printf("MenuActive = TOP\n");
    }
    else
      if (ret == 2)
    {
      return 2;
    }
    gDiag_E4 = gDiag_E0;
    if (sPadDown[new_var] & 0x100000)
    {
      if ((++gDiag_D8) >= 9)
      {
        gDiag_D8 = 0;
      }
    }
  }
  return new_var;
}
#pragma pop

/* ===== auto/text_800A8490.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
void pbInitDiag(s32 arg0) {
    DiagData *src = (DiagData *)sDiagBgColors;
    DiagState *dst = (DiagState *)sPadHeld;
    AudioStopSelect();
    AudioSelectReset();
    text_clear();
    MBTreeInit();
    DebugCamInit();
    dst->rot[2] = dst->rot[1] = dst->rot[0] = 0.0f;
    dst->pos[0] = src->pos[0];
    dst->pos[1] = src->pos[1];
    dst->pos[2] = src->pos[2];
    gDiag_DC = 0;
    gDiag_E0 = arg0;
    gDiag_E4 = -2;
    gDiagWhiteObj = MBOX_FindTexture("aaawhite", 0);
    gDiag_D4 = 0;
    pbInitDiagMenu();
}
#pragma pop

/* ===== auto/text_800A8534.c ===== */
#pragma push
/* Functions from 0x800A8534 to 0x800A87C8, found by decomp-toolkit. */
#pragma optimize_for_size on
void pbInitDiagMenu(void) {
    s32 i;

    gDiag_F0 = *(s32 *)gWinGlobals->model_p;
    gDiag_F4 = 0;
    for (i = 0; i < 16; i++) {
        gDiagBtns_B8[i] = 0;
        gDiagBtns_F8[i] = 0;
        gDiagMenuList[i] = 0;
    }
    for (i = 0; i < 24; i++) {
        gDiagMenuList[i] = 0;
        gDiagMenuSub[i] = 0;
    }
    gDiag_FC = 0;
    gDiag_D08 = 0;
    gDiagRepeatDelay = 0xF;
    gDiagRepeatRate = 8;
    gDiag_D04 = 0;
    gDiag_D00 = 0;
    sDiagBlits[0] = 0;
    sDiagBlitFlags[0] = 0;
    gDiag_D8 = 0;
}
f32 pbDiagCtrlFloat(s32 arg0, s32 arg1, f32 value, f32 step, f32 min, f32 max) {
    s32 inc;
    s32 dec;
    s32 buttons;

    if (gDiagRepeatDelay != 0) {
        return value;
    }
    if (gDiagTurbo != 0 && (sPadHeld[arg1] & 0x100000)) {
        step *= 5.0f;
    }
    switch (arg0) {
    case 0:
    default:
        inc = 3;
        dec = 0xC;
        break;
    case 1:
        inc = 0x30;
        dec = 0xC0;
        break;
    case 2:
        inc = 0x08000000;
        dec = 0x02000000;
        break;
    case 3:
        inc = 0x04000000;
        dec = 0x01000000;
        break;
    case 4:
        inc = 0x400000;
        dec = 0x800000;
        break;
    }
    buttons = sPadHeld[arg1];
    if (inc & buttons) {
        value += step;
        gDiagRepeatDelay = gDiagRepeatRate;
        if (value > max) {
            value = min;
        }
    }
    if (dec & buttons) {
        value -= step;
        gDiagRepeatDelay = gDiagRepeatRate;
        if (value < min) {
            value = max;
        }
    }
    return value;
}

s32 pbDiagCtrlInt(s32 arg0, s32 arg1, s32 value, s32 step, s32 min, s32 max) {
    s32 dec;
    s32 inc;
    s32 buttons;

    if (gDiagRepeatDelay != 0) {
        return value;
    }
    if (gDiagTurbo != 0 && (sPadHeld[arg1] & 0x100000)) {
        step *= 5;
    }
    switch (arg0) {
    case 0:
    default:
        dec = 3;
        inc = 0xC;
        break;
    case 1:
        dec = 0x30;
        inc = 0xC0;
        break;
    case 2:
        dec = 0x08000000;
        inc = 0x02000000;
        break;
    case 3:
        dec = 0x04000000;
        inc = 0x01000000;
        break;
    case 4:
        dec = 0x400000;
        inc = 0x800000;
        break;
    }
    buttons = sPadHeld[arg1];
    if (inc & buttons) {
        value += step;
        gDiagRepeatDelay = gDiagRepeatRate;
        if (value >= max) {
            value = min;
        }
    }
    if (dec & buttons) {
        value -= step;
        gDiagRepeatDelay = gDiagRepeatRate;
        if (value < min) {
            value = max - 1;
        }
    }
    return value;
}

#pragma optimize_for_size reset
#pragma pop
