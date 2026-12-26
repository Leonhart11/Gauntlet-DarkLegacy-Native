/* Party Cameras (see party.h) */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/camera.h"
#include "code/game/bosscam.h"
#include "code/game/newcam.h"
#include "code/game/mathfunc.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/player.h"
#include "code/game/enemy.h"
#include "code/game/items.h"
#include "code/game/options.h"
#include "game/gamemode.h"
#include "game/pbwindow.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_window.h"
#include "code/mb/pb_tree.h"
#include "code/mb/pb_window.h"
#include "coop.h"
#include "party.h"
#include "cols.h"
#include "net_game.h"
#include "spectate.h"
#include "host.h"

#define NPLAYERS 8
#define PI 3.14159265f
#define BACK_INSIDE 0.6f      /* back with the group: everyone would be inside this part of the widest main view ... */
#define BACK_EDGE 1.2f        /* ... and the hero is at least about to come into it ... */
#define BACK_SECONDS 0.3f     /* ... for this long */
#define SETTLE_SECONDS 1.0f   /* the main camera has this long to take them in again */
#define LEFT_OUTSIDE 1.15f    /* left behind (a lift, a teleporter): outside this much of it, as long */
#define OPEN_SECONDS 0.3f
#define PUSH 0.25f            /* the stick has to be moved this much to leave: a shove from an enemy is not enough */
#define JOIN_DIST 16.0f       /* two lone heroes this close share a window ... */
#define SPLIT_DIST 24.0f      /* ... until they are this far apart */
#define REACH 50.0f           /* what is this near a lone hero is awake (items.c debugcam_item_dist_sq: 50 too) */
#define TURN_SECONDS 1.7f     /* the level's own cameras turn this long */

typedef struct {
    s32 apart;
    s32 with;            /* the lone hero whose window this one shares, or its own number */
    f32 edge_time;       /* how long the hero has been back inside, or left outside; below 0: just back */
    f32 open;            /* the window: 0 closed, 1 open */
    s32 transmitter;     /* the level camera that sets the direction */
    f32 turn;            /* seconds left of the turn to it */
    f32 at, width;       /* where the window is: distance from its side of the screen and width, in panels */
    s32 right;           /* ... and the side: 0 left, 1 right */
    struct newcam cam;
} View;

static View s_v[NPLAYERS];
static s32 s_base_slots = 25;
static const unsigned char s_rgb[NUM_COLORS][3] = {{232, 200, 64}, {80, 128, 240}, {224, 64, 56}, {72, 200, 80},
                                                     {40, 200, 192}, {168, 64, 200}, {240, 112, 32}, {236, 236, 236}};

static s32 counts(s32 i) {   /* as newcam.c CamIsPlayerValid: the main camera looks at this hero */
    const Player* p = &players[i];
    return !net_camera_skips(i) && !(p->hud_flags & 0x20) && (p->state == 1 || p->state == 4);
}

static s32 group_size(void) {
    s32 i, n = 0;
    for (i = 0; i < NPLAYERS; i++) {
        n += counts(i) && !s_v[i].apart;
    }
    return n;
}

/* ordinary play under the shared camera: no boss, no camera cut, no level start */
static s32 playing(void) {
    return game_mode == MG_PLAY && newcam_mode == 2 && StdCam != NULL && start_of_stage == 0 && end_of_stage == 0 &&
           cam_wait == 0 && level_data != NULL && level_data->camera != NULL;
}

void party_reset(void) {
    memset(s_v, 0, sizeof s_v);
}

int party_apart(int num) {
    return s_v[num].apart;
}

static f32 wrap(f32 a) {
    while (a > PI) {
        a -= 2.0f * PI;
    }
    while (a <= -PI) {
        a += 2.0f * PI;
    }
    return a;
}

/* ---- the main group ---- */

/* how far out of the widest main view (its middle 0, its edge 1) a hero stands when it looks at `attn`; behind the
 * camera counts as far out */
