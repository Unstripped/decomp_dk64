#include "common.h"
#include "compiler/ido/memory.h"
#include "actor.h"
#define PROTO_SKIP_behaviourUpdateContactAndState // ORIG: hides the one-parameter prototype; the target passes a1 = sel (move a1,a0 at 0xa28) that the owner never reads (12E800 homes only a0 at 0x1ce0), see the declaration below
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/BB300_enemy_pulse.h"

enum PulseSkidStep {
    PULSE_SKID_START = 0,
    PULSE_SKID_SWAY = 1,
    PULSE_SKID_END = 2
};

enum PulseIdleStep {
    PULSE_IDLE_START = 0,
    PULSE_IDLE_PLAYING = 1,
    PULSE_IDLE_END = 2
};

enum PulseEnemyState {
    PULSE_ENEMY_SKID = 20
};

enum PulseDyingStep {
    PULSE_DYING_SLIDE = 0,
    PULSE_DYING_DROP = 1,
    PULSE_DYING_AIRBORNE = 2,
    PULSE_DYING_SPAWN_CHASER = 3,
    PULSE_DYING_FADE = 4,
    PULSE_DYING_GONE = 5
};

enum PulsePhase {
    PULSE_PHASE_IDLE = 0,
    PULSE_PHASE_RISE = 1,
    PULSE_PHASE_FALL = 2
};

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;

// The pulsing actor kinds' second component (PulseState, actor.h) sits behind the pointer at 0x178.
typedef struct PulseActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ PulseState *pulse;
} PulseActor;

extern Actor *gSpawnedActor;
extern s16 gDefaultActorTerminalSpeedY;
extern f32 gDefaultActorGravity;


void actorUpdatePulseIntensity(u8 active) {
    PulseState *p = ((PulseActor *)gCurrentActor)->pulse;
    s32 pad1;
    BoneRotation *q = gCurrentActor->sub4->boneRotations;
    s32 pad2;
    f32 f;
    f32 x;

    if (!active) {
        p->intensity += -p->intensity * 0.2;
        p->phase = PULSE_PHASE_IDLE;
    } else {
        switch (p->phase) {
            case PULSE_PHASE_IDLE:
                p->phase = PULSE_PHASE_RISE;
                break;
            case PULSE_PHASE_RISE:
                p->intensity += 0x32;
                if (p->intensity >= 0xCE) {
                    p->intensity = 0xFF;
                    p->phase = PULSE_PHASE_FALL;
                }
                break;
            case PULSE_PHASE_FALL:
                p->intensity -= 0x50;
                if (p->intensity >= 0x64 && p->intensity < 0xB4) {
                    sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x16C, 0xFF, 0xA0, 6);
                }
                if (p->intensity < 0x50) {
                    p->intensity = 0;
                    p->phase = PULSE_PHASE_IDLE;
                }
                break;
        }
    }
    x = (u32)p->intensity / 255.0;
    f = 8000.0f * x;
    q->rotX = (u32)-f;
    q[1].bone = 3;
    q++;
    q->weight = 0x7F;
    q->rotX = (u32)f;
    q->rotY = 0;
    q->rotZ = 0;
}

void behaviourUpdateContactAndState(); // ORIG: target loads a1 = sel before the two-argument call (lbu a0,340(s0) at 0xa20, move a1,a0 at 0xa28, default branch at 0xa34 to jal at 0xf70 in behaviourPulseEnemyUpdate) while the owner never reads a1 (12E800 0x1ccc homes only a0, sw a0,64(sp) at 0x1ce0): the original TU had no prototype in scope

