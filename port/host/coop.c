/* Co-op rules (see coop.h). Game code calls in here from small PLATFORM_PC hooks. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/pmotion.h"
#include "code/game/btext.h"
#include "code/game/message.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/player.h"
#include "code/game/sfx.h"
#include "code/game/enemy.h"
#include "code/game/combat.h"
#include "code/game/atree.h"
#include "code/game/items.h"
#include "code/game/tower.h"
#include "code/game/options.h"
#include "game/gamemode.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_model.h"
#include "code/mb/vsprintf.h"
#include "coop.h"
#include "party.h"
#include "net_game.h"
#include "host.h"

#define NPLAYERS 8
#define WORLD_SECRET 12
#define WORLD_TOWER 13
#define ST_ACTIVE 1
#define ST_FALLEN 0xB

#define REVIVE_REACH 8.0f      /* world units from the marker */
#define REVIVE_SECONDS 3.0f    /* one helper; two take half as long */
#define REVIVE_HEALTH 0.3f     /* part of full health */
#define NEXT_LEVEL_HEALTH 0.5f
#define REWARD_PER_HERO 0.35f  /* Veteran Mode: experience and gold */

static struct {
    s32 down;          /* fell in wave `wave`, at pos, and can be revived there */
    s32 wave;
    f32 pos[4];
    f32 progress;      /* seconds of help so far */
    f32 next_fx;
    f32 xp_part;       /* experience and gold not yet given, less than one point or piece */
    f32 gold_part;
    s32 has_items;     /* the special items of a fallen hero: the game takes them, and only the tower gives any back */
    PlayerPowerup items[11];
    u8 items_on[11];
    s32 nitems;
} s_p[NPLAYERS];
static s32 s_party = 1;   /* heroes at the start of this level */

static s32 in_play(const Player* p) {
    return p->state == ST_ACTIVE || p->state == 4 || p->state == 5 || p->state == 8;
}

static s32 standing(const Player* p) {
    return p->state == ST_ACTIVE && p->health > 0.0f && p->node != NULL;
}

/* another hero who can still help */
static s32 has_teammate(s32 num) {
    s32 i;
    for (i = 0; i < NPLAYERS; i++) {
        if (i != num && standing(&players[i])) {
            return 1;
        }
    }
    return 0;
}

static f32 full_health(const Player* p) {
    f32 max = 100.0f * (p->level - 1) + 500.0f;
    return max > 9999.0f ? 9999.0f : max;
}

/* ---- Veteran Mode: each hero beyond the first adds to the enemies and to what they are worth ---- */

static f32 veteran(f32 per_hero) {
    if (!g_coop.veteran || s_party <= 1 || (game_mode & MODE_GROUP_GAME) == 0) {
        return 1.0f;
    }
    return 1.0f + per_hero * (s_party - 1);
}

float coop_enemy_health(void) {
    return veteran(0.35f);
}

float coop_enemy_damage(void) {
    return veteran(0.25f);
}

int coop_enemy_cap(int cap) {
    return (s32)(cap * veteran(0.25f) + 0.5f);
}

int coop_enemy_slots(int slots) {
    slots = coop_enemy_cap(slots);
    slots = slots > ENEMY_SLOTS ? ENEMY_SLOTS : slots;
    party_base_slots(slots);
    return slots;
}

int coop_spawn_wait(int ticks) {
    return (s32)(ticks / veteran(0.25f));
}

/* ---- loot and experience ---- */

void coop_net_gold(int num, int gold) {
    Player* p = &players[num];
    PlayerGiveGold(num, gold);
    p->save.stats[p->character].gold_found += gold;
    add_got_it(num, 1, gold);
}

/* `amount` of gold found by a hero: gives the others their even part and returns the finder's. What does not divide
 * is kept for each hero's next part, so nothing is lost and nobody is ahead. */