static f32 out_of_view(const Player* p, const NcVec3* attn) {
    const f32* m = (const f32*)StdCam;
    f32 d[3], x, y, z;
    d[0] = p->pos[0] - (attn->x - StdCam->lookdir.x * StdCam->cur_max_dist);
    d[1] = p->pos[1] - (attn->y - StdCam->lookdir.y * StdCam->cur_max_dist);
    d[2] = p->pos[2] - (attn->z - StdCam->lookdir.z * StdCam->cur_max_dist);
    x = d[0] * m[0] + d[1] * m[1] + d[2] * m[2];
    y = d[0] * m[4] + d[1] * m[5] + d[2] * m[6];
    z = d[0] * m[8] + d[1] * m[9] + d[2] * m[10];
    if (z < 1.0f) {
        return 100.0f;
    }
    x = __builtin_fabsf(x) / (z * MboxWinPtr->hvam);
    y = __builtin_fabsf(y) / (z * MboxWinPtr->vvam);
    return x > y ? x : y;
}

/* the same for everyone once the lone hero is back: the main camera then looks at the middle between them */
static f32 out_together(s32 num) {
    const Player* p = &players[num];
    NcVec3 mid;
    f32 out, o;
    s32 i;
    mid.x = 0.5f * (StdCam->attn.x + p->col_pos[0]);
    mid.y = 0.5f * (StdCam->attn.y + p->col_pos[1]);
    mid.z = 0.5f * (StdCam->attn.z + p->col_pos[2]);
    out = out_of_view(p, &mid);
    for (i = 0; i < NPLAYERS; i++) {
        if (counts(i) && !s_v[i].apart) {
            o = out_of_view(&players[i], &mid);
            out = o > out ? o : out;
        }
    }
    return out;
}

static s32 is_back(s32 num) {
    return group_size() > 0 && out_of_view(&players[num], &StdCam->attn) < BACK_EDGE && out_together(num) < BACK_INSIDE;
}

static s32 find_transmitter(const f32* pos, s32 cur) {
    s32 i, best = cur;
    f32 d, min = 0.0f;
    if (cur >= 0 && cur < NumTransmitters) {
        const f32* t = Transmitters[cur].pos;
        /* the original's hysteresis: another one has to be clearly nearer (2/3 of the distance) */
        min = 0.4444f * ((pos[0] - t[0]) * (pos[0] - t[0]) + (pos[1] - t[1]) * (pos[1] - t[1]) + (pos[2] - t[2]) * (pos[2] - t[2]));
    }
    for (i = 0; i < NumTransmitters; i++) {
        const f32* t = Transmitters[i].pos;
        if (Transmitters[i].attract != 0 || i == cur) {
            continue;
        }
        d = (pos[0] - t[0]) * (pos[0] - t[0]) + (pos[1] - t[1]) * (pos[1] - t[1]) + (pos[2] - t[2]) * (pos[2] - t[2]);
        if (best < 0 || d < min) {
            min = d;
            best = i;
        }
    }
    return best;
}

static f32 window_dist(void) {
    return 0.75f * level_data->camera->minrad;
}

static void look(struct newcam* cam) {
    YawVec3(fvector, &cam->lookdir.x, -cam->yaw);
    PitchVec3(&cam->lookdir.x, &cam->lookdir.x, -cam->pitch);
    cam->pos.x = cam->attn.x - cam->lookdir.x * cam->dist;
    cam->pos.y = cam->attn.y - cam->lookdir.y * cam->dist;
    cam->pos.z = cam->attn.z - cam->lookdir.z * cam->dist;
    CamLookInDir(&cam->lookdir.x, cam);
}

static void leave(s32 num) {
    View* v = &s_v[num];
    const Player* p = &players[num];
    v->apart = 1;
    v->with = num;
    v->edge_time = 0.0f;
    v->transmitter = Cur3DTransmitter;
    v->turn = 0.0f;
    v->cam = *StdCam;   /* the window starts with the main camera's direction */
    v->cam.attn.x = p->col_pos[0];
    v->cam.attn.y = p->col_pos[1];
    v->cam.attn.z = p->col_pos[2];
    v->cam.dist = window_dist();
    look(&v->cam);
    host_log("party cameras: player %d leaves the main view\n", (int)num + 1);
}

