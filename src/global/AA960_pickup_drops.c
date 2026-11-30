#include "common.h"
#include "actor.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/127B00_path_playback.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/61AA0_render_caches.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/8D3E0_actor_list.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/CC800_player_setup.h"
#include "proto/global/F9450_grid_nodes.h"
#include "proto/global/FCCD0_slot_queue.h"

enum DropBounceExpireState {
    DROP_BOUNCE_IDLE = 0,
    DROP_BOUNCE_LAUNCH = 1,
    DROP_BOUNCE_BOUNCING = 2,
    DROP_BOUNCE_EXPIRE_COUNTDOWN = 3,
    DROP_BOUNCE_FADE_OUT = 4,
    DROP_BOUNCE_START_EXPIRY = 25,
    DROP_BOUNCE_LAUNCH_PERSISTENT = 99,
    DROP_BOUNCE_RESTING = 100
};

enum BounceFadeInSpinState {
    BOUNCE_FADE_IDLE = 0,
    BOUNCE_FADE_LAUNCH_FORWARD = 1,
    BOUNCE_FADE_LAUNCH_UP = 2,
    BOUNCE_FADE_BOUNCING = 3,
    BOUNCE_FADE_LAUNCH_HIGH_FAR = 4,
    BOUNCE_FADE_LAUNCH_HOP = 5,
    BOUNCE_FADE_LAUNCH_ARC = 6,
    BOUNCE_FADE_RESTING = 100
};

typedef struct SfxTableEntry {
    /* 0x0 */ u16 actorType;
    /* 0x2 */ s16 spawnType;
    /* 0x4 */ u8 sfxId;
    /* 0x5 */ u8 spawnCount;
} SfxTableEntry; /* size = 6 */

// Seven sprite assets the sparkle actor picks from at random.
typedef struct SparkleSpriteTable {
    EffectGridAsset *sprites[7];
} SparkleSpriteTable;

// This TU's .data (0x80750400-0x807504D8 + 8-byte TU pad), in address order; the sparkle sprites are
// sprite sheets of 124780.c, and D_807504D4 is unreferenced.
SfxTableEntry gActorSpawnSfxTable[27] = {
    { 0xB2, 0x2F, 0x2F, 1 },
    { 0xCD, 0x2F, 0x2F, 1 },
    { 0xD0, 0x34, 0, 3 },
    { 0xD1, 0x33, 0, 1 },
    { 0x3, 0x35, 0, 3 },
    { 0xF1, 0x4E, 0x4C, 1 },
    { 0xF2, 0x4B, 0x4C, 1 },
    { 0xF3, 0x4D, 0x4C, 1 },
    { 0xF4, 0x4F, 0x4C, 1 },
    { 0xF5, 0x4C, 0x4C, 1 },
    { 0xBB, 0x34, 0, 3 },
    { 0xEE, 0x2F, 0x2F, 1 },
    { 0xEB, 0x2F, 0x2F, 2 },
    { 0x123, 0x2F, 0x2F, 2 },
    { 0xB7, 0x2F, 0x2F, 1 },
    { 0xCE, 0x2F, 0x2F, 1 },
    { 0x105, 0x2F, 0x2F, 1 },
    { 0x11D, 0x2F, 0x2F, 1 },
    { 0x10F, 0x2F, 0x2F, 1 },
    { 0x10E, 0x2F, 0x2F, 1 },
    { 0x10D, 0x2F, 0x2F, 1 },
    { 0xE0, 0x2F, 0x2F, 1 },
    { 0x106, 0x2F, 0x2F, 1 },
    { 0x121, 0x2F, 0x2F, 1 },
    { 0xB6, 0x2F, 0x2F, 1 },
    { 0xAF, 0x2F, 0x2F, 1 },
    { 0, 0, 0, 0 },
};
extern EffectGridAsset gEffectSpriteNotePairYellow, gEffectSpriteNoteYellow, gEffectSpriteNoteGreen, gEffectSpriteNotePairPink, gEffectSpriteNotePairRed, gEffectSpriteNoteRed, gEffectSpriteNotePairPaleBlue;
SparkleSpriteTable sSparkleSprites = { {
    &gEffectSpriteNotePairYellow, &gEffectSpriteNoteYellow, &gEffectSpriteNoteGreen, &gEffectSpriteNotePairPink, &gEffectSpriteNotePairRed, &gEffectSpriteNoteRed, &gEffectSpriteNotePairPaleBlue,
} };
f32 sShrinkRate = 1.2f;
f32 sShrinkFrames = 30.0f;
u8 sShrinkBone = 0;
u8 sShrinkStartAlpha = 70;
u8 sShrinkAlphaStep = 0;
f32 D_807504D4 = 14.0f;

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;
extern u32 gGlobalCutsceneFlags;
extern u8 gPlayerCount;

