/* Spectating (see spectate.h). The hero is out of the level like one who fell (state 0xB), but keeps health, keys, potions
 * and items, and comes back with them. Nothing in the level waits for them or counts them: exits, switches for the whole
 * party, enemies. Online the others only see that the hero is not there, which every version since beta3 understands.
 * So that it is no way out of a fight: not against a boss, a wait before coming back and before going again, and no healing.
 * When nobody is left to watch, the hero comes back at once: the level is lost only when everybody has fallen. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/player.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#include "code/game/mathfunc.h"
#include "code/game/message.h"
#include "code/game/options.h"
#include "code/game/sounds.h"
#include "code/game/audio.h"
#include "code/game/boss.h"
#include "code/game/newcam.h"
#include "code/game/bosscam.h"
#include "code/mb/mb_model.h"
#include "game/gamemode.h"
#include "coop.h"
#include "net_game.h"
#include "spectate.h"
#include "host.h"
#include <stdio.h>
#include <string.h>

#define NPLAYERS 8
#define OUT 0xB              /* Player.state: as a fallen hero */
#define P_LEFT 0x10000003    /* controls.c: D-pad and stick */
#define P_RIGHT 0x2000000C
#define P_A 0x02000000

#define BACK_WAIT 10.0       /* seconds until they can come back */
#define AGAIN_WAIT 30.0      /* ... and from then until they can go again */
#define FIRM_WAIT 5.0        /* for a teammate on firm ground this long, then beside one on a lift */
#define ALONE_WAIT 1.0       /* nobody to watch for this long: a slow line can lose sight of a hero for a moment */
#define HOLD_WAIT 6.0        /* the others fell: the level waits this long for a player of another PC who watches */

s32 pc_draw_prompt(f32 scale, s32 y, s32 step, s32 glow, const char* text);   /* btext.c */

static struct {
    int out, wave;
    int ask;                 /* chosen in the menu */
    int back;                /* comes back as soon as there is a place */
    double since, back_since, again;
    f32 pos[3];              /* where they stood */
    PlayerPowerup items[11];
    u8 items_on[11];
    s32 nitems, keys;
} s_p[NPLAYERS];
static int s_watch = -1;     /* one camera, so one for all who watch on this PC */
static double s_alone;       /* nobody to watch since */
static double s_hold;
static f32 s_seen[3];        /* the last firm ground under the one who was watched */
static int s_seen_wave = -1;

int pc_spectating(int num) { return s_p[num].out; }

static int teammate(int i) {
    const Player* p = &players[i];
    return (p->state == 1 || p->state == 4) && p->node != NULL && p->health > 0.0f;
}
static int teammates(int but) {
    int i, n = 0;
    for (i = 0; i < NPLAYERS; i++) n += i != but && teammate(i);
    return n;
}
static int own_in_play(void) {
    int i;
    for (i = 0; i < NPLAYERS; i++)
        if (!net_remote(i) && (players[i].state == 1 || players[i].state == 4 || players[i].state == 8)) return 1;
    return 0;
}

int pc_spectate_offered(void) {
    int i, n = 0;
    if (game_mode != MG_PLAY || CurWorld == 12 || CurWorld == 13) return 0;
    for (i = 0; i < NPLAYERS; i++) n += players[i].state != 0;
    return net_on() || n > 1;
}

/* ordinary play in an ordinary level, which nobody is leaving */
static int calm(void) {
    return game_mode == MG_PLAY && CurWorld != 12 && CurWorld != 13 && start_of_stage == 0 && end_of_stage == 0 && cam_wait == 0 &&
           trig_cam_active == 0 && skip_wave == 0 && quit_level == 0 && ExitState < 10;
}
static int can_go(int num) {
    const Player* p = &players[num];
    return calm() && BossType < 0 && !net_remote(num) && !s_p[num].out && p->state == 1 && p->node != NULL && p->health > 0.0f &&
           p->quest_state == 0 && p->grab_partner == NULL && p->trans_count <= 0 && !(p->hud_flags & 0x20) &&
           host_seconds() >= s_p[num].again && teammates(num) > 0;
}

