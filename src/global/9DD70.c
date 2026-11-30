#include "common.h"
#include "compiler/ido/memory.h"
#include "actor.h"
#include "sched.h"
#include "proto/boot/3630_string.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/1025E0_gfx_resource.h"
#include "proto/global/103AB0_view_effects.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/117190_menu_transition.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/5230_frame_timing.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/61AA0_render_caches.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/8CA50_anim_list.h"
#include "proto/global/8D3E0_actor_list.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/9DD70.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/EFDC0_player_state_enter.h"
#include "proto/global/FCCD0_slot_queue.h"

enum TextMarkerPhase {
    TEXT_MARKER_DELAY = 0,
    TEXT_MARKER_SHOW = 1
};

enum TextMarkerFadeStep {
    TEXT_MARKER_FADE_IN = 0,
    TEXT_MARKER_FADE_HOLD = 1,
    TEXT_MARKER_FADE_OUT = 2,
    TEXT_MARKER_FADE_DONE = 3
};

enum PlayerWarpEffectStep {
    PLAYER_WARP_FX_SPIN_UP = 0,
    PLAYER_WARP_FX_ADVANCE_PLAYER = 1,
    PLAYER_WARP_FX_SPIN_DOWN = 2,
    PLAYER_WARP_FX_START_FADE = 3,
    PLAYER_WARP_FX_FADE_OUT = 4
};

enum CarryDropStep {
    CARRY_DROP_THUD_PENDING = 0,
    CARRY_DROP_THUD_DONE = 1
};

enum SagWaveKind {
    SAG_WAVE_BRIDGE = 0,
    SAG_WAVE_LONG_BRIDGE = 1
};

// This TU's .data (0x807503A0-0x807503AC + 4-byte TU pad): sSpotLightRelightDelay, then the template of
// carryObjectUpdate's debrisSprites initialiser (0x807503A4); the debris sprites are sprite sheets of 124780.c.
s16 sSpotLightRelightDelay = 200;
extern EffectGridAsset gEffectSpriteDebrisGreen, gEffectSpriteDebrisGrey;

void mathAngleBetweenPoints3D(s16 *pitch, s16 *yaw, f32 x1, f32 y1, f32 z1, f32 x2, f32 y2, f32 z2) {
    f32 dx;
    f32 dz;

    *yaw = mathAngleBetweenPoints2D(x1, z1, x2, z2);
    dx = x2 - x1;
    dz = z2 - z1;
    *pitch = (s16)(mathAtan2(y2 - y1, sqrtf(dx * dx + dz * dz)) * 2048.0 / 3.1415927410125732);
}

extern u8 gGfxBufferIndex;
extern PlayerStruct *gPlayerSlots;
extern u8 gCurrentPlayerIndex;
extern Mtx D_2000180;

