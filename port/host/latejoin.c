/* A new player joins in the middle of a level. Start on a free device opens a small hero pick in that player's own status
 * panel, so the others play on: a saved hero or a new one, the name of a new one, then the class and color. The hero then
 * comes in beside a teammate, as the game's own activate_player does it, unseen by enemies for five seconds.
 * controls.c keeps who is joining (pc_join_*); until the hero comes in, the player has no pad of the game's and is not in
 * active_players: what is picked so far stands in their unused Player. In the tower the hero pick screen does all this. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/player.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/memcard.h"
#include "code/game/message.h"
#include "code/game/options.h"
#include "code/game/sounds.h"
#include "code/game/audio.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_model.h"
#include "code/mb/vsprintf.h"
#include "code/game/bosscam.h"
#include "game/gamemode.h"
#include "net_game.h"
#include "host.h"

#define NPLAYERS 8
#define WORLD_SECRET 12
#define WORLD_TOWER 13
#define NCLASSES 16

/* pad bits of controls.c */
#define P_UP 0x40000030
#define P_DOWN 0x800000C0
#define P_LEFT 0x10000003
#define P_RIGHT 0x2000000C
#define P_A 0x02000000
#define P_B 0x08000000

int pc_join_waiting(int port);                              /* controls.c */
void pc_join_cancel(int port);
u32 pc_join_edges(int port, int repeat);
int assign_controller(int port);
void pc_late_panel(int num, int y, int icon, u32 color, const char* text);   /* player.c: a line in the status panel */
u32 pc_late_color(int color);
const char* pc_default_name(void);                          /* hiscore.c */
void pc_hero_file_forget(s32 pidx);                         /* player.c */
int pc_hero_file_of(int num);
void pc_level_enter(s32 pidx);   /* player.c */
s32 PlayerLoadSaveFile(s32 pidx, s32 file);
s32 pc_dir_count(void);                                     /* memcard.c */
SavedFileInfo* pc_dir_entry(s32 i);
extern s32 pc_autosaving;                                   /* message.c: no notice while it saves */

enum { S_OFF, S_LIST, S_NAME, S_CLASS, S_READY };
static struct {
    int step;
    int file;        /* S_LIST: the hero shown, -1 a new one */
    int wave;        /* the level it was picked in */
    int cls, color;
    char name[7];
    char letter;     /* S_NAME: '@' is the end mark */
} s_j[NPLAYERS];

static const char* const s_class[NCLASSES] = {"Warrior", "Valkyrie", "Wizard", "Archer", "Dwarf", "Knight", "Sorceress", "Jester",
                                              "Minotaur", "Falconess", "Jackal", "Tigress", "Ogre", "Unicorn", "Medusa", "Hyena"};

static int file_ok(int f) {
    int k;
    if (f < 0 || f >= pc_dir_count() || pc_dir_entry(f)->level < 0) return 0;
    for (k = 0; k < NPLAYERS; k++)   /* a hero in the game, or one that somebody else who joins has taken */
        if (players[k].state != 0 ? pc_hero_file_of(k) == f : s_j[k].step >= S_CLASS && s_j[k].file == f) return 0;
    return 1;
}
/* the next hero in the list: -1 (a new one), then the files */
static int file_step(int f, int by) {
    int n = pc_dir_count(), k;
    for (k = 0; k <= n; k++) {
        f += by;
        if (f >= n) f = -1;
        if (f < -1) f = n - 1;
        if (f == -1 || file_ok(f)) return f;
    }
    return -1;
}

static int has_class(int num, int c) { return c < 8 || (players[num].save.class_unlock & (1 << (c - 8))) != 0; }

static void show_name(char* out, const char* name) {
    int i;
    for (i = 0; i < 6 && name[i]; i++) out[i] = name[i] == '_' ? ' ' : name[i];
    out[i] = 0;
}

static void forget(int num) {
    Player* p = &players[num];
    if (s_j[num].step >= S_CLASS && p->state == 0 && !(active_players & (1 << num))) {
        clear_player(num, 1);
        pc_hero_file_forget(num);
    }
    memset(&s_j[num], 0, sizeof s_j[num]);
}