int coop_split_gold(int num, int amount) {
    s32 i, whole, mine = 0, heroes = 0;
    f32 part = amount * veteran(REWARD_PER_HERO);
    if (!g_coop.shared_loot && !(veteran(REWARD_PER_HERO) > 1.0f)) {
        return amount;
    }
    if (g_coop.shared_loot) {
        for (i = 0; i < NPLAYERS; i++) {
            heroes += i == num || in_play(&players[i]);
        }
        part /= heroes;
    }
    for (i = 0; i < NPLAYERS; i++) {
        Player* p = &players[i];
        if (i != num && !(g_coop.shared_loot && in_play(p))) {
            continue;
        }
        s_p[i].gold_part += part;
        whole = (s32)(s_p[i].gold_part + 0.001f);
        s_p[i].gold_part -= whole;
        if (i == num) {
            mine = whole;
        } else if (whole > 0 && !net_give_gold(i, whole)) {
            coop_net_gold(i, whole);
        }
    }
    return mine;
}

int coop_shares_loot(void) {
    return g_coop.shared_loot;
}

/* what AddExp multiplies this hero's experience by on this level (less once the hero has outgrown it) */
static f32 xp_scale(const Player* p) {
    f32 scale = level_data->xpmul;
    if (level_data->plevel > 0.0f && p->level > level_data->plevel) {
        scale = scale * (1.0 / (0.1 * (p->level - level_data->plevel) + 1.0));
    }
    return scale;
}

/* AddExp with whole points only, keeping the rest for the hero's next points */
static void give_xp(s32 num, f32 xp, s32 close) {
    f32 scale = xp_scale(&players[num]);
    s32 points, whole;
    if (net_give_xp(num, xp)) {
        return;   /* online: its own PC gives it */
    }
    s_p[num].xp_part += xp;
    points = (s32)(s_p[num].xp_part * scale + 0.001f);
    if (points <= 0 || scale <= 0.0f) {
        return;
    }
    whole = (s32)(points / scale);
    while ((s32)((f32)whole * scale) < points) {
        whole++;
    }
    s_p[num].xp_part -= whole;
    AddExp(num, whole, close);
}

void coop_net_xp(int num, float xp) {
    give_xp(num, xp, -1);
}

/* takes the place of AddExp for fights; split: these points may be split (a kill, or damage to a big monster, whose
 * points come with the damage). `close` as in AddExp. */
void coop_add_xp(int num, int xp, int close, int split) {
    Player* p = &players[num];
    s32 i, heroes = 0;
    f32 part = xp * veteran(REWARD_PER_HERO);
    if (net_remote(num)) {
        return;   /* online: its own PC counts what this hero earns */
    }
    split = split && g_coop.shared_xp;
    if (xp <= 0 || (!split && !(part > xp))) {
        AddExp(num, xp, close);
        return;
    }
    if (close == 1 && p->attack_type < 11) {   /* the power meter fills as in the original game */
        p->power_target += 0.025f * (s32)(xp * xp_scale(p));
        if (p->power_target > 100.0f) {
            p->power_target = 100.0f;
        }
    }
    if (!split) {
        give_xp(num, part, close < 0 ? close : 0);
        return;
    }
    for (i = 0; i < NPLAYERS; i++) {
        heroes += i == num || standing(&players[i]);
    }
    for (i = 0; i < NPLAYERS; i++) {
        if (i == num || standing(&players[i])) {
            net_awards(1);
            give_xp(i, part / heroes, -1);
            net_awards(0);
        }
    }
}

/* ---- falling and coming back ---- */

/* somebody came out of the last level alive (a wiped out party goes the original way) */
static s32 has_any_survivor(void) {
    s32 i;
    if (net_progress() != NULL) {
        return 1;   /* online the others are not here yet; when all of them fell the party is in the tower */
    }
    for (i = 0; i < NPLAYERS; i++) {
        if ((active_players & (1 << i)) && players[i].state != ST_FALLEN && players[i].health > 0.0f) {
            return 1;
        }
    }
    return 0;
}

