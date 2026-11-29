#include "common.h"
#include "actor.h"
#include "boss.h"
#include "sched.h"
#include "proto/boss/3840_script.h"
#include "proto/boss/C920_krool_chunky.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/61AA0_render_caches.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/A2F10.h"
#include "proto/global/CC800_player_setup.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/EFDC0_player_state_enter.h"

enum KRoolChunkyRopeStep {
    KROOL_CHUNKY_ROPE_START = 0,
    KROOL_CHUNKY_ROPE_TURN = 1,
    KROOL_CHUNKY_ROPE_BACK_START = 2,
    KROOL_CHUNKY_ROPE_BACK = 3,
    KROOL_CHUNKY_ROPE_TURN_AROUND = 4
};

enum KRoolChunkyOp {
    KROOL_CHUNKY_OP_ANIM_WAIT = 0,
    KROOL_CHUNKY_OP_BEGIN = 30,
    KROOL_CHUNKY_OP_ROPE_TURN = 39,
    KROOL_CHUNKY_OP_TAUNT = 40,
    KROOL_CHUNKY_OP_FIGHT = 41
};

enum KRoolChunkyFightStep {
    KROOL_CHUNKY_FIGHT_HOLD = 0,
    KROOL_CHUNKY_FIGHT_SETUP = 1,
    KROOL_CHUNKY_FIGHT_APPROACH_START = 3,
    KROOL_CHUNKY_FIGHT_APPROACH = 4,
    KROOL_CHUNKY_FIGHT_HIT_WINDOW_OPEN = 5,
    KROOL_CHUNKY_FIGHT_HIT_WINDOW = 6,
    KROOL_CHUNKY_FIGHT_HIT_PLAYER = 7,
    KROOL_CHUNKY_FIGHT_WAIT_CAM = 8,
    KROOL_CHUNKY_FIGHT_NEXT_PHASE = 9,
    KROOL_CHUNKY_FIGHT_RESUME = 10
};

enum KRoolChunkyDefeatStep {
    KROOL_CHUNKY_DEFEAT_START = 0,
    KROOL_CHUNKY_DEFEAT_WAIT = 1
};

enum KRoolChunkyAnimStep {
    KROOL_CHUNKY_ANIM_START = 0,
    KROOL_CHUNKY_ANIM_END = 2
};

// K. Rool (Chunky phase) actor: component 1 (0x174) is gBehaviourWorkState, component 2 the script state.
typedef struct BossKRoolChunkyActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ BossScriptState *scriptState;
} BossKRoolChunkyActor;

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;
extern PlayerState *gActivePlayerState;

extern PlayerStruct *gPlayerSlots;

void bossKRoolChunkySetupFight(BossScriptState *unused) {
    gActivePlayerState->transformTimer = 1;
    bossSetCannonsVisible(1);
    gCurrentActor->collisionMode = 0x24;
    playerStateQueueCallback(PLAYER_CALLBACK_LOCK_MOVEMENT, gCurrentActor, 0);
    zoneEntryGetPosition(1, 8, &gCurrentActor->x, &gCurrentActor->y, &gCurrentActor->z);
    gBehaviourWorkState->targetX = gCurrentActor->x;
    gBehaviourWorkState->targetY = gCurrentActor->y;
    gBehaviourWorkState->targetZ = gCurrentActor->z;
    zoneEntryGetPosition(1, 0x20, &gPrimaryPlayerActor->x, &gPrimaryPlayerActor->y, &gPrimaryPlayerActor->z);
    gPrimaryPlayerActor->yaw = mathAngleBetweenPoints2D(gCurrentActor->x, gCurrentActor->z, gPrimaryPlayerActor->x, gPrimaryPlayerActor->z);
    gCurrentActor->moveYaw = gCurrentActor->yaw = gPrimaryPlayerActor->yaw + 0x800;
    actorScriptStart(gCurrentActor, 0x3F9);
    if (camIsCutsceneActive() != 0) {
        camEndPath(gCamActor);
    }
    camSetTarget(gCamActor, gPrimaryPlayerActor, CAM_MODE_TARGET, 0x800, 0x5A, 0, 0x46, 0x64, 0x3A, 0, 0.3f);
}

void bossKRoolChunkyResetPhase(BossScriptState *scriptState) {
    bossSetCannonsVisible(0);
    gActivePlayerState->stateFlags2 = 0;
    if (gPrimaryPlayerActor->state != PLAYER_STATE_DEATH) {
        playerResumeLocomotion(gPrimaryPlayerActor);
    }
    camReturnToFollow(gCamActor, gPrimaryPlayerActor);
    gActivePlayerState->scaleChangeRate = 0.01f;
    csModelStateSetFirstByte(0xB, (scriptState->phase < 1) ? 0 : 4);
    csModelStateSetFirstByte(0xC, (scriptState->phase < 2) ? 0 : 4);
    csModelStateSetFirstByte(0xD, (scriptState->phase < 3) ? 0 : 4);
    csModelStateSetFirstByte(0xE, (scriptState->phase < 4) ? 0 : 4);
    csModelStateSetFirstByte(0xA, 0xA);
}

