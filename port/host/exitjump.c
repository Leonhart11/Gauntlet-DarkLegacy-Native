/* A hero who stands on a level's exit waits there for the rest of the party. Each of the others on this PC is shown a prompt
 * then, and Close Items (D-pad down), which does nothing while the item bar is closed, takes them to that exit. In the control
 * styles every other button has a job of its own. Nothing opens this way that wasn't open: one of the party walked there, and
 * the level still ends only once everybody stands on the exit. Not in boss fights, secret levels and the tower. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/player.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#include "code/game/message.h"
#include "code/game/options.h"
#include "code/game/sounds.h"
#include "code/game/boss.h"
#include "code/game/tower.h"
#include "code/game/bosscam.h"
#include "code/mb/vsprintf.h"
#include "game/gamemode.h"
#include "net_game.h"
#include "coop.h"
#include "host.h"
#include <string.h>

#define NPLAYERS 8
#define P_DOWN 0x80000000   /* controls.c: the D-pad's own bit; the stick has others */
#define NEAR_EXIT 9.0f      /* who is this close walks */
#define STAYS 1.5f          /* seconds the prompt outlasts a hero who shifts about on the exit */

int pc_hero_pad(int num);                                         /* controls.c */
int pc_items_open(int num);                                      /* player.c */
void pc_pad_close_items_name(int port, char* out, int size);     /* pad.c */
s32 pc_draw_prompt(f32 scale, s32 y, s32 step, s32 glow, const char* text);   /* btext.c */

static int s_leader = -1;
static int s_offered;   /* bit n: hero n + 1 was asked in the last frame */
int pc_exit_offered(int num) { return s_offered >> num & 1; }   /* itembar.c: D-pad down is theirs then */
static f32 s_left, s_at[3];

static int allowed(void) {
    return start_of_stage == 0 && end_of_stage == 0 && cam_wait == 0 && trig_cam_active == 0 && skip_wave == 0 && quit_level == 0 &&
           BossType < 0 && CurWorld != 12 && CurWorld != 13 && SumnerActive() == 0 && (paused | help) == 0;
}

static f32 flat_dist2(const f32* a, const f32* b) {
    return (a[0] - b[0]) * (a[0] - b[0]) + (a[2] - b[2]) * (a[2] - b[2]);
}

static void name_of(const Player* p, char* out) {
    int k, n = 6;
    for (k = 0; k < 6; k++) out[k] = p->save.name[k] == '_' ? ' ' : p->save.name[k];
    while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == 0)) n--;
    out[n] = 0;
}

/* the hero waiting on an exit, and where */
static void find_leader(void) {
    int i;
    for (i = 0; i < NPLAYERS; i++) {
        Player* p = &players[i];
        Item* o = p->special_collision_item;
        if (p->state != 4 || o == NULL || o->info == NULL || o->info->type != 9 || o->info->info.subtype == 0x32) continue;
        s_leader = i;
        s_left = STAYS;
        memcpy(s_at, p->pos, 12);
        return;
    }
    s_left -= SPF;
    if (s_left <= 0.0f || players[s_leader < 0 ? 0 : s_leader].state != 1) s_leader = -1;
}

static void go(int num) {
    Player* p = &players[num];
    AudioTransport(p->pos);
    pc_place_beside(num, s_leader, s_at);
    p->prev_pos[0] = p->pos[0];
    p->prev_pos[1] = p->pos[1];
    p->prev_pos[2] = p->pos[2];
    p->idle_timer = 0;
    p->fall_time = 0.0f;
    p->fall_frames = 0;
    UpdatePlayerWorldMat(p, 1);
    AudioTransport(p->pos);
    host_log("exit: hero %d goes to hero %d at %.1f %.1f %.1f\n", num + 1, s_leader + 1, p->pos[0], p->pos[1], p->pos[2]);
}

/* gamemain.c: every frame of play */
void pc_exit_jump_frame(void) {
    char text[128], key[48], who[8], name[8];
    int who_can[NPLAYERS], n = 0, i, y;
    s_offered = 0;
    if (!allowed()) {
        s_leader = -1;
        return;
    }
    find_leader();
    if (s_leader < 0) return;
    for (i = 0; i < NPLAYERS; i++) {
        Player* p = &players[i];
        if (p->state != 1 || i == s_leader || net_remote(i) || p->trans_count > 0 || p->quest_state != 0 ||
            flat_dist2(p->pos, s_at) < NEAR_EXIT * NEAR_EXIT) continue;
        who_can[n++] = i;
    }
    if (n == 0 || optmenu_active != 0) return;
    name_of(&players[s_leader], who);
    y = 62;   /* above the heroes: the small views of heroes on their own are below */
    sprintf(text, "%s is at the exit", who);
    pc_draw_prompt(0.55f, y, 20, 1, text);
    for (i = 0; i < n; i++) {
        int num = who_can[i];
        s_offered |= 1 << num;
        pc_pad_close_items_name(pc_hero_pad(num), key, sizeof key);
        if (n == 1) {
            sprintf(text, "Press %s to go there", key);
        } else {
            name_of(&players[num], name);
            sprintf(text, "%s: press %s to go there", name, key);
        }
        pc_draw_prompt(0.5f, y + 20 * (i + 1), 20, 1, text);
        if ((PlayerControl[num].edges & P_DOWN) && !pc_items_open(num)) go(num);
    }
}