extern EffectGridAsset gEffectSpriteOrange;
extern EffectGridAsset gEffectSpriteCrystal;
extern EffectGridAsset gEffectSpriteBananaBlue;
extern EffectGridAsset gEffectSpriteBananaYellow;
extern EffectGridAsset gEffectSpriteMelonSlice;
extern EffectGridAsset gEffectSpriteCrate;
extern EffectGridAsset gEffectSpriteDkCoin;
extern EffectGridAsset gEffectSpriteBlueprintBlue;
extern EffectGridAsset gEffectSpriteBlueprintRed;
extern EffectGridAsset gEffectSpriteBlueprintGreen;
extern EffectGridAsset gEffectSpriteBlueprintYellow;
extern EffectGridAsset gEffectSpriteBlueprintPurple;
extern EffectGridAsset gEffectSpriteQuestionMark;
extern EffectGridAsset gEffectSpriteRainbowCoin;


void sfxSpawnTableNodes(Actor *actor) {
    s32 i;
    s32 found;
    s32 j;
    s16 yawStep;
    s16 yaw;

    i = 0;
    found = 0;
    yaw = 0;
    if (gPlayerCount >= 2) {
        return;
    }
    if (gGlobalOverlayFlags & 0x4000) {
        return;
    }
    while (found == 0 && gActorSpawnSfxTable[i].actorType != 0) {
        if (gActorSpawnSfxTable[i].actorType == actor->actorType) {
            found = 1;
        } else {
            i++;
        }
    }
    if (found == 0) {
        return;
    }
    if (gActorSpawnSfxTable[i].sfxId != 0) {
        sfxAllocateChannel(gActorSpawnSfxTable[i].sfxId, 1.0f);
    }
    yawStep = 0xFFF / gActorSpawnSfxTable[i].spawnCount;
    for (j = 0; j < gActorSpawnSfxTable[i].spawnCount; j++) {
        actorSpawnNodeEntryScaled(gActorSpawnSfxTable[i].spawnType, actor->x, actor->y, actor->z, yaw, 1, -1, 0);
        yaw += yawStep;
    }
}

// spawnData of the bouncing pickups (actorDropBounceExpireUpdate, actorBounceFadeInSpinUpdate):
// the 8-float customData record actorSpawnNodeEntryScaled fills and actorListSpawnNodeInternal copies.
typedef struct BounceSpawnConfig {
    /* 0x00 */ f32 initialState;
    /* 0x04 */ f32 yaw;
    /* 0x08 */ f32 flagId;
    /* 0x0C */ f32 padC[5];
} BounceSpawnConfig; /* size = 0x20 */

void actorSpawnNodeEntryScaled(s16 actorType, f32 x, f32 y, f32 z, s32 yaw, s32 initialState, s32 flagId, Actor *extraParam) {
    s32 pad;
    BounceSpawnConfig config;
    f32 scale;

    scale = 0.15f;
    if (gGlobalCutsceneFlags & 0x10) {
        scale *= 2.0f;
    }
    config.initialState = (u8)initialState;
    config.yaw = (s16)yaw;
    config.flagId = (s16)flagId;
    actorListSpawnNodeEntry(actorType, x, y, z, 0, scale, extraParam, &config);
}

void effectSpawnAttachedSprite(DropBounceState *state, void *spriteAsset, f32 scale) {
    if (gGlobalCutsceneFlags & 0x10) {
        scale *= 2.0f;
    }
    effectSetDuration(-1);
    effectSetDepth(1);
    effectSetFrameDelay(2);
    state->sprite = effectCreateAtActorBone(spriteAsset, scale * 0.35, gCurrentActor, 1, EFFECT_ANCHOR_ACTOR_BONE);
}

void actorHealthDropUpdate(void) {
    DropBounceState *state = gCurrentActor->customState;

    actorDropBounceExpireUpdate(4.5f);
    if (!(gCurrentActor->flags & 0x10)) {
        effectSpawnAttachedSprite(state, &gEffectSpriteMelonSlice, 1.0f);
    }
}

void actorAbilityEnergyDropUpdate(void) {
    DropBounceState *state = gCurrentActor->customState;

    actorDropBounceExpireUpdate(4.5f);
    if (!(gCurrentActor->flags & 0x10)) {
        effectSpawnAttachedSprite(state, &gEffectSpriteCrystal, 1.0f);
    }
}

void effectSpawnAttachedSpriteColored(void *spriteAsset, s32 characterId) {
    DropBounceState *state = gCurrentActor->customState;

    actorDropBounceExpireUpdate(4.5f);
    if (!(gCurrentActor->flags & 0x10)) {
        if (characterId != gPrimaryPlayerActor->actorType) {
            effectSetColor(0xFF, 0xFF, 0xFF, 0x64);
        }
        effectSpawnAttachedSprite(state, spriteAsset, 1.0f);
    }
}

void effectSpawnAttachedSpriteColoredType3(void) {
    effectSpawnAttachedSpriteColored(&gEffectSpriteBlueprintRed, 3);
}

void effectSpawnAttachedSpriteColoredType6(void) {
    effectSpawnAttachedSpriteColored(&gEffectSpriteBlueprintGreen, 6);
}

void effectSpawnAttachedSpriteColoredType4(void) {
    effectSpawnAttachedSpriteColored(&gEffectSpriteBlueprintBlue, 4);
}

