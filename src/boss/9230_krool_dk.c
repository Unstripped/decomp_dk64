#include "common.h"
#include "actor.h"
#include "boss.h"
#include "proto/boss/3840_script.h"
#include "proto/boss/9230_krool_dk.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/936B0_projectile.h"

enum KRoolDkTargetStep {
    KROOL_DK_TARGET_LOAD = 0,
    KROOL_DK_TARGET_CYCLE = 1,
    KROOL_DK_TARGET_ANIM = 2,
    KROOL_DK_TARGET_ANIM_DONE = 4,
    KROOL_DK_TARGET_HOLD = 5
};

enum KRoolDkShockwaveStep {
    KROOL_DK_SHOCKWAVE_LOAD = 0,
    KROOL_DK_SHOCKWAVE_AIM = 1,
    KROOL_DK_SHOCKWAVE_SHOOT = 3,
    KROOL_DK_SHOCKWAVE_COOLDOWN = 4
};

enum KRoolDkOp {
    KROOL_DK_OP_ANIM_WAIT = 0,
    KROOL_DK_OP_BEGIN = 30,
    KROOL_DK_OP_SHOCKWAVE = 40,
    KROOL_DK_OP_LAUNCH_TARGET = 41,
    KROOL_DK_OP_LAUNCH_TARGET_ONCE = 42,
    KROOL_DK_OP_RESET_LAUNCHERS = 43,
    KROOL_DK_OP_SHOCKWAVE_BURST = 44,
    KROOL_DK_OP_HIT = 49
};

enum KRoolDkHitStep {
    KROOL_DK_HIT_KNOCKBACK = 0,
    KROOL_DK_HIT_BACK_START = 1,
    KROOL_DK_HIT_BACK_MOVE = 2,
    KROOL_DK_HIT_NEXT_PHASE = 3
};

enum KRoolDkDefeatStep {
    KROOL_DK_DEFEAT_START = 0,
    KROOL_DK_DEFEAT_WAIT = 1
};

enum KRoolDkAnimStep {
    KROOL_DK_ANIM_START = 0,
    KROOL_DK_ANIM_END = 2
};

extern const u8 D_80036660[24];
extern const u8 D_80036678[14];
extern const u8 D_80036688[17];
extern const u8 D_8003669C[14];

const u8 *sKRoolDkPhaseScripts[4] = { D_80036660, D_80036678, D_80036688, D_8003669C };

// K. Rool (DK phase) actor: component 2 (0x178) is the script state.
typedef struct BossKRoolDkActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ BossScriptState *scriptState;
} BossKRoolDkActor;

extern Actor *gCurrentActor;
extern Actor *gSpawnedActor;
extern Actor *gPrimaryPlayerActor;
extern PlayerState *gActivePlayerState;

