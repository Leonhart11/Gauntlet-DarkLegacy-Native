/* The hero in the small window of the bind screen (bindview.c): the player's own model with its own moves, drawn by the game into a
 * picture of its own as the items are (itemicon.c), in a small room drawn by padart.c. It is a rehearsal: nothing here touches the
 * hero in the level, which stands still behind the menu, so there is nothing to hit and nothing to lose. The launcher's small window
 * shows the same (tryout.c).
 *
 * Effects are the game's own models at the places and times of the hero's own data (psfx.h), but kept here: the game's list of them
 * is for the level. Left out is only the shaking camera. Turbo never runs out.
 *
 * The hero is put together again for every picture and taken apart after it. So nothing of it is left when the level behind the menu
 * ends in the meantime (online), and no other code can come across it. The effects stay as long as they last, since their particles
 * go on from picture to picture: they hang from a hidden node in between, and pc_tree_generation tells when all nodes are gone. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/atree.h"
#include "code/game/combat.h"
#include "code/game/gamemain.h"
#include "code/game/items.h"
#include "code/game/player.h"
#include "code/game/psfx.h"
#include "code/game/sfx.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_particle.h"
#include "code/mb/mb_poly.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_util.h"
#include "code/mb/mb_window.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/pb_objects.h"
#include "code/mb/pb_window.h"
#include "game/gamemode.h"
#include "game/pbwindow.h"
#include "heroview.h"
#include "items_pc.h"
#include "padart.h"
#include "tryout.h"
#include "host.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265f
#define CAM_UP 6.4f        /* the camera, from the middle of the floor */
#define CAM_BACK 18.0f
#define CAM_DOWN 0.24f     /* radians */
#define TALL 4.8f          /* the hero this shows whole, with room above; the camera goes back for a taller one */
#define VIEW_ANGLE 42.0f   /* degrees across */
#define ROOM 5.0f          /* how far the hero can walk to each side */
#define SPEED 7.0f         /* units a second at walking pace; the game's own is 5 to 12.5, by the hero's Speed */
#define TURN 15.708f       /* radians a second (pmotion.c) */

/* what plays instead of a move this model has no animation for; where none is named the move is skipped */
static const u8 s_instead[][2] = {
    {P_IDLE1, P_READY}, {P_WALK2, P_WALK}, {P_RUN, P_WALK}, {P_RUN2, P_RUN}, {P_SHOVE, P_RUN}, {P_STRAFE_WLKF, P_WALK}, {P_STRAFE_WLKF2, P_STRAFE_WLKF},
    {P_STRAFE_WLKB, P_WALK}, {P_STRAFE_WLKB2, P_STRAFE_WLKB}, {P_STRAFE_WLKL, P_WALK}, {P_STRAFE_WLKL2, P_STRAFE_WLKL}, {P_STRAFE_WLKR, P_WALK},
    {P_STRAFE_WLKR2, P_STRAFE_WLKR}, {P_STRAFE_ATKF, P_THROW_RELEASE}, {P_STRAFE_ATKF2, P_STRAFE_ATKF}, {P_STRAFE_ATKB, P_THROW_RELEASE},
    {P_STRAFE_ATKB2, P_STRAFE_ATKB}, {P_STRAFE_ATKL, P_THROW_RELEASE}, {P_STRAFE_ATKL2, P_STRAFE_ATKL}, {P_STRAFE_ATKR, P_THROW_RELEASE},
    {P_STRAFE_ATKR2, P_STRAFE_ATKR}, {P_THROW_RELEASE, P_ATTACK_QUICK}, {P_ATTACK_PWRA_THROW, P_ATTACK_SLOW1}, {P_ATTACK_PWRC, P_ATTACK_PWRB},
    {P_ATTACK_PWRB, P_ATTACK_PWRA_CLOSE}, {P_COMBO_ACTIVE1, P_ATTACK_PWRB}, {P_USE_MAGIC, P_THROW_MAGIC}, {P_DEFEND1, P_DEFEND2}, {P_PICKUP, P_VICTORY},
    {P_FIREL, P_THROW_RELEASE}, {P_FIRER, P_THROW_RELEASE}, {P_SSHOT, P_THROW_RELEASE}, {P_BREATHE, P_THROW_RELEASE}, {P_HAMMER, P_ATTACK_PWRB}};
/* the special items (itemicon.c counts them so) */
enum { I_FIRE = 1, I_ELEC, I_LIGHT, I_ACID, I_THREE, I_SUPER, I_REFLECT, I_FIVE, I_HAMMER, I_RAPID, I_GASMASK, I_SILVER, I_R_SHIELD, I_HALO, I_GOLD, I_F_SHIELD,
       I_E_SHIELD, I_SPEED, I_LEVITATE, I_XRAY, I_INVISIBLE, I_TIME, I_BREATH_F, I_BREATH_A, I_BREATH_E, I_PHOENIX, I_GROWTH, I_SHRINK, I_POJO, I_HORNS,
       I_MASK, I_GAUNT_R, I_GAUNT_L, I_HAND = 37, I_VAMPIRE };
#define ON(id) pc_items_try_on(id)
static int element(void) {   /* 1 to 4: the amulet that is on */
    int i;
    for (i = I_FIRE; i <= I_ACID; i++)
        if (ON(i)) return i;
    return 0;
}
extern char* PActionDesc[];   /* action.c: a move's name in the hero's animation file */
s32 PlayerAttackType(s32 action);

f32 pc_hero_height(s32 num);   /* player.c */
f32 pc_hero_armor(s32 num);
void pc_animate_tree(struct atree* tree, s32 seq, f32 at);   /* atree.c */
void pc_psys_ready(void);   /* mb_particle.c */
void pc_psys_clock(int on);
extern int pc_tree_generation;   /* mb_tree.c */
void pc_tree_draw_world(void* node, PolyContext* polys);   /* pb_tree.cpp */

static struct {
    int num, frame;         /* whose; the frame it was asked for last */
    HeroInput in;
    unsigned was;           /* held the frame before */
    int act;                /* the move that plays: player.h P_..., as Player.action */
    int let_go;             /* the magic button was let go since the magic began */
    int spent;              /* the magic was used and the button is still held */
    double began, last;
    int seen;               /* the last frame of the move whose effects were begun, -1: none */
    int magic;              /* which of the four potions is next */
    f32 launch;             /* a weapon leaves the hand now, this big */
    f32 lob;                /* so does a potion, this fast */
    int special;            /* so does what this item throws (I_...) */
    int quick;              /* Rapid Fire was on when the moves were timed */
    struct { s32 tex; f32 frames, each; int times; double began; } skin;   /* the flash on the hero's skin */
    s16 seq[P_NACTIONS];    /* the moves' animations in this model, -1: none */
    f32 each[P_NACTIONS];   /* seconds a frame of them takes */
    s16 frames[P_NACTIONS];
    int known;              /* these three, for the class + 1 */
    f32 x, z, yaw;
    unsigned doing;
    f32 at_x, at_y;         /* where the hero is in the picture */
    int made, failed;
} s = {0, -10};

static f32 toward(f32 at, f32 to, f32 step) {   /* an angle, the short way round */
    f32 d = to - at;
    while (d > PI) d -= 2 * PI;
    while (d < -PI) d += 2 * PI;
    return d > step ? at + step : d < -step ? at - step : to;
}
static f32 inside(f32 v, f32 lo, f32 hi) { return v < lo ? lo : v > hi ? hi : v; }
static int fx_none(void);
static f32 length(int act) {   /* seconds a move takes, 0: this model does not have it (anim.c pc_anim_end) */
    if (s.seq[act] < 0) return 0;
    return __builtin_ceilf((s.frames[act] - 0.5f) * s.each[act] * 30 - 0.01f) / 30;
}
/* what the player asks for (pmotion.c GetPlayerDMotion and what makes a move of it). Nothing is near enough for the blade, so
 * attacks are the far ones; the turbo meter is always full */
