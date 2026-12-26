/* code/game/select.c: .text 0x8008C53C-0x800911C8 (Xbox SELECT.OBJ). */
#include "common.h"
#include "code/game/select.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_mem.h"
#include "code/game/recorder.h"
#include "code/game/memcard.h"
#include "code/game/main.h"
#include "code/mb/mb_struct.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_blit.h"
#include "code/game/sounds.h"
#include "code/game/hiscore.h"
#include "code/game/tower.h"
#include "code/game/camera.h"
#include "code/game/gauntworld.h"
#include "code/game/psfx.h"
#include "code/game/clock.h"
#include "code/game/btext.h"
#include "code/game/tutorial.h"
#include "code/game/options.h"
#include "code/game/attract.h"
#include "code/game/gamemain.h"
#include "code/mb/vsprintf.h"
#include "code/game/gamedefs.h"
#include "code/game/controls.h"
#include "game/libc.h"
#include "__va_arg.h"


/* ---- end of va_list support ---- */
#include "game/mbobject.h"
#include "code/game/player.h"
#ifdef PLATFORM_PC
#include "../../../port/host/net_game.h"
#include "../../../port/host/cols.h"
#endif

/* ---- boss-requirement table (.data 0x80121DD8, 12 x 0x24) ---- */
typedef struct WORLDSELTAB {
    s32 scene;     /* +0x00 world id */
    char keydesc;  /* +0x04 */
    f32 yaw;       /* +0x08 */
    s32 diffmsg;   /* +0x0C */
    s32 allrunes;  /* +0x10 rune mask needed */
    s32 numrunes;  /* +0x14 */
    s32 keymask;   /* +0x18 */
    s32 runemask;  /* +0x1C */
    s32 beatflag;  /* +0x20 */
} WORLDSELTAB;     /* 0x24, Xbox WORLDSELTAB */

void hide_select_blits(s32 pidx, s32 all);

typedef struct StrBlock4 {
    char* s[4];
} StrBlock4;

void setup_tex(s32 pnum, s32 idx, s32 mbflags, s32 hide, const char* fmt, ...);

/* one select blit and its animation state */
typedef struct BlitEntry {
    void* handle;
    s32 mode;
    s32 timer;
} BlitEntry;

/* Placement of one select blit; sel_bg_pos has one per BlitEntry slot. */
typedef struct BlitPlacement {
    s32 x;      /* before the per-player shift */
    s32 y;
    s32 scale;
} BlitPlacement;


/* MSL string.c; game/libc.h does not declare it. */

void setup_sel_menu(s32 pidx, s32 mode);
void player_selected(s32 player, s32 character);
s32 setup_file_entries(Player* pp, s32 emptyok);
s32 verify_vmu_file_ok(Player* pp, s32 f);
s32 other_players_next_level(s32 me);
void setup_vmu_entries(void);
s32 serve_blits(s32 pnum);
void update_class_attr(s32 ii);
void update_class_spec(s32 num);
void do_sel_menu(s32 pidx, s32 mode);
s32 LimitSeltype(Player *pp, s32 seltype, s32 dsel);
s32 sel_activate_loadsave(s32 player, s32 mode);

/* ------------------------------------------------------------------ */
/* select.c data: .data 0x80121688-0x80121F88 (the rest of the split, */
/* up to 0x80122088, is compiler tables), .bss 0x80284878-0x80285018  */
/* ------------------------------------------------------------------ */

s32 check_active_players(void);
#ifdef PLATFORM_PC
static s32 sel_xpos[MAX_PLAYERS] = { 0x000, 0x080, 0x100, 0x180, 0x200, 0x280, 0x300, 0x380 };
static u32 sel_rgb[MAX_PLAYERS] = { 0x00FFFF80, 0x008080FF, 0x00FF8080, 0x0080FF80, 0x0080FFF0, 0x00D880FF, 0x00FFA870, 0x00FFFFFF };
#else
static s32 sel_xpos[4] = { 0x000, 0x080, 0x100, 0x180 };
static u32 sel_rgb[4] = { 0x00FFFF80, 0x008080FF, 0x00FF8080, 0x0080FF80 };
#endif
static BlitPlacement sel_bg_pos[11] = {
    { 0x00, 0x000, 9 },
    { 0x00, 0x100, 9 },
    { 0x00, 0x000, 8 },
    { 0x00, 0x01C, 7 },
    { 0x00, 0x01C, 6 },
    { 0x00, 0x0A0, 5 },
    { 0x00, 0x0A0, 4 },
    { 0x40, 0x0A0, 4 },
    { 0x08, 0x110, 4 },
    { 0x00, 0x000, 3 },
    { 0x00, 0x100, 3 },
};
static char* specialty_names[4] = {
    "selscrn_strength", "selscrn_armor", "selscrn_magic", "selscrn_speed",
};
static char* const sel_attr_name[4] = { "STRENGTH", "ARMOR", "MAGIC", "SPEED" };
static char* pclass_msg[16] = {
    "WARRIOR", "VALKYRIE", "WIZARD", "ARCHER", "DWARF", "KNIGHT", "SORCERESS", "JESTER",
    "MINOTAUR", "FALCONESS", "JACKAL", "TIGRESS", "OGRE", "UNICORN", "MEDUSA", "HYENA",
};
static s32 sel_rgb_off[3] = { 0xB4, 0x32, 0x0A };
static s32 sel_rgb_on[3] = { 0xFF, 0xFF, 0xFF };
static s32 sel_rgb_hi[3] = { 0x82, 0x00, 0xEA };
static OPTMENU_ENTRY sel_new_entries[3] = {
    { "New", 1000 },
    { "Load", 1001 },
    { 0 },
};
static OPTMENU_ENTRY sel_active_entries[6] = {
    { "Save", 1002 },
    { "Change", 1003 },
    { "Load", 1001 },
    { "Quit", 1004 },
    { "Done", 1005 },
    { 0 },
};
static OPTMENU_ENTRY sel_yesno_entries[3] = {
    { "Yes", 1006 },
    { "No", 1007 },
    { 0 },
};
static OPTMENU sel_menus[MAX_PLAYERS] = { 0 };
static OPTMENU sel_def_menu = {
    0, 1.0f, 0, -64, -128, -1, -1, sel_new_entries, 0xC00, 0,
    sel_rgb_off, sel_rgb_on, sel_rgb_hi, 0.667f, 0, 0.033f, -16,
};
WORLDSELTAB worldseltab[12] = {
    { 11, 'P', 3.1415927f, 0, 0x6, 2, 0x0, 0x0, 0x2 },
    { 2, 'M', -2.443461f, 0, 0x8, 1, 0x0, 0x0, 0x4 },
    { 7, 'L', -1.7453293f, 1, 0x180, 2, 0x0, 0x0, 0x20 },
    { 1, 'C', -1.0471976f, 1, 0x1, 1, 0x0, 0x0, 0x1 },
    { 4, 'F', -0.34906584f, 1, 0x200, 1, 0x0, 0x0, 0x40 },
    { 9, 'I', 0.34906584f, 2, 0x30, 2, 0x0, 0x0, 0x8 },
    { 3, 'D', 1.0471976f, 2, 0x40, 1, 0x0, 0x0, 0x10 },
    { 10, 'N', 1.7453293f, 2, 0xC00, 2, 0x0, 0x0, 0x80 },
    { -1, 'X', 2.443461f, 3, 0xFFFF, 0, 0xFF, 0x0, 0x0 },
    { 5, 'X', 1.3962634f, 3, 0x0, 0, 0x0, 0x0, 0x100 },
    { 8, 'X', 2.443461f, 3, 0x1000, 1, 0x3FF, 0xFFF, 0x400 },
    { 6, 'X', -2.7925267f, 3, 0x0, 0, 0x1FF, 0xFFF, 0x200 },
};

/* Xbox SELECT.OBJ sel_bg: same size (0x210) and .bss position; drawn at sel_bg_pos. */
/* (setup_vmu_entries ends sel_vmu_entries one entry past its end, in sel_vmu_buf: GC_ORDERED_BSS keeps the GameCube order on the PC) */
static BlitEntry sel_bg[MAX_PLAYERS][11] GC_ORDERED_BSS(gdlsel, 01);
static OPTMENU_ENTRY sel_file_entries[MAX_PLAYERS][9] GC_ORDERED_BSS(gdlsel, 02);
static OPTMENU_ENTRY sel_vmu_entries[1] GC_ORDERED_BSS(gdlsel, 03);
static char sel_vmu_buf[0x5C] GC_ORDERED_BSS(gdlsel, 04);
#ifdef PLATFORM_PC
static OPTMENU_ENTRY pc_file_entries[MAX_PLAYERS][11];  /* the Load/Save list page (pc_setup_file_entries) */
static s32 pc_file_page[MAX_PLAYERS];
/* deleting a saved hero (motion_state PC_SEL_DELETE, from the Load list): who, as the question names them, and whether the
   list opens at that hero again */
#define PC_SEL_DELETE 16
static struct { s32 file, back; char name[9], cls[12], level[12]; } pc_del[MAX_PLAYERS];
static s32 pc_file_choice(s32 pidx, s32 f);
static s32 pc_setup_file_entries(Player *pp, s32 emptyok);
void OSPanic(const char* file, int line, const char* msg, ...);
__attribute__((constructor)) static void pc_check_sel_block(void) {
    if (!GC_AT_OFFSET(sel_vmu_entries, sizeof(OPTMENU_ENTRY), sel_vmu_buf) ||
        !GC_AT_OFFSET(sel_file_entries, sizeof(sel_file_entries), sel_vmu_entries))
        OSPanic("select.c", 0, "select block layout differs from the GameCube");
}
#endif

/* .sdata, in definition order. All names except select_model are Xbox SELECT.OBJ data names. */
#ifdef PLATFORM_PC
#define PC_COLOR_ROW 20 /* the hero pick's "Color" line stands this far above its "Hero" line; the numbers move up for it */
#endif
s32 sel_attr_pos[2] = { 0x54, 0xA2 };
s32 sel_attr_text_font = 7;
f32 sel_attr_text_scale = 0.5f;
s32 sel_attr_text_dy = 16;
s32 sel_attr_lvl_y = 0x124;
f32 sel_attr_lvl_scale = 1.2f;
s32 select_model = -1;                 /* MBOX_BGLoadModelStart("select") handle; -1 = not loaded */
s32 sel_msg_y = 100;
s32 sel_msg_dy = 10;
f32 sel_msg_scale = 1.2f;
s32 sel_namemsg_y = 0xB4;
s32 sel_vmumsg_dy = -8;
s8 letter[4] = { 'A', 'B', 'C', 'D' };

/* .sbss (MWCC lays these out in reverse definition order) */
s32 prev_world;
s32 sel_msg_font;
s32 select_load_done; /* 1 once SelectLoadDone has seen the select model load finish */
s32 sel_attr_lvl_font;
s32 save_file_size;   /* saveFileSize(), shown in 0x2000-byte blocks */
s32 psel_save_delay; /* 0x1E-tick lockout after picking a save slot */
s32 psel_load_audio;   /* frames until AudioSelect(1); "Loading..." shown meanwhile */
/* frames in a row with nobody selecting; do_player_select returns 1 past 8.
 * Name: Xbox SELECT.OBJ .bss runs psel_abort_req, psel_done, psel_load_audio,
 * psel_save_delay, save_file_size, sel_attr_lvl_font; GC .sbss has the same run
 * (0x80344BA8..BBC) with this variable in psel_done's place. */
s32 psel_done;
s32 psel_abort_req; /* leave-select request: no active players, or the last one backs out or quits */
/* Only ever zeroed (init_player_select). Names by position: Xbox SELECT.OBJ .bss
 * is entini_timer, selchar_voice, entpass_timer, sel_bg (0x210; in .bss
 * here), timer_started, entpass_flag, entini_flag, then the run above;
 * GC .sbss 0x80344B90..BA4 holds six words right before psel_abort_req. */
s32 entini_flag;
s32 entpass_flag;
s32 timer_started;
s32 entpass_timer;
s32 selchar_voice;
s32 entini_timer;

/* Xbox PDB: useable_class (inlined on GC) */
static inline s32 useable_class(Player *pp, s32 cls) {
    if (cls < 8) {
        return TRUE;
    }
    if (pp->save.class_unlock & (1 << (cls - 8))) {
        return TRUE;
    }
    return FALSE;
}

static inline f32 sel_pulse_scale(s32 t) {
    if (t >= 0x20) {
        t = 0x20 - (t & 0x1F);
    }
    return 1.0 + 0.025 * t;
}

/* Animate this player's 11 select blits (sel_bg[player], 12 bytes each: handle, mode,
 * timer). Returns how many are still mid-animation (modes 2 and 4-7; mode 3 pulses forever). */
