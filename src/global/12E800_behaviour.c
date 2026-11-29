#include "common.h"
#include "actor.h"
#include "sched.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/127B00_path_playback.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/61AA0_render_caches.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/FCCD0_slot_queue.h"

enum WaypointPauseStep {
    PAUSE_STEP_START = 0,
    PAUSE_STEP_WAIT = 1
};

enum SquashStep {
    SQUASH_STEP_FLATTEN = 0,
    SQUASH_STEP_FADE = 1,
    SQUASH_STEP_GONE = 2
};

enum PerchStep {
    PERCH_STEP_FIND = 0,
    PERCH_STEP_FLY = 1,
    PERCH_STEP_REST = 2,
    PERCH_STEP_TAKE_OFF = 3,
    PERCH_STEP_END = 4
};

enum PatrolWaypointType {
    WAYPOINT_TELEPORT = 1,
    WAYPOINT_SWOOP = 2,
    WAYPOINT_KILL = 3,
    WAYPOINT_PAUSE = 4,
    WAYPOINT_SET_SPEED = 5,
    WAYPOINT_JUMP = 6,
    WAYPOINT_DESPAWN = 7
};

enum EnemyPathStep {
    PATH_STEP_START = 0,
    PATH_STEP_FOLLOW = 1
};

enum EmergeStep {
    EMERGE_STEP_SINK = 0,
    EMERGE_STEP_RISE = 1
};

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;
extern PlayerStruct *gPlayerSlots;

extern u8 gGameMode;
extern s32 gCurrentMap;

void behaviourFrameBegin(void) {
    gBehaviourWorkState = gCurrentActor->customState;
    gBehaviourTargetActor = gBehaviourWorkState->targetActor;
    gBehaviourAnimState = gBehaviourWorkState->node;
    gBehaviourExtraState = gBehaviourAnimState;
    gBehaviourZone = gBehaviourAnimState->zone;
    gBehaviourWorkState->stepCount++;
    if (gCurrentActor->flags & 0x20000000) {
        if (gCurrentActor->state != ENEMY_DYING && gCurrentActor->state != ENEMY_EMERGE) {
            if (gBehaviourTargetActor->sub4->model->animId != gBehaviourWorkState->targetAnimId) {
                gCurrentActor->flags &= ~0x20000000;
            }
        }
    }
    if (gCurrentActor->collisionFlags & 2) {
        if ((gGameMode == GAME_MODE_CAM_PATH && (gBehaviourAnimState->flags & 8)) || (gBehaviourTargetActor != NULL && gBehaviourTargetActor->state == 0x42)) {
            if (gCurrentActor->state >= 0x23 && gCurrentActor->state < 0x36) {
                gCurrentActor->collisionMode = 1;
                gCurrentActor->state = ENEMY_DISENGAGE;
                gCurrentActor->subState = 0;
            }
        }
        if (gActorGlobalState.heavyHitReceived) {
            if (gCurrentActor->state != ENEMY_SQUASHED) {
                if (gBehaviourAnimState->flags & 0x800) {
                    gActorGlobalState.damaged = 1;
                } else {
                    actorGlobalStateClearEvents();
                    gCurrentActor->callbackMask = 0;
                    gCurrentActor->flags &= 0xFFFD7FFF;
                    gCurrentActor->collisionMode = 1;
                    gCurrentActor->state = ENEMY_SQUASHED;
                    gCurrentActor->subState = 0;
                    actorScriptStart(gCurrentActor, gBehaviourAnimState->animId2);
                    sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x16, 0xFF, 0x7F, 0x14);
                    gCurrentActor->speedY = -220.0f;
                }
            }
        }
        if ((gBehaviourAnimState->flags & 0x4000) && (gCurrentActor->contactFlags & 4)) {
            if (gCurrentActor->y + gCurrentActor->eyeHeight < gCurrentActor->waterY) {
                gActorGlobalState.damaged = 1;
            }
        }
        if (gCurrentMap == MAP_FUNGI_FOREST) {
            if (gBehaviourTargetActor->collisionFlags & 1) {
                if ((((PlayerState *)gBehaviourTargetActor->customState)->stateFlags ^ ((PlayerState *)gBehaviourTargetActor->customState)->prevStateFlags) & 0x100000) {
                    sfxStopSlotSound(gCurrentActor, 0);
                    gCurrentActor->state = ENEMY_STAND;
                    gCurrentActor->subState = 0;
                    gActorGlobalState.damaged = 1;
                }
            }
        }
    }
    if (gCurrentActor->actorType != ACTOR_EXPLODING_CHASER && gCurrentActor->state == ENEMY_DYING && gCurrentActor->callbackMask != 0) {
        gCurrentActor->callbackMask = 0;
    }
    collisionClearFlags();
}

void actorApplyGravity(void) {
    gCurrentActor->speedY = gCurrentActor->speedY + gCurrentActor->accelY;
    if (gCurrentActor->speedY < gCurrentActor->terminalSpeedY) {
        gCurrentActor->speedY = gCurrentActor->terminalSpeedY;
    }
}

void actorTurnTowardTarget(u8 mode, f32 targetX, f32 targetZ, u16 flags) {
    s16 *yawPtr = &gCurrentActor->yaw;
    s16 *moveYawPtr = &gCurrentActor->moveYaw;
    s16 *targetYawPtr = &gBehaviourWorkState->targetYaw;
    f32 turnRate;
    u8 wanderDegrees;
    s16 yawDelta;
    s32 pad;

    switch (mode) {
        case ENEMY_WANDER:
            if (gBehaviourWorkState->wanderTimer-- == 0) {
                wanderDegrees = gBehaviourWorkState->wanderDegrees;
                *targetYawPtr = *yawPtr + ((((randomNonNegative() >> 15) % (wanderDegrees * 2)) - wanderDegrees) << 15) / 0x168;
                gBehaviourWorkState->wanderTimer = gBehaviourWorkState->wanderInterval;
                gBehaviourAnimState->flags &= ~0x2000;
                if (gCurrentActor->yaw & 1) {
                    gBehaviourWorkState->wanderAngle = (randomNonNegative() >> 15) % 0xB4;
                }
            }
            break;
        case ENEMY_IN_RANGE:
            *targetYawPtr = mathAngleBetweenPoints2D(gCurrentActor->x, gCurrentActor->z, targetX, targetZ);
            break;
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
        case ENEMY_LURK:
        case ENEMY_ATTACHED:
        case ENEMY_CHASE:
        case ENEMY_SWOOP:
        case ENEMY_CHARGE:
        case ENEMY_APPROACH:
        case 0x42:
        case 0x45:
        case 0x5B:
            *targetYawPtr = mathAngleBetweenPoints2D(targetX, targetZ, gCurrentActor->x, gCurrentActor->z);
            break;
        case ENEMY_FLEE:
            *targetYawPtr = mathAngleBetweenPoints2D(gCurrentActor->x, gCurrentActor->z, targetX, targetZ);
            break;
        case ENEMY_SEARCH:
            if ((randomNonNegative() >> 15) % 0x1E == 0) {
                gBehaviourWorkState->wanderAngle = (randomNonNegative() >> 15) % 0xB4;
            }
        case ENEMY_FLEE_TO_POINT:
            *targetYawPtr = mathAngleBetweenPoints2D(gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, gCurrentActor->x, gCurrentActor->z);
            break;
        case ENEMY_STAND:
            *targetYawPtr = *yawPtr;
            break;
    }
    yawDelta = mathAngleSignedDistance(*targetYawPtr, *yawPtr);
    if (!(flags & 0x100) && mode != ENEMY_DYING) {
        if (flags & 4) {
            turnRate = gBehaviourWorkState->turnRate;
        } else {
            turnRate = (gBehaviourWorkState->flags & 0x80)
                ? (gBehaviourWorkState->turnRate / 2)
                : (gBehaviourWorkState->turnRate /
                   (((0.1 < gCurrentActor->speedXZ / 30.0 ? gCurrentActor->speedXZ / 30.0 : 0.1) < 2.0)
                        ? (0.1 < gCurrentActor->speedXZ / 30.0 ? gCurrentActor->speedXZ / 30.0 : 0.1)
                        : 2.0));
        }
        *yawPtr = mathAngleEaseToward(*yawPtr, *targetYawPtr, turnRate);
        if ((gCurrentActor->contactFlags & 1) || (flags & 0x80) || (gCurrentActor->collisionFlags & 0x40)) {
            *moveYawPtr = mathAngleEaseToward(*moveYawPtr, *yawPtr, gBehaviourWorkState->moveYawRate);
        }
    }
    if (flags & 0x40) {
        gCurrentActor->pitch = (((yawDelta > -0x320 ? yawDelta : -0x320) < 0x320 ? (yawDelta > -0x320 ? yawDelta : -0x320) : 0x320) - gCurrentActor->pitch) * 0.1 + gCurrentActor->pitch;
    }
    if (flags & 4) {
        if (yawDelta != 0) {
            f32 rampSpeed = yawDelta * gBehaviourAnimState->turnAnimScale;
            f32 absRampSpeed = 0.0f < rampSpeed ? rampSpeed : -rampSpeed;

            scriptSetActorRampTarget(gCurrentActor, absRampSpeed > 1.0 ? 1.0 : absRampSpeed, 0.0f);
        }
    }
}