static int throwing(void) {   /* the attack from where the hero stands, by the item that is on (pmotion.c forcedAnim) */
    if (ON(I_MASK)) return P_BREATHE;
    if (ON(I_GAUNT_L)) return P_FIREL;
    if (ON(I_GAUNT_R)) return P_FIRER;
    if (ON(I_SUPER)) return P_SSHOT;
    if (ON(I_HAMMER)) return P_HAMMER;
    if (ON(I_BREATH_F) || ON(I_BREATH_A) || ON(I_BREATH_E) || ON(I_HORNS) || ON(I_POJO)) return P_BREATHE;
    return P_THROWQ;
}
static int wanted(const HeroInput* in, unsigned pressed, f32 on) {
    unsigned held = in->held;
    f32 aim = in->aim_x * in->aim_x + in->aim_y * in->aim_y, turn = __builtin_atan2f(in->move_x, in->move_y) - s.yaw;
    int side = 0;
    if ((held & HERO_MAGIC) && !s.spent) return P_USE_MAGIC;
    if (pressed & HERO_COMBO) return P_COMBO_ACTIVE1;
    if ((held & HERO_TURBO) && (held & HERO_ATTACK) && (pressed & (HERO_TURBO | HERO_ATTACK))) return P_ATTACK_PWRC;
    if (pressed & HERO_TURBO) return P_DEFEND1;
    if (aim > 0.1f) turn = __builtin_atan2f(in->move_x, in->move_y) - __builtin_atan2f(in->aim_x, in->aim_y);
    while (turn > PI) turn -= 2 * PI;
    while (turn < -PI) turn += 2 * PI;
    side = fabsf(turn) > 0.75f * PI ? 1 : turn > PI / 4 ? 3 : turn < -PI / 4 ? 2 : 0;   /* on, back, left, right */
    if (on > 0 && (aim > 0.1f || ((held & HERO_STRAFE) && (held & (HERO_ATTACK | HERO_HEAVY))))) return P_STRAFE_ATKF + 2 * side;
    if (aim <= 0.1f && on > 0 && (held & HERO_STRAFE)) return P_STRAFE_WLKF + 2 * side;
    if (aim <= 0.1f && (pressed & HERO_CHARGE)) return P_SHOVE;
    if ((held & HERO_ATTACK) || (aim > 0.1f && !(held & HERO_HEAVY))) return throwing();
    if (held & HERO_HEAVY) return P_ATTACK_PWRA_THROW;
    if (pressed & HERO_ITEM) return P_PICKUP;
    return on > 0.75f ? P_RUN : on > 0 ? P_WALK : P_READY;
}
/* the next move takes over now */
static void begin(int act, double at) {
    int was = s.act;
    if (was == P_THROW_RELEASE || was == P_THROW2_RELEASE || (was >= P_STRAFE_ATKF && was <= P_STRAFE_ATKR2)) s.launch = 1;   /* it leaves the hand */
    if (was == P_ATTACK_PWRA_THROW && (PlayerModelData[s.num].cur_class & 7) != 6) s.launch = 1.8f;
    if (was == P_FIREL && act == P_FIREL_R) s.special = I_GAUNT_L;
    if (was == P_FIRER && act == P_FIRER_R) s.special = I_GAUNT_R;
    if (was == P_SSHOT && (act == P_SSHOT || act == P_SSHOT_R)) s.special = I_SUPER;
    if (was == P_HAMMER && act == P_HAMMER_R) s.special = I_HAMMER;
    if (act == P_BREATHE) s.special = I_BREATH_F;
    if (act == P_THROW_MAGIC_RELEASE) s.lob = inside(5 + 90 * (f32)(at - s.began), 10, 22);   /* no further than this room */
    if (act == P_USE_MAGIC) s.let_go = 0;
    if (act == P_MAGIC_RELEASE || act == P_THROW_MAGIC_RELEASE) s.spent = 1;   /* the next one needs a new press */
    s.act = act;
    s.began = at;
    s.seen = -1;
}
/* steps to one side come in two halves, on, back, left, right: on and back follow each other without a
 * first half again, and so do left and right */
static int second_half(int a, int want, int from) {
    return want >= from && want < from + 8 && (a - from) % 2 == 0 && (a - from) / 4 == (want - from) / 4 ? want + 1 : want;
}
/* one move after the other, as the game does it (action.c DoPlayerAction): most of them play to their end, whatever is held or let
 * go in the meantime. Returns whether another one began */
static int go_on(int want, double now) {
    enum { AT_END, NOW } when = AT_END;
    int a = s.act, next = want, kind = PlayerAttackType(want), doing = PlayerAttackType(a), again = 0;
    double end = s.began + length(a) - 0.0005;
    if ((doing != 0 && doing < 11 && (want >= P_USE_MAGIC || kind >= 11)) || a == P_READY) {
        when = NOW;   /* magic, a block, a turbo attack or the combo ends an attack, and an attack or a charge standing still */
    } else {
        switch (a) {
        case P_WALK: case P_WALK2: case P_RUN: case P_RUN2:
            if ((want >= P_HIT_REACT && a != P_RUN2) || kind != 0) when = NOW;   /* magic waits for the second half of a run */
            else if (want == P_WALK || want == P_RUN) again = 1;
            if (want == P_WALK && a == P_WALK) next = P_WALK2;
            if (want == P_RUN && a == P_RUN) next = P_RUN2;
            if (want == P_THROWQ && (a == P_WALK || a == P_RUN)) next = P_THROW2Q;   /* the foot that is in front */
            break;
        case P_STRAFE_WLKF: case P_STRAFE_WLKB: case P_STRAFE_WLKL: case P_STRAFE_WLKR:
        case P_STRAFE_WLKF2: case P_STRAFE_WLKB2: case P_STRAFE_WLKL2: case P_STRAFE_WLKR2:
            if (want >= P_ATTACK_SLOW || kind != 0) when = NOW;
            next = second_half(a, want, P_STRAFE_WLKF);
            break;
        case P_SHOVE:
            again = 1;
            if (want >= P_ATTACK_SLOW) when = NOW;
            break;
        case P_DEFEND1: next = P_DEFEND2; break;
        case P_DEFEND2: next = P_DEFEND3; break;
        case P_THROWQ: case P_THROW2Q:   /* the arm goes back; the throw itself follows by itself */
            if (kind == 7) {   /* a step begins: the arm goes on from where it is */
                begin(want, now - s.each[want] * floor((now - s.began) / s.each[a] + 0.5));
                return 1;
            }
            next = a == P_THROWQ ? P_THROW_RELEASE : P_THROW2_RELEASE;
            if (now - s.began >= (__builtin_ceilf(45 * s.each[a] - 0.01f) + 1) / 30 - 0.0005) when = NOW;   /* its second frame, as seen 30 times a second */
            break;
        case P_THROW_RELEASE: next = P_THROW_RECOVER; break;
        case P_THROW2_RELEASE: next = P_THROW2_RECOVER; break;
        case P_THROW_RECOVER: case P_THROW2_RECOVER:
            if (kind == 1) when = NOW;
            break;
        case P_STRAFE_ATKF: case P_STRAFE_ATKB: case P_STRAFE_ATKL: case P_STRAFE_ATKR:
        case P_STRAFE_ATKF2: case P_STRAFE_ATKB2: case P_STRAFE_ATKL2: case P_STRAFE_ATKR2:
            next = second_half(a, want, P_STRAFE_ATKF);
            if (want == P_THROWQ) next = P_THROW_RECOVER;
            break;
        case P_ATTACK_PWRA_THROW: next = P_ATTACK_PWRA_THROW_R; break;
        case P_FIREL: next = P_FIREL_R; break;
        case P_FIRER: next = P_FIRER_R; break;
        case P_SSHOT: if (want != P_SSHOT) next = P_SSHOT_R; break;
        case P_BREATHE: next = P_BREATHE_R; break;
        case P_HAMMER: next = P_HAMMER_R; break;
        case P_COMBO_ACTIVE1: next = s.seq[P_COMBO_ACTIVE2] >= 0 ? P_COMBO_ACTIVE2 : P_COMBO_ACTIVE3; break;
        case P_COMBO_ACTIVE2: {   /* the Warrior and the Dwarf go on for four seconds, the others not at all (pmotion.c) */
            int type = PlayerModelData[s.num].cur_class & 7;
            end = s.began + (type == 0 || type == 4 ? 4 : 0);
            next = P_COMBO_ACTIVE3;
            break;
        }
        case P_USE_MAGIC: next = s.let_go ? P_MAGIC_RELEASE : P_THROW_MAGIC; break;   /* held: the potion is thrown */
        case P_THROW_MAGIC: next = P_THROW_MAGIC_RELEASE; break;
        }
    }
    if (when == NOW && next != a) {
        begin(next, now);
        return 1;
    }
    if (now < end) return 0;
    if (next == a) {
        if (again || a == P_READY) s.began = now, s.seen = -1;
        else if (want == a) begin(a, now);   /* asked for once more */
        return 0;
    }
    begin(next, now);
    return 1;
}
/* how fast the hero moves and turns in this move (the end of DoPlayerAction) */
static f32 pace(int a, f32* turn) {
    *turn = 1;
    if (a >= P_DEFEND1 && a <= P_DEFEND3) return *turn = 0;
    if (a >= P_USE_MAGIC) return *turn = 0;
    if (a >= P_ATTACK_PWRA_THROW) return 0.25f;
    if (a >= P_THROW) return *turn = 0.5f, 0;
    if (a >= P_COMBO_ACTIVE1) return *turn = 0;
    if (a == P_ATTACK_PWRC) return *turn = 0.25f, 0;
    if (a >= P_STRAFE_ATKF && a <= P_STRAFE_ATKR2) return 0.667f;
    if (a >= P_STRAFE_WLKF && a <= P_STRAFE_WLKR2) return 0.667f;
    if (a == P_RUN || a == P_RUN2) return 1.3f;
    return a == P_SHOVE ? 1.5f : 1;
}

