#include "common.h"
#include "sched.h"
#include "actor.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/166A0_random.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/61AA0_render_caches.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/8CA50_anim_list.h"
#include "proto/global/8D3E0_actor_list.h"
#include "proto/global/9DD70.h"
#include "proto/global/A6280.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/BB300_enemy_pulse.h"

enum SparkCutsceneStep {
    SPARK_CUTSCENE_STEP_SPARKLE = 0,
    SPARK_CUTSCENE_STEP_POSE_BASE = 2,
    SPARK_CUTSCENE_STEP_POSE_ALT = 4,
    SPARK_CUTSCENE_STEP_FINISH = 6
};

enum SparkCutsceneState {
    SPARK_CUTSCENE_WAIT_TRIGGER = 0,
    SPARK_CUTSCENE_TALK = 1,
    SPARK_CUTSCENE_SCRIPT = 2,
    SPARK_CUTSCENE_IDLE = 3
};

extern Actor *gCurrentActor;


// Actor types with two components: 0x178 is the second component pointer (PulseState, actor.h).
typedef struct PulseActor {
    Actor base;
    PulseState *pulse;
} PulseActor;


extern Actor *gPrimaryPlayerActor;
extern PlayerStruct *gPlayerSlots;
extern u8 gTargetCourseTargetIds[];