void behaviourUpdateShadowAlpha(void) {
    u8 shadowAlpha;
    u8 shadowWidth;
    u8 shadowDepth;
    const SpawnEntry *entry;
    ActorSub4 *sub;

    if (!(gCurrentActor->flags & 0x1000000) && (gCurrentActor->flags & 4)) {
        if (!(gBehaviourAnimState->flags & 0x100)) {
            shadowAlpha = (gCurrentActor->alpha * 0.7);
            sub = gCurrentActor->sub4;
            entry = &gSpawnEntryTable[gBehaviourAnimState->entryIndex];
            shadowWidth = (sub->scaleX * entry->shadowScaleX * gBehaviourAnimState->shadowScale);
            shadowDepth = (sub->scaleZ * entry->shadowScaleZ * gBehaviourAnimState->shadowScale);
            billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, shadowWidth, shadowDepth, 1, 0x12C, shadowAlpha, gCurrentActor->yaw, 1.0f);
        }
    }
}


extern EffectGridAsset gEffectSpriteFireBurst;
extern u16 gEnemyDefeatCount;

void behaviourCheckGroundImpactEffects(void) {
    if (gCurrentActor->collisionFlags & 2) {
        if (collisionGetHazardFloorContact() || collisionGetHazardFloorKind()) {
            if (collisionGetHazardFloorKind()) {
                effectCreateAtPosition(&gEffectSpriteFireBurst, gCurrentActor->sub4->scaleY * 6.66666666999999968, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
            }
            gCurrentActor->state = ENEMY_DEAD;
            gEnemyDefeatCount++;
        }
    }
}

void actorUpdateStationaryTimer(void) {
    if (!(gBehaviourWorkState->flags & 0x40)) {
        if (gCurrentActor->x == gCurrentActor->prevX && gCurrentActor->z == gCurrentActor->prevZ) {
            gBehaviourWorkState->stationaryFrames++;
            if (gBehaviourWorkState->stationaryFrames >= 0x1F) {
                gBehaviourWorkState->flags |= 0x40;
            }
        } else {
            gBehaviourWorkState->stationaryFrames = 0;
        }
    }
}


void actorSetPitchVelocity(s16 state, f32 targetX, f32 targetZ, f32 speed, u16 flags) {
    gCurrentActor->speedY = mathSinF(gCurrentActor->movePitch) * -speed;
    actorMoveWithinZone(state, targetX, targetZ, (flags & 0xFFFF) | 0x1080, 0.5 * gCurrentActor->eyeHeight);
}

void actorPitchEaseTowardPoint(s16 state, s16 pitchYOffset, f32 targetX, f32 targetY, f32 targetZ, u8 minDist, f32 easeRate, f32 speed, u16 flags) {
    gCurrentActor->roll = mathAngleEaseToward(gCurrentActor->roll, (mathCalculatePitchAngle(targetX, targetY, targetZ, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, minDist) * 2048.0 / 3.14159274101257324), easeRate);
    gCurrentActor->movePitch = mathAngleEaseToward(gCurrentActor->movePitch, (mathCalculatePitchAngle(targetX, pitchYOffset + targetY, targetZ, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, minDist) * 2048.0 / 3.14159274101257324), easeRate);
    actorSetPitchVelocity(state, targetX, targetZ, speed, flags);
}

void behaviourPickRandomTargetY(void) {
    s16 maxY;
    s32 rnd;
    s32 minY;

    if (gBehaviourExtraState->unkAWide != 0) {
        maxY = gBehaviourExtraState->y + gCurrentActor->eyeHeight + gBehaviourExtraState->unkAWide;
    } else {
        maxY = (s16)gCurrentActor->waterY - gCurrentActor->eyeHeight;
    }
    rnd = (randomNonNegative() >> 15) % 0x7FFF;
    minY = gBehaviourExtraState->y + gCurrentActor->eyeHeight;
    gBehaviourWorkState->targetY = rnd % (maxY - minY + 1) + minY;
}

u32 actorMoveWithinZone(u8 state, f32 centerX, f32 centerZ, u16 flags, f32 floorYOffset) {
    f32 area;
    s16 zoneYaw;
    s16 *yawPtr;
    f32 pad0;
    f32 pad1;
    u8 result;

    area = gCurrentActor->sub4->scaleY / 0.15;
    result = 0;
    yawPtr = &gBehaviourWorkState->targetYaw;
    gBehaviourWorkState->prevFlags = gBehaviourWorkState->flags;
    gBehaviourWorkState->flags &= 0xBD7F;
    if ((gCurrentActor->x - centerX) * (gCurrentActor->x - centerX) + (gCurrentActor->z - centerZ) * (gCurrentActor->z - centerZ) < 1600.0f * area) {
        gBehaviourWorkState->flags |= 0x80;
        if (mathAngleDistance(*yawPtr, gCurrentActor->yaw) >= 0x191) {
            gCurrentActor->speedXZ *= gBehaviourAnimState->nearTurnSpeedScale;
        }
    }
    actorUpdatePrevContactFlags(gCurrentActor);
    if (gCurrentActor->speedXZ != 0.0f || (flags & 4)) {
        actorTurnTowardTarget(state, centerX, centerZ, flags);
    }
    if (!(flags & 0x1001)) {
        actorApplyGravity();
    }
    if (!(gBehaviourAnimState->flags & 0x200)) {
        collisionSetQueryMode(2);
    }
    if (gBehaviourZone->floorQueryMode == 1 && (state != ENEMY_DYING || !(gBehaviourAnimState->flags & 0x10))) {
        collisionSetQueryMode(1);
    }
    if (flags & 0x4000) {
        gCurrentActor->hasArcBounds = 0;
    }
    if (state != ENEMY_DYING && !(gBehaviourWorkState->flags & 2)) {
        actorStepPhysics(gCurrentActor, gCurrentActor->moveYaw, gCurrentActor->yaw);
    }
    if (flags & 2) {
        if (!(flags & 1)) {
            actorApplyVelocityCustom(gCurrentActor, 0, gCurrentActor->speedY);
        }
        actorUpdateFloorContactAndTilt(gCurrentActor, floorYOffset);
        if (!(flags & 0x2000)) {
            behaviourCheckGroundImpactEffects();
        }
        if (!(flags & 0x10)) {
            behaviourUpdateShadowAlpha();
        }
        return 0;
    }
    if (!(flags & 0x20)) {
        actorApproachTargetSpeed(flags);
    }
    if (flags & 0x800) {
        actorApplyVelocityCustom(gCurrentActor, 0, gCurrentActor->speedY);
    } else if (flags & 1) {
        actorApplyVelocityCustom(gCurrentActor, gCurrentActor->speedXZ, 0);
    } else {
        actorApplyVelocity(gCurrentActor);
    }
    if (!(flags & 8)) {
        actorUpdateFloorContactAndTilt(gCurrentActor, floorYOffset);
    } else if (gBehaviourZone->floorQueryMode != 1 && (flags & 0x10)) {
        collisionCheckActorFloor(gCurrentActor, gCurrentActor->x, gCurrentActor->prevY, gCurrentActor->z, &gCurrentActor->floorY);
    }
    if (!(flags & 0x2000)) {
        behaviourCheckGroundImpactEffects();
    }
    if (!(flags & 0x10)) {
        behaviourUpdateShadowAlpha();
    }
    gCurrentActor->hasArcBounds = 0;
    gCurrentActor->collisionHit = 0;
    if ((gBehaviourAnimState->flags & 0x20) || (gCurrentActor->collisionFlags & 0x40)) {
        return 0;
    }
    if (state == ENEMY_DYING && (gBehaviourAnimState->flags & 0x10)) {
        if (polygonContainsPoint2D(gCurrentActor->x, gCurrentActor->z, gBehaviourZone) == 0) {
            gCurrentActor->speedXZ = ((gCurrentActor->speedXZ >= 0.0f) ? 1 : -1) * 30;
        } else {
            gBehaviourWorkState->flags |= 0x4000;
        }
        return 0;
    }
    if (polygonContainsPoint2D(gCurrentActor->x, gCurrentActor->z, gBehaviourZone) != 0) {
        gBehaviourWorkState->flags |= 0x4000;
        if (zoneCheckActorInside(gCurrentActor, gCurrentActor->prevX, gCurrentActor->prevZ, gBehaviourZone, &zoneYaw) == 0) {
            if (polygonContainsPoint2D(mathSinF(gCurrentActor->moveYaw) * gCurrentActor->speedXZ + gCurrentActor->x, mathCosF(gCurrentActor->moveYaw) * gCurrentActor->speedXZ + gCurrentActor->z, gBehaviourZone) == 0) {
                if (gBehaviourWorkState->wanderTimer-- == 0) {
                    *yawPtr += 0x800;
                    *yawPtr &= 0xFFF;
                    gBehaviourWorkState->wanderTimer = gBehaviourWorkState->wanderInterval * 4;
                }
            }
        } else if (state == ENEMY_DYING || state == ENEMY_STAND) {
            gCurrentActor->speedXZ = 0.0f;
            gCurrentActor->x = gBehaviourWorkState->lastValidX;
            gCurrentActor->z = gBehaviourWorkState->lastValidZ;
            return 0;
        }
        gBehaviourWorkState->lastValidX = gCurrentActor->x;
        gBehaviourWorkState->lastValidZ = gCurrentActor->z;
    } else {
        result = 1;
        gBehaviourWorkState->flags |= 0x200;
        gCurrentActor->x = gBehaviourWorkState->lastValidX;
        gCurrentActor->z = gBehaviourWorkState->lastValidZ;
        if (gBehaviourWorkState->wanderTimer-- == 0) {
            *yawPtr += 0x800;
            *yawPtr &= 0xFFF;
            gBehaviourWorkState->wanderTimer = gBehaviourWorkState->wanderInterval * 6;
        }
    }
    return result;
}

void actorSetTargetSpeed(Actor *actor, s32 speed) {
    BehaviourWorkState *workState = actor->customState;
    workState->targetSpeed = speed;
}


void actorUpdateAnimSpeedFromSpeed(u16 flags) {
    f32 t;

    t = (gCurrentActor->speedXZ * gBehaviourAnimState->animSpeedScale > 3.0) ? 3.0 : gCurrentActor->speedXZ * gBehaviourAnimState->animSpeedScale;
    if (gCurrentActor->contactFlags & 4) {
        t *= 0.5;
    }
    if (!(gBehaviourAnimState->minAnimSpeed < t)) {
        t = gBehaviourAnimState->minAnimSpeed;
    }
    if (!((flags & 0x400) && t < 1.0)) {
        if (!(flags & 0x200) && t != gCurrentActor->sub4->speed) {
            scriptSetActorRampTarget(gCurrentActor, t, 0.0f);
        }
    }
}


void actorApproachTargetSpeed(u16 flags) {
    s32 spd;
    f32 tgt;

    spd = gBehaviourWorkState->targetSpeed;
    if (gCurrentActor->speedXZ < -60.0f) {
        if ((gCurrentActor->contactFlags & 1) && (gFrameCounter % 5) == 0) {
            behaviourSpawnDropParticle();
        }
    }
    tgt = spd;
    if (tgt != gCurrentActor->speedXZ) {
        if (gCurrentActor->speedXZ < tgt) {
            gCurrentActor->speedXZ = (tgt < gCurrentActor->speedXZ + gBehaviourWorkState->acceleration) ? tgt : gCurrentActor->speedXZ + gBehaviourWorkState->acceleration;
        } else if (tgt < gCurrentActor->speedXZ) {
            gCurrentActor->speedXZ = (gCurrentActor->speedXZ - gBehaviourWorkState->acceleration < tgt) ? tgt : gCurrentActor->speedXZ - gBehaviourWorkState->acceleration;
        }
    }
    actorUpdateAnimSpeedFromSpeed(flags);
}

void actorSetBehaviourState(u8 state, s16 speed, s32 scriptId) {
    gCurrentActor->state = state;
    gCurrentActor->subState = 0;
    if (scriptId != gCurrentActor->sub4->animId) {
        actorScriptStart(gCurrentActor, scriptId);
    }
    actorSetTargetSpeed(gCurrentActor, speed);
}

void actorAddPulsingLight(void) {
    u32 phase;
    f32 x;
    f32 base;

    mathSinF((((gFrameCounter % 0xFFF) * 4) % 0xFFF));
    mathCosF((((gFrameCounter % 0xFFF) * 4) % 0xFFF));
    phase = (gFrameCounter * 4) % 150;
    base = 100.0f;
    if (phase > 75) {
        x = (phase - 75) + base;
    } else {
        x = base + 50.0 - phase;
    }
    lightAdd(gCurrentActor->x, gCurrentActor->y + 10.0f, gCurrentActor->z, 0.0f, 0.0f, 0.0f, x, LIGHT_POINT, 0xFF, 0xFF, 0xFF);
}

void behaviourSetAnimIds(s16 anim0, s16 anim1, s16 anim2) {
    gBehaviourAnimState->animId0 = anim0;
    gBehaviourAnimState->animId1 = anim1;
    gBehaviourAnimState->animId2 = anim2;
}

extern EffectGridAsset gEffectSpriteSparklePurple;

void behaviourUpdateContactAndState(s32 scriptId) {
    actorUpdatePrevContactFlags(gCurrentActor);
    switch (gCurrentActor->state) {
        case ENEMY_WANDER_RANDOM_SPEED:
            gBehaviourAnimState->flags |= 0x2040;
            gBehaviourAnimState->flags &= 0xFFF7;
            gBehaviourWorkState->wanderTimer = 0x64;
            gCurrentActor->state = ENEMY_WANDER;
            gCurrentActor->subState = 0;
            gCurrentActor->speedXZ = (randomNonNegative() >> 15) % 50 + 60;
            break;
        case ENEMY_FOLLOW_PATH:
            switch (gCurrentActor->subState) {
                case PATH_STEP_START:
                    gCurrentActor->pathHandle = pathPlaybackStart(gCurrentActor, gBehaviourExtraState->yaw, 0, 0.0f, 0.0f, 0.0f, 0);
                    pathPlaybackSetSpeed(gCurrentActor->pathHandle, gBehaviourExtraState->targetSpeed * 0.1);
                    pathPlaybackSetLooping(gCurrentActor->pathHandle, 1);
                    pathPlaybackSetLoopLimit(gCurrentActor->pathHandle, -1);
                    pathPlaybackSetActive(gCurrentActor->pathHandle, 1);
                    gCurrentActor->subState++;
                case PATH_STEP_FOLLOW:
                    pathPlaybackAdvance(gCurrentActor->pathHandle);
                    pathPlaybackGetPosition(gCurrentActor->pathHandle, &gCurrentActor->x, &gCurrentActor->y, &gCurrentActor->z);
                    if (gBehaviourAnimState->animSpeedScale != 0.0f) {
                        gCurrentActor->speedXZ = sqrtf((gCurrentActor->x - gCurrentActor->prevX) * (gCurrentActor->x - gCurrentActor->prevX) + (gCurrentActor->y - gCurrentActor->prevY) * (gCurrentActor->y - gCurrentActor->prevY) + (gCurrentActor->z - gCurrentActor->prevZ) * (gCurrentActor->z - gCurrentActor->prevZ)) * 40.0f;
                        actorUpdateAnimSpeedFromSpeed(0);
                        actorAlignToMotion(6.0f);
                    } else {
                        actorAlignToMotion(0.0f);
                    }
                    break;
            }
            break;
        case ENEMY_PERCH:
            switch (gCurrentActor->subState) {
                case PERCH_STEP_FIND:
                    if (zoneFindBestReachablePoint(2, gCurrentActor, gBehaviourZone, &gBehaviourWorkState->targetX, &gBehaviourWorkState->targetY, &gBehaviourWorkState->targetZ) == 0) {
                        gCurrentActor->state = gBehaviourExtraState->actorState;
                        gCurrentActor->subState = 0;
                        break;
                    }
                    gCurrentActor->subState = PERCH_STEP_FLY;
                case PERCH_STEP_FLY:
                    actorPitchEaseTowardPoint(ENEMY_PATROL_LOOP, 0, gBehaviourWorkState->targetX, gBehaviourWorkState->targetY, gBehaviourWorkState->targetZ, 0x1E, 3.3f, 100.0f, 0x2240);
                    if ((gCurrentActor->z - gBehaviourWorkState->targetZ) * (gCurrentActor->z - gBehaviourWorkState->targetZ) + ((gCurrentActor->x - gBehaviourWorkState->targetX) * (gCurrentActor->x - gBehaviourWorkState->targetX) + (gCurrentActor->y - gBehaviourWorkState->targetY) * (gCurrentActor->y - gBehaviourWorkState->targetY)) < 225.0f) {
                        actorScriptStart(gCurrentActor, gBehaviourAnimState->animId0);
                        gCurrentActor->subState = PERCH_STEP_REST;
                    }
                    break;
                case PERCH_STEP_REST:
                    if ((randomNonNegative() >> 15) % 1000 >= 996) {
                        actorScriptStart(gCurrentActor, gBehaviourAnimState->animId2);
                        gCurrentActor->subState = PERCH_STEP_TAKE_OFF;
                    }
                    break;
                case PERCH_STEP_END:
                    actorSetDefaultState(gBehaviourAnimState->animId1);
                    break;
            }
            break;
        case ENEMY_SQUASHED:
            scriptSetActorRampTarget(gCurrentActor, 0.0f, 0.0f);
            switch (gCurrentActor->subState) {
                case SQUASH_STEP_FLATTEN:
                    actorMoveWithinZone(ENEMY_STAND, 0.0f, 0.0f, 0x202, 0.0f);
                    gCurrentActor->sub4->scaleY *= 0.7;
                    gCurrentActor->sub4->scaleX *= 1.07;
                    gCurrentActor->sub4->scaleZ *= 1.07;
                    if (gCurrentActor->sub4->scaleY < 0.01) {
                        gCurrentActor->subState = SQUASH_STEP_FADE;
                    }
                    break;
                case SQUASH_STEP_FADE:
                    behaviourFadeOutWithinZone(0xA);
                    break;
                case SQUASH_STEP_GONE:
                    gCurrentActor->state = ENEMY_DEAD;
                    gEnemyDefeatCount++;
                    break;
            }
            break;
        case ENEMY_STAND:
            actorMoveWithinZone(ENEMY_STAND, 0.0f, 0.0f, 0x202, 0.0f);
            if (gCurrentActor->subState == 0) {
                actorSetTargetSpeed(gCurrentActor, 0);
                actorScriptStart(gCurrentActor, gBehaviourAnimState->animId0);
                gCurrentActor->subState = 1;
            }
            actorTrackBoneTowardTarget(HEAD_TRACK_PLAYER);
            break;
        case ENEMY_WAYPOINT_PAUSE:
            actorMoveWithinZone(ENEMY_STAND, 0.0f, 0.0f, 0x202, 0.0f);
            if (gBehaviourWorkState->timer % 15 == 0) {
                gBehaviourWorkState->wanderAngle = (randomNonNegative() >> 15) % 180;
            }
            actorTrackBoneTowardTarget(HEAD_TRACK_LOOK_AROUND);
            switch (gCurrentActor->subState) {
                case PAUSE_STEP_START:
                    actorSetTargetSpeed(gCurrentActor, 0);
                    actorScriptStart(gCurrentActor, gBehaviourAnimState->animId0);
                    gCurrentActor->subState = PAUSE_STEP_WAIT;
                    break;
                case PAUSE_STEP_WAIT:
                    if (gBehaviourWorkState->timer != 0) {
                        gBehaviourWorkState->timer--;
                    } else {
                        actorSetDefaultState(gBehaviourAnimState->animId1);
                    }
                    break;
            }
            break;
        case ENEMY_LEAP_IN:
            if ((gCurrentActor->contactFlags & 1) || gCurrentActor->hasArcBounds != 0) {
                actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->chaseSpeed);
                gCurrentActor->speedXZ = gBehaviourWorkState->targetSpeed;
                gBehaviourWorkState->flags &= 0xFFFD;
                gCurrentActor->state = ENEMY_CHASE;
                gCurrentActor->subState = 0;
                actorScriptStart(gCurrentActor, gBehaviourAnimState->animId2);
            } else {
                gCurrentActor->yaw += gCurrentActor->speedXZ * 2;
                actorMoveWithinZone(ENEMY_LEAP_IN, 0.0f, 0.0f, (gBehaviourWorkState->flags & 2) ? 0x1020 : 0x20, 0.0f);
            }
            break;
        case ENEMY_DISENGAGE:
            if (gCurrentActor->subState == 0) {
                if (gActorGlobalState.damaged == 0) {
                    scriptSetActorRampTarget(gCurrentActor, 0.0f, 8.0f);
                    actorSetTargetSpeed(gCurrentActor, 0);
                }
                gCurrentActor->subState++;
            } else if (gGameMode == GAME_MODE_PLAY && gBehaviourTargetActor->state != 0x42) {
                gCurrentActor->interactionType = 1;
                gCurrentActor->collisionMode = 0x24;
                gCurrentActor->state = gBehaviourExtraState->actorState;
                gCurrentActor->subState = 0;
                actorScriptStart(gCurrentActor, gBehaviourAnimState->animId1);
                scriptSetActorRampTarget(gCurrentActor, 1.0f, 0.0f);
                actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed);
            }
            break;
        case ENEMY_SPIN_RISE:
            if (gCurrentActor->subState == 0) {
                gCurrentActor->subState++;
            } else {
                gCurrentActor->yaw += 0x64;
                if (gFrameCounter & 1) {
                    gCurrentActor->y += 1.0f;
                }
                if (gPrimaryPlayerActor->state != 0x67) {
                    actorQueueDelayedCallback(gCurrentActor, 0, ACTOR_CB_DAMAGE_REACTION, 0, 0, 0, 1);
                }
            }
            break;
        case ENEMY_EMERGE:
            switch (gCurrentActor->subState) {
                case EMERGE_STEP_SINK:
                    gCurrentActor->flags &= ~0x28000;
                    gCurrentActor->callbackMask &= ~0x8000;
                    gCurrentActor->alpha = 0;
                    gBehaviourWorkState->emergeTimer = 0x5A;
                    gBehaviourWorkState->emergeDepth = gCurrentActor->sub4->scaleY * gCurrentActor->collision->scaledRadius;
                    gCurrentActor->y -= gBehaviourWorkState->emergeDepth;
                    gCurrentActor->soundTimer = 0;
                    gCurrentActor->subState++;
                    break;
                case EMERGE_STEP_RISE:
                    effectSetCallback(effectSinkBySpeedUpdate);
                    effectSetDepth(1);
                    effectSetSpeed(-40 - (randomNonNegative() >> 15) % 10000 % 120);
                    effectCreateAtPosition(&gEffectSpriteSparklePurple, 0.5f, (randomNonNegative() >> 15) % 20 + gBehaviourExtraState->x - 10, gBehaviourExtraState->y, (randomNonNegative() >> 15) % 20 + gBehaviourExtraState->z - 10);
                    if (gBehaviourWorkState->emergeTimer != 0) {
                        f32 t;

                        gBehaviourWorkState->emergeTimer--;
                        t = gBehaviourWorkState->emergeTimer / 90.0f;
                        gCurrentActor->y = gBehaviourExtraState->y + (gBehaviourExtraState->y - gBehaviourWorkState->emergeDepth - gBehaviourExtraState->y) * t;
                        if (gCurrentActor->soundSlots[0] == -1) {
                            gCurrentActor->soundSlots[0] = sfxSlotAllocateActor(gCurrentActor, 0x131, 0, 0, 0xFF, 1.0f, 0);
                        }
                        gCurrentActor->soundVolume = gBehaviourExtraState->y - gCurrentActor->y;
                        gCurrentActor->soundTimer++;
                        gCurrentActor->yaw += (gBehaviourExtraState->y - gCurrentActor->y) * 60.0f;
                        gCurrentActor->alpha = -255.0f * t + 255.0f;
                    } else {
                        sfxStopSlotSound(gCurrentActor, 0);
                        gCurrentActor->state = gBehaviourExtraState->actorState;
                        gCurrentActor->subState = 0;
                        gCurrentActor->flags |= 0x28000;
                        gCurrentActor->callbackMask |= 0x8000;
                        gCurrentActor->alpha = 0xFF;
                        gCurrentActor->y = gBehaviourExtraState->y;
                    }
                    break;
            }
            break;
        case ENEMY_HOLD_ENTER:
            actorSetBehaviourState(ENEMY_HOLD, 0, scriptId);
            break;
        case ENEMY_WANDER_RESUME:
            actorSetBehaviourState(ENEMY_WANDER, gBehaviourExtraState->targetSpeed, scriptId);
            break;
        case ENEMY_HOLD:
            actorTrackBoneTowardTarget(HEAD_TRACK_PLAYER);
            break;
    }
}

