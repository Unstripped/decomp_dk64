#include "common.h"
#include "compiler/ido/memory.h"
#include "actor.h"
#include "proto/global/10130_demo_playback.h"
#include "proto/global/10E1D0_screen_transition.h"
#include "proto/global/117190_menu_transition.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/131B0_rumble.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C700_spline.h"
#include "proto/global/2C910.h"
#include "proto/global/450_main_loop.h"
#include "proto/global/55B20_map_chunk.h"
#include "proto/global/5650_timer_queue.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/E4090_player_input.h"
#include "proto/global/F56F0_player_weapon.h"

typedef struct CamSplineKeyPosLook {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 z;
    /* 0x6 */ s16 lookX;
    /* 0x8 */ s16 lookY;
    /* 0xA */ s16 lookZ;
    /* 0xC */ u8 fov;
    /* 0xD */ s8 pitch;
} CamSplineKeyPosLook; // size = 0xE

typedef struct CamSplineKeyPos {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 z;
    /* 0x6 */ u8 fov;
    /* 0x7 */ s8 pitch;
} CamSplineKeyPos; // size = 0x8

// point types 1 (fixed eye) and 2 (eye at most maxDist from the target, toward x/y/z)
typedef struct CamPathPointPos {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 z;
    /* 0x6 */ s16 maxDist;
} CamPathPointPos;

// point type 3: eye on the segment from x/y/z to x+dx/y+dy/z+dz closest to the target
typedef struct CamPathPointSegment {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 z;
    /* 0x6 */ s16 dx;
    /* 0x8 */ s16 dy;
    /* 0xA */ s16 dz;
} CamPathPointSegment;

// point types 10, 15, 16: eye at angle/dist/height from the target, each blended start -> end over the step
typedef struct CamPathPointOrbit {
    /* 0x0 */ s16 angleEnd;
    /* 0x2 */ s16 angleStart;
    /* 0x4 */ s16 distEnd;
    /* 0x6 */ s16 distStart;
    /* 0x8 */ s16 heightEnd;
    /* 0xA */ s16 heightStart;
    /* 0xC */ u8 fovEnd;
    /* 0xD */ u8 fovStart;
} CamPathPointOrbit;

typedef struct CamPathPointSpline {
    /* 0x0 */ s16 keyCount;
    /* 0x2 */ s16 unk2;
    /* 0x4 */ void *keys;
} CamPathPointSpline;

enum CamPathPointType {
    CAM_POINT_FIXED_EYE = 1,
    CAM_POINT_TETHER = 2,
    CAM_POINT_SEGMENT = 3,
    CAM_POINT_SPLINE_LOOK = 4,
    CAM_POINT_SPLINE = 5,
    CAM_POINT_SET_LOOK_AHEAD = 6,
    CAM_POINT_BLEND_NEXT = 7,
    CAM_POINT_WAIT = 8,
    CAM_POINT_ORBIT = 10,
    CAM_POINT_END = 11,
    CAM_POINT_SFX = 12,
    CAM_POINT_COMMAND = 13,
    CAM_POINT_SCREEN_FADE = 14,
    CAM_POINT_ORBIT_SNAP = 15,
    CAM_POINT_ORBIT_KEEP_LOOK = 16,
    CAM_POINT_KEEP_EYE = 17
};

typedef struct CamPathPoint {
    /* 0x00 */ u8 unk0;
    /* 0x01 */ u8 type;
    /* 0x02 */ s16 unk2;
    /* 0x04 */ union {
        CamPathPointPos pos;
        CamPathPointSegment seg;
        CamPathPointOrbit orbit;
        CamPathPointSpline spline;
        s32 args[3];
    } u;
} CamPathPoint; // size = 0x14

typedef struct CamPathList {
    /* 0x0 */ s16 stepCount;
    /* 0x2 */ u8 pad2[2];
    /* 0x4 */ s16 *nodes;
    /* 0x8 */ s16 *frames;
} CamPathList; // size = 0xC

typedef struct CamPathSeg {
    /* 0x00 */ s16 a[3];
    /* 0x06 */ s16 b[3];
    /* 0x0C */ s16 c[3];
} CamPathSeg; // size = 0x12

typedef struct CamPathHead {
    /* 0x0 */ s16 count;
    /* 0x2 */ u8 pad2[2];
    /* 0x4 */ CamPathSeg *segs;
} CamPathHead; // size = 0x8

// zone type 0: up to six other zones (index + 1, 0 = none); the low nibble of weights[i] is ORed into their weight (camApplyZoneWeightLinks)
typedef struct CamZoneWeightLinks {
    /* 0x0 */ u8 zones[6];
    /* 0x6 */ u8 weights[6];
} CamZoneWeightLinks;

// zone type 1: fixed eye position plus the yaw clamp range copied to CamState unkC8/unkCA
typedef struct CamZoneFixedEye {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 z;
    /* 0x6 */ s16 yawFrom;
    /* 0x8 */ s16 yawTo;
} CamZoneFixedEye;

// zone types 2 and 8: eye on the segment from ends[0..2] to ends[3..5] closest to the target; type 9: eye at one of the two ends
typedef struct CamZoneRail {
    /* 0x0 */ s16 ends[6]; // x, y, z of the first end, then of the second
    /* 0xC */ s16 yawFrom; // type 2 only
    /* 0xE */ s16 yawTo;
} CamZoneRail;

// zone type 3: eye pulled from the target toward x/y/z, at most maxDist away
typedef struct CamZoneTether {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 z;
    /* 0x6 */ s16 maxDist;
    /* 0x8 */ s16 yawFrom;
    /* 0xA */ s16 yawTo;
} CamZoneTether;

// zone type 6: follow distance/height and CamState unkAC bits applied while inside
typedef struct CamZoneFollowOverride {
    /* 0x0 */ u8 followDist; // 0 = keep the current distance
    /* 0x1 */ u8 followHeight;
    /* 0x2 */ u8 stateFlags;
} CamZoneFollowOverride;

enum CamZoneType {
    CAM_ZONE_WEIGHT_LINKS = 0,
    CAM_ZONE_FIXED_EYE = 1,
    CAM_ZONE_RAIL = 2,
    CAM_ZONE_TETHER = 3,
    CAM_ZONE_RETURN_FOLLOW = 4,
    CAM_ZONE_LINK = 5,
    CAM_ZONE_FOLLOW_OVERRIDE = 6,
    CAM_ZONE_CIRCLE = 7,
    CAM_ZONE_FOLLOW_RAIL = 8,
    CAM_ZONE_RAIL_END = 9,
    CAM_ZONE_NONE = 255
};

enum CamZoneDistMode {
    CAM_ZONE_DIST_SPHERE = 0,
    CAM_ZONE_DIST_HORIZONTAL = 1,
    CAM_ZONE_DIST_HORIZONTAL_BAND = 2
};

typedef struct CamZoneEntryFull {
    /* 0x00 */ union {
        CamZoneWeightLinks weightLinks; // type 0
        CamZoneFixedEye fixedEye;       // type 1
        CamZoneRail rail;               // types 2, 8, 9
        CamZoneTether tether;           // type 3
        s16 linkZone;                   // type 5: the zone whose behaviour this one uses
        CamZoneFollowOverride follow;   // type 6
        s16 circleRadius;               // type 7: eye on a circle of this radius around the center
    } u;
    /* 0x10 */ s16 centerX;
    /* 0x12 */ s16 centerY;
    /* 0x14 */ s16 centerZ;
    /* 0x16 */ u8 type;
    /* 0x17 */ u8 flags;
    /* 0x18 */ u8 weight;
    /* 0x19 */ u8 radius;
    /* 0x1A */ u8 height;
    /* 0x1B */ u8 distMode;
} CamZoneEntryFull; // size = 0x1C

typedef struct CamPathData {
    /* 0x00 */ CamPathHead segLists[24];
    /* 0xC0 */ s16 zoneCount;
    /* 0xC2 */ u8 padC2[2];
    /* 0xC4 */ CamZoneEntryFull *zones;
    /* 0xC8 */ s8 *zoneChunks;
    /* 0xCC */ s16 pathCount;
    /* 0xCE */ u8 padCE[2];
    /* 0xD0 */ CamPathList *pathLists;
    /* 0xD4 */ s16 nodeCount;
    /* 0xD6 */ u8 padD6[2];
    /* 0xD8 */ CamPathPoint *nodes;
} CamPathData;

extern u8 gGameMode;
extern u8 gPlayerInputSource;
extern u8 gSplitScreenMode;
extern s32 gCurrentMap;
extern u8 gScreenRenderFlags;
extern u8 gLetterboxRetractTimer;

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;
extern s32 gGlobalCutsceneFlags;
extern PlayerStruct *gPlayerSlots;
extern u8 gPlayerCount;

typedef struct CamCueStep {
    /* 0x0 */ u32 time;
    /* 0x4 */ u8 map;
    /* 0x5 */ u8 cutscene;
    /* 0x6 */ u8 pad6[2];
} CamCueStep; // size = 0x8

typedef struct CamZoneGroup {
    /* 0x0 */ s16 cell;
    /* 0x2 */ s16 first; // index of the first gCamZoneSorted entry in this cell
} CamZoneGroup;

typedef struct CamZoneSortEntry {
    /* 0x0 */ s16 zone;
    /* 0x2 */ s16 cell;
} CamZoneSortEntry;

// .bss 0x807F5B10-0x807F5D30
CamPathData gCamMapPaths;
CamPathData gCamGlobalPaths;
f32 gCamFastTurnScale;
s16 gCamTargetWaterDepth;
s16 gCamZoneMinX;
s16 gCamZoneMinZ;
s16 gCamZoneMaxX;
s16 gCamZoneGridWidth;
s16 gCamZoneGroupCount;
u64 gCamCueStartTime;
Actor *gCamPathLookActor;
s16 gCamPathFramesLeft;
s16 gCamPathLookAhead;
u16 gCamPathStep;
u16 gCamPathNode;
u16 gCamPathFlags;
u8 gCamPathSavedIndoors;
u16 gCamPathLoopStep;
u8 gCamPathLookNode;
f32 gCamPathStepFrames;
f32 gCamPathStepProgress;
s16 gCamPathStartX;
s16 gCamPathStartY;
s16 gCamPathStartZ;
s16 gCamPathStartYaw;
Actor *gCamPathActor;
Actor *gCamActor;
u8 gCamCueIndex;

// .data 0x807476A0-0x80747750
f32 gCamEyeBlendRate = 0.0f;
f32 gCamFocusBlendRate = 0.0f;
f32 gCamTargetDist = 0.0f;
f32 gCamLookAheadTargetDist = 0.0f;
f32 gCamTargetPitchDelta = 0.0f;
u8 gCamMapFocusOffset = 0;
s16 gCamFreezeBelowY = 0;
s16 gCamFreezeYAbove = 0;
CamZoneGroup *gCamZoneGroups = NULL;
u64 gCamPathTimeDelta = 0;
u64 gCamPathLastTime = 0;
u8 gCamPathLoopCount = 0;
s16 gCamRollStart = 0;
s16 gCamRollEnd = 0;
s16 gCamRollFramesLeft = 0;
s16 gCamRollFrames = 0;
u8 gCamPathLengthRequested = 0;
s16 gCamPathFrameCount = 0;
s16 gCamPathIndex = 0;
s16 gCamPathStartIndex = 0;
CamPathData *gCamActivePaths = &gCamMapPaths;
CamPathData *gCamGlobalPathsPtr = &gCamGlobalPaths;
s16 *gCamZoneSorted = NULL;
CamCueStep gCamCueTable[9] = {
    { 0x14B4, 0xAC, 0x00 },
    { 0x20B7, 0x98, 0x00 },
    { 0x3C55, 0xAC, 0x01 },
    { 0x45CE, 0x99, 0x07 },
    { 0x4F60, 0x98, 0x08 },
    { 0x672A, 0xAB, 0x00 },
    { 0x1869F, 0x00, 0x00 },
    { 0 },
    { 0 },
};

f32 sqrtf(f32);

u8 camCueTimerIsRunning(void) {
    return gCamCueStartTime != 0;
}


void camCueTimerTick(void) {
    u64 t = OS_CYCLES_TO_USEC(osGetTime() - gCamCueStartTime) / 10000;

    if ((u32)t >= gCamCueTable[gCamCueIndex].time) {
        menuTransitionToMap(gCamCueTable[gCamCueIndex].map, gCamCueTable[gCamCueIndex].cutscene);
        if (++gCamCueIndex >= 6) {
            gCamCueStartTime = 0;
        }
    }
}

void camResetPlayerViewports(s16 playerIndex) {
    gPlayerSlots[playerIndex].camResetYaw = gPlayerSlots[playerIndex].camYaw;
    gPlayerSlots[playerIndex].camResetTimer = 0x18;
}

void camSnapToTargetHeight(Actor *cam) {
    CamState *st = cam->customState;

    cam->x = st->followActor->x;
    cam->y = st->followActor->y + 170.0f;
    cam->z = st->followActor->z;
    st->mode = CAM_MODE_FIXED_EYE;
}

void camSetHoldMode(Actor *cam) {
    CamState *st = cam->customState;

    st->mode = CAM_MODE_HOLD;
}

void camApplySway(CamState *state, f32 *posX, f32 *posY, f32 *posZ, f32 ampXZ, f32 ampY, f32 freqXZ, f32 freqY) {
    f32 pad;
    f32 sinYaw;

    sinYaw = mathSinF(state->orbitYaw + 0x400);
    *posX += ampXZ * mathSinF(gFrameCounter * freqXZ) * sinYaw;
    sinYaw = mathCosF(state->orbitYaw + 0x400);
    *posZ += ampXZ * mathSinF(gFrameCounter * freqXZ) * sinYaw;
    *posY += ampY * mathSinF(gFrameCounter * freqY);
}

void camSampleFloorHeight(Actor *camActor, CamState *state, f32 sampleX, f32 sampleZ) {
    f32 floorY = 99999.0f;

    state->hasWater = 0;
    collisionCheckActorFloor(camActor, sampleX, floorY, sampleZ, &floorY);
    state->hasWater = collisionGetWaterSurface(&state->waterY);
}

void camSetSettleMode(CamState *st, u8 mode) {
    st->settleFrames = mode;
}

void camSortFloorHits(void) {
    s16 i;
    s16 j;
    CamFloorHit tmp;

    for (i = 1; i < sCamFloorHitCount; i++) {
        if (10000.0f < sCamFloorHits[i - 1].height) {
            sCamFloorHits[i - 1].flags = 0;
        }
        j = i;
        tmp = sCamFloorHits[i];
        while ((j > 0 && tmp.height < sCamFloorHits[j - 1].height) || (tmp.height == sCamFloorHits[j - 1].height && (sCamFloorHits[j - 1].flags & 1))) {
            sCamFloorHits[j] = sCamFloorHits[j - 1];
            j--;
        }
        if (j != i) {
            sCamFloorHits[j] = tmp;
        }
    }
}

#define CAM_MIN(a, b) (((a) < (b)) ? (a) : (b))
#define CAM_MAX(a, b) (((a) < (b)) ? (b) : (a))

u8 camFloorSnap(Actor *camActor, CamState *camState, f32 posX, f32 *outHeight, f32 posZ, u8 snapMode) {
    Actor *floorActor = camState->followActor;
    f32 floorY;
    f32 ceilY;
    u8 ret;
    f32 bonus;
    u8 flags;
    u8 cnt;
    s16 i;
    s16 pad;
    s16 slopeAngle;
    f32 lim;
    s32 pad2;
    f64 ramp;

    ret = 0;
    if (1) { // FAKE: empty block boundary delays the floorActor load (Q0502)
    }
    ceilY = -32768.0f;
    floorY = 32767.0f;
    camState->hasWater = 0;
    cnt = 0;
    if (collisionCheckActorFloor(camActor, posX, floorY, posZ, &floorY)) {
        camSortFloorHits();
        if (sCamFloorHitCount == 1 || *outHeight < sCamFloorHits[0].height) {
            flags = sCamFloorHits[0].flags;
            floorY = sCamFloorHits[0].height;
            slopeAngle = sCamFloorHits[0].angle;
            cnt = 1;
        } else {
            for (i = 0; i < sCamFloorHitCount; i++) {
                flags = sCamFloorHits[i].flags;
                if (flags & 2) {
                    if (*outHeight < sCamFloorHits[i].height || (ceilY != camState->ceilingY && camState->ceilingY < *outHeight)) {
                        ceilY = sCamFloorHits[i].height;
                        break;
                    }
                }
                if (!(flags & 4) && (flags & 1) && sCamFloorHits[i].angle >= 0x1F5) {
                    floorY = sCamFloorHits[i].height;
                    cnt++;
                    slopeAngle = sCamFloorHits[i].angle;
                }
            }
        }
        bonus = 15.0f;
        if (gCurrentMap == MAP_FUNGI_FOREST && gFrameCounter > 0x3C) {
            ramp = CAM_MIN(1.0, (gFrameCounter - 0x3C) * 0.01);
            bonus += 10.0 * ramp;
        }
        if ((gGlobalOverlayFlags & 8) && !(flags & 8)) {
            lim = CAM_MAX((mathSinF(slopeAngle + 0x800) + 1.0f) * 100.0f, bonus);
        } else {
            lim = bonus;
        }
        if (camState->floorMargin < lim) {
            camState->floorMargin = lim;
        } else {
            camState->floorMargin += (lim - camState->floorMargin) * 0.05;
        }
        if (*outHeight < floorY + camState->floorMargin) {
            ret = 1;
            if (floorY - *outHeight < 35.0 || (sCamFloorHitCount == 1 && slopeAngle >= 0x1F5 && floorY - *outHeight < 80.0)) {
                *outHeight = floorY + camState->floorMargin;
                camState->flags |= 0x800;
                ret = 2;
            } else if (!(camState->flags & 0x82000) && !snapMode && !(gGlobalOverlayFlags & 1) &&
                       ((floorActor->speedY < -300.0f && floorActor->state != PLAYER_STATE_MAP_PATH_HANG) || floorActor->state == PLAYER_STATE_SLOPE_SLIDE || floorActor->state == PLAYER_STATE_SLOPE_SLIDE_BACKWARD)) {
                camFindClearYaw(camActor, -2.0f, camState->orbitYaw + 0x800, 0);
            } else if ((gGlobalOverlayFlags & 1) || sCamFloorHitCount < 2 || (camState->flags & 0x80000)) {
                ret = 0;
            }
        } else {
            camState->flags &= ~0x800;
        }
    } else {
        if (!(gGlobalCutsceneFlags & 0x80)) {
            floorY = 32767.0f;
        }
    }
    camState->hasWater = collisionGetWaterSurface(&camState->waterY);
    if (snapMode) {
        camState->prevRoomHeight = camState->roomHeight;
        if (ceilY != -32768.0f && floorY < ceilY) {
            camState->roomHeight = ceilY - floorY;
        } else {
            camState->roomHeight = 0;
        }
        if (!(gGlobalCutsceneFlags & 0x20) && camState->snapBehindFrames == 0) {
            u8 ceilMargin;

            if (floorActor->state == PLAYER_STATE_THRUST_FLIGHT) {
                ceilMargin = 0x14;
            } else {
                ceilMargin = 10;
            }
            if (camState->roomHeight != 0) {
                if (floorY + camState->roomHeight - ceilMargin < *outHeight) {
                    *outHeight = floorY + camState->roomHeight - ceilMargin;
                }
            }
        }
        if (floorActor->state == PLAYER_STATE_LAUNCHED || floorActor->state == PLAYER_STATE_SWING_HANG || floorActor->state == PLAYER_STATE_MAP_PATH_HANG) {
            camState->ceilingY = -32768.0f;
        } else {
            camState->ceilingY = ceilY;
        }
    }
    if (snapMode) {
        if (!(camState->flags & 0x82000)) {
            if (floorY == 32767.0f || (sCamFloorHitCount == 1 && cnt == 0)) {
                camState->followDist -= 10.0f;
                camState->orbitYaw = floorActor->yaw;
            }
        }
    }
    return ret;
}

void camUpdatePlayerYaw(CamState *st) {
    gPlayerSlots[st->playerIndex].camYaw = mathAngleBetweenPointsRad(gPlayerSlots[st->playerIndex].camX, gPlayerSlots[st->playerIndex].camZ, gPlayerSlots[st->playerIndex].focusX, gPlayerSlots[st->playerIndex].focusZ);
    st->camYaw = gPlayerSlots[st->playerIndex].camYaw;
    switch (gPlayerInputSource) {
        case INPUT_SOURCE_PAD:
            gPlayerSlots[st->playerIndex].camYawInt = st->camYaw * 4096.0 / 6.2831855f;
            break;
        case INPUT_SOURCE_DEMO:
            demoPlaybackReadCamYaw(&gPlayerSlots[st->playerIndex].camYawInt);
            break;
        case INPUT_SOURCE_WAYPOINT_PATH:
            gPlayerSlots[st->playerIndex].camYawInt = st->camYaw * 4096.0 / 6.2831855f;
            break;
    }
    if (gPlayerSlots[st->playerIndex].camResetTimer != 0) {
        gPlayerSlots[st->playerIndex].camResetTimer--;
    }
}

