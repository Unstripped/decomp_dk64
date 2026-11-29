#include "common.h"
#include "actor.h"
#include "proto/global/1332B0_volume_trigger.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/15050_heap.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/7CA80_actor_manager.h"

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;
extern void *gPlayerSlots;

u8 playerIsAirborne(void) {
    Actor *player = gPrimaryPlayerActor;

    return !(player->contactFlags & 1) && !(player->attachMode == 1) && !(player->state == PLAYER_STATE_THRUST_FLIGHT);
}

// One action a volume trigger fires: an 8-byte callback payload sent to the actor of a hook.
typedef struct VolumeTriggerAction {
    /* 0x0 */ s16 hookIndex; // index into gVolumeTriggerHooks
    /* 0x2 */ u8 payload[8];
} VolumeTriggerAction; // size = 0xA

enum VolumeTriggerMode {
    VOLUME_TRIGGER_MODE_ON_ENTER = 0,
    VOLUME_TRIGGER_MODE_ON_EXIT = 1,
    VOLUME_TRIGGER_MODE_WHILE_INSIDE = 2
};

// Volume trigger record as stored in the map asset (table 0x12): a vertical cylinder.
typedef struct VolumeTriggerDef {
    /* 0x00 */ s16 x;
    /* 0x02 */ s16 y;
    /* 0x04 */ s16 z;
    /* 0x06 */ s16 radius;
    /* 0x08 */ s16 height; // -1: no vertical bound
    /* 0x0A */ s16 id; // also the flag index passed to flagTryTriggerOnce
    /* 0x0C */ u8 mode; // 0: on entry, 1: on exit, 2: while inside
    /* 0x0D */ u8 startEnabled;
    /* 0x0E */ u8 actionCount;
    /* 0x0F */ u8 padF;
    /* 0x10 */ VolumeTriggerAction actions[4];
} VolumeTriggerDef; // size = 0x38

typedef struct VolumeTrigger {
    /* 0x00 */ VolumeTriggerDef def;
    /* 0x38 */ u8 wasOutside;
    /* 0x39 */ u8 enabled;
} VolumeTrigger; // size = 0x3A

typedef struct {
    /* 0x00 */ s16 count;
    /* 0x04 */ VolumeTrigger *entries;
} VolumeTriggerTable;

// Receiver of the actions of a volume trigger: an actor found by type at map load.
typedef struct {
    /* 0x00 */ u8 pad0[2];
    /* 0x02 */ u16 actorType;
    /* 0x04 */ u8 pad4[3];
    /* 0x07 */ u8 subtype; // callback subtype
    /* 0x08 */ Actor *actor;
    /* 0x0C */ u8 (*condition)(void); // NULL: always fire
} VolumeTriggerHook; // size = 0x10

extern VolumeTriggerTable D_807FDCB0;

VolumeTriggerHook gVolumeTriggerHooks[39] = {
    { { 0, 0 }, 11, { 0, 0, 0 }, 1, NULL, NULL },
    { { 0, 0 }, 11, { 0, 0, 0 }, 2, NULL, NULL },
    { { 0, 0 }, 11, { 0, 0, 0 }, 3, NULL, NULL },
    { { 0, 0 }, 13, { 0, 0, 0 }, 1, NULL, NULL },
    { { 0, 0 }, 14, { 0, 0, 0 }, 1, NULL, NULL },
    { { 0, 0 }, 10, { 0, 0, 0 }, 1, NULL, NULL },
    { { 0, 0 }, 10, { 0, 0, 0 }, 2, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 1, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 2, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 3, NULL, NULL },
    { { 0, 0 }, 15, { 0, 0, 0 }, 1, NULL, NULL },
    { { 0, 0 }, 11, { 0, 0, 0 }, 4, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 4, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 5, NULL, NULL },
    { { 0, 0 }, 15, { 0, 0, 0 }, 2, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 6, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 7, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 8, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 9, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 10, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 11, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 12, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 13, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 14, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 15, NULL, NULL },
    { { 0, 0 }, 15, { 0, 0, 0 }, 3, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 17, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 18, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 19, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 21, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 22, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 23, NULL, NULL },
    { { 0, 0 }, 15, { 0, 0, 0 }, 1, NULL, playerIsAirborne },
    { { 0, 0 }, 12, { 0, 0, 0 }, 24, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 0, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 25, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 26, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 27, NULL, NULL },
    { { 0, 0 }, 12, { 0, 0, 0 }, 28, NULL, NULL },
};
u8 D_80755A10 = 39; // unreferenced: gVolumeTriggerHooks' entry count
VolumeTriggerTable *gVolumeTriggerTable = &D_807FDCB0;

void volumeTriggerTableLoad(s16 *data) {
    VolumeTriggerDef *src;
    VolumeTrigger *e;
    s16 i;

    gVolumeTriggerTable->count = 0;
    gVolumeTriggerTable->entries = NULL;
    if (data != NULL) {
        src = (VolumeTriggerDef *)(data + 1);
        gVolumeTriggerTable->count = *data;
        for (i = 0; i < gVolumeTriggerTable->count; i++, src++) {
            if (i == 0) {
                gVolumeTriggerTable->entries = heapAlloc(gVolumeTriggerTable->count * sizeof(VolumeTrigger));
                e = gVolumeTriggerTable->entries;
            } else {
                e++;
            }
            e->def = *src;
            e->wasOutside = 0;
            e->enabled = e->def.startEnabled;
        }
    }
}