extern u8 gPlayerCount;

u8 behaviourCheckTargetCollisionMode(u8 checkMode, u8 *outTarget) {
    PlayerState *playerState = gBehaviourTargetActor->customState;
    u8 nextState;
    u8 defaultState;

    *outTarget = 1;
    if (gCurrentActor->collisionFlags & 2) {
        if (gCurrentActor->state != ENEMY_ATTACHED &&
            ((gBehaviourTargetActor->actorType == ACTOR_PLAYER_CHUNKY && gPlayerSlots->sizeMode == PLAYER_SIZE_LARGE && gPlayerCount == 1) ||
             ((gBehaviourTargetActor->collisionFlags & 1) && (playerState->stateFlags & 0x10)))) {
            nextState = ENEMY_FLEE_TO_POINT;
        } else if (gBehaviourWorkState->engageState == ENEMY_FLEE_TO_POINT && checkMode != 0 && !(gBehaviourWorkState->flags & 0x200) && gBehaviourWorkState->searchTimer == 0) {
            gBehaviourWorkState->searchTimer = 0x10;
            if (zoneFindBestReachablePoint(0x81, gCurrentActor, gBehaviourZone, &gBehaviourWorkState->targetX, &gBehaviourWorkState->targetY, &gBehaviourWorkState->targetZ) == 0) {
                nextState = ENEMY_FLEE;
            } else {
                nextState = ENEMY_FLEE_TO_POINT;
            }
        } else {
            if (gBehaviourWorkState->searchTimer != 0) {
                gBehaviourWorkState->searchTimer--;
            }
            if ((gBehaviourTargetActor->collisionFlags & 1) && playerState->surfaceTimer != 0 && !(gGlobalOverlayFlags & 0x100000)) {
                nextState = ENEMY_WANDER;
                *outTarget = 0;
            } else if (gBehaviourWorkState->flags & 0x400) {
                nextState = gBehaviourWorkState->engageState;
            } else {
                defaultState = gBehaviourExtraState->actorState;
                if (defaultState == ENEMY_FLEE_TO_POINT) {
                    nextState = ENEMY_WANDER;
                } else {
                    nextState = defaultState;
                }
            }
        }
    } else {
        nextState = gBehaviourExtraState->actorState;
    }
    if (nextState == ENEMY_WANDER_RANDOM_SPEED) {
        nextState = ENEMY_WANDER;
    }
    return nextState;
}


