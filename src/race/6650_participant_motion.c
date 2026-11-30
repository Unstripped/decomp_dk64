#include "common.h"
#include "actor.h"
#include "race.h"
#include "sched.h"
#include "text.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/166A0_random.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/ACDC0_pause_menu.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/EFDC0_player_state_enter.h"
#include "proto/global/F9450_grid_nodes.h"
#include "proto/global/FCCD0_slot_queue.h"
#include "proto/race/1770_path_follow.h"
#include "proto/race/36B0_racer_ai.h"
#include "proto/race/6650_participant_motion.h"
#include "proto/race/7BD0_manager.h"
#include "proto/race/A960_route_gates.h"

extern u8 gPlayerCount;
extern Actor *gSpawnedActor;
extern Actor *gCurrentActor;
extern PlayerStruct *gPlayerSlots;
RaceCurvePoint raceRivalSpeedCurve[6] = {
    { -1000.0f, 0.7f }, { -100.0f, 1.1f }, { -70.0f, 1.1f }, { 90.0f, 1.1f }, { 80.0f, 1.1f }, { 150.0f, 2.0f },
};
RaceVec3f raceRivalSpeedLevels = { 0.7f, 1.1f, 2.0f };

void actorSpawnNodeEffectFacingCamera(s32, u8);
void actorInitFromSpawnPoint(void *, void *);

void raceInitParticipants(Actor *manager) {
    RaceParticipant *managerData;
    RaceParticipant *racerState;
    Actor *racerActor;
    s32 participantIndex;
    s32 i;
    s32 numParticipants;

    numParticipants = gPlayerCount;
    participantIndex = 0;
    managerData = manager->customState;
    if (numParticipants == 1) {
        numParticipants++;
    }
    raceInitParticipantArray(manager, numParticipants);
    for (i = 0; i < gPlayerCount; i++) {
        actorSpawn(0x142, 0x95);
        racerActor = gSpawnedActor;
        racerState = racerActor->customState;
        racerState->isCpu = 0;
        raceRegisterParticipant(manager, participantIndex, racerActor, racerState);
        participantIndex++;
        racerState->playerIdx = i;
    }
    if (gPlayerCount == 1) {
        racerActor = spawnNodeSpawnById(1, 0, 0, 0, 0, 0, 0);
        racerState = ((RaceComponentActor *)racerActor)->participant;
        racerState->isCpu = 1;
        raceRegisterParticipant(manager, participantIndex, racerActor, racerState);
        raceGetParticipantPair(manager, 0, &((RaceComponentActor *)racerActor)->target->actor, &((RaceComponentActor *)racerActor)->target->participant);
        managerData->hasCpuRival = 1;
    } else {
        managerData->hasCpuRival = 0;
    }
    for (i = 0; i < numParticipants; i++) {
        raceGetParticipantPair(manager, i, &racerActor, &racerState);
        racerState->place = i;
        racerState->actor = manager;
        actorInitFromSpawnPoint(racerActor, racerState);
    }
    managerData->route = 0;
}