s32 camSetFlags(Actor *cam, s32 flags) {
    CamState *s = cam->customState;
    s32 v = s->flags | flags;
    s->flags = v;
    return v;
}

void camClearFlags(Actor *cam, s32 flags) {
    CamState *st = cam->customState;

    st->flags &= ~flags;
}

void camSetFixedView(Actor *cam, f32 eyeX, f32 eyeY, f32 eyeZ, f32 focusX, f32 focusY, f32 focusZ, u8 force) {
    CamState *s = cam->customState;

    if (gGameMode == GAME_MODE_CAM_PATH && force) {
        camEndPath(cam);
    }
    if (gGameMode != GAME_MODE_CAM_PATH || force) {
        s->flags |= 0x80000000;
    }
    s->fixedEyeX = eyeX;
    s->fixedEyeY = eyeY;
    s->fixedEyeZ = eyeZ;
    s->fixedFocusX = focusX;
    s->fixedFocusY = focusY;
    s->fixedFocusZ = focusZ;
}

void camApplyFixedView(Actor *cam) {
    CamState *s = cam->customState;

    gPlayerSlots[s->playerIndex].camX = s->fixedEyeX;
    gPlayerSlots[s->playerIndex].camY = s->fixedEyeY;
    gPlayerSlots[s->playerIndex].camZ = s->fixedEyeZ;
    gPlayerSlots[s->playerIndex].focusX = s->fixedFocusX;
    gPlayerSlots[s->playerIndex].focusY = s->fixedFocusY;
    gPlayerSlots[s->playerIndex].focusZ = s->fixedFocusZ;
}

void camSetTargetFocusActor(Actor *cam, Actor *target) {
    CamState *s = cam->customState;
    s->target.focusActor = target;
}

void camSetTarget(Actor *camActor, Actor *targetActor, u8 mode, s16 eyeYaw, s16 eyeDist, s16 focusYaw, s16 focusDist, s16 eyeHeight, s16 focusHeight, s16 duration, f32 stepRatio) {
    CamState *s = camActor->customState;
    CamTargetBlock *p = &s->target;

    if (targetActor != NULL) {
        p->eyeActor = targetActor;
        p->focusActor = targetActor;
        p->eyeYaw = eyeYaw;
        p->eyeDist = eyeDist;
        p->focusYaw = focusYaw;
        p->focusDist = focusDist;
        p->eyeHeight = eyeHeight;
        p->focusHeight = focusHeight;
        p->framesLeft = duration;
        p->stepRatio = stepRatio;
        if (s->mode == CAM_MODE_FIRST_PERSON) {
            playerLeaveViewMode(gPrimaryPlayerActor, 0);
        }
        s->mode = mode;
    } else {
        camReturnToFollow(camActor, s->followActor);
    }
}

void camSetTargetCutsceneUnscaled(Actor *camActor, Actor *targetActor, u8 mode, s16 eyeYaw, s16 eyeDist, s16 focusYaw, s16 focusDist, s16 eyeHeight, s16 focusHeight, s16 duration, f32 stepRatio) {
    f32 saved = targetActor->sub4->scaleY;

    if (gGameMode == GAME_MODE_CAM_PATH) {
        camEndPath(camActor);
    }
    gLetterboxRetractTimer = 0;
    gScreenRenderFlags |= 0x10;
    targetActor->sub4->scaleY = 0.15f;
    camSetTargetScaled(camActor, targetActor, mode, eyeYaw, eyeDist, focusYaw, focusDist, eyeHeight, focusHeight, duration, stepRatio);
    targetActor->sub4->scaleY = saved;
    gGlobalPauseFlags &= ~1;
}

void camSetTargetCutscene(Actor *camActor, Actor *targetActor, u8 mode, s16 eyeYaw, s16 eyeDist, s16 focusYaw, s16 focusDist, s16 eyeHeight, s16 focusHeight, s16 duration, f32 stepRatio) {
    if (gGameMode == GAME_MODE_CAM_PATH) {
        camEndPath(camActor);
    }
    gLetterboxRetractTimer = 0;
    gScreenRenderFlags |= 0x10;
    camSetTarget(camActor, targetActor, mode, eyeYaw, eyeDist, focusYaw, focusDist, eyeHeight, focusHeight, duration, stepRatio);
}

void camSetTargetScaled(Actor *camActor, Actor *targetActor, u8 mode, s16 eyeYaw, s16 eyeDist, s16 focusYaw, s16 focusDist, s16 eyeHeight, s16 focusHeight, s16 duration, f32 stepRatio) {
    CamState *s = camActor->customState;
    CamTargetBlock *p = &s->target;
    f32 scale;

    if (targetActor != NULL) {
        scale = targetActor->sub4->scaleY / 0.15;
        p->eyeActor = targetActor;
        p->focusActor = targetActor;
        p->eyeYaw = eyeYaw;
        p->eyeDist = eyeDist * scale;
        p->focusYaw = focusYaw;
        p->focusDist = focusDist * scale;
        p->eyeHeight = eyeHeight * scale;
        p->focusHeight = focusHeight * scale;
        p->framesLeft = duration;
        p->stepRatio = stepRatio;
        if (s->mode == CAM_MODE_FIRST_PERSON) {
            playerLeaveViewMode(gPrimaryPlayerActor, 0);
        }
        s->mode = mode;
        gGlobalPauseFlags |= 0x2000;
        camResetPlayerViewports(s->playerIndex);
    } else {
        camReturnToFollow(camActor, s->followActor);
    }
}

s16 camPathGetLength(s16 startPath) {
    s16 total;
    s16 path;
    s16 i;
    u8 pad;
    u8 found;
    s16 count;
    s16 saved;
    s16 first;
    s16 idx;
    f32 eyeX;
    f32 eyeY;
    f32 eyeZ;
    f32 focusX;
    f32 focusY;
    f32 focusZ;

    total = 0;
    first = 0;
    path = startPath;
    do {
        found = 0;
        count = gCamActivePaths->pathLists[path].stepCount;
        for (i = 0; i < count; i++) {
            idx = gCamActivePaths->pathLists[path].nodes[i];
            switch (gCamActivePaths->nodes[idx].type) {
                case CAM_POINT_SET_LOOK_AHEAD:
                    break;
                case CAM_POINT_COMMAND:
                    if ((gCamActivePaths->nodes[idx].u.args[0] & 0xFF) == 8) {
                        path = (u32)gCamActivePaths->nodes[idx].u.args[1] >> 16;
                        found = 1;
                    }
                    break;
                case CAM_POINT_SCREEN_FADE:
                    break;
                default:
                    if (first == 0) {
                        saved = gCamPathLookActor->yawSpeed;
                        first = 1;
                        eyeX = gPlayerSlots->camX;
                        eyeY = gPlayerSlots->camY;
                        eyeZ = gPlayerSlots->camZ;
                        focusX = gPlayerSlots->focusX;
                        focusY = gPlayerSlots->focusY;
                        focusZ = gPlayerSlots->focusZ;
                        gCamPathStepFrames = 1.0f;
                        gCamPathStepProgress = 0.0f;
                        gCamPathIndex = path;
                        gCamPathStep = i;
                        camLoadPathPoint();
                        camComputeEyeFocus(gCamActor, &eyeX, &eyeY, &eyeZ, &focusX, &focusY, &focusZ, gCamPathLookActor);
                        gCamPathStep = 0;
                        gCamPathIndex = startPath;
                        gCamPathStartX = eyeX;
                        gCamPathStartY = eyeY;
                        gCamPathStartZ = eyeZ;
                        gCamPathStartYaw = mathAngleBetweenPoints2D(focusX, focusZ, eyeX, eyeZ);
                        gCamPathFlags |= 0x20;
                        gCamPathFramesLeft = 0;
                        gCamPathLookActor->yawSpeed = saved;
                    }
                    total += gCamActivePaths->pathLists[path].frames[i];
                    break;
            }
        }
    } while (found);
    return total;
}

void camPausePath(void) {
    if (!(gCamPathFlags & 2)) {
        gCamPathFlags |= 0x40;
    } else {
        gCamPathFlags &= ~2;
    }
}

void camResumePath(void) {
    if (gCamPathFlags & 0x40) {
        gCamPathFlags &= ~0x40;
    } else {
        gCamPathFlags |= 2;
    }
}

u8 camIsPathPaused(void) {
    return (gCamPathFlags & 0x40) != 0;
}

u8 camIsCutsceneActive(void) {
    return gGameMode == GAME_MODE_CAM_PATH || (gScreenRenderFlags & 0x10) != 0;
}

u8 camIsPathFlag4Active(void) {
    return (gCamPathFlags & 4) != 0;
}

u8 camIsPlayingPath(u8 pathIndex) {
    return gGameMode == GAME_MODE_CAM_PATH && pathIndex == gCamPathStartIndex;
}

void camRestartPath(void) {
    gCamPathIndex = gCamPathStartIndex;
    gCamPathStep = 0;
    camLoadPathPoint();
}

u8 camIsFollowingActive(void) {
    CamState *s = gCamActor->customState;
    return s->mode == CAM_MODE_FIRST_PERSON || s->mode == CAM_MODE_FAIRY_CAMERA;
}

void camRequestPathLength(void) {
    gCamPathLengthRequested = 1;
}

extern Actor *gSpawnedActor;
extern u8 gAmbientIndoors;
extern PlayerState *gActivePlayerState;

void func_80029140(s16 *);

u16 camStartPath(Actor *actor, s16 pathIndex, u8 flags) {
    u16 ret = 0;

    if (gGameMode == GAME_MODE_CAM_PATH && (gCamPathFlags & 0x80)) {
        return 0;
    }
    if ((flags & 4) && gCurrentMap != 0) {
        gCamActivePaths = &gCamGlobalPaths;
    } else {
        gCamActivePaths = &gCamMapPaths;
    }
    if (actorSpawn(0xAD, 0) != 0) {
        gCamPathActor = gSpawnedActor;
        gSpawnedActor->collisionMode = 1;
    } else {
        return 0;
    }
    if (!(flags & 4)) {
        if (gGlobalOverlayFlags & 1) {
            func_80029140(&pathIndex);
        }
    }
    if (actor != NULL) {
        gCamPathLookActor = actor;
    } else {
        gCamPathLookActor = gPlayerSlots->actor;
    }
    gGameMode = GAME_MODE_CAM_PATH;
    if (!(flags & 8)) {
        gScreenRenderFlags |= 0x10;
        gLetterboxRetractTimer = 0;
    }
    gCamPathLastTime = osGetTime();
    gCamPathIndex = pathIndex;
    gCamPathStartIndex = pathIndex;
    gCamPathFlags = flags;
    gCamPathLookNode = 0;
    gCamPathLoopCount = 0;
    gCamRollFramesLeft = 0;
    gCamPathFramesLeft = 0;
    gCamPathStep = 0;
    gCamPathNode = 0;
    gCamPathLookAhead = 0;
    gCamPathFrameCount = 0;
    gCamPathSavedIndoors = gAmbientIndoors;
    gGlobalPauseFlags |= 0x2000;
    gGlobalPauseFlags &= ~0x1001;
    gPrimaryPlayerActor->speedXZ = 0.0f;
    if (gPlayerCharacterId[0] == CHARACTER_ENGUARDE) {
        gPrimaryPlayerActor->speedY = 0.0f;
    }
    gPrimaryPlayerActor->flags |= 0x400;
    gActivePlayerState->actionTimer = 0;
    gCamActor->pitch = 0;
    currentActorClearFlag();
    if (gCamPathLengthRequested != 0) {
        ret = camPathGetLength(pathIndex);
    }
    gCamPathLengthRequested = 0;
    if (pathIndex == 0 && gCurrentMap == MAP_INTRO_STORY) {
        setRandomSeed(0x8E32B6F7);
        gCamCueStartTime = osGetTime();
        gCamCueIndex = 0;
    } else if (transitionGetState() == 0) {
        gCamCueStartTime = 0;
    }
    return ret;
}

void camGetPathStartPose(s16 *outX, s16 *outY, s16 *outZ, s16 *outYaw) {
    if (gCamPathFlags & 0x20) {
        *outX = gCamPathStartX;
        *outY = gCamPathStartY;
        *outZ = gCamPathStartZ;
        *outYaw = gCamPathStartYaw;
        gCamPathFlags &= 0xFFDF;
    }
}

void camSetPathLookAhead(s16 distance) {
    gCamPathLookAhead = distance;
}

void camSetPathLookActor(Actor *actor, s16 node) {
    if (actor != NULL) {
        gCamPathLookActor = actor;
    } else {
        gCamPathLookActor = gPlayerSlots->actor;
    }
    gCamPathLookNode = node;
}

void camClearActorRefs(void *actor) {
    CamState *cam = gCamActor->customState;

    if (actor == gCamPathLookActor) {
        camSetPathLookActor(NULL, 0);
    }
    if (actor == cam->secondTarget) {
        cam->secondTarget = NULL;
        cam->flags &= ~0x10004;
    }
    if (actor == cam->followActor) {
        cam->followActor = gPrimaryPlayerActor;
    }
}

void camNoop201B0(void) {
}

void camUpdateFollowHeight(CamState *cam) {
    Actor *actor = cam->followActor;

    if (actor->floorY != cam->targetFloorY) {
        if (cam->flags & 0x100) {
            cam->targetFloorY = cam->followBaseY = actor->y;
            gGlobalPauseFlags |= 0x2000;
        } else if (actor->state == PLAYER_STATE_MAP_PATH_HANG) {
            cam->targetFloorY = actor->meshFloorY;
        } else {
            cam->targetFloorY = actor->floorY;
        }
    }
    switch (actor->state) {
        case 0x00:
        case PLAYER_STATE_SLOPE_SLIDE:
        case PLAYER_STATE_SLOPE_SLIDE_BACKWARD:
        case PLAYER_STATE_FALL:
        case PLAYER_STATE_LONG_FALL:
        case 0x22:
        case PLAYER_STATE_AIR_ATTACK:
        case PLAYER_STATE_HURT_DAMAGE:
        case 0x35:
        case PLAYER_STATE_MAP_PATH_HANG:
        case PLAYER_STATE_LEDGE_HANG:
        case PLAYER_STATE_LEDGE_CLIMB:
        case PLAYER_STATE_THRUST_FLIGHT:
        case PLAYER_STATE_TWIRL:
            cam->followBaseY = cam->targetAnchorY;
            break;
        case PLAYER_STATE_JUMP:
        case PLAYER_STATE_BOOSTED_JUMP:
        case PLAYER_STATE_GROUND_POUND:
        case PLAYER_STATE_CROUCH_LEAP:
        case PLAYER_STATE_RUN_ATTACK:
        case PLAYER_STATE_CROUCH_HIGH_JUMP:
        case PLAYER_STATE_SPRINT_JUMP:
        case PLAYER_STATE_HOLD_JUMP:
        case PLAYER_STATE_GUN_JUMP:
            if (cam->targetFloorY < cam->followBaseY && actor->peakY - actor->y > 50.0f) {
                cam->followBaseY += (cam->targetFloorY - cam->followBaseY) * 0.3;
            }
            break;
        case PLAYER_STATE_LAUNCHED:
        case PLAYER_STATE_WARP_PAD:
        case PLAYER_STATE_WARP_FADE:
        case PLAYER_STATE_WARP_SHRINK:
            cam->followBaseY = cam->targetFloorY;
            break;
        default:
            if (cam->targetFloorY < cam->followBaseY) {
                cam->followBaseY += (cam->targetFloorY - cam->followBaseY) * 0.3;
            }
            break;
    }
    if (cam->followBaseY <= cam->targetFloorY) {
        cam->followBaseY += (cam->targetFloorY - cam->followBaseY) * 0.8;
    }
}

void camUpdateFollowTargetDistance(Actor *camActor) {
    CamState *cam = camActor->customState;
    f32 target = gPlayerPadState[cam->playerIndex].stickY * 0.5;
    s32 sel;

    if (!(cam->flags & 0x2000) && !(gGlobalOverlayFlags & 0x40)) {
        if (cam->roomHeight != 0 && cam->roomHeight < 0x9B && cam->zoomLevel != 0) {
            if (cam->prevRoomHeight == 0 || cam->prevRoomHeight >= 0x9B) {
                cam->savedZoomLevel = cam->preferredZoomLevel;
            }
            camSetZoomLevel(camActor, 1);
            cam->flags |= 8;
        } else if (cam->prevRoomHeight != 0 && cam->prevRoomHeight < 0x9B) {
            if (cam->zoomLevel != 0) {
                if (cam->savedZoomLevel != 0) {
                    sel = cam->savedZoomLevel;
                    if (cam->zoomLevel != sel) {
                        camSetZoomLevel(camActor, sel);
                    }
                }
                cam->flags &= ~8;
            }
        }
    }
    cam->stickLookY = cam->stickLookY + (((target > 20.0f) ? target : ((target < -20.0f) ? target : 0.0f)) - cam->stickLookY) * 0.05;
    cam->followDist = cam->followDist + (cam->followDistGoal - cam->followDist) * 0.2;
    if (cam->flags & 0x10) {
        camActor->distToFloor = camActor->distToFloor + (300.0f - camActor->distToFloor) * 0.2;
    } else {
        camActor->distToFloor = camActor->distToFloor + (cam->followHeightGoal - camActor->distToFloor) * 0.2;
    }
    if (cam->pendingTurn != 0 && cam->mode != CAM_MODE_ZONE) {
        if (cam->pendingTurn > 0) {
            cam->orbitYaw += 0x66;
            cam->pendingTurn -= 9;
            if (cam->pendingTurn < 0) {
                cam->pendingTurn = 0;
            }
        } else {
            cam->orbitYaw -= 0x66;
            cam->pendingTurn += 9;
            if (cam->pendingTurn > 0) {
                cam->pendingTurn = 0;
            }
        }
    } else if (cam->mode == CAM_MODE_ZONE) {
        cam->pendingTurn = 0;
        cam->repositionFrames = 0;
    }
}

void camEndPath(Actor *camActor) {
    CamState *cam = camActor->customState;

    if (gGameMode == GAME_MODE_CAM_PATH) {
        if (gCamPathFlags & 4) {
            gCamActivePaths = &gCamMapPaths;
        }
        sfxSetMode(0);
        gGameMode = GAME_MODE_PLAY;
        gScreenRenderFlags &= ~0x10;
        if (!(gCamPathFlags & 8)) {
            gLetterboxRetractTimer = 0xFF;
        }
        actorDespawn(gCamPathActor);
        gGlobalPauseFlags |= 0x1000;
        cam->flags |= 0x40000;
        cam->ceilingY = -32768.0f;
        if (gCamPathFlags & 1) {
            gGlobalPauseFlags |= 0x2000;
            camResetPlayerViewports(cam->playerIndex);
        }
        gPlayerSlots[cam->playerIndex].fov = 45.0f;
        camActor->pitch = 0;
        gAmbientIndoors = gCamPathSavedIndoors;
        gGameFrameCounter += 99999;
        timerQueuePurgeFlagged();
        gGameFrameCounter -= 99999;
        gCamPathFlags = 0;
        gCamPathTimeDelta = 0;
        gPrimaryPlayerActor->flags &= ~0x400;
    }
}

void camCalculateTargetDistanceAndAngles(CamState *cam) {
    Actor *actor = cam->followActor;
    f32 yaw;

    gCamTargetDist = sqrtf((cam->eyeGoalZ - actor->z) * (cam->eyeGoalZ - actor->z) +
                       (cam->eyeGoalX - actor->x) * (cam->eyeGoalX - actor->x));
    gCamLookAheadTargetDist = sqrtf(
        (cam->eyeGoalX - (actor->x + cam->lookAheadDist * mathSinF(actor->yaw))) *
            (cam->eyeGoalX - (actor->x + cam->lookAheadDist * mathSinF(actor->yaw))) +
        (cam->eyeGoalZ - (actor->z + cam->lookAheadDist * mathCosF(actor->yaw))) *
            (cam->eyeGoalZ - (actor->z + cam->lookAheadDist * mathCosF(actor->yaw))));
    gCamTargetPitchDelta = mathAtan2(actor->y - cam->eyeGoalY,
                               sqrtf((cam->followActor->z - cam->eyeGoalZ) * (cam->followActor->z - cam->eyeGoalZ) + // ORIG: target reloads cam->unk0 after the sqrtf call (lw t6,0(s1) at 0x22e4) and reads z through it (lwc1 $f10,0x84(t6) at 0x22f0); x comes from actor in s0 (0x22f4)
                                     (actor->x - cam->eyeGoalX) * (actor->x - cam->eyeGoalX)));
    yaw = mathAtan2(cam->followBaseY - cam->eyeGoalY,
                        sqrtf((actor->z - cam->eyeGoalZ) * (actor->z - cam->eyeGoalZ) +
                              (actor->x - cam->eyeGoalX) * (actor->x - cam->eyeGoalX)));
    if (gCamTargetPitchDelta > 3.1415927f) {
        gCamTargetPitchDelta -= 3.1415927f;
    } else {
        gCamTargetPitchDelta += 3.1415927f;
    }
    if (yaw > 3.1415927f) {
        yaw -= 3.1415927f;
    } else {
        yaw += 3.1415927f;
    }
    gCamTargetPitchDelta -= yaw;
}