int pc_spectate_menu(int num) {
    if (num < 0 || num >= NPLAYERS) return 0;
    if (s_p[num].out) return host_seconds() - s_p[num].since < BACK_WAIT ? 3 : 2;
    return can_go(num);
}
void pc_spectate_ask(int num) {
    if (num >= 0 && num < NPLAYERS) s_p[num].ask = 1;
}

static void watch(int num) {
    if (num < 0 || num == s_watch) return;
    s_watch = num;
    if (own_in_play()) return;
    party_look_at(num);
    host_log("spectate: watching hero %d\n", num + 1);
}
static void watch_next(int by) {
    int i, k = s_watch < 0 ? 0 : s_watch;
    for (i = 0; i < NPLAYERS; i++) {
        k = (k + by + NPLAYERS) % NPLAYERS;
        if (teammate(k)) break;
    }
    if (i < NPLAYERS && k != s_watch) {
        AudioCursorH();
        watch(k);
    }
}
static int nearest(const f32* at) {
    int i, best = -1;
    f32 d, min = 0.0f;
    for (i = 0; i < NPLAYERS; i++) {
        const f32* b = players[i].pos;
        if (!teammate(i)) continue;
        d = (at[0] - b[0]) * (at[0] - b[0]) + (at[1] - b[1]) * (at[1] - b[1]) + (at[2] - b[2]) * (at[2] - b[2]);
        if (best < 0 || d < min) {
            best = i;
            min = d;
        }
    }
    return best;
}

int pc_spectate_focus(void) {
    if (game_mode != MG_PLAY || BossType >= 0 || s_watch < 0 || !teammate(s_watch) || own_in_play()) return -1;
    return s_watch;
}

static void go(int num) {
    Player* p = &players[num];
    memcpy(s_p[num].pos, p->pos, 12);
    memcpy(s_p[num].items, p->powerup, sizeof s_p[num].items);
    memcpy(s_p[num].items_on, p->powerup_state, sizeof s_p[num].items_on);
    s_p[num].nitems = p->npowerups;
    s_p[num].keys = p->keys;
    s_p[num].out = 1;
    s_p[num].back = 0;
    s_p[num].wave = game_wave;
    s_p[num].since = host_seconds();
    AudioTransport(p->pos);
    host_log("spectate: hero %d leaves the level at %.1f %.1f %.1f, health %d, keys %d, items %d\n", num + 1, p->pos[0], p->pos[1],
             p->pos[2], (int)p->health, (int)p->keys, (int)p->npowerups);
    pc_player_stow(num);
}

static void give_back(int num) {
    Player* p = &players[num];
    memcpy(p->powerup, s_p[num].items, sizeof s_p[num].items);
    memcpy(p->powerup_state, s_p[num].items_on, sizeof s_p[num].items_on);
    p->npowerups = s_p[num].nitems;
    p->keys = s_p[num].keys;
    s_p[num].out = s_p[num].back = 0;
}

static void come_back(int num, int beside) {
    Player* p = &players[num];
    f32 health = p->health;
    give_back(num);
    p->motion_state = 0;
    activate_player(num);   /* as a hero who joins: unseen by enemies for five seconds */
    p->health = health;
    if (beside >= 0) {
        if (!pc_place_with(num, beside)) {
            f32 at[3];
            memcpy(at, players[beside].pos, 12);
            pc_place_beside(num, beside, at);
        }
    } else {
        memcpy(p->pos, s_seen_wave == game_wave ? s_seen : s_p[num].pos, 12);
        p->floor_base = p->pos[1];
    }
    memcpy(p->prev_pos, p->pos, 12);
    p->fall_time = 0.0f;
    p->fall_frames = 0;
    p->idle_timer = 0;
    UpdatePlayerWorldMat(p, 1);
    setup_player_display(num);
    AudioTransport(p->pos);
    s_p[num].again = host_seconds() + AGAIN_WAIT;
    if (!net_on() && teammates(num) > 0) {
        /* one screen: Party Cameras give a hero who is far from the others a window */
    } else {
        party_look_at(num);
    }
    host_log("spectate: hero %d is back beside %d at %.1f %.1f %.1f, health %d, keys %d, items %d\n", num + 1, beside + 1, p->pos[0],
             p->pos[1], p->pos[2], (int)p->health, (int)p->keys, (int)p->npowerups);
}