s32 serve_blits(s32 pnum) {
    s32 i;
    s32 res = 0;
    MBBlit *obj;

    for (i = 0; i < 11; i++) {
        obj = sel_bg[pnum][i].handle;
        switch (sel_bg[pnum][i].mode) {
        case 0:
            break;
        case 1:
            sel_bg[pnum][i].mode = 0;
            sel_bg[pnum][i].timer = 0;
            MBBlitSetHide(obj, 1);
            break;
        case 3: {
            MBRomTexture *tex = MBRomTexPtr(obj->tex_idx);
            s32 wd = tex->width;
            s32 ht = tex->height;
            f32 scale;

            sel_bg[pnum][i].timer = (sel_bg[pnum][i].timer + 1) & 0x3F;
            scale = sel_pulse_scale(sel_bg[pnum][i].timer);
            {
                s32 swd = wd * scale;
                s32 sht = ht * scale;
                BlitPlacement *s = &sel_bg_pos[i];

                MBBlitSetPos(obj, s->x - swd / 2 + sel_xpos[pnum],
                            s->y - sht / 2, s->scale);
                MBBlitSetSize(obj, swd, sht);
            }
            break;
        }
        case 2: {
            s32 sx;
            s32 t;
            s32 v;
            s32 x;

            sel_bg[pnum][i].timer += vb_elapsed;
            t = sel_bg[pnum][i].timer;
            v = t * t;
            x = sel_xpos[pnum] + (sx = v / 8);
            sx = sel_bg_pos[i].x;
            MBBlitSetPos(obj, sx + x, v + t * 3, sel_bg_pos[i].scale);
            MBBlitSetAlpha(obj, v);
            MBBlitSetSize(obj, 0x80, 0x100 - v);
            if (v >= 0x100) {
                sel_bg[pnum][i].mode = 0;
                sel_bg[pnum][i].timer = 0;
                MBBlitSetHide(obj, 1);
            } else {
                MBBlitSetHide(obj, 0);
            }
            res++;
            break;
        }
        case 6:
        case 7: {
            s32 t;
            s32 v;

            t = (sel_bg[pnum][i].timer += vb_elapsed) >> 1;
            if (sel_bg[pnum][i].mode == 7) {
                t -= 0x10;
                if (t < 0) {
                    t = 0;
                }
            }
            v = t * t;
            MBBlitSetAlpha(obj, v);
            if (v >= 0x100) {
                sel_bg[pnum][i].mode = 0;
                sel_bg[pnum][i].timer = 0;
                MBBlitSetHide(obj, 1);
            }
            res++;
            break;
        }
        case 4: {
            s32 t;
            s32 v;
            MBRomTexture *tex;
            s32 wd;
            s32 ht;
            f32 scale;

            t = (sel_bg[pnum][i].timer += vb_elapsed) >> 1;
            tex = MBRomTexPtr(obj->tex_idx);
            v = t * t;
            wd = tex->width;
            ht = tex->height;
            scale = (0x100 - v) / 256.0f;
            {
                s32 swd = wd * scale;
                s32 sht = ht * scale;

                MBBlitSetPos(obj, wd / 2 + sel_bg_pos[i].x - swd / 2 + sel_xpos[pnum],
                            ht / 2 + sel_bg_pos[i].y - sht / 2, sel_bg_pos[i].scale);
                MBBlitSetSize(obj, swd, sht);
            }
            if (v >= 0x100) {
                sel_bg[pnum][i].mode = 0;
                sel_bg[pnum][i].timer = 0;
                MBBlitSetHide(obj, 1);
            }
            res++;
            break;
        }
        case 5: {
            s32 t;
            s32 sq;
            s32 v;

            t = (sel_bg[pnum][i].timer += vb_elapsed) >> 1;
            sq = t * t;
            v = sq;
            if (sq > 0x100) {
                v = 0x100;
            }
            MBBlitSetAlpha(obj, 0x100 - v);
            if (v >= 0x100) {
                sel_bg[pnum][i].mode = 0;
                sel_bg[pnum][i].timer = 0;
            }
            res++;
            break;
        }
        }
    }
    return res;
}

void setup_tex(s32 pnum, s32 idx, s32 mbflags, s32 hide, const char *fmt, ...) {
    va_list args;
    char desc[32];
    BlitEntry *e;
    s32 r;

    va_start(args, fmt);
    vsprintf(desc, fmt, args);
    va_end(args);
    r = MBOX_FindTexture_Err(desc, 0, 1);
    e = &sel_bg[pnum][idx];
    MBBlitSetTex(e->handle, r, 0);
#ifdef PLATFORM_PC
    /* the heroes in the new colours */
    ((MBBlit *)e->handle)->recolor = strncmp(desc, "S12_", 4) == 0 && strlen(desc) == 11 && strcmp(desc + 8, player_color_uc[players[pnum].class_id & (NUM_COLORS - 1)]) == 0 ? players[pnum].class_id : 0;
#endif
    MBBlitSetHide(e->handle, hide);
    MBBlitSetSize(e->handle, -1, -1);
    MBBlitSetFlags(e->handle, -1, mbflags);
    MBBlitSetAlpha(e->handle, 0);
    if (mbflags & 0x4000) {
        MBBlitSetColor4(e->handle, 0x80808080, 0x80808080, 0x80808080, 0x80808080);
    }
}


void hide_select_blits(s32 pidx, s32 all) {
    s32 start;
    BlitEntry *e;
    s32 i;
    s32 j;
    s32 end;

    if (pidx < 0) {
        start = 0;
        end = MAX_PLAYERS - 1;
    } else {
        start = end = pidx;
    }
    for (i = start; i <= end; i++) {
        for (j = 0; j < 11; j++) {
            void *h;
            e = &sel_bg[i][j];
            if ((h = e->handle) != 0) {
                if (all != 0 || (j > 1 && j < 9)) {
                    MBBlitSetHide(h, 1);
                } else {
                    MBBlitSetHide(h, 0);
                }
                e->mode = 0;
            }
        }
    }
}

/* Enter / initialise the select screen. */
void init_player_select(s32 fromtower)
{
    s32 i;
    s32 j;
    Player* p;
    u8 _spare[32];
#ifdef PLATFORM_PC
    PC_COLS(PC_COLS_SCREEN);
#endif

#ifdef PLATFORM_PC
    net_menu_screen();
#endif
    BGMusicStop();
    save_file_size = saveFileSize();
    game_mode = MG_PLAYER_SELECT;
    paused = 0;
    skip_wave = 0;
    auto_exit_timer = 0;
    recorded_wave = -1;
    RuneDispTimer = 0;
    psel_abort_req = 0;
    psel_done = 0;
    psel_save_delay = 0;
    if (fromtower == 1) {
        TowerSetStartPos();
        PlayersRestoreHealth();
    }
    for (i = 0, p = players; i < MAX_PLAYERS; i++, p++) {
        if (!(active_players & (1 << i))) {
            inactivate_player(i);
        }
        p->index = i;
        if (p->state == 4) {
            p->state = 1;
        }
        if (fromtower == 2 && p->state == 5) {
            p->state = 2;
            p->motion_state = 1;
        }
        if (p->state == 1) {
            p->state = 3;
            player_store_in_save(p);
            remove_player_geo(i);
        }
    }
    if (fromtower == 0) {
        InitHelp();
    }
    prev_world = 0;
    init_targets();
    psel_load_audio = 0;
    if (fromtower != 0) {
        AudioStopAll();
        psel_load_audio = 4;
    }
    InitErrors(2, -1);
    LoadTowerAndSelect();
    InitCamera(0);
    check_active_players();
    for (i = 0, p = players; i < MAX_PLAYERS; i++, p++) {
        for (j = 0; j < 11; j++) {
            sel_bg[i][j].handle = (void*)MBNewBlit(0, 0, sel_bg_pos[j].x + sel_xpos[i], sel_bg_pos[j].y, -1, -1);
            MBBlitSetHide(sel_bg[i][j].handle, 1);
            MBBlitSetZ(sel_bg[i][j].handle, sel_bg_pos[j].scale);
            sel_bg[i][j].mode = 0;
        }
        p->exit_dest = game_wave;
        if (!(Options.skip & 1)) {
            setup_tex(i, 0, 0, 0, "S1_plyr%d", PLAYER_PIC(i));
            setup_tex(i, 1, 0, 0, "S2_plyr%d", PLAYER_PIC(i));
            setup_tex(i, 9, 0x4000, 0, "S1_border");
            setup_tex(i, 10, 0x4000, 0, "S2_border");
            update_class_spec(i);
        }
        MBBlitSetPos(sel_bg[i][9].handle, sel_bg_pos[9].x + sel_xpos[i], sel_bg_pos[9].y, sel_bg_pos[9].scale);
        MBBlitSetPos(sel_bg[i][10].handle, sel_bg_pos[10].x + sel_xpos[i], sel_bg_pos[10].y, sel_bg_pos[10].scale);
    }
    if (!(Options.skip & 1)) {
        entini_timer = 0;
        entpass_timer = 0;
        selchar_voice = 0;
        entpass_flag = 0;
        timer_started = 0;
    }
    entini_flag = 0;
    AllocMBMem();
}

void update_class_spec(s32 num)
{
    u8* blitBase = (u8*)sel_bg;
    Player *pl = &players[num];
    s32 boff;
    u8* eWeap;
    u8* eB;
    u8* eC;
    u8* eD;
    u8* eA;
    s32 cls;
    s32 spec;
    s32 known;
    char* qfmt;
    char* extra;
    char* texName;
    u8 unused[40];
    StrBlock4 tmp;
    u8 pad[8];

    PlayerModel(num);
    setup_player_display(num);
    setup_tex(num, 2, 0, 0, "S12_WEAP_%s",
              player_desc_uc[pl->character & 7]);
    boff = num * (11 * (s32)sizeof(BlitEntry));
    eWeap = blitBase;
    eWeap += boff;
    /* BlitEntry handles 2, 7, 6, 5, 8 of this player. `eX += off` inside the dereference gives the
     * original's lwzu (load with update); indexing sel_bg loads without the update. */
    MBBlitSetSize(*(void**)(eWeap += 2 * sizeof(BlitEntry)), -1, 320);
    eA = blitBase;
    eA += boff;
    MBBlitSetHide(*(void**)(eA += 7 * sizeof(BlitEntry)), 1);
    eB = blitBase;
    eB += boff;
    MBBlitSetHide(*(void**)(eB += 6 * sizeof(BlitEntry)), 1);
    eC = blitBase;
    eC += boff;
    MBBlitSetHide(*(void**)(eC += 5 * sizeof(BlitEntry)), 1);
    eD = blitBase;
    eD += boff;
    MBBlitSetHide(*(void**)(eD += 8 * sizeof(BlitEntry)), 1);

    if (game_mode == MG_PLAYER_SELECT) {
        switch (pl->state) {
        case 3:
            break;
        default:
            hide_select_blits(num, 0);
            break;
        case 2:
            switch (pl->motion_state) {
            case 2:
                break;
            case 1:
                cls = pl->character;
                if (cls == 2 && pl->hidden_code == player_sumner_desc) {
                    setup_tex(num, 8, 0, 0, "SUM_NAME");
                } else {
                    setup_tex(num, 8, 0, 0, "%s_NAME",
                              player_desc_uc[cls]);
                }
                break;
            case 0:
            case 3:
                hide_select_blits(num, 0);
                break;
            case 4:
                tmp = *(StrBlock4*)sel_attr_name;
                MBBlitSetHide(*(void**)eWeap, 1);
                spec = pl->respawn_char;
                known = useable_class(pl, spec);
                if (known != 0) {
                    texName = tmp.s[0];
                    extra = player_color_uc[pl->class_id];
                    qfmt = 0;
                } else {
                    qfmt = "selscrn_questmark";
                    extra = "shadw";
                    texName = 0;
                }
                if (spec == 16) {
                    setup_tex(num, 3, 0, 0, "S12_SUM");
                } else {
                    setup_tex(num, 3, 0, 0, "S12_%s_%s",
                              player_desc_uc[spec], extra);
                }
                if (texName != 0) {
                    char *name = player_desc_uc[pl->respawn_char];

                    /* pbLoad is a u32 (60 Hz ticks), so this test is always true; only its (volatile)
                     * read survives in the object code, and dropping the test drops that load. */
                    if (*(volatile u32*)&pbLoad >= 0) {
                        setup_tex(num, 8, 0, 0, "%s_NAME", name);
                    }
                } else {
                    MBBlitSetHide(*(void**)eB, 1);
                    MBBlitSetHide(*(void**)eC, 1);
                    MBBlitSetHide(*(void**)eD, 1);
                }
                if (qfmt != 0) {
                    setup_tex(num, 7, 0, 0, qfmt);
                    ((BlitEntry *)(blitBase + boff))[7].mode = 3;
                    ((BlitEntry *)(blitBase + boff))[7].timer = 0;
                } else {
                    MBBlitSetHide(*(void**)eA, 1);
                }
                MBBlitSetHide(*(void**)eWeap, 1);
                break;
            }
            break;
        }
    }
}
static inline void draw_white_text(s32 x, s32 y, s32 font, char* text, f32 scale) {
    DrawTextScaled(x, y, font, 0xFFFFFF, scale, text);
}