static void give_items_back(s32 num) {
    Player* p = &players[num];
    if (!s_p[num].has_items || net_remote(num)) {
        return;
    }
    s_p[num].has_items = 0;
    memcpy(p->powerup, s_p[num].items, sizeof s_p[num].items);
    memcpy(p->powerup_state, s_p[num].items_on, sizeof s_p[num].items_on);
    p->npowerups = s_p[num].nitems;
}

void coop_player_killed(int num) {
    Player* p = &players[num];
    s_p[num].down = 0;
    s_p[num].has_items = 0;
    if (!g_coop.revive || CurWorld == WORLD_TOWER || CurWorld == WORLD_SECRET || p->node == NULL) {
        return;
    }
    s_p[num].down = 1;
    s_p[num].wave = game_wave;
    s_p[num].pos[0] = p->pos[0];
    s_p[num].pos[1] = p->pos[1];
    s_p[num].pos[2] = p->pos[2];
    s_p[num].progress = 0.0f;
    s_p[num].next_fx = 0.0f;
    s_p[num].has_items = 1;
    memcpy(s_p[num].items, p->powerup, sizeof s_p[num].items);
    memcpy(s_p[num].items_on, p->powerup_state, sizeof s_p[num].items_on);
    s_p[num].nitems = p->npowerups;
    host_log("coop: player %d fell, can be revived\n", num + 1);
}

static s32 can_be_revived(s32 num) {
    return g_coop.revive && s_p[num].down && s_p[num].wave == game_wave && players[num].state == ST_FALLEN;
}

int coop_fallen_text(int num, const char** line) {
    if (!can_be_revived(num) || !has_teammate(num)) {
        return 0;
    }
    *line = s_p[num].progress > 0.0f ? "Reviving" : "Fallen";
    return 1;
}

/* text by a place in the world, kept on the screen; font 7 is the names' (capitals only), 1 the small one */
static void put_text(f32* pos, s32 dy, s32 font, f32 scale, char* text) {
    f32 screen[4];
    f32 at[4];
    s32 y;
    f32 low;
    at[0] = pos[0];
    at[1] = pos[1];
    at[2] = pos[2];
    at[3] = 1.0f;
    MBWorldToScreen(screen, at);
    low = 290.0f - (gfx_panel_scale() > 1.0f ? 64.0f * (gfx_panel_scale() - 1.0f) : 0.0f);   /* above the status panels, which UI Scale makes taller */
    y = screen[1] < 24.0f ? 24 : screen[1] > low ? (s32)low : (s32)screen[1];
    pc_draw_label(screen[0] < -4000.0f ? -4000 : screen[0] > 4000.0f ? 4000 : (s32)screen[0], y + dy, font, 0xFFFFFF, scale, text, 1);
}

static void hero_name(const Player* p, char* out) {
    s32 j;
    for (j = 0; j < 6; j++) {
        out[j] = p->save.name[j] == '_' ? ' ' : p->save.name[j];
    }
    out[6] = 0;
}

static void revive_frame(s32 num) {
    Player* p = &players[num];
    s32 i, helpers = 0;
    char text[40];
    if (!can_be_revived(num) || !has_teammate(num)) {
        return;
    }
    for (i = 0; i < NPLAYERS; i++) {
        Player* q = &players[i];
        f32 dx = q->pos[0] - s_p[num].pos[0], dy = q->pos[1] - s_p[num].pos[1], dz = q->pos[2] - s_p[num].pos[2];
        if (i != num && standing(q) && dx * dx + dz * dz < REVIVE_REACH * REVIVE_REACH && dy < 6.0f && dy > -6.0f) {
            helpers++;
        }
    }
    s_p[num].progress += helpers > 0 ? helpers * SPF : -0.5f * SPF;
    if (s_p[num].progress < 0.0f) {
        s_p[num].progress = 0.0f;
    }
    if (Time >= s_p[num].next_fx || s_p[num].next_fx > Time + 5.0f) {
        StartGemFX(s_p[num].pos, 1);
        s_p[num].next_fx = Time + (helpers > 0 ? 0.5f : 1.5f);
    }
    if (s_p[num].progress >= REVIVE_SECONDS && MBBackgroundLoading() == 0 && !net_remote(num)) {
        s_p[num].down = 0;
        p->motion_state = 0;
        give_items_back(num);
        p->health = REVIVE_HEALTH * full_health(p);
        activate_player(num);   /* as a hero who joins: beside a teammate, unseen by enemies for five seconds */
        p->health = REVIVE_HEALTH * full_health(p);
        setup_player_display(num);
        StartGemFX(p->pos, 1);
        host_log("coop: player %d revived, health %d\n", num + 1, (int)p->health);
        return;
    }
    hero_name(p, text);
    put_text(s_p[num].pos, -14, 7, 0.5f, text);
    if (helpers > 0) {
        s32 pct = (s32)(100.0f * s_p[num].progress / REVIVE_SECONDS);
        sprintf(text, "Reviving %d", pct > 99 ? 99 : pct);
    } else {
        sprintf(text, "Stand Here To Revive");
    }
    put_text(s_p[num].pos, 2, 1, 1.0f, text);
}

