#include "common.h"
#include "actor.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/80150_barrels.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/936B0_projectile.h"
#include "proto/global/A2F10.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/B7490_enemy_swim_fly.h"
#include "proto/global/CEAE0_player_update.h"

enum TimedScriptCycleState {
    TIMED_CYCLE_REST = 0,
    TIMED_CYCLE_WINDUP = 1,
    TIMED_CYCLE_HOLD = 2,
    TIMED_CYCLE_HARMFUL = 3
};

enum FlySwoopState {
    FLY_SWOOP_FADE_IN = 6
};

enum FlyReturnState {
    FLY_RETURN_CIRCLE_HOME = 35
};

enum SwimDyingStep {
    SWIM_DYING_LEVEL = 0,
    SWIM_DYING_FADE = 1,
    SWIM_DYING_GONE = 2
};

enum SwellBurstStep {
    SWELL_STEP_START = 0,
    SWELL_STEP_GROW = 1,
    SWELL_STEP_GONE = 5
};

enum FlySwoopStep {
    SWOOP_STEP_AIM = 0,
    SWOOP_STEP_DIVE = 1
};

enum AirPatrolStep {
    AIR_PATROL_START = 0,
    AIR_PATROL_FLY = 1,
    AIR_PATROL_CLIMB = 2,
    AIR_PATROL_SWOOP = 3
};

// Per-type view: 0x178 is this actor type's second component pointer (see Actor).
typedef struct B7490Actor {
    /* 0x000 */ Actor base;
    /* 0x178 */ void *typeState;
} B7490Actor;

#define B7490A ((B7490Actor *)gCurrentActor)
#define B7490MAXD(a, b) ((a) < (b) ? (b) : (a))

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;
extern PlayerState *gActivePlayerState;
extern s32 gCurrentMap;
extern EffectGridAsset gEffectSpriteShardGold;
extern s16 gFlyPatrolShotInterval;


