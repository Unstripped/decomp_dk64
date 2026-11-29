#include "common.h"
#include "actor.h"
#include "model.h"
#include "proto/global/5E020_hash_table.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/63810_light_queue.h"

typedef struct QueuedLightEntry {
    s16 lightId;
    u8 pad2[2];
    f32 x;
    f32 y;
    f32 z;
    s16 radius;
    s16 targetId;
    s16 activeRadius;
    u8 r;
    u8 g;
    u8 b;
    u8 pad19[3];
} QueuedLightEntry;

extern QueuedLightEntry gLightQueue[];

typedef struct LightKeyframe {
    f32 intensity;
    u8 r;
    u8 g;
    u8 b;
    u8 pad7;
    s16 radius;
    s16 duration;
} LightKeyframe;

typedef struct LightKeyframeSet {
    LightKeyframe keys[5];
} LightKeyframeSet;

// This TU's .data (0x80748430-0x80748A86 + 10-byte TU pad), in address order.
LightKeyframeSet gLightKeyframeTable[27] = {
    { { { 0.4f, 255, 0, 255, 0, 150, 15 }, { 1.0f, 255, 0, 255, 0, 150, 15 } } },
    { { { 0.4f, 255, 255, 255, 0, 150, 15 }, { 1.0f, 255, 255, 255, 0, 150, 15 } } },
    { { { 0.4f, 0, 0, 255, 0, 150, 15 }, { 1.0f, 0, 0, 255, 0, 150, 15 } } },
    { { { 1.0f, 255, 255, 255, 0, 150, 15 }, { 1.0f, 255, 0, 0, 0, 150, 15 } } },
    { { { 1.0f, 255, 255, 255, 0, 150, 15 }, { 1.0f, 255, 100, 100, 0, 110, 15 } } },
    { { { 0.4f, 255, 255, 255, 0, 300, 25 }, { 1.0f, 255, 255, 255, 0, 300, 25 } } },
    { { { 1.0f, 255, 255, 255, 0, 150, 15 }, { 1.0f, 255, 0, 0, 0, 110, 15 } } },
    { { { 1.0f, 255, 255, 255, 0, 500, 8 }, { 1.0f, 255, 100, 100, 0, 470, 2 } } },
    { { { 1.0f, 200, 200, 200, 0, 500, 4 }, { 1.0f, 150, 50, 50, 0, 350, 2 } } },
    { { { 1.0f, 0, 100, 255, 0, 150, 15 }, { 1.0f, 0, 250, 255, 0, 150, 15 } } },
    { { { 0.4f, 255, 255, 255, 0, 150, 8 }, { 1.0f, 255, 255, 255, 0, 150, 8 } } },
    { { { 1.0f, 255, 255, 255, 0, 20, 15 }, { 1.0f, 255, 0, 0, 0, 110, 15 } } },
    { { { 1.0f, 255, 255, 255, 0, 150, 1 }, { 1.0f, 0, 0, 0, 0, 150, 14 }, { 1.0f, 255, 255, 255, 0, 150, 1 }, { 1.0f, 0, 0, 0, 0, 150, 14 } } },
    { { { 0.4f, 255, 255, 255, 0, 100, 15 }, { 1.0f, 255, 255, 255, 0, 100, 15 } } },
    { { { 1.0f, 255, 255, 255, 0, 150, 15 }, { 1.0f, 120, 255, 255, 0, 120, 15 } } },
    { { { 1.0f, 255, 255, 255, 0, 100, 5 } } },
    { { { 1.0f, 255, 255, 255, 0, 120, 25 }, { 1.0f, 255, 255, 255, 0, 300, 25 } } },
    { { { 0.4f, 255, 255, 255, 0, 150, 25 }, { 1.0f, 255, 255, 255, 0, 150, 25 } } },
    { { { 1.0f, 255, 255, 255, 0, 150, 25 }, { 1.0f, 255, 0, 0, 0, 150, 25 } } },
    { { { 1.0f, 0, 150, 255, 0, 300, 25 }, { 1.0f, 0, 150, 255, 0, 120, 25 } } },
    { { { 0.4f, 255, 100, 100, 0, 180, 15 }, { 1.0f, 255, 100, 100, 0, 225, 15 } } },
    { { { 0.4f, 100, 170, 100, 0, 180, 15 }, { 1.0f, 100, 170, 100, 0, 225, 15 } } },
    { { { 0.4f, 255, 200, 120, 0, 180, 15 }, { 1.0f, 255, 200, 120, 0, 225, 15 } } },
    { { { 0.4f, 130, 70, 255, 0, 180, 15 }, { 1.0f, 130, 70, 255, 0, 225, 15 } } },
    { { { 0.4f, 0, 80, 255, 0, 180, 15 }, { 1.0f, 0, 80, 255, 0, 225, 15 } } },
    { { { 0.4f, 255, 255, 255, 0, 180, 15 }, { 1.0f, 255, 255, 255, 0, 225, 15 } } },
    { { { 0.4f, 255, 255, 255, 0, 250, 20 }, { 1.0f, 255, 255, 255, 0, 300, 20 } } },
};
s16 gLightQueueCount = 0;

