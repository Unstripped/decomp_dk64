#include "common.h"
#include "actor.h"
#include "proto/boot/3D20_sprintf.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/103AB0_view_effects.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/1332B0_volume_trigger.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/8D3E0_actor_list.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/ACDC0_pause_menu.h"
#include "proto/global/C2A90.h"
#include "proto/global/FCCD0_slot_queue.h"

enum TargetCourseHostState {
    TARGET_COURSE_JUMP = 19,
    TARGET_COURSE_APPEAR = 30,
    TARGET_COURSE_COUNTDOWN = 31,
    TARGET_COURSE_PATH_END = 38,
    TARGET_COURSE_FAILED = 39,
    TARGET_COURSE_COMPLETED = 40
};

enum TargetCourseCountdownStep {
    TARGET_COURSE_COUNTDOWN_ARM = 0,
    TARGET_COURSE_COUNTDOWN_DRAW = 1,
    TARGET_COURSE_COUNTDOWN_GO = 2
};

enum TargetCourseCompleteStep {
    TARGET_COURSE_COMPLETE_CUTSCENE = 0,
    TARGET_COURSE_COMPLETE_REWARD = 1
};

enum BananaPartnerStep {
    BANANA_PARTNER_HOP = 0,
    BANANA_PARTNER_AFTER_CUE = 2,
    BANANA_PARTNER_FINISH = 3
};

enum BananaFeedStep {
    BANANA_FEED_TRANSFER = 0,
    BANANA_FEED_PAUSE = 1
};

enum BananaDeliveryState {
    BANANA_DELIVERY_IDLE = 0,
    BANANA_DELIVERY_HANDOVER = 18,
    BANANA_DELIVERY_RING = 39,
    BANANA_DELIVERY_COOLDOWN = 40
};

enum AppleWormState {
    APPLE_WORM_AWAIT_PICKUP = 0,
    APPLE_WORM_CARRIED = 1,
    APPLE_WORM_DROPPED = 2,
    APPLE_WORM_RESET = 3,
    APPLE_WORM_HOME = 4
};

enum AppleWormResetStep {
    APPLE_WORM_RESET_FADE = 0,
    APPLE_WORM_RESET_RESPAWN = 1
};

enum AppleWormGreetStep {
    APPLE_WORM_GREET_INTRO = 0,
    APPLE_WORM_GREET_AWAIT_UNLOCK = 1
};

enum AppleWormDropStep {
    APPLE_WORM_DROP_CHECK_HOME = 0,
    APPLE_WORM_DROP_AT_HOME = 1
};

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;
extern PlayerState *gActivePlayerState;

u8 gTargetCourseTargetIds[16] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };


u8 bananaDeliveryNpcBeginFrame(void) {
    s16 i;

    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        if (mapHasCollectedSufficientItems() != 0) {
            gCurrentActor->state = ENEMY_DEAD;
        } else {
            gCurrentActor->cullMarginX = 0x3C;
            gCurrentActor->cullMarginY = 0x3C;
            gCurrentActor->drawDistance = 0x3E8;
            actorAllocBoneRotations(2, 1);
            gBehaviourWorkState->scale = gCurrentActor->sub4->scaleY;
            gCurrentActor->accelY /= 1.5;
        }
    }
    actorApplyGravity();
    actorApplyVelocity(gCurrentActor);
    actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        if (gActorGlobalState.volumeTriggerQueueOp[i] == ACTOR_MSG_COMMAND) {
            return gActorGlobalState.volumeTriggerQueueId[i][1];
        }
    }
    return 0;
}