void behaviourPulseEnemyDeathChaserUpdate(void) {
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gBehaviourWorkState->acceleration = gBehaviourWorkState->acceleration * 2;
        gBehaviourWorkState->timer = 0xD2;
        gBehaviourWorkState->moveYawRate = gBehaviourWorkState->moveYawRate * 1.5;
        gBehaviourWorkState->turnRate = gBehaviourWorkState->turnRate * 1.5;
    }
    if (gBehaviourWorkState->timer != 0) {
        gBehaviourWorkState->timer--;
    }
    if (gBehaviourWorkState->timer % 30 == 0) {
        gBehaviourWorkState->moveYawRate--;
        gBehaviourWorkState->turnRate--;
    }
    if (gActorGlobalState.bossFightPhase == 4) {
        actorKnockbackFromAttacker(-0x96);
    }
    if (gBehaviourWorkState->timer == 0 || gActorGlobalState.bossFightPhase == 9 || gActorGlobalState.damaged != 0) {
        sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x3B2, 0xFF, 0x7F, 0x1E);
        sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x3B7, 0xFF, 0x7F, 0x1E);
        effectSpawnRing();
        actorDespawn(gCurrentActor);
    }
    if (gCurrentActor->state == ENEMY_CHASE) {
        actorMoveWithinZone(ENEMY_CHASE, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0x200, 0.0f);
    } else {
        behaviourUpdateContactAndState(0x237);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void behaviourPulseEnemySpawnDeathChaser(s16 speed, s16 angle) {
    if (actorSpawn(0xD3, 0x24) != 0) {
        gSpawnedActor->state = ENEMY_CHASE;
        actorScriptStart(gSpawnedActor, 0x237);
        gSpawnedActor->yaw = angle;
        gSpawnedActor->moveYaw = gSpawnedActor->yaw;
        actorCopyPoseAndScale(gSpawnedActor, gCurrentActor, gCurrentActor->sub4->scaleY);
        gSpawnedActor->floorY = gCurrentActor->floorY;
        gSpawnedActor->accelY = gDefaultActorGravity;
        gSpawnedActor->terminalSpeedY = gDefaultActorTerminalSpeedY;
        gSpawnedActor->speedXZ = 0.0f;
        actorSetTargetSpeed(gCurrentActor, speed * 1.25);
        memcpy(gSpawnedActor->customState, gCurrentActor->customState, 0x3C);
    }
}

extern s32 gCurrentMap;

void behaviourPulseEnemyUpdate(s32 aggroRange) {
    PulseState *p;
    s16 diff;
    u8 near;
    Actor *tgt;
    s32 sel;

    p = ((PulseActor *)gCurrentActor)->pulse;
    if (gCurrentActor->moveYaw < gCurrentActor->yaw) {
        diff = gCurrentActor->yaw - gCurrentActor->moveYaw;
    } else {
        diff = gCurrentActor->moveYaw - gCurrentActor->yaw;
    }
    near = ((gCurrentActor->x - gBehaviourTargetActor->x) * (gCurrentActor->x - gBehaviourTargetActor->x) + (gCurrentActor->z - gBehaviourTargetActor->z) * (gCurrentActor->z - gBehaviourTargetActor->z)) < 2500.0f;
    if (!(gCurrentActor->flags & 0x10)) {
        gBehaviourAnimState->nearTurnSpeedScale = 1.0f;
        actorAllocBoneRotations(2, 2);
        gCurrentActor->speedXZ = gBehaviourExtraState->targetSpeed;
    }
    if ((gActorGlobalState.bossFightPhase == 9 || gActorGlobalState.damaged != 0) && gCurrentActor->state != ENEMY_DYING) {
        tgt = gActorGlobalState.targetActor;
        gCurrentActor->speedY = 200.0f;
        behaviourCalculateDamageForce(tgt, 0x236);
        if ((tgt != NULL && tgt->actorType == 0x29) || (gCurrentMap == 0x10 && gBehaviourExtraState->id < 0x11)) {
            gBehaviourWorkState->flags |= 1;
        }
    }
    sel = gCurrentActor->state;
    if (sel == ENEMY_CHASE && gCurrentActor->speedXZ > 90.0f && diff >= 0x1F5 && diff < 0xE0C) {
        diff = gCurrentActor->moveYaw - gCurrentActor->yaw;
        if (diff < 0 || diff >= 0x801) {
            p->yawSway = 0x8C;
        } else {
            p->yawSway = -0x8C;
        }
        actorSetBehaviourState(PULSE_ENEMY_SKID, 0xA, 0x235);
        sel = gCurrentActor->state;
    }
    switch (sel) {
    case PULSE_ENEMY_SKID:
        switch (gCurrentActor->subState) {
        case PULSE_SKID_START:
            gBehaviourWorkState->timer = 0x1E;
            gCurrentActor->subState++;
            break;
        case PULSE_SKID_SWAY:
            if (gBehaviourWorkState->timer != 0) {
                gCurrentActor->yaw += p->yawSway;
                p->yawSway += -p->yawSway * 0.01;
                gBehaviourWorkState->timer--;
                if (!(gFrameCounter & 3)) {
                    behaviourSpawnDropParticle();
                }
            } else {
                gCurrentActor->subState = PULSE_SKID_END;
            }
            break;
        case PULSE_SKID_END:
            sfxStopSlotSound(gCurrentActor, 0);
            actorSetBehaviourState(ENEMY_WANDER, gBehaviourExtraState->targetSpeed, 0x232);
            gCurrentActor->moveYaw = gCurrentActor->yaw;
            break;
        }
        actorTrackBoneTowardTarget(HEAD_TRACK_FORWARD);
        actorUpdatePulseIntensity(0);
        actorMoveWithinZone(gCurrentActor->state, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0x300, 0.0f);
        break;
    case ENEMY_WANDER:
        if ((randomNonNegative() >> 15) % 1000 >= 0x3E3) {
            gCurrentActor->state = ENEMY_IDLE_ANIM;
            gCurrentActor->subState = 0;
        }
    /* fallthrough */
    case ENEMY_FLEE:
    case ENEMY_CHASE:
        currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
        actorTrackBoneTowardTarget(gCurrentActor->state == ENEMY_WANDER ? 2 : 0);
        actorUpdatePulseIntensity(near);
        actorMoveWithinZone(gCurrentActor->state, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0x400, 0.0f);
        break;
    case ENEMY_PATROL_LOOP:
    case ENEMY_PATROL_PINGPONG:
    case ENEMY_FLEE_TO_POINT:
    case ENEMY_SEARCH:
        currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
        actorTrackBoneTowardTarget(gCurrentActor->state == ENEMY_SEARCH ? 2 : 3);
        actorUpdatePulseIntensity(0);
        actorMoveWithinZone(gCurrentActor->state, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0x400, 0.0f);
        break;
    case ENEMY_IDLE_ANIM:
        currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
        actorUpdatePulseIntensity(0);
        actorMoveWithinZone(gCurrentActor->state, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 2, 0.0f);
        switch (gCurrentActor->subState) {
        case PULSE_IDLE_PLAYING:
            break;
        case PULSE_IDLE_START:
            actorSetTargetSpeed(gCurrentActor, 0);
            actorScriptStart(gCurrentActor, 0x234);
            gCurrentActor->subState++;
            break;
        case PULSE_IDLE_END:
            actorSetBehaviourState(ENEMY_WANDER, gBehaviourExtraState->targetSpeed, 0x232);
            break;
        }
        break;
    case ENEMY_DYING:
        switch (gCurrentActor->subState) {
        case PULSE_DYING_SLIDE:
            actorMoveWithinZone(ENEMY_DYING, 0.0f, 0.0f, 0x20, 0.0f);
            break;
        case PULSE_DYING_DROP:
            sfxSpawnTableNodes(gCurrentActor);
            gCurrentActor->speedY = 100.0f;
            gCurrentActor->subState++;
        /* fallthrough */
        case PULSE_DYING_AIRBORNE:
            actorMoveWithinZone(ENEMY_DYING, 0.0f, 0.0f, 0x20, 0.0f);
            break;
        case PULSE_DYING_SPAWN_CHASER:
            if (gBehaviourWorkState->flags & 1) {
                gCurrentActor->subState++;
            } else {
                behaviourPulseEnemySpawnDeathChaser(gBehaviourExtraState->chaseSpeed, mathAngleBetweenPoints2D(gBehaviourTargetActor->x, gBehaviourTargetActor->z, gCurrentActor->x, gCurrentActor->z));
                gCurrentActor->subState = PULSE_DYING_GONE;
            }
            break;
        case PULSE_DYING_FADE:
            behaviourFadeOutWithinZone(5);
            break;
        case PULSE_DYING_GONE:
            gCurrentActor->state = ENEMY_DEAD;
            break;
        }
        break;
    case ENEMY_SPIN_RISE:
        gBehaviourWorkState->flags |= 1;
    /* fallthrough */
    default:
        behaviourUpdateContactAndState(0x232, sel);
        break;
    }
    sel = gCurrentActor->state;
    switch (sel) {
    case ENEMY_DYING:
    case ENEMY_DEAD:
        break;
    case ENEMY_PATROL_LOOP:
    case ENEMY_PATROL_PINGPONG:
        patrolPathStep(gCurrentActor->state, 1);
    /* fallthrough */
    default:
        enemyAggroStateUpdate(aggroRange, 0x232, 0x233);
        break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void behaviourPulseEnemyVulnerableUpdate(void) {
    behaviourFrameBegin();
    behaviourPulseEnemyUpdate(0x2710);
}

void behaviourPulseEnemyExplosiveOnlyUpdate(void) {
    behaviourFrameBegin();
    if (gActorGlobalState.bossFightPhase == 4) {
        actorKnockbackFromAttacker(-0x64);
    }
    behaviourPulseEnemyUpdate(0x2710);
}

void behaviourPulseEnemyProjectileOnlyUpdate(void) {
    behaviourFrameBegin();
    if (gActorGlobalState.bossFightPhase == 4) {
        actorKnockbackFromAttacker(-0x64);
    }
    behaviourPulseEnemyUpdate(0x2710);
}