void bossKRoolChunkyInterpolatePosition(f32 stepRate) {
    gCurrentActor->x = (gPrimaryPlayerActor->x - gBehaviourWorkState->targetX) * gCurrentActor->splineT + gBehaviourWorkState->targetX;
    gCurrentActor->y = (gPrimaryPlayerActor->y - gBehaviourWorkState->targetY) * gCurrentActor->splineT + gBehaviourWorkState->targetY;
    gCurrentActor->z = (gPrimaryPlayerActor->z - gBehaviourWorkState->targetZ) * gCurrentActor->splineT + gBehaviourWorkState->targetZ;
    gCurrentActor->splineT += stepRate;
    if (gCurrentActor->splineT > 0.8) {
        gCurrentActor->splineT = 0.8;
    }
}

void bossKRoolChunkyOscillateSway(void) {
    s32 pad[1];
    f32 sinOffset;
    sinOffset = mathSinF(gCurrentActor->splineT * 10240.0);
    gCurrentActor->x += (80.0f * mathSinF(gCurrentActor->yaw + 0x400)) * sinOffset;
    sinOffset = mathSinF(gCurrentActor->splineT * 10240.0);
    gCurrentActor->z += (80.0f * mathCosF(gCurrentActor->yaw + 0x400)) * sinOffset;
}

void bossKRoolChunkyPlayTauntSfx(void) {
    gBehaviourWorkState->flags |= 1;
    sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x2E2, 0xFF, 0x65, 0, 0, 0.0f, 0);
}

extern const u8 sKRoolChunkyScriptPhase0[];
extern const u8 sKRoolChunkyScriptLate[];

// C920's .data (0x80035AC0-0x80035AF4; the TU ends here, DAA0's data starts 16-aligned at 0x80035B00)
const u8 *sKRoolChunkyPhaseScripts[4] = { sKRoolChunkyScriptPhase0, sKRoolChunkyScriptLate, sKRoolChunkyScriptLate, sKRoolChunkyScriptLate };
u8 sKRoolChunkyPathGroupState[4] = { 3, 0, 2, 1 };
f32 sKRoolChunkyPhaseApproachRate[4] = { 0.015f, 0.025f, 0.03f, 0.01f };
f32 sKRoolChunkyPhaseRampTarget[4] = { 1.0f, 1.3f, 1.8f, 0.7f };