void lightQueueKeyframed(u8 keyframeSetIndex, s16 lightId, f32 x, f32 y, f32 z, s16 activeRadius, f32 fade, s16 targetId) {
    u8 keyCount;
    s32 i;
    s32 cycleLength;
    s32 cyclePos;
    s32 accum;
    s32 next;
    f32 t;
    f32 fadeScale;
    f32 intensity;

    keyframeSetIndex--; // 1-based: model objects store 0 for no keyframed light
    if (gLightQueueCount == 0x1E) {
        return;
    }

    for (i = 0; i < gLightQueueCount; i++) {
        if (lightId == gLightQueue[i].lightId) {
            return;
        }
    }

    cycleLength = 0;
    keyCount = 0;
    for (i = 0; gLightKeyframeTable[keyframeSetIndex].keys[i].duration != 0; keyCount++, i++) {
        cycleLength += gLightKeyframeTable[keyframeSetIndex].keys[i].duration;
    }

    cyclePos = (s32)(lightId + gFrameCounter) % cycleLength;
    accum = gLightKeyframeTable[keyframeSetIndex].keys[0].duration;
    i = 1;
    while (cyclePos >= accum) {
        accum += gLightKeyframeTable[keyframeSetIndex].keys[i].duration;
        i++;
    }

    i--;
    accum -= gLightKeyframeTable[keyframeSetIndex].keys[i].duration;
    cyclePos -= accum;
    t = (f32)cyclePos / gLightKeyframeTable[keyframeSetIndex].keys[i].duration;
    next = i + 1;
    if (next == keyCount) {
        next = 0;
    }

    if (fade < 0.8) {
        fadeScale = 1.0f;
    } else {
        fadeScale = 1.0 - ((fade - 0.8) / (1.0 - 0.8));
    }

    intensity = gLightKeyframeTable[keyframeSetIndex].keys[i].intensity + (gLightKeyframeTable[keyframeSetIndex].keys[next].intensity - gLightKeyframeTable[keyframeSetIndex].keys[i].intensity) * t;
    intensity *= fadeScale;

    gLightQueue[gLightQueueCount].r = (gLightKeyframeTable[keyframeSetIndex].keys[i].r + (gLightKeyframeTable[keyframeSetIndex].keys[next].r - gLightKeyframeTable[keyframeSetIndex].keys[i].r) * t) * intensity;
    gLightQueue[gLightQueueCount].g = (gLightKeyframeTable[keyframeSetIndex].keys[i].g + (gLightKeyframeTable[keyframeSetIndex].keys[next].g - gLightKeyframeTable[keyframeSetIndex].keys[i].g) * t) * intensity;
    gLightQueue[gLightQueueCount].b = (gLightKeyframeTable[keyframeSetIndex].keys[i].b + (gLightKeyframeTable[keyframeSetIndex].keys[next].b - gLightKeyframeTable[keyframeSetIndex].keys[i].b) * t) * intensity;
    gLightQueue[gLightQueueCount].radius = gLightKeyframeTable[keyframeSetIndex].keys[i].radius + (gLightKeyframeTable[keyframeSetIndex].keys[next].radius - gLightKeyframeTable[keyframeSetIndex].keys[i].radius) * t;
    gLightQueue[gLightQueueCount].x = x;
    gLightQueue[gLightQueueCount].y = y;
    gLightQueue[gLightQueueCount].z = z;
    gLightQueue[gLightQueueCount].targetId = targetId;
    gLightQueue[gLightQueueCount].activeRadius = activeRadius;
    gLightQueue[gLightQueueCount++].lightId = lightId;
}

extern s32 gCurrentMap;
extern Actor *gPrimaryPlayerActor;
extern s32 gGlobalCutsceneFlags;

void lightFlushQueued(void) {
    s32 i;

    if (gCurrentMap == MAP_FUNGI_FOREST && !(((PlayerState *)gPrimaryPlayerActor->customState)->stateFlags & 0x100000)) {
        gLightQueueCount = 0;
        return;
    }

    if (!(gGlobalPauseFlags & 2)) {
        for (i = 0; i < gLightQueueCount; i++) {
            if (!(gGlobalCutsceneFlags & 4)) {
                lightSetFlags(2);
            }
            lightSetTargetId(gLightQueue[i].targetId);
            lightSetRadius(gLightQueue[i].activeRadius);
            lightAdd(gLightQueue[i].x, gLightQueue[i].y, gLightQueue[i].z, 0.0f, 0.0f, 0.0f, gLightQueue[i].radius, LIGHT_POINT, gLightQueue[i].r, gLightQueue[i].g, gLightQueue[i].b);
        }
    }
    gLightQueueCount = 0;
}

extern ModelSlot *gModelSlots;

void actorSetTargetSlotByte(s32 modelId, u8 keyframeSetIndex) {
    u8 *dst;
    s32 slotIdx;

    slotIdx = hashTableLookup(modelId);
    if (slotIdx != -1) {
        // the model object layout depends on the slot type; the byte is its keyframed light set (lightQueueKeyframed)
        switch (gModelSlots[slotIdx].modelKind) {
            case RENDER_OBJ_QUAD:
                dst = (u8 *)gModelSlots[slotIdx].renderObj + 0x5B;
                break;
            case RENDER_OBJ_MODEL:
                dst = (u8 *)gModelSlots[slotIdx].renderObj + 0xC3;
                break;
        }
        *dst = keyframeSetIndex;
    }
}
