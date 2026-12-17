#include "types.h"
#include "game/pb/view.h"
#include "game/ps2/ml_text.h"
#include "game/mbobject.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_lights.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_blit.h"
#include "game/pb/pb_texture.h"
#include "game/pb/pb_window.h"
#include "game/sound/sounds.h"
#include "game/world/newcam.h"
#include "game/game/clock.h"
#include "game/game/controls.h"
#include "game/ui/tutorial.h"
#include "game/crt/vsprintf.h"
#include "game/pbwindow.h"
#include "game/atree.h"
#include "game/anim/atree.h"

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* game/pb/view.c: .text 0x800A5734-0x800A87C8 (16 functions). The debug
 * menu reached from main.c: Objects, Texture, Anims and Audio browsers plus
 * Exit (Menu), driven by the pads latched into view_levels/view_edges/view_rep_edges.
 * MenuModD/MenuModFP step a value up or down from a button pair, with repeat
 * delay and wrap. This is Xbox VIEW.OBJ, not PB_DIAG.OBJ: its .data sits
 * between version.c and world.c where VIEW sorts, the functions line up with
 * VIEW's in reverse by size (ExitMenu 6/8 ... MenuModD C4/100; DisplayMenu,
 * MenuMod, AudSetMasterVol, DoAudioView, InitAudioView have no GC function of
 * their own; DisplayMenu is the inline MainMenu calls), and
 * the "MenuSelect = %s"/"MenuActive = %s" strings name VIEW's data. Xbox
 * PB_DIAG's pbInitDiag/pbInitDiagMenu/pbDiagMenu are stubs; only pbDiagMenu
 * has a GC copy (pb_attribute.c). */


/* Xbox OBJDEF (0x18): name[16], bndrad and index folded into name[22] */
typedef struct OBJDEF {
    char name[22];
    s16  nframes;
} OBJDEF;

/* objects.ngc header: Xbox MODELHEADER (0xA0) up to objdefs, names from it */
typedef struct MODELHEADER {
    /* 0x00 */ char DirName[32];
    /* 0x20 */ char ModelName[32];
    /* 0x40 */ u32  Version;
    /* 0x44 */ u32  romobj_cnt;
    /* 0x48 */ u32  romtex_cnt;
    /* 0x4C */ u32  objdef_cnt;
    /* 0x50 */ u32  texdef_cnt;
    /* 0x54 */ void* romobjs;
    /* 0x58 */ u8*  romtexs;        /* read here as 16-byte records (DiagTexDef) */
    /* 0x5C */ OBJDEF* objdefs;
} MODELHEADER;

typedef struct DiagBgColor {
    s32 r;
    s32 g;
    s32 b;
} DiagBgColor;   /* 0x0C */

typedef struct DiagMenuEntry {
    char name[8];
    s32 (*fn)(void);
} DiagMenuEntry;

/* view of the .data statics bg_colors..clampStr (0x170 bytes),
 * addressed from bg_colors */
typedef struct DiagData {
    DiagBgColor bg[9];      /* 0x00 */
    s32 bgColor[9];         /* 0x6C */
    f32 pos[3];             /* 0x90 */
    DiagMenuEntry menu[5];  /* 0x9C */
    s16 tilePos[56];        /* 0xD8 */
    s16 tileSize[12];       /* 0x148 */
    char* filterNames[4];   /* 0x160 */
} DiagData;

/* view of the .bss statics view_levels..sDiagSavedPos (0x61C bytes, the
 * whole .bss of this unit; unk61C is the alignment padding after it),
 * addressed from view_levels */
typedef struct DiagState {
    /* 0x000 */ u32 levels[4];          /* view_levels, per port */
    /* 0x010 */ u32 edges[4];           /* view_edges */
    /* 0x020 */ u32 rep_edges[4];       /* view_rep_edges (repeat edges, not release) */
    /* 0x030 */ s32 whichobject[16];      /* per-model object cursor */
    /* 0x070 */ s32 whichtex[16];         /* per-model texture cursor */
    /* 0x0B0 */ s32 menuList[24];       /* per-list tree cursor (gDiagMenuList) */
    /* 0x110 */ s32 menuSub[24];        /* per-list sequence cursor (whichseq) */
    /* 0x170 */ f32 rot[3];
    /* 0x17C */ f32 pos[3];
    /* 0x188 */ s32 blits[8];
    /* 0x1A8 */ s32 blitFlags[8];       /* sDiagBlitFlags */
    /* 0x1C8 */ atree anim;
    /* 0x210 */ s32 frames[0x100];
    /* 0x610 */ f32 savedPos[3];
    u8 unk61C[4];
} DiagState;


/* Xbox ROMOBJECT (0x40) as far as read: the preview object's mbnode data.romobj */
typedef struct ROMOBJECT {
    f32 InvRad;
    f32 BndRad;
    u32 Flags;              /* 0x08 */
    s32 SubObjCnt;
    u16 SubObj0_QWC;        /* 0x10 */
    u16 SubObj0_TexIdx;
    u16 SubObj0_LMIdx;
    s16 SubObj0_LodK;
    void* SubObjPtr;        /* 0x18 */
    u32* DataPtr;
    s32 VertCount;
    s32 TriCount;
    s32 IDnum;
    OBJDEF* ObjDef;
} ROMOBJECT;

/* PBMODELINFO (game/pb/pb_model.h) with a typed header */
typedef struct DiagModelInfo {
    MODELHEADER* header;
    u32 geo_size;           /* 0x04 */
    u32 tex_size;           /* 0x08 */
    s32 unready;            /* 0x0C */
} DiagModelInfo;

/* game/mb/mb_struct.h MBRomTexture, field for field */
typedef struct DiagTexDef {
    u8  format;
    s8  model;
    u16 flags;              /* 0x02 */
    void* data;             /* 0x04 */
    u16 TexShiftIdx;        /* 0x08 */
    u16 width;              /* 0x0A */
    u16 height;             /* 0x0C */
    s16 index;              /* 0x0E */
} DiagTexDef;               /* 0x10 */

/* ---- data ---- */
/* audio/audio.c. game/audio/audio.h is not included: its prototypes
 * conflict with the ones below (AudioSetMode, AudioTrack4, ...). */
extern s32 audQueMod;
extern s32 AudioLoading;

/* ---- functions ---- */
extern int strlen(const char* s);
extern int printf(const char* fmt, ...);
/* audio/audio.c, with this file's own argument types. */
extern void audio_init(void);
extern void AudioGameVolume(void);
extern void AudioUnloadAll(void);
extern s32 AudioLoadBankDesc(u8* pname, u8* bname, int play);
extern s32 AudioTrack4(s32 track, u32 idx, s32 vol, s32 pos, s32 pan, s32 pri);
extern s32 AudioSetMode(u8* s);
extern void AudioTrackKill(u32 trackmask);
extern void audio_stop_all(void);
f32 MenuModFP(s32 lrud, s32 joyidx, f32 value, f32 delta, f32 min, f32 max);
s32 MenuModD(s32 lrud, s32 joyidx, s32 value, s32 dval, s32 min, s32 max);
void mod_objpos(void);
void DispObjMenu(MODELHEADER* mh);
void DispAudioMenu(void);
void DispAnimMenu2(atreeheader* header);
void DispAnimMenu1(atreelist* menu);
void DispTexMenu(MODELHEADER* mh, s32 model);
void MenuGetModelInfo(void);
s32 ObjectMenu(void);
s32 TextureMenu(void);
s32 AnimMenu(void);
s32 AudioMenu(void);

