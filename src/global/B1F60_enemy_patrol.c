#include "common.h"
#include "actor.h"
#include "sched.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/B1F60_enemy_patrol.h"

enum ProximityChaseState {
    PROXIMITY_CHASE_POP_UP = 30
};

enum LinkedNodeFadeState {
    LINKED_FADE_FOLLOW = 0,
    LINKED_FADE_OUT = 1
};

enum DropInEnemyState {
    DROP_IN_ENEMY_DESCEND = 30,
    DROP_IN_ENEMY_IDLE = 40
};

enum DropInIdleStep {
    DROP_IN_IDLE_START = 0,
    DROP_IN_IDLE_SLOW = 1,
    DROP_IN_IDLE_END = 3
};


extern Actor *gCurrentActor;
extern Actor *gSpawnedActor;
extern s32 gCurrentMap;
extern PlayerStruct *gPlayerSlots;


void actorPatrolFollowerUpdate(s16 targetId, u8 skipStep, u16 movementFlags) {
    if (targetId != 0 && (gActorGlobalState.bossFightPhase == 9 || gActorGlobalState.damaged != 0)) {
        if (gCurrentActor->state != ENEMY_DYING) {
            gCurrentActor->speedY = 200.0f;
            behaviourCalculateDamageForce(gActorGlobalState.targetActor, targetId);
        }
    }
    switch (gCurrentActor->state) {
        case ENEMY_WANDER:
        case ENEMY_FLEE:
        case ENEMY_ATTACHED:
        case ENEMY_CHASE:
            actorMoveWithinZone(gCurrentActor->state, gBehaviourTargetActor->x, gBehaviourTargetActor->z, (gCurrentActor->contactFlags & 1) ? movementFlags : (movementFlags | 2), 0.0f);
            break;
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
        case ENEMY_FLEE_TO_POINT:
        case ENEMY_SEARCH:
            actorMoveWithinZone(gCurrentActor->state, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, movementFlags, 0.0f);
            break;
        case ENEMY_DYING:
            switch (gCurrentActor->subState) {
                case DEATH_HOP_SLIDE:
                    actorMoveWithinZone(ENEMY_DYING, 0.0f, 0.0f, movementFlags | 0x4200, 0.0f);
                    break;
                case DEATH_HOP_DROP:
                    sfxSpawnTableNodes(gCurrentActor);
                    if (skipStep != 0) {
                        gCurrentActor->subState = DEATH_HOP_FALL;
                        break;
                    }
                    gCurrentActor->speedY = 100.0f;
                    gCurrentActor->subState++;
                case DEATH_HOP_FALL:
                    actorMoveWithinZone(ENEMY_DYING, 0.0f, 0.0f, movementFlags | 0x4200, 0.0f);
                    break;
                case DEATH_HOP_FADE:
                    behaviourFadeOutWithinZone(0xA);
                    break;
                case DEATH_HOP_GONE:
                    gCurrentActor->state = ENEMY_DEAD;
                    break;
            }
            break;
        default:
            behaviourUpdateContactAndState(gBehaviourAnimState->animId1);
            break;
    }
    switch (gCurrentActor->state) {
        case ENEMY_PATROL_LOOP:
        case ENEMY_PATROL_PINGPONG:
            patrolPathStep(gCurrentActor->state, 1);
        default:
            enemyAggroStateUpdate(0x4C90, gBehaviourAnimState->animId1, gBehaviourAnimState->animId2);
        case ENEMY_DYING:
        case ENEMY_DEAD:
            break;
    }
}

