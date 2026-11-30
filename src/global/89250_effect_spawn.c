#include "common.h"
#include "actor.h"
#include "sched.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/684C0_trigger_zone.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/8CA50_anim_list.h"
#include "proto/global/A2F10.h"

enum ScaleGrowthStage {
    SCALE_GROWTH_GROW = 0,
    SCALE_GROWTH_AWAIT_ANIM_END = 1
};

typedef struct ScaleTierTable {
    f32 arr[3];
} ScaleTierTable;

typedef struct ScaleGrowthState {
    f32 baseScaleY;
    u16 growthTicks;
    u8 tierIndex;
} ScaleGrowthState;

typedef struct MultiTierRingParams {
    s32 actorTypes[4];
} MultiTierRingParams;

// This TU's .data (0x8074E880-0x8074E8B0), in address order; the puff sprites are sprite sheets of
// 124780.c, and D_8074E8A8/D_8074E8AC are unreferenced.
extern EffectGridAsset gEffectSpriteSparklePurple, gEffectSpriteSparkleYellow, gEffectSpriteSparkleGreen;
void *gPuffSprites[3] = { &gEffectSpriteSparklePurple, &gEffectSpriteSparkleYellow, &gEffectSpriteSparkleGreen };
ScaleTierTable sGrowthTierScales = { { 1.0f, 1.7f, 3.0f } };
MultiTierRingParams sMultiTierRingActorTypes = { { -1, 0xCF, 0xD0, 0xAE } };
s32 D_8074E8A8 = 0;
f32 D_8074E8AC = 0.3f;

extern Actor *gCurrentActor;
extern Actor *gSpawnedActor;
extern u8 gMultiplayerReducedEffects;
extern EffectGridAsset gEffectSpriteWaterSplash;
extern EffectGridAsset gEffectSpriteStarBurst;
extern EffectGridAsset gEffectSpriteWaterRipple;
extern EffectGridAsset gEffectSpriteDustPuff;
extern EffectGridAsset gEffectSpriteStar;
extern EffectGridAsset sEffectSparkConfig;
extern EffectGridAsset gSparkEffectSprite;
extern EffectGridAsset gEffectSpriteFireBurst;
extern EffectGridAsset gEffectSpriteBananaMedal;
extern EffectGridAsset gEffectSpriteShardGold;
extern EffectGridAsset gEffectSpriteWaterDroplet;
extern EffectGridAsset gCrownSprite;
extern EffectGridAsset gEffectSpriteNoSign;
extern EffectGridAsset gEffectSpriteGlowOrange;


void effectSpawnActorBone(Actor *owner, u8 bone, f32 scale) {
    effectSetDepth(1);
    effectSetCallback(effectFollowParentUpdate);
    effectSetSpeed((s32)owner);
    effectSetFlags(4);
    effectCreateAtActorBone(&gEffectSpriteFireBurst, scale, gCurrentActor, bone, EFFECT_ANCHOR_NONE);
}

void effectSpawnRandomBoneDebris(u8 minBone, u8 maxBone) {
    f32 scale;
    u8 bone;

    if (!(gFrameCounter & 3)) {
        scale = gCurrentActor->sub4->scaleY / 0.15;
        bone = ((randomNonNegative() >> 15) % 0x7FFF) % ((maxBone - minBone) + 1) + minBone;
        effectSetFrameDelay(3);
        effectSetColor(0xE6, 0xE6, 0xE6, 0xE6);
        effectSpawnBoneDefault(gCurrentActor, bone, scale, 0.0f, 0.0f, 0.0f, -0x78);
    }
}

void actorSpawnEffectChild(f32 posX, f32 posY, f32 posZ, f32 scaleXZ, f32 scaleY, Actor *parent, u8 fastGrow) {
    s32 actorType = 0xAD;

    if (parent != NULL) {
        switch (parent->actorType) {
        case ACTOR_PLAYER_TINY:
        case ACTOR_KONG_ITEM_ENEMY_TINY:
            actorType = 0xD1;
            break;
        case ACTOR_PLAYER_LANKY:
        case ACTOR_KONG_ITEM_ENEMY_LANKY:
            actorType = 0xD0;
            break;
        case ACTOR_PLAYER_CHUNKY:
        case ACTOR_KONG_ITEM_ENEMY_CHUNKY:
            actorType = 0xCF;
            break;
        case ACTOR_PLAYER_DIDDY:
        case ACTOR_KONG_ITEM_ENEMY_DIDDY:
            actorType = 0xAE;
            break;
        }
    }
    actorSpawn(0xFF, actorType);
    gSpawnedActor->parentActor = parent;
    gSpawnedActor->sub4->scaleX = scaleXZ;
    gSpawnedActor->sub4->scaleZ = scaleXZ;
    gSpawnedActor->sub4->scaleY = scaleY;
    gSpawnedActor->x = posX;
    gSpawnedActor->y = posY;
    gSpawnedActor->z = posZ;
    if ((parent != NULL) && (parent->collisionFlags & 1)) {
        if (fastGrow != 0) {
            gSpawnedActor->yawSpeed = 0xF;
            gSpawnedActor->splineT = 1.11;
            gSpawnedActor->hasOwnHitNode = 1;
        } else {
            gSpawnedActor->yawSpeed = 0x19;
            gSpawnedActor->splineT = 1.09;
        }
    } else {
        gSpawnedActor->yawSpeed = 0x20;
        gSpawnedActor->splineT = 1.07;
        gSpawnedActor->hasOwnHitNode = 0;
    }
}