Gfx *renderSetupSegmentsAndFog(Gfx *glistp, Actor *actor) {
    gSPMatrix(glistp++, osVirtualToPhysical(&gPlayerSlots[gCurrentPlayerIndex].projMtx[gGfxBufferIndex]), G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPMatrix(glistp++, osVirtualToPhysical(&gPlayerSlots[gCurrentPlayerIndex].viewMtx[gGfxBufferIndex]), G_MTX_PROJECTION | G_MTX_MUL | G_MTX_NOPUSH);
    gSPMatrix(glistp++, &D_2000180, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    gDPPipeSync(glistp++);
    gSPClearGeometryMode(glistp++, G_LIGHTING);
    gDPSetPrimColor(glistp++, 0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF);
    return renderActorDisplayList(renderSetSegment6AndFog(glistp, actor->alpha, 1), actor);
}

extern PlayerState *gActivePlayerState;

typedef struct PanSubState {
    /* 0x00 */ PlayerState *player;
    /* 0x04 */ u16 *texture;
    /* 0x08 */ s16 *fadeTextures[2]; // per-frame-buffer copies of texture
    /* 0x10 */ u16 timer;
} PanSubState;

#define PAN_MIN(a, b) (((a) < (b)) ? (a) : (b))

extern Actor *gCurrentActor;


void actorPhotoUpdate(void) {
    PanSubState *subState;
    s16 yaw;
    s16 pitch;
    f32 mtx1[4][4];
    f32 mtx2[4][4];
    s16 frameElapsed;
    s32 roll;
    u8 fadedOut;
    f32 t;

    subState = gCurrentActor->customState;
    fadedOut = 0;
    if (!(gCurrentActor->flags & 0x10)) {
        subState->timer = 0x5A;
        gCurrentActor->flags |= 0x400;
        gCurrentActor->drawDistance = 0x3E8;
        subState->texture = playerViewCaptureSepiaPhoto();
        controllerAnimSetStateIfChanged(gCurrentActor, 0x40B, 0.0f, 0.0f);
        scriptSetActorRampTarget(gCurrentActor, 0.15f, 0);
    }
    gCurrentActor->flags &= ~4;
    frameElapsed = 0x5A - subState->timer;
    if (frameElapsed == 0xD) {
        sfxPlayActorSound(gCurrentActor, 0x222, 0, 0, 0, 0xFF, 1.0f, -1);
    }
    if (frameElapsed == 0x1B) {
        sfxStopSlotSound(gCurrentActor, 0);
    }
    t = PAN_MIN(1.0, ((frameElapsed - 0x1E) < 0 ? 0 : (frameElapsed - 0x1E)) / 60.0f * 5.0);
    if (t < 1.0 && gCurrentActor->actorType != 0xD9) {
        color5551CopyLerpToWhite(subState->texture, &subState->fadeTextures[gGfxBufferIndex], t);
        animSetNodeItem(gCurrentActor, 0, 0, (s32)subState->fadeTextures[gGfxBufferIndex]);
    } else {
        animSetNodeItem(gCurrentActor, 0, 0, (s32)subState->texture);
        if (gCurrentActor->subState == 0) {
            if (gActivePlayerState->photoSubjectStatus == 1) {
                slotQueueAddValue(SLOT_BLUEPRINTS, gActivePlayerState->playerIndex, 1);
                sfxAllocateChannel(0x2E, 1.0f);
            } else if (gActivePlayerState->photoSubjectStatus == 2) {
                sfxPlayOnFreeSlot(0x98, 0x7FFF, 63.0f, 1.0f, 0, 0x80);
            }
            gCurrentActor->subState++;
        }
        if (gActivePlayerState->photoSubjectStatus != 0xFF && subState->timer != 0) {
            renderCallbacksRegister(&playerViewDrawPhotoResult, gCurrentActor, 3);
        }
    }
    mathAngleBetweenPoints3D(&pitch, &yaw, gPlayerSlots->camX, gPlayerSlots->camY, gPlayerSlots->camZ, gPlayerSlots->focusX, gPlayerSlots->focusY, gPlayerSlots->focusZ);
    t = PAN_MIN(30.0, frameElapsed) / 30.0;
    gCurrentActor->yaw = yaw;
    roll = pitch - (2048.0f + -2048.0f * t);
    gCurrentActor->roll = roll;
    guRotateF(mtx1, pitch / 4095.0 * 360.0, 1.0f, 0.0f, 0.0f);
    guRotateF(mtx2, yaw / 4095.0 * 360.0, 0.0f, 1.0f, 0.0f);
    guMtxCatF(mtx1, mtx2, mtx1);
    guTranslateF(mtx2, gPlayerSlots->camX, gPlayerSlots->camY, gPlayerSlots->camZ);
    guMtxCatF(mtx1, mtx2, mtx1);
    guMtxXFMF(mtx1, 0.0f, 0.0f, -30.0f * t, &gCurrentActor->x, &gCurrentActor->y, &gCurrentActor->z);
    if (subState->timer != 0) {
        subState->timer--;
    } else {
        gCurrentActor->flags &= ~0x8000;
        gCurrentActor->alpha -= 0xA;
        if (gCurrentActor->alpha <= 0) {
            fadedOut = 1;
        }
    }
    if (fadedOut || !(subState->player->stateFlags & 0x8000)) {
        if (subState->player->photoSubjectStatus == 1) {
            playerStateQueueCallback(PLAYER_CALLBACK_FAIRY_REWARD, NULL, 0);
        }
        sfxStopSlotSound(gCurrentActor, 0);
        subState->player->stateFlags &= ~0x8000;
        subState->player->photoSubjectStatus = 0xFF;
        if (gCurrentActor->actorType == 0xD9) {
            assetFreeBuffer(subState->texture, 0xF6, 0x45);
        } else {
            heapFreeDeferred(subState->texture);
        }
        subState->player->actor = NULL;
        actorDespawn(gCurrentActor);
    } else {
        guTranslateF(gCurrentActor->modelMtx, 0.0f, -70.0f, 0.0f);
        actorUpdateModelMatrix(gCurrentActor, 1);
        renderCallbacksRegister(&renderSetupSegmentsAndFog, gCurrentActor, 3);
    }
}


void actorPhotoUpdateEntry(void) {
    actorPhotoUpdate();
}

/* Empty stub: the 8 bytes after actorPhotoUpdateEntry (a bare `jr ra; nop`) are a second
   function that splat merged into actorPhotoUpdateEntry for lack of a symbol. */
void func_806998E8(void) {
}


void actorBridgeUpdate(void) {
    actorSagWaveUpdate(8, SAG_WAVE_BRIDGE);
}

void actorLongBridgeUpdate(void) {
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->drawDistance = 0x3E8;
    }
    actorSagWaveUpdate(0x1C, SAG_WAVE_LONG_BRIDGE);
}



typedef struct WaveState {
    /* 0x000 */ s16 collapseTimer;
    /* 0x002 */ u8 pad2[2];
    /* 0x004 */ f32 nodeY[28];
    /* 0x074 */ Actor *trackedActors[4];
    /* 0x084 */ f32 trackedPos[4];
    /* 0x094 */ u8 trackedCount;
    /* 0x095 */ u8 pad95[3];
    /* 0x098 */ f32 slotPos[4];
    /* 0x0A8 */ f32 slotAmp[4];
    /* 0x0B8 */ u8 slotPhase[4];
} WaveState;


void actorSagWaveUpdate(u8 numNodes, u8 waveType) {
    s32 pad[3];
    f32 wave;
    f32 posOffsets[28]; // numNodes is 8 or 28 (actorBridgeUpdate, actorLongBridgeUpdate)
    f32 nodeForces[26]; // too small for 28 nodes: [26]/[27] land on posOffsets[0]/[1], as in the target (bases sp+0xC0/sp+0x128)
    f32 waveForce;
    WaveState *state;
    s32 i;
    s32 j;
    u8 found;
    f32 dist;

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->sub4->boneOffsets = heapAlloc((numNodes + 1) * sizeof(BoneVector));
        for (i = 0; i < numNodes; i++) {
            gCurrentActor->sub4->boneOffsets[i].bone = i;
            if (i != numNodes - 1) {
                gCurrentActor->sub4->boneOffsets[i].lastBone = i + 1;
            } else {
                gCurrentActor->sub4->boneOffsets[i].lastBone = 0xFF;
            }
            gCurrentActor->sub4->boneOffsets[i].x = 0.0f;
            gCurrentActor->sub4->boneOffsets[i].z = 0.0f;
            gCurrentActor->sub4->boneOffsets[i].y = 0.0f;
        }
        gCurrentActor->sub4->boneOffsets[numNodes].bone = 0xFF;
        for (i = 0; i < numNodes; i++) {
            state->nodeY[i] = 0.0f;
        }
        state->collapseTimer = -1;
        state->trackedCount = 0;
        for (i = 0; i < 4; i++) {
            state->slotPhase[i] = 0;
        }
    }
    if (actorBridgeCheckCollapse() && state->collapseTimer == -1) {
        state->collapseTimer = 10;
    }
    if (state->collapseTimer > 0) {
        state->collapseTimer--;
    }
    if (state->collapseTimer == 0) {
        controllerAnimSetStateIfChanged(gCurrentActor, 0x403, 0, 1.0f);
        scriptSetActorRampTarget(gCurrentActor, 4.0f, 1.0f);
        state->collapseTimer = -2;
    }
    for (i = 0; i < numNodes; i++) {
        posOffsets[i] = 0.0f;
        nodeForces[i] = 0.0f;
    }
    for (i = 0; i < gActorGlobalState.riderCount; i++) {
        found = 0;
        j = 0;
        while (j < state->trackedCount && !found) {
            if (state->trackedActors[j] == gActorGlobalState.riderActors[i]) {
                found = 1;
            } else {
                j++;
            }
        }
        if (!found) {
            switch (waveType) {
            case SAG_WAVE_BRIDGE:
                actorAddNodeForceSlot(gActorGlobalState.riderPoints[i][2], waveType);
                break;
            case SAG_WAVE_LONG_BRIDGE:
                actorAddNodeForceSlot(gActorGlobalState.riderPoints[i][0], waveType);
                break;
            }
        }
    }
    for (i = 0; i < state->trackedCount; i++) {
        found = 0;
        j = 0;
        while (j < gActorGlobalState.riderCount && !found) {
            if (state->trackedActors[i] == gActorGlobalState.riderActors[j]) {
                found = 1;
            } else {
                j++;
            }
        }
        if (!found) {
            actorAddNodeForceSlot(state->trackedPos[i], waveType);
        }
    }
    memcpy(state->trackedActors, gActorGlobalState.riderActors, sizeof(state->trackedActors));
    state->trackedCount = gActorGlobalState.riderCount;
    for (i = 0; i < state->trackedCount; i++) {
        switch (waveType) {
        case SAG_WAVE_BRIDGE:
            state->trackedPos[i] = gActorGlobalState.riderPoints[i][2];
            break;
        case SAG_WAVE_LONG_BRIDGE: // z again, unlike the x point type 1 uses elsewhere: the target loads riderPoints[i][2] here too (0xebc)
            state->trackedPos[i] = gActorGlobalState.riderPoints[i][2];
            break;
        }
    }
    for (i = 0; i < gActorGlobalState.riderCount; i++) {
        switch (waveType) {
        case SAG_WAVE_BRIDGE:
            if (gActorGlobalState.riderPoints[i][2] / 843.0 > 0) {
                waveForce = gActorGlobalState.riderPoints[i][2] / 843.0;
            } else {
                waveForce = -(gActorGlobalState.riderPoints[i][2] / 843.0);
            }
            break;
        case SAG_WAVE_LONG_BRIDGE:
            if (gActorGlobalState.riderPoints[i][0] / 480.0 > 0) {
                waveForce = gActorGlobalState.riderPoints[i][0] / 480.0;
            } else {
                waveForce = -(gActorGlobalState.riderPoints[i][0] / 480.0);
            }
            break;
        }
        for (j = 0; j < numNodes; j++) {
            if (waveForce < j) {
                dist = j - waveForce;
            } else {
                dist = -(j - waveForce);
            }
            switch (waveType) {
            case SAG_WAVE_BRIDGE:
                dist = 3.0 - dist;
                if (dist < 0.0) {
                    dist = 0.0f;
                }
                posOffsets[j] -= 45.0f * dist;
                break;
            case SAG_WAVE_LONG_BRIDGE:
                dist = 7.0 - dist;
                if (dist < 0.0) {
                    dist = 0.0f;
                }
                posOffsets[j] -= 70.0f * dist;
                break;
            }
        }
    }
    for (i = 0; i < 4; i++) {
        if (state->slotPhase[i] != 0) {
            for (j = 0; j < numNodes; j++) {
                if (state->slotPos[i] < j) {
                    dist = j - state->slotPos[i];
                } else {
                    dist = -(j - state->slotPos[i]);
                }
                dist = 3.0 - dist;
                if (dist < 0.0) {
                    dist = 0.0f;
                }
                wave = sinApprox(state->slotPhase[i] * 0.5);
                nodeForces[j] += dist * state->slotAmp[i] * wave;
            }
            state->slotAmp[i] -= state->slotAmp[i] / 20.0;
            if (state->slotAmp[i] < 0.5) {
                state->slotPhase[i] = 0;
            } else {
                state->slotPhase[i]++;
            }
        }
    }
    for (i = 0; i < numNodes; i++) {
        if (state->nodeY[i] < posOffsets[i]) {
            switch (waveType) {
            case SAG_WAVE_BRIDGE:
                state->nodeY[i] += (posOffsets[i] - state->nodeY[i]) / 4.0;
                break;
            case SAG_WAVE_LONG_BRIDGE:
                state->nodeY[i] += (posOffsets[i] - state->nodeY[i]) / 15.0;
                break;
            }
            if (posOffsets[i] < state->nodeY[i]) {
                state->nodeY[i] = posOffsets[i];
            }
        }
        if (posOffsets[i] < state->nodeY[i]) {
            switch (waveType) {
            case SAG_WAVE_BRIDGE:
                state->nodeY[i] -= (state->nodeY[i] - posOffsets[i]) / 2.0;
                break;
            case SAG_WAVE_LONG_BRIDGE:
                state->nodeY[i] -= (state->nodeY[i] - posOffsets[i]) / 8.0;
                break;
            }
            if (state->nodeY[i] < posOffsets[i]) {
                state->nodeY[i] = posOffsets[i];
            }
        }
        gCurrentActor->sub4->boneOffsets[i].y = state->nodeY[i] + nodeForces[i];
    }
    gCurrentActor->sub4->boneOffsets[0].y = 0.0f;
    gCurrentActor->sub4->boneOffsets[numNodes - 1].y = 0.0f;
    actorUpdateModelMatrix(gCurrentActor, 0);
}

