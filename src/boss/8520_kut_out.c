#include "common.h"
#include "actor.h"
#include "proto/boss/8520_kut_out.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/166A0_random.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/8CA50_anim_list.h"
#include "proto/global/B1F60_enemy_patrol.h"

enum KutOutShrinkStep {
    KUT_OUT_SHRINK_START = 0,
    KUT_OUT_SHRINK_SPIN_UP = 1,
    KUT_OUT_SHRINK_SPIN_DOWN = 2,
    KUT_OUT_SHRINK_HIDDEN = 3
};

enum KutOutOp {
    KUT_OUT_OP_INTRO = 30,
    KUT_OUT_OP_FIGHT = 39,
    KUT_OUT_OP_SHRINK = 40
};

enum KutOutIntroStep {
    KUT_OUT_INTRO_WAIT_CUE = 0,
    KUT_OUT_INTRO_HOLD = 1,
    KUT_OUT_INTRO_DESCEND = 2,
    KUT_OUT_INTRO_FINISH = 3
};

enum KutOutFightStep {
    KUT_OUT_FIGHT_SPAWN_GHOSTS = 0,
    KUT_OUT_FIGHT_WAIT_GHOSTS = 1,
    KUT_OUT_FIGHT_EXPOSED = 2,
    KUT_OUT_FIGHT_LASER_WINDUP = 3,
    KUT_OUT_FIGHT_FIRE_LASER = 4
};
s16 mathAngleBetweenPoints2D(f32, f32, f32, f32);

extern Actor *gCurrentActor;
extern Actor *gSpawnedActor;

Actor *spawnNodeSpawnById(s16, s16, s16, s16, s16, s16, s16);

void bossKutOutSpawnGhost(s16 actorType, s16 distance, s16 angle) {
    f32 pad;
    f32 sinVal;
    f32 fArg1;

    sinVal = mathSinF(angle);
    fArg1 = distance;
    spawnNodeSpawnById(
        actorType,
        sinVal * fArg1 + gCurrentActor->x,
        gBehaviourExtraState->y,
        mathCosF(angle) * fArg1 + gCurrentActor->z,
        0, 0, 0
    );
    gSpawnedActor->terminalSpeedY *= 2;
    gSpawnedActor->drawDistance = 0x7D0;
}



u16 camStartPath(void *, s16, u8);

void bossKutOutSpawnGhosts(void) {
    bossKutOutSpawnGhost(2, ((randomNonNegative() >> 15) % 100) + 300, (randomNonNegative() >> 15) % 4096);
    bossKutOutSpawnGhost(3, ((randomNonNegative() >> 15) % 100) + 300, (randomNonNegative() >> 15) % 4096);
    bossKutOutSpawnGhost(4, ((randomNonNegative() >> 15) % 100) + 300, (randomNonNegative() >> 15) % 4096);

    if (!(gBehaviourWorkState->flags & 0x8000)) {
        gBehaviourWorkState->flags |= 0x8000;
        camStartPath(gSpawnedActor, 2, 1);
    }
}


void bossAnimFrameBounceInit(animSlot)
u8 animSlot;
{
    gBehaviourWorkState->animBounceState = 2;
    animSetLoopLimit(gCurrentActor, animSlot, 1);
    animSetFinished(gCurrentActor, animSlot, 1);
    animSetFrameAndSubframe(gCurrentActor, animSlot, gBehaviourWorkState->animBounceState & 0xF, 0.0f);
}

void bossAnimFrameBounceStep(void) {
    u16 directionBit = 0;
    u8 directionFlag;
    u8 val;
    directionFlag = gBehaviourWorkState->animBounceState & 0x80;
    val = gBehaviourWorkState->animBounceState & 0xF;
    if (directionFlag) {
        val += 1;
        if (val >= 2) {
            directionFlag = 0;
        } else {
            directionBit = 0x8000;
        }
    } else {
        val -= 1;
        if (val <= 0) {
            directionFlag = 0x80;
        } else {
            directionBit = 0x8000;
        }
    }
    animSetFrameAndSubframe(gCurrentActor, 0, (s16)val, 0.0f);
    animSetFrameAndSubframe(gCurrentActor, 1, (s16)val, 0.0f);
    gBehaviourWorkState->animBounceState = directionBit | val | directionFlag;
}



void projectileGetTargetCoords(void *, s32);
void projectileAimAndSpawn(s16, s16, f32, f32, f32, f32, f32, Actor *);

void bossKutOutFireLaser(void) {
    projectileGetTargetCoords(gCurrentActor, 1);
    projectileAimAndSpawn(
        0x116,
        ((randomNonNegative() >> 15) % 3) + 1,
        1.0f,
        gBehaviourTargetActor->x,
        gBehaviourTargetActor->y + (f32)gBehaviourTargetActor->eyeHeight,
        gBehaviourTargetActor->z,
        300.0f,
        gCurrentActor
    );
}