void raceUpdateRacerMotion(RaceParticipant *racerState) {
    f32 velX;
    f32 velZ;
    f32 forwardAccel;
    u8 onGround;
    s16 thrustYaw;
    s16 targetRoll;
    s16 targetPitch;
    f32 brake;
    f32 friction;
    f32 steerAmount;
    f32 brakeDrag;
    s32 steerSign;
    s16 signedDist;
    s16 pitchAngle;
    s16 yawDelta;
    s16 airPitch;
    s16 airYaw;
    f32 speedGain;

    onGround = gCurrentActor->contactFlags & 1;
    thrustYaw = gCurrentActor->yaw;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->collisionMode = 0x3C;
        gCurrentActor->flags |= 0x10400;
        gCurrentActor->state = 0;
        gCurrentActor->subState = 0;
        gCurrentActor->speedXZ = 0.0f;
        gCurrentActor->accelY = -20.0f;
        gCurrentActor->terminalSpeedY = -900.0f;
        gCurrentActor->arcSpeedCapMax = 0x12C;
    }
    velX = mathSinF(gCurrentActor->moveYaw) * gCurrentActor->speedXZ;
    velZ = mathCosF(gCurrentActor->moveYaw) * gCurrentActor->speedXZ;
    if (racerState->reverseThrust != 0) {
        thrustYaw += 0x800;
        thrustYaw &= 0xFFF;
        racerState->throttle *= 0.85;
    }
    if (onGround) {
        brakeDrag = racerState->brake * gCurrentActor->speedXZ * 0.2;
        brakeDrag = (brakeDrag > 1.0f) ? brakeDrag : 1.0f;
        forwardAccel = (racerState->throttle * 35.0f) + (gCurrentActor->speedXZ * 0.13);
        friction = (gCurrentActor->speedXZ * gCurrentActor->speedXZ * 0.00025f) + (27.0 + brakeDrag);
    } else {
        forwardAccel = racerState->throttle * 2;
        friction = (gCurrentActor->speedXZ * gCurrentActor->speedXZ * 0.00002f) + 2;
    }
    velX += mathSinF(thrustYaw) * forwardAccel;
    velZ += mathCosF(thrustYaw) * forwardAccel;
    gCurrentActor->speedXZ = sqrtf((velX * velX) + (velZ * velZ));
    gCurrentActor->moveYaw = mathAtan2(velX, velZ) * 651.8986f;
    if (onGround) {
        pitchAngle = 0x400 - gCurrentActor->floorSlopePitch;
        signedDist = mathAngleSignedDistance(gCurrentActor->floorSlopeYaw, gCurrentActor->yaw);
        targetRoll = mathCosF(signedDist) * pitchAngle;
        targetPitch = mathSinF(signedDist) * pitchAngle;
        targetRoll &= 0xFFF;
        targetPitch &= 0xFFF;
    } else {
        airPitch = mathAngleFromVector2D(gCurrentActor->speedXZ, gCurrentActor->speedY);
        airYaw = gCurrentActor->moveYaw;
        if (airPitch >= 0x800) {
            airPitch = 0xFFF - airPitch;
            airYaw += 0x800;
            airYaw &= 0xFFF;
        }
        yawDelta = mathAngleSignedDistance(airYaw, gCurrentActor->yaw);
        targetRoll = mathCosF(yawDelta) * airPitch;
        targetPitch = mathSinF(yawDelta) * airPitch;
        targetRoll &= 0xFFF;
        targetPitch &= 0xFFF;
    }
    brake = racerState->brake;
    steerAmount = racerState->steerGain * racerState->steer;
    if (brake > 0) {
        if ((steerAmount > 0.0f ? steerAmount : -steerAmount) > 0.1f) {
            if (steerAmount >= 0.0f) {
                steerSign = 1;
            } else {
                steerSign = -1;
            }
            steerAmount += 2.0f * steerSign * brake;
        }
    }
    gCurrentActor->roll = mathAngleEaseToward(gCurrentActor->roll, targetRoll, 4.0f);
    gCurrentActor->pitch = mathAngleEaseToward(gCurrentActor->pitch, targetPitch, 4.0f);
    gCurrentActor->speedXZ -= friction;
    if (gCurrentActor->speedXZ < 0.0f) {
        gCurrentActor->speedXZ = 0.0f;
    }
    if (racerState->reverseThrust != 0) {
        gCurrentActor->speedXZ = (gCurrentActor->speedXZ < 100.0f) ? gCurrentActor->speedXZ : 100.0f;
    }
    speedGain = gCurrentActor->speedXZ - gCurrentActor->prevSpeedXZ;
    if (speedGain < 0.0f) {
        speedGain = 0.0f;
    }
    gCurrentActor->yaw += (steerAmount * -40.0f) * (1.0 + (speedGain * 0.05));
    gCurrentActor->yaw &= 0xFFF;
    gCurrentActor->speedY += gCurrentActor->accelY;
    if (gCurrentActor->speedY < gCurrentActor->terminalSpeedY) {
        gCurrentActor->speedY = gCurrentActor->terminalSpeedY;
    }
    actorStepPhysics(gCurrentActor, gCurrentActor->moveYaw, gCurrentActor->moveYaw);
    actorApplyVelocity(gCurrentActor);
    actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
    if (gGlobalOverlayFlags & 0x2000) {
        raceUpdateLapAndWaypointTracker(racerState);
    }
}


