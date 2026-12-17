/*
 * recorder.c (Xbox RECORDER.OBJ): saves camera, player and item state when a
 * player takes a level exit (items.c calls SaveStage) and restores it in
 * gamemain.c (LoadStage).
 *
 * .text       0x8008BF88..0x8008C52C
 * .bss        0x80282940..0x80284878
 * .sbss       0x80344B50..0x80344B90
 * extab       0x80006C60..0x80006C80
 * extabindex  0x8000AAE0..0x8000AB10
 */

#include "types.h"
#include "game/sys/recorder.h"
#include "game/world/items.h"
#include "game/game/player.h"
#include "game/world/camera.h"
#include "game/worldobj.h"
#include "game/mb/mb_tree.h"
#include "game/world/gauntworld.h"
#include "game/enemy/enemy.h"
#include "game/game/pmotion.h"
#include "game/game/gamemain.h"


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
s32 gSelMenuResetA = 0;
s32 gSelMenuResetB = 0;
s32 recorded_wave = 0;
s32 secret_leader[2];



void LoadAllRecords(void);
void SaveAllRecords(void);

void LoadStage(void) {
    Item* item;
    s32 i;

    LoadWorldData(recorded_wave);
    LoadAllRecords();

    item = Items;
    i = 0;
    while (i < NumItems) {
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
        i++;
        item++;
    }

    {
        s32 playerIndex;

        for (playerIndex = 0;
             playerIndex < num_item_wobjs;
             playerIndex++) {
            item_wobjs[playerIndex]->triggerstate =
                wobjtrg[playerIndex];
            item_wobjs[playerIndex]->ptriggerstate =
                wobjptrg[playerIndex];
        }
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
    WorldObj* wobj;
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

void LoadAllRecords(void) {
    u8 unused[16];
    s32 i;
    s32 first = 1;

    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == 1) {
            if (first != 0) {
                gPlayers[i].pos[0] = secret_pos[0];
                first = 0;
                gPlayers[i].pos[1] = secret_pos[1];
                gPlayers[i].pos[2] = secret_pos[2];
            } else {
                get_player_pos(i, 2);
            }
        }
        UpdatePlayerWorldMat(&gPlayers[i], 1);
    }

    init_game_cam(1);
    ExitState = 0;
    GetRightPath();
    CopyCam(&cam_bak, gCameras);

    for (i = 0; i < 7; i++) {
        gCameraTargetPositions[i][0] = posbak[i][0];
        gCameraTargetPositions[i][1] = posbak[i][1];
        gCameraTargetPositions[i][2] = posbak[i][2];
        gCameraTargetDepths[i] = lenbak[i];
    }

    gCameraTargetPositionCount = posbak_idx;
    closest_trans1 = cam1;
    closest_trans2 = cam2;
    lock_transmitter = camc;
    supervisor_yaw = yawbak;
    supervisor_pitch = pitchbak;
    gRecorderCameraPosition[0] = SuperWposbak[0];
    gRecorderCameraPosition[1] = SuperWposbak[1];
    gRecorderCameraPosition[2] = SuperWposbak[2];
    SupervisorMode = SupervisorModebak;
    HorzOffset = HorzOffsetbak;
    VertOffset = VertOffsetbak;
}

void SaveAllRecords(void) {
    s32 i;

    CopyCam(gCameras, &cam_bak);
    for (i = 0; i < 7; i++) {
        posbak[i][0] = gCameraTargetPositions[i][0];
        posbak[i][1] = gCameraTargetPositions[i][1];
        posbak[i][2] = gCameraTargetPositions[i][2];
        lenbak[i] = gCameraTargetDepths[i];
    }

    posbak_idx = gCameraTargetPositionCount;
    cam1 = closest_trans1;
    cam2 = closest_trans2;
    camc = lock_transmitter;
    yawbak = supervisor_yaw;
    pitchbak = supervisor_pitch;
    SuperWposbak[0] = gRecorderCameraPosition[0];
    SuperWposbak[1] = gRecorderCameraPosition[1];
    SuperWposbak[2] = gRecorderCameraPosition[2];
    SupervisorModebak = SupervisorMode;
    HorzOffsetbak = HorzOffset;
    VertOffsetbak = VertOffset;
}