/* who the hero comes back to: on firm ground if there is anybody, -1 wait */
static int can_join(int i, int any) {
    return teammate(i) && !(players[i].hud_flags & 0x20) && players[i].trans_count <= 0 && (any || pc_on_firm_ground(i));
}
/* The one who is watched; somebody else only when that one still can't be joined after the wait */
static int beside_whom(int any) {
    int i, n = 0, can[NPLAYERS];
    if (s_watch >= 0 && teammate(s_watch) && (!any || can_join(s_watch, any))) return can_join(s_watch, any) ? s_watch : -1;
    for (i = 0; i < NPLAYERS; i++)
        if (can_join(i, any)) can[n++] = i;
    return n == 0 ? -1 : can[(unsigned)(host_seconds() * 1000.0) % n];
}

static void name_of(int num, char* out) {
    int k, n = 6;
    const char* name = net_remote(num) ? net_hero_name(num) : (const char*)players[num].save.name;
    for (k = 0; k < 6 && name[k]; k++) out[k] = name[k] == '_' ? ' ' : name[k];
    for (n = k; n > 0 && out[n - 1] == ' '; n--) ;
    out[n] = 0;
}

int pc_spectate_text(int num, const char* P32* name, const char* P32* play) {
    static char a[NPLAYERS][16], b[NPLAYERS][16];
    double left = BACK_WAIT - (host_seconds() - s_p[num].since);
    char who[8];
    if (!s_p[num].out) return 0;
    strcpy(a[num], "Watching");
    if (s_watch >= 0 && teammate(s_watch) && !own_in_play()) {
        name_of(s_watch, who);
        snprintf(a[num], sizeof a[num], teammates(-1) > 1 ? "< %s >" : "%s", who);
    }
    if (s_p[num].back) strcpy(b[num], "Returning");
    else if (left > 0.0) snprintf(b[num], sizeof b[num], "Play in %d", (int)left + 1);
    else strcpy(b[num], "Play");
    *name = a[num];
    *play = b[num];
    return 1;
}

