#include "common.h"
#include "actor.h"
#include "sched.h"
#include "render.h"
#include "race.h"
#include "proto/global/10D2D0_health_hud.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/133A90_prox_path.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/15050_heap.h"
#include "proto/global/16550_inverse_trig.h"
#include "proto/global/166A0_random.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/8CA50_anim_list.h"
#include "proto/global/CC800_player_setup.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/D5E10_player_states.h"
#include "proto/global/E4090_player_input.h"
#include "proto/global/EFDC0_player_state_enter.h"
#include "proto/global/F56F0_player_weapon.h"
#include "proto/global/F9450_grid_nodes.h"
#include "proto/global/FCCD0_slot_queue.h"

enum ChildEffectMotion {
    CHILD_EFFECT_FOLLOW_TARGET = 0,
    CHILD_EFFECT_RISE = 1,
    CHILD_EFFECT_FALL = 2,
    CHILD_EFFECT_SPIRAL_AWAY = 3
};

enum PlayerMoveTier {
    MOVE_TIER_STOPPED = 0,
    MOVE_TIER_STOPPED_STILL = 1,
    MOVE_TIER_STOPPED_SHOP = 2,
    MOVE_TIER_LOW = 3,
    MOVE_TIER_HIGH = 4,
    MOVE_TIER_MAX = 5,
    MOVE_TIER_AIRBORNE = 6
};

enum PlayerCarryMoveTier {
    CARRY_MOVE_TIER_STOPPED = 0,
    CARRY_MOVE_TIER_MOVING = 1
};

extern Actor *gCurrentActor;
extern Actor *gActivePlayerActor;
extern u8 gPlayerCount;
extern u8 gCurrentPlayerIndex;
extern PlayerState *gActivePlayerState;
extern s16 gCurrentCharacterIndex;

// Player state table (indexed by Actor.state): handler and its flags.
typedef struct PlayerStateFn {
    /* 0x0 */ void (*fn)(void);
    /* 0x4 */ s16 flags;
    /* 0x6 */ s16 pad6;
} PlayerStateFn;

PlayerStateFn gPlayerStateHandlers[138] = {
    { playerStateCarried, 0x1 },
    { playerInputUpdate0, 0x1 },
    { playerStateFirstPerson, 0x210 },
    { playerStateFirstPersonSwim, 0x210 },
    { playerStateFairyCamera, 0x110 },
    { playerStateFairyCameraSwim, 0x110 },
    { playerInputUpdate1, 0x1 },
    { playerInputUpdateByMap, 0x40 },
    { playerInputUpdate5D, 0x40 },
    { playerInputUpdate5E, 0x40 },
    { playerInputUpdateNode3, 0x40 },
    { playerInputUpdateNode2, 0x40 },
    { playerStateIdle, 0x30 },
    { playerStateMove, 0x28 },
    { playerStateSkidTurn, 0 },
    { playerStateSlideCameraInit, 0 },
    { playerStateSlide, 0 },
    { playerStateSlideSteep, 0 },
    { playerStateSlideMedium, 0 },
    { playerStateSlideGentle, 0 },
    { playerStateSlideFall, 0 },
    { playerStateSlideBrake, 0 },
    { playerStateSlideReverse, 0 },
    { playerStateJump, 0xA0 },
    { playerInputUpdate5, 0 },
    { playerStateBoostedJump, 0xA0 },
    { playerStateFlapGlide, 0xA0 },
    { playerStateHover, 0xA0 },
    { playerStateGroundPound, 0xA0 },
    { playerStateCrouchLeap, 0xA0 },
    { playerStateFall, 0xA0 },
    { playerStateGunFall, 0xA0 },
    { playerStateLongFall, 0xA0 },
    { playerStateFellOut, 0 },
    { playerStateBackflip, 0xA0 },
    { playerInputUpdate1AndCheckLocomotion, 0 },
    { playerStateSlopeSlide, 0 },
    { playerStateTurnDecel, 0 },
    { playerStateAttack, 0 },
    { playerStateWalkDecel, 0 },
    { playerStateBrake, 0 },
    { playerStateRunAttack, 0 },
    { playerStateAirAttack, 0xA0 },
    { playerStateSteepSlide, 0 },
    { playerStateScriptTransition, 0 },
    { playerInputUpdate1WithZeroUnk4, 0 },
    { playerStateDecelMotion, 0 },
    { playerStateSlopeSlideArc, 0 },
    { playerInputUpdate8, 0 },
    { playerStateSwimTurn, 0x400 },
    { playerStateSwimTread, 0x400 },
    { playerStateSwimIdle, 0x400 },
    { playerStateSwimDrown, 0x400 },
    { playerStateSwimPaddle, 0x400 },
    { playerStateDeath, 0x401 },
    { playerStateHurtSwim, 0x400 },
    { playerStateRidingActor, 0x40 },
    { playerStateSwimSink, 0x401 },
    { playerInputUpdateNoop, 0x401 },
    { playerStateSwimDrift, 0x401 },
    { playerStateUnderwaterPaddle, 0 },
    { playerStateCrouchExit, 0 },
    { playerStateCrouchHighJump, 0xA0 },
    { playerStateSprintIdle, 0 },
    { playerStateSprintMove, 0 },
    { playerStateSprintJump, 0 },
    { playerStateLaunchWait, 0 },
    { playerStateLaunchWaitSwim, 0 },
    { playerStateLaunched, 0 },
    { playerStateDamageFallTumble, 0 },
    { playerStateHoldMoveRamp, 0x8 },
    { playerStateHoldPickup, 0 },
    { playerStateHoldWalk, 0 },
    { playerStateHoldRun, 0 },
    { playerStateHoldIdle, 0 },
    { playerStateHoldPutDown, 0 },
    { playerStateHoldJump, 0 },
    { playerStateHoldThrow, 0 },
    { playerStateSurfaceSwim, 0 },
    { playerStateSurfaceTreadWater, 0 },
    { playerStateSwimExit, 0 },
    { playerStateWaterJump, 0xA0 },
    { playerStateWarpPad, 0 },
    { playerStateWarpFade, 0 },
    { playerStateWarpShrink, 0 },
    { playerStateWalkToDestPoint, 0 },
    { playerInputUpdate12, 0 },
    { playerStateSwingHang, 0x40 },
    { playerStateSwingLeap, 0x80 },
    { playerStateMapPathHang, 0x40 },
    { playerStateMapPathJumpOff, 0x80 },
    { playerStateLedgeHang, 0 },
    { playerStateLedgeClimb, 0 },
    { playerStateGunIdle, 0x10 },
    { playerStateGunMove, 0 },
    { playerStateCrouch, 0 },
    { playerStateCrawl, 0 },
    { playerStateGunJump, 0 },
    { playerStateGunCrouch, 0 },
    { playerStateThrustFlight, 0 },
    { playerStateFairyPhoto, 0 },
    { playerStateFairyPhotoSwim, 0 },
    { playerStateSurfaceSwimSprint, 0x400 },
    { playerStateCutsceneIdle, 0 },
    { playerStateKnockbackTumble, 0 },
    { playerInputUpdate61, 0x40 },
    { playerStateBarrelBlast, 0 },
    { playerInputUpdate62, 0 },
    { playerInputUpdateWaitC9, 0 },
    { playerInputUpdate63, 0x40 },
    { playerStatePonytailTwirl, 0 },
    { playerStatePonytailFloat, 0 },
    { playerStateDamageFall, 0 },
    { playerStateDeathTransition, 0 },
    { playerStateExitTransition, 0 },
    { playerStateGameOver, 0 },
    { playerStateSquishDeath, 0 },
    { playerInputUpdate64, 0x40 },
    { playerStateTransformSparkles, 0 },
    { playerInputUpdate1InitScript0, 0 },
    { playerStateThrowCarried, 0 },
    { playerStateResumeFromCutscene, 0 },
    { playerStateCutsceneTransition, 0 },
    { playerStateCutscenePause, 0 },
    { playerInputUpdate65, 0 },
    { playerInputUpdate66, 0 },
    { playerStateSwimAnimalSurface, 0 },
    { playerStateSwimAnimalUnderwater, 0 },
    { playerStateSwimAnimalSurfaceCharge, 0 },
    { playerStateSwimAnimalUnderwaterCharge, 0 },
    { playerStateSwimAnimalLeap, 0 },
    { playerStateDialogueWait, 0 },
    { playerStateDialogueHold, 0 },
    { OVL_FN(void (*)(void), 0x80031B08) /* menuUpdateKioskActor (menu) */, 0 },
    { OVL_FN(void (*)(void), 0x80031A5C) /* menuActorStateDispatch (menu) */, 0 },
    { playerStateShrinkToPoint, 0 },
    { playerStateGrowFromPoint, 0 },
    { NULL, 0 },
};
f32 D_80750FA0[2] = { 0.0f, 60.0f }; // unreferenced
f32 gPlayerLargeModeScale = 0.3f;

void playerUpdateSoundEffect0(void) {
    playerUpdateCommon(0);
    playerWeaponSpawnMuzzleFlash(gCurrentActor, CHARACTER_DONKEY);
}

void playerUpdateSoundEffect2(void) {
    playerUpdateCommon(0);
    playerWeaponSpawnMuzzleFlash(gCurrentActor, CHARACTER_LANKY);
}

void playerUpdateSoundEffect3(void) {
    playerUpdateCommon(0);
    playerWeaponSpawnMuzzleFlash(gCurrentActor, CHARACTER_TINY);
}

void playerUpdateSoundEffect4(void) {
    playerUpdateCommon(0);
    playerWeaponSpawnMuzzleFlash(gCurrentActor, CHARACTER_CHUNKY);
}

void playerUpdateSoundEffect6(void) {
    playerUpdateCommon(0);
    playerWeaponSpawnMuzzleFlash(gCurrentActor, CHARACTER_RAMBI);
}

void playerUpdateSoundEffect1(void) {
    playerUpdateCommon(0);
    playerWeaponSpawnMuzzleFlash(gCurrentActor, CHARACTER_DIDDY);
}

void playerUpdateSoundEffect7(void) {
    actorOrNodeFlags(gCurrentActor, 3, 8);
    playerUpdateCommon(0);
    playerWeaponSpawnMuzzleFlash(gCurrentActor, CHARACTER_ENGUARDE);
}

void playerUpdateSoundEffect5(void) {
    playerUpdateCommon(0);
    playerWeaponSpawnMuzzleFlash(gCurrentActor, CHARACTER_KRUSHA);
}

void playerCheckAndResetCarriedActor(Actor *actor) {
    u8 state = actor->state;
    s16 flags = gPlayerStateHandlers[state].flags;

    if (flags & 0x200) {
        playerLeaveViewMode(actor, state != PLAYER_STATE_FIRST_PERSON);
    } else if (flags & 0x100) {
        playerLeaveFairyCamera(gActivePlayerState);
    }
}

Actor *actorResolveKillCreditOwner(Actor *actor) {
    Actor *original = actor;

    if (actor == NULL) {
        return actor;
    }
    switch (actor->collisionFlags) {
        case ACTOR_CLASS_PROJECTILE:
            actor = actor->parentActor;
            break;
        case ACTOR_CLASS_OBJECT:
            actor = actor->parentActor;
            break;
    }
    if (actor != NULL && (actor->collisionFlags == ACTOR_CLASS_PLAYER || actor->collisionFlags == ACTOR_CLASS_ENEMY)) {
        return actor;
    }
    return original;
}

void playerSetRecentAttacker(Actor *attacker, PlayerState *state) {
    s32 clear = 0;
    PlayerState *attackerState;

    if (attacker == NULL) {
        clear = 1;
    } else if (attacker->collisionFlags & 1) {
        attackerState = attacker->customState;
        state->attackerPlayerIndex = attackerState->playerIndex;
        state->attackerSpawnNodeId = 0;
    } else if (attacker->collisionFlags & 2) {
        state->attackerPlayerIndex = -1;
        state->attackerSpawnNodeId = spawnNodeIdForActor(attacker);
    } else {
        clear = 1;
    }
    if (clear != 0) {
        gActivePlayerState->hitSourceSpawnNodeId = 0;
        gActivePlayerState->hitSourcePlayerIndex = -1;
    }
    state->attackTimer = 5;
}

void playerRecordHitSource(Actor *player, Actor *source, s32 strength) {
    PlayerState *state = player->customState;
    PlayerState *sourceState;
    s32 bad;
    s32 ok;

    ok = 0;
    bad = 0;
    if (source == NULL) {
        bad = 1;
    } else if (source->collisionFlags == ACTOR_CLASS_PLAYER) {
        ok = 1;
        sourceState = source->customState;
        state->hitSourcePlayerIndex = sourceState->playerIndex;
        state->hitSourceSpawnNodeId = 0;
    } else if (source->collisionFlags == ACTOR_CLASS_ENEMY) {
        state->hitSourceSpawnNodeId = spawnNodeIdForActor(source);
        ok = 1;
        state->hitSourcePlayerIndex = -1;
    } else {
        bad = 1;
    }
    if (bad != 0) {
        state->hitSourceSpawnNodeId = 0;
        state->hitSourcePlayerIndex = -1;
    }
    if (ok != 0) {
        state->hitModelId = source->sub4->model->animId;
        state->hitStrength = strength;
    }
}


extern PlayerStruct *gPlayerSlots;


s32 playerHitSourceIsStale(s32 minStrength) {
    s8 idx = gActivePlayerState->hitSourcePlayerIndex;
    s32 ret = 1;
    Actor *actor = NULL;

    if (idx >= 0) {
        actor = gPlayerSlots[idx].actor;
    } else {
        s8 spawnNodeId = gActivePlayerState->hitSourceSpawnNodeId;

        if (spawnNodeId > 0) {
            actor = spawnNodeActivate(spawnNodeId, 0);
        }
    }
    if (actor != NULL && gActivePlayerState->hitModelId == actor->sub4->model->animId && gActivePlayerState->hitStrength >= minStrength) {
        ret = 0;
    }
    return ret;
}

void playerClearStaleHitSource(void) {
    if (playerHitSourceIsStale(-1) != 0) {
        gActivePlayerState->hitSourcePlayerIndex = -1;
        gActivePlayerState->hitSourceSpawnNodeId = 0;
    }
}

void playerClearCarriedItemState(void) {
    gActivePlayerState->chargeTimer = -1;
    sfxStopSlotSound(gCurrentActor, 1);
}