void effectSpawnAttachedSpriteColoredType2(void) {
    effectSpawnAttachedSpriteColored(&gEffectSpriteBlueprintYellow, 2);
}

void effectSpawnAttachedSpriteColoredType5(void) {
    effectSpawnAttachedSpriteColored(&gEffectSpriteBlueprintPurple, 5);
}

void actorAmmoCrateDropUpdate(void) {
    DropBounceState *state = gCurrentActor->customState;

    actorDropBounceExpireUpdate(4.5f);
    if (!(gCurrentActor->flags & 0x10)) {
        effectSetScale(-0.35f, 0.35f);
        effectSpawnAttachedSprite(state, &gEffectSpriteCrate, 1.0f);
    }
}

void actorThrowAmmoDropUpdate(void) {
    DropBounceState *state = gCurrentActor->customState;

    actorDropBounceExpireUpdate(4.5f);
    if (!(gCurrentActor->flags & 0x10)) {
        effectSpawnAttachedSprite(state, &gEffectSpriteOrange, 1.0f);
    }
}

void actorMinigameCoinDropUpdate(void) {
    DropBounceState *state = gCurrentActor->customState;

    actorDropBounceExpireUpdate(4.5f);
    if (!(gCurrentActor->flags & 0x10)) {
        if ((gGlobalOverlayFlags & 0x80000) || (gGlobalOverlayFlags & 0x2000)) {
            gCurrentActor->dropMode = 1;
        }
        effectSpawnAttachedSprite(state, &gEffectSpriteDkCoin, 1.0f);
    }
}

void effectSpawnA6230Wrapper(void) {
    actorMinigameCoinDropUpdate();
}

void actorRandomEffectDropUpdate(void) {
    DropBounceState *state = gCurrentActor->customState;

    actorDropBounceExpireUpdate(4.5f);
    if (!(gCurrentActor->flags & 0x10)) {
        effectSetColor(0xFF, 0xFF, 0, 0xFF);
        effectSpawnAttachedSprite(state, &gEffectSpriteQuestionMark, 1.5f);
    }
}

void actorOpponentKnockbackDropUpdate(void) {
    DropBounceState *state = gCurrentActor->customState;

    actorDropBounceExpireUpdate(4.5f);
    if (!(gCurrentActor->flags & 0x10)) {
        effectSpawnAttachedSprite(state, &gEffectSpriteBananaBlue, 1.0f);
    }
}

void actorSpeedBoostDropUpdate(void) {
    DropBounceState *state = gCurrentActor->customState;

    actorDropBounceExpireUpdate(4.5f);
    if (!(gCurrentActor->flags & 0x10)) {
        effectSpawnAttachedSprite(state, &gEffectSpriteBananaYellow, 1.0f);
    }
}

void actorLargeDropUpdate(void) {
    DropBounceState *state = gCurrentActor->customState;

    actorDropBounceExpireUpdate(12.0f);
    if (!(gCurrentActor->flags & 0x10)) {
        effectSpawnAttachedSprite(state, &gEffectSpriteRainbowCoin, 2.0f);
    }
}

extern EffectGridAsset gEffectSpriteCoinRed;
extern EffectGridAsset gEffectSpriteCoinGreen;
extern EffectGridAsset gEffectSpriteCoinBlue;
extern EffectGridAsset gEffectSpriteCoinYellow;
extern EffectGridAsset gEffectSpriteCoinPurple;

void actorKongDropUpdate(void) {
    DropBounceState *state;
    void *anim;

    state = gCurrentActor->customState;
    actorDropBounceExpireUpdate(4.5f);
    if (!(gCurrentActor->flags & 0x10)) {
        switch (gPrimaryPlayerActor->actorType) {
        case ACTOR_PLAYER_DIDDY:
            anim = &gEffectSpriteCoinRed;
            break;
        case ACTOR_PLAYER_DONKEY:
            anim = &gEffectSpriteCoinYellow;
            break;
        case ACTOR_PLAYER_LANKY:
            anim = &gEffectSpriteCoinBlue;
            break;
        case ACTOR_PLAYER_CHUNKY:
            anim = &gEffectSpriteCoinGreen;
            break;
        case ACTOR_PLAYER_TINY:
            anim = &gEffectSpriteCoinPurple;
            break;
        }
        effectSpawnAttachedSprite(state, anim, 1.0f);
        if (gCurrentActor->state == DROP_BOUNCE_LAUNCH_PERSISTENT) {
            gCurrentActor->state = DROP_BOUNCE_LAUNCH;
            gCurrentActor->dropMode = 2;
        }
    }
}

extern EffectGridAsset gEffectSpriteBananaBunchGreen;
extern EffectGridAsset gEffectSpriteBananaBunchRed;
extern EffectGridAsset gEffectSpriteBananaBunchBlue;
extern EffectGridAsset gEffectSpriteBananaBunchYellow;
extern EffectGridAsset gEffectSpriteBananaBunchPurple;