void behaviourTrackingPatrolEnemyEvadeUpdate(void) {
    Actor *found;
    f32 dx;
    f32 dz;
    s32 dir;
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        actorAllocBoneRotations(2, 1);
        behaviourSetAnimIds(0x1F8, 0x1F8, 0x1F9);
        if (gCurrentMap == MAP_BEAVER_BOTHER_1 || gCurrentMap == MAP_BEAVER_BOTHER_2 || gCurrentMap == MAP_BEAVER_BOTHER_3) {
            gCurrentActor->interactionType = 2;
        }
    }
    if (gCurrentActor->interactionType == 2 && gCurrentActor->state != ENEMY_EMERGE) {
        found = actorFindByType(0x11A);
        if (found != NULL) {
            if (found->state != 0) {
                if (!(gBehaviourWorkState->flags & 0x8000)) {
                    dx = found->x - gCurrentActor->x;
                    dz = found->z - gCurrentActor->z;
                    if ((dx * dx) + (dz * dz) < 1600.0f) {
                        dir = (((found->yaw - gCurrentActor->yaw) & 0xFFF) > 0x800) ? 1 : -1;
                        gCurrentActor->speedXZ = gBehaviourExtraState->chaseSpeed * 1.8;
                        gCurrentActor->yaw += dir * 0x190;
                        gCurrentActor->moveYaw = gCurrentActor->yaw;
                        gBehaviourWorkState->flags |= 0x8000;
                        gCurrentActor->state = ENEMY_FLEE;
                        gCurrentActor->subState = 0;
                    }
                }
            } else {
                gBehaviourWorkState->flags &= 0x7FFF;
            }
        }
    }
    actorPatrolFollowerUpdate(0x1FA, 0, 0);
    actorTrackBoneTowardTarget((gCurrentActor->state == ENEMY_CHASE) ? HEAD_TRACK_PLAYER : HEAD_TRACK_LOOK_AROUND);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void behaviourTrackingPatrolEnemyUpdate(void) {
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        actorAllocBoneRotations(2, 1);
        behaviourSetAnimIds(0x1F8, 0x1F8, 0x1F9);
    }
    actorPatrolFollowerUpdate(0x1FA, 0, 0);
    actorTrackBoneTowardTarget((gCurrentActor->state == ENEMY_CHASE) ? HEAD_TRACK_PLAYER : HEAD_TRACK_LOOK_AROUND);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void actorFollowLinkedNodeFadeUpdate(void) {
    Actor *linked;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->sub4->scaleX = 0.05f;
        gCurrentActor->sub4->scaleZ = 0.05f;
        gCurrentActor->sub4->scaleY = 2.0f;
        gCurrentActor->flags |= 0x400;
    }
    switch (gCurrentActor->state) {
        case LINKED_FADE_FOLLOW:
            linked = gCurrentActor->parentActor;
            if (linked == NULL || (linked->contactFlags & 1)) {
                gCurrentActor->state = LINKED_FADE_OUT;
                gCurrentActor->flags &= ~0x8000;
            } else {
                actorGetNodePos(linked, 2, &gCurrentActor->x, &gCurrentActor->y, &gCurrentActor->z);
                gCurrentActor->roll = gCurrentActor->parentActor->roll;
            }
            break;
        case LINKED_FADE_OUT:
            if (gCurrentActor->alpha >= 0xB) {
                gCurrentActor->alpha -= 0xA;
            } else {
                actorDespawn(gCurrentActor);
            }
            break;
    }
    gCurrentActor->yaw = gPlayerSlots->camYawInt & 0xFFF;
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void actorSpawnLinkedFollower(void) {
    actorSpawn(0x118, 0xC0);
    gSpawnedActor->parentActor = gCurrentActor;
    gSpawnedActor->drawDistance = 0x7D0;
}

