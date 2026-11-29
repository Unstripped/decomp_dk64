#include "common.h"
#include "actor.h"
#include "proto/global/117190_menu_transition.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/C1E70_rings.h"

enum RingNodeState {
    RING_NODE_IDLE = 0,
    RING_NODE_INTRO = 1,
    RING_NODE_INTRO_WAIT = 2,
    RING_NODE_QUAKE = 3
};

enum RingCutsceneStep {
    RING_CUTSCENE_SPARKLE = 0,
    RING_CUTSCENE_CUE = 1,
    RING_CUTSCENE_FADE = 2
};

enum RingActorState {
    RING_ACTOR_IDLE = 0,
    RING_ACTOR_ACTIVATE = 1,
    RING_ACTOR_AWAIT_PLAYER = 2,
    RING_ACTOR_CUTSCENE = 3,
    RING_ACTOR_FINISH = 4,
    RING_ACTOR_AWAIT_TURN = 5
};

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;

extern Actor *gSpawnedActor;
extern s16 gWorldClearedFlags[];
s8 sRingActiveStarted = 0;
// per ring: the (map, exit) pair menuTransitionToMap loads when that ring's cutscene ends; pair 7
// is the destination once every ring is cleared (rings 2 and 7 never transition, so pair 2 is -1, -1).
// A flat s16 array, not a { map, exit } struct array: the struct indexing shifts the ugen temps (Q0167).
s16 sRingExits[] = { 0x22, 8, 0x22, 7, -1, -1, 0x22, 5, 0x22, 4, 0x22, 0x12, 0x22, 0x12, 0x99, 9 };
// actorScriptStart id the ring node plays when ring [i] is cleared (only [0..7] are read)
s16 sRingNodeScripts[] = { 0x2F2, 0x2F1, 0x2F3, 0x2F2, 0x2F1, 0x2F2, 0x2F2, 0x2F1, 0xB4, 0xB4, 0xB4, 0xB4, 0xB4, 0xB4, 0xB4, 0xB4 };
// set when ring 2 or 7 finishes without leaving the map: the waiting (state 5) active ring may start
s8 sRingNextReady = 0;
// index of the ring whose cutscene actorNodeRingSpawnRings started (csCmdSetFlag1C1Or1C2 in 478F0 tests it)
extern s8 gActiveRingIdx;

// customState of the ring actors (type 0xCD) spawned by actorNodeRingSpawnRings
typedef struct RingState {
    /* 0x00 */ s16 timer;
    /* 0x02 */ s8 ringIdx;
    /* 0x04 */ Actor *node;
} RingState;

// second component of the ring node actor: the model actor spawned in actorNodeRingUpdate
typedef struct RingNodeModel {
    /* 0x00 */ Actor *modelActor;
} RingNodeModel;

typedef struct RingNodeActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ RingNodeModel *model;
} RingNodeActor;

void actorNodeRingSpawnRings(void) {
    Actor *activeRingActor;
    s16 i;
    s16 activeRingIdx;
    s16 activeRingCount; // ORIG: the target keeps this never-read counter: move s5,zero at 0x60 and addiu s5,s5,1 + sll/sra at 0x1a8-0x1b8 in the active-ring arm
    s16 angle;
    RingState *ring;

    activeRingIdx = -1;
    i = 0;
    activeRingCount = 0;
    for (; i < 8; i++) { // LAYOUT: i = 0 on its own line before the counter (a for-init i = 0 shares the for line .loc with the preheader hoists, so as1 puts move s1,zero after move s5,zero; target 0x5c, 0x60)
        if (flagGet(i + 0x1BC, 0) == 0) {
            actorSpawn(0x14E, 0xCD);
            gSpawnedActor->drawDistance = 0x7D0;
            gSpawnedActor->flags |= 0x800400;
            gSpawnedActor->flags &= ~0x8000;
            gSpawnedActor->tintR = 0xFF;
            gSpawnedActor->tintG = 0xFF;
            gSpawnedActor->tintB = 0xFF;
            gSpawnedActor->alpha = 0xFF;
            angle = i * 0x200 + 0x104;
            gSpawnedActor->x = mathSinF(angle) * 270.0f + gCurrentActor->x;
            gSpawnedActor->z = mathCosF(angle) * 270.0f + gCurrentActor->z;
            gSpawnedActor->y = 100.0f;
            gSpawnedActor->yaw = angle;
            gSpawnedActor->segmentFlags = 0;
            gSpawnedActor->state = RING_ACTOR_IDLE;
            ring = gSpawnedActor->customState;
            ring->timer = 0;
            ring->node = gCurrentActor;
            ring->ringIdx = i;
            if (flagGet(gWorldClearedFlags[i], 0) != 0) {
                activeRingIdx = i;
                activeRingActor = gSpawnedActor;
                activeRingActor->state = RING_ACTOR_AWAIT_TURN;
                activeRingCount++;
            }
        }
    }
    sRingNextReady = 0;
    if (flagGet(0x1BB, 0) == 0) {
        activeRingIdx = -1;
    }
    if (sRingActiveStarted == 0 && activeRingIdx != -1) {
        activeRingActor->segmentFlags = 1;
        activeRingActor->state = RING_ACTOR_ACTIVATE;
        sRingActiveStarted = 1;
        gActiveRingIdx = activeRingIdx;
    }
}