void actorKongDropPersistentUpdate(void) {
    DropBounceState *state;
    void *anim;

    state = gCurrentActor->customState;
    actorDropBounceExpireUpdate(4.5f);
    if (!(gCurrentActor->flags & 0x10)) {
        switch (gPrimaryPlayerActor->actorType) {
        case ACTOR_PLAYER_DIDDY:
            anim = &gEffectSpriteBananaBunchRed;
            break;
        case ACTOR_PLAYER_DONKEY:
            anim = &gEffectSpriteBananaBunchYellow;
            break;
        case ACTOR_PLAYER_LANKY:
            anim = &gEffectSpriteBananaBunchBlue;
            break;
        case ACTOR_PLAYER_CHUNKY:
            anim = &gEffectSpriteBananaBunchGreen;
            break;
        case ACTOR_PLAYER_TINY:
            anim = &gEffectSpriteBananaBunchPurple;
            break;
        }
        effectSpawnAttachedSprite(state, anim, 1.0f);
    }
}

extern s16 sBounceMinSpeedY;

void actorDropBounceExpireUpdate(f32 floorOffset) {
    DropBounceState *state;

    state = gCurrentActor->customState;
    if (gGlobalCutsceneFlags & 0x10) {
        floorOffset *= 2.0f;
    }
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->state = (s32)((BounceSpawnConfig *)gCurrentActor->spawnData)->initialState;
        gCurrentActor->moveYaw = ((BounceSpawnConfig *)gCurrentActor->spawnData)->yaw;
        gCurrentActor->yaw = gCurrentActor->moveYaw;
        actorAppendModelSubNode(gCurrentActor, 0.0f, 0.0f, 0.0f, -1);
        state->bounceCount = 0;
        state->collectable = 0;
        state->flagId = ((BounceSpawnConfig *)gCurrentActor->spawnData)->flagId;
        gCurrentActor->arcSpeedCap = 0x270F;
    }
    if (gActorGlobalState.notifyReceived != 0) {
        gCurrentActor->state = gActorGlobalState.notifyValue[0];
    }
    actorUpdatePrevContactFlags(gCurrentActor);
    if (gCurrentActor->hasArcBounds != 0) {
        if (actorAngleInArc(gCurrentActor, gCurrentActor->moveYaw) == 0) {
            s16 midYaw;
            s16 backYaw;
            s16 delta;

            midYaw = mathAngleArcMidpoint(gCurrentActor->arcYawMin, gCurrentActor->arcYawMax);
            backYaw = (gCurrentActor->moveYaw + 0x800) & 0xFFF;
            delta = midYaw - backYaw;
            gCurrentActor->moveYaw = midYaw + delta;
        }
    }
    switch (gCurrentActor->state) {
    case DROP_BOUNCE_IDLE:
        break;
    case DROP_BOUNCE_LAUNCH:
        gCurrentActor->collisionMode = 0x1C;
        actorSetCollisionRadius(gCurrentActor, 60.0f);
        actorAppendModelNode(gCurrentActor, 0.0f, 0.0f, 0.0f, 50.0f, -1);
        actorAppendModelSubNode(gCurrentActor, 0.0f, 0.0f, 0.0f, -1);
        gCurrentActor->speedY = ((randomLcgNext() / 10000) % 200) * 0.5 + 220.0 - 50.0;
        if (!(gGlobalOverlayFlags & 0x4000) && ((gCurrentActor->actorType < 0x4B) || (gCurrentActor->actorType >= 0x50))) {
            gCurrentActor->speedXZ = 30.0f;
        }
        gCurrentActor->state++;
    case DROP_BOUNCE_BOUNCING:
        actorApplyVelocity(gCurrentActor);
        actorUpdateFloorContactAndTilt(gCurrentActor, floorOffset);
        gCurrentActor->speedY -= 20.0f;
        if (gCurrentActor->speedY < sBounceMinSpeedY) {
            gCurrentActor->speedY = sBounceMinSpeedY;
        }
        if ((gCurrentActor->contactFlags & 1) && !(gCurrentActor->prevContactFlags & 1)) {
            switch (state->bounceCount) { // NUMERIC: landings so far (bounceCount: 0 at drop, incremented after each landing)
            case 0:
                if (gCurrentActor->dropMode != 1) {
                    state->collectable = 1;
                }
                gCurrentActor->speedY = 150.0f;
                break;
            case 1:
                gCurrentActor->speedY = 100.0f;
                break;
            case 2:
                gCurrentActor->speedY = 50.0f;
                break;
            case 3:
                gCurrentActor->speedXZ = 0.0f;
                gCurrentActor->speedY = 0.0f;
                if (gCurrentActor->actorType == 0x8C) {
                    state->collectable = 1;
                }
                if (gCurrentActor->actorType != 0x6E && gCurrentActor->actorType != 0x8C && !(gGlobalOverlayFlags & 0x4000) && gCurrentActor->dropMode != 2) {
                    state->expireTimer = 0x64;
                    gCurrentActor->state = DROP_BOUNCE_EXPIRE_COUNTDOWN;
                } else {
                    gCurrentActor->state = DROP_BOUNCE_RESTING;
                }
                break;
            }
            switch (gCurrentActor->actorType) {
            case ACTOR_THROW_AMMO_DROP:
                sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0xF5, gCurrentActor->speedY + 105.0f, 0x7F, 0x1E);
                break;
            case ACTOR_MINIGAME_COIN_DROP:
                if (state->bounceCount == 0) {
                    sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x1D1, 0xFF, 0x7F, 0xA);
                }
                break;
            default:
                sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 1, gCurrentActor->speedY + 105.0f, 0x7F, 0x14);
                break;
            }
            state->bounceCount++;
        }
        break;
    case DROP_BOUNCE_EXPIRE_COUNTDOWN:
        if (camIsCutsceneActive() == 0) {
            state->expireTimer--;
        }
        if (state->expireTimer == 0) {
            gCurrentActor->state = DROP_BOUNCE_FADE_OUT;
        }
        break;
    case DROP_BOUNCE_FADE_OUT:
        state->sprite->alpha -= 5;
        if (state->sprite->alpha < 0xA) {
            if ((gGlobalOverlayFlags & 0x10000) && actorTypeIsRespawnPickup(gCurrentActor->actorType) != 0) {
                delayedSpawnQueueAddActor(gCurrentActor->actorType, 0x258, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
            }
            actorDespawn(gCurrentActor);
        }
        break;
    case DROP_BOUNCE_START_EXPIRY:
        state->expireTimer = 0x64;
        gCurrentActor->state = DROP_BOUNCE_EXPIRE_COUNTDOWN;
        state->collectable = 1;
        break;
    }
}