void bananaDeliveryPartnerUpdate(void) {
    PlayerState *playerState = gPrimaryPlayerActor->customState;

    if (bananaDeliveryNpcBeginFrame() == 1) {
        gCurrentActor->state = BANANA_DELIVERY_HANDOVER;
        gCurrentActor->subState = 0;
    }
    if (gCurrentActor->state == BANANA_DELIVERY_HANDOVER) {
        switch (gCurrentActor->subState) {
        case BANANA_PARTNER_HOP:
            gCurrentActor->speedY = 150.0f;
            actorScriptStart(gCurrentActor, 0x28E);
            camSetTargetCutscene(playerState->camActor, gCurrentActor, CAM_MODE_TARGET, 0xE77, 0xFA, 2, 0x32, 0x20, 0x3F, 0x4A, 0.16f);
            gBehaviourWorkState->timer = 0x32;
            gCurrentActor->subState++;
            break;
        case BANANA_PARTNER_AFTER_CUE:
            if (gBehaviourWorkState->timer != 0) {
                gBehaviourWorkState->timer--;
            } else {
                actorScriptStart(gCurrentActor, 0x28F);
                gCurrentActor->subState++;
                gBehaviourWorkState->timer = 0x78;
            }
            break;
        case BANANA_PARTNER_FINISH:
            if (gBehaviourWorkState->timer != 0) {
                gBehaviourWorkState->timer--;
            } else if (mapHasCollectedSufficientItems() == 0) {
                gCurrentActor->state = BANANA_DELIVERY_IDLE;
                gCurrentActor->subState = 0;
            }
            break;
        }
    }
    currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
    actorUpdateModelMatrix(gCurrentActor, 0);
}


extern u8 gCurrentWorldId;
extern u16 gWorldBananaDeliveryGoals[];
extern u16 gLevelCollectibleCounts[];