void camLoadPathPoint(void) {
    gCamPathActor->yawSpeed = 0;
    gCamPathActor->splineT = 0.0f;
    gCamPathNode = gCamActivePaths->pathLists[gCamPathIndex].nodes[gCamPathStep];
    gCamPathFramesLeft = gCamActivePaths->pathLists[gCamPathIndex].frames[gCamPathStep];
    playerWaypointSnapInput();
}

void camSetPath(u8 pathIndex) {
    gCamPathIndex = pathIndex;
    gCamPathStep = 0;
    camLoadPathPoint();
}

extern u8 gTransitionFadeType;
extern f32 gScreenFadeRate;

void camLoopPathStep(u8 loopStep, u8 loopCount) {
    if (gCamPathLoopCount != 0) {
        gCamPathLoopCount--;
        if (gCamPathLoopCount != 0) {
            gCamPathStep = gCamPathLoopStep;
            camLoadPathPoint();
        }
    } else {
        gCamPathLoopCount = loopCount;
        gCamPathLoopStep = loopStep;
        gCamPathStep = loopStep;
        camLoadPathPoint();
    }
}

void screenFadeOutCompleteCallback(s32 unused0, s32 unused1, s32 unused2) {
    gTransitionFadeType = SCREEN_FADE_BLACK;
    gScreenFadeRate = -0.8f;
}

void screenFadeInStartCallback(s32 unused0, s32 unused1, s32 unused2) {
    gScreenRenderFlags |= 0x40;
    gTransitionFadeType = SCREEN_FADE_BLACK;
    gScreenFadeRate = 0.8f;
    timerQueueAdd(screenFadeOutCompleteCallback, 0x8000003C, 0, 0, 0);
}

void camResumePathCallback(s32 unused0, s32 unused1, s32 unused2) {
    camResumePath();
}

void camSetRollBlend(s16 startDeg, s16 endDeg, u16 frames) {
    gCamRollFramesLeft = frames;
    gCamRollFrames = frames;
    gCamRollStart = startDeg * 4096 / 360;
    gCamRollEnd = endDeg * 4096 / 360;
}

void camSnapBehindTarget(Actor *camActor) {
    CamState *cam = camActor->customState;

    camFindClearYaw(camActor, -1.0f, cam->followActor->yaw, 0);
    cam->snapBehindFrames = 0xF;
    cam->fastBlendFrames = 0xF;
    gGlobalPauseFlags &= ~0x2000;
    cam->flags &= ~0x100000;
}

extern u32 gFrameDelta;


#define CAM_PATH_NODE (gCamActivePaths->nodes[gCamPathNode])
#define CAM_PATH_STEP_LIST (gCamActivePaths->pathLists[gCamPathIndex])

void camUpdate(Actor *camActor, f32 *eyeX, f32 *eyeY, f32 *eyeZ, f32 *focusX, f32 *focusY, f32 *focusZ, f32 *upX,
               f32 *upY, f32 *upZ) {
    CamState *st = camActor->customState;
    s32 done;
    s32 *args;
    u16 stepArg;
    Actor *target = st->followActor;
    f32 rollT;
    u64 now;
    f32 yaw;
    f32 pitch;
    f32 cosPitch;

    gCamTargetWaterDepth = target->waterY - target->floorY;
    st->lookAheadYaw = mathAngleEaseToward(st->lookAheadYaw, target->yaw, 4.0f);
    if ((target->flags & 0x200) && !(st->flags & 0x100)) {
        actorGetNodePos(target, 8, &st->targetAnchorX, &st->targetAnchorY, &st->targetAnchorZ);
    } else {
        st->targetAnchorX = target->x;
        st->targetAnchorY = target->y;
        st->targetAnchorZ = target->z;
    }
    // how far the target moved since the last frame
    st->targetMoveSpeed = sqrtf((target->z - st->prevTargetZ) * (target->z - st->prevTargetZ) +
                      ((target->x - st->prevTargetX) * (target->x - st->prevTargetX) +
                       (target->y - st->prevTargetY) * (target->y - st->prevTargetY))) *
                40.0f * (gFrameDelta * 0.5);
    if (st->repositionFrames != 0) {
        st->repositionFrames--;
    }
    if (st->snapBehindFrames != 0) {
        st->snapBehindFrames--;
    }
    if (st->fastBlendFrames != 0) {
        st->fastBlendFrames--;
    }
    if (st->settleFrames != 0) {
        st->settleFrames--;
    }
    camUpdateFollowHeight(st);
    camUpdateFollowTargetDistance(camActor);
    camActor->roll = mathAngleEaseToward(camActor->roll, target->roll, 20.0f);
    camUpdatePlayerYaw(st);
    switch (gGameMode) {
    case GAME_MODE_PLAY:
        if (!(st->flags & 0x100)) {
            if (gScreenFadeRate > 0.0f && menuIsTransitionType3Or4() == 0) {
                return;
            }
            if (st->mode == CAM_MODE_HOLD) {
                return;
            }
            if (target->state == PLAYER_STATE_WARP_SHRINK && target->subState < 3) {
                return;
            }
            if (target->state == PLAYER_STATE_WARP_PAD && target->subState < 8) {
                return;
            }
            if (target->state == PLAYER_STATE_WARP_FADE && target->subState < 3) {
                return;
            }
            if (target->state == PLAYER_STATE_LAUNCH_WAIT) {
                if (gActivePlayerState->hitActorType != 0x11 && gActivePlayerState->hitActorType != 0x60 &&
                    gActivePlayerState->hitActorType != 0x49) {
                    return;
                }
            }
            if (target->state == PLAYER_STATE_LAUNCH_WAIT_SWIM) {
                return;
            }
        }
        camCalculateTargetDistanceAndAngles(st);
        if (st->flags & 0x80000000) {
            camApplyFixedView(camActor);
        } else {
            camComputeEyeFocus(camActor, &camActor->x, &camActor->y, &camActor->z, &st->focusX, &st->focusY,
                               &st->focusZ, target);
            if ((gGlobalPauseFlags & 0x2000) || (st->flags & 0x100000)) {
                if (st->flags & 0x100000) {
                    st->flags &= ~0x100000;
                    st->eyeGoalX = *eyeX = camActor->x = st->snapEyeX;
                    st->eyeGoalY = *eyeY = camActor->y = st->snapEyeY;
                    st->eyeGoalZ = *eyeZ = camActor->z = st->snapEyeZ;
                    sfxStartAreaAmbient();
                } else {
                    st->eyeGoalX = *eyeX = camActor->x;
                    st->eyeGoalY = *eyeY = camActor->y;
                    st->eyeGoalZ = *eyeZ = camActor->z;
                }
                *focusX = st->focusX;
                *focusY = st->focusY;
                *focusZ = st->focusZ;
                gGlobalPauseFlags ^= 0x2000;
            } else {
                camUpdateFollow(camActor, eyeX, eyeY, eyeZ, focusX, focusY, focusZ);
            }
        }
        break;
    case GAME_MODE_CAM_PATH:
        now = osGetTime();
        gCamPathTimeDelta = now - gCamPathLastTime;
        gCamPathLastTime = now;
        if (camCueTimerIsRunning() != 0) {
            camCueTimerTick();
        }
        camSampleFloorHeight(camActor, st, *eyeX, *eyeZ);
        if (gCamPathFlags & 0x40) {
            camApplySway(st, eyeX, eyeY, eyeZ, 0.2f, 0.1f, 50.0f, 40.0f);
        } else {
            if (gCamRollFramesLeft != 0) {
                gCamRollFramesLeft--;
                rollT = (f32)gCamRollFramesLeft / (f32)gCamRollFrames;
                camActor->pitch = gCamRollEnd + (gCamRollStart - gCamRollEnd) * rollT;
            }
            gCamPathFrameCount++;
            do {
                done = 0;
                if (gCamPathFramesLeft == 0) {
                    camLoadPathPoint();
                    gCamPathStep++;
                    if (gCamPathStep > CAM_PATH_STEP_LIST.stepCount) {
                        if (gCamPathFlags & 0x10) {
                            if (!(gPrimaryPlayerActor->contactFlags & 0x100)) {
                                gPrimaryPlayerActor->contactFlags |= 0x100;
                            }
                        } else {
                            camEndPath(camActor);
                        }
                    } else {
                        stepArg = CAM_PATH_STEP_LIST.frames[gCamPathStep - 1];
                        args = &CAM_PATH_NODE.u.args[0];
                        switch (CAM_PATH_NODE.type) {
                            case CAM_POINT_ORBIT:
                            case CAM_POINT_ORBIT_SNAP:
                            case CAM_POINT_ORBIT_KEEP_LOOK:
                            case CAM_POINT_KEEP_EYE:
                                gGlobalPauseFlags |= 0x2000;
                                break;
                            case CAM_POINT_SFX:
                                sfxAllocateChannel(*(u16 *)args, 1.0f); // sfx id: the payload's first halfword
                                if (gCamPathFramesLeft == 0) {
                                    camLoadPathPoint();
                                    gCamPathFramesLeft = 0;
                                    done = 1;
                                }
                                break;
                            case CAM_POINT_END:
                                if (gCamPathFlags & 4) {
                                    gCamActivePaths = &gCamMapPaths;
                                }
                                camEndPath(camActor);
                                st->flags &= ~0x40000;
                                if (st->mode != CAM_MODE_FAIRY_CAMERA && st->mode != CAM_MODE_FIRST_PERSON) {
                                    st->followBaseY = st->targetFloorY = gPrimaryPlayerActor->y;
                                    st->followDistGoal = st->followDist =
                                        sqrtf((*eyeX - gPrimaryPlayerActor->x) * (*eyeX - gPrimaryPlayerActor->x) +
                                              (*eyeZ - gPrimaryPlayerActor->z) * (*eyeZ - gPrimaryPlayerActor->z));
                                    st->orbitYaw = mathAngleBetweenPoints2D(gPrimaryPlayerActor->x, gPrimaryPlayerActor->z,
                                                                         *eyeX, *eyeZ);
                                    camActor->distToFloor = st->followHeightGoal = *eyeY - gPrimaryPlayerActor->y;
                                    st->eyeGoalX = *eyeX;
                                    st->eyeGoalY = *eyeY;
                                    st->eyeGoalZ = *eyeZ;
                                    *focusX = LERP(*eyeX, *focusX, 0.1);
                                    *focusY = LERP(*eyeY, *focusY, 0.1);
                                    *focusZ = LERP(*eyeZ, *focusZ, 0.1);
                                    st->focusX = *focusX;
                                    st->focusY = *focusY;
                                    st->focusZ = *focusZ;
                                    if (gGlobalOverlayFlags & 1) {
                                        camSetZoomLevel(camActor, 2);
                                    } else {
                                        camSetZoomForDistance(camActor, st->followDist);
                                    }
                                    st->lookAheadDist = st->followDist / 3.0;
                                    camStartBlendRamp(st, 0x1E);
                                    st->mode = CAM_MODE_FOLLOW;
                                    gGlobalPauseFlags &= ~0x2000;
                                    camCalculateTargetDistanceAndAngles(st);
                                }
                                break;
                            case CAM_POINT_SCREEN_FADE:
                                timerQueueAdd(screenFadeInStartCallback, stepArg + 0x80000000, 0, 0, 0);
                                camLoadPathPoint();
                                gCamPathFramesLeft = 0;
                                done = 1;
                                break;
                            case CAM_POINT_COMMAND:
                                if (stepArg != 0) {
                                    timerQueueAdd(camPathCommandDispatch, stepArg + 0x80000000, args[0], args[1], args[2]);
                                } else {
                                    camPathCommandDispatch(args[0], args[1], args[2]);
                                }
                                camLoadPathPoint();
                                gCamPathFramesLeft = 0;
                                done = 1;
                                break;
                            case CAM_POINT_SET_LOOK_AHEAD:
                                gCamPathLookAhead = stepArg;
                                camLoadPathPoint();
                                gCamPathFramesLeft = 0;
                                done = 1;
                                break;
                        }
                    }
                }
            } while (done != 0);
            if (gGameMode != GAME_MODE_PLAY) {
                gCamPathStepFrames = CAM_PATH_STEP_LIST.frames[gCamPathStep - 1];
                if (gCamPathStepFrames != 1.0f) {
                    gCamPathStepProgress = (gCamPathFramesLeft - 1) / (gCamPathStepFrames - 1.0f);
                } else {
                    gCamPathStepProgress = 0.0f;
                }
                if (gCamPathFramesLeft > 0) {
                    gCamPathFramesLeft--;
                }
                switch (CAM_PATH_NODE.type) {
                    case CAM_POINT_SPLINE_LOOK:
                    case CAM_POINT_SPLINE:
                        gCamPathActor->x = gCamPathLookActor->x;
                        gCamPathActor->y = gCamPathLookActor->y;
                        gCamPathActor->z = gCamPathLookActor->z;
                        if (gCamPathLookActor->eyeHeight > 0x14) {
                            gCamPathActor->eyeHeight = 0x14;
                        } else {
                            gCamPathActor->eyeHeight = gCamPathLookActor->eyeHeight;
                        }
                        gCamPathActor->yaw = gCamPathLookActor->yaw;
                        camComputeEyeFocus(camActor, eyeX, eyeY, eyeZ, &st->focusX, &st->focusY, &st->focusZ,
                                           gCamPathActor);
                        *focusX = st->focusX;
                        *focusY = st->focusY;
                        *focusZ = st->focusZ;
                        break;
                    case CAM_POINT_WAIT:
                    case CAM_POINT_SFX:
                        break;
                    default:
                        gCamFocusBlendRate = 0.3f;
                        camComputeEyeFocus(camActor, eyeX, eyeY, eyeZ, &st->focusX, &st->focusY, &st->focusZ,
                                           gCamPathLookActor);
                        if (CAM_PATH_NODE.type != CAM_POINT_BLEND_NEXT && CAM_PATH_NODE.type != CAM_POINT_ORBIT_SNAP && CAM_PATH_NODE.type != CAM_POINT_KEEP_EYE) {
                            camUpdateFocusPos(camActor, (gCamPathLookActor->distToFloor != 0.0f) ? 0.3 : 0.1, focusX,
                                              focusY, focusZ);
                        }
                        if ((gGlobalPauseFlags & 0x2000) || CAM_PATH_NODE.type == CAM_POINT_BLEND_NEXT || CAM_PATH_NODE.type == CAM_POINT_ORBIT_SNAP ||
                            CAM_PATH_NODE.type == CAM_POINT_KEEP_EYE) {
                            gGlobalPauseFlags &= ~0x2000;
                            *focusX = st->focusX;
                            *focusY = st->focusY;
                            *focusZ = st->focusZ;
                        }
                        break;
                }
                if (st->shakeFrames != 0) {
                    camApplyShake(st, eyeX, eyeY, eyeZ, st->shakeStrength, 0);
                }
            }
        }
    }
    st->flags &= 0x7FFDAF0F;
    if (gGlobalOverlayFlags & 0x8000) {
        st->flags |= 4;
    } else if (!(st->flags & 0x10000)) {
        st->flags &= ~4;
    }
    if (st->shakeFrames != 0) {
        camApplyShake(st, focusX, focusY, focusZ, st->shakeStrength * 0.333, 1);
    }
    if (!(st->flags & 0x100)) {
        camPolarFromPoints(&yaw, &pitch, *focusX, *focusY, *focusZ, *eyeX, *eyeY, *eyeZ);
        cosPitch = cosApprox(pitch);
        *upY = mathCosF(camActor->pitch);
        *upX = mathSinF(camActor->pitch) * cosApprox(yaw) * cosPitch;
        *upZ = mathSinF(camActor->pitch) * sinApprox(yaw) * cosPitch;
        camActor->lastRoll = camActor->pitch;
    }
    st->prevTargetX = target->x;
    st->prevTargetY = target->y;
    st->prevTargetZ = target->z;
}

void camResetAllPlayers(void) {
    u8 i;

    for (i = 0; i < gPlayerCount; i++) {
        if (gPlayerSlots[i].active) {
            camResetPlayer(gPlayerSlots[i].actor, i);
        }
    }
}

void camResetPlayer(Actor *player, u8 playerIndex) {
    PlayerState *ps = player->customState;
    CamState *st = ps->camActor->customState;
    Actor *cam = ps->camActor;

    gCamActivePaths = &gCamMapPaths;
    st->followActor = player;
    st->playerIndex = playerIndex;
    st->followAccel = 5.0f;
    if (gGameMode == GAME_MODE_CAM_PATH) {
        camEndPath(cam);
    }
    st->orbitYaw = (cam->savedYaw != 0) ? (cam->savedYaw / 255.0) * 4095.0 : player->yaw;
    cam->savedYaw = 0;
    gGlobalPauseFlags |= 0x2000;
    st->mode = CAM_MODE_FOLLOW;
    st->lookAheadYaw = player->yaw;
    camSetZoomLevel(cam, gCurrentMap == MAP_FRANTIC_FACTORY_BOSS ? 1 : ((gGlobalOverlayFlags & 1) ? 3 : 2));
    st->preferredZoomLevel = st->zoomLevel;
    st->followDist = st->followDistGoal;
    cam->distToFloor = st->followHeightGoal;
    st->blendRampFrames = st->blendRampFramesLeft = 0;
    st->flags |= 0x100;
    st->pendingTurn = 0;
    st->followBaseY = 123456.0f;
    st->targetFloorY = 123456.0f;
    st->ceilingY = -32768.0f;
    player->chunkIndex = mapChunkFindByPosition(player->x, player->y, player->z, 0);
    camUpdate(cam, &gPlayerSlots[playerIndex].camX, &gPlayerSlots[playerIndex].camY, &gPlayerSlots[playerIndex].camZ,
                  &gPlayerSlots[playerIndex].focusX, &gPlayerSlots[playerIndex].focusY, &gPlayerSlots[playerIndex].focusZ,
                  &gPlayerSlots[playerIndex].upX, &gPlayerSlots[playerIndex].upY, &gPlayerSlots[playerIndex].upZ);
    st->flags &= ~0x100;
    cam->prevX = gPlayerSlots[playerIndex].camX;
    cam->prevY = gPlayerSlots[playerIndex].camY;
    cam->prevZ = gPlayerSlots[playerIndex].camZ;
}

void camApplyShake(CamState *st, f32 *x, f32 *y, f32 *z, s32 range, u8 decay) {
    s32 r = randomNonNegative();

    if (range == 0) {
        range = 1;
    }
    *x = *x + ((r % range) - (range >> 1)) * 0.01;
    *y = *y + (((r / 100) % range) - (range >> 1)) * 0.01;
    *z = *z + (((r / 10000) % range) - (range >> 1)) * 0.01;
    if (decay) {
        st->shakeFrames--;
        st->shakeStrength = st->shakeStrength - st->shakeStrength * 0.111;
        st->shakeStrength++;
    }
}

void camStartShakeFromPoint(Actor *cam, u8 frames, u16 strength, f32 srcX, f32 srcY, f32 srcZ, f32 innerRadius, f32 outerRadius) {
    f32 dx = srcX - cam->x;
    f32 dy = srcY - cam->y;
    f32 dz = srcZ - cam->z;
    f32 dist = sqrtf(dx * dx + dy * dy + dz * dz);

    if (!(outerRadius < dist)) {
        if (dist < innerRadius) {
            camStartShake(cam, frames, strength);
        } else {
            camStartShake(cam, frames, (u16)(strength * ((outerRadius - dist) / (outerRadius - innerRadius))));
        }
    }
}

void camStartShake(Actor *camActor, u8 frames, u16 strength) {
    CamState *cam = camActor->customState;

    if (gGameMode == GAME_MODE_CAM_PATH) {
        strength >>= 2;
    }
    if (frames >= cam->shakeFrames) {
        cam->shakeFrames = frames;
    }
    if (strength * 100 >= cam->shakeStrength) {
        cam->shakeStrength = strength * 100;
    }
    rumbleRequest(cam->playerIndex, (strength * 9 >= 0x100) ? 0xFF : strength * 9, frames + 1);
}

void camStartBlendRamp(CamState *st, s16 frames) {
    if (frames >= 0xB) {
        st->blendRampFrames = st->blendRampFramesLeft = frames;
    }
}

