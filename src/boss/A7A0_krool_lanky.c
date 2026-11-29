#include "common.h"
#include "actor.h"
#include "boss.h"
#include "proto/boss/3840_script.h"
#include "proto/boss/9C60_krool_diddy.h"
#include "proto/boss/A7A0_krool_lanky.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/EFDC0_player_state_enter.h"

enum KRoolLankyOp {
    KROOL_LANKY_OP_ANIM_WAIT = 0,
    KROOL_LANKY_OP_BEGIN = 30,
    KROOL_LANKY_OP_CHASE_TARGET = 43,
    KROOL_LANKY_OP_RESUME_PATROL = 44,
    KROOL_LANKY_OP_HIT = 49
};

enum KRoolLankyHitStep {
    KROOL_LANKY_HIT_START = 0,
    KROOL_LANKY_HIT_HOLD = 1,
    KROOL_LANKY_HIT_NEXT_PHASE = 2
};

enum KRoolLankyDefeatStep {
    KROOL_LANKY_DEFEAT_START = 0,
    KROOL_LANKY_DEFEAT_WAIT = 1
};

enum KRoolLankyChaseStep {
    KROOL_LANKY_CHASE_START = 0,
    KROOL_LANKY_CHASE_ACCELERATE = 2,
    KROOL_LANKY_CHASE_FOLLOW = 3
};

enum KRoolLankyAnimStep {
    KROOL_LANKY_ANIM_START = 0,
    KROOL_LANKY_ANIM_END = 2
};

extern const u8 D_80036840[14];
extern const u8 D_80036850[5];

const u8 *bossKRoolLankyPhaseScripts[4] = { D_80036840, D_80036850, D_80036850, D_80036850 };

// K. Rool (Lanky phase) actor: component 1 (0x174) is gBehaviourWorkState, component 2 the script state.
typedef struct BossKRoolLankyActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ BossScriptState *scriptState;
} BossKRoolLankyActor;

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;

void bossResetMinions(Actor *excludeActor) {
    s16 i;
    Actor *actor;

    for (i = 0; i < gActiveActorCount; i++) {
        actor = gActiveActors[i].actor;
        if ((excludeActor == NULL || actor != excludeActor) && actor->actorType == 0xDE) {
            actor->flags &= ~0x8000;
            actor->state = 1;
            actor->subState = 0;
        }
    }
}

