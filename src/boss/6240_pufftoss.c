#include "common.h"
#include "actor.h"
#include "boss.h"
#include "sched.h"
#include "proto/boss/3840_script.h"
#include "proto/boss/6240_pufftoss.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/13A7A0_n_sndplayer.h"
#include "proto/global/166A0_random.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/63EC0_effect_water.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/936B0_projectile.h"
#include "proto/global/9BF30_projectile_ring.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/FCCD0_slot_queue.h"

enum DragonBarrelCue {
    DRAGON_BARREL_CUE_SIZE_BARRELS = 0,
    DRAGON_BARREL_CUE_TNT = 1,
    DRAGON_BARREL_CUE_STOP = 2
};

enum PufftossSparkStep {
    PUFFTOSS_SPARK_START = 0,
    PUFFTOSS_SPARK_WINDUP = 1,
    PUFFTOSS_SPARK_EMIT = 2,
    PUFFTOSS_SPARK_SPARKLE = 3,
    PUFFTOSS_SPARK_FIRE = 5,
    PUFFTOSS_SPARK_END = 7
};

enum PufftossShotStep {
    PUFFTOSS_SHOT_LOAD = 0,
    PUFFTOSS_SHOT_AIM = 1,
    PUFFTOSS_SHOT_CHARGE = 2,
    PUFFTOSS_SHOT_FIRE = 3,
    PUFFTOSS_SHOT_FIRED = 4,
    PUFFTOSS_SHOT_NEXT = 5
};

enum PufftossOp {
    PUFFTOSS_OP_WAIT_FACING = 17,
    PUFFTOSS_OP_INTRO = 39,
    PUFFTOSS_OP_SPARK_ATTACK = 40,
    PUFFTOSS_OP_SHOCKWAVE = 41,
    PUFFTOSS_OP_LEAP = 42,
    PUFFTOSS_OP_MODEL_TRIGGER = 43,
    PUFFTOSS_OP_LEAP_CAM = 44,
    PUFFTOSS_OP_RISE = 67,
    PUFFTOSS_OP_FIRE_SHOTS = 70,
    PUFFTOSS_OP_HOLD_ANIM = 72,
    PUFFTOSS_OP_HIT_SINK = 77,
    PUFFTOSS_OP_INFLATED = 86
};

enum PufftossLeapStep {
    PUFFTOSS_LEAP_START = 0,
    PUFFTOSS_LEAP_SWIM = 1,
    PUFFTOSS_LEAP_JUMP = 2,
    PUFFTOSS_LEAP_END = 3
};

enum PufftossIntroStep {
    PUFFTOSS_INTRO_START = 0,
    PUFFTOSS_INTRO_ASLEEP = 1,
    PUFFTOSS_INTRO_WAKE = 2,
    PUFFTOSS_INTRO_AWAKE = 3,
    PUFFTOSS_INTRO_RISE_ANIM = 4,
    PUFFTOSS_INTRO_RISE = 5,
    PUFFTOSS_INTRO_SKIPPED = 6
};

enum PufftossHitStep {
    PUFFTOSS_HIT_GLOW = 1,
    PUFFTOSS_HIT_SINK = 2,
    PUFFTOSS_HIT_SUNK = 3,
    PUFFTOSS_HIT_RISE = 4,
    PUFFTOSS_HIT_FLAMES = 5,
    PUFFTOSS_HIT_SMOKE = 6,
    PUFFTOSS_HIT_END = 7
};

extern const u8 D_800362FC[12];
extern const u8 D_80036308[18];
extern const u8 D_8003631C[23];
extern const u8 D_80036334[12];
extern const u8 D_80036340[19];
extern const u8 D_80036354[52];
extern const u8 D_80036388[20];
extern const u8 D_8003639C[6];

// Per-phase scripts: row 0 in map 0xC5, row 1 elsewhere (the phase advance in bossPufftossStep always reads row 1).
const u8 *sPufftossStateScripts[2][5] = {
    { D_800362FC, D_80036308, D_8003631C, NULL, NULL },
    { D_80036334, D_80036340, D_80036354, D_80036388, D_8003639C },
};

typedef struct PufftossSwingState {
    char pad[4];
    u8 swingTimer;
    u8 pad5;
    s16 swingYaw;
    s16 swingAngle;
} PufftossSwingState;

// gCurrentActor (Puftoss) with its two components
typedef struct BossPufftossActor {
    Actor base;
    BossScriptState *scriptState;
    PufftossSwingState *swing;
} BossPufftossActor;






extern Actor *gCurrentActor;