void camStartBlendRampToEye(Actor *camActor, f32 targetX, f32 targetY, f32 targetZ) {
    CamState *cam;
    s16 ang;
    s16 pad;
    s16 diff;
    s16 pad2;
    f32 dist;
    f64 r;

    cam = camActor->customState;
    ang = mathAngleBetweenPoints2D(cam->followActor->x, cam->followActor->z, targetX, targetZ);
    diff = mathAngleDistance(ang, mathAngleBetweenPoints2D(cam->followActor->x, cam->followActor->z, camActor->prevX, camActor->prevZ));
    dist = sqrtf((targetX - camActor->prevX) * (targetX - camActor->prevX)
               + (targetY - camActor->prevY) * (targetY - camActor->prevY)
               + (targetZ - camActor->prevZ) * (targetZ - camActor->prevZ));
    r = diff * 0.0009765625;
    camStartBlendRamp(cam, (s16)((r < 1.0 ? 1.0 : r) * dist));
}

void camClosestPointOnSegment(f32 px, f32 py, f32 pz, f32 ax, f32 ay, f32 az, f32 bx, f32 by, f32 bz, f32 *outX, f32 *outY, f32 *outZ) {
    f32 distQ;
    f32 distP;
    f32 len2;
    f32 t;

    len2 = (ax - bx) * (ax - bx) + (ay - by) * (ay - by) + (az - bz) * (az - bz);
    if (len2 == 0.0f) {
        *outX = ax;
        *outY = ay;
        *outZ = az;
        return;
    }
    distQ = (bx - px) * (bx - px) + (by - py) * (by - py) + (bz - pz) * (bz - pz);
    distP = (ax - px) * (ax - px) + (ay - py) * (ay - py) + (az - pz) * (az - pz);
    t = (distP + len2 - distQ) / (2 * len2);
    if (t >= 1.0f || distQ == 0.0f) {
        *outX = bx;
        *outY = by;
        *outZ = bz;
    } else if (t <= 0.0f || distP == 0.0f) {
        *outX = ax;
        *outY = ay;
        *outZ = az;
    } else {
        *outX = (bx - ax) * t + ax;
        *outY = (by - ay) * t + ay;
        *outZ = (bz - az) * t + az;
    }
}

void camApplyZoneWeightLinks(CamZoneWeightLinks *links) {
    u8 i;
    s32 zone;

    for (i = 0; i < 6; i++) {
        zone = links->zones[i];
        if (zone != 0) {
            gCamActivePaths->zones[zone - 1].weight |= links->weights[i] & 0xF;
        }
    }
}

void camSetZoneWeight(u8 zoneIndex, u8 weight) {
    gCamMapPaths.zones[zoneIndex].weight = weight;
}

extern f32 gScreenFadeProgress;

#define CAM_ZONE_SORT ((CamZoneSortEntry *)gCamZoneSorted)

s32 camEvaluateZones(Actor *camActor, f32 *eyeX, f32 *eyeY, f32 *eyeZ, f32 *focusX, f32 *focusY, f32 *focusZ) {
    CamZoneEntryFull *e;
    s16 ret;
    u8 type0;
    u8 height;
    u16 rad;
    s16 pad;
    s16 weight;
    s16 i;
    f32 distSq;
    CamState *st;
    Actor *tgt;
    f32 x;
    f32 z;
    f32 y;
    s16 cell;
    s16 k;
    CamZoneEntryFull *best;
    s16 bestIdx;
    s16 pad2;
    u8 type;
    u8 hadFlag;
    u8 mode;
    u8 bestType0;
    u8 handled;
    s16 pos[3];
    u8 pad3;
    u8 pad4;
    u8 pad5;
    u8 linkId;
    s16 ang0;
    s16 ang1;
    PlayerState *targetState;
    s32 ang2;
    f32 factor;
    f32 outX;
    f32 outY;
    f32 outZ;

    st = camActor->customState;
    tgt = st->followActor;
    targetState = tgt->customState;
    x = tgt->x;
    y = tgt->y + targetState->ledgeHangOffset;
    z = tgt->z;
    weight = 0;
    bestIdx = 0;
    handled = 0;
    linkId = 0xFF;
    if (st->flags & 0x2000) {
        hadFlag = 1;
    } else {
        hadFlag = 0;
    }
    st->flags &= ~0x2000;
    cell = (s32)(z - gCamZoneMinZ) / 400 * gCamZoneGridWidth + (s32)(x - gCamZoneMinX) / 400;
    if (cell < 0) {
        return 0;
    }
    if (gCamZoneGroupCount > 0) {
        i = 0;
        do {
            if (camIsCellNeighbour(cell, gCamZoneGroups[i].cell) != 0) {
                k = gCamZoneGroups[i].first;
                if (k < gCamZoneGroups[i + 1].first) {
                    do {
                        e = &gCamActivePaths->zones[gCamZoneSorted[k * 2]];
                        height = e->height;
                        pos[0] = e->centerX;
                        pos[1] = e->centerY;
                        pos[2] = e->centerZ;
                        rad = e->radius * 4;
                        mode = e->distMode;
                        type0 = e->type;
                        if (e->type == CAM_ZONE_LINK) {
                            linkId = e->u.linkZone;
                            e = &gCamActivePaths->zones[e->u.linkZone];
                        }
                        type = e->type;
                        if (k == st->activeZone && type == CAM_ZONE_FOLLOW_RAIL) {
                            if (e->weight >= 0xF) {
                                rad *= e->weight - 0xD;
                            }
                        }
                        switch (mode) {
                            case CAM_ZONE_DIST_HORIZONTAL:
                            case CAM_ZONE_DIST_HORIZONTAL_BAND:
                                distSq = (x - pos[0]) * (x - pos[0]) + (z - pos[2]) * (z - pos[2]);
                                break;
                            case CAM_ZONE_DIST_SPHERE:
                                distSq = (x - pos[0]) * (x - pos[0]) + (y - pos[1]) * (y - pos[1]) + (z - pos[2]) * (z - pos[2]);
                                break;
                        }
                        if (tgt->chunkIndex == gCamActivePaths->zoneChunks[gCamZoneSorted[k * 2]] || type == CAM_ZONE_FOLLOW_RAIL ||
                            gCamActivePaths->zoneChunks[gCamZoneSorted[k * 2]] == -1) {
                            if ((mode == CAM_ZONE_DIST_HORIZONTAL_BAND && distSq < (f32)(rad * rad) && weight < e->weight && (s16)y >= pos[1] &&
                                 pos[1] + height * 2 >= (s16)y) ||
                                (mode != CAM_ZONE_DIST_HORIZONTAL_BAND && distSq < (f32)(rad * rad) && weight < e->weight)) {
                                switch (type) {
                                    case CAM_ZONE_RETURN_FOLLOW:
                                        handled = 1;
                                        if (k != st->triggeredZone) {
                                            camReturnToFollow(camActor, tgt);
                                        }
                                        st->triggeredZone = k;
                                        st->activeZone = -1;
                                        break;
                                    case CAM_ZONE_WEIGHT_LINKS:
                                        handled = 1;
                                        if (k != st->triggeredZone) {
                                            camApplyZoneWeightLinks(&e->u.weightLinks);
                                        }
                                        st->triggeredZone = k;
                                        break;
                                    case CAM_ZONE_FIXED_EYE:
                                    case CAM_ZONE_RAIL:
                                    case CAM_ZONE_TETHER:
                                    case CAM_ZONE_CIRCLE:
                                    case CAM_ZONE_FOLLOW_RAIL:
                                    case CAM_ZONE_RAIL_END:
                                        if ((e->flags & 0x20) && !(st->flags & 0x40000)) {
                                            break;
                                        }
                                        if ((e->flags & 0x10) && !((tgt->state == PLAYER_STATE_WARP_SHRINK && tgt->subState >= 3) ||
                                                                   (tgt->state == PLAYER_STATE_WARP_PAD && tgt->subState >= 8) ||
                                                                   (tgt->state == PLAYER_STATE_WARP_FADE && tgt->subState >= 3))) {
                                            break;
                                        }
                                        if ((e->flags & 2) && (e->flags & 4)) {
                                            break;
                                        }
                                        if (e->flags & 8) {
                                            if (e->flags & 4) {
                                                break;
                                            }
                                            if (gScreenFadeProgress == 0.0f) {
                                                break;
                                            }
                                        }
                                        if (!(st->flags & 2) && !(e->flags & 1)) {
                                            if (!(gFrameCounter & 8) && gPlayerCount == 1) {
                                                renderCallbacksRegister(renderBonusTargetMarker, camActor, 3);
                                            }
                                            break;
                                        }
                                        if (!(e->flags & 0x38) && gPlayerCount == 1) {
                                            renderCallbacksRegister(renderBonusTargetMarker, camActor, 3);
                                        }
                                    default:
                                        best = e;
                                        bestIdx = k;
                                        weight = e->weight;
                                        st->activeZoneFlags = e->flags;
                                        bestType0 = type0;
                                        break;
                                }
                            }
                        }
                        k++;
                    } while (k < gCamZoneGroups[i + 1].first);
                }
            }
            i++;
        } while (i < gCamZoneGroupCount);
    }
    if (weight != 0) {
        ret = 1;
        if (bestType0 != CAM_ZONE_LINK) {
            linkId = 0xFF;
        }
        type = best->type;
        if (bestIdx != st->activeZone || st->mode != CAM_MODE_ZONE) {
            switch (type) {
            case CAM_ZONE_FOLLOW_RAIL:
                ang0 = mathAngleBetweenPoints2D(best->u.rail.ends[0], best->u.rail.ends[2], best->u.rail.ends[3], best->u.rail.ends[5]);
                if (gCamTargetDist > 10.0f) {
                    ang1 = mathAngleBetweenPoints2D(tgt->x, tgt->z, *eyeX, *eyeZ);
                } else {
                    ang1 = st->orbitYaw;
                }
                ang2 = ang0 + 0x800;
                if (mathAngleDistance(ang1, ang0) < mathAngleDistance(ang1, ang2)) {
                    st->orbitYaw = ang0;
                } else {
                    st->orbitYaw = ang2;
                }
                break;
            case CAM_ZONE_RAIL_END:
                ang0 = mathAngleBetweenPoints2D(tgt->x, tgt->z, best->u.rail.ends[0], best->u.rail.ends[2]);
                ang1 = mathAngleBetweenPoints2D(tgt->x, tgt->z, best->u.rail.ends[3], best->u.rail.ends[5]);
                if (mathAngleDistance(ang0, st->orbitYaw) < mathAngleDistance(ang1, st->orbitYaw)) {
                    st->railEnd = 0;
                } else {
                    st->railEnd = 1;
                }
                break;
            }
        }
        switch (type) {
            case CAM_ZONE_CIRCLE:
                if (tgt->state != PLAYER_STATE_LONG_FALL) {
                    ang1 = mathAngleBetweenPoints2D(best->centerX, best->centerZ, tgt->x, tgt->z);
                    *eyeX = best->centerX - mathSinF(ang1) * best->u.circleRadius;
                    *eyeZ = best->centerZ - mathCosF(ang1) * best->u.circleRadius;
                    *eyeY = st->followBaseY + camActor->distToFloor;
                    st->clampYawFrom = 0;
                    st->clampYawTo = 0;
                }
                break;
            case CAM_ZONE_FOLLOW_OVERRIDE:
                if (hadFlag == 0) {
                    st->repositionFrames = 0xB;
                }
                ret = 0;
                st->flags |= best->u.follow.stateFlags | 0x2000;
                if (best->u.follow.followDist != 0) {
                    st->followDistGoal = best->u.follow.followDist;
                    st->followHeightGoal = best->u.follow.followHeight;
                }
                break;
            case CAM_ZONE_FIXED_EYE:
                *eyeX = best->u.fixedEye.x;
                *eyeY = best->u.fixedEye.y;
                *eyeZ = best->u.fixedEye.z;
                st->clampYawFrom = best->u.fixedEye.yawFrom;
                st->clampYawTo = best->u.fixedEye.yawTo;
                break;
            case CAM_ZONE_RAIL_END:
                *eyeX = best->u.rail.ends[st->railEnd * 3];
                *eyeY = best->u.rail.ends[st->railEnd * 3 + 1];
                *eyeZ = best->u.rail.ends[st->railEnd * 3 + 2];
                st->clampYawFrom = 0;
                st->clampYawTo = 0;
                break;
            case CAM_ZONE_RAIL:
                camClosestPointOnSegment(x, y, z, best->u.rail.ends[0], best->u.rail.ends[1], best->u.rail.ends[2], best->u.rail.ends[3], best->u.rail.ends[4], best->u.rail.ends[5], eyeX, eyeY, eyeZ);
                st->clampYawFrom = best->u.rail.yawFrom;
                st->clampYawTo = best->u.rail.yawTo;
                break;
            case CAM_ZONE_FOLLOW_RAIL:
                camComputeFollowPos(camActor, tgt, &outX, &outY, &outZ, -1.0f);
                camClosestPointOnSegment(outX, outY, outZ, best->u.rail.ends[0], best->u.rail.ends[1], best->u.rail.ends[2], best->u.rail.ends[3], best->u.rail.ends[4], best->u.rail.ends[5], eyeX, eyeY, eyeZ);
                st->clampYawFrom = 0;
                st->clampYawTo = 0;
                break;
            case CAM_ZONE_TETHER:
                st->clampYawFrom = best->u.tether.yawFrom;
                st->clampYawTo = best->u.tether.yawTo;
                factor = sqrtf((z - best->u.tether.z) * (z - best->u.tether.z) + ((x - best->u.tether.x) * (x - best->u.tether.x) + (y - best->u.tether.y) * (y - best->u.tether.y)));
                factor = (best->u.tether.maxDist / factor > 1.0) ? 1.0 : best->u.tether.maxDist / factor;
                *eyeX = (best->u.tether.x - x) * factor + x;
                *eyeY = (best->u.tether.y - st->followBaseY) * factor + st->followBaseY;
                *eyeZ = (best->u.tether.z - z) * factor + z;
                break;
        }
        if (!(st->flags & 0x8000) && ret != 0 && (bestIdx != st->activeZone || st->mode != CAM_MODE_ZONE) &&
            (linkId == 0xFF || (linkId != 0xFF && (linkId != st->activeZoneLink || st->mode != CAM_MODE_ZONE) && !(gGlobalPauseFlags & 0x2000)))) {
            if (gPlayerInputSource == INPUT_SOURCE_WAYPOINT_PATH) {
                gGlobalPauseFlags |= 0x2000;
            } else if (!(st->flags & 0x100)) {
                camStartBlendRampToEye(camActor, *eyeX, *eyeY, *eyeZ);
            }
        }
        if ((st->flags & 0x8000) || gScreenFadeProgress > 27.0f || (best->flags & 0x38)) {
            gGlobalPauseFlags |= 0x2000;
            st->flags &= ~0x8000;
        }
        if (handled == 0) {
            st->triggeredZone = -1;
        }
        st->activeZoneLink = linkId;
        st->activeZone = bestIdx;
        st->activeZoneType = type;
        return ret;
    }
    if (st->flags & 0x40000) {
        camFindClearYaw(camActor, 0.0f, st->orbitYaw, 0);
    }
    if (hadFlag != 0 && !(st->flags & 0x2000)) {
        camSetZoomForDistance(camActor, gCamTargetDist);
    }
    if (st->mode == CAM_MODE_ZONE) {
        if (st->activeZoneFlags & 0xA) {
            gCamActivePaths->zones[gCamZoneSorted[st->activeZone * 2]].flags |= 4;
        }
        if (st->activeZoneType != CAM_ZONE_FOLLOW_RAIL || mathAngleDistance(st->orbitYaw, tgt->yaw) >= 0x400) {
            st->orbitYaw = mathAngleBetweenPoints2D(tgt->x, tgt->z, *eyeX, *eyeZ);
        }
        if (gCamTargetDist > 150.0f) {
            camSetSettleMode(st, 0xF);
        }
    }
    if (handled == 0) {
        st->triggeredZone = -1;
    }
    st->activeZone = -1;
    st->activeZoneFlags = 0;
    st->activeZoneLink = 0xFF;
    st->flags &= ~2;
    return 0;
}

void camFindClearYaw(Actor *camActor, f32 unused, s16 yaw, u8 failCount) {
    Actor *tgt;
    s32 pad;
    s16 cnt;
    s16 saved;
    s16 out1;
    s16 out0;
    f32 x;
    f32 y;
    f32 z;
    s16 base;
    u8 sawCol;
    u8 again;
    u8 hit;
    u8 dir;
    u8 found;
    s16 step;
    CamState *cam;
    f32 f;

    cam = camActor->customState;
    tgt = cam->followActor;
    cnt = 0;
    out0 = 0xFFF;
    out1 = 0;
    base = cam->orbitYaw = yaw;
    found = 0;
    dir = 0;
    step = 0x80;
    f = 1.0f;
    if (cam->flags & 0x80000) {
        return;
    }
    if (cam->flags & 0x12000) {
        return;
    }
    if (cam->mode != CAM_MODE_FOLLOW && cam->mode != CAM_MODE_SWIM) {
        return;
    }
    if (gGlobalCutsceneFlags & 2) {
        return;
    }
    if (cam->clearYawFails >= 4) {
        return;
    }
    if (tgt->actorType == ACTOR_PLAYER_TINY) {
        if (gPlayerSlots[cam->playerIndex].sizeMode != PLAYER_SIZE_NORMAL) {
            f = 0.333f;
        }
    }
    camSetZoomLevel(camActor, 1);
    cam->followHeightGoal = 10.0f;
    camActor->distToFloor = 10.0f;
    cam->followDist = 5.0f;
    cam->flags |= 0x80000;
    do {
        again = 0;
        sawCol = camComputeFollowPos(camActor, cam->followActor, &x, &y, &z, -1.0f) == 1;
        while (cam->followDist < f * 100.0f && !sawCol && (hit = collisionTestSphere(x, y, z, 10.0f * f, &out1, &out0, 1, 0xBC)) == 0) {
            saved = cam->orbitYaw;
            cam->followDist += 10.0f * f;
            camActor->distToFloor += f * 3.0f;
            sawCol = camComputeFollowPos(camActor, cam->followActor, &x, &y, &z, -1.0f) == 1;
            cam->orbitYaw = saved;
        }
        if (hit) {
            cam->followDist -= f * 10.0f;
            camActor->distToFloor -= f * 3.0f;
        }
        if (f * 60.0f < cam->followDist && !sawCol) {
            found = 1;
        } else if ((hit || sawCol) && cnt < 0x1000) {
            again = 1;
            cam->orbitYaw = ((dir ? -1 : 1) * step + base) & 0xFFF;
            dir ^= 1;
            if (!dir) {
                step += 0x80;
            }
            cam->followDist = 5.0f;
            cam->followHeightGoal = 10.0f;
            camActor->distToFloor = 10.0f;
            cnt += 0x80;
        }
    } while (again);
    if (found || (cnt < 0x1000 && !sawCol)) {
        cam->followDistGoal = cam->followDist;
        camSetZoomForDistance(camActor, cam->followDist);
    } else {
        cam->clearYawFails += failCount;
        x = gPlayerSlots->eyeX;
        y = gPlayerSlots->eyeY;
        z = gPlayerSlots->eyeZ;
        camSetZoomLevel(camActor, 1);
        cam->followDist = cam->followDistGoal;
        camActor->distToFloor = cam->followHeightGoal;
        cam->orbitYaw = base;
    }
    cam->pendingTurn = 0;
    cam->flags |= 0x100000;
    cam->snapEyeX = x;
    cam->snapEyeY = y;
    cam->snapEyeZ = z;
    cam->preferredZoomLevel = cam->zoomLevel;
    cam->flags &= ~0x80000;
    cam->ceilingY = -32768.0f;
    gGlobalPauseFlags |= 0x2000;
    camActor->speedXZ = 0.0f;
}

extern u8 gCollisionArcWidened;

u8 camResolveWallCollision(Actor *camActor, f32 prevX, f32 prevZ, f32 *eyeX, f32 eyeY, f32 *eyeZ, f32 maxPush) {
    CamState *st = camActor->customState;
    s16 arcMin;
    s16 arcMax;
    u8 pad;
    s16 pushYaw;
    s16 pushDist;
    f32 radius;

    arcMin = 0;
    arcMax = 0xFFF;
    camActor->hasArcBounds = 0;
    st->wallCollisionMode = 0;
    radius = 0.0f;
    radius += 0.2 * CAM_MIN(180.0f, st->followDist);
    if (st->snapBehindFrames != 0) {
        radius -= 0.1 * st->snapBehindFrames;
    } else {
        radius -= 0.1 * st->repositionFrames;
    }
    if (collisionTestSphere(*eyeX, eyeY, *eyeZ, radius, &arcMin, &arcMax, 1, 0xBC)) {
        if (gCollisionArcWidened != 0) {
            st->wallCollisionMode = 2;
            pushYaw = (camActor->moveYaw + 0x800) & 0xFFF;
            pushDist = 0;
        } else {
            s16 arcMid;
            s16 proximity;

            arcMid = mathAngleArcMidpoint(arcMin, arcMax);
            prevX += 0.5 * mathSinF(arcMid);
            prevZ += 0.5 * mathCosF(arcMid);
            st->wallCollisionMode = 1;
            mathAngleClampToArc(camActor->moveYaw, camActor->moveYaw, arcMin, arcMax, &pushYaw);
            proximity = mathAngleArcProximityScale(arcMin, arcMax, camActor->yaw, 100);
            if (proximity < maxPush) {
                pushDist = proximity;
            } else {
                pushDist = maxPush;
            }
        }
        camActor->hasArcBounds = 1;
        *eyeX = mathSinF(pushYaw) * pushDist + prevX;
        *eyeZ = mathCosF(pushYaw) * pushDist + prevZ;
        if (st->snapBehindFrames != 0) {
            st->followDist -= 5.0f;
        } else {
            st->orbitYaw = mathAngleBetweenPoints2D(st->followActor->x, st->followActor->z, *eyeX, *eyeZ);
        }
        st->repositionFrames = 0;
        camActor->arcMoveYaw = pushYaw;
        if (!(st->flags & 0x2008) && !(gGlobalOverlayFlags & 1) && gCamLookAheadTargetDist < st->followDist) {
            camSetZoomForDistance(camActor, gCamLookAheadTargetDist);
        }
    } else {
        if (!(st->flags & 0x2000)) {
            if (st->zoomLevel != st->preferredZoomLevel) {
                camSetZoomLevel(camActor, st->preferredZoomLevel);
            }
        }
        st->unk1C = 0.0f;
    }
    return camActor->hasArcBounds;
}