// customState of the fade-in spinning bouncers (actorBounceFadeInSpinUpdate, actorUpdateSfxAndGround).
typedef struct BounceFadeState {
    /* 0x0 */ u8 bounceCount;
    /* 0x1 */ u8 collectable;
    /* 0x2 */ u8 pad2[6];
    /* 0x8 */ u16 fadeInFrames;
    /* 0xA */ s16 flagId;
} BounceFadeState;

// customState of the path-following collectibles (actorPathCollectibleUpdate).
typedef struct PathCollectibleState {
    /* 0x0 */ u8 pathId;
    /* 0x1 */ u8 pathSpeed;
    /* 0x2 */ s8 pathHandle;
    /* 0x3 */ u8 pad3[1];
    /* 0x4 */ u16 bobAngle;
    /* 0x6 */ s16 collectedFlag;
} PathCollectibleState;

extern s16 sBounceFadeLaunchSpeedXZ;
extern f32 sBounceFadeGravity;


void actorBounceFadeInSpinUpdate(u8 fadeAlpha) {
    BounceFadeState *state;
    s16 volume;

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->flags |= 0x801000;
        gCurrentActor->tintR = 0xFF;
        gCurrentActor->tintG = 0xFF;
        gCurrentActor->tintB = 0xFF;
        gCurrentActor->flags &= ~0x8000;
        gCurrentActor->state = (s32)((BounceSpawnConfig *)gCurrentActor->spawnData)->initialState;
        gCurrentActor->moveYaw = ((BounceSpawnConfig *)gCurrentActor->spawnData)->yaw;
        gCurrentActor->yaw = gCurrentActor->moveYaw;
        state->bounceCount = 0;
        state->collectable = 1;
        state->flagId = ((BounceSpawnConfig *)gCurrentActor->spawnData)->flagId;
        gCurrentActor->arcSpeedCap = 0x270F;
        playerAddHealthDelta(0, 0x40);
    }
    if (state->fadeInFrames < 30.0f) {
        state->fadeInFrames++;
    }
    gCurrentActor->alpha = state->fadeInFrames * 0.033333335f * 255.0f;
    if (gActorGlobalState.notifyReceived != 0) {
        gCurrentActor->state = gActorGlobalState.notifyValue[0];
    }
    actorUpdatePrevContactFlags(gCurrentActor);
    if (gCurrentActor->hasArcBounds != 0 && actorAngleInArc(gCurrentActor, gCurrentActor->moveYaw) == 0) {
        s16 midYaw = mathAngleArcMidpoint(gCurrentActor->arcYawMin, gCurrentActor->arcYawMax);
        s16 backYaw = (gCurrentActor->moveYaw + 0x800) & 0xFFF;
        s16 delta = midYaw - backYaw;

        gCurrentActor->moveYaw = midYaw + delta;
    }
    if (gCurrentActor->state == BOUNCE_FADE_LAUNCH_FORWARD || gCurrentActor->state == BOUNCE_FADE_LAUNCH_UP || gCurrentActor->state == BOUNCE_FADE_LAUNCH_HIGH_FAR
        || gCurrentActor->state == BOUNCE_FADE_LAUNCH_HOP || gCurrentActor->state == BOUNCE_FADE_LAUNCH_ARC) {
        gCurrentActor->collisionMode = 0x1C;
        actorSetCollisionRadius(gCurrentActor, 60.0f);
        actorAppendModelNode(gCurrentActor, 0.0f, 0.0f, 0.0f, 50.0f, -1);
        actorAppendModelSubNode(gCurrentActor, 0.0f, 0.0f, 0.0f, -1);
        switch (gCurrentActor->state) {
        case BOUNCE_FADE_LAUNCH_FORWARD:
            gCurrentActor->speedXZ = sBounceFadeLaunchSpeedXZ;
            gCurrentActor->speedY = 0.0f;
            break;
        case BOUNCE_FADE_LAUNCH_UP:
            gCurrentActor->speedY = 2000.0f;
            break;
        case BOUNCE_FADE_LAUNCH_HIGH_FAR:
            gCurrentActor->speedXZ = 1500.0f;
            gCurrentActor->speedY = 4000.0f;
            break;
        case BOUNCE_FADE_LAUNCH_HOP:
            gCurrentActor->speedXZ = 200.0f;
            gCurrentActor->speedY = 2000.0f;
            break;
        case BOUNCE_FADE_LAUNCH_ARC:
            gCurrentActor->speedXZ = 1000.0f;
            gCurrentActor->speedY = 2000.0f;
            break;
        }
        gCurrentActor->state = BOUNCE_FADE_BOUNCING;
    }
    switch (gCurrentActor->state) {
    case BOUNCE_FADE_IDLE:
        break;
    case BOUNCE_FADE_BOUNCING:
        actorApplyVelocity(gCurrentActor);
        actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
        gCurrentActor->speedY += sBounceFadeGravity;
        if (gCurrentActor->speedY < sBounceMinSpeedY) {
            gCurrentActor->speedY = sBounceMinSpeedY;
        }
        if ((gCurrentActor->contactFlags & 1) && !(gCurrentActor->prevContactFlags & 1)) {
            volume = 0xC8;
            switch (state->bounceCount) { // NUMERIC: landings so far (bounceCount: 0 at drop, incremented after each landing)
            case 0:
                gCurrentActor->speedY = 1600.0f;
                gCurrentActor->speedXZ /= 2;
                break;
            case 1:
                gCurrentActor->speedY = 1200.0f;
                gCurrentActor->speedXZ /= 2;
                volume = 0x64;
                break;
            case 2:
                gCurrentActor->speedY = 800.0f;
                gCurrentActor->speedXZ /= 2;
                volume = 0x46;
                break;
            case 3:
                gCurrentActor->speedXZ = 0.0f;
                gCurrentActor->speedY = 0.0f;
                volume = 0x1E;
                if (fadeAlpha != 0) {
                    gCurrentActor->state = BOUNCE_FADE_RESTING;
                }
                break;
            }
            if (gCurrentActor->actorType == ACTOR_DK_KEY) {
                sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x2A1, volume, 0x7F, 0, 0, 0.0f, 0);
            }
            state->bounceCount++;
        }
        break;
    case BOUNCE_FADE_RESTING:
        break;
    }
    gCurrentActor->yaw += 0x72;
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void actorBounceFadeInSpinUpdateType1(void) {
    actorBounceFadeInSpinUpdate(1);
}


