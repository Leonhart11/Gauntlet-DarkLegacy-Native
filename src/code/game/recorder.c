/*
 * recorder.c (Xbox RECORDER.OBJ): saves camera, player and item state when a
 * player takes a level exit (items.c calls SaveStage) and restores it in
 * gamemain.c (LoadStage).
 *
 * .text       0x8008BF88..0x8008C53C
 * .bss        0x80282940..0x80284878
 * .sbss       0x80344B50..0x80344B90
 * extab       0x80006C60..0x80006C80
 * extabindex  0x8000AAE0..0x8000AB10
 */

#include "types.h"
#include "code/game/recorder.h"
#include "code/game/items.h"
#include "code/game/player.h"
#include "code/game/camera.h"
#include "game/worldobj.h"
#include "code/mb/mb_tree.h"
#include "code/game/gauntworld.h"
#include "code/game/enemy.h"
#include "code/game/pmotion.h"
#include "code/game/gamemain.h"
#ifdef PLATFORM_PC
#include "../../../port/host/net_game.h"
#endif


static Camera cam_bak;
static f32 SuperWposbak[3];
static f32 posbak[7][3];
static f32 lenbak[11];
static u8 wobjptrg[152];
static u8 wobjtrg[152];
static s32 itemtype[1024];
static s16 itemstatus[1520];
static f32 secret_pos[4];



s32 cam1 = 0;
s32 cam2 = 0;
s32 camc = 0;
f32 yawbak = 0.0f;
f32 pitchbak = 0.0f;
s32 SupervisorModebak = 0;
f32 HorzOffsetbak = 0.0f;
f32 VertOffsetbak = 0.0f;
s32 posbak_idx = 0;
s32 numwobjbak = 0;
s32 numitembak = 0;
s32 CurDemoIdx = 0;
s32 NumDemos = 0;
s32 recorded_wave = 0;
s32 secret_leader[2];



void LoadAllRecords(void);
void SaveAllRecords(void);

void LoadStage(void) {
    Item* item;
    s32 i;

    LoadWorldData(recorded_wave);
    LoadAllRecords();

#ifdef PLATFORM_PC
    if (net_progress() != NULL) {
        return;   /* online the level's story so far is done again, on every PC alike (net_game.c) */
    }
#endif
    item = Items;
    for (i = 0; i < NumItems; i++, item++) {
        if (item->info == 0 ||
            item->info->type != itemtype[i]) {
            item->active = -1;
            if (item->objgrp.node != 0) {
                MBTreeSetFlags(item->objgrp.node, 2, 0);
            }
        } else {
            item->active = itemstatus[i];
            if (item->active == -1 && item->objgrp.node != 0) {
                MBTreeSetFlags(item->objgrp.node, 2, 0);
            }
            if (item->info->type == 3 && (item->active & 1) == 0) {
                item->armor = -1;
                item->data.raw[6] = 0;
                item->active = -1;
                if (item->objgrp.node != 0) {
                    MBTreeSetFlags(item->objgrp.node, 2, 0);
                }
            }
        }
    }

    for (i = 0; i < num_item_wobjs; i++) {
        item_wobjs[i]->triggerstate = wobjtrg[i];
        item_wobjs[i]->ptriggerstate = wobjptrg[i];
    }
}

/* Xbox RECORDER.OBJ: SaveStage(int exitidx, int player, float *pos) saves the
 * items and calls the static SaveAllRecords() (the camera state); LoadStage and
 * LoadAllRecords pair the same way. PS2 recorder.c names for the backups:
 * itemstatus, itemtype, wobjtrg, wobjptrg, numitembak, numwobjbak,
 * recorded_wave, secret_leader, secret_pos. */