void bossPhaseTick(void) {
    Actor *other;

    if (!(gCurrentActor->flags & 0x10)) {
        bossResetMinions(gCurrentActor);
        gCurrentActor->yawSpeed = 0x258;
        gCurrentActor->collisionMode = 2;
    }
    if (gPrimaryPlayerActor->state != 0x67) {
        if (gCurrentActor->yawSpeed != 0) {
            gCurrentActor->yawSpeed--;
        } else {
            gCurrentActor->flags &= ~0x8000;
            gCurrentActor->state = 1;
            gCurrentActor->subState = 0;
        }
    }
    if (((gActorGlobalState.damaged != 0) || (gActorGlobalState.bossFightPhase == 9)) &&
        ((other = gActorGlobalState.targetActor)->state == 0x2B) &&
        (other->subState == 3)) {
        gCurrentActor->state = 1;
        gCurrentActor->subState = 0;
        gCurrentActor->parentActor->state = 0x64;
        gCurrentActor->parentActor->subState = 0;
        other->subState = 0;
        other->state = 0x31;
    }
    if (gCurrentActor->state == 1) {
        gCurrentActor->collisionMode = 1;
        gCurrentActor->alpha -= 10;
        if (gCurrentActor->alpha < 0) {
            actorDespawn(gCurrentActor);
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void bossKRoolLankySetAnim(s32 scriptId, s16 animId) {
    BossScriptState *scriptState = ((BossKRoolLankyActor *)gCurrentActor)->scriptState;

    actorScriptStart(gCurrentActor, scriptId);
    actorScriptExecute(gCurrentActor);
    controllerAnimSetState(scriptState->linkedActor, animId, 0.0f, 6.0f);
}

void bossKRoolLankyRunTowardPlayer(void) {
    BossScriptState *scriptState = ((BossKRoolLankyActor *)gCurrentActor)->scriptState;

    bossKRoolLankySetAnim(0x406, 0x674);
    actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed + (scriptState->phase * 10) + 15);
}

void bossKRoolLankyStep(void) {
    BossScriptState *scriptState;
    const u8 *scriptOpcodes;

    scriptState = ((BossKRoolLankyActor *)gCurrentActor)->scriptState;
    scriptOpcodes = bossKRoolLankyPhaseScripts[scriptState->phase];
    behaviourFrameBegin();
    bossRoundFrame(scriptOpcodes);
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->segmentFlags = 1;
        gCurrentActor->state = KROOL_LANKY_OP_BEGIN;
        gCurrentActor->subState = 0;
        gCurrentActor->floorNodeId = 1;
        actorAllocBoneRotations(2, 1);
        bossAttachActor();
        gCurrentActor->accelY = 0.0f;
    }
    if ((gPrimaryPlayerActor->state == 0x48) && !(gBehaviourWorkState->flags & 0x8000)) {
        camStartPath(gCurrentActor, 0, 1);
        gBehaviourWorkState->flags |= 0x8000;
    }
    if ((camIsPlayingPath(0) == 0) && (camIsPlayingPath(1) == 0) && ((gPrimaryPlayerActor->state != 0x67) || (gCurrentActor->state != BOSS_OP_PATROL))) {
        switch (gCurrentActor->state) {
        case KROOL_LANKY_OP_CHASE_TARGET:
            switch (gCurrentActor->subState) {
            case KROOL_LANKY_CHASE_START:
                actorSetTargetSpeed(gCurrentActor, 0);
                camStartPath(gPrimaryPlayerActor, 9, 1);
                bossKRoolLankySetAnim(0x3F5, 0x679);
                gCurrentActor->subState++;
                break;
            case KROOL_LANKY_CHASE_ACCELERATE:
                actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->chaseSpeed);
                bossKRoolLankySetAnim(0x3F4, 0x678);
                gCurrentActor->subState++;
                break;
            case KROOL_LANKY_CHASE_FOLLOW:
                if (gActorGlobalState.heavyHitReceived != 0) {
                    gCurrentActor->state = KROOL_LANKY_OP_HIT;
                    gCurrentActor->subState = 0;
                } else if (gActorGlobalState.bossFightPhase == 2) {
                    bossResetMinions(NULL);
                    gCurrentActor->state = KROOL_LANKY_OP_RESUME_PATROL;
                    gCurrentActor->subState = 0;
                }
                actorMoveWithinZone(0x23, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0, 0.0f);
                break;
            }
            break;
        case KROOL_LANKY_OP_RESUME_PATROL:
            if (gCurrentActor->subState == 0) {
                playerStateQueueCallback(0x36, gCurrentActor, 0);
                bossKRoolLankyRunTowardPlayer();
                gCurrentActor->state = BOSS_OP_PATROL;
                gCurrentActor->subState = 0;
            }
            break;
        case KROOL_LANKY_OP_BEGIN:
            scriptState->phase = 0;
            scriptState->scriptPos = 0;
            gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
            gCurrentActor->subState = 0;
            break;
        case KROOL_LANKY_OP_ANIM_WAIT:
            switch (gCurrentActor->subState) {
            case KROOL_LANKY_ANIM_START:
                bossKRoolLankySetAnim(0x3F5, 0x679);
                gCurrentActor->subState++;
                break;
            case KROOL_LANKY_ANIM_END:
                bossKRoolLankyRunTowardPlayer();
                gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
                gCurrentActor->subState = 0;
                actorSetCollisionRadius(gPrimaryPlayerActor, gPrimaryPlayerActor->collision->scaledRadius * 2);
                actorOrNodeFlags(gPrimaryPlayerActor, 6, 1);
                actorOrNodeFlags(gPrimaryPlayerActor, 7, 1);
                actorOrNodeFlags(gPrimaryPlayerActor, 8, 1);
                actorOrNodeFlags(gPrimaryPlayerActor, 9, 1);
                actorOrNodeFlags(gPrimaryPlayerActor, 0xA, 1);
                actorOrNodeFlags(gPrimaryPlayerActor, 0xB, 1);
                break;
            }
            break;
        case KROOL_LANKY_OP_HIT:
            switch (gCurrentActor->subState) {
            case KROOL_LANKY_HIT_START:
                if (scriptState->phase == 3) {
                    gCurrentActor->state = BOSS_OP_DEFEATED;
                    gCurrentActor->subState = 0;
                } else {
                    actorScriptStart(gCurrentActor, 0x3F2);
                    actorScriptStart(scriptState->linkedActor, 0x3F1);
                    actorSetTargetSpeed(gCurrentActor, 0);
                    gCurrentActor->subState++;
                }
                break;
            case KROOL_LANKY_HIT_HOLD:
                actorMoveWithinZone(0, 0.0f, 0.0f, 0x310, 0.0f);
                break;
            case KROOL_LANKY_HIT_NEXT_PHASE:
                bossResetMinions(NULL);
                bossKRoolLankyRunTowardPlayer();
                scriptState->scriptPos = 0;
                scriptState->phase++;
                scriptOpcodes = bossKRoolLankyPhaseScripts[scriptState->phase];
                gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
                gCurrentActor->subState = 0;
                break;
            }
            break;
        case BOSS_OP_DEFEATED:
            switch (gCurrentActor->subState) {
            case KROOL_LANKY_DEFEAT_START:
                actorDespawn(scriptState->linkedActor);
                actorScriptStart(gCurrentActor, 0);
                camStartPath(gCurrentActor, 5, 1);
                gCurrentActor->subState++;
                break;
            case KROOL_LANKY_DEFEAT_WAIT:
                if (currentActorTestClearFlag() != 0) {
                    screenSetTransitionFadeType(SCREEN_FADE_BLACK);
                    mapRequestTransition(MAP_KROOL_FIGHT_TINY, 0);
                    gCurrentActor->subState++;
                }
                break;
            }
            break;
        default:
            bossScriptStep(scriptOpcodes, 0x10, 0.0f);
            break;
        }
    } else if (gCurrentActor->sub4->animId == 0x406) {
        scriptSetActorRampTarget(gCurrentActor, 0.0f, 0.0f);
    }
    behaviourUpdateShadowAlpha();
    if (currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame) != 0) {
        currentActorAnimTryIdleVariant(0x81, &gBehaviourWorkState->idleAnimFrame);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

const u8 D_80036840[14] = { 0x54, 0x6C, 0x00, 0x41, 0x01, 0x41, 0x02, 0x5F, 0x01, 0x4F, 0x4B, 0x00, 0x07, 0x50 };

const u8 D_80036850[5] = { 0x4F, 0x4B, 0x00, 0x07, 0x50 };
