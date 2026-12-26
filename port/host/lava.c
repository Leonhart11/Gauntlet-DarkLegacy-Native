/* The dragon's level (205): balls of lava rise out of the volcano's lava on both sides of the arena, in volleys, slowly at
 * first, then dive faster and faster at random places on the field. A ring glows on the floor where one comes down for as long as it flies, so everybody can step aside.
 * The more heroes stand, the more balls a volley has and the sooner the next one follows (1 to 8 heroes); the damage
 * grows with the level and Veteran Mode like that of the dragon's own attacks.
 * Online the host throws them and tells the others from where to where; each PC then hurts its own heroes only (sfx.c, net_damage_player). */
#include "common.h"
#include "code/game/boss.h"
#include "code/game/clock.h"
#include "code/game/critter.h"
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#include "code/game/player.h"
#include "code/game/sfx.h"
#include "code/game/sounds.h"
#include "code/game/world.h"
#include "code/game/worldcol.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_objects.h"
#include "game/leveldata.h"
#include "coop.h"
#include "host.h"
#include "lava.h"
#include "net_game.h"

#define DRAGON 34
#define BALLS 32             /* in the air at once */
#define FIRST_WAIT 4.0f      /* seconds from the start of the fight to the first volley */
#define SLOW 0.22f           /* speed at the start of the way, 1 = the whole way's mean; it ends at 3 - 2 * SLOW */
#define BALL_SIZE 2.6f       /* when it is up; it leaves the lava at half of that */
#define DAMAGE 45.0f         /* at the middle, less towards the edge; times the level's (the dragon's own: 35 to 70) */
#define RADIUS 7.0f
#define RING_SIZE 0.45f      /* 1 = 12 units to each side */
#define ROOM 4.0f            /* free floor around a landing place; also as far from the rocks */
#define APART 6.0f           /* between two landing places */

/* where the balls leave the lava, from the dragon's place: a corner and a size. To the left of the arena the lava is
 * behind a ridge, so there they start just behind its top; to the right lies the open lake */
static const f32 VENTS[2][2][3] = {{{38.0f, 8.0f, -14.0f}, {8.0f, 0.0f, 22.0f}}, {{-66.0f, -30.0f, -36.0f}, {13.0f, 0.0f, 30.0f}}};

#define STEPS 24
typedef struct { int ball, ring; s16 ball_id, ring_id; f32 from[3], to[3], at, flight, way[STEPS + 1]; int used; } Ball;
static Ball s_ball[BALLS];
static int s_ready, s_left;
static s32 s_fx_ball, s_fx_blast, s_fx_puff, s_ring_model, s_ring_tex, s_blast_sound;
static f32 s_next, s_last_throw;

s32 pc_critter_effect(Critter* critter, const char* name, s32* sound);          /* critter.c */
void pc_critter_trail(Critter* critter, const char* name, s32 effect);
extern s32 help;
extern f32 Random(f32 range);
extern s32 ShakeCamera(s32 type, s32 delay, s32 time, s32 pri, f32 val);

static int alive(int fx, s16 id) { return fx >= 0 && Effects[fx].id == id && Effects[fx].node != NULL; }

static int standing(void) {
    int i, n = 0;
    if (g_host.headless && g_coop_test_party > 0) return g_coop_test_party;
    for (i = 0; i < MAX_PLAYERS; i++) n += players[i].state == 1;
    return n;
}

static f32 flat2(const f32* a, const f32* b) { return (a[0] - b[0]) * (a[0] - b[0]) + (a[2] - b[2]) * (a[2] - b[2]); }

static int floor_at(f32 x, f32 z, f32* y) {
    worldcol col;
    f32 p[3];
    p[0] = x;
    p[1] = BossStartPos[1] + 2.0f;
    p[2] = z;
    if (FloorCollide(p, &col, 1, 2, 0.1f, 4.0f, -12.0f) == NULL) return 0;
    *y = col.mat[3][1];
    return 1;
}

/* a random place on the field, in front of the dragon, not at the edge, on a rock or beside another ball's */
static int landing_place(f32* to) {
    int tries, i, ok;
    f32 y;
    for (tries = 0; tries < 60; tries++) {
        to[0] = WorldInfo.worldmin[0] + Random(WorldInfo.worldmax[0] - WorldInfo.worldmin[0]);
        to[2] = WorldInfo.worldmin[2] + Random(WorldInfo.worldmax[2] - WorldInfo.worldmin[2]);
        if (to[2] < BossStartPos[2] + 9.0f || !floor_at(to[0], to[2], &to[1])) continue;
        ok = floor_at(to[0] - ROOM, to[2], &y) && floor_at(to[0] + ROOM, to[2], &y) && floor_at(to[0], to[2] - ROOM, &y) &&
             floor_at(to[0], to[2] + ROOM, &y);
        for (i = 0; ok && i < BALLS; i++) ok = !s_ball[i].used || flat2(s_ball[i].to, to) > APART * APART;
        for (i = 0; ok && i < NumItems; i++)
            if (Items[i].active != -1 && Items[i].info != NULL && Items[i].info->type == 10)
                ok = flat2(Items[i].objgrp.worldmat[3], to) > ROOM * ROOM;
        if (ok) return 1;
    }
    return 0;
}