void hero_view_frame(int num, const HeroInput* in) {
    double now = host_seconds();
    f32 dt = (f32)(now - s.last), len, speed, turn, mx = in->move_x, my = in->move_y;
    unsigned pressed;
    int k, want;
    if (host_frame_number() - s.frame > 2 || num != s.num) {   /* it opens */
        s.num = num;
        s.made = s.failed = s.known = 0;
        fx_none();
        s.skin.times = 0;
        s.x = s.z = 0;
        s.yaw = PI;   /* toward the player */
        s.was = in->held;
        begin(P_READY, now);
        s.launch = s.lob = 0;
        s.special = 0;
        dt = 0;
    }
    s.frame = host_frame_number();
    s.last = now;
    s.in = *in;
    if (dt > 0.1f) dt = 0.1f;
    pressed = in->held & ~s.was;
    s.was = in->held;
    len = __builtin_sqrtf(mx * mx + my * my);
    if (len > 1) mx /= len, my /= len, len = 1;
    if (len <= 0.33f) len = 0;   /* controls.c */
    if (!s.known) return;   /* before the first picture */

    if (!(in->held & HERO_MAGIC)) s.let_go = 1, s.spent = 0;
    want = wanted(in, pressed, len);
    for (k = 0; k < 4 && go_on(want, now); k++) {   /* a move this model does not have takes no time */
        if (length(s.act) > 0) break;
    }

    speed = pace(s.act, &turn) * SPEED * (ON(I_SPEED) ? 1.5f : 1);
    if (s.act == P_SHOVE && len == 0) mx = __builtin_sinf(s.yaw), my = __builtin_cosf(s.yaw), len = 1;   /* straight on */
    if (len > 0) {
        s.x = inside(s.x + mx * speed * dt, -ROOM, ROOM);
        s.z = inside(s.z + my * speed * dt, -ROOM * 0.6f, ROOM * 0.8f);
    }
    if (in->aim_x * in->aim_x + in->aim_y * in->aim_y > 0.1f) s.yaw = toward(s.yaw, __builtin_atan2f(in->aim_x, in->aim_y), TURN * turn * dt);
    else if (len > 0 && !(in->held & HERO_STRAFE)) s.yaw = toward(s.yaw, __builtin_atan2f(mx, my), TURN * turn * dt);
}
int hero_view_picture(void) { return s.made ? ICON_HERO : 0; }
int hero_view_doing(void) {   /* what the window names */
    int a = s.act;
    if (a >= P_USE_MAGIC && a <= P_THROW_MAGIC_RELEASE) return HERO_MAGIC;
    if (a >= P_DEFEND1 && a <= P_DEFEND3) return HERO_TURBO;
    if (a == P_ATTACK_PWRA_THROW || a == P_ATTACK_PWRA_THROW_R) return HERO_HEAVY;
    if (a >= P_COMBO_ACTIVE1 && a <= P_COMBO_ACTIVE3) return HERO_COMBO;
    if (PlayerAttackType(a) > 1) return HERO_ATTACK;
    if (a == P_SHOVE) return HERO_CHARGE;
    if (a == P_PICKUP) return HERO_ITEM;
    return (int)(s.in.held & (HERO_TURBO | HERO_STRAFE));
}
void hero_view_where(float* x, float* y) {
    *x = s.at_x;
    *y = s.at_y;
}

/* the moves' animations in this model (action.c InitActions) and how long they take (anim.c InitAnim) */
static void learn(struct atree* tree) {
    int i, k, now = PlayerModelData[s.num].cur_class + 1;
    if (s.known == now && s.quick == ON(I_RAPID)) return;
    s.known = now;
    s.quick = ON(I_RAPID);
    for (i = 0; i < P_NACTIONS; i++) s.seq[i] = (s16)AtreeFindSeq(tree, PActionDesc[i]);
    for (k = 0; k < 4; k++)   /* a move that stands in for one can have one that stands in for it */
        for (i = 0; i < (int)(sizeof s_instead / sizeof s_instead[0]); i++)
            if (s.seq[s_instead[i][0]] < 0) s.seq[s_instead[i][0]] = s.seq[s_instead[i][1]];
    for (i = 0; i < P_NACTIONS; i++) {
        const atreeseq* q = s.seq[i] < 0 ? NULL : &tree->animinfo.seqheader[s.seq[i]];
        s.frames[i] = q != NULL && q->numframes > 0 ? q->numframes : 1;
        s.each[i] = q != NULL && q->framerate > 0 ? q->framerate / 900.0f : 1 / 30.0f;
    }
    {
        f32 slow = 0.2f * pc_hero_armor(s.num);   /* the better the armor the longer the block holds */
        for (i = 0; s.quick && i < P_NACTIONS; i++)   /* action.c */
            if (PlayerAttackType(i) == 9 || PlayerAttackType(i) == 10) s.each[i] *= 0.75f;
        s.each[P_DEFEND2] *= slow < 0.25f ? 0.25f : slow;
    }
    if (pc_tryout()) {
        for (i = 0; i < P_NACTIONS; i++)
            if (s.seq[i] >= 0) host_log("hero window: %s %d frames, %.2f s\n", PActionDesc[i], s.frames[i], length(i));
    }
}
/* the move's animation in this model and the frame of it that shows now */
static s32 sequence(f32* frame) {
    *frame = inside((f32)((host_seconds() - s.began) / s.each[s.act]), 0, s.frames[s.act] - 1);
    return s.seq[s.act] >= 0 ? s.seq[s.act] : s.seq[P_READY];
}

/* ---- the effects ---- */
enum { FROM_SFX, FROM_HERO, FROM_WEAPONS, FROM_ITEMS };   /* the file its model is in */
typedef struct {
    char name[16], then[16];   /* its model; the one it becomes at its end */
    int from, held;            /* held: it moves with the hero, and mat is seen from there */
    f32 mat[4][4], vel[3], fall, spin;
    f32 life, then_life, scale;   /* seconds, 0: once through its animation */
    s32 zmod, alpha, flags, node_flags;
    u32 color;                 /* ~0u: its own */
    double began, last;
    const plyr_sfx* spray;     /* only particles, by this row of the hero's data */
    char at[16];               /* the part of the hero it hangs from, "": the whole hero */
    int hand;                  /* it hangs from the left hand, 2: from the right one, 3: from the hero's body */
    int item;                  /* it is there as long as this item is on: its row in s_worn + 1 */
    int seq;                   /* its animation */
    int bounce;                /* Reflective Shot: it comes back from a wall */
    double mate;               /* it flies with the effect `on`, the one that began then */
    int on;                    /* a spray on another effect: that one's place in the list + 1 */
    int hit;                   /* a thrown weapon: what shows where it hits (sfx.c EffectInfo) */
    f32 streak;                /* the streak behind it: its width, 0: none */
    mbnode* node;              /* what is there of it from picture to picture, with s_fx_tree */
    double over;               /* it ended: only its last particles fly until then */
} Fx;
#define FXS 32
#define MAGIC_FX 0x23        /* sfx.c EffectInfo: the four potions' magic */
#define MAGIC_SIZE 0.55f
#define POTION_FX 0x2B       /* and as they fly */
static Fx s_fx[FXS];
static struct atree s_fx_tree[FXS];
static mbnode* s_park;         /* hidden: the effects' nodes hang here between two pictures */
static int s_generation;       /* of all of these nodes */