/* slotMode is u8: IDO homes the raw incoming a1 to its caller slot (sw a1,4(sp))
   even in this leaf function and re-narrows it with andi before use. */
void actorAddNodeForceSlot(f32 forceMagnitude, u8 slotMode) {
    WaveState *slots = gCurrentActor->customState;
    s16 i;
    s32 found;
    f64 pos;

    found = 0;
    i = 0;
    do {
        if (slots->slotPhase[i] == 0) {
            found = 1;
        } else {
            i++;
        }
    } while (i < 4 && found == 0);
    if (found != 0) {
        slots->slotPhase[i] = 1;
        switch (slotMode) {
        case SAG_WAVE_BRIDGE:
            slots->slotAmp[i] = 10.0f;
            pos = forceMagnitude / 843.0;
            if (pos > 0.0) {
                slots->slotPos[i] = pos;
            } else {
                slots->slotPos[i] = -pos;
            }
            break;
        case SAG_WAVE_LONG_BRIDGE:
            slots->slotAmp[i] = 12.0f;
            pos = forceMagnitude / 480.0;
            if (pos > 0.0) {
                slots->slotPos[i] = pos;
            } else {
                slots->slotPos[i] = -pos;
            }
            break;
        }
    }
}




s32 actorBridgeCheckCollapse(void) {
    s32 i;

    for (i = 0; i < gActorGlobalState.riderCount; i++) {
        switch (gActorGlobalState.riderActors[i]->actorType) {
        case ACTOR_PLAYER_DONKEY:
        case ACTOR_PLAYER_DIDDY:
            break;
        case ACTOR_PLAYER_CHUNKY: // FAKE: empty 6/7 group (li a3,6 / li t0,7 webs): labelopt drops its last beq, as1 the next, so the 2/3 beq-to-latch tests stay; t0 coloured -> lw t1,88(t9)
        case ACTOR_PLAYER_KRUSHA:
            break;
        }
    }
    if (gCurrentActor->actorType == ACTOR_BRIDGE) {
        return 0;
    }
    return 0;
}


typedef struct {
    f32 sag;
    u8 prevCount;
    u8 pad5[3];
    f32 bounceAmp;
    s32 bounceTimer;
} ProximityState;






void actorSagSingleUpdate(void) {
    ProximityState *state;
    f32 acc;
    f32 dist;
    f32 value;
    s32 i;

    acc = 0.0f;
    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->flags |= 0x400;
        gCurrentActor->sub4->boneOffsets = heapAlloc(2 * sizeof(BoneVector));
        gCurrentActor->sub4->boneOffsets->bone = 1;
        gCurrentActor->sub4->boneOffsets->lastBone = 0xFF;
        gCurrentActor->sub4->boneOffsets->x = 0.0f;
        gCurrentActor->sub4->boneOffsets->z = 0.0f;
        gCurrentActor->sub4->boneOffsets->y = 0.0f;
        gCurrentActor->sub4->boneOffsets[1].bone = 0xFF;
        gCurrentActor->drawDistance = 0x3E8;
        state->prevCount = 0;
        state->bounceTimer = 0;
        state->sag = 0.0f;
        state->bounceAmp = 0.0f;
    }
    for (i = 0; i < gActorGlobalState.riderCount; i++) {
        dist = sqrtf((gActorGlobalState.riderPoints[i][0] * gActorGlobalState.riderPoints[i][0]) + (gActorGlobalState.riderPoints[i][2] * gActorGlobalState.riderPoints[i][2]));
        if (dist > 1347.0f) {
            dist = 1347.0f;
        }
        dist = 1347.0f - dist;
        acc += dist;
        value = gActorGlobalState.riderActors[i]->speedXZ;
        value *= 0.1;
        if (state->bounceAmp < value) {
            state->bounceAmp = value;
        }
    }
    if (acc > 1347.0f) {
        acc = 1347.0f;
    }
    acc /= 10.0;
    if (state->sag < acc) {
        state->sag += (acc - state->sag) * 0.25;
        if (acc < state->sag) {
            state->sag = acc;
        }
    }
    if (acc < state->sag) {
        state->sag -= (f64)(state->sag - acc) * 0.5f;
        if (state->sag < acc) {
            state->sag = acc;
        }
    }
    state->bounceTimer++;
    if (state->bounceAmp == 0.0) {
        state->bounceTimer = 0;
    }
    if (state->prevCount != gActorGlobalState.riderCount) {
        state->bounceAmp = 12.0f;
    }
    state->bounceAmp -= state->bounceAmp / 40.0;
    if (state->bounceAmp < 0.5) {
        state->bounceAmp = 0.0f;
    }
    gCurrentActor->sub4->boneOffsets->y = 0.0 - (sinApprox(state->bounceTimer * 0.5) * state->bounceAmp + state->sag);
    state->prevCount = gActorGlobalState.riderCount;
    actorUpdateModelMatrix(gCurrentActor, 0);
}

typedef struct {
    s16 delay;
    u8 pad2[2];
    f32 brightness;
} SpotLightState;

typedef struct {
    f32 rampTarget;
    s32 red;
    s32 green;
    s32 blue;
    f32 fovAngleA;
    f32 fovAngleB;
} SpotLightConfig;

extern s32 gCurrentMap;

void actorSpotLightUpdate(void) {
    f32 targetPos[3];
    s32 pad[3];
    u16 red;
    u16 green;
    u16 blue;
    SpotLightState *lightState;

    lightState = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        controllerAnimSetStateIfChanged(gCurrentActor, 0x402, 0.0f, 1.0f);
        if (gCurrentMap == MAP_JUNGLE_JAPES_MINECART) {
            actorScriptStart(gCurrentActor, 0x297);
        }
        gCurrentActor->flags |= 0x400;
        lightState->delay = 0;
        lightState->brightness = 1.0f;
    }
    scriptSetActorRampTarget(gCurrentActor, ((SpotLightConfig *)gCurrentActor->spawnData)->rampTarget, 1.0f);
    if (gActorGlobalState.bossFightPhase == 4) {
        lightState->delay = sSpotLightRelightDelay;
        lightState->brightness = 0.0f;
    }
    if (lightState->delay == 0) {
        red = ((SpotLightConfig *)gCurrentActor->spawnData)->red;
        green = ((SpotLightConfig *)gCurrentActor->spawnData)->green;
        blue = ((SpotLightConfig *)gCurrentActor->spawnData)->blue;
        red *= (f64)lightState->brightness;
        green *= (f64)lightState->brightness;
        blue *= (f64)lightState->brightness;
        lightState->brightness += 0.05;
        if (lightState->brightness > 1.0) {
            lightState->brightness = 1.0f;
        }
        if (gCurrentActor->flags & 0x10) {
            if (((SpotLightConfig *)gCurrentActor->spawnData)->fovAngleA != 0.0 || ((SpotLightConfig *)gCurrentActor->spawnData)->fovAngleB != 0.0) {
                lightSetFovAngles(((SpotLightConfig *)gCurrentActor->spawnData)->fovAngleA, ((SpotLightConfig *)gCurrentActor->spawnData)->fovAngleB);
            }
            lightSetFlags(2);
            lightSetTargetId(gCurrentActor->chunkIndex);
            actorGetNodePos(gCurrentActor, 2, &targetPos[0], &targetPos[1], &targetPos[2]);
            lightAdd(gCurrentActor->x + 0.3, gCurrentActor->y, gCurrentActor->z, targetPos[0], targetPos[1], targetPos[2], 0.0f, LIGHT_SPOT, red, green, blue);
        }
    } else {
        lightState->delay--;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}


void actorSpotLightUpdateEntry(void) {
    actorSpotLightUpdate();
}

extern Actor *gPrimaryPlayerActor;
extern s16 gNumberedTargetLifetime;
extern EffectGridAsset gEffectSpriteStarBurst;
extern EffectGridAsset gEffectSpriteTargetRing;