// buttons newly pressed this frame, latched by event 0x1C of actorCutsceneDispatchEvents (8F4B0.c copies gPadPressedButtons[0])
// and cleared by actorNodeRingUpdate every frame
extern u16 gVolumeTriggerPressedButtons;
// squared xz distance from the ring node to the player; actorRingUpdate starts a waiting ring under 400 units
extern f32 gRingNodePlayerDistSq;

void actorNodeRingUpdate(void) {
    // bit indices of the N64 button mask: C-up, D-down, C-left, D-right, C-down, D-up, C-right, D-left;
    // entering the whole sequence sets flags 0x28 and 0x26
    static s8 sButtonSequence[] = { 3, 10, 1, 8, 2, 11, 0, 9, -1, 0, 0, 0 };
    static s8 sButtonSequencePos = 0;
    RingNodeModel *nodeModel = ((RingNodeActor *)gCurrentActor)->model;
    f32 dx;
    f32 dz;
    u8 shakeMagnitude;
    u16 shakeDuration;
    s16 buttons = gVolumeTriggerPressedButtons;
    s16 button;

    if (!(gCurrentActor->flags & 0x10)) {
        if (ringAllCleared() != 0) {
            gCurrentActor->state = 0x40;
            return;
        }
        gCurrentActor->drawDistance = 0x7D0;
        gCurrentActor->flags |= 0x400;
        buttons = 0;
        sButtonSequencePos = 0;
        actorSpawn(0x73, 0xC4);
        actorCopyPoseAndScale(gSpawnedActor, gCurrentActor, gCurrentActor->sub4->scaleY);
        gSpawnedActor->renderFlags |= 0x20;
        gSpawnedActor->flags |= 0x400;
        gSpawnedActor->drawDistance = 0x7D0;
        nodeModel->modelActor = gSpawnedActor;
        gRingNodePlayerDistSq = 1000.0f;
        actorNodeRingSpawnRings();
        gCurrentActor->state = RING_NODE_IDLE;
        if (sRingActiveStarted != 0) {
            sRingActiveStarted = 0;
        }
        if (flagGet(0x1BB, 0) == 0) {
            gCurrentActor->state = RING_NODE_INTRO;
        }
    }
    // index of the lowest pressed button, -1 when none
    button = -1;
    if (buttons != 0) {
        button = 0;
        while (!(buttons & 1)) {
            buttons >>= 1;
            button++;
        }
    }
    dx = gCurrentActor->x - gPrimaryPlayerActor->x;
    dz = gCurrentActor->z - gPrimaryPlayerActor->z;
    shakeDuration = 0;
    gRingNodePlayerDistSq = dx * dx + dz * dz;
    switch (gCurrentActor->state) {
        case RING_NODE_INTRO:
            actorScriptStart(gCurrentActor, 0x2EF);
            gCurrentActor->state = RING_NODE_INTRO_WAIT;
            camStartPath(gPrimaryPlayerActor, 2, 1);
            break;
        case RING_NODE_INTRO_WAIT:
            if (currentActorTestClearFlag() != 0) {
                sfxAllocateChannel(0x7D, 1.0f);
                actorScriptStart(gCurrentActor, 0x2F1);
                gCurrentActor->state = RING_NODE_QUAKE;
                gCurrentActor->subState = 0;
            }
            break;
        case RING_NODE_QUAKE:
            if (gCurrentActor->subState & 1) {
                gCurrentActor->subState++;
                shakeMagnitude = 0xF; shakeDuration = 0x28; // LAYOUT: one line keeps the sh of shakeDuration to sp+0x28 at 0x510 (split lines move it one slot later)
            }
            break;
    }
    if (camIsCutsceneActive() == 0) {
        if (gCurrentActor->sub4->animId != 0x2F0) {
            actorScriptStart(gCurrentActor, 0x2F0);
        }
    }
    if (shakeDuration) {
        camStartShake(gCamActor, shakeMagnitude, shakeDuration);
    }
    if (button >= 0) {
        if (button == sButtonSequence[sButtonSequencePos]) {
            sButtonSequencePos++;
            if (sButtonSequence[sButtonSequencePos] == -1) {
                sfxPlayOnFreeSlot(0x1DA, 0x7FFF, 63.0f, 1.0f, 5, 0);
                flagSet(0x28, 1, 1);
                flagSet(0x26, 1, 1);
                sButtonSequencePos = -1;
            }
        } else {
            sButtonSequencePos = 0;
        }
    }
    gVolumeTriggerPressedButtons = 0;
    actorUpdateModelMatrix(gCurrentActor, 0);
}

// per-ring cutscene model ids, copied whole to the stack before indexing
typedef struct RingModelIds {
    /* 0x00 */ s8 b[8];
} RingModelIds;