void bossKRoolChunkyStep(void) {
    BossScriptState *scriptState;
    const u8 *scriptOpcodes;
    s16 waypointCoords[3];

    scriptState = ((BossKRoolChunkyActor *)gCurrentActor)->scriptState;
    scriptOpcodes = sKRoolChunkyPhaseScripts[scriptState->phase];
    behaviourFrameBegin();
    bossRoundFrame(scriptOpcodes);
    if (!(gCurrentActor->flags & 0x10)) {
        camSetSecondTarget(gCamActor, 0, 0);
        gCurrentActor->segmentFlags = 5;
        gCurrentActor->state = KROOL_CHUNKY_OP_BEGIN;
        gCurrentActor->subState = 0;
        gCurrentActor->floorNodeId = 0;
        actorAllocBoneRotations(2, 1);
        gCurrentActor->attachMode = 0;
        gCurrentActor->flags &= ~0x8000;
        playerSetLargeModeScale(0.45f);
        bossSetCannonsVisible(0);
        flagSet(0x5F, 0, 2);
    }
    if (gBehaviourWorkState->flags & 1) {
        gCurrentActor->alpha -= (scriptState->phase > 0) ? 10 : 5;
        if (gCurrentActor->alpha < 0) {
            gCurrentActor->alpha = 0;
            gBehaviourWorkState->flags &= ~1;
        }
    } else if (gCurrentActor->state != KROOL_CHUNKY_OP_FIGHT && (gActivePlayerState->stateFlags & 0x40) && gCurrentActor->alpha < 0xFF) {
        if (!(gBehaviourWorkState->flags & 0x8000)) {
            camStartPath(gCurrentActor, 2, 1);
            gBehaviourWorkState->flags |= 0x8000;
        } else {
            csSendActorMessagePayload(2, 0);
        }
        gCurrentActor->alpha += 5;
        if (gCurrentActor->alpha >= 0x100) {
            gCurrentActor->alpha = 0xFF;
        }
    }
    if (gPlayerSlots->sizeMode != PLAYER_SIZE_NORMAL && (gCurrentActor->state == BOSS_OP_PATROL || gCurrentActor->state == KROOL_CHUNKY_OP_ROPE_TURN)) {
        gCurrentActor->collisionMode = 1;
        actorSetTargetSpeed(gCurrentActor, 0);
        gCurrentActor->state = KROOL_CHUNKY_OP_FIGHT;
        gCurrentActor->subState = 0;
        gCurrentActor->subState = KROOL_CHUNKY_FIGHT_SETUP;
    }
    switch (gCurrentActor->state) {
    case KROOL_CHUNKY_OP_FIGHT:
        switch (gCurrentActor->subState) {
        case KROOL_CHUNKY_FIGHT_HOLD:
            actorMoveWithinZone(0, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0x309, 0.0f);
            break;
        case KROOL_CHUNKY_FIGHT_SETUP:
            if (scriptState->phase >= 2) {
                bossKRoolChunkyPlayTauntSfx();
            }
            gCurrentActor->interactionType = 4;
            bossKRoolChunkySetupFight(scriptState);
            scriptSetActorRampTarget(gCurrentActor, sKRoolChunkyPhaseRampTarget[scriptState->phase], 0.0f);
            gCurrentActor->subState++;
            break;
        case KROOL_CHUNKY_FIGHT_APPROACH_START:
            gCurrentActor->splineT = 0.0f;
            gCurrentActor->subState++;
            /* fallthrough */
        case KROOL_CHUNKY_FIGHT_APPROACH:
            bossKRoolChunkyInterpolatePosition(sKRoolChunkyPhaseApproachRate[scriptState->phase]);
            if (scriptState->phase == 3) {
                bossKRoolChunkyOscillateSway();
            }
            break;
        case KROOL_CHUNKY_FIGHT_HIT_WINDOW_OPEN:
            gCurrentActor->subState++;
            break;
        case KROOL_CHUNKY_FIGHT_HIT_WINDOW:
            if (gActorGlobalState.bossFightPhase == 5 && gPrimaryPlayerActor->state == 0x24 && gCurrentActor->splineT > 0.79) {
                if (scriptState->phase == 3) {
                    gCurrentActor->state = BOSS_OP_DEFEATED;
                    gCurrentActor->subState = 0;
                    actorScriptStart(gPrimaryPlayerActor, 0);
                    actorScriptStart(gCurrentActor, 0);
                    camStartPath(gCurrentActor, 0x16, 1);
                    flagSet(0x1B0, 1, 0);
                } else {
                    gCurrentActor->alpha = 0xFF;
                    gCurrentActor->interactionType = 1;
                    gCurrentActor->subState = KROOL_CHUNKY_FIGHT_WAIT_CAM;
                    camStartPath(gCurrentActor, 0x17, 1);
                    actorScriptStart(gCurrentActor, 0);
                }
                csSendActorMessagePayload(2, 0xFF);
            }
            bossKRoolChunkyInterpolatePosition(sKRoolChunkyPhaseApproachRate[scriptState->phase]);
            if (scriptState->phase == 3) {
                bossKRoolChunkyOscillateSway();
            }
            break;
        case KROOL_CHUNKY_FIGHT_HIT_PLAYER:
            gCurrentActor->alpha = 0xFF;
            gActivePlayerState->surfaceTimer = 0x12C;
            camStartPath(gCurrentActor, 0x18, 1);
            csSendActorMessagePayload(2, 0xFF);
            scriptSetActorRampTarget(gCurrentActor, 1.0f, 0.0f);
            actorScriptStart(gCurrentActor, 0);
            gCurrentActor->subState = KROOL_CHUNKY_FIGHT_RESUME;
            break;
        case KROOL_CHUNKY_FIGHT_WAIT_CAM:
            if (camIsCutsceneActive() == 0) {
                gCurrentActor->subState++;
            }
            break;
        case KROOL_CHUNKY_FIGHT_NEXT_PHASE:
            scriptState->scriptPos = 0;
            scriptState->phase++;
            scriptOpcodes = sKRoolChunkyPhaseScripts[scriptState->phase];
            /* fallthrough */
        case KROOL_CHUNKY_FIGHT_RESUME:
        case 11:
        case 12:
            if (camIsCutsceneActive() == 0) {
                playerSetSizeMode(gPrimaryPlayerActor, PLAYER_SIZE_NORMAL);
                actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed);
                if (gCurrentActor->interactionType != 1) {
                    if (playerAddHealthDelta(0, -1) != 0) {
                        actorScriptStartByIndex(gPrimaryPlayerActor, 0x27);
                        gPrimaryPlayerActor->state = 0x36;
                        gPrimaryPlayerActor->subState = 0;
                    }
                    gCurrentActor->interactionType = 1;
                    scriptState->scriptPos = scriptState->loopPos;
                }
                bossKRoolChunkyResetPhase(scriptState);
                gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
                gCurrentActor->subState = 0;
                actorScriptStart(gCurrentActor, 0x3E4);
                bossKRoolChunkyPlayTauntSfx();
            }
            break;
        }
        break;
    case KROOL_CHUNKY_OP_TAUNT:
        bossKRoolChunkyPlayTauntSfx();
        gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
        gCurrentActor->subState = 0;
        break;
    case KROOL_CHUNKY_OP_ROPE_TURN:
        switch (gCurrentActor->subState) {
        case KROOL_CHUNKY_ROPE_START:
            patrolGetNextWaypointPos(&waypointCoords[2], &waypointCoords[1], &waypointCoords[0]);
            actorSetGroupState(sKRoolChunkyPathGroupState[gBehaviourAnimState->path[gBehaviourWorkState->waypointIndex & 0x7F][0] - 1], 1);
            gCurrentActor->waypointYaw = mathAngleBetweenPoints2D(waypointCoords[2], waypointCoords[0], gCurrentActor->x, gCurrentActor->z);
            if (mathAngleSignedDistance(gCurrentActor->yaw, gCurrentActor->waypointYaw) < 0) {
                actorScriptStart(gCurrentActor, 0x401);
            } else {
                actorScriptStart(gCurrentActor, 0x402);
            }
            actorSetTargetSpeed(gCurrentActor, 0);
            gCurrentActor->subState++;
            break;
        case KROOL_CHUNKY_ROPE_TURN:
            gCurrentActor->yaw = mathAngleEaseToward(gCurrentActor->yaw, gCurrentActor->waypointYaw + 0x800, 10.0f);
            actorMoveWithinZone(0, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0x309, 0.0f);
            break;
        case KROOL_CHUNKY_ROPE_BACK_START:
            gCurrentActor->moveYaw = gCurrentActor->yaw;
            gCurrentActor->speedXZ = -150.0f;
            gCurrentActor->subState++;
            /* fallthrough */
        case KROOL_CHUNKY_ROPE_BACK:
            actorMoveWithinZone(0, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0x309, 0.0f);
            break;
        case KROOL_CHUNKY_ROPE_TURN_AROUND:
            gCurrentActor->speedXZ *= -1.0f;
            gCurrentActor->yaw += 0x800;
            gCurrentActor->moveYaw = gCurrentActor->yaw;
            actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed);
            gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
            gCurrentActor->subState = 0;
            break;
        }
        break;
    case KROOL_CHUNKY_OP_BEGIN:
        scriptState->phase = 0;
        scriptState->scriptPos = 0;
        gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
        gCurrentActor->subState = 0;
        gCurrentActor->speedXZ = gBehaviourExtraState->targetSpeed;
        break;
    case KROOL_CHUNKY_OP_ANIM_WAIT:
        switch (gCurrentActor->subState) {
        case KROOL_CHUNKY_ANIM_START:
            actorScriptStart(gCurrentActor, 0x3EA);
            gCurrentActor->subState++;
            break;
        case KROOL_CHUNKY_ANIM_END:
            gCurrentActor->state = scriptOpcodes[scriptState->scriptPos++];
            gCurrentActor->subState = 0;
            break;
        }
        break;
    case BOSS_OP_DEFEATED:
        switch (gCurrentActor->subState) {
        case KROOL_CHUNKY_DEFEAT_START:
            gCurrentActor->subState++;
            break;
        case KROOL_CHUNKY_DEFEAT_WAIT:
            if (currentActorTestClearFlag() != 0) {
                gPrimaryPlayerActor->flags &= ~4;
                camStartPath(gCurrentActor, 0x1A, 1);
                gCurrentActor->subState++;
            }
            break;
        }
        break;
    default:
        bossScriptStep(scriptOpcodes, 0x19, 0.0f);
        break;
    }
    if (gCurrentActor->flags & 4) {
        billboardSetFlags(1);
        billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0x3C, 0x3C, 1, 0x12C, 0xB4, 0, 1.0f);
    }
    if (currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame) != 0) {
        currentActorAnimTryIdleVariant(0x81, &gBehaviourWorkState->idleAnimFrame);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

const u8 sKRoolChunkyScriptPhase0[24] = {
    0x00, 0x54, 0x6C, 0x5F, 0x00, 0x51, 0x03, 0xE4, 0x41, 0x00, 0x27, 0x41, 0x01, 0x27, 0x41, 0x02,
    0x27, 0x28, 0x4F, 0x4B, 0x00, 0x06, 0x27, 0x50,
};

const u8 sKRoolChunkyScriptLate[7] = { 0x28, 0x4F, 0x4B, 0x00, 0x06, 0x27, 0x50 };