s32 camHandleOcclusion(Actor *camActor, u8 allowNudge, u8 requireSide) {
    CamState *st = camActor->customState;
    s32 pad;
    f32 diff;
    u8 pastLimit;
    u8 pastLeft;
    u8 pastRight;
    u8 pastRetry;
    PlayerState *targetState;

    diff = gCamTargetDist - gPlayerSlots[st->playerIndex].nearClip;
    targetState = st->followActor->customState;
    pastLimit = 40.0f < gCamTargetDist && targetState->depthCenter < diff;
    pastLeft = targetState->depthLeft < diff;
    pastRight = targetState->depthRight < diff;
    pastRetry = targetState->depthFeet < diff;
    if (requireSide && !pastLeft && !pastRight) {
        pastLimit = 0;
    }
    if (pastLimit != 0) {
        if (allowNudge && st->followActor->speedXZ != 0.0f) {
            if (pastLeft && !pastRight) {
                st->orbitYaw += 0x32;
                camSetSettleMode(st, 0xA);
            } else if (pastRight && !pastLeft) {
                st->orbitYaw -= 0x32;
                camSetSettleMode(st, 0xA);
            }
        }
        st->occludedFrames++;
        if (pastRetry && st->occludedFrames >= 0x15) {
            st->occludedFrames = 0;
            if (st->followActor->speedXZ != 0.0f && st->followActor->state != PLAYER_STATE_MAP_PATH_HANG) {
                camFindClearYaw(camActor, 0.0f, st->orbitYaw, 1);
            } else {
                camFindClearYaw(camActor, 0.0f, st->followActor->yaw, 1);
            }
        }
        return 1;
    } else {
        st->clearYawFails = 0;
        st->occludedFrames = 0;
    }
    return 0;
}

extern s8 gCamAutoRotate; // ORIG: this TU reads it signed (lb v1 at 0x5d8c for the == 1 test); 450.c defines it u8 (menu/3E10 lbu)

u8 camShouldAutoRotate(Actor *camActor, CamState *st, Actor *target) {
    return target->state == PLAYER_STATE_LEDGE_HANG
        || ((gGlobalOverlayFlags & 0x4000004) && target->speedXZ != 0.0f)
        || (gGlobalOverlayFlags & 0x8000000)
        || (st->flags & 4)
        || ((st->flags & 8) && target->speedXZ != 0.0f)
        || (gCamAutoRotate == 1 && target->speedXZ != 0.0f && menuIsTransitionType3Or4() == 0)
        || st->mode == CAM_MODE_THRUST_FLIGHT
        || st->mode == CAM_MODE_GUN_CROUCH
        || st->mode == CAM_MODE_SWIM
        || st->mode == CAM_MODE_PATH_ATTACHED
        || (st->wallCollisionMode != 0 && target->speedXZ != 0.0f)
        || target->state == PLAYER_STATE_TWIRL
        || target->actorType == ACTOR_PLAYER_RAMBI;
}

extern u8 gViewportCount;
extern f32 gScreenFadeProgress;

u8 camComputeFollowPos(Actor *camActor, Actor *target, f32 *outX, f32 *outY, f32 *outZ, f32 lookAhead) {
    CamState *cam = camActor->customState;
    PlayerState *targetState = target->customState;
    f32 x;
    f32 y;
    f32 z;
    s16 turnSpeed;
    u8 ret;
    s16 targetYaw;
    s16 diff;
    f32 dist;
    f32 baseY;
    s32 pad[2];
    s16 nodeYaw;
    s16 otherYaw;
    f32 nodeAX;
    f32 nodeAY;
    f32 nodeAZ;
    f32 nodeBX;
    f32 nodeBY;
    f32 nodeBZ;

    ret = 0;
    y = 0.0f;
    dist = cam->followDist;
    baseY = cam->followBaseY;
    if ((targetState->stateFlags & 0x800000) && (target->contactFlags & 1) && !(target->prevContactFlags & 1)) {
        targetState->stateFlags &= ~0x800000;
    }
    if ((gGlobalOverlayFlags & 1) && (cam->flags & 4) && !(cam->flags & 0x4000) && cam->mode != CAM_MODE_THRUST_FLIGHT) {
        turnSpeed = target->speedXZ;
        if (cam->secondTargetX != 0 && cam->secondTarget != NULL) {
            targetYaw = mathAngleBetweenPoints2D(cam->secondTargetX + (cam->secondTarget->x - cam->secondTargetX) * 0.35,
                                            cam->secondTargetZ + (cam->secondTarget->z - cam->secondTargetZ) * 0.35,
                                            target->x, target->z);
        } else {
            if (cam->secondTarget != NULL) {
                targetYaw = mathAngleBetweenPoints2D(cam->secondTarget->x, cam->secondTarget->z, target->x, target->z);
            } else {
                targetYaw = target->yaw;
            }
        }
    } else {
        switch (target->state) {
            case PLAYER_STATE_SWING_HANG:
            case PLAYER_STATE_SWING_LEAP:
                actorGetNodePos(target, 0xC, &nodeAX, &nodeAY, &nodeAZ);
                actorGetNodePos(target, 1, &nodeBX, &nodeBY, &nodeBZ);
                nodeYaw = mathAngleBetweenPoints2D(nodeAX, nodeAZ, nodeBX, nodeBZ) & 0xFE00;
                if (actorTableContains(targetState->pathOwner) != 0) {
                    otherYaw = targetState->pathOwner->yaw;
                    if (nodeYaw < otherYaw) {
                        diff = otherYaw - nodeYaw;
                    } else {
                        diff = nodeYaw - otherYaw;
                    }
                    if (diff > 0x400 && diff < 0xC18) {
                        targetYaw = (otherYaw + 0x92C) & 0xFFF;
                    } else {
                        targetYaw = (otherYaw + 0x12C) & 0xFFF;
                    }
                } else {
                    targetYaw = target->yaw;
                }
                turnSpeed = 5;
                break;
            case PLAYER_STATE_LEDGE_HANG:
                turnSpeed = 0x64;
                targetYaw = target->yaw;
                break;
            default:
                turnSpeed = target->speedXZ;
                if (cam->flags & 0x4000) {
                    targetYaw = (target->yaw + 0x800) & 0xFFF;
                } else {
                    targetYaw = target->yaw;
                }
                break;
        }
    }
    if (lookAhead >= 0.0f && cam->mode != CAM_MODE_ZONE) {
        if (gViewportCount == 1) {
            if (target->state == PLAYER_STATE_UNDERWATER_SWIM) {
                camHandleOcclusion(camActor, 0, 1);
            } else if (target->state == PLAYER_STATE_MAP_PATH_HANG || target->state == PLAYER_STATE_SURFACE_SWIM || target->state == PLAYER_STATE_TWIRL) {
                camHandleOcclusion(camActor, 0, 0);
            } else if (hudCanRender() != 0 && cam->repositionFrames == 0) {
                if (target->actorType != ACTOR_PLAYER_RAMBI && target->actorType != ACTOR_PLAYER_ENGUARDE && gPlayerSlots->sizeMode != PLAYER_SIZE_LARGE) {
                    if (target->state != PLAYER_STATE_SKID_TURN && target->state != PLAYER_STATE_LAUNCH_WAIT && target->state != PLAYER_STATE_SWING_HANG && target->state != PLAYER_STATE_HOLD_IDLE &&
                        target->state != PLAYER_STATE_HOLD_MOVE && target->state != PLAYER_STATE_HOLD_JUMP && target->state != PLAYER_STATE_HOLD_PICKUP && target->state != PLAYER_STATE_CROUCH_HIGH_JUMP &&
                        !(cam->flags & 0x12000) && !(gGlobalCutsceneFlags & 2) && target->state != PLAYER_STATE_SWING_LEAP && target->state != PLAYER_STATE_THRUST_FLIGHT &&
                        target->state != PLAYER_STATE_WARP_PAD && target->state != PLAYER_STATE_WARP_SHRINK && target->state != PLAYER_STATE_WARP_FADE && target->state != PLAYER_STATE_SPRINT_MOVE &&
                        target->state != PLAYER_STATE_UNDERWATER_SWIM) {
                        camHandleOcclusion(camActor, target->speedXZ != 0.0f ? 1 : 0, 0);
                    }
                }
            }
        }
        if (!(cam->flags & 0x100) && gScreenFadeProgress == 0.0f && 2.0 * cam->followDist < gCamLookAheadTargetDist && cam->blendRampFramesLeft == 0 &&
            cam->mode != CAM_MODE_SWIM && !(gGlobalCutsceneFlags & 2) && !(gGlobalOverlayFlags & 0x2001)) {
            camFindClearYaw(camActor, -1.0f, cam->orbitYaw, 0);
        } else {
            if (cam->wallCollisionMode != 0 && cam->followDist * 1.2 < gCamLookAheadTargetDist) {
                if (*outY - (cam->waterY < cam->followBaseY ? cam->followBaseY : cam->waterY) > 50.0f && cam->zoomLevel >= 2) {
                    camSetZoomLevel(camActor, 1);
                    camActor->distToFloor -= 120.0f;
                } else {
                    camActor->distToFloor += 5.0;
                }
            } else if (cam->wallCollisionMode == 2) {
                camActor->distToFloor += 20.0f;
            }
        }
    }
    if (cam->mode != CAM_MODE_ZONE && camShouldAutoRotate(camActor, cam, target) != 0) {
        camTurnYawToward(cam, turnSpeed, targetYaw);
    }
    switch (target->state) {
        case PLAYER_STATE_THRUST_FLIGHT:
            if (gGlobalCutsceneFlags & 2) {
                dist = 100.0f;
                y += target->y + 30.0f + (target->y - target->floorY) * 0.5;
            } else {
        case 0x0:
        case PLAYER_STATE_FLAP_GLIDE:
        case PLAYER_STATE_HOVER:
        case 0x22:
        case PLAYER_STATE_AIR_ATTACK:
        case PLAYER_STATE_HURT_DAMAGE:
        case 0x35:
        case PLAYER_STATE_CROUCH_HIGH_JUMP:
        case PLAYER_STATE_SWING_HANG:
        case PLAYER_STATE_SWING_LEAP:
        case PLAYER_STATE_MAP_PATH_JUMP_OFF:
        case PLAYER_STATE_LEDGE_HANG:
        case PLAYER_STATE_LEDGE_CLIMB:
        case PLAYER_STATE_TWIRL:
        case PLAYER_STATE_FLOAT:
                y += target->y + camActor->distToFloor;
            }
            break;
        case PLAYER_STATE_MAP_PATH_HANG:
            if (gGlobalCutsceneFlags & 2) {
                y += cam->followBaseY + camActor->distToFloor;
            } else if ((cam->flags & 0x2000) && !(target->contactFlags & 0x80)) {
                y += target->y - cam->stickLookY;
            } else {
                y += target->prevY + 10.0f;
            }
            break;
        case PLAYER_STATE_SURFACE_SWIM:
        case PLAYER_STATE_SWIM_ANIMAL_SURFACE:
        case PLAYER_STATE_SWIM_ANIMAL_SURFACE_CHARGE:
        case PLAYER_STATE_SWIM_ANIMAL_LEAP:
            y += target->y + (camActor->distToFloor < 30.0f ? 30.0f : camActor->distToFloor);
            break;
        case PLAYER_STATE_HURT_SWIM:
        case PLAYER_STATE_LAUNCH_WAIT_SWIM:
        case PLAYER_STATE_UNDERWATER_SWIM:
        case PLAYER_STATE_SWIM_ANIMAL_UNDERWATER:
        case PLAYER_STATE_SWIM_ANIMAL_UNDERWATER_CHARGE:
            y += target->y;
            if ((gGlobalOverlayFlags & 0x20) && gCamTargetWaterDepth >= 0xC9) {
                y += 80.0f * mathSinF(camActor->roll);
            }
            break;
        case PLAYER_STATE_FELL_OUT:
            y += target->prevPeakY;
            break;
        case PLAYER_STATE_BOOSTED_JUMP:
            if (targetState->stateFlags & 0x800000) {
                y += target->y + camActor->distToFloor;
            } else {
        case PLAYER_STATE_SLOPE_SLIDE:
        case PLAYER_STATE_SLOPE_SLIDE_BACKWARD:
        case PLAYER_STATE_JUMP:
        case PLAYER_STATE_GROUND_POUND:
        case PLAYER_STATE_CROUCH_LEAP:
        case PLAYER_STATE_FALL:
        case PLAYER_STATE_LONG_FALL:
        case PLAYER_STATE_RUN_ATTACK:
        case PLAYER_STATE_SPRINT_JUMP:
        case PLAYER_STATE_LAUNCH_WAIT:
        case PLAYER_STATE_HOLD_JUMP:
        case PLAYER_STATE_GUN_JUMP:
                if (target->peakY - target->y > 50.0f) {
                    baseY = cam->targetAnchorY;
                }
        default:
                if (target->contactFlags & 2) {
                    if (baseY < target->waterY) {
                        baseY = target->waterY;
                    }
                }
                y += baseY + camActor->distToFloor;
            }
            break;
    }
    if (targetState->stateFlags & 0x200) {
        cam->eyeRaiseFrames = 0x3C;
    }
    if (cam->eyeRaiseFrames != 0) {
        cam->eyeRaiseFrames--;
        y += 130.0f;
    }
    x = target->x - mathSinF(cam->orbitYaw) * dist;
    z = target->z - mathCosF(cam->orbitYaw) * dist;
    if (lookAhead > 0.0f) {
        x += lookAhead * mathSinF(cam->lookAheadYaw);
        z += lookAhead * mathCosF(cam->lookAheadYaw);
    }
    if (cam->shakeFrames != 0) {
        camApplyShake(cam, &x, &y, &z, cam->shakeStrength, 0);
    }
    *outX = x;
    *outY = y;
    *outZ = z;
    if (cam->mode != CAM_MODE_PATH_ATTACHED) {
        ret = camFloorSnap(camActor, cam, *outX, &y, *outZ, lookAhead >= 0.0f ? 0 : 1);
        if (ret != 0 || y < *outY) {
            *outY = y;
        }
    }
    return ret;
}

void camComputeFocusPos(CamState *st, f32 *outX, f32 *outY, f32 *outZ) {
    Actor *actor = st->followActor;
    f32 f;
    f32 y;
    s16 idx;

    f = (actor->state == PLAYER_STATE_LEDGE_HANG || actor->state == PLAYER_STATE_MAP_PATH_HANG || actor->state == PLAYER_STATE_SWING_HANG || actor->state == PLAYER_STATE_SWING_LEAP || actor->state == PLAYER_STATE_CROUCH_HIGH_JUMP) ? 0.11 : 0.17;
    y = 0.0f;
    if (actor->eyeHeight > 0x14) {
        idx = 0x14;
    } else {
        idx = actor->eyeHeight;
    }
    if (gCamTargetPitchDelta >= 0.0f) {
        y = CAM_MIN(1.0, (f < gCamTargetPitchDelta ? gCamTargetPitchDelta - f : 0.0f) * 2);
    } else if (gCamTargetPitchDelta < -0.1) {
        y = 0.0 - CAM_MAX(CAM_MIN((gCamTargetPitchDelta - f) + 0.3, 0.0) * 2, -1.0);
    }
    if (st->secondTarget != NULL) {
        *outX = st->secondTarget->x + (actor->x - st->secondTarget->x) * 0.9;
        *outZ = st->secondTarget->z + (actor->z - st->secondTarget->z) * 0.9;
    } else {
        *outX = actor->x;
        *outZ = actor->z;
    }
    *outY = ((st->targetAnchorY + idx) - (st->followBaseY + idx)) * y + (st->followBaseY + idx);
}

void camComputeFocusPosOffset(CamState *st, f32 *outX, f32 *outY, f32 *outZ, f32 offset) {
    camComputeFocusPos(st, outX, outY, outZ);
    *outX += offset * mathSinF(st->lookAheadYaw);
    *outZ += offset * mathCosF(st->lookAheadYaw);
}

u8 camSetZoomLevel(Actor *cam, s16 level) {
    CamState *st = cam->customState;
    u8 old;
    s16 zoomSet;

    zoomSet = (gPlayerCharacterId[st->playerIndex] * 2 + (gPlayerSlots[st->playerIndex].sizeMode != PLAYER_SIZE_NORMAL)) + 7;
    old = st->zoomLevel;
    if ((st->flags & 0x2000) && level > 1) {
        level = 1;
    }
    if ((gGlobalOverlayFlags & 0x10) && level > 1) {
        level = 1;
    }
    if (gCurrentMap == MAP_FRANTIC_FACTORY_BOSS) {
        zoomSet = 0;
    } else if (gGlobalCutsceneFlags & 2) {
        zoomSet = 2;
    } else if ((gGlobalOverlayFlags & 1) && gCurrentMap != MAP_GLOOMY_GALLEON_BOSS) {
        zoomSet = 3;
    } else if (gGlobalOverlayFlags & 0x80) {
        zoomSet = 4;
    } else if (st->flags & 0x20000) {
        zoomSet = 5;
    } else if (gGlobalOverlayFlags & 0x4000000) {
        zoomSet = 6;
    } else if (st->mode == CAM_MODE_SWIM || st->mode == CAM_MODE_PATH_ATTACHED || st->mode == CAM_MODE_THRUST_FLIGHT) {
        zoomSet = 1;
    }
    st->followDistGoal = gCamZoomTable[zoomSet][level].distance;
    st->followHeightGoal = gCamZoomTable[zoomSet][level].height;
    st->zoomLevel = level;
    return old;
}

void camSetZoomForDistance(Actor *cam, s16 distance) {
    CamState *st = cam->customState;
    s16 zoomSet;
    s16 best;
    s16 i;

    zoomSet = gPlayerCharacterId[st->playerIndex] * 2 + (gPlayerSlots[st->playerIndex].sizeMode != PLAYER_SIZE_NORMAL) + 7;
    best = 1;
    if (gCurrentMap == MAP_FRANTIC_FACTORY_BOSS) {
        zoomSet = 0;
    } else if (gGlobalCutsceneFlags & 2) {
        zoomSet = 2;
    } else if ((gGlobalOverlayFlags & 1) && gCurrentMap != MAP_GLOOMY_GALLEON_BOSS) {
        zoomSet = 3;
    } else if (gGlobalOverlayFlags & 0x80) {
        zoomSet = 4;
    } else if (st->flags & 0x20000) {
        zoomSet = 5;
    } else if (gGlobalOverlayFlags & 0x4000000) {
        zoomSet = 6;
    } else if (st->mode == CAM_MODE_SWIM || st->mode == CAM_MODE_PATH_ATTACHED || st->mode == CAM_MODE_THRUST_FLIGHT) {
        zoomSet = 1;
    }
    for (i = 2; i < 4; i++) {
        if (distance >= gCamZoomTable[zoomSet][i].distance) {
            best = i;
        }
    }
    camSetZoomLevel(cam, best);
}

extern Actor *gActivePlayerActor;
void camReturnToFollow(Actor *camActor, Actor *targetActor) {
    CamState *s;
    s32 pad1;
    s32 pad2;
    u8 pad3;
    u8 prev;

    s = camActor->customState;
    prev = s->mode;

    if (gActivePlayerActor->soundSlots[0] != -1) {
        sfxStopSlotSound(gActivePlayerActor, 0);
    }
    s->target.eyeActor = NULL;
    s->pendingTurn = 0;
    s->mode = CAM_MODE_FOLLOW;
    s->ceilingY = -32768.0f;
    switch (prev) {
        case CAM_MODE_FIRST_PERSON:
        case CAM_MODE_FAIRY_CAMERA:
            camStartBlendRamp(s, 0xA);
            s->orbitYaw = targetActor->yaw;
            break;
        case CAM_MODE_ZONE:
            if (s->activeZoneType == CAM_ZONE_FOLLOW_RAIL) {
                if (mathAngleDistance(s->orbitYaw, targetActor->yaw) < 0x400) {
                    camSnapBehindTarget(camActor);
                }
            }
            s->activeZoneType = CAM_ZONE_NONE;
        default:
            camStartBlendRamp(s, 0x14);
            break;
    }
}