void actorSeekTargetUpdate(void) {
    s16 actorId;
    Actor *targetNode;
    f32 targetAngle;
    f32 dx;
    f32 dz;

    actorId = actorListFindIdByActor(gCurrentActor);
    targetNode = spawnNodeActivate(2, 0);
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->cullMarginX = 0x46;
        gCurrentActor->cullMarginY = 0x32;
        gCurrentActor->contactFlags &= ~1;
        gCurrentActor->collisionMode = 2;
        gCurrentActor->flags |= 0x80000000;
        gCurrentActor->renderFlags |= 0x28;
        animSetStartFrame(gCurrentActor, 0, 1);
    }
    dx = gPrimaryPlayerActor->x - gCurrentActor->x;
    dz = gPrimaryPlayerActor->z - gCurrentActor->z;
    if (dx * dx + dz * dz < 50000.0f) {
        gCurrentActor->flags |= 0x400;
    } else {
        gCurrentActor->flags &= ~0x400;
    }
    if (targetNode != NULL) {
        if (actorId == gTargetCourseTargetIds[targetNode->sequenceIndex]) {
            dx = gCurrentActor->x - gPrimaryPlayerActor->x;
            dz = gCurrentActor->z - gPrimaryPlayerActor->z;
            if (dx * dx + dz * dz > 900.0f) {
                targetAngle = mathAngleBetweenPointsDeg((s32)gCurrentActor->x, (s32)gCurrentActor->z, (s32)gPrimaryPlayerActor->x, (s32)gPrimaryPlayerActor->z);
                targetNode->arrowAngle = (s16)(targetAngle - mathAngleBetweenPointsDeg((s32)gPlayerSlots->focusX, (s32)gPlayerSlots->focusZ, (s32)gPlayerSlots->camX, (s32)gPlayerSlots->camZ));
            }
            if (animIsPlaying(gCurrentActor, 0) == 0) {
                animSetSpeed(gCurrentActor, 0, 1.0f);
                animSetLoopLimit(gCurrentActor, 0, -1);
            }
        } else if (animIsPlaying(gCurrentActor, 0) != 0) {
            animSetFinished(gCurrentActor, 0, 1);
            animSetFrameAndSubframe(gCurrentActor, 0, 0, 0);
        }
        if (gActorGlobalState.bossFightPhase == 4) {
            if (gCurrentActor->interactionType == 4) {
                gCurrentActor->interactionType = 8;
                sfxAllocateChannel(0x43, 1.0f);
                actorAppendCallback(targetNode, gCurrentActor, ACTOR_CB_NOTIFY, (u8)actorId, 0, NULL);
            } else {
                gCurrentActor->interactionType *= 2;
            }
        }
        if ((gPrimaryPlayerActor->contactFlags & 1) && gPrimaryPlayerActor->attachMode == 0) {
            gCurrentActor->interactionType = 1;
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}


void actorFollowParentPulseUpdate(void) {
    PulseState *pulse;
    Actor *parent;

    pulse = ((PulseActor *)gCurrentActor)->pulse;
    parent = gCurrentActor->parentActor;
    if (!(gCurrentActor->flags & 0x10)) {
        actorAllocBoneRotations(2, 2);
    }
    actorCopyPoseAndScale(gCurrentActor, parent, 0.15f);
    if (gCurrentActor->state != 0) {
        actorUpdatePulseIntensity(1);
        if (pulse->phase == 0) {
            gCurrentActor->state = 0;
        }
    }
    if (0.0f != parent->speedXZ) {
        if (parent->speedXZ > 50.0f && gCurrentActor->sub4->animId != 0x233) {
            actorScriptStart(gCurrentActor, 0x233);
        } else if (50.0f >= parent->speedXZ) {
            if (gCurrentActor->sub4->animId != 0x232) {
                actorScriptStart(gCurrentActor, 0x232);
            }
        }
        scriptSetActorRampTarget(gCurrentActor, parent->speedXZ * 0.01, 4.0f);
    } else {
        if (gCurrentActor->sub4->animId != 0x234) {
            actorScriptStart(gCurrentActor, 0x234);
        }
    }
    billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0xA, 0xA, 1, 0x12C, 0xC8, 0, 1.0f);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void actorNoopA6280(void) {
}

extern EffectGridAsset sEffectSparkConfig;


void actorSparkCutsceneUpdate(void) {
    f32 driftSpeed;
    s16 i;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->flags &= ~0x8000;
        currentActorAnimFinish(0);
        actorSetUniformScale(gCurrentActor, 1.2f);
        gCurrentActor->flags |= 0x400;
        gCurrentActor->drawDistance = 0x3E8;
        if (flagGet(0xFB, 0) != 0) {
            controllerAnimSetStateIfChanged(gCurrentActor, 0x597, 0.0f, 0.0f);
            currentActorAnimSetFrame(0, 0);
            gCurrentActor->state = SPARK_CUTSCENE_IDLE;
        } else {
            controllerAnimSetStateIfChanged(gCurrentActor, 0x598, 0.0f, 0.0f);
            scriptSetActorRampTarget(gCurrentActor, 0.0f, 0.0f);
            gCurrentActor->collisionMode = 1;
            gCurrentActor->flags &= ~4;
        }
    }
    switch (gCurrentActor->state) {
    case SPARK_CUTSCENE_WAIT_TRIGGER:
        if (gActorGlobalState.volumeTriggerQueueCount != 0 && gActorGlobalState.volumeTriggerQueueOp[0] == 1) {
            resQueueRemove(gCurrentActor);
            resQueueAttachActor(gCurrentActor, 0x1F, 1);
            camStartPath(gCurrentActor, 0x12, 1);
            flagSet(0xFB, 1, 0);
            gCurrentActor->state = SPARK_CUTSCENE_TALK;
        } else if (flagGet(0xFB, 0) == 0 && flagGet(0x21, 2) == 0) {
            if ((gCurrentActor->x - gPrimaryPlayerActor->x) * (gCurrentActor->x - gPrimaryPlayerActor->x) + (gCurrentActor->z - gPrimaryPlayerActor->z) * (gCurrentActor->z - gPrimaryPlayerActor->z) < 19600.0f) {
                resQueueAttachActor(gPrimaryPlayerActor, 0x1F, 0);
                flagSet(0x21, 1, 2);
            }
        }
        break;
    case SPARK_CUTSCENE_TALK:
        if (gActorGlobalState.volumeTriggerQueueCount != 0 && gActorGlobalState.volumeTriggerQueueOp[0] == 1) {
            actorScriptStart(gCurrentActor, 0x328);
            gCurrentActor->state = SPARK_CUTSCENE_SCRIPT;
            gCurrentActor->collisionMode = 2;
            gCurrentActor->flags |= 4;
        }
        break;
    case SPARK_CUTSCENE_SCRIPT:
        switch (gCurrentActor->subState) {
        case SPARK_CUTSCENE_STEP_SPARKLE:
            if (!(gFrameCounter & 7)) {
                for (i = 0; i < 0xC; i++) {
                    driftSpeed = (((randomNonNegative() >> 15) % 32767) % 171 + 0x96) * 0.01;
                    effectSetCallback(effectDecelDriftFadeUpdate);
                    effectSetSpeed(i);
                    effectSetDepth(1);
                    effectSetColor(0x8C, 0x8C, 0x8C, 0xFF);
                    effectSetFrameDelay(5);
                    effectCreateAtPosition(&sEffectSparkConfig, driftSpeed, gCurrentActor->x, gCurrentActor->y + 50.0f, gCurrentActor->z);
                }
            }
            break;
        case SPARK_CUTSCENE_STEP_POSE_BASE:
            currentActorAnimSetFrame(0, 0);
            gCurrentActor->subState++;
            break;
        case SPARK_CUTSCENE_STEP_POSE_ALT:
            currentActorAnimSetFrame(0, 2);
            gCurrentActor->subState++;
            break;
        case SPARK_CUTSCENE_STEP_FINISH:
            currentActorAnimSetFrame(0, 0);
            gCurrentActor->state++;
            break;
        }
        break;
    case SPARK_CUTSCENE_IDLE:
        currentActorAnimTryIdleVariant(0, &gCurrentActor->animLastFrame);
        break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void actorFinishInRange(void) {
    gCurrentActor->flags |= 0x400;
    actorUpdateModelMatrix(gCurrentActor, 0);
}


void actorPlaySoundVariantAndFinish(void) {
    if (camIsCutsceneActive() != 0) {
        controllerAnimSetStateIfChanged(gCurrentActor, 0x640, 0, 8.0f);
    } else {
        controllerAnimSetStateIfChanged(gCurrentActor, 0x63F, 0, 8.0f);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void stub_806A1FD0(void) {
}

typedef struct ActorSinkState {
    s16 sinkTimer;
    u8 pad2[2];
    f32 sinkDepth;
    f32 baseY;
} ActorSinkState;

extern EffectGridAsset gEffectSpriteDustPuff;



void actorSinkAndDespawn(void) {
    s32 count;
    s32 i;
    s32 entry;
    u8 found;
    s16 id;
    f32 nodeX;
    f32 nodeY;
    f32 nodeZ;
    ActorSinkState *sub;
    Actor *act;

    sub = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->renderFlags |= 8;
        sub->sinkTimer = 0;
        sub->sinkDepth = 0.0f;
        sub->baseY = gCurrentActor->y;
        gCurrentActor->cullMarginX = 0x46;
        gCurrentActor->cullMarginY = 0x14;
        id = actorListFindIdByActor(gCurrentActor);
        entry = actorListLookupEntry(id);
        if (flagGet(entry, 0) != 0) {
            actorDespawn(gCurrentActor);
        }
    }
    if (gPrimaryPlayerActor->state == 0x2D && gPrimaryPlayerActor->subState != 0) {
        found = 0;
        if (gCurrentActor->riderList != NULL) {
            count = gCurrentActor->riderList->count;
            for (i = 0; count != 0 && found == 0; i++, count--) {
                act = gCurrentActor->riderList->items[i];
                if (actorTableContains(act) != 0 && act == gPrimaryPlayerActor) {
                    found = 1;
                }
            }
        }
        if (found != 0) {
            if (sub->sinkTimer == 0) {
                for (i = 1; i < 9; i++) {
                    effectSetFrameDelay(2);
                    effectSetDepth(1);
                    effectSetCallback(&effectSinkBySpeedUpdate);
                    effectSetSpeed(-0x64);
                    effectSetColor(0x64, 0x46, 0x1E, 0xFF);
                    actorGetNodePos(gCurrentActor, i, &nodeX, &nodeY, &nodeZ);
                    effectCreateAtPosition(&gEffectSpriteDustPuff, 2.0f, nodeX, nodeY + 10.0, nodeZ);
                }
                sub->sinkTimer = 0xF;
                sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x1C1, 0xFF, 0x7F, 1);
            }
        }
    }
    if (sub->sinkTimer >= 2) {
        sub->sinkTimer--;
    }
    if (sub->sinkTimer == 2) {
        id = actorListFindIdByActor(gCurrentActor);
        entry = actorListLookupEntry(id);
        actorSpawnNodeEntryScaled(0x8C, gCurrentActor->x, gCurrentActor->y + 10.0f, gCurrentActor->z, 0, 1, entry, 0);
    }
    if (sub->sinkTimer < 0xA && sub->sinkTimer != 0) {
        sub->sinkDepth = sub->sinkDepth + 1.0;
        if (sub->sinkDepth > 20.0) {
            sfxAllocateChannel(0x90, 1.0f);
            actorDespawn(gCurrentActor);
        }
    }
    gCurrentActor->y -= sub->sinkDepth;
    actorUpdateModelMatrix(gCurrentActor, 0);
    gCurrentActor->y = sub->baseY;
}


typedef struct MidpointOrbitConfig {
    u8 pad0[4];
    f32 orbitFrames;
    u8 pad8[4];
    f32 scale;
} MidpointOrbitConfig;

typedef struct MidpointOrbitState {
    s16 centerX;
    s16 centerY;
    s16 centerZ;
    s16 angle;
    s16 framesLeft;
} MidpointOrbitState;


void actorOrbitPlayerMidpointUpdate(void) {
    MidpointOrbitState *sub;
    f32 ratio;
    Actor *p;

    sub = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->flags |= 0x1000;
        actorSetUniformScale(gCurrentActor, ((MidpointOrbitConfig *)gCurrentActor->spawnData)->scale);
        gCurrentActor->yawSpeed = mathAngleBetweenPoints2D(gCurrentActor->x, gCurrentActor->z, gPrimaryPlayerActor->x, gPrimaryPlayerActor->z);
        gCurrentActor->movePitch = (gPrimaryPlayerActor->y + (f32)gPrimaryPlayerActor->eyeHeight - gCurrentActor->y) * 0.5;
        gCurrentActor->orbitRadius = sqrtf((gCurrentActor->x - gPrimaryPlayerActor->x) * (gCurrentActor->x - gPrimaryPlayerActor->x) + (gCurrentActor->z - gPrimaryPlayerActor->z) * (gCurrentActor->z - gPrimaryPlayerActor->z)) * 0.5;
        sub->centerX = gCurrentActor->x + (gPrimaryPlayerActor->x - gCurrentActor->x) * 0.5;
        sub->centerY = gCurrentActor->y + (gPrimaryPlayerActor->y - gCurrentActor->y) * 0.5;
        sub->centerZ = gCurrentActor->z + (gPrimaryPlayerActor->z - gCurrentActor->z) * 0.5;
        gCurrentActor->collisionMode = 0x24;
        gCurrentActor->arcSpeedCap = 0x2328;
        gCurrentActor->splineT = ((MidpointOrbitConfig *)gCurrentActor->spawnData)->orbitFrames;
        {
            f64 v = gCurrentActor->splineT * (gCurrentActor->orbitRadius * 0.01);
            gCurrentActor->splineT = (v > 15.0 ? v : 15.0) < 150.0 ? (v > 15.0 ? v : 15.0) : 150.0;
        }
        sub->framesLeft = gCurrentActor->splineT;
    }
    actorUpdatePrevContactFlags(gCurrentActor);
    ratio = (sub->framesLeft / gCurrentActor->splineT) * -4096.0 + 4096.0;
    sub->angle = gCurrentActor->yawSpeed + ratio;
    gCurrentActor->x = mathSinF(sub->angle) * gCurrentActor->orbitRadius + sub->centerX;
    gCurrentActor->z = mathCosF(sub->angle) * gCurrentActor->orbitRadius + sub->centerZ;
    gCurrentActor->y = mathCosF(2048.0f + ratio) * gCurrentActor->movePitch + sub->centerY;
    actorUpdateFloorContactAndTilt(gCurrentActor, 0);
    gCurrentActor->yaw += 0x12C;
    if ((gCurrentActor->yaw & 0x7FF) < 0x12C) {
        sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x1DF, 0xFF, 0x7F, 0x14, 0x3C, 0.7f, 0);
    }
    if (sub->framesLeft != 0) {
        sub->framesLeft = sub->framesLeft - 1;
        if (sub->framesLeft == 0xB) {
            p = gCurrentActor->parentActor;
            if (p != NULL) {
                p->subState++;
            }
        }
    } else {
        actorDespawn(gCurrentActor);
    }
    billboardSetFlags(1);
    billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0x1E, 0x1E, 1, 0x12C, 0xB4, 0, 1.0f);
    actorUpdateModelMatrix(gCurrentActor, 0);
}