void actorUpdateSfxAndGround(void) {
    BounceFadeState *state;

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->renderFlags |= 4;
        gCurrentActor->flags |= 0x400;
        effectSpawnBurstParticleCluster(gCurrentActor);
    }
    if (state->fadeInFrames == 1) {
        sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x73, 0xFF, 0x7F, 1, 0, 0.0f, 0);
        sfxAllocateChannel(0x3B, 0.7f);
    } else if (state->fadeInFrames == 0xA) {
        sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x19C, 0xB4, 0x7F, 1, 0, 0.0f, 0);
    }
    actorBounceFadeInSpinUpdate(0);
    if (gCurrentActor->y < gCurrentActor->waterY) {
        gCurrentActor->speedXZ = 0.0f;
        gCurrentActor->y = gCurrentActor->waterY;
        gCurrentActor->speedY = gCurrentActor->accelY;
    }
    billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0x1E, 0x1E, 1, 0x96, 0x78, 0, 1.0f);
}


void actorSpawnRingBurstAndUpdate(void) {
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->flags |= 0x400;
        effectSpawnRingBursts(gCurrentActor, 20.0f, 40.0f, 0x1E);
        gCurrentActor->floorY = 99999.0f;
        actorUpdateFloorContactAndTilt(gCurrentActor, 0);
    }
    actorBounceFadeInSpinUpdate(0);
    if (gCurrentActor->floorY != 99999.0f) {
        billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0x19, 0x19, 1, 0x96, 0x78, 0, 1.0f);
    }
}



// spawnData of the path-following collectibles.
typedef struct PathCollectibleConfig {
    s32 pathId;
    s32 pathSpeed;
} PathCollectibleConfig;