extern EffectGridAsset gEffectSpriteSleepZ;

void effectSpawnSmoke(u8 bone) {
    if (!(gFrameCounter & 0x1F)) {
        effectSetFrameDelay(2);
        effectSetDepth(1);
        effectSetDuration(0x3C);
        effectSetCallback(effectWobbleScaleUpdate);
        if (bone) {
            effectCreateAtActorBone(&gEffectSpriteSleepZ, 0.05f, gCurrentActor, bone, EFFECT_ANCHOR_NONE);
        } else {
            effectCreateAtPosition(&gEffectSpriteSleepZ, 0.05f, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
        }
    }
}

void effectSpawnBurst(u8 useAltRange) {
    if (useAltRange) {
        effectSetSpeed(((randomNonNegative() >> 15) % 10) + 0x8008);
    } else {
        effectSetSpeed(((randomNonNegative() >> 15) % 8) + 6);
    }
    effectSetDuration(2);
    effectSetCallback(effectOrbitRiseUpdate);
    effectSetDepth(1);
    effectSetFlags(4);
    effectCreateAtActorBone(&gEffectSpriteGlowOrange, (((randomNonNegative() >> 15) % 50) / 80.0) + 0.1, gCurrentActor, 8, EFFECT_ANCHOR_NONE);
}

void effectSpawnBoneDebris(s16 bone, s8 direction) {
    f32 nodeX;
    f32 nodeY;
    f32 nodeZ;
    f32 scale;

    scale = gCurrentActor->sub4->scaleY / 0.15;
    actorGetNodePos(gCurrentActor, bone, &nodeX, &nodeY, &nodeZ);
    effectSetSpeed((((randomNonNegative() >> 15) % 100) + 0x190) * direction);
    effectSetCallback(effectSinkBySpeedUpdate);
    effectSetDepth(1);
    effectCreateAtPosition(gPuffSprites[((randomNonNegative() >> 15) % 1000) % 3],
                   scale * 0.8,
                   ((randomNonNegative() >> 15) % 20) + (nodeX - 10.0f),
                   nodeY,
                   ((randomNonNegative() >> 15) % 20) + (nodeZ - 10.0f));
}


void effectSpawnBoneDebrisScaled(s16 bone, s16 baseSpeed, s16 lifetime) {
    f32 nodeX;
    f32 nodeY;
    f32 nodeZ;
    f32 scale;
    f64 duration;

    scale = gCurrentActor->sub4->scaleY / 0.15;
    actorGetNodePos(gCurrentActor, bone, &nodeX, &nodeY, &nodeZ);
    effectSetSpeed(baseSpeed + (lifetime << 16));
    effectSetCallback(effectRiseWithGravityUpdate);
    effectSetDepth(1);
    if (lifetime * 0.02 < 2.0) {
        duration = 2.0;
    } else {
        duration = lifetime * 0.02;
    }
    effectSetDuration(duration);
    effectCreateAtPosition(gPuffSprites[((randomNonNegative() >> 15) % 1000) % 3],
                   scale * 0.8,
                   ((randomNonNegative() >> 15) % 60) + (nodeX - 30.0f),
                   nodeY,
                   ((randomNonNegative() >> 15) % 60) + (nodeZ - 30.0f));
}

extern EffectGridAsset gEffectSpriteBubble;

void effectSpawnAuraBurst(u8 rate) {
    u32 i;
    f32 x, y, z;

    if (((randomLcgNext() / 10000) % rate) == 0) {
        if (gMultiplayerReducedEffects == 0) {
            for (i = 0; i < 4; i++) {
                x = ((f32)(randomLcgNext() / 10000 % 200) / 10.0) - 5.0;
                y = ((f32)(randomLcgNext() / 10000 % 200) / 10.0) - 5.0;
                z = ((f32)(randomLcgNext() / 10000 % 200) / 10.0) - 5.0;
                effectSetDepth(1);
                effectSetSpeed(BUBBLE_SMALL);
                effectSetDuration(-1);
                effectSetCallback(effectWobbleRiseUpdate);
                effectSetFlags(4);
                effectCreateAtPosition(&gEffectSpriteBubble, 0.0f, gCurrentActor->x + x, gCurrentActor->y + y, gCurrentActor->z + z);
            }
        }
    }
}

void effectSpawnSparks(u8 frameMask, u8 bone) {
    if (!(frameMask & gFrameCounter)) {
        effectSetCallback(effectWobbleRiseUpdate);
        effectSetDepth(1);
        effectSetDuration(-1);
        effectSetFlags(4);
        if (bone) {
            effectCreateAtActorBone(&gEffectSpriteBubble, 0.0f, gCurrentActor, bone, EFFECT_ANCHOR_NONE);
        } else {
            effectCreateAtPosition(&gEffectSpriteBubble, 0.0f, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
        }
    }
}

void effectSpawnRing(void) {
    f32 scale;
    s32 i;

    scale = gCurrentActor->sub4->scaleY / 0.15;
    effectSetDepth(0);
    effectSetDuration(1);
    effectCreateAtPosition(&gEffectSpriteStarBurst, scale * 0.75, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
    for (i = 0; i < 7; i++) {
        effectSetDepth(1);
        effectSetDuration(0xA);
        effectSetCallback(effectTumbleBounceUpdate);
        effectSetFrameDelay(2);
        effectSetSpeed(0);
        effectCreateAtPosition(&gEffectSpriteShardGold, scale * 0.15, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
    }
}

void effectSpawnSpeedDustAtBone(f32 scale, s16 speedThreshold, s16 bone) {
    if (((gFrameCounter % 3) == 0) && (gCurrentActor->speedXZ > speedThreshold)) {
        effectSetFrameDelay(2);
        effectSetDepth(1);
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetSpeed(-0x32);
        effectSetFlags(4);
        effectCreateAtActorBone(&gEffectSpriteDustPuff, scale, gCurrentActor, bone, EFFECT_ANCHOR_NONE);
    }
}

void effectSpawnOctagonRing(f32 scale, f32 posX, f32 posY, f32 posZ) {
    s16 sector;

    for (sector = 0; sector < 8; sector++) {
        effectSetCallback(effectDecelerateDriftUpdate);
        effectSetSpeed(sector);
        effectSetDepth(1);
        effectSetColor(0xFF, 0xFF, 0xFF, 0xC8);
        effectCreateAtPosition(&sEffectSparkConfig, scale, posX, posY, posZ);
    }
}

void actorScaleGrowthUpdate(void) {
    ScaleGrowthState *growthState = gCurrentActor->customState;
    ScaleTierTable scales = sGrowthTierScales;

    if (!(gCurrentActor->flags & 0x10)) {
        growthState->baseScaleY = gCurrentActor->sub4->scaleY;
    }
    growthState->growthTicks++;
    switch (gCurrentActor->state) {
    case SCALE_GROWTH_GROW:
        gCurrentActor->sub4->scaleY = scales.arr[growthState->tierIndex] * (growthState->baseScaleY * growthState->growthTicks * 0.33333334f);
        if (growthState->growthTicks > 3.0f) {
            gCurrentActor->state = SCALE_GROWTH_AWAIT_ANIM_END;
            growthState->growthTicks = 0;
            animSetLoopLimit(gCurrentActor, 0, 1);
            animSetSpeed(gCurrentActor, 0, 0.5f);
        }
        break;
    case SCALE_GROWTH_AWAIT_ANIM_END:
        if (animIsPlaying(gCurrentActor, 0) == 0) {
            actorDespawn(gCurrentActor);
        }
        break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void effectSpawnMultiTierRing(f32 scale, u8 tier, f32 posX, f32 posY, f32 posZ) {
    s32 sector;

    if (gMultiplayerReducedEffects == 0) {
        if (tier > 0) {
            effectSpawnOctagonRing(scale, posX, posY, posZ);
        }
        if (tier >= 2) {
            for (sector = 0; sector < 8; sector++) {
                effectSetCallback(timedEffectCountdownTick);
                effectSetSpeed(sector);
                effectSetDepth(1);
                effectSetDuration(-1);
                effectSetColor(0xFF, 0xFF, 0xFF, 0xFF);
                effectCreateAtPosition(&gEffectSpriteStar, scale * 0.5, posX, posY, posZ);
            }
        }
        if (tier >= 3) {
            for (sector = 0; sector < 9; sector++) {
                effectSetCallback(effectSpiralRiseUpdate);
                effectSetSpeed(sector);
                effectSetDepth(1);
                effectSetDuration(-1);
                effectSetColor(0xFF, 0xFF, 0xFF, 0xFF);
                effectCreateAtPosition(gPuffSprites[sector % 3], scale, posX, posY, posZ);
            }
        }
    }
}


void effectSpawnMultiTierRingWithActor(Actor *actor, u8 tier) {
    s32 pad0[1];
    MultiTierRingParams params;
    f32 actorScale;
    ScaleGrowthState *growthState;
    s32 pad1[1];

    actorScale = actor->sub4->scaleY / 0.15;
    params = sMultiTierRingActorTypes;
    if (tier) {
        effectSpawnMultiTierRing(actorScale * 0.36, tier, actor->x, actor->y + 4.0f, actor->z);
        actorSpawn(0x145, params.actorTypes[tier]);
        actorCopyPoseAndScale(gSpawnedActor, actor, actor->sub4->scaleY * 0.5f);
        growthState = gSpawnedActor->customState;
        growthState->tierIndex = tier - 1;
    }
}

void effectSpawnBoneWhite(Actor *actor, s16 bone, f32 scale, f32 posX, f32 posY, f32 posZ, s32 moveSpeed) {
    effectSetFrameDelay(2);
    effectSetColor(0xFF, 0xFF, 0xFF, 0xC8);
    effectSpawnBoneDefault(actor, bone, scale, posX, posY, posZ, moveSpeed);
}

void effectSpawnBoneDefault(Actor *actor, s16 bone, f32 scale, f32 posX, f32 posY, f32 posZ, s32 moveSpeed) {
    effectSetDepth(1);
    effectSpawnBone(actor, bone, scale, posX, posY, posZ, moveSpeed);
}

void effectSpawnBone(Actor *actor, s16 bone, f32 scale, f32 posX, f32 posY, f32 posZ, s32 moveSpeed) {
    EffectNode *effect;

    if (actor != NULL && bone != 0) {
        actorGetNodePos(actor, bone, &posX, &posY, &posZ);
    }
    effectSetCallback(effectShrinkAndVelocityUpdate);
    effectSetSpeed(moveSpeed);
    effect = effectCreateAtPosition(&sEffectSparkConfig, scale, posX, posY + 5.0f, posZ);
    effect->owner = actor;
}

void effectSpawnScatter(f32 scale, f32 posX, f32 posY, f32 posZ) {
    s32 pad[2];
    s32 randX;

    if (((randomNonNegative() >> 15) % 100) >= 51) {
        effectSetFrameDelay(2);
        effectSetSpeed((randomNonNegative() >> 15) % 360);
        effectSetDepth(1);
        effectSetColor(0x9B, 0x9B, 0x9B, 0xC8);
        effectSetCallback(effectSpriteMotionUpdate);
        randX = randomNonNegative();
        effectCreateAtPosition(&sEffectSparkConfig, scale, (((randX >> 15) % 100000) % 10) + (posX - 5.0f), posY, (((randomNonNegative() >> 15) % 100000) % 10) + (posZ - 5.0f));
    }
}

void effectSpawnScatterRandom(void *texture, u8 colorMode, f32 scale, u8 count, u8 spread, s16 baseSpeed, s16 posX, s16 posY, s16 posZ) {
    s16 idx;
    s8 dx;
    s8 dz;

    for (idx = 0; idx < count; idx++) {
        dx = -spread + ((randomNonNegative() >> 15) % 32767 % (spread * 2));
        dz = -spread + ((randomNonNegative() >> 15) % 32767 % (spread * 2));
        effectSetSpeed(-baseSpeed - ((randomNonNegative() >> 15) % 80));
        effectSetCallback(effectSinkZSpinUpdate);
        effectSetDepth(1);
        effectSetFrameDelay(2);
        if (colorMode) {
            effectSetStartDelay(colorMode);
        }
        effectCreateAtPosition(texture, scale, posX + dx, posY, posZ + dz);
    }
}

void actorUpdateEffects(Actor *actor) {
    if (!(actor->renderFlags & 4)) {
        if ((actor->flags & 0x10) && ((actor->contactFlags ^ actor->prevContactFlags) & 4)) {
            effectSpawnDebrisParticles(actor, 0.0f, actor->x, actor->waterY, actor->z);
        }
        if (actor->contactFlags & 4) {
            effectActorCheckGroundScaleSpawn(actor);
        }
    }
    if ((actor->flags2 & 0x40) && actorFloorIsReflective(actor) && !(actor->contactFlags & 0x800) && (actor->floorY <= actor->y)) {
        actorSpawnAttachedTo(actor);
    }
    if (actor->flags2 & 0x80) {
        triggerZoneCheckEntry(actor);
    }
}

void effectSpawnActorScale(Actor *actor) {
    s32 pad;
    f32 scale;

    scale = (actor->sub4 != NULL) ? actor->sub4->scaleY / 0.15 : 1.0;
    effectSetFrameDelay(3);
    effectSetDepth(1);
    effectSetDuration(1);
    effectSetCallback(effectGroundDecalSpinUpdate);
    effectSetFlags(4);
    effectSetColor(0xC8, 0xFF, 0xFF, 0xC8);
    effectCreateAtPosition(&gEffectSpriteWaterRipple, scale * 0.6, actor->x, actor->waterY, actor->z)->owner = actor;
}

extern PlayerStruct *gPlayerSlots;
extern u8 gCurrentPlayerIndex;
extern s16 gKongNormalWaterRippleDepths[];
extern s16 gKongWaterRippleDepths[];

void effectActorCheckGroundScaleSpawn(Actor *actor) {
    f32 headHeight;
    u8 shouldSpawn;

    shouldSpawn = 0;
    if (actor->animState != NULL && actor->sub4 != NULL) {
        if (actor->collisionFlags == ACTOR_CLASS_PLAYER) {
            if (gPlayerSlots[gCurrentPlayerIndex].sizeMode == PLAYER_SIZE_NORMAL) {
                headHeight = gKongNormalWaterRippleDepths[actor->actorType - 2];
            } else {
                headHeight = gKongWaterRippleDepths[actor->actorType - 2];
            }
        } else {
            headHeight = actor->eyeHeight;
        }
        if ((actor->waterY - headHeight) <= actor->y) {
            if (!(gFrameCounter & 3)) {
                shouldSpawn = actor->speedXZ != 0.0;
                if (actor->pathFollow != NULL && actor->pathFollow->speed != 0) {
                    shouldSpawn = 1;
                }
            }
            if (shouldSpawn) {
                effectSetSpeed(1);
            } else if ((actor->speedXZ == 0.0) && ((gFrameCounter % 24 == 0) || (actor->prevSpeedXZ != 0.0))) {
                shouldSpawn = 1;
            }
            if (shouldSpawn) {
                effectSpawnActorScale(actor);
            }
        }
    }
}

void effectSpawnBurstParticles(Actor *actor) {
    f32 scale;
    f32 debrisScale;
    u8 count;
    u8 i;

    scale = (actor->sub4 != NULL) ? actor->sub4->scaleY / 0.15 : 1.0;
    if (actor->actorType == 0x1E) {
        scale *= 2;
        effectSpawnBoneDefault(actor, 0, 4.0f, actor->x, actor->y, actor->z, -0x96);
        actorDespawn(actor);
    }
    sfxPlayFromActorWithAltitudeCheck(actor, 0xC, 0xFF, 0x7F, 1);
    effectSetDepth(1);
    effectSetDuration(1);
    effectSetColor(0xFF, 0xFF, 0xFF, 0xFF);
    effectCreateAtPosition(&gEffectSpriteWaterSplash, scale * 0.65, actor->x, actor->waterY + 15.0f, actor->z);
    if (gMultiplayerReducedEffects == 0) {
        count = (randomLcgNext() & 3) + 4;
        debrisScale = scale * 0.1;
        for (i = 0; i < count; i++) {
            effectSetDepth(1);
            effectSetDuration(-1);
            effectSetCallback(effectFloorFallUpdate);
            effectSetFlags(4);
            effectCreateAtPosition(&gEffectSpriteWaterDroplet, debrisScale, actor->x, actor->waterY, actor->z);
        }
    }
}

void particleInitDefaultState(void) {
    effectSetDepth(1);
    effectSetDuration(0x14);
    effectSetCallback(effectFadeOutMatrixUpdate);
    effectSetColor(0xFF, 0xFF, 0xFF, 0xC8);
    effectSetFlags(4);
}

extern EffectGridAsset gEffectSpriteRing;

void effectSpawnDebrisParticles(Actor *actor, f32 scaleParam, f32 posX, f32 posY, f32 posZ) {
    f32 fallHeight;
    f32 scale;

    if (actor != NULL) {
        scale = (actor->sub4 != NULL) ? actor->sub4->scaleY / 0.15 : 1.0;
        if (actor->contactFlags & 4) {
            f32 limit;

            if (actor->speedY > -10.0f || (actor->contactFlags & actor->prevContactFlags & 1)) {
                fallHeight = 0.0f;
            } else {
                fallHeight = actor->prevPeakY - actor->y;
            }
            limit = (actor->waterY - actor->floorY) * 2;
            fallHeight = (MIN(fallHeight, limit) < 0.0f) ? 0.0f : MIN(fallHeight, limit);

            if (actor->actorType == 0x29 || actor->actorType == 0x32) {
                sfxPlayFromActorWithAltitudeCheck(actor, 0x2C7, 0xFF, 0x7F, 1);
            } else if (fallHeight < 10.0f) {
                sfxPlayFromActorWithAltitudeCheck(actor, 0x10, fallHeight * 25.5, 0x7F, 1);
            } else if (fallHeight < 20.0f) {
                sfxPlayFromActorWithAltitudeCheck(actor, 0xF, 0xFF, 0x7F, 1);
            } else {
                effectSpawnBurstParticles(actor);
            }
        }
    } else {
        scale = scaleParam;
    }
    particleInitDefaultState();
    effectCreateAtPosition(&gEffectSpriteRing, scale * 0.3, posX, posY, posZ);
    particleInitDefaultState();
    effectSetStartDelay(2);
    effectCreateAtPosition(&gEffectSpriteRing, scale * 0.05,
        ((randomNonNegative() >> 15) % (u8)(30.0f * scale)) + posX - (u8)(15.0f * scale),
        posY,
        ((randomNonNegative() >> 15) % (u8)(30.0f * scale)) + posZ - (u8)(15.0f * scale));
    particleInitDefaultState();
    effectSetStartDelay(4);
    effectCreateAtPosition(&gEffectSpriteRing, scale * 0.05,
        ((randomNonNegative() >> 15) % (u8)(30.0f * scale)) + posX - (u8)(15.0f * scale),
        posY,
        ((randomNonNegative() >> 15) % (u8)(30.0f * scale)) + posZ - (u8)(15.0f * scale));
}

void effectSpawnActorOrbitParticles(Actor *actor) {
    s32 i;

    for (i = 0; i < 16; i++) {
        effectSetDepth(1);
        effectSetDuration(-1);
        effectSetSpeed((s32)actor);
        effectSetCallback(effectActorOrbitFollowUpdate);
        effectCreateAtPosition(gPuffSprites[i % 3], 0.7f, actor->x, actor->y, actor->z);
    }
}

void effectSpawnRingBursts(Actor *actor, f32 radius, f32 arcHeight, s32 moveSpeed) {
    s32 i;

    for (i = 0; i < 3; i++) {
        effectSetDepth(1);
        effectSetDuration(-1);
        effectSetSpeed((s32)actor);
        effectSetCallback(effectArcAroundActorUpdate);
        effectArcMotionInit(effectCreateAtPosition(gPuffSprites[i], 0.7f, actor->x, actor->y, actor->z), 1, i * 1365.3334f, radius, arcHeight, moveSpeed);
    }
    for (i = 0; i < 3; i++) {
        effectSetDepth(1);
        effectSetDuration(-1);
        effectSetSpeed((s32)actor);
        effectSetCallback(effectArcAroundActorUpdate);
        effectArcMotionInit(effectCreateAtPosition(gPuffSprites[i], 0.7f, actor->x, actor->y, actor->z), 0, i * 1365.3334f, radius, arcHeight, moveSpeed);
    }
}

void effectSpawnBurstParticleCluster(Actor *actor) {
    s32 i;

    for (i = 0; i < 30; i++) {
        effectSetDepth(1);
        effectSetDuration(1);
        effectSetCallback(effectBurstParticleUpdate);
        effectSetStartDelay(i / 7);
        effectCreateAtPosition(gPuffSprites[i % 3], 1.4f, actor->x, actor->y + 10.0f, actor->z);
    }
}

void effectSpawnParticleRingAtPosition(f32 posX, f32 posY, f32 posZ, s32 speed) {
    s32 i;
    s32 shift;
    s32 count;

    count = (gMultiplayerReducedEffects != 0) ? 3 : 16;
    shift = (gMultiplayerReducedEffects != 0) ? 0 : 2;

    for (i = 0; i < count; i++) {
        effectSetDepth(1);
        effectSetDuration(1);
        effectSetCallback(effectOrbitRiseUpdate);
        effectSetStartDelay(i >> shift);
        effectSetSpeed(speed);
        effectCreateAtPosition(gPuffSprites[i % 3], 0.5f, posX, posY, posZ);
    }
}

void effectSpawnChildAtNode(u8 node, s16 rotY, s16 rotZ) {
    actorSpawn(0x109, 0xC0);
    if (node) {
        actorGetNodePos(gCurrentActor, node, &gSpawnedActor->x, &gSpawnedActor->y, &gSpawnedActor->z);
    } else {
        gSpawnedActor->x = gCurrentActor->x;
        gSpawnedActor->y = gCurrentActor->y;
        gSpawnedActor->z = gCurrentActor->z;
    }
    gSpawnedActor->yaw = rotY;
    gSpawnedActor->roll = rotZ;
    gSpawnedActor->sub4->scaleY *= 0.01;
}

void effectActorGrowthTick(void) {
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->flags &= ~0x8000;
        gCurrentActor->flags |= 0x800000;
        gCurrentActor->tintR = 0xFF;
        gCurrentActor->tintG = ((randomNonNegative() >> 15) % 75) + 0xB4;
        gCurrentActor->tintB = 0x28;
        gCurrentActor->alpha = 0xFF;
    }
    if (gCurrentActor->sub4->scaleY > 1.0) {
        gCurrentActor->alpha -= 0x28;
        if (gCurrentActor->alpha < 0) {
            actorDespawn(gCurrentActor);
        }
    } else {
        gCurrentActor->sub4->scaleY *= 1.8;
        gCurrentActor->sub4->scaleX *= 1.1;
        gCurrentActor->sub4->scaleZ *= 1.1;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void effectSpawnActorBoneEffects(u8 effectType) {
    u8 startBone;
    s16 idx;
    u8 bone;

    startBone = ((gFrameCounter & 3) * 4) + 3;
    for (idx = 0; idx < 4; idx++) {
        if (startBone == 0x10) {
            bone = 0x14;
        } else if (startBone == 0x11) {
            bone = 0x15;
        } else {
            bone = startBone;
        }

        switch (effectType) {
        case BONE_FX_GREY_SPARKS_SKIP_LOW_BONES:
            if (bone < 10) {
                break;
            }
            /* fallthrough */
        case BONE_FX_GREY_SPARKS:
            effectSetFrameDelay(1);
            effectSetColor(0xB4, 0xB4, 0xB4, 0xC8);
            effectSpawnBoneDefault(gCurrentActor, bone, 2.0f, 0.0f, 0.0f, 0.0f, -0x78);
            break;

        case BONE_FX_FIRE_SKIP_LOW_BONES:
            if (bone < 10) {
                break;
            }
            /* fallthrough */
        case BONE_FX_FIRE:
            effectSetDepth(1);
            effectSetCallback(effectSinkBySpeedUpdate);
            effectSetSpeed(-0x3E8);
            effectSetColor(0xFF, 0xD7, 0x58, 0xFF);
            effectCreateAtActorBone(&gEffectSpriteFireBurst, (((randomNonNegative() >> 15) % 100) / 30.0) + 1.0, gCurrentActor, bone, EFFECT_ANCHOR_NONE);
            break;
        }
        startBone++;
    }
}

void effectScreenCenterFlash(void) {
    sfxPlayOnFreeSlot(0x2D4, 0x7FFF, 63.0f, 1.0f, 0, 0);
    effectSetDuration(0xC8);
    effectSetScreenSpace();
    effectSetCallback(effectGrowFadeUpdate);
    effectCreateAtPosition(&gEffectSpriteNoSign, 1.0f, 160.0f, 120.0f, -10.0f);
}

void actorSpawnAttachment(Actor *parent, f32 scaleMultiplier) {
    actorSpawn(0xB3, 0x5D);
    gSpawnedActor->flags |= 0x400;
    actorScriptStart(gSpawnedActor, 0x334);
    actorCopyPoseAndScale(gSpawnedActor, parent, parent->sub4->scaleY * scaleMultiplier);
}


void effectSpawnKongRing(void) {
    s32 boneIndex;
    f32 nodeX;
    f32 nodeY;
    f32 nodeZ;
    f32 baseScale;
    f32 spawnX;
    s16 angle;
    s32 i;

    angle = (randomNonNegative() >> 15) % 4096;
    baseScale = gCurrentActor->sub4->scaleY * (20.0 / 3.0);
    switch (gCurrentActor->actorType) {
    case ACTOR_PLAYER_DONKEY:
    case ACTOR_PLAYER_TINY:
        boneIndex = 15;
        break;
    case ACTOR_PLAYER_DIDDY:
    case ACTOR_PLAYER_LANKY:
    case ACTOR_PLAYER_CHUNKY:
        boneIndex = 13;
        break;
    default:
        return;
    }

    actorGetNodePos(gCurrentActor, boneIndex, &nodeX, &nodeY, &nodeZ);
    for (i = 0; i < 64; i++) {
        angle += (randomNonNegative() >> 15) % 1024;
        angle &= 0xFFF;
        effectSetFrameDelay(2);
        effectSetDepth(1);
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetSpeed(((((randomNonNegative() >> 15) % 0x7FFF) % 51) + 100) * baseScale);
        effectSetStartDelay(i * (1.0f / 3.0f));
        effectSetFlags(0x20);
        spawnX = (mathSinF(angle) * (baseScale * 18.0f)) + nodeX;
        effectCreateAtPosition(gPuffSprites[i % 3], baseScale * 0.3f, spawnX, nodeY, (mathCosF(angle) * (baseScale * 18.0f)) + nodeZ);
    }
}

void effectSpawnBoneSparkAttached(u8 bone) {
    effectSetDepth(1);
    effectCreateAtActorBone(&gSparkEffectSprite, 1.0f, gCurrentActor, bone, EFFECT_ANCHOR_NONE);
}

extern EffectGridAsset gEffectSpriteLightningArc;

void effectSpawnJointBeam(u8 minBoneA, u8 maxBoneA, u8 minBoneB, u8 maxBoneB) {
    f32 posAX;
    f32 posAY;
    f32 posAZ;
    f32 posBX;
    f32 posBY;
    f32 posBZ;
    f32 beamAngle;
    f32 screenAX;
    f32 screenAY;
    f32 screenBX;
    f32 screenBY;
    f32 screenDist;
    s16 sfxId;
    u8 boneA;
    u8 boneB;

    boneA = ((randomNonNegative() >> 15) % 0x7FFF) % ((maxBoneA - minBoneA) + 1) + minBoneA;
    boneB = ((randomNonNegative() >> 15) % 0x7FFF) % ((maxBoneB - minBoneB) + 1) + minBoneB;
    actorGetNodePos(gCurrentActor, boneA, &posAX, &posAY, &posAZ);
    actorGetNodePos(gCurrentActor, boneB, &posBX, &posBY, &posBZ);
    camProjectToScreen(posAX, posAY, posAZ, &screenAX, &screenAY, 0, 1.0f, 0);
    camProjectToScreen(posBX, posBY, posBZ, &screenBX, &screenBY, 0, 1.0f, 0);
    beamAngle = ((mathAngleBetweenPoints2D(screenBX, screenBY, screenAX, screenAY) * 360) / 4096) + 90;
    if (beamAngle < 270.0f) {
        beamAngle += 180.0f;
    }
    screenDist = sqrtf(((screenAX - screenBX) * (screenAX - screenBX)) + ((screenAY - screenBY) * (screenAY - screenBY)));
    effectSetDepth(1);
    effectSetDuration(1);
    effectSetSpeed(beamAngle);
    effectSetCallback(effectBeamRotateUpdate);
    effectCreateAtPosition(&gEffectSpriteLightningArc, screenDist * 0.008, (posAX + posBX) * 0.5, (posAY + posBY) * 0.5, (posAZ + posBZ) * 0.5);
    if (((randomNonNegative() >> 15) % 1000) & 1) {
        lightSetFlags(1);
        lightAdd(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0.0f, 0.0f, 0.0f, 150.0f, LIGHT_POINT, 150, 100, 255);
    }
    if ((gCurrentActor->actorType == ACTOR_ARMYDILLO) && (((randomNonNegative() >> 15) % 1000) >= 0x385)) {
        effectSpawnBoneSparkAttached((((randomNonNegative() >> 15) % 0x7FFF) % 10) + 13);
        sfxId = (((randomNonNegative() >> 15) % 1000) >= 501) ? 0x8A : 0xA1;
        sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, sfxId, 0xFF, 0x7F, 0x28, 0, 0.3f, 0);
    }
}

void effectShowBananaMedalIcon(void) {
    sfxPlayOnFreeSlot(0xF2, 0x7FFF, 63.0f, 1.0f, 0, 0);
    sfxAllocateChannel(0x97, 1.0f);
    effectSetDuration(0xC8);
    effectSetScreenSpace();
    effectSetCallback(effectGrowFadeUpdate);
    effectCreateAtPosition(&gEffectSpriteBananaMedal, 1.0f, 160.0f, 120.0f, -10.0f);
}

void effectShowCrownIcon(void) {
    sfxPlayOnFreeSlot(0xF2, 0x7FFF, 63.0f, 1.0f, 0, 0);
    sfxAllocateChannel(0x97, 1.0f);
    effectSetDuration(0xC8);
    effectSetScreenSpace();
    effectSetCallback(effectGrowFadeUpdate);
    effectCreateAtPosition(&gCrownSprite, 1.0f, 160.0f, 120.0f, -10.0f);
}