void behaviourSwimLungeUpdate(void) {
    u8 flag;
    s32 st;

    behaviourFrameBegin();
    if (((gActorGlobalState.bossFightPhase == 9) || (gActorGlobalState.damaged != 0)) && (gCurrentActor->state != ENEMY_DYING)) {
        behaviourCalculateDamageForce(gActorGlobalState.targetActor, 0x2E1);
        gBehaviourAnimState->flags |= 8;
    }
    effectSpawnSparks(0x1F, 0);
    st = gCurrentActor->state;
    switch (st) {
        case ENEMY_ATTACK:
            flag = 0;
            switch (gCurrentActor->subState) {
                case ACTION_STEP_START:
                    actorScriptStart(gCurrentActor, 0x2E0);
                    gCurrentActor->subState = ACTION_STEP_WINDUP;
                    break;
                case ACTION_STEP_ACTIVE:
                    flag = 1;
                    gCurrentActor->speedXZ = 150.0f;
                    gCurrentActor->interactionType = 2;
                    break;
                case ACTION_STEP_RECOVER:
                    gCurrentActor->interactionType = 1;
                    flag = 1;
                    break;
                case ACTION_STEP_END:
                    actorSetDefaultState(0x2DE);
                    break;
            }
            st = gCurrentActor->state;
            if (flag) {
                actorSetPitchVelocity(st, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 100.0f, 0x2240);
            }
            break;
        case ENEMY_WANDER:
            gCurrentActor->pitch += 800.0f * mathSinF(gBehaviourWorkState->stepCount * 10);
            if (((randomNonNegative() >> 15) % 1000) >= 0x3D5) {
                behaviourPickRandomTargetY();
            }
            actorPitchEaseTowardPoint(gCurrentActor->state, 0, gBehaviourTargetActor->x, gBehaviourWorkState->targetY, gBehaviourTargetActor->z, 0x1E, 3.3f, 100.0f, 0x2040);
            break;
        case ENEMY_FLEE:
        case ENEMY_CHASE:
            gCurrentActor->pitch += 800.0f * mathSinF(gBehaviourWorkState->stepCount * 15);
            actorPitchEaseTowardPoint(gCurrentActor->state, 0, gBehaviourTargetActor->x, ((gCurrentActor->waterY - gCurrentActor->eyeHeight) < gBehaviourTargetActor->y) ? (gCurrentActor->waterY - gCurrentActor->eyeHeight) : gBehaviourTargetActor->y, gBehaviourTargetActor->z, 0x1E, 3.3f, 100.0f, 0x2040);
            if (gActorGlobalState.bossFightPhase == 2) {
                gCurrentActor->state = ENEMY_ATTACK;
                gCurrentActor->subState = 0;
            }
            break;
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
        case ENEMY_FLEE_TO_POINT:
        case ENEMY_SEARCH:
            actorPitchEaseTowardPoint(st, 0, gBehaviourWorkState->targetX, (gBehaviourWorkState->targetY < (gCurrentActor->waterY - gCurrentActor->eyeHeight)) ? gBehaviourWorkState->targetY : (gCurrentActor->waterY - gCurrentActor->eyeHeight), gBehaviourWorkState->targetZ, 0x1E, 3.3f, 100.0f, 0x2040);
            break;
        case ENEMY_DYING:
            switch (gCurrentActor->subState) {
                case SWIM_DYING_LEVEL:
                    gCurrentActor->pitch = mathAngleEaseToward(gCurrentActor->pitch, 0, 7.0f);
                    break;
                case SWIM_DYING_FADE:
                    behaviourFadeOutWithinZone(0x14);
                    break;
                case SWIM_DYING_GONE:
                    gCurrentActor->state = ENEMY_DEAD;
                    break;
            }
            break;
        default:
            behaviourUpdateContactAndState(0x2DE);
            break;
    }
    st = gCurrentActor->state;
    switch (st) {
        case ENEMY_KNOCKBACK:
        case ENEMY_DYING:
        case ENEMY_DEAD:
            break;
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
            patrolPathStep(gCurrentActor->state, 1);
        default:
            enemyAggroStateUpdate(0x6400, 0x2DE, 0x2DE);
            break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void actorEmptyStub(void) {
}

void behaviourSwimShooterUpdate(void) {
    behaviourFrameBegin();
    effectSpawnSparks(0x1F, 2);
    if (((gActorGlobalState.bossFightPhase == 9) || (gActorGlobalState.damaged != 0)) && (gCurrentActor->state != ENEMY_DYING)) {
        gBehaviourAnimState->flags |= 8;
        behaviourCalculateDamageForce(gActorGlobalState.targetActor, 0x2E7);
    } else if (gActorGlobalState.bossFightPhase == 4) {
        behaviourSpawnExplosionAndSound(0x2E5, ENEMY_KNOCKBACK, gActorGlobalState.targetActor);
        gCurrentActor->speedXZ = 0.0f;
    }
    switch (gCurrentActor->state) {
        case ENEMY_KNOCKBACK:
            effectSpawnSparks(0x1F, 2);
            if ((gCurrentActor->subState != 0) || (gCurrentActor->sub4->model->speed == 0.0f)) {
                actorSetDefaultState(0x2E2);
            }
            break;
        case ENEMY_ATTACK:
            switch (gCurrentActor->subState) {
                case ACTION_STEP_START:
                    actorScriptStart(gCurrentActor, 0x2E6);
                    gCurrentActor->subState = ACTION_STEP_WINDUP;
                    break;
                case ACTION_STEP_ACTIVE:
                    gCurrentActor->interactionType = 2;
                    break;
                case ACTION_STEP_RECOVER:
                    gCurrentActor->interactionType = 1;
                    break;
                case ACTION_STEP_END:
                    actorSetDefaultState(0x2E2);
                    break;
            }
            break;
        case ENEMY_SHOOT:
            switch (gCurrentActor->subState) {
                case ACTION_STEP_START:
                    actorScriptStart(gCurrentActor, 0x2E4);
                    gCurrentActor->subState = ACTION_STEP_WINDUP;
                    break;
                case ACTION_STEP_ACTIVE:
                    projectileGetTargetCoords(gCurrentActor, 1);
                    projectileSpawnNodeEntry(0x112, 0, 0.3f, gCurrentActor->yaw, 300.0f, mathSinF(gCurrentActor->roll) * 300.0f, gCurrentActor);
                    effectSpawnSparks(1, 1);
                    break;
                case ACTION_STEP_RECOVER:
                    actorSetDefaultState(0x2E2);
                    break;
            }
            break;
        case ENEMY_WANDER:
            actorEmptyStub();
            gCurrentActor->pitch += 800.0f * mathSinF(gBehaviourWorkState->stepCount * 10);
            if (((randomNonNegative() >> 15) % 1000) >= 0x3D5) {
                behaviourPickRandomTargetY();
            }
            actorPitchEaseTowardPoint(gCurrentActor->state, 0, gBehaviourTargetActor->x, gBehaviourWorkState->targetY, gBehaviourTargetActor->z, 0x1E, 3.3f, 100.0f, 0x2040);
            break;
        case ENEMY_FLEE:
        case ENEMY_CHASE:
            actorEmptyStub();
            actorPitchEaseTowardPoint(gCurrentActor->state, 0, gBehaviourTargetActor->x, ((gCurrentActor->waterY - gCurrentActor->eyeHeight) < gBehaviourTargetActor->y) ? (gCurrentActor->waterY - gCurrentActor->eyeHeight) : gBehaviourTargetActor->y, gBehaviourTargetActor->z, 0x1E, 3.3f, 100.0f, 0x2040);
            if (gActorGlobalState.bossFightPhase == 2) {
                gCurrentActor->state = ENEMY_ATTACK;
                gCurrentActor->subState = 0;
            }
            break;
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
            gCurrentActor->interactionType = 2;
        case ENEMY_FLEE_TO_POINT:
        case ENEMY_SEARCH:
            actorEmptyStub();
            actorPitchEaseTowardPoint(gCurrentActor->state, 0, gBehaviourWorkState->targetX, (gBehaviourWorkState->targetY < (gCurrentActor->waterY - gCurrentActor->eyeHeight)) ? gBehaviourWorkState->targetY : (gCurrentActor->waterY - gCurrentActor->eyeHeight), gBehaviourWorkState->targetZ, 0x1E, 3.3f, 100.0f, 0x2040);
            break;
        case ENEMY_DYING:
            switch (gCurrentActor->subState) {
                case SWIM_DYING_LEVEL:
                    gCurrentActor->pitch = mathAngleEaseToward(gCurrentActor->pitch, 0, 7.0f);
                    break;
                case SWIM_DYING_FADE:
                    behaviourFadeOutWithinZone(0x14);
                    break;
                case SWIM_DYING_GONE:
                    gCurrentActor->state = ENEMY_DEAD;
                    break;
            }
            break;
        default:
            behaviourUpdateContactAndState(0x2E2);
            break;
    }
    switch (gCurrentActor->state) {
        case ENEMY_KNOCKBACK:
        case ENEMY_DYING:
        case ENEMY_DEAD:
            break;
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
            patrolPathStep(gCurrentActor->state, 1);
            break;
        default:
            enemyAggroStateUpdate(0x6400, 0x2E2, 0x2E2);
            break;
    }
    currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void behaviourTimedScriptCycleUpdate(void) {
    f32 dx;
    f32 dy;
    f32 dz;

    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->renderFlags |= 0x24;
        gCurrentActor->flags |= 0x400;
        gBehaviourWorkState->timer = 0x5A;
        gCurrentActor->state = TIMED_CYCLE_REST;
        gCurrentActor->subState = 0;
        actorUpdatePrevContactFlags(gCurrentActor);
        actorClearNodeFlag(gCurrentActor, 1);
    }
    dx = gCurrentActor->x - gBehaviourTargetActor->x;
    dy = gCurrentActor->y - gBehaviourTargetActor->y;
    dz = gCurrentActor->z - gBehaviourTargetActor->z;
    if (dx * dx + dy * dy + dz * dz > 90000.0f) {
        gCurrentActor->flags |= 0x80000000;
    } else {
        gCurrentActor->flags &= 0x7FFFFFFF;
    }
    switch (gCurrentActor->state) {
        case TIMED_CYCLE_REST:
            if (gBehaviourWorkState->timer != 0) {
                gBehaviourWorkState->timer--;
            } else {
                actorScriptStart(gCurrentActor, 0x35D);
                scriptSetActorRampTarget(gCurrentActor, 0.5f, 0.0f);
                gCurrentActor->state = TIMED_CYCLE_WINDUP;
                gCurrentActor->subState = 0;
            }
            break;
        case TIMED_CYCLE_WINDUP:
            if (gCurrentActor->subState != 0) {
                gCurrentActor->state = TIMED_CYCLE_HOLD;
                gCurrentActor->subState = 0;
                gBehaviourWorkState->timer = 0x5A;
            }
            break;
        case TIMED_CYCLE_HOLD:
            if (gBehaviourWorkState->timer != 0) {
                gBehaviourWorkState->timer--;
            } else {
                gCurrentActor->interactionType = 2;
                scriptSetActorRampTarget(gCurrentActor, 0.5f, 0.0f);
                gCurrentActor->state = TIMED_CYCLE_HARMFUL;
                gCurrentActor->subState = 0;
            }
            break;
        case TIMED_CYCLE_HARMFUL:
            if (gCurrentActor->subState != 0) {
                gCurrentActor->interactionType = 1;
                gCurrentActor->state = TIMED_CYCLE_REST;
                gCurrentActor->subState = 0;
                gBehaviourWorkState->timer = 0x5A;
            }
            break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void actorSwellBurstUpdate(void) {
    f32 dx;
    f32 rangeSq;
    f32 scaleMultiplier;
    u8 st;
    s16 i;

    rangeSq = gCurrentActor->sub4->scaleY * 800.0f;
    scaleMultiplier = 1.1f;
    if (gCurrentMap == MAP_CREEPY_CASTLE_BOSS) {
        if (!(gPrimaryPlayerActor->contactFlags & 4)) {
            rangeSq = 0.0f;
            scaleMultiplier = 0.4f;
        } else {
            rangeSq *= 0.75;
            scaleMultiplier = 0.7f;
        }
    }
    rangeSq *= rangeSq;
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->renderFlags |= 4;
        actorUpdatePrevContactFlags(gCurrentActor);
    }
    if (((gActorGlobalState.bossFightPhase == 9) || (gActorGlobalState.damaged != 0)) && (gCurrentActor->state != ENEMY_ATTACK)) {
        gCurrentActor->state = ENEMY_ATTACK;
        gCurrentActor->subState = 0;
    } else if (gCurrentActor->state != ENEMY_ATTACK) {
        dx = gBehaviourTargetActor->x - gCurrentActor->x;
        if (dx * dx + (gBehaviourTargetActor->y - gCurrentActor->y) * (gBehaviourTargetActor->y - gCurrentActor->y) + (gBehaviourTargetActor->z - gCurrentActor->z) * (gBehaviourTargetActor->z - gCurrentActor->z) < rangeSq) {
            gCurrentActor->state = ENEMY_ATTACK;
            gCurrentActor->subState = 0;
        }
    }
    effectSpawnSparks(0x1F, 0);
    switch (gCurrentActor->state) {
        case ENEMY_LURK:
            actorMoveWithinZone(ENEMY_STAND, 0.0f, 0.0f, 2, 0.0f);
            if (gCurrentActor->y < gCurrentActor->waterY) {
                gCurrentActor->y = gCurrentActor->waterY;
                gCurrentActor->speedY = gCurrentActor->accelY;
            }
            /* fallthrough */
        case ENEMY_STAND:
            actorTurnTowardActorYaw(0xA, gBehaviourTargetActor);
            break;
        case ENEMY_ATTACK:
            switch (gCurrentActor->subState) {
                case SWELL_STEP_START:
                    sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x1C2, 0xFF, 0x7F, 0);
                    gBehaviourWorkState->scale = 2.0 * gCurrentActor->sub4->scaleY;
                    gCurrentActor->subState++;
                    /* fallthrough */
                case SWELL_STEP_GROW:
                    if (gBehaviourWorkState->scale > gCurrentActor->sub4->scaleY) {
                        actorSetUniformScale(gCurrentActor, gCurrentActor->sub4->scaleY * 1.01);
                    } else {
                        for (i = 0; i < 12; i++) {
                            effectSetDepth(1);
                            effectSetDuration(2);
                            effectSetSpeed(i + 0x0B020000);
                            effectSetCallback(effectRadialSprayUpdate);
                            effectSetFrameDelay(1);
                            effectCreateAtPosition(&gEffectSpriteShardGold, 2.0 * gCurrentActor->sub4->scaleY, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
                        }
                        sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x3D, 0xFF, 0x7F, 0);
                        sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x35C, 0xFF, 0x7F, 0, 0x32, 0.3f, 0);
                        tagBarrelSpawnActorSmokePuffs(0, 1);
                        actorGetOrSetNodeScale(gCurrentActor, 1, gCurrentActor->collision->scaledRadius * scaleMultiplier);
                        actorSetCollisionRadius(gCurrentActor, gCurrentActor->collision->scaledRadius * scaleMultiplier);
                        gCurrentActor->flags &= ~4;
                        gCurrentActor->subState++;
                    }
                    break;
                case SWELL_STEP_GONE:
                    gCurrentActor->state = ENEMY_DEAD;
                    break;
                default:
                    gCurrentActor->subState++;
            }
            break;
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
            actorPitchEaseTowardPoint(gCurrentActor->state, 0, gBehaviourWorkState->targetX, (gBehaviourWorkState->targetY < (gCurrentActor->waterY - gCurrentActor->eyeHeight)) ? gBehaviourWorkState->targetY : (gCurrentActor->waterY - gCurrentActor->eyeHeight), gBehaviourWorkState->targetZ, 0x1E, 3.3f, 100.0f, 0x2040);
            break;
        default:
            behaviourUpdateContactAndState(0x32E);
            break;
    }
    st = gCurrentActor->state;
    if (st == ENEMY_PATROL_LOOP || st == ENEMY_PATROL_PINGPONG) {
        patrolPathStep(st, 1);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void projectileSpawnFromActorNode(u8 nodeIndex) {
    projectileGetTargetCoords(gCurrentActor, nodeIndex);
    projectileSpawnNodeEntry(0x32, 1, 0.3f, gCurrentActor->moveYaw, 80.0f, 0.0f, gCurrentActor);
}

void projectileAimAtTargetFromActor(void) {
    projectileSetTargetCoords(gCurrentActor->x, gCurrentActor->y - 5.0f, gCurrentActor->z);
    projectileAimAndSpawn(0x51, 1, 0.3f, gBehaviourTargetActor->x, gBehaviourTargetActor->y, gBehaviourTargetActor->z, 80.0f, gCurrentActor);
}


void projectileSpawnScriptedInRange(void) {
    switch (gCurrentActor->subState) {
        case ACTION_STEP_START:
            if (behaviourIsTargetWithinRadiusAndAngle(0x96, 0x96)) {
                actorScriptStart(gCurrentActor, 0x253);
                gCurrentActor->subState = ACTION_STEP_WINDUP;
            }
            break;
        case ACTION_STEP_ACTIVE:
            projectileSpawnFromActorNode(2);
            gCurrentActor->subState = ACTION_STEP_RECOVER;
            break;
    }
}

void projectileSpawnWithTimer(void) {
    if (gBehaviourWorkState->timer != 0) {
        gBehaviourWorkState->timer--;
        return;
    }
    if (behaviourIsTargetWithinRadiusAndAngle(0x96, 0x96)) {
        projectileSpawnFromActorNode(1);
        gBehaviourWorkState->timer = gFlyPatrolShotInterval;
    }
}

void projectileAimAndSpawnWithTimer(void) {
    if (gBehaviourWorkState->timer != 0) {
        gBehaviourWorkState->timer--;
        if (gFrameCounter & 1) {
            projectileAimAtTargetFromActor();
        }
    } else if (behaviourIsTargetWithinRadiusAndAngle(0x96, 0x96)) {
        gBehaviourWorkState->timer = 0x14;
    }
}

void behaviourCheckZoneReachAndSpawn(void) {
    if (gBehaviourWorkState->timer != 0) {
        gBehaviourWorkState->timer--;
        return;
    }
    if (zoneCanReachPoint(gCurrentActor, gBehaviourTargetActor->x, gBehaviourTargetActor->y, gBehaviourTargetActor->z, gBehaviourZone) && behaviourIsTargetWithinRadiusAndAngle(0x96, 0x96)) {
        gCurrentActor->state = ENEMY_SWOOP;
        gCurrentActor->subState = 0;
    }
}


void behaviourRandomZoneWander(void) {
    if (((randomNonNegative() >> 15) % 1000) >= 0x3E4) {
        gCurrentActor->state = ENEMY_PERCH;
        gCurrentActor->subState = 0;
    }
}

s32 actorFlyTowardPosition(BehaviourWorkState *targetPos, u8 action) {
    f32 dz;
    f32 dx;
    f32 dist;
    f32 t;
    f32 dy;

    dz = targetPos->targetZ - gCurrentActor->z;
    dx = targetPos->targetX - gCurrentActor->x;
    dist = sqrtf(dz * dz + dx * dx);
    t = B7490MAXD(dist / B7490MAXD(gCurrentActor->speedXZ, 0.0001), 0.0001);
    gCurrentActor->speedY = 0.0f;
    dy = (gCurrentActor->y < targetPos->targetY) ? 0.0f : gCurrentActor->y - targetPos->targetY;
    gCurrentActor->accelY = -(dy / t);
    gCurrentActor->roll = mathAngleEaseToward(gCurrentActor->roll, ((mathCalculatePitchAngle(targetPos->targetX, targetPos->targetY, targetPos->targetZ, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x46) * 2048.0) / 3.1415927410125732), 3.3f);
    return actorMoveWithinZone(action, targetPos->targetX, targetPos->targetZ, 0x2E0, 0.0f);
}


void actorSpawnPeriodicBoneEffect(void) {
    u8 pad;
    u8 col;
    f32 f;
    u32 period;

    switch (gCurrentActor->health) { // NUMERIC: remaining health: the lower it is the faster and darker the smoke
        case 2:
            col = 0xC8;
            period = 0x20;
            f = 0.5f;
            break;
        case 1:
            period = 0x18;
            col = 0x64;
            f = 1.0f;
            break;
        case 0:
            period = 8;
            col = 0x32;
            f = 1.5f;
            break;
        default:
            period = 0;
    }
    if ((period != 0) && ((gFrameCounter % period) == 0)) {
        effectSetFrameDelay(3);
        effectSetColor(col, col, col, gCurrentActor->alpha);
        effectSpawnBoneDefault(gCurrentActor, 1, f, 0.0f, 0.0f, 0.0f, -0x50);
    }
}

// Second component (Actor 0x178) of the fly-patrol actor types (behaviourFlyPatrolWithCallback,
// actorAirPatrolStep and its caller behaviourEnemyBatUpdate).
typedef struct FlyPatrolComponent {
    /* 0x00 */ s16 hoverHeight; // above the spawn node's y; seeded from SpawnNode hoverHeight
} FlyPatrolComponent;

void behaviourFlyPatrolWithCallback(void (*callback)(void), u16 animId1, u16 animId2, s16 sfxId) {
    FlyPatrolComponent *patrol;
    s16 targetX;
    s16 targetZ;

    patrol = B7490A->typeState;
    if (sfxId != 0 && gCurrentActor->state != ENEMY_DYING && gCurrentActor->soundSlots[0] == -1) {
        sfxPlayActorSound(gCurrentActor, sfxId, 0, 0, 0, 0xFF, 1.0f, 0);
    }
    if (!(gCurrentActor->flags & 0x10)) {
        patrol->hoverHeight = gBehaviourExtraState->hoverHeight;
        if (gBehaviourExtraState->climbRate == 0) {
            gBehaviourExtraState->climbRate = 0x28;
        }
    }
    if ((gActorGlobalState.bossFightPhase == 9 || gActorGlobalState.damaged != 0) && gCurrentActor->state != ENEMY_DYING) {
        behaviourCalculateDamageForce(gActorGlobalState.targetActor, animId1);
        gCurrentActor->speedY = 300.0f;
        patrol->hoverHeight = 0;
        gBehaviourWorkState->timer = 0x2BC;
    }
    targetX = gBehaviourWorkState->targetX;
    targetZ = gBehaviourWorkState->targetZ;
    switch (gCurrentActor->state) {
        case ENEMY_WANDER:
        case ENEMY_FLEE:
        case ENEMY_CHASE:
            targetX = gBehaviourTargetActor->x;
            targetZ = gBehaviourTargetActor->z;
            /* fallthrough */
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
        case ENEMY_FLEE_TO_POINT:
        case ENEMY_SEARCH:
            if (gCurrentActor->y < gBehaviourExtraState->y + patrol->hoverHeight) {
                gCurrentActor->y += gBehaviourExtraState->climbRate * 0.03125;
            } else if (camIsCutsceneActive() == 0 && callback != NULL) {
                callback();
            }
            actorMoveWithinZone(gCurrentActor->state, targetX, targetZ, 0x2C1, 0.0f);
            gCurrentActor->roll = mathAngleEaseToward(gCurrentActor->roll, 0, 5.0f);
            break;
        case ENEMY_SWOOP:
            switch (gCurrentActor->subState) {
                case SWOOP_STEP_AIM:
                    gBehaviourWorkState->targetX = gBehaviourTargetActor->x;
                    gBehaviourWorkState->targetY = gBehaviourTargetActor->y;
                    gBehaviourWorkState->targetZ = gBehaviourTargetActor->z;
                    gCurrentActor->subState++;
                    gBehaviourWorkState->timer = 0x64;
                    /* fallthrough */
                case SWOOP_STEP_DIVE:
                    if ((actorFlyTowardPosition(gBehaviourWorkState, ENEMY_CHASE) & 1) || gCurrentActor->y < gBehaviourWorkState->targetY + 0xF) {
                        gCurrentActor->state = gBehaviourExtraState->actorState;
                        gCurrentActor->subState = 0;
                    }
                    break;
            }
            break;
        case ENEMY_DYING:
            gCurrentActor->yaw += gBehaviourWorkState->timer;
            gBehaviourWorkState->timer = ((gBehaviourWorkState->timer - 0x11) < 0) ? 0 : (gBehaviourWorkState->timer - 0x11);
            if (gBehaviourWorkState->timer == 0) {
                sfxStopSlotSound(gCurrentActor, 0);
            }
            switch (gCurrentActor->subState) {
                case DEATH_HOP_SLIDE:
                    actorMoveWithinZone(ENEMY_DYING, 0.0f, 0.0f, 0x200, 0.0f);
                    break;
                case DEATH_HOP_DROP:
                    sfxSpawnTableNodes(gCurrentActor);
                    if (gCurrentActor->actorType == 0x11D) {
                        gCurrentActor->subState = DEATH_HOP_FADE;
                        break;
                    }
                    gCurrentActor->speedY = 50.0f;
                    gCurrentActor->subState++;
                    /* fallthrough */
                case DEATH_HOP_FALL:
                    actorMoveWithinZone(ENEMY_DYING, 0.0f, 0.0f, 0x222, 0.0f);
                    break;
                case DEATH_HOP_FADE:
                    behaviourFadeOutWithinZone(0xA);
                    break;
                case DEATH_HOP_GONE:
                    gCurrentActor->state = ENEMY_DEAD;
                    break;
            }
            break;
        case ENEMY_DEAD:
            break;
        default:
            behaviourUpdateContactAndState(animId2);
            break;
    }
    switch (gCurrentActor->state) {
        case ENEMY_DYING:
        case ENEMY_DEAD:
            break;
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
            patrolPathStep(gCurrentActor->state, 1);
            break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void behaviourFlyPatrolState(void) {
    behaviourFrameBegin();
    behaviourFlyPatrolWithCallback(behaviourCheckZoneReachAndSpawn, 0x251, 0x250, 0x10E);
    currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
}

void behaviourFlyPatrolState2(void) {
    behaviourFrameBegin();
    behaviourFlyPatrolWithCallback(projectileSpawnWithTimer, 0x251, 0x250, 0x10E);
    currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
}

void behaviourFlyPatrolState3(void) {
    behaviourFrameBegin();
    behaviourFlyPatrolWithCallback(projectileSpawnScriptedInRange, 0x254, 0x252, 0x108);
    actorSpawnPeriodicBoneEffect();
    currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
}

void behaviourFlyPatrolState4(void) {
    behaviourFrameBegin();
    behaviourFlyPatrolWithCallback(behaviourCheckZoneReachAndSpawn, 0x251, 0x250, 0x10E);
    if (gCurrentActor->state != ENEMY_DYING) {
        projectileAimAndSpawnWithTimer();
    }
}

extern f32 gAirPatrolAccelY;

void actorAirPatrolStep(u8 action, s16 animId1, s16 animId2) {
    FlyPatrolComponent *patrol;
    s32 pad1;
    s32 pad2;
    s16 targetHeight;

    patrol = B7490A->typeState;
    if (!(gCurrentActor->flags & 0x10)) {
        actorAllocBoneRotations(1, 1);
        gBehaviourWorkState->scale = gCurrentActor->sub4->scaleY;
        gCurrentActor->speedXZ = gBehaviourExtraState->targetSpeed;
        patrol->hoverHeight = gBehaviourExtraState->hoverHeight;
        gCurrentActor->accelY = gAirPatrolAccelY;
    }
    targetHeight = gBehaviourExtraState->y + patrol->hoverHeight;
    if (((gActorGlobalState.bossFightPhase == 9) || (gActorGlobalState.damaged != 0)) && (action != ENEMY_DYING)) {
        gCurrentActor->state = ENEMY_DYING;
        gCurrentActor->subState = 0;
    }
    switch (action) {
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
            if (gCurrentActor->subState == AIR_PATROL_START) {
                actorScriptStart(gCurrentActor, animId1);
                gCurrentActor->subState++;
            }
            actorMoveWithinZone(action, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0xE1, 0.0f);
            if (gCurrentActor->y < targetHeight) {
                if (gCurrentActor->subState == AIR_PATROL_CLIMB) {
                    gCurrentActor->y += (f32) gBehaviourExtraState->climbRate * 0.03125;
                } else {
                    gCurrentActor->y += (f32) gBehaviourExtraState->climbRate * 0.015625;
                }
            }
            gCurrentActor->roll = mathAngleEaseToward(gCurrentActor->roll, 0, 5.0f);
            break;
        case ENEMY_SWOOP:
            switch (gCurrentActor->subState) {
                case AIR_PATROL_START:
                case AIR_PATROL_FLY:
                case AIR_PATROL_CLIMB:
                    actorScriptStart(gCurrentActor, animId2);
                    gCurrentActor->subState = AIR_PATROL_SWOOP;
                case AIR_PATROL_SWOOP:
                    actorFlyTowardPosition(gBehaviourWorkState, ENEMY_SWOOP);
                    break;
            }
            break;
        case ENEMY_DYING:
            actorMoveWithinZone(ENEMY_DYING, 0.0f, 0.0f, 0x22, 0.0f);
            if (gCurrentActor->contactFlags & 1) {
                gCurrentActor->state = ENEMY_DEAD;
            }
            break;
        case ENEMY_DEAD:
            break;
        default:
            behaviourUpdateContactAndState(animId1);
            break;
    }
    switch (action) {
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
            patrolPathStep(action, 1);
            break;
        case ENEMY_SWOOP:
            if (patrolPathStep(action, 1) != 0) {
                gCurrentActor->state = gBehaviourExtraState->actorState;
                gCurrentActor->subState = 0;
            }
            break;
    }
}

void behaviourEnemyBatUpdate(void) {
    f64 pad;
    FlyPatrolComponent *patrol;
    s32 deltaHeight;

    patrol = B7490A->typeState;
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->flags |= 0x400;
        gBehaviourAnimState->flags |= 0x40;
        gCurrentActor->tintR = 0xFA;
        gCurrentActor->tintG = 0xFA;
        gCurrentActor->tintB = 0xFA;
        actorSpawnNodeEntryAtActor(0x2D, 0x44);
        sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x2C1, 0xFF, 0x7F, 0, 0x14, 0.0f, 0);
    }
    deltaHeight = gBehaviourWorkState->targetY - gBehaviourExtraState->y;
    patrol->hoverHeight = (deltaHeight < 0) ? 0 : deltaHeight;
    if ((gActorGlobalState.bossFightPhase == 9) && (gCurrentActor->state != ENEMY_DYING)) {
        gCurrentActor->state = ENEMY_DYING;
        gCurrentActor->subState = 0;
        actorScriptStart(gCurrentActor, 0x248);
        actorAttachChildCallbacks();
        sfxAllocateChannel(0x14, 1.0f);
        csModelStateSetFirstByte(0x7F, 0xA);
    }
    if ((gCurrentActor->state != ENEMY_DYING) && (gCurrentActor->state != ENEMY_DEAD)) {
        actorPlaceAttachedChildren(-0x1E);
    }
    actorSetUniformScale(gCurrentActor, (gBehaviourWorkState->scale - gCurrentActor->sub4->scaleX) * 0.05 + gCurrentActor->sub4->scaleX);
    if (gBehaviourWorkState->timer != 0) {
        gBehaviourWorkState->timer--;
        if (gFrameCounter & 4) {
            gCurrentActor->flags |= 0x800000;
        } else {
            gCurrentActor->flags &= 0xFF7FFFFF;
        }
    } else {
        gCurrentActor->interactionType = 1;
        gCurrentActor->flags &= 0xFF7FFFFF;
        if (gActorGlobalState.bossFightPhase == 4) {
            gCurrentActor->interactionType = 2;
            gBehaviourWorkState->timer = 0x1E;
            gBehaviourWorkState->scale *= 0.7;
            behaviourSpawnPuffParticle();
            camStartPath(gCurrentActor, 3, 5);
            if (gCurrentActor->health & 1) {
                actorScriptStart(gCurrentActor, 0x24A);
            } else {
                actorScriptStart(gCurrentActor, 0x249);
            }
        }
    }
    actorAirPatrolStep(gCurrentActor->state, 0x247, 0x246);
    currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void behaviourEnemyFlyStep(void) {
    behaviourFrameBegin();
    actorAirPatrolStep(gCurrentActor->state, 0x23D, 0x23E);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void behaviourEnemyFlyIdle(void) {
    s32 inWaterFlag;
    s16 alphaDelta;

    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        behaviourSetAnimIds(0x30C, 0x30B, 0x30D);
        gCurrentActor->flags &= 0xFFFF7FFF;
    }
    if (gCurrentMap == 0xA6) {
        inWaterFlag = gActivePlayerState->stateFlags & 0x40;
        if ((inWaterFlag != 0) && (gCurrentActor->alpha == 0)) {
            gBehaviourWorkState->timer = 0xA;
            gCurrentActor->collisionMode = 0x24;
        } else if ((inWaterFlag == 0) && (gCurrentActor->alpha == 0xFF)) {
            gBehaviourWorkState->timer = -0xA;
            gCurrentActor->collisionMode = 1;
        }
        alphaDelta = gBehaviourWorkState->timer;
        if (alphaDelta != 0) {
            gCurrentActor->alpha += alphaDelta;
            if (gCurrentActor->alpha >= 0x100) {
                gCurrentActor->alpha = 0xFF;
                gBehaviourWorkState->timer = 0;
            } else if (gCurrentActor->alpha < 0) {
                gCurrentActor->alpha = 0;
                gBehaviourWorkState->timer = 0;
            }
        }
    }
    behaviourFlyPatrolWithCallback((gFrameCounter & 1) ? behaviourCheckZoneReachAndSpawn : behaviourRandomZoneWander, 0x30E, 0x30B, 0);
}

void behaviourEnemyFlySwoop(void) {
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gBehaviourAnimState->flags |= 0x60;
        gBehaviourAnimState->flags &= 0xFFF7;
        gCurrentActor->speedXZ = ((randomNonNegative() >> 15) % 100) + 0x12C;
        gCurrentActor->y += (randomNonNegative() >> 15) % 30;
        gCurrentActor->flags &= 0xFFFF7FFF;
        gCurrentActor->alpha = 0;
        gCurrentActor->alphaStep = ((randomNonNegative() >> 15) % 7) + 0xF;
    }
    actorUpdatePrevContactFlags(gCurrentActor);
    actorApplyVelocityCustom(gCurrentActor, gCurrentActor->speedXZ, 0.0f);
    actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
    switch (gCurrentActor->state) {
    case FLY_SWOOP_FADE_IN:
        gCurrentActor->alpha += gCurrentActor->alphaStep;
        if (gCurrentActor->alpha >= 0xFF) {
            gCurrentActor->alpha = 0xFF;
            gCurrentActor->state = ENEMY_DYING;
        }
        break;
    case ENEMY_DYING:
        gCurrentActor->alpha -= gCurrentActor->alphaStep;
        if (gCurrentActor->alpha < 0) {
            gCurrentActor->state = ENEMY_DESPAWN_RESET;
            gCurrentActor->alpha = 0;
        }
        break;
    default:
        behaviourUpdateContactAndState(0x333);
        break;
    }
    currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

// Second component (Actor 0x178) of the behaviourEnemyFlyReturn actor type: the point it flies toward,
// re-picked around zone entry 1 or taken from the player while it chases.
typedef struct FlyWanderState {
    /* 0x00 */ f32 targetX;
    /* 0x04 */ f32 targetY;
    /* 0x08 */ f32 targetZ;
    /* 0x0C */ f32 homeY;
    /* 0x10 */ s16 retargetTimer;
    /* 0x12 */ s16 chaseTimer;
} FlyWanderState;

extern u16 gEnemyDefeatCount;

void behaviourEnemyFlyReturn(void) {
    f32 pad;
    f32 zoneX;
    f32 zoneY;
    f32 zoneZ;
    f32 dist;
    s16 angle;
    FlyWanderState *state;

    state = B7490A->typeState;
    behaviourFrameBegin();
    if ((gCurrentActor->state != ENEMY_DEAD) && (gCurrentActor->state != ENEMY_DYING) && ((gActorGlobalState.bossFightPhase == 9) || (gActorGlobalState.damaged != 0))) {
        sfxStopSlotSound(gCurrentActor, 0);
        actorScriptStart(gCurrentActor, 0x331);
        gCurrentActor->state = ENEMY_DYING;
        gCurrentActor->subState = 0;
        sfxPlayFromActorWithAltitudeCheck(gPrimaryPlayerActor, 0x16, 0xFF, 0x7F, 0x1E);
    }
    if (!(gCurrentActor->flags & 0x10)) {
        gBehaviourAnimState->flags |= 0x20;
        gBehaviourAnimState->flags &= 0xFFF7;
        gCurrentActor->speedXZ = 40.0f;
        gCurrentActor->state = FLY_RETURN_CIRCLE_HOME;
        gCurrentActor->subState = 0;
        gCurrentActor->alphaStep = ((randomNonNegative() >> 15) % 7) + 0xF;
        state->targetX = gCurrentActor->x;
        state->targetY = gCurrentActor->y;
        state->targetZ = gCurrentActor->z;
        state->retargetTimer = 1;
        state->homeY = gCurrentActor->y;
        state->chaseTimer = (randomLcgNext() & 0xFF) + 0x78;
    }
    if ((gCurrentActor->state != ENEMY_DYING) && (gCurrentActor->soundSlots[0] == -1)) {
        sfxPlayActorSound(gCurrentActor, 0x10E, 0, 0, 0, 0xFF, 1.0f, 0);
    }
    switch (gCurrentActor->state) {
        case ENEMY_SWOOP:
            state->targetX = gPrimaryPlayerActor->x;
            state->targetY = gPrimaryPlayerActor->y;
            state->targetZ = gPrimaryPlayerActor->z;
            state->chaseTimer = (randomLcgNext() & 0xFF) + 0x78;
        case FLY_RETURN_CIRCLE_HOME:
            gCurrentActor->yaw -= mathAngleSignedDistance(mathAngleBetweenPoints2D(gCurrentActor->x, gCurrentActor->z, state->targetX, state->targetZ) + 0x800, gCurrentActor->yaw) >> 4;
            state->retargetTimer--;
            if (state->retargetTimer <= 0) {
                zoneEntryGetPosition(1, 0, &zoneX, &zoneY, &zoneZ);
                state->retargetTimer = (randomLcgNext() & 0x3F) + 0xF;
                angle = mathAngleBetweenPoints2D(zoneX, zoneZ, state->targetX, state->targetZ);
                angle += ((randomLcgNext() & 7) << 8) + 0x400;
                dist = randomFloat() * 180.0;
                state->targetX = (mathSinF(angle) * dist) + zoneX;
                state->targetY = state->homeY;
                state->targetZ = (mathCosF(angle) * dist) + zoneZ;
                gCurrentActor->state = FLY_RETURN_CIRCLE_HOME;
            }
            if (gCurrentActor->state == FLY_RETURN_CIRCLE_HOME) {
                state->chaseTimer--;
                if (state->chaseTimer <= 0) {
                    state->retargetTimer = 0x3C;
                    gCurrentActor->state = ENEMY_SWOOP;
                }
            }
            zoneY = (state->targetY - gCurrentActor->y) * 0.0625; // ORIG: zoneY's home (sp+100, a3 into zoneEntryGetPosition at 0x2fb0) also holds the clamped climb step (swc1 at 0x311c/0x313c/0x3164, lwc1 at 0x31a0)
            if (zoneY > 8.0) {
                zoneY = 8.0f;
            }
            if (zoneY < -8.0) {
                zoneY = -8.0f;
            }
            gCurrentActor->x += mathSinF(gCurrentActor->yaw) * 8.0;
            gCurrentActor->y += zoneY;
            gCurrentActor->z += mathCosF(gCurrentActor->yaw) * 8.0;
            break;
        case ENEMY_DYING:
            gCurrentActor->flags &= 0xFFFF7FFF;
            gCurrentActor->alpha -= 8;
            gCurrentActor->y -= 10.0;
            if (gCurrentActor->alpha < 0) {
                gCurrentActor->alpha = 0;
                gCurrentActor->state = ENEMY_DEAD;
                gCurrentActor->subState = 0;
                gCurrentActor->collisionMode = 1;
                if (gCurrentMap == 0xA7) {
                    gEnemyDefeatCount++;
                    if ((gEnemyDefeatCount == 5) && (flagGet(0x15F, 0) == 0)) {
                        csModelStateSetFirstByte(4, 0xA);
                    }
                }
            }
            break;
        default:
            behaviourUpdateContactAndState(0x32F);
            break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}