void actorPlaceModelAtCamera(void) {
    s16 pitchAngle;
    s16 yawAngle;
    f32 mtx1[4][4];
    f32 mtx2[4][4];

    mathAngleBetweenPoints3D(&pitchAngle, &yawAngle, gPlayerSlots->camX, gPlayerSlots->camY, gPlayerSlots->camZ, gPlayerSlots->focusX, gPlayerSlots->focusY, gPlayerSlots->focusZ);
    gCurrentActor->yaw = yawAngle;
    gCurrentActor->roll = pitchAngle;
    guRotateF(mtx1, pitchAngle / 4095.0 * 360.0, 1.0f, 0.0f, 0.0f);
    guRotateF(mtx2, yawAngle / 4095.0 * 360.0, 0.0f, 1.0f, 0.0f);
    guMtxCatF(mtx1, mtx2, mtx1);
    guTranslateF(mtx2, gPlayerSlots->camX, gPlayerSlots->camY, gPlayerSlots->camZ);
    guMtxCatF(mtx1, mtx2, mtx1);
    guMtxXFMF(mtx1, 0.0f, 0.0f, -11.0f, &gCurrentActor->x, &gCurrentActor->y, &gCurrentActor->z);
    guTranslateF(gCurrentActor->modelMtx, 0.0f, -20.0f, 0.0f);
    actorUpdateModelMatrix(gCurrentActor, 1);
}