void volumeTriggerTableInit(s32 mapId) {
    VolumeTriggerHook *hook;
    s32 i;
    s32 hookCount = sizeof(gVolumeTriggerHooks) / sizeof(gVolumeTriggerHooks[0]);
    s32 pad[2];
    Actor *actor;
    void *buf;

    buf = assetLoad(0x12, mapId, 1, 0);
    volumeTriggerTableLoad(buf);
    if (buf != NULL) {
        assetFreeBuffer(buf, 0xC1, 0x3D);
    }
    hook = gVolumeTriggerHooks;
    for (i = 0; i < hookCount; i++, hook++) {
        actorFindActiveByType(hook->actorType, &actor);
        hook->actor = actor;
    }
}

s32 actorFindActiveByType(s16 actorType, Actor **outActor) {
    s32 found = 0;
    s32 i = 0;
    Actor *actor;

    while (!found && i < gActiveActorCount) {
        actor = gActiveActors[i].actor;
        if (actor->actorType == actorType) {
            found = 1;
        } else {
            i++;
        }
    }
    *outActor = actor;
    return found;
}

extern s16 gVolumeTriggerFiredX;
extern s16 gVolumeTriggerFiredY;
extern s16 gVolumeTriggerFiredZ;

void volumeTriggerUpdateAll(void) {
    s32 pad[2];
    s32 i;
    VolumeTrigger *e;
    s16 *idPtr;
    s32 j;
    s32 delayed;
    s32 k;

    for (k = 0; k < gActorGlobalState.volumeTriggerQueueCount; k++) {
        idPtr = gActorGlobalState.volumeTriggerQueueId[k];
        switch (gActorGlobalState.volumeTriggerQueueOp[k]) {
            case VOLUME_TRIGGER_ENABLE:
                volumeTriggerSetEnabled(*idPtr, 1);
                break;
            case VOLUME_TRIGGER_DISABLE:
                volumeTriggerSetEnabled(*idPtr, 0);
                break;
        }
    }
    e = gVolumeTriggerTable->entries;
    for (i = 0; i < gVolumeTriggerTable->count; i++, e++) {
        if (volumeTriggerUpdate(e)) {
            for (j = 0; j < e->def.actionCount; j++) {
                if (gVolumeTriggerHooks[e->def.actions[j].hookIndex].condition != NULL && !gVolumeTriggerHooks[e->def.actions[j].hookIndex].condition()) {
                    continue;
                }
                delayed = gVolumeTriggerHooks[e->def.actions[j].hookIndex].actorType == 0xA ? 1 : 0;
                actorAppendCallbackMemcpy8(gCurrentActor, gVolumeTriggerHooks[e->def.actions[j].hookIndex].actor, ACTOR_CB_VOLUME_TRIGGER, gVolumeTriggerHooks[e->def.actions[j].hookIndex].subtype, e->def.actions[j].payload, delayed);
                gVolumeTriggerFiredX = e->def.x;
                gVolumeTriggerFiredY = e->def.y;
                gVolumeTriggerFiredZ = e->def.z;
            }
        }
    }
}

typedef struct {
    /* 0x0 */ u8 active;
    /* 0x4 */ Actor *actor;
    /* 0x8 */ u8 pad8[0x2E8];
} PlayerSlot; // size = 0x2F0

extern u8 gPlayerCount;
extern s16 gCurrentLevelIndex;

s32 volumeTriggerUpdate(VolumeTrigger *trigger) {
    u8 inside = 0;
    f32 distSq;
    u8 result = 0;
    PlayerSlot *player;
    u8 i;

    for (i = 0; i < gPlayerCount; i++) {
        player = &((PlayerSlot *)gPlayerSlots)[i];
        if (player->active) {
            if (trigger->def.height == -1 || ((f32)trigger->def.y <= player->actor->y && player->actor->y < (f32)(trigger->def.y + trigger->def.height))) {
                distSq = ((f32)trigger->def.z - player->actor->z) * ((f32)trigger->def.z - player->actor->z) + ((f32)trigger->def.x - player->actor->x) * ((f32)trigger->def.x - player->actor->x);
                if (distSq < (f32)(trigger->def.radius * trigger->def.radius)) {
                    inside = 1;
                }
            }
        }
    }
    switch (trigger->def.mode) {
        case VOLUME_TRIGGER_MODE_ON_ENTER:
            if (inside && trigger->wasOutside == 1 && trigger->enabled) {
                result = 1;
            }
            break;
        case VOLUME_TRIGGER_MODE_ON_EXIT:
            if (!inside && !trigger->wasOutside && trigger->enabled) {
                result = 1;
            }
            break;
        case VOLUME_TRIGGER_MODE_WHILE_INSIDE:
            if (inside && trigger->enabled) {
                result = 1;
            }
            break;
    }
    if (result && !flagTryTriggerOnce(gCurrentLevelIndex, trigger->def.id)) {
        result = 0;
    }
    if (inside) {
        trigger->wasOutside = 0;
    } else {
        trigger->wasOutside = 1;
    }
    return result;
}

void volumeTriggerSetEnabled(s32 triggerId, u8 enabled) {
    s32 found = 0;
    VolumeTrigger *e = gVolumeTriggerTable->entries;
    s32 i;

    for (i = 0; i < gVolumeTriggerTable->count && !found; i++, e++) {
        if (triggerId == e->def.id) {
            e->enabled = enabled;
            found = 1;
        }
    }
}

void volumeTriggerSetPosition(s32 triggerId, s16 x, s16 y, s16 z) {
    s32 found = 0;
    VolumeTrigger *e = gVolumeTriggerTable->entries;
    s32 i;

    for (i = 0; i < gVolumeTriggerTable->count && !found; i++, e++) {
        if (triggerId == e->def.id) {
            e->def.x = x;
            e->def.y = y;
            e->def.z = z;
            found = 1;
        }
    }
}
