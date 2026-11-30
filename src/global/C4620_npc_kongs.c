#include "common.h"
#include "actor.h"
#include "text.h"
#include "proto/global/103AB0_view_effects.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/126260_command_queue.h"
#include "proto/global/127B00_path_playback.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/36880_model_slot.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/8CA50_anim_list.h"
#include "proto/global/8F4B0.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/936B0_projectile.h"
#include "proto/global/A2F10.h"
#include "proto/global/C4620_npc_kongs.h"
#include "proto/global/CC800_player_setup.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/F56F0_player_weapon.h"

enum KongWarpEffectStep {
    KONG_WARP_FX_HIDE_KONG = 1,
    KONG_WARP_FX_FINISH = 3
};

enum WalkOffStep {
    WALK_OFF_STEP_START = 0,
    WALK_OFF_STEP_WAIT = 1,
    WALK_OFF_STEP_PATROL = 2
};

enum WakeUpStep {
    WAKE_UP_STEP_START = 0,
    WAKE_UP_STEP_WAIT = 1,
    WAKE_UP_STEP_DROPLETS = 3
};

enum SleepZStep {
    SLEEP_Z_STEP_IDLE = 0,
    SLEEP_Z_STEP_START = 1,
    SLEEP_Z_STEP_EMIT = 2
};

enum SleepWakeState {
    SLEEP_WAKE_ASLEEP = 0,
    SLEEP_WAKE_AWAKE_WAIT = 5,
    SLEEP_WAKE_WALK_OFF = 18,
    SLEEP_WAKE_WAKE_UP = 39
};

enum SealTalkStep {
    SEAL_TALK_STEP_PLACE = 0,
    SEAL_TALK_STEP_WAIT_NEAR = 1,
    SEAL_TALK_STEP_WAIT_LEAVE = 2,
    SEAL_TALK_STEP_DONE = 3,
    SEAL_TALK_STEP_CUTSCENE = 99
};

enum QuestRewardStep {
    QUEST_REWARD_STEP_START = 0,
    QUEST_REWARD_STEP_TALK = 1
};

enum QuestIntroStep {
    QUEST_INTRO_STEP_FAR = 0,
    QUEST_INTRO_STEP_NEAR = 1
};

enum NpcSealState {
    SEAL_SWIM_OFF = 39,
    SEAL_TALK_SPOT = 40
};

enum NpcKongWarpOutStep {
    KONG_WARP_OUT_STEP_START = 0,
    KONG_WARP_OUT_STEP_SPAWN_WARP = 2,
    KONG_WARP_OUT_STEP_RISE = 3
};

enum NpcKongState {
    NPC_KONG_FALL_WAIT = 5,
    NPC_KONG_TALK_WARP_OUT = 18
};

enum FlagQuestState {
    FLAG_QUEST_INTRO = 30,
    FLAG_QUEST_PROGRESS = 31,
    FLAG_QUEST_DONE = 32,
    FLAG_QUEST_REWARD = 39
};

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;

#define C46V ((ScriptedActor *)gCurrentActor)



void actorKongChainUpdate(void) {
    ScriptedActorState *state;
    s32 outCount;
    s32 bufferSize;

    state = C46V->scriptState;
    outCount = 0;
    if (!(gCurrentActor->flags & 0x10)) {
        bufferSize = 0;
        switch (state->animAssetId) {
            case MODEL_ASSET_DIDDY:
            case 2:
            case 3:
                bufferSize = 3;
                break;
            case MODEL_ASSET_TINY:
            case 10:
            case 11:
                bufferSize = 5;
                break;
            case MODEL_ASSET_DONKEY:
            case 5:
                bufferSize = 2;
                break;
        }
        if (bufferSize != 0) {
            gCurrentActor->sub4->boneRotations = heapAlloc(0x100);
            kongChainInit(0, C46V->chains, bufferSize);
        }
    }
    switch (state->animAssetId) {
        case MODEL_ASSET_DIDDY:
        case 2:
        case 3:
            kongChainUpdateDiddy(gCurrentActor, gCurrentActor->sub4->boneRotations, &outCount);
            break;
        case MODEL_ASSET_TINY:
        case 10:
        case 11:
            playerWeaponSpawnProjectile(gCurrentActor, gCurrentActor->sub4->boneRotations, &outCount);
            break;
        case MODEL_ASSET_DONKEY:
        case 5:
            playerWeaponAimTarget(gCurrentActor, gCurrentActor->sub4->boneRotations, &outCount);
            break;
    }
    if (outCount != 0) {
        gCurrentActor->sub4->boneRotations[outCount].weight = 0;
    }
}


void actorScriptedAnimSideEffects(u16 animId) {
    switch (animId) {
        case ANIM_DIDDY_THROW:
        case 0x23E:
        case 0x23F:
        case 0x240:
        case 0x4C7:
            gCurrentActor->subState = 1;
            break;
        case ANIM_DIDDY_DRAW_GUNS:
            playerKongDrawGun(gCurrentActor);
            /* fallthrough */
        case 0x113:
        case 0x128:
        case 0x129:
        case 0x12A:
        case 0x12B:
        case 0x12C:
        case 0x12D:
        case 0x12E:
        case 0x12F:
        case 0x130:
            playerMountBarrel(gCurrentActor, 0);
            break;
        case ANIM_DIDDY_HOLSTER_GUNS:
            playerKongHolsterGun(gCurrentActor);
            playerKongSpawnTransformationSmoke(gCurrentActor);
            break;
        case 0x2CF:
            controllerAnimFreeStateAsset(gCurrentActor);
            controllerAnimSetState(gCurrentActor, 0x2CF, 0.0f, 0.0f);
            break;
    }
}


void actorStepMotionAndBounds(void) {
    controllerStepMotionWindows(gCurrentActor);
    actorUpdateModelMatrix(gCurrentActor, 0);
    actorCheckWorldBounds(gCurrentActor);
}



enum ScriptCommandOpcode {
    SCRIPT_CMD_SET_VERTICAL_SPEED = 0,
    SCRIPT_CMD_RUN_ANIM_SCRIPT = 2,
    SCRIPT_CMD_SET_ANIM = 3,
    SCRIPT_CMD_RAMP_ANIM_SPEED = 4,
    SCRIPT_CMD_WALK_TO_WAYPOINT = 5,
    SCRIPT_CMD_PLACE_AT_ZONE_ENTRY = 6,
    SCRIPT_CMD_SET_GROUND_VELOCITY = 7,
    SCRIPT_CMD_TURN_YAW = 8,
    SCRIPT_CMD_SPAWN_NODE_ACTOR = 9,
    SCRIPT_CMD_SET_LERP_STEPS = 11,
    SCRIPT_CMD_LERP_ZONE_XZ = 12,
    SCRIPT_CMD_BLEND_TO_ANIM = 13,
    SCRIPT_CMD_LERP_ZONE_XYZ = 14,
    SCRIPT_CMD_SET_TINT = 15,
    SCRIPT_CMD_SCALE = 16,
    SCRIPT_CMD_FADE_OUT = 17,
    SCRIPT_CMD_CLEAR_TINT = 18,
    SCRIPT_CMD_TURN_PITCH = 19,
    SCRIPT_CMD_TURN_ROLL = 20,
    SCRIPT_CMD_START_FALL = 21,
    SCRIPT_CMD_RESUME_WALK = 22,
    SCRIPT_CMD_FOLLOW_PATH = 23,
    SCRIPT_CMD_PATH_PARTICLES = 24,
    SCRIPT_CMD_SET_PARTICLE_SPRITE = 25,
    SCRIPT_CMD_ATTACH_TO_SPAWNED_ACTOR = 26
};

typedef struct ScriptCommand {
    /* 0x00 */ u8 pad0[2];
    /* 0x02 */ u16 opcode;
    /* 0x04 */ s16 args[2];
} ScriptCommand;


extern u8 gGameMode;
extern s32 gCurrentMap;
extern f32 gDefaultActorGravity;
extern u16 gScriptAnimScriptIds[];
extern u16 sScriptAnimBase[];
// RGB colours, indexed by the script colour id (particles and opcode 15 actor tints)
typedef struct ScriptColor {
    u8 r;
    u8 g;
    u8 b;
} ScriptColor;

extern ScriptColor sScriptParticleColors[];
extern ScriptColor sScriptTintColors[];
extern void *sScriptEffectSprites[];


