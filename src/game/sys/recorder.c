/* game/sys/recorder.c: 0x8008BF88-0x8008C52C. From sabishii-bit's Gauntlet decomp (game/sys/recorder.c), names mapped to this project's symbols. */
/*
 * recorder.c -- demo-stage snapshot storage.
 *
 * .text       0x8008BF88..0x8008C52C
 * .bss        0x80282940..0x80284878
 * .sbss       0x80344B50..0x80344B90
 * extab       0x80006C60..0x80006C80
 * extabindex  0x8000AAE0..0x8000AB10
 */

#include "types.h"
#include "game/sys/recorder.h"
#include "game/item.h"
#include "game/player.h"
#include "game/camera.h"
#include "game/worldobj.h"

extern Item* sItems;

static Camera cam_bak;
static f32 SuperWposbak[3];
static f32 posbak[7][3];
static f32 lenbak[11];
static u8 sPlayerByte17[152];
static u8 sPlayerByte16[152];
static s32 sItemType[1024];
static s16 sItemActive[1520];
static f32 sSavedPlayerPos[4];

extern Player gPlayers[4];
extern WorldObj* sItemWobjTargets[];
extern f32 gRecorderCameraPosition[3];
extern f32 gCameraTargetDepths[7];
extern f32 gCameraTargetPositions[7][3];

extern s32 sNumItems;
extern s32 sNumItemWobjs;
extern s32 sLastWorldLevel;

s32 cam1 = 0;
s32 cam2 = 0;
s32 camc = 0;
f32 yawbak = 0.0f;
f32 pitchbak = 0.0f;
s32 SupervisorModebak = 0;
f32 HorzOffsetbak = 0.0f;
f32 VertOffsetbak = 0.0f;
s32 posbak_idx = 0;
s32 sNumItemWobjsBak = 0;
s32 sNumItemsBak = 0;
s32 gSelMenuResetA = 0;
s32 gSelMenuResetB = 0;
s32 gRecordWorldLevel = 0;
s32 gRecordArg[2];

extern s32 gCameraTargetPositionCount;
extern s32 closest_trans1;
extern s32 closest_trans2;
extern s32 lock_transmitter;
extern f32 supervisor_yaw;
extern f32 supervisor_pitch;
extern s32 SupervisorMode;
extern f32 HorzOffset;
extern f32 VertOffset;
extern s32 exit_progress;

extern void ResolveWorldData(s32 level);
extern void MBTreeSetFlags(void* node, s32 mask, s32 value);
extern void get_player_pos(s32 player, s32 mode);
extern void UpdatePlayerWorldMat(Player* player, s32 force);
extern void camera_mode_level(s32 mode);
extern void GetRightPath(void);
extern void CopyCam(void* source, void* destination);

void LoadStage(void);
void SaveStage(void);

void LoadAllRecords(void) {
    Item* item;
    s32 i;

    ResolveWorldData(gRecordWorldLevel);
    LoadStage();

    item = sItems;
    i = 0;
    while (i < sNumItems) {
        if (item->info == 0 ||
            item->info->type != sItemType[i]) {
            item->active = -1;
            if (item->objgrp.node != 0) {
                MBTreeSetFlags(item->objgrp.node, 2, 0);
            }
        } else {
            item->active = sItemActive[i];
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
             playerIndex < sNumItemWobjs;
             playerIndex++) {
            sItemWobjTargets[playerIndex]->triggerstate =
                sPlayerByte16[playerIndex];
            sItemWobjTargets[playerIndex]->ptriggerstate =
                sPlayerByte17[playerIndex];
        }
    }
}

void SaveAllRecords(s32 excludedItem, s32 recordArg, f32* playerPos, u32 unused) {
    s32 count;
    Item* item;
    WorldObj* player;
    s32 i;

    gRecordArg[0] = recordArg;
    sSavedPlayerPos[0] = playerPos[0];
    sSavedPlayerPos[1] = playerPos[1];
    sSavedPlayerPos[2] = playerPos[2];
    gRecordWorldLevel = sLastWorldLevel;
    SaveStage();

    count = sNumItems;
    item = sItems;
    if (count < 0) {
        count = 0;
    } else if (count > 1024) {
        count = 1024;
    }

    for (i = 0; i < count; i++, item++) {
        if (i == excludedItem || item->info == 0) {
            sItemActive[i] = -1;
        } else if (item->info->type == 2 && item->action > 0) {
            sItemActive[i] = -1;
        } else {
            sItemActive[i] = item->active;
            sItemType[i] = item->info->type;
        }
    }

    for (; i < 1024; i++) {
        sItemActive[i] = -1;
        sItemType[i] = 1;
    }
    sNumItemsBak = count;

    count = sNumItemWobjs;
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
            player = sItemWobjTargets[playerIndex];
            sPlayerByte16[playerIndex] = player->triggerstate;
            sPlayerByte17[playerIndex] = player->ptriggerstate;
        }
    }
    sNumItemWobjsBak = count;
}

void LoadStage(void) {
    u8 unused[16];
    s32 i;
    s32 first = 1;

    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == 1) {
            if (first != 0) {
                gPlayers[i].pos[0] = sSavedPlayerPos[0];
                first = 0;
                gPlayers[i].pos[1] = sSavedPlayerPos[1];
                gPlayers[i].pos[2] = sSavedPlayerPos[2];
            } else {
                get_player_pos(i, 2);
            }
        }
        UpdatePlayerWorldMat(&gPlayers[i], 1);
    }

    camera_mode_level(1);
    exit_progress = 0;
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

void SaveStage(void) {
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