void coop_level_start(int reload) {
    s32 i;
    party_reset();
    if (reload) {
        return;   /* back from a secret level: the same level goes on */
    }
    if (g_coop.revive && CurWorld != WORLD_TOWER && CurWorld != WORLD_SECRET && has_any_survivor()) {
        for (i = 0; i < NPLAYERS; i++) {
            Player* p = &players[i];
            if (p->state == ST_FALLEN && (active_players & (1 << i))) {
                p->state = ST_ACTIVE;
                p->motion_state = 0;
                give_items_back(i);
                p->health = NEXT_LEVEL_HEALTH * full_health(p);
                host_log("coop: player %d is back for the next level\n", i + 1);
            }
        }
    }
    s_party = 0;
    for (i = 0; i < NPLAYERS; i++) {
        s_p[i].down = 0;
        s_p[i].has_items = 0;
        if ((active_players & (1 << i)) && players[i].state != ST_FALLEN) {
            s_party++;
        }
    }
    s_party = net_party(s_party);
    if (g_host.headless && g_coop_test_party > 0) {
        s_party = g_coop_test_party;
    }
    if (g_coop.veteran) {
        host_log("coop: %d heroes, enemy health x%d%% damage x%d%% cap x%d%% rewards x%d%%\n", (int)s_party,
                 (int)(100.0f * coop_enemy_health()), (int)(100.0f * coop_enemy_damage()), coop_enemy_cap(100),
                 (int)(100.0f * veteran(REWARD_PER_HERO)));
    }
}

/* ---- headless tests (coop.h) ---- */

static s32 test_due(int* at) {
    if (*at <= 0 || host_frame_number() < *at) {
        return 0;
    }
    *at = 0;
    return 1;
}