/* the way: steep out of the lava, a wide bow over the arena's edge, then down onto the landing place. u 0 to 1 */
static void bow(const Ball* b, f32 u, f32* pos) {
    f32 a = 1.0f - u, k0 = a * a * a, k1 = 3.0f * a * a * u, k2 = 3.0f * a * u * u, k3 = u * u * u, top = b->to[1] + 31.0f;
    f32 over = b->from[1] > top - 14.0f ? b->from[1] + 14.0f : top;
    pos[0] = k0 * b->from[0] + k1 * (b->from[0] * 0.95f + b->to[0] * 0.05f) + k2 * (b->from[0] * 0.3f + b->to[0] * 0.7f) + k3 * b->to[0];
    pos[1] = k0 * b->from[1] + k1 * over + k2 * top + k3 * b->to[1];
    pos[2] = k0 * b->from[2] + k1 * (b->from[2] * 0.95f + b->to[2] * 0.05f) + k2 * (b->from[2] * 0.3f + b->to[2] * 0.7f) + k3 * b->to[2];
}

/* the place after the share d of the way's length */
static void along(const Ball* b, f32 d, f32* pos) {
    int i = 0;
    f32 part;
    d *= b->way[STEPS];
    while (i < STEPS - 1 && b->way[i + 1] < d) i++;
    part = b->way[i + 1] - b->way[i];
    bow(b, (i + (part > 0.001f ? (d - b->way[i]) / part : 1.0f)) / STEPS, pos);
}

void lava_throw(const f32* from, const f32* to, f32 flight) {
    static f32 glow[4] = {1.0f, 0.45f, 0.1f, 1.0f};
    f32 at[3];
    Ball* b = NULL;
    int i;
    if (!s_ready || BossIsDying || BossIsDead) return;
    for (i = 0; i < BALLS && b == NULL; i++)
        if (!s_ball[i].used) b = &s_ball[i];
    if (b == NULL || !(flight > 0.5f && flight < 10.0f)) return;
    memcpy(b->from, from, sizeof b->from);
    memcpy(b->to, to, sizeof b->to);
    b->at = b->way[0] = 0.0f;
    memcpy(at, from, sizeof at);
    for (i = 1; i <= STEPS; i++) {
        f32 next[3], d[3];
        bow(b, (f32)i / STEPS, next);
        d[0] = next[0] - at[0], d[1] = next[1] - at[1], d[2] = next[2] - at[2];
        b->way[i] = b->way[i - 1] + __builtin_sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        memcpy(at, next, sizeof at);
    }
    b->flight = flight;
    b->used = 1;
    b->ball = b->ring = -1;
    memcpy(at, from, sizeof at);
    if (s_fx_ball >= 0 && (b->ball = StartFXSub(s_fx_ball, at, 0x80000000, 0x800, flight + 5.0f)) >= 0) {
        b->ball_id = Effects[b->ball].id;
        ScaleFX(b->ball, 0.5f * BALL_SIZE, 0.5f * BALL_SIZE, 0.5f * BALL_SIZE);
        pc_critter_trail(BossCritInst, "FBALL_LOOP", b->ball);
        SfxSetLight(b->ball, glow, 14.0f);
    }
    memcpy(at, to, sizeof at);
    at[1] += 0.15f;
    if (s_ring_model != -1 && s_ring_tex != -1 && (b->ring = StartFXSub(FX_NONE, at, 0x80000000, 0x800, flight + 5.0f)) >= 0) {
        mbnode* ring = MBNewObject(s_ring_model, NULL, Effects[b->ring].node, 0x880);   /* goes away with the effect */
        b->ring_id = Effects[b->ring].id;
        if (ring != NULL) {
            MBTreeSetAltTex(ring, -2, s_ring_tex, 1);
            MBTreeSetAmbientAdd(ring, 999, 1);
        }
        ScaleFX(b->ring, 0.01f, 0.01f, 0.01f);
    }
    memcpy(at, from, sizeof at);
    if (s_fx_puff >= 0 && (i = StartFXSub(s_fx_puff, at, 0, 0x880, 0.0f)) >= 0) SfxSetLight(i, glow, 20.0f);
    if (ATime - s_last_throw > 2.0f || ATime < s_last_throw) {   /* a volley begins */
        ShakeCamera(0, 0, 40, 50, 0.05f);
        if (s_blast_sound >= 0) AudioPlaySound(s_blast_sound, 110, NULL, 0);
    }
    s_last_throw = ATime;
}