void bossPufftossBobStep(void) {
    PufftossSwingState *swing = ((BossPufftossActor *)gCurrentActor)->swing;
    f32 sinVal;
    if (swing->swingTimer != 0) {
        swing->swingTimer--;
        sinVal = (f32)(mathSinF((s16)(((f64)swing->swingTimer / 10.0) * (swing->swingAngle - (swing->swingAngle + 0x400)) + (swing->swingAngle + 0x400))) * 20.0);
        gCurrentActor->x += sinVal * mathSinF(swing->swingYaw);
        gCurrentActor->z += sinVal * mathCosF(swing->swingYaw);
        if (swing->swingTimer == 0) {
            swing->swingAngle += 0x400;
        }
    } else if (((randomNonNegative() >> 15) % 1000) >= 941) {
        swing->swingTimer = 10;
    }
    gCurrentActor->y += 8.0 * (f64)mathSinF((s16)((f64)gFrameCounter * 200.0));
}

void bossPufftossNotifyLaser(u8 targetIndex) {
    Actor *target;
    f32 targetPos[2];

    switch (targetIndex) {
    case DRAGON_BARREL_CUE_SIZE_BARRELS:
        target = actorFindByType(ACTOR_DRAGON_BARREL_GENERATOR);
        if (target != NULL) {
            actorAppendCallbackMemcpy8(gCurrentActor, target, ACTOR_CB_VOLUME_TRIGGER, DRAGON_BARREL_GEN_SIZE_BARREL, targetPos, 0);
        }
        break;
    case DRAGON_BARREL_CUE_TNT:
        target = actorFindByType(ACTOR_DRAGON_CHUNKY_SIZE_BARREL);
        if (target != NULL) {
            actorAppendCallbackMemcpy8(gCurrentActor, target, ACTOR_CB_VOLUME_TRIGGER, 1, targetPos, 0);
        }
        target = actorFindByType(ACTOR_DRAGON_BARREL_GENERATOR);
        if (target != NULL) {
            actorAppendCallbackMemcpy8(gCurrentActor, target, ACTOR_CB_VOLUME_TRIGGER, DRAGON_BARREL_GEN_TNT, targetPos, 0);
        }
        break;
    case DRAGON_BARREL_CUE_STOP:
        target = actorFindByType(ACTOR_DRAGON_CHUNKY_SIZE_BARREL);
        if (target != NULL) {
            actorAppendCallbackMemcpy8(gCurrentActor, target, ACTOR_CB_VOLUME_TRIGGER, 1, targetPos, 0);
        }
        target = actorFindByType(ACTOR_DRAGON_BARREL_GENERATOR);
        if (target != NULL) {
            actorAppendCallbackMemcpy8(gCurrentActor, target, ACTOR_CB_VOLUME_TRIGGER, DRAGON_BARREL_GEN_STOP, targetPos, 0);
        }
        break;
    }
}

extern EffectGridAsset gEffectSpriteFireBurst;

void bossPufftossSpawnGlow(u8 sparkleInterval, f32 scale) {
    if (!(gFrameCounter & sparkleInterval)) {
        effectSetDepth(1);
        effectSetColor(0xFF, 0xD7, 0x58, 0xFF);
        effectCreateAtActorBone(&gEffectSpriteFireBurst, scale, gCurrentActor, 1, EFFECT_ANCHOR_NONE);
    }
}

extern void *gPuffSprites[];

void bossSpawnSparkles(void) {
    f32 sparkX;
    f32 sparkY;
    f32 sparkZ;
    s16 i;

    actorGetNodePos(gCurrentActor, 1, &sparkX, &sparkY, &sparkZ);
    sparkX += (f32)(((randomNonNegative() >> 15) % 80) - 40);
    sparkY += (f32)(((randomNonNegative() >> 15) % 100) + 50);
    sparkZ += (f32)(((randomNonNegative() >> 15) % 80) - 40);
    effectSetDepth(1);
    effectSetCallback(effectEaseToTargetNodeUpdate);
    effectSetSpeed((s32)gCurrentActor);
    effectSetColor(0xFF, 0xD7, 0x58, 0xFF);
    effectCreateAtPosition(&gEffectSpriteFireBurst, 1.5f, sparkX, sparkY, sparkZ);
    for (i = 0; i < 4; i++) {
        effectSetFrameDelay(2);
        effectSetCallback(effectPuffRiseUpdate);
        effectSetDepth(1);
        effectCreateAtActorBone(gPuffSprites[((randomNonNegative() >> 15) % 1000) % 3], 1.5f, gCurrentActor, ((randomNonNegative() >> 15) % 32767 % 22) + 2, EFFECT_ANCHOR_NONE);
    }
}

extern Actor *gPrimaryPlayerActor;