/* ---- .data ---- */
static DiagBgColor bg_colors[9] = {
    { 0, 0, 0 }, { 0x40, 0x40, 0x40 }, { 0x7F, 0, 0 }, { 0, 0x7F, 0 }, { 0, 0, 0x7F },
    { 0xFF, 0, 0 }, { 0, 0xFF, 0 }, { 0, 0, 0xFF }, { 0xC8, 0xC8, 0xC8 },
};
static s32 bg_colors32[9] = {
    0x000000, 0x202020, 0x300000, 0x003000, 0x000030, 0xFF0000, 0x00FF00, 0x0000FF, 0xC8C8C8,
};
static f32 objstartpos[3] = { 0.0f, -3.0f, -15.0f };
static DiagMenuEntry Menu[5] = {
    { "Objects", ObjectMenu },
    { "Texture", TextureMenu },
    { "Anims", AnimMenu },
    { "Audio", AudioMenu },
    { "Exit", ExitMenu },
};
static s16 screen[56] = {
    0x100, 0x000, 0x1FF, 0x000, 0x1FF, 0x0FF, 0x100, 0x0FF,
    0x100, 0x100, 0x17F, 0x100, 0x17F, 0x17F, 0x100, 0x17F,
    0x180, 0x100, 0x1BF, 0x100, 0x1BF, 0x13F, 0x180, 0x13F,
    0x1C0, 0x100, 0x1DF, 0x100, 0x1DF, 0x11F, 0x1C0, 0x11F,
    0x1C0, 0x120, 0x1CF, 0x120, 0x1CF, 0x12F, 0x1C0, 0x12F,
    0x1C0, 0x130, 0x1C7, 0x130, 0x1C7, 0x137, 0x1C0, 0x137,
    0x1C0, 0x138, 0x1C3, 0x138, 0x1C3, 0x13B, 0x1C0, 0x13B,
};
static s16 blitsize[12] = { 0x100, 0x100, 0x80, 0x80, 0x40, 0x40, 0x20, 0x20, 0x10, 0x10, 0x8, 0x8 };
static char* clampStr[4] = { "WRAP", "CLAMP S", "CLAMP T", "CLAMP ST" };
static char* TrackDesc[8] = {
    "DYNAMIC", "TRACK0 ", "TRACK1 ", "TRACK2 ", "TRACK3 ", "TRACK4 ", "TRACK5 ", NULL,
};

/* ---- .bss ---- */
static u32 view_levels[4];
static u32 view_edges[4];
static u32 view_rep_edges[4];
static s32 whichobject[16];
static s32 whichtex[16];
static s32 gDiagMenuList[24];
static s32 whichseq[24];
static f32 objpyr[3];
static f32 objpos[3];
static s32 view_mipblits[8];
static s32 sDiagBlitFlags[8];
static atree sDiagAnim;
static s32 anim_frame[0x100];
static f32 sDiagSavedPos[3];

/* ---- .sdata ---- */
static s32 gDiagTurbo = 1;
static s32 whichatreelist = 1;
static f32 ac_speedup = 1.0f;
static s32 lastmodel = -1;
static s32 lastobj = -1;

/* ---- .sbss ---- */
static s32 TexWhite;
static s32 texwhiteon;
static u32 bgcolor;
static s32 MenuSelect;
static s32 MenuActive;
static s32 MenuPrev;
static s32 inputdelay;
static s32 nextdelay;
static s32 mbmodels;
static s32 whichmodel;
static s32 sDiagTreeListCount;
static mbnode* objnode;
static u32 view_bgblit;
static u32 view_blit;
static s32 gDiag_D08;
static s32 gDiag_D0C;
static s32 tex_poly_mode;
static u8* last_seealpha;
static s32 animseqidx;
static atreeheader* oldheader;
static f32 ambient_add;
static f32 atree_frame;
static s32 AudViewModeIdx;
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
static f32 waittime;
static u16 ack;

/* The sound tables of audatps2.rom, as loaded by audio.c LoadAudioData.
 * Local copies of the game/audio/audio.h records: SndSlots = SndPart,
 * AudioRomMode = SndMode, AudioSubEntry = SndBank, VoiceRec = SndSound,
 * AudioBankTable = SndHeader. */
typedef struct SndSlots {
    char name[20];   /* 0x00: SndPart name[16] and size */
    s32 f014;        /* 0x14 (20): SndPart maxsounds; AudioMenu bounds a cursor by it */
    s32 numParts;    /* 0x18 (24): valid slots[] entries (loop bound) */
    s32 slots[64];   /* 0x1C (28): SndPart ids: SndBank (subs[]) indices */
    s32 loadedPart;  /* 0x11C (284): SndPart cur */
    s32 loadedHandle;/* 0x120 (288) */
} SndSlots;            /* 0x124 (292): one of AudioRomMode.banks[32] */

/* AudioData->banks[] element: SndMode, 0x2494 bytes */
typedef struct AudioRomMode {
    char     name[16];  /* 0x00 */
    s32      bankCount; /* 0x10 (16): valid banks[] entries */
    SndSlots banks[32]; /* 0x14 (20) */
} AudioRomMode;          /* 0x2494 (9364) */

/* AudioData->subs[] element: SndBank (Xbox s_audbank), 0x2C bytes */
typedef struct AudioSubEntry {
    char fname[16];  /* 0x00: Xbox fname (audio.h SndBank name) */
    char name[16];   /* 0x10: SndBank file */
    s32 size;        /* 0x20 */
    s16 soundCount;  /* 0x24 (36): voice[] entries owned by this sub-bank */
    s16 firstSound;  /* 0x26 (38): first voice[] index */
    s16 loadState;   /* 0x28 (40): SndBank bankidx */
    u16 handle;      /* 0x2A (42) */
} AudioSubEntry;       /* 0x2C (44) */

typedef struct VoiceRec {
    char name[16];
    u32 idx;        /* 0x10 */
    f32 dur;        /* 0x14: Xbox len */
    f32 time;       /* 0x18 */
} VoiceRec;         /* SndSound (Xbox s_audsound), 0x1C */
typedef struct AudioBankTable {
    s32 count;          /* Xbox nummodes */
    s32 numbanks;       /* 0x04 */
    s32 numsounds;      /* 0x08 */
    AudioRomMode* banks;
    AudioSubEntry* subs;
    VoiceRec* voices;
} AudioBankTable;
/* audio/audio.c; see above. */
extern AudioBankTable* AudioData;


/* Inline helpers of AudioMenu. Calling MenuModD directly instead
 * of DiagCtrl shrinks its frame from 0xC0 to 0xA8 and swaps r30/r31. */