static void lands(Ball* b) {
    static f32 glow[4] = {1.0f, 0.5f, 0.15f, 1.0f};
    f32 at[3];
    int fx;
    if (alive(b->ball, b->ball_id)) DeleteEffect(b->ball, 1);
    if (alive(b->ring, b->ring_id)) DeleteEffect(b->ring, 1);
    b->used = 0;
    memcpy(at, b->to, sizeof at);
    at[1] += 0.5f;
    fx = s_fx_blast >= 0 ? StartFXSub(s_fx_blast, at, 0, 0x880, 0.0f) : -1;
    host_log("lava: a ball lands at %.1f %.1f %.1f\n", at[0], at[1], at[2]);
    if (fx < 0) return;
    SfxSetLight(fx, glow, 20.0f);
    if (s_blast_sound >= 0) AudioPlaySound(s_blast_sound, 200, at, 1);
    if (BossIsDying || BossIsDead) return;   /* the fight is won: only to look at */
    Effects[fx].flags |= 0x21;               /* a blast that grows, for heroes only */
    SfxSetDamage(fx, DMG_FIRE, 0, DAMAGE * level_data->ene_damage * coop_enemy_damage(), RADIUS, 0.0f);
}

static void fly(Ball* b) {
    f32 t, size;
    b->at += SPF;
    t = b->at / b->flight;
    if (t >= 1.0f) {
        lands(b);
        return;
    }
    if (alive(b->ball, b->ball_id)) {
        size = BALL_SIZE * (t < 0.4f ? 0.5f + 1.25f * t : 1.0f);
        along(b, SLOW * t + (1.0f - SLOW) * t * t * t, Effects[b->ball].node->mat[3]);
        ScaleFX(b->ball, size, size, size);
    }
    if (alive(b->ring, b->ring_id)) {   /* opens fast, then beats faster and faster */
        size = b->at < 0.3f ? b->at / 0.3f : 1.0f + 0.08f * __builtin_sinf(b->at * (8.0f + 10.0f * t));
        size = RING_SIZE * (size < 0.01f ? 0.01f : size);
        ScaleFX(b->ring, size, size, size);
    }
}

void lava_frame(void) {
    int i, n;
    if (BossType != DRAGON || !BossActive || InLevel("B6") == 0) {   /* also as a level begins: its effects are new */
        memset(s_ball, 0, sizeof s_ball);
        s_ready = 0;
        return;
    }
    if (!s_ready) {
        if (BossCritInst == NULL) return;
        s_blast_sound = -1;
        s_fx_ball = pc_critter_effect(BossCritInst, "FBALL_LOOP", NULL);
        s_fx_blast = pc_critter_effect(BossCritInst, "FBALL_EXP2", &s_blast_sound);
        s_fx_puff = pc_critter_effect(BossCritInst, "FBALL_EXP", NULL);
        s_ring_model = MBOX_FindObject_Sub("EXPRINGNSRING", -1, -1, -1);
        s_ring_tex = MBOX_FindTexture_Err("GLOWRING_ORANGE", NULL, -1);
        s_ready = 1;
        s_left = 0;
        s_next = FIRST_WAIT;
        s_last_throw = -100.0f;
        host_log("lava: effects %d %d %d ring %x %x sound %d\n", s_fx_ball, s_fx_blast, s_fx_puff, s_ring_model, s_ring_tex, s_blast_sound);
    }
    if ((paused | help) != 0) return;
    for (i = 0; i < BALLS; i++)
        if (s_ball[i].used) fly(&s_ball[i]);
    if (!s_ready || BossCritInst == NULL || BossIsDying || BossIsDead || net_follows() || (n = standing()) == 0) return;
    s_next -= SPF;
    if (s_next > 0.0f) return;
    if (s_left == 0) s_left = 3 + n;   /* 4 balls for one hero, 11 for eight */
    {
        f32 from[3], to[3], flight = 3.4f - 0.08f * (n - 1);
        const f32 (*vent)[3] = VENTS[Random(1.0f) < 0.5f];
        if (landing_place(to)) {
            for (i = 0; i < 3; i++) from[i] = BossStartPos[i] + vent[0][i] + Random(vent[1][i]);
            net_lava(from, to, flight);
            lava_throw(from, to, flight);
        }
    }
    if (--s_left > 0) s_next = 0.1f + Random(3.0f / (3 + n));       /* a volley takes about two seconds */
    else s_next = 4.5f - 0.35f * (n - 1) + Random(1.0f);
}
