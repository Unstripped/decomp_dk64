#include "common.h"
#include "actor.h"
#include "text.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/61AA0_render_caches.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/ACDC0_pause_menu.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/E4090_player_input.h"
#include "proto/global/EFDC0_player_state_enter.h"
#include "proto/global/FCCD0_slot_queue.h"
#include "proto/race/0_opponent_ai.h"
#include "proto/race/7BD0_manager.h"
#include "proto/race/A960_route_gates.h"

enum RaceCoinRivalState {
    RACE_COIN_RIVAL_WAIT_INTRO = 0,
    RACE_COIN_RIVAL_WAIT_START = 1,
    RACE_COIN_RIVAL_RUN = 2,
    RACE_COIN_RIVAL_JUMP_WINDUP = 3,
    RACE_COIN_RIVAL_JUMP_LAUNCH = 4,
    RACE_COIN_RIVAL_JUMP_AIRBORNE = 5,
    RACE_COIN_RIVAL_SLIDE = 6,
    RACE_COIN_RIVAL_SLIDE_EXIT = 7,
    RACE_COIN_RIVAL_RESUME_RUN = 8,
    RACE_COIN_RIVAL_WON = 9,
    RACE_COIN_RIVAL_LOST = 10,
    RACE_COIN_RIVAL_KNOCKED = 20
};


typedef struct RaceRouteEvent { // per-route event row: applied when the racer reaches its waypoint (zone entry)
    s16 waypoint;
    f32 gravity;
    u8 action;
} RaceRouteEvent;


extern s32 gCurrentMap;
extern Actor *gCurrentActor;
extern Actor *gActivePlayerActor;
RaceRouteEvent sRaceRouteEventsMap52[8] = {
    { 0x10, -360.0f, 0 }, { 0x11, -19.0f, 0 }, { 0x17, -20.0f, 1 }, { 0x1B, -360.0f, 0 },
    { 0x1C, -17.0f, 0 }, { 0x33, -20.0f, 1 }, { 0x38, -20.0f, 2 }, { 0x3C, -20.0f, 2 },
};
RaceRouteEvent sRaceRouteEventsDefault[3] = { { 0x26, -20.0f, 1 }, { 0x28, -20.0f, 2 }, { 0x32, -20.0f, 2 } };