void actorNumberedTargetUpdate(void) {
    s32 *spawnFrame = gCurrentActor->customState;
    Actor *parent;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->contactFlags &= 0xFFFE;
        gCurrentActor->collisionMode = 2;
        actorSetCollisionRadius(gCurrentActor, 60.0f);
        actorAppendModelNode(gCurrentActor, 0.0f, 0.0f, 0.0f, 60.0f, -1);
        actorAppendModelSubNode(gCurrentActor, 0.0f, 0.0f, 0.0f, -1);
        effectSetDuration(-1);
        effectSetDepth(1);
        effectSetCallback(effectScaleSpinUpdate);
        effectCreateAtActorBone(&gEffectSpriteTargetRing, 0.9f, gCurrentActor, 1, EFFECT_ANCHOR_ACTOR_BONE);
        *spawnFrame = gGameFrameCounter;
        gCurrentActor->flags |= 0x80000;
        collisionCheckActorFloor(gCurrentActor, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, &gCurrentActor->floorY);
    }
    actorUpdatePrevContactFlags(gCurrentActor);
    billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0x1E, 0x1E, 1, 0x4B, 0x78, 0, 1.0f);
    parent = gCurrentActor->parentActor;
    if (parent != NULL) {
        if (parent->state != 2 && parent->state != 0x26) {
            actorDespawn(gCurrentActor);
            return;
        }
        if (gCurrentActor->targetNumber == parent->targetNumber) {
            if ((gCurrentActor->x - gPrimaryPlayerActor->x) * (gCurrentActor->x - gPrimaryPlayerActor->x) + (gCurrentActor->z - gPrimaryPlayerActor->z) * (gCurrentActor->z - gPrimaryPlayerActor->z) > 900.0f) {
                gCurrentActor->parentActor->arrowAngle = mathAngleBetweenPointsDeg(gCurrentActor->x, gCurrentActor->z, gPrimaryPlayerActor->x, gPrimaryPlayerActor->z) - mathAngleBetweenPointsDeg(gPlayerSlots->focusX, gPlayerSlots->focusZ, gPlayerSlots->camX, gPlayerSlots->camZ);
            }
            lightAdd(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0.0f, 0.0f, 0.0f, 100.0f, LIGHT_POINT, 0xFF, 0xFF, 0);
        }
        if (gActorGlobalState.bossFightPhase == 9) {
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x1CE, 0xFF, 0x7F, 0x1E);
            effectCreateAtPosition(&gEffectSpriteStarBurst, 1.0f, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
            actorAppendCallback(gCurrentActor->parentActor, gCurrentActor, ACTOR_CB_NOTIFY, gCurrentActor->targetNumber, 0, 0);
            actorDespawn(gCurrentActor);
        }
        if (gCurrentMap != MAP_CRYSTAL_CAVES && gCurrentMap != MAP_HIDEOUT_HELM && *spawnFrame + gNumberedTargetLifetime < gGameFrameCounter) {
            actorAppendCallback(gCurrentActor->parentActor, gCurrentActor, ACTOR_CB_NOTIFY, 0xFF, 0, 0);
            actorDespawn(gCurrentActor);
        }
    } else {
        actorDespawn(gCurrentActor);
    }
}

extern EffectGridAsset gEffectSpriteSparklePurple, gEffectSpriteSparkleYellow, gEffectSpriteSparkleGreen;

void actorPlayerWarpEffectUpdate(void) {
    s16 *spinSpeed = gCurrentActor->customState;
    PlayerState *player = gPrimaryPlayerActor->customState;
    s32 i;
    f32 x;
    f32 y;
    f32 z;
    s32 j;
    void *sprite;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->collisionMode = 1;
        gCurrentActor->flags |= 0x400;
        actorScriptStart(gCurrentActor, 0x298);
        *spinSpeed = 0;
        sfxAllocateChannel(0x3B, 1.0f);
    } else {
        actorGetNodePos(gCurrentActor, 1, &x, &y, &z);
        player->warpEffectX = x;
        player->warpEffectY = y;
        player->warpEffectZ = z;
        if (gCurrentActor->subState < 4) {
            for (j = 2; j < 3; j++) {
                for (i = 0; i < 2; i++) {
                    effectSetCallback(effectSinkBySpeedUpdate);
                    effectSetDepth(1);
                    effectSetSpeed((randomNonNegative() >> 15) % 10000 % 120 + 0x50);
                    switch ((randomNonNegative() >> 15) % 10000 % 3) { // NUMERIC: random sparkle colour pick
                        case 0:
                            sprite = &gEffectSpriteSparklePurple;
                            break;
                        case 1:
                            sprite = &gEffectSpriteSparkleYellow;
                            break;
                        case 2:
                            sprite = &gEffectSpriteSparkleGreen;
                            break;
                    }
                    effectCreateAtActorBone(sprite, 0.6f, gCurrentActor, j, EFFECT_ANCHOR_NONE);
                }
            }
        }
        switch (gCurrentActor->subState) {
            case PLAYER_WARP_FX_SPIN_UP:
                *spinSpeed += 0x1E;
                break;
            case PLAYER_WARP_FX_ADVANCE_PLAYER:
                gPrimaryPlayerActor->subState++;
                gCurrentActor->subState++;
                break;
            case PLAYER_WARP_FX_SPIN_DOWN:
                *spinSpeed -= 0x2A;
                if (*spinSpeed < 0) {
                    *spinSpeed = 0;
                }
                break;
            case PLAYER_WARP_FX_START_FADE:
                *spinSpeed -= 0x2A;
                if (*spinSpeed < 0) {
                    *spinSpeed = 0;
                }
                gPrimaryPlayerActor->subState++;
                gCurrentActor->flags &= ~0x8000;
                gCurrentActor->alpha = 0xFF;
                gCurrentActor->subState++;
                break;
            case PLAYER_WARP_FX_FADE_OUT:
                *spinSpeed -= 0x2A;
                if (*spinSpeed < 0) {
                    *spinSpeed = 0;
                }
                gCurrentActor->alpha -= 0x28;
                if (gCurrentActor->alpha < 0x28) {
                    gPrimaryPlayerActor->subState++;
                    sfxStopChannel(0x3B, 0);
                    actorDespawn(gCurrentActor);
                }
                break;
        }
    }
    gCurrentActor->yaw += *spinSpeed;
    actorUpdateModelMatrix(gCurrentActor, 0);
}

extern s16 gScreenWidth;

s32 actorHasCallbackTargetThisFrame(void) {
    ActorCallbackNode *node = gCurrentActor->callbacks;

    while (node != NULL) {
        if (node->eventType == ACTOR_CB_COLLISION_HIT) {
            Actor *source;
            PlayerState *player;
            if (actorTableContains(node->source) != 0) {
                source = node->source;
                if (source->collisionFlags & 1) {
                    player = source->customState;
                    if (gGameFrameCounter - player->lastFrame < 2) {
                        return 1;
                    }
                }
            }
        }
        node = node->next;
    }
    return 0;
}


typedef struct CarryObjectState {
    /* 0x00 */ s32 throwFrame;
    /* 0x04 */ f32 homeX;
    /* 0x08 */ f32 homeY;
    /* 0x0C */ f32 homeZ;
    /* 0x10 */ f32 homeScale;
    /* 0x14 */ Actor *holder;
    /* 0x18 */ u8 pad18[4];
    /* 0x1C */ s32 settleTimer;
    /* 0x20 */ f32 holdYaw;
    /* 0x24 */ f32 spinYaw;
    /* 0x28 */ u8 respawns;
    /* 0x29 */ u8 pad29[1];
    /* 0x2A */ u16 spinSpeed;
} CarryObjectState;

typedef struct CarryObjectSpawnData {
    /* 0x00 */ s32 respawns;
    /* 0x04 */ s32 interactionMode;
    /* 0x08 */ s32 flagLockMode; // 1: interactionType 4 once flag 0xFD is set (actorSpawnEffectAndTick)
} CarryObjectSpawnData;

extern s16 gCarryMinFallSpeed;
extern f32 gCarryGravity;
extern EffectGridAsset gEffectSpriteExplosion;