void playerCheckAndClearCarriedItem(void) {
    if (gActivePlayerState->chargeTimer != -1 && (flagGet(0x179, 0) == 0 || gCurrentActor->floorSlopeFactor != 0.0f || (gGlobalOverlayFlags & 0x800000) || slotQueueGetValue(SLOT_ABILITY_ENERGY, gActivePlayerState->playerIndex) == 0)) {
        playerClearCarriedItemState();
        gActivePlayerState->chargeTimer = -1;
        return;
    }
    if (gActivePlayerState->chargeTimer != -1) {
        if (gPlayerPadState[gCurrentPlayerIndex].heldButtons & 0x4000) {
            if (gActivePlayerState->chargeTimer > 0) {
                if (gActivePlayerState->chargeTimer < 0x1E && !(gFrameCounter & 3)) {
                    effectSpawnBurst(0);
                }
                gActivePlayerState->chargeTimer = gActivePlayerState->chargeTimer - 1;
                if (gActivePlayerState->chargeTimer == 0x1E) {
                    sfxPlayActorSound(gCurrentActor, 0x104, 0x3C, 1, 1, 0xFF, 1.0f, 0);
                }
            } else if (!(gFrameCounter & 1)) {
                effectSpawnBurst(1);
            }
        } else {
            if (gActivePlayerState->chargeTimer == 0 && (gCurrentActor->contactFlags & 1)) {
                gCurrentActor->state = 0x2D;
                gCurrentActor->subState = 0;
                slotQueueUpdate(SLOT_ABILITY_ENERGY, 0, 0);
                slotQueueAddValue(SLOT_ABILITY_ENERGY, gActivePlayerState->playerIndex, (s16)-slotQueueGetCountStep(SLOT_ABILITY_ENERGY));
                actorScriptStartByIndex(gCurrentActor, 0x42);
                sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0xF2, 0xFF, 0x7F, 0);
                gCurrentActor->speedXZ = 0.0f;
            }
            playerClearCarriedItemState();
        }
    }
}

void playerUpdateSlopeSlidePhysics(void) {
    if ((gCurrentActor->contactFlags & 0x221) == 1) {
        if (gCurrentActor->floorSlopeFactor != 0.0f) {
            if (!(gCurrentActor->prevContactFlags & 1) || gCurrentActor->floorSlopePitch < 0x226 || (gCurrentActor->floorTriSurface[0] == 0xC && gCurrentActor->speedXZ > 40.0f)) {
                gActivePlayerState->slopeFrames = 0x32;
            }
            gActivePlayerState->slopeFrames = gActivePlayerState->slopeFrames + 1;
        } else {
            gActivePlayerState->slopeFrames = 0;
        }
    }
}

extern s32 gMapActiveFrameCount;
extern s32 gMapWarpCount;
extern s32 gMapPauseCount;
extern s32 gCurrentMap;
extern u8 gSeqCurrentId[4];
extern u8 gPlayerInputSource;
extern s16 gMapBoundMinX;
extern s16 gMapBoundMinZ;
extern s16 gMapBoundMaxX;
extern s16 gMapBoundMaxZ;
extern EffectGridAsset gEffectSpriteMelonSpin;

void func_80026D40(void *, u8);
f32 sqrtf(f32);

void playerUpdateCommon(s32 mode) {
    f32 dist;
    f32 screenX;
    f32 screenY;
    u8 heavyImpact;
    u8 groundImpact;
    u8 floorType;
    u8 materialType;
    Actor *attacker;
    EffectNode *fx;
    f32 nodeX;
    f32 nodeY;
    f32 nodeZ;
    s16 flags;
    f32 projX;
    f32 projY;

    attacker = gCurrentActor;
    gActivePlayerState = gCurrentActor->customState;
    switch (gPlayerInputSource) {
        case INPUT_SOURCE_PAD:
            gCurrentActor->flags |= 0x400000;
            break;
        default:
            gCurrentActor->flags &= ~0x400000;
            break;
    }
    gCurrentActor->flags &= ~0x08000000;
    gPlayerSlots[gCurrentPlayerIndex].prevFov = gPlayerSlots[gCurrentPlayerIndex].fov;
    if (gCurrentActor->renderFlags & 0x100) {
        gActivePlayerState->lastFrame = gGameFrameCounter;
    }
    if (gActivePlayerState->targetScale[0] == gActivePlayerState->currentScale[0] && gCurrentActor->state != PLAYER_STATE_WARP_SHRINK) {
        if (gCurrentActor->actorType == ACTOR_PLAYER_LANKY) {
            gCurrentActor->eyeHeight = 0xB;
        } else {
            gCurrentActor->eyeHeight = gCurrentActor->collision->scaledRadius * 0.15 * 0.5;
        }
    }
    playerCheckQueueDropCallback();
    flags = gPlayerStateHandlers[gCurrentActor->state].flags;
    if (flags & 8) {
        gCurrentActor->flags2 |= 2;
    } else {
        gCurrentActor->flags2 &= ~2;
    }
    if ((flags & 0x20) && gActivePlayerState->invulnTimer == 0 && gCurrentActor->actorType != ACTOR_PLAYER_RAMBI && gCurrentActor->actorType != ACTOR_PLAYER_ENGUARDE) {
        gCurrentActor->flags2 |= 0x10;
    } else {
        gCurrentActor->flags2 &= ~0x10;
        gCurrentActor->flags &= ~0x800;
    }
    if (gActivePlayerState->invulnTimer != 0) {
        gActivePlayerState->invulnTimer--;
    }
    if (flags & 0x40) {
        gCurrentActor->flags |= 0x4000;
    } else {
        gCurrentActor->flags &= ~0x4000;
    }
    if ((flags & 0x80) && gActivePlayerState->respawnTimer == 0 && gCurrentActor->actorType != ACTOR_PLAYER_RAMBI && gCurrentActor->actorType != ACTOR_PLAYER_ENGUARDE) {
        gCurrentActor->flags2 |= 0x20;
    } else {
        gCurrentActor->flags2 &= ~0x20;
    }
    if (gActivePlayerState->respawnTimer != 0) {
        gActivePlayerState->respawnTimer--;
    }
    if (gActivePlayerState->damageCooldown != 0) {
        gActivePlayerState->damageCooldown--;
    }
    playerUpdateScaleAndPhysics();
    playerCheckAndClearCarriedItem();
    playerUpdateSlopeSlidePhysics();
    if (gSeqCurrentId[1] == 0x6B && gCurrentActor->state != PLAYER_STATE_TWIRL) {
        sfxStopChannel(0x6B, 0);
    }
    if (gActivePlayerState->barrelCooldown != 0) {
        gActivePlayerState->barrelCooldown--;
    }
    if (gCurrentActor->flags2 & 0x20) {
        proxPathUpdateAllPlayers();
    }
    gridSetNodeBounds(gCurrentPlayerIndex, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, gCurrentActor->sub4->scaleY / 0.15 * 20.0);
    if (gPlayerCount == 1) {
        if (gCurrentActor->renderFlags & 0x1000) {
            gCurrentActor->renderFlags |= 0x200;
        }
    }
    gCurrentActor->renderFlags &= ~0x1000;
    gPlayerStateHandlers[gCurrentActor->state].fn();
    gActivePlayerState->hitStatus = collisionGetHitStatus();
    if (gPlayerCount == 1) {
        gCurrentActor->renderFlags &= ~0x200;
    }
    if ((gActivePlayerState->stateFlags & 0x01000000) && gActorGlobalState.grabCandidateReceived != 0 && gCurrentActor->state != PLAYER_STATE_HOLD_PICKUP) {
        playerStateQueueCallback(PLAYER_CALLBACK_HOLD_PICKUP, NULL, gCurrentPlayerIndex);
    }
    heavyImpact = collisionGetHazardFloorKind();
    groundImpact = collisionGetHazardFloorContact();
    floorType = collisionIsBelowHazardSurface();
    materialType = collisionGetVoidFloorContact();
    if (gCurrentActor->flags2 & 0x10) {
        playerCheckLedgeGrab();
    }
    gActivePlayerState->stateStep = 0;
    gActivePlayerState->stateFlags &= ~0x40000000;
    playerUpdateIdleVariantsAndBubbles();
    gActivePlayerState->prevState = gActivePlayerActor->state;
    if (gPlayerCount >= 2) {
        if (gCurrentActor->contactFlags & 1) {
            if (gActivePlayerState->attackTimer != 0) {
                gActivePlayerState->attackTimer--;
            } else {
                gActivePlayerState->attackerPlayerIndex = -1;
                gActivePlayerState->attackerSpawnNodeId = 0;
            }
        }
        playerClearStaleHitSource();
        if (gActivePlayerState->attackerPlayerIndex >= 0 && gActivePlayerState->attackerPlayerIndex != gActivePlayerState->playerIndex) {
            attacker = gPlayerSlots[gActivePlayerState->attackerPlayerIndex].actor;
        } else if (gActivePlayerState->attackerSpawnNodeId > 0) {
            attacker = spawnNodeActivate(gActivePlayerState->attackerSpawnNodeId, 0);
        }
        if (gMpSettings.matchType == 0) {
            if (gActivePlayerActor->state == PLAYER_STATE_CROUCH) {
                if (gActivePlayerState->effectTimer != 0) {
                    gActivePlayerState->effectTimer--;
                }
                if (gActivePlayerState->effectObj == NULL) {
                    effectSetDuration(-1);
                    effectSetFrameDelay(0);
                    effectSetColor(0xFF, 0xFF, 0xFF, 0x78);
                    effectSetScreenSpace();
                    gActivePlayerState->effectObj = effectCreateAtPosition(&gEffectSpriteMelonSpin, 0.7f, gActivePlayerActor->x, gActivePlayerActor->y, gActivePlayerActor->z);
                }
            } else {
                if (gActivePlayerState->effectTimer < 0x78) {
                    gActivePlayerState->effectTimer++;
                }
                if (gActivePlayerState->effectObj != NULL) {
                    fx = gActivePlayerState->effectObj;
                    gActivePlayerState->effectObj = NULL;
                    effectFreeAndUnlink(fx);
                }
            }
            fx = gActivePlayerState->effectObj;
            if (fx != NULL) {
                actorGetNodePos(gActivePlayerActor, 1, &nodeX, &nodeY, &nodeZ);
                camProjectToScreen(nodeX, nodeY, nodeZ, &projX, &projY, NULL, 1.0f, 0);
                fx->x = projX * 4.0f;
                fx->y = projY * 4.0f;
                fx->z = 5.0f;
                dist = sqrtf(SQ(gPlayerSlots[0].camX - nodeX) + SQ(gPlayerSlots[0].camY - nodeY) + SQ(gPlayerSlots[0].camZ - nodeZ));
                fx->scaleX = gCurrentActor->sub4->scaleX * (1000.0f / dist) * 6.666666666666667 * 0.7 * 0.008333334f * (f32)gActivePlayerState->effectTimer;
                fx->scaleY = fx->scaleX;
            }
        }
    }
    if (gActivePlayerState->surfaceTimer != 0) {
        gActivePlayerState->surfaceTimer--;
    }
    if (groundImpact != 0) {
        playerStateQueueCallback(PLAYER_CALLBACK_HAZARD_FLOOR_CONTACT, attacker, gCurrentPlayerIndex);
    }
    switch (heavyImpact) {
        default:
            gActivePlayerState->breathTimer = 0;
            break;
        case HAZARD_FLOOR_DAMAGE:
            if (gActivePlayerState->stateFlags & 0x10) {
                gActivePlayerState->breathTimer = 0;
            } else {
                gActivePlayerState->breathTimer++;
                playerStateQueueCallback(PLAYER_CALLBACK_DAMAGE, attacker, gCurrentPlayerIndex);
                if (gCurrentActor->state != PLAYER_STATE_DEATH && gCurrentActor->state != 0x3B && gActivePlayerState->surfaceTimer == 0) {
                    s16 snd = 0x2C0;
                    if (gCurrentMap == MAP_FUNGI_FOREST) {
                        snd = 0x3B0;
                    }
                    sfxPlayFromActorWithAltitudeCheck(gCurrentActor, snd, 0xFF, 0x7F, 0);
                }
            }
            break;
        case HAZARD_FLOOR_LETHAL:
            gActivePlayerState->stateFlags |= 0x1000;
            if (!(gActivePlayerState->stateFlags & 0x10)) {
                if (gCurrentActor->state != PLAYER_STATE_DEATH && gCurrentActor->state != 0x3B && gActivePlayerState->surfaceTimer == 0) {
                    sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x2C0, 0xFF, 0x7F, 0);
                }
                if (gCurrentMap == MAP_FUNGI_FOREST_BOSS || gCurrentMap == MAP_ANGRY_AZTEC_BOSS) {
                    playerStateQueueCallback(0x40, attacker, gCurrentPlayerIndex);
                } else {
                    playerStateQueueCallback(PLAYER_CALLBACK_HEAVY_DAMAGE, attacker, gCurrentPlayerIndex);
                }
            }
            break;
    }
    if (floorType != 0) {
        playerStateQueueCallback(PLAYER_CALLBACK_HAZARD_SURFACE_DAMAGE, attacker, gCurrentPlayerIndex);
        if (gActivePlayerState->surfaceTimer == 0) {
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x2C0, 0xFF, 0x7F, 0);
        }
    }
    actorGetNodePos(gActivePlayerActor, 6, &((PlayerStruct *)gPlayerSlots)[gCurrentPlayerIndex].headX, &gPlayerSlots[gCurrentPlayerIndex].headY, &gPlayerSlots[gCurrentPlayerIndex].headZ); // FAKE: redundant (PlayerStruct *) cast on the first gPlayerSlots address steers regalloc
    camProjectToScreen(gActivePlayerActor->x, gPlayerSlots[gCurrentPlayerIndex].headY, gActivePlayerActor->z, &screenX, &screenY, NULL, 1.0f, gCurrentPlayerIndex);
    gActivePlayerState->headScreenX = screenX;
    gActivePlayerState->headScreenY = screenY;
    camProjectToScreen(gActivePlayerActor->x, gActivePlayerActor->y, gActivePlayerActor->z, &screenX, &screenY, NULL, 1.0f, gCurrentPlayerIndex);
    gActivePlayerState->feetScreenY = screenY;
    gActivePlayerState->prevStateFlags = gActivePlayerState->stateFlags;
    if (gActivePlayerState->transitionTimer != 0) {
        gActivePlayerState->transitionTimer--;
    }
    if ((gCurrentActor->x < gMapBoundMinX || gCurrentActor->z < gMapBoundMinZ || gCurrentActor->x > gMapBoundMaxX || gCurrentActor->z > gMapBoundMaxZ || materialType != 0) && gActivePlayerState->idleTimeoutFlag == 0 && gFrameCounter >= 0x65 && !(gGlobalOverlayFlags & 0x4000) && gCurrentMap != MAP_ANGRY_AZTEC_RACE) {
        if (gPlayerCount == 1) {
            if (flagGet(0x186, 0) == 0) {
                mapSetPendingTransition(MAP_TRAINING_GROUNDS, 1);
            }
            healthRefill(gCurrentPlayerIndex);
            mapExecuteDeathTransition(gCurrentPlayerIndex);
            gActivePlayerState->idleTimeoutFlag = 1;
        } else {
            func_80026D40(gCurrentActor, gCurrentPlayerIndex);
        }
    }
    if (gCurrentPlayerIndex == 0) {
        switch (gCurrentMap) {
            case MAP_JUNGLE_JAPES:
            case MAP_FRANTIC_FACTORY:
            case MAP_GLOOMY_GALLEON:
            case MAP_DK_ISLES:
            case MAP_ANGRY_AZTEC:
            case MAP_FUNGI_FOREST:
            case MAP_CRYSTAL_CAVES:
            case MAP_CREEPY_CASTLE:
                if (gMapWarpCount >= 0x5DD && gActivePlayerState->idleTimeoutFlag == 0) {
                    mapExecuteVoidTransition();
                    gActivePlayerState->idleTimeoutFlag = 1;
                }
                if (gMapPauseCount >= 0x5DD && !(gGlobalPauseFlags & 2) && gActivePlayerState->idleTimeoutFlag == 0) {
                    mapExecuteVoidTransition();
                    gActivePlayerState->idleTimeoutFlag = 1;
                }
                if ((gCurrentActor->x != gCurrentActor->prevX || gCurrentActor->y != gCurrentActor->prevY || gCurrentActor->z != gCurrentActor->prevZ || gPlayerPadState[gCurrentPlayerIndex].heldButtons != 0 || gPlayerPadState[gCurrentPlayerIndex].stickX != 0 || gPlayerPadState[gCurrentPlayerIndex].stickY != 0) && !(gGlobalPauseFlags & 2)) {
                    if (++gMapActiveFrameCount == 0x69780) {
                        mapExecuteVoidTransition();
                        gActivePlayerState->idleTimeoutFlag = 1;
                    }
                }
                break;
        }
    }
}