int party_leaves(int num, const float* dpos) {
    const Player* p = &players[num];
    s32 i;
    if (s_v[num].apart || s_v[num].edge_time < 0.0f) {
        return 1;
    }
    if (PlayerControl[num].joymag < PUSH || !g_coop.party_cameras || !playing() || !counts(num) || group_size() < 2) {
        return 0;
    }
    /* the same four planes as NewCamLimitPlayerDpos, which stops the hero in the original game */
    for (i = 0; i < 4; i++) {
        const NcVec3* n = &StdCam->normal[i].normal;
        const f32* at = i == 3 ? p->pos : p->col_pos;
        f32 x = at[0] + dpos[0] - (StdCam->attn.x - StdCam->lookdir.x * StdCam->cur_max_dist);
        f32 y = at[1] + dpos[1] - (StdCam->attn.y - StdCam->lookdir.y * StdCam->cur_max_dist);
        f32 z = at[2] + dpos[2] - (StdCam->attn.z - StdCam->lookdir.z * StdCam->cur_max_dist);
        if (x * n->x + y * n->y + z * n->z > 0.0f && dpos[0] * n->x + dpos[1] * n->y + dpos[2] * n->z > 0.0f) {
            leave(num);
            return 1;
        }
    }
    return 0;
}

/* nobody is left in the main group: the lone hero nearest to it takes the main camera, as their window shows it */
static void take_main_camera(void) {
    s32 i, best = -1;
    f32 d, min = 0.0f;
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        if (!s_v[i].apart || !counts(i)) {
            continue;
        }
        d = (p->pos[0] - StdCam->attn.x) * (p->pos[0] - StdCam->attn.x) + (p->pos[2] - StdCam->attn.z) * (p->pos[2] - StdCam->attn.z);
        if (best < 0 || d < min) {
            best = i;
            min = d;
        }
    }
    if (best >= 0) {
        const struct newcam* c = &s_v[best].cam;
        StdCam->yaw = c->yaw;
        StdCam->pitch = c->pitch;
        StdCam->attn = c->attn;
        StdCam->dist = c->dist;
        for (i = 0; i < 9; i++) {
            StdCam->histAttnPos[i] = c->attn;
            StdCam->histDist[i] = c->dist;
        }
        Cur3DTransmitter = s_v[best].transmitter;
        StdCam->lastTransmitter = -1;   /* the turn starts again from here */
        s_v[best].apart = 0;
        s_v[best].open = 0.0f;
        host_log("party cameras: player %d takes the main camera\n", (int)best + 1);
    }
}

/* the main camera stands by this hero from one frame to the next (spectate.c) */
void party_look_at(int num) {
    const Player* p = &players[num];
    s32 i, t;
    if (!playing()) {
        return;
    }
    s_v[num].apart = 0;
    s_v[num].open = 0.0f;
    s_v[num].edge_time = -SETTLE_SECONDS;
    t = find_transmitter(p->pos, -1);
    if (t >= 0) {
        StdCam->yaw = wrap(Transmitters[t].pyr[1] - PI);
        StdCam->pitch = -Transmitters[t].pyr[0];
        if (StdCam->pitch > -level_data->camera->minpitch) {
            StdCam->pitch = -level_data->camera->minpitch;
        }
        Cur3DTransmitter = t;
    }
    StdCam->attn.x = p->col_pos[0];
    StdCam->attn.y = p->col_pos[1];
    StdCam->attn.z = p->col_pos[2];
    StdCam->dist = window_dist();
    for (i = 0; i < 9; i++) {
        StdCam->histAttnPos[i] = StdCam->attn;
        StdCam->histDist[i] = StdCam->dist;
    }
    StdCam->lastTransmitter = -1;
    look(StdCam);
}

/* ---- the windows ---- */

static f32 hero_dist(s32 a, s32 b) {
    f32 x = players[a].pos[0] - players[b].pos[0], y = players[a].pos[1] - players[b].pos[1], z = players[a].pos[2] - players[b].pos[2];
    return __builtin_sqrtf(x * x + y * y + z * z);
}

static void share_windows(void) {
    s32 i, j;
    for (i = 0; i < NPLAYERS; i++) {
        s32 was = s_v[i].with;
        if (!s_v[i].apart) {
            continue;
        }
        s_v[i].with = i;
        for (j = 0; j < i; j++) {
            if (s_v[j].apart && s_v[j].with == j && hero_dist(i, j) < (was == j ? SPLIT_DIST : JOIN_DIST)) {
                s_v[i].with = j;
                break;
            }
        }
        if (was != i && s_v[i].with == i && was < NPLAYERS && s_v[was].apart) {
            s_v[i].cam = s_v[was].cam;   /* a window of their own again, starting from the shared view */
            s_v[i].transmitter = s_v[was].transmitter;
            s_v[i].turn = s_v[was].turn;
        }
    }
}