void carryObjectUpdate(void) {
    CarryObjectState *state;
    f32 mtxA[4][4];
    f32 mtxB[4][4];
    s32 i;
    s32 timedOut;
    s32 particleIdx;
    f32 offsetX;
    f32 offsetY;
    f32 offsetZ;

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->arcSpeedCap = 9999;
        gCurrentActor->floorY = 99999.0f;
        actorUpdateFloorContactAndTilt(gCurrentActor, 0);
        if (actorHasActiveMovementFlags(gCurrentActor) != 0) {
            gCurrentActor->collisionMode = 2;
            gCurrentActor->flags2 |= 1;
            gCurrentActor->state = CARRY_OBJECT_DROPPED;
            gCurrentActor->subState = CARRY_DROP_THUD_DONE;
            state->settleTimer = 0x1E;
        }
        state->respawns = ((CarryObjectSpawnData *)gCurrentActor->spawnData)->respawns;
        if (state->respawns != 0) {
            state->homeX = gCurrentActor->x;
            state->homeY = gCurrentActor->y;
            state->homeZ = gCurrentActor->z;
            state->homeScale = gCurrentActor->sub4->scaleX / 0.15;
        }
        if (((CarryObjectSpawnData *)gCurrentActor->spawnData)->interactionMode == 1) {
            gCurrentActor->interactionType = 2;
        } else {
            gCurrentActor->interactionType = 1;
        }
        switch (gCurrentActor->actorType) {
        case ACTOR_CHUNKY_CANNONBALL:
            if (flagGet(0x9A, 0) != 0) {
                actorHideAndDisable(gCurrentActor);
            }
            break;
        case ACTOR_CHUNKY_ROCK:
            if (gCurrentMap == 0xC3) {
                if (flagGet(0x267, 0) != 0) {
                    actorHideAndDisable(gCurrentActor);
                }
            }
            if (gCurrentMap == MAP_ANGRY_AZTEC) {
                gCurrentActor->renderFlags |= 0x400;
            }
            break;
        }
        switch (gCurrentActor->actorType) {
        case ACTOR_URN_TYPE_1:
        case ACTOR_URN_TYPE_2:
        case ACTOR_URN_TYPE_3:
        case ACTOR_URN_TYPE_4:
            gCurrentActor->renderFlags |= 0x420;
            break;
        }
    }
    if (gActorGlobalState.pickupReceived != 0) {
        state->holder = gActorGlobalState.holderActor;
        gCurrentActor->state = CARRY_OBJECT_HELD;
        actorCallbackMaskDisable(gCurrentActor, 0x8000);
        actorCollisionEventsCancel(state->holder, COLLISION_EVT_MOVE_TARGET);
        gCurrentActor->collisionMode = 0x2C;
    }
    if (gActorGlobalState.releaseReceived != 0) {
        gCurrentActor->state = CARRY_OBJECT_DROPPED;
        gCurrentActor->subState = CARRY_DROP_THUD_PENDING;
        state->settleTimer = 0x1E;
        gCurrentActor->collisionMode = 0x3C;
        actorCallbackMaskEnable(gCurrentActor, 0x8000);
        if (gCurrentMap == MAP_JUNGLE_JAPES && actorListFindIdByActor(gCurrentActor) == 0x17) {
            actorListSetPosByActor(gCurrentActor, gCurrentActor->x, gCurrentActor->floorY, gCurrentActor->z);
        }
    }
    if (gCurrentMap == MAP_DK_ISLES && gCurrentActor->actorType == ACTOR_CHUNKY_ROCK &&
        (gCurrentActor->state == CARRY_OBJECT_RESTING || gCurrentActor->state == CARRY_OBJECT_DROPPED)) {
        if (gCurrentActor->x >= 3242.0 && gCurrentActor->z >= 252.0 &&
            gCurrentActor->x <= 3842.0 && gCurrentActor->z <= 852.0) {
            gCurrentActor->state = CARRY_OBJECT_BREAK;
        }
    }
    if (gActorGlobalState.damaged != 0 || gActorGlobalState.bossFightPhase == 9) {
        gCurrentActor->state = CARRY_OBJECT_BREAK;
        actorReleaseFromPlayerHold(gCurrentActor);
    }
    if (gActorGlobalState.launchReceived != 0) {
        gCurrentActor->state = CARRY_OBJECT_THROWN;
        gCurrentActor->collisionMode = 0x3C;
        actorCallbackMaskEnable(gCurrentActor, 0x8000);
        gCurrentActor->yaw = gActorGlobalState.launchYaw;
        gCurrentActor->moveYaw = gActorGlobalState.launchYaw;
        gCurrentActor->speedY = gActorGlobalState.launchSpeedY;
        gCurrentActor->speedXZ = gActorGlobalState.launchSpeedXZ;
        actorCollisionEventsCancel(state->holder, COLLISION_EVT_MOVE_TARGET);
        if (gCurrentActor->actorType == ACTOR_CHUNKY_CANNONBALL && gCurrentMap == MAP_GLOOMY_GALLEON) {
            gCurrentActor->flags |= 0x200000;
            state->throwFrame = gGameFrameCounter;
        }
    }
    if (gCurrentActor->actorType == ACTOR_FLOUR_BARREL) {
        if (actorHasActiveMovementFlags(gCurrentActor) != 0) {
            gCurrentActor->flags |= 0x400;
        } else {
            gCurrentActor->flags &= ~0x400;
        }
    }
    actorUpdatePrevContactFlags(gCurrentActor);
    switch (gCurrentActor->actorType) {
    case ACTOR_URN_TYPE_1:
    case ACTOR_URN_TYPE_2:
    case ACTOR_URN_TYPE_3:
    case ACTOR_URN_TYPE_4:
        for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
            if (gActorGlobalState.volumeTriggerQueueOp[i] == 1) {
                state->spinSpeed = 0;
                gCurrentActor->state = CARRY_OBJECT_SPIN;
            }
        }
        break;
    }
    switch (gCurrentActor->state) {
    case CARRY_OBJECT_RESTING:
        gCurrentActor->collisionMode = 2;
        gCurrentActor->renderFlags |= 8;
        gCurrentActor->flags |= 0x80000000;
        gCurrentActor->flags2 |= 1;
        if (actorHasCallbackTargetThisFrame() != 0) {
            gCurrentActor->state = CARRY_OBJECT_BREAK;
        }
        break;
    case CARRY_OBJECT_HELD:
        gCurrentActor->flags2 &= ~1;
        gCurrentActor->renderFlags &= ~8;
        gCurrentActor->flags &= ~0x80000000;
        state->holdYaw = (state->holder->yaw / 4095.0) * 360.0;
        break;
    case CARRY_OBJECT_DROPPED:
        gCurrentActor->renderFlags &= ~8;
        gCurrentActor->flags &= ~0x80000000;
        if (state->settleTimer != 0) {
            state->settleTimer--;
        }
        if (state->settleTimer == 0 && (gCurrentActor->contactFlags & 1)) {
            gCurrentActor->state = CARRY_OBJECT_RESTING;
        } else if (actorHasActiveMovementFlags(gCurrentActor) != 0) {
            state->settleTimer = 0x1E;
        }
        if ((gCurrentActor->contactFlags & 1) && gCurrentActor->subState == CARRY_DROP_THUD_PENDING) {
            if (gCurrentActor->actorType == ACTOR_FLOUR_BARREL) {
                sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x8B, 0x64, 0x7F, 0x14);
                sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x97, 0x64, 0x7F, 0x14);
            } else {
                sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x97, 0xFF, 0x7F, 0x14);
            }
            gCurrentActor->subState++;
        }
        gCurrentActor->speedY = -200.0f;
        gCurrentActor->speedXZ = 0.0f;
        gCurrentActor->flags2 |= 1;
        if (actorHasCallbackTargetThisFrame() != 0) {
            gCurrentActor->state = CARRY_OBJECT_BREAK;
        }
        break;
    case CARRY_OBJECT_THROWN:
        gCurrentActor->speedY += gCarryGravity;
        if (gCurrentActor->speedY < gCarryMinFallSpeed) {
            gCurrentActor->speedY = gCarryMinFallSpeed;
        }
        timedOut = 0;
        state->spinYaw -= 10.0f;
        if (gCurrentActor->actorType == ACTOR_CHUNKY_CANNONBALL && gCurrentMap == MAP_GLOOMY_GALLEON &&
            gGameFrameCounter - state->throwFrame >= 0x5B) {
            timedOut = 1;
        }
        if (timedOut != 0 || (gCurrentActor->hasArcBounds != 0 && actorAngleInArc(gCurrentActor, gCurrentActor->yaw) == 0)) {
            gCurrentActor->state = CARRY_OBJECT_BREAK;
        }
        gCurrentActor->flags2 &= ~1;
        gCurrentActor->renderFlags &= ~8;
        gCurrentActor->flags &= ~0x80000000;
        break;
    case CARRY_OBJECT_BREAK:
        if (gCurrentActor->actorType == ACTOR_CHUNKY_ROCK && state->respawns == 0) {
            switch (actorListFindIdByActor(gCurrentActor)) { // NUMERIC: map placement id of the broken rock (actorListFindIdByActor) picks its reward
            case 0x17:
                if (flagGet(0x19, 0) == 0) {
                    actorSpawnNodeEntryScaled(0x2D, gCurrentActor->x, gCurrentActor->y + 10.0f,
                                  gCurrentActor->z, 0, 2, 0x19, 0);
                    sfxAllocateChannel(0x14, 1.0f);
                }
                break;
            case 6:
                if (flagGet(0x1D, 0) == 0) {
                    actorSpawnNodeEntryScaled(0x6E, gCurrentActor->x, gCurrentActor->y + 10.0f,
                                  gCurrentActor->z, 0, 2, 0x1D, 0);
                }
                break;
            }
        }
        sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x162, 0xFF, 0x7F, 0x1E);
        if (state->respawns == 0) {
            actorDespawn(gCurrentActor);
        }
        if (gActorGlobalState.notifyReceived == 0) {
            EffectGridAsset *debrisSprites[2] = { &gEffectSpriteDebrisGreen, &gEffectSpriteDebrisGrey };

            for (particleIdx = 0; particleIdx < 8; particleIdx++) {
                offsetX = ((randomNonNegative() >> 15) % 8191) / 200.0 - 20.0;
                offsetY = ((randomNonNegative() >> 15) % 8191) / 200.0 - 20.0;
                offsetZ = ((randomNonNegative() >> 15) % 8191) / 200.0 - 20.0;
                effectSetStartDelay(particleIdx * 2);
                effectSetDepth(1);
                if (particleIdx == 0) {
                    effectSetSpeed(0x100FA);
                    effectSetCallback(effectLightPulseOscillate);
                } else {
                    effectSetCallback(effectSinkBySpeedUpdate);
                    effectSetSpeed(-150 - ((randomNonNegative() >> 15) % 50));
                }
                effectCreateAtPosition(&gEffectSpriteExplosion, 1.6f, gCurrentActor->x + offsetX,
                              gCurrentActor->y + offsetY, gCurrentActor->z + offsetZ);
                if (gCurrentActor->actorType == ACTOR_CHUNKY_ROCK) {
                    offsetX = (2.0f * randomFloat()) - 1.0f;
                    offsetY = (2.0f * randomFloat()) - 1.0f;
                    offsetZ = (2.0f * randomFloat()) - 1.0f;
                    offsetX *= 30.0f;
                    offsetY *= 30.0f;
                    offsetZ *= 30.0f;
                    offsetY += 30.0f;
                    effectSetDepth(1);
                    effectSetDuration(0x3C);
                    effectSetCallback(effectTumbleBounceUpdate);
                    effectSetFrameDelay(2);
                    effectSetSpeed(2);
                    effectCreateAtPosition(debrisSprites[(randomNonNegative() >> 15) % 2],
                                  randomFloat() * 0.5 + 0.2,
                                  gCurrentActor->x + offsetX, gCurrentActor->y + offsetY,
                                  gCurrentActor->z + offsetZ);
                }
            }
            camStartShake(((PlayerState *)gPrimaryPlayerActor->customState)->camActor, 0x14, 0xF);
        }
        if (state->respawns != 0) {
            gCurrentActor->state = CARRY_OBJECT_AWAIT_RESPAWN;
            gCurrentActor->callbackMask = 0;
            gCurrentActor->collisionMode = 1;
            gCurrentActor->flags &= ~4;
        }
        break;
    case CARRY_OBJECT_SPIN:
        gCurrentActor->renderFlags &= ~8;
        gCurrentActor->flags &= ~0x80000000;
        gCurrentActor->flags2 &= ~1;
        state->spinSpeed += 2;
        if (state->spinSpeed > 250) {
            state->spinSpeed = 250;
        }
        if (gCurrentActor->soundSlots[0] == -1) {
            sfxPlayActorSound(gCurrentActor, 0x11A, 0x64, 1, 0, 0x64, 1.0f, 0);
        } else {
            sfxSetVolumeAndPan(gCurrentActor->soundSlots[0],
                               state->spinSpeed / 400.0 + 0.5, 2.0f);
        }
        lightAdd(gCurrentActor->x, gCurrentActor->y + 30.0f, gCurrentActor->z,
                 0, 0.0f, 0.0, (state->spinSpeed / 250.0) * 100.0, LIGHT_POINT, 0xFF, 0xFF, 0);
        gCurrentActor->yaw += state->spinSpeed;
        gCurrentActor->y = gCurrentActor->floorY;
        break;
    case CARRY_OBJECT_AWAIT_RESPAWN:
        if ((gPrimaryPlayerActor->z - state->homeZ) * (gPrimaryPlayerActor->z - state->homeZ) +
            ((gPrimaryPlayerActor->x - state->homeX) * (gPrimaryPlayerActor->x - state->homeX) +
             (gPrimaryPlayerActor->y - state->homeY) * (gPrimaryPlayerActor->y - state->homeY)) > 2500.0f) {
            s32 pad[6];
            s32 spawnArgs[2];

            spawnArgs[0] = state->respawns;
            if (gCurrentActor->interactionType == 2) {
                spawnArgs[1] = 1;
            } else {
                spawnArgs[1] = 0;
            }
            actorListSpawnNodeEntry(gCurrentActor->actorType, state->homeX, state->homeY,
                                    state->homeZ, 0, state->homeScale, NULL, spawnArgs);
            actorDespawn(gCurrentActor);
        }
        break;
    case CARRY_OBJECT_HIDDEN:
        break;
    }
    if (gCurrentActor->state == CARRY_OBJECT_DROPPED || gCurrentActor->state == CARRY_OBJECT_THROWN) {
        gCurrentActor->moveYaw = gCurrentActor->yaw;
        actorApplyVelocity(gCurrentActor);
        actorUpdateFloorContactAndTilt(gCurrentActor, 0);
        if (gCurrentActor->state == CARRY_OBJECT_THROWN && (gCurrentActor->contactFlags & 1) && !(gCurrentActor->prevContactFlags & 1)) {
            gCurrentActor->state = CARRY_OBJECT_BREAK;
        }
        if (gCurrentActor->state == CARRY_OBJECT_DROPPED && (gCurrentActor->contactFlags & 4)) {
            gCurrentActor->state = CARRY_OBJECT_BREAK;
        }
        gCurrentActor->floorSlopeYaw = 0x3FF;
        gCurrentActor->floorSlopePitch = 0x3FF;
    } else {
        gCurrentActor->attachMode = 0;
        gCurrentActor->contactFlags &= ~0x408;
    }
    switch (gCurrentMap) {
    case MAP_ANGRY_AZTEC:
    case 0x71:
    case MAP_CRYSTAL_CAVES_LOBBY:
        if (gCurrentActor->actorType == ACTOR_CHUNKY_ROCK) {
            if (gCurrentActor->attachMode == 1) {
                gCurrentActor->flags |= 0x200000;
            } else {
                gCurrentActor->flags &= ~0x200000;
            }
        }
        break;
    }
    if (gCurrentActor->state != CARRY_OBJECT_HIDDEN) {
        billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0x14, 0x14, 1, 0x64, 0x78, 0, 1.0f);
    }
    guScaleF(mtxA, gCurrentActor->sub4->scaleX, gCurrentActor->sub4->scaleY, gCurrentActor->sub4->scaleZ);
    guRotateF(mtxB, state->spinYaw, 0.0, 1.0f, 0.0);
    guMtxCatF(mtxA, mtxB, mtxA);
    guRotateF(mtxB, (gCurrentActor->yaw / 4095.0) * 360.0, 0.0, 1.0f, 0.0);
    guMtxCatF(mtxA, mtxB, mtxA);
    guRotateF(mtxB, 0.0 - gActorGlobalState.heldAlignPitch, 1.0f, 0.0, 0.0);
    guMtxCatF(mtxA, mtxB, mtxA);
    guRotateF(mtxB, (state->holdYaw + 90.0f) - gActorGlobalState.heldAlignYaw, 0.0, 1.0f, 0.0);
    guMtxCatF(mtxA, mtxB, mtxA);
    if (gCurrentActor->state == CARRY_OBJECT_THROWN) {
        if (gCurrentActor->floorSlopePitch < 1000) {
            guRotateF(mtxB, -((gCurrentActor->floorSlopeYaw / 4095.0) * 360.0),
                      0.0, 1.0f, 0.0);
            guMtxCatF(mtxA, mtxB, mtxA);
        }
        guRotateF(mtxB, 90.0 - (gCurrentActor->floorSlopePitch / 4095.0) * 360.0, 1.0f, 0.0, 0.0);
        guMtxCatF(mtxA, mtxB, mtxA);
        if (gCurrentActor->floorSlopePitch < 1000) {
            guRotateF(mtxB, (gCurrentActor->floorSlopeYaw / 4095.0) * 360.0,
                      0.0, 1.0f, 0.0);
            guMtxCatF(mtxA, mtxB, mtxA);
        }
    }
    guTranslateF(mtxB, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
    guMtxCatF(mtxA, mtxB, gCurrentActor->modelMtx);
}