void actorScriptedCommandUpdate(void) {
    s16 j;
    s16 pad;
    s16 i;
    ScriptCommand *cmd;
    ScriptedActorState *state;
    f32 ratio;
    f32 scaleRatio;
    ScriptColor *col;
    s32 nodeIndex;
    f32 particleScale;
    f32 posX;
    f32 posY;
    f32 posZ;

    state = C46V->scriptState;
    if (!(gCurrentActor->flags & 0x10)) {
        state->unk1A = 0;
        state->unk18 = 0;
        state->particlePath = PARTICLE_PATH_NONE;
        state->particleSprite = 0x12;
        state->particleScalePct = 0x64;
        playerKongStopAudioChannels(gCurrentActor, gCurrentActor->actorType);
        actorSetTargetSpeed(gCurrentActor, 0);
        gCurrentActor->flags &= ~0x20000;
        if (gCurrentMap == MAP_DK_RAP) {
            gCurrentActor->flags &= ~0x1000000;
            gCurrentActor->flags |= 0x400;
        }
        gCurrentActor->accelY = gDefaultActorGravity;
    }
    if (gGameMode != GAME_MODE_CAM_PATH && gCurrentMap != MAP_DK_RAP && gCurrentActor->actorType != ACTOR_SCRIPTED) {
        gCurrentActor->flags &= ~0x10000000;
        return;
    }
    if (gCurrentMap == MAP_DK_RAP) {
        lightUpdateFromActorLighting(&gCurrentActor->tintR, &gCurrentActor->tintG, &gCurrentActor->tintB);
    }
    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        if (gActorGlobalState.volumeTriggerQueueOp[i] == ACTOR_MSG_COMMAND) {
            cmd = (ScriptCommand *)gActorGlobalState.volumeTriggerQueueId[i];
            switch (cmd->opcode) {
                case SCRIPT_CMD_SET_PARTICLE_SPRITE:
                    state->particleSprite = cmd->args[0];
                    state->particleScalePct = cmd->args[1];
                    break;
                case SCRIPT_CMD_PATH_PARTICLES:
                    state->particlePath = pathPlaybackStart(gCurrentActor, state->pathId, 0, 0.0f, 0.0f, 0.0f, 0);
                    state->particleCount = cmd->args[0];
                    state->particleColor = cmd->args[1];
                    pathPlaybackSetSpeed(state->particlePath, state->pathSpeed / cmd->args[0]);
                    pathPlaybackSetLoopLimit(state->particlePath, 1);
                    pathPlaybackSetActive(state->particlePath, 1);
                    break;
                case SCRIPT_CMD_FOLLOW_PATH:
                    state->pathId = cmd->args[0];
                    state->pathSpeed = cmd->args[1];
                    state->pathPlayback = pathPlaybackStart(gCurrentActor, state->pathId, 0, 0.0f, 0.0f, 0.0f, 0);
                    pathPlaybackSetSpeed(state->pathPlayback, state->pathSpeed);
                    pathPlaybackSetLoopLimit(state->pathPlayback, 1);
                    pathPlaybackSetActive(state->pathPlayback, 1);
                    gCurrentActor->state = SCRIPTED_MOVE_FOLLOW_PATH;
                    gCurrentActor->subState = 0;
                    break;
                case SCRIPT_CMD_SET_VERTICAL_SPEED:
                    gCurrentActor->speedY = cmd->args[0];
                    break;
                case SCRIPT_CMD_SET_GROUND_VELOCITY:
                    gCurrentActor->speedXZ = cmd->args[0];
                    gCurrentActor->moveYaw = (cmd->args[1] << 12) / 360;
                    break;
                case SCRIPT_CMD_RUN_ANIM_SCRIPT:
                    gCurrentActor->sub4->model->animId = -1;
                    actorScriptStart(gCurrentActor, gScriptAnimScriptIds[cmd->args[0]]);
                    if (cmd->args[1] != 0) {
                        scriptSetActorRampTarget(gCurrentActor, cmd->args[1] / 100.0, 0.0f);
                    }
                    break;
                case SCRIPT_CMD_SET_ANIM:
                    if (gCurrentActor->sub4->animId != 0) {
                        actorScriptStart(gCurrentActor, 0);
                    }
                    controllerAnimSetState(gCurrentActor, sScriptAnimBase[cmd->args[0]] + cmd->args[1], 0.0f, 0.0f);
                    scriptSetActorRampTarget(gCurrentActor, 1.0f, 0.0f);
                    actorScriptedAnimSideEffects(sScriptAnimBase[cmd->args[0]] + cmd->args[1]);
                    break;
                case SCRIPT_CMD_BLEND_TO_ANIM:
                    if (gCurrentActor->sub4->animId != 0) {
                        actorScriptStart(gCurrentActor, 0);
                    }
                    controllerAnimSetState(gCurrentActor, sScriptAnimBase[cmd->args[0]] + cmd->args[1], 0.0f, 8.0f);
                    scriptSetActorRampTarget(gCurrentActor, 1.0f, 0.0f);
                    actorScriptedAnimSideEffects(sScriptAnimBase[cmd->args[0]] + cmd->args[1]);
                    break;
                case SCRIPT_CMD_RAMP_ANIM_SPEED:
                    scriptSetActorRampTarget(gCurrentActor, cmd->args[0] / 100.0, cmd->args[1]);
                    break;
                case SCRIPT_CMD_WALK_TO_WAYPOINT:
                    gCurrentActor->state = ENEMY_PATROL_LOOP;
                    gCurrentActor->subState = 0;
                    if (gBehaviourAnimState->path != NULL) {
                        heapFree(gBehaviourAnimState->path);
                    }
                    gBehaviourExtraState->pathCount = 1;
                    gBehaviourAnimState->path = heapAlloc(2);
                    gBehaviourAnimState->path[0][1] = 0;
                    gBehaviourAnimState->path[0][0] = cmd->args[0];
                    gBehaviourWorkState->waypointIndex = 0;
                    actorSetTargetSpeed(gCurrentActor, cmd->args[1]);
                    break;
                case SCRIPT_CMD_PLACE_AT_ZONE_ENTRY:
                    gCurrentActor->speedXZ = 0.0f;
                    gCurrentActor->speedY = 0.0f;
                    gCurrentActor->x = gBehaviourZone->entries[cmd->args[0]].x;
                    gCurrentActor->y = gBehaviourZone->entries[cmd->args[0]].y;
                    gCurrentActor->z = gBehaviourZone->entries[cmd->args[0]].z;
                    gCurrentActor->yaw = (cmd->args[1] << 12) / 360;
                    gCurrentActor->moveYaw = gCurrentActor->yaw;
                    break;
                case SCRIPT_CMD_TURN_YAW:
                    if (cmd->args[1] != 0) {
                        state->yawFrom = gCurrentActor->yaw;
                        state->yawTo = (cmd->args[0] << 12) / 360;
                        state->yawSteps = cmd->args[1];
                        state->yawTimer = cmd->args[1];
                    } else {
                        gCurrentActor->yaw = (cmd->args[0] << 12) / 360;
                    }
                    break;
                case SCRIPT_CMD_TURN_PITCH:
                    if (cmd->args[1] != 0) {
                        state->pitchFrom = gCurrentActor->pitch;
                        state->pitchTo = (cmd->args[0] << 12) / 360;
                        state->pitchSteps = cmd->args[1];
                        state->pitchTimer = cmd->args[1];
                    } else {
                        gCurrentActor->pitch = (cmd->args[0] << 12) / 360;
                    }
                    break;
                case SCRIPT_CMD_TURN_ROLL:
                    if (cmd->args[1] != 0) {
                        state->rollFrom = gCurrentActor->roll;
                        state->rollTo = (cmd->args[0] << 12) / 360;
                        state->rollSteps = cmd->args[1];
                        state->rollTimer = cmd->args[1];
                    } else {
                        gCurrentActor->roll = (cmd->args[0] << 12) / 360;
                    }
                    break;
                case SCRIPT_CMD_START_FALL:
                    gCurrentActor->accelY = cmd->args[0];
                    gCurrentActor->speedY = 0.0f;
                    gCurrentActor->state = SCRIPTED_MOVE_FALL;
                    break;
                case SCRIPT_CMD_SCALE:
                    if (cmd->args[1] != 0) {
                        state->scaleFrom = gCurrentActor->sub4->scaleY;
                        gBehaviourWorkState->scale = cmd->args[0] * 0.01;
                        state->scaleSteps = cmd->args[1];
                        state->scaleTimer = cmd->args[1];
                    } else {
                        actorSetUniformScale(gCurrentActor, cmd->args[0] * 0.01);
                    }
                    break;
                case SCRIPT_CMD_SPAWN_NODE_ACTOR:
                    gBehaviourWorkState->targetActor = spawnNodeActivate(cmd->args[0], 0);
                    break;
                case SCRIPT_CMD_SET_LERP_STEPS:
                    state->lerpSteps = cmd->args[0];
                    break;
                case SCRIPT_CMD_LERP_ZONE_XZ:
                    state->zoneTo = cmd->args[0];
                    state->zoneFrom = cmd->args[1];
                    state->lerpTimer = state->lerpSteps;
                    gCurrentActor->state = SCRIPTED_MOVE_LERP_XZ;
                    gCurrentActor->subState = 0;
                    break;
                case SCRIPT_CMD_LERP_ZONE_XYZ:
                    state->zoneTo = cmd->args[0];
                    state->zoneFrom = cmd->args[1];
                    state->lerpTimer = state->lerpSteps;
                    gCurrentActor->state = SCRIPTED_MOVE_LERP_XYZ;
                    gCurrentActor->subState = 0;
                    break;
                case 10:
                    state->unk18 = (cmd->args[0] << 12) / 360;
                    state->unk1A = cmd->args[1];
                    break;
                case SCRIPT_CMD_SET_TINT:
                    gCurrentActor->tintR = sScriptTintColors[cmd->args[0]].r;
                    gCurrentActor->tintG = sScriptTintColors[cmd->args[0]].g;
                    gCurrentActor->tintB = sScriptTintColors[cmd->args[0]].b;
                    break;
                case SCRIPT_CMD_FADE_OUT:
                    gCurrentActor->flags &= ~0x8000;
                    gCurrentActor->state = ENEMY_DYING;
                    gCurrentActor->subState = 0;
                    break;
                case SCRIPT_CMD_CLEAR_TINT:
                    gCurrentActor->flags &= ~0x800000;
                    break;
                case SCRIPT_CMD_ATTACH_TO_SPAWNED_ACTOR:
                    gBehaviourWorkState->targetActor = spawnNodeActivate(cmd->args[0], 0);
                    gCurrentActor->followNode = cmd->args[1];
                    gCurrentActor->state = SCRIPTED_MOVE_RIDE_ACTOR;
                    gCurrentActor->subState = 0;
                    break;
                case SCRIPT_CMD_RESUME_WALK:
                    gCurrentActor->state = ENEMY_PATROL_LOOP;
                    gCurrentActor->subState = 0;
                    break;
            }
        }
    }
    if (state->rollTimer != 0) {
        ratio = (f32)state->rollTimer-- / state->rollSteps;
        gCurrentActor->roll = mathAngleLerp(state->rollTo, state->rollFrom, ratio);
    }
    if (state->pitchTimer != 0) {
        ratio = (f32)state->pitchTimer-- / state->pitchSteps;
        gCurrentActor->pitch = mathAngleLerp(state->pitchTo, state->pitchFrom, ratio);
    }
    if (state->yawTimer != 0) {
        ratio = (f32)state->yawTimer-- / state->yawSteps;
        gCurrentActor->yaw = mathAngleLerp(state->yawTo, state->yawFrom, ratio);
        gCurrentActor->moveYaw = gCurrentActor->yaw;
    }
    if (state->scaleTimer != 0) {
        scaleRatio = (f32)state->scaleTimer-- / state->scaleSteps;
        actorSetUniformScale(gCurrentActor, gBehaviourWorkState->scale + (state->scaleFrom - gBehaviourWorkState->scale) * scaleRatio);
    }
    if (state->particlePath != PARTICLE_PATH_NONE) {
        for (j = 0; j < state->particleCount && state->particlePath != PARTICLE_PATH_NONE; j++) {
            particleScale = (((randomNonNegative() >> 15) % 32767) % 51 + 0x4B) * 0.01;
            switch (state->particlePath) {
                case PARTICLE_PATH_ACTOR_NODE:
                    actorGetNodePos(gCurrentActor, 4, &posX, &posY, &posZ);
                    break;
                default:
                    if (pathPlaybackIsActive(state->particlePath) != 0) {
                        pathPlaybackAdvance(state->particlePath);
                        pathPlaybackGetPosition(state->particlePath, &posX, &posY, &posZ);
                        posY += 10.0f;
                    } else {
                        state->particlePath = PARTICLE_PATH_NONE;
                    }
                    break;
            }
            if (state->particlePath == PARTICLE_PATH_ACTOR_NODE || (state->particlePath != PARTICLE_PATH_NONE && pathPlaybackIsActive(state->particlePath) != 0)) {
                effectSetMaxDistance(0x7D0);
                effectSetDepth(1);
                effectSetFrameDelay(2);
                col = &sScriptParticleColors[state->particleColor];
                effectSetColor(col->r, col->g, col->b, 0xFF);
                effectSetCallback(effectSinkBySpeedUpdate);
                effectSetSpeed(-10 - (randomNonNegative() >> 15) % 30);
                effectCreateAtPosition(sScriptEffectSprites[state->particleSprite], (f32)state->particleScalePct * 0.01 * particleScale, posX, posY, posZ);
            }
        }
    }
    switch (gCurrentActor->state) {
        case SCRIPTED_MOVE_RIDE_ACTOR:
            if (gCurrentActor->followNode != 0) {
                nodeIndex = gCurrentActor->followNode;
                actorGetNodePos(gBehaviourWorkState->targetActor, nodeIndex, &gCurrentActor->x, &gCurrentActor->y, &gCurrentActor->z);
            } else {
                gCurrentActor->x = gBehaviourTargetActor->x;
                gCurrentActor->y = gBehaviourTargetActor->y;
                gCurrentActor->z = gBehaviourTargetActor->z;
            }
            gCurrentActor->yaw = gBehaviourWorkState->targetActor->yaw;
            break;
        case SCRIPTED_MOVE_FOLLOW_PATH:
            pathPlaybackAdvance(state->pathPlayback);
            pathPlaybackGetPosition(state->pathPlayback, &gCurrentActor->x, &gCurrentActor->y, &gCurrentActor->z);
            actorAlignToMotion(8.0f);
            break;
        case SCRIPTED_MOVE_LERP_XZ:
        case SCRIPTED_MOVE_LERP_XYZ:
            if (state->lerpTimer != 0) {
                ZoneEntry *to = &gBehaviourZone->entries[state->zoneTo];
                ZoneEntry *from = &gBehaviourZone->entries[state->zoneFrom];
                f32 frac = (f32)state->lerpTimer / state->lerpSteps;
                state->lerpTimer--;
                gCurrentActor->x = from->x + (to->x - from->x) * frac;
                gCurrentActor->z = from->z + (to->z - from->z) * frac;
                if (gCurrentActor->state == SCRIPTED_MOVE_LERP_XYZ) {
                    gCurrentActor->y = from->y + (to->y - from->y) * frac;
                } else {
                    actorMoveWithinZone(ENEMY_STAND, from->x, from->z, 0x212, 0.0f);
                }
            } else {
                gCurrentActor->state = ENEMY_STAND;
                gCurrentActor->subState = 0;
                actorSetTargetSpeed(gCurrentActor, 0);
            }
            break;
        case ENEMY_PATROL_LOOP:
            actorMoveWithinZone(ENEMY_PATROL_LOOP, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0x210, 0.0f);
            if (patrolPathStep(ENEMY_PATROL_LOOP, 0) != 0) {
                gCurrentActor->state = ENEMY_STAND;
                gCurrentActor->subState = 0;
                actorSetTargetSpeed(gCurrentActor, 0);
            }
            break;
        case ENEMY_STAND:
            actorMoveWithinZone(ENEMY_STAND, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0x210, 0.0f);
            break;
        case SCRIPTED_MOVE_FALL:
            actorApplyGravity();
            actorApplyVelocityCustom(gCurrentActor, 0.0f, gCurrentActor->speedY);
            break;
        case ENEMY_DYING:
            if (gCurrentActor->subState != 0) {
                gCurrentActor->state = ENEMY_DEAD;
            } else {
                behaviourFadeOutWithinZone(0xA);
            }
            break;
    }
    behaviourUpdateShadowAlpha();
    if ((gBehaviourAnimState->flags & 0x1000) && currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame) != 0 && (state->animAssetId == MODEL_ASSET_DIDDY || state->animAssetId == MODEL_ASSET_TINY || state->animAssetId == MODEL_ASSET_KROOL)) {
        currentActorAnimTryIdleVariant(0x81, &gBehaviourWorkState->idleAnimFrame);
    }
}