/* the heroes in window i: how many, and the middle of them */
static s32 window_heroes(s32 i, f32* mid, f32* panel) {
    s32 j, k, n = 0;
    mid[0] = mid[1] = mid[2] = *panel = 0.0f;
    for (j = 0; j < NPLAYERS; j++) {
        if (s_v[j].apart && s_v[j].with == i) {
            for (k = 0; k < 3; k++) {
                mid[k] += players[j].col_pos[k];
            }
            *panel += j;
            n++;
        }
    }
    if (n > 0) {
        mid[0] /= n;
        mid[1] /= n;
        mid[2] /= n;
        *panel /= n;
    }
    return n;
}

static void move_window(s32 i) {
    View* v = &s_v[i];
    struct newcam* cam = &v->cam;
    f32 mid[3], panel, k, yaw, pitch, dist;
    s32 n = window_heroes(i, mid, &panel), t;
    if (n == 0) {
        return;
    }
    t = find_transmitter(mid, v->transmitter);
    if (t != v->transmitter) {
        v->transmitter = t;
        v->turn = TURN_SECONDS;
    }
    if (v->turn > 0.0f && t >= 0) {
        yaw = wrap(Transmitters[t].pyr[1] - PI);
        pitch = -Transmitters[t].pyr[0];
        if (pitch > -level_data->camera->minpitch) {
            pitch = -level_data->camera->minpitch;
        }
        k = SPF < v->turn ? SPF / v->turn : 1.0f;
        cam->yaw = wrap(cam->yaw + k * wrap(yaw - cam->yaw));
        cam->pitch = wrap(cam->pitch + k * wrap(pitch - cam->pitch));
        v->turn -= SPF;
    }
    k = 1.0f - __builtin_expf(-8.0f * SPF);
    cam->attn.x += k * (mid[0] - cam->attn.x);
    cam->attn.y += k * (mid[1] - cam->attn.y);
    cam->attn.z += k * (mid[2] - cam->attn.z);
    dist = window_dist() * (n > 1 ? 1.35f : 1.0f);
    cam->dist += k * (dist - cam->dist);
    look(cam);
}

/* the windows stand in the lower corners, beside the main group: heroes 1 and 2 left, 3 and 4 right (the first and second
 * half of the columns with more), the first one at the very side. One alone on its side is wider; more than two on a
 * side share its half of the picture. */
static void place_windows(void) {
    s32 i, side, n, k;
    f32 half = 0.5f * (pc_cols_count() - 1), room = 2.0f * gfx_wide_factor() / gfx_panel_scale(), share;
    f32 at, width, mid[3], panel, ease = 1.0f - __builtin_expf(-10.0f * SPF);
    for (i = 0; i < NPLAYERS; i++) {
        if (s_v[i].open > 0.0f && s_v[i].apart && window_heroes(i, mid, &panel) > 0) {
            s_v[i].right = panel > half;
        } else if (s_v[i].open == 0.0f) {
            s_v[i].right = i > half;
        }
    }
    for (side = 0; side < 2; side++) {
        n = 0;
        for (i = 0; i < NPLAYERS; i++) {
            n += s_v[i].right == side && s_v[i].open > 0.0f;
        }
        at = 0.0f;
        share = n > 0 ? (room - 0.05f * n) / n : 1.0f;
        share = share < 0.3f ? 0.3f : share > 1.0f ? 1.0f : share;
        for (k = 0; k < NPLAYERS; k++) {
            i = side ? NPLAYERS - 1 - k : k;
            if (s_v[i].right != side || s_v[i].open <= 0.0f) {
                s_v[i].width = s_v[i].open > 0.0f ? s_v[i].width : 0.0f;
                continue;
            }
            width = n > 1 ? share : window_heroes(i, mid, &panel) > 1 ? 1.7f : 1.4f;
            if (s_v[i].width == 0.0f) {   /* it opens here */
                s_v[i].at = at;
                s_v[i].width = width;
            }
            s_v[i].at += ease * (at - s_v[i].at);
            s_v[i].width += ease * (width - s_v[i].width);
            at += width + 0.05f;
        }
    }
}