void camSetFollowMode(Actor *camActor) {
    CamState *st = camActor->customState;

    st->target.eyeActor = NULL;
    st->mode = CAM_MODE_FOLLOW;
}

void camComputeTargetEyePos(Actor *camActor, f32 *outX, f32 *outY, f32 *outZ) {
    CamState *st = camActor->customState;
    CamTargetBlock *p = &st->target;
    s16 angle;
    PlayerState *targetState;
    s8 mult;
    s32 pad;

    angle = (p->eyeActor->yaw + p->eyeYaw) & 0xFFF;
    targetState = st->followActor->customState;
    mult = 1;
    if (st->followActor->state == PLAYER_STATE_FELL_OUT || st->followActor->state == 0x38) {
        return;
    }
    *outX = mathSinF(angle) * p->eyeDist + p->eyeActor->x;
    *outZ = mathCosF(angle) * p->eyeDist + p->eyeActor->z;
    *outY = p->eyeActor->y + p->eyeHeight;
    if (gCurrentMap == MAP_JUNGLE_JAPES_MINECART || gCurrentMap == MAP_ANGRY_AZTEC_RACE || gCurrentMap == MAP_FUNGI_FOREST_MINECART || gCurrentMap == MAP_CREEPY_CASTLE_MINECART) {
        if (targetState->stateFlags & 0x10000002) {
            mult = -1;
        }
        *outY += (mult * p->eyeDist) * mathSinF(p->eyeActor->roll);
    }
    if (p->framesLeft != 0) {
        p->framesLeft--;
        if (p->framesLeft == 0 || (!(st->followActor->prevContactFlags & 1) && (st->followActor->contactFlags & 1))) {
            p->eyeActor = NULL;
            camResetPlayer(st->followActor, st->playerIndex);
            gGlobalPauseFlags |= 0x2000;
            if (gScreenRenderFlags & 0x10) {
                gScreenRenderFlags &= ~0x10;
                gLetterboxRetractTimer = 0xFF;
            }
        }
    }
}

void camComputeTargetFocusPos(CamState *st, f32 *outX, f32 *outY, f32 *outZ) {
    CamTargetBlock *p;
    s16 angle;

    p = &st->target;
    angle = (p->eyeActor->yaw + p->focusYaw) & 0xFFF;
    *outX = mathSinF(angle) * p->focusDist + p->focusActor->x;
    *outZ = mathCosF(angle) * p->focusDist + p->focusActor->z;
    *outY = p->focusActor->y + p->focusHeight;
}

void camComputeFirstPersonEyeFocus(Actor *camActor, f32 *eyeX, f32 *eyeY, f32 *eyeZ, f32 *focusX, f32 *focusY, f32 *focusZ) {
    CamState *st = camActor->customState;
    Actor *tgt = st->followActor;
    s16 angle;
    s32 h;

    *eyeX = tgt->x;
    if (tgt->state == PLAYER_STATE_FIRST_PERSON_SWIM || tgt->state == PLAYER_STATE_FAIRY_CAMERA_SWIM) {
        h = tgt->eyeHeight < 0xF ? 0xF : tgt->eyeHeight;
        *eyeY = h + tgt->y;
    } else if (gCurrentMap == MAP_FUNGI_FOREST) {
        h = tgt->eyeHeight < 0x16 ? 0x16 : tgt->eyeHeight;
        *eyeY = h + tgt->y;
    } else {
        h = tgt->eyeHeight < 0xA ? 0xA : tgt->eyeHeight;
        *eyeY = h + tgt->y;
    }
    *eyeZ = tgt->z;
    if (tgt->hasArcBounds != 0) {
        angle = mathAngleArcMidpoint(tgt->arcYawMin, tgt->arcYawMax);
        *eyeX += 5.0 * mathSinF(angle);
        *eyeZ += 5.0 * mathCosF(angle);
    }
    *focusX = tgt->x - mathSinF(st->orbitYaw) * 50.0f;
    *focusY = tgt->y - (camActor->distToFloor - 138.0f);
    *focusZ = tgt->z - mathCosF(st->orbitYaw) * 50.0f;
}

f32 camAngleLerpRad(f32 a, f32 b, f32 t) {
    f32 diff = a - b;

    if (diff > 3.1415927f) {
        b += 6.2831855f;
    } else if (diff < -3.1415927f) {
        a += 6.2831855f;
    }
    return a + (b - a) * t;
}

void camComputeEyeFocus(Actor *camActor, f32 *eyeX, f32 *eyeY, f32 *eyeZ, f32 *focusX, f32 *focusY, f32 *focusZ, Actor *target) {
    static f32 sStepEyeX;
    static f32 sStepEyeY;
    static f32 sStepEyeZ;
    static f32 sStepLookX;
    static f32 sStepLookY;
    static f32 sStepLookZ;
    CamState *cam;
    s16 *list;
    s16 count;
    u8 type;
    CamPathPointPos *pos;
    f32 dz;
    f32 dx;
    f32 dy;
    CamPathPoint *p;
    f32 savedX;
    f32 savedY;
    f32 savedZ;
    CamPathPointOrbit *orbit;
    u8 idx[4];
    f32 posX;
    f32 posY;
    f32 posZ;
    f32 lookX;
    f32 lookY;
    f32 lookZ;
    f32 scale;
    f32 t;
    s32 pad1;
    f32 dist;
    f32 height;
    s16 angle;
    s16 angleD;
    s16 angleT;
    f64 ratio;
    s32 pad2;
    CamSplineKeyPosLook *e0;
    CamSplineKeyPosLook *e1;
    CamSplineKeyPosLook *e2;
    CamSplineKeyPosLook *e3;
    CamSplineKeyPos *k0;
    CamSplineKeyPos *k1;
    CamSplineKeyPos *k2;
    CamSplineKeyPos *k3;
    f32 blend;
    s16 yaw;
    f32 pitchD;
    f32 pitchT;
    s32 pad4;
    f32 pitch;
    f32 dist2D;
    f32 dist3D;
    f32 zoom;
    s32 pad5;
    f32 yOffset;

    cam = camActor->customState;
    p = &gCamActivePaths->nodes[gCamPathNode];
    savedX = *eyeX;
    savedY = *eyeY;
    savedZ = *eyeZ;
    if (gGameMode == GAME_MODE_CAM_PATH && (p->type == CAM_POINT_SPLINE_LOOK || p->type == CAM_POINT_SPLINE)) {
        count = (p->u.spline.keyCount - 1 < 0) ? 0 : p->u.spline.keyCount - 1;
        target->splineT = LERP(count, 0, gCamPathStepProgress);
        target->yawSpeed = target->splineT;
        target->splineT -= target->yawSpeed;
    } else {
        count = (gCamActivePaths->segLists[target->camSegListIndex].count - 1 < 0) ? 0 : gCamActivePaths->segLists[target->camSegListIndex].count - 1;
    }
    idx[0] = (target->yawSpeed - 1 < 0) ? 0 : target->yawSpeed - 1;
    idx[1] = target->yawSpeed;
    idx[2] = (target->yawSpeed + 1 >= count) ? count : target->yawSpeed + 1;
    idx[3] = (target->yawSpeed + 2 >= count) ? count : target->yawSpeed + 2;
    if (gGameMode != GAME_MODE_CAM_PATH) {
        if (cam->mode == CAM_MODE_FIRST_PERSON || cam->mode == CAM_MODE_FAIRY_CAMERA) {
            if (target->state != PLAYER_STATE_FIRST_PERSON && target->state != PLAYER_STATE_FIRST_PERSON_SWIM && target->state != PLAYER_STATE_FAIRY_CAMERA && target->state != PLAYER_STATE_FAIRY_CAMERA_SWIM &&
                target->state != PLAYER_STATE_FAIRY_PHOTO && target->state != PLAYER_STATE_FAIRY_PHOTO_SWIM) {
                camExitFirstPerson(camActor);
                gGlobalPauseFlags |= 0x2000;
            }
        } else {
            switch (target->state) {
                case PLAYER_STATE_DEATH:
                    if (gPlayerCount >= 2 && gSplitScreenMode != SPLIT_SCREEN_PER_PLAYER_VIEW) { // ORIG: the target loads gPlayerCount and gSplitScreenMode and tests both into an empty body (lbu/slti/bnezl/lbu/beqzl at 0x7904-0x7928)
                    }
                    break;
                case PLAYER_STATE_SWING_HANG:
                case PLAYER_STATE_SWING_LEAP:
                    if (cam->mode == CAM_MODE_FOLLOW) {
                        camStartBlendRamp(cam, 0x50);
                        cam->mode = CAM_MODE_PATH_ATTACHED;
                        camSetZoomLevel(camActor, 2);
                    }
                    break;
                case PLAYER_STATE_LAUNCH_WAIT_SWIM:
                case PLAYER_STATE_SURFACE_SWIM:
                case PLAYER_STATE_UNDERWATER_SWIM:
                case PLAYER_STATE_SWIM_ANIMAL_UNDERWATER:
                case PLAYER_STATE_SWIM_ANIMAL_UNDERWATER_CHARGE:
                    if (cam->mode == CAM_MODE_FOLLOW || cam->mode == CAM_MODE_PATH_ATTACHED) {
                        camStartBlendRamp(cam, 0x50);
                        cam->mode = CAM_MODE_SWIM;
                        cam->flags |= 0x40;
                    }
                    break;
                case PLAYER_STATE_THRUST_FLIGHT:
                    if (cam->mode != CAM_MODE_THRUST_FLIGHT && cam->mode != CAM_MODE_ZONE) {
                        cam->mode = CAM_MODE_THRUST_FLIGHT;
                        camStartBlendRamp(cam, 0x1E);
                    }
                    break;
                case PLAYER_STATE_GUN_CROUCH:
                    if (!(gGlobalOverlayFlags & 0x80) && cam->mode != CAM_MODE_GUN_CROUCH && cam->mode != CAM_MODE_ZONE) {
                        cam->mode = CAM_MODE_GUN_CROUCH;
                        camStartBlendRamp(cam, 0x1E);
                    }
                    break;
                default:
                    if (cam->mode == CAM_MODE_THRUST_FLIGHT || cam->mode == CAM_MODE_PATH_ATTACHED || cam->mode == CAM_MODE_GUN_CROUCH) {
                        camSetZoomForDistance(camActor, cam->followDist);
                        camStartBlendRamp(cam, 0x14);
                        cam->mode = CAM_MODE_FOLLOW;
                        cam->followBaseY = target->y;
                    }
                    break;
            }
        }
        if (cam->mode != CAM_MODE_TARGET_LOCKED && cam->mode != CAM_MODE_HOLD && (!(gScreenRenderFlags & 0x10) || gPlayerInputSource == INPUT_SOURCE_WAYPOINT_PATH) &&
            cam->mode != CAM_MODE_TARGET_EYE && cam->mode != CAM_MODE_FIXED_EYE && cam->zoomLevel != 0) {
            if (camEvaluateZones(camActor, eyeX, eyeY, eyeZ, focusX, focusY, focusZ) != 0) {
                cam->mode = CAM_MODE_ZONE;
            } else if (cam->target.eyeActor != NULL) {
                cam->mode = CAM_MODE_TARGET;
            } else if (cam->mode == CAM_MODE_FIRST_PERSON || cam->mode == CAM_MODE_ZONE) {
                camReturnToFollow(camActor, target);
            } else if (cam->mode == CAM_MODE_SWIM) {
                switch (target->state) {
                    case PLAYER_STATE_HURT_SWIM:
                    case PLAYER_STATE_LAUNCH_WAIT_SWIM:
                    case PLAYER_STATE_SURFACE_SWIM:
                    case PLAYER_STATE_UNDERWATER_SWIM:
                    case PLAYER_STATE_WATER_JUMP:
                    case PLAYER_STATE_SWIM_ANIMAL_UNDERWATER:
                    case PLAYER_STATE_SWIM_ANIMAL_UNDERWATER_CHARGE:
                    case PLAYER_STATE_SWIM_ANIMAL_LEAP:
                        break;
                    default:
                        camSetZoomForDistance(camActor, gCamTargetDist);
                        cam->mode = CAM_MODE_FOLLOW;
                        cam->flags |= 0x20;
                        cam->ceilingY = -32768.0f;
                        break;
                }
            }
        }
        cam->flags &= ~0x40000;
    }
    switch (gGameMode) {
        case GAME_MODE_CAM_PATH:
            type = p->type;
            if (type == CAM_POINT_BLEND_NEXT) {
                list = gCamActivePaths->pathLists[gCamPathIndex].nodes;
                p = &gCamActivePaths->nodes[list[gCamPathStep]];
                if (p->type == CAM_POINT_WAIT || p->type == CAM_POINT_SFX) {
                    p = &gCamActivePaths->nodes[list[gCamPathStep + 1]];
                }
                if (gCamPathStepFrames == gCamPathFramesLeft + 1) {
                    sStepEyeX = *eyeX;
                    sStepEyeY = *eyeY;
                    sStepEyeZ = *eyeZ;
                    sStepLookX = *focusX;
                    sStepLookY = *focusY;
                    sStepLookZ = *focusZ;
                }
            } else if (gCamPathStepFrames == gCamPathFramesLeft + 1) {
                sStepLookX = *focusX - *eyeX;
                sStepLookY = *focusY - *eyeY;
                sStepLookZ = *focusZ - *eyeZ;
            }
            if (type == CAM_POINT_BLEND_NEXT) {
                target->yawSpeed = 0;
                target->splineT = 0.0;
                idx[0] = 0;
                idx[1] = 0;
                t = 1.0f;
                idx[2] = (target->yawSpeed + 1 >= count) ? count : target->yawSpeed + 1;
                idx[3] = (target->yawSpeed + 2 >= count) ? count : target->yawSpeed + 2;
            } else {
                t = gCamPathStepProgress;
            }
            switch (p->type) {
                case CAM_POINT_ORBIT:
                case CAM_POINT_ORBIT_SNAP:
                case CAM_POINT_ORBIT_KEEP_LOOK:
                    orbit = &p->u.orbit;
                    dist = LERP(orbit->distStart, orbit->distEnd, t);
                    height = LERP(orbit->heightStart, orbit->heightEnd, t);
                    angle = mathAngleLerp(orbit->angleStart, orbit->angleEnd, t);
                    posX = mathSinF(target->yaw - angle) * dist + target->x;
                    posZ = mathCosF(target->yaw - angle) * dist + target->z;
                    posY = target->y + height;
                    gPlayerSlots[cam->playerIndex].fov = LERP(orbit->fovStart, orbit->fovEnd, t);
                    if (p->type != CAM_POINT_ORBIT_KEEP_LOOK) {
                        break;
                    }
                    lookX = posX + sStepLookX;
                    lookY = posY + sStepLookY;
                    lookZ = posZ + sStepLookZ;
                default:
                    goto apply_view;
                case CAM_POINT_FIXED_EYE:
                    posX = p->u.pos.x;
                    posY = p->u.pos.y;
                    posZ = p->u.pos.z;
                    break;
                case CAM_POINT_TETHER:
                    pos = &p->u.pos;
                    dz = target->z - pos->z;
                    dx = target->x - pos->x;
                    dy = target->y - pos->y;
                    ratio = pos->maxDist / sqrtf(dz * dz + (dx * dx + dy * dy));
                    scale = (ratio > 1.0) ? 1.0 : ratio;
                    posX = (pos->x - target->x) * scale + target->x;
                    posY = (pos->y - target->floorY) * scale + target->floorY;
                    posZ = (pos->z - target->z) * scale + target->z;
                    break;
                case CAM_POINT_SEGMENT:
                    camClosestPointOnSegment(target->x, target->y, target->z, p->u.seg.x, p->u.seg.y, p->u.seg.z,
                                  p->u.seg.x + p->u.seg.dx, p->u.seg.y + p->u.seg.dy,
                                  p->u.seg.z + p->u.seg.dz, &posX, &posY,
                                  &posZ);
                    break;
                case CAM_POINT_KEEP_EYE:
                    posX = *eyeX;
                    posY = *eyeY;
                    posZ = *eyeZ;
                    break;
                case CAM_POINT_SPLINE_LOOK:
                    e0 = &((CamSplineKeyPosLook *) p->u.spline.keys)[idx[0]];
                    e1 = &((CamSplineKeyPosLook *) p->u.spline.keys)[idx[1]];
                    e2 = &((CamSplineKeyPosLook *) p->u.spline.keys)[idx[2]];
                    e3 = &((CamSplineKeyPosLook *) p->u.spline.keys)[idx[3]];
                    posX = splineEvalCubic(target->splineT, e0->x, e1->x, e2->x, e3->x);
                    posY = splineEvalCubic(target->splineT, e0->y, e1->y, e2->y, e3->y);
                    posZ = splineEvalCubic(target->splineT, e0->z, e1->z, e2->z, e3->z);
                    lookX = splineEvalCubic(target->splineT, e0->lookX, e1->lookX, e2->lookX, e3->lookX);
                    lookY = splineEvalCubic(target->splineT, e0->lookY, e1->lookY, e2->lookY, e3->lookY);
                    lookZ = splineEvalCubic(target->splineT, e0->lookZ, e1->lookZ, e2->lookZ, e3->lookZ);
                    gPlayerSlots[cam->playerIndex].fov =
                        splineEvalCubic(target->splineT, e0->fov, e1->fov, e2->fov, e3->fov);
                    if (gCamRollFramesLeft == 0) {
                        camActor->pitch =
                            splineEvalCubic(target->splineT, e0->pitch, e1->pitch, e2->pitch, e3->pitch) / 127.0 * 2048.0;
                    }
                    goto apply_view;
                case CAM_POINT_SPLINE:
                    k0 = &((CamSplineKeyPos *) p->u.spline.keys)[idx[0]];
                    k1 = &((CamSplineKeyPos *) p->u.spline.keys)[idx[1]];
                    k2 = &((CamSplineKeyPos *) p->u.spline.keys)[idx[2]];
                    k3 = &((CamSplineKeyPos *) p->u.spline.keys)[idx[3]];
                    posX = splineEvalCubic(target->splineT, k0->x, k1->x, k2->x, k3->x);
                    posY = splineEvalCubic(target->splineT, k0->y, k1->y, k2->y, k3->y);
                    posZ = splineEvalCubic(target->splineT, k0->z, k1->z, k2->z, k3->z);
                    gPlayerSlots[cam->playerIndex].fov =
                        splineEvalCubic(target->splineT, k0->fov, k1->fov, k2->fov, k3->fov);
                    if (gCamRollFramesLeft == 0) {
                        camActor->pitch =
                            splineEvalCubic(target->splineT, k0->pitch, k1->pitch, k2->pitch, k3->pitch) / 127.0 * 2048.0;
                    }
                    break;
            }
            if (!gCamPathLookNode) {
                lookX = mathSinF(target->yaw) * gCamPathLookAhead + target->x;
                lookZ = mathCosF(target->yaw) * gCamPathLookAhead + target->z;
                if (target->eyeHeight != 0) {
                    lookY = target->y + target->eyeHeight;
                } else {
                    lookY = target->y;
                }
            } else {
                actorGetNodePos(gCamPathLookActor, gCamPathLookNode, &lookX, &lookY, &lookZ);
            }
        apply_view:
            if (type == CAM_POINT_BLEND_NEXT) {
                blend = mathSinF(gCamPathStepProgress * 1024.0f + 3072.0f) + 1.0;
                angleD = mathAngleBetweenPoints2D(sStepLookX, sStepLookZ, sStepEyeX, sStepEyeZ);
                angleT = mathAngleBetweenPoints2D(lookX, lookZ, posX, posZ);
                pitchD = mathCalculatePitchAngle(sStepEyeX, sStepEyeY, sStepEyeZ, sStepLookX, sStepLookY,
                                                 sStepLookZ, 0);
                pitchT = mathCalculatePitchAngle(posX, posY, posZ, lookX, lookY, lookZ, 0);
                yaw = mathAngleLerp(angleT, angleD, blend);
                pitch = camAngleLerpRad(pitchT, pitchD, blend);
                dist2D = LERP(sqrtf((lookX - posX) * (lookX - posX) + (lookZ - posZ) * (lookZ - posZ)),
                              sqrtf((sStepLookX - sStepEyeX) * (sStepLookX - sStepEyeX) +
                                    (sStepLookZ - sStepEyeZ) * (sStepLookZ - sStepEyeZ)),
                              blend);
                dist3D = LERP(sqrtf((lookX - posX) * (lookX - posX) + (lookY - posY) * (lookY - posY) +
                                    (lookZ - posZ) * (lookZ - posZ)),
                              sqrtf((sStepLookX - sStepEyeX) * (sStepLookX - sStepEyeX) +
                                    (sStepLookY - sStepEyeY) * (sStepLookY - sStepEyeY) +
                                    (sStepLookZ - sStepEyeZ) * (sStepLookZ - sStepEyeZ)),
                              blend);
                *eyeX = LERP(posX, sStepEyeX, blend);
                *eyeY = LERP(posY, sStepEyeY, blend);
                *eyeZ = LERP(posZ, sStepEyeZ, blend);
                *focusX = *eyeX + mathSinF(yaw) * dist2D;
                *focusZ = *eyeZ + mathCosF(yaw) * dist2D;
                *focusY = *eyeY + sinApprox(pitch) * dist3D;
                return;
            }
            if (type != CAM_POINT_WAIT && type != CAM_POINT_SFX && type != CAM_POINT_SET_LOOK_AHEAD) {
                *eyeX = posX;
                *eyeY = posY;
                *eyeZ = posZ;
                *focusX = lookX;
                *focusY = lookY;
                *focusZ = lookZ;
            }
            break;
        case GAME_MODE_PLAY:
            switch (cam->mode) {
                case CAM_MODE_TARGET:
                case CAM_MODE_TARGET_LOCKED:
                    camComputeTargetFocusPos(cam, focusX, focusY, focusZ);
                    camComputeTargetEyePos(camActor, eyeX, eyeY, eyeZ);
                    camSampleFloorHeight(camActor, cam, *eyeX, *eyeZ);
                    break;
                case CAM_MODE_TARGET_EYE:
                    camComputeFocusPos(cam, focusX, focusY, focusZ);
                    camComputeTargetEyePos(camActor, eyeX, eyeY, eyeZ);
                    break;
                case CAM_MODE_FIXED_EYE:
                    camComputeFocusPos(cam, focusX, focusY, focusZ);
                    break;
                case CAM_MODE_ZONE:
                    camComputeFocusPosOffset(cam, focusX, focusY, focusZ, gCamMapFocusOffset);
                    if (gCurrentMap == MAP_KROOL_FIGHT_TINY_SHRUNK) {
                        *focusY += 50.0f;
                    }
                    if (cam->clampYawFrom != 0 || cam->clampYawTo != 0) {
                        camClampEyeAngle(cam, focusX, focusZ, *eyeX, *eyeZ,
                                      (s32) sqrtf((*eyeX - *focusX) * (*eyeX - *focusX) + (*eyeZ - *focusZ) * (*eyeZ - *focusZ)));
                    }
                    if (cam->shakeFrames != 0) {
                        camApplyShake(cam, eyeX, eyeY, eyeZ, cam->shakeStrength, 0);
                    }
                    camSampleFloorHeight(camActor, cam, *eyeX, *eyeZ);
                    break;
                case CAM_MODE_FIRST_PERSON:
                case CAM_MODE_FAIRY_CAMERA:
                    camComputeFirstPersonEyeFocus(camActor, eyeX, eyeY, eyeZ, focusX, focusY, focusZ);
                    if (cam->shakeFrames != 0) {
                        camApplyShake(cam, eyeX, eyeY, eyeZ, cam->shakeStrength, 0);
                    }
                    camSampleFloorHeight(camActor, cam, *eyeX, *eyeZ);
                    break;
                case CAM_MODE_SWIM:
                case CAM_MODE_THRUST_FLIGHT:
                case CAM_MODE_PATH_ATTACHED:
                    *focusX = target->x;
                    *focusZ = target->z;
                    if ((target->state == PLAYER_STATE_HURT_SWIM || target->state == PLAYER_STATE_LAUNCH_WAIT_SWIM || target->state == PLAYER_STATE_UNDERWATER_SWIM || target->state == PLAYER_STATE_SWIM_ANIMAL_UNDERWATER ||
                         target->state == PLAYER_STATE_SWIM_ANIMAL_UNDERWATER_CHARGE) &&
                        (gGlobalOverlayFlags & 0x20) && gCamTargetWaterDepth >= 0xC9) {
                        *focusY = mathSinF(camActor->roll) * -20.0f + target->y;
                    } else {
                        *focusY = target->y;
                    }
                    camComputeFollowPos(camActor, target, eyeX, eyeY, eyeZ, 0.0f);
                    break;
                case CAM_MODE_GUN_CROUCH:
                    *focusX = target->x;
                    *focusY = ((target->eyeHeight >= 21) ? 20 : target->eyeHeight) + target->y;
                    *focusZ = target->z;
                    camComputeFollowPos(camActor, target, eyeX, eyeY, eyeZ, 30.0f);
                    break;
                case CAM_MODE_FOLLOW:
                    zoom = 0.0f;
                    yOffset = 0.0f;
                    switch (target->state) {
                        case PLAYER_STATE_CROUCH_HIGH_JUMP:
                            break;
                        case PLAYER_STATE_TWIRL:
                        case PLAYER_STATE_FLOAT:
                            yOffset = gCurrentActor->eyeHeight;
                            break;
                        case PLAYER_STATE_WARP_PAD:
                        case PLAYER_STATE_WARP_SHRINK:
                            yOffset = gCurrentActor->eyeHeight;
                            break;
                        case PLAYER_STATE_MAP_PATH_HANG:
                            if (gGlobalCutsceneFlags & 2) {
                                goto check_target;
                            }
                            if ((cam->flags & 0x2000) && !(target->contactFlags & 0x80)) {
                                yOffset = cam->stickLookY + -10.0f;
                            }
                            break;
                        default:
                            zoom = cam->followDist / 3.0;
                        check_target:
                            if (gGlobalOverlayFlags & 1) {
                                if (cam->zoomLevel >= 2) {
                                    yOffset = 30.0f;
                                }
                                if (cam->flags & 0x10000) {
                                    renderCallbacksRegister(renderBonusTargetMarker, camActor, 3);
                                    zoom = cam->followDist / 10.0;
                                }
                            }
                            break;
                    }
                    if (cam->wallCollisionMode != 0) {
                        zoom = 0.0f;
                    }
                    cam->lookAheadDist += (zoom - cam->lookAheadDist) * 0.1;
                    camComputeFocusPosOffset(cam, focusX, focusY, focusZ, cam->lookAheadDist);
                    camComputeFollowPos(camActor, target, eyeX, eyeY, eyeZ, cam->lookAheadDist);
                    if (gCurrentMap == MAP_CREEPY_CASTLE) {
                        camApplySway(cam, eyeX, eyeY, eyeZ, 3.0f, 5.0f, 40.0f, 60.0f);
                    }
                    *focusY += yOffset;
                    break;
            }
            if (gCamFreezeBelowY != 0 && target->y < gCamFreezeBelowY) {
                *eyeX = savedX;
                *eyeY = savedY;
                *eyeZ = savedZ;
            } else if (gCamFreezeYAbove != 0 && gCamFreezeYAbove < target->y) {
                *eyeY = savedY;
            }
            break;
    }
}