extern Actor *gSpawnedActor;

void actorNpcKongTalkThenWarpOut(u8 paramA, u16 actionId, s16 scriptId) {
    f32 nodeY;

    if (!(gCurrentActor->flags & 0x10)) {
        playerKongHolsterGun(gCurrentActor);
        gBehaviourAnimState->flags |= 0x200;
        actorSetTargetSpeed(gCurrentActor, 0);
    }
    volumeTriggerApplyActorState();
    switch (gCurrentActor->state) {
        case NPC_KONG_FALL_WAIT:
            actorMoveWithinZone(ENEMY_STAND, 0.0f, 0.0f, 2, 0.0f);
        case ENEMY_STAND:
            if (currentActorTestClearFlag()) {
                gCurrentActor->state = NPC_KONG_TALK_WARP_OUT;
                gCurrentActor->subState = 0;
            }
            break;
        case ENEMY_PATROL_LOOP:
            actorMoveWithinZone(ENEMY_PATROL_LOOP, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0, 0.0f);
            patrolPathStep(ENEMY_PATROL_LOOP, 0);
            break;
        case NPC_KONG_TALK_WARP_OUT:
            switch (gCurrentActor->subState) {
                case KONG_WARP_OUT_STEP_START:
                    resQueueAttachActor(gCurrentActor, actionId, paramA);
                    actorScriptStart(gCurrentActor, scriptId);
                    gCurrentActor->subState++;
                    break;
                case KONG_WARP_OUT_STEP_SPAWN_WARP:
                    if (!(gCurrentActor->flags & 0x2000000)) {
                        controllerAnimSetStateIfChanged(gCurrentActor, 0xE4, 0.0f, 2.0f);
                        actorSpawn(0xE1, 0x98);
                        actorCopyPoseAndScale(gSpawnedActor, gCurrentActor, 0.21f);
                        actorGetNodePos(gCurrentActor, 1, &gSpawnedActor->x, &nodeY, &gSpawnedActor->z);
                        actorScriptStart(gSpawnedActor, 0x298);
                        gSpawnedActor->parentActor = gCurrentActor;
                        gCurrentActor->subState++;
                    }
                    break;
                case KONG_WARP_OUT_STEP_RISE:
                    gCurrentActor->y += 0.5;
                    break;
            }
            break;
    }
}