void party_frame(void) {
    s32 i, target;
    if (!playing()) {
        return;
    }
    for (i = 0; i < NPLAYERS; i++) {
        View* v = &s_v[i];
        if (!counts(i)) {
            if (v->apart && players[i].state != 1 && players[i].state != 4 && players[i].state != 8) {
                v->apart = 0;   /* out of play */
            }
            continue;
        }
        if (v->edge_time < 0.0f) {
            v->edge_time = v->edge_time + SPF > 0.0f ? 0.0f : v->edge_time + SPF;
            continue;
        }
        if (v->apart ? is_back(i) : g_coop.party_cameras && group_size() > 1 && out_of_view(&players[i], &StdCam->attn) > LEFT_OUTSIDE) {
            v->edge_time += SPF;
            if (v->edge_time >= BACK_SECONDS) {
                if (v->apart) {
                    v->apart = 0;
                    v->edge_time = -SETTLE_SECONDS;
                    host_log("party cameras: player %d is back in the main view\n", (int)i + 1);
                } else {
                    leave(i);
                }
            }
        } else {
            v->edge_time = 0.0f;
        }
    }
    if (group_size() == 0) {
        take_main_camera();
    }
    share_windows();
    for (i = 0; i < NPLAYERS; i++) {
        View* v = &s_v[i];
        f32 step = SPF / OPEN_SECONDS;
        if (v->apart && v->with == i) {
            v->open = v->open + step > 1.0f ? 1.0f : v->open + step;
            move_window(i);
        } else if (v->open > 0.0f) {   /* closing: it still follows the hero */
            v->open = v->open - step < 0.0f ? 0.0f : v->open - step;
            v->cam.attn.x = players[i].col_pos[0];
            v->cam.attn.y = players[i].col_pos[1];
            v->cam.attn.z = players[i].col_pos[2];
            look(&v->cam);
        }
    }
    place_windows();
    /* every separate part of the party has the level's whole number of enemies around it */
    target = party_enemy_slots(ENEMY_SLOTS);
    if (NumEnemies < target) {
        NumEnemies = target;
    }
    while (NumEnemies > target && enemies[NumEnemies - 1].state == 0) {
        NumEnemies--;
    }
}

void party_base_slots(int slots) {
    s_base_slots = slots;
}

int party_enemy_slots(int slots) {
    s32 i, n = s_base_slots * (1 + net_enemy_parts());
    for (i = 0; i < NPLAYERS; i++) {
        if (s_v[i].apart && s_v[i].with == i) {
            n += s_base_slots;
        }
    }
    return n < slots ? n : slots;
}

/* ---- what is around a lone hero ---- */

int party_near(const float* pos, float radius) {
    s32 i;
    f32 reach = radius + REACH;
    if (net_near(pos, radius)) {
        return 1;
    }
    for (i = 0; i < NPLAYERS; i++) {
        const f32* at = players[i].pos;
        if (s_v[i].apart && (pos[0] - at[0]) * (pos[0] - at[0]) + (pos[1] - at[1]) * (pos[1] - at[1]) +
                                    (pos[2] - at[2]) * (pos[2] - at[2]) < reach * reach) {
            return 1;
        }
    }
    return 0;
}

const float* party_focus(const float* pos, const float* attn) {
    s32 i;
    f32 d, min = 0.0f;
    const float* best = NULL;
    for (i = -1; i < NPLAYERS; i++) {
        const float* at = i < 0 ? attn : players[i].col_pos;
        if (i >= 0 && !s_v[i].apart) {
            continue;
        }
        d = (pos[0] - at[0]) * (pos[0] - at[0]) + (pos[1] - at[1]) * (pos[1] - at[1]) + (pos[2] - at[2]) * (pos[2] - at[2]);
        if (best == NULL || d < min) {
            best = at;
            min = d;
        }
    }
    return net_focus(pos, best);
}

const float* party_camera(int num, const float* mat) {
    return s_v[num].apart ? (const float*)&s_v[s_v[num].with].cam : mat;
}

float party_out(int num) {
    return !playing() ? 0.0f : s_v[num].apart ? out_together(num) : out_of_view(&players[num], &StdCam->attn);
}