void update_class_attr(s32 ii) {
    s32 i;
    Player* p = &players[ii];
    s32 y;
    s32 level;
    s32 right;
    s32 best;
    PlayerSaveAttributes* atts;
    s32 attval[4];
    char buf[0x2C];
    s32 unused;

    LoadPlyrData(ii, p->character, 0);
    if (p->level <= 0) {
        p->level = 1;
    }
    switch (p->state) {
    case 2:
        switch (p->motion_state) {
        case 4: {
            s32 index = p->respawn_char;

            if (useable_class(p, index)) {
                if (index == 16) {
                    atts = NULL;
                    for (i = 0; i < 4; i++) {
                        attval[i] = 999;
                    }
                    level = 99;
                    best = -1;
                } else {
                    plyr_data* info;
                    s32 bonus;
                    s32 max;

                    atts = &p->save.atts[index];
                    level = ExpToLevel(atts->exp);
                    LoadPlyrData(ii, p->respawn_char, 0);
                    bonus = (level - 1) * 5;
                    info = PlayerData[ii];
                    attval[0] = atts->fight_add + (info->fight_min + bonus);
                    attval[1] = atts->speed_add + (info->speed_min + bonus);
                    attval[2] = atts->armor_add + (info->armor_min + bonus);
                    attval[3] = atts->magic_add + (info->magic_min + bonus);
                    for (i = 0; i < 4; i++) {
                        attval[i] = attval[i] < 999 ? attval[i] : 999;
                    }
                    max = 0;
                    best = 0;
                    for (i = 0; i < 4; i++) {
                        if (attval[i] > max) {
                            max = attval[i];
                            best = i;
                        }
                    }
                }
                {
                    f32 scale = sel_attr_text_scale;
                    s32 ly;
                    s32 lx;

                    y = sel_attr_pos[1];
#ifdef PLATFORM_PC
                    y -= PC_COLOR_ROW - 2;
#endif
                    right = sel_xpos[ii] + 0x51;
                    for (i = 0; i < 4; i++) {
                        char* name = GetStringText(0xA7, i, 0);
                        s32 x = right - FontStringWidth(name, 6, scale);

                        if (best == i) {
                            DrawGlowText(scale, x, y - 2, name);
                        } else {
                            draw_white_text(x, y - 2, 6, name, scale);
                        }
                        x = sel_attr_pos[0] + sel_xpos[ii];
                        sprintf(buf, "%03d", attval[i]);
                        if (best == i) {
                            MBNewTempBlit(MBOX_FindTexture("ATT_GLOW", 0), x - 6, y - 6, 0x44, -1);
                        }
                        draw_white_text(x, y, sel_attr_text_font, buf, scale);
                        y += sel_attr_text_dy;
                    }
                    ly = sel_attr_lvl_y;
                    lx = -(sel_xpos[ii] + 0x40);
                    if (atts != NULL && atts->exp > 0) {
                        sprintf(buf, "Level %d", level);
                    } else {
                        sprintf(buf, "NEW");
                    }
                    DrawTextScaled(lx, ly, sel_attr_lvl_font, 0xFFFFFF, sel_attr_lvl_scale, buf);
                }
            }
            break;
        }
        case 1: {
            s32 ly = sel_attr_lvl_y;
            s32 lx = -(sel_xpos[ii] + 0x40);

            sprintf(buf, "Level %d", ExpToLevel(p->exp));
            DrawTextScaled(lx, ly, sel_attr_lvl_font, 0xFFFFFF, sel_attr_lvl_scale, buf);
            break;
        }
        }
        break;
    }
}

void SelectLoadStart(void) {
    if (select_model < 0) {
        select_load_done = 0;
        select_model = MBOX_BGLoadModelStart("select", -1);
    }
}

s32 SelectLoadDone(void) {
    if (select_load_done == 0) {
        if (MBOX_BGLoadModelDone() != 0) {
            LockModels(2);
            select_load_done = 1;
            return 1;
        }
        return 0;
    }
    return 2;
}


/* needs auto_inline on: init_player_select and do_player_select inline check_active_players while the
 * out-of-line copy game_main calls is still emitted. Without it both call it; `inline` drops the copy
 * (link error). No pragma-free source found. */
#pragma auto_inline on
s32 check_active_players(void) {
    s32 i;
    Player *p;
    s32 count;

    count = 0;
#ifdef PLATFORM_PC
    {
        void pc_join_enter(void);
        pc_join_enter();   /* who pressed Start while a menu or the shop was up (controls.c) */
    }
#endif
    new_menu_accept(-1, 1);
#ifdef PLATFORM_PC
    {
        void pc_assign_starts(void);
        pc_assign_starts();   /* everybody's Start, not only the first (controls.c) */
    }
#endif
    p = players;
    i = 0;
    do {
        if (p->state == 0 && (active_players & (1 << i))) {
            new_player(i);
            count++;
        }
        i++;
        p++;
    } while (i < MAX_PLAYERS);
    return count;
}
#pragma auto_inline reset

s32 other_players_next_level(s32 me) {
    Player *p = players;
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++, p++) {
        if (i != me && (p->state == 1 || p->state == 4 || p->state == 5)) {
            return p->exit_dest;
        }
    }
    return players[me].exit_dest;
}


/* Xbox SELECT.OBJ sel_activate_loadsave (0x150): enables the load/save items by memcard state.
 * Position after other_players_next_level, before reset_sel_menu; Xbox sel_set_choice (0x47)
 * is too small for this body and looks inlined here (the first-active-item loop at the end). */
s32 sel_activate_loadsave(s32 player, s32 mode) {
    OPTMENU_ENTRY *e;
    s32 res = -1;
    s32 i = 0;

    while (1) {
        e = &sel_menus[player].entries[i];
        if (e->desc == NULL) {
            break;
        }
        switch (e->arg) {
        case 0x3E8:
            e->sel = 0;
            break;
        case 0x3E9:
            if (DemoMode != 0) {
                e->sel = -1;
            } else if (LastFinishedWorld == 8 && LastFinishedLevel == 3) {
                e->sel = -1;
            } else if (vmu_exists() >= 1) {
                e->sel = 0;
            } else {
                e->sel = -1;
            }
            break;
        case 0x3EA:
            if (DemoMode != 0) {
                e->sel = -1;
            } else if (vmu_exists() >= 1) {
                e->sel = 0;
            } else {
                e->sel = -1;
            }
            break;
        case 0x3EC:
            if (LastFinishedWorld == 8 && LastFinishedLevel == 3) {
                e->sel = -1;
            } else {
                e->sel = 0;
            }
            break;
        case 0x3EB:
            if (LastFinishedWorld == 8 && LastFinishedLevel == 3) {
                e->sel = -1;
            } else if (players[player].hidden_code != NULL && players[player].hidden_code != player_sumner_desc) {
                e->sel = -1;
            } else {
                e->sel = 0;
            }
            break;
        case 0x3ED:
            e->sel = 0;
            break;
        }
        if (e->sel >= 0 && res < 0) {
            res = i;
        }
        i++;
    }
    return res;
}

void reset_sel_menu(s32 pidx) {
    sel_menus[pidx].active = 0;
}


void setup_sel_menu(s32 pidx, s32 mode) {
    s32 t;
    s32 i;

    ClearPlayerControl(pidx, 2);
    memcpy(&sel_menus[pidx], &sel_def_menu, sizeof(OPTMENU));
    sel_menus[pidx].x -= sel_xpos[pidx];
    sel_menus[pidx].mode = mode;
    switch (mode) {
    case 0:
        sel_menus[pidx].entries = sel_new_entries;
        sel_menus[pidx].choice = sel_activate_loadsave(pidx, mode);
        break;
    case 1:
        sel_menus[pidx].entries = sel_active_entries;
        sel_menus[pidx].choice = sel_activate_loadsave(pidx, mode);
        break;
    case 15:
        sel_menus[pidx].entries = sel_yesno_entries;
        sel_menus[pidx].choice = 1;
        sel_menus[pidx].y = sel_msg_y + 0x40;
        break;
    case 5:
    case 10:
        sel_menus[pidx].entries = sel_vmu_entries;
        sel_menus[pidx].x = sel_xpos[pidx] + 4;
        sel_menus[pidx].y = 0x46;
        sel_menus[pidx].scale = 0.6f;
        sel_menus[pidx].choice = 0;
        t = players[pidx].sel_card_chan + players[pidx].sel_card_slot;
        i = 0;
        while (1) {
            if (sel_vmu_entries[i].desc == 0) {
                break;
            }
            if (t + 1000 == sel_vmu_entries[i].arg) {
                sel_menus[pidx].choice = i;
                break;
            }
            i++;
        }
        break;
    case 8:
    case 13:
        sel_menus[pidx].entries = sel_file_entries[pidx];
        sel_menus[pidx].x = sel_xpos[pidx] + 8;
        sel_menus[pidx].y = 0x46;
        sel_menus[pidx].scale = 0.6f;
        sel_menus[pidx].choice = players[pidx].sel_file_cursor;
        if (sel_menus[pidx].choice < 0) {
            sel_menus[pidx].choice = 0;
        }
#ifdef PLATFORM_PC
        sel_menus[pidx].entries = pc_file_entries[pidx];
        sel_menus[pidx].choice = pc_file_choice(pidx, pc_del[pidx].back ? pc_del[pidx].file : players[pidx].sel_file_cursor);
        pc_del[pidx].back = 0;
        pc_setup_file_entries(&players[pidx], mode == 13);
#endif
        break;
    }
    start_optmenu_nostack(&sel_menus[pidx], pidx);
}

void setup_vmu_entries(void) {
    char *buf = sel_vmu_buf;
    s32 *state = mtap_status;
    s32 *res = &gCardPresent[0][0];
    s32 i;
    s32 n = 0;
    OPTMENU_ENTRY *e;

    for (i = 0; i < 1; i++) {
        if (gCardState[0][0] == 3) {
            if (state[i] == 2) {
                sprintf(buf, " SLOT  %d%c", i + 1, letter[i]);
            } else if (i > 0) {
                continue;
            } else {
                sprintf(buf, " SLOT  %d", i + 1);
            }
            e = &sel_vmu_entries[n];
            e->desc = buf;
            e->arg = 1000;
            if (res[i] == 1) {
                e->sel = 0;
            } else {
                e->sel = -1;
            }
            e->dy = 4;
            n++;
        }
    }
    sel_vmu_entries[n].desc = 0;
}

s32 verify_vmu_file_ok(Player *pp, s32 f) {
    s32 i;
    Player *p;
    s32 a = pp->sel_card_chan;
    s32 b = pp->sel_card_slot;

    for (i = 0; i < MAX_PLAYERS; i++) {
        p = &players[i];
        if (p != pp && p->state != 0 && p->sel_card_chan == a &&
            p->sel_card_slot == b && p->sel_file_cursor == f) {
            return FALSE;
        }
    }
    return TRUE;
}


#ifdef PLATFORM_PC
/* PC: any number of heroes (memcard.c pc_dir_*): the Load and Save lists show 6 a page, with a "Previous" row
   (arg 2000) and a "More" row (arg 2001) to turn pages; each player's list keeps its own page */
s32 pc_dir_count(void);
SavedFileInfo *pc_dir_entry(s32 i);
#define PC_FILES_PER_PAGE 6   /* with both turn rows the list still ends above the Select hint */

static s32 pc_setup_file_entries(Player *pp, s32 emptyok) {
    s32 n, i, k, page;
    s32 allempty = 1;
    OPTMENU_ENTRY *e;
    SavedFileInfo *d;

    n = pc_dir_count();
    page = pc_file_page[pp->index];
    if (page * PC_FILES_PER_PAGE >= n) {
        page = (n - 1) / PC_FILES_PER_PAGE;
    }
    if (page < 0) {
        page = 0;
    }
    pc_file_page[pp->index] = page;
    k = 0;
    if (page > 0) {
        e = &pc_file_entries[pp->index][k++];
        e->desc = "Previous";
        e->arg = 2000;
        e->sel = 0;
        e->dy = 4;
    }
    for (i = page * PC_FILES_PER_PAGE; i < n && i < (page + 1) * PC_FILES_PER_PAGE; i++) {
        d = pc_dir_entry(i);
        e = &pc_file_entries[pp->index][k++];
        e->desc = d->name;
        e->arg = i + 1000;
        e->sel = 0;
        e->dy = 4;
        if (emptyok == 0 && d->level < 0) {
            e->sel = -1;
        }
        if (verify_vmu_file_ok(pp, i) == 0) {
            e->sel = -1;
        }
    }
    if ((page + 1) * PC_FILES_PER_PAGE < n) {
        e = &pc_file_entries[pp->index][k++];
        e->desc = "More";
        e->arg = 2001;
        e->sel = 0;
        e->dy = 4;
    }
    pc_file_entries[pp->index][k].desc = 0;
    for (i = 0; i < n; i++) {
        if (pc_dir_entry(i)->level >= 0) {
            allempty = 0;
        }
    }
    if (emptyok == 0 && allempty != 0) {
        return 0;
    }
    return 1;
}

