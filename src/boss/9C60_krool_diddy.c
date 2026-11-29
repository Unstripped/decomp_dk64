#include "common.h"
#include "actor.h"
#include "boss.h"
#include "proto/boss/3840_script.h"
#include "proto/boss/9C60_krool_diddy.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/936B0_projectile.h"

enum KRoolDiddyOp {
    KROOL_DIDDY_OP_ANIM_WAIT = 0,
    KROOL_DIDDY_OP_BEGIN = 30,
    KROOL_DIDDY_OP_START_ANIM = 39,
    KROOL_DIDDY_OP_FIRE = 40,
    KROOL_DIDDY_OP_DETACH = 41,
    KROOL_DIDDY_OP_MODELS_ON = 44,
    KROOL_DIDDY_OP_HIT = 49
};

enum KRoolDiddyHitStep {
    KROOL_DIDDY_HIT_START = 0,
    KROOL_DIDDY_HIT_CUE_ANIM = 1,
    KROOL_DIDDY_HIT_CUE_ATTACH = 2,
    KROOL_DIDDY_HIT_CUE_DONE = 3,
    KROOL_DIDDY_HIT_NEXT_PHASE = 4
};

enum KRoolDiddyFireStep {
    KROOL_DIDDY_FIRE_LOAD = 0,
    KROOL_DIDDY_FIRE_AIM = 1,
    KROOL_DIDDY_FIRE_SHOOT = 3,
    KROOL_DIDDY_FIRE_RECOVER = 5,
    KROOL_DIDDY_FIRE_RESTORE = 7,
    KROOL_DIDDY_FIRE_COOLDOWN = 8
};

enum KRoolDiddyDetachStep {
    KROOL_DIDDY_DETACH_START = 0,
    KROOL_DIDDY_DETACH_END = 2
};

enum KRoolDiddyDefeatStep {
    KROOL_DIDDY_DEFEAT_START = 0,
    KROOL_DIDDY_DEFEAT_WAIT = 1
};

enum KRoolDiddyAnimStep {
    KROOL_DIDDY_ANIM_START = 0,
    KROOL_DIDDY_ANIM_TURN = 1,
    KROOL_DIDDY_ANIM_END = 2
};

extern const u8 D_80036750[23];
extern const u8 D_80036768[9];
extern const u8 D_80036774[9];
extern const u8 D_80036780[9];

const u8 *sKRoolDiddyPhaseScripts[4] = { D_80036750, D_80036768, D_80036774, D_80036780 };
u8 D_80035A70[6] = { 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F }; // unreferenced

// K. Rool (Diddy phase) actor: component 1 (0x174) is gBehaviourWorkState, component 2 the script state.
typedef struct BossKRoolDiddyActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ BossScriptState *scriptState;
} BossKRoolDiddyActor;

extern Actor *gCurrentActor;
extern Actor *gSpawnedActor;

extern Actor *gPrimaryPlayerActor;

void bossAttachActor(void) {
    BossScriptState *scriptState = ((BossKRoolDiddyActor *)gCurrentActor)->scriptState;

    actorSpawn(0xDD, 0xE3);
    gSpawnedActor->flags |= 0x400;
    gSpawnedActor->parentActor = gCurrentActor;
    scriptState->linkedActor = gSpawnedActor;
    actorCopyPoseAndScale(gSpawnedActor, gCurrentActor, gCurrentActor->sub4->scaleY);
}