/* the particles in it: 6 no new ones, 7 gone at once (mb_particle.c MBDrawPsys); returns how many there are */
static int particles(mbnode* n, int phase) {
    int count = 0;
    for (; n != NULL; n = n->next) {
        if (n->type == 14 && n->data.psys != NULL) {
            count++;
            if (n->data.psys->e_phase < phase) n->data.psys->e_phase = phase;
        }
        count += particles(n->child, phase);
    }
    return count;
}
static void fx_end(int i) {
    Fx* f = &s_fx[i];
    if (f->node != NULL && s_generation == pc_tree_generation) {
        particles(f->node->child, 7);   /* they would go on in the level */
        if (s_fx_tree[i].root != NULL) AtreeDelete(&s_fx_tree[i]);
        MBRemoveNode(f->node, 1);
    }
    s_fx_tree[i].root = NULL;
    memset(f, 0, sizeof *f);
}
static int fx_none(void) {
    int i;
    for (i = 0; i < FXS; i++) fx_end(i);
    if (s_park != NULL && s_generation == pc_tree_generation) MBRemoveNode(s_park, 1);
    s_park = NULL;
    return 0;
}
static void hide_models(mbnode* n) {
    for (; n != NULL; n = n->next) {
        if (n->type == 2) n->flags |= 1;
        hide_models(n->child);
    }
}
/* it is over: at once, or when its last particles are */
static void fx_over(int i) {
    Fx* f = &s_fx[i];
    if (f->node == NULL || s_generation != pc_tree_generation || particles(f->node->child, 6) == 0) {
        fx_end(i);
        return;
    }
    hide_models(f->node->child);
    f->streak = 0;
    f->over = host_seconds() + 1.2;
}
static Fx* fx_new(const char* name, int from) {
    int i, k = 0;
    for (i = 0; i < FXS && s_fx[k].name[0]; i++)
        if (!s_fx[i].name[0] || (s_fx[i].began < s_fx[k].began && !s_fx[i].item) || s_fx[k].item) k = i;
    fx_end(k);
    snprintf(s_fx[k].name, sizeof s_fx[k].name, "%.15s", name);
    s_fx[k].from = from;
    s_fx[k].scale = 1;
    s_fx[k].color = ~0u;
    s_fx[k].flags = 0x800;
    s_fx[k].began = s_fx[k].last = host_seconds();
    CopyMat4((const f32*)unitmat, (f32*)s_fx[k].mat);
    return &s_fx[k];
}
static atreeheader* fx_model(const char* name, int from) {
    const PlayerModelSlot* slot = &PlayerModelData[s.num];
    void* list = NULL;
    if (from == FROM_SFX) {
        list = slot->sfx_buf;
    } else if (from == FROM_HERO) {
        list = slot->anim_buf;
    } else if (from == FROM_ITEMS) {
        list = powerup_model >= 0 ? powerup_anim : NULL;
    } else if (weapon_model >= 0) {
        list = weapon_anim;
    }
    return list != NULL ? AtreeMatch((atreelist*)list, (char*)name, 0) : NULL;
}

/* the weapon the hero throws (combat.c InitPlayerMissiles, PlayerStartMissile), to `angle` from where the hero looks */
static void throw_one(f32 (*hero)[4], f32 angle, f32 scale) {
    const PlayerModelSlot* slot = &PlayerModelData[s.num];
    const MissileDescription* d = &PlayerMissileDesc[slot->cur_class & 15];
    const MissileInfo* info = &PlayerMissileInfo[slot->cur_class & 7];
    const plyr_data* data = PlayerData[s.num];
    f32 to = s.yaw + angle, speed = 30, off[3] = {0, 3, 2};
    char name[16];
    int kind = d->throwLevel[slot->cur_tier < 0 ? 0 : slot->cur_tier > 9 ? 9 : slot->cur_tier], from = kind == '0' ? FROM_HERO : FROM_SFX;
    int el = element();
    Fx* f;
    snprintf(name, sizeof name, "%.3s_THROW%c", d->throwDescription, kind);
    if (fx_model(name, from) == NULL) {
        snprintf(name, sizeof name, "%.3s_THROW1", d->throwDescription);
        from = FROM_HERO;
        if (fx_model(name, from) == NULL) return;
    }
    if (data != NULL) off[1] = data->attny * 0.75f;
    f = fx_new(name, from);
    YawMat3((f32*)f->mat, to);
    f->vel[0] = speed * __builtin_sinf(to);
    f->vel[2] = speed * __builtin_cosf(to);
    f->mat[3][0] = hero[3][0] + off[2] * __builtin_sinf(to);
    f->mat[3][1] = off[1] + (ON(I_LEVITATE) ? 1.5f : 0);
    f->mat[3][2] = hero[3][2] + off[2] * __builtin_cosf(to);
    f->fall = info->weight;
    f->spin = info->angularVelocity[0];
    f->scale = players[s.num].level >= 99 ? scale * 1.2f : scale;
    f->life = 3;
    f->flags = 0x80000 | d->flags;
    f->hit = info->hitEffect > 0 && info->hitEffect < 80 ? info->hitEffect : WallHitEffects[0];
    f->streak = info->collisionRadius * scale;   /* combat.c StartMissile */
    f->bounce = ON(I_REFLECT) ? 3 : 0;
    if (el) {   /* an amulet: its own light flies along */
        int on = (int)(f - s_fx) + 1;
        double mate = f->began;
        f->hit = WallHitEffects[el];
        snprintf(name, sizeof name, "WEAP_TW_%c", DmgTypeDesc[el][0]);
        if (fx_model(name, FROM_SFX) != NULL) {
            Fx* g = fx_new(name, FROM_SFX);
            if (g == f) return;
            g->on = on;
            g->mate = mate;
            g->life = 3;
            g->flags = 0x81880 | (el == 1 ? 0x800000 : 0);
        }
    }
}
/* Three and Five Way Shot: 15 and 30 degrees to each side */
static void throw_weapon(f32 (*hero)[4], f32 angle, f32 scale) {
    int i, n = ON(I_FIVE) ? 5 : ON(I_THREE) ? 3 : 1;
    for (i = 0; i < n; i++) throw_one(hero, angle + ((i + 1) / 2) * (i & 1 ? 0.2618f : -0.2618f), scale);
}
/* what an item does instead (combat.c PlayerStartMissile, pmotion.c) */
static void special(int item, f32 (*hero)[4]) {
    const plyr_data* data = PlayerData[s.num];
    const char* name = NULL;
    f32 sn = __builtin_sinf(s.yaw), cs = __builtin_cosf(s.yaw);
    Fx* f;
    switch (item) {
    case I_GAUNT_L: name = "BOSSG_ELEC"; break;
    case I_GAUNT_R: name = "BOSSG_ACID"; break;
    case I_SUPER: name = "SUPERARROW"; break;
    case I_HAMMER: name = EffectInfo[28].name; break;
    case I_BREATH_F:
        name = EffectInfo[ON(I_MASK) || ON(I_HORNS) ? 56 : ON(I_BREATH_F) || ON(I_POJO) ? 52 : ON(I_BREATH_A) ? 53 : ON(I_BREATH_E) ? 54 : 52].name;
        break;
    }
    if (name == NULL || fx_model(name, FROM_WEAPONS) == NULL) return;
    f = fx_new(name, FROM_WEAPONS);
    if (item == I_HAMMER || item == I_BREATH_F) {
        f->held = 1;
        if (item == I_HAMMER) f->flags = 0x880;
        else if (ON(I_POJO)) f->mat[3][1] = 2.5f, f->mat[3][2] = 1;
        else snprintf(f->at, sizeof f->at, "HEAD");
        return;
    }
    YawMat3((f32*)f->mat, s.yaw);
    f->mat[3][0] = hero[3][0] + 2 * sn;
    f->mat[3][1] = (data != NULL ? data->attny * 0.75f : 3) + (ON(I_LEVITATE) ? 1.5f : 0);
    f->mat[3][2] = hero[3][2] + 2 * cs;
    f->vel[0] = 30 * sn;
    f->vel[2] = 30 * cs;
    f->scale = item == I_SUPER ? 2 : 1;
    f->flags = 0x80000;
    f->life = 3;
    f->hit = WallHitEffects[item == I_GAUNT_L ? 2 : item == I_GAUNT_R ? 4 : 0];
}
/* ---- what the hero wears: of those in one place the first that is on ---- */
enum { ON_LEFT, ON_HEAD, ON_BROW, ON_RIGHT, ON_BODY, NPLACES };
static const struct { u8 item, place, tree; char* model; s32 flags; } s_worn[] = {
    {I_GAUNT_L, ON_LEFT, 0, "BOSSGAUNTL", 0x9010}, {I_R_SHIELD, ON_LEFT, 0, "RF_SHLD", 0x810}, {I_F_SHIELD, ON_LEFT, 0, "FW_SHLD", 0x810},
    {I_E_SHIELD, ON_LEFT, 0, "L_SHLD", 0x810}, {I_HAND, ON_BROW, 0, "HEAD_HANDOFDEATH", 0x810}, {I_VAMPIRE, ON_BROW, 0, "HEAD_HEALTHVAMP", 0x810},
    {I_HORNS, ON_HEAD, 0, "BOSSHORNS", 0x9010}, {I_MASK, ON_HEAD, 0, "BOSSMASK", 0x9010}, {I_HALO, ON_HEAD, 0, "HEAD_HALO", 0x810},
    {I_GASMASK, ON_HEAD, 0, "HEAD_GAS", 0x810}, {I_XRAY, ON_HEAD, 0, "HEAD_XRAY", 0x810}, {I_GAUNT_R, ON_RIGHT, 0, "BOSSGAUNTR", 0x9010},
    {I_SUPER, ON_RIGHT, 0, "SUPERXBOW", 0x810}, {I_HAMMER, ON_RIGHT, 0, "HAMMER_HD", 0x10},
    /* these move: they are effects that stay */
    {I_FIRE, ON_RIGHT, 2, "WEAP_HOLD_RED", 0x81880}, {I_ELEC, ON_RIGHT, 2, "WEAP_HOLD_BLU", 0x81880}, {I_LIGHT, ON_RIGHT, 2, "WEAP_HOLD_YEL", 0x81880},
    {I_ACID, ON_RIGHT, 2, "WEAP_HOLD_GRE", 0x81880}, {I_POJO, ON_BODY, 1, "POJO", 0x800}, {I_F_SHIELD, ON_BODY, 3, "FW_SHLD_ACTIVE", 0x800},
    {I_E_SHIELD, ON_BODY, 3, "L_SHLD_ACTIVE", 0x800}, {I_PHOENIX, ON_BODY, 1, "PHOENIX", 0x800}, {I_BREATH_F, ON_BODY, 1, "HEAD_BREATHEF", 0x800},
    {I_BREATH_A, ON_BODY, 1, "HEAD_BREATHEA", 0x800}, {I_BREATH_E, ON_BODY, 1, "HEAD_BREATHEE", 0x800}, {I_LEVITATE, ON_BODY, 1, "WINGS", 0x800}};