RingModelIds sRingCutsceneModelIds = { { 0x0E, 0x0F, 0x10, 0x11, 0x0A, 0x0B, 0x0C, 0x0D } };
extern EffectGridAsset gEffectSpriteGlintYellow;

void actorRingUpdate(void) {
    RingState *st = gCurrentActor->customState;
    f32 sparkX;
    f32 sparkY;
    f32 sparkZ;
    RingNodeModel *nodeModel;
    s32 limit;
    RingModelIds cutsceneModelIds;

    switch (gCurrentActor->state) {
        case RING_ACTOR_AWAIT_TURN:
            if (sRingNextReady != 0 && camIsCutsceneActive() == 0) {
                st->timer++;
                if (st->timer >= 0x29) {
                    sRingNextReady = 0;
                    gCurrentActor->state = RING_ACTOR_ACTIVATE;
                }
            } else {
                st->timer = 0;
            }
            break;
        case RING_ACTOR_ACTIVATE:
            st->timer = 0;
            gCurrentActor->state = RING_ACTOR_AWAIT_PLAYER;
            break;
        case RING_ACTOR_AWAIT_PLAYER:
            if (gRingNodePlayerDistSq < 160000.0) {
                gCurrentActor->state = RING_ACTOR_CUTSCENE;
                st->timer = 0;
                sfxAllocateChannel(0x3B, 1.0f);
                sfxPlayOnFreeSlot(0x258, 0x7FFF, 63.0f, 1.0f, 5, 0);
                camStartPath(gCurrentActor, 0, 1);
                actorScriptStart(gCurrentActor, 0x291);
                gCurrentActor->subState = RING_CUTSCENE_SPARKLE;
                gCurrentActor->segmentFlags = 1;
            }
            break;
        case RING_ACTOR_CUTSCENE:
            if (gCurrentActor->subState == RING_CUTSCENE_CUE) {
                gCurrentActor->subState++;
            } else if (gCurrentActor->subState == RING_CUTSCENE_FADE) {
                sfxStopChannel(0x3B, 1);
                gCurrentActor->alpha -= 8;
                if (gCurrentActor->alpha <= 0) {
                    gCurrentActor->alpha = 0;
                    st->timer++;
                    if (st->timer == 1) {
                        sfxPlayOnFreeSlot(0x1F6, 0x7FFF, 63.0f, 1.0f, 5, 0);
                    }
                    if (st->timer >= 0xB) {
                        cutsceneModelIds = sRingCutsceneModelIds;
                        gCurrentActor->state = RING_ACTOR_FINISH;
                        sfxAllocateChannel(0x7D, 1.0f);
                        actorScriptStart(st->node, sRingNodeScripts[st->ringIdx]);
                        st->timer = 0;
                        st->node->state = RING_NODE_QUAKE;
                        st->node->subState = 0;
                        camStartPath(0, 1, 1);
                        csModelStateSetFirstByte(cutsceneModelIds.b[st->ringIdx], 2);
                    }
                }
                if (gCurrentActor->alpha < 0x80) {
                    gCurrentActor->y -= 6.0;
                }
            } else {
                effectSetSpeed(0x10064);
                effectSetCallback(effectLightFlickerDecay);
                effectSetColor(0xFF, 0xFF, 0xFF, 0xFF);
                sparkX = randomFloat() * 30.0 + gCurrentActor->x;
                sparkY = randomFloat() * 30.0 + (gCurrentActor->y + 20.0);
                sparkZ = randomFloat() * 30.0 + gCurrentActor->z;
                effectCreateAtPosition(&gEffectSpriteGlintYellow, 1.2f, sparkX, sparkY, sparkZ);
            }
            break;
        case RING_ACTOR_FINISH:
            if (ringAllCleared() != 0) {
                nodeModel = ((RingNodeActor *)st->node)->model;
                nodeModel->modelActor->y += 5.0;
                if (st->timer == 0x10E) {
                    flagSet(0x315, 1, 0);
                    menuTransitionToMap(sRingExits[7 * 2], sRingExits[7 * 2 + 1]);
                }
            }
            limit = 0xB4;
            if (st->ringIdx == 2 || st->ringIdx == 7) {
                if (ringAllCleared() == 0) {
                    limit = 0x5A;
                }
            }
            st->timer++;
            if (st->timer == limit) {
                if (st->ringIdx == 2 || st->ringIdx == 7) {
                    flagSet(st->ringIdx + 0x1BC, 1, 0);
                    if (ringAllCleared() == 0) {
                        camResumePath();
                        sfxStopChannel(0x7D, 1);
                        sRingNextReady = 1;
                    }
                } else {
                    menuTransitionToMap(sRingExits[st->ringIdx * 2], sRingExits[st->ringIdx * 2 + 1]);
                }
            }
            break;
        case RING_ACTOR_IDLE:
            break;
    }
    gCurrentActor->eyeHeight = 0x28;
    actorUpdateModelMatrix(gCurrentActor, 0);
}

s32 ringAllCleared(void) {
    s32 i;

    for (i = 0; i < 8; i++) {
        if (flagGet(i + 0x1BC, 0) == 0) {
            return 0;
        }
    }
    return 1;
}