void actorNpcKongWarpEffectUpdate(void) {
    switch (gCurrentActor->subState) {
        case KONG_WARP_FX_HIDE_KONG:
            gCurrentActor->parentActor->flags &= ~4;
            gCurrentActor->subState++;
            break;
        case KONG_WARP_FX_FINISH:
            camEndPath(gCamActor);
            gCurrentActor->parentActor->state = ENEMY_DEAD;
            actorDespawn(gCurrentActor);
            break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}


void actorSetAnimForMoveTier(s16 threshold, s16 animLow, s16 animMid, s16 animHigh, s16 animMax) {
    s16 val;
    s32 ret;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->contactFlags |= 1;
        actorUpdatePrevContactFlags(gCurrentActor);
        gCurrentActor->floorNodeId = 1;
    }
    val = ret = playerSelectMoveTier(gCurrentActor, gCurrentActor->speedXZ, gBehaviourWorkState->targetSpeed, gBehaviourWorkState->lastMoveTier, threshold);
    if (ret != gBehaviourWorkState->lastMoveTier) {
        switch (ret) { // NUMERIC: move speed tier
            case 0:
            case 1:
            case 2:
                controllerAnimSetStateIfChanged(gCurrentActor, animLow, 0.0f, 6.0f);
                break;
            case 3:
                controllerAnimSetStateIfChanged(gCurrentActor, animMid, 0.0f, 6.0f);
                break;
            case 4:
                controllerAnimSetStateIfChanged(gCurrentActor, animHigh, 0.0f, 6.0f);
                break;
            case 5:
                controllerAnimSetStateIfChanged(gCurrentActor, animMax, 0.0f, 6.0f);
                break;
        }
        gBehaviourWorkState->lastMoveTier = val;
    }
}


void actorShowTextOnceWhenNear(u16 actionId, u8 actionParam, s16 flagId) {
    u8 near;

    near = SQ(gPrimaryPlayerActor->x - gCurrentActor->x) + SQ(gPrimaryPlayerActor->y - gCurrentActor->y) +
           SQ(gPrimaryPlayerActor->z - gCurrentActor->z) < 4900.0f;
    if (near) {
        if (!flagGet(flagId, 2)) {
            resQueueAttachActor(gCurrentActor, actionId, actionParam);
            flagSet(flagId, 1, 2);
        }
    }
}

void actorNpcKongInit(void) {
    gBehaviourAnimState->flags |= 0x1000;
    gCurrentActor->segmentFlags = 0;
    actorSetTargetSpeed(gCurrentActor, 0);
    gCurrentActor->floorNodeId = 1;
}