void behaviourSetChaseState(u8 state, u8 speed, s32 scriptId) {
    if (state == ENEMY_FLEE_TO_POINT) {
        if (zoneFindBestReachablePoint(1, gCurrentActor, gBehaviourZone, &gBehaviourWorkState->targetX, &gBehaviourWorkState->targetY, &gBehaviourWorkState->targetZ) == 0) {
            state = ENEMY_FLEE;
            actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->chaseSpeed);
        }
    }
    gBehaviourWorkState->chaseState = state;
    actorSetBehaviourState(state, speed, scriptId);
}

typedef struct TwoComponentActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ s16 *secondComponent; // second component pointer
} TwoComponentActor;

#define CURRENT_TWO_COMPONENT_ACTOR ((TwoComponentActor *)gCurrentActor)

void enemyAggroStateUpdate(s32 aggroDist, s32 returnScriptId, s32 chaseScriptId) {
    PlayerState *playerState;
    s32 dist;
    u8 pad0;
    u8 type;
    u8 hasTarget;
    s16 ang;
    u32 ret;
    s32 near;
    Actor *me;
    s16 *range;

    playerState = gBehaviourTargetActor->customState;
    me = gCurrentActor;
    dist = (SQ(me->x - gBehaviourTargetActor->x) + SQ(me->y - gBehaviourTargetActor->y) + SQ(me->z - gBehaviourTargetActor->z));
    near = dist < aggroDist;
    if (near == 0) {
        near = (gBehaviourAnimState->flags & 4) != 0;
    }
    if (gBehaviourWorkState->targetYaw < me->moveYaw) {
        ang = me->moveYaw - gBehaviourWorkState->targetYaw;
    } else {
        ang = gBehaviourWorkState->targetYaw - me->moveYaw;
    }
    if ((zoneCanReachPoint(me, gBehaviourTargetActor->x, gBehaviourTargetActor->y, gBehaviourTargetActor->z, gBehaviourZone) != 0) && !(gBehaviourAnimState->flags & 0x2000) && !(playerState->stateFlags & 0x8000)) {
        gBehaviourWorkState->flags |= 0x400;
    } else {
        gBehaviourWorkState->flags &= 0xFBFF;
    }
    ret = behaviourCheckTargetCollisionMode(dist < 0x1388, &hasTarget);
    type = ret;
    if (ang != 0) {} // FAKE: class-2 dead use of ang reorders colouring (Q0589)
    switch (gCurrentActor->state) {
        case ENEMY_WANDER:
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
            if (gCurrentActor->sub4->animId == gBehaviourAnimState->animId0) {
                actorScriptStart(gCurrentActor, gBehaviourAnimState->animId1);
            }
            if (gBehaviourWorkState->targetSpeed != gBehaviourExtraState->targetSpeed) {
                actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed);
            }
        case ENEMY_LURK:
        case ENEMY_IDLE_ANIM:
        case ENEMY_WAYPOINT_PAUSE:
            if ((near & 0xFF) && (gCurrentActor->flags & 0x100) && (hasTarget != 0) && (gBehaviourWorkState->flags & 0x400)) { // ORIG: target masks near (word slot 64(sp)) with andi t9,t4,0xff at 0x305c/0x3080 before this test; plain near drops all four andi (157 lines)
                if (gBehaviourWorkState->flags & 0x800) {
                    if (behaviourIsTargetWithinAngle(0x2710) != 0) {
                        actorSetBehaviourState(type, gBehaviourExtraState->chaseSpeed, chaseScriptId);
                        return;
                    }
                }
                if (!(gBehaviourWorkState->flags & 0x800)) {
                    actorSetBehaviourState(type, gBehaviourExtraState->chaseSpeed, chaseScriptId);
                    return;
                }
            }
            break;
        case ENEMY_APPROACH:
            range = CURRENT_TWO_COMPONENT_ACTOR->secondComponent;
            if (dist < *range) {
                actorSetBehaviourState(ENEMY_IN_RANGE, 0, returnScriptId);
                return;
            }
        case ENEMY_CHASE:
            if ((ret ^ 0) != gBehaviourWorkState->chaseState && (hasTarget == 0 || (s32)ret >= 7)) { // FAKE: the uxor makes ret an op, so the chaseState load is the first beq operand (beq t5,v0 at 0x3170); u32 ret + (s32) keeps the call result in v0 for the signed slti at 0x317c (Q1524)
                behaviourSetChaseState(type, gBehaviourExtraState->chaseSpeed, chaseScriptId);
                return;
            }
            if (near & 0xFF) { // ORIG: andi t7,t4,0xff at 0x3168
                if (!(gBehaviourWorkState->flags & 0x400)) {
                    actorSetBehaviourState(ENEMY_SEARCH, (gBehaviourExtraState->targetSpeed * 0.667), returnScriptId);
                    gBehaviourWorkState->searchTimer = 0x3C;
                    gBehaviourWorkState->targetX = gBehaviourTargetActor->prevX;
                    gBehaviourWorkState->targetY = gBehaviourTargetActor->prevY;
                    gBehaviourWorkState->targetZ = gBehaviourTargetActor->prevZ;
                    return;
                }
                if (gBehaviourWorkState->targetSpeed < gBehaviourExtraState->chaseSpeed) {
                    actorSetBehaviourState(type, gBehaviourExtraState->chaseSpeed, chaseScriptId);
                    return;
                }
            } else {
                actorSetBehaviourState(gBehaviourExtraState->actorState, gBehaviourExtraState->targetSpeed, returnScriptId);
                return;
            }
            break;
        case ENEMY_CHARGE:
            if ((!(near & 0xFF) || !(gBehaviourWorkState->flags & 0x400)) && (gCurrentActor->contactFlags & 1)) { // ORIG: andi t7,t4,0xff at 0x32d8
                actorSetBehaviourState(gBehaviourExtraState->actorState, gBehaviourExtraState->targetSpeed, returnScriptId);
                return;
            }
            break;
        case ENEMY_FLEE_TO_POINT:
            if ((SQ(gCurrentActor->z - gBehaviourWorkState->targetZ) + SQ(gCurrentActor->x - gBehaviourWorkState->targetX)) < 400.0f) {
                if (!(gBehaviourWorkState->flags & 0x80)) {
                    actorSetDefaultState(gBehaviourAnimState->animId1);
                } else {
                    behaviourSetChaseState(ENEMY_FLEE_TO_POINT, gBehaviourExtraState->chaseSpeed, chaseScriptId);
                }
            }
        case ENEMY_FLEE:
            if (type != gBehaviourWorkState->chaseState) {
                behaviourSetChaseState(type, gBehaviourExtraState->chaseSpeed, chaseScriptId);
            }
            if (near & 0xFF) { // ORIG: andi t7,t4,0xff at 0x33f4/0x341c
                if (!(gBehaviourWorkState->flags & 0x400)) {
                    actorSetBehaviourState(gBehaviourExtraState->actorState, gBehaviourExtraState->targetSpeed, returnScriptId);
                    return;
                }
            } else {
                actorSetBehaviourState(gBehaviourExtraState->actorState, gBehaviourExtraState->targetSpeed, returnScriptId);
                return;
            }
            break;
        case ENEMY_SEARCH:
            if (gBehaviourWorkState->flags & 0x400) {
                actorSetBehaviourState(type, gBehaviourExtraState->chaseSpeed, chaseScriptId);
                return;
            }
            near = (gBehaviourWorkState->searchTimer-- == 0); // FAKE: reuses near (t4) for the 0x35 countdown flag: the extra def/use lifts near's adjsave to 0.615 (= type's), so it is coloured before type, t4 whole; its own local leaves near uncoloured, reloaded from 64(sp) at each test (185-221)
            if (near) {
                actorSetBehaviourState(gBehaviourExtraState->actorState, gBehaviourExtraState->targetSpeed, returnScriptId);
            }
            break;
    }
}