void bananaDeliveryNpcUpdate(void) {
    PlayerState *playerState;
    s16 angle;
    u8 idx;
    f32 ratio;
    f32 target;
    KongInventory *row;
    s32 sum;
    s32 i;

    playerState = gPrimaryPlayerActor->customState;
    idx = mapGetHubWorldIndex(gCurrentWorldId, 0);
    ratio = (f32)gLevelCollectibleCounts[idx] / (f32)gWorldBananaDeliveryGoals[idx];
    if (bananaDeliveryNpcBeginFrame() == 1) {
        gBehaviourWorkState->timer = slotQueueGetValue(SLOT_COLORED_BANANAS, 0);
        if (gBehaviourWorkState->timer != 0) {
            gCurrentActor->state = BANANA_DELIVERY_HANDOVER;
            gCurrentActor->subState = 0;
            gBehaviourWorkState->countdown = 0x32;
            actorScriptStart(gCurrentActor, 0x28A);
            camSetTargetCutsceneUnscaled(playerState->camActor, gPrimaryPlayerActor, CAM_MODE_TARGET, 0x990, 0x5A, -0x2E, 0x3C, 0xA, 0x20, 0, 0.3f);
            angle = mathAngleBetweenPoints2D(gCurrentActor->x, gCurrentActor->z, gPrimaryPlayerActor->x, gPrimaryPlayerActor->z);
            gPrimaryPlayerActor->yaw = angle;
            gPrimaryPlayerActor->moveYaw = gPrimaryPlayerActor->yaw;
        }
    }
    actorTrackBoneTowardTarget(HEAD_TRACK_PLAYER);
    if (ratio > 1.0f) {
        ratio = 1.0f;
    }
    target = gBehaviourWorkState->scale + (0.44 - gBehaviourWorkState->scale) * ratio;
    if (!(gCurrentActor->flags & 0x10)) {
        actorSetUniformScale(gCurrentActor, target);
    }
    switch (gCurrentActor->state) {
    case BANANA_DELIVERY_HANDOVER:
        actorSetUniformScale(gCurrentActor, (target - gCurrentActor->sub4->scaleX) * 0.1 + gCurrentActor->sub4->scaleX);
        switch (gCurrentActor->subState) {
        case BANANA_FEED_TRANSFER:
            if (gBehaviourWorkState->countdown != 0) {
                gBehaviourWorkState->countdown--;
                if (gBehaviourWorkState->countdown == 0) {
                    camSetTargetCutsceneUnscaled(playerState->camActor, gCurrentActor, CAM_MODE_TARGET, 0x305, 0x14A, 3, 0x32, 0x7F, 0x5A, 0, 0.03f);
                }
            }
            if (gBehaviourWorkState->timer != 0) {
                if (!(gFrameCounter & 3)) {
                    row = &gPlayerInventoryTable[0].kong[gPlayerCharacterId[0]];
                    gBehaviourWorkState->timer--;
                    slotQueueAddValue(SLOT_COLORED_BANANAS, 0, -1);
                    row->bananasDelivered[idx] += 1;
                    sum = 0;
                    for (i = 0; i < 5; i++) sum += gPlayerInventoryTable[0].kong[i].bananasDelivered[idx]; // LAYOUT: body on the for line keeps as1 emitting the unrolled i=1 address add (v0) before the i=0 one (t3)
                    if (sum >= gWorldBananaDeliveryGoals[idx]) {
                        gBehaviourWorkState->timer = 0;
                        slotQueueCancel(SLOT_COLORED_BANANAS, 0);
                    }
                    effectSetCallback(effectConvergeOnNodeUpdate);
                    effectSetDuration(-1);
                    effectSetDepth(1);
                    effectSetSpeed((s32)gCurrentActor);
                    effectCreateAtActorBone(slotQueueGetSpriteAsset(SLOT_COLORED_BANANAS), 0.3f, gPrimaryPlayerActor, 4, EFFECT_ANCHOR_NONE);
                }
            } else if (gBehaviourWorkState->countdown == 0) {
                gBehaviourWorkState->timer = 0x1E;
                gCurrentActor->subState = BANANA_FEED_PAUSE;
            }
            break;
        case BANANA_FEED_PAUSE:
            if (gBehaviourWorkState->timer != 0) {
                gBehaviourWorkState->timer--;
            } else {
                actorScriptStart(gCurrentActor, 0x28B);
                gCurrentActor->state = BANANA_DELIVERY_RING;
                gCurrentActor->subState = 0;
            }
            break;
        }
        break;
    case BANANA_DELIVERY_RING:
        if (gCurrentActor->subState == 1) {
            effectSpawnMultiTierRing(4.0f, 1, gCurrentActor->x, gCurrentActor->y + 5.0f, gCurrentActor->z);
            gCurrentActor->state = BANANA_DELIVERY_COOLDOWN;
            gCurrentActor->subState = 0;
            gBehaviourWorkState->timer = 0x3C;
        }
        break;
    case BANANA_DELIVERY_COOLDOWN:
        gBehaviourWorkState->timer--;
        if (gBehaviourWorkState->timer == 0) {
            gCurrentActor->state = BANANA_DELIVERY_IDLE;
            gCurrentActor->subState = 0;
            gBehaviourWorkState->countdown = 0;
        }

        break;
    }
    currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void targetCourseSetTargetsSpawned(u8 spawn) {
    s16 i;

    for (i = 0; i < sizeof(gTargetCourseTargetIds); i++) {
        if (spawn) {
            actorListForceSpawnId(gTargetCourseTargetIds[i]);
        } else {
            actorListForceDespawnId(gTargetCourseTargetIds[i]);
        }
    }
}

extern Gfx D_1000118;

Gfx *targetCourseDrawCountdown(Gfx *gdl, Actor *actor) {
    u8 v;
    u8 buf[3];
    s32 n;

    v = actor->yawSpeed / 30;
    if (v) {
        if (v >= 4) {
            n = 3;
        } else {
            n = v;
        }
        _sprintf(buf, "%d", n);
    } else {
        _sprintf(buf, (char *)textTableGetString(0x26, 9, 1));
    }
    if (actor->yawSpeed % 30 == 0) {
        if (v != 0) {
            if (v >= 2) {
                n = 0x75;
            } else {
                n = 0x74;
            }
            sfxPlayOnFreeSlot(n, 0x7FFF, 64.0f, 1.0f, 0, 0x80);
        }
    }
    gSPDisplayList(gdl++, &D_1000118);
    gDPPipeSync(gdl++);
    gDPSetCombineMode(gdl++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(gdl++, 0, 0, 255, 255, 255, 255);
    gdl = playerViewSetPrimaryViewport(gdl);
    gdl = textDrawStringVtx(gdl, TEXT_FONT_LABEL, (s16)((0x140 - textGetStringWidth(TEXT_FONT_LABEL, buf)) << 1), 0xAA, buf, 1);
    n = actor->yawSpeed-- == 0;
    if (n) {
        actor->subState++;
    }
    return gdl;
}




void actorTargetCourseHostUpdate(void) {
    u8 flagF8Set;
    s16 i;
    s16 j;
    s16 ang;

    flagF8Set = flagGet(0xF8, 0);
    behaviourFrameBegin();
    if (gActivePlayerState->stateFlags & 0x100000) {
        gCurrentActor->state = ENEMY_DEAD;
        return;
    }
    if (!(gCurrentActor->flags & 0x10)) {
        actorAllocBoneRotations(2, 1);
        gBehaviourAnimState->flags |= 0x20;
        actorScriptStart(gCurrentActor, 0x306);
        currentActorAnimFinish(0);
        gCurrentActor->state = TARGET_COURSE_APPEAR;
        gCurrentActor->subState = 0;
        gCurrentActor->sequenceIndex = 0;
    }
    switch (gCurrentActor->state) {
        case TARGET_COURSE_PATH_END:
            actorScriptStart(gCurrentActor, 0x307);
            gCurrentActor->state = TARGET_COURSE_FAILED;
            gCurrentActor->subState = 0;
            break;
        case TARGET_COURSE_APPEAR:
            effectSpawnSmoke(1);
            if (gCurrentActor->alpha < 0xFF) {
                gCurrentActor->alpha += 5;
            }
            if (currentActorTestClearFlag() != 0) {
                csModelStateSetFirstByte(0x1F, 3);
                actorClearMovementFlags(gPrimaryPlayerActor);
                spawnNodesSetRespawnHold(1);
                gBehaviourAnimState->flags |= 4;
                targetCourseSetTargetsSpawned(1);
                currentActorAnimSetFrame(0, 0);
                if (flagF8Set != 0) {
                    csSendActorMessagePayload(0x17, 0x14);
                    resQueueAttachActor(gCurrentActor, 0x14, 1);
                } else {
                    resQueueAttachActor(gCurrentActor, 0x14, 0);
                }
                actorScriptStart(gCurrentActor, 0x309);
                gCurrentActor->state = TARGET_COURSE_COUNTDOWN;
                gCurrentActor->subState = 0;
            }
            break;
        case TARGET_COURSE_COUNTDOWN:
            switch (gCurrentActor->subState) {
                case TARGET_COURSE_COUNTDOWN_ARM:
                    if (currentActorTestClearFlag() != 0) {
                        camPausePath();
                        camPausePath();
                        gCurrentActor->subState++;
                        gCurrentActor->yawSpeed = 0x78;
                    }
                    break;
                case TARGET_COURSE_COUNTDOWN_DRAW:
                    renderCallbacksRegister(targetCourseDrawCountdown, gCurrentActor, 3);
                    break;
                case TARGET_COURSE_COUNTDOWN_GO:
                    sfxAllocateChannel(0xA9, 1.0f);
                    gGlobalOverlayFlags |= 4;
                    camResumePath();
                    camSetZoomLevel(gCamActor, 3);
                    actorScriptStart(gCurrentActor, 0x302);
                    actorSetTargetSpeed(gCurrentActor, (flagF8Set ? 1.5 : 1.0) * gBehaviourExtraState->chaseSpeed);
                    gCurrentActor->state = ENEMY_PATROL_LOOP;
                    gCurrentActor->subState = 0;
                    camSetZoneWeight(1, 0xA);
                    gActivePlayerState->stateFlags2 |= 0x40;
                    break;
            }
            break;
        case TARGET_COURSE_FAILED:
            if (gCurrentActor->subState == 0) {
                sfxStopChannel(0xA9, 0);
                gCurrentActor->flags &= ~0x8000;
                gCurrentActor->alpha = 0xFF;
                targetCourseSetTargetsSpawned(0);
                camStartPath(gCurrentActor, 0xF, 5);
                gCurrentActor->yaw = mathAngleBetweenPoints2D(gPrimaryPlayerActor->x, gPrimaryPlayerActor->z, gCurrentActor->x, gCurrentActor->z);
                resQueueAttachActor(gCurrentActor, 0x14, 4);
                gCurrentActor->state = ENEMY_DYING;
                gCurrentActor->subState = 0;
                gCurrentActor->y = gCurrentActor->floorY;
            }
            break;
        case TARGET_COURSE_COMPLETED:
            switch (gCurrentActor->subState) {
                case TARGET_COURSE_COMPLETE_CUTSCENE:
                    sfxStopChannel(0xA9, 0);
                    gCurrentActor->flags &= ~0x8000;
                    gCurrentActor->alpha = 0xFF;
                    targetCourseSetTargetsSpawned(0);
                    camStartPath(gCurrentActor, 0x1F, 1);
                    gCurrentActor->yaw = mathAngleBetweenPoints2D(gPrimaryPlayerActor->x, gPrimaryPlayerActor->z, gCurrentActor->x, gCurrentActor->z);
                    actorScriptStart(gCurrentActor, 0x308);
                    resQueueSetValue(1);
                    if (flagF8Set != 0) {
                        resQueueAttachActor(gCurrentActor, 0x14, 3);
                    } else {
                        resQueueAttachActor(gCurrentActor, 0x14, 2);
                    }
                    gCurrentActor->subState = TARGET_COURSE_COMPLETE_REWARD;
                    gCurrentActor->y = gCurrentActor->floorY;
                    break;
                case TARGET_COURSE_COMPLETE_REWARD:
                    if (currentActorTestClearFlag() != 0) {
                        if (flagF8Set != 0) {
                            csModelStateSetFirstByte(0x57, 0xA);
                            gBehaviourWorkState->flags |= 0x8000;
                        } else {
                            ang = gCurrentActor->yaw - 0x12C;
                            sfxAllocateChannel(0x2F, 1.0f);
                            for (j = 0; j < 3; j++, ang += 0x12C) {
                                actorSpawnNodeEntryScaled(0x35, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, ang, 0x63, -1, 0);
                            }
                        }
                        flagSet(0xF8, 1, 0);
                        gCurrentActor->state = ENEMY_DYING;
                        gCurrentActor->subState = 0;
                        gCurrentActor->y = gCurrentActor->floorY;
                    }
                    break;
            }
            break;
        case ENEMY_DYING:
            if (!(gCurrentActor->flags & 0x2000000)) {
                behaviourFadeOutWithinZone(2);
                if (gCurrentActor->subState != 0) {
                    gGlobalOverlayFlags &= ~4;
                    gActivePlayerState->padHintTimer = 2;
                    camSetZoneWeight(1, 0);
                    gActivePlayerState->stateFlags2 &= ~0x40;
                    volumeTriggerSetEnabled(0x16, 0);
                    spawnNodesSetRespawnHold(2);
                    if (gBehaviourWorkState->flags & 0x8000) {
                        gCurrentActor->state = ENEMY_DEAD;
                    } else {
                        if (gCurrentActor->sub4->animId != 0x308) {
                            hudSpawnTextScreen(TEXT_SCREEN_TARGET_COURSE);
                        }
                        csModelStateSetFirstByte(0x1F, 1);
                        gCurrentActor->state = ENEMY_DESPAWN_RESET;
                    }
                }
            }
            break;
        case TARGET_COURSE_JUMP:
            actorScriptStart(gCurrentActor, 0x305);
            gCurrentActor->speedY = 200.0f;
            gCurrentActor->state = ENEMY_PATROL_LOOP;
            gCurrentActor->subState = 0;
        default:
            if (gCurrentActor->sequenceIndex < sizeof(gTargetCourseTargetIds)) {
                renderCallbacksRegister(actorDrawAnimatedEffect, gCurrentActor, 3);
            }
            if (((randomNonNegative() >> 0xF) % 1000) >= 0x3DF && gCurrentActor->sub4->animId == 0x302) {
                actorScriptStart(gCurrentActor, (gFrameCounter & 1) ? 0x303 : 0x304);
            }
            if (gActorGlobalState.notifyReceived != 0) {
                if (gActorGlobalState.notifyValue[0] >= gTargetCourseTargetIds[gCurrentActor->sequenceIndex] && gCurrentActor->sequenceIndex < sizeof(gTargetCourseTargetIds)) {
                    if (gActorGlobalState.notifyValue[0] != gTargetCourseTargetIds[gCurrentActor->sequenceIndex]) {
                        actorScriptStart(gCurrentActor, 0x301);
                        gCurrentActor->state = TARGET_COURSE_FAILED;
                        gCurrentActor->subState = 0;
                    } else {
                        gCurrentActor->sequenceIndex++;
                        if (gCurrentActor->sequenceIndex >= sizeof(gTargetCourseTargetIds)) {
                            volumeTriggerSetEnabled(0x16, 1);
                        }
                    }
                }
            }
            for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
                if (gActorGlobalState.volumeTriggerQueueOp[i] == ACTOR_MSG_COMMAND) {
                    gCurrentActor->state = TARGET_COURSE_COMPLETED;
                    gCurrentActor->subState = 0;
                }
            }
            currentActorAnimTryIdleVariant(0, &gBehaviourWorkState->idleAnimFrame);
            actorMoveWithinZone(gCurrentActor->state, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, 0x10, 0.0f);
            patrolPathStep(gCurrentActor->state, 0);
            break;
    }
    if (gCurrentActor->sub4->animId == 0x301 || gCurrentActor->sub4->animId == 0x302) {
        actorTrackBoneTowardTarget(HEAD_TRACK_PLAYER);
    }
    behaviourUpdateShadowAlpha();
    actorUpdateModelMatrix(gCurrentActor, 0);
}

// the parent actor's spawn data (Actor.spawnData)
typedef struct FlagGatedSpawnData {
    /* 0x00 */ u8 pad0[8];
    /* 0x08 */ s32 shownWhenFlagSet; // 1: shown only while flag 0xFD is set, 0: only while it is clear
} FlagGatedSpawnData;

// the parent actor's customState: where it is respawned (actorListSpawnNodeEntry)
typedef struct RespawnPos {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ f32 x;
    /* 0x08 */ f32 y;
    /* 0x0C */ f32 z;
    /* 0x10 */ f32 scale;
} RespawnPos;

void *memcpy(void *, const void *, u32);

void appleWormUpdate(void) {
    RespawnPos *node;
    Actor *other;
    s32 kind;
    f32 dx;
    f32 dy;
    f32 dz;
    s32 spawn[3];
    f32 ex;
    f32 ey;
    f32 ez;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->eyeHeight = 0x2D;
    }
    other = gCurrentActor->parentActor;
    if (other == NULL) {
        actorDespawn(gCurrentActor);
    } else {
        kind = other->state;
        if (kind != CARRY_OBJECT_HIDDEN) {
            switch (gCurrentActor->state) {
                case APPLE_WORM_AWAIT_PICKUP:
                    if (flagGet(0xFD, 0)) {
                        other = gCurrentActor->parentActor;
                        if (((FlagGatedSpawnData *)other->spawnData)->shownWhenFlagSet == 0) {
                            actorHideAndDisable(other);
                        } else {
                            actorScriptStart(gCurrentActor, 0x3A8);
                            actorScriptStart(gCurrentActor->parentActor, 0x3AA);
                            gCurrentActor->state = APPLE_WORM_HOME;
                            gCurrentActor->subState = 0;
                        }
                    } else {
                        other = gCurrentActor->parentActor;
                        if (((FlagGatedSpawnData *)other->spawnData)->shownWhenFlagSet == 1) {
                            actorHideAndDisable(other);
                        } else if (other->state == CARRY_OBJECT_HELD) {
                            actorScriptStart(gCurrentActor, 0x3A9);
                            actorScriptStart(gCurrentActor->parentActor, 0x3AB);
                            gCurrentActor->state = APPLE_WORM_CARRIED;
                            gCurrentActor->subState = 0;
                        } else if (!(gCurrentActor->flags & 0x02000000)) {
                            dx = gCurrentActor->x - gPrimaryPlayerActor->x;
                            dy = gCurrentActor->y - gPrimaryPlayerActor->y;
                            dz = gCurrentActor->z - gPrimaryPlayerActor->z;
                            if ((dx * dx + dy * dy + dz * dz) < 90000.0f) {
                                switch (gCurrentActor->subState) {
                                    case APPLE_WORM_GREET_INTRO:
                                        actorScriptStart(gCurrentActor, 0x3A8);
                                        actorScriptStart(gCurrentActor->parentActor, 0x3AA);
                                        if (flagGet(0x29, 2) == 0) {
                                            resQueueSetValue(1);
                                            resQueueAttachActor(gCurrentActor, 0x16, 0);
                                            camStartPath(gCurrentActor, 0x19, 1);
                                            flagSet(0x29, 1, 2);
                                        }
                                        gCurrentActor->subState++;
                                        break;
                                    case APPLE_WORM_GREET_AWAIT_UNLOCK:
                                        if (other->interactionType == 2) {
                                            if (flagGet(0x2A, 2) == 0) {
                                                resQueueSetValue(1);
                                                resQueueAttachActor(gCurrentActor, 0x16, 1);
                                                camStartPath(gCurrentActor, 0x19, 1);
                                                flagSet(0x2A, 1, 2);
                                            }
                                            gCurrentActor->subState++;
                                        }
                                        break;
                                }
                            }
                        }
                        if (spawnNodeIsInCooldown(9) && spawnNodeIsInCooldown(0xA) && spawnNodeIsInCooldown(0xB) && spawnNodeIsInCooldown(0xC)) {
                            gCurrentActor->parentActor->interactionType = 2;
                        } else {
                            gCurrentActor->parentActor->interactionType = 4;
                        }
                    }
                    break;
                case APPLE_WORM_CARRIED:
                    if (!(gCurrentActor->flags & 0x02000000)) {
                        if (gCurrentActor->subState == 0) {
                            gCurrentActor->subState++;
                            resQueueAttachActor(gCurrentActor, 0x16, 2);
                            other = gCurrentActor->parentActor;
                            kind = other->state;
                        }
                    }
                    if (kind == CARRY_OBJECT_DROPPED) {
                        gPrimaryPlayerActor->yaw += 0x800;
                        gCurrentActor->state = APPLE_WORM_DROPPED;
                        gCurrentActor->subState = 0;
                        actorScriptStart(gCurrentActor, 0x3A7);
                        actorScriptStart(gCurrentActor->parentActor, 0x3AA);
                    }
                    break;
                case APPLE_WORM_DROPPED:
                    switch (gCurrentActor->subState) {
                        case APPLE_WORM_DROP_CHECK_HOME:
                            ez = gCurrentActor->z - gZoneTable->zones->entries[4].z;
                            ex = gCurrentActor->x - gZoneTable->zones->entries[4].x;
                            ey = gCurrentActor->y - gZoneTable->zones->entries[4].y;
                            if ((ez * ez + (ex * ex + ey * ey)) < 22500.0f) {
                                camStartPath(gCurrentActor, 0x17, 1);
                                resQueueAttachActor(gCurrentActor, 0x16, 4);
                                flagSet(0xFC, 1, 0);
                                gCurrentActor->subState++;
                                actorClearMovementFlags(gPrimaryPlayerActor);
                                zoneEntryGetPosition(1, 5, &gPrimaryPlayerActor->x, &gPrimaryPlayerActor->y, &gPrimaryPlayerActor->z);
                                gPrimaryPlayerActor->yaw = mathAngleBetweenPoints2D(gCurrentActor->x, gCurrentActor->z, gPrimaryPlayerActor->x, gPrimaryPlayerActor->z);
                            } else {
                                camStartPath(other, 0x12, 5);
                                resQueueAttachActor(gCurrentActor, 0x16, 3);
                                gCurrentActor->state = APPLE_WORM_RESET;
                                gCurrentActor->subState = 0;
                                gCurrentActor->flags &= ~0x8000;
                                other = gCurrentActor->parentActor;
                                other->flags &= ~0x8000;
                            }
                            gCurrentActor->parentActor->interactionType = 4;
                            break;
                        case APPLE_WORM_DROP_AT_HOME:
                            if (!(gCurrentActor->flags & 0x02000000)) {
                                csModelStateSetFirstByte(0x3E, 0xA);
                                gCurrentActor->state = APPLE_WORM_HOME;
                                gCurrentActor->subState = 0;
                            }
                            break;
                    }
                    break;
                case APPLE_WORM_RESET:
                    if (!(gCurrentActor->flags & 0x02000000)) {
                        node = other->customState;
                        switch (gCurrentActor->subState) {
                            case APPLE_WORM_RESET_FADE:
                                gCurrentActor->alpha -= 5;
                                if (gCurrentActor->alpha < 0) {
                                    gCurrentActor->subState++;
                                    gCurrentActor->alpha = 0;
                                }
                                gCurrentActor->parentActor->alpha = gCurrentActor->alpha;
                                break;
                            case APPLE_WORM_RESET_RESPAWN:
                                camResumePath();
                                actorHideAndDisable(gCurrentActor->parentActor);
                                spawn[0] = 1;
                                spawn[1] = 1;
                                spawn[2] = 0;
                                actorListSpawnNodeEntry(gCurrentActor->parentActor->actorType, node->x, node->y, node->z, 0, node->scale, 0, spawn);
                                break;
                        }
                    }
                    break;
                case APPLE_WORM_HOME:
                    break;
            }
        } else {
            actorDespawn(gCurrentActor);
        }
    }
    other = gCurrentActor->parentActor;
    if (other != NULL) {
        actorCopyPoseAndScale(gCurrentActor, other, other->sub4->scaleY);
        memcpy(gCurrentActor->modelMtx, gCurrentActor->parentActor->modelMtx, 0x40);
    }
}