int party_mouse_aim(int num, float x, float y, float* dx, float* dz) {
    const f32* m;
    f32 cx, cy, right, up;
    s32 w = s_v[num].with;
    if (!s_v[num].apart || s_v[w].width == 0.0f) {
        return 0;
    }
    gfx_subview_center(s_v[w].right, s_v[w].at, s_v[w].width, &cx, &cy);
    m = (const f32*)&s_v[w].cam;
    right = x - cx;
    /* the camera looks down at the floor: the same way up the screen is a longer one along the floor */
    up = (cy - y) / (__builtin_fabsf(m[9]) > 0.3f ? __builtin_fabsf(m[9]) : 0.3f);
    *dx = right * m[0] + up * m[8] / __builtin_sqrtf(m[8] * m[8] + m[10] * m[10] + 1e-6f);
    *dz = right * m[2] + up * m[10] / __builtin_sqrtf(m[8] * m[8] + m[10] * m[10] + 1e-6f);
    return 1;
}

/* ---- drawing ---- */

/* Player Markers: an arrow at the edge of the main view for each hero it does not show, another PC's or one with a
 * window of their own. It fades in, keeps clear of the panels and the windows, and grows a little while they are in need */
static struct { f32 shown, dx, dy; } s_mark[NPLAYERS];
static f32 s_at[NPLAYERS][2];

static void draw_markers(void) {
    const f32* m = (const f32*)&MboxWinPtr->worldcammat;
    f32 k = gfx_wide_factor(), aspect = gfx_aspect(), mid[3] = {0.0f, 0.0f, 0.0f};
    f32 floor_y = 1.12f - 2.0f * gVpScaleY;  /* the panels begin just below */
    s32 i, j, n = 0;
    for (i = 0; i < NPLAYERS; i++) {
        if (counts(i) && !s_v[i].apart) {
            for (j = 0; j < 3; j++) {
                mid[j] += players[i].col_pos[j];
            }
            n++;
        }
    }
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        f32 d[3], x, y, z, dx, dy, t, step, px, py, ey, back;
        s32 out = 0;
        if (g_coop.player_markers && n > 0 && (net_remote(i) || s_v[i].apart) && (p->state == 1 || p->state == 4 || p->state == 8)) {
            for (j = 0; j < 3; j++) {
                d[j] = p->col_pos[j] - m[12 + j];
            }
            x = d[0] * m[0] + d[1] * m[1] + d[2] * m[2];
            y = d[0] * m[4] + d[1] * m[5] + d[2] * m[6];
            z = d[0] * m[8] + d[1] * m[9] + d[2] * m[10];
            if (z > 1.0f) {
                x /= z * MboxWinPtr->hvam * k;
                y /= z * MboxWinPtr->vvam;
            }
            out = z <= 1.0f || __builtin_fabsf(x) > 1.0f || __builtin_fabsf(y) > 1.0f;
            if (out) {
                if (z > 1.0f && __builtin_fabsf(x) < 4.0f && __builtin_fabsf(y) < 4.0f) {
                    dx = x * aspect;
                    dy = y;
                } else {   /* far behind the camera or beside it: the way over the floor from the heroes here */
                    f32 gx = p->col_pos[0] - mid[0] / n, gz = p->col_pos[2] - mid[2] / n;
                    f32 fl = __builtin_sqrtf(m[8] * m[8] + m[10] * m[10] + 1e-6f);
                    dx = gx * m[0] + gz * m[2];
                    dy = (gx * m[8] + gz * m[10]) / fl;
                }
                t = __builtin_sqrtf(dx * dx + dy * dy);
                if (t > 1e-4f) {
                    f32 follow = s_mark[i].shown <= 0.0f ? 1.0f : 1.0f - __builtin_expf(-10.0f * SPF);
                    s_mark[i].dx += (dx / t - s_mark[i].dx) * follow;
                    s_mark[i].dy += (dy / t - s_mark[i].dy) * follow;
                }
            }
        }
        step = SPF / 0.25f;
        s_mark[i].shown += out ? step : -step;
        s_mark[i].shown = s_mark[i].shown > 1.0f ? 1.0f : s_mark[i].shown < 0.0f ? 0.0f : s_mark[i].shown;
        if (s_mark[i].shown <= 0.0f) {
            continue;
        }
        /* from the middle of the view along the arrow to the border it reaches first; in halves of the picture's height */
        dx = s_mark[i].dx;
        dy = s_mark[i].dy;
        ey = 0.5f * (1.0f - floor_y) - 0.13f;
        t = 1e9f;
        if (__builtin_fabsf(dx) > 1e-4f) {
            t = (aspect - 0.13f) / __builtin_fabsf(dx);
        }
        if (__builtin_fabsf(dy) > 1e-4f && ey / __builtin_fabsf(dy) < t) {
            t = ey / __builtin_fabsf(dy);
        }
        px = dx * t;
        py = 0.5f * (1.0f + floor_y) + dy * t;
        for (j = 0; j < NPLAYERS; j++) {   /* above an open window */
            const View* v = &s_v[j];
            f32 cx, cy, hw, top;
            if (v->open <= 0.02f || v->width <= 0.0f) {
                continue;
            }
            gfx_subview_center(v->right, v->at, v->width, &cx, &cy);
            cx = (cx / 256.0f - 1.0f) * 4.0f / 3.0f;
            hw = v->width * (1.0f / 3.0f) * gfx_panel_scale() + 0.13f;
            top = 1.0f - cy / 192.0f + 0.75f * (hw - 0.13f) + 0.13f;
            if (__builtin_fabsf(px - cx) < hw && py < top) {
                py = top;
            }
        }
        for (j = 0; j < i; j++) {          /* two heroes the same way: side by side */
            if (s_mark[j].shown > 0.0f && __builtin_fabsf(s_at[j][0] - px) + __builtin_fabsf(s_at[j][1] - py) < 0.16f) {
                if (__builtin_fabsf(px) > aspect - 0.2f) {
                    py += py > 0.5f * (1.0f + floor_y) ? -0.18f : 0.18f;
                } else {
                    px += px > 0.0f ? -0.18f : 0.18f;
                }
            }
        }
        s_at[i][0] = px;
        s_at[i][1] = py;
        back = p->health < 200.0f ? 1.0f + 0.12f * __builtin_sinf((f32)Time * 8.0f) : 1.0f;
        gfx_marker(px / aspect, py, dx, dy, s_rgb[p->class_id & (NUM_COLORS - 1)], s_mark[i].shown, back);
        if (g_host.headless && host_frame_number() % 60 == 0) {
            host_log("markers: hero %d at %.2f %.2f points %.2f %.2f\n", i + 1, px / aspect, py, dx, dy);
        }
    }
}