#define NWORN (int)(sizeof s_worn / sizeof s_worn[0])
/* returns 1 when something else than the weapon is in the right hand */
static int wear(struct atree* tree, const HeroParts* parts) {
    u8 taken[NPLACES] = {0};
    int i, k, seq, type = PlayerModelData[s.num].cur_class & 7, instead = 0;
    char yes[NWORN];
    mbnode *head, *at;
    if (!pc_items_trying()) return 0;
    head = pc_hero_node(s.num, tree, "HEAD");
    for (i = 0; i < NWORN; i++) {
        int place = s_worn[i].place;
        yes[i] = 0;
        if (taken[place] || !ON(s_worn[i].item) || (s_worn[i].tree == 3 && s.act != P_SHOVE)) continue;
        taken[place] = yes[i] = 1;
        if (s_worn[i].tree) continue;
        at = head;
        if (place == ON_LEFT) at = parts->hand;
        if (place == ON_RIGHT) {
            at = parts->weapon;
            if (at != NULL) at = at->parent;
        }
        k = at == NULL ? -1 : MBOX_FindObject_Sub(s_worn[i].model, -1, -1, -1);
        if (k < 0) continue;
        if (place == ON_LEFT && (type == 1 || type == 5) && at->parent != NULL) at->parent->flags |= 1;   /* their own shield */
        if (place == ON_LEFT && type == 7) at->flags |= 1;
        MBNewObject(k, NULL, at, s_worn[i].flags);
        if (place == ON_RIGHT) instead = 1;
    }
    for (i = 0; i < FXS; i++) {   /* those that move: which are there already */
        Fx* f = &s_fx[i];
        if (!f->item || f->over > 0) continue;
        if (!yes[f->item - 1]) {
            fx_over(i);
            continue;
        }
        yes[f->item - 1] = 0;
        seq = s_worn[f->item - 1].item != I_POJO ? 0 : s.act == P_BREATHE ? 3 : (s.act >= P_STRAFE_WLKF && s.act <= P_RUN2) || s.act == P_SHOVE ? 1 : 0;
        if (s_fx_tree[i].root != NULL && seq < s_fx_tree[i].animinfo.numseqs) {
            if (seq != f->seq) f->began = host_seconds();
            f->seq = seq;
        }
    }
    for (i = 0; i < NWORN; i++) {
        int from = s_worn[i].tree == 1 ? FROM_ITEMS : s_worn[i].tree == 2 ? FROM_SFX : FROM_WEAPONS;
        Fx* f;
        if (!yes[i] || !s_worn[i].tree || fx_model(s_worn[i].model, from) == NULL) continue;
        f = fx_new(s_worn[i].model, from);
        f->item = i + 1;
        f->held = 1;
        f->life = 1e9f;
        f->flags = s_worn[i].flags;
        if (from == FROM_SFX) {
            const plyr_data* d = PlayerData[s.num];
            int n = players[s.num].level / 10;
            f->hand = 2;
            if (d != NULL) {
                n = n < 0 ? 0 : n > 9 ? 9 : n;
                for (k = 0; k < 3; k++) f->mat[3][k] = d->weapon_fx_offset[n][k];
                if (d->weapon_fx_scale[n][0] != 0) f->scale = d->weapon_fx_scale[n][0];
            }
        } else if (strncmp(s_worn[i].model, "HEAD", 4) == 0) {
            snprintf(f->at, sizeof f->at, "HEAD");
        } else if (s_worn[i].item == I_LEVITATE) {
            f->hand = 3;
        }
    }
    if (ON(I_POJO)) ((mbnode*)tree->root->node)->flags |= 2;   /* a chicken instead */
    return instead;
}

/* a potion flies off (sfx.c StartThrowMagicFX) */
static void throw_potion(f32 (*hero)[4], f32 speed) {
    int which = s.magic++ & 3;
    f32 sn = __builtin_sinf(s.yaw), cs = __builtin_cosf(s.yaw);
    Fx* f = fx_new(EffectInfo[POTION_FX + which].name, FROM_WEAPONS);
    f->mat[3][0] = hero[3][0] + sn;
    f->mat[3][1] = 3;
    f->mat[3][2] = hero[3][2] + cs;
    f->vel[0] = 0.707f * speed * sn;
    f->vel[1] = 0.707f * speed;
    f->vel[2] = 0.707f * speed * cs;
    f->fall = 100;
    f->life = 3;
    f->hit = MAGIC_FX + which;
}

static s32 texture(const char* name) {   /* psfx.c PlayerSfxInit */
    const PlayerModelSlot* slot = &PlayerModelData[s.num];
    s32 geo = (s32)(sptr)slot->arena, tex = MBOX_FindTexture_Sub(name, NULL, geo, geo, 0);
    geo = (s32)(sptr)slot->sfx_arena;
    if (tex == 0) tex = MBOX_FindTexture_Sub(name, NULL, geo, geo, 0);
    if (tex == 0) tex = MBOX_FindTexture_Sub(name, NULL, -1, -1, 0);
    return tex;
}