void patrolGetNextWaypointPos(s16 *outX, s16 *outY, s16 *outZ) {
    s32 nextIdx;
    u8 idx;
    s32 key;
    u8 curIdx;

    curIdx = gBehaviourWorkState->waypointIndex & 0x7F;
    nextIdx = curIdx + 1;
    idx = (nextIdx < gBehaviourExtraState->pathCount) ? nextIdx : 0;
    key = gBehaviourAnimState->path[idx][0];
    *outX = gBehaviourZone->entries[key].x;
    *outY = gBehaviourZone->entries[key].y;
    *outZ = gBehaviourZone->entries[key].z;
}

s32 patrolGetTargetAngle(void) {
    u8 idx;
    u8 key;
    s16 x;
    s16 y;
    s16 z;

    idx = gBehaviourWorkState->waypointIndex & 0x7F;
    key = gBehaviourAnimState->path[idx][0];
    patrolGetNextWaypointPos(&x, &y, &z);
    return mathAngleBetweenPoints2D(x, z, gBehaviourZone->entries[key].x, gBehaviourZone->entries[key].z);
}

u8 patrolPathStep(u8 state, u8 flags) {
    u8 dir;
    u8 pad;
    u8 key;
    u8 type;
    s16 x;
    s16 y;
    s16 z;
    u8 moved;
    u8 next;
    u8 idx;
    u8 nextKey;
    s16 angle;
    s32 faceKey;

    dir = gBehaviourWorkState->waypointIndex & 0x80;
    idx = gBehaviourWorkState->waypointIndex & 0x7F;
    key = gBehaviourAnimState->path[idx][0];
    type = gBehaviourAnimState->path[idx][1];
    x = gBehaviourZone->entries[key].x;
    y = gBehaviourZone->entries[key].y;
    z = gBehaviourZone->entries[key].z;
    moved = ((gCurrentActor->x - x) * (gCurrentActor->x - x)) + ((gCurrentActor->z - z) * (gCurrentActor->z - z)) <
            (gBehaviourZone->entries[key].radius * gBehaviourZone->entries[key].radius);
    if ((flags & 1) && gCurrentActor->x == gCurrentActor->prevX && gCurrentActor->z == gCurrentActor->prevZ) {
        gBehaviourWorkState->stuckFrames++;
        if (gBehaviourWorkState->stuckFrames++ > 0x10) {
            moved = 1;
            gBehaviourWorkState->stuckFrames = 0;
        }
    } else {
        gBehaviourWorkState->stuckFrames = 0;
    }
    switch (state) {
        case 0x49:
            next = (idx + 1 < gBehaviourExtraState->pathCount) ? idx + 1 : 0;
            faceKey = gBehaviourAnimState->path[next][0];
            angle = mathAngleBetweenPoints2D(gBehaviourZone->entries[faceKey].x, gBehaviourZone->entries[faceKey].z, x, z);
            gCurrentActor->moveYaw = angle;
            gCurrentActor->yaw = angle;
        case 0x42:
        case 0x5B:
            gBehaviourWorkState->targetX = x;
            gBehaviourWorkState->targetY = y;
            gBehaviourWorkState->targetZ = z;
            break;
        case ENEMY_PATROL_LOOP:
        case ENEMY_SWOOP:
        case 0x60:
            if (moved) {
                if (type == WAYPOINT_JUMP) {
                    gBehaviourWorkState->waypointIndex = gBehaviourZone->entries[key].height;
                } else if (idx + 1 < gBehaviourExtraState->pathCount) {
                    gBehaviourWorkState->waypointIndex = idx + 1;
                } else {
                    gBehaviourWorkState->waypointIndex = 0;
                }
            } else {
                gBehaviourWorkState->targetX = x;
                gBehaviourWorkState->targetY = y;
                gBehaviourWorkState->targetZ = z;
            }
            break;
        case ENEMY_PATROL_PINGPONG:
            if (moved) {
                if (dir) {
                    if (idx > 0) {
                        idx--;
                    } else {
                        idx++;
                        dir = 0;
                    }
                } else if (idx < gBehaviourExtraState->pathCount - 1) {
                    idx++;
                } else {
                    idx--;
                    dir = 0x80;
                }
                gBehaviourWorkState->waypointIndex = dir | idx;
            } else {
                gBehaviourWorkState->targetX = x;
                gBehaviourWorkState->targetY = y;
                gBehaviourWorkState->targetZ = z;
            }
            break;
    }
    idx = gBehaviourWorkState->waypointIndex & 0x7F;
    if (moved) {
        gBehaviourWorkState->flags |= 4;
        switch (type) {
            case WAYPOINT_TELEPORT:
                nextKey = gBehaviourAnimState->path[idx][0];
                angle = patrolGetTargetAngle();
                gCurrentActor->moveYaw = angle;
                gCurrentActor->yaw = angle;
                gCurrentActor->x = gBehaviourZone->entries[nextKey].x;
                gCurrentActor->y = gBehaviourZone->entries[nextKey].y;
                gCurrentActor->z = gBehaviourZone->entries[nextKey].z;
                break;
            case WAYPOINT_SWOOP:
                gCurrentActor->state = ENEMY_SWOOP;
                gCurrentActor->subState = 0;
                break;
            case WAYPOINT_PAUSE:
                gCurrentActor->state = ENEMY_WAYPOINT_PAUSE;
                gCurrentActor->subState = 0;
                gBehaviourWorkState->timer = gBehaviourZone->entries[key].height;
                break;
            case WAYPOINT_SET_SPEED:
                actorSetTargetSpeed(gCurrentActor, gBehaviourZone->entries[key].height);
                break;
            case WAYPOINT_DESPAWN:
                gCurrentActor->state = ENEMY_DESPAWN;
                moved = 0;
                break;
            case 8:
                gCurrentActor->state = 0x13;
                gCurrentActor->subState = 0;
                break;
            case WAYPOINT_KILL:
                if (gCurrentActor->actorType == ACTOR_EXPLODING_CHASER) {
                    gCurrentActor->state = ENEMY_DYING;
                    gCurrentActor->subState = 0;
                }
                gEnemyDefeatCount++;
                gCurrentActor->state = ENEMY_DEAD;
                break;
        }
    } else {
        gBehaviourWorkState->flags &= 0xFFFB;
    }
    return moved;
}