int pc_hero_file_of(int num);   /* player.c */
s32 pc_dir_about(s32 i, s32 *cls, s32 *level);
s32 pc_dir_delete(s32 i);
void host_log(const char *fmt, ...);

/* may this player delete hero file f? Not one that somebody here plays with, also not their own */
static s32 pc_del_ok(Player *pp, s32 f) {
    s32 i;
    if (f < 0 || f >= pc_dir_count() || pc_dir_entry(f)->level < 0 || !verify_vmu_file_ok(pp, f)) {
        return 0;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].state != 0 && pc_hero_file_of(i) == f) {
            return 0;
        }
    }
    return 1;
}

/* the hero the Load list's cursor is on, when it may be deleted, or -1 */
static s32 pc_del_at(s32 pidx) {
    OPTMENU *menu = &sel_menus[pidx];
    s32 f;
    if (menu->choice < 0 || menu->choice >= menu->nentries || menu->entries[menu->choice].sel < 0) {
        return -1;
    }
    f = menu->entries[menu->choice].arg - 1000;
    return f < 1000 && pc_del_ok(&players[pidx], f) ? f : -1;
}

static void pc_del_ask(s32 pidx, s32 f) {
    s32 cls, level;
    memset(&pc_del[pidx], 0, sizeof(pc_del[pidx]));
    pc_del[pidx].file = f;
    strncpy(pc_del[pidx].name, pc_dir_entry(f)->name, 8);
    if (pc_dir_about(f, &cls, &level)) {
        strcpy(pc_del[pidx].cls, pclass_msg[cls]);
        sprintf(pc_del[pidx].level, "Level %d", (int)level);
    }
    host_log("saves: player %d asked to delete hero file %d: %s %s %s\n", (int)pidx, (int)f, pc_del[pidx].name, pc_del[pidx].cls, pc_del[pidx].level);
}

/* the list's choice for file f (its page shown), for when the menu opens */
static s32 pc_file_choice(s32 pidx, s32 f) {
    if (f < 0) {
        f = 0;
    }
    pc_file_page[pidx] = f / PC_FILES_PER_PAGE;
    return f % PC_FILES_PER_PAGE + (pc_file_page[pidx] > 0);
}

/* a "Previous"/"More" row chosen: turn the page, keep the menu up, cursor on the row that turns back */
static s32 pc_file_turn(OPTMENU *menu, Player *pl, s32 choice, s32 emptyok) {
    s32 i;
    if (choice != 2000 && choice != 2001) {
        return 0;
    }
    pc_file_page[pl->index] += choice == 2001 ? 1 : -1;
    pc_setup_file_entries(pl, emptyok);
    menu->nentries = 0;
    for (i = 0; menu->entries[i].desc != 0; i++) {
    }
    menu->nentries = i;
    menu->choice = 0;
    for (i = 0; i < menu->nentries; i++) {
        if (menu->entries[i].arg == (choice == 2001 ? 2000 : 2001)) {
            menu->choice = i;
        }
    }
    AudioCursorV();
    return 1;
}
#endif

s32 setup_file_entries(Player *pp, s32 emptyok) {
    s32 n;
    s32 a = pp->sel_card_chan;
    s32 b = pp->sel_card_slot;
    AllDirInfo *p;
    s32 i;
    s32 allempty;
    OPTMENU_ENTRY *e;
    s32 count;

    allempty = 1;
    count = 0;
    if (gCardState[pp->sel_card_chan][pp->sel_card_slot] == 1) {
        return -1;
    }
    if (gCardState[a][b] == 3 && gCardPresent[a][b] == 1) {
#ifdef PLATFORM_PC
        return pc_setup_file_entries(pp, emptyok);
#endif
        n = get_vmu_directory(a, b);
        if (n < 0) {
            return 0;
        }
        p = &((AllDirInfo (*)[1])gCardDirSlots)[a][b];
        for (i = 0; i < n; i++) {
            e = &sel_file_entries[pp->index][i];
            e->desc = p->entries[i].name;
            e->arg = i + 1000;
            e->sel = 0;
            e->dy = 4;
            if (emptyok == 0) {
                if (strncmp(e->desc, "Empty", 5) == 0) {
                    e->sel = -1;
                } else {
                    allempty = 0;
                }
            }
            if (verify_vmu_file_ok(pp, i) == 0) {
                e->sel = -1;
            }
            if (e->sel == 0) {
                count++;
            }
        }
        sel_file_entries[pp->index][i].desc = 0;
        if (emptyok == 0 && allempty != 0) {
            return 0;
        }
        return 1;
    }
    return -2;
}


#define TEXT(x, y, s) DrawTextScaled((x), (y), font, 0xFFFFFF, scale, (s))

#ifdef PLATFORM_PC
/* the "Select" and "Back" hints do_sel_menu drew in each player's column: clicking them does what they say */
int host_frame_number(void);
static struct { s32 frame, select, back, del, step; } pc_sel_hint[MAX_PLAYERS];
#define PC_LIST_HINT_DY 17   /* the Load list has three hints, closer together: Select, Delete, Back */

/* options.c pc_optmenu_mouse: what a click there does for this menu: 1 select, 2 delete, -1 back, 0 nothing */
s32 pc_sel_hint_hit(OPTMENU *menu, s32 mx, s32 my) {
    s32 i, h = 16.0f * sel_msg_scale, back_y = sel_msg_dy + 0x106, mid = (0xFC + h + back_y) / 2;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (menu == &sel_menus[i]) {
            break;
        }
    }
    if (i == MAX_PLAYERS || host_frame_number() - pc_sel_hint[i].frame > 2 || mx < sel_xpos[i] || mx >= sel_xpos[i] + 128) {
        return 0;
    }
    if (pc_sel_hint[i].step) {
        s32 row = my < 0xFC - 2 ? -1 : (my - (0xFC - 2)) / PC_LIST_HINT_DY;
        return row == 0 ? 1 : row == 1 ? (pc_sel_hint[i].del ? 2 : 0) : row == 2 ? -1 : 0;
    }
    if (pc_sel_hint[i].back && my >= mid && my <= back_y + h + 4) {
        return -1;
    }
    return pc_sel_hint[i].select && my >= 0xFC - 4 && my < mid;
}
#endif