void camTurnYawToward(CamState *st, s16 speed, s16 targetYaw) {
    s16 diff;
    u16 dist;
    f32 scale;
    f32 limit;
    u16 wrap;

    diff = targetYaw - st->orbitYaw;
    dist = diff > 0 ? diff : -diff;
    wrap = dist >= 0x801 ? 0x1000 - dist : dist;
    limit = speed / 3000.0f * wrap + 5.7f;
    if ((((st->flags & 4) || st->followActor->actorType == ACTOR_PLAYER_RAMBI) && !(569.0f <= dist && dist <= 3527.0f)) ||
        (gGlobalOverlayFlags & 0x8000) || st->followActor->state == PLAYER_STATE_SWIM_ANIMAL_LEAP) {
        scale = gCamFastTurnScale;
    } else {
        switch (st->mode) {
            case CAM_MODE_FOLLOW:
            case CAM_MODE_SWIM:
                if (569.0f <= dist && dist <= 3527.0f) {
                    scale = mathCosF((s16)((dist - 569.0f) / 2958.0f * 4096.0f)) * 0.5f + 0.5f;
                } else if (dist < 0x14) {
                    scale = dist / 20.0f;
                } else {
                    scale = 1.0f;
                }
                break;
            case CAM_MODE_THRUST_FLIGHT:
                scale = 6.0f;
                break;
            case CAM_MODE_PATH_ATTACHED:
                scale = 8.0f;
                break;
            case CAM_MODE_GUN_CROUCH:
                scale = 15.0f;
                break;
            default:
                scale = 1.0f;
                break;
        }
    }
    limit = limit * scale;
    if ((f32)dist < limit) {
        limit = dist;
    }
    if (diff != 0) {
        if ((diff > 0 && dist < 0x800) || (diff < 0 && dist >= 0x800)) {
            st->orbitYaw = st->orbitYaw + limit;
        } else {
            st->orbitYaw = st->orbitYaw - limit;
        }
    }
    st->orbitYaw &= 0xFFF;
}

#define CAM_SQ(x) ((x) * (x))

void camUpdateFollowBlend(Actor *camActor) {
    CamState *st = camActor->customState;
    Actor *target = st->followActor;
    PlayerState *targetState = target->customState;
    CamTargetBlock *tgt = &st->target;
    f32 scale;
    f32 speedRatio;
    f32 base;
    s32 distSq;
    f64 distScale;
    f64 clampedScale;

    switch (st->mode) {
        case CAM_MODE_TARGET_LOCKED:
        case CAM_MODE_HOLD:
            gCamEyeBlendRate = 1.0f;
            gCamFocusBlendRate = 1.0f;
            break;
        case CAM_MODE_TARGET:
        case CAM_MODE_TARGET_EYE:
            gCamEyeBlendRate = tgt->stepRatio;
            gCamFocusBlendRate = tgt->stepRatio;
            break;
        case CAM_MODE_FIRST_PERSON:
        case CAM_MODE_FAIRY_CAMERA:
            if (target->attachMode == 1) {
                distSq = CAM_SQ(target->z - st->eyeGoalZ) + CAM_SQ(target->x - st->eyeGoalX);
                distScale = distSq * 0.001;
                clampedScale = (distScale > 1.0) ? 1.0 : distScale;
                gCamEyeBlendRate = clampedScale * -0.8 + 1.0;
            } else {
                gCamEyeBlendRate = 0.2f;
            }
            gCamFocusBlendRate = 0.3f;
            break;
        case CAM_MODE_ZONE:
            gCamEyeBlendRate = 0.3f;
            if (target->state == PLAYER_STATE_GUN_CROUCH) {
                gCamFocusBlendRate = 0.05f;
            } else if (!(st->flags & 0x80)) {
                gCamFocusBlendRate = 0.3f;
            }
            break;
        case CAM_MODE_FOLLOW:
            if (st->pendingTurn != 0 || st->repositionFrames != 0 || gCurrentMap == MAP_GLOOMY_GALLEON_RACE || st->fastBlendFrames != 0) {
                gCamEyeBlendRate = 0.3f;
                gCamFocusBlendRate = 0.3f;
            } else if (st->settleFrames != 0) {
                gCamEyeBlendRate = 0.2f;
                gCamFocusBlendRate = 0.2f;
            } else if ((st->flags & 4) || target->actorType == ACTOR_PLAYER_RAMBI) {
                gCamEyeBlendRate = 0.1f;
                gCamFocusBlendRate = 0.2f;
            } else if (target->state == 0x22) {
                gCamEyeBlendRate = 0.4f;
                gCamFocusBlendRate = 0.2f;
            } else if (target->state == PLAYER_STATE_SKID_TURN || target->state == PLAYER_STATE_MAP_PATH_HANG) {
                gCamEyeBlendRate = 0.1f;
                gCamFocusBlendRate = 0.08f;
            } else {
                base = 0.03f;
                if (camActor->speedXZ != 0.0f) {
                    speedRatio = st->targetMoveSpeed / camActor->speedXZ;
                } else {
                    speedRatio = 0.0f;
                }
                speedRatio = (speedRatio / 20.0 > 1.0) ? 1.0 : speedRatio / 20.0;
                if (st->unkF8 != 0) {
                    speedRatio += (1.0 - speedRatio) * (--st->unkF8 / 30.0);
                }
                if ((targetState->stateFlags & 0x800000) || target->state == PLAYER_STATE_FALL || target->state == PLAYER_STATE_GROUND_POUND ||
                    target->state == PLAYER_STATE_LONG_FALL || target->state == PLAYER_STATE_HOVER || target->state == PLAYER_STATE_FLAP_GLIDE || target->state == PLAYER_STATE_TWIRL ||
                    target->state == PLAYER_STATE_CROUCH_HIGH_JUMP) {
                    if (!(target->contactFlags & 1)) {
                        base = 0.3f;
                    }
                }
                gCamEyeBlendRate = base + (0.6 - base) * speedRatio;
                gCamFocusBlendRate = base + (0.4 - base) * speedRatio;
            }
            break;
        case CAM_MODE_FIXED_EYE:
            gCamEyeBlendRate = 0.05f;
            gCamFocusBlendRate = 0.05f;
            break;
        case CAM_MODE_SWIM:
            gCamEyeBlendRate = 0.2f;
            gCamFocusBlendRate = 0.2f;
            break;
        case CAM_MODE_THRUST_FLIGHT:
            gCamEyeBlendRate = 0.3f;
            gCamFocusBlendRate = 0.3f;
            break;
        case CAM_MODE_PATH_ATTACHED:
            gCamEyeBlendRate = 0.6f;
            gCamFocusBlendRate = 0.6f;
            break;
        case CAM_MODE_GUN_CROUCH:
            gCamEyeBlendRate = 0.2f;
            gCamFocusBlendRate = 0.2f;
            break;
    }
    if (st->blendRampFramesLeft != 0) {
        switch (st->mode) {
            case CAM_MODE_FIRST_PERSON:
            case CAM_MODE_TARGET_LOCKED:
            case CAM_MODE_FIXED_EYE:
            case CAM_MODE_TARGET_EYE:
            case CAM_MODE_HOLD:
            case CAM_MODE_FAIRY_CAMERA:
                scale = 1.0f;
                break;
            case CAM_MODE_FOLLOW:
            case CAM_MODE_TARGET:
            case CAM_MODE_SWIM:
            case CAM_MODE_THRUST_FLIGHT:
            case CAM_MODE_PATH_ATTACHED:
            case CAM_MODE_GUN_CROUCH:
                scale = mathSinF((s16)((1.0 - (f32)st->blendRampFramesLeft / (f32)st->blendRampFrames) * 1024.0)) * 0.8 + 0.2;
                break;
            case CAM_MODE_ZONE:
                scale = mathSinF((s16)((1.0 - (f32)st->blendRampFramesLeft / (f32)st->blendRampFrames) * 1024.0)) * 0.9 + 0.1;
                break;
        }
        st->blendRampFramesLeft--;
        gCamEyeBlendRate *= scale;
        gCamFocusBlendRate *= scale;
    }
}

f32 camApproachFloat(f32 value, f32 target, f32 step) {
    if (value < target) {
        value += step;
        if (target < value) {
            value = target;
        }
    } else {
        value -= step;
        if (value < target) {
            value = target;
        }
    }
    return value;
}

#define CAM_ABSDIFF(a, b) (((a) < (b)) ? (b) - (a) : (a) - (b))

void camUpdateFollow(Actor *camActor, f32 *eyeX, f32 *eyeY, f32 *eyeZ, f32 *focusX, f32 *focusY, f32 *focusZ) {
    s32 pad;
    CamState *st = camActor->customState;
    Actor *target = st->followActor;
    f32 dist;
    f32 followSpeed;
    f32 blend;

    // follow speed: 0.08 per unit the target moved vertically since the last frame, clamped to [0.03, 1]
    followSpeed = CAM_MIN(CAM_MAX(0.03, CAM_ABSDIFF(st->prevTargetY, target->y) * 0.08), 1.0);
    camUpdateFollowBlend(camActor);
    st->followBlendRate += (followSpeed - st->followBlendRate) * 0.1;
    dist = sqrtf((camActor->z - st->eyeGoalZ) * (camActor->z - st->eyeGoalZ) +
                 (camActor->x - st->eyeGoalX) * (camActor->x - st->eyeGoalX));
    if (dist < 0.1) {
        dist = 0.0f;
    }
    if (camActor->speedXZ < dist) {
        camActor->speedXZ = camApproachFloat(camActor->speedXZ, dist, st->followAccel);
    } else {
        camActor->speedXZ = dist;
    }
    camActor->moveYaw = mathAngleBetweenPoints2D(camActor->x, camActor->z, st->eyeGoalX, st->eyeGoalZ);
    camActor->yaw = camActor->moveYaw;
    if (st->pendingTurn != 0 || st->repositionFrames != 0 || gCurrentMap == MAP_GLOOMY_GALLEON_RACE || st->fastBlendFrames != 0 || st->blendRampFramesLeft != 0 ||
        (st->flags & 0x100) || st->mode != CAM_MODE_FOLLOW) {
        st->followBlendRate = blend = gCamEyeBlendRate;
    } else {
        blend = CAM_MIN(1.0, st->followBlendRate);
    }
    camUpdateEyePos(camActor, blend, eyeX, eyeY, eyeZ);
    if (target->attachMode == 1 && st->targetMoveSpeed != 0) {
        camUpdateFocusPos(camActor, 0.5f, focusX, focusY, focusZ);
    } else if (st->mode == CAM_MODE_FOLLOW) {
        camUpdateFocusPos(camActor, blend, focusX, focusY, focusZ);
    } else {
        camUpdateFocusPos(camActor, gCamFocusBlendRate, focusX, focusY, focusZ);
    }
}

void camUpdateEyePos(Actor *camActor, f32 blendY, f32 *eyeX, f32 *eyeY, f32 *eyeZ) {
    CamState *st = camActor->customState;
    s16 moveYaw;
    f32 prevGoalX;
    f32 prevGoalZ;
    f32 pad;
    f32 clampY;

    if (camActor->hasArcBounds) {
        moveYaw = camActor->arcMoveYaw;
    } else {
        moveYaw = camActor->moveYaw;
    }
    prevGoalX = st->eyeGoalX;
    prevGoalZ = st->eyeGoalZ;
    switch (st->mode) {
        case CAM_MODE_FOLLOW:
        case CAM_MODE_SWIM:
        case CAM_MODE_THRUST_FLIGHT:
        case CAM_MODE_PATH_ATTACHED:
        case CAM_MODE_GUN_CROUCH:
            st->eyeGoalX += gCamEyeBlendRate * camActor->speedXZ * mathSinF(moveYaw);
            st->eyeGoalZ += gCamEyeBlendRate * camActor->speedXZ * mathCosF(moveYaw);
            st->eyeGoalY = (camActor->y - st->eyeGoalY) * blendY + st->eyeGoalY;
            if (st->mode != CAM_MODE_PATH_ATTACHED && !(gGlobalCutsceneFlags & 2)) {
                camResolveWallCollision(camActor, prevGoalX, prevGoalZ, &st->eyeGoalX, st->eyeGoalY, &st->eyeGoalZ,
                                        gCamEyeBlendRate * camActor->speedXZ);
            }
            *eyeX = LERP(*eyeX, st->eyeGoalX, 0.3);
            *eyeY = LERP(*eyeY, st->eyeGoalY, 0.3);
            *eyeZ = LERP(*eyeZ, st->eyeGoalZ, 0.3);
            if (st->mode != CAM_MODE_PATH_ATTACHED) {
                clampY = CAM_MAX(*eyeY, st->followActor->y);
                if (camFloorSnap(camActor, st, *eyeX, &clampY, *eyeZ, 1) != 0 || clampY < *eyeY) {
                    *eyeY = clampY;
                }
            }
            break;
        default:
            st->eyeGoalX = *eyeX = LERP(*eyeX, camActor->x, gCamEyeBlendRate);
            st->eyeGoalY = *eyeY = LERP(*eyeY, camActor->y, gCamEyeBlendRate);
            st->eyeGoalZ = *eyeZ = LERP(*eyeZ, camActor->z, gCamEyeBlendRate);
            break;
    }
}

void camUpdateFocusPos(Actor *camActor, f32 blendY, f32 *focusX, f32 *focusY, f32 *focusZ) {
    CamState *st = camActor->customState;

    *focusX = *focusX + (st->focusX - *focusX) * gCamFocusBlendRate;
    *focusY = *focusY + (st->focusY - *focusY) * blendY;
    *focusZ = *focusZ + (st->focusZ - *focusZ) * gCamFocusBlendRate;
}

s32 camIsCellNeighbour(s16 cell, s16 center) {
    s16 i;
    s16 j;

    for (i = -1; i < 2; i++) {
        for (j = -1; j < 2; j++) {
            if (cell == center + i * gCamZoneGridWidth + j) {
                return 1;
            }
        }
    }
    return 0;
}

s16 camGetZoneCell(s32 zone) {
    CamZoneEntryFull *e = &gCamActivePaths->zones[zone];

    return (e->centerX - gCamZoneMinX) / 400 + (e->centerZ - gCamZoneMinZ) / 400 * gCamZoneGridWidth;
}