extern s32 EnableDrawBlit, EnableDrawFont;

void party_draw(void) {
    static PBWINDOW win;
    static MBWINDOW mbwin;
    s32 i, blit = EnableDrawBlit, font = EnableDrawFont, drawn = 0;
    if (game_mode != MG_PLAY || end_of_stage != 0 || start_of_stage != 0 || paused != 0 || help != 0 || trig_cam_active != 0) {
        memset(s_mark, 0, sizeof s_mark);
        return;
    }
    if (newcam_mode != 2) {
        draw_markers();
        return;
    }
    for (i = 0; i < NPLAYERS; i++) {
        View* v = &s_v[i];
        f32 open = v->open * v->open * (3.0f - 2.0f * v->open);
        if (open <= 0.02f) {
            continue;
        }
        if (!gfx_subview_begin(v->right, v->at, v->width, open, 480.0f * gVpScaleY)) {
            continue;
        }
        if (!drawn) {
            win = *pbg->cwin_p;
            mbwin = *MboxWinPtr;
            EnableDrawBlit = EnableDrawFont = 0;
            drawn = 1;
        }
        MBCameraUpdate(&v->cam.pos.x, (f32*)&v->cam);
        pbWinSetup();
        InitFrontFaceYaw(&MboxWinPtr->worldcammat.mat[8]);
        pbTreeTraverse();
        gfx_subview_end(s_rgb[players[i].class_id & (NUM_COLORS - 1)]);
    }
    if (drawn) {   /* the game logic goes on with the main camera */
        EnableDrawBlit = blit;
        EnableDrawFont = font;
        *MboxWinPtr = mbwin;
        *pbg->cwin_p = win;
        pbWinSetup();
        InitFrontFaceYaw(&MboxWinPtr->worldcammat.mat[8]);
    }
    if (optmenu_active == 0) {
        draw_markers();
    }
}