void do_sel_menu(s32 pidx, s32 mode) {
    s32 y_6;
    s32 x2_2;
    s32 labelGap;
    s32 y_13;
    s32 state_12;
    s32 x1_2;
    s32 tx_2;
    s32 showSelect;
    s32 x;
    s32 state_14;
    s32 isSave_14;
    s32 y_7;
    s32 base_12;
    s32 y_5;
    s32 *pos;
    f32 scale;
    s32 y_12;
    char tbuf[32];
    s32 y_10;
    s32 y_14;
    s32 y_8;
    s32 state_6;
    s32 y_4;
    s32 x2_3;
    s32 line;
    s32 w;
    s32 h;
    s32 y_2;
    s32 font;
    s32 showback;
    s32 y_3;
    s32 cnt_12;
    s32 base_6;
    Player *pp;

    labelGap = 8;
    line = sel_msg_dy;
    font = sel_msg_font;
    showSelect = 1;
    pp = &players[pidx];
    pos = &sel_xpos[pidx];
    x = *pos;
    scale = sel_msg_scale;
    showback = 0;
    w = 16.0f * sel_msg_scale;
    h = 16.0f * sel_msg_scale;

    switch (mode) {
    case 0:
        showback = 1;
    case 1:
        sel_activate_loadsave(pidx, mode);
        break;
    case 2: {
        DrawTextScaled(-(x + 0x40), 0x40, 6, 0xFFFFFF, 0.8f, "Enter");
        DrawTextScaled(-(x + 0x40), 0x5A, 6, 0xFFFFFF, 0.8f, "Your");
        DrawTextScaled(-(x + 0x40), 0x74, 6, 0xFFFFFF, 0.8f, "Name");
        line = 0x14;
        x2_2 = *pos + w;
        x2_2 += 0xA;
        x1_2 = x2_2 - w;
        y_2 = sel_namemsg_y;
        MBNewTempBlit(button_u_tex, x1_2, y_2, w, h);
        MBNewTempBlit(button_d_tex, x2_2, y_2, w, h);
        tx_2 = x2_2 + w + labelGap;
        TEXT(tx_2, y_2 + 4, "Change");
        MBNewTempBlit(button_l_tex, x1_2, y_2 + 0x14, w, h);
        MBNewTempBlit(button_r_tex, x2_2, y_2 + 0x14, w, h);
        TEXT(tx_2, y_2 + 0x18, "Edit");
        MBNewTempBlit(button_x_tex, x2_2, y_2 + 0x28, w, h);
        TEXT(tx_2, y_2 + 0x2C, "Accept");
        MBNewTempBlit(button_tri_tex, x2_2, y_2 + 0x3C, w, h);
        TEXT(tx_2, y_2 + 0x40, "Cancel");
        showSelect = 0;
        break;
    }
    case 3: {
        y_3 = sel_namemsg_y + 0x34;
        x2_3 = x + w;
        x2_3 += 0xA;
        line = 0x14;
        MBNewTempBlit(button_l_tex, x2_3 - w, y_3, w, h);
        MBNewTempBlit(button_r_tex, x2_3, y_3, w, h);
#ifdef PLATFORM_PC
        /* the disc never says that up and down change the colour, the only way to the four new ones (pc_sel_class_mouse) */
        TEXT(x2_3 + w + labelGap, y_3 + 4, "Hero");
        if (pp->respawn_char != 16) {
            MBNewTempBlit(button_u_tex, x2_3 - w, y_3 - PC_COLOR_ROW, w, h);
            MBNewTempBlit(button_d_tex, x2_3, y_3 - PC_COLOR_ROW, w, h);
            TEXT(x2_3 + w + labelGap, y_3 - PC_COLOR_ROW + 4, "Color");
        }
#else
        TEXT(x2_3 + w + labelGap, y_3 + 4, "Change");
#endif
        if (useable_class(pp, pp->respawn_char)) {
            showSelect = 1;
        } else {
            showSelect = 0;
        }
        break;
    }
    case 5:
        if (pp->sel_step == 0) {
            y_5 = sel_vmumsg_dy + sel_menus[pidx].y - line * 6;

            TEXT(-(x + 0x40), y_5, "Current");
            TEXT(-(x + 0x40), y_5 += line, "Character");
            TEXT(-(x + 0x40), y_5 += line, "Not Saved.");
            TEXT(-(x + 0x40), y_5 += line, "Load new");
            TEXT(-(x + 0x40), y_5 += line, "Character");
            TEXT(-(x + 0x40), y_5 += line, "Anyway?");
            break;
        }
#ifdef PLATFORM_PC
        showSelect = 0;   /* the frame of the "Yes": the list comes next, without the Memory Card's notice */
        break;
#endif
    case 10: {
        y_10 = sel_vmumsg_dy + sel_menus[pidx].y - line * 3;

        TEXT(-(x + 0x40), y_10, "The");
        TEXT(-(x + 0x40), y_10 += line, "Memory");
        TEXT(-(x + 0x40), y_10 += line, "Card");
        TEXT(-(x + 0x40), y_10 += line, "in Slot A");
        TEXT(-(x + 0x40), y_10 += line, "will now be");
        TEXT(-(x + 0x40), y_10 += line, "accessed.");
        TEXT(-(x + 0x40), y_10 += line, "Do not touch");
        TEXT(-(x + 0x40), y_10 += line, "the");
        TEXT(-(x + 0x40), y_10 += line, "POWER Button");
        TEXT(-(x + 0x40), y_10 += line, "or the");
        TEXT(-(x + 0x40), y_10 += line, "Memory Card");
        showback = 1;
        break;
    }
    case 7: {
        y_7 = sel_msg_y;

#ifdef PLATFORM_PC
        TEXT(-(x + 0x40), y_7, "No Saved");
        TEXT(-(x + 0x40), y_7 += line, "Heroes.");
        showSelect = 0;
        break;
#endif
        TEXT(-(x + 0x40), y_7, "No Gauntlet");
        TEXT(-(x + 0x40), y_7 += line, "save data on");
        TEXT(-(x + 0x40), y_7 += line, "Memory");
        TEXT(-(x + 0x40), y_7 += line, "Card.");
        break;
    }
    case 8: {
        y_8 = sel_vmumsg_dy + sel_menus[pidx].y - line * 2;

        TEXT(-(x + 0x40), y_8, "Choose a");
        TEXT(-(x + 0x40), y_8 += line, "File to Load");
        showback = 1;
        break;
    }
#ifdef PLATFORM_PC
    case PC_SEL_DELETE: {
        s32 y = sel_msg_y;

        if (pp->sel_step < 0) {
            TEXT(-(x + 0x40), y, "Delete");
            TEXT(-(x + 0x40), y + line, "Failed!");
            showSelect = 0;
            break;
        }
        TEXT(-(x + 0x40), y - line * 2, "Delete");
        TEXT(-(x + 0x40), y - line, "This Hero?");
        DrawTextScaled(-(x + 0x40), y + 4, font, 0xFFFF80, scale, pc_del[pidx].name);
        TEXT(-(x + 0x40), y + 4 + line, pc_del[pidx].cls);
        TEXT(-(x + 0x40), y + 4 + line * 2, pc_del[pidx].level);
        showback = 1;
        break;
    }
#endif
    case 13: {
        y_13 = sel_vmumsg_dy + sel_menus[pidx].y - line * 3;

        TEXT(-(x + 0x40), y_13, "Choose a");
        TEXT(-(x + 0x40), y_13 += line, "Location to");
        TEXT(-(x + 0x40), y_13 += line, "Write to");
        showback = 1;
        break;
    }
    case 6: {
        state_6 = pp->sel_step;
        base_6 = sel_msg_y;
        y_6 = base_6 - line * 5;

        switch (state_6) {
        case 0:
            TEXT(-(x + 0x40), y_6, "Unformatted");
            TEXT(-(x + 0x40), y_6 += line, "Memory");
            TEXT(-(x + 0x40), y_6 += line, "Card.");
            y_6 += line;
            TEXT(-(x + 0x40), y_6 += line, "Would you");
            TEXT(-(x + 0x40), y_6 += line, "like to");
            TEXT(-(x + 0x40), y_6 += line, "format it?");
            break;
        case 1:
        case 2:
        case 3:
            TEXT(-(x + 0x40), base_6, "Formatting...");
            base_6 += line;
            TEXT(-(x + 0x40), base_6 += line, "Do not touch");
            TEXT(-(x + 0x40), base_6 += line, "the POWER");
            TEXT(-(x + 0x40), base_6 += line, "button");
            TEXT(-(x + 0x40), base_6 += line, "or the");
            TEXT(-(x + 0x40), base_6 += line, "Memory Card!");
            showSelect = 0;
            break;
        default:
            if (state_6 >= 0) {
                TEXT(-(x + 0x40), base_6, "Format");
                TEXT(-(x + 0x40), base_6 += line, "Complete.");
            } else {
                TEXT(-(x + 0x40), base_6, "Format");
                TEXT(-(x + 0x40), base_6 += line, "Failed!");
            }
            showSelect = 0;
            break;
        }
        break;
    }
    case 11:
    case 12: {
        state_12 = pp->sel_step;
        base_12 = sel_msg_y;
        y_12 = base_12 - line * 5;

        switch (state_12) {
        case 0:
            if (mode == 11) {
                TEXT(-(x + 0x40), y_12, "Unformatted");
                TEXT(-(x + 0x40), y_12 += line, "Memory");
                TEXT(-(x + 0x40), y_12 += line, "Card.");
                y_12 += line;
                TEXT(-(x + 0x40), y_12 += line, "Format Memory");
                TEXT(-(x + 0x40), y_12 += line, "Card");
                TEXT(-(x + 0x40), y_12 += line, "And Create");
                y_12 += line;
                sprintf(tbuf, "%d Blocks", save_file_size / 0x2000);
                TEXT(-(x + 0x40), y_12, tbuf);
                TEXT(-(x + 0x40), y_12 += line, "Save File?");
            } else {
                TEXT(-(x + 0x40), y_12, "No Gauntlet");
                TEXT(-(x + 0x40), y_12 += line, "save data on");
                TEXT(-(x + 0x40), y_12 += line, "Memory");
                TEXT(-(x + 0x40), y_12 += line, "Card.");
                y_12 += line;
                TEXT(-(x + 0x40), y_12 += line, "Create");
                y_12 += line;
                sprintf(tbuf, "%d Blocks", save_file_size / 0x2000);
                TEXT(-(x + 0x40), y_12, tbuf);
                TEXT(-(x + 0x40), y_12 += line, "Save File?");
                y_12 += line;
                y_12 += line;
                cnt_12 = saveGetFreeBytes(pp->sel_card_chan, pp->sel_card_slot);
                sprintf(tbuf, "%d Blocks Free", cnt_12 / 0x2000);
                TEXT(-(x + 0x40), y_12, tbuf);
            }
            break;
        case 1:
        case 2:
        case 3:
            TEXT(-(x + 0x40), base_12, "Creating");
            TEXT(-(x + 0x40), base_12 += line, "Gauntlet");
            TEXT(-(x + 0x40), base_12 += line, "Save File...");
            base_12 += line;
            TEXT(-(x + 0x40), base_12 += line, "Do not touch");
            TEXT(-(x + 0x40), base_12 += line, "the POWER");
            TEXT(-(x + 0x40), base_12 += line, "button");
            TEXT(-(x + 0x40), base_12 += line, "or the");
            TEXT(-(x + 0x40), base_12 += line, "Memory Card!");
            showSelect = 0;
            break;
        default:
            if (state_12 >= 1000) {
                TEXT(-(x + 0x40), base_12, "Insufficient");
                TEXT(-(x + 0x40), base_12 += line, "Free Space.");
            } else if (state_12 >= 0) {
                TEXT(-(x + 0x40), base_12, "Save File");
                TEXT(-(x + 0x40), base_12 += line, "Created.");
            } else {
                TEXT(-(x + 0x40), base_12, "Create");
                TEXT(-(x + 0x40), base_12 += line, "Save File");
                TEXT(-(x + 0x40), base_12 += line, "Failed!");
            }
            showSelect = 0;
            break;
        }
        break;
    }
    case 9:
    case 14: {
        state_14 = pp->sel_step;
        isSave_14 = mode == 14;

        switch (state_14) {
        case 0:
            y_14 = sel_msg_y;
            if (isSave_14) {
                TEXT(-(x + 0x40), y_14, "Overwrite");
                TEXT(-(x + 0x40), y_14 += line, "Existing");
                TEXT(-(x + 0x40), y_14 += line, "File?");
                break;
            }
        case 1:
        case 2:
        case 3:
            y_14 = sel_msg_y;
#ifdef PLATFORM_PC
            TEXT(-(x + 0x40), y_14, isSave_14 ? "Saving..." : "Loading...");
            showSelect = 0;
            break;
#endif
            TEXT(-(x + 0x40), y_14, isSave_14 ? "Writing to" : "Loading from");
            TEXT(-(x + 0x40), y_14 += line, "Memory");
            TEXT(-(x + 0x40), y_14 += line, "Card...");
            y_14 += line;
            TEXT(-(x + 0x40), y_14 += line, "Do not touch");
            TEXT(-(x + 0x40), y_14 += line, "the POWER");
            TEXT(-(x + 0x40), y_14 += line, "button");
            TEXT(-(x + 0x40), y_14 += line, "or the");
            TEXT(-(x + 0x40), y_14 += line, "Memory Card!");
            showSelect = 0;
            break;
        default:
            y_14 = sel_msg_y;
            if (state_14 >= 0) {
                TEXT(-(x + 0x40), y_14, isSave_14 ? "Save" : "Load");
                TEXT(-(x + 0x40), y_14 += line, "Complete");
            } else if (state_14 < -1) {
                TEXT(-(x + 0x40), y_14, isSave_14 ? "Save" : "Load");
                TEXT(-(x + 0x40), y_14 += line, "Failed!");
            }
            showSelect = 0;
            break;
        }
        break;
    }
    case 4: {
        y_4 = sel_msg_y;

        if (DemoMode != 0) {
            TEXT(-(x + 0x40), y_4, "Are you sure");
            TEXT(-(x + 0x40), y_4 += line, "you want");
            TEXT(-(x + 0x40), y_4 += line, "to Quit?");
        } else {
            TEXT(-(x + 0x40), y_4, "Character");
            TEXT(-(x + 0x40), y_4 += line, "Not Saved.");
            TEXT(-(x + 0x40), y_4 += line, "Quit Anyway?");
        }
        break;
    }
    }

#ifdef PLATFORM_PC
    pc_sel_hint[pidx].frame = host_frame_number();
    pc_sel_hint[pidx].select = showSelect;
    pc_sel_hint[pidx].back = showback;
    pc_sel_hint[pidx].del = mode == 8 && pc_del_at(pidx) >= 0;
    pc_sel_hint[pidx].step = mode == 8;
    if (mode == 8) {
        s32 px = *pos + 0x14;

        MBNewTempBlit(button_x_tex, px, 0xFC, w, h);
        TEXT(px + w + labelGap, 0x100, "Select");
        if (pc_sel_hint[pidx].del) {
            MBNewTempBlit(button_o_tex, px, 0xFC + PC_LIST_HINT_DY, w, h);
            TEXT(px + w + labelGap, 0x100 + PC_LIST_HINT_DY, "Delete");
        }
        MBNewTempBlit(button_tri_tex, px, 0xFC + PC_LIST_HINT_DY * 2, w, h);
        TEXT(px + w + labelGap, 0x100 + PC_LIST_HINT_DY * 2, "Back");
        return;
    }
#endif
    if (showSelect) {
        s32 px = *pos + 0x14;

        MBNewTempBlit(button_x_tex, px, 0xFC, w, h);
        TEXT(px + w + labelGap, 0x100, "Select");
    }
    if (showback) {
        s32 px;
        s32 py;

        if (showback == 2) {
            py = 0xFC - (line + 0xA);
        } else {
            py = line + 0x106;
        }
        px = *pos + 0x14;
        MBNewTempBlit(button_tri_tex, px, py, w, h);
        TEXT(px + w + labelGap, py + 4, "Back");
    }
}

#undef TEXT


static inline s32 other_players_next_levelCopy(s32 idx) {
    Player *q = players;
    s32 state;
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++, q++) {
        if (i != idx) {
            state = q->state;
            if (state == 1 || state == 4 || state == 5) {
                return q->exit_dest;
            }
        }
    }
    return players[idx].exit_dest;
}

static inline s32 has_no_hidden_code(Player *p) {
    if (p->hidden_code != 0) {
        return 0;
    }
    return 1;
}

void player_selected(s32 player, s32 character) {
    Player *p = &players[player];
    char* saved;
    s32 flag;

    p->state = 3;
    p->exit_dest = other_players_next_levelCopy(player);
    saved = p->hidden_code;
    change_player(player, character);
    p->hidden_code = saved;
    setup_tex(player, 2, 0, 0, "S12_WEAP_%s", player_desc_uc[character & 7]);
    MBBlitSetSize(sel_bg[player][2].handle, -1, 0x140);
    flag = has_no_hidden_code(p);
    if (p->exp == 0) {
        AudioWelcome(player, flag);
    } else {
        AudioWelcomeBack(player, flag);
    }
}

s32 LimitSeltype(Player *pp, s32 seltype, s32 dsel) {
    s32 done;

    if (DemoMode != 0) {
        if (seltype < 4) {
            seltype = 7;
        } else if (seltype > 7) {
            seltype = 4;
        }
    } else {
        done = 0;
        while (!done) {
            if (seltype > 0x10) {
                seltype = 0;
            }
            if (seltype < 0) {
                seltype = 0x10;
            }
            done = 1;
            if (seltype == 0x10 && !(pp->save.class_unlock & 0x100)) {
                seltype += dsel;
                done = 0;
            }
        }
    }
    return seltype;
}


/* Top-level select state machine, called each frame by game_main (gamemain.c) in MG_PLAYER_SELECT.
 * Returns 1 once, for more than 8 frames in a row, no player is selecting (state 2), no select
 * blit is animating and psel_load_audio has run out. */
#ifdef PLATFORM_PC
#include "../../../port/host/menu_pc.h"
/* Hero pick on PC, over this player's quarter of the screen: the wheel changes the colour (as up/down),
   clicking the up/down arrows row changes the colour (left of the arrows' middle = up), clicking the left/right
   arrows row under it changes the hero (left = previous), clicking the
   portrait or "Select" picks it, right click goes back. Returns a do_optmenu code (7/8 colour, 3/4 hero,
   -1 back), 5 to pick, or 0. */
static s32 pc_sel_class_mouse(s32 pnum, s32 choice) {
    const PcMouse* m = pc_mouse();
    s32 x = sel_xpos[pnum], w = (s32)(16.0f * sel_msg_scale), ay = sel_namemsg_y + 0x34;
    s32 mid = x + w + 0xA;
    pc_mouse_clickable();
    if (choice != 0 || !m->inside || m->x < x || m->x >= x + 128) {
        return 0;
    }
    if (m->wheel != 0) {
        return m->wheel > 0 ? 7 : 8;
    }
    if (m->rclick) {
        return -1;
    }
    if (!m->lclick) {
        return 0;
    }
    if (m->y >= ay - PC_COLOR_ROW - 2 && m->y < ay - 1 && players[pnum].respawn_char != 16) {
        return m->x < mid ? 7 : 8;
    }
    if (m->y >= ay - 1 && m->y < 0xFC) { /* "Select" starts at 0xFC */
        return m->x < mid ? 3 : 4;
    }
    if ((m->y >= 0x1C && m->y < 0x8E) || (m->y >= 0xFC - 6 && m->y < 0xFC + w + 6)) {
        return 5;
    }
    return 0;
}
#endif