void bossUpdateAttachment(void) {
    actorCopyPoseAndScale(gCurrentActor, gCurrentActor->parentActor, gCurrentActor->sub4->scaleY);
    gCurrentActor->sub4->speed = gCurrentActor->parentActor->sub4->speed;
    if (gCurrentActor->sub4->model->animId == 0x675 && gCurrentActor->sub4->model->speed == 0.0f) {
        actorDespawn(gCurrentActor);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void bossDespawnEntities(void) {
    s16 i;
    Actor *actor;

    for (i = 0; i < gActiveActorCount; i++) {
        actor = gActiveActors[i].actor;
        if (actor->actorType == 0xAA) {
            actorDespawn(actor);
        }
    }
}

void bossKRoolDiddyStep(void) {
    BossScriptState *scriptState;
    const u8 *scriptOpcodes;
    s32 pad34;
    f32 projectileScale;

    scriptState = ((BossKRoolDiddyActor *)gCurrentActor)->scriptState;
    scriptOpcodes = sKRoolDiddyPhaseScripts[scriptState->phase];
    projectileScale = (gPrimaryPlayerActor->contactFlags & 1) ? 0.7 : 1.0;
    behaviourFrameBegin();
    bossRoundFrame(scriptOpcodes);
    if (!(gCurrentActor->flags & 0x10)) {
        camSetSecondTarget(gCamActor, 0, 0);
        gCurrentActor->segmentFlags = 5;
        gCurrentActor->state = KROOL_DIDDY_OP_BEGIN;
        gCurrentActor->subState = 0;
        gCurrentActor->floorNodeId = 1;
        actorScriptStart(gCurrentActor, 0x3E3);
        actorAllocBoneRotations(2, 1);
    }
    if (gCurrentActor->state != KROOL_DIDDY_OP_FIRE) {
        actorTrackBoneTowardTarget(HEAD_TRACK_FORWARD);
    }
    switch (gCurrentActor->state) {
    case KROOL_DIDDY_OP_BEGIN:
        scriptState->phase = 0;
        scriptState->scriptPos = 0;
        gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
        gCurrentActor->subState = 0;
        gCurrentActor->speedXZ = gBehaviourExtraState->targetSpeed;
        break;
    case KROOL_DIDDY_OP_START_ANIM:
        actorScriptStart(gCurrentActor, 0x3E1);
        gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
        gCurrentActor->subState = 0;
        break;
    case KROOL_DIDDY_OP_MODELS_ON:
        switch (gCurrentActor->subState) {
        case BOSS_HOLD_LOAD:
            gBehaviourWorkState->timer = 0x14;
            gCurrentActor->subState++;
            break;
        case BOSS_HOLD_COUNT:
            actorTurnTowardActorYaw(0xA, gPrimaryPlayerActor);
            if (gBehaviourWorkState->timer != 0) {
                gBehaviourWorkState->timer--;
            } else {
                csModelStateSetFirstByte((scriptState->phase * 2) + 8, 0xA);
                csModelStateSetFirstByte((scriptState->phase * 2) + 9, 0xA);
                gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
                gCurrentActor->subState = 0;
            }
            break;
        }
        break;
    case KROOL_DIDDY_OP_ANIM_WAIT:
        switch (gCurrentActor->subState) {
        case KROOL_DIDDY_ANIM_START:
            actorScriptStart(gCurrentActor, 0x3EA);
            gCurrentActor->subState++;
            break;
        case KROOL_DIDDY_ANIM_TURN:
            actorTurnTowardActorYaw(0xA, gPrimaryPlayerActor);
            break;
        case KROOL_DIDDY_ANIM_END:
            gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
            gCurrentActor->subState = 0;
            break;
        }
        break;
    case KROOL_DIDDY_OP_FIRE:
        switch (gCurrentActor->subState) {
        case KROOL_DIDDY_FIRE_LOAD:
            scriptState->byteVars[0] = scriptOpcodes[scriptState->scriptPos++];
            scriptState->byteVars[1] = scriptOpcodes[scriptState->scriptPos++];
            gCurrentActor->subState++;
            /* fallthrough */
        case KROOL_DIDDY_FIRE_AIM:
            if (camIsCutsceneActive() == 0) {
                gBehaviourWorkState->timer = scriptState->byteVars[0];
                actorScriptStart(gCurrentActor, 0x3EF);
                gCurrentActor->subState++;
            }
            break;
        case KROOL_DIDDY_FIRE_SHOOT:
            gCurrentActor->segmentFlags = 6;
            projectileGetTargetCoords(gCurrentActor, 4);
            projectileSpawnNodeEntry(0xAA, 1, gCurrentActor->sub4->scaleY, 0, scriptState->byteVars[1] * projectileScale, 0.0f, gCurrentActor);
            gCurrentActor->subState++;
            break;
        case KROOL_DIDDY_FIRE_RECOVER:
            actorScriptStart(gCurrentActor, 0x3F0);
            gCurrentActor->subState++;
            break;
        case KROOL_DIDDY_FIRE_RESTORE:
            gCurrentActor->segmentFlags = 5;
            gCurrentActor->subState++;
            /* fallthrough */
        case KROOL_DIDDY_FIRE_COOLDOWN:
            actorTrackBoneTowardTarget(HEAD_TRACK_PLAYER);
            if (gCurrentActor->sub4->boneRotations->rotX < 0x7FFF) {
                gCurrentActor->sub4->boneRotations->rotX = 0xFFFF;
            }
            actorTurnTowardActorYaw(0xA, gPrimaryPlayerActor);
            if (gBehaviourWorkState->timer != 0) {
                if ((gPrimaryPlayerActor->contactFlags & 1) && (gBehaviourWorkState->timer >= 0xB)) {
                    gBehaviourWorkState->timer = 0xA;
                }
                gBehaviourWorkState->timer--;
            } else {
                gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
                gCurrentActor->subState = 0;
            }
            break;
        }
        break;
    case KROOL_DIDDY_OP_DETACH:
        switch (gCurrentActor->subState) {
        case KROOL_DIDDY_DETACH_START:
            gCurrentActor->segmentFlags = 5;
            actorScriptStart(gCurrentActor, scriptState->phase ? 0x409 : 0x408);
            actorScriptExecute(gCurrentActor);
            controllerAnimSetStateIfChanged(scriptState->linkedActor, 0x675, 0.0f, 0.0f);
            gCurrentActor->subState++;
            break;
        case KROOL_DIDDY_DETACH_END:
            gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
            gCurrentActor->subState = 0;
            break;
        }
        break;
    case KROOL_DIDDY_OP_HIT:
        switch (gCurrentActor->subState) {
        case KROOL_DIDDY_HIT_START:
            gCurrentActor->segmentFlags = 5;
            actorScriptStart(gCurrentActor, 0);
            bossDespawnEntities();
            camStartPath(gCurrentActor, 1, 1);
            gCurrentActor->subState++;
            break;
        case KROOL_DIDDY_HIT_CUE_ANIM:
            if (currentActorTestClearFlag() != 0) {
                actorScriptStart(gCurrentActor, 0x403);
                gCurrentActor->subState++;
            }
            break;
        case KROOL_DIDDY_HIT_CUE_ATTACH:
            if (currentActorTestClearFlag() != 0) {
                camStartShake(gCamActor, 5, 0x14);
                if (scriptState->phase == 3) {
                    gCurrentActor->state = BOSS_OP_DEFEATED;
                    gCurrentActor->subState = 0;
                } else {
                    bossAttachActor();
                    gCurrentActor->segmentFlags = 1;
                    actorScriptStart(gCurrentActor, 0x404);
                    actorScriptExecute(gCurrentActor);
                    controllerAnimSetStateIfChanged(scriptState->linkedActor, 0x673, 0.0f, 0.0f);
                    gCurrentActor->subState++;
                }
            }
            break;
        case KROOL_DIDDY_HIT_CUE_DONE:
            if (currentActorTestClearFlag() != 0) {
                gCurrentActor->subState++;
            }
            break;
        case KROOL_DIDDY_HIT_NEXT_PHASE:
            actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed);
            scriptState->scriptPos = 0;
            scriptState->phase++;
            scriptOpcodes = sKRoolDiddyPhaseScripts[scriptState->phase];
            actorScriptStart(gCurrentActor, 0x406);
            actorScriptExecute(gCurrentActor);
            controllerAnimSetStateIfChanged(scriptState->linkedActor, 0x674, 0.0f, 0.0f);
            gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
            gCurrentActor->subState = 0;
            break;
        }
        break;
    case BOSS_OP_DEFEATED:
        switch (gCurrentActor->subState) {
        case KROOL_DIDDY_DEFEAT_START:
            gCurrentActor->yaw = mathAngleBetweenPoints2D(gBehaviourZone->entries[4].x, gBehaviourZone->entries[4].z, gCurrentActor->x, gCurrentActor->z);
            actorScriptStart(gCurrentActor, 0);
            camStartPath(gCurrentActor, 2, 1);
            gCurrentActor->subState++;
            break;
        case KROOL_DIDDY_DEFEAT_WAIT:
            if (currentActorTestClearFlag() != 0) {
                screenSetTransitionFadeType(SCREEN_FADE_BLACK);
                mapRequestTransition(MAP_KROOL_FIGHT_LANKY, 0);
                gCurrentActor->subState++;
            }
            break;
        }
        break;
    default:
        bossScriptStep(scriptOpcodes, 0x10, 0.0f);
        break;
    }
    behaviourUpdateShadowAlpha();
    if (currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame) != 0) {
        currentActorAnimTryIdleVariant(0x81, &gBehaviourWorkState->idleAnimFrame);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

const u8 D_80036750[23] = {
    0x00, 0x54, 0x6C, 0x51, 0x03, 0xE4, 0x41, 0x00, 0x00, 0x27, 0x28, 0x0A, 0x46, 0x28, 0x1E, 0x46,
    0x5F, 0x00, 0x4F, 0x28, 0x32, 0x78, 0x50,
};

const u8 D_80036768[9] = { 0x41, 0x01, 0x29, 0x2C, 0x4F, 0x28, 0x14, 0x64, 0x50 };

const u8 D_80036774[9] = { 0x41, 0x02, 0x29, 0x2C, 0x4F, 0x28, 0x0A, 0x5A, 0x50 };

const u8 D_80036780[9] = { 0x41, 0x03, 0x29, 0x2C, 0x4F, 0x28, 0x0A, 0x5A, 0x50 };