void behaviourDropInEnemyUpdate(void) {
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gBehaviourAnimState->flags |= 0x200;
        behaviourSetAnimIds(0x2F4, 0x2F4, 0x2F4);
        if (gCurrentActor->y != gCurrentActor->floorY) {
            gCurrentActor->state = DROP_IN_ENEMY_DESCEND;
            actorScriptStart(gCurrentActor, 0x2F8);
            actorSpawnLinkedFollower();
        }
    }
    if ((gActorGlobalState.bossFightPhase == 9 || gActorGlobalState.damaged != 0) && gCurrentActor->state != ENEMY_DYING) {
        behaviourCalculateDamageForce(gActorGlobalState.targetActor, 0x2F7);
        actorSetTargetSpeed(gCurrentActor, 0);
        gCurrentActor->speedXZ = -200.0f;
    } else if (gActorGlobalState.bossFightPhase == 4) {
        gCurrentActor->interactionType = 2;
        behaviourSpawnExplosionAndSound(0x2F6, ENEMY_ATTACK, gActorGlobalState.targetActor);
        gCurrentActor->speedXZ *= 2;
        gBehaviourWorkState->timer = 0x1F4;
    }
    switch (gCurrentActor->state) {
        case DROP_IN_ENEMY_DESCEND:
            actorMoveWithinZone(ENEMY_STAND, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0x4202, 0.0f);
            if (gCurrentActor->subState != 0) {
                actorSetDefaultState(0x2F4);
            }
            break;
        case ENEMY_ATTACK:
            actorMoveWithinZone(ENEMY_STAND, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0x4300, 0.0f);
            gCurrentActor->yaw += gBehaviourWorkState->timer;
            if (gBehaviourWorkState->timer >= 0x15) {
                gBehaviourWorkState->timer -= 0x14;
            } else {
                gBehaviourWorkState->timer = 0;
                gCurrentActor->moveYaw = gCurrentActor->yaw;
            }
            if (gCurrentActor->subState != 0 && gBehaviourWorkState->timer == 0) {
                gCurrentActor->interactionType = 1;
                actorSetDefaultState(0x2F4);
            }
            break;
        case DROP_IN_ENEMY_IDLE:
            switch (gCurrentActor->subState) {
                case DROP_IN_IDLE_START:
                    actorSetTargetSpeed(gCurrentActor, 0);
                    actorScriptStart(gCurrentActor, 0x2F5);
                    gCurrentActor->subState++;
                case DROP_IN_IDLE_SLOW:
                    actorMoveWithinZone(ENEMY_STAND, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0x4200, 0.0f);
                    if (gCurrentActor->speedXZ < 1.0f) {
                        gCurrentActor->subState++;
                    }
                    break;
                case DROP_IN_IDLE_END:
                    actorSetDefaultState(0x2F4);
                    break;
            }
            break;
        case ENEMY_WANDER:
            if ((randomNonNegative() >> 15) % 1000 >= 0x3E4) {
                if (gCurrentActor->contactFlags & 1) {
                    gCurrentActor->state = DROP_IN_ENEMY_IDLE;
                    gCurrentActor->subState = 0;
                }
            }
        default:
            actorPatrolFollowerUpdate(0, 1, 0);
            break;
    }
    currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void behaviourProximityChaseEnemyUpdate(void) {
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gBehaviourAnimState->flags |= 0x40;
        gBehaviourAnimState->animId1 = 0x31A;
    }
    switch (gCurrentActor->state) {
        case ENEMY_STAND:
        case ENEMY_WANDER:
            if (actorIsTargetWithinDistance(0x12C) != 0) {
                actorScriptStart(gCurrentActor, 0x31A);
                gCurrentActor->state = ENEMY_CHASE;
                gCurrentActor->subState = 0;
            }
            break;
        case ENEMY_LURK:
            if (gCurrentActor->sub4->animId != 0x319) {
                gCurrentActor->state = ENEMY_CHASE;
                gCurrentActor->subState = 0;
            } else if (actorIsTargetWithinDistance(0x64) != 0) {
                actorScriptStart(gCurrentActor, 0x31B);
                gCurrentActor->state = PROXIMITY_CHASE_POP_UP;
                gCurrentActor->subState = 0;
            }
            break;
        case PROXIMITY_CHASE_POP_UP:
            if (gCurrentActor->sub4->animId == 0x31A) {
                gCurrentActor->state = ENEMY_CHASE;
                gCurrentActor->subState = 0;
            }
            break;
        case ENEMY_CHASE:
            if (gCurrentActor->sub4->animId == 0x31A && gCurrentActor->sub4->model->frame > 4.0f) {
                actorMoveWithinZone(gCurrentActor->state, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0, 0.0f);
            }
            if (actorIsTargetWithinDistance(0x12C) == 0) {
                actorScriptStart(gCurrentActor, 0x31C);
                gCurrentActor->state = ENEMY_STAND;
                gCurrentActor->subState = 0;
            }
            break;
        default:
            behaviourUpdateContactAndState(0x31A);
            break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}