void raceOpponentFollowWaypoints(void) {
    f32 speedDelta;
    f32 turnDelta;
    f32 vx;
    f32 vz;
    f32 curSpeed;
    f32 oscSpeed;
    ZoneEntry *zone;
    f32 heightAdjust;
    u8 routeRowIdx;
    RaceRouteEvent *routeRows;
    f32 friction;
    f32 dist;
    f32 heading;
    s16 yawDiff;

    routeRowIdx = gBehaviourWorkState->routeRow;
    if (gCurrentMap == MAP_CRYSTAL_CAVES_RACE) {
        routeRows = sRaceRouteEventsMap52;
    } else {
        routeRows = sRaceRouteEventsDefault;
    }
    curSpeed = gCurrentActor->speedXZ;
    oscSpeed = mathSinF(gCurrentActor->floorSlopeFactor * 11.4) * 20.0f;
    zone = &gBehaviourZone->entries[gBehaviourWorkState->waypointIndex];
    vx = gCurrentActor->x - zone->x;
    vz = gCurrentActor->z - zone->z;
    dist = sqrtf(vz * vz + vx * vx);
    zone = &gBehaviourZone->entries[gBehaviourWorkState->waypointIndex];
    if (dist < zone->radius) {
        if ((zone->y < gCurrentActor->y ? gCurrentActor->y - zone->y : -(gCurrentActor->y - zone->y)) < 80.0f && gBehaviourWorkState->waypointIndex < gBehaviourZone->entryCount - 1) {
            if (routeRows[routeRowIdx].waypoint == gBehaviourWorkState->waypointIndex) {
                gCurrentActor->accelY = routeRows[routeRowIdx].gravity;
                if (routeRows[routeRowIdx].action == 1) {
                    actorScriptStart(gCurrentActor, 0x286);
                    gCurrentActor->speedY = 200.0f;
                    gCurrentActor->state += 1;
                }
                gBehaviourWorkState->routeRow += 1;
            }
            gBehaviourWorkState->waypointIndex++;
        }
    }
    zone = &gBehaviourZone->entries[gBehaviourWorkState->waypointIndex];
    speedDelta = (zone->height - gCurrentActor->speedXZ / 10.0f) * 0.8;
    heightAdjust = (gCurrentActor->y - gActivePlayerActor->y) * 0.25;
    if (heightAdjust > 6.0f) {
        heightAdjust = 6.0f;
    }
    if (heightAdjust < -6.0f) {
        heightAdjust = -6.0f;
    }
    speedDelta += heightAdjust;
    yawDiff = mathAtan2(-vx, -vz) * 4096.0 / 6.2831854820251465;
    yawDiff -= gCurrentActor->moveYaw;
    if (yawDiff >= 0x800) {
        yawDiff -= 4096.0;
    }
    if (yawDiff < -0x800) {
        yawDiff += 4096.0;
    }
    turnDelta = (gCurrentActor->speedXZ * yawDiff) / 10000.0;
    vx = mathSinF(gCurrentActor->moveYaw) * curSpeed; // FAKE: vx/vz (the waypoint offset) reused for the velocity; separate dx/dz offset locals grow .text by 0x50
    vz = mathCosF(gCurrentActor->moveYaw) * curSpeed;
    if (gCurrentActor->contactFlags & 1) {
        vx += mathSinF(gCurrentActor->floorSlopeYaw) * oscSpeed;
        vz += mathCosF(gCurrentActor->floorSlopeYaw) * oscSpeed;
    }
    vx += mathSinF(gCurrentActor->moveYaw) * speedDelta;
    vz += mathCosF(gCurrentActor->moveYaw) * speedDelta;
    vx += mathCosF(gCurrentActor->moveYaw) * turnDelta;
    vz -= mathSinF(gCurrentActor->moveYaw) * turnDelta;
    curSpeed = sqrtf(vx * vx + vz * vz);
    heading = mathAtan2(vx, vz);
    if (gCurrentActor->accelY != -20.0f && gCurrentActor->accelY != -360.0f) {
        gCurrentActor->speedXZ = gBehaviourZone->entries[gBehaviourWorkState->waypointIndex].height * 10.0;
    } else {
        gCurrentActor->speedXZ = curSpeed;
    }
    gCurrentActor->moveYaw = heading * 4096.0 / 6.2831854820251465;
    if (gCurrentActor->contactFlags & 1) {
        friction = (gCurrentActor->speedXZ * gCurrentActor->speedXZ) / 15000.0;
        gCurrentActor->speedXZ -= friction;
        if (gCurrentActor->speedXZ < 0.0f) {
            gCurrentActor->speedXZ = 0.0f;
        }
    }
}

typedef struct RaceCoinConfig { // component at Actor 0x17C of the coin-race opponent
    u8 pad0[4];
    RaceParticipant *rival;
    u8 pad8[0x18 - 0x8];
    s32 rewardFlag;
    s32 requiredCoins;
} RaceCoinConfig;

extern u16 gMinigameCoinCount;

int raceCheckCoinRequirement(RaceParticipant *controller, RaceCoinConfig *config) {
    return controller->place != 0 && flagGet(config->rewardFlag, 0) == 0 && gMinigameCoinCount >= config->requiredCoins;
}


typedef struct RaceCoinRacerActor {
    Actor base;
    RaceParticipant *participant;
    RaceCoinConfig *config;
} RaceCoinRacerActor;


extern Actor *gPrimaryPlayerActor;
s32 raceResultCamPathIds[5] = { 4, 1, 3, 2, 0 };