s32 do_player_select(void)
{
    s32 done = 1;
    s32 anySelecting = 0;
    s32 fxactive = 0;
    s32 i;
    s32 pnum;
    Player *pl;
    s32 padoff;
    s32 xoff;
    s32 poff;
    s32 boff;
    s32 moff;
    s32 choice;
    s32 ch;
    u8 unused[36];
#ifdef PLATFORM_PC
    PC_COLS(PC_COLS_SCREEN);
#endif

    if (psel_load_audio > 0) {
        psel_load_audio--;
        if (psel_load_audio == 0) {
            AudioSelect(1);
        } else {
#ifdef PLATFORM_PC
    PC_COLS(0);
#endif
            DrawGlowText(1.0f, 0x154, 0x104, "Loading...");
        }
    }
    aux_sel_active = 1;
    check_active_players();
    setup_vmu_entries();

    pl = (Player *)((u8*)players);
    for (i = MAX_PLAYERS; i != 0; i--, pl++) {
        switch (pl->state) {
        case 2:
            anySelecting = 1;
            done = 0;
            break;
        case 3:
            anySelecting = 1;
            break;
        }
    }
    if (active_players == 0) {
        psel_abort_req = 1;
    }
    if (anySelecting) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (serve_blits(i) != 0) {
                fxactive |= 1 << i;
            }
        }
        if (fxactive != 0) {
            done = 0;
        }
    } else {
        hide_select_blits(-1, 1);
    }
    if (psel_save_delay > 0) {
        psel_save_delay -= vb_elapsed_ctl;
        if (psel_save_delay < 0) {
            psel_save_delay = 0;
        }
    }