void pc_spectate_frame(void) {
    double now = host_seconds();
    int i, out = 0, fallen = 0, n = teammates(-1);
    if (g_host.headless && g_coop_test_watch) {
        static int frames, wave;
        if (wave != game_wave) frames = 0;
        wave = game_wave;
        if (calm() && ++frames >= g_coop_test_watch && can_go(net_first_slot())) s_p[net_first_slot()].ask = 1;
        if (frames > 0 && frames % 120 == 0)
            host_log("spectate test: focus %d, camera at %.1f %.1f %.1f, %d to watch\n", pc_spectate_focus() + 1, StdCam ? StdCam->attn.x : 0.0f,
                     StdCam ? StdCam->attn.y : 0.0f, StdCam ? StdCam->attn.z : 0.0f, n);
    }
    for (i = 0; i < NPLAYERS; i++) {
        if (s_p[i].out && (s_p[i].wave != game_wave || players[i].state != OUT)) s_p[i].out = s_p[i].back = 0;   /* they left the game, or this is another level */
        if (s_p[i].again > now + AGAIN_WAIT) s_p[i].again = 0.0;
        if (s_p[i].ask && optmenu_active == 0) {
            s_p[i].ask = 0;
            if (s_p[i].out) {
                if (now - s_p[i].since >= BACK_WAIT) {
                    s_p[i].back = 1;
                    s_p[i].back_since = now;
                }
            } else if (can_go(i)) {
                go(i);
                n = teammates(-1);
            } else AudioBuzzer();
        }
        out += s_p[i].out;
        fallen += !net_remote(i) && (active_players & (1 << i)) && players[i].state == OUT;
    }
    if (fallen == 0 || !calm()) {   /* a fallen player online watches the same way, but only a teammate brings them back */
        if (fallen == 0) s_watch = -1;
        s_alone = 0.0;
        return;
    }
    if (n > 0) {
        s_alone = 0.0;
        if (s_watch < 0 || !teammate(s_watch)) {
            for (i = 0; i < NPLAYERS && !s_p[i].out; i++) ;
            s_watch = -1;
            watch(nearest(s_seen_wave == game_wave ? s_seen : i < NPLAYERS ? s_p[i].pos : &StdCam->attn.x));
        }
        if (s_watch >= 0 && pc_on_firm_ground(s_watch)) {
            memcpy(s_seen, players[s_watch].pos, 12);
            s_seen_wave = game_wave;
        }
    } else if (s_alone == 0.0) {
        s_alone = now;
    }
    for (i = 0; i < NPLAYERS; i++) {
        u32 e = PlayerControl[i].edges;
        if (net_remote(i) || players[i].state != OUT || !(active_players & (1 << i))) continue;
        if (optmenu_active == 0 && n > 0 && BossType < 0 && !own_in_play() && (e & (P_LEFT | P_RIGHT))) watch_next((e & P_RIGHT) ? 1 : -1);
        if (!s_p[i].out) continue;
        if (optmenu_active == 0 && !s_p[i].back && (e & P_A)) {
            if (now - s_p[i].since >= BACK_WAIT) {
                AudioCursorSelect();
                s_p[i].back = 1;
                s_p[i].back_since = now;
            } else AudioBuzzer();
        }
        if (MBBackgroundLoading() != 0) continue;
        if (n == 0) {
            if (now - s_alone >= ALONE_WAIT) {
                come_back(i, -1);
                n = teammates(-1);
            }
        } else if (s_p[i].back) {
            int who = beside_whom(now - s_p[i].back_since > FIRM_WAIT);
            if (who >= 0) come_back(i, who);
        }
    }
    if (optmenu_active == 0 && !pc_cutscene() && pc_spectate_focus() >= 0) {
        char who[8], text[64];
        name_of(s_watch, who);
        snprintf(text, sizeof text, "Watching %s", who);
        pc_draw_prompt(0.55f, 62, 20, 1, text);
        if (n > 1) pc_draw_prompt(0.45f, 82, 20, 0, "Left or right: another player");
    }
}

/* The level is over when nobody is left in it. For whoever watches, that is so once the others took the exit or it was given
 * up; when they all fell, the watching hero comes back instead (pc_spectate_frame), here or on another PC */
int pc_spectate_ends(int over) {
    int i, out = 0, left = 0, dest = -1;
    double now = host_seconds();
    if (game_mode != MG_PLAY || !over) {
        s_hold = 0.0;
        return over;
    }
    for (i = 0; i < NPLAYERS; i++) {
        out |= s_p[i].out && players[i].state == OUT;
        if (players[i].state == 5) {
            left = 1;
            dest = players[i].exit_dest;
        }
    }
    if (quit_level) {   /* gamemain.c has taken everybody out: they get back what they had before the level */
        for (i = 0; i < NPLAYERS; i++) s_p[i].out = s_p[i].back = 0;
        return over;
    }
    if (!left && skip_wave == 0 && !net_level_won() && (out || net_watchers())) {
        if (s_hold == 0.0) {
            s_hold = now;
            host_log("spectate: everybody else is gone, the level waits for who watches\n");
        }
        if (out || now - s_hold < HOLD_WAIT) return 0;
    }
    s_hold = 0.0;
    for (i = 0; i < NPLAYERS; i++) {
        if (!s_p[i].out || players[i].state != OUT) continue;
        give_back(i);
        players[i].state = 5;   /* along with the others, as they are */
        players[i].exit_dest = dest >= 0 ? dest : net_on() ? net_target() : players[i].exit_dest;
        host_log("spectate: hero %d goes along to %03X\n", i + 1, (int)players[i].exit_dest);
    }
    return over;
}