void actorPathCollectibleUpdate(void *spriteAsset) {
    PathCollectibleState *state;
    s16 unlockFlag;
    s32 otherKong;
    s32 unlocked;

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        if (gCurrentActor->actorType == ACTOR_KROOL_BANANA_BALLOON) {
            state->collectedFlag = -1;
        } else {
            state->collectedFlag = actorListLookupEntry(actorListFindIdByActor(gCurrentActor));
        }
        if (state->collectedFlag != -1 && flagGet(state->collectedFlag, 0) != 0) {
            actorDespawn(gCurrentActor);
            return;
        }
        actorAppendModelSubNode(gCurrentActor, 0.0f, 0.0f, 0.0f, -1);
        actorSetCollisionRadius(gCurrentActor, 175.0f);
        actorAppendModelNode(gCurrentActor, 0.0f, 12.0f, 0.0f, 80.0f, -1);
        state->pathId = ((PathCollectibleConfig *)gCurrentActor->spawnData)->pathId;
        state->pathSpeed = ((PathCollectibleConfig *)gCurrentActor->spawnData)->pathSpeed;
        state->pathHandle = pathPlaybackStart(gCurrentActor, state->pathId, 0, 0.0f, 0.0f, 0.0f, 0);
        if (state->pathHandle != -1) {
            pathPlaybackSetLooping(state->pathHandle, 1);
            pathPlaybackSetSpeed(state->pathHandle, state->pathSpeed);
            pathPlaybackSetLoopLimit(state->pathHandle, -1);
            pathPlaybackSetActive(state->pathHandle, 1);
        }
        state->bobAngle = 0;
    } else {
        if (state->pathHandle != -1) {
            pathPlaybackAdvance(state->pathHandle);
            pathPlaybackGetPosition(state->pathHandle, &gCurrentActor->x, &gCurrentActor->y, &gCurrentActor->z);
        }
        gCurrentActor->y += 5.0 * mathSinF(state->bobAngle);
        state->bobAngle = (state->bobAngle + 0x50) & 0xFFF;
        if (gGameFrameCounter % 0x18 == 0) {
            switch (gCurrentActor->actorType) {
            case ACTOR_DIDDY_BANANA_BALLOON:
                unlockFlag = 6;
                break;
            case ACTOR_CHUNKY_BANANA_BALLOON:
                unlockFlag = 0x75;
                break;
            case ACTOR_TINY_BANANA_BALLOON:
                unlockFlag = 0x42;
                break;
            case ACTOR_LANKY_BANANA_BALLOON:
                unlockFlag = 0x46;
                break;
            default:
                unlockFlag = -1;
                break;
            }
            unlocked = (unlockFlag == -1 || flagGet(unlockFlag, 0) != 0) ? 1 : 0;
            if (unlocked != 0) {
                effectSetDepth(1);
                otherKong = 1;
                if (gCurrentActor->actorType == ACTOR_KROOL_BANANA_BALLOON) {
                    otherKong = 0;
                } else if (gPrimaryPlayerActor->actorType == ACTOR_PLAYER_DIDDY && gCurrentActor->actorType == ACTOR_DIDDY_BANANA_BALLOON) {
                    otherKong = 0;
                } else if (gPrimaryPlayerActor->actorType == ACTOR_PLAYER_CHUNKY && gCurrentActor->actorType == ACTOR_CHUNKY_BANANA_BALLOON) {
                    otherKong = 0;
                } else if (gPrimaryPlayerActor->actorType == ACTOR_PLAYER_TINY && gCurrentActor->actorType == ACTOR_TINY_BANANA_BALLOON) {
                    otherKong = 0;
                } else if (gPrimaryPlayerActor->actorType == ACTOR_PLAYER_LANKY && gCurrentActor->actorType == ACTOR_LANKY_BANANA_BALLOON) {
                    otherKong = 0;
                } else if (gPrimaryPlayerActor->actorType == ACTOR_PLAYER_DONKEY && gCurrentActor->actorType == ACTOR_DONKEY_BANANA_BALLOON) {
                    otherKong = 0;
                }
                if (otherKong != 0) {
                    effectSetColor(0xFF, 0xFF, 0xFF, 0x96);
                } else {
                    effectSetCallback(&effectProximityFadeUpdate);
                    effectSetSpeed(0x226);
                }
                effectSetFlags(4);
                effectSetFrameDelay(3);
                effectCreateAtActorBone(spriteAsset, 0.8f, gCurrentActor, 1, EFFECT_ANCHOR_ACTOR_BONE);
                gCurrentActor->collisionMode = 2;
            } else {
                gCurrentActor->collisionMode = 1;
            }
        }
        if (gActorGlobalState.bossFightPhase == 4) {
            effectSpawnBurstParticleCluster(gCurrentActor);
            sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x2BF, 0xFF, 0x7F, 0x1E, 0, 0.0f, 0);
            actorDespawn(gCurrentActor);
            if (gCurrentActor->actorType == ACTOR_KROOL_BANANA_BALLOON) {
                spawnNodesSendVolumeTrigger(3, 1, 0x27, 0, 0);
            } else {
                if (state->collectedFlag != -1) {
                    flagSet(state->collectedFlag, 1, 0);
                }
                slotQueueUpdate(SLOT_COLORED_BANANAS, 0, 0);
                slotQueueAddValue(SLOT_COLORED_BANANAS, 0, 0xA);
            }
        }
    }
}