#define padoff (pnum * 60)
#define xoff (pnum * 4)
#define poff (pnum * (s32)sizeof(Player))
#define boff (pnum * 132)
#define moff (pnum * 232)
    pl = (Player *)((u8*)players);
    for (pnum = 0; pnum < MAX_PLAYERS; pnum++, pl++) {
        s32 costume = pl->class_id;
        s32 st;
        OPTMENU *menu;
        s32 act;

        if (psel_load_audio != 0) {
            done = 0;
            continue;
        }
        if (psel_abort_req != 0) {
            continue;
        }
        st = pl->state;
        switch (st) {
        case 2:
#ifdef PLATFORM_PC
        pc_sel_next:
#endif
            switch (*(u32 *)&pl->motion_state) {
            case 0: /* top select menu */
                pl->motion_state_save = pl->motion_state;
                if (AuxLevels & 4) {
                    pl->state = 3;
                    strcpy(pl->save.name, "JOE");
                } else {
                    menu = &sel_menus[pnum];
                    if (menu->active == 0) {
                        setup_sel_menu(pnum, 0);
                        if (vmu_exists() >= 2 && vmu_directory_exists() != 0) {
                            OPTMENU_ENTRY* items = menu->entries;
                            s32 found = -1;
                            for (i = 0;; i++) {
                                if (items[i].desc == 0) {
                                    break;
                                }
                                if (items[i].arg == 1001) {
                                    if (items[i].sel >= 0) {
                                        found = i;
                                        break;
                                    }
                                }
                            }
                            if (found >= 0) {
                                menu->choice = found;
                            }
                        }
                    }
                    show_optmenu(menu);
                    choice = do_optmenu(menu, 1);
                    do_sel_menu(pnum, 0);
                    switch (choice) {
                    case -1:
                        remove_optmenu(menu);
                        if ((active_players & ~(1 << pnum)) != 0) {
                            inactivate_player(pnum);
                        } else {
                            clear_player(pnum, 1);
                            psel_abort_req = 1;
                        }
                        break;
                    case 1000:
                        remove_optmenu(menu);
                        pl->sel_step = 1;
                        pl->motion_state = 3;
                        AudioCursorSelect();
                        break;
                    case 1001:
                        remove_optmenu(menu);
                        pl->sel_step = 1;
                        pl->motion_state = 5;
                        AudioCursorSelect();
                        break;
                    }
                }
                break;
            case 1: { /* Save / Change / Load / Quit / Done menu */
                pl->motion_state_save = pl->motion_state;
                menu = &sel_menus[pnum];
                if (menu->active == 0) {
                    setup_sel_menu(pnum, 1);
                    if (vmu_exists() < 2 || vmu_directory_exists() == 0) {
                        u8* base = (u8 *)menu->entries;
                        s32 found = -1;
                        s32 k = 0;
                        OPTMENU_ENTRY* en;
                        s32 off = k;
                        for (;;) {
                            en = (OPTMENU_ENTRY*)(base + off);
                            if (en->desc == NULL) {
                                break;
                            }
                            if (en->arg == 1005) {
                                if (en->sel >= 0) {
                                    found = k;
                                    break;
                                }
                            }
                            k++;
                            off += sizeof(OPTMENU_ENTRY);
                        }
                        if (found >= 0) {
                            menu->choice = found;
                        }
                    }
                    if (LastFinishedWorld == 8 && LastFinishedLevel == 3) {
                        OPTMENU_ENTRY* en;
                        s32 off2;
                        OPTMENU_ENTRY* en2;
                        s32 off3;
                        OPTMENU_ENTRY* en3;
                        s32 off4;
                        off2 = 0;
                        for (;;) {
                            en = (OPTMENU_ENTRY*)((u8 *)menu->entries + off2);
                            if (en->desc == NULL) {
                                break;
                            }
                            if (en->arg == 1003) {
                                if (en->sel >= 0) {
                                    en->sel = -1;
                                }
                            }
                            off2 += sizeof(OPTMENU_ENTRY);
                        }
                        off3 = 0;
                        for (;;) {
                            en2 = (OPTMENU_ENTRY*)((u8 *)menu->entries + off3);
                            if (en2->desc == NULL) {
                                break;
                            }
                            if (en2->arg == 1001) {
                                if (en2->sel >= 0) {
                                    en2->sel = -1;
                                }
                            }
                            off3 += sizeof(OPTMENU_ENTRY);
                        }
                        off4 = 0;
                        for (;;) {
                            en3 = (OPTMENU_ENTRY*)((u8 *)menu->entries + off4);
                            if (en3->desc == NULL) {
                                break;
                            }
                            if (en3->arg == 1004) {
                                if (en3->sel >= 0) {
                                    en3->sel = -1;
                                }
                            }
                            off4 += sizeof(OPTMENU_ENTRY);
                        }
                    }
                }
                show_optmenu(menu);
                choice = do_optmenu(menu, 1);
                do_sel_menu(pnum, 1);
                switch (choice) {
                case 1005:
                    AudioCursorSelect();
                    remove_optmenu(menu);
                    pl->state = 3;
                    break;
                case 1002:
                    remove_optmenu(menu);
                    pl->motion_state = 10;
                    break;
                case 1001:
                    remove_optmenu(menu);
                    if (pl->save.saved != 0) {
                        pl->sel_step = 1;
                    } else {
                        pl->sel_step = 0;
                    }
                    pl->motion_state = 5;
                    break;
                case 1003: /* Change: re-enter a hidden character, else class pick (4) */
                    remove_optmenu(menu);
                    if (set_hidden_player(pl) != 0) {
                        s32 pi = pl->index;
                        player_selected(pi, pl->character);
                        sel_bg[pi][2].mode = 5;
                        sel_bg[pi][2].timer = 0;
                        MBBlitSetHide(((BlitEntry*)sel_bg)[pi * 11 + 2].handle,
                                       0);
                        MBBlitSetAlpha(((BlitEntry*)sel_bg)[pi * 11 + 2].handle,
                                       0xFF);
                        sel_bg[pi][3].mode = 7;
                        sel_bg[pi][3].timer = 0;
                        sel_bg[pi][6].mode = 1;
                        sel_bg[pi][6].timer = 0;
                        sel_bg[pi][5].mode = 1;
                        sel_bg[pi][5].timer = 0;
                    } else {
                        pl->respawn_char =
                            LimitSeltype(pl, pl->character, 0);
                        pl->motion_state = 4;
                    }
                    break;
                case 1004: /* Quit: Yes/No confirm (2) */
                    remove_optmenu(menu);
                    if (pl->save.saved != 0) {
                        pl->sel_step = 1;
                    } else {
                        pl->sel_step = 0;
                    }
                    pl->motion_state = 2;
                    break;
                case -1:
                    break;
                }
                break;
            }
            case 2: /* Quit confirm; Yes drops the player */
                switch (pl->sel_step) {
                case 0:
                    menu = &sel_menus[pnum];
                    if (menu->active == 0) {
                        setup_sel_menu(pnum, 15);
                    }
                    show_optmenu(menu);
                    choice = do_optmenu(menu, 1);
                    do_sel_menu(pnum, 4);
                    switch (choice) {
                    case -1:
                    case 1007:
                        remove_optmenu(menu);
                        pl->motion_state = 1;
                        break;
                    case 1006:
                        remove_optmenu(menu);
                        pl->sel_step = 1;
                        break;
                    }
                    break;
                case 1:
                default:
                    if ((active_players & ~(1 << pnum)) != 0) {
                        inactivate_player(pnum);
                    } else {
                        clear_player(pnum, 1);
                        psel_abort_req = 1;
                    }
                    break;
                }
                break;
            case 5: /* load: "Current Character Not Saved" Yes/No (sel_step 0), then pick a memory card */
#ifdef PLATFORM_PC
                if (pl->sel_step != 0) {   /* PC: no Memory Card to ask about, the list comes at once */
                    if (vmu_exists() <= 0) {
                        pl->motion_state = pl->motion_state_save;
                        break;
                    }
                    set_directory_refresh_flags(-1);
                    pl->sel_card_chan = 0;
                    pl->sel_card_slot = 0;
                    if (setup_file_entries(pl, 1) > 0 && setup_file_entries(pl, 0) > 0) {
                        pl->motion_state = 8;
                    } else {
                        pl->motion_state = 7;
                        pl->sel_step = 1;
                    }
                    goto pc_sel_next;
                }
#endif
                switch (pl->sel_step) {
                case 0:
                    menu = &sel_menus[pnum];
                    if (menu->active == 0) {
                        setup_sel_menu(pnum, 15);
                    }
                    show_optmenu(menu);
                    switch (do_optmenu(menu, 1)) {
                    case -1:
                    case 1007:
                        remove_optmenu(menu);
                        pl->motion_state = pl->motion_state_save;
                        break;
                    case 1006:
                        remove_optmenu(menu);
                        pl->sel_step = 1;
                        break;
                    }
                    do_sel_menu(pnum, 5);
                    break;
                }
#ifndef PLATFORM_PC
                if (pl->sel_step != 0) {
                    menu = &sel_menus[pnum];
                    if (menu->active == 0) {
                        setup_sel_menu(pnum, 5);
                    }
                    menu->nentries = 0;
                    show_optmenu(menu);
                    choice = do_optmenu(menu, 1);
                    if (vmu_exists() <= 0) {
                        choice = -1;
                    }
                    do_sel_menu(pnum, 5);
                    switch (choice) {
                    case -1:
                        remove_optmenu(menu);
                        pl->motion_state = pl->motion_state_save;
                        break;
                    default:
                    if (choice >= 1000) {
                        s32 r;
                        set_directory_refresh_flags(-1);
                        remove_optmenu(menu);
                        pl->sel_card_chan = choice - 1000;
                        pl->sel_card_slot = 0;
                        r = setup_file_entries(pl, 1);
                        if (r == -1) {
                            s32 busy;
                            Player* q;
                            s32 qoff = 0;
                            s32 n;
                            for (n = MAX_PLAYERS; n != 0; n--, qoff += sizeof(Player)) {
                                q = (Player*)((u8*)players + qoff);
                                if (q->state == 2 && pl != q &&
                                    q->sel_card_chan == pl->sel_card_chan &&
                                    q->sel_card_slot == pl->sel_card_slot) {
                                    switch (q->motion_state) {
                                    case 6:
                                    case 11:
                                    case 12:
                                        busy = 1;
                                        goto got5;
                                    }
                                }
                            }
                            busy = 0;
                            got5:;
                            if (busy) {
                                pl->motion_state = 5;
                            } else {
                                pl->motion_state = 6;
                            }
                            pl->sel_step = 0;
                        } else if (r <= 0) {
                            pl->motion_state = 7;
                            pl->sel_step = 1;
                        } else {
                            pl->motion_state = 8;
                        }
                    }
                        break;
                    }
                }
#endif
                break;
            case 7: /* "No Gauntlet save data" notice, 0x78 ticks */
                do_sel_menu(pnum, 7);
                pl->sel_step += vb_elapsed;
                if (pl->sel_step >= 0x78) {
                    pl->motion_state = pl->motion_state_save;
                    pl->sel_step = 0;
                }
                break;
            case 8: /* pick a save file (load) */
                menu = &sel_menus[pnum];
                if (menu->active == 0) {
                    setup_sel_menu(pnum, 8);
                }
                menu->nentries = 0;
                show_optmenu(menu);
                choice = do_optmenu(menu, 1);
                if (gCardPresent[pl->sel_card_chan][pl->sel_card_slot] != 1 ||
                    gCardState[pl->sel_card_chan][pl->sel_card_slot] != 3) {
                    choice = -1;
                }
                setup_file_entries(pl, 0);
                do_sel_menu(pnum, 8);
                switch (choice) {
                case -1:
                    remove_optmenu(menu);
#ifdef PLATFORM_PC
                    pl->motion_state = pl->motion_state_save;   /* there is no card page to go back to */
#else
                    pl->motion_state = 5;
#endif
                    break;
                default:
#ifdef PLATFORM_PC
                    if (pc_file_turn(menu, pl, choice, 0)) {
                        break;
                    }
                    if (choice == 2) {   /* X, or a click on "Delete" */
                        s32 f = pc_del_at(pnum);
                        if (f < 0) {
                            AudioBuzzer();
                            break;
                        }
                        AudioCursorSelect();
                        pc_del_ask(pnum, f);
                        remove_optmenu(menu);
                        pl->motion_state = PC_SEL_DELETE;
                        pl->sel_step = 0;
                        break;
                    }
#endif
                    if (choice >= 1000 &&
                        verify_vmu_file_ok(pl, choice - 1000) != 0) {
                        remove_optmenu(menu);
                        pl->motion_state = 9;
                        pl->sel_save_file = choice - 1000;
                        pl->sel_file_cursor = choice - 1000;
                        pl->sel_step = 0;
                    }
                    break;
                }
                break;
#ifdef PLATFORM_PC
            case PC_SEL_DELETE: /* delete that hero? No is the first choice; then the list again, or New/Load when it is empty */
                if (pl->sel_step < 0) {
                    pl->sel_step -= vb_elapsed;
                    if (pl->sel_step <= -0x78) {
                        pl->motion_state = 8;
                        pl->sel_step = 1;
                    }
                } else {
                    menu = &sel_menus[pnum];
                    if (menu->active == 0) {
                        setup_sel_menu(pnum, 15);
                    }
                    show_optmenu(menu);
                    choice = do_optmenu(menu, 1);
                    if (choice == -1 || choice == 1007) {
                        remove_optmenu(menu);
                        pc_del[pnum].back = 1;
                        pl->motion_state = 8;
                        pl->sel_step = 1;
                    } else if (choice == 1006) {
                        remove_optmenu(menu);
                        pc_del[pnum].back = 1;
                        if (pc_del_ok(pl, pc_del[pnum].file) && pc_dir_delete(pc_del[pnum].file)) {
                            if (pc_setup_file_entries(pl, 0)) {
                                pl->motion_state = 8;
                            } else {
                                pl->motion_state = pl->motion_state_save;
                                pc_del[pnum].back = 0;
                            }
                            pl->sel_step = 1;
                        } else {
                            AudioBuzzer();
                            pl->sel_step = -1;
                        }
                    }
                }
                do_sel_menu(pnum, PC_SEL_DELETE);
                break;
#endif
            case 9: { /* load-file progress */
                s32 t = pl->sel_step;
                switch (t) {
                case 0:
                case 1:
                case 2:
                    if (LoadGauntWorldDone(0, 0) != 0) {
                        pl->sel_step += 1;
                    }
                    break;
                case 3:
                    if (PlayerLoadSaveFile(pnum, pl->sel_save_file) != 0) {
                        pl->sel_step += 1;
                    } else {
                        pl->sel_step = -1;
                    }
                    break;
                default:
                if (t >= 0) {
                    pl->sel_step += vb_elapsed;
                    if (pl->sel_step >= 0x78) {
                        if (set_hidden_player(pl) != 0) {
                            s32 pi = pl->index;
                            player_selected(pi, pl->character);
                            sel_bg[pi][2].mode = 5;
                            sel_bg[pi][2].timer = 0;
                            MBBlitSetHide(
                                ((BlitEntry*)sel_bg)[pi * 11 + 2].handle, 0);
                            MBBlitSetAlpha(
                                ((BlitEntry*)sel_bg)[pi * 11 + 2].handle, 0xFF);
                            sel_bg[pi][3].mode = 7;
                            sel_bg[pi][3].timer = 0;
                            sel_bg[pi][6].mode = 1;
                            sel_bg[pi][6].timer = 0;
                            sel_bg[pi][5].mode = 1;
                            sel_bg[pi][5].timer = 0;
                        } else {
                            pl->respawn_char =
                                LimitSeltype(pl, pl->character, 0);
                            pl->motion_state = 4;
                        }
                        pl->intower = 1;
                        pl->sel_step = -1;
                    }
                } else {
                    pl->sel_step -= vb_elapsed;
                    if (pl->sel_step <= -0x78) {
                        pl->motion_state = pl->motion_state_save;
                        pl->sel_step = -1;
                    }
                }
                    break;
                }
                do_sel_menu(pnum, 9);
                break;
            }
            case 10: /* pick a memory card (save) */
#ifdef PLATFORM_PC
                if (vmu_exists() <= 0) {
                    pl->motion_state = pl->motion_state_save;
                    break;
                }
                set_directory_refresh_flags(-1);
                pl->sel_card_chan = 0;
                pl->sel_card_slot = 0;
                pl->motion_state = 13;
                goto pc_sel_next;
#endif
                menu = &sel_menus[pnum];
                if (menu->active == 0) {
                    setup_sel_menu(pnum, 10);
                }
                menu->nentries = 0;
                show_optmenu(menu);
                choice = do_optmenu(menu, 1);
                if (vmu_exists() <= 0) {
                    choice = -1;
                }
                do_sel_menu(pnum, 10);
                switch (choice) {
                case -1:
                    remove_optmenu(menu);
                    pl->motion_state = pl->motion_state_save;
                    break;
                default:
                if (choice >= 1000) {
                    s32 r;
                    set_directory_refresh_flags(-1);
                    remove_optmenu(menu);
                    pl->sel_card_chan = choice - 1000;
                    pl->sel_card_slot = 0;
                    r = setup_file_entries(pl, 1);
                    if (r == -2) {
                        remove_optmenu(menu);
                        pl->motion_state = 10;
                    } else if (r == -1) {
                        s32 busy;
                        Player* q;
                        s32 qoff = 0;
                        s32 n;
                        for (n = MAX_PLAYERS; n != 0; n--, qoff += sizeof(Player)) {
                            q = (Player*)((u8*)players + qoff);
                            if (q->state == 2 && pl != q &&
                                q->sel_card_chan == pl->sel_card_chan &&
                                q->sel_card_slot == pl->sel_card_slot) {
                                switch (q->motion_state) {
                                case 6:
                                case 11:
                                case 12:
                                    busy = 1;
                                    goto got6;
                                }
                            }
                        }
                        busy = 0;
                        got6:;
                        if (busy) {
                            pl->motion_state = 10;
                        } else {
                            pl->motion_state = 11;
                        }
                        pl->sel_step = 0;
                    } else if (r == 0) {
                        s32 busy;
                        Player* q;
                        s32 qoff = 0;
                        s32 n;
                        for (n = MAX_PLAYERS; n != 0; n--, qoff += sizeof(Player)) {
                            q = (Player*)((u8*)players + qoff);
                            if (q->state == 2 && pl != q &&
                                q->sel_card_chan == pl->sel_card_chan &&
                                q->sel_card_slot == pl->sel_card_slot) {
                                switch (q->motion_state) {
                                case 6:
                                case 11:
                                case 12:
                                    busy = 1;
                                    goto got10a;
                                }
                            }
                        }
                        busy = 0;
                        got10a:;
                        if (busy) {
                            pl->motion_state = 10;
                        } else {
                            pl->motion_state = 12;
                        }
                        pl->sel_step = 0;
                    } else {
                        pl->motion_state = 13;
                    }
                }
                    break;
                }
                break;
            case 6:  /* format card (6) / format+create or create save file (11, 12): Yes/No, then progress */
            case 11:
            case 12: {
                s32 t = pl->sel_step;
                switch (t) {
                case 0:
                    menu = &sel_menus[pnum];
                    if (menu->active == 0) {
                        setup_sel_menu(pnum, 15);
                    }
                    show_optmenu(menu);
                    choice = do_optmenu(menu, 1);
                    if (gCardPresent[pl->sel_card_chan][pl->sel_card_slot] != 1) {
                        choice = -1;
                    }
                    if (setup_file_entries(pl, 1) > 0) {
                        choice = -1;
                    }
                    {
                        s32 busy;
                        Player* q;
                        s32 qoff = 0;
                        s32 n;
                        for (n = MAX_PLAYERS; n != 0; n--, qoff += sizeof(Player)) {
                            q = (Player*)((u8*)players + qoff);
                            if (q->state == 2 && pl != q &&
                                q->sel_card_chan == pl->sel_card_chan &&
                                q->sel_card_slot == pl->sel_card_slot) {
                                switch (q->motion_state) {
                                case 6:
                                case 11:
                                case 12:
                                    busy = 1;
                                    goto got6b;
                                }
                            }
                        }
                        busy = 0;
                        got6b:;
                        if (busy) {
                            choice = -1;
                        }
                    }
                    switch (choice) {
                    case -1:
                    case 1007:
                        remove_optmenu(menu);
                        if ((s32)*(u32 *)&pl->motion_state == 6) {
                            pl->motion_state = 5;
                            pl->sel_step = 1;
                        } else {
                            pl->motion_state = 10;
                        }
                        break;
                    case 1006:
                        remove_optmenu(menu);
                        pl->sel_step = 1;
                        break;
                    }
                    break;
                case 1:
                case 2:
                    if (LoadGauntWorldDone(0, 0) != 0) {
                        pl->sel_step += 1;
                    }
                    break;
                case 3: {
                    s32 ok;
                    if ((s32)*(u32 *)&pl->motion_state == 6) {
                        ok = saveMount(pl->sel_card_chan,
                                       pl->sel_card_slot, 1);
                        if (ok < 0) {
                            ok = 0;
                        }
                    } else {
                        if ((s32)*(u32 *)&pl->motion_state == 12 &&
                            saveGetFreeBytes(pl->sel_card_chan,
                                             pl->sel_card_slot) <
                                save_file_size) {
                            pl->sel_step = 1000;
                            goto serve6;
                        }
                        ok = (u8)MemCardCreateGaunt(pl->sel_card_chan,
                                                pl->sel_card_slot);
                    }
                    if (ok != 0) {
                        pl->sel_step += 1;
                    } else {
                        pl->sel_step = -1;
                    }
                    break;
                }
                default:
                    if (t >= 1000) {
                        pl->sel_step += vb_elapsed;
                        if (pl->sel_step >= 0x460) {
                            pl->sel_step = 0;
                            pl->motion_state = pl->motion_state_save;
                        }
                    } else if (t >= 0) {
                        pl->sel_step += vb_elapsed;
                        if (pl->sel_step >= 0x78) {
                            if ((s32)*(u32 *)&pl->motion_state == 6) {
                                pl->motion_state = 5;
                                pl->sel_step = 1;
                            } else {
                                pl->motion_state = 13;
                                setup_file_entries(pl, 1);
                                pl->sel_step = 0;
                            }
                        }
                    } else {
                        pl->sel_step -= vb_elapsed;
                        if (pl->sel_step <= -0x78) {
                            pl->motion_state = pl->motion_state_save;
                            pl->sel_step = 0;
                        }
                    }
                    break;
                }
            serve6:
                if (pl->motion_state == 11) {
                    do_sel_menu(pnum, 11);
                } else if ((s32)*(u32 *)&pl->motion_state == 6) {
                    do_sel_menu(pnum, 6);
                } else {
                    do_sel_menu(pnum, 12);
                }
                break;
            }
            case 13: /* pick a save slot (save target) */
                menu = &sel_menus[pnum];
                if (menu->active == 0) {
                    setup_sel_menu(pnum, 13);
                }
                show_optmenu(menu);
                setup_file_entries(pl, 1);
                choice = do_optmenu(menu, 1);
                if (vmu_exists() <= 0) {
                    choice = -1;
                }
                do_sel_menu(pnum, 13);
                switch (choice) {
                case -1:
                    remove_optmenu(menu);
#ifdef PLATFORM_PC
                    pl->motion_state = pl->motion_state_save;
#else
                    pl->motion_state = 10;
#endif
                    break;
                default:
#ifdef PLATFORM_PC
                    if (pc_file_turn(menu, pl, choice, 1)) {
                        break;
                    }
#endif
                    if (choice >= 1000 && psel_save_delay == 0) {
                        remove_optmenu(menu);
                        pl->motion_state = 14;
                        pl->sel_save_file = choice - 1000;
                        pl->sel_file_cursor = choice - 1000;
                        pl->sel_step = 0;
                        psel_save_delay = 0x1E;
                    }
                    break;
                }
                break;
            case 14: { /* overwrite Yes/No if the slot is used, then write the save file */
                s32 t = pl->sel_step;
                switch (t) {
                case 0:
#ifdef PLATFORM_PC
                    if (pc_dir_entry(pl->sel_save_file)->level < 0) {
#else
                    if (((AllDirInfo (*)[1])gCardDirSlots)[pl->sel_card_chan][pl->sel_card_slot].entries[pl->sel_save_file].level < 0) {
#endif
                        pl->sel_step = 1;
                    } else {
                        menu = &sel_menus[pnum];
                        if (menu->active == 0) {
                            setup_sel_menu(pnum, 15);
                        }
                        show_optmenu(menu);
                        switch (do_optmenu(menu, 1)) {
                        case -1:
                        case 1007:
                            remove_optmenu(menu);
                            pl->motion_state = 13;
                            pl->sel_file_cursor = -1;
                            break;
                        case 1006:
                            remove_optmenu(menu);
                            pl->sel_step = 1;
                            break;
                        }
                    }
                    break;
                case 1:
                case 2:
                    if (LoadGauntWorldDone(0, 0) != 0) {
                        pl->sel_step += 1;
                    }
                    break;
                case 3:
                    if (PlayerWriteSaveFile(pnum, pl->sel_save_file) != 0) {
                        pl->sel_step += 1;
                        add_vmu_file(pl->sel_card_chan,
                                     pl->sel_card_slot,
                                     pl->sel_save_file,
                                     pl->save.name,
                                     pl->save.leveltot, pl->character);
                    } else {
                        pl->sel_step = -1;
                    }
                    break;
                default:
                    if (t >= 0) {
                        pl->sel_step += vb_elapsed;
                        if (pl->sel_step >= 0x78) {
                            pl->sel_step = 0;
                            pl->motion_state = pl->motion_state_save;
                            setup_sel_menu(pnum, pl->motion_state);
                            {
                                OPTMENU_ENTRY* items = sel_menus[pnum].entries;
                                s32 found = -1;

                                for (i = 0;; i++) {
                                    if (items[i].desc == 0) {
                                        break;
                                    }
                                    if (items[i].arg == 1005) {
                                        if (items[i].sel >= 0) {
                                            found = i;
                                            break;
                                        }
                                    }
                                }
                                if (found >= 0) {
                                    sel_menus[pnum].choice = found;
                                }
                            }
                        }
                    } else {
                        pl->sel_step -= vb_elapsed;
                        if (pl->sel_step <= -0x78) {
                            pl->motion_state = pl->motion_state_save;
                            pl->sel_step = 0;
                        }
                    }
                    break;
                }
            serve14:
                do_sel_menu(pnum, 14);
                break;
            }
            case 3: /* name entry */
                switch (pl->sel_step) {
                case 0:
                case 1:
                    InitGetName(pnum);
                    pl->sel_step = 2;
                    break;
                }
                if (DoGetName(pnum) != 0) {
                    if (set_hidden_player(pl) != 0) {
                        s32 pi = pl->index;
                        player_selected(pi, pl->character);
                        sel_bg[pi][2].mode = 5;
                        sel_bg[pi][2].timer = 0;
                        MBBlitSetHide(((BlitEntry*)sel_bg)[pi * 11 + 2].handle,
                                       0);
                        MBBlitSetAlpha(((BlitEntry*)sel_bg)[pi * 11 + 2].handle,
                                       0xFF);
                        sel_bg[pi][3].mode = 7;
                        sel_bg[pi][3].timer = 0;
                        sel_bg[pi][6].mode = 1;
                        sel_bg[pi][6].timer = 0;
                        sel_bg[pi][5].mode = 1;
                        sel_bg[pi][5].timer = 0;
                    } else {
                        pl->respawn_char =
                            LimitSeltype(pl, pl->character, 0);
                        pl->motion_state = 4;
                    }
                    (pl)->save_backup = (pl)->save;
                }
                choice = do_optmenu(&sel_menus[pnum], 0);
                do_sel_menu(pnum, 2);
                switch (choice) {
                case -1:
                    pl->motion_state = pl->motion_state_save;
                    break;
                }
                break;
            case 4: { /* class / costume pick */
                s32 seltype = pl->respawn_char;
                s32 moved = 0;
                s32 dsel = 0;
                s32 known;
                char* texname;
#ifdef PLATFORM_PC
                s32 pc_pick;
#endif

                menu = &sel_menus[pnum];
                choice = do_optmenu(menu, 0);
                do_sel_menu(pnum, 3);
#ifdef PLATFORM_PC
                pc_pick = pc_sel_class_mouse(pnum, choice);
                if (pc_pick != 5 && pc_pick != 0) {
                    choice = pc_pick;
                }
#endif
                switch (choice) {
                case 7:
#ifdef PLATFORM_PC
                    costume = pc_color_step(costume, 1);
#else
                    costume++;
                    if (costume >= NUM_COLORS) {
                        costume = 0;
                    }
#endif
                    moved = 1;
                    break;
                case 8:
#ifdef PLATFORM_PC
                    costume = pc_color_step(costume, -1);
#else
                    costume--;
                    if (costume < 0) {
                        costume = NUM_COLORS - 1;
                    }
#endif
                    moved = 1;
                    break;
                case 3:
                    dsel = -1;
                    moved = 1;
                    break;
                case 4:
                    dsel = 1;
                    moved = 1;
                    break;
                case -1:
                    pl->motion_state = pl->motion_state_save;
                    if (pl->motion_state == 0) {
                        new_player(pnum);
                    }
                    MBBlitSetHide(sel_bg[pnum][3].handle, 1);
                    break;
                }
                seltype += dsel;
                if (!(moved == 0 && seltype == pl->respawn_char &&
                      pl->prev_state == 2)) {
                    pl->prev_state = 2;
                    seltype = LimitSeltype(pl, seltype, dsel);
                    if (seltype != 16) {
                        LoadPlyrData(pnum, seltype, 0);
                    }
                    if (moved != 0 || seltype != pl->respawn_char) {
                        known = useable_class(pl, pl->respawn_char);
                        if (known) {
                            texname = player_color_uc[pl->class_id];
                        } else {
                            texname = "shadw";
                        }
                        AudioCursorChar();
                        if (pl->respawn_char == 16) {
                            setup_tex(pnum, 4, 0, 0, "S12_SUM");
                        } else {
                            setup_tex(pnum, 4, 0, 0, "S12_%s_%s",
                                      player_desc_uc[pl->respawn_char],
                                      texname);
                        }
                        sel_bg[pnum][4].mode = 2;
                        sel_bg[pnum][4].timer = 0;
                        if (serve_blits(pnum) != 0) {
                            fxactive |= 1 << pnum;
                        }
                    }
                    pl->respawn_char = seltype;
                    pl->class_id = costume;
                }
#ifdef PLATFORM_PC
                if (new_menu_accept(pnum, 0) != 0 || pc_pick == 5) {
#else
                if (new_menu_accept(pnum, 0) != 0) {
#endif
                    if (pl->respawn_char < 8) {
                        known = 1;
                    } else if (pl->save.class_unlock &
                               (1 << (pl->respawn_char - 8))) {
                        known = 1;
                    } else {
                        known = 0;
                    }
                    if (known) {
                        AudioCursorSelect();
                        if (pl->intower != 0) {
                            s32 wflag = 1;
                            change_player(pnum, pl->respawn_char);
                            pl->intower = 1;
                            pl->motion_state = 1;
                            setup_sel_menu(pnum, pl->motion_state);
                            {
                                u8* base = (u8 *)menu->entries;
                                s32 found = -1;
                                s32 k = 0;
                                OPTMENU_ENTRY* en;
                                s32 off = k;
                                for (;;) {
                                    en = (OPTMENU_ENTRY*)(base + off);
                                    if (en->desc == NULL) {
                                        break;
                                    }
                                    if (en->arg == 1005) {
                                        if (en->sel >= 0) {
                                            found = k;
                                            break;
                                        }
                                    }
                                    k++;
                                    off += sizeof(OPTMENU_ENTRY);
                                }
                                if (found >= 0) {
                                    menu->choice = found;
                                }
                            }
                            setup_tex(pnum, 2, 0, 0, "S12_WEAP_%s",
                                      player_desc_uc[pl->respawn_char & 7]);
                            MBBlitSetSize(sel_bg[pnum][2].handle, -1, 320);
                            if (pl->respawn_char == 16 ||
                                (uptr)pl->hidden_code != 0) {
                                wflag = 0;
                            }
                            if (pl->exp == 0) {
                                AudioWelcome(pnum, wflag);
                            } else {
                                AudioWelcomeBack(pnum, wflag);
                            }
                        } else {
                            s32 picked = pl->respawn_char;
                            Player *p2 = (Player *)((u8*)players + poff);
                            sptr saved;
                            s32 wflag;
                            (p2)->state = 3;
                            (p2)->exit_dest = other_players_next_level(pnum);
                            saved = (sptr)p2->hidden_code;
                            change_player(pnum, picked);
                            p2->hidden_code = (char *)saved;
                            setup_tex(pnum, 2, 0, 0, "S12_WEAP_%s",
                                      player_desc_uc[picked & 7]);
                            MBBlitSetSize(sel_bg[pnum][2].handle,
                                          -1, 320);
                            if ((uptr)p2->hidden_code != 0) {
                                wflag = 0;
                            } else {
                                wflag = 1;
                            }
                            if ((p2)->exp == 0) {
                                AudioWelcome(pnum, wflag);
                            } else {
                                AudioWelcomeBack(pnum, wflag);
                            }
                        }
                        sel_bg[pnum][2].mode = 5;
                        sel_bg[pnum][2].timer = 0;
                        MBBlitSetHide(sel_bg[pnum][2].handle, 0);
                        MBBlitSetAlpha(sel_bg[pnum][2].handle, 0xFF);
                        sel_bg[pnum][3].mode = 7;
                        sel_bg[pnum][3].timer = 0;
                        sel_bg[pnum][6].mode = 1;
                        sel_bg[pnum][6].timer = 0;
                        sel_bg[pnum][5].mode = 1;
                        sel_bg[pnum][5].timer = 0;
                    } else {
                        AudioBuzzer();
                    }
                }
                break;
            }

            }

            if (pl->state == 2) {
                update_class_spec(pnum);
                update_class_attr(pnum);
            }
            break;
        case 3: /* character locked in */
            if (done == 0 && !(fxactive & (1 << pnum))) {
                s32 nx = -(sel_xpos[pnum] + 64);
                DrawTextScaled(nx, 0x8E, 0, 0xFFFFFF, 1.2f, "Press START");
                DrawTextScaled(nx, 0x9A, 0, 0xFFFFFF, 1.2f, "to Save/Load");
                DrawTextScaled(nx, 0xA6, 0, 0xFFFFFF, 1.2f, "or Change");
                DrawTextScaled(nx, 0xB2, 0, 0xFFFFFF, 1.2f, "Character");
                if (((PLAYERCONTROL*)((u8*)PlayerControl + padoff))->edges & 0x40000) {
                    pl->state = 2;
                    pl->motion_state = 1;
                    pl->motion_state_save = 1;
                }
            }
            ch = pl->character;
            if (ch == 2 &&
                pl->hidden_code == player_sumner_desc) {
                setup_tex(pnum, 8, 0, 0, "SUM_NAME");
            } else {
                setup_tex(pnum, 8, 0, 0, "%s_NAME", player_desc_uc[ch]);
            }
            break;
        case 1:
            break;
        default:
            sel_bg[pnum][2].mode = 1;
            sel_bg[pnum][2].timer = 0;
            break;
        }
    }

#ifdef PLATFORM_PC
    net_draw_select(sel_xpos);
#endif
    if (game_mode == MG_PLAYER_SELECT) {
        s32 r = LoadTowerDone();
        if (r == 0) {
            if (done != 0 || psel_abort_req != 0) {
#ifdef PLATFORM_PC
    PC_COLS(0);
#endif
                DrawGlowText(1.0f, -0x100, 0xEA, "Loading...");
                WritePlayerInfo(-1);
            }
            done = 0;
        } else if (LastFinishedWorld == 8 && LastFinishedLevel == 3) {
            if (done != 0 || psel_abort_req != 0) {
                EndTower();
                for (i = 0; i < MAX_PLAYERS; i++) {
                    inactivate_player(i);
                }
                init_attract_mode(0x8000);
                aux_sel_active = 0;
                return 0;
            }
        } else if (psel_abort_req != 0) {
            aux_sel_active = 0;
            init_titlescreen();
        }
    }
    if (done != 0) {
        psel_done++;
    } else {
        psel_done = 0;
    }
    if (psel_done > 8) {
        aux_sel_active = 0;
        return 1;
    }
    return 0;
}

#undef padoff
#undef xoff
#undef poff
#undef boff
#undef moff

s32 GetBossRunes(s32 scene) {
    s32 i;

    for (i = 0; i < 13; i++) {
        if (scene == worldseltab[i].scene) {
            return worldseltab[i].allrunes;
        }
    }
    return 0;
}

s32 GetBossNumRunes(s32 scene) {
    s32 i;

    for (i = 0; i < 13; i++) {
        if (scene == worldseltab[i].scene) {
            return worldseltab[i].numrunes;
        }
    }
    return 0;
}