Gfx *raceParticleRenderCallback(Gfx *glist, Actor *actor) {
    return actorDrawAnimatedEffect(raceRenderHud(glist, actor, actor->customState), actor);
}

void raceParticipantMotionUpdate(void) {
    RaceParticipant *racerState;
    u8 playerIdx;
    s32 i;
    u8 colorMode;
    u32 flags;

    racerState = gCurrentActor->customState;
    playerIdx = racerState->playerIdx;
    colorMode = 0xB4;
    if (!(gCurrentActor->flags & 0x10)) {
        playerStateQueueCallback(0x4D, gCurrentActor, playerIdx);
        gCurrentActor->collisionMode = 0x3C;
        gCurrentActor->flags &= ~0x20000;
        for (i = 0; i < 3; i++) {
            gCurrentActor->sub4->scale[i] *= 0.3;
        }
        racerState->gateMissesLeft = 5;
        actorOrNodeFlags(gCurrentActor, 2, 8);
        racePlayEngineSfx();
    }
    switch (racerState->raceStatus) {
        case RACE_STATUS_COUNTDOWN:
            if (racerState->statusStep == 0) {
                racerState->statusStep++;
                slotQueueUpdate(SLOT_MINIGAME_COINS, 1, 0);
            }
        case RACE_STATUS_INTRO:
        case RACE_STATUS_RACING:
        case RACE_STATUS_FINISHED:
        case RACE_STATUS_FINISH_CAMERA:
            raceUpdateEngineSoundPitch(gCurrentActor->speedXZ * 0.0307692308f);
            raceUpdateRacerMotion(racerState);
            break;
        case RACE_STATUS_POST_RACE:
            if (racerState->statusStep == 0) {
                racerState->statusStep++;
                slotQueueCancel(SLOT_MINIGAME_COINS, 0);
                gCurrentActor->flags &= ~4;
                gCurrentActor->speedXZ = 0.0f;
                for (i = 0; i < 2; i++) {
                    if (gCurrentActor->soundSlots[i] != -1) {
                        sfxStopSlotSound(gCurrentActor, i);
                    }
                }
            }
            break;
    }
    flags = gCurrentActor->flags;
    if (racerState->throttle <= 0 || racerState->brake > 0) {
        colorMode = 0xF0;
    }
    if (flags & 4) {
        actorSpawnNodeEffectFacingCamera(1, colorMode);
        actorSpawnNodeEffectFacingCamera(2, colorMode);
    }
    if (racerState->raceStatus > 0 && racerState->raceStatus < 5) {
        gridSetNodeBounds(racerState->playerIdx, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, gCurrentActor->sub4->scaleY / 0.15 * 40.0);
        renderCallbacksRegister(raceParticleRenderCallback, gCurrentActor, 3);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void raceSteerTowardTargetWaypoint(RaceParticipant *racerState, RaceTarget *target) {
    f32 steerAngle;
    f32 zoneWidth;
    f32 angle;
    f32 distToWaypoint;
    f32 waypointThreshold;
    f32 dx;
    f32 dz;
    f32 targetThrottle;
    f32 zoneDist;
    RaceParticipant *managerData;
    RaceRoute *route;
    f32 gapToTarget;
    ZoneEntry *waypoint;
    u8 idx;
    Actor *manager;

    manager = racerState->actor;
    managerData = manager->customState;
    route = raceGetRoute(managerData->route);
    gapToTarget = raceGetPathDistanceBetweenTrackers(route, racerState, target->participant);
    idx = gBehaviourAnimState->path[gBehaviourWorkState->waypointIndex][0];
    waypoint = &gBehaviourZone->entries[idx];
    dx = waypoint->x - gCurrentActor->x;
    dz = waypoint->z - gCurrentActor->z;
    distToWaypoint = sqrtf((dx * dx) + (dz * dz));
    if (distToWaypoint < gBehaviourZone->entries[idx].radius) {
        gBehaviourWorkState->waypointIndex++;
        gBehaviourWorkState->waypointIndex %= gBehaviourExtraState->pathCount;
    }
    angle = mathAngleDiscrete(gBehaviourZone->entries[idx].x, gBehaviourZone->entries[idx].z, gCurrentActor->x, gCurrentActor->z, distToWaypoint);
    angle = mathAngleSignedDistance(angle, gCurrentActor->yaw);
    steerAngle = angle;
    waypointThreshold = gBehaviourZone->entries[idx].radius * 1.2f;
    if (distToWaypoint < waypointThreshold) {
        zoneDist = distToWaypoint - gBehaviourZone->entries[idx].radius;
        zoneWidth = waypointThreshold - gBehaviourZone->entries[idx].radius;
        steerAngle = angle * (1.0 + ((1.0f - (zoneDist / zoneWidth)) * 1.5 * (2.0f * racerState->throttle)));
    }
    racerState->steer += ((steerAngle * 0.0033333334f) - racerState->steer) * 0.5f;
    if (racerState->raceStatus >= 2 && racerState->raceStatus < 5) {
        if (target->curveMode != RACE_CURVE_FINAL_STRETCH && raceGetProgressPercent(route, racerState, managerData) > 0.75) {
            raceSetPiecewiseCurveMode(target, RACE_CURVE_FINAL_STRETCH, raceRivalSpeedCurve, &raceRivalSpeedLevels);
        }
        targetThrottle = raceEvaluateCurveTargetSpeed(target, gapToTarget, raceRivalSpeedCurve, &raceRivalSpeedLevels);
        gCurrentActor->speedXZ = (gCurrentActor->speedXZ < 650.0f) ? gCurrentActor->speedXZ : 650.0f;
        racerState->throttle = targetThrottle;
    }
}


void raceUpdateCountdownState(RaceParticipant *racerState) {
    switch (racerState->statusStep) { // NUMERIC: step index within the participant's current race status sequence (advanced by statusStep++ as each wait ends)
        case 0:
            if (gCurrentActor->flags & 0x2000000) {
                racerState->statusStep++;
            }
            break;
        case 1:
            if (!(gCurrentActor->flags & 0x2000000)) {
                camResumePath();
                racerState->statusStep++;
            }
            break;
        case 2:
            if (currentActorTestClearFlag()) {
                currentActorClearFlag();
                racerState->statusStep++;
            }
            break;
    }
    if (racerState->statusStep < 3) {
        raceSetIntroCutscenePhase(racerState->actor);
    } else {
        raceClearIntroCutscenePhase(racerState->actor);
    }
}

void racePlayIntroCameraCutscene(RaceParticipant *racerState, RaceTarget *target) {
    if (racerState->statusStep == 0) {
        RaceParticipant *chased = target->participant;
        Actor *player = gPlayerSlots[chased->playerIdx].actor;
        PlayerState *playerState = player->customState;
        camSetTargetScaled(playerState->camActor, target->actor, CAM_MODE_TARGET, 0x800, 0xBE, 0, 0x4A, 0xAE, 0x2D, 0, 0.2f);
        racerState->statusStep++;
    }
    racePlayTireScreechSfx();
}

s32 raceRivalResultTextIds[5] = { 3, 0, 1, 2, 0 };

s32 raceGetFinishCameraId(RaceParticipant *racerState, RaceParticipant *chased) {
    return raceRivalResultTextIds[raceCheckLapCompletionThreshold(racerState, chased, 10)];
}



void raceFinishCameraCutscene(RaceParticipant *racerState, RaceParticipant *chased) {
    if (racerState->statusStep == 0) {
        if (flagGet(0x145, 0) == 0) {
            camStartPath(gCurrentActor, 1, 1);
            currentActorClearFlag();
        } else {
            mapCheckAutoTransition();
        }
        racerState->statusStep++;
    }
}

void raceHandlePostRaceFinished(RaceParticipant *racerState, RaceParticipant *chased) {
    s32 i;
    s32 cameraId;

    switch (racerState->statusStep) { // NUMERIC: step index within the participant's current race status sequence (advanced by statusStep++ as each wait ends)
        case 0:
            if (flagGet(0x145, 0) == 0) {
                playerStateQueueCallback(0x55, 0, 0);
                gCurrentActor->pitch = 0;
                gCurrentActor->roll = 0;
                for (i = 0; i < 2; i++) {
                    if (gCurrentActor->soundSlots[i] != -1) {
                        sfxStopSlotSound(gCurrentActor, i);
                    }
                }
            }
            racerState->statusStep++;
            break;
        case 1:
            if (currentActorTestClearFlag()) {
                currentActorClearFlag();
                resQueueAttachActor(gCurrentActor, 0x22, raceGetFinishCameraId(racerState, chased));
                racerState->statusStep++;
            }
            break;
        case 2:
            if (!(gCurrentActor->flags & 0x2000000)) {
                camResumePath();
                racerState->statusStep++;
            }
            break;
        case 3:
            if (currentActorTestClearFlag()) {
                cameraId = raceGetFinishCameraId(racerState, chased);
                currentActorClearFlag();
                if (cameraId == 0) {
                    csModelStateSetFirstByte(1, 0xA);
                    flagSet(0x145, 1, 0);
                } else {
                    hudSpawnTextScreen(TEXT_SCREEN_NO_REWARD);
                    racerState->statusStep++;
                }
                racerState->statusStep++;
            }
            break;
        case 4:
            if (currentActorTestClearFlag()) {
                currentActorClearFlag();
                mapCheckAutoTransition();
                racerState->statusStep++;
            }
            break;
    }
}

void raceOpponentRacerMotionUpdate(void) {
    RaceParticipant *racerState;
    RaceTarget *target;
    s32 i;

    racerState = ((RaceComponentActor *)gCurrentActor)->participant;
    target = ((RaceComponentActor *)gCurrentActor)->target;
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        target->chaseEnabled = 1;
        raceSetPiecewiseCurveMode(target, RACE_CURVE_BOOST, raceRivalSpeedCurve, &raceRivalSpeedLevels);
        gCurrentActor->collisionMode = 0x3C;
        gCurrentActor->flags &= ~0x20001;
        racerState->steerGain = 1.0f;
        for (i = 0; i < 3; i++) {
            gCurrentActor->sub4->scale[i] *= 0.3;
        }
        if (flagGet(0x38, 2) == 0 && flagGet(0x145, 0) == 0) {
            camStartPath(gCurrentActor, 0, 1);
            currentActorClearFlag();
            flagSet(0x38, 1, 2);
        } else {
            racerState->statusStep = 3;
        }
        gTextNumberArg = 0xA;
        actorOrNodeFlags(gCurrentActor, 4, 8);
    }
    switch (racerState->raceStatus) {
        case RACE_STATUS_INTRO:
            raceUpdateCountdownState(racerState);
            break;
        case RACE_STATUS_COUNTDOWN:
            racePlayIntroCameraCutscene(racerState, target);
            break;
        case RACE_STATUS_FINISH_CAMERA:
            raceFinishCameraCutscene(racerState, target->participant);
            break;
        case RACE_STATUS_POST_RACE:
            raceHandlePostRaceFinished(racerState, target->participant);
            break;
    }
    if (racerState->raceStatus < 5) {
        raceHandleRacerCollision(target);
        raceSteerTowardTargetWaypoint(racerState, target);
        raceUpdateRacerMotion(racerState);
        raceUpdateOpponentEnginePitch(gCurrentActor->speedXZ * 0.0307692308f);
    } else {
        gCurrentActor->speedXZ = 0.0f;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