extern EffectGridAsset gEffectSpriteBananaBalloonRed;
void actorPathCollectibleUpdateFBC(void) {
    actorPathCollectibleUpdate(&gEffectSpriteBananaBalloonRed);
}

extern EffectGridAsset gEffectSpriteBananaBalloonGreen;

void actorPathCollectibleUpdateF98(void) {
    actorPathCollectibleUpdate(&gEffectSpriteBananaBalloonGreen);
}

extern EffectGridAsset gEffectSpriteBananaBalloonPurple;

void actorPathCollectibleUpdate1028(void) {
    actorPathCollectibleUpdate(&gEffectSpriteBananaBalloonPurple);
}

extern EffectGridAsset gEffectSpriteBananaBalloonBlue;

void actorPathCollectibleUpdate1004A(void) {
    actorPathCollectibleUpdate(&gEffectSpriteBananaBalloonBlue);
}

extern EffectGridAsset gEffectSpriteBananaBalloonYellow;

void actorPathCollectibleUpdateFE0(void) {
    actorPathCollectibleUpdate(&gEffectSpriteBananaBalloonYellow);
}

void actorPathCollectibleUpdate1004B(void) {
    actorPathCollectibleUpdate(&gEffectSpriteBananaBalloonBlue);
}


extern EffectGridAsset gEffectSpriteHeadphones;

void effectActorSparkleTick(void) {
    s32 hasInstrument;
    s32 idx;
    SparkleSpriteTable table;

    hasInstrument = gPlayerInventoryTable[0].kong[gPlayerCharacterId[0]].instrumentFlags & 1;
    if (!(gCurrentActor->flags & 0x10)) {
        actorAppendModelSubNode(gCurrentActor, 0.0f, 10.0f, 0.0f, -1);
        actorSetCollisionRadius(gCurrentActor, 175.0f);
        actorAppendModelNode(gCurrentActor, 0.0f, 10.0f, 0.0f, 80.0f, -1);
        gCurrentActor->floorY = 99999.0f;
        actorUpdateFloorContactAndTilt(gCurrentActor, 0);
    }
    actorUpdatePrevContactFlags(gCurrentActor);
    if (hasInstrument != 0 && gActorGlobalState.bossFightPhase == 4 && gFrameCounter % 5 == 0) {
        idx = (randomNonNegative() >> 15) % 0xFF % 7;
        table = sSparkleSprites;
        effectSetCallback(&effectOrbitSourceUpdate);
        effectSetDuration(-1);
        effectSetDepth(1);
        effectSetSpeed(100);
        effectCreateAtActorBone(table.sprites[idx], 0.2f, gCurrentActor, 1, EFFECT_ANCHOR_NONE);
        sfxAllocateChannel(0x7F, 1.0f);
        slotQueueUpdate(SLOT_INSTRUMENT_ENERGY, 0, 0);
        slotQueueAddValue(SLOT_INSTRUMENT_ENERGY, 0, slotQueueGetMaxValue(SLOT_INSTRUMENT_ENERGY, 0));
    }
    if (!(gFrameCounter & 0xF)) {
        effectSetDepth(1);
        effectSetCallback(&effectProximityFadeUpdate);
        effectSetSpeed(0x226);
        effectSetFrameDelay(2);
        effectSetColor(0xFF, 0xFF, 0xFF, hasInstrument ? 0xFF : 0x7F);
        effectCreateAtActorBone(&gEffectSpriteHeadphones, 0.4f, gCurrentActor, 1, EFFECT_ANCHOR_ACTOR_BONE);
    }
    if (gCurrentActor->floorY != 99999.0f) {
        billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0xE, 0xE, 1, 0x96, 0x78, 0, 1.0f);
    }
}

// customState of the shrinking actor (effectActorShrinkTick).
typedef struct ShrinkState {
    f32 scale;
    s16 frames;
} ShrinkState;


void effectActorShrinkTick(void) {
    ShrinkState *state;
    BoneVector *scales;

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->sub4->boneScales = heapAlloc(0x20);
        heapClearBlock(gCurrentActor->sub4->boneScales);
        state->frames = 0;
        state->scale = 1.0f;
        gCurrentActor->flags &= ~0x8000;
        gCurrentActor->flags |= 0x40000000;
        gCurrentActor->alpha = sShrinkStartAlpha;
    }
    if (sShrinkAlphaStep < gCurrentActor->alpha) {
        gCurrentActor->alpha -= sShrinkAlphaStep;
    }
    state->frames += 1;
    if (sShrinkFrames < state->frames) {
        actorDespawn(gCurrentActor);
    } else {
        state->scale *= sShrinkRate;
        scales = gCurrentActor->sub4->boneScales;
        scales->bone = sShrinkBone;
        scales->lastBone = 0xFF;
        scales->x = state->scale;
        scales->y = state->scale;
        scales->z = state->scale;
        scales[1].bone = 0xFF;
        actorUpdateModelMatrix(gCurrentActor, 0);
    }
}


void actorStaticModelUpdate(void) {
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->flags |= 0x40000000;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}