/* the hero stands in the unused Player from here on */
static int stage(int num) {
    Player* p = &players[num];
    if (p->state != 0 || p->node != NULL || (active_players & (1 << num))) return 0;
    clear_player(num, 1);
    p->index = num;
    p->save.saved = -1;
    pc_hero_file_forget(num);
    if (s_j[num].file >= 0) {
        int ok;
        pc_autosaving = 1;
        ok = PlayerLoadSaveFile(num, s_j[num].file);
        pc_autosaving = 0;
        p->state = 0;
        if (!ok) {
            clear_player(num, 1);
            pc_hero_file_forget(num);
            return 0;
        }
        s_j[num].cls = p->character;
        s_j[num].color = p->class_id;
    } else {
        strcpy((char*)p->save.name, s_j[num].name);
        s_j[num].cls = num % 8;
        s_j[num].color = num % NUM_COLORS;
    }
    return 1;
}

static int may_enter(void) {
    int i;
    if (start_of_stage != 0 || end_of_stage != 0 || cam_wait != 0 || trig_cam_active != 0 || skip_wave != 0 || quit_level != 0 ||
        ExitState >= 10 || (paused | help) != 0 || optmenu_active != 0 || MBBackgroundLoading() != 0) return 0;
    for (i = 0; i < NPLAYERS; i++)
        if (players[i].state == 1 && players[i].node != NULL) return 1;   /* somebody to come in beside */
    return 0;
}

static void enter(int num) {
    Player* p = &players[num];
    int slot = assign_controller(num);
    if (slot < 0) return;
    pc_join_cancel(num);
    if (slot != num) {   /* can't be: a free pad has the player of its number */
        host_log("join: player %d got place %d\n", num + 1, slot + 1);
        controls_remove_active_player(slot);
        forget(num);
        return;
    }
    change_player(num, s_j[num].cls);
    p->class_id = s_j[num].color;
    p->save.last_color = p->class_id;
    p->motion_state = 0;
    p->intower = 1;
    if (p->exp == 0) p->exp = 1;
    activate_player(num);
    p->exit_dest = game_wave;
    PlayerSaveState(num, 1);
    pc_level_enter(num);
    setup_player_display(num);
    host_log("join: player %d %.6s (%d, color %d, level %d) comes into the level at %.1f %.1f %.1f\n", num + 1, (char*)p->save.name,
             (int)p->character, (int)p->class_id, (int)p->level, p->pos[0], p->pos[1], p->pos[2]);
    memset(&s_j[num], 0, sizeof s_j[num]);
}

static void letter_step(int num, int by) {
    static const char wheel[] = "@ABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789";
    int n = sizeof wheel - 1, at = (int)(strchr(wheel, s_j[num].letter) - wheel);
    s_j[num].letter = wheel[(at + by + n) % n];
}

static void input(int num) {
    u32 e = pc_join_edges(num, 0), r = pc_join_edges(num, 1);
    int by = (r & (P_RIGHT | P_DOWN)) ? 1 : (r & (P_LEFT | P_UP)) ? -1 : 0, n, c;
    switch (s_j[num].step) {
    case S_LIST:
        if (by) {
            s_j[num].file = file_step(s_j[num].file, by);
            AudioCursorV();
        } else if (e & P_A) {
            AudioCursorSelect();
            if (s_j[num].file < 0) {
                s_j[num].name[0] = 0;
                s_j[num].letter = 'A';
                s_j[num].step = S_NAME;
            } else if (file_ok(s_j[num].file) && stage(num)) {
                s_j[num].step = S_CLASS;
            } else AudioBuzzer();
        } else if (e & P_B) {
            host_log("join: player %d does not join after all\n", num + 1);
            pc_join_cancel(num);
            forget(num);
        }
        break;
    case S_NAME:
        n = (int)strlen(s_j[num].name);
        if (r & P_UP) letter_step(num, 1), AudioCursorV();
        else if (r & P_DOWN) letter_step(num, -1), AudioCursorV();
        else if (e & (P_A | P_RIGHT)) {
            AudioCursorH();
            if (s_j[num].letter != '@') {
                s_j[num].name[n] = s_j[num].letter;
                s_j[num].name[++n] = 0;
                s_j[num].letter = '@';   /* A again: done, as with the hero pick screen */
                if (n < 6) break;
            } else if (!(e & P_A)) break;
            if (n == 0) strcpy(s_j[num].name, pc_default_name());
            if (stage(num)) s_j[num].step = S_CLASS;
            else AudioBuzzer();
        } else if (e & (P_B | P_LEFT)) {
            AudioCursorH();
            if (n > 0) {
                s_j[num].letter = s_j[num].name[n - 1];
                s_j[num].name[n - 1] = 0;
            } else if (e & P_B) s_j[num].step = S_LIST;
        }
        break;
    case S_CLASS:
        if (r & (P_LEFT | P_RIGHT)) {
            for (c = s_j[num].cls, n = 0; n < NCLASSES; n++) {
                c = (c + ((r & P_RIGHT) ? 1 : NCLASSES - 1)) % NCLASSES;
                if (has_class(num, c)) break;
            }
            s_j[num].cls = c;
            AudioCursorH();
        } else if (r & (P_UP | P_DOWN)) {
            s_j[num].color = pc_color_step(s_j[num].color, (r & P_UP) ? 1 : -1);
            AudioCursorV();
        } else if (e & P_A) {
            AudioCursorSelect();
            s_j[num].step = S_READY;
        } else if (e & P_B) {
            int file = s_j[num].file;
            forget(num);
            s_j[num].file = file;
            s_j[num].step = S_LIST;
        }
        break;
    case S_READY:
        if (e & P_B) s_j[num].step = S_CLASS;
        break;
    }
}