void carryObjectUpdateScaled(void) {
    f32 frac;
    f32 dx;
    f32 dz;
    f32 dy;
    f32 distSqXY;
    u32 margin;

    if (!(gCurrentActor->flags & 0x10)) {
        frac = gCurrentActor->sub4->scaleX / 0.15;
        frac = frac - 1.0;
        if (frac < 0.0) {
            frac = 0.0f;
        }
        margin = 80.0f * frac;
        gCurrentActor->cullMarginX = margin;
        gCurrentActor->cullMarginY = margin;
        gCurrentActor->drawDistance = 0x2BC;
    }
    dz = gCurrentActor->z - gPlayerSlots->camZ;
    dx = gCurrentActor->x - gPlayerSlots->camX;
    dy = gCurrentActor->y - gPlayerSlots->camY;
    distSqXY = dx * dx + dy * dy;
    if (dz * dz + distSqXY < 18000.0) {
        gCurrentActor->flags |= 0x400;
    } else {
        gCurrentActor->flags &= ~0x400;
    }
    carryObjectUpdate();
}

void actorSpawnEffectAndTick(void) {
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->cullMarginX = 0x3C;
        gCurrentActor->cullMarginY = 0x3C;
        actorListSpawnNodeEntryDefault(0x83, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z,
                      0, 1.0f, gCurrentActor);
    }
    carryObjectUpdate();
    if (!(gCurrentActor->flags & 0x10)) {
        if (((CarryObjectSpawnData *)gCurrentActor->spawnData)->flagLockMode == 1) {
            if (flagGet(0xFD, 0) != 0) {
                gCurrentActor->interactionType = 4;
            }
        }
    }
}