void camGetZoneBounds(s16 *outMinX, s16 *outMaxX, s16 *outMinZ) {
    s16 i;

    *outMinX = 0x7FFF;
    *outMinZ = 0x7FFF;
    *outMaxX = -0x8000;
    for (i = 0; i < gCamActivePaths->zoneCount; i++) {
        if (gCamActivePaths->zones[i].centerX < *outMinX) {
            *outMinX = gCamActivePaths->zones[i].centerX;
        }
        if (*outMaxX < gCamActivePaths->zones[i].centerX) {
            *outMaxX = gCamActivePaths->zones[i].centerX;
        }
        if (gCamActivePaths->zones[i].centerZ < *outMinZ) {
            *outMinZ = gCamActivePaths->zones[i].centerZ;
        }
    }
    *outMinX -= 0xC8;
    *outMaxX += 0xC8;
    *outMinZ -= 0xC8;
}

void camInitZones(void) {
    s16 i;
    s16 j;
    s16 k;
    s16 key;
    s16 idx;
    s16 val;

    camGetZoneBounds(&gCamZoneMinX, &gCamZoneMaxX, &gCamZoneMinZ);
    gCamZoneMaxX = gCamZoneMaxX / 400 * 400 + 400;
    gCamZoneMinX = gCamZoneMinX / 400 * 400;
    gCamZoneGridWidth = (gCamZoneMaxX - gCamZoneMinX) / 400;
    gCamZoneMinZ = gCamZoneMinZ / 400 * 400;
    if (gCamZoneSorted != NULL) {
        heapFree(gCamZoneSorted);
    }
    gCamZoneSorted = heapAlloc((gCamActivePaths->zoneCount * 2 + 2) * sizeof(s16));
    for (i = 0; i < gCamActivePaths->zoneCount; i++) {
        gCamZoneSorted[i * 2] = i;
        gCamZoneSorted[i * 2 + 1] = camGetZoneCell(i);
    }
    for (i = 1; i < gCamActivePaths->zoneCount; i++) {
        key = gCamZoneSorted[i * 2 + 1];
        idx = gCamZoneSorted[i * 2];
        val = gCamZoneSorted[i * 2 + 1];
        j = i;
        while (j > 0 &&
               (key < gCamZoneSorted[(j - 1) * 2 + 1] ||
                (key == gCamZoneSorted[(j - 1) * 2 + 1] &&
                 gCamActivePaths->zones[gCamZoneSorted[(j - 1) * 2]].weight < gCamActivePaths->zones[gCamZoneSorted[j * 2]].weight))) {
            gCamZoneSorted[j * 2] = gCamZoneSorted[(j - 1) * 2];
            gCamZoneSorted[j * 2 + 1] = gCamZoneSorted[(j - 1) * 2 + 1];
            j--;
        }
        if (j != i) {
            gCamZoneSorted[j * 2] = idx;
            gCamZoneSorted[j * 2 + 1] = val;
        }
    }
    gCamZoneGroupCount = 1;
    for (i = gCamActivePaths->zoneCount - 1; i > 0; i--) {
        if (gCamZoneSorted[i * 2 + 1] != gCamZoneSorted[(i - 1) * 2 + 1]) {
            gCamZoneGroupCount++;
        }
    }
    if (gCamZoneGroups != NULL) {
        heapFree(gCamZoneGroups);
    }
    gCamZoneGroups = heapAlloc((gCamZoneGroupCount + 1) * sizeof(CamZoneGroup));
    gCamZoneGroups[0].cell = CAM_ZONE_SORT[0].cell;
    gCamZoneGroups[0].first = 0;
    k = 1;
    for (i = 1; i < gCamActivePaths->zoneCount; i++) {
        if ((val = gCamZoneSorted[i * 2 + 1]) != gCamZoneSorted[(i - 1) * 2 + 1]) {
            gCamZoneGroups[k].cell = val;
            gCamZoneGroups[k].first = i;
            k++;
        }
    }
    gCamZoneGroups[k].cell = -1;
    gCamZoneGroups[k].first = gCamActivePaths->zoneCount;
}

void camSetSecondTarget(Actor *cam, s16 targetX, s16 targetZ) {
    CamState *st = cam->customState;

    st->secondTarget = spawnNodeActivate(1, 0);
    if (st->secondTarget != NULL) {
        st->orbitYaw = mathAngleBetweenPoints2D(st->secondTarget->x, st->secondTarget->z, st->followActor->x, st->followActor->z);
    } else {
        st->orbitYaw = st->followActor->yaw;
    }
    if (targetX != 0) {
        st->secondTargetX = targetX;
        st->secondTargetZ = targetZ;
        st->orbitYaw = mathAngleBetweenPoints2D(targetX, targetZ, st->followActor->x, st->followActor->z);
    }
    st->flags |= 0x10004;
}

void camClearSecondTarget(Actor *cam) {
    CamState *st = cam->customState;

    st->secondTarget = NULL;
    st->flags &= ~0x10004;
}

void camLoadPathTable(void *src, CamPathData *paths, u8 allocate) {
    camLoadPathData(src, paths, allocate);
    paths->nodes[48].type = CAM_POINT_SCREEN_FADE;
    paths->nodes[49].type = CAM_POINT_END;
    paths->nodes[50].type = CAM_POINT_SET_LOOK_AHEAD;
    paths->nodes[51].type = CAM_POINT_KEEP_EYE;
    paths->nodes[52].type = CAM_POINT_BLEND_NEXT;
    paths->nodes[53].type = CAM_POINT_WAIT;
}

void camInit(void *mapPathSrc) {
    void *buf = assetLoad(8, 0, 1, 1);

    splineSetBasisTension(0.5f);
    gCamActivePaths = &gCamMapPaths;
    gCamPathFlags = 0;
    gCamZoneGroups = NULL;
    gCamZoneSorted = NULL;
    camLoadPathTable(mapPathSrc, gCamActivePaths, 1);
    camLoadPathTable(buf, gCamGlobalPathsPtr, 0);
    assetFreeBuffer(buf, 0x10B4, 0xC);
    camInitZones();
    gCamMapFocusOffset = 0;
    gCamFreezeBelowY = 0;
    gCamFreezeYAbove = 0;
    gCamFastTurnScale = 6.0f;
    if (gGlobalOverlayFlags & 1) {
        gCamFastTurnScale = 12.0f;
    }
    switch (gCurrentMap) {
        case MAP_BUSY_BARREL_BARRAGE_1:
        case MAP_BUSY_BARREL_BARRAGE_2:
        case MAP_BUSY_BARREL_BARRAGE_3:
            gCamMapFocusOffset = 0x1E;
            break;
        case 0x25:
        case 0x29:
            gCamFreezeBelowY = 0x1F4;
            break;
        case 0x36:
            gCamFreezeBelowY = 0xFA;
            break;
        case 0x6E:
            gCamFreezeBelowY = 0x226;
            break;
        case 0xBA:
            gCamFreezeBelowY = 0xFA;
            break;
        case 0xBB:
        case 0xBC:
            gCamFreezeBelowY = 0x12C;
            break;
        case MAP_GLOOMY_GALLEON_RACE:
            gCamFastTurnScale = 10.0f;
            break;
        case 0x2D:
            gCamFreezeYAbove = 0x78;
            break;
    }
    gCamPathTimeDelta = 0;
    gCamPathLastTime = 0;
}

void camCopyVec3s(s16 *dst, s16 *src) {
    *dst++ = *src++;
    *dst++ = *src++;
    *dst++ = *src++;
}


void *camCopyPathPayload(u8 *src, void *dst, u16 size) {
    memcpy(dst, src + 4, size);
    return src + 4 + size;
}

void camLoadPathData(void *src, CamPathData *paths, u8 allocate) {
    s16 i;
    s16 j;
    s16 cnt;
    s16 *hdr;
    u8 *data;
    CamPathHead *h;
    CamPathSeg *dst;
    CamPathPoint *pt;
    s16 *s;
    u8 *rd;
    s32 padf1;
    s32 padf2;
    s32 padf3;
    s32 padf4;
    s32 padf5;
    CamPathSeg buf;
    CamPathPointSpline *u;
    s16 m;
    s16 k;
    s32 padg1;
    s32 padg2;
    s16 *zp;
    s32 skip;

    hdr = src;
    data = src != NULL ? (u8 *)src + 0x30 : NULL;
    for (i = 0; i < 0x18; i++) {
        h = &paths->segLists[i];
        cnt = h->count = hdr != NULL ? *hdr++ : 0;
        if (allocate) {
            h->segs = heapAlloc(cnt * sizeof(CamPathSeg));
            for (j = 0; j < cnt; j++) {
                dst = &h->segs[j];
                buf = *(CamPathSeg *)data;
                data += sizeof(CamPathSeg);
                camCopyVec3s(dst->a, buf.a);
                camCopyVec3s(dst->c, buf.c);
                camCopyVec3s(dst->b, buf.b);
            }
        }
    }
    hdr = (s16 *)data;
    cnt = paths->zoneCount = hdr != NULL ? *hdr++ : 0;
    if (allocate) {
        paths->zoneChunks = heapAlloc(cnt);
        paths->zones = heapAlloc(cnt * sizeof(CamZoneEntryFull));
        zp = hdr;
        for (i = 0; i < cnt; i++) {
            paths->zoneChunks[i] = mapChunkFindByPosition(zp[8], zp[9], zp[10], 0);
            paths->zones[i] = *(CamZoneEntryFull *)zp;
            zp += 0xE;
        }
        hdr = zp;
    }
    cnt = paths->pathCount = hdr != NULL ? *hdr++ : 0;
    paths->pathLists = heapAlloc(cnt * sizeof(CamPathList));
    for (i = 0; i < cnt; i++) {
        paths->pathLists[i].stepCount = m = *hdr;
        k = m;
        hdr++; // LAYOUT: increment after the field stores puts addiu s2 after move s3 (as1 order)
        paths->pathLists[i].nodes = heapAlloc(m * 2);
        paths->pathLists[i].frames = heapAlloc(m * 2);
        for (j = 0; j < k; j++) {
            paths->pathLists[i].nodes[j] = *hdr++;
            paths->pathLists[i].frames[j] = *hdr++;
        }
    }
    i = 0;
    cnt = paths->nodeCount = hdr != NULL ? *hdr++ : 0;
    paths->nodes = heapAlloc(0x6400);
    heapClearBlock(paths->nodes);
    rd = (u8 *)hdr;
    if (cnt != 0) {
        do {
            skip = 0;
            u = &paths->nodes[i].u.spline;
            paths->nodes[i].type = rd[1];
            paths->nodes[i].unk0 = rd[0];
            switch (paths->nodes[i].type) {
                case CAM_POINT_COMMAND:
                    rd = camCopyPathPayload(rd, u, 0xC);
                    break;
                case CAM_POINT_SFX:
                    rd = camCopyPathPayload(rd, u, 2);
                    break;
                case CAM_POINT_ORBIT:
                case CAM_POINT_ORBIT_SNAP:
                case CAM_POINT_ORBIT_KEEP_LOOK:
                    rd = camCopyPathPayload(rd, u, 0xE);
                    break;
                case CAM_POINT_FIXED_EYE:
                    rd = camCopyPathPayload(rd, u, 6);
                    break;
                case CAM_POINT_TETHER:
                    rd = camCopyPathPayload(rd, u, 8);
                    break;
                case CAM_POINT_SEGMENT:
                    rd = camCopyPathPayload(rd, u, 0xC);
                    break;
                case CAM_POINT_SPLINE_LOOK:
                    s = (s16 *)(rd + 0x20);
                    j = 0;
                    u->keyCount = *(s16 *)(rd + 4);
                    u->keys = heapAlloc(u->keyCount * sizeof(CamSplineKeyPosLook));
                    for (; j < u->keyCount; j++) {
                        ((CamSplineKeyPosLook *)u->keys)[j] = *(CamSplineKeyPosLook *)s;
                        s += 7;
                    }
                    rd = (u8 *)s;
                    break;
                case CAM_POINT_SPLINE:
                    s = (s16 *)(rd + 0x14);
                    j = 0;
                    u->keyCount = *(s16 *)(rd + 4);
                    u->keys = heapAlloc(u->keyCount * sizeof(CamSplineKeyPos));
                    for (; j < u->keyCount; j++) {
                        ((CamSplineKeyPos *)u->keys)[j] = *(CamSplineKeyPos *)s;
                        s += 4;
                    }
                    rd = (u8 *)s;
                    break;
                default:
                    rd = camCopyPathPayload(rd, u, 0);
                    skip = 1;
                    break;
            }
            if (skip == 0) {
                cnt--;
            }
            i++;
        } while (cnt != 0);
    }
}

s32 camDistance3D(s32 x1, s32 y1, s32 z1, s32 x2, s32 y2, s32 z2) {
    s64 pad0;
    s64 pad1;
    s64 pad2;

    return sqrtf((s64)(x1 - x2) * (x1 - x2) + (s64)(y1 - y2) * (y1 - y2) +
                 (s64)(z1 - z2) * (z1 - z2));
}

s16 camClampEyeAngle(CamState *camState, f32 *eyeX, f32 *eyeZ, f32 focusX, f32 focusZ, f32 dist) {
    s16 ang;
    s16 mid;
    s16 a;
    s16 b;
    s16 c;
    s16 d1;
    s16 d2;
    u8 clamped;

    ang = mathAngleBetweenPoints2D(*eyeX, *eyeZ, focusX, focusZ);
    mid = camState->clampYawFrom + (camState->clampYawTo - camState->clampYawFrom) * 0.5;
    clamped = 0;
    if (camState->clampYawFrom < camState->clampYawTo) {
        mid = (mid + 0x800) & 0xFFF;
    }
    a = (camState->clampYawFrom - mid) & 0xFFF;
    b = (camState->clampYawTo - mid) & 0xFFF;
    c = (ang - mid) & 0xFFF;
    d1 = (c < a) ? a - c : c - a;
    d2 = (c < b) ? b - c : c - b;
    if (a < b) {
        if (a < c && c < b) {
            if (d1 < d2) {
                ang = camState->clampYawFrom;
            } else {
                ang = camState->clampYawTo;
            }
            clamped = 1;
        }
    } else {
        if (c < a && b < c) {
            if (d1 < d2) {
                ang = camState->clampYawFrom;
            } else {
                ang = camState->clampYawTo;
            }
            clamped = 1;
        }
    }
    if (dist < 40.0f) {
        ang = mathAngleLerp(mid, ang, dist / 40.0);
        gCamFocusBlendRate = dist / 40.0 * 0.25 + 0.05;
        if (!clamped) {
            dist = (dist > 1.0) ? dist : 1.0;
        }
        camState->flags |= 0x80;
    }
    *eyeX = mathSinF(ang) * dist + focusX;
    *eyeZ = mathCosF(ang) * dist + focusZ;
    return ang;
}

extern u8 gGfxBufferIndex;

s32 camProjectToScreen(f32 x, f32 y, f32 z, f32 *screenX, f32 *screenY, Mtx *modelMtx, f32 scaleFactor, u8 playerIndex) {
    f32 w;
    f32 scale;

    w = 1.0f;
    if (modelMtx != NULL) {
        camTransformPoint(modelMtx, x, y, z, w, &x, &y, &z, &w);
    }
    camTransformPoint(&gPlayerSlots[playerIndex].viewMtx[gGfxBufferIndex], x, y, z, w, &x, &y, &z, &w);
    if (0.0 <= z) {
        *screenX = 16384.0f;
        *screenY = 16384.0f;
        return 1;
    }
    camTransformPoint(&gPlayerSlots[playerIndex].projMtx[gGfxBufferIndex], x, y, z, w, &x, &y, &z, &w);
    scale = gPlayerSlots[playerIndex].perspNorm / 65535.0;
    x *= scale;
    y *= scale;
    w *= scale;
    x /= w;
    y /= w;
    x = gPlayerSlots[playerIndex].rectWidth * 0.5 * x;
    y = gPlayerSlots[playerIndex].rectHeight * 0.5 * y;
    x = gPlayerSlots[playerIndex].rect[0] + gPlayerSlots[playerIndex].rectWidth * 0.5 + x;
    y = gPlayerSlots[playerIndex].rect[1] + gPlayerSlots[playerIndex].rectHeight * 0.5 + y;
    y = (gPlayerSlots[playerIndex].rectHeight - (y - gPlayerSlots[playerIndex].rect[1])) + gPlayerSlots[playerIndex].rect[1];
    if (16384.0f <= (x > 0.0f ? x : -x)) {
        x = ((0.0f <= x) ? 1 : -1) << 14;
    }
    if (16384.0f <= (y > 0.0f ? y : -y)) {
        y = ((0.0f <= y) ? 1 : -1) << 14;
    }
    x *= scaleFactor;
    y *= scaleFactor;
    *screenX = x;
    *screenY = y;
    return 0;
}

void camTransformPoint(Mtx *mtx, f32 x, f32 y, f32 z, f32 w, f32 *outX, f32 *outY, f32 *outZ, f32 *outW) {
    f32 m[4][4];

    guMtxL2F(m, mtx);
    *outX = (m[0][0] * x + m[1][0] * y + m[2][0] * z) + m[3][0];
    *outY = (m[0][1] * x + m[1][1] * y + m[2][1] * z) + m[3][1];
    *outZ = (m[0][2] * x + m[1][2] * y + m[2][2] * z) + m[3][2];
    *outW = (m[0][3] * x + m[1][3] * y + m[2][3] * z) + m[3][3];
}

void camPolarFromPoints(f32 *outYaw, f32 *outPitch, f32 x1, f32 y1, f32 z1, f32 x2, f32 y2, f32 z2) {
    *outYaw = mathAngleBetweenPointsDeg(x2, z2, x1, z1) * 0.017453292f;
    *outPitch = mathAtan2(y1 - y2, sqrtf((x1 - x2) * (x1 - x2) + (z1 - z2) * (z1 - z2)));
}

void camSetSharedViewEye(f32 t) {
    s16 i;

    camClosestPointOnSegment(gPlayerSlots->focusX, gPlayerSlots->focusY, gPlayerSlots->focusZ, 517.0f, 312.0f, 346.0f, 347.0f, 312.0f, 494.0f, &gPlayerSlots->camX, &gPlayerSlots->camY, &gPlayerSlots->camZ);
    gPlayerSlots->camX = (gPlayerSlots->camX - gPlayerSlots->focusX) * t + gPlayerSlots->focusX;
    gPlayerSlots->camY = (gPlayerSlots->camY - gPlayerSlots->focusY) * t + gPlayerSlots->focusY;
    gPlayerSlots->camZ = (gPlayerSlots->camZ - gPlayerSlots->focusZ) * t + gPlayerSlots->focusZ;
    for (i = 1; i < gPlayerCount; i++) {
        gPlayerSlots[i].camX = gPlayerSlots->camX;
        gPlayerSlots[i].camY = gPlayerSlots->camY;
        gPlayerSlots[i].camZ = gPlayerSlots->camZ;
    }
}

f32 camSetSharedViewFocus(void) {
    s16 i;

    for (i = 0; i < gPlayerCount; i++) {
        gPlayerSlots[i].focusX = 586.0f;
        gPlayerSlots[i].focusY = 205.0f;
        gPlayerSlots[i].focusZ = 584.0f;
    }
    return 1.0f;
}

s32 camExitFirstPerson(Actor *cam) {
    CamState *st = cam->customState;
    s16 ang;

    ang = st->orbitYaw + 0x800;
    if (st->savedZoomLevel != 0) {
        camSetZoomLevel(cam, st->savedZoomLevel);
    } else {
        camSetZoomLevel(cam, 1);
    }
    cam->distToFloor = st->followHeightGoal;
    st->repositionFrames = 0xB;
    st->mode = CAM_MODE_FOLLOW;
    camRestoreYaw(cam);
    st->lookAheadDist = st->followDist / 3.0;
    gPlayerSlots[st->playerIndex].fov = 45.0f;
    st->focusX = st->followActor->x;
    st->focusY = st->followActor->y + st->followActor->eyeHeight;
    st->focusZ = st->followActor->z;
    camSetSettleMode(st, 0xB);
    sfxStopSlotSound(st->followActor, 0);
    st->followActor->contactFlags &= ~0x2000;
    return ang;
}

void camSaveYaw(Actor *cam) {
    CamState *st = cam->customState;

    st->savedOrbitYaw = st->orbitYaw;
}

void camRestoreYaw(Actor *cam) {
    CamState *st = cam->customState;

    st->orbitYaw = st->savedOrbitYaw;
    cam->savedYaw = st->orbitYaw / 4095.0 * 255.0;
}

void camStartPathNearWall(Actor *camActor, u8 openPath, u8 wallPath, u8 flags) {
    s16 arcMin;
    s16 arcMax;

    if (collisionTestSphere(camActor->x, camActor->y, camActor->z, 80.0f, &arcMin, &arcMax, 1, 0xBC)) {
        camActor->yaw = mathAngleBetweenPoints2D(gPlayerSlots->camX, gPlayerSlots->camZ, camActor->x, camActor->z);
        camStartPath(camActor, wallPath, flags);
    } else {
        camStartPath(camActor, openPath, flags);
    }
}