static void draw(int num) {
    const u32 white = 0xFFFFFF, dim = 0xB0B0B0;
    char t[24];
    if (CurWorld == WORLD_SECRET) {
        pc_late_panel(num, 0x150, -1, white, "Joins After");
        pc_late_panel(num, 0x160, -1, white, "This Level");
        return;
    }
    switch (s_j[num].step) {
    case S_LIST:
        if (s_j[num].file < 0) strcpy(t, "< New Hero >");
        else {
            char name[8];
            show_name(name, pc_dir_entry(s_j[num].file)->name);
            sprintf(t, "< %s >", name);
        }
        pc_late_panel(num, 0x148, -1, white, t);
        pc_late_panel(num, 0x15A, button_x_tex, dim, "Select");
        pc_late_panel(num, 0x16C, button_tri_tex, dim, "Leave");
        break;
    case S_NAME:
        show_name(t, s_j[num].name);
        sprintf(t + strlen(t), " <%s>", s_j[num].letter == '@' ? "End" : s_j[num].letter == '_' ? " " : (char[2]){s_j[num].letter, 0});
        pc_late_panel(num, 0x148, -1, white, t);
        pc_late_panel(num, 0x15A, button_x_tex, dim, s_j[num].letter == '@' ? "Accept" : "Add");
        pc_late_panel(num, 0x16C, button_tri_tex, dim, s_j[num].name[0] ? "Delete" : "Back");
        break;
    case S_CLASS:
        sprintf(t, "< %s >", s_class[s_j[num].cls & (NCLASSES - 1)]);
        pc_late_panel(num, 0x148, -1, pc_late_color(s_j[num].color), t);
        pc_late_panel(num, 0x15A, button_x_tex, dim, "Join");
        pc_late_panel(num, 0x16C, -1, dim, "Up/Down: Color");
        break;
    case S_READY:
        pc_late_panel(num, 0x150, -1, pc_late_color(s_j[num].color), s_class[s_j[num].cls & (NCLASSES - 1)]);
        pc_late_panel(num, 0x160, -1, white, "Joining");
        break;
    }
}

/* gamemain.c: every frame of play */
void pc_late_join_frame(void) {
    int i;
    for (i = 0; i < NPLAYERS; i++) {
        if (CurWorld == WORLD_TOWER || !pc_join_waiting(i)) {
            if (s_j[i].step != S_OFF) forget(i);
            continue;
        }
        if (s_j[i].step == S_OFF) {
            memset(&s_j[i], 0, sizeof s_j[i]);
            s_j[i].step = S_LIST;
            s_j[i].file = file_step(-1, 1);   /* the first saved hero; without one, a new one */
            s_j[i].wave = game_wave;
        } else if (s_j[i].wave != game_wave) {   /* the others went on to the next level meanwhile: what was picked holds */
            int cls = s_j[i].cls, color = s_j[i].color;
            s_j[i].wave = game_wave;
            if (s_j[i].step >= S_CLASS) {
                if (stage(i)) {
                    s_j[i].cls = cls;
                    s_j[i].color = color;
                } else {
                    s_j[i].step = S_LIST;
                    s_j[i].file = file_step(-1, 1);
                }
            }
        } else if (optmenu_active == 0 && CurWorld != WORLD_SECRET && !pc_cutscene()) {   /* the panel is not seen then */
            input(i);
        }
        if (s_j[i].step == S_READY && CurWorld != WORLD_SECRET && may_enter()) {
            enter(i);
            continue;
        }
        if (s_j[i].step != S_OFF && optmenu_active == 0) draw(i);
    }
}