typedef struct BossSwayState {
    s16 offset;
    s16 amplitude;
    s16 phase;
} BossSwayState;

// Kut Out actor with its sway-state component (the first pointer after Actor, 0x178).
typedef struct BossKutOutActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ BossSwayState *sway;
} BossKutOutActor;






void behaviourFrameBegin(void);
void tagBarrelSpawnActorSmokePuffs(u8, u8);
void behaviourCalculateDamageForce(Actor *, s32);
void actorSetUniformScale(void *, f32);
void actorScriptStart(void *, s32);
s16 sfxPlayAtPositionPooled(f32, f32, f32, s16, u8, s16, u8, u8, f32, u8);
s32 currentActorTestClearFlag(void);
void actorSetTargetSpeed(void *, s32);
void camSetSecondTarget(Actor *, s16, s16);
s16 mathAngleEaseToward(s16, s16, f32);
u8 spawnNodeHasActor(u8);
u8 camIsCutsceneActive(void);
void behaviourSpawnPuffParticle(void);
u32 actorMoveWithinZone(u8, f32, f32, u16, f32);


void bossKutOutStep(void) {
    BossSwayState *swayState;

    swayState = ((BossKutOutActor *)gCurrentActor)->sway;
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        bossAnimFrameBounceInit(0);
        bossAnimFrameBounceInit(1);
        gBehaviourAnimState->shadowScale = 2.5f;
        gBehaviourAnimState->flags &= 0xFFF7;
        gBehaviourAnimState->flags |= 0x200;
        gCurrentActor->flags |= 0x400;
        gCurrentActor->interactionType = 4;
        gCurrentActor->state = KUT_OUT_OP_INTRO;
        actorSetUniformScale(gCurrentActor, 2.0 * gCurrentActor->sub4->scaleX);
        actorSpawnLinkedFollower();
    }
    if (((gActorGlobalState.bossFightPhase == 9) || (gActorGlobalState.damaged != 0)) && (gCurrentActor->state != ENEMY_DYING)) {
        if (flagGet(0xF7, 0) != 0) {
            tagBarrelSpawnActorSmokePuffs(0, 1);
            gCurrentActor->state = ENEMY_DEAD;
        } else {
            camStartPath(gCurrentActor, 6, 1);
            gCurrentActor->speedY = 200.0f;
            behaviourCalculateDamageForce(gActorGlobalState.targetActor, 0x2F7);
        }
    }
    switch (gCurrentActor->state) {
    case KUT_OUT_OP_SHRINK:
        switch (gCurrentActor->subState) {
        case KUT_OUT_SHRINK_START:
            camStartPath(gCurrentActor, 8, 1);
            actorScriptStart(gCurrentActor, 0);
            controllerAnimSetStateIfChanged(gCurrentActor, 0x589, 0.0f, 0.0f);
            gBehaviourWorkState->timer = 0;
            gCurrentActor->subState = KUT_OUT_SHRINK_SPIN_UP;
            gCurrentActor->collisionMode = 1;
            sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x2FC, 0xFF, 0x7F, 0, 0, 0.0f, 0);
        case KUT_OUT_SHRINK_SPIN_UP:
            gBehaviourWorkState->timer += 8;
            if (gBehaviourWorkState->timer >= 0x259) {
                gCurrentActor->subState = KUT_OUT_SHRINK_SPIN_DOWN;
            }
            gCurrentActor->y += 2.0f;
            gCurrentActor->yaw += gBehaviourWorkState->timer;
            actorSetUniformScale(gCurrentActor, ((0.3 - gCurrentActor->sub4->scaleY) * 0.05) + gCurrentActor->sub4->scaleY);
            break;
        case KUT_OUT_SHRINK_SPIN_DOWN:
            gBehaviourWorkState->timer -= 0x14;
            if (gBehaviourWorkState->timer < 0) {
                gBehaviourWorkState->timer = 0;
            }
            gCurrentActor->yaw += gBehaviourWorkState->timer;
            if (currentActorTestClearFlag() != 0) {
                gCurrentActor->subState = KUT_OUT_SHRINK_HIDDEN;
                gCurrentActor->flags &= ~4;
            }
            break;
        case KUT_OUT_SHRINK_HIDDEN:
            if (currentActorTestClearFlag() != 0) {
                gCurrentActor->eyeHeight = 0xA;
                gBehaviourWorkState->animBounceState |= 0x8000;
                gCurrentActor->interactionType = 1;
                gCurrentActor->state = ENEMY_CHASE;
                actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->chaseSpeed);
                gCurrentActor->collisionMode = 0x24;
                actorScriptStart(gCurrentActor, 0x2F4);
            }
            break;
        }
        break;
    case KUT_OUT_OP_INTRO:
        switch (gCurrentActor->subState) {
        case KUT_OUT_INTRO_WAIT_CUE:
            if (currentActorTestClearFlag() != 0) {
                gBehaviourWorkState->animBounceState |= 0x8000;
                gCurrentActor->subState = KUT_OUT_INTRO_HOLD;
            }
            break;
        case KUT_OUT_INTRO_DESCEND:
            if ((gCurrentActor->y - gCurrentActor->floorY) > 300.0f) {
                gCurrentActor->y -= 10.0f;
            } else {
                gBehaviourWorkState->animBounceState |= 0x8000;
                gCurrentActor->subState = KUT_OUT_INTRO_FINISH;
            }
            break;
        case KUT_OUT_INTRO_FINISH:
            if (currentActorTestClearFlag() != 0) {
                gCurrentActor->state = KUT_OUT_OP_FIGHT;
                gCurrentActor->subState = 0;
                camSetSecondTarget(gCamActor, 0, 0);
            }
            break;
        }
        break;
    case KUT_OUT_OP_FIGHT:
        gCurrentActor->yaw = mathAngleEaseToward(gCurrentActor->yaw, mathAngleBetweenPoints2D(gBehaviourTargetActor->x, gBehaviourTargetActor->z, gCurrentActor->x, gCurrentActor->z), 8.0f);
        switch (gCurrentActor->subState) {
        case KUT_OUT_FIGHT_SPAWN_GHOSTS:
            bossKutOutSpawnGhosts();
            gCurrentActor->subState = KUT_OUT_FIGHT_WAIT_GHOSTS;
            break;
        case KUT_OUT_FIGHT_WAIT_GHOSTS:
            if ((spawnNodeHasActor(2) == 0) && (spawnNodeHasActor(3) == 0) && (spawnNodeHasActor(4) == 0)) {
                gCurrentActor->subState = KUT_OUT_FIGHT_EXPOSED;
                gBehaviourWorkState->timer = 0x96;
                gBehaviourWorkState->animBounceState |= 0x8000;
                gCurrentActor->interactionType = 8;
                actorScriptStart(gCurrentActor, 0x2FA);
            }
            if ((camIsCutsceneActive() == 0) && ((randomNonNegative() >> 15) % 1000 >= 0x3E4)) {
                actorScriptStart(gCurrentActor, 0x2FD);
                gCurrentActor->subState = KUT_OUT_FIGHT_LASER_WINDUP;
            }
            break;
        case KUT_OUT_FIGHT_EXPOSED:
            if ((gBehaviourWorkState->timer != 0) && (gActorGlobalState.bossFightPhase != 4)) {
                gBehaviourWorkState->timer -= 1;
            } else {
                if (gActorGlobalState.bossFightPhase == 4) {
                    actorScriptStart(gCurrentActor, 0x2FC);
                    behaviourSpawnPuffParticle();
                    swayState->amplitude = 0x96;
                    swayState->phase = 0x800;
                    gCurrentActor->moveYaw = gCurrentActor->yaw;
                    if (gCurrentActor->health == 1) {
                        gCurrentActor->state = KUT_OUT_OP_SHRINK;
                        gCurrentActor->subState = 0;
                    }
                }
                gCurrentActor->interactionType = 4;
                gBehaviourWorkState->animBounceState |= 0x8000;
                gCurrentActor->subState = KUT_OUT_FIGHT_SPAWN_GHOSTS;
            }
            break;
        case KUT_OUT_FIGHT_FIRE_LASER:
            gCurrentActor->subState = KUT_OUT_FIGHT_WAIT_GHOSTS;
            bossKutOutFireLaser();
            break;
        }
        break;
    case ENEMY_CHASE:
        actorMoveWithinZone(0x23, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0, 0.0f);
        break;
    case ENEMY_DYING:
        actorPatrolFollowerUpdate(0x2F7, 1, 0);
        break;
    }
    if (swayState->amplitude > 0) {
        swayState->offset = mathSinF(swayState->phase) * swayState->amplitude;
        swayState->phase += 0x32;
        swayState->amplitude -= 1;
        gCurrentActor->roll = -swayState->offset;
        gCurrentActor->x = mathSinF(gCurrentActor->moveYaw) * swayState->offset + gBehaviourExtraState->x;
        gCurrentActor->z = mathCosF(gCurrentActor->moveYaw) * swayState->offset + gBehaviourExtraState->z;
        gCurrentActor->y = gBehaviourExtraState->y - sqrtf(0x1C390 - swayState->offset * swayState->offset);
    }
    if (gBehaviourWorkState->animBounceState & 0x8000) {
        bossAnimFrameBounceStep();
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