extern f32 gKongTurnDecelRates[];
extern f32 gKongAirAccel[];
extern s16 gKongTurnRate[];
extern f32 gKongSprintSpeeds[];
extern s32 gCurrentMap;
extern EffectGridAsset gEffectSpriteSparklesBlue;
extern EffectGridAsset sEffectSparkConfig;

void playerUpdateScaleAndPhysics(void) {
    s32 padHintTimer;
    s32 sparkTimer;
    s32 flag;
    f32 scale;

    if ((gActivePlayerActor->actorType == ACTOR_PLAYER_RAMBI || gActivePlayerActor->actorType == ACTOR_PLAYER_ENGUARDE) && gActivePlayerState->canRevertTransform != 0) {
        if ((gActivePlayerState->stateFlags & 0x800) && gActivePlayerState->sparkTimer == 0) {
            gActivePlayerState->sparkTimer = 0x1E;
            effectScreenCenterFlash();
        }
        sparkTimer = gActivePlayerState->sparkTimer;
        if ((gPlayerPadState[gCurrentPlayerIndex].pressedButtons & 2) && (gPlayerPadState[gCurrentPlayerIndex].heldButtons & 0x2000) && sparkTimer == 0) {
            gActivePlayerState->sparkTimer = 0x1E;
            sparkTimer = gActivePlayerState->sparkTimer;
        }
        if (sparkTimer != 0) {
            effectSetSpeed((randomNonNegative() >> 15) % 10 + 0x8008);
            effectSetDuration(2);
            effectSetCallback(effectOrbitRiseUpdate);
            effectSetDepth(1);
            effectSetFlags(6);
            effectCreateAtActorBone(&sEffectSparkConfig, ((randomNonNegative() >> 15) % 50) / 80.0 + 0.5, gCurrentActor, 2, EFFECT_ANCHOR_NONE);
            gActivePlayerState->sparkTimer--;
            sparkTimer = gActivePlayerState->sparkTimer;
        }
        if (sparkTimer == 1) {
            playerStateQueueCallback(PLAYER_CALLBACK_REVERT_KONG, NULL, gCurrentPlayerIndex);
            gActivePlayerState->canRevertTransform = 0;
        }
    } else {
        gActivePlayerState->sparkTimer = 0;
    }
    gActivePlayerState->stateFlags &= ~0x800;
    if (gPlayerSlots[gCurrentPlayerIndex].sizeMode != PLAYER_SIZE_NORMAL || (gActivePlayerState->stateFlags & 0x30)) {
        if ((gActivePlayerState->stateFlags & 0x80000000) && gActivePlayerState->padHintTimer == 0) {
            gActivePlayerState->padHintTimer = 0x1E;
            effectScreenCenterFlash();
        }
        padHintTimer = gActivePlayerState->padHintTimer;
        if (padHintTimer != 0) {
            gActivePlayerState->padHintTimer = padHintTimer - 1;
            padHintTimer = gActivePlayerState->padHintTimer;
        }
        if (padHintTimer == 1) {
            gPlayerPadState[gCurrentPlayerIndex].pressedButtons |= 2;
            gPlayerPadState[gCurrentPlayerIndex].heldButtons |= 0x2000;
        }
        if (!(gPlayerStateHandlers[gCurrentActor->state].flags & 0x300) && !(gActivePlayerState->stateFlags & 0x14000) && camIsCutsceneActive() == 0 && !(gActivePlayerState->stateFlags2 & 0x10)) {
            slotQueueAddValue(SLOT_ABILITY_ENERGY, gActivePlayerState->playerIndex, -1);
        }
    } else {
        gActivePlayerState->padHintTimer = 0;
    }
    gActivePlayerState->stateFlags &= ~0x80000000;
    if (((gPlayerPadState[gCurrentPlayerIndex].pressedButtons & 2) && (gPlayerPadState[gCurrentPlayerIndex].heldButtons & 0x2000) && gPlayerCount == 1) || slotQueueGetValue(SLOT_ABILITY_ENERGY, gActivePlayerState->playerIndex) == 0) {
        if (!(gActivePlayerState->stateFlags & 0x2000) && gCurrentMap != MAP_KROOL_FIGHT_CHUNKY) {
            flag = 0;
            if (gPlayerSlots[gCurrentPlayerIndex].sizeMode != PLAYER_SIZE_NORMAL) {
                playerSetSizeMode(gActivePlayerActor, PLAYER_SIZE_NORMAL);
                flag = 1;
                if (gActivePlayerState->heldActor != NULL && gActivePlayerActor->actorType == ACTOR_PLAYER_CHUNKY && gActivePlayerActor->state != PLAYER_STATE_HOLD_DROP) {
                    gActivePlayerActor->state = PLAYER_STATE_HOLD_DROP;
                    gActivePlayerActor->subState = 0;
                    actorScriptStart(gActivePlayerActor, 0x1CD);
                }
            }
            if (gActivePlayerState->stateFlags & 0x10) {
                gActivePlayerState->stateFlags &= ~0x10;
                flag = 1;
                gActivePlayerActor->flags |= 0x8000;
                gActivePlayerActor->alpha = 0xFF;
            }
            if (gActivePlayerState->stateFlags & 0x20) {
                gActivePlayerState->stateFlags &= ~0x20;
                flag = 1;
                playerInitNormalMoveParams();
            }
            if (flag != 0) {
                playerCheckAndResetCarriedActor(gCurrentActor);
            }
        }
    }
    if (gActivePlayerState->stateFlags & 0x10) {
        gActivePlayerState->surfaceTimer = 2;
    }
    if (gActivePlayerState->targetScale[0] != gActivePlayerState->currentScale[0]) {
        gCurrentActor->renderFlags |= 0x800;
        switch (gCurrentActor->actorType) {
            default:
                gCurrentActor->collisionScaleOverride = 0.15f;
                break;
            case ACTOR_PLAYER_TINY:
                gCurrentActor->collisionScaleOverride = 0.15f;
                break;
            case ACTOR_PLAYER_CHUNKY:
                gCurrentActor->collisionScaleOverride = 0.3f;
                break;
        }
        playerScaleTransitionStep();
    } else {
        gCurrentActor->renderFlags &= ~0x800;
    }
    if (gActivePlayerState->stateFlags & 0x40) {
        if (gCurrentActor->actorType != ACTOR_PLAYER_CHUNKY) {
            gCurrentActor->flags &= ~0x8000;
            gCurrentActor->alpha -= 4;
            if (gCurrentActor->alpha < 0x64) {
                gCurrentActor->alpha = 0x64;
            }
        }
        if (gActivePlayerState->transformTimer != -1) {
            gActivePlayerState->transformTimer = gActivePlayerState->transformTimer - 1;
            if (!(gActivePlayerState->transformTimer & 7)) {
                effectSetCallback(effectZSpinMatrixUpdate);
                effectSetDepth(1);
                effectSetDuration(3);
                effectCreateAtPosition(&gEffectSpriteSparklesBlue, 1.0f, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
            }
            if (gActivePlayerState->transformTimer == 0) {
                sfxStopChannel(0x6C, 0);
                gCurrentActor->flags |= 0x8000;
                playerTransformAnimalEndSfx(gCurrentActor);
            }
        }
    }
    if (gActivePlayerState->statusEffectTimer != 0) {
        if (gActivePlayerState->stateFlags & 0x8000000) {
            scale = 1.0f;
            if (gActivePlayerState->statusEffectTimer >= 2) {
                scale = 0.5f;
            }
            gActivePlayerState->targetSpeed = gKongTurnDecelRates[gCurrentCharacterIndex] * scale;
            gActivePlayerState->airAccel = gKongAirAccel[gCurrentCharacterIndex] * scale;
            gActivePlayerState->turnRate = gKongTurnRate[gCurrentCharacterIndex] * scale;
        }
        if (gCurrentActor->state != PLAYER_STATE_STATUS_EFFECT || (gCurrentActor->state == PLAYER_STATE_STATUS_EFFECT && gActivePlayerState->statusEffectTimer == 1)) {
            gActivePlayerState->statusEffectTimer--;
        }
        if (gActivePlayerState->statusEffectTimer == 0) {
            gActivePlayerState->stateFlags &= ~0x08000080;
            if (gCurrentActor->state == PLAYER_STATE_STATUS_EFFECT) {
                playerResumeLocomotion(gCurrentActor);
            }
        }
    }
    if ((gActivePlayerState->stateFlags & 0x20) || gPlayerInputSource == INPUT_SOURCE_WAYPOINT_PATH) {
        if (gCurrentMap == MAP_FUNGI_FOREST) {
            gActivePlayerState->targetSpeed = 200.0f;
            return;
        }
        gActivePlayerState->targetSpeed = gKongSprintSpeeds[gCurrentCharacterIndex];
    }
}


void playerCheckQueueDropCallback(void) {
    if (gActorGlobalState.eventReceived != 0 && gActorGlobalState.eventSubtype == PLAYER_EVENT_BOOSTED_JUMP) {
        playerStateQueueCallback(PLAYER_CALLBACK_BOOSTED_JUMP, NULL, gCurrentPlayerIndex);
    }
}

extern f32 gKongDecelRate[];

void playerCheckLandingSfx(void) {
    if ((gCurrentActor->contactFlags & 0x21) == 1) {
        if (gCurrentActor->contactFlags & 0x200) {
            if (gCurrentActor->soundSlots[0] == -1) {
                sfxPlayActorSound(gCurrentActor, 0x10D, 0, 1, 0, 0xFF, 1.0f, 0);
            }
            gCurrentActor->state = PLAYER_STATE_SLIDE;
            gCurrentActor->subState = 0;
            gCurrentActor->terminalSpeedY = -900.0f;
            gActivePlayerState->turnRate = gKongTurnRate[gCurrentCharacterIndex];
            gActivePlayerState->decelRate = gKongDecelRate[gCurrentCharacterIndex];
            gActivePlayerState->airAccel = gKongAirAccel[gCurrentCharacterIndex];
            actorScriptStartByIndex(gCurrentActor, 0x5E);
            gCurrentActor->contactFlags |= 0x20;
            actorScriptExecute(gCurrentActor);
            return;
        }
        if (gCurrentActor->floorSlopeFactor != 0.0f && gActivePlayerState->slopeFrames >= 0x15 && gCurrentActor->state != PLAYER_STATE_JUMP) {
            if (mathAngleDistance(gCurrentActor->floorTiltYaw, gCurrentActor->yaw) < 0x200) {
                if (gPlayerStateHandlers[gActivePlayerActor->state].flags & 0x200) {
                    playerLeaveViewMode(gCurrentActor, 0);
                }
                playerStateQueueCallback(PLAYER_CALLBACK_SLOPE_SLIDE, NULL, gCurrentPlayerIndex);
                return;
            }
            if (mathAngleDistance(gCurrentActor->floorTiltYaw, gCurrentActor->moveYaw) < 0x400 || gCurrentActor->speedXZ < 15.0f) {
                if (gPlayerStateHandlers[gActivePlayerActor->state].flags & 0x200) {
                    playerLeaveViewMode(gCurrentActor, 0);
                }
                playerStateQueueCallback(PLAYER_CALLBACK_SLOPE_SLIDE_BACKWARD, NULL, gCurrentPlayerIndex);
            }
        }
    }
}

s16 mathAngleSignedDistance(s16 from, s16 to) {
    s16 d = to - from;
    s16 wrapped = d & 0xFFF;

    if (wrapped > 0x800) {
        wrapped -= 0x1000;
    }
    return wrapped;
}

s16 mathAngleDistance(s16 from, s16 to) {
    s16 d = to - from;
    s16 wrapped = d & 0xFFF;

    if (wrapped > 0x800) {
        wrapped = 0x1000 - wrapped;
    }
    return wrapped;
}

s16 mathAngleEaseToward(s16 angle, s16 target, f32 step) {
    s16 diff;
    s16 absd;
    s16 sign;
    f32 dist;

    diff = target - angle;
    if (diff > 0) {
        absd = diff;
    } else {
        absd = -diff;
    }
    if (step != 0.0f && (diff & 0xFFF)) {
        if (diff >= 0) {
            sign = 1;
        } else {
            sign = -1;
        }
        if (absd >= 0x801) {
            absd = 0x1000 - absd;
            sign = -sign;
        }
        dist = absd;
        if (dist < step) {
            step = dist;
        }
        angle += sign * (s16)(dist / step);
    }
    return angle & 0xFFF;
}

s16 mathAngleLerp(s16 angle, s16 target, f32 t) {
    s16 diff;
    s16 absd;
    s16 sign;

    diff = target - angle;
    if (diff > 0) {
        absd = diff;
    } else {
        absd = -diff;
    }
    if (t != 0.0f && (diff & 0xFFF)) {
        if (diff >= 0) {
            sign = 1;
        } else {
            sign = -1;
        }
        if (absd >= 0x801) {
            absd = 0x1000 - absd;
            sign = -sign;
        }
        angle += sign * (s16)(absd * t);
    }
    return angle & 0xFFF;
}


extern s16 gKongNormalUnderwaterFloorRadii[];
extern s16 gKongUnderwaterFloorRadii[];

#define ABSF(x) ((x) > 0.0f ? (x) : -(x))

void playerClampToWaterSurface(u8 clampFall) {
    f32 sum;
    f32 radius;

    if (gPlayerSlots[gCurrentPlayerIndex].sizeMode == PLAYER_SIZE_NORMAL) {
        radius = gKongNormalUnderwaterFloorRadii[gCurrentCharacterIndex];
    } else {
        radius = gKongUnderwaterFloorRadii[gCurrentCharacterIndex];
    }
    sum = ABSF(mathSinF(gCurrentActor->roll) * radius) + 1.5;
    sum += ABSF(mathCosF(gCurrentActor->floorTiltPitch) * radius);
    if (gCurrentActor->distToFloor < sum) {
        if (gCurrentActor->floorTiltPitch < 500) {
            gCurrentActor->speedXZ = (gCurrentActor->speedXZ < 50.0f) ? gCurrentActor->speedXZ : 50.0f;
        }
        if (clampFall) {
            if (gCurrentActor->speedY < 0.0f) {
                gCurrentActor->speedY = 0.0f;
            }
        }
        if (radius < gCurrentActor->waterY - gCurrentActor->y) {
            gCurrentActor->y = gCurrentActor->floorY + sum;
        }
    }
}

extern f32 gKongUnderwaterEntryDecelRates[];

void playerDecelerateAndApplyMotion(void) {
    gCurrentActor->speedXZ = mathApproachF32(gCurrentActor->speedXZ, 0.0f, gKongUnderwaterEntryDecelRates[gCurrentCharacterIndex]);
    playerApplyMotion();
    playerClampToWaterSurface(1);
}

extern s16 gKongUnderwaterBuoyancyDepths[];
extern f32 gKongSwimBuoyancy[];

void playerApplyDecelVelocityVector(f32 unused) {
    f32 vx;
    f32 vz;
    f32 adj;
    f32 rate;
    f32 cosYaw;
    f32 sinYaw;
    f32 speed;

    if (gActivePlayerState->actionTimer != 0) {
        gActivePlayerState->actionTimer--;
        cosYaw = mathCosF(gActivePlayerState->subTimer);
        sinYaw = mathSinF(gActivePlayerState->subTimer);
        speed = gActivePlayerState->targetSpeed;
        vx = speed * cosYaw;
        vz = gActivePlayerState->targetSpeed * -sinYaw;
        adj = 0.0f;
        if (gActivePlayerState->targetSpeed < gCurrentActor->speedXZ) {
            rate = gActivePlayerState->airAccel * 8.0f;
        } else {
            rate = gActivePlayerState->airAccel;
        }
    } else {
        sinYaw = mathSinF(gCurrentActor->roll);
        vz = gCurrentActor->speedXZ * -sinYaw;
        gCurrentActor->speedY = mathApproachF32(gCurrentActor->speedY, vz, 2.0f);
        vx = 0.0f;
        adj = 0.0f;
        rate = gActivePlayerState->decelRate;
    }
    if (0.0f <= vz) {
        if (gCurrentActor->waterY - gCurrentActor->y < gKongUnderwaterBuoyancyDepths[gCurrentCharacterIndex]) {
            adj = ABSF(gKongSwimBuoyancy[gCurrentCharacterIndex]);
        }
    }
    vz += adj;
    if (gCurrentActor->distToFloor == 0.0f) {
        if (gCurrentActor->speedY < -0.1) {
            gCurrentActor->speedY = -0.1f;
        }
    }
    gCurrentActor->speedY = mathApproachF32(gCurrentActor->speedY, vz, rate * 2.0);
    gCurrentActor->speedXZ = mathApproachF32(gCurrentActor->speedXZ, vx, rate);
    gCurrentActor->moveYaw = gCurrentActor->yaw;
    actorStepPhysics(gCurrentActor, gCurrentActor->moveYaw, gCurrentActor->yaw);
    actorApplyVelocityCustom(gCurrentActor, gCurrentActor->speedXZ, gCurrentActor->speedY);
    actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
    playerClampToWaterSurface(0);
}

extern u8 gPlayerMoveYawForced;

void playerSetUnk586Flag(void) {
    gPlayerMoveYawForced = 1;
}

void playerApplyFullPhysics(void) {
    playerApplyGravity();
    playerCheckLandingSfx();
    playerUpdateHorizontalVelocity(1);
    playerApplyMotion();
}

void playerApplyMotionWithHorizontalVelocity(void) {
    playerCheckLandingSfx();
    playerUpdateHorizontalVelocity(1);
    playerApplyMotion();
}

void playerApplyHorizontalMotion(void) {
    playerUpdateHorizontalVelocity(1);
    playerApplyMotion();
}

void playerApplyGravityAndMotion(void) {
    playerApplyGravity();
    playerApplyMotion();
}

f32 sqrtf(f32);
extern u32 gFrameDelta;

#define MAXF(a, b) ((a) < (b) ? (b) : (a))

void playerApplyMotion(void) {
    s16 angle;
    f32 dx;
    f32 dz;

    playerUpdateHorizontalVelocity(0);
    if (mathAngleDistance(gCurrentActor->yaw, gCurrentActor->moveYaw) < 0x400) {
        angle = gCurrentActor->yaw;
    } else {
        angle = (gCurrentActor->yaw + 0x800) & 0xFFF;
    }
    actorStepPhysics(gCurrentActor, angle, angle);
    actorApplyVelocity(gCurrentActor);
    actorUpdateFloorContactAndTilt(gCurrentActor, MAXF(-gActivePlayerState->breathTimer * 0.125, -6.0));
    gCurrentActor->flags |= 1;
    dx = gCurrentActor->x - gCurrentActor->prevX;
    dz = gCurrentActor->z - gCurrentActor->prevZ;
    gActivePlayerState->actualSpeedXZ = sqrtf(dx * dx + dz * dz) / gFrameDelta * 80.0 * 0.15 / gCurrentActor->sub4->scaleX;
}

void playerApplyGravity(void) {
    if (gActivePlayerState->gravityDelay != 0) {
        gActivePlayerState->gravityDelay--;
        return;
    }
    gCurrentActor->speedY += gCurrentActor->accelY;
    if (gCurrentActor->speedY < gCurrentActor->terminalSpeedY) {
        gCurrentActor->speedY = gCurrentActor->terminalSpeedY;
    }
    if (-gCurrentActor->terminalSpeedY < gCurrentActor->speedY) {
        gCurrentActor->speedY = -gCurrentActor->terminalSpeedY;
    }
}


void playerApproachOrApplyMotion(void) {
    f32 speed = mathScaleByAngleDeltaCos(gActivePlayerState->maxSpeed, gActivePlayerState->targetYaw, gCurrentActor->yaw);

    if (speed > 0.0f) {
        playerApproachVelocity(gCurrentActor->yaw, speed, gActivePlayerState->targetSpeed);
    } else {
        playerApplyDeceleration();
    }
}

s32 playerIsDamageOrKnockbackState(void) {
    switch (gActivePlayerActor->state) {
        case PLAYER_STATE_SLIDE:
        case PLAYER_STATE_SLIDE_STEER_LEFT:
        case PLAYER_STATE_SLIDE_STEER_RIGHT:
        case PLAYER_STATE_SLIDE_STEER_FORWARD:
        case PLAYER_STATE_SLIDE_STEER_BACK:
        case PLAYER_STATE_SLIDE_AIRBORNE:
            return 1;
    }
    return 0;
}

void playerUpdateHorizontalVelocity(u8 apply) {
    f32 forward;
    f32 lateral;
    f32 vx;
    f32 vz;
    f32 speed;
    f32 slope;
    s16 ang;
    s16 yawDiff;
    RaceParticipant *tracker;

    switch (gCurrentActor->state) {
        case PLAYER_STATE_SLIDE:
        case PLAYER_STATE_SLIDE_STEER_LEFT:
        case PLAYER_STATE_SLIDE_STEER_RIGHT:
        case PLAYER_STATE_SLIDE_STEER_FORWARD:
        case PLAYER_STATE_SLIDE_STEER_BACK:
        case PLAYER_STATE_SLIDE_AIRBORNE:
            speed = gCurrentActor->speedXZ;
            ang = gCurrentActor->moveYaw;
            tracker = gActivePlayerState->actor->customState;
            gActivePlayerState->prevHasArcBounds = gCurrentActor->hasArcBounds;
            gPlayerMoveYawForced = 0;
            slope = mathSinF(gCurrentActor->floorSlopeFactor * 11.4) * 10.0;
            forward = gPlayerPadState[gCurrentPlayerIndex].stickY;
            if (forward < 0.0f) {
                forward *= gCurrentActor->speedXZ / 1600.0;
                if (gCurrentActor->speedXZ < 210.0f) {
                    forward = 0.0f;
                }
            } else {
                forward /= 10.0;
            }
            yawDiff = (ang - gCurrentActor->floorSlopeYaw > 0 ? ang - gCurrentActor->floorSlopeYaw : -(ang - gCurrentActor->floorSlopeYaw)) % 4096;
            if ((yawDiff >= 0x401 && yawDiff < 0xC00) || !(gCurrentActor->contactFlags & 0x200)) {
                forward = 0.0f;
            }
            lateral = -gPlayerPadState[gCurrentPlayerIndex].stickX / 5.5;
            if (gCurrentActor->speedXZ < 50.0f) {
                lateral *= 0.21739130434782608;
            } else if (gCurrentActor->speedXZ < 230.0f) {
                lateral = (gCurrentActor->speedXZ * lateral) / 230.0;
            }
            if (tracker->progressScore < tracker->maxProgressScore) {
                forward = 0.0f;
            }
            vx = mathSinF(ang) * speed;
            vz = mathCosF(ang) * speed;
            if (gCurrentActor->contactFlags & 1) {
                vx += mathSinF(gCurrentActor->floorSlopeYaw) * slope;
                vz += mathCosF(gCurrentActor->floorSlopeYaw) * slope;
                vx += mathSinF(gCurrentActor->moveYaw) * forward;
                vz += mathCosF(gCurrentActor->moveYaw) * forward;
                vx += mathCosF(gCurrentActor->moveYaw) * lateral;
                vz -= mathSinF(gCurrentActor->moveYaw) * lateral;
            } else if ((gCurrentActor->distToFloor > 30.0f || slope == 0.0f || yawDiff < 0x400 || yawDiff >= 0xC01) &&
                       tracker->maxProgressScore == tracker->progressScore) {
                vx += (mathSinF(gActivePlayerState->targetYaw) * gActivePlayerState->maxSpeed) / 40.0;
                vz += (mathCosF(gActivePlayerState->targetYaw) * gActivePlayerState->maxSpeed) / 40.0;
            }
            speed = sqrtf(vx * vx + vz * vz);
            if (!(gCurrentActor->contactFlags & 0x1000) && speed > 700.0f) {
                speed = 700.0f;
            }
            ang = (mathAtan2(vx, vz) * 4096.0) / 6.2831855f;
            if (apply != 0) {
                gCurrentActor->speedXZ = speed;
                gCurrentActor->moveYaw = ang;
                if (gCurrentActor->contactFlags & 1) {
                    if (!(gCurrentActor->contactFlags & 0x200)) {
                        gActivePlayerState->decelRate = 20.0f;
                    } else {
                        gActivePlayerState->decelRate = (gCurrentActor->speedXZ * gCurrentActor->speedXZ) / 35000.0;
                    }
                    playerApplyDeceleration();
                }
            }
            break;
        default:
            if (gActivePlayerState->slopeFrames >= 0x15) {
                slope = gCurrentActor->floorSlopeFactor;
            } else {
                slope = 0.0f;
            }
            if (slope != 0.0f && gActivePlayerState->slopeFrames >= 0x15 && (gCurrentActor->contactFlags & 1)) {
                speed = gCurrentActor->speedXZ;
                ang = gCurrentActor->moveYaw;
            } else {
                speed = gActivePlayerState->maxSpeed;
                ang = gActivePlayerState->targetYaw;
            }
            if (gPlayerMoveYawForced == 0 && gActivePlayerState->prevHasArcBounds != 0 && gCurrentActor->hasArcBounds == 0) {
                gCurrentActor->moveYaw = ang;
            }
            gActivePlayerState->prevHasArcBounds = gCurrentActor->hasArcBounds;
            gPlayerMoveYawForced = 0;
            forward = mathSinF(ang) * speed; // ORIG: the target spills this product to the forward home 76(sp) at 0x3530 (the case arm keeps the stick forward there, 0x3108); a new local makes the frame 0x58
            vx = mathSinF(gCurrentActor->floorSlopeYaw) * slope;
            vx = forward + vx;
            forward = mathCosF(ang) * speed;
            vz = mathCosF(gCurrentActor->floorSlopeYaw) * slope;
            vz = forward + vz;
            speed = sqrtf(vx * vx + vz * vz);
            ang = (mathAtan2(vx, vz) * 4096.0) / 6.2831855f;
            if (apply != 0) {
                if (speed != 0.0f) {
                    playerApproachVelocity(ang, speed, gActivePlayerState->targetSpeed);
                } else {
                    playerApplyDeceleration();
                }
            }
            break;
    }
}


void playerApproachVelocity(s16 yaw, f32 speed, f32 maxSpeed) {
    f32 vA;
    f32 vB;
    f32 cur;
    f32 tgt;
    f32 dist;
    f32 rate;
    f32 lim1;
    f32 lim2;
    f32 f;
    s16 d;
    s16 prev;
    s16 wrap;

    if (gCurrentActor->speedXZ == 0.0f) {
        gCurrentActor->moveYaw = yaw;
    }
    prev = gCurrentActor->moveYaw;
    f = 0.0f;
    if (gCurrentActor->contactFlags & 1) {
        rate = gActivePlayerState->airAccel * (gActivePlayerState->traction * 3 + 100) / 400.0f;
        if (gActivePlayerState->sharpTurn != 0) {
            d = (yaw - prev) & 0xFFF;
            wrap = d;
            if (d > 0x800) {
                wrap = 0x1000 - d;
            }
            f = gActivePlayerState->traction * ((f32)wrap / 2048) / 100.0f;
        }
    } else {
        rate = gActivePlayerState->airAccel;
    }
    cur = mathSinF(prev) * gCurrentActor->speedXZ;
    tgt = mathSinF(yaw) * speed;
    if (f != 0.0f) {
        if (cur < tgt) {
            dist = tgt - cur;
        } else {
            dist = -(tgt - cur);
        }
        dist = dist * ((gActivePlayerState->traction * 63.0 + 100.0) / 6400.0);
        lim1 = (dist - rate) * f + rate;
    } else {
        if (0.0f < mathSinF(yaw) * rate) {
            lim1 = mathSinF(yaw) * rate;
        } else {
            lim1 = -(mathSinF(yaw) * rate);
        }
        if (0.0f < mathCosF(yaw) * rate) {
            lim2 = mathCosF(yaw) * rate;
        } else {
            lim2 = -(mathCosF(yaw) * rate);
        }
    }
    vA = mathApproachF32(cur, tgt, lim1);
    cur = mathCosF(prev) * gCurrentActor->speedXZ;
    tgt = mathCosF(yaw) * speed;
    if (f != 0.0f) {
        if (cur < tgt) {
            dist = tgt - cur;
        } else {
            dist = -(tgt - cur);
        }
        dist = dist * ((gActivePlayerState->traction * 63.0 + 100.0) / 6400.0);
        lim2 = (dist - rate) * f + rate;
    }
    vB = mathApproachF32(cur, tgt, lim2);
    gCurrentActor->speedXZ = sqrtf(vA * vA + vB * vB);
    if (maxSpeed < gCurrentActor->speedXZ) {
        gCurrentActor->speedXZ = maxSpeed;
    }
    if (gCurrentActor->speedXZ != 0.0) {
        gCurrentActor->moveYaw = mathAtan2(vA, vB) * 4096.0 / 6.2831855f;
    }
}

f32 mathApproachF32(f32 current, f32 target, f32 step) {
    if (current < target) {
        current += step;
        if (target < current) {
            current = target;
        }
    } else {
        current -= step;
        if (current < target) {
            current = target;
        }
    }
    return current;
}

void playerApplyDeceleration(void) {
    f32 decel;

    if ((gCurrentActor->contactFlags & 1) && !(gCurrentActor->contactFlags & 0x200)) {
        decel = gActivePlayerState->decelRate * (gActivePlayerState->traction * 15 + 100) / 1600.0f;
    } else {
        decel = gActivePlayerState->decelRate;
    }
    gCurrentActor->speedXZ -= decel;
    if (gCurrentActor->speedXZ < 0.0f) {
        gCurrentActor->speedXZ = 0.0f;
    }
}


s16 actorGetStateFlags(Actor *actor) {
    s16 flags = gPlayerStateHandlers[actor->state].flags;
    return flags;
}

extern f32 gKongStopSpeeds[];
extern f32 gKongHighTierEnterSpeeds[];
extern f32 gKongHighTierExitSpeeds[];
extern f32 gKongMaxTierEnterSpeeds[];
extern f32 gKongMaxTierExitSpeeds[];
extern u8 gGameMode;

s16 playerSelectMoveTier(Actor *actor, f32 targetSpeed, f32 speed, s16 tier, s16 character) {
    f32 max;

    if (speed < targetSpeed) {
        max = targetSpeed;
    } else {
        max = speed;
    }
    if ((actor->contactFlags | actor->prevContactFlags) & 1) {
        switch (tier) {
            case MOVE_TIER_STOPPED:
            case MOVE_TIER_STOPPED_STILL:
            case MOVE_TIER_STOPPED_SHOP:
                if (speed != 0.0f) {
                    if (speed < gKongHighTierEnterSpeeds[character]) {
                        tier = MOVE_TIER_LOW;
                    } else if (speed < gKongMaxTierEnterSpeeds[character]) {
                        tier = MOVE_TIER_HIGH;
                    } else {
                        tier = MOVE_TIER_MAX;
                    }
                }
                break;
            case MOVE_TIER_LOW:
                if (speed == 0.0f && targetSpeed < gKongStopSpeeds[character]) {
                    tier = MOVE_TIER_STOPPED;
                    break;
                }
                if (gKongMaxTierEnterSpeeds[character] < speed) {
                    tier = MOVE_TIER_MAX;
                } else if (gKongHighTierEnterSpeeds[character] < speed) {
                    tier = MOVE_TIER_HIGH;
                }
                break;
            case MOVE_TIER_HIGH:
                if (max < gKongHighTierExitSpeeds[character]) {
                    if (speed < gKongStopSpeeds[character]) {
                        tier = MOVE_TIER_STOPPED;
                    } else {
                        tier = MOVE_TIER_LOW;
                    }
                } else if (gKongMaxTierEnterSpeeds[character] < speed) {
                    tier = MOVE_TIER_MAX;
                }
                break;
            case MOVE_TIER_MAX:
                if (max < gKongMaxTierExitSpeeds[character]) {
                    tier = MOVE_TIER_HIGH;
                }
                break;
            default:
                if (targetSpeed < gKongStopSpeeds[character]) {
                    tier = MOVE_TIER_STOPPED;
                } else if (targetSpeed < gKongHighTierExitSpeeds[character]) {
                    tier = MOVE_TIER_LOW;
                } else if (targetSpeed < gKongMaxTierExitSpeeds[character]) {
                    tier = MOVE_TIER_HIGH;
                } else {
                    tier = MOVE_TIER_MAX;
                }
                break;
        }
        if (gActivePlayerState->stateFlags & 0x100) {
            if (tier == MOVE_TIER_HIGH || tier == MOVE_TIER_MAX) {
                tier = MOVE_TIER_LOW;
            }
        }
        if (tier == MOVE_TIER_STOPPED && (gCurrentMap == MAP_FUNKYS_STORE || gCurrentMap == MAP_CRANKYS_LAB || gCurrentMap == MAP_CANDYS_MUSIC_SHOP || gCurrentMap == MAP_SNIDES_HQ)) {
            tier = MOVE_TIER_STOPPED_SHOP;
        } else if (tier == MOVE_TIER_STOPPED && (gPlayerCount >= 2 || (gActivePlayerState->stateFlags & 0x40) || !(actor->flags & 4) || gGameMode == GAME_MODE_CAM_PATH)) {
            tier = MOVE_TIER_STOPPED_STILL;
        } else if (tier == MOVE_TIER_STOPPED_STILL && gPlayerCount < 2 && !(gActivePlayerState->stateFlags & 0x40) && (actor->flags & 4) && gGameMode != GAME_MODE_CAM_PATH) {
            tier = MOVE_TIER_STOPPED;
        }
    } else {
        tier = MOVE_TIER_AIRBORNE;
    }
    return tier;
}



s16 playerSelectWalkRunState(Actor *actor, f32 targetSpeed, f32 speed, s32 unused) {
    s16 nextState;
    f32 scale;
    s16 prevTier;
    s16 tier;

    nextState = actor->state;
    prevTier = gActivePlayerState->moveTier;
    tier = playerSelectMoveTier(actor, targetSpeed, speed, gActivePlayerState->moveTier, gCurrentCharacterIndex);
    if (tier != MOVE_TIER_AIRBORNE) {
        actor->speedY = 0.0f;
    }
    if (prevTier < 0) {
        playerInitMoveParams();
    }
    if (prevTier != tier) {
        switch (tier) {
            case MOVE_TIER_STOPPED:
                if (gActivePlayerState->stateFlags & 0x100) {
                    actorScriptStart(actor, 0x1AD);
                } else {
                    actorScriptStartByIndex(actor, 9);
                }
                scriptSetActorRampTarget(actor, 1.0f, 0.0f);
                nextState = PLAYER_STATE_IDLE;
                break;
            case MOVE_TIER_STOPPED_STILL:
                if (gActivePlayerState->stateFlags & 0x100) {
                    actorScriptStart(actor, 0x1AD);
                } else {
                    actorScriptStart(actor, 0x13);
                }
                scriptSetActorRampTarget(actor, 1.0f, 0.0f);
                nextState = PLAYER_STATE_IDLE;
                break;
            case MOVE_TIER_STOPPED_SHOP:
                actorScriptStartByIndex(actor, 0x87);
                scriptSetActorRampTarget(actor, 1.0f, 0.0f);
                nextState = PLAYER_STATE_IDLE;
                break;
            case MOVE_TIER_LOW:
                if (gActivePlayerState->stateFlags & 0x100) {
                    actorScriptStart(actor, 0x76);
                    controllerAnimSetStateIfChanged(actor, 0x2AC, 0.0f, 6.0f);
                } else {
                    controllerAnimSetStateRemap(actor, 2, 0.0f, 6.0f);
                    actorScriptStartByIndex(actor, 1);
                }
                if (prevTier == MOVE_TIER_HIGH || prevTier == MOVE_TIER_MAX) {
                    controllerAnimScaleInterpolate(actor, 2);
                }
                nextState = PLAYER_STATE_MOVE;
                break;
            case MOVE_TIER_HIGH:
                actorScriptStartByIndex(actor, 2);
                controllerAnimSetStateRemap(actor, 3, 0.0f, 6.0f);
                if (prevTier == MOVE_TIER_LOW) {
                    switch (gPlayerCharacterId[gCurrentPlayerIndex]) {
                        case CHARACTER_DONKEY:
                        case CHARACTER_DIDDY:
                        case CHARACTER_LANKY:
                        case CHARACTER_TINY:
                            controllerAnimScaleInterpolate(actor, 4);
                            break;
                    }
                }
                if (prevTier == MOVE_TIER_MAX) {
                    controllerAnimScaleInterpolate(actor, 2);
                }
                nextState = PLAYER_STATE_MOVE;
                break;
            case MOVE_TIER_MAX:
                actorScriptStartByIndex(actor, 3);
                controllerAnimSetStateRemap(actor, 4, 0.0f, 6.0f);
                if (prevTier == MOVE_TIER_LOW || prevTier == MOVE_TIER_HIGH) {
                    controllerAnimScaleInterpolate(actor, 4);
                }
                nextState = PLAYER_STATE_MOVE;
                break;
            case MOVE_TIER_AIRBORNE:
                actorScriptStartByIndex(actor, 0x1B);
                actorScriptExecute(actor);
                gCurrentActor->peakY = gCurrentActor->y;
                nextState = PLAYER_STATE_FALL;
                break;
        }
        gActivePlayerState->moveTier = tier;
    }
    if (gActivePlayerState->moveTier >= 3) {
        if (gActivePlayerState->traction == 100) {
            scale = actor->speedXZ;
        } else {
            scale = gActivePlayerState->maxSpeed;
        }
        scale = scale * 0.025;
        if (gActivePlayerState->moveTier == 5) {
            scale = scale * 0.6;
        }
        if (scale > 1.25f) {
            scale = scale - (scale - 1.25f) * 0.4;
        }
        if (actor->sub4->model->speed != 0.0f) {
            if (gActivePlayerState->traction == 100) {
                scriptSetActorRampTarget(actor, scale, 2.0f);
            } else {
                if (scale < 0.5) {
                    scale = 0.5f;
                }
                scriptSetActorRampTarget(actor, scale, 10.0f);
            }
        }
    }
    return nextState;
}

s16 playerSelectCarryState(Actor *actor, f32 targetSpeed, f32 speed, s32 unused) {
    s16 nextState;
    f32 scale;
    s16 prevTier;
    s16 tier;

    nextState = actor->state;
    prevTier = gActivePlayerState->moveTier;
    tier = playerSelectMoveTier(actor, targetSpeed, speed, gActivePlayerState->moveTier, gCurrentCharacterIndex);
    actor->speedY = 0.0f;
    if (prevTier < 0) {
        playerInitMoveParams();
    }
    if (prevTier != tier) {
        switch (tier) {
            case MOVE_TIER_STOPPED:
                actorScriptStartByIndex(actor, 0x51);
                scriptSetActorRampTarget(actor, 1.0f, 0.0f);
                nextState = PLAYER_STATE_GUN_IDLE;
                break;
            case MOVE_TIER_STOPPED_STILL:
                actorScriptStart(actor, 0x23);
                scriptSetActorRampTarget(actor, 1.0f, 0.0f);
                nextState = PLAYER_STATE_GUN_IDLE;
                break;
            case MOVE_TIER_LOW:
                actorScriptStartByIndex(actor, 0x57);
                controllerAnimSetStateRemap(actor, 0x5C, 0.0f, 6.0f);
                if (prevTier == MOVE_TIER_HIGH || prevTier == MOVE_TIER_MAX) {
                    controllerAnimScaleInterpolate(actor, 2);
                }
                nextState = PLAYER_STATE_GUN_MOVE;
                break;
            case MOVE_TIER_HIGH:
                actorScriptStartByIndex(actor, 0x56);
                controllerAnimSetStateRemap(actor, 0x58, 0.0f, 6.0f);
                if (prevTier == MOVE_TIER_LOW) {
                    switch (gPlayerCharacterId[gCurrentPlayerIndex]) {
                        case CHARACTER_DONKEY:
                        case CHARACTER_DIDDY:
                        case CHARACTER_LANKY:
                        case CHARACTER_TINY:
                            controllerAnimScaleInterpolate(actor, 4);
                            break;
                    }
                }
                if (prevTier == MOVE_TIER_MAX) {
                    controllerAnimScaleInterpolate(actor, 0xA);
                }
                nextState = PLAYER_STATE_GUN_MOVE;
                break;
            case MOVE_TIER_MAX:
                actorScriptStartByIndex(actor, 0x55);
                controllerAnimSetStateRemap(actor, 0x60, 0.0f, 6.0f);
                switch (gPlayerCharacterId[gCurrentPlayerIndex]) {
                    case CHARACTER_CHUNKY:
                    case CHARACTER_KRUSHA:
                        if (prevTier == MOVE_TIER_LOW) {
                            controllerAnimScaleInterpolate(actor, 8);
                        }
                        break;
                    default:
                        if (prevTier == MOVE_TIER_LOW || prevTier == MOVE_TIER_HIGH) {
                            controllerAnimScaleInterpolate(actor, 0);
                        }
                        break;
                }
                nextState = PLAYER_STATE_GUN_MOVE;
                break;
            case MOVE_TIER_AIRBORNE:
                actorScriptStartByIndex(actor, 0x58);
                actorScriptExecute(actor);
                gCurrentActor->peakY = gCurrentActor->y;
                nextState = PLAYER_STATE_GUN_FALL;
                break;
        }
        gActivePlayerState->moveTier = tier;
    }
    if (gActivePlayerState->moveTier >= 3) {
        scale = actor->speedXZ;
        scale = scale * 0.025;
        if (gActivePlayerState->moveTier == 5) {
            scale = scale * 0.6;
        }
        if (scale > 1.25f) {
            scale = scale - (scale - 1.25f) * 0.4;
        }
        if (actor->sub4->model->speed != 0.0f) {
            scriptSetActorRampTarget(actor, scale, 2.0f);
        }
    }
    return nextState;
}

s16 playerSelectSurfaceState(Actor *actor, f32 targetSpeed, f32 speed, s32 unused) {
    s16 nextState;
    f32 scale;
    s16 prevTier;
    s16 tier;

    nextState = actor->state;
    prevTier = gActivePlayerState->moveTier;
    tier = playerSelectSurfaceMoveTier(actor, targetSpeed, speed, gActivePlayerState->moveTier, gCurrentCharacterIndex);
    actor->speedY = 0.0f;
    if (prevTier < 0) {
        playerInitNormalMoveParams();
    }
    if (prevTier != tier) {
        switch (tier) {
            case MOVE_TIER_STOPPED:
            case MOVE_TIER_STOPPED_STILL:
            case MOVE_TIER_STOPPED_SHOP:
                actorScriptStart(actor, 0x150);
                scriptSetActorRampTarget(actor, 1.0f, 0.0f);
                nextState = PLAYER_STATE_SPRINT_IDLE;
                break;
            case MOVE_TIER_HIGH:
                actorScriptStart(actor, 0x151);
                controllerAnimSetStateIfChanged(actor, 0x163, 0.0f, 6.0f);
                if (prevTier == MOVE_TIER_MAX) {
                    controllerAnimScaleInterpolate(actor, 4);
                }
                nextState = PLAYER_STATE_SPRINT_MOVE;
                break;
            case MOVE_TIER_MAX:
                actorScriptStart(actor, 0x152);
                controllerAnimSetStateIfChanged(actor, 0x162, 0.0f, 6.0f);
                if (prevTier == MOVE_TIER_HIGH) {
                    controllerAnimScaleInterpolate(actor, 0xC);
                }
                nextState = PLAYER_STATE_SPRINT_MOVE;
                break;
            case MOVE_TIER_AIRBORNE:
                actorScriptStartByIndex(actor, 0x1B);
                actorScriptExecute(actor);
                gCurrentActor->peakY = gCurrentActor->y;
                nextState = PLAYER_STATE_FALL;
                break;
        }
        gActivePlayerState->moveTier = tier;
    }
    if (gActivePlayerState->moveTier >= 3) {
        if (gActivePlayerState->traction == 100) {
            scale = actor->speedXZ;
        } else {
            scale = gActivePlayerState->maxSpeed;
        }
        scale = scale * 0.025;
        if (gActivePlayerState->moveTier == 5) {
            scale = scale * 0.6;
        }
        if (scale > 1.25f) {
            scale = scale - (scale - 1.25f) * 0.4;
        }
        if (actor->sub4->model->speed != 0.0f) {
            if (gActivePlayerState->traction == 100) {
                scriptSetActorRampTarget(actor, scale, 2.0f);
            } else {
                if (scale < 0.5) {
                    scale = 0.5f;
                }
                scriptSetActorRampTarget(actor, scale, 10.0f);
            }
        }
    }
    return nextState;
}

s16 playerSelectSurfaceMoveTier(Actor *actor, f32 targetSpeed, f32 speed, s16 tier, s16 character) {
    f32 max;

    if (speed < targetSpeed) {
        max = targetSpeed;
    } else {
        max = speed;
    }
    if ((actor->contactFlags | actor->prevContactFlags) & 1) {
        switch (tier) {
            case MOVE_TIER_STOPPED:
            case MOVE_TIER_STOPPED_STILL:
            case MOVE_TIER_STOPPED_SHOP:
                if (speed != 0.0f) {
                    if (speed < gKongMaxTierEnterSpeeds[character]) {
                        tier = MOVE_TIER_HIGH;
                    } else {
                        tier = MOVE_TIER_MAX;
                    }
                }
                break;
            case MOVE_TIER_HIGH:
                if (speed < gKongStopSpeeds[character]) {
                    tier = MOVE_TIER_STOPPED;
                } else if (gKongMaxTierEnterSpeeds[character] < speed) {
                    tier = MOVE_TIER_MAX;
                }
                break;
            case MOVE_TIER_MAX:
                if (max < gKongMaxTierExitSpeeds[character]) {
                    tier = MOVE_TIER_HIGH;
                }
                break;
            default:
                if (targetSpeed < gKongStopSpeeds[character]) {
                    tier = MOVE_TIER_STOPPED;
                } else if (targetSpeed < gKongMaxTierExitSpeeds[character]) {
                    tier = MOVE_TIER_HIGH;
                } else {
                    tier = MOVE_TIER_MAX;
                }
                break;
        }
    } else {
        tier = MOVE_TIER_AIRBORNE;
    }
    return tier;
}


s16 playerSelectCarryMoveState(Actor *actor, f32 targetSpeed, f32 speed, s32 unused) {
    s16 nextState;
    f32 scale;
    s16 prevTier;
    s16 tier;

    nextState = actor->state;
    prevTier = gActivePlayerState->moveTier;
    tier = playerSelectCarryMoveTier(targetSpeed, speed);
    if (prevTier < 0) {
        playerInitMoveParams();
    }
    if (prevTier != tier) {
        switch (tier) {
            case CARRY_MOVE_TIER_STOPPED:
                switch (gActivePlayerState->heldActor->actorType) {
                    case ACTOR_CHUNKY_ROCK:
                    case ACTOR_URN_TYPE_1:
                    case ACTOR_URN_TYPE_2:
                    case ACTOR_URN_TYPE_3:
                    case ACTOR_URN_TYPE_4:
                    case ACTOR_FLOUR_BARREL:
                    case ACTOR_WORMS_APPLE:
                        actorScriptStart(gActivePlayerActor, 0x1C9);
                        break;
                    default:
                        actorScriptStartByIndex(actor, 0x2E);
                        break;
                }
                gActivePlayerState->moveTier = 0;
                nextState = PLAYER_STATE_HOLD_IDLE;
                break;
            case CARRY_MOVE_TIER_MOVING:
                switch (gActivePlayerState->heldActor->actorType) {
                    case ACTOR_CHUNKY_ROCK:
                    case ACTOR_URN_TYPE_1:
                    case ACTOR_URN_TYPE_2:
                    case ACTOR_URN_TYPE_3:
                    case ACTOR_URN_TYPE_4:
                    case ACTOR_CHUNKY_CANNONBALL:
                    case ACTOR_FLOUR_BARREL:
                    case ACTOR_WORMS_APPLE:
                        actorScriptStart(gActivePlayerActor, 0x1CA);
                        break;
                    default:
                        actorScriptStartByIndex(actor, 0x2F);
                        break;
                }
                gActivePlayerState->moveTier = 1;
                nextState = PLAYER_STATE_HOLD_MOVE;
                break;
        }
    }
    if (gActivePlayerState->moveTier > 0) {
        scale = actor->speedXZ * 0.025;
        scale = scale * 0.75 + 0.25;
        if (actor->sub4->model->speed != 0.0f) {
            scriptSetActorRampTarget(actor, scale, 2.0f);
        }
    }
    return nextState;
}

extern f32 gKongCarryStopSpeeds[];

s32 playerSelectCarryMoveTier(f32 targetSpeed, f32 speed) {
    s32 tier = gActivePlayerState->moveTier;

    switch (tier) {
        case CARRY_MOVE_TIER_STOPPED:
            if (speed != 0.0f) {
                tier = CARRY_MOVE_TIER_MOVING;
            }
            break;
        case CARRY_MOVE_TIER_MOVING:
            if (speed == 0.0f && targetSpeed < gKongCarryStopSpeeds[gCurrentCharacterIndex]) {
                tier = CARRY_MOVE_TIER_STOPPED;
            }
            break;
        default:
            if (targetSpeed < gKongCarryStopSpeeds[gCurrentCharacterIndex]) {
                tier = CARRY_MOVE_TIER_STOPPED;
            } else {
                tier = CARRY_MOVE_TIER_MOVING;
            }
            break;
    }
    return tier;
}

extern s16 gKongPickupApproachRadius[];

void playerStartPickupApproach(Actor *target) {
    f32 radius;
    f32 ang;
    f32 mtx[4][4];
    f32 offsetX;
    f32 offsetY;
    f32 offsetZ;
    s32 frames = 15;

    switch (target->actorType) {
        case ACTOR_CHUNKY_ROCK:
        case ACTOR_URN_TYPE_1:
        case ACTOR_URN_TYPE_2:
        case ACTOR_URN_TYPE_3:
        case ACTOR_URN_TYPE_4:
        case ACTOR_CHUNKY_CANNONBALL:
        case ACTOR_FLOUR_BARREL:
        case ACTOR_WORMS_APPLE:
            radius = 30.0f;
            break;
        default:
            radius = gKongPickupApproachRadius[gCurrentCharacterIndex];
            break;
    }
    if (gActivePlayerState->stateFlags & 0x01000000) {
        ang = gCurrentActor->yaw * 0x168 / 4096;
    } else {
        ang = mathAngleBetweenPointsDeg((s16)target->x, (s16)target->z, (s16)gCurrentActor->x, (s16)gCurrentActor->z);
        ang = 360.0 - ang;
    }
    gActivePlayerState->pickupYaw = ang * 4095.0 / 360.0;
    guRotateF(mtx, ang, 0.0f, 1.0f, 0.0f);
    guMtxXFMF(mtx, 0.0f, 0.0f, radius, &offsetX, &offsetY, &offsetZ);
    gActivePlayerState->pickupStepX = ((target->x - offsetX) - gCurrentActor->x) / (f32)frames;
    gActivePlayerState->pickupStepZ = ((target->z - offsetZ) - gCurrentActor->z) / (f32)frames;
}




void playerRegisterHeldActorFollow(f32 blend) {
    ActorCallbackNode *node;

    if (gActivePlayerState->heldActor != NULL) {
        node = heapAlloc(0x14);
        node->callback = playerHeldActorFollowStep;
        node->heldFollow.blend = blend;
        node->heldFollow.player = gCurrentActor;
        node->heldFollow.held = gActivePlayerState->heldActor;
        node->dispatchPass = 0;
        actorRegisterGlobalCallback(node);
    }
}


void playerComputePickupHoldPitch(void) {
    f32 bx;
    f32 ax;
    f32 by;
    f32 ay;
    f32 bz;
    f32 az;
    f32 dist;
    f32 dy;
    s32 idxA;
    s32 idxB;

    playerGetHoldNodeIndices(&idxA, &idxB);
    actorGetNodePos(gCurrentActor, idxA, &ax, &ay, &az);
    actorGetNodePos(gCurrentActor, idxB, &bx, &by, &bz);
    dy = by - ay;
    dist = sqrtf((bz - az) * (bz - az) + (bx - ax) * (bx - ax));
    gActivePlayerState->holdPitch = 0.0 - mathAtan2(dy, dist) * 57.29577637f + 270.0;
}


void playerHeldActorFollowStep(HeldActorFollowArg *follow) {
    f32 nodeX[2];
    f32 nodeY[2];
    f32 nodeZ[2];
    f32 midX;
    f32 midY;
    f32 midZ;
    f32 outX;
    f32 outY;
    f32 outZ;
    s32 idxA;
    s32 idxB;

    playerGetHoldNodeIndices(&idxA, &idxB);
    actorGetNodePos(follow->player, idxA, &nodeX[0], &nodeY[0], &nodeZ[0]);
    actorGetNodePos(follow->player, idxB, &nodeX[1], &nodeY[1], &nodeZ[1]);
    midX = (nodeX[0] + nodeX[1]) / 2;
    midY = (nodeY[0] + nodeY[1]) / 2;
    midZ = (nodeZ[0] + nodeZ[1]) / 2;
    outX = (midX - follow->held->x) * follow->blend + follow->held->x;
    outY = (midY - follow->held->y) * follow->blend + follow->held->y;
    outZ = (midZ - follow->held->z) * follow->blend + follow->held->z;
    actorAppendMoveTarget3D(follow->player, follow->held, outX, outY, outZ, 2, 1);
}




void playerRegisterHeldActorAlign(void) {
    ActorCallbackNode *node;

    if (gActivePlayerState->heldActor != NULL) {
        node = heapAlloc(0x14);
        node->callback = playerHeldActorAlignStep;
        node->heldAlign.player = gCurrentActor;
        node->heldAlign.held = gActivePlayerState->heldActor;
        node->dispatchPass = 0;
        actorRegisterGlobalCallback(node);
    }
}

void playerHeldActorAlignStep(HeldActorAlignArg *align) {
    f32 bx;
    f32 ax;
    f32 by;
    f32 ay;
    f32 bz;
    f32 az;
    f32 dy;
    f32 dist;
    f32 pitch;
    f32 pad;
    f32 dir[2];
    f32 delta[2];
    f32 dot;
    f32 dirLen;
    f32 deltaLen;
    s32 idxA;
    s32 idxB;

    playerGetHoldNodeIndices(&idxA, &idxB);
    actorGetNodePos(align->player, idxA, &ax, &ay, &az);
    actorGetNodePos(align->player, idxB, &bx, &by, &bz);
    dy = by - ay;
    dist = sqrtf((bz - az) * (bz - az) + ((bx - ax) * (bx - ax) + dy * dy));
    pitch = asinApprox(dy / dist) * 57.29577637f;
    dir[0] = mathSinF(align->player->yaw) * 50.0f;
    dir[1] = mathCosF(align->player->yaw) * 50.0f;
    delta[0] = bx - ax;
    delta[1] = bz - az;
    dot = dir[0] * delta[0] + dir[1] * delta[1];
    dirLen = sqrtf(dir[0] * dir[0] + dir[1] * dir[1]);
    deltaLen = sqrtf(delta[0] * delta[0] + delta[1] * delta[1]);
    actorAppendCallbackVec2f(align->player, align->held, pitch, 90.0 - acosApprox(dot / (dirLen * deltaLen)) * 57.29577637f);
}

void playerGetHoldNodeIndices(s32 *nodeA, s32 *nodeB) {
    s32 found = 0;

    if (gCurrentActor->actorType == ACTOR_PLAYER_CHUNKY) {
        switch (gActivePlayerState->heldActorType) {
            case ACTOR_WORMS_APPLE:
                *nodeA = 0x13;
                *nodeB = 0x14;
                found = 1;
                break;
            case ACTOR_CHUNKY_ROCK:
            case ACTOR_URN_TYPE_1:
            case ACTOR_URN_TYPE_2:
            case ACTOR_URN_TYPE_3:
            case ACTOR_URN_TYPE_4:
            case ACTOR_CHUNKY_CANNONBALL:
            case ACTOR_FLOUR_BARREL:
                *nodeA = 0x12;
                *nodeB = 0x11;
                found = 1;
                break;
        }
    }
    if (found == 0) {
        *nodeA = 2;
        *nodeB = 3;
    }
}

extern f32 gKongThrowLaunchSpeedY[];
extern f32 gKongThrowLaunchSpeedXZ[];

void playerThrowHeldActor(Actor *thrower) {
    PlayerState *p;

    if (thrower->collisionFlags & 1) {
        p = thrower->customState;
        if (p->heldActor != NULL) {
            actorAppendLaunch(gCurrentActor, p->heldActor, gActivePlayerActor->yaw, gKongThrowLaunchSpeedY[gCurrentCharacterIndex], (s32)gKongThrowLaunchSpeedXZ[gCurrentCharacterIndex]);
            p->heldActor = NULL;
            p->queuedHeldActor = NULL;
        }
    }
}


void playerDropHeldActor(Actor *player) {
    PlayerState *p;

    if (player->collisionFlags & 1) {
        p = player->customState;
        if (p->heldActor != NULL) {
            actorAppendCallback(p->heldActor, player, ACTOR_CB_DAMAGE_REACTION, 0, 0, NULL);
        } else if (p->queuedHeldActor != NULL) {
            actorAppendCallback(p->queuedHeldActor, player, ACTOR_CB_DAMAGE_REACTION, 0, 0, NULL);
        }
        p->heldActor = NULL;
        p->queuedHeldActor = NULL;
    }
}


void actorReleaseFromPlayerHold(Actor *actor) {
    s32 i;
    PlayerState *p;

    for (i = 0; i < gPlayerCount; i++) {
        if (gPlayerSlots[i].active != 0) {
            p = gPlayerSlots[i].actor->customState;
            if ((actor == p->heldActor && p->heldActor != NULL) || (actor == p->queuedHeldActor && p->queuedHeldActor != NULL)) {
                p->heldActor = NULL;
                p->queuedHeldActor = NULL;
                playerResumeLocomotion(gPlayerSlots[i].actor);
            }
        }
    }
}

extern u8 gMultiplayerReducedEffects;
extern EffectGridAsset gEffectSpriteBubble;

void playerUpdateIdleVariantsAndBubbles(void) {
    if (!(gCurrentActor->flags & 0x10)) {
        gActivePlayerState->idleAnimFrame = gFrameCounter;
        gActivePlayerState->bubbleFrame = gFrameCounter;
    }
    if (gPlayerCharacterId[gCurrentPlayerIndex] == CHARACTER_DIDDY) {
        if (gCurrentActor->state == PLAYER_STATE_DEATH && gActivePlayerState->prevState != 0x36) {
            animSetFrameAndSubframe(gCurrentActor, 1, 0, 6.0f);
        }
        if (gCurrentActor->state == PLAYER_STATE_DEATH) {
            animSetSpeed(gCurrentActor, 0, 0.5f);
            animSetLoopMode(gCurrentActor, 0, 0);
            animSetDirection(gCurrentActor, 0, 0);
            animResetEndFrame(gCurrentActor, 0);
            animSetStartFrame(gCurrentActor, 0, 4);
            animSetLoopLimit(gCurrentActor, 0, 2);
            animSetSpeed(gCurrentActor, 1, 0.5f);
            animSetLoopMode(gCurrentActor, 1, 0);
            animSetDirection(gCurrentActor, 1, 0);
            animResetEndFrame(gCurrentActor, 1);
            animSetStartFrame(gCurrentActor, 1, 4);
            animSetLoopLimit(gCurrentActor, 1, 2);
        }
        if (gCurrentActor->state != PLAYER_STATE_DEATH) {
            if (gActivePlayerState->prevState == 0x36) {
                gActivePlayerState->idleAnimFrame = 0;
            }
        }
    }
    if (gCurrentActor->state != PLAYER_STATE_DEATH && currentActorAnimTryIdleVariant(0, &gActivePlayerState->idleAnimFrame) != 0 &&
        (gPlayerCharacterId[gCurrentPlayerIndex] == CHARACTER_DIDDY || (gPlayerCount == 1 && gPlayerCharacterId[gCurrentPlayerIndex] == CHARACTER_TINY))) {
        currentActorAnimTryIdleVariant(0x81, &gActivePlayerState->idleAnimFrame);
    }
    if ((gCurrentActor->state == PLAYER_STATE_UNDERWATER_SWIM || gCurrentActor->state == PLAYER_STATE_SWIM_ANIMAL_UNDERWATER) && gMultiplayerReducedEffects == 0 &&
        gActivePlayerState->bubbleFrame + 9 < gFrameCounter && randomLcgNext() % 2500 / 200 == 0) {
        effectSetCallback(effectWobbleRiseUpdate);
        effectSetDepth(1);
        effectSetDuration(-1);
        effectCreateAtActorBone(&gEffectSpriteBubble, 0, gCurrentActor, 4, EFFECT_ANCHOR_NONE);
        gActivePlayerState->bubbleFrame = gFrameCounter;
    }
}


void playerSpawnJumpTrailEffects(void) {
    if (!(gFrameCounter & 3) && gCurrentActor->subState >= 5 && gCurrentActor->speedY > 30.0f) {
        effectSetFrameDelay(2);
        effectSetDepth(1);
        effectSetCallback(effectZSpinMatrixUpdate);
        effectCreateAtPosition(&gEffectSpriteSparklesBlue, 0.8f, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
    }
}

extern EffectGridAsset gEffectSpriteStar;

void playerSpawnSpiralDriftEffects(void) {
    s32 i;

    for (i = 0; i != 0xC8; i += 0x28) {
        effectSetCallback(effectSpiralDriftMatrixUpdate);
        effectSetDepth(1);
        effectSetSpeed(i);
        effectSetDuration(0x45);
        effectCreateAtActorBone(&gEffectSpriteStar, 0.05f, gCurrentActor, 6, EFFECT_ANCHOR_ACTOR_BONE);
    }
}


extern f32 gKongLedgeGrabMaxSpeeds[];
extern s16 gKongLedgeGrabOffsetY[];

void playerCheckLedgeGrab(void) {
    f32 ledgeY;
    u8 foundLedge;
    s16 coordX;
    s16 coordY;
    u8 notWall;
    u8 hit;
    u8 flag;
    s32 pad[2];

    if (!(gGlobalOverlayFlags & 0x20000) && gCurrentActor->hasArcBounds != 0 && gActivePlayerState->gunDrawn == 0 && !(gCurrentActor->contactFlags & 1) && gActivePlayerState->stateStep != 0) {
        flag = (gCurrentMap == MAP_FUNGI_FOREST_BOSS || gCurrentMap == MAP_ANGRY_AZTEC_BOSS) ? 1 : 0;
        notWall = actorAngleInArc(gCurrentActor, gCurrentActor->yaw) == 0;
        if (notWall || !(gKongLedgeGrabMaxSpeeds[gCurrentCharacterIndex] < gCurrentActor->speedXZ) || flag != 0) {
            foundLedge = playerProbeLedgeAhead(gCurrentActor, &ledgeY, notWall, flag ? 30.0 : 15.0);
            collisionGetFloorTilt(&coordX, &coordY);
            hit = 0;
            if (foundLedge != 0 && gCurrentActor->speedY < 0.0 && coordY >= 0x385) {
                hit = 0;
                if (collisionIsFloorGrabbable() != 0) {
                    if (gCurrentActor->y - gCurrentActor->floorY > 15.0f) {
                        if (flag != 0) {
                            if (gKongLedgeGrabOffsetY[gCurrentCharacterIndex] + gCurrentActor->y < ledgeY + 15.0f && ledgeY - gKongLedgeGrabOffsetY[gCurrentCharacterIndex] - gCurrentActor->y < 80.0f) {
                                hit = 1;
                            }
                        } else {
                            if (gKongLedgeGrabOffsetY[gCurrentCharacterIndex] + gCurrentActor->y < ledgeY - 5.0f && ledgeY - gKongLedgeGrabOffsetY[gCurrentCharacterIndex] - gCurrentActor->y < 15.0f) {
                                hit = 1;
                            }
                        }
                    }
                }
            }
            if (hit != 0 && playerStateQueueCallback(PLAYER_CALLBACK_LEDGE_HANG, NULL, gCurrentPlayerIndex) != 0) {
                gActivePlayerState->ledgeY = ledgeY;
            }
        }
    }
}

u8 playerProbeLedgeAhead(Actor *actor, f32 *outFloorY, u8 forward, f32 distance) {
    f32 dx;
    f32 dz;
    s16 angle;
    u8 found;

    angle = actor->yaw;
    if (!forward) {
        angle = (angle + 0x800) & 0xFFF;
    }
    dx = mathSinF(angle) * distance;
    dz = mathCosF(angle) * distance;
    found = collisionCheckActorFloor(actor, actor->x + dx, actor->y + 30.0f, actor->z + dz, outFloorY);
    actor->floorTriSurface[0] = collisionGetFloorTriSurface();
    return found;
}


void playerSetBaseGravityIfFalling(void) {
    if (gCurrentActor->speedY < 0.0f) {
        playerSetBaseGravity();
    }
}

extern f32 gKongHoverFallAccelY[];

void playerSetTerminalVelocity700(void) {
    if (gCurrentActor->speedY < 0.0f) {
        gCurrentActor->accelY = gKongHoverFallAccelY[gCurrentCharacterIndex];
    }
}

extern f32 gKongFlapGlideFallAccelY[];

void playerSetTerminalVelocity658(void) {
    if (gCurrentActor->speedY < 0.0f) {
        gCurrentActor->accelY = gKongFlapGlideFallAccelY[gCurrentCharacterIndex];
    }
}

extern f32 gKongCrouchJumpFallAccelY[];

void playerSetTerminalVelocity754(void) {
    if (gCurrentActor->speedY < 0.0f) {
        gActivePlayerActor->accelY = gKongCrouchJumpFallAccelY[gCurrentCharacterIndex];
    }
}

extern f32 gKongAccelY[];

void playerSetBaseGravity(void) {
    gActivePlayerActor->accelY = gKongAccelY[gCurrentCharacterIndex];
}

extern f32 gKongJumpReleaseAccelY[];

void playerSetTerminalVelocity594(void) {
    gActivePlayerActor->accelY = gKongJumpReleaseAccelY[gCurrentCharacterIndex];
}

extern f32 gKongJumpAccelY[];

void playerSetTerminalVelocity5B0(void) {
    gActivePlayerActor->accelY = gKongJumpAccelY[gCurrentCharacterIndex];
}

extern f32 gKongLightGravity[];

void playerSetTerminalVelocity6E4(void) {
    gActivePlayerActor->accelY = gKongLightGravity[gCurrentCharacterIndex];
}

void playerEnterFall(Actor *actor) {
    gCurrentActor->speedY = 0.0f;
    actorScriptStartByIndex(actor, 0x1B);
    actorScriptExecute(actor);
    gCurrentActor->peakY = gCurrentActor->y;
    if (gActivePlayerState->gunDrawn) {
        actor->state = PLAYER_STATE_GUN_FALL;
        actor->subState = 0;
    } else {
        actor->state = PLAYER_STATE_FALL;
        actor->subState = 0;
    }
}


void playerResumeLocomotion(Actor *actor) {
    PlayerState *p = actor->customState;
    u8 nextState;

    actor->contactFlags &= ~0x20;
    p->moveTier = -1;
    p->ledgeHangOffset = 0;
    if (actor->collisionMode == 1) {
        actorSetInteractionTimer(actor);
    }
    if (gGlobalOverlayFlags & 0x80000) {
        if (p->actor != NULL && p->actor->actorType == ACTOR_MINECART) {
            playerEnterBarrelTransition(actor);
            return;
        }
    }
    if (gPlayerCharacterId[gCurrentPlayerIndex] == CHARACTER_ENGUARDE) {
        actor->state = PLAYER_STATE_SWIM_ANIMAL_SURFACE;
        actor->subState = 0;
        return;
    }
    if ((p->stateFlags & 0x20) && gPlayerCount == 1) {
        nextState = playerSelectSurfaceState(actor, actor->speedXZ, p->maxSpeed, 1);
        actor->state = nextState;
        actor->subState = 0;
        if (nextState == PLAYER_STATE_SPRINT_IDLE) {
            actor->subState = 1;
        }
    } else if (p->heldActor != NULL) {
        actor->state = playerSelectCarryMoveState(actor, actor->speedXZ, p->maxSpeed, 1);
        actor->subState = 0;
    } else if (p->gunDrawn != 0) {
        nextState = playerSelectCarryState(actor, actor->speedXZ, p->maxSpeed, 1);
        if (actor->state != PLAYER_STATE_FIRST_PERSON) {
            actor->state = nextState;
            actor->subState = 0;
        }
    } else {
        nextState = playerSelectWalkRunState(actor, actor->speedXZ, p->maxSpeed, 1);
        if (actor->state != PLAYER_STATE_FIRST_PERSON) {
            actor->state = nextState;
            actor->subState = 0;
        }
    }
}

void playerEnterBarrelTransition(Actor *actor) {
    actor->contactFlags &= ~0x20;
    gActivePlayerState->moveTier = -1;
    gActivePlayerState->ledgeHangOffset = 0;
    actorScriptStartByIndex(actor, 0x7A);
    actor->state = PLAYER_STATE_RIDE;
    actor->subState = 0;
}

extern s16 gKongCarryTurnRate[];
extern f32 gKongCarryAirAccel[];
extern f32 gKongCarryDecelRate[];
extern f32 gKongCarryTargetSpeed[];

void playerSetCarryMoveParams(void) {
    gActivePlayerState->turnRate = gKongCarryTurnRate[gCurrentCharacterIndex];
    gActivePlayerState->airAccel = gKongCarryAirAccel[gCurrentCharacterIndex];
    gActivePlayerState->decelRate = gKongCarryDecelRate[gCurrentCharacterIndex];
    gActivePlayerState->stopSpeed = gKongCarryStopSpeeds[gCurrentCharacterIndex];
    gActivePlayerState->targetSpeed = gKongCarryTargetSpeed[gCurrentCharacterIndex];
}

extern f32 gKongGunDrawnTargetSpeed[];

void playerSetNormalMoveParams(void) {
    gActivePlayerState->turnRate = gKongTurnRate[gCurrentCharacterIndex];
    gActivePlayerState->airAccel = gKongAirAccel[gCurrentCharacterIndex];
    gActivePlayerState->decelRate = gKongDecelRate[gCurrentCharacterIndex];
    gActivePlayerState->stopSpeed = gKongStopSpeeds[gCurrentCharacterIndex];
    if (gActivePlayerState->gunDrawn != 0) {
        gActivePlayerState->targetSpeed = gKongGunDrawnTargetSpeed[gCurrentCharacterIndex];
        return;
    }
    if ((gActivePlayerState->stateFlags & 0x20) || gPlayerInputSource == INPUT_SOURCE_WAYPOINT_PATH) {
        if (gCurrentMap == MAP_FUNGI_FOREST) {
            gActivePlayerState->targetSpeed = 200.0f;
            return;
        }
        gActivePlayerState->targetSpeed = gKongSprintSpeeds[gCurrentCharacterIndex];
        return;
    }
    gActivePlayerState->targetSpeed = gKongTurnDecelRates[gCurrentCharacterIndex];
}

void playerSetTerminalVelocity578(void) {
    gActivePlayerActor->accelY = gKongAccelY[gCurrentCharacterIndex];
    gActivePlayerState->gravityDelay = 0;
    gActivePlayerState->sharpTurn = 1;
}


void playerInitMoveParams(void) {
    if (gActivePlayerState->heldActor != NULL) {
        playerSetCarryMoveParams();
    } else {
        playerSetNormalMoveParams();
    }
    playerSetTerminalVelocity578();
}

void playerInitNormalMoveParams(void) {
    playerSetNormalMoveParams();
    playerSetTerminalVelocity578();
}

void playerSetLargeModeScale(f32 scale) {
    if (scale != 0.0f) {
        gPlayerLargeModeScale = scale;
    } else {
        gPlayerLargeModeScale = 0.3f;
    }
}


void playerSetSizeMode(Actor *actor, u8 mode) {
    PlayerState *state = actor->customState;
    u8 slot = state->playerIndex;
    s32 i;
    f32 diff;
    f32 steps;

    state->targetScaleFactor = 0.4f;
    state->scaleChangeRate = 0.004f;
    switch (mode) {
        case PLAYER_SIZE_SMALL:
            state->targetScale[0] = 0.05f;
            state->targetScale[1] = 0.05f;
            state->targetScale[2] = 0.05f;
            break;
        case PLAYER_SIZE_LARGE:
            state->targetScale[0] = gPlayerLargeModeScale;
            state->targetScale[1] = gPlayerLargeModeScale;
            state->targetScale[2] = gPlayerLargeModeScale;
            break;
        default:
            state->targetScale[0] = 0.15f;
            state->targetScale[1] = 0.15f;
            state->targetScale[2] = 0.15f;
            if (gPlayerSlots[slot].sizeMode == PLAYER_SIZE_SMALL) {
                state->targetScaleFactor = 0.05f;
                state->scaleChangeRate = 0.001f;
            }
            break;
    }
    if (mode != PLAYER_SIZE_NORMAL) {
        if (gPlayerCount == 1) {
            for (i = 0; i < 3; i++) {
                state->currentScale[i] = state->targetScale[i];
                (&actor->sub4->scaleX)[i] = state->targetScale[i];
            }
        }
    }
    gPlayerSlots[slot].sizeMode = mode;
    gPlayerSlots[slot].sizeModeDirty = 1;
    state->scaleMode = 0;
    if (mode == PLAYER_SIZE_NORMAL || gPlayerCount >= 2) {
        if (state->currentScale[0] < state->targetScale[0]) {
            diff = state->targetScale[0] - state->currentScale[0];
        } else {
            diff = -(state->targetScale[0] - state->currentScale[0]);
        }
        steps = diff / state->scaleChangeRate;
        if (steps != 0.0f) {
            state->scaleStep = state->targetScaleFactor / steps;
        } else {
            state->scaleStep = 99999.0f;
        }
    }
    camSetZoomLevel(state->camActor, 2);
}



void playerScaleTransitionStep(void) {
    if (gActivePlayerState->currentScale[0] < gActivePlayerState->targetScale[0]) {
        gActivePlayerState->currentScale[0] = gActivePlayerState->currentScale[0] + gActivePlayerState->scaleChangeRate;
        gActivePlayerState->currentScale[1] = gActivePlayerState->currentScale[1] + gActivePlayerState->scaleChangeRate;
        gActivePlayerState->currentScale[2] = gActivePlayerState->currentScale[2] + gActivePlayerState->scaleChangeRate;
        if (gActivePlayerState->targetScale[0] < gActivePlayerState->currentScale[0]) {
            gActivePlayerState->currentScale[0] = gActivePlayerState->targetScale[0];
            gActivePlayerState->currentScale[1] = gActivePlayerState->targetScale[1];
            gActivePlayerState->currentScale[2] = gActivePlayerState->targetScale[2];
        }
    } else {
        gActivePlayerState->currentScale[0] = gActivePlayerState->currentScale[0] - gActivePlayerState->scaleChangeRate;
        gActivePlayerState->currentScale[1] = gActivePlayerState->currentScale[1] - gActivePlayerState->scaleChangeRate;
        gActivePlayerState->currentScale[2] = gActivePlayerState->currentScale[2] - gActivePlayerState->scaleChangeRate;
        if (gActivePlayerState->currentScale[0] < gActivePlayerState->targetScale[0]) {
            gActivePlayerState->currentScale[0] = gActivePlayerState->targetScale[0];
            gActivePlayerState->currentScale[1] = gActivePlayerState->targetScale[1];
            gActivePlayerState->currentScale[2] = gActivePlayerState->targetScale[2];
        }
    }
    if (gActivePlayerState->currentScale[0] == gActivePlayerState->targetScale[0]) {
        gCurrentActor->sub4->scaleX = gActivePlayerState->currentScale[0];
        gCurrentActor->sub4->scaleY = gActivePlayerState->currentScale[1];
        gCurrentActor->sub4->scaleZ = gActivePlayerState->currentScale[2];
        return;
    }
    gCurrentActor->sub4->scaleX = gActivePlayerState->currentScale[0] + sinApprox(gActivePlayerState->scaleMode * 0.11) * gActivePlayerState->targetScaleFactor;
    gCurrentActor->sub4->scaleY = gActivePlayerState->currentScale[1] + sinApprox(gActivePlayerState->scaleMode * 0.2352) * gActivePlayerState->targetScaleFactor;
    gCurrentActor->sub4->scaleZ = gActivePlayerState->currentScale[2] + sinApprox(gActivePlayerState->scaleMode * 0.176) * gActivePlayerState->targetScaleFactor;
    gActivePlayerState->targetScaleFactor = gActivePlayerState->targetScaleFactor - gActivePlayerState->scaleStep;
    if (gActivePlayerState->targetScaleFactor < 0.0) {
        gActivePlayerState->targetScaleFactor = 0.0f;
    }
    gActivePlayerState->scaleMode = gActivePlayerState->scaleMode + 1;
}

s32 playerSlotMatchesSizeMask(s32 mask, u8 playerIndex) {
    s16 type = gPlayerSlots[playerIndex].actor->actorType;

    if (type != 6) {
        if (type == 8) {
            if (mask & 2) {
                return 1;
            }
        }
    } else {
        if ((mask & 1) && gPlayerSlots[playerIndex].sizeMode != PLAYER_SIZE_NORMAL) {
            return 1;
        }
    }
    return 0;
}

extern s32 gGlobalCutsceneFlags;


void playerOverrideUnderwaterSlopeType(Actor *actor) {
    u8 state;

    if (actor->actorType == ACTOR_PLAYER_LANKY) {
        state = actor->state;
        if (state == PLAYER_STATE_SPRINT_IDLE || state == PLAYER_STATE_SPRINT_MOVE) {
            if (!(gGlobalCutsceneFlags & 0x40)) {
                if (collisionGetHitStatus() == 0) {
                    actor->floorSlopeType = 0x10;
                }
            }
        }
    }
}

void playerSetRenderFlag4(Actor *actor, s32 enable, s32 unused) {
    if (enable) {
        actor->flags |= 4;
    } else {
        actor->flags &= ~4;
    }
}

typedef struct ChildEffectState {
    /* 0x00 */ u16 scriptA;
    /* 0x02 */ u16 scriptB;
    /* 0x04 */ Actor *target;
    /* 0x08 */ s32 targetId;
    /* 0x0C */ u16 targetAnim;
    /* 0x0E */ u8 padE[2];
    /* 0x10 */ f32 yOffset;
} ChildEffectState;



void actorChildEffectUpdate(void) {
    ChildEffectState *state = gCurrentActor->customState;
    Actor *target = state->target;
    f32 speed;
    s32 pad[1];
    f32 dist;

    if (!(gCurrentActor->flags & 0x10)) {
        actorScriptStart(gCurrentActor, state->scriptA);
        gCurrentActor->flags |= 0x400;
        gCurrentActor->yawSpeed = (randomNonNegative() >> 15) % 4096;
    }
    speed = (gCurrentActor->sub4 != NULL ? gCurrentActor->sub4->scaleY : 0.15f) * 6.66666667;
    if (actorTableContains(target) == 0 || target->instanceId != state->targetId) {
        actorDespawn(gCurrentActor);
        return;
    }
    switch (gCurrentActor->state) {
        case CHILD_EFFECT_FOLLOW_TARGET:
            if (target->sub4->animId != state->targetAnim) {
                actorScriptStart(gCurrentActor, state->scriptB);
            } else {
                actorCopyPoseAndScale(gCurrentActor, target, gCurrentActor->sub4->scaleX);
                gCurrentActor->y += state->yOffset;
            }
            break;
        case CHILD_EFFECT_RISE:
            gCurrentActor->speedY = gCurrentActor->speedY + 0.2;
            gCurrentActor->y = gCurrentActor->y + speed * gCurrentActor->speedY;
            break;
        case CHILD_EFFECT_FALL:
            gCurrentActor->speedY = gCurrentActor->speedY - 0.2;
            gCurrentActor->y = gCurrentActor->y + speed * gCurrentActor->speedY;
            break;
        case CHILD_EFFECT_SPIRAL_AWAY:
            gCurrentActor->yawSpeed += 0x28;
            gCurrentActor->yawSpeed &= 0xFFF;
            if (gCurrentActor->speedXZ < 1.2) {
                gCurrentActor->speedXZ = gCurrentActor->speedXZ + 0.15;
            }
            dist = gCurrentActor->speedXZ * speed;
            gCurrentActor->x += dist * mathSinF(gCurrentActor->yawSpeed);
            gCurrentActor->z += dist * mathCosF(gCurrentActor->yawSpeed);
            if (gCurrentActor->speedY < 2.5) {
                gCurrentActor->speedY = gCurrentActor->speedY + 0.2;
            }
            gCurrentActor->y = gCurrentActor->y + speed * gCurrentActor->speedY;
            break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}


u8 playerIsSmallerThanAttacker(Actor *victim, Actor *attacker) {
    s32 result;
    s32 attackerNotRolling;
    u8 victimSize;
    u8 attackerSize;
    PlayerState *victimState;
    PlayerState *attackerState;

    victimSize = PLAYER_SIZE_NORMAL;
    attackerSize = PLAYER_SIZE_NORMAL;
    attackerNotRolling = 1;
    if ((gPlayerCount < 2) || ((victim->collisionFlags & 4) != 0) || ((attacker->collisionFlags & 4) != 0)) {
        return 0;
    }
    if (victim->collisionFlags & 1) {
        victimState = victim->customState;
        victimSize = gPlayerSlots[victimState->playerIndex].sizeMode;
    }
    if (attacker->collisionFlags & 1) {
        attackerState = attacker->customState;
        attackerSize = gPlayerSlots[attackerState->playerIndex].sizeMode;
        attackerNotRolling = attacker->state != PLAYER_STATE_STATUS_EFFECT;
    }
    result = victimSize < attackerSize;
    if (result != 0) {
        result = attackerNotRolling != 0;
    }
    return result;
}

extern s16 gKongNormalSwimSurfaceDepths[];
extern s16 gKongSwimSurfaceDepths[];
extern s16 gKongNormalSwimExitDepths[];
extern s16 gKongSwimExitDepths[];

void playerClampWaterSurfaceHeight(Actor *unused) {
    f32 height;
    f32 limit;
    s32 pad[1];
    u8 type;

    type = gPlayerSlots[gCurrentPlayerIndex].sizeMode;
    if (type == PLAYER_SIZE_NORMAL) {
        height = gKongNormalSwimSurfaceDepths[gCurrentCharacterIndex];
    } else {
        height = gKongSwimSurfaceDepths[gCurrentCharacterIndex];
    }
    if (type == PLAYER_SIZE_NORMAL) {
        limit = gKongNormalSwimExitDepths[gCurrentCharacterIndex];
    } else {
        limit = gKongSwimExitDepths[gCurrentCharacterIndex];
    }
    if (gCurrentActor->waterY - gCurrentActor->floorY < limit) {
        playerStateQueueCallback(PLAYER_CALLBACK_SWIM_EXIT, NULL, gCurrentPlayerIndex);
        return;
    }
    if (gCurrentActor->waterY < gCurrentActor->y + height) {
        sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x10, 0xFF, 0x7F, 1);
        gCurrentActor->y = gCurrentActor->waterY - height;
        gCurrentActor->speedY = 0.0f;
        actorScriptStartByIndex(gCurrentActor, 0x3D);
        gActivePlayerState->decelRate = gKongDecelRate[gCurrentCharacterIndex];
        gCurrentActor->state = PLAYER_STATE_SURFACE_SWIM;
        gCurrentActor->subState = 0;
    }
}

s16 mathAngleFromVector2D(f32 x, f32 z) {
    s16 angle = (s32)(mathAtan2(x, z) * 4096.0f / 6.2831855f);

    angle -= 0x400;
    return angle & 0xFFF;
}

s32 playerCanCollideWithActor(Actor *actor) {
    s32 result = 1;

    if ((actor->collisionFlags & 1) && (gPlayerStateHandlers[actor->state].flags & 0x400)) {
        result = 0;
    }
    return result;
}