void bossClampPosition(Zone *zone) {
    if (!polygonContainsPoint2D((s32)gPrimaryPlayerActor->x, (s32)gPrimaryPlayerActor->z, zone)) {
        gPrimaryPlayerActor->x = gPrimaryPlayerActor->prevX;
        gPrimaryPlayerActor->z = gPrimaryPlayerActor->prevZ;
    }
}


extern const u8 sPufftossScriptData[];
extern EffectGridAsset gEffectSpriteImpactFlash;
extern f32 gDefaultActorGravity;
extern f32 gPufftossSinkAccelY;
extern s32 gCurrentMap;
extern ALBank *gSfxBank;

extern Actor *gSpawnedActor;
extern PlayerStruct *gPlayerSlots;
extern PlayerState *gActivePlayerState;


void bossPufftossStep(void) {
    BossScriptState *state;
    PufftossSwingState *swing;
    const u8 *scriptData;
    f32 prevY;
    u8 checkFloor;
    u8 updateY;
    f32 nodeX;
    f32 nodeY;
    f32 nodeZ;
    u16 roll;
    s16 sndId;
    f32 floorCheckX;
    f32 floorCheckY;
    f32 floorCheckZ;

    state = ((BossPufftossActor *)gCurrentActor)->scriptState;
    swing = ((BossPufftossActor *)gCurrentActor)->swing;
    scriptData = sPufftossStateScripts[(gCurrentMap == MAP_ANGRY_AZTEC_BOSS) ? 0 : 1][state->phase];
    prevY = gCurrentActor->y;
    updateY = checkFloor = 1;
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        camSetSecondTarget(gCamActor, 0, 0);
        slotQueueSetDisplayMode(SLOT_ABILITY_ENERGY, 0, SLOT_DISPLAY_INFINITE);
        currentActorClearFlag();
        playerSetLargeModeScale(1.2f);
        loadModelAssetTable();
        gCurrentActor->floorNodeId = 2;
        bossInitScriptData(sPufftossScriptData);
        gBehaviourAnimState->shadowScale = 3.0f;
        gCurrentActor->speedXZ = 0.0f;
        gCurrentActor->flags |= 0x800000;
        gBehaviourAnimState->flags |= 0x20;
        state->sndHandle = 0;
        gCurrentActor->state = scriptData[state->scriptPos++];
        gCurrentActor->subState = 0;
    }
    gActivePlayerState->surfaceTimer = (gActivePlayerState->surfaceTimer < 50) ? gActivePlayerState->surfaceTimer : 50;
    gCurrentActor->tintR = mathSinF(gFrameCounter * 0x64) * 50.0 + 200.0;
    gCurrentActor->tintG = gCurrentActor->tintR;
    gCurrentActor->tintB = gCurrentActor->tintR;
    if (gCurrentActor->state == BOSS_OP_WAIT_FRAMES) {
        gCurrentActor->interactionType = 2;
    } else {
        gCurrentActor->interactionType = 1;
    }
    gCurrentActor->collisionMode = 0x24;
    if (gActorGlobalState.bossFightPhase == 4) {
        if (state->phase == 3) {
            actorGetOrSetNodeScale(gCurrentActor, 1, 200.0f);
            bossPufftossNotifyLaser(DRAGON_BARREL_CUE_SIZE_BARRELS);
            gCurrentActor->state = PUFFTOSS_OP_INFLATED;
            gCurrentActor->subState = 0;
            actorScriptStart(gCurrentActor, 0x2D1);
            gBehaviourWorkState->timer = 0x12C;
        } else {
            effectFreeAll();
            waterRippleStop();
            gCurrentActor->state = PUFFTOSS_OP_HIT_SINK;
            gCurrentActor->subState = 0;
            gCurrentActor->accelY = gPufftossSinkAccelY;
            actorScriptStart(gCurrentActor, 0x2CD);
            gBehaviourWorkState->targetY = -0x2BC;
            state->scriptPos = 0;
            state->phase++;
            scriptData = sPufftossStateScripts[1][state->phase];
            if ((state->phase == 3) && (gCurrentMap == MAP_ANGRY_AZTEC_BOSS)) {
                camStartPath(gCurrentActor, 8, 1);
            } else {
                camStartPath(gCurrentActor, 2, 1);
            }
        }
    } else if ((gActorGlobalState.bossFightPhase == 5) && (gPlayerSlots->sizeMode != PLAYER_SIZE_NORMAL)) {
        sndId = 0x14B;
        actorScriptStart(gCurrentActor, 0x2D2);
        actorGetNodePos(gCurrentActor, 2, &nodeX, &nodeY, &nodeZ);
        if (gCurrentActor->health == 1) {
            gBehaviourWorkState->flags |= 0x8000;
        }
        gBehaviourWorkState->targetAnimId = gBehaviourTargetActor->sub4->model->animId;
        gCurrentActor->flags |= 0x20000000;
        effectCreateAtPosition(&gEffectSpriteImpactFlash, 2.0f, ((randomNonNegative() >> 15) % 30 + nodeX) - 15.0f, ((randomNonNegative() >> 15) % 30 + nodeY) - 15.0f, ((randomNonNegative() >> 15) % 30 + nodeZ) - 15.0f);
        sfxPlayOnFreeSlot(0x1CA, 0x7FFF, 63.0f, 1.0f, 0, 0);
        roll = (randomNonNegative() >> 15) % 2048;
        if (roll < 0x2A8) {
            sndId = 0x14E;
        } else if (roll < 0x550) {
            sndId = 0x14D;
        }
        if (state->sndHandle != 0) {
            n_alSndpStop(state->sndHandle);
        }
        n_alSndpPlay(gSfxBank, sndId, 0x7FFF, 0x3F, 1.0f, 0, &state->sndHandle);
    } else if (((gActorGlobalState.bossFightPhase == 9) || (gActorGlobalState.damaged != 0)) && (actorTableContains(gActorGlobalState.targetActor) != 0) && (gActorGlobalState.targetActor->collisionFlags == ACTOR_CLASS_PLAYER)) {
        playerSetSizeMode(gPrimaryPlayerActor, PLAYER_SIZE_LARGE);
        bossPufftossNotifyLaser(DRAGON_BARREL_CUE_TNT);
        csModelStateSetFirstByte(0, 0xA);
        camSetFollowMode(gCamActor);
        camStartPath(gCurrentActor, 8, 1);
        gCurrentActor->state = BOSS_OP_DEFEATED;
        gCurrentActor->subState = 0;
        gCurrentActor->flags &= ~4;
    }
    if (!(state->flags & 1) && (effectNodeGetValue(1) > 640.0f) && (gPrimaryPlayerActor->state != PLAYER_STATE_LAUNCH_WAIT)) {
        if (gPlayerSlots->sizeMode != PLAYER_SIZE_NORMAL) {
            playerSetSizeMode(gPrimaryPlayerActor, PLAYER_SIZE_NORMAL);
            gActivePlayerState->scaleChangeRate = 0.1f;
        }
        camStartPath(gCurrentActor, 0xA, 1);
        state->flags |= 1;
        state->phase = 4;
        state->scriptPos = 0;
        scriptData = sPufftossStateScripts[(gCurrentMap == MAP_ANGRY_AZTEC_BOSS) ? 0 : 1][state->phase];
        gCurrentActor->state = scriptData[state->scriptPos++];
        gCurrentActor->subState = 0;
    }
    switch (gCurrentActor->state) {
    case BOSS_OP_HALT:
        break;
    case PUFFTOSS_OP_INFLATED:
        updateY = 0;
        gCurrentActor->interactionType = 4;
        actorMoveWithinZone(0x45, 606.0f, 566.0f, 0x292, 0.0f);
        if (gCurrentActor->subState == 1) {
            bossClampPosition(&gBehaviourZone[1]);
        }
        if ((gCurrentActor->subState == 0) && (gPrimaryPlayerActor->state == PLAYER_STATE_LAUNCH_WAIT)) {
            gCurrentActor->subState = 1;
            camSetTarget(gCamActor, gCurrentActor, CAM_MODE_TARGET, 0xD48, 0x320, 0, 0, 0xC8, 0x64, 0, 0.03f);
            camSetTargetFocusActor(gCamActor, gPrimaryPlayerActor);
        }
        if (!(gBehaviourWorkState->flags & 0x8000)) {
            if (gBehaviourWorkState->timer != 0) {
                if (gBehaviourWorkState->timer == 100) {
                    bossPufftossNotifyLaser(DRAGON_BARREL_CUE_STOP);
                }
                if (gBehaviourWorkState->timer < 21) {
                    gCurrentActor->flags |= 0x20000000;
                }
                if (gBehaviourWorkState->timer == 20) {
                    if (gPlayerSlots->sizeMode != PLAYER_SIZE_NORMAL) {
                        gActivePlayerState->surfaceTimer = 0x64;
                    }
                    camReturnToFollow(gCamActor, gPrimaryPlayerActor);
                    playerSetSizeMode(gPrimaryPlayerActor, PLAYER_SIZE_NORMAL);
                    gActivePlayerState->scaleChangeRate = 0.04f;
                }
                gBehaviourWorkState->timer--;
            } else {
                gCurrentActor->flags &= ~0x20000000;
                actorGetOrSetNodeScale(gCurrentActor, 1, 64.0f);
                bossPufftossNotifyLaser(DRAGON_BARREL_CUE_TNT);
                state->scriptPos = state->loopPos;
                gCurrentActor->state = scriptData[state->scriptPos++];
                gCurrentActor->subState = 0;
            }
        }
        break;
    case BOSS_OP_DEFEATED:
        checkFloor = 0;
        updateY = 0;
        gCurrentActor->interactionType = 4;
        bossClampPosition(&gBehaviourZone[1]);
        if ((gCurrentActor->subState == 0) && (currentActorTestClearFlag() != 0)) {
            gCurrentActor->subState++;
            bossSpawnParticleRing(0xEC, gBehaviourZone->entries[16].x, gBehaviourZone->entries[16].y + 0x14, gBehaviourZone->entries[16].z, 0x5DC, 4);
        }
        break;
    case PUFFTOSS_OP_INTRO:
        updateY = 0;
        switch (gCurrentActor->subState) {
        case PUFFTOSS_INTRO_START:
            if ((gCurrentMap == MAP_ANGRY_AZTEC_BOSS) || (flagGet(0x69, 2) != 0)) {
                if (gCurrentMap == MAP_ANGRY_AZTEC_BOSS) {
                    gCurrentActor->flags &= ~4;
                } else {
                    actorScriptStart(gCurrentActor, 0x2C6);
                }
                gCurrentActor->subState = PUFFTOSS_INTRO_SKIPPED;
            } else {
                controllerAnimSetStateIfChanged(gCurrentActor, 0x539, 0, 0);
                scriptSetActorRampTarget(gCurrentActor, 0, 0);
                gCurrentActor->subState = PUFFTOSS_INTRO_ASLEEP;
            }
            break;
        case PUFFTOSS_INTRO_ASLEEP:
            if (currentActorTestClearFlag() != 0) {
                actorScriptStart(gCurrentActor, 0x2C4);
                scriptSetActorRampTarget(gCurrentActor, 0.5f, 0);
                gCurrentActor->subState = PUFFTOSS_INTRO_WAKE;
            }
            break;
        case PUFFTOSS_INTRO_AWAKE:
            if (currentActorTestClearFlag() != 0) {
                gBehaviourWorkState->targetY = 0x1F4;
                actorScriptStart(gCurrentActor, 0x2C5);
                gCurrentActor->subState = PUFFTOSS_INTRO_RISE_ANIM;
            }
            break;
        case PUFFTOSS_INTRO_RISE:
            if ((gCurrentActor->floorY + 180.0f) < gCurrentActor->y) {
                gCurrentActor->state = PUFFTOSS_OP_WAIT_FACING;
                gCurrentActor->subState = 0;
            }
            gCurrentActor->y += ((gCurrentActor->floorY + 200.0f) - gCurrentActor->y) * 0.12;
            break;
        case PUFFTOSS_INTRO_SKIPPED:
            if (currentActorTestClearFlag() != 0) {
                gCurrentActor->state = scriptData[state->scriptPos++];
                gCurrentActor->subState = 0;
            }
            break;
        }
        break;
    case PUFFTOSS_OP_MODEL_TRIGGER:
        gCurrentActor->interactionType = 2;
        switch (gCurrentActor->subState) {
        case ACTION_STEP_START:
            actorScriptStart(gCurrentActor, 0x2CF);
            gCurrentActor->subState = ACTION_STEP_WINDUP;
            break;
        case ACTION_STEP_ACTIVE:
            if (currentActorTestClearFlag() != 0) {
                csModelStateSetFirstByte(0, 1);
                gCurrentActor->state = scriptData[state->scriptPos++];
                gCurrentActor->subState = 0;
            }
            break;
        }
        break;
    case PUFFTOSS_OP_SHOCKWAVE:
        gCurrentActor->interactionType = 2;
        switch (gCurrentActor->subState) {
        case ACTION_STEP_START:
            actorScriptStart(gCurrentActor, 0x2CE);
            gCurrentActor->subState = ACTION_STEP_WINDUP;
            break;
        case ACTION_STEP_ACTIVE:
            sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x14A, 0xFF, 0x7F, 0, 0, 0, 0);
            sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x221, 0xFF, 0x7F, 0, 0, 0, 0);
            projectileSpawnWithShockwave(0xBB, 0.14f, 0xFF, 0x96, 0x64, 6, 1.04f, 40.0f, 8.0f, 600.0f);
            controllerAnimSetStateIfChanged(gSpawnedActor, 0x4F9, 0, 0);
            scriptSetActorRampTarget(gSpawnedActor, 0.5f, 0);
            gCurrentActor->state = scriptData[state->scriptPos++];
            gCurrentActor->subState = 0;
            break;
        }
        break;
    case PUFFTOSS_OP_SPARK_ATTACK:
        actorTurnTowardTarget(BOSS_OP_CHASE, 606.0f, 566.0f, 0);
        switch (gCurrentActor->subState) {
        case PUFFTOSS_SPARK_START:
            gBehaviourWorkState->waypointIndex += 4;
            patrolPathStep(BOSS_OP_PATROL, 0);
            gBehaviourWorkState->waypointIndex -= 4;
            actorScriptStart(gCurrentActor, 0x2CB);
            gCurrentActor->subState = PUFFTOSS_SPARK_WINDUP;
            gBehaviourWorkState->timer = 0;
            break;
        case PUFFTOSS_SPARK_EMIT:
            effectSpawnChildAtNode(2, (randomNonNegative() >> 15) % 2048 + gCurrentActor->yaw - 0x400, (randomNonNegative() >> 15) % 2048);
            /* fallthrough */
        case PUFFTOSS_SPARK_SPARKLE:
            bossSpawnSparkles();
            break;
        case PUFFTOSS_SPARK_FIRE:
            projectileGetTargetCoords(gCurrentActor, 1);
            if (gBehaviourWorkState->timer != 0) {
                projectileAimAndSpawn(0x51, 1, (randomNonNegative() >> 15) % 10 / 20.0 + 0.8, gBehaviourWorkState->targetX, gBehaviourWorkState->targetY, gBehaviourWorkState->targetZ, 500.0f, gCurrentActor);
            } else {
                projectileAimAndSpawn(0x1E, 0x14, 0.2f, gBehaviourWorkState->targetX, gBehaviourWorkState->targetY, gBehaviourWorkState->targetZ, 500.0f, gCurrentActor);
            }
            gBehaviourWorkState->timer = 1;
            break;
        case PUFFTOSS_SPARK_END:
            gCurrentActor->state = scriptData[state->scriptPos++];
            gCurrentActor->subState = 0;
            break;
        }
        break;
    case PUFFTOSS_OP_LEAP:
    case PUFFTOSS_OP_LEAP_CAM:
        updateY = 0;
        gCurrentActor->interactionType = 2;
        switch (gCurrentActor->subState) {
        case PUFFTOSS_LEAP_START:
            gBehaviourWorkState->waypointIndex += 4;
            gCurrentActor->subState = PUFFTOSS_LEAP_SWIM;
            /* fallthrough */
        case PUFFTOSS_LEAP_SWIM:
            actorMoveWithinZone(BOSS_OP_PATROL, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0x291, 0.0f);
            if (patrolPathStep(BOSS_OP_PATROL, 0) != 0) {
                gCurrentActor->speedY = 100.0f;
                actorScriptStart(gCurrentActor, 0x2C8);
                gCurrentActor->subState = PUFFTOSS_LEAP_JUMP;
                gBehaviourWorkState->waypointIndex -= 4;
                if (gCurrentActor->state == PUFFTOSS_OP_LEAP_CAM) {
                    camStartPath(gCurrentActor, 6, 1);
                }
            }
            break;
        case PUFFTOSS_LEAP_JUMP:
            actorMoveWithinZone(0x45, 606.0f, 566.0f, 0x292, 0.0f);
            break;
        case PUFFTOSS_LEAP_END:
            gCurrentActor->state = scriptData[state->scriptPos++];
            gCurrentActor->subState = 0;
            break;
        }
        break;
    case PUFFTOSS_OP_HOLD_ANIM:
        gCurrentActor->interactionType = 2;
        switch (gCurrentActor->subState) {
        case BOSS_HOLD_LOAD:
            actorScriptStart(gCurrentActor, 0x2C9);
            gBehaviourWorkState->timer = scriptData[state->scriptPos++];
            gCurrentActor->subState = BOSS_HOLD_COUNT;
            /* fallthrough */
        case BOSS_HOLD_COUNT:
            if (gBehaviourWorkState->timer != 0) {
                gBehaviourWorkState->timer--;
            } else {
                gCurrentActor->state = scriptData[state->scriptPos++];
                gCurrentActor->subState = 0;
            }
            break;
        }
        break;
    case PUFFTOSS_OP_RISE:
        gCurrentActor->interactionType = 2;
        switch (gCurrentActor->subState) {
        case ACTION_STEP_START:
            actorScriptStart(gCurrentActor, 0x2CA);
            gCurrentActor->subState = ACTION_STEP_WINDUP;
            break;
        case ACTION_STEP_ACTIVE:
            if ((gCurrentActor->floorY + 180.0f) < gCurrentActor->y) {
                actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed);
                gCurrentActor->state = scriptData[state->scriptPos++];
                gCurrentActor->subState = 0;
            }
            gCurrentActor->y += ((gCurrentActor->floorY + 200.0f) - gCurrentActor->y) * 0.12;
            updateY = 0;
            break;
        }
        break;
    case PUFFTOSS_OP_WAIT_FACING:
        actorMoveWithinZone(0x45, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0x293, 0.0f);
        if (currentActorTestClearFlag() != 0) {
            gCurrentActor->state = scriptData[state->scriptPos++];
            gCurrentActor->subState = 0;
        }
        break;
    case PUFFTOSS_OP_FIRE_SHOTS:
        actorMoveWithinZone(0x45, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0x293, 0.0f);
        switch (gCurrentActor->subState) {
        case PUFFTOSS_SHOT_LOAD:
            state->byteVars[0] = scriptData[state->scriptPos++];
            swing->swingYaw = mathAngleBetweenPoints2D(606.0f, 566.0f, gCurrentActor->x, gCurrentActor->z) + 0x400;
            gCurrentActor->subState = PUFFTOSS_SHOT_AIM;
            /* fallthrough */
        case PUFFTOSS_SHOT_AIM:
            actorScriptStart(gCurrentActor, 0x2C7);
            gCurrentActor->subState = PUFFTOSS_SHOT_CHARGE;
            break;
        case PUFFTOSS_SHOT_CHARGE:
            bossPufftossSpawnGlow(0, gCurrentActor->sub4->model->frame * 0.06 + 2.0);
            break;
        case PUFFTOSS_SHOT_FIRE:
            projectileGetTargetCoords(gCurrentActor, 1);
            projectileClampAngleAndSpawn(gCurrentActor->yaw, 0x320, 0x1E, 0xB, 1.2f, gBehaviourTargetActor->x, gBehaviourTargetActor->y + 30.0f, gBehaviourTargetActor->z, state->phase * 0x50 + 0x2BC, gCurrentActor);
            gCurrentActor->subState = PUFFTOSS_SHOT_FIRED;
            break;
        case PUFFTOSS_SHOT_NEXT:
            if (state->byteVars[0]--) {
                gCurrentActor->subState = PUFFTOSS_SHOT_AIM;
            } else {
                gCurrentActor->state = scriptData[state->scriptPos++];
                gCurrentActor->subState = 0;
            }
            break;
        }
        bossPufftossBobStep();
        break;
    case PUFFTOSS_OP_HIT_SINK:
        updateY = 0;
        switch (gCurrentActor->subState) {
        case PUFFTOSS_HIT_GLOW:
            bossPufftossSpawnGlow(3, 3.0f);
            break;
        case PUFFTOSS_HIT_SINK:
            checkFloor = 0;
            actorApplyGravity();
            gCurrentActor->y += gCurrentActor->speedY;
            if (gCurrentActor->y < gBehaviourWorkState->targetY) {
                gCurrentActor->subState = PUFFTOSS_HIT_SUNK;
                sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0xC, 0xFF, 0x50, 0, 0, 0, 0);
            }
            if ((gCurrentMap == MAP_ANGRY_AZTEC_BOSS) && (state->phase == 3) && (currentActorTestClearFlag() != 0)) {
                bossSpawnParticleRing(0x4A, gBehaviourZone->entries[16].x, gBehaviourZone->entries[16].y + 0x14, gBehaviourZone->entries[16].z, 0x5DC, 4);
            }
            break;
        case PUFFTOSS_HIT_SUNK:
            checkFloor = 0;
            if (currentActorTestClearFlag() != 0) {
                if ((gCurrentMap == MAP_ANGRY_AZTEC_BOSS) && (state->phase == 3)) {
                    gCurrentActor->state = BOSS_OP_DEFEATED;
                    gCurrentActor->subState = 1;
                } else {
                    gCurrentActor->accelY = gDefaultActorGravity;
                    actorScriptStart(gCurrentActor, 0x2CC);
                    gCurrentActor->subState = PUFFTOSS_HIT_RISE;
                    gBehaviourWorkState->targetY = 0xC8;
                }
            }
            break;
        case PUFFTOSS_HIT_RISE:
            effectSpawnActorBoneEffects(BONE_FX_FIRE);
            checkFloor = 0;
            gCurrentActor->y = ((gBehaviourWorkState->targetY + 5) - gCurrentActor->y) * 0.12 + gCurrentActor->y;
            actorTurnTowardTarget(BOSS_OP_CHASE, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0);
            if ((gBehaviourWorkState->targetY - 300) < gCurrentActor->y) {
                if (gCurrentActor->soundSlots[0] == -1) {
                    sfxPlayActorSound(gCurrentActor, 0x10F, 0, 1, 0, 0xFF, 0.8f, 0);
                }
                controllerAnimSetStateIfChanged(gCurrentActor, 0x53D, 0, 24.0f);
            }
            if (gBehaviourWorkState->targetY < gCurrentActor->y) {
                actorScriptStart(gCurrentActor, 0x2D0);
                gCurrentActor->subState = PUFFTOSS_HIT_FLAMES;
            }
            break;
        case PUFFTOSS_HIT_FLAMES:
            effectSpawnActorBoneEffects(BONE_FX_FIRE);
            break;
        case PUFFTOSS_HIT_SMOKE:
            effectSpawnActorBoneEffects(BONE_FX_GREY_SPARKS);
            break;
        case PUFFTOSS_HIT_END:
            actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed);
            gCurrentActor->state = PUFFTOSS_OP_WAIT_FACING;
            gCurrentActor->subState = 0;
            break;
        }
        break;
    case BOSS_OP_PATROL:
        gCurrentActor->collisionMode = 1;
        if (gCurrentActor->sub4->animId != 0x2C6) {
            actorScriptStart(gCurrentActor, 0x2C6);
        }
        /* fallthrough */
    default:
        bossScriptStep(scriptData, 0x291, 0);
        break;
    }
    if (updateY != 0) {
        if (gCurrentActor->y < gBehaviourWorkState->targetY) {
            gCurrentActor->y = (gBehaviourWorkState->targetY - prevY) * 0.03 + prevY;
            gCurrentActor->speedY = 0.0f;
        } else {
            actorApplyGravity();
            if (gBehaviourWorkState->targetY < gCurrentActor->y) {
                actorApplyVelocityCustom(gCurrentActor, 0, gCurrentActor->speedY);
            }
        }
    }
    currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
    if (checkFloor != 0) {
        actorGetNodePos(gCurrentActor, gCurrentActor->floorNodeId, &floorCheckX, &floorCheckY, &floorCheckZ);
        collisionCheckActorFloor(gCurrentActor, floorCheckX, floorCheckY, floorCheckZ, &gCurrentActor->floorY);
        behaviourUpdateShadowAlpha();
    }
    if (camIsCutsceneActive() != 0) {
        gCurrentActor->collisionMode = 1;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

const u8 sPufftossScriptData[10] = { 0x09, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 };

const u8 D_800362FC[12] = { 0x27, 0x4F, 0x4B, 0x00, 0x03, 0x46, 0x04, 0x2A, 0x48, 0x96, 0x43, 0x50 };

const u8 D_80036308[18] = {
    0x41, 0x02, 0x4F, 0x46, 0x04, 0x4B, 0x00, 0x03, 0x46, 0x04, 0x2A, 0x48, 0x78, 0x43, 0x4B, 0x00,
    0x03, 0x50,
};

const u8 D_8003631C[23] = {
    0x41, 0x02, 0x4F, 0x46, 0x04, 0x4B, 0x00, 0x03, 0x46, 0x04, 0x4B, 0x00, 0x03, 0x46, 0x04, 0x2A,
    0x48, 0x64, 0x43, 0x4B, 0x00, 0x03, 0x50,
};

const u8 D_80036334[12] = { 0x27, 0x4F, 0x4B, 0x00, 0x03, 0x46, 0x04, 0x2A, 0x48, 0x96, 0x43, 0x50 };

const u8 D_80036340[19] = {
    0x41, 0x02, 0x4F, 0x46, 0x04, 0x4B, 0x00, 0x03, 0x46, 0x04, 0x2A, 0x29, 0x48, 0x78, 0x43, 0x4B,
    0x00, 0x03, 0x50,
};

const u8 D_80036354[52] = {
    0x41, 0x02, 0x46, 0x04, 0x4B, 0x00, 0x03, 0x46, 0x04, 0x4B, 0x00, 0x03, 0x46, 0x04, 0x4B, 0x00,
    0x03, 0x5F, 0x04, 0x11, 0x4F, 0x28, 0x2A, 0x48, 0xBE, 0x29, 0x55, 0x00, 0x50, 0x29, 0x48, 0x64,
    0x43, 0x4B, 0x00, 0x03, 0x46, 0x04, 0x4B, 0x00, 0x03, 0x46, 0x04, 0x4B, 0x00, 0x03, 0x46, 0x04,
    0x4B, 0x00, 0x03, 0x50,
};

const u8 D_80036388[20] = {
    0x41, 0x02, 0x2C, 0x11, 0x2B, 0x11, 0x48, 0x50, 0x11, 0x4F, 0x43, 0x4B, 0x00, 0x03, 0x46, 0x04,
    0x2A, 0x48, 0x50, 0x50,
};

const u8 D_8003639C[6] = { 0x43, 0x41, 0x01, 0x55, 0xFF, 0xFF };