/* one row of the hero's effects and those that hang on it (psfx.c DoPlyrSfx), at the place of the row that called for it */
static void show_sfx(int row, const plyr_damage* d, f32 (*hero)[4]) {
    const plyr_data* data = PlayerData[s.num];
    int steps, i, held = d->type != 2, was = -1;
    for (steps = 0; steps < 8 && row >= 0 && row < data->numsfx; steps++) {
        const plyr_sfx* e = &data->sfx[row];
        f32 at[3], turned[3];
        Fx* f;
        row = e->nextfxidx;
        if (e->flags & 0x100) {   /* a flash on the skin (sfx.c SetSkinFX) */
            s.skin.tex = texture(e->fxdesc);
            s.skin.frames = e->maxlen;
            s.skin.each = e->radius > 0 ? 1 / (30 * e->radius) : 1;
            s.skin.times = 1 + (e->zmod > 0 ? e->zmod : 0);
            s.skin.began = host_seconds();
            continue;
        }
        if (e->flags & 0x0F000000) {
            f = fx_new(e->fxdesc, FROM_SFX);
            f->spray = e;
            f->held = 1;
            f->life = e->maxlen + 0.034f + 1;
            if ((e->flags & 0x40000) && was >= 0) f->on = was + 1;
            else snprintf(f->at, sizeof f->at, "%.15s", e->snddesc);
            continue;
        }
        if ((e->flags & 0x200) || fx_model(e->fxdesc, FROM_SFX) == NULL) continue;   /* only a sound */
        f = fx_new(e->fxdesc, FROM_SFX);
        was = (int)(f - s_fx);
        for (i = 0; i < 3; i++) at[i] = e->offset[i] + (e->flags & 1 ? 0 : d->offset[i]);
        f->held = (held || (e->flags & 1)) && !(e->flags & 0xC0);
        if (!f->held) {
            MulVecMat3(at, turned, (f32*)hero);
            for (i = 0; i < 3; i++) at[i] = hero[3][i] + (e->flags & 0x80 ? 0 : turned[i]);
            if (e->flags & 0xC0) CopyMat3((const f32*)hero, (f32*)f->mat);
            if ((e->flags & 0x10) && d->hitfxidx < 0) at[1] = 0.05f;
        }
        for (i = 0; i < 3; i++) f->mat[3][i] = at[i];
        if (d->angle != 0) YawMat3((f32*)f->mat, d->angle);
        if (d->pitch != 0) PitchMat3((f32*)f->mat, d->pitch);
        f->life = e->maxlen;
        f->zmod = e->zmod;
        f->alpha = e->alphamod;
        f->color = e->color;
        f->flags = 0x800 | (e->flags & 4 ? 0x80080 : 0) | (e->flags & 0x1000 ? 0x800000 : 0);
        if (d->amount != 0 && d->speed_min > 0) {
            f32 to = s.yaw + (d->type == 2 ? d->angle : 0), speed = (d->speed_min + d->speed_max) / 2;
            f->vel[0] = speed * __builtin_sinf(to);
            f->vel[2] = speed * __builtin_cosf(to);
            f->fall = d->weight;
        }
        if (d->amount != 0 && d->loopfxidx >= 0 && d->loopfxidx < data->numsfx) {
            snprintf(f->then, sizeof f->then, "%.15s", data->sfx[d->loopfxidx].fxdesc);
            f->then_life = d->maxtime;
        }
    }
}