void SaveStage(s32 exitidx, s32 player, f32* pos, u32 unused) {
    s32 count;
    Item* item;
    worldobj* wobj;
    s32 i;

    secret_leader[0] = player;
    secret_pos[0] = pos[0];
    secret_pos[1] = pos[1];
    secret_pos[2] = pos[2];
    recorded_wave = game_wave;
    SaveAllRecords();

    count = NumItems;
    item = Items;
    if (count < 0) {
        count = 0;
    } else if (count > 1024) {
        count = 1024;
    }

    for (i = 0; i < count; i++, item++) {
        if (i == exitidx || item->info == 0) {
            itemstatus[i] = -1;
        } else if (item->info->type == 2 && item->action > 0) {
            itemstatus[i] = -1;
        } else {
            itemstatus[i] = item->active;
            itemtype[i] = item->info->type;
        }
    }

    for (; i < 1024; i++) {
        itemstatus[i] = -1;
        itemtype[i] = 1;
    }
    numitembak = count;

    count = num_item_wobjs;
    if (count < 0) {
        count = 0;
    } else if (count > 150) {
        count = 150;
    }
    {
        s32 playerIndex;

        for (playerIndex = 0;
             playerIndex < count;
             playerIndex++) {
            wobj = item_wobjs[playerIndex];
            wobjtrg[playerIndex] = wobj->triggerstate;
            wobjptrg[playerIndex] = wobj->ptriggerstate;
        }
    }
    numwobjbak = count;
}

#ifdef PLATFORM_PC
/* online: where the hero who took the way to a secret level stood; everybody comes back there */
const f32* pc_stage_pos(void) {
    return secret_pos;
}
void pc_stage_place(int wave, int leader, const f32* pos) {
    recorded_wave = wave;
    secret_leader[0] = leader;
    secret_pos[0] = pos[0];
    secret_pos[1] = pos[1];
    secret_pos[2] = pos[2];
}
#endif

void LoadAllRecords(void) {
    u8 unused[16];
    s32 i;
    s32 first = 1;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].state == 1) {
            if (first != 0) {
                players[i].pos[0] = secret_pos[0];
                first = 0;
                players[i].pos[1] = secret_pos[1];
                players[i].pos[2] = secret_pos[2];
#ifdef PLATFORM_PC
                if (net_on() && i != secret_leader[0]) {
                    pc_place_beside(i, secret_leader[0], secret_pos);   /* not inside the hero of another PC */
                }
#endif
            } else {
                get_player_pos(i, 2);
            }
        }
        UpdatePlayerWorldMat(&players[i], 1);
    }

    init_game_cam(1);
    ExitState = 0;
    GetRightPath();
#ifdef PLATFORM_PC
    if (net_follows()) {
        return;   /* this PC's camera was wherever its hero had been: it starts anew by the hero */
    }
#endif
    CopyCam(&cam_bak, Cam);

    for (i = 0; i < 7; i++) {
        posbuf[i][0] = posbak[i][0];
        posbuf[i][1] = posbak[i][1];
        posbuf[i][2] = posbak[i][2];
        lenbuf[i] = lenbak[i];
    }

    posbuf_idx = posbak_idx;
    transmitter1 = cam1;
    transmitter2 = cam2;
    current_transmitter = camc;
    yaw_dest = yawbak;
    dest_pitch = pitchbak;
    SuperWpos[0] = SuperWposbak[0];
    SuperWpos[1] = SuperWposbak[1];
    SuperWpos[2] = SuperWposbak[2];
    SupervisorMode = SupervisorModebak;
    HorzOffset = HorzOffsetbak;
    VertOffset = VertOffsetbak;
}

void SaveAllRecords(void) {
    s32 i;

    CopyCam(Cam, &cam_bak);
    for (i = 0; i < 7; i++) {
        posbak[i][0] = posbuf[i][0];
        posbak[i][1] = posbuf[i][1];
        posbak[i][2] = posbuf[i][2];
        lenbak[i] = lenbuf[i];
    }

    posbak_idx = posbuf_idx;
    cam1 = transmitter1;
    cam2 = transmitter2;
    camc = current_transmitter;
    yawbak = yaw_dest;
    pitchbak = dest_pitch;
    SuperWposbak[0] = SuperWpos[0];
    SuperWposbak[1] = SuperWpos[1];
    SuperWposbak[2] = SuperWpos[2];
    SupervisorModebak = SupervisorMode;
    HorzOffsetbak = HorzOffset;
    VertOffsetbak = VertOffset;
}

/* Xbox RECORDER.OBJ's and PS2 recorder.c's first function; GC emits the unit reversed, so it
 * is last here. */
void CountNumDemos(void) {
    NumDemos = 0;
    CurDemoIdx = 0;
}