void func_8002D7E8(s16);

void behaviourCalculateDamageForce(Actor *attacker, s32 scriptId) {
    f64 pad;
    f64 f;
    s32 mask;
    f64 raw;
    f32 rounded;
    f32 x;
    f32 cur;

    mask = 0xFFFF7FFF;
    if (attacker != NULL) {
        raw = (gCurrentActor->health - 1) * -0.6;
        f = (2.0 < raw) ? 2.0 : raw;
        gCurrentActor->moveYaw = (attacker->moveYaw + 0x800) & 0xFFF;
        if (attacker == gBehaviourTargetActor) {
            if (mathAngleDistance(attacker->moveYaw, attacker->yaw) > 0x400) {
                gCurrentActor->moveYaw += 0x800;
            }
        }
        actorSetBehaviourState(ENEMY_DYING, 0, scriptId);
        rounded = (f + 0.5);
        cur = attacker->speedXZ;
        x = 66.0f * rounded;
        gCurrentActor->speedXZ = -(((x < attacker->speedXZ ? attacker->speedXZ : x) < 150.0f) ? (x < attacker->speedXZ ? attacker->speedXZ : x) : 150.0f);
        if (attacker->sub4 != NULL) {
            gCurrentActor->speedXZ = gCurrentActor->speedXZ * (attacker->sub4->scaleY / 0.15);
        }
    } else {
        actorSetBehaviourState(ENEMY_DYING, 0, scriptId);
        gCurrentActor->speedXZ = -60.0f;
    }
    gCurrentActor->callbackMask &= mask;
    gCurrentActor->flags &= 0xFFFF7FFF;
    if (attacker == NULL || attacker == gBehaviourTargetActor || attacker->actorType == 0x2B) {
        behaviourSpawnPuffParticle();
    }
    gEnemyDefeatCount++;
    if (gCurrentMap == MAP_RAMBI_BONUS) {
        func_8002D7E8(gCurrentActor->actorType);
    }
}