/* the rows of a move (psfx.c PlyrSfxDoDamage) for one frame of its animation; returns 1 while they take the weapon out of the hand */
static int run_rows(int row, int frame, int show, f32 (*hero)[4]) {
    const plyr_data* data = PlayerData[s.num];
    int steps, away = 0;
    for (steps = 0; steps < 32 && data != NULL && row >= 0 && row < data->numdamage; steps++) {
        const plyr_damage* d = &data->damage[row];
        int from = d->startframe < 0 ? 0 : d->startframe, to = d->endframe < 0 || (d->flags & 0x80) ? from : d->endframe;
        row = d->next;
        if ((d->flags & 0x400) && frame >= d->startframe && frame <= (d->endframe < 0 ? d->startframe : d->endframe)) away = 1;
        if (!show || frame < from || frame > to) continue;
        if (d->type == 10) {
            if (d->endframe < 0 && d->delay > 0) {   /* a whole fan at once */
                f32 k;
                for (k = 0; k < 1; k += 1 / d->delay) throw_weapon(hero, d->angle * k, 1.8f);
            } else if (d->endframe < 0 || d->delay <= 0 || fmodf((f32)(frame - from), d->delay) < 1) {
                f32 k = !(d->flags & 0x300) ? 1 : to > from ? (f32)(frame - from) / (to - from) : 1;
                throw_weapon(hero, d->angle * (d->flags & 0x200 ? 1 - k : k), 1.8f);
            }
        } else if (d->type != 0 && d->type != 5) {
            show_sfx(d->fxidx, d, hero);
        }
    }
    return away;
}
static int move_rows(int frame, int show, f32 (*hero)[4]) {   /* pmotion.c */
    const plyr_data* d = PlayerData[s.num];
    if (d == NULL) return 0;
    switch (s.act) {
    case P_ATTACK_PWRA_THROW: return run_rows(d->turboAthrow, frame, show, hero);
    case P_ATTACK_PWRC: return run_rows(d->turboC1, frame, show, hero) | run_rows(d->turboC2, frame, show, hero);
    case P_COMBO_ACTIVE1: return run_rows(d->combo1, frame, show, hero);
    case P_COMBO_ACTIVE3: return run_rows(d->combo2, frame, show, hero);
    }
    return 0;
}
/* what the frames of the move that passed since the last picture bring */
static void effects(int frame, f32 (*hero)[4], f32 size) {
    int f;
    if (s.special) special(s.special, hero), s.special = 0;
    if (s.launch > 0) throw_weapon(hero, 0, s.launch), s.launch = 0;
    if (s.lob > 0) throw_potion(hero, s.lob), s.lob = 0;
    for (f = s.seen + 1; f <= frame; f++) {
        if (f == 0 && (s.act == P_USE_MAGIC || s.act == P_THROW_MAGIC)) {   /* sfx.c StartMagicPlayerFX */
            Fx* m = fx_new("MAGICFX", FROM_WEAPONS);
            m->held = m->hand = 1;
            m->flags = 0x880;
            m->node_flags = 0x4000000;
        }
        if (f == 0 && s.act == P_MAGIC_RELEASE) {
            Fx* m;
            if (players[s.num].level >= 75) {   /* the strong ones heal with it */
                m = fx_new("MAGICHEALTH", FROM_WEAPONS);
                m->held = 1;
                m->flags = 0x880;
                m->zmod = -128;
                m->scale = MAGIC_SIZE * size;
            }
            m = fx_new(EffectInfo[MAGIC_FX + (s.magic++ & 3)].name, FROM_WEAPONS);
            m->mat[3][0] = hero[3][0];
            m->mat[3][1] = 0.05f;
            m->mat[3][2] = hero[3][2];
            m->zmod = -128;
            m->scale = MAGIC_SIZE * size;
        }
        move_rows(f, 1, hero);
    }
    if (frame > s.seen) s.seen = frame;
}
/* what is thrown is not in the hand until the next one is taken; staffs, wands and bows stay there */
static int weapon_away(int frame) {
    int type = PlayerModelData[s.num].cur_class & 7, a = s.act;
    if (a == P_THROW_RECOVER || a == P_THROW2_RECOVER || a == P_ATTACK_PWRA_THROW_R || (a >= P_STRAFE_ATKF && a <= P_STRAFE_ATKR2 && frame < 2))
        return (type & 3) != 2 && type != 3;
    return move_rows(frame, 0, NULL);
}
static void shadow(mbnode* scene, const f32* at) {
    s32 geo = (s32)(sptr)PlayerModelData[s.num].arena, i = MBOX_FindObject_Sub("SHADOWL1", geo, geo, -1);
    mbnode* n = i < 0 ? NULL : MBNewObject(i, (void*)unitmat, scene, 0x880);
    if (n == NULL) return;
    n->mat[3][0] = at[0];
    n->mat[3][1] = 0.03f;
    n->mat[3][2] = at[2];
    n->zmod = -0x24;
}
/* what is there of an effect from picture to picture */
static int fx_make(int i, atreeheader* model) {
    Fx* f = &s_fx[i];
    struct atree* t = &s_fx_tree[i];
    if (AnimDataNum + 256 > AnimDataMax || AtreeNumNodes + 256 > AnodeMax) return 0;
    f->node = MBNewNode(s_park, (const f32*)unitmat, 1);
    if (f->node == NULL) return 0;
    if (f->spray != NULL) {   /* psfx.c PsfxDoParticle */
        const plyr_sfx* e = f->spray;
        f32 rate = 30 * e->radius;
        mbnode* p = MBNewPsysDefault((void*)unitmat, f->node, 0, 1);
        if (p == NULL) return 0;
        if ((e->flags & 0x0F000000) != 0x02000000) MBPsysSetEAngle(p, 360);
        if (e->scale != 1) MBPsysScalePParm(p, 4, e->scale);
        MBPsysSetERate4(p, rate, rate, rate, rate);
        MBPsysSetETime(p, e->maxlen, 0.034f);
        if ((e->flags & 0x0F000000) == 0x02000000) MBPsysSetPTime(p, 0.2f, 0);
        else MBPsysSetPTime(p, 0.5f, 0.5f);
        p->mat[3][0] = e->offset[0];
        p->mat[3][1] = e->offset[1];
        p->mat[3][2] = e->offset[2];
        MBPsysSetPSpeed(p, 0.01f * e->alphamod);
        MBPsysSetPTex(p, texture(e->fxdesc));
        return 1;
    }
    memset(t, 0, sizeof *t);
    t->root = AtreeInitSub(model, t, NULL, f->flags, 0);
    if (t->root == NULL) return 0;
    MBNodeSetParent(t->root->node, f->node);
    if (f->scale != 1) MBTreeSetScale(f->node, f->scale, f->scale, f->scale);
    if (f->node_flags) MBTreeSetFlags(f->node, f->node_flags, 0);
    MBTreeSetZMod(f->node, f->zmod, 1);
    if (f->alpha) MBTreeSetAlpha(f->node, f->alpha, 1);
    if (f->from == FROM_SFX) MBTreeSetAmbientAdd(t->root->node, 0x1FF, 1);
    if (f->color != ~0u) MBTreeSetColor(t->root->node, f->color, 1);
    return 1;
}
/* a thrown weapon hits a wall or the floor */
static void fx_hit(int i) {
    f32 at[3];
    int hit = s_fx[i].hit, k;
    Fx* f;
    for (k = 0; k < 3; k++) at[k] = s_fx[i].mat[3][k];
    fx_over(i);
    if (hit <= 0 || fx_model(EffectInfo[hit].name, FROM_WEAPONS) == NULL) return;
    f = fx_new(EffectInfo[hit].name, FROM_WEAPONS);
    for (k = 0; k < 3; k++) f->mat[3][k] = at[k];
    f->flags = 0x880;
    f->zmod = EffectInfo[hit].a;
    f->alpha = EffectInfo[hit].b;
    if (hit >= MAGIC_FX && hit < MAGIC_FX + 4) {   /* a thrown potion */
        f->scale = MAGIC_SIZE;
        f->zmod = -128;
        f->mat[3][1] = 0.05f;
    }
}
/* the streaks behind what flies (sfx.c UpdateFXStreak) */
static PolyContext* streaks(f32 (*cam)[4]) {
    static PolyContext list;
    static PolyHeader head;
    static PolyInstance poly[FXS];
    static PolyVert vert[FXS * 4];
    s32 tex = MBOX_FindTexture("WEP_STREAK", NULL);
    const PlayerModelSlot* slot = &PlayerModelData[s.num];
    f32 forward = PlayerData[s.num] != NULL ? PlayerData[s.num]->streakfwdmul / 30 : 0;
    int i, k, n = 0;
    memset(&list, 0, sizeof list);
    memset(&head, 0, sizeof head);
    list.pass = 10;
    list.header = &head;
    head.vertlist = vert;
    for (i = 0; i < FXS && tex > 0; i++) {
        const Fx* f = &s_fx[i];
        PolyInstance* p = &poly[n];
        f32 c[3], out[4][3], age = (f32)(host_seconds() - f->began), len;
        s32 alpha;
        if (!f->name[0] || f->streak <= 0 || f->over > 0 || f->node == NULL) continue;
        c[0] = f->vel[1] * cam[2][2] - f->vel[2] * cam[2][1];
        c[1] = f->vel[2] * cam[2][0] - f->vel[0] * cam[2][2];
        c[2] = f->vel[0] * cam[2][1] - f->vel[1] * cam[2][0];
        len = __builtin_sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
        if (len < 0.01f) continue;
        {
            f32 speed = __builtin_sqrtf(f->vel[0] * f->vel[0] + f->vel[1] * f->vel[1] + f->vel[2] * f->vel[2]), wide = len / speed;
            if (wide < 0.25f) wide = 0.25f;   /* seen from behind */
            for (k = 0; k < 3; k++) c[k] *= wide / len;
        }
        if (age > 0.5f * f->streak) age = 0.5f * f->streak;
        for (k = 0; k < 3; k++) {
            f32 to = f->mat[3][k] + f->vel[k] * forward, from = f->mat[3][k] - f->vel[k] * age;
            out[0][k] = from + c[k] * 0.1f * f->streak;
            out[1][k] = to + c[k] * 0.8f * f->streak;
            out[2][k] = to - c[k] * 0.8f * f->streak;
            out[3][k] = from - c[k] * 0.1f * f->streak;
        }
        memset(p, 0, sizeof *p);
        p->verts = &vert[n * 4];
        p->header = &head;
        MBPolyInstUpdateVerts(p, 4, out[0]);
        MBPolyInstUpdateTex(p, tex);
        alpha = streak_alpha[slot->cur_class & 7] + (f->scale > 1.5f ? 0x40 : 0);
        MBPolyInstSetColorAlpha(p, streak_color[slot->cur_pad], alpha > 0xFF ? 0xFF : alpha);
        if (n > 0) poly[n - 1].next = p;
        n++;
    }
    if (n == 0) return &list;
    head.polys = poly;
    head.numverts = head.maxverts = n * 4;
    return &list;
}
/* moves them on and hangs them where they belong for this picture */
static void fx_place(mbnode* scene, mbnode* hero, struct atree* tree, const HeroParts* parts) {
    double now = host_seconds();
    int i, k;
    if (s_generation != pc_tree_generation) {   /* all of it is gone with the level */
        memset(s_fx, 0, sizeof s_fx);
        s_park = NULL;
        s_generation = pc_tree_generation;
    }
    if (s_park == NULL) {
        s_park = MBNewNode(NULL, (const f32*)unitmat, 1);
        if (s_park == NULL) return;
        s_park->flags |= 2;
    }
    for (i = 0; i < FXS; i++) {
        Fx* f = &s_fx[i];
        atreeheader* model = NULL;
        const atreeseq* q;
        mbnode* parent = scene;
        f32 dt = (f32)(now - f->last), age = (f32)(now - f->began), each = 1, all = 1;
        if (!f->name[0]) continue;
        if (f->over > 0 && now >= f->over) {
            fx_end(i);
            continue;
        }
        f->last = now;
        if (f->over <= 0) {
            if (f->spray == NULL) {
                model = fx_model(f->name, f->from);
                if (model == NULL) {
                    fx_end(i);
                    continue;
                }
                q = model->seq;
                each = q->framerate > 0 ? q->framerate / 900.0f : 1 / 30.0f;
                all = each * (q->numframes > 0 ? q->numframes : 30);
            }
            if (age >= (f->life > 0 ? f->life : all)) {
                Fx old = *f, *g;
                fx_over(i);
                if (!old.then[0]) {
                    if (!f->name[0]) continue;   /* else its last particles */
                } else {
                    g = fx_new(old.then, old.from);
                    memcpy(g->mat, old.mat, sizeof g->mat);
                    memcpy(g->vel, old.vel, sizeof g->vel);
                    g->held = old.held;
                    g->life = old.then_life;
                    g->fall = old.fall;
                    g->scale = old.scale;
                    g->zmod = old.zmod;
                    g->alpha = old.alpha;
                    g->flags = old.flags;
                    g->color = old.color;
                    i = -1;   /* all again: it can be anywhere in the list */
                    continue;
                }
            }
        }
        if (f->over <= 0) {
            for (k = 0; k < 3; k++) f->mat[3][k] += f->vel[k] * dt;
            if (f->fall != 0) {
                f->vel[1] -= f->fall * dt;
                if (f->mat[3][1] < 0.1f) {
                    f->mat[3][1] = 0.1f;
                    f->vel[0] = f->vel[1] = f->vel[2] = f->fall = f->spin = 0;
                    if (f->hit > 0) {
                        fx_hit(i);
                        i = -1;
                        continue;
                    }
                }
            }
            if (f->on > 0 && f->mate != 0 && (s_fx[f->on - 1].began != f->mate || s_fx[f->on - 1].over > 0 || !s_fx[f->on - 1].name[0])) {
                fx_end(i);   /* what it flew with is gone */
                continue;
            }
            if (f->bounce > 0 && !f->held && (f->mat[3][2] > 8.5f || f->mat[3][0] > 14 || f->mat[3][0] < -14)) {
                f->bounce--;
                if (f->mat[3][2] > 8.5f) f->vel[2] = -f->vel[2], f->mat[3][2] = 8.5f;
                else f->vel[0] = -f->vel[0], f->mat[3][0] = f->mat[3][0] > 0 ? 14 : -14;
                CopyMat3((const f32*)unitmat, (f32*)f->mat);
                YawMat3((f32*)f->mat, __builtin_atan2f(f->vel[0], f->vel[2]));
                f->fall = 0;
                f->vel[1] = 0;
            }
            if (!f->held && (f->mat[3][2] > 8.5f || f->mat[3][0] > 14 || f->mat[3][0] < -14)) {   /* the walls */
                fx_hit(i);
                i = -1;
                continue;
            }
            if (f->spin != 0) PitchMat3((f32*)f->mat, f->spin * dt);
            if (f->node == NULL && !fx_make(i, model)) {
                fx_end(i);
                continue;
            }
            if (s_fx_tree[i].root != NULL) {
                if (f->seq > 0) {
                    q = &s_fx_tree[i].animinfo.seqheader[f->seq];
                    each = q->framerate > 0 ? q->framerate / 900.0f : 1 / 30.0f;
                    all = each * (q->numframes > 0 ? q->numframes : 30);
                }
                pc_animate_tree(&s_fx_tree[i], f->seq, fmodf((f32)(now - f->began), all) / each);
            }
        }
        if (f->held) {
            parent = hero;
            if (f->hand == 1 && parts->hand != NULL) parent = parts->hand;
            if (f->hand == 2 && parts->weapon != NULL) parent = parts->weapon->parent;
            if (f->hand == 3 && ((mbnode*)tree->root->node)->child != NULL) parent = ((mbnode*)tree->root->node)->child;
            if (f->at[0]) parent = pc_hero_node(s.num, tree, f->at);
            if (parent == NULL) parent = hero;
        }
        if (f->on > 0 && s_fx[f->on - 1].node != NULL && s_fx[f->on - 1].began <= f->began) {   /* where that one is */
            const Fx* g = &s_fx[f->on - 1];
            memcpy(f->mat, g->mat, sizeof f->mat);
            parent = g->held ? hero : scene;
        }
        {   /* the size stays as it is */
            f32 (*m)[4] = f->mat;
            CopyMat4((const f32*)m, (f32*)f->node->mat);
        }
        MBNodeSetParent(f->node, parent);
    }
}
static void fx_put_away(void) {
    int i;
    for (i = 0; i < FXS; i++)
        if (s_fx[i].node != NULL) MBNodeSetParent(s_fx[i].node, s_park);
}
/* the flash on the hero's skin (sfx.c DoProcessSkinFX) */
static void skin(mbnode* hero, mbnode* weapon) {
    f32 at;
    s32 flags, metal = ON(I_GOLD) ? TextureGold : ON(I_SILVER) ? TextureSilver : 0;
    if (metal > 0) {   /* Invulnerable */
        flags = weapon != NULL ? weapon->flags : 0;
        if (weapon != NULL) weapon->flags |= 0x10;
        MBTreeSetAltTex(hero, -4, metal, 1);
        MBTreeSetAmbientAdd(hero, 999, 1);
        if (weapon != NULL) weapon->flags = flags;
    }
    if (s.skin.times <= 0 || s.skin.frames <= 0 || s.skin.tex <= 0) return;
    at = (f32)((host_seconds() - s.skin.began) / s.skin.each);
    if (at >= s.skin.frames * s.skin.times) {
        s.skin.times = 0;
        return;
    }
    flags = weapon != NULL ? weapon->flags : 0;
    if (weapon != NULL) weapon->flags |= 0x10;
    MBTreeSetAltTex(hero, -4, s.skin.tex + (s32)fmodf(at, s.skin.frames), 1);
    MBTreeSetAmbientAdd(hero, 999, 1);
    if (weapon != NULL) weapon->flags = flags;
}
/* pictures that move on the models: in a level the game does it */
static void textures(int first) {
    if (game_mode != MA_TITLESCREEN) return;
    if (weapon_model >= 0 && weapon_anim != NULL) {
        if (first) InitTexMods((atreelist*)weapon_anim, weapon_model);
        DoTexMods((atreelist*)weapon_anim);
    }
    if (powerup_model >= 0 && powerup_anim != NULL && pc_items_trying()) {
        static int begun;
        if (first || !begun) InitTexMods((atreelist*)powerup_anim, powerup_model);
        begun = 1;
        DoTexMods((atreelist*)powerup_anim);
    }
    if (!first) DoPlayerTexMods(s.num);
}