void carryObjectUpdateWithDrawDistance(void) {
    Actor *actor = gCurrentActor;

    if (!(actor->flags & 0x10)) {
        actor->drawDistance = 0x2BC;
    }
    carryObjectUpdate();
}

void actorUrnType1Update(void) {
    carryObjectUpdateWithDrawDistance();
}

void actorUrnType2Update(void) {
    carryObjectUpdateWithDrawDistance();
}

void actorUrnType3Update(void) {
    carryObjectUpdateWithDrawDistance();
}

void actorUrnType4Update(void) {
    carryObjectUpdateWithDrawDistance();
}

void actorChunkyCannonballUpdate(void) {
    carryObjectUpdate();
}

typedef struct TextMarkerState {
    /* 0x0 */ u8 *text;
    /* 0x4 */ u16 startDelay;  // frames before the fade-in starts
    /* 0x6 */ u16 holdTime;    // frames shown at full alpha
    /* 0x8 */ u8 fadeInStep;   // alpha added per frame
    /* 0x9 */ u8 fadeOutStep;  // alpha removed per frame
    /* 0xA */ u8 resourceId;   // gfxResourceCreate handle (fontStyle & 0x80)
} TextMarkerState;

extern Actor *gSpawnedActor;

void textSpawnMarker(u8 fontStyle, s16 x, s16 y, u8 *textStr, u16 startDelay, u16 holdTime, u8 fadeInStep, u8 fadeOutStep) {
    s32 len;
    TextMarkerState *marker;

    if (actorSpawn(0xE8, 0) != 0) {
        marker = gSpawnedActor->customState;
        if (fontStyle & 0x80) {
            marker->resourceId = gfxResourceCreate(fontStyle & 0xFF7F, textStr, TEXT_ANIM_WAVE, 160.0f, y, 0.0f);
            gSpawnedActor->moveYaw = 1;
            gSpawnedActor->y = y;
            return;
        }
        if (x == 0) {
            gSpawnedActor->x = (gScreenWidth - textGetStringWidth(fontStyle, textStr)) * 2;
        } else {
            gSpawnedActor->x = x * 4;
        }
        gSpawnedActor->y = y * 4;
        gSpawnedActor->z = fontStyle;
        gSpawnedActor->tintR = 0xFF;
        gSpawnedActor->tintG = 0xFF;
        gSpawnedActor->tintB = 0xFF;
        len = strlen(textStr) + 1;
        marker->text = heapAlloc(len);
        _strcpy(marker->text, textStr);
        marker->startDelay = startDelay;
        marker->holdTime = holdTime;
        marker->fadeInStep = fadeInStep;
        marker->fadeOutStep = fadeOutStep;
    }
}

extern u8 gPlayerCount;

void textSpawnMarkerChecked(u8 fontStyle, s16 x, s16 y, u8 *textStr, u16 startDelay, u16 holdTime, u8 fadeInStep, u8 fadeOutStep) {
    if (gPlayerCount < 2) {
        if (menuIsTransitionType5() == 0) {
            if (menuIsTransitionType3Or4() == 0) {
                if (menuIsTransitionType6() != 0 || menuIsTransitionTypeB() != 0) {
                    textSpawnMarker(fontStyle, x, y, textStr, startDelay, holdTime, fadeInStep, fadeOutStep);
                }
            }
        }
    }
}