void behaviourSetFloorAndState40(void) {
    gCurrentActor->collisionMode = 1;
    gCurrentActor->state = ENEMY_DEAD;
    gEnemyDefeatCount++;
}

extern EffectGridAsset gEffectSpriteImpactFlash;

void behaviourSpawnPuffParticle(void) {
    effectCreateAtPosition(&gEffectSpriteImpactFlash, 0.55f, gCurrentActor->x, gCurrentActor->y + gCurrentActor->eyeHeight * 0.5, gCurrentActor->z);
}


void sfxPlayAtFBD6CPosition(void) {
    effectCreateAtPosition(&gEffectSpriteImpactFlash, 0.55f, gActorGlobalState.targetActor->x, gActorGlobalState.targetActor->y, gActorGlobalState.targetActor->z);
}

extern EffectGridAsset gEffectSpriteDustPuff;

void behaviourSpawnDropParticle(void) {
    effectSetFrameDelay(2);
    effectSetDepth(1);
    effectSetCallback(effectSinkBySpeedUpdate);
    effectSetSpeed(-0x28 - ((randomNonNegative() >> 15) % 15));
    effectCreateAtPosition(&gEffectSpriteDustPuff, (((randomNonNegative() >> 15) % 1000) / 2000.0 + 0.5), gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
}

extern u8 gCurrentPlayerIndex;

void behaviourAddSlotQueueValueB(s32 value) {
    u8 cnt;
    s16 i;

    if (slotQueueGetValue(SLOT_MINIGAME_COINS, gCurrentPlayerIndex) >= 4) {
        cnt = 3;
    } else {
        cnt = slotQueueGetValue(SLOT_MINIGAME_COINS, gCurrentPlayerIndex);
    }
    slotQueueAddValue(SLOT_MINIGAME_COINS, gCurrentPlayerIndex, -cnt);
    slotQueueUpdate(SLOT_MINIGAME_COINS, 0, 0);
    sfxAllocateChannel(0x41, 1.0f);
    for (i = 0; i < cnt; i++) {
        actorSpawnNodeEntryScaled(0x36, gPrimaryPlayerActor->x, gPrimaryPlayerActor->y, gPrimaryPlayerActor->z, gPrimaryPlayerActor->yaw + i * 200 - 200, 1, -1, 0);
    }
}

void behaviourFadeOutWithinZone(u8 step) {
    actorMoveWithinZone(ENEMY_DYING, 0.0f, 0.0f, 0x32, 0.0f);
    gCurrentActor->alpha -= step;
    if (gCurrentActor->alpha < 0) {
        gCurrentActor->subState++;
        gCurrentActor->alpha = 0;
    }
}

s32 actorIsTargetWithinAngleDeg(Actor *self, Actor *target, u16 maxDiff) {
    f32 deg = mathAngleBetweenPointsDeg(target->x, target->z, self->x, self->z);
    s16 a = self->yaw / 4095.0 * 65536.0;
    f32 t = 360.0 - deg;
    s16 b = t / 360.0 * 65536.0;
    s32 diff;

    if (a < b) {
        diff = b - a;
    } else {
        diff = a - b;
    }
    if (diff < maxDiff) {
        if (camIsCutsceneActive() == 0) {
            return 1;
        }
    }
    return 0;
}

s32 behaviourIsTargetWithinAngle(u16 maxDiff) {
    return actorIsTargetWithinAngleDeg(gCurrentActor, gBehaviourTargetActor, maxDiff);
}

void actorSetDefaultState(s32 scriptId) {
    gCurrentActor->state = gBehaviourExtraState->actorState;
    gCurrentActor->subState = 0;
    actorScriptStart(gCurrentActor, scriptId);
    actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed);
}