void bossKRoolDkStep(void) {
    BossScriptState *scriptState;
    s32 pad40;
    const u8 *scriptOpcodes;

    scriptState = ((BossKRoolDkActor *)gCurrentActor)->scriptState;
    scriptOpcodes = sKRoolDkPhaseScripts[scriptState->phase];
    behaviourFrameBegin();
    bossRoundFrame(scriptOpcodes);
    if (!(gCurrentActor->flags & 0x10)) {
        camSetSecondTarget(gCamActor, 0, 0);
        gCurrentActor->segmentFlags = 5;
        gCurrentActor->state = KROOL_DK_OP_BEGIN;
        gCurrentActor->subState = 0;
        gCurrentActor->floorNodeId = 1;
    }
    switch (gCurrentActor->state) {
    case KROOL_DK_OP_RESET_LAUNCHERS:
        csSendActorMessagePayload(1, 0);
        csSendActorMessagePayload(2, 0);
        csSendActorMessagePayload(3, 0);
        csSendActorMessagePayload(4, 0);
        gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
        gCurrentActor->subState = 0;
        break;
    case KROOL_DK_OP_BEGIN:
        scriptState->phase = 0;
        scriptState->scriptPos = 0;
        gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
        gCurrentActor->subState = 0;
        gCurrentActor->speedXZ = gBehaviourExtraState->targetSpeed;
        break;
    case KROOL_DK_OP_ANIM_WAIT:
        switch (gCurrentActor->subState) {
        case KROOL_DK_ANIM_START:
            actorScriptStart(gCurrentActor, 0x3EA);
            gCurrentActor->subState++;
            break;
        case KROOL_DK_ANIM_END:
            gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
            gCurrentActor->subState = 0;
            break;
        }
        break;
    case KROOL_DK_OP_LAUNCH_TARGET:
    case KROOL_DK_OP_LAUNCH_TARGET_ONCE:
        actorTurnTowardActorYaw(0xA, gPrimaryPlayerActor);
        if (gActorGlobalState.bossFightPhase == 4) {
            csSendActorMessagePayload(gActivePlayerState->hitActorId, 1);
            if (scriptState->phase == 3) {
                gCurrentActor->state = BOSS_OP_DEFEATED;
                gCurrentActor->subState = 0;
            } else {
                behaviourSpawnExplosionAndSound(0x3EE, KROOL_DK_OP_HIT, gPrimaryPlayerActor);
                camStartPath(gCurrentActor, 1, 1);
                gCurrentActor->speedXZ *= 0.7;
            }
        } else if (gActorGlobalState.bossFightPhase == 2 && gCurrentActor->subState > 0) {
            actorScriptStart(gCurrentActor, 0);
            gCurrentActor->state = KROOL_DK_OP_ANIM_WAIT;
            gCurrentActor->subState = 0;
        } else if (gPrimaryPlayerActor->state != 0x42 && gPrimaryPlayerActor->state != 0x44 && gCurrentActor->subState > 0) {
            actorScriptStart(gCurrentActor, 0);
            gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
            gCurrentActor->subState = 0;
        } else {
            switch (gCurrentActor->subState) {
            case KROOL_DK_TARGET_LOAD:
                scriptState->byteVars[0] = scriptOpcodes[scriptState->scriptPos++];
                scriptState->byteVars[1] = scriptOpcodes[scriptState->scriptPos++];
                gCurrentActor->subState++;
                /* fallthrough */
            case KROOL_DK_TARGET_CYCLE:
                gBehaviourWorkState->timer = scriptState->byteVars[0];
                gCurrentActor->subState++;
                /* fallthrough */
            case KROOL_DK_TARGET_ANIM:
                gCurrentActor->interactionType = 1;
                actorScriptStart(gCurrentActor, 0x3EC);
                gCurrentActor->subState++;
                break;
            case KROOL_DK_TARGET_ANIM_DONE:
                if (gBehaviourWorkState->timer != 0) {
                    gBehaviourWorkState->timer--;
                    gCurrentActor->subState = KROOL_DK_TARGET_ANIM;
                } else {
                    gCurrentActor->interactionType = 2;
                    actorScriptStart(gCurrentActor, 0x3E9);
                    gBehaviourWorkState->timer = scriptState->byteVars[1];
                    gCurrentActor->subState++;
                }
                break;
            case KROOL_DK_TARGET_HOLD:
                if (gBehaviourWorkState->timer != 0) {
                    gBehaviourWorkState->timer--;
                } else if (gCurrentActor->state == KROOL_DK_OP_LAUNCH_TARGET_ONCE) {
                    gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
                    gCurrentActor->subState = 0;
                } else {
                    gCurrentActor->subState = KROOL_DK_TARGET_CYCLE;
                }
                break;
            }
        }
        break;
    case KROOL_DK_OP_SHOCKWAVE:
    case KROOL_DK_OP_SHOCKWAVE_BURST:
        actorTurnTowardActorYaw(0xA, gPrimaryPlayerActor);
        if (gPrimaryPlayerActor->state == 0x42 && gCurrentActor->subState > 0) {
            actorScriptStart(gCurrentActor, 0);
            gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
            gCurrentActor->subState = 0;
        } else {
            switch (gCurrentActor->subState) {
            case KROOL_DK_SHOCKWAVE_LOAD:
                scriptState->byteVars[0] = scriptOpcodes[scriptState->scriptPos++];
                gCurrentActor->subState++;
                /* fallthrough */
            case KROOL_DK_SHOCKWAVE_AIM:
                if (camIsCutsceneActive() == 0) {
                    gBehaviourWorkState->timer = scriptState->byteVars[0];
                    gBehaviourWorkState->countdown = 9;
                    actorScriptStart(gCurrentActor, 0x3E7);
                    gCurrentActor->subState++;
                }
                break;
            case KROOL_DK_SHOCKWAVE_SHOOT:
                if (gCurrentActor->state == KROOL_DK_OP_SHOCKWAVE || (gCurrentActor->state == KROOL_DK_OP_SHOCKWAVE_BURST && (gBehaviourWorkState->countdown % 3) == 0)) {
                    projectileSpawnWithShockwave(0xB8, 0.14f, 0x64, 0xFF, 0x96, 3, scriptState->phase * 0.01 + 1.04, 0.0f, 0.0f, 0.0f);
                    sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x25A, 0xFF, 0x7F, 1, 0, 0.3f, 0);
                    controllerAnimSetStateIfChanged(gSpawnedActor, 0x4F9, 0.0f, 0.0f);
                    scriptSetActorRampTarget(gSpawnedActor, 0.5f, 0.0f);
                }
                if (gCurrentActor->state == KROOL_DK_OP_SHOCKWAVE || (gCurrentActor->state == KROOL_DK_OP_SHOCKWAVE_BURST && gBehaviourWorkState->countdown == 0)) {
                    gCurrentActor->subState++;
                } else {
                    gBehaviourWorkState->countdown--;
                    break;
                }
                /* fallthrough */
            case KROOL_DK_SHOCKWAVE_COOLDOWN:
                if (gBehaviourWorkState->timer != 0) {
                    gBehaviourWorkState->timer--;
                } else if (scriptState->loopPos != 0) {
                    gCurrentActor->subState = KROOL_DK_SHOCKWAVE_AIM;
                } else {
                    gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
                    gCurrentActor->subState = 0;
                }
                break;
            }
        }
        break;
    case KROOL_DK_OP_HIT:
        switch (gCurrentActor->subState) {
        case KROOL_DK_HIT_KNOCKBACK:
            actorMoveWithinZone(0, 0.0f, 0.0f, 0x4310, 0.0f);
            break;
        case KROOL_DK_HIT_BACK_START:
            gCurrentActor->speedXZ = -40.0f;
            gCurrentActor->subState++;
            /* fallthrough */
        case KROOL_DK_HIT_BACK_MOVE:
            actorMoveWithinZone(0, 0.0f, 0.0f, 0x4310, 0.0f);
            break;
        case KROOL_DK_HIT_NEXT_PHASE:
            actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed);
            scriptState->scriptPos = 0;
            scriptState->loopPos = 0;
            scriptState->phase++;
            scriptOpcodes = sKRoolDkPhaseScripts[scriptState->phase];
            actorScriptStart(gCurrentActor, 0x3E3);
            gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
            gCurrentActor->subState = 0;
            break;
        }
        break;
    case BOSS_OP_DEFEATED:
        switch (gCurrentActor->subState) {
        case KROOL_DK_DEFEAT_START:
            actorScriptStart(gCurrentActor, 0);
            camStartPath(gCurrentActor, 2, 1);
            gCurrentActor->subState++;
            break;
        case KROOL_DK_DEFEAT_WAIT:
            if (currentActorTestClearFlag() != 0) {
                screenSetTransitionFadeType(SCREEN_FADE_BLACK);
                mapRequestTransition(MAP_KROOL_FIGHT_DIDDY, 0);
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

const u8 D_80036660[24] = {
    0x00, 0x54, 0x6C, 0x51, 0x03, 0xE4, 0x41, 0x00, 0x28, 0x3C, 0x28, 0x3C, 0x28, 0x3C, 0x5F, 0x00,
    0x2B, 0x4F, 0x28, 0x78, 0x29, 0x03, 0x78, 0x50,
};

const u8 D_80036678[14] = { 0x28, 0x05, 0x51, 0x03, 0xE4, 0x41, 0x00, 0x4F, 0x28, 0x14, 0x29, 0x04, 0x2D, 0x50 };

const u8 D_80036688[17] = {
    0x28, 0x05, 0x51, 0x03, 0xE4, 0x41, 0x00, 0x4F, 0x2C, 0x0F, 0x2A, 0x02, 0x14, 0x29, 0x04, 0x28,
    0x50,
};

const u8 D_8003669C[14] = { 0x28, 0x05, 0x51, 0x03, 0xE4, 0x41, 0x00, 0x4F, 0x2C, 0x0A, 0x29, 0x06, 0x1E, 0x50 };