Gfx *renderAppendScaledMatrix(Gfx *glistp, Actor *actor, s16 xOffset, f32 scale) {
    Mtx *mtx;
    f32 mtxA[4][4];
    f32 mtxB[4][4];

    mtx = heapAlloc(sizeof(Mtx));
    heapFreeDeferred(mtx);
    guScaleF(mtxA, scale, scale, 1.0f);
    guTranslateF(mtxB, actor->x + 2.0 * xOffset, actor->y, 0.0f);
    guMtxCatF(mtxA, mtxB, mtxA);
    guMtxF2L(mtxA, mtx);
    gSPMatrix(glistp++, mtx, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    return glistp;
}

extern Gfx D_1000118;

extern void *gPuffSprites[];

Gfx *textMarkerRenderString(Gfx *gfx, Actor *actor) {
    TextMarkerState *marker;
    s16 x;
    s16 y;
    u8 flags;
    u8 font;
    s16 width;

    marker = actor->customState;
    flags = 3;
    font = actor->z;
    gSPDisplayList(gfx++, &D_1000118);
    gDPSetCombineMode(gfx++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);

    switch (actor->subState) {
        case TEXT_MARKER_FADE_OUT:
            vtxGradientSetPosition(actor->fadeValue * 3 + 0x4000);
            break;
        case TEXT_MARKER_FADE_IN:
            if (actor->z == 1.0f) {
                s16 confettiX;

                confettiX = ((actor->fadeValue * 0.0078125 > 1.0 ? 1.0 : actor->fadeValue * 0.0078125) * 0.9) * textGetStringWidth(actor->z, marker->text) + actor->x * 0.25;
                effectSetDepth(1);
                effectSetCallback(effectConfettiPhysicsUpdate);
                effectSetSpeed(0xA);
                effectSetScreenSpace();
                effectCreateAtPosition(gPuffSprites[((randomNonNegative() >> 0xF) % 1000) % 3], 1.0f, confettiX, actor->y * 0.25 + 12.0, -5.0f);
            }
            // fall through: case 0 also sets the default gradient
        default:
            vtxGradientSetPosition(actor->fadeValue * 3);
            break;
    }

    x = actor->x;
    y = actor->y;
    switch (font) {
        case TEXT_FONT_LABEL:
            width = textGetStringWidth(actor->z, marker->text);
            flags |= 0x10;
            gfx = renderAppendScaledMatrix(gfx, actor, width, 0.8f);
            flags &= ~1;
            x = -(width * 2);
            y = 0;
            break;
        case TEXT_FONT_DIALOGUE:
            flags |= 0x20;
            gDPSetCycleType(gfx++, G_CYC_2CYCLE);
            gDPSetRenderMode(gfx++, G_RM_PASS, G_RM_XLU_SURF2);
            break;
        case 0:
            font = TEXT_FONT_DIALOGUE;
            width = textGetStringWidth(TEXT_FONT_DIALOGUE, marker->text);
            actor->x = (gScreenWidth - width) * 2;
            gfx = renderAppendScaledMatrix(gfx, actor, width, 0.8f);
            flags = 0;
            x = -(width * 2);
            y = 0;
            break;
        case 10:
            font = TEXT_FONT_DIALOGUE;
            gfx = renderAppendScaledMatrix(gfx, actor, 0, 0.8f);
            flags = 0;
            x = 0;
            y = 0;
            break;
    }

    gDPSetPrimColor(gfx++, 0, 0, actor->tintR, actor->tintG, actor->tintB, actor->fadeValue);
    return textDrawStringVtx(gfx, font, x, y, marker->text, flags);
}

Gfx *textMarkerRender(Gfx *gfx, Actor *actor) {
    TextMarkerState *marker;

    marker = actor->customState;
    gSPDisplayList(gfx++, &D_1000118);
    gDPPipeSync(gfx++);
    gDPSetPrimColor(gfx++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
    gDPSetCombineMode(gfx++, G_CC_MODULATEIDECALA_PRIM, G_CC_MODULATEIDECALA_PRIM);
    gSPMatrix(gfx++, &D_2000180, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    if (actor->yawSpeed++ < 100) {
        gfx = textDrawAnimated(gfx, marker->resourceId, TEXT_ANIM_WAVE, 160.0f, actor->y, 0.0f, 1.0f);
    } else {
        gfx = textDrawAnimated(gfx, marker->resourceId, TEXT_ANIM_ARC, 160.0f, actor->y, 0.0f, 1.0f);
    }
    return gfx;
}


void textMarkerUpdate(void) {
    TextMarkerState *marker;

    marker = gCurrentActor->customState;
    if (gCurrentActor->moveYaw != 0) {
        renderCallbacksRegister(textMarkerRender, gCurrentActor, 3);
        return;
    }
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->yawSpeed = marker->startDelay;
    }
    switch (gCurrentActor->state) {
    case TEXT_MARKER_DELAY:
        if (gCurrentActor->yawSpeed != 0) {
            gCurrentActor->yawSpeed--;
        } else {
            gCurrentActor->state = TEXT_MARKER_SHOW;
        }
        break;
    case TEXT_MARKER_SHOW:
        if (gCurrentActor->subState != TEXT_MARKER_FADE_DONE) {
            renderCallbacksRegister(textMarkerRenderString, gCurrentActor, 3);
        }
        switch (gCurrentActor->subState) {
        case TEXT_MARKER_FADE_IN:
            if (gCurrentActor->fadeValue <= 0xFF - marker->fadeInStep) {
                gCurrentActor->fadeValue += marker->fadeInStep;
            } else {
                gCurrentActor->fadeValue = 0xFF;
                gCurrentActor->subState++;
                gCurrentActor->yawSpeed = marker->holdTime;
            }
            break;
        case TEXT_MARKER_FADE_HOLD:
            if (gCurrentActor->yawSpeed != 0) {
                gCurrentActor->yawSpeed--;
            } else {
                gCurrentActor->subState++;
            }
            break;
        case TEXT_MARKER_FADE_OUT:
            if (gCurrentActor->fadeValue >= marker->fadeOutStep) {
                gCurrentActor->fadeValue -= marker->fadeOutStep;
            } else {
                gCurrentActor->subState++;
                gCurrentActor->fadeValue = 0;
            }
            break;
        case TEXT_MARKER_FADE_DONE:
            heapFree(marker->text);
            actorDespawn(gCurrentActor);
            break;
        }
        break;
    }
}

/* Row-major copy: the target keeps the row offset (i * rowWidth) * 4 as the loop
   invariant and adds src + j * 4 inside, so src is written before the offset. */
void textCopyGlyphBlock(s32 *dst, s32 *src, u8 rowWidth) {
    s16 i;
    s16 j;

    for (i = 0; i < 0x20; i++) {
        for (j = 0; j < rowWidth; j++) {
            *dst++ = src[j + i * rowWidth];
        }
    }
}


void *textBuildDigitNode(u8 baseFont, void *nodeBuffer, u8 nodeSlot, u8 digit, u8 glyphWidth) {
    void *glyphSheet;

    glyphSheet = textFontLoadSheet(baseFont + digit);
    if (nodeBuffer != NULL) {
        heapFreeDeferred(nodeBuffer);
    }
    nodeBuffer = heapAlloc(glyphWidth << 7);
    textCopyGlyphBlock(nodeBuffer, glyphSheet, glyphWidth);
    animSetLoopLimit(gCurrentActor, nodeSlot, -1);
    animSetSpeed(gCurrentActor, nodeSlot, 0.0f);
    animSetNodeItem(gCurrentActor, nodeSlot, 0, (s32)nodeBuffer);
    return nodeBuffer;
}

extern u8 gCurrentWorldId;
extern u16 gLevelCollectibleCounts[];
extern u16 gWorldBananaDeliveryGoals[];

void textUpdateThreeDigitCounter(void) {
    s32 pad[3];
    void **digits;
    s32 world;
    u16 count;

    digits = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10) || (gActivePlayerState->stateFlags & 0x20000)) {
        world = mapGetHubWorldIndex(gCurrentWorldId, 0);
        if (world >= 8) {
            world = 0;
        }
        count = gLevelCollectibleCounts[world];
        digits[0] = textBuildDigitNode(0x21, digits[0], 0, count / 100, 0x20);
        digits[1] = textBuildDigitNode(0x21, digits[1], 1, count % 100 / 10, 0x20);
        digits[2] = textBuildDigitNode(0x21, digits[2], 2, count % 10, 0x20);
        gCurrentActor->tintR = 0xFF;
        gCurrentActor->tintG = 0xFF;
        gCurrentActor->tintB = 0xFF;
        gCurrentActor->flags |= 0x800000;
        gActivePlayerState->stateFlags &= ~0x20000;
        if (count >= gWorldBananaDeliveryGoals[world]) {
            gCurrentActor->flags &= ~0x8000;
            gCurrentActor->alpha = 0;
            gCurrentActor->collisionMode = 1;
            csModelStateSetFirstByte(8, 2);
            csModelStateSetFirstByte(9, 10);
            csModelStateSetFirstByte(10, 10);
            csModelStateSetFirstByte(11, 10);
            csModelStateSetFirstByte(13, 10);
            csModelStateSetFirstByte(12, 10);
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void textUpdateTwoDigitCounter(void) {
    void **digits;

    digits = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        digits[0] = textBuildDigitNode(0x14, digits[0], 0, gCurrentActor->counterValue / 10, 0x10);
        digits[1] = textBuildDigitNode(0x14, digits[1], 1, gCurrentActor->counterValue % 10, 0x10);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void actorUpdateModelMatrixOnly(void) {
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void actorPlaySoundAndFinish(void) {
    if (!(gCurrentActor->flags & 0x10)) {
        actorScriptStart(gCurrentActor, 0x299);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}


extern s8 gCsHintIndex;
extern s8 gCsHintFinished;

void actorHintTextUpdate(void) {
    s16 textIndex;

    if (!(gCurrentActor->flags & 0x10)) {
        controllerAnimSetStateIfChanged(gCurrentActor, 0x5ED, 0.0f, 0.0f);
    }
    gCurrentActor->eyeHeight = 0x14;
    if (gCurrentActor->state < 0x1E) {
        gCurrentActor->state++;
    }
    if (gCurrentActor->state == 0x1E) {
        textIndex = 0;
        gCurrentActor->state = 0x64;
        resQueueSetValue(1);
        if (flagGet(0x178, 0) == 0) {
            flagSet(0x178, 1, 0);
        } else {
            textIndex = frameTimingGetMapIndex() * 5 + gCsHintIndex + 1;
        }
        resQueueAttachActor(gCurrentActor, 0x29, textIndex);
    }
    if (gCsHintFinished != 0) {
        actorDespawn(gCurrentActor);
    }
    gCurrentActor->sub4->scaleX = 0.0f;
    gCurrentActor->sub4->scaleY = 0.0f;
    gCurrentActor->sub4->scaleZ = 0.0f;
    actorUpdateModelMatrix(gCurrentActor, 0);
}