void actorNpcDonkeyUpdate(void) {
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        actorNpcKongInit();
        if (gCurrentMap == MAP_DK_RAP) {
            gCurrentActor->sub4->scaleX *= 0.8;
            gCurrentActor->sub4->scaleY *= 0.8;
            gCurrentActor->sub4->scaleZ *= 0.8;
        }
    }
    actorKongChainUpdate();
    if (gCurrentActor->flags & 0x10000000) {
        actorScriptedCommandUpdate();
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

extern EffectGridAsset gEffectSpriteSparklesBlue;
extern EffectGridAsset gEffectSpriteMuzzleFlash;

void actorNpcDiddyUpdate(void) {
    ActorSub4 *sub;
    s32 rnd;
    AnimSlot *inner;
    s16 animFrame;
    u8 nodeIndex;

    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        actorNpcKongInit();
    }
    actorKongChainUpdate();
    if (gCurrentActor->flags & 0x10000000) {
        animFrame = gCurrentActor->sub4->model->frame;
        actorScriptedCommandUpdate();
        sub = gCurrentActor->sub4;
        if (sub->blendFrom->clip == NULL) {
            inner = sub->model;
            switch (inner->animId) {
                case 0xBB:
                    if (30.0f < gCurrentActor->speedY && !(gFrameCounter & 3)) {
                        effectSetFrameDelay(2);
                        effectSetDepth(1);
                        effectSetCallback(effectShrinkFadeMatrixUpdate);
                        effectCreateAtActorBone(&gEffectSpriteSparklesBlue, 0.8f, gCurrentActor, 5, EFFECT_ANCHOR_NONE);
                    }
                    break;
                case ANIM_DIDDY_HOLSTER_GUNS:
                    if (0.0f == inner->speed) {
                        playerKongClearFlagsByActorType(gCurrentActor);
                    }
                    break;
                case ANIM_DIDDY_THROW:
                    if (gCurrentActor->subState != 0 && animFrame >= 10) {
                        gCurrentActor->subState = 0;
                        projectileGetTargetCoords(gCurrentActor, 7);
                        projectileSpawnNodeEntry(0x29, 0xCA, 0.4f, gCurrentActor->yaw, 250.0f, 0.0f, gCurrentActor);
                    }
                    break;
                case ANIM_DIDDY_DRAW_GUNS:
                    if (animFrame >= 0x44 && animFrame < 0x64 && (gFrameCounter % 3) == 0) {
                        rnd = randomNonNegative() >> 15;
                        nodeIndex = (rnd % 0x7FFF) % 2;
                        effectSetDepth(1);
                        effectSetSpeed(0x50);
                        effectSetCallback(effectLightPulseOscillate);
                        effectCreateAtActorBone(&gEffectSpriteMuzzleFlash, 0.5f, gCurrentActor, nodeIndex + 9, EFFECT_ANCHOR_ACTOR_BONE);
                    }
                    break;
            }
        }
    } else {
        actorNpcKongTalkThenWarpOut(0, 3, 0x3D8);
        if (flagGet(4, 0)) {
            actorShowTextOnceWhenNear(3, 3, 0);
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

extern EffectGridAsset gEffectSpriteDustPuffBrown;

void actorNpcLankyUpdate(void) {
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        actorNpcKongInit();
        gCurrentActor->collision->radius = 180.0f;
        actorAllocBoneRotations(2, 1);
        playerKongStopAudioChannels(gCurrentActor, gCurrentActor->actorType);
    }
    if (gCurrentActor->flags & 0x10000000) {
        actorScriptedCommandUpdate();
        if (gCurrentActor->sub4->model->animId == 0x1A4) {
            effectSetDepth(1);
            effectSetColor(0x96, 0xFF, 0xFF, 0xFF);
            effectCreateAtActorBone(&gEffectSpriteDustPuffBrown, 0.7f, gCurrentActor, 5, EFFECT_ANCHOR_NONE);
        }
        actorTrackBoneTowardTarget(gBehaviourTargetActor == gPrimaryPlayerActor ? 5 : 7);
    } else {
        actorNpcKongTalkThenWarpOut(2, 6, 0x3D9);
        actorTrackBoneTowardTarget(HEAD_TRACK_PLAYER);
        actorShowTextOnceWhenNear(6, 1, 6);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

extern EffectGridAsset gEffectSpriteImpactFlash;

void actorNpcTinyUpdate(void) {
    u8 bone;
    u32 minFrame;

    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        actorNpcKongInit();
        playerKongStopAudioChannels(gCurrentActor, gCurrentActor->actorType);
    }
    actorKongChainUpdate();
    if (gCurrentActor->flags & 0x10000000) {
        actorScriptedCommandUpdate();
        if ((gCurrentActor->flags & 4) && gCurrentActor->subState != 0) {
            switch (gCurrentActor->sub4->model->animId) {
                case 0x23E:
                    bone = 0xD;
                    minFrame = 7;
                    break;
                case 0x23F:
                    bone = 0xE;
                    minFrame = 7;
                    break;
                case 0x240:
                    bone = 0x11;
                    minFrame = 3;
                    break;
                default:
                    goto done;
            }
            if (minFrame < gCurrentActor->sub4->model->frame) {
                effectCreateAtActorBone(&gEffectSpriteImpactFlash, 0.5f, gCurrentActor, bone, EFFECT_ANCHOR_NONE);
                gCurrentActor->subState = 0;
            }
        }
    } else {
        actorNpcKongTalkThenWarpOut(2, 4, 0x3DB);
        actorShowTextOnceWhenNear(4, 1, 8);
    }
done:
    actorUpdateModelMatrix(gCurrentActor, 0);
}


void actorNpcChunkyUpdate(void) {
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->terminalSpeedY = -2000.0f;
        gCurrentActor->accelY = -200.0f;
        actorNpcKongInit();
        actorAllocBoneRotations(2, 1);
        if (gCurrentMap == MAP_DK_RAP) {
            controllerAnimLoadStateAsset(gCurrentActor, 0xE);
        }
        playerKongStopAudioChannels(gCurrentActor, gCurrentActor->actorType);
    }
    if (gCurrentActor->flags & 0x10000000) {
        actorScriptedCommandUpdate();
        if (gCurrentActor->flags & 4) {
            if (gCurrentActor->sub4->model->animId == 0x2C4 && 25.0f < gCurrentActor->sub4->model->frame) {
                renderCallbacksRegister(gfxBuildScanlineNoise, 0, 3);
            }
        }
        actorTrackBoneTowardTarget(gBehaviourTargetActor == gPrimaryPlayerActor ? 5 : 7);
    } else {
        actorNpcKongTalkThenWarpOut(2, 5, 0x3DA);
        actorTrackBoneTowardTarget(HEAD_TRACK_PLAYER);
        actorShowTextOnceWhenNear(5, 1, 0xF);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

extern EffectGridAsset gEffectSpriteSleepZ;
extern EffectGridAsset gEffectSpriteWaterDroplet;

void actorNpcSleepWakePatrolUpdate(void) {
    s32 i;

    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        animSetLoopLimit(gCurrentActor, 0, 1);
        animSetFinished(gCurrentActor, 0, 1);
        switch (gCurrentMap) {
            case 0x14:
                gCurrentActor->cullMarginX = 0xFF;
                gCurrentActor->cullMarginY = 0xFF;
                if (flagGet(0x4C, 0) == 0) {
                    animSetFrameAndSubframe(gCurrentActor, 0, 1, 0);
                    actorScriptStart(gCurrentActor, 0x2BD);
                    gCurrentActor->state = SLEEP_WAKE_ASLEEP;
                    gCurrentActor->subState = 0;
                } else {
                    gCurrentActor->state = SLEEP_WAKE_WAKE_UP;
                    gCurrentActor->subState = 0;
                    gCurrentActor->subState = 4;
                }
                break;
            case MAP_ANGRY_AZTEC:
                animSetFrameAndSubframe(gCurrentActor, 0, 0, 0);
                gCurrentActor->state = SLEEP_WAKE_AWAKE_WAIT;
                gCurrentActor->subState = 0;
                break;
        }
    }
    switch (gCurrentActor->state) {
        case SLEEP_WAKE_ASLEEP:
            volumeTriggerApplyActorState();
            switch (gCurrentActor->subState) {
                case SLEEP_Z_STEP_START:
                    gBehaviourWorkState->timer = 3;
                    gCurrentActor->subState = SLEEP_Z_STEP_EMIT;
                case SLEEP_Z_STEP_EMIT:
                    if (!(gFrameCounter & 7)) {
                        if (gBehaviourWorkState->timer != 0) {
                            gBehaviourWorkState->timer--;
                            if (gBehaviourWorkState->timer == 0) {
                                gCurrentActor->subState = SLEEP_Z_STEP_IDLE;
                            }
                            effectSetFrameDelay(2);
                            effectSetDepth(1);
                            effectSetDuration(0x28);
                            effectSetCallback(effectWobbleScaleUpdate);
                            effectCreateAtActorBone(&gEffectSpriteSleepZ, 0.05f, gCurrentActor, 1, EFFECT_ANCHOR_NONE);
                        }
                    }
            }
            break;
        case SLEEP_WAKE_WAKE_UP:
            switch (gCurrentActor->subState) {
                case WAKE_UP_STEP_START:
                    animSetFrameAndSubframe(gCurrentActor, 0, 0, 0);
                    actorScriptStart(gCurrentActor, 0x2BE);
                    gCurrentActor->subState = WAKE_UP_STEP_WAIT;
                    break;
                case WAKE_UP_STEP_DROPLETS:
                    i = 0;
                    do {
                        effectSetDepth(1);
                        effectSetDuration(0x28);
                        effectSetCallback(effectScatterFallUpdate);
                        effectSetSpeed(gCurrentActor->yaw);
                        effectCreateAtActorBone(&gEffectSpriteWaterDroplet, 0.7f, gCurrentActor, 1, EFFECT_ANCHOR_NONE);
                        i++;
                    } while (i != 10);
                    gCurrentActor->subState++;
                    break;
            }
            break;
        case SLEEP_WAKE_AWAKE_WAIT:
            volumeTriggerApplyActorState();
            actorShowTextOnceWhenNear(0xA, 1, 7);
            actorSetAnimForMoveTier(4, 0x4F1, 0x4F7, 0x4F7, 0x4F7);
            if (currentActorTestClearFlag() != 0) {
                gCurrentActor->state = SLEEP_WAKE_WALK_OFF;
                gCurrentActor->subState = 0;
            }
            break;
        case SLEEP_WAKE_WALK_OFF:
            switch (gCurrentActor->subState) {
                case WALK_OFF_STEP_START:
                    actorScriptStart(gCurrentActor, 0x2BF);
                    animSetFrameAndSubframe(gCurrentActor, 0, 2, 0);
                    actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed);
                    gCurrentActor->subState = WALK_OFF_STEP_WAIT;
                    break;
                case WALK_OFF_STEP_PATROL:
                    actorMoveWithinZone(ENEMY_PATROL_LOOP, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0, 0.0f);
                    patrolPathStep(ENEMY_PATROL_LOOP, 0);
                    break;
            }
            break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

extern f32 gActorDefaultAccelY;
extern s16 gCsModelIds[];
extern EffectGridAsset gEffectSpriteBubble;

void actorNpcSealUpdate(void) {
    s16 i;

    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->accelY = gActorDefaultAccelY;
        gCurrentActor->y = gCurrentActor->floorY;
        gCurrentActor->drawDistance = 0x4B0;
        if (flagGet(0x9E, 0) != 0) {
            if (gBehaviourExtraState->id == 0x16) {
                gCurrentActor->state = SEAL_TALK_SPOT;
                gCurrentActor->subState = 0;
            } else {
                gCurrentActor->state = ENEMY_DEAD;
            }
        } else if (gBehaviourExtraState->id == 0x16) {
            gCurrentActor->state = ENEMY_DEAD;
        }
    }
    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        if (gActorGlobalState.volumeTriggerQueueOp[i] == ACTOR_MSG_COMMAND) {
            actorScriptStart(gCurrentActor, 0x2A3);
            gCurrentActor->state = SEAL_SWIM_OFF;
            gCurrentActor->subState = 0;
            camStartPath(gCurrentActor, 0x16, 1);
            flagSet(0x9E, 1, 0);
        }
    }
    switch (gCurrentActor->state) {
        case SEAL_SWIM_OFF:
            if (gCurrentActor->contactFlags & 4) {
                actorPitchEaseTowardPoint(ENEMY_PATROL_LOOP, 0, gBehaviourWorkState->targetX, gBehaviourWorkState->targetY, gBehaviourWorkState->targetZ, 0x46, 30.0f, 100.0f, 0);
                if (((randomNonNegative() >> 15) % 1000) >= 0x3A3) {
                    effectSetCallback(effectWobbleRiseUpdate);
                    effectSetDepth(1);
                    effectSetDuration(-1);
                    effectCreateAtPosition(&gEffectSpriteBubble, 0, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
                }
            } else {
                if ((gCurrentActor->contactFlags ^ gCurrentActor->prevContactFlags) & 1) {
                    actorScriptStart(gCurrentActor, 0x2A4);
                }
                actorMoveWithinZone(ENEMY_PATROL_LOOP, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0x200, 0.0f);
                if (gCurrentActor->speedY < -10.0f) {
                    gCurrentActor->roll = mathAngleEaseToward(gCurrentActor->roll, 0x400, 10.0f);
                }
            }
            patrolPathStep(ENEMY_PATROL_LOOP, 0);
            if (currentActorTestClearFlag() != 0) {
                gCurrentActor->state = ENEMY_DEAD;
            }
            break;
        case SEAL_TALK_SPOT:
            switch (gCurrentActor->subState) {
                case SEAL_TALK_STEP_PLACE:
                    zoneEntryGetPosition(2, 3, &gCurrentActor->x, &gCurrentActor->y, &gCurrentActor->z);
                    actorScriptStart(gCurrentActor, 0x2A6);
                    gCurrentActor->roll = 0;
                    gCurrentActor->subState++;
                    /* fallthrough */
                case SEAL_TALK_STEP_WAIT_NEAR:
                    if (actorIsTargetWithinDistance(0xC8) != 0) {
                        gCurrentActor->subState++;
                        if (flagGet(0xC1, 0) != 0) {
                            if (gPlayerCharacterId[0] == CHARACTER_DONKEY && flagGet(0xA5, 0) == 0) {
                                resQueueAttachActor(gCurrentActor, 0x1C, 2);
                            } else if (gPlayerCharacterId[0] != CHARACTER_DONKEY) {
                                resQueueAttachActor(gCurrentActor, 0x1C, 0);
                            }
                        } else if (gPlayerCharacterId[0] == CHARACTER_DONKEY) {
                            camStartPath(gCurrentActor, 0x1E, 1);
                            resQueueSetValue(1);
                            resQueueAttachActor(gCurrentActor, 0x1C, 1);
                            gCurrentActor->subState = SEAL_TALK_STEP_CUTSCENE;
                        } else {
                            resQueueAttachActor(gCurrentActor, 0x1C, 0);
                        }
                    }
                    break;
                case SEAL_TALK_STEP_WAIT_LEAVE:
                    if (flagGet(0xC1, 0) == 0 && actorIsTargetWithinDistance(0x12C) == 0) {
                        gCurrentActor->subState = SEAL_TALK_STEP_WAIT_NEAR;
                    }
                    break;
                case SEAL_TALK_STEP_CUTSCENE:
                    if (camIsCutsceneActive() == 0 && !(gCurrentActor->flags & 0x2000000)) {
                        resQueueAttachActor(gCurrentActor, 0x1C, 2);
                        gCurrentActor->subState = SEAL_TALK_STEP_DONE;
                    }
                    break;
            }
            modelSlotGetNodePos(gCsModelIds[58], 1, 1, &gCurrentActor->x, &gCurrentActor->y, &gCurrentActor->z);
            actorTurnTowardActorYaw(0xA, gBehaviourTargetActor);
            break;
    }
    currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
    actorUpdateModelMatrix(gCurrentActor, 0);
}


void actorPlaySoundSpawnBoneEffects(void) {
    f32 scale = gCurrentActor->sub4->scaleY / 0.15;

    sfxPlayActorSound(gCurrentActor, 0x114, 0x50, 0, 0, 0xFF, 0.5f, 0);
    if (gFrameCounter & 1) {
        effectSpawnActorBone(gCurrentActor, 1, scale);
        effectSpawnActorBone(gCurrentActor, 3, scale);
    } else {
        effectSpawnActorBone(gCurrentActor, 2, scale);
        effectSpawnActorBone(gCurrentActor, 4, scale);
    }
}


void actorSpawnOctagonRingsByTimer(void) {
    f32 v;
    f32 nodeX;
    f32 nodeY;
    f32 nodeZ;
    f32 s;
    f32 pad;
    s16 i;

    v = gCurrentActor->sub4->model->frame;
    if (v > 83.0f) {
        actorPlaySoundSpawnBoneEffects();
        v = gCurrentActor->sub4->model->frame;
    }
    if (v > 2.0f && v < 90.0f) {
        i = 1;
        if (gFrameCounter % 6 == 0) {
            s = (v / 70.0 > 1.0) ? 1.0 : v / 70.0;
            do {
                actorGetNodePos(gCurrentActor, i, &nodeX, &nodeY, &nodeZ);
                effectSpawnOctagonRing((s * 0.3 < 0.15) ? 0.15 : s * 0.3, nodeX, nodeY + 3.0f, nodeZ);
                i++;
            } while (i < 5);
        }
    }
}


void effectSpawnColoredParticleAtPoint(u8 r, u8 g, u8 b, f32 x, f32 y, f32 z, void *particleGfx, f32 scale) {
    effectSetMaxDistance(1000);
    effectSetFrameDelay(0xFF);
    effectSetStartFrame(((randomNonNegative() >> 15) % 0x7FFF) % 11);
    effectSetColor(r, g, b, 0xFF);
    effectSetCallback(effectLinearFadeAlphaUpdate);
    effectSetSpeed(2);
    effectCreateAtPosition(particleGfx, scale * 0.2, x, y, z);
}

void actorSpawnParticlesAlongNodeLoop(u8 startNode, u8 endNode, u8 colorIndex, void *particleGfx) {
    f32 scale;
    f32 node1X;
    f32 node1Y;
    f32 node1Z;
    f32 node2X;
    f32 node2Y;
    f32 node2Z;
    f32 frac;
    s16 i;
    s16 j;

    scale = gCurrentActor->sub4->scaleY / 0.15;
    scale = scale / 1.5;
    for (i = startNode; i <= endNode; i++) {
        for (j = 0; j < 3.0; j++) {
            frac = (f32)j / 3.0;
            actorGetNodePos(gCurrentActor, i, &node1X, &node1Y, &node1Z);
            if (i < endNode) {
                actorGetNodePos(gCurrentActor, i + 1, &node2X, &node2Y, &node2Z);
            } else {
                actorGetNodePos(gCurrentActor, startNode, &node2X, &node2Y, &node2Z);
            }
            effectSpawnColoredParticleAtPoint(sScriptParticleColors[colorIndex].r, sScriptParticleColors[colorIndex].g, sScriptParticleColors[colorIndex].b, (node2X - node1X) * frac + node1X, (node2Y - node1Y) * frac + node1Y, (node2Z - node1Z) * frac + node1Z, particleGfx, scale);
        }
    }
}

extern EffectGridAsset sEffectSparkConfig;

void actorSpawnParticlesAlongNodeRanges(void) {
    actorSpawnParticlesAlongNodeLoop(1, 0xB, 6, &sEffectSparkConfig);
    actorSpawnParticlesAlongNodeLoop(0x20, 0x30, 6, &sEffectSparkConfig);
    actorSpawnParticlesAlongNodeLoop(0xC, 0x16, 2, &sEffectSparkConfig);
    actorSpawnParticlesAlongNodeLoop(0x17, 0x1F, 2, &sEffectSparkConfig);
}



extern s32 gGlobalCutsceneFlags;

void actorScriptedUpdate(void) {
    ScriptedActorState *state;
    f32 nodePosX;
    f32 nodePosY;
    f32 nodePosZ;
    f32 scale;

    state = C46V->scriptState;
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        scale = gCurrentActor->sub4->scaleY;
        controllerAnimFree(gCurrentActor);
        controllerAnimInit(gCurrentActor, state->animAssetId);
        gCurrentActor->collision = actorSub140CreateFromModel(gCurrentActor);
        gCurrentActor->segmentFlags = 0;
        gCurrentActor->drawDistance = 0xFA0;
        gBehaviourAnimState->flags |= 0x20;
        gCurrentActor->flags &= ~0x01000000;
        gCurrentActor->collisionMode = 1;
        switch (state->animAssetId) {
            case 0x21:
                if (gCurrentMap == 0x98 || gCurrentMap == MAP_LEVEL_INTROS) {
                    gCurrentActor->flags |= 0x400;
                    gBehaviourAnimState->flags |= 0x100;
                }
                /* fallthrough */
            case 0x22:
            case 0x23:
                actorAllocBoneRotations(2, 1);
                break;
            case MODEL_ASSET_DIDDY:
            case MODEL_ASSET_DONKEY:
            case MODEL_ASSET_LANKY:
            case MODEL_ASSET_TINY:
            case MODEL_ASSET_CHUNKY:
                gBehaviourAnimState->flags |= 0x1000;
                gCurrentActor->flags |= 0x400;
                gCurrentActor->floorNodeId = 1;
                gCurrentActor->flags |= 0x1000;
                actorAllocBoneRotations(2, 1);
                playerKongHolsterGun(gCurrentActor);
                break;
            case 0x17:
                gCurrentActor->floorNodeId = 1;
                /* fallthrough */
            case MODEL_ASSET_ENGUARDE:
            case 0x49:
                state->anchorNode = 9;
                /* fallthrough */
            case 0x6B:
            case 0x88:
                gCurrentActor->flags |= 0x1000;
                /* fallthrough */
            case MODEL_ASSET_ARMYDILLO:
            case MODEL_ASSET_PROJECTILE_ENEMY:
            case MODEL_ASSET_PUFFTOSS:
            case 0x58:
                gBehaviourAnimState->flags |= 0x100;
                /* fallthrough */
            case 0x27:
            case 0x2D:
            case 0x66:
                gCurrentActor->flags |= 0x400;
                break;
            case 0x31:
                if (gGlobalCutsceneFlags & 2) {
                    animSetLoopLimit(gCurrentActor, 1, 1);
                    animSetFinished(gCurrentActor, 1, 1);
                    animSetFrameAndSubframe(gCurrentActor, 1, 1, 0);
                }
                gBehaviourAnimState->flags |= 0x1000;
                gBehaviourAnimState->flags |= 0x100;
                gCurrentActor->flags |= 0x400;
                break;
            case MODEL_ASSET_FUNKY:
                gCurrentActor->floorNodeId = 1;
                if (!(gGlobalCutsceneFlags & 2)) {
                    gCurrentActor->segmentFlags = 1;
                }
                break;
            case MODEL_ASSET_CHAIN_ROPE:
                gCurrentActor->flags |= 0x800000;
                gBehaviourAnimState->flags |= 0x100;
                gCurrentActor->flags |= 0x400;
                break;
            case 0x37:
                gCurrentActor->flags |= 0x400;
                animSetLoopLimit(gCurrentActor, 0, 1);
                animSetFinished(gCurrentActor, 0, 1);
                animSetFrameAndSubframe(gCurrentActor, 0, gBehaviourExtraState->respawnDelay, 0);
                break;
            case 0x45:
                scale *= 10.0f;
                /* fallthrough */
            case MODEL_ASSET_BANANA_FAIRY:
                gCurrentActor->floorNodeId = 2;
                gCurrentActor->flags |= 0x400;
                break;
            case MODEL_ASSET_MAD_JACK:
                gCurrentActor->terminalSpeedY = -10.0f;
                gCurrentActor->flags |= 0x400;
                break;
            case 0x25:
                gCurrentActor->terminalSpeedY = -2000.0f;
                gCurrentActor->flags |= 0x400;
                gCurrentActor->segmentFlags = -1;
                break;
            case MODEL_ASSET_CRANKY:
                gBehaviourAnimState->flags |= 0x1000;
                if (gCurrentMap == MAP_DK_RAP) {
                    gCurrentActor->segmentFlags = 0;
                } else {
                    gCurrentActor->segmentFlags = 2;
                }
                /* fallthrough */
            case MODEL_ASSET_CANDY:
            case 0xDC:
            case 0xDD:
            case 0xDE:
            case 0xDF:
            case 0xE3:
                gCurrentActor->flags |= 0x400;
                break;
            case 0xE2:
                scale *= 8.0f;
                actorSetUniformScale(gCurrentActor, scale);
                gCurrentActor->roll = 0xC8;
                actorStepMotionAndBounds();
                actorSpawnParticlesAlongNodeRanges();
                break;
            case MODEL_ASSET_KROOL:
                if (gCurrentMap == MAP_KROOL_FIGHT_LANKY) {
                    gCurrentActor->segmentFlags = 1;
                } else {
                    gCurrentActor->segmentFlags = 5;
                }
                /* fallthrough */
            case 0x70:
                gBehaviourAnimState->flags |= 0x1000;
                gCurrentActor->floorNodeId = 1;
                /* fallthrough */
            case 0x69:
                gCurrentActor->flags |= 0x400;
                gCurrentActor->flags |= 0x1000;
                break;
        }
        actorSetUniformScale(gCurrentActor, scale);
        if (gCurrentMap == 0xD0) {
            gBehaviourAnimState->flags |= 0x100;
            gCurrentActor->flags &= ~0x01000000;
        }
    }
    actorGetNodePosOrPosition(gCurrentActor, &nodePosX, &nodePosY, &nodePosZ);
    actorKongChainUpdate();
    actorScriptedCommandUpdate();
    gCurrentActor->contactFlags = 0;
    gCurrentActor->prevContactFlags = 0;
    if (gBehaviourTargetActor != gPrimaryPlayerActor) {
        actorTrackBoneTowardTarget(HEAD_TRACK_TARGET);
    }
    switch (gCurrentActor->sub4->model->animId) {
        case 0x3EA:
            gCurrentActor->segmentFlags = 0;
            break;
        case 0x8E:
        case 0x320:
        case 0x32F:
        case 0x341:
        case 0x3CC:
        case 0x52F:
        case 0x63A:
            if (gBehaviourAnimState->flags & 0x1000) {
                gBehaviourAnimState->flags &= ~0x1000;
                currentActorAnimFinish(0);
                if (state->animAssetId == MODEL_ASSET_KROOL) {
                    currentActorAnimFinish(1);
                }
            }
            break;
        case 0x530:
            currentActorAnimSetFrame(1, 0);
            break;
        case 0x531:
        case 0x62C:
            if (!(gBehaviourAnimState->flags & 0x1000)) {
                gBehaviourAnimState->flags |= 0x1000;
                currentActorAnimSetFrame(0, 0);
            }
            break;
        case 0x92:
            if (!(gBehaviourAnimState->flags & 0x1000) && gCurrentActor->sub4->model->frame >= 127.0f) {
                gBehaviourAnimState->flags |= 0x1000;
                currentActorAnimSetFrame(0, 0);
            }
            break;
        case 0x434:
            if (gCurrentActor->sub4->model->frame < 60.0f) {
                break;
            }
            /* fallthrough */
        case 0x436:
            if (!(gFrameCounter & 1)) {
                effectSetMaxDistance(0x7D0);
                effectSetFrameDelay(3);
                effectSetColor(0x32, 0x32, 0x32, 0xFF);
                effectSpawnBoneDefault(gCurrentActor, 1, 1.3f, 0, 0, 0, -0x50);
            }
            break;
        case 0x4DA:
        case 0x4DB:
        case 0x4DC:
        case 0x4DD:
        case 0x4DE:
            if (!(gFrameCounter & 3)) {
                effectSetDepth(1);
                effectSetCallback(effectShrinkFadeMatrixUpdate);
                effectCreateAtActorBone(&gEffectSpriteSparklesBlue, 0.6f, gCurrentActor, 2, EFFECT_ANCHOR_NONE);
            }
            break;
        case 0x4C7:
            if (gCurrentActor->sub4->model->frame >= 23.0f && gCurrentActor->subState != 0) {
                gCurrentActor->subState = 0;
                projectileGetTargetCoords(gCurrentActor, 2);
                projectileSpawnNodeEntry(0x29, 0xCB, 0.4f, gCurrentActor->yaw, 400.0f, 0, gCurrentActor);
            }
            break;
        case 0x54D:
            if (gCurrentActor->sub4->model->speed == 0) {
                gCurrentActor->state = ENEMY_DEAD;
            } else if (gCurrentActor->sub4->model->frame < 210.0f) {
                effectSpawnActorBoneEffects(BONE_FX_FIRE_SKIP_LOW_BONES);
            } else if (gCurrentActor->sub4->model->frame < 235.0f) {
                effectSpawnActorBoneEffects(BONE_FX_GREY_SPARKS_SKIP_LOW_BONES);
            }
            break;
        case 0x549:
            if (gCurrentActor->sub4->model->frame > 65.0f && gCurrentActor->sub4->model->frame < 101.0f) {
                effectSpawnChildAtNode(2, (randomNonNegative() >> 15) % 2048 + gCurrentActor->yaw - 0x400, (randomNonNegative() >> 15) % 2048);
            }
            break;
        case 0x498:
            if (gCurrentActor->sub4->model->frame < 2.0f) {
                effectSpawnActorScale(gCurrentActor);
            }
            effectActorCheckGroundScaleSpawn(gCurrentActor);
            break;
        case 0x43E:
            actorSpawnOctagonRingsByTimer();
            break;
        case 0x43D:
        case 0x440:
            actorPlaySoundSpawnBoneEffects();
            break;
        case 0x43F:
            if (gCurrentActor->sub4->model->frame < 68.0f) {
                actorPlaySoundSpawnBoneEffects();
            }
            if (gCurrentActor->sub4->model->frame > 65.0f) {
                sfxStopSlotSound(gCurrentActor, 0);
            }
            break;
        case 0x52E:
            if (gCurrentActor->sub4->model->frame < 2.0f) {
                effectCreateAtActorBone(&gEffectSpriteImpactFlash, 1.5f, gCurrentActor, 6, EFFECT_ANCHOR_NONE);
            }
            break;
        case 0x527:
        case 0x528:
            actorSetGroupState(3, 0xA);
            break;
        case 0x52A:
            actorSetGroupState(3, 3);
            break;
    }
    if (gCurrentMap == 0xD0 && (gCurrentActor->flags & 0x1000)) {
        commandQueuePush(gCurrentActor, gCurrentActor->x, gCurrentActor->y + 30.0f, gCurrentActor->z, 0xFF, 0xFF, 0xFF, 0xFF, 0);
    }
    if (gCurrentActor->sub4->animId == 0x22A) {
        if ((randomNonNegative() >> 15) % 100 >= 0x47 || gCurrentActor->subState != 0) {
            effectSpawnJointBeam(7, 0xB, 0x11, 0x20);
            effectSpawnJointBeam(0xC, 0x10, 0x11, 0x20);
            sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x8A, 0x64, 0x7F, 0x28, 0, 0.3f, 0);
            gCurrentActor->flags |= 4;
        } else {
            gCurrentActor->flags &= ~4;
            sfxStopSlotSound(gCurrentActor, 0);
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void actorNpcFlagCountQuestUpdate(void) {
    s32 dist;
    f32 pad0;
    f32 pad1;
    u8 flag1;
    u8 flag2;
    u8 flag3;
    u8 flag4;
    u8 inRange;

    dist = (gPrimaryPlayerActor->x - gCurrentActor->x) * (gPrimaryPlayerActor->x - gCurrentActor->x) + (gPrimaryPlayerActor->y - gCurrentActor->y) * (gPrimaryPlayerActor->y - gCurrentActor->y) + (gPrimaryPlayerActor->z - gCurrentActor->z) * (gPrimaryPlayerActor->z - gCurrentActor->z);
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->eyeHeight = 0x19;
        actorUpdatePrevContactFlags(gCurrentActor);
        if (flagGet(0x1E, 2) == 0) {
            camStartPath(gCurrentActor, 0x14, 1);
            flagSet(0x1E, 1, 2);
        }
        if (flagGet(0xBF, 0) == 0) {
            if (flagGet(0xBA, 0) && flagGet(0xBB, 0) && flagGet(0xBC, 0) && flagGet(0xBD, 0) && flagGet(0xBE, 0)) {
                gCurrentActor->state = FLAG_QUEST_REWARD;
                gCurrentActor->subState = 0;
            } else if (flagGet(0xBA, 0) || flagGet(0xBB, 0) || flagGet(0xBC, 0) || flagGet(0xBD, 0) || flagGet(0xBE, 0)) {
                gCurrentActor->state = FLAG_QUEST_PROGRESS;
                gCurrentActor->subState = 0;
            } else {
                gCurrentActor->state = FLAG_QUEST_INTRO;
                gCurrentActor->subState = 0;
            }
        } else {
            gCurrentActor->state = FLAG_QUEST_DONE;
            gCurrentActor->subState = 0;
        }
    }
    actorScriptedCommandUpdate();
    switch (gCurrentActor->state) {
        case FLAG_QUEST_INTRO:
            switch (gCurrentActor->subState) {
                case QUEST_INTRO_STEP_FAR:
                    inRange = dist < 0xF424;
                    if (inRange) {
                        gCurrentActor->subState++;
                    }
                    break;
                case QUEST_INTRO_STEP_NEAR:
                    inRange = dist < 0x2710;
                    if (inRange) {
                        actorScriptStart(gCurrentActor, 0x3A4);
                        resQueueAttachActor(gCurrentActor, 0x17, 0);
                        gCurrentActor->subState++;
                    }
                    break;
            }
            break;
        case FLAG_QUEST_PROGRESS:
            inRange = dist < 0x2710;
            if (inRange && gCurrentActor->subState == 0) {
                flag4 = flagGet(0xBD, 0);
                flag3 = flagGet(0xBC, 0);
                flag2 = flagGet(0xBB, 0);
                flag1 = flagGet(0xBA, 0);
                gTextNumberArg = flagGet(0xBE, 0) + flag1 + flag2 + flag3 + flag4;
                resQueueAttachActor(gCurrentActor, 0x17, 2);
                gCurrentActor->subState++;
            }
            break;
        case FLAG_QUEST_DONE:
            inRange = dist < 0x2710;
            if (inRange && gCurrentActor->subState == 0 && camIsCutsceneActive() == 0) {
                camStartPath(gCurrentActor, 0x18, 1);
                resQueueAttachActor(gCurrentActor, 0x17, 3);
                gCurrentActor->subState++;
            }
            break;
        case FLAG_QUEST_REWARD:
            if (camIsCutsceneActive() == 0) {
                switch (gCurrentActor->subState) {
                    case QUEST_REWARD_STEP_START:
                        camStartPath(gCurrentActor, 0x17, 1);
                        resQueueSetValue(1);
                        resQueueAttachActor(gCurrentActor, 0x17, 1);
                        gCurrentActor->subState++;
                        break;
                    case QUEST_REWARD_STEP_TALK:
                        if (!(gCurrentActor->flags & 0x2000000)) {
                            csModelStateSetFirstByte(0xE, 0xA);
                            gCurrentActor->state = FLAG_QUEST_DONE;
                            gCurrentActor->subState = 0;
                        }
                        break;
                }
            }
            break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}