static inline s32 DiagCtrl(s32 row, s32 pad, s32 cur, s32 max)
{
    return MenuModD(row, pad, cur, 1, 0, max);
}

static inline u32 CurVoiceId(void)
{
    return gDiag_D30 | (AudioData->banks[AudViewModeIdx].banks[gDiag_D2C].slots[gDiag_D34] << 16);
}

static inline f64 DiagMin(f64 a, f64 b)
{
    return (a < b) ? a : b;
}

static inline AudioRomMode* CurAudioMode(void)
{
    return AudioData->banks + AudViewModeIdx;
}

s32 ExitMenu(void) {
    return 2;
}

s32 AudioMenu(void)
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

    if (MenuPrev != MenuActive) {
        v = 0;
        gDiag_D34 = v;
        gDiag_D30 = v;
        gDiag_D2C = v;
        AudViewModeIdx = v;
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
        AudioGameVolume();
        ack = v;
        waittime = 0.0f;
    }
    xyechofc(0x0000FF00, -1, 1, "AUDIO VIEW");
    xyechofc(0x00FF0000, 2, 4, "MODE    PART/BANK      Sound NAME         NUM       LENGTH");
    DispAudioMenu();
    grp = CurAudioMode();
    seq = &grp->banks[gDiag_D2C];
    e = AudioData->subs + seq->slots[gDiag_D34];
    f = AudioData->voices + e->firstSound;
    v = gDiag_D58;
    if (v != 0 && Time >= waittime) {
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
            e = AudioData->subs +
                grp->banks[gDiag_D2C].slots[gDiag_D34];
        }
        f = AudioData->voices + e->firstSound;
        if (f[gDiag_D30].dur > 0.0) {
            if (seq->loadedPart != gDiag_D34) {
                AudioUnloadAll();
                ack = AudioLoadBankDesc((u8*)seq, (u8*)e + 16, 0);
            }
            id = gDiag_D30 | (AudioData->banks[AudViewModeIdx].banks[gDiag_D2C].slots[gDiag_D34] << 16);
            v = AudioTrack4(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
            ack = v;
            gDiag_D54 = (v >> 8) & 0xFF;
            if (gDiag_D58 <= 2) {
                dur = f[gDiag_D30].dur;
                waittime = (f32)(Time + DiagMin(10.0, dur));
            } else if (gDiag_D58 == 4) {
                waittime = (f32)(0.1 + Time);
            } else {
                waittime = (f32)(1.0 + Time + Random(2.0f));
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
    sprintf(buf, "TRACK:%s", TrackDesc[gDiag_D4C + 1]);
    xyechofc((gDiag_D3C == 3) ? 0x0000FF00 : 0x00FFFFFF, 2, 38, buf);
    sprintf(buf, "PRI:%03d", gDiag_D50);
    xyechofc((gDiag_D3C == 4) ? 0x0000FF00 : 0x00FFFFFF, 16, 38, buf);
    switch (gDiag_D38 = DiagCtrl(0, 0, gDiag_D38, 3)) {
    case 0:
        v = DiagCtrl(1, 0, AudViewModeIdx, AudioData->count);
        if (v != AudViewModeIdx) {
            AudViewModeIdx = v;
            gDiag_D30 = 0;
            gDiag_D34 = 0;
            gDiag_D2C = 0;
            ack = AudioSetMode((u8*)(AudioData->banks + v));
        }
        break;
    case 1:
        if (inputdelay != 0) {
            break;
        }
        w = view_levels[0];
        if (w & 0xC0) {
            inputdelay = nextdelay;
            if (gDiag_D34 < seq->numParts - 1) {
                gDiag_D34 = gDiag_D34 + 1;
                e = AudioData->subs + seq->slots[gDiag_D34];
            } else {
                gDiag_D2C = (gDiag_D2C + 1) % grp->bankCount;
                gDiag_D34 = 0;
                seq = &grp->banks[gDiag_D2C];
                e = AudioData->subs + seq->slots[0];
            }
        } else if (w & 0x30) {
            inputdelay = nextdelay;
            if (gDiag_D34 > 0) {
                gDiag_D34 = gDiag_D34 - 1;
                e = AudioData->subs + seq->slots[gDiag_D34];
            } else {
                gDiag_D2C = gDiag_D2C - 1;
                if (gDiag_D2C < 0) {
                    gDiag_D2C = grp->bankCount - 1;
                }
                seq = &grp->banks[gDiag_D2C];
                gDiag_D34 = seq->numParts - 1;
                e = AudioData->subs + seq->slots[gDiag_D34];
            }
        } else {
            break;
        }
        gDiag_D30 = 0;
        if (seq->loadedPart != gDiag_D34) {
            AudioUnloadAll();
            ack = AudioLoadBankDesc((u8*)seq, (u8*)e + 16, 0);
        }
        break;
    case 2:
        w = seq->f014;
        v = DiagCtrl(1, 0, gDiag_D30, w);
        if (v != gDiag_D30) {
            gDiag_D30 = v;
            if (view_levels[0] & 0x02000000) {
                id = CurVoiceId();
                v = AudioTrack4(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
                ack = v;
                gDiag_D54 = (v >> 8) & 0xFF;
                dur = f[gDiag_D30].dur;
                if (dur > 0.0) {
                    waittime = (f32)(Time + DiagMin(10.0, dur));
                } else {
                    waittime = 10.0f + Time;
                }
            }
        }
        break;
    }
    if ((view_edges[0] & 0x02000000) ||
        ((view_levels[0] & 0x02000000) && Time >= waittime)) {
        id = CurVoiceId();
        v = AudioTrack4(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
        ack = v;
        gDiag_D54 = (v >> 8) & 0xFF;
        dur = f[gDiag_D30].dur;
        if (dur > 0.0) {
            waittime = (f32)(Time + DiagMin(10.0, dur));
        } else {
            waittime = 10.0f + Time;
        }
    }
    if (view_edges[0] & 0x04000000) {
        if (gDiag_D4C < 0) {
            AudioTrackKill(gDiag_D54);
        } else {
            AudioTrackKill(1 << gDiag_D4C);
        }
        audQueMod = 0;
        waittime = 0.0f;
    }
    if (view_edges[0] & 0x01000000) {
        audio_stop_all();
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
        if (v != gDiag_D48 && AudioLoading == 0) {
            gDiag_D48 = v;
            AudioGameVolume();
            audQueMod = 0;
        }
        break;
    case 3:
        gDiag_D4C = MenuModD(1, 1, gDiag_D4C, 1, -1, 5);
        break;
    case 4:
        gDiag_D50 = DiagCtrl(1, 1, gDiag_D50, 127);
        break;
    }
    if (view_edges[1] & 0x04000000) {
        switch (gDiag_D3C) {
        case 0:
            gDiag_D40 = 127;
            break;
        case 1:
            gDiag_D44 = 127;
            break;
        case 2:
            if (gDiag_D48 != 127 && AudioLoading == 0) {
                gDiag_D48 = 127;
                AudioGameVolume();
                audQueMod = 0;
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
    if ((view_edges[1] & 0x02000000) ||
        ((view_levels[1] & 0x02000000) && Time >= waittime)) {
        id = CurVoiceId();
        v = AudioTrack4(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
        ack = v;
        gDiag_D54 = (v >> 8) & 0xFF;
        dur = f[gDiag_D30].dur;
        if (dur > 0.0) {
            waittime = (f32)(Time + DiagMin(10.0, dur));
        } else {
            waittime = 10.0f + Time;
        }
    }
    if (view_edges[1] & 0x01000000) {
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
        waittime = 0.0f;
    }
    sprintf(buf, "ACK: 0x%04x ", ack);
    xyechofc(0x00FF0000, 2, 39, buf);
    if (view_levels[0] & 0x08000000) {
        audio_stop_all();
        return 1;
    }
    return 0;
}

void DispAudioMenu(void)
{
  s32 m;
  s32 selB;
  s32 selC;
  s32 cnt;
  char buf[128];
  s32 j;
  s32 k;
  s32 selcolor;
  s32 i;
  AudioRomMode *a;
  SndSlots *b;
  s32 ymax;
  s32 ymin;
  s32 sel;
  s32 y;
  AudioSubEntry *part;
  selcolor = (gDiag_D38 == 0) ? (0xFFFF00) : (0xFF00);
  for (i = 0; i < AudioData->count; i++)
  {
    sprintf(buf, "%-19s", AudioData->banks[i].name);
    xyechofc((i == AudViewModeIdx) ? (selcolor) : (0xFFFFFF), 2, i + 5, buf);
  }

  a = &AudioData->banks[AudViewModeIdx];
  selcolor = (gDiag_D38 == 1) ? (0xFFFF00) : (0xFF00);
  selB = gDiag_D2C;
  sel = -1;
  selC = gDiag_D34;
  cnt = a->bankCount;
  for (k = 0, y = 0; k < cnt; k++, y++)
  {
    for (m = 0; m < a->banks[k].numParts; m++, y++)
    {
      if ((k == selB) && (m == selC))
      {
        sel = y;
      }
    }

  }

  ymin = ((sel - 15) > 0) ? (sel - 15) : (0);
  ymax = ymin + 29;
  if (ymax >= y)
  {
    ymax = y - 1;
    ymin = ((ymax - 29) > 0) ? (ymax - 29) : (0);
  }
  y = 0;
  for (i = y; i < a->bankCount; i++)
  {
    b = &a->banks[i];
    if ((y >= ymin) && (y <= ymax))
    {
      sprintf(buf, "%-19s", b->name);
      xyechofc((i == gDiag_D2C) ? (selcolor) : (0xFFFFFF), 10, (y + 5) - ymin, buf);
    }
    y++;
    for (j = 0; j < b->numParts; j++)
    {
      part = &AudioData->subs[b->slots[j]];
      if ((y >= ymin) && (y <= ymax))
      {
        sprintf(buf, "  %-17s", part->name);
        xyechofc(((i == gDiag_D2C) && (j == gDiag_D34)) ? (selcolor) : (0xFFFFFF), 10, (y + 5) - ymin, buf);
      }
      y++;
    }

  }

  for (; y < 30; y++)
  {
    xyechofc(0xFFFFFF, 10, y + 5, "                    ");
  }

  {
    SndSlots *b = &AudioData->banks[AudViewModeIdx].banks[gDiag_D2C];
    AudioSubEntry *part = &AudioData->subs[b->slots[gDiag_D34]];
    s32 j;
    VoiceRec *d = &AudioData->voices[part->firstSound];
    s32 ymax;
    s32 count;
    selcolor = (gDiag_D38 == 2) ? (0xFFFF00) : (0xFF00);
    ymin = ((ymin = gDiag_D30 - 15) > 0) ? (ymin) : (0);
    ymax = ymin + 29;
    count = part->soundCount;
    if (ymax >= count)
    {
      ymax = count - 1;
      if ((ymax - 29) > 0)
      {
        ymin = ymax - 29;
      }
      else
      {
        ymin = 0;
      }
    }
    y = 0;
    for (j = 0; j < part->soundCount; j++)
    {
      if ((y >= ymin) && (y <= ymax))
      {
        sprintf(buf, "%-18s 0x%06x  %05.2Lf  ", d[j].name, ((b->slots[gDiag_D34] & 0x7FFF) << 16) | j, d[j].dur);
        xyechofc((j == gDiag_D30) ? (selcolor) : (0xFFFFFF), 25, (y + 5) - ymin, buf);
      }
      y++;
    }

    for (; y < 30; y++)
    {
      xyechofc(0xFFFFFF, 25, y + 5, "                                     ");
    }

  }
}


#define DBG_SEQ() ((atreeheader *)((u8 *)list + list->atreeinfo[work->menuList[whichatreelist]].offset))

static inline void DbgClearFrames(void)
{
    s32 i;

    for (i = 0; i < 0x100; i++) {
        anim_frame[i] = 0;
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
    s32 *item = (s32 *)((u8 *)work + whichatreelist * 4);

    if (++*(item += 0xB0 / 4) >= list->natrees) {
        *item = 0;
    }
}

static inline void DbgPrevItem(DiagState *work, atreelist *list)
{
    s32 *item = (s32 *)((u8 *)work + whichatreelist * 4);

    if (--*(item += 0xB0 / 4) < 0) {
        *item = list->natrees - 1;
    }
}


static inline s32 DbgMenu(s32 row, s32 cur, s32 max)
{
    return MenuModD(row, 0, cur, 1, 0, max);
}

s32 AnimMenu(void)
{
  char numText[0x44];
  char infoLine[0x54];
  DiagData *data = (DiagData *)bg_colors;
  DiagState *work = (DiagState *)view_levels;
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
  if (objnode == ((void *) 0))
  {
    MBSetAmbient(0.8f, 0);
    MBAddLight(0, 0, 1.0f);
    ambient_add = 0.0f;
    objnode = MBOX_NewObject("AAANULLOBJ", unitmat, 0, 0);
    bgcolor = 1;
    sDiagTreeListCount = NumAtreeList;
    whichatreelist = 1;
    animseqidx = 0;
    oldheader = (void *) 0;
    sDiagAnim.root = (void *) 0;
    sDiagSavedPos[0] = objstartpos[0];
    sDiagSavedPos[1] = objstartpos[1];
    sDiagSavedPos[2] = objstartpos[2];
    objpos[0] = sDiagSavedPos[0];
    objpos[1] = sDiagSavedPos[1];
    objpos[2] = sDiagSavedPos[2];
    atree_frame = -1.0f;
    DbgClearFrames();
  }
  if (view_bgblit == 0)
  {
    s32 tex = MBOX_FindTexture_Err("AAAWHITE", 0, 1);
    view_bgblit = (u32)MBCreateBlit(MBBlitFirstNode, tex, 0, 0, 0x200, 0x180);
    MBBlitSetZ((MBBlit *)view_bgblit, -1.0f);
  }
  if (view_bgblit != 0)
  {
    MBBlitSetColor((MBBlit *)view_bgblit, data->bgColor[bgcolor]);
  }
  MBSetBGColor(data->bg[bgcolor].r, data->bg[bgcolor].g, data->bg[bgcolor].b);
  prev = whichatreelist;
  sel = MenuModD(0, 0, prev, 1, 0, sDiagTreeListCount);
  whichatreelist = sel;
  list = AtreeListList[sel];
  if ((sel != prev) && (list != ((void *) 0)))
  {
    animseqidx = work->menuSub[sel];
    if ((AtreeListModel[sel] >= 0) && (list->natrees != 0))
    {
      InitTexMods(list, AtreeListModel[whichatreelist]);
    }
    atree_frame = -1.0f;
    printf("ATREE %s\n", &list->atreeinfo[work->menuList[whichatreelist]]);
    gDiag_D0C = 0;
  }
  if ((list == ((void *) 0)) || (list->natrees == 0))
  {
    work->menuList[whichatreelist] = 0;
    seq = (void *) 0;
  }
  else
  {
    s32 frame;
    if (list->atreeinfo != ((void *) 0))
    {
      s32 cur = animseqidx;

      seq = DbgGetSeq(list, work);
      animseqidx = DbgMenu(1, cur, DiagListCount(seq));
    }
    else
    {
      animseqidx = 0;
      seq = (void *) 0;
    }
    frame = animseqidx;
    if (frame != work->menuSub[whichatreelist])
    {
      work->menuSub[whichatreelist] = frame;
      atree_frame = work->frames[frame];
    }
  }
  if ((list != ((void *) 0)) && (seq != ((void *) 0)))
  {
    changed = 0;
    buttons = work->rep_edges[0];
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
      seq = (atreeheader *) (((u8 *) list) + list->atreeinfo[work->menuList[whichatreelist]].offset);
      if (animseqidx >= seq->numseqs)
      {
        animseqidx = 0;
        work->menuSub[whichatreelist] = 0;
        atree_frame = work->frames[0];
      }
    }
  }
  if ((work->anim.root == ((void *) 0)) || (seq != oldheader))
  {
    if (work->anim.root != ((void *) 0))
    {
      AtreeDelete(&work->anim);
    }
    if (seq != ((void *) 0))
    {
      s32 old = DoPrintErrors;
      if (AuxLevels & 1)
      {
        work->anim.root = AtreeInit(seq, &work->anim, (void *) 0, 0);
      }
      else
      {
        work->anim.root = AtreeInit(seq, &work->anim, AtreeListPrefix[whichatreelist], 0);
      }
      if (DoPrintErrors != 0)
      {
        DoPrintErrors = old;
      }
      MBNodeSetParent((mbnode *)work->anim.root->node, (mbnode *)objnode);
    }
    else
    {
      work->anim.root = (void *) 0;
    }
    oldheader = seq;
    atree_frame = -1.0f;
  }
  if (seq != ((void *) 0))
  {
    if (paused == 0)
    {
      s16 rate = work->anim.animinfo.seqheader[animseqidx].framerate;
      if (rate > 0)
      {
        atree_frame += (30.0 / rate) * (30.0 * SPF);
      }
      else
      {
        atree_frame += 30.0 * SPF;
      }
      if (atree_frame < 0.0)
      {
        atree_frame = 0.0f;
      }
    }
    work->anim.animinfo.repeat = 1;
    if (atree_frame >= work->anim.animinfo.numframes)
    {
      atree_frame = 0.0f;
    }
    if (atree_frame >= 0.0)
    {
      AnimateATreeFrame(&work->anim, animseqidx, atree_frame, 2);
    }
    MBTreeSetAmbientAdd((mbnode *)work->anim.root->node, 255.0 * ambient_add, 1);
    if (list != ((void *) 0))
    {
      DoTexMods(list);
    }
  }
  work->frames[animseqidx] = atree_frame;
  mod_objpos();
  CreatePYRMatrix((f32 *)objnode, (f32 *)work->rot);
  posY = &work->pos[1];
  posZ = &work->pos[2];
  objnode->mat[3][0] = work->pos[0];
  objnode->mat[3][1] = *posY;
  objnode->mat[3][2] = *posZ;
  {
    s32 held = work->rep_edges[0];
    if (held & 0x400000)
    {
      ambient_add += 0.05;
    }
    if (held & 0x800000)
    {
      ambient_add -= 0.05;
    }
  }
  if (AuxLevels & 1)
  {
    MBTreeSetAltTex(objnode, -2, TexWhite, 1);
    texwhiteon = 1;
  }
  else
    if (texwhiteon != 0)
  {
    MBTreeSetAltTex(objnode, -1, 0, 1);
    texwhiteon = 0;
  }
  for (i = 0; i < sDiagTreeListCount; i++)
  {
    sprintf(numText, "%d ", i);
    xyechofc((i == whichatreelist) ? (0xFFFF00) : (0xFFFFFF), y, 2, numText);
    y += 3;
  }

  color = text_set_color(0xFFFFFF);
  if (seq != ((void *) 0))
  {
    char *name = (char *) pbg->model_p->info[whichmodel].header;
    if (name[0x20] != 0)
    {
      xyechofc(0xFFFF00, 0x3D - strlen(name + 0x20), 3, name + 0x20);
    }
  }
  {
    s32 rate;
    if (seq != ((void *) 0))
    {
      rate = seq->seq[animseqidx].framerate;
    }
    else
    {
      rate = 0;
    }
    sprintf(infoLine, "FRAME: %02.1Lf MAX: %02d RATE:%02d  ", work->anim.animinfo.numframes - 1, rate, work->anim.animinfo.frame);
  }
  xyechof(2, 0x2B, infoLine);
  sprintf(infoLine, "POS: %.2Lf %.2Lf %.2Lf  PYR: %.2Lf %.2Lf %.2Lf   ", work->pos[0], *posY, *posZ, work->rot[0], work->rot[1], work->rot[2]);
  xyechof(2, 0x2C, infoLine);
  text_set_color(color);
  if (list != ((void *) 0))
  {
    DispAnimMenu1(list);
  }
  if (seq != ((void *) 0))
  {
    DispAnimMenu2(seq);
  }
  if (work->levels[0] & 0x08000000)
  {
    MBTreeInit();
    objnode = (void *) 0;
    view_bgblit = 0;
    return 1;
  }
  return 0;
}


static inline s32 GetListStart(s32 count, s32 *end) {
    s32 start;

    if (count < 0x26) {
        *end = count;
        start = 0;
    } else {
        s32 last = animseqidx + 0x13;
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

void DispAnimMenu2(atreeheader *header) {
    s32 off;
    s32 colorBase;
    s32 i;
    s32 y;
    s32 count;
    s32 end;

    y = 3;
    count = header->numseqs;
    off = (i = GetListStart(count, &end)) * 48;
    colorBase = 0x01000000;
    for (; i < end;) {
        if (i == animseqidx) {
            xyechofc(colorBase - 0x100, 18, y, (char *)header->seq + off);
        } else {
            xyechofc(colorBase - 1, 18, y, (char *)header->seq + off);
        }
        y++;
        i++;
        off += 48;
    }
}

// Finds the range of list items to show (38 lines at most); returns the first.
static inline s32 GetListWindow(atreelist *list, s32 *count, s32 *end) {
    s32 total;

    *count = total = list->natrees;
    if (total < 38) {
        total = 0;
        *end = *count;
    } else {
        total = gDiagMenuList[whichatreelist] + 19;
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

void DispAnimMenu1(atreelist *list) {
    s32 line = 3;
    s32 i;
    s32 start;
    s32 end;
    s32 count;

    start = GetListWindow(list, &count, &end);
    if (list != NULL && list->atreeinfo != NULL) {
        for (i = start; i < end; i++) {
            if (i == gDiagMenuList[whichatreelist]) {
                xyechofc(0xFFFF00, 1, line, list->atreeinfo[i].name);
                strlen(list->atreeinfo[i].name);
            } else {
                xyechofc(0xFFFFFF, 1, line, list->atreeinfo[i].name);
            }
            line++;
        }
    }
}

s32 TextureMenu(void)
{
  char buf[60];
  register s32 *gdi = (s32 *) bg_colors;
  u32 *b = view_levels;
  register DiagState *bv = (DiagState *) view_levels;
  register u8 *texdef;
  register PBGLOBAL *pbg_p;
  register int x;
  register MODELHEADER *mh;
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
  pbg_p = pbg;
  x = 0;
  texdef = 0;
  if (view_bgblit == 0)
  {
    tex = MBOX_FindTexture_Err("AAAWHITE", 0, 1);
    view_bgblit = (u32)MBCreateBlit(MBBlitFirstNode, tex, 0, 0, 512, 384);
    MBBlitSetZ((MBBlit *)view_bgblit, -1.0f);
  }
  if (view_bgblit != 0)
  {
    MBBlitSetColor((MBBlit *)view_bgblit, (&gdi[bgcolor])[27]);
  }
  if (last_seealpha != 0)
  {
    *((u16 *) (last_seealpha + ((u32) (&((DiagTexDef *) 0)->flags)))) &= ~2;
  }
  if (tex_poly_mode >= 2)
  {
    if (((u32) (&b[0])[98]) == 0)
    {
      MBSetTexMipK(0);
      for (i = 0; i < 6; i++)
      {
        u32 *bp;
        tw = ((s16 *) (&gd[i]))[164];
        th = ((s16 *) (&gd[i]))[165];
        blit = (u32)MBCreateBlit(MBBlitLastNode, 0, ((s16 *) (&gd[i * 4]))[108], ((s16 *) (&gd[i * 4]))[109], tw, th);
        bp = &b[i];
        bp[98] = blit;
        MBBlitSetFlags((MBBlit *)bp[98], -1, 0x01000200);
      }

    }
    if (view_blit != 0)
    {
      MBRemoveBlit((MBBlit *)view_blit);
      view_blit = 0;
    }
  }
  else
  {
    if (view_blit == 0)
    {
      view_blit = (u32)MBCreateBlit(MBBlitLastNode, 0, 256, 64, -2, -2);
      MBBlitSetFlags((MBBlit *)view_blit, -1, 0x01000000);
      bgcolor = 0;
    }
    if (((u32) (&b[0])[98]) != 0)
    {
      for (i = 0; i < 6; i++)
      {
        bp = &b[i];
        MBRemoveBlit((MBBlit *)bp[98]);
      }

      (&b[0])[98] = 0;
    }
  }
  old = *((s32 *) ((((u8 *) gd) + (bgcolor * 12)) + ((u32) (&((DiagBgColor *) 0)->g))));
  MBSetBGColor(*((s32 *) ((((u32) gd) + (bgcolor * 12)) + ((u32) (&((DiagBgColor *) 0)->r)))), old, *((s32 *) ((((u8 *) gd) + (bgcolor * 12)) + ((u32) (&((DiagBgColor *) 0)->b)))));
  old2 = mbmodels;
  v = MenuModD(0, 0, whichmodel, 1, 0, old2);
  whichmodel = v;
  mh = pbg_p->model_p->info[v].header;
  old = (s32) (&b[v])[28];
  if (pbg_p->model_p->info[v].unready == 0)
  {
    old2 = MenuModD(1, 0, old, 1, 0, mh->romtex_cnt);
    v = whichmodel;
    (&b[v])[28] = old2;
    old2 = MenuModD(4, 0, (&b[v])[28], 10, 0, mh->romtex_cnt);
    v = whichmodel;
    (&b[v])[28] = old2;
    if (old != ((s32) (&b[v])[28]))
    {
      printf("TEX %s\n", MBOX_GetTexDef(((u16) (&b[v])[28]) | (v << 16)));
      gDiag_D0C = 0;
    }
    if (tex_poly_mode >= 2)
    {
      for (i = 0; i < 6; i++)
      {
        bp = &b[i];
        cp = &b[whichmodel];
        MBBlitSetTex((MBBlit *)bp[98], ((u16) cp[28]) | (whichmodel << 16), 0);
      }

    }
    else
      if (view_blit != 0)
    {
      MBBlitSetTex((MBBlit *)view_blit, ((u16) (&b[whichmodel])[28]) | (whichmodel << 16), 0);
    }
  }
  for (i = 0; i < mbmodels; i++)
  {
    sprintf(buf, "M%d ", i);
    xyechofc((i == whichmodel) ? (0x00FFFF00) : (0x00FFFFFF), x, 2, buf);
    x += 4;
  }

  if ((*((s8 *) mh->ModelName)) != 0)
  {
    xyechofc(0x00FFFF00, 61 - strlen(mh->ModelName), 3, mh->ModelName);
  }
  if (pbg_p->model_p->info[whichmodel].unready == 0)
  {
    DispTexMenu(mh, whichmodel);
    saved = text_set_color(0x00FFFFFF);
    if (mh->romtex_cnt != 0)
    {
      texdef = mh->romtexs + ((&b[whichmodel])[28] * 16);
    }
    else
    {
      texdef = 0;
    }
    if ((texdef != 0) && (last_seealpha != 0))
    {
      text_set_color(0x00FF0000);
      xyechof(30, 43, "VIEWING ALHA CHANNEL");
    }
    text_set_color(saved);
  }
  if (view_blit != 0)
  {
    MBBlitGetPos((MBBlit *)view_blit, &rectX, &rectY, 0);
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
    MBBlitSetPos((MBBlit *)view_blit, rectX, rectY, -1.0f);
  }
  if (b[0] & 0x01000000)
  {
    if (tex_poly_mode == 1)
    {
      tex_poly_mode = 2;
    }
    else
      if (tex_poly_mode == 3)
    {
      tex_poly_mode = 0;
    }
  }
  else
    if (tex_poly_mode == 0)
  {
    tex_poly_mode = 1;
  }
  else
    if (tex_poly_mode == 2)
  {
    tex_poly_mode = 3;
  }
  bp = &b[5];
  if (b[5] & 0x04000000)
  {
    if (view_blit != 0)
    {
      MBBlitSetFlags((MBBlit *)view_blit, -1, MBBlitGetFlags((MBBlit *)view_blit) ^ 256);
    }
  }
  if ((*bp) & 0x02000000)
  {
    if (last_seealpha != 0)
    {
      last_seealpha = 0;
    }
    else
    {
      last_seealpha = texdef;
    }
  }
  if (b[0] & 0x08000000)
  {
    MBTreeInit();
    view_blit = 0;
    view_bgblit = 0;
    (&b[0])[106] = 0;
    (&b[0])[98] = 0;
    last_seealpha = 0;
    return 1;
  }
  if (last_seealpha != 0)
  {
    last_seealpha = texdef;
    *((u16 *) (texdef + ((u32) (&((DiagTexDef *) 0)->flags)))) |= 2;
  }
  return 0;
}


void DispTexMenu(MODELHEADER *mh, s32 model) {
    s32 line;
    s32 id;
    s32 i;
    s32 end;
    s32 start;
    s32 t;

    /* Texture-format names. The retail .rodata has these 17 strings here, but
     * no code or data refers to them; without these statements they are
     * missing from .rodata. */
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
    if (((MODELHEADER *)mh)->romtex_cnt < 38) {
        end = ((MODELHEADER *)mh)->romtex_cnt;
        start = 0;
    } else {
        t = whichtex[whichmodel] + 19;
        end = t;
        if (t < 38) {
            end = 38;
        }
        if (end >= ((MODELHEADER *)mh)->romtex_cnt) {
            end = ((MODELHEADER *)mh)->romtex_cnt;
        }
        start = end - 38;
    }
    for (i = start; i < end; i++) {
        register id = (u16)i | (model << 16);
        xyechofc(i == whichtex[whichmodel] ? 0xFFFF00 : 0xFFFFFF, 1, line, "%04d %s", i, MBOX_GetTexDef(id));
        line++;
    }
}

/* needs opt_propagation off: without it ObjectMenu reuses the loop's hoisted 0x1000000 in r25 for the colours after the model-list loop instead of rematerialising it in r27, which moves oldColour from r24 to r27 ; no pragma-free source found */
#pragma push
#pragma opt_propagation off
s32 ObjectMenu(void) {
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
    list = pbg;
    if (objnode == NULL) {
        char *tex;

        MBSetAmbient(0.8f, 0);
        MBAddLight(0, 0, 1.0f);
        MBWindowViewport(0.0f, 0.0f, 0.0f, 0.0f);
        objnode = MBOX_NewObject("AAANULLOBJ", unitmat, 0, 0);
        bgcolor = 1;
        gDiag_D0C = 0;
        tex = (char *)MBOX_FindTexture_Err("AAAWHITE", 0, 1);
        view_bgblit = (u32)MBCreateBlit(MBBlitFirstNode, (s32)tex, 0, 0, 0x200, 0x180);
        MBBlitSetZ((MBBlit *)view_bgblit, -1.0f);
    }
    MBSetBGColor(bg_colors[bgcolor].r, bg_colors[bgcolor].g,
                bg_colors[bgcolor].b);
    if (view_bgblit != NULL) {
        MBBlitSetColor((MBBlit *)view_bgblit, bg_colors32[bgcolor]);
    }
    max = mbmodels;
    sel = MenuModD(0, 0, whichmodel, 1, 0, max);
    whichmodel = sel;
    model = list->model_p->info[sel].header;
    i = whichobject[sel];
    whichobject[whichmodel] = MenuModD(1, 0, whichobject[whichmodel], 1, 0, model->objdef_cnt);
    whichobject[whichmodel] = MenuModD(4, 0, whichobject[whichmodel], 10, 0, model->objdef_cnt);
    if (i != whichobject[whichmodel]) {
        printf("OBJ %s\n", &model->objdefs[whichobject[whichmodel]]);
        gDiag_D0C = 0;
    }
    frame = MBOX_ReallyFindObject((const char *)&model->objdefs[whichobject[whichmodel]], whichmodel, whichmodel, 1);
    frame += gDiag_D0C;
    if (whichmodel != lastmodel || lastobj != whichobject[whichmodel]) {
        lastmodel = whichmodel;
        lastobj = whichobject[whichmodel];
    }
    MBSetObject(objnode, frame);
    if (AuxLevels & 1) {
        MBTreeSetAltTex(objnode, -2, TexWhite, 1);
        texwhiteon = 1;
    } else if (texwhiteon != 0) {
        MBTreeSetAltTex(objnode, -1, 0, 1);
        texwhiteon = 0;
    }
    if (view_rep_edges[0] & 0x1000000) {
        if (++gDiag_D0C > model->objdefs[whichobject[whichmodel]].nframes) {
            gDiag_D0C = 0;
        }
    }
    mod_objpos();
    CreatePYRMatrix((f32 *)objnode, objpyr);
    objnode->mat[3][0] = objpos[0];
    objnode->mat[3][1] = objpos[1];
    objnode->mat[3][2] = objpos[2];
    for (i = 0; i < mbmodels; col += 4, i++) {
        sprintf(buf, "M%d ", i);
        xyechofc(i == whichmodel ? 0xFFFF00 : 0xFFFFFF, col, 2, buf);
    }
    oldColour = text_set_color(0xFFFFFF);
    if (model->ModelName[0] != 0) {
        xyechofc(0xFFFF00, 0x39 - strlen(model->ModelName), 3, "%s M%d", model->ModelName, whichmodel);
    }
    anim = (ROMOBJECT *)objnode->data.romobj;
    if (anim->ObjDef != NULL) {
        index = anim->ObjDef - model->objdefs;
    } else {
        index = -1;
    }
    xyechof(2, 0x2B, "RAD:%6.2f VERTS:%-3d TRIS:%-3d OBJ:%-3d DEF:%-3d IDnum:%-4d", anim->BndRad, anim->VertCount, anim->TriCount, (u16)objnode->index, index,
                anim->IDnum);
    xyechof(2, 0x2C, "POS:%7.2f %7.2f %7.2f  PYR:%7.2f %7.2f %7.2f", objpos[0], objpos[1], objpos[2], objpyr[0],
                objpyr[1], objpyr[2]);
    text_set_color(oldColour);
    DispObjMenu(model);
    if (view_levels[0] & 0x08000000) {
        MBTreeInit();
        objnode = NULL;
        view_bgblit = NULL;
        return 1;
    }
    return 0;
}
#pragma pop

/* Pad 1 turns and moves the preview object (objpyr, objpos); 0x40000
 * on pad 1 resets them. Despite the name, nothing here draws. */
void mod_objpos(void) {
    f32 step;

    if (JoyLevels[1] != 0) {
        ac_speedup += 0.05;
    } else {
        ac_speedup = 1.0f;
    }
    if (view_edges[1] & 0x40000) {
        objpyr[2] = objpyr[1] = objpyr[0] = 0.0f;
        objpos[0] = objstartpos[0];
        objpos[1] = objstartpos[1];
        objpos[2] = objstartpos[2];
        return;
    }
    step = 0.017453292522222223 * ac_speedup;
    if (step > 0.17453292522222225) {
        step = 0.17453292f;
    }
    objpyr[0] = MenuModFP(1, 1, objpyr[0], -step, -6.2831855f, 6.2831855f);
    objpyr[0] = objpyr[0] > 3.141592654 ? objpyr[0] - 6.283185308
            : objpyr[0] <= -3.141592654 ? 6.283185308 + objpyr[0] : objpyr[0];
    objpyr[1] = MenuModFP(0, 1, objpyr[1], step, -6.2831855f, 6.2831855f);
    objpyr[1] = objpyr[1] > 3.141592654 ? objpyr[1] - 6.283185308
            : objpyr[1] <= -3.141592654 ? 6.283185308 + objpyr[1] : objpyr[1];
    objpos[0] = MenuModFP(3, 1, objpos[0], -0.1 * ac_speedup, -1e+04f, 1e+04f);
    objpos[1] = MenuModFP(4, 1, objpos[1], 0.1 * ac_speedup, -1e+04f, 1e+04f);
    objpos[2] = MenuModFP(2, 1, objpos[2], 0.1 * ac_speedup, -1e+04f, 1e+04f);
}

// Finds the range of list entries to show (38 lines at most); returns the first.
static inline s32 DiagObjListWindow(MODELHEADER *list, u32 *count, s32 *end) {
    s32 total;

    if ((*count = list->objdef_cnt) < 38) {
        total = 0;
        *end = *count;
    } else {
        total = whichobject[whichmodel] + 19;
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

void DispObjMenu(MODELHEADER *mh) {
    s32 i;
    s32 line = 3;
    s32 min;
    s32 max;
    u32 count;

    min = DiagObjListWindow(mh, &count, &max);
    for (i = min; i < max; i++) {
        if (i == whichobject[whichmodel]) {
            xyechofc(0xFFFF00, 1, line, mh->objdefs[i].name);
            min = strlen(mh->objdefs[i].name) + 3;
            if (mh->objdefs[i].nframes > 0) {
                xyechofc(0xFFFF00, min, line, "%3d  ", gDiag_D0C);
            }
        } else {
            xyechofc(0xFFFFFF, 1, line, mh->objdefs[i].name);
        }
        line++;
    }
}

typedef struct DiagPadSet {
    u32 btn[3][4];
} DiagPadSet;

static inline u32 getPadDown(s32 i) {
    return JoyEdges[i];
}

static inline u32 getPadUp(s32 i) {
    return JoyRepEdges[i];
}

static inline void DisplayMenu(void) {
    s32 i;
    s32 y;

    y = 0;
    for (i = y; i < sizeof(Menu) / sizeof(Menu[0]); i++) {
        xyechofc(i == MenuSelect ? 0xFFFF00 : 0xFFFFFF, y, 2, Menu[i].name);
        y += 8;
    }
}

s32 MainMenu(void)
{
  s32 i;
  s32 ret;
  int zero;
  s32 old;
  zero = 0;
  text_clear();
  if (inputdelay > zero)
  {
    inputdelay--;
    nextdelay = 2;
  }
  else
  {
    inputdelay = 0;
    nextdelay = 8;
  }
  for (i = zero; i < 4; i++)
  {
    view_levels[i] = JoyLevels[i];
    view_edges[i] = getPadDown(i);
    view_rep_edges[i] = getPadUp(i);
  }

  if (MenuActive < zero)
  {
    MBSetBGColor(zero, zero, 0);
    old = MenuSelect;
    ret = MenuModD(zero, 0, old, 1, 0, 5);
    MenuSelect = ret;
    if (ret != old)
    {
      printf("MenuSelect = %s\n", Menu[MenuSelect].name);
    }
    DisplayMenu();
    if ((inputdelay == 0) && (view_edges[0] & 0x2000000))
    {
      MenuActive = MenuSelect;
      printf("MenuActive = %s\n", Menu[MenuActive].name);
    }
  }
  else
  {
    ret = Menu[MenuActive].fn();
    if (ret == 1)
    {
      MenuActive = -1;
      printf("MenuActive = TOP\n");
    }
    else
      if (ret == 2)
    {
      return 2;
    }
    MenuPrev = MenuActive;
    if (view_edges[zero] & 0x100000)
    {
      if ((++bgcolor) >= 9)
      {
        bgcolor = 0;
      }
    }
  }
  return zero;
}


void InitMenu(s32 menu) {
    DiagData *src = (DiagData *)bg_colors;
    DiagState *dst = (DiagState *)view_levels;
    BGMusicStop();
    AudioStopAll();
    text_clear();
    MBTreeInit();
    DebugCamInit();
    dst->rot[2] = dst->rot[1] = dst->rot[0] = 0.0f;
    dst->pos[0] = src->pos[0];
    dst->pos[1] = src->pos[1];
    dst->pos[2] = src->pos[2];
    MenuSelect = 0;
    MenuActive = menu;
    MenuPrev = -2;
    TexWhite = MBOX_FindTexture("aaawhite", 0);
    texwhiteon = 0;
    MenuGetModelInfo();
}

void MenuGetModelInfo(void) {
    s32 i;

    mbmodels = pbg->model_p->count;
    whichmodel = 0;
    for (i = 0; i < 16; i++) {
        whichobject[i] = 0;
        whichtex[i] = 0;
        gDiagMenuList[i] = 0;
    }
    for (i = 0; i < 24; i++) {
        gDiagMenuList[i] = 0;
        whichseq[i] = 0;
    }
    objnode = 0;
    gDiag_D08 = 0;
    inputdelay = 0xF;
    nextdelay = 8;
    view_blit = 0;
    view_bgblit = 0;
    view_mipblits[0] = 0;
    sDiagBlitFlags[0] = 0;
    bgcolor = 0;
}
f32 MenuModFP(s32 lrud, s32 joyidx, f32 value, f32 delta, f32 min, f32 max) {
    s32 inc;
    s32 dec;
    s32 buttons;

    if (inputdelay != 0) {
        return value;
    }
    if (gDiagTurbo != 0 && (view_levels[joyidx] & 0x100000)) {
        delta *= 5.0f;
    }
    switch (lrud) {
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
    buttons = view_levels[joyidx];
    if (inc & buttons) {
        value += delta;
        inputdelay = nextdelay;
        if (value > max) {
            value = min;
        }
    }
    if (dec & buttons) {
        value -= delta;
        inputdelay = nextdelay;
        if (value < min) {
            value = max;
        }
    }
    return value;
}

s32 MenuModD(s32 lrud, s32 joyidx, s32 value, s32 dval, s32 min, s32 max) {
    s32 dec;
    s32 inc;
    s32 buttons;

    if (inputdelay != 0) {
        return value;
    }
    if (gDiagTurbo != 0 && (view_levels[joyidx] & 0x100000)) {
        dval *= 5;
    }
    switch (lrud) {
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
    buttons = view_levels[joyidx];
    if (inc & buttons) {
        value += dval;
        inputdelay = nextdelay;
        if (value >= max) {
            value = min;
        }
    }
    if (dec & buttons) {
        value -= dval;
        inputdelay = nextdelay;
        if (value < min) {
            value = max - 1;
        }
    }
    return value;
}