extern s32 MBNumNodes, sort_object_count, AnimDataNum;
static void test_frame(void) {
    static s32 last;
    s32 i;
    if (host_frame_number() >= last + 30) {
        s32 active = 0, best = -1, awake = 0;
        last = host_frame_number();
        for (i = 0; i < NumEnemies; i++) {
            active += enemies[i].state != 0;
            awake += enemies[i].state != 0 && enemies[i].visactive != 0;
            if (enemies[i].state == 1 && best < 0) {
                best = i;
            }
        }
        if (best >= 0) {
            host_log("coop test: enemy %d type %d health %d hits for %d\n", (int)best, (int)enemies[best].type,
                     (int)enemies[best].health, (int)enemies[best].atts.fight);
        }
        host_log("coop test: frame %d enemies %d (%d awake) of %d, tree nodes %d, scene nodes %d, sorted %d\n", host_frame_number(),
                 (int)active, (int)awake, (int)NumEnemies, (int)AnimDataNum, (int)MBNumNodes, (int)sort_object_count);
        for (i = 0; i < NPLAYERS; i++) {
            Player* p = &players[i];
            if (p->state != 0) {
                if (g_coop_test_god && !net_remote(i) && p->state == ST_ACTIVE) {
                    p->health = 500.0f;
                }
                host_log("coop test: frame %d wave %03X P%d%s out %.2f state %d health %d gold %d keys %d exp %d at %.1f %.1f %.1f\n",
                         host_frame_number(), (int)game_wave, i + 1, party_apart(i) ? " apart" : "", party_out(i), (int)p->state, (int)p->health, (int)p->gold,
                         (int)p->keys, (int)p->exp, p->pos[0], p->pos[1], p->pos[2]);
            }
        }
    }
    if (g_coop_test_kill == 1) {   /* TestKill=1: 2 s after a hero left, everyone in the main group falls */
        static s32 frames;
        s32 n = 0;
        for (i = 0; i < NPLAYERS; i++) {
            n += party_apart(i) != 0;
        }
        frames = n != 0 ? frames + 1 : 0;
        for (i = 0; i < NPLAYERS && frames == 60; i++) {
            if (!party_apart(i) && players[i].state == ST_ACTIVE && !net_remote(i)) {
                host_log("coop test: hero %d falls\n", (int)i + 1);
                damage_player(i, 99999.0f, 0, 0, NULL);
            }
        }
    } else if (test_due(&g_coop_test_kill) && players[1].state == ST_ACTIVE) {
        damage_player(1, 99999.0f, 0, 0, NULL);
    }
    if (test_due(&g_coop_test_loot)) {
        static char* const names[3] = {"TREAS_GOLD", "KEY", "APPLE"};
        static const s32 kinds[3] = {1, 2, 3}, values[3] = {25, 2, 50};
        for (i = 0; i < NPLAYERS; i++) {
            players[i].health *= 0.5f;
        }
        for (i = 0; i < 3; i++) {
            Item* item = AddItem(1, kinds[i], names[i], players[0].mat);
            host_log("coop test: %s %s\n", names[i], item != NULL ? "placed" : "not placed");
            if (item != NULL) {
                item->data.powerup.value = values[i];
                GrabPowerup(&players[0], item);
            }
        }
        for (i = 0; i < NumEnemies; i++) {
            if (enemies[i].state == 1 && enemies[i].objgrp.node != NULL) {
                host_log("coop test: enemy %d health %d struck down\n", (int)i, (int)enemies[i].health);
                PlayerDamagedEnemy(&players[0], &enemies[i], 1,
                                   damage_enemy(&enemies[i], 9999.0f, 0, 0, NULL, NULL, 0), 0);
                break;
            }
        }
    }
    if (test_due(&g_coop_test_go)) {
        skip_wave = 0x10000 + g_coop_test_wave;
    }
    if (test_due(&g_coop_test_find)) {
        PlayerGiveCrystal(-1, 2);
        PlayerGiveGargItem(-1, 0);
        for (i = 0; i < NPLAYERS; i++) {
            PlayerGiveRune(i, 4);
            PlayerGiveShard(i, 5);
        }
        PlayerGiveLegendItem(-1, 3);
    }
    if (g_coop_test_prompts) {
        DrawTextScaled(120, 80, 6, 0xFFFFFF, 1.0f, "A *X B *T X *O Y *S");
    }
    if (test_due(&g_coop_test_scroll)) {
        s32 ScrollMessageBox(s32 pmask, s32 msg, s32 idx, s32 sound);
        s32 FindScrollMessage(s32 a, char* name);
        host_log("coop test: scroll, frame %d\n", host_frame_number());
        ScrollMessageBox(-1, FindScrollMessage(0, "AllCoins"), 0, -1);
        host_log("coop test: scroll closed, frame %d\n", host_frame_number());
    }
    if (test_due(&g_coop_test_quit)) {
        quit_game = 1;
    }
    if (test_due(&g_coop_test_next)) {
        skip_wave = 1;
    }
}

void coop_frame(void) {
    s32 i;
    if (game_mode != MG_PLAY || start_of_stage != 0 || end_of_stage != 0 || cam_wait != 0) {
        return;
    }
    if (g_host.headless && g_host.coop[0]) {
        test_frame();
    }
    for (i = 0; i < NPLAYERS; i++) {
        revive_frame(i);
    }
}