void hero_view_render(void) {
    static int room_w, room_h;
    static PBWINDOW win;
    static MBWINDOW mbwin;
    struct atree tree;
    HeroParts parts;
    mbnode *hero, *next, *weapon, *glow, *scene;
    PolyContext* polys;
    f32 cam[4][4], pos[3], size, sn = __builtin_sinf(CAM_DOWN), cs = __builtin_cosf(CAM_DOWN);
    f32 frame = 0;
    s32 lights = pb_do_poslights, seq;
    if (host_frame_number() - s.frame > 1 || s.failed) {
        if (s_park != NULL) fx_none();
        return;
    }
    hero = pc_hero_copy(s.num, &tree, &parts);
    if (hero == NULL) {
        s.failed = 1;
        host_log("hero window: no model of player %d here\n", s.num + 1);
        return;
    }
    weapon = parts.weapon;
    glow = parts.glow;
    size = pc_hero_height(s.num);
    size = size > 0 ? inside(size / TALL, 0.85f, 1.6f) : 1;
    pc_psys_ready();
    if (!s.made) textures(1);
    textures(0);
    win = *pbg->cwin_p;
    mbwin = *MboxWinPtr;
    pbg->cwin_p->left = pbg->cwin_p->right = pbg->cwin_p->top = pbg->cwin_p->bottom = 0;
    pbg->cwin_p->view_angle_horiz = VIEW_ANGLE;
    memset(cam, 0, sizeof cam);
    cam[0][0] = cam[3][3] = 1.0f;
    cam[1][1] = cam[2][2] = cs;
    cam[1][2] = sn;
    cam[2][1] = -sn;
    pos[0] = 0.0f;
    pos[1] = CAM_UP * size;
    pos[2] = -CAM_BACK * size;
    pb_do_poslights = 0;
    pbProjCalc();
    MBCameraUpdate(pos, (f32*)cam);
    pbWinSetup();
    InitFrontFaceYaw(&MboxWinPtr->worldcammat.mat[8]);
    if (room_w != g_view_w || room_h != g_view_h) {
        unsigned char* px = (unsigned char*)malloc(g_view_w * g_view_h * 4);
        room_w = g_view_w;
        room_h = g_view_h;
        if (px != NULL) {
            padart_draw_room(g_view_w, g_view_h, CAM_UP, CAM_BACK, CAM_DOWN, __builtin_tanf(VIEW_ANGLE * PI / 360) * 448 / 640, px);
            gfx_icon_picture_size(ICON_ROOM, g_view_w, g_view_h, px);
            free(px);
        }
    }
    YawMat3((f32*)hero->mat, s.yaw);
    hero->mat[3][0] = s.x * size;
    hero->mat[3][1] = 0;
    hero->mat[3][2] = s.z * size;
    learn(&tree);
    seq = sequence(&frame);
    if (seq >= 0) pc_animate_tree(&tree, seq, frame);
    if (ON(I_LEVITATE)) ((mbnode*)tree.root->node)->mat[3][1] += 1.5f;
    if (ON(I_GROWTH)) MBTreeSetScale(hero, 1.3f, 1.3f, 1.3f);
    scene = MBNewNode(NULL, (const f32*)unitmat, 1);
    MBNodeSetParent(hero, scene);
    if (glow != NULL && ((s.in.held & HERO_TURBO) || s.act == P_ATTACK_PWRC)) MBTreeClearFlags(glow, 2, 0);
    effects((s32)frame, (f32(*)[4])hero->mat, size);
    if (weapon != NULL && weapon_away((s32)frame)) MBTreeSetFlags(weapon, 2, 0);
    shadow(scene, hero->mat[3]);
    skin(hero, weapon);
    if (ON(I_INVISIBLE)) MBTreeSetAlpha(hero, 0xA0, 1);
    if (wear(&tree, &parts) && weapon != NULL) MBTreeSetFlags(weapon, 2, 0);
    pc_psys_clock(1);   /* a menu stops the game's time, and its particles with it */
    fx_place(scene, hero, &tree, &parts);
    polys = streaks(cam);
    {
        f32 y = 2.4f * size - pos[1], z = hero->mat[3][2] - pos[2], on = z * cs - y * sn, up = y * cs + z * sn;
        f32 k = __builtin_tanf(VIEW_ANGLE * PI / 360), high = k * 448 / 640;
        s.at_x = 0.5f + hero->mat[3][0] / (on * high * g_view_w / g_view_h) / 2;
        s.at_y = 0.5f - up / (on * high) / 2;
    }
    if (gfx_view_begin(ICON_ROOM)) {
        next = scene->next;
        scene->next = NULL;
        pc_tree_draw_world(scene, polys);
        scene->next = next;
        gfx_view_end(ICON_HERO);
        if (!s.made) host_log("hero window: player %d\n", s.num + 1);
        s.made = 1;
    }
    pc_psys_clock(0);
    fx_put_away();
    particles(hero->child, 7);   /* its own ones would stay in the level */
    AtreeDelete(&tree);
    MBRemoveNode(scene, 1);
    pb_do_poslights = lights;
    *MboxWinPtr = mbwin;   /* the game goes on with its own camera */
    *pbg->cwin_p = win;
    pbWinSetup();
    InitFrontFaceYaw(&MboxWinPtr->worldcammat.mat[8]);
}