void behaviourSpawnExplosionAndSound(s32 scriptId, u8 state, Actor *attacker) {
    f32 speed;

    behaviourSpawnPuffParticle();
    sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x1CA, 0xFF, 0x7F, 0x14);
    if (attacker != NULL) {
        if (attacker->collisionFlags & 4) {
            gCurrentActor->moveYaw = (attacker->moveYaw + 0x800) & 0xFFF;
        } else {
            gCurrentActor->moveYaw = (attacker->yaw + 0x800) & 0xFFF;
        }
        actorSetBehaviourState(state, 0, scriptId);
        speed = attacker->speedXZ;
        gCurrentActor->speedXZ = -(((speed > 60.0f ? speed : 60.0f) < 150.0f) ? (speed > 60.0f ? speed : 60.0f) : 150.0f);
    } else {
        actorSetBehaviourState(state, 0, scriptId);
    }
    if (attacker == gBehaviourTargetActor) {
        gBehaviourWorkState->targetAnimId = gBehaviourTargetActor->sub4->model->animId;
        gCurrentActor->flags |= 0x20000000;
    }
}

void actorRollEaseZero(void) {
    gCurrentActor->roll = mathAngleEaseToward(gCurrentActor->roll, 0, 5.0f);
    gCurrentActor->pitch = gCurrentActor->pitch + (-gCurrentActor->pitch) * 0.1;
}

u8 behaviourIsTargetWithinRadiusAndAngle(s32 radius, s16 maxAngle) {
    u8 close;
    s16 ang;
    s16 diff;

    close = (((gBehaviourTargetActor->x - gCurrentActor->x) * (gBehaviourTargetActor->x - gCurrentActor->x) + (gBehaviourTargetActor->z - gCurrentActor->z) * (gBehaviourTargetActor->z - gCurrentActor->z)) < (radius * radius));
    ang = mathAngleBetweenPoints2D(gBehaviourTargetActor->x, gBehaviourTargetActor->z, gCurrentActor->x, gCurrentActor->z);
    if (ang < gCurrentActor->yaw) {
        diff = gCurrentActor->yaw - ang;
    } else {
        diff = ang - gCurrentActor->yaw;
    }
    if (diff > 0x800) {
        diff = 0x1000 - diff;
    }
    return diff < maxAngle && close && gBehaviourTargetActor->state != 0x42;
}

void actorTurnTowardActorYaw(u8 rate, Actor *target) {
    gCurrentActor->yaw = mathAngleEaseToward(gCurrentActor->yaw, mathAngleBetweenPoints2D(target->x, target->z, gCurrentActor->x, gCurrentActor->z), rate);
}

u8 actorIsTargetWithinDistance(u16 radius) {
    f32 dx = gCurrentActor->x - gBehaviourTargetActor->x;
    f32 dy = gCurrentActor->y - gBehaviourTargetActor->y;
    f32 dz = gCurrentActor->z - gBehaviourTargetActor->z;

    return (dx * dx + dy * dy + dz * dz) < (radius * radius);
}

void actorGetNodePosOrPosition(Actor *actor, f32 *outX, f32 *outY, f32 *outZ) {
    if (actor->floorNodeId) {
        actorGetNodePos(actor, actor->floorNodeId, outX, outY, outZ);
    } else {
        *outX = actor->x;
        *outY = actor->y;
        *outZ = actor->z;
    }
}

#define E2_MAX(a, b) ((a) > (b) ? (a) : (b))
#define E2_MIN(a, b) ((a) < (b) ? (a) : (b))

void actorAlignToMotion(f32 tiltScale) {
    f32 targetPitch;

    gCurrentActor->moveYaw = gCurrentActor->yaw;
    gCurrentActor->yaw = mathAngleEaseToward(gCurrentActor->yaw, mathAngleBetweenPoints2D(gCurrentActor->x, gCurrentActor->z, gCurrentActor->prevX, gCurrentActor->prevZ), 3.3f);
    targetPitch = E2_MIN(E2_MAX(mathAngleSignedDistance(gCurrentActor->yaw, gCurrentActor->moveYaw) * tiltScale, -900.0f), 900.0f);
    gCurrentActor->pitch = (targetPitch - gCurrentActor->pitch) * 0.1 + gCurrentActor->pitch;
    gCurrentActor->roll = mathAngleEaseToward(gCurrentActor->roll, mathCalculatePitchAngle(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, gCurrentActor->prevX, gCurrentActor->prevY, gCurrentActor->prevZ, 0x1E) * 2048.0 / 3.1415927f, 3.3f);
}

u8 behaviourCheckRandomAnimTrigger(void) {
    return !(gBehaviourAnimState->flags & 0x2000) && (((randomNonNegative() >> 15) % 1000) >= 0x3E4);
}