void raceOpponentBehaviourUpdate(void) {
    f32 dx;
    f32 dz;
    s16 ang16;
    s32 pathId;
    s32 pad;
    u8 rowIdx;
    RaceParticipant *controller;
    RaceCoinConfig *config;
    Actor *manager;
    RaceParticipant *managerData;
    RaceRouteEvent *routeRows;
    s32 flag;
    s32 callbackId;
    f32 yawDiff;
    f32 dist;
    f32 dy;
    u16 angU;

    controller = ((RaceCoinRacerActor *)gCurrentActor)->participant;
    config = ((RaceCoinRacerActor *)gCurrentActor)->config;
    manager = controller->actor;
    managerData = NULL;
    if (gCurrentMap == MAP_CRYSTAL_CAVES_RACE) {
        routeRows = sRaceRouteEventsMap52;
    } else {
        routeRows = sRaceRouteEventsDefault;
    }
    if (manager != NULL) {
        managerData = manager->customState;
    }
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->collisionMode = 0x1C;
        gCurrentActor->flags |= 0x10400;
        gCurrentActor->flags &= ~0x20000;
        gCurrentActor->state = RACE_COIN_RIVAL_WAIT_INTRO;
        gCurrentActor->subState = 0;
        gCurrentActor->speedXZ = 0.0f;
        gCurrentActor->accelY = -20.0f;
        gCurrentActor->terminalSpeedY = -900.0f;
        gCurrentActor->drawDistance = 0x7D0;
        gBehaviourWorkState->acceleration = 0;
        gBehaviourWorkState->timer = 0x64; // ORIG: the target stores 100 (sh t5,44(t6) at 0x7d0) before the 0 store at 0x7e0
        gBehaviourWorkState->timer = 0;
        gBehaviourWorkState->routeRow = 0;
        gCurrentActor->flags2 &= ~0x40;
        if (gCurrentMap == MAP_CRYSTAL_CAVES_RACE) {
            config->requiredCoins = gTextNumberArg = 0x32;
            config->rewardFlag = 0x103;
            flag = 0x65;
        } else {
            config->requiredCoins = gTextNumberArg = 0x32;
            config->rewardFlag = 0x4B;
            flag = 0x66;
        }
        if (flagGet(flag, 2) == 0 && flagGet(config->rewardFlag, 0) == 0) {
            camStartPath(gCurrentActor, 0, 1);
            currentActorClearFlag();
            flagSet(flag, 1, 2);
        } else {
            controller->statusStep = 3;
        }
    }
    rowIdx = gBehaviourWorkState->routeRow;
    if (managerData != NULL && controller->raceStatus < 3 && gActorGlobalState.bossFightPhase == 4) {
        playerStateQueueCallback(0x33, gCurrentActor, 0);
    }
    if (controller->raceStatus < 3 && gCurrentActor->state == RACE_COIN_RIVAL_RUN && gActorGlobalState.bossFightPhase == 5) {
        sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x1CA, 0xFF, 0x7F, 0xA);
        sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x209, 0xFF, 0x7F, 0xA);
        gCurrentActor->speedXZ = 0.0f;
        gCurrentActor->state = RACE_COIN_RIVAL_KNOCKED;
        gCurrentActor->accelY = -40.0f;
        gCurrentActor->speedY = 400.0f;
    }
    if (playerIsDamageOrKnockbackState() != 0) {
        gCurrentActor->interactionType = 1;
    } else {
        gCurrentActor->interactionType = 2;
    }
    switch (gCurrentActor->state) {
    case RACE_COIN_RIVAL_KNOCKED:
        gCurrentActor->roll = (gCurrentActor->roll - 0xC8) & 0xFFF;
        if ((gCurrentActor->contactFlags & 1) && gCurrentActor->speedY <= 0.0f) {
            gCurrentActor->state = RACE_COIN_RIVAL_RUN;
            gCurrentActor->roll = 0;
        }
        break;
    case RACE_COIN_RIVAL_WAIT_INTRO:
        if (managerData != NULL && managerData->phaseTimer == 0) {
            gCurrentActor->state++;
            gCurrentActor->subState = 0;
            gCurrentActor->contactFlags |= 0x200;
        }
        break;
    case RACE_COIN_RIVAL_WAIT_START:
        if (controller->raceStatus == RACE_STATUS_RACING) {
            if (gCurrentMap == MAP_CRYSTAL_CAVES_RACE) {
                actorSetTargetSpeed(gCurrentActor, 0x10E);
            } else {
                actorSetTargetSpeed(gCurrentActor, 0xAA);
            }
            gBehaviourWorkState->acceleration = 0xA;
            actorScriptStart(gCurrentActor, 0x282);
            gCurrentActor->state++;
            break;
        }
    case RACE_COIN_RIVAL_RUN:
        actorApproachTargetSpeed(0);
        dx = gCurrentActor->x - gBehaviourZone->entries[gBehaviourWorkState->waypointIndex].x;
        dz = gCurrentActor->z - gBehaviourZone->entries[gBehaviourWorkState->waypointIndex].z;
        dist = sqrtf(dz * dz + dx * dx);
        if (dist < gBehaviourZone->entries[gBehaviourWorkState->waypointIndex].radius) {
            if (gBehaviourZone->entries[gBehaviourWorkState->waypointIndex].y < gCurrentActor->y) {
                dy = gCurrentActor->y - gBehaviourZone->entries[gBehaviourWorkState->waypointIndex].y;
            } else {
                dy = -(gCurrentActor->y - gBehaviourZone->entries[gBehaviourWorkState->waypointIndex].y);
            }
            if (dy < 80.0f) {
                if (gBehaviourWorkState->waypointIndex < gBehaviourZone->entryCount - 1) {
                    if (gBehaviourZone->entries[gBehaviourWorkState->waypointIndex].height == 0) {
                        actorScriptStart(gCurrentActor, 0x283);
                        gCurrentActor->state++;
                    }
                    if (gBehaviourWorkState->waypointIndex == routeRows[rowIdx].waypoint) {
                        gCurrentActor->accelY = routeRows[rowIdx].gravity;
                        gBehaviourWorkState->routeRow++;
                    }
                    gBehaviourWorkState->waypointIndex++;
                }
            }
        }
        ang16 = angU = (s32)(mathAtan2(-dx, -dz) * 4096.0 / 6.2831854820251465); // FAKE: one heading held at two widths; the chain feeds the raw trunc.w.d result to the doubled-yaw sum (no sext/andi) and keeps the s16 home sp+0x66 for the moveYaw step; one s16 local adds sll/sra, one u16 local adds andi 0xffff
        mathAngleStepToward(&gCurrentActor->yaw, (angU + angU - gCurrentActor->moveYaw) & 0xFFF, 0x32);
        mathAngleStepToward(&gCurrentActor->moveYaw, ang16, 0xF);
        if (gBehaviourWorkState->waypointIndex == routeRows[gBehaviourWorkState->routeRow].waypoint && routeRows[gBehaviourWorkState->routeRow].action == 2 && controller->raceStatus == RACE_STATUS_FINISHED) {
            if (controller->place == 1) {
                gCurrentActor->state = RACE_COIN_RIVAL_LOST;
            } else {
                gCurrentActor->state = RACE_COIN_RIVAL_WON;
            }
            actorScriptStart(gCurrentActor, 0);
            gCurrentActor->subState = 0;
        }
        break;
    case RACE_COIN_RIVAL_JUMP_WINDUP:
        actorApproachTargetSpeed(0x200);
        break;
    case RACE_COIN_RIVAL_JUMP_LAUNCH:
        actorApproachTargetSpeed(0x200);
        gCurrentActor->speedY = 200.0f;
        gCurrentActor->state++;
        break;
    case RACE_COIN_RIVAL_JUMP_AIRBORNE:
        actorApproachTargetSpeed(0x200);
        break;
    case RACE_COIN_RIVAL_SLIDE:
        if (gBehaviourWorkState->countdown != 0) {
            gBehaviourWorkState->countdown--;
        } else if (gCurrentActor->hasArcBounds != 0) {
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0xFF, 0x46, 0x7F, 2);
            gBehaviourWorkState->countdown = 0x14;
        }
        if (gBehaviourWorkState->waypointIndex == routeRows[gBehaviourWorkState->routeRow].waypoint && routeRows[gBehaviourWorkState->routeRow].action == 1) {
            yawDiff = gCurrentActor->moveYaw - gCurrentActor->yaw;
            if (yawDiff > 2048.0f) {
                yawDiff -= 4096.0f;
            }
            if (yawDiff < -2048.0f) {
                yawDiff += 4096.0f;
            }
            if (yawDiff > 50.0f) {
                yawDiff = 50.0f;
            }
            if (yawDiff < -50.0f) {
                yawDiff = -50.0f;
            }
            gBehaviourWorkState->timer += yawDiff;
            gBehaviourWorkState->timer -= gBehaviourWorkState->timer * 0.3;
        } else {
            if ((gCurrentActor->contactFlags & 1) && !(gCurrentActor->prevContactFlags & 1)) {
                actorScriptStart(gCurrentActor, 0x285);
                gCurrentActor->accelY = -20.0f;
            }
            yawDiff = gCurrentActor->moveYaw - gCurrentActor->floorSlopeYaw;
            if (yawDiff > 2048.0f) {
                yawDiff -= 4096.0f;
            }
            if (yawDiff < -2048.0f) {
                yawDiff += 4096.0f;
            }
            gBehaviourWorkState->timer += (yawDiff * gCurrentActor->speedXZ) / 8000.0;
            if (gBehaviourWorkState->timer > 500) {
                gBehaviourWorkState->timer = 500;
            }
            if (gBehaviourWorkState->timer < -500) {
                gBehaviourWorkState->timer = -500;
            }
        }
        gCurrentActor->yaw = (gCurrentActor->yaw + gBehaviourWorkState->timer) & 0xFFF;
        raceOpponentFollowWaypoints();
        break;
    case RACE_COIN_RIVAL_SLIDE_EXIT:
        if (gCurrentMap == MAP_ANGRY_AZTEC_RACE) {
            actorSetTargetSpeed(gCurrentActor, 0xB4);
        }
        raceOpponentFollowWaypoints();
        break;
    case RACE_COIN_RIVAL_RESUME_RUN:
        gCurrentActor->state = RACE_COIN_RIVAL_RUN;
        gCurrentActor->yaw = gCurrentActor->moveYaw;
        break;
    case RACE_COIN_RIVAL_WON:
        gBehaviourWorkState->acceleration = 8;
        actorSetTargetSpeed(gCurrentActor, 0);
        actorApproachTargetSpeed(0x200);
        if (gCurrentActor->subState == 0) {
            actorScriptStart(gCurrentActor, 0x287);
            gCurrentActor->subState++;
        }
        break;
    case RACE_COIN_RIVAL_LOST:
        switch (gCurrentActor->subState) { // NUMERIC: step index of the rival's LOST sequence (brake, wait for a stop, play script 0x288), advanced as each step ends
        case 0:
            actorSetTargetSpeed(gCurrentActor, 0);
            gBehaviourWorkState->acceleration = 8;
            gCurrentActor->subState = 1;
            break;
        case 1:
            if (gCurrentActor->speedXZ == 0.0f) {
                gCurrentActor->subState++;
            }
            break;
        case 2:
            gBehaviourWorkState->acceleration = 0;
            actorScriptStart(gCurrentActor, 0x288);
            gCurrentActor->subState++;
            break;
        }
        actorApproachTargetSpeed(0x200);
        break;
    }
    switch (controller->raceStatus) {
    case RACE_STATUS_INTRO:
        switch (controller->statusStep) { // NUMERIC: step index within the participant's current race status sequence (advanced by statusStep++ as each wait ends)
        case 0:
            if (gCurrentActor->flags & 0x02000000) {
                controller->statusStep++;
            }
            break;
        case 1:
            if (!(gCurrentActor->flags & 0x02000000)) {
                camResumePath();
                controller->statusStep++;
            }
            break;
        case 2:
            if (currentActorTestClearFlag() != 0) {
                currentActorClearFlag();
                controller->statusStep++;
            }
            break;
        }
        if (controller->statusStep < 3) {
            raceSetIntroCutscenePhase(manager);
        }
        break;
    case RACE_STATUS_COUNTDOWN:
        if (controller->statusStep == 0) {
            slotQueueUpdate(SLOT_MINIGAME_COINS, 1, 0);
            controller->statusStep++;
        }
        break;
    case RACE_STATUS_FINISHED:
        if (controller->statusStep == 0) {
            callbackId = 0x55;
            if (gPrimaryPlayerActor->contactFlags & 0x200) {
                callbackId = 0x56;
            }
            playerStateQueueCallback(callbackId, NULL, 0);
            controller->statusStep++;
        }
        break;
    case RACE_STATUS_FINISH_CAMERA:
        if (controller->statusStep == 0) {
            slotQueueCancel(SLOT_MINIGAME_COINS, 0);
            controller->unkD0 = 0;
            if (flagGet(config->rewardFlag, 0) == 0) {
                pathId = raceResultCamPathIds[raceCheckLapCompletionThreshold(controller, config->rival, config->requiredCoins)];
                camStartPath(gCurrentActor, pathId, 1);
                currentActorClearFlag();
            } else {
                mapCheckAutoTransition();
            }
            controller->statusStep++;
        }
        break;
    case RACE_STATUS_POST_RACE:
        switch (controller->statusStep) { // NUMERIC: step index within the participant's current race status sequence (advanced by statusStep++ as each wait ends)
        case 0:
            if (flagGet(config->rewardFlag, 0) == 0) {
                sfxStopSlotSound(gActivePlayerActor, 0);
                playerStateQueueCallback(0x55, NULL, 0);
                gCurrentActor->speedXZ = 0.0f;
                if (raceCheckCoinRequirement(controller, config) != 0) {
                    gCurrentActor->state = RACE_COIN_RIVAL_LOST;
                    gCurrentActor->subState = 0;
                } else {
                    gCurrentActor->state = RACE_COIN_RIVAL_WON;
                    gCurrentActor->subState = 0;
                }
            }
            controller->statusStep++;
            break;
        case 1:
            if (gCurrentActor->flags & 0x02000000) {
                controller->statusStep++;
            }
            break;
        case 2:
            if (!(gCurrentActor->flags & 0x02000000)) {
                camResumePath();
                if (raceCheckCoinRequirement(controller, config) == 0) {
                    controller->statusStep = 4;
                }
                controller->statusStep++;
                gCurrentActor->camSegListIndex = 0;
            }
            break;
        case 3:
            if (currentActorTestClearFlag() != 0) {
                currentActorClearFlag();
                if (gCurrentMap == MAP_ANGRY_AZTEC_RACE) {
                    csModelStateSetFirstByte(0x48, 0xA);
                } else {
                    csModelStateSetFirstByte(1, 0xA);
                }
                controller->statusStep++;
            }
            break;
        case 4:
            if (flagGet(config->rewardFlag, 0) != 0) {
                controller->statusStep++;
            }
            break;
        case 5:
            if (currentActorTestClearFlag() != 0) {
                currentActorClearFlag();
                if (flagGet(config->rewardFlag, 0) != 0) {
                    mapCheckAutoTransition();
                } else {
                    hudSpawnTextScreen(TEXT_SCREEN_NO_REWARD);
                }
                controller->statusStep++;
            }
            break;
        }
        break;
    }
    actorApplyGravity();
    actorStepPhysics(gCurrentActor, gCurrentActor->moveYaw, gCurrentActor->moveYaw);
    actorApplyVelocity(gCurrentActor);
    actorUpdateFloorContactAndTilt(gCurrentActor, 0);
    billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0xE, 0xE, 1, 0x96, 0x78, 0, 1.0f);
    if (controller->raceStatus == RACE_STATUS_RACING) {
        raceUpdateLapAndWaypointTracker(controller);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}
