#include "common.h"
#include "sched.h"
#include "actor.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/103AB0_view_effects.h"
#include "proto/global/104F0_eeprom.h"
#include "proto/global/10D2D0_health_hud.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/1292F0_path_follow.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/131B0_rumble.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2DE90_screen_wipe.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/450_main_loop.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/61AA0_render_caches.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/80150_barrels.h"
#include "proto/global/8CA50_anim_list.h"
#include "proto/global/8D3E0_actor_list.h"
#include "proto/global/8F050_actor_config.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/936B0_projectile.h"
#include "proto/global/9DD70.h"
#include "proto/global/A7710_countdown_timer.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/ACDC0_pause_menu.h"
#include "proto/global/CC800_player_setup.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/F56F0_player_weapon.h"
#include "proto/global/FCCD0_slot_queue.h"

enum TransformBarrelPhase {
    TRANSFORM_BARREL_IDLE = 0,
    TRANSFORM_BARREL_WOBBLE = 1,
    TRANSFORM_BARREL_PAUSE = 2,
    TRANSFORM_BARREL_BURST = 3,
    TRANSFORM_BARREL_EFFECT_ACTIVE = 4,
    TRANSFORM_BARREL_RESPAWN_DELAY = 5,
    TRANSFORM_BARREL_HIDDEN = 20,
    TRANSFORM_BARREL_FADE_IN = 21
};

enum ThrowableBarrelPhase {
    THROWABLE_BARREL_REST = 0,
    THROWABLE_BARREL_HELD = 1,
    THROWABLE_BARREL_DROPPED = 2,
    THROWABLE_BARREL_THROWN = 3,
    THROWABLE_BARREL_BREAK = 4,
    THROWABLE_BARREL_FLOAT = 5,
    THROWABLE_BARREL_SINK = 6,
    THROWABLE_BARREL_SUNK = 7,
    THROWABLE_BARREL_DESTROY = 8,
    THROWABLE_BARREL_EXPLODE = 9
};

enum RocketbarrelPhase {
    ROCKETBARREL_IDLE = 0,
    ROCKETBARREL_ENTER = 1,
    ROCKETBARREL_MOUNT = 2,
    ROCKETBARREL_IN_USE = 3,
    ROCKETBARREL_HIDDEN = 20,
    ROCKETBARREL_FADE_IN = 21
};

enum MovingLaunchBarrelPhase {
    MOVING_LAUNCH_BARREL_IDLE = 0,
    MOVING_LAUNCH_BARREL_AIM = 1,
    MOVING_LAUNCH_BARREL_COOLDOWN = 2,
    MOVING_LAUNCH_BARREL_HIDDEN = 20,
    MOVING_LAUNCH_BARREL_FADE_IN = 21
};

enum LaunchBarrelPhase {
    LAUNCH_BARREL_IDLE = 0,
    LAUNCH_BARREL_LOADED = 1,
    LAUNCH_BARREL_FIRE = 2,
    LAUNCH_BARREL_COOLDOWN = 3,
    LAUNCH_BARREL_HIDDEN = 20,
    LAUNCH_BARREL_FADE_IN = 21
};

enum KongSwapBarrelStep {
    KONG_SWAP_STEP_WAIT = 0,
    KONG_SWAP_STEP_ENTER = 1,
    KONG_SWAP_STEP_INTRO_PENDING = 10,
    KONG_SWAP_STEP_INTRO = 11
};

enum KongSwapBarrelPhase {
    KONG_SWAP_BARREL_IDLE = 0,
    KONG_SWAP_BARREL_SELECT = 1,
    KONG_SWAP_BARREL_EXIT = 2
};

enum CannonPhase {
    CANNON_IDLE = 0,
    CANNON_AWAIT_RIDER = 1,
    CANNON_FIRING = 2,
    CANNON_EXIT = 3
};

enum BonusBarrelPhase {
    BONUS_BARREL_IDLE = 0,
    BONUS_BARREL_ENTER = 1,
    BONUS_BARREL_WARP = 2,
    BONUS_BARREL_GROW = 10,
    BONUS_BARREL_EJECT = 11,
    BONUS_BARREL_BREAK = 12,
    BONUS_BARREL_HIDDEN = 20,
    BONUS_BARREL_FADE_IN = 21,
    BONUS_BARREL_REARM = 30
};

enum BarrelGeneratorPhase {
    BARREL_GENERATOR_IDLE = 0,
    BARREL_GENERATOR_SPAWN = 10,
    BARREL_GENERATOR_CHILD_OUT = 11,
    BARREL_GENERATOR_CHILD_GONE = 20,
    BARREL_GENERATOR_RESPAWN_DELAY = 21
};

typedef struct ActorMapFlag {
    u16 map;
    u8 listId;
    s16 flag;
} ActorMapFlag;



// Per-kong animation frame table (gTagBarrelKongAnimFrames), indexed by kong index.
typedef struct KongAnimFrameTable {
    s32 frame[5];
} KongAnimFrameTable;


typedef struct KongActionEntry {
    s16 model;
    s16 kongIndex;
    u8 action;
    u8 pad5;
} KongActionEntry;

// This TU's .data (0x8074E7A0-0x8074E874 + 12-byte TU pad), in address order; D_8074E7B8 and
// D_8074E80C are unreferenced.
ActorMapFlag gHiddenBarrelRevealFlags[4] = {
    { 34, 9, 0x1AA },
    { 34, 10, 0x1AB },
    { 34, 18, 0x1BF },
    { 34, 8, 0x1C0 },
};
f32 D_8074E7B8 = 270.0f;
typedef struct TransformBarrelEntry {
    u8 map;
    u8 listId;
    u8 count;
} TransformBarrelEntry;
TransformBarrelEntry gTransformBarrelRefills[8] = {
    { 61, 0, 3 },
    { 62, 0, 3 },
    { 19, 1, 4 },
    { 26, 20, 2 },
    { 26, 4, 2 },
    { 72, 8, 2 },
    { 72, 9, 2 },
    { 62, 5, 2 },
};
Vec3f gTagBarrelRestOffset = { 0.0f, 0.0f, 0.0f };
s16 gTagBarrelDoneFlags[10] = { 60, 65, 61, 66, 62, 67, 63, 68, 64, 69 };
f32 gCannonAimDistance = 50.0f;
f32 gCannonYawStickScale = 1.0f;
f32 gCannonEyeHeight = 20.0f;
f32 gCannonPitchStickScale = 1.0f;
f32 gCannonAimPitch = 0.0f;
f32 gCannonShotSpeed = 300.0f;
f32 D_8074E80C = 100.0f;
u8 gCannonTimeLimit = 40;
KongActionEntry gTagBarrelKongs[5] = {
    { 4, 2, 2, 0 },
    { 1, 3, 1, 0 },
    { 6, 4, 3, 0 },
    { 9, 5, 4, 0 },
    { 12, 6, 0, 0 },
};
KongAnimFrameTable gTagBarrelKongAnimFrames = { { 4, 1, 2, 3, 0 } };
s32 gTagBarrelKongChannelMasks[5] = { 2, 72, 4, 32, 16 };
s32 sKongNameTextIds[6] = { 0, 1, 2, 3, 4, 5 };

extern Actor *gCurrentActor;
extern PlayerState *gActivePlayerState;
extern Actor *gPrimaryPlayerActor;
extern u16 *gActorScriptIndexTable;
extern s32 gCurrentMap;
extern EffectGridAsset gEffectSpriteStarBurst;
extern EffectGridAsset gEffectSpriteFireBurst;
extern EffectGridAsset gEffectSpriteExplosion;
extern EffectGridAsset gEffectSpriteEmber;

s32 tagBarrelIsSpecial(Actor *actor) {
    s32 count = sizeof(gHiddenBarrelRevealFlags) / sizeof(gHiddenBarrelRevealFlags[0]); // ORIG: the row count is stored to its own home before the call: li a2,4 at 0x8, sw a2,0x1c(sp) in the jal delay slot at 0x10, lw a2,0x1c(sp) at 0x1c, bne a0,a2 at 0x5c
    s32 listId = actorListFindIdByActor(actor);
    s32 i;

    for (i = 0; i < count; i++) {
        if (gCurrentMap == gHiddenBarrelRevealFlags[i].map && listId == gHiddenBarrelRevealFlags[i].listId) {
            return flagGet(gHiddenBarrelRevealFlags[i].flag, 0);
        }
    }
    return 0;
}


// spawnData of the launch barrel (launchBarrelUpdate); a per-kind config, not a SpawnEntry.
typedef struct LaunchBarrelConfig {
    f32 tiltAngle;
    f32 launchSpeed;
    f32 targetX;
    f32 targetY;
    f32 targetZ;
    s32 camPath;
    s32 hidden;
} LaunchBarrelConfig;

// customState of the launch barrel.
typedef struct LaunchBarrelState {
    Actor *rider;
    f32 launchSpeed;
    f32 targetX;
    f32 targetY;
    f32 targetZ;
    u8 timer;
    u8 camPath;
} LaunchBarrelState;


extern EffectGridAsset gEffectSpriteBlast;

void launchBarrelUpdate(void) {
    LaunchBarrelState *sub = gCurrentActor->customState;
    PlayerState *riderState;
    s32 i;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->sub4->boneRotations = heapAlloc(0x10);
        gCurrentActor->sub4->boneRotations[0].weight = 0x7F;
        gCurrentActor->sub4->boneRotations[0].bone = 2;
        gCurrentActor->sub4->boneRotations[0].rotX = (u32)((((LaunchBarrelConfig *)gCurrentActor->spawnData)->tiltAngle * 65536.0f) / 360.0f);
        gCurrentActor->sub4->boneRotations[0].rotY = 0;
        gCurrentActor->sub4->boneRotations[0].rotZ = 0;
        gCurrentActor->sub4->boneRotations[1].weight = 0;
        sub->launchSpeed = ((LaunchBarrelConfig *)gCurrentActor->spawnData)->launchSpeed;
        sub->targetX = ((LaunchBarrelConfig *)gCurrentActor->spawnData)->targetX;
        sub->targetY = ((LaunchBarrelConfig *)gCurrentActor->spawnData)->targetY;
        sub->targetZ = ((LaunchBarrelConfig *)gCurrentActor->spawnData)->targetZ;
        sub->camPath = ((LaunchBarrelConfig *)gCurrentActor->spawnData)->camPath;
        if (((LaunchBarrelConfig *)gCurrentActor->spawnData)->hidden == 1) {
            if (tagBarrelIsSpecial(gCurrentActor) == 0) {
                gCurrentActor->state = LAUNCH_BARREL_HIDDEN;
                gCurrentActor->collisionMode = 1;
                gCurrentActor->flags &= ~0x8000;
                gCurrentActor->alpha = 0;
            }
        }
        if (gCurrentMap == MAP_DK_ISLES) {
            gCurrentActor->flags |= 0x400;
        }
        if (gCurrentMap == MAP_CREEPY_CASTLE_BOSS) {
            gCurrentActor->drawDistance = 0x226;
        }
    }
    if (gActorGlobalState.bossFightPhase == 4) {
        sub->rider = gActorGlobalState.targetActor;
        gCurrentActor->state = LAUNCH_BARREL_LOADED;
        if (0) {} // FAKE: empty branch steers uopt web colouring (gActorGlobalState address takes v1 not v0)
        sub->timer = 0xA;
        gCurrentActor->collisionMode = 1;
        sub->rider->yaw = gCurrentActor->yaw;
        camStartPath(NULL, sub->camPath, 1);
    }
    switch (gCurrentActor->state) {
        case LAUNCH_BARREL_LOADED:
            if (--sub->timer == 6) {
                scriptSetActorRampTarget(gCurrentActor, 1.0f, 0);
                controllerAnimSetState(gCurrentActor, 0x346, 0, 0.0f);
            }
            if (sub->timer == 0) {
                gCurrentActor->state = LAUNCH_BARREL_FIRE;
            }
            break;
        case LAUNCH_BARREL_FIRE:
            actorAppendCallback(sub->rider, gCurrentActor, ACTOR_CB_SET_VISIBLE, 1, 0, 0);
            riderState = sub->rider->customState;
            riderState->launchTargetX = sub->targetX;
            riderState->launchTargetY = sub->targetY;
            riderState->launchTargetZ = sub->targetZ;
            actorAppendPlayerLaunch(gCurrentActor, sub->rider, gCurrentActor->yaw, 0.0f, sub->launchSpeed);
            actorQueueDelayedCallback(gCurrentActor, gCurrentActor, ACTOR_CB_COLLISION_MODE, 2, 0, 0, 0xA);
            effectSetFrameDelay(2);
            effectSetDepth(1);
            effectCreateAtActorBone(&gEffectSpriteBlast, 2.0f, gCurrentActor, 1, EFFECT_ANCHOR_ACTOR_BONE);
            sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x17, 0xFF, 0x7F, 0x19, 0x1E, 0.3f, 0);
            gCurrentActor->state++;
            sub->timer = 4;
            break;
        case LAUNCH_BARREL_COOLDOWN:
            if (sub->timer-- == 0) {
                gCurrentActor->state = LAUNCH_BARREL_IDLE;
            }
            break;
        case LAUNCH_BARREL_IDLE:
        default:
            break;
        case LAUNCH_BARREL_HIDDEN:
            for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
                if (gActorGlobalState.volumeTriggerQueueOp[i] == 1) {
                    gCurrentActor->collisionMode = 2;
                    gCurrentActor->state = LAUNCH_BARREL_FADE_IN;
                }
            }
            if (tagBarrelIsSpecial(gCurrentActor) != 0) {
                gCurrentActor->alpha = 0xFF;
                gCurrentActor->flags |= 0x8000;
                gCurrentActor->state = LAUNCH_BARREL_IDLE;
            }
            break;
        case LAUNCH_BARREL_FADE_IN:
            gCurrentActor->alpha += 10;
            if (gCurrentActor->alpha >= 0xF1) {
                gCurrentActor->flags |= 0x8000;
                gCurrentActor->state = LAUNCH_BARREL_IDLE;
            }
            break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void tagBarrelPeerUpdate(void) {
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->drawDistance = 0x7D0;
    }
    launchBarrelUpdate();
}



void tagBarrelAnimSetSpeed(s32 spawnType) {
    if (!(gCurrentActor->flags & 0x10) && (spawnType == ACTOR_THROWABLE_BARREL)) {
        animSetSpeed(gCurrentActor, 0, 0.5f);
        animSetLoopMode(gCurrentActor, 0, 0);
        animSetDirection(gCurrentActor, 0, 0);
        animSetLoopLimit(gCurrentActor, 0, -1);
    }
    switch (gCurrentActor->state) {
        case BARREL_GENERATOR_IDLE:
            break;
        case BARREL_GENERATOR_SPAWN:
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x31, 0xFF, 0x7F, 1);
            effectSetDepth(0);
            effectSetDuration(1);
            effectCreateAtPosition(&gEffectSpriteStarBurst, 0.5f, gCurrentActor->x, gCurrentActor->y + 7.0f, gCurrentActor->z);
            actorListSpawnNodeEntryDefault(spawnType, gCurrentActor->x, gCurrentActor->y + 8.3, gCurrentActor->z, 0, 1.0f, gCurrentActor);
            gCurrentActor->state++;
            break;
        case BARREL_GENERATOR_CHILD_OUT:
            if (gActorGlobalState.childFreed != 0) {
                gCurrentActor->state = BARREL_GENERATOR_CHILD_GONE;
            }
            break;
        case BARREL_GENERATOR_CHILD_GONE:
            if (spawnType == ACTOR_SKIN_BARREL) {
                gCurrentActor->yawSpeed = 0x1E;
                gCurrentActor->state = BARREL_GENERATOR_RESPAWN_DELAY;
            }
            break;
        case BARREL_GENERATOR_RESPAWN_DELAY:
            if (gCurrentActor->yawSpeed != 0) {
                gCurrentActor->yawSpeed--;
            } else {
                gCurrentActor->state = BARREL_GENERATOR_SPAWN;
            }
            break;
    }
    if (spawnType == ACTOR_THROWABLE_BARREL) {
        actorUpdateModelMatrix(gCurrentActor, 0);
    }
}

void tagBarrelSpawnType13A(void) {
    tagBarrelAnimSetSpeed(ACTOR_THROWABLE_BARREL);
}

void tagBarrelSpawnType13B(void) {
    tagBarrelAnimSetSpeed(ACTOR_THROWABLE_BARREL);
}

void tagBarrelSpawnType13C(void) {
    tagBarrelAnimSetSpeed(ACTOR_THROWABLE_BARREL);
}

void tagBarrelSpawnType13D(void) {
    tagBarrelAnimSetSpeed(ACTOR_THROWABLE_BARREL);
}

void tagBarrelSpawnType13E(void) {
    tagBarrelAnimSetSpeed(ACTOR_THROWABLE_BARREL);
}

void tagBarrelSpawnType13F(void) {
    tagBarrelAnimSetSpeed(ACTOR_THROWABLE_BARREL);
}


void tagBarrelCheckPlayerState(void) {
    PlayerState *extra;
    s32 released = 0;

    extra = gPrimaryPlayerActor->customState;
    if ((gActorGlobalState.childFreed != 0) && (extra->stateFlags & 0x200000)) {
        released = 1;
    }
    if (!(gCurrentActor->flags & 0x10) || released) {
        actorListSpawnNodeEntryDefault(ACTOR_FLOUR_BARREL, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0, 1.0f, gCurrentActor);
    }
}

void tagBarrelSpawnType95(void) {
    tagBarrelAnimSetSpeed(ACTOR_SKIN_BARREL);
    actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
    gCurrentActor->y = gCurrentActor->floorY;
}

typedef struct TagBarrelFallState {
    /* 0x0 */ u8 inRange;
    /* 0x1 */ u8 falling;
} TagBarrelFallState;

void tagBarrelCheckProximity(void) {
    u8 triggered;
    TagBarrelFallState *state;

    triggered = 0;
    state = gCurrentActor->customState;
    tagBarrelCheckProximityAndFall(ACTOR_THROWABLE_BARREL, &state->inRange, &state->falling, &triggered);
}

typedef struct TagBarrelProximityState {
    /* 0x0 */ s16 spawnType;
    /* 0x2 */ u8 inRange;
    /* 0x3 */ u8 falling;
    /* 0x4 */ u8 triggered;
} TagBarrelProximityState;

void tagBarrelInitDrawDistanceAndState(void) {
    TagBarrelProximityState *state = gCurrentActor->customState;
    s16 i;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->drawDistance = 0x7D0;
        state->spawnType = ACTOR_TNT_BARREL;
    }
    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        switch (gActorGlobalState.volumeTriggerQueueOp[i]) {
        case DRAGON_BARREL_GEN_SIZE_BARREL:
            state->spawnType = ACTOR_DRAGON_CHUNKY_SIZE_BARREL;
            break;
        case DRAGON_BARREL_GEN_STOP:
            state->spawnType = 0;
            break;
        case DRAGON_BARREL_GEN_TNT:
            state->spawnType = ACTOR_TNT_BARREL;
            break;
        }
    }
    if (state->spawnType != 0) {
        if (tagBarrelCheckProximityAndFall(state->spawnType, &state->inRange, &state->falling, &state->triggered)) {
            state->spawnType = ACTOR_TNT_BARREL;
        }
    } else {
        if (gActorGlobalState.childFreed != 0) {
            state->triggered = 1;
        }
        actorUpdateModelMatrix(gCurrentActor, 0);
    }
}

void tagBarrelCheckProximity1A(void) {
    TagBarrelProximityState *state = gCurrentActor->customState;

    tagBarrelCheckProximityAndFall(ACTOR_TNT_BARREL, &state->inRange, &state->falling, &state->triggered);
}

extern u8 gPlayerCount;
extern PlayerStruct *gPlayerSlots;

s32 tagBarrelCheckProximityAndFall(s32 spawnType, u8 *inRange, u8 *falling, u8 *triggered) {
    u8 spawn;
    s32 pad[2];
    u8 i;
    f32 minDist;
    f32 dz;
    f32 dx;
    f32 dist;

    spawn = 0;
    minDist = 99999.0f;
    if (gCurrentActor->flags & 0x10) {
        animSetSpeed(gCurrentActor, 0, 0.5f);
        animSetLoopMode(gCurrentActor, 0, 0);
        animSetDirection(gCurrentActor, 0, 0);
        animSetLoopLimit(gCurrentActor, 0, -1);
        if (gActorGlobalState.childFreed != 0 || *inRange != 0 || *triggered != 0) {
            *triggered = 0;
            spawn = 1;
        }
        if (spawn) {
            for (i = 0; i < gPlayerCount; i++) {
                if (gPlayerSlots[i].active != 0) {
                    Actor *player = gPlayerSlots[i].actor;
                    dz = player->z - gCurrentActor->z;
                    dx = player->x - gCurrentActor->x;
                    dist = sqrtf((dz * dz) + (dx * dx));
                    if (dist < minDist) {
                        minDist = dist;
                    }
                }
            }
            if (minDist > 12.0) {
                *inRange = 0;
            } else {
                *inRange = 1;
                spawn = 0;
            }
        }
    } else {
        spawn = 1;
        *inRange = 0;
        gCurrentActor->speedY = -10.0f;
        actorApplyVelocity(gCurrentActor);
        actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
        if (actorHasActiveMovementFlags(gCurrentActor) != 0) {
            *falling = 1;
        } else {
            *falling = 0;
        }
    }
    if (spawn) {
        actorListSpawnNodeEntryDefault(spawnType, gCurrentActor->x, gCurrentActor->y + 8.3, gCurrentActor->z, 0, 1.0f, gCurrentActor);
        if (gCurrentActor->flags & 0x10) {
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x31, 0xFF, 0x7F, 1);
            effectSetDepth(0);
            effectSetDuration(1);
            effectCreateAtPosition(&gEffectSpriteStarBurst, 0.5f, gCurrentActor->x, gCurrentActor->y + 7.0f, gCurrentActor->z);
        }
    }
    if (*falling != 0) {
        gCurrentActor->speedY = -10.0f;
        actorApplyVelocity(gCurrentActor);
        actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
    return spawn;
}

typedef struct ActorC2B8State {
    u8 soundPlaying;
    u8 pad1[3];
    f32 targetSpeed;
    u8 pushed;
} ActorC2B8State;




void tagBarrelRotateUpdate(void) {
    ActorC2B8State *state;
    f32 speed;
    f32 target;
    s16 yaw;

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->flags2 |= 4;
        gCurrentActor->flags |= 0x80;
        state->soundPlaying = 0;
        state->pushed = 0;
        state->targetSpeed = 0.0f;
    }
    if (!(gCurrentActor->flags2 & 4)) {
        gCurrentActor->speedXZ = 0.0f;
    }
    if (gActorGlobalState.collisionModeReceived != 0) {
        state->pushed = 1;
    }
    if (gActorGlobalState.surfaceHitReceived != 0) {
        if (state->soundPlaying == 0) {
            sfxPlayActorSound(gCurrentActor, 0x10C, 0, 1, 0, 0xFF, 1.0f, 0);
            state->soundPlaying = 1;
        }
        state->targetSpeed = gActorGlobalState.surfaceHitSpeed / 1.1;
        gCurrentActor->moveYaw = gActorGlobalState.surfaceHitYaw;
        speed = gCurrentActor->speedXZ;
        if (speed < state->targetSpeed) {
            gCurrentActor->speedXZ = speed + 0.8;
            target = state->targetSpeed;
            if (target < gCurrentActor->speedXZ) {
                gCurrentActor->speedXZ = target;
            }
        } else {
            gCurrentActor->speedXZ = speed - 1.5;
            if (gCurrentActor->speedXZ < 0.0f) {
                gCurrentActor->speedXZ = 0.0f;
            }
        }
        gCurrentActor->arcSpeedCap = 0x64;
        yaw = gCurrentActor->moveYaw;
        actorStepPhysics(gCurrentActor, yaw, yaw);
        actorApplyVelocity(gCurrentActor);
        actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
        gCurrentActor->y = gCurrentActor->floorY;
        if (state->pushed == 0) {
            gCurrentActor->collisionMode = 0x3C;
        }
    } else {
        if (state->soundPlaying != 0 && gCurrentActor->speedXZ == 0.0) {
            state->soundPlaying = 0;
            sfxStopSlotSound(gCurrentActor, 0);
        }
        state->targetSpeed = 0.0f;
        speed = gCurrentActor->speedXZ;
        if (speed < 0.0f) {
            gCurrentActor->speedXZ = speed + 0.8;
            target = state->targetSpeed;
            if (target < gCurrentActor->speedXZ) {
                gCurrentActor->speedXZ = target;
            }
        } else {
            gCurrentActor->speedXZ = speed - 1.5;
            if (gCurrentActor->speedXZ < 0.0f) {
                gCurrentActor->speedXZ = 0.0f;
            }
        }
        gCurrentActor->arcSpeedCap = 0x64;
        yaw = gCurrentActor->moveYaw;
        actorStepPhysics(gCurrentActor, yaw, yaw);
        actorApplyVelocity(gCurrentActor);
        actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
        if (state->pushed == 0) {
            if (gCurrentActor->speedXZ == 0.0 || !(gCurrentActor->flags & 0x10)) {
                gCurrentActor->collisionMode = 2;
            } else {
                gCurrentActor->collisionMode = 0x3C;
            }
        }
        gCurrentActor->y = gCurrentActor->floorY;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void actorTransformCameraUpdateA(void) {
    throwableBarrelUpdate();
}

void actorTransformCameraUpdateB(void) {
    throwableBarrelUpdate();
}

void actorTransformCameraUpdateC(void) {
    throwableBarrelUpdate();
}

void textMarkerUpdateMatrixWrapper(void) {
    carryObjectUpdate();
}

void actorTransformCameraUpdateD(void) {
    throwableBarrelUpdate();
}

extern Actor *gSpawnedActor;
// customState of a carryable barrel (throwableBarrelUpdate): held, thrown, floats on water, sinks, despawns.
typedef struct ThrowableBarrelState {
    /* 0x00 */ struct Actor *holder;
    /* 0x04 */ s32 throwFrame;
    /* 0x08 */ f32 pitch;
    /* 0x0C */ s32 settleTimer;
    /* 0x10 */ f32 holdYaw;
    /* 0x14 */ f32 spin;
    /* 0x18 */ u8 waterBounces;
    /* 0x19 */ u8 bounceCooldown;
    /* 0x1A */ u16 groundBounces;
    /* 0x1C */ f32 floatBaseY;
    /* 0x20 */ s32 floatFrame;
    /* 0x24 */ f32 floatVelY;
    /* 0x28 */ f32 floatPitch;
    /* 0x2C */ u32 timer;
    /* 0x30 */ u8 tipDir;
    /* 0x31 */ u8 pad31[3];
    /* 0x34 */ f32 sinkSpeed;
    /* 0x38 */ u8 prevState;
    /* 0x39 */ u8 released;
    /* 0x3A */ u8 fadeTimer;
} ThrowableBarrelState;


extern s16 gCurrentCharacterIndex;
extern s8 critterArenaTargetsLeft; // lives in the critter overlay: only valid while it is loaded
extern EffectGridAsset gEffectSpriteBubble;
extern EffectGridAsset gEffectSpriteFuseSpark;
extern s16 gCarryMinFallSpeed;
extern f32 gCarryGravity;
extern s16 gKongBarrelThrowMaxFrames[];


void throwableBarrelUpdate(void) {
    ThrowableBarrelState *state;
    f32 mtx[4][4];
    f32 rot[4][4];
    f32 bob;
    f32 accel;
    f32 brightness;
    s16 yaw;
    PlayerState *holderState;

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->arcSpeedCap = 0x270F;
        state->prevState = 0;
        state->released = 0;
        if (gCurrentActor->actorType == ACTOR_TNT_BARREL) {
            gCurrentActor->flags |= 0x1000;
            effectSetDepth(1);
            effectSetDuration(-1);
            effectSetMaxDistance(gCurrentActor->drawDistance * 0.75);
            effectCreateAtActorBone(&gEffectSpriteFuseSpark, 0.14f, gCurrentActor, 1, EFFECT_ANCHOR_ACTOR_BONE);
            actorClearNodeFlag(gCurrentActor, 3);
        }
        gCurrentActor->floorY = 99999.0f;
        actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
        if (actorHasActiveMovementFlags(gCurrentActor)) {
            gCurrentActor->state = THROWABLE_BARREL_DROPPED;
            gCurrentActor->flags2 |= 1;
            state->settleTimer = 0x1E;
            gCurrentActor->collisionMode = 2;
            state->pitch = 360.0f;
            state->spin = 0.0f;
        }
        gCurrentActor->flags2 |= 0x40;
    }

    if (gActorGlobalState.pickupReceived != 0) {
        if (state->released == 0) {
            state->holder = gActorGlobalState.holderActor;
            gCurrentActor->state = THROWABLE_BARREL_HELD;
            state->pitch = 360.0f;
            actorCallbackMaskDisable(gCurrentActor, 0x8000);
            actorCollisionEventsCancel(state->holder, COLLISION_EVT_MOVE_TARGET);
            gCurrentActor->collisionMode = 0x2C;
            pathFollowFree(gCurrentActor);
        } else {
            actorReleaseFromPlayerHold(gCurrentActor);
        }
    }

    if (gActorGlobalState.releaseReceived != 0) {
        gCurrentActor->state = THROWABLE_BARREL_DROPPED;
        state->settleTimer = 0x1E;
        gCurrentActor->collisionMode = 0x3C;
        actorCallbackMaskEnable(gCurrentActor, 0x8000);
    }

    if (((gActorGlobalState.damaged != 0) || (gActorGlobalState.bossFightPhase == 9)) && (state->released == 0)) {
        gCurrentActor->state = THROWABLE_BARREL_BREAK;
        actorReleaseFromPlayerHold(gCurrentActor);
    }

    if (state->released != 0 && (gActorGlobalState.damaged != 0 || gActorGlobalState.bossFightPhase == 9)) {
        gCurrentActor->collisionMode = 1;
    }

    if (gActorGlobalState.launchReceived != 0) {
        gCurrentActor->state = THROWABLE_BARREL_THROWN;
        gCurrentActor->collisionMode = 0x3C;
        actorCallbackMaskEnable(gCurrentActor, 0x8000);
        gCurrentActor->yaw = gActorGlobalState.launchYaw;
        gCurrentActor->moveYaw = gActorGlobalState.launchYaw;
        gCurrentActor->speedY = gActorGlobalState.launchSpeedY;
        state->throwFrame = gFrameCounter;
        state->waterBounces = 0;
        state->groundBounces = 0;
        gCurrentActor->speedXZ = gActorGlobalState.launchSpeedXZ;
        actorCollisionEventsCancel(state->holder, COLLISION_EVT_MOVE_TARGET);
    }

    actorUpdatePrevContactFlags(gCurrentActor);
    switch (gCurrentActor->state) {
    case THROWABLE_BARREL_REST:
        gCurrentActor->collisionMode = 2;
        state->pitch = 360.0f;
        state->spin = 0.0f;
        actorSetTriangleEnableById(gCurrentActor, 0, 1);
        actorSetTriangleEnableById(gCurrentActor, 1, 0);
        gCurrentActor->flags2 |= 1;
        break;
    case THROWABLE_BARREL_HELD:
        actorSetTriangleEnableById(gCurrentActor, 0, 0);
        actorSetTriangleEnableById(gCurrentActor, 1, 0);
        holderState = state->holder->customState;
        state->pitch = holderState->holdPitch;
        if (state->pitch < 0.0) {
            state->pitch += 360.0;
        }
        state->holdYaw = state->holder->yaw / 4095.0 * 360.0;
        gCurrentActor->flags2 &= ~1;
        break;
    case THROWABLE_BARREL_DROPPED:
        actorSetTriangleEnableById(gCurrentActor, 0, 1);
        actorSetTriangleEnableById(gCurrentActor, 1, 0);
        if (--state->settleTimer == 0) {
            gCurrentActor->state = THROWABLE_BARREL_REST;
        } else if (actorHasActiveMovementFlags(gCurrentActor)) {
            state->settleTimer = 0x1E;
        }
        state->pitch += 16.0;
        if (state->pitch > 360.0) {
            state->pitch = 360.0f;
        }
        gCurrentActor->speedY = -200.0f;
        gCurrentActor->speedXZ = 0.0f;
        gCurrentActor->flags2 |= 1;
        break;
    case THROWABLE_BARREL_THROWN:
        actorSetTriangleEnableById(gCurrentActor, 0, 1);
        actorSetTriangleEnableById(gCurrentActor, 1, 1);
        gCurrentActor->speedY += gCarryGravity;
        if (gCurrentActor->speedY < gCarryMinFallSpeed) {
            gCurrentActor->speedY = gCarryMinFallSpeed;
        }
        state->spin -= 10.0f;
        if (gCurrentActor->hasArcBounds != 0 && actorAngleInArc(gCurrentActor, gCurrentActor->yaw) == 0) {
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x23, 0xFF, 0x7F, 1);
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x17, 0xFF, 0x7F, 1);
            gCurrentActor->state = THROWABLE_BARREL_DESTROY;
        }
        gCurrentActor->flags2 &= ~1;
        break;
    case THROWABLE_BARREL_BREAK:
        state->released = 1;
        gCurrentActor->state = THROWABLE_BARREL_DESTROY;
        break;
    case THROWABLE_BARREL_FLOAT:
        actorSetTriangleEnableById(gCurrentActor, 0, 1);
        actorSetTriangleEnableById(gCurrentActor, 1, 1);
        state->floatPitch -= 3.0;
        if (state->floatPitch < 270.0) {
            state->floatPitch = 270.0f;
        }
        bob = sinApprox((f32)state->floatFrame / 12.6);
        gCurrentActor->y = state->floatBaseY + (f32)(bob * 1.5);
        bob = sinApprox((f32)state->floatFrame / 9.34);
        state->pitch = state->floatPitch + bob * 7.0f;
        state->floatFrame++;
        accel = -5.0 - state->floatVelY;
        accel = accel / -5.0;
        accel = accel * -0.5;
        if (gActorGlobalState.riderCount == 0) {
            accel = -0.5 - accel;
            accel = 0.0 - accel;
        }
        state->floatVelY += accel;
        gCurrentActor->y += state->floatVelY;
        if (--state->timer == 0 || state->timer == 5 || state->timer == 10 ||
            state->timer == 15 || state->timer == 20 || state->timer == 26) {
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x55, 0xFF, 0xA7 - state->timer * 2, 0);
        }
        if (state->timer == 0 || gCurrentActor->waterY < gCurrentActor->floorY) {
            gCurrentActor->state = THROWABLE_BARREL_SINK;
            if (sinApprox((f32)state->floatFrame / 9.34) > 0.0) {
                state->tipDir = 1;
            } else {
                state->tipDir = 0;
            }
            state->sinkSpeed = 0.1f;
        }
        gCurrentActor->speedY = 0.0f;
        gCurrentActor->speedXZ = 35.0f;
        gCurrentActor->flags2 |= 1;
        pathFollowUpdateHeading(gCurrentActor, 0);
        if (gCurrentActor->pathFollow->done == 0) {
            gCurrentActor->moveYaw = gCurrentActor->pathFollow->yaw;
            gCurrentActor->speedXZ = gCurrentActor->pathFollow->speed;
        } else {
            gCurrentActor->speedXZ = 0.0f;
        }
        if (gCurrentActor->hasArcBounds != 0) {
            yaw = gCurrentActor->moveYaw;
            mathAngleClampToArc(yaw, yaw, gCurrentActor->arcYawMin, gCurrentActor->arcYawMax, &gCurrentActor->arcMoveYaw);
            gCurrentActor->moveYaw = gCurrentActor->arcMoveYaw;
        }
        break;
    case THROWABLE_BARREL_SINK:
        if ((randomLcgNext() / 100000 % 3) == 0) {
            effectSetDepth(1);
            effectSetDuration(-1);
            effectSetCallback(effectWobbleRiseUpdate);
            effectCreateAtPosition(&gEffectSpriteBubble, 0.0f, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
        }
        if (state->tipDir != 0) {
            if (state->tipDir == 1) {
                state->pitch += 1.5;
                if (state->pitch > 360.0) {
                    state->pitch = 360.0f;
                }
            }
        } else {
            state->pitch -= 1.5;
            if (state->pitch < 0.0) {
                state->pitch = 0.0f;
            }
        }
        state->timer++;
        if ((state->timer & 3) == 0 && state->timer < 29) {
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x55, 0xC0 - state->timer * 6, state->timer * 2 + 0x50, 0);
        }
        state->sinkSpeed += 2.0;
        if (state->sinkSpeed > 40.0) {
            state->sinkSpeed = 40.0f;
        }
        gCurrentActor->speedY = -state->sinkSpeed;
        gCurrentActor->speedXZ = 0.0f;
        if (gCurrentActor->distToFloor < 0.5) {
            gCurrentActor->state = THROWABLE_BARREL_SUNK;
            state->timer = 0x78;
        }
        gCurrentActor->flags2 &= ~1;
        break;
    case THROWABLE_BARREL_SUNK:
        gCurrentActor->y -= 0.15;
        if (--state->timer == 0) {
            gCurrentActor->state = THROWABLE_BARREL_BREAK;
        }
        gCurrentActor->flags2 &= ~1;
        break;
    case THROWABLE_BARREL_DESTROY:
        if ((gGlobalOverlayFlags & 1) && camIsCutsceneActive()) {
            actorDespawn(gCurrentActor);
        } else {
            switch (gCurrentActor->actorType) {
            case ACTOR_TNT_BARREL:
                tagBarrelSpawnActorSmokePuffs(1, 1);
                gCurrentActor->flags &= ~0x8000;
                gCurrentActor->alpha = 0;
                gCurrentActor->state = THROWABLE_BARREL_EXPLODE;
                state->fadeTimer = 0x14;
                if (!(gGlobalOverlayFlags & 1)) {
                    actorSetNodeFlag(gCurrentActor, 3);
                }
                actorClearNodeFlag(gCurrentActor, 1);
                actorClearNodeFlag(gCurrentActor, 2);
                break;
            case ACTOR_SKIN_BARREL:
                actorSpawn(0xDE, 0xE5);
                actorCopyPoseAndScale(gSpawnedActor, gCurrentActor, 0.15f);
                gSpawnedActor->parentActor = gCurrentActor->parentActor;
                gCurrentActor->parentActor = NULL;
                gSpawnedActor->y = gCurrentActor->floorY;
                goto block_despawn;
            case ACTOR_TRAINING_THROW_BARREL:
                critterArenaTargetsLeft--;
            default:
            block_despawn:
                tagBarrelDespawnEffects();
                actorDespawn(gCurrentActor);
                break;
            }
        }
        break;
    case THROWABLE_BARREL_EXPLODE:
        if (state->fadeTimer == 0) {
            actorDespawn(gCurrentActor);
        } else {
            state->fadeTimer--;
        }
        brightness = state->fadeTimer / 20.0f * 200.0;
        if (brightness > 130.0) {
            brightness = 200.0f;
        }
        lightAdd(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0.0f, 0.0f, 0.0f, brightness, LIGHT_POINT, 0xFF, 0xFF, 0xFF);
        camStartShakeFromPoint(((PlayerState *)gPrimaryPlayerActor->customState)->camActor, 5, 10, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 200.0f, 400.0f);
        break;
    }

    if (gCurrentActor->state == THROWABLE_BARREL_DROPPED || gCurrentActor->state == THROWABLE_BARREL_THROWN || gCurrentActor->state == THROWABLE_BARREL_FLOAT || gCurrentActor->state == THROWABLE_BARREL_SINK) {
        if (gCurrentActor->state != THROWABLE_BARREL_FLOAT) {
            gCurrentActor->moveYaw = gCurrentActor->yaw;
        }
        actorApplyVelocity(gCurrentActor);
        actorUpdateFloorContactAndTilt(gCurrentActor, 7.0f);
        if (gCurrentActor->state == THROWABLE_BARREL_DROPPED && state->pitch == 360.0f && (gCurrentActor->y - gCurrentActor->prevY) < -2.0f && (gGlobalOverlayFlags & 1)) {
            actorReleaseFromPlayerHold(gCurrentActor);
            gCurrentActor->state = THROWABLE_BARREL_BREAK;
            state->released = 1;
        }
        if (gCurrentActor->state == THROWABLE_BARREL_THROWN && gCurrentActor->actorType == ACTOR_TNT_BARREL && gKongBarrelThrowMaxFrames[gCurrentCharacterIndex] < gFrameCounter - state->throwFrame) {
            gCurrentActor->state = THROWABLE_BARREL_BREAK;
        }
        if (gCurrentActor->state == THROWABLE_BARREL_THROWN && (gCurrentActor->contactFlags & 1) && !(gCurrentActor->prevContactFlags & 1)) {
            gCurrentActor->speedY = 140.0f;
            state->groundBounces++;
            if ((gCurrentActor->actorType == ACTOR_TNT_BARREL && state->groundBounces == 4) || (gCurrentActor->actorType == ACTOR_SKIN_BARREL && state->groundBounces == 2)) {
                gCurrentActor->state = THROWABLE_BARREL_BREAK;
            }
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x32, 0xFF, 0x7F, 1);
        }
        if (gCurrentActor->state == THROWABLE_BARREL_DROPPED && (gCurrentActor->contactFlags & 4)) {
            gCurrentActor->state = THROWABLE_BARREL_FLOAT;
            gCurrentActor->y = gCurrentActor->waterY;
            state->timer = 1000;
            state->floatBaseY = gCurrentActor->y - 1.5;
            state->floatFrame = 0;
            state->floatPitch = state->pitch;
        }
        if (gCurrentActor->state == THROWABLE_BARREL_FLOAT) {
            state->floatBaseY = gCurrentActor->waterY;
        }
        if (gCurrentActor->state == THROWABLE_BARREL_THROWN && (gCurrentActor->contactFlags & 4) && state->bounceCooldown == 0) {
            switch (state->waterBounces) { // NUMERIC: water bounces so far (waterBounces: reset on throw, incremented after each bounce)
            case 0:
                gCurrentActor->speedY = 180.0f;
                break;
            case 1:
                gCurrentActor->speedY = 140.0f;
                break;
            case 2:
                gCurrentActor->speedY = 100.0f;
                break;
            default:
                gCurrentActor->state = THROWABLE_BARREL_FLOAT;
                gCurrentActor->y = gCurrentActor->waterY;
                state->timer = 1000;
                state->floatBaseY = gCurrentActor->y - 1.5;
                state->floatFrame = 0;
                state->floatPitch = state->pitch;
                break;
            }
            state->waterBounces++;
            state->bounceCooldown = 3;
            gCurrentActor->speedXZ -= 20.0;
        } else if (state->bounceCooldown != 0) {
            state->bounceCooldown--;
        }
        gCurrentActor->floorSlopeYaw = 0x3FF;
        gCurrentActor->floorSlopePitch = 0x3FF;
    } else {
        gCurrentActor->attachMode = 0;
        gCurrentActor->contactFlags &= ~0x408;
    }

    state->prevState = gCurrentActor->state;
    if (gCurrentActor->state != THROWABLE_BARREL_EXPLODE) {
        billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0xC, 0xC, 1, 0x64, 0x78, 0, 1.0f);
    }
    guScaleF(mtx, gCurrentActor->sub4->scaleX, gCurrentActor->sub4->scaleY, gCurrentActor->sub4->scaleZ);
    guRotateF(rot, state->spin, 0.0f, 1.0f, 0.0f);
    guMtxCatF(mtx, rot, mtx);
    guRotateF(rot, gCurrentActor->yaw / 4095.0 * 360.0, 0.0f, 1.0f, 0.0f);
    guMtxCatF(mtx, rot, mtx);
    guRotateF(rot, state->pitch - gActorGlobalState.heldAlignPitch, 1.0f, 0.0f, 0.0f);
    guMtxCatF(mtx, rot, mtx);
    guRotateF(rot, (state->holdYaw + 90.0f) - gActorGlobalState.heldAlignYaw, 0.0f, 1.0f, 0.0f);
    guMtxCatF(mtx, rot, mtx);

    if (gCurrentActor->state == THROWABLE_BARREL_THROWN) {
        if (gCurrentActor->floorSlopePitch < 1000) {
            guRotateF(rot, -(gCurrentActor->floorSlopeYaw / 4095.0 * 360.0), 0.0f, 1.0f, 0.0f);
            guMtxCatF(mtx, rot, mtx);
        }
        guRotateF(rot, 90.0 - gCurrentActor->floorSlopePitch / 4095.0 * 360.0, 1.0f, 0.0f, 0.0f);
        guMtxCatF(mtx, rot, mtx);
        if (gCurrentActor->floorSlopePitch < 1000) {
            guRotateF(rot, gCurrentActor->floorSlopeYaw / 4095.0 * 360.0, 0.0f, 1.0f, 0.0f);
            guMtxCatF(mtx, rot, mtx);
        }
    }
    guTranslateF(rot, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
    guMtxCatF(mtx, rot, gCurrentActor->modelMtx);
}

extern EffectGridAsset gEffectSpriteBarrelDebrisDark;
extern EffectGridAsset gEffectSpriteBarrelDebrisLight;
extern EffectGridAsset gEffectSpriteBarrelDebrisPlank;

void tagBarrelDespawnEffects(void) {
    s32 pad;
    f32 scale;
    s32 kind;
    s32 i;

    scale = gCurrentActor->sub4->scaleY / 0.15;
    rumbleRequest(0, 0xB4, 0xA);
    effectSetDepth(0);
    effectSetDuration(1);
    effectCreateAtPosition(&gEffectSpriteStarBurst, scale * 0.75, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
    sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x23, 0xFF, 0x7F, 1);

    for (i = 0; i != 7; i++) {
        kind = (s32)(randomLcgNext() / 10000) % 3;
        effectSetDepth(1);
        effectSetDuration(0xA);
        effectSetCallback(effectTumbleBounceUpdate);
        effectSetFrameDelay(2);
        effectSetSpeed(2);
        switch (kind) { // NUMERIC: random debris sprite (kind = randomLcgNext() / 10000 % 3)
        case 0:
            effectCreateAtPosition(&gEffectSpriteBarrelDebrisDark, scale * 0.25, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
            break;
        case 1:
            effectCreateAtPosition(&gEffectSpriteBarrelDebrisLight, scale * 0.25, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
            break;
        case 2:
            effectCreateAtPosition(&gEffectSpriteBarrelDebrisPlank, scale * 0.25, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z);
            break;
        }
    }
}

void tagBarrelSpawnSmokeAndPuffs(f32 x, f32 y, f32 z, f32 scale, u8 spray, u8 playSound) {
    f64 scaleD;
    f32 puffScale;
    f32 dy;
    f32 dx;
    f32 dz;
    s32 i;

    if (playSound != 0) {
        sfxPlayAtPositionPooled(x, y, z, 0xF6, 0xFF, 0x7F, 0x19, 0x1E, 0.3f, 0);
    }
    effectSetDepth(1);
    effectSetCallback(effectPuffExpandFadeUpdate);
    effectCreateAtPosition(&gEffectSpriteFireBurst, 0.0f, x, y + 5.0f, z);
    scaleD = scale;
    puffScale = scaleD * 1.5;
    for (i = 0; i < 5; i++) {
        dx = ((randomNonNegative() >> 15) % 20 - 10) * scale;
        dy = ((randomNonNegative() >> 15) % 20 - 10) * scale;
        dz = ((randomNonNegative() >> 15) % 20 - 10) * scale;
        effectSetStartDelay(4);
        effectSetDepth(1);
        effectSetDuration(1);
        effectSetCallback(effectSpinBillboardingUpdate);
        effectCreateAtPosition(&gEffectSpriteExplosion, puffScale, x + dx, y + dy, z + dz);
    }
    effectSetStartDelay(4);
    effectSetDepth(1);
    effectSetDuration(1);
    effectSetCallback(effectSpinBillboardingUpdate);
    effectCreateAtPosition(&gEffectSpriteExplosion, puffScale, x, y, z);
    if (spray != 0) {
        for (i = 0; i != 12; i++) {
            effectSetDepth(1);
            effectSetDuration(2);
            effectSetSpeed(i + 0x0B020000);
            effectSetCallback(effectRadialSprayUpdate);
            effectSetFrameDelay(1);
            effectCreateAtPosition(&gEffectSpriteEmber, scaleD * 0.5, x, y, z);
        }
    }
}

void tagBarrelSpawnActorSmokePuffs(u8 spray, u8 playSound) {
    tagBarrelSpawnSmokeAndPuffs(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, gCurrentActor->sub4->scaleY / 0.15, spray, playSound);
}

void tagBarrelSpawnNodeSmokePuffs(Actor *unused, u8 node, f32 scale) {
    f32 x;
    f32 y;
    f32 z;

    actorGetNodePos(gCurrentActor, node, &x, &y, &z);
    tagBarrelSpawnSmokeAndPuffs(x, y, z, scale, 0, 1);
}

typedef struct TransformBarrelState {
    s16 timer;
    s16 pad2;
    Actor *player;
    s16 wobbleFrame;
    s16 padA;
    f32 baseScale;
    f32 scale;
    f32 baseY;
    s16 spinSpeed;
    s16 setsFlag;
    u8 refillCount;
} TransformBarrelState;

void tagBarrelResetMovement(void) {
    TransformBarrelState *state = gCurrentActor->customState;

    gCurrentActor->sub4->scaleX = state->baseScale;
    gCurrentActor->sub4->scaleY = state->baseScale;
    gCurrentActor->sub4->scaleZ = state->baseScale;
    gCurrentActor->y = state->baseY;
    state->wobbleFrame = 0;
    state->spinSpeed = 0;
    state->scale = state->baseScale;
    gCurrentActor->state = TRANSFORM_BARREL_IDLE;
    gCurrentActor->collisionMode = 2;
    gCurrentActor->flags &= ~0x200000;
}

void tagBarrelTriggerRecoil(void) {
    tagBarrelResetMovement();
    gCurrentActor->state = TRANSFORM_BARREL_HIDDEN;
    gCurrentActor->collisionMode = 1;
    gCurrentActor->flags &= ~0x8000;
    gCurrentActor->alpha = 0;
    slotQueueCancel(SLOT_ABILITY_ENERGY, 0);
}

void tagBarrelCheckRecoil(void) {
    s16 i;

    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        if (gActorGlobalState.volumeTriggerQueueOp[i] == 1 && *gActorGlobalState.volumeTriggerQueueId[i] == 0xFF) {
            tagBarrelTriggerRecoil();
        }
    }
}

void tagBarrelUpdateRecoilState0(void) {
    transformBarrelUpdate();
    if (gCurrentActor->state == TRANSFORM_BARREL_IDLE) {
        tagBarrelCheckRecoil();
    }
}

void transformBarrelInitScale(void) {
    s16 i;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->sub4->scaleX *= 1.5;
        gCurrentActor->sub4->scaleY *= 1.5;
        gCurrentActor->sub4->scaleZ *= 1.5;
        gCurrentActor->drawDistance = 0x7D0;
    }
    if (gCurrentActor->state == TRANSFORM_BARREL_IDLE) {
        for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
            if (gActorGlobalState.volumeTriggerQueueOp[i] == 1) {
                effectSetDepth(0);
                effectSetDuration(1);
                effectCreateAtPosition(&gEffectSpriteStarBurst, 0.5f, gCurrentActor->x, gCurrentActor->y + 7.0f, gCurrentActor->z);
                actorDespawn(gCurrentActor);
            }
        }
    }
    transformBarrelUpdate();
}

void tagBarrelUpdateAndCheckRecoil(void) {
    transformBarrelUpdate();
    tagBarrelCheckRecoil();
}

void transformBarrelWrapperUpdateA(void) {
    transformBarrelUpdate();
}

void transformBarrelWrapperUpdateB(void) {
    transformBarrelUpdate();
}

void transformBarrelWrapperUpdateC(void) {
    transformBarrelUpdate();
}

void transformBarrelUpdateNear(void) {
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->drawDistance = 0x320;
    }
    transformBarrelUpdate();
}

void transformBarrelWrapperUpdateD(void) {
    transformBarrelUpdate();
}


extern s32 gGlobalCutsceneFlags;


void transformBarrelUpdate(void) {
    TransformBarrelState *state;
    f32 nodeX;
    f32 nodeY;
    f32 nodeZ;
    PlayerState *playerState;
    s32 listId;
    s16 i;
    s16 entry;
    s16 entryCount = sizeof(gTransformBarrelRefills) / sizeof(gTransformBarrelRefills[0]);
    u8 found;
    Actor *player;
    PlayerState *activePlayerState;
    u8 hide;
    s16 channel;
    PlayerState *riderState;

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        entry = 0;
        found = 0;
        listId = actorListFindIdByActor(gCurrentActor);
        state->refillCount = 0;
        do {
            if (gCurrentMap == gTransformBarrelRefills[entry].map && listId == gTransformBarrelRefills[entry].listId) {
                found = 1;
                state->refillCount = gTransformBarrelRefills[entry].count;
            } else {
                entry++;
            }
        } while (!found && entry < entryCount);

        if (*(s32 *)gCurrentActor->spawnData == 1) {
            if (tagBarrelIsSpecial(gCurrentActor) == 0) {
                gCurrentActor->state = TRANSFORM_BARREL_HIDDEN;
                gCurrentActor->collisionMode = 1;
                gCurrentActor->flags &= ~0x8000;
                gCurrentActor->alpha = 0;
            }
        }
        gCurrentActor->floorY = gCurrentActor->y;
        actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
        gCurrentActor->flags |= 2;
        state->scale = gCurrentActor->sub4->scaleY;
        state->baseScale = gCurrentActor->sub4->scaleY;
        state->wobbleFrame = 0;
        state->spinSpeed = 0;
        state->baseY = gCurrentActor->y;
        if (gCurrentActor->actorType == ACTOR_RAMBI_CRATE || gCurrentActor->actorType == ACTOR_ENGUARDE_CRATE) {
            state->setsFlag = ((s32 *)gCurrentActor->spawnData)[1];
        }
    }
    actorUpdatePrevContactFlags(gCurrentActor);

    if (gCurrentActor->state == TRANSFORM_BARREL_IDLE && gActorGlobalState.bossFightPhase == 4) {
        playerState = gPrimaryPlayerActor->customState;

        sfxStopChannel(0x6B, 1);
        if (gCurrentActor->actorType != ACTOR_DRAGON_CHUNKY_SIZE_BARREL) {
            sfxAllocateChannel(0xF, 1.0f);
        }
        if (state->setsFlag != 0) {
            s32 flag = -1;

            if (gCurrentActor->actorType == ACTOR_RAMBI_CRATE) {
                flag = 0xF;
            } else if (gCurrentActor->actorType == ACTOR_ENGUARDE_CRATE) {
                flag = 0x10;
            }
            if (flag >= 0) {
                flagSet(flag, 1, 1);
            }
            playerState->canRevertTransform = 1;
        }
        if (gGlobalCutsceneFlags & 2) {
            state->timer = 0x1E;
        } else {
            switch (gCurrentActor->actorType) {
            case ACTOR_DRAGON_CHUNKY_SIZE_BARREL:
                state->timer = 0x32;
                break;
            case ACTOR_LANKY_SPEED_BARREL:
                state->timer = 0x1E;
                break;
            default:
                state->timer = 0x64;
                break;
            }
        }
        if (state->refillCount != 0) {
            s32 queued = slotQueueGetValue(5, playerState->playerIndex);
            s32 step = slotQueueGetCountStep(5) * state->refillCount;

            if (queued < step) {
                slotQueueAddValue(SLOT_ABILITY_ENERGY, playerState->playerIndex, step - queued);
            }
        }
        gCurrentActor->state = TRANSFORM_BARREL_WOBBLE;
        gCurrentActor->collisionMode = 1;
        state->player = gActorGlobalState.targetActor;
        gCurrentActor->flags |= 0x200000;
        if (!(gGlobalOverlayFlags & 0x2000)) {
            if (state->player->collisionFlags & 1) {
                riderState = state->player->customState;

                if (riderState->actor != NULL) {
                    actorDespawn(riderState->actor);
                    riderState->actor = NULL;
                    camSetFollowMode(riderState->camActor);
                }
            }
        }
        state->player->collisionMode = 1;
    }

    if (gCurrentActor->state < 0x14) {
        s32 itemCount = 0;
        s32 allowed = 0;

        if (gPlayerCharacterId[0] < 5) {
            itemCount = gPlayerInventoryTable[0].kong[gPlayerCharacterId[0]].moveLevel;
        }
        player = gPrimaryPlayerActor;
        if (player->actorType == ACTOR_PLAYER_TINY && gCurrentActor->actorType == ACTOR_TINY_SIZE_BARREL && itemCount > 0) {
            allowed = 1;
        }
        if (player->actorType == ACTOR_PLAYER_CHUNKY && gCurrentActor->actorType == ACTOR_CHUNKY_SIZE_BARREL && itemCount > 0) {
            allowed = 1;
        }
        if (player->actorType == ACTOR_PLAYER_CHUNKY && gCurrentActor->actorType == ACTOR_DRAGON_CHUNKY_SIZE_BARREL && itemCount > 0) {
            allowed = 1;
        }
        if (player->actorType == ACTOR_PLAYER_LANKY && gCurrentActor->actorType == ACTOR_LANKY_SPEED_BARREL && itemCount >= 3) {
            allowed = 1;
        }
        if (player->actorType == ACTOR_PLAYER_DONKEY && gCurrentActor->actorType == ACTOR_DK_INVINCIBILITY_BARREL && itemCount >= 2) {
            allowed = 1;
        }
        if (player->actorType == ACTOR_PLAYER_LANKY && gCurrentActor->actorType == ACTOR_ENGUARDE_CRATE) {
            allowed = 1;
        }
        if (gCurrentActor->actorType == ACTOR_RAMBI_CRATE) {
            allowed = 1;
        }
        if (gCurrentActor->actorType == ACTOR_BOAT_CRATE && player->actorType == ACTOR_PLAYER_ENGUARDE) {
            activePlayerState = player->customState;
            if (activePlayerState->actor == NULL) {
                allowed = 1;
            }
        }
        if (allowed != 0) {
            gCurrentActor->flags |= 0x8000;
            *(u16 *)&gCurrentActor->interactionType = 1; // FAKE: unsigned u16 store keeps constant 1 out of the hoisted-constant web
        } else {
            gCurrentActor->flags &= ~0x8000;
            gCurrentActor->alpha = 0x78;
            gCurrentActor->interactionType = 2;
        }
    } else {
        gCurrentActor->interactionType = 1;
    }
    if (gActivePlayerState->barrelCooldown != 0) {
        gCurrentActor->interactionType = 2;
    }

    switch (gCurrentActor->state) {
    case TRANSFORM_BARREL_IDLE:
        if (gCurrentActor->actorType != ACTOR_RAMBI_CRATE && gCurrentActor->actorType != ACTOR_ENGUARDE_CRATE && gCurrentActor->actorType != ACTOR_BOAT_CRATE) {
            animSetSpeed(gCurrentActor, 0, 0.5f);
            animSetLoopMode(gCurrentActor, 0, 0);
            animSetEndFrame(gCurrentActor, 0, 9);
            animSetLoopLimit(gCurrentActor, 0, 0x32);
        }
        break;

    case TRANSFORM_BARREL_WOBBLE:
        if (state->timer < 0x1E) {
            switch (gCurrentActor->actorType) {
            case ACTOR_CHUNKY_SIZE_BARREL:
            case ACTOR_DRAGON_CHUNKY_SIZE_BARREL:
                state->scale += (gCurrentActor->actorType == ACTOR_CHUNKY_SIZE_BARREL) ? 0.004 : 0.008;
                gCurrentActor->y += 0.6;
                if ((gCurrentActor->y - state->baseY) > 25.0f) {
                    gCurrentActor->y = state->baseY + 25.0f;
                }
                break;
            case ACTOR_TINY_SIZE_BARREL:
                state->scale -= 0.001;
                gCurrentActor->y += 0.6;
                if ((gCurrentActor->y - state->baseY) > 25.0f) {
                    gCurrentActor->y = state->baseY + 25.0f;
                }
                break;
            case ACTOR_RAMBI_CRATE:
            case ACTOR_ENGUARDE_CRATE:
            case ACTOR_BOAT_CRATE:
                state->scale += 0.006;
                break;
            }
        }
        gCurrentActor->sub4->scaleX = sinApprox(state->wobbleFrame * 0.11) * 0.1 + state->scale;
        gCurrentActor->sub4->scaleY = sinApprox(state->wobbleFrame * 0.2352) * 0.1 + state->scale;
        gCurrentActor->sub4->scaleZ = sinApprox(state->wobbleFrame * 0.176) * 0.1 + state->scale;
        state->wobbleFrame++;
        if (gCurrentActor->actorType != ACTOR_RAMBI_CRATE && gCurrentActor->actorType != ACTOR_ENGUARDE_CRATE && gCurrentActor->actorType != ACTOR_BOAT_CRATE) {
            gCurrentActor->yaw += state->spinSpeed;
            state->spinSpeed += 10;
            if (state->spinSpeed >= 0x65) {
                state->spinSpeed = 0x64;
            }
        }
        actorAppendMoveTarget3D(gCurrentActor, state->player, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 2, 1);
        state->timer--;
        if (state->timer == 0) {
            state->timer = 0xC;
            gCurrentActor->state = TRANSFORM_BARREL_PAUSE;
            if (gCurrentActor->actorType != ACTOR_RAMBI_CRATE && gCurrentActor->actorType != ACTOR_ENGUARDE_CRATE && gCurrentMap != MAP_CRYSTAL_CAVES_RACE && !(gGlobalOverlayFlags & 1)) {
                slotQueueUpdate(SLOT_ABILITY_ENERGY, 1, 0);
            }
        }
        break;

    case TRANSFORM_BARREL_PAUSE:
        state->timer--;
        if (state->timer == 0) {
            gCurrentActor->state = TRANSFORM_BARREL_BURST;
        }
        break;

    case TRANSFORM_BARREL_BURST: {
        s16 sound = 0;
        switch (gCurrentActor->actorType) {
        case ACTOR_TINY_SIZE_BARREL:
            sound = 0x10;
            sfxPlayOnFreeSlot(0x1A5, 0x58EF, 63.0f, 1.0f, 0, 0);
            break;
        case ACTOR_CHUNKY_SIZE_BARREL:
            sound = 0x11;
            sfxPlayOnFreeSlot(0xC7, 0x7FFF, 63.0f, 1.0f, 0, 0);
            break;
        case ACTOR_RAMBI_CRATE:
            sound = 0x24;
            sfxPlayOnFreeSlot(0x2EC, 0x7FFF, 63.0f, 1.0f, 0, 0);
            gGlobalPauseFlags |= 0x400;
            break;
        case ACTOR_DK_INVINCIBILITY_BARREL:
            sound = 0x47;
            break;
        case ACTOR_LANKY_SPEED_BARREL:
            sound = 0x49;
            break;
        case ACTOR_ENGUARDE_CRATE:
            sound = 0x7C;
            gGlobalPauseFlags |= 0x400;
            break;
        }
        if (sound != 0 && !(gGlobalCutsceneFlags & 2)) {
            switch (gCurrentMap) {
            case 3:
            case MAP_HIDEOUT_HELM:
            case MAP_CRYSTAL_CAVES_RACE:
            case 0xD1:
                break;
            default:
                sfxAllocateChannel(sound, 1.0f);
                break;
            }
        }
        sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x9C, 0xFF, 0x7F, 0);
        sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x9D, 0xFF, 0x7F, 0);
        if (gCurrentActor->actorType != ACTOR_RAMBI_CRATE && gCurrentActor->actorType != ACTOR_ENGUARDE_CRATE && gCurrentActor->actorType != ACTOR_BOAT_CRATE) {
            animResetEndFrame(gCurrentActor, 0);
            animSetFrameAndSubframe(gCurrentActor, 0, 0xA, 0.0f);
        }
        actorGetNodePos(gCurrentActor, 1, &nodeX, &nodeY, &nodeZ);
        actorAppendCallback(state->player, gCurrentActor, ACTOR_CB_SET_VISIBLE, 1, 0, NULL);
        {
            s16 angle;
            if (gCurrentActor->actorType == ACTOR_RAMBI_CRATE) {
                angle = gPlayerSlots->camYawInt & 0xFFF;
            } else {
                angle = state->player->yaw;
            }
            actorAppendPlayerLaunch(gCurrentActor, state->player, angle, -40.0f, 0);
        }
        actorSetInteractionTimer(state->player);
        tagBarrelDespawnEffects();
        gCurrentActor->state = TRANSFORM_BARREL_EFFECT_ACTIVE;
        if (gCurrentActor->actorType == ACTOR_DK_INVINCIBILITY_BARREL) {
            sfxPlayOnFreeSlot(0x231, 0x58EF, 63.0f, 1.0f, 0, 0);
        }
        if (gCurrentActor->actorType == ACTOR_LANKY_SPEED_BARREL) {
            sfxPlayOnFreeSlot(0xD4, 0x58EF, 63.0f, 1.0f, 0, 0);
        }
        break;
    }

    case TRANSFORM_BARREL_EFFECT_ACTIVE: {
        playerState = state->player->customState;
        hide = 0;

        switch (gCurrentActor->actorType) {
        case ACTOR_CHUNKY_SIZE_BARREL:
        case ACTOR_TINY_SIZE_BARREL:
        case ACTOR_DRAGON_CHUNKY_SIZE_BARREL:
            if (gPlayerSlots[playerState->playerIndex].sizeMode != PLAYER_SIZE_NORMAL) {
                hide = 1;
            }
            break;
        case ACTOR_DK_INVINCIBILITY_BARREL:
            if (playerState->stateFlags & 0x10) {
                hide = 1;
            }
            break;
        case ACTOR_LANKY_SPEED_BARREL:
            if (playerState->stateFlags & 0x20) {
                hide = 1;
            }
            break;
        case ACTOR_RAMBI_CRATE:
            if (gPrimaryPlayerActor->actorType == ACTOR_PLAYER_RAMBI) {
                hide = 1;
            }
            break;
        case ACTOR_ENGUARDE_CRATE:
            if (gPrimaryPlayerActor->actorType == ACTOR_PLAYER_ENGUARDE) {
                hide = 1;
            }
            break;
        case ACTOR_BOAT_CRATE:
            if (playerState->actor != NULL) {
                hide = 1;
            }
            break;
        }

        if (hide != 0) {
            gCurrentActor->flags &= ~0x8000;
            gCurrentActor->alpha = 0;
        } else {
            gGlobalPauseFlags &= ~0x400;
            if (gCurrentActor->actorType != ACTOR_DRAGON_CHUNKY_SIZE_BARREL) {
                channel = 0;
                switch (gCurrentActor->actorType) {
                case ACTOR_LANKY_SPEED_BARREL:
                    channel = 0x49;
                    break;
                case ACTOR_ENGUARDE_CRATE:
                    channel = 0x7C;
                    break;
                case ACTOR_DK_INVINCIBILITY_BARREL:
                    channel = 0x47;
                    break;
                case ACTOR_RAMBI_CRATE:
                    channel = 0x24;
                    break;
                case ACTOR_CHUNKY_SIZE_BARREL:
                    channel = 0x11;
                    break;
                case ACTOR_TINY_SIZE_BARREL:
                    channel = 0x10;
                    break;
                }
                sfxStopChannel(channel, 0);
                sfxAllocateChannel(0xF, 1.0f);
            }
            gCurrentActor->state = TRANSFORM_BARREL_RESPAWN_DELAY;
            if ((gGlobalCutsceneFlags & 2) && gCurrentActor->actorType == ACTOR_CHUNKY_SIZE_BARREL) {
                state->timer = 1;
            } else {
                state->timer = 0x5A;
            }
        }
        break;
    }

    case TRANSFORM_BARREL_RESPAWN_DELAY:
        gCurrentActor->flags &= ~0x8000;
        gCurrentActor->alpha = 0;
        state->timer--;
        if (state->timer == 0) {
            if (gCurrentMap == MAP_KROOL_FIGHT_TINY) {
                tagBarrelTriggerRecoil();
            } else {
                tagBarrelResetMovement();
            }
            if (gCurrentActor->actorType != ACTOR_RAMBI_CRATE && gCurrentActor->actorType != ACTOR_ENGUARDE_CRATE) {
                slotQueueCancel(SLOT_ABILITY_ENERGY, 0);
            }
            if (gCurrentActor->actorType == ACTOR_DRAGON_CHUNKY_SIZE_BARREL) {
                actorDespawn(gCurrentActor);
            }
        }
        break;

    case TRANSFORM_BARREL_HIDDEN:
        for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
            if (gActorGlobalState.volumeTriggerQueueOp[i] == 1 && *gActorGlobalState.volumeTriggerQueueId[i] != 0xFF) {
                gCurrentActor->collisionMode = 2;
                gCurrentActor->state = TRANSFORM_BARREL_FADE_IN;
            }
        }
        break;

    case TRANSFORM_BARREL_FADE_IN:
        gCurrentActor->alpha += 10;
        if (gCurrentActor->alpha >= 0xF1) {
            gCurrentActor->flags |= 0x8000;
            gCurrentActor->state = TRANSFORM_BARREL_IDLE;
        }
        break;
    }

    billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, gCurrentActor->sub4->scaleX * 100.0f, gCurrentActor->sub4->scaleZ * 100.0f, 1, 0x64, gCurrentActor->alpha * 0.5, 0, 1.0f);
    actorUpdateModelMatrix(gCurrentActor, 0);
}


void tagBarrelDespawnOnKongDeselect(void) {
    s16 i;

    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        if (gActorGlobalState.volumeTriggerQueueOp[i] == 1 && *gActorGlobalState.volumeTriggerQueueId[i] == 1) {
            tagBarrelDespawnEffects();
            actorDespawn(gCurrentActor);
        }
    }
}

// Spawn data and customState of the moving launch barrel (movingLaunchBarrelUpdate): bobs, spins or sways by mode, fires the rider.
typedef struct MovingLaunchBarrelSpawnData {
    s32 frequency;
    s32 amplitude;
    s32 mode;
    s32 hidden;
} MovingLaunchBarrelSpawnData;


enum MovingLaunchBarrelMode {
    MOVING_LAUNCH_MODE_BOB_ABOVE = 0,
    MOVING_LAUNCH_MODE_SWAY = 1,
    MOVING_LAUNCH_MODE_SPIN = 2,
    MOVING_LAUNCH_MODE_AUTO_FIRE = 3,
    MOVING_LAUNCH_MODE_BOB = 4
};

typedef struct MovingLaunchBarrelState {
    Actor *rider;
    u32 phase;
    f32 baseY;
    f32 pitch;
    f32 amplitude;
    f32 frequency;
    s16 baseYaw;
    u8 launchDelay;
    u8 animDelay;
    u8 mode;
} MovingLaunchBarrelState;

extern Actor *gActivePlayerActor;


void movingLaunchBarrelUpdate(void) {
    f64 pad;
    f32 dirX;
    f32 dirZ;
    Actor *cam;
    s32 pad2;
    s16 viewYaw;
    MovingLaunchBarrelState *sub;
    u8 forceView;
    f32 camY;
    s16 i;

    sub = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->drawDistance = 0x320;
        gCurrentActor->cullMarginX = 0x14;
        gCurrentActor->cullMarginY = 0x14;
        sub->pitch = 90.0f;
        sub->baseY = gCurrentActor->y;
        sub->frequency = ((MovingLaunchBarrelSpawnData *)gCurrentActor->spawnData)->frequency / 200.0;
        sub->amplitude = ((MovingLaunchBarrelSpawnData *)gCurrentActor->spawnData)->amplitude;
        // Start the sine at 3*pi/2 (its low point).
        sub->phase = (sub->frequency != 0.0) ? 4.71238899230957031 / sub->frequency : 0;
        sub->mode = ((MovingLaunchBarrelSpawnData *)gCurrentActor->spawnData)->mode;
        sub->baseYaw = gCurrentActor->yaw;
        gCurrentActor->floorY = 99999.0f;
        collisionCheckGroundAtPoint(gCurrentActor->x, gCurrentActor->z, &gCurrentActor->floorY);
        if (sub->mode == MOVING_LAUNCH_MODE_AUTO_FIRE) {
            gCurrentActor->interactionType = 2;
        } else {
            gCurrentActor->interactionType = 1;
        }
        if (((MovingLaunchBarrelSpawnData *)gCurrentActor->spawnData)->hidden == 1) {
            gCurrentActor->state = MOVING_LAUNCH_BARREL_HIDDEN;
            gCurrentActor->collisionMode = 1;
            gCurrentActor->flags &= ~0x8000;
            gCurrentActor->alpha = 0;
        }
    }
    if (gActorGlobalState.bossFightPhase == 4) {
        sub->rider = gActorGlobalState.targetActor;
        gCurrentActor->state = MOVING_LAUNCH_BARREL_AIM;
        gCurrentActor->collisionMode = 1;
        gCurrentActor->flags |= 0x400;
        sub->animDelay = 2;
        if (sub->mode == MOVING_LAUNCH_MODE_AUTO_FIRE) {
            sub->launchDelay = 1;
        } else {
            sub->launchDelay = 2;
        }
    }
    switch (gCurrentActor->state) {
    case MOVING_LAUNCH_BARREL_IDLE:
        tagBarrelDespawnOnKongDeselect();
        break;
    case MOVING_LAUNCH_BARREL_AIM:
        gCurrentActor->flags |= 0x8000;
        switch (sub->mode) {
        case MOVING_LAUNCH_MODE_BOB_ABOVE:
        case MOVING_LAUNCH_MODE_BOB:
            if (sub->mode == MOVING_LAUNCH_MODE_BOB_ABOVE) {
                gCurrentActor->y = sinApprox(sub->phase * sub->frequency) * sub->amplitude + (sub->baseY + sub->amplitude);
            } else {
                gCurrentActor->y = sinApprox(sub->phase * sub->frequency) * sub->amplitude + sub->baseY;
            }
            actorAppendMoveTarget3D(gCurrentActor, sub->rider, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 2, 1);
            viewYaw = gCurrentActor->yaw;
            sub->phase++;
            break;
        case MOVING_LAUNCH_MODE_SPIN:
            gCurrentActor->yaw = (gCurrentActor->yaw + (s32)(sub->frequency * 200.0f)) & 0xFFF;
            viewYaw = (gCurrentActor->yaw + (s32)(sub->frequency * 200.0f)) & 0xFFF;
            break;
        case MOVING_LAUNCH_MODE_SWAY:
            gCurrentActor->yaw = ((s16)(sinApprox(sub->phase * sub->frequency) * ((sub->amplitude * 4096.0f) / 360.0f)) + sub->baseYaw) & 0xFFF;
            sub->phase++;
            viewYaw = ((s16)(sinApprox(sub->phase * sub->frequency) * ((sub->amplitude * 4096.0f) / 360.0f)) + sub->baseYaw) & 0xFFF;
            break;
        case MOVING_LAUNCH_MODE_AUTO_FIRE:
            viewYaw = gCurrentActor->yaw;
            break;
        }
        dirX = mathSinF(viewYaw) * 50.0f;
        dirZ = mathCosF(viewYaw) * 50.0f;
        if (sub->animDelay == 1) {
            controllerAnimLoadStateAsset(gCurrentActor, 0x75);
        }
        if (sub->animDelay) {
            sub->animDelay--;
        }
        if (sub->launchDelay) {
            sub->launchDelay--;
        }
        if (((gPlayerPadState[0].pressedButtons & 0xE000) || sub->mode == MOVING_LAUNCH_MODE_AUTO_FIRE) && sub->launchDelay == 0) {
            PlayerState *riderState;
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x18, 0xFF, 0x7F, 1);
            riderState = sub->rider->customState;
            controllerAnimFreeStateAsset(gCurrentActor);
            if (!(gGlobalCutsceneFlags & 2)) {
                camSetTargetScaled(riderState->camActor, sub->rider, CAM_MODE_TARGET, 0x800, (sub->mode == MOVING_LAUNCH_MODE_AUTO_FIRE) ? 0x64 : 0x32, 0, 0, 0x1E, 0x14, 0x50, 0.3f);
            }
            gActivePlayerActor->yaw = gCurrentActor->yaw;
            gActivePlayerActor->moveYaw = gCurrentActor->yaw;
            actorAppendCallback(sub->rider, gCurrentActor, ACTOR_CB_SET_VISIBLE, 1, 0, 0);
            actorAppendPlayerLaunch(gCurrentActor, sub->rider, gCurrentActor->yaw, 0.0f, (gGlobalCutsceneFlags & 2) ? 0x1F4 : 0x2BC);
            actorQueueDelayedCallback(gCurrentActor, gCurrentActor, ACTOR_CB_COLLISION_MODE, 2, 0, 0, 0xA);
            effectSetFrameDelay(2);
            effectCreateAtActorBone(&gEffectSpriteBlast, 1.6f, gCurrentActor, 1, EFFECT_ANCHOR_ACTOR_BONE);
            gCurrentActor->flags &= ~0x400;
            gCurrentActor->state = MOVING_LAUNCH_BARREL_COOLDOWN;
            gCurrentActor->subState = 0x1E;
        } else {
            cam = ((PlayerState *)sub->rider->customState)->camActor;
            switch (sub->mode) {
            case MOVING_LAUNCH_MODE_BOB_ABOVE:
                camY = sinApprox(sub->phase * sub->frequency) * sub->amplitude + (sub->baseY + sub->amplitude);
                break;
            case MOVING_LAUNCH_MODE_BOB:
                camY = sinApprox(sub->phase * sub->frequency) * sub->amplitude + sub->baseY;
                break;
            default:
                camY = gCurrentActor->y;
                break;
            }
            if (gGlobalCutsceneFlags & 2) {
                forceView = 0;
            } else {
                forceView = 1;
            }
            camSetFixedView(
                cam,
                gCurrentActor->x - dirX / 5.0,
                camY,
                gCurrentActor->z - dirZ / 5.0,
                gCurrentActor->x + dirX,
                camY,
                gCurrentActor->z + dirZ,
                forceView
            );
            if (camIsCutsceneActive() == 0) {
                renderCallbacksRegister(playerViewDrawCrosshair, gPrimaryPlayerActor, 3);
            }
        }
        break;
    case MOVING_LAUNCH_BARREL_COOLDOWN:
        tagBarrelDespawnOnKongDeselect();
        gCurrentActor->subState--;
        if (gCurrentActor->subState == 0) {
            gCurrentActor->y = sub->baseY;
            sub->phase = (sub->frequency != 0.0) ? 4.71238899230957031 / sub->frequency : 0;
            gCurrentActor->yaw = sub->baseYaw;
            gCurrentActor->state = MOVING_LAUNCH_BARREL_IDLE;
        }
        break;
    case MOVING_LAUNCH_BARREL_HIDDEN:
        for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
            if (gActorGlobalState.volumeTriggerQueueOp[i] == 1 && *gActorGlobalState.volumeTriggerQueueId[i] == 0) {
                gCurrentActor->collisionMode = 2;
                gCurrentActor->state = MOVING_LAUNCH_BARREL_FADE_IN;
            }
        }
        break;
    case MOVING_LAUNCH_BARREL_FADE_IN:
        gCurrentActor->alpha += 10;
        if (gCurrentActor->alpha >= 0xF1) {
            gCurrentActor->flags |= 0x8000;
            gCurrentActor->state = MOVING_LAUNCH_BARREL_IDLE;
        }
        break;
    }
    if (gCurrentMap == MAP_KROOL_FIGHT_DONKEY) {
        gCurrentActor->flags |= 0x400;
    }
    guRotateF(gCurrentActor->modelMtx, sub->pitch, 1.0f, 0.0f, 0.0f);
    actorUpdateModelMatrix(gCurrentActor, 1);
}




void tagBarrelUpdateInteractable(void) {
    if (gPlayerSlots->sizeMode != PLAYER_SIZE_NORMAL || (gActivePlayerState->stateFlags2 & 0x40) || gPlayerCharacterId[0] >= 5) {
        gCurrentActor->interactionType = 4;
        gCurrentActor->flags &= ~0x8000;
        gCurrentActor->alpha = 0x7F;
    } else if (gPlayerSlots->sizeMode == PLAYER_SIZE_NORMAL && !(gActivePlayerState->stateFlags & 0x40) && gPlayerCharacterId[0] < 5) {
        gCurrentActor->flags |= 0x8000;
        gCurrentActor->interactionType = 1;
    }
    if (gActivePlayerState->barrelCooldown != 0) {
        gCurrentActor->interactionType = 4;
    }
}

void tagBarrelCheckPlayerCollision(void) {
    if (gPlayerCharacterId[0] >= 5) {
        gCurrentActor->interactionType = 4;
        gCurrentActor->flags &= ~0x8000;
        gCurrentActor->alpha = 0x7F;
    } else {
        gCurrentActor->flags |= 0x8000;
        gCurrentActor->interactionType = 1;
    }
    if (gActivePlayerState->barrelCooldown != 0) {
        gCurrentActor->interactionType = 4;
    }
}

u8 tagBarrelGetKongType(void) {
    u8 ret = 0x64;

    switch (gCurrentMap) {
    case MAP_FRANTIC_FACTORY:
        if (actorListFindIdByActor(gCurrentActor) == 0xD || actorListFindIdByActor(gCurrentActor) == 0xF) {
            ret = 2;
        }
        break;
    case 0x3B:
        if (actorListFindIdByActor(gCurrentActor) == 3) {
            ret = 2;
        }
        break;
    case MAP_FUNGI_FOREST:
        if (actorListFindIdByActor(gCurrentActor) == 0x12) {
            ret = 2;
        }
        break;
    case MAP_ANGRY_AZTEC_LOBBY:
    case 0xC3:
        ret = 2;
        break;
    }
    return ret;
}

typedef struct TagBarrelActorState {
    /* 0x00 */ f32 baseY;
    /* 0x04 */ s16 bobPhase;
    /* 0x06 */ s16 destMap;
    /* 0x08 */ s16 spinSpeed;
    /* 0x0A */ s16 flagIndex;
    /* 0x0C */ u8 spawnsKong;
    /* 0x0D */ u8 timer;
    /* 0x0E */ u8 riseTimer;
} TagBarrelActorState;

typedef struct TagBarrelSpawnParams {
    /* 0x00 */ s32 destMap;
    /* 0x04 */ s32 hidden;
    /* 0x08 */ s32 flagIndex;
    /* 0x0C */ u8 pad0C[0xC];
    /* 0x18 */ f32 mountMode;
    /* 0x1C */ f32 appearMode;
} TagBarrelSpawnParams;


extern u8 gScreenRenderFlags;
extern EffectGridAsset gEffectSpriteSparklePurple;


extern s16 gBarrelMountLaunchSpeedY;

void tagBarrelActorUpdate(void) {
    s16 kong;
    s16 flag;
    f32 effectX;
    f32 effectY;
    f32 effectZ;
    s32 i;
    Vec3f offset;
    s16 *triggerId;
    s16 spawnFlag;
    f32 dist;
    u8 hidden;
    TagBarrelActorState *sub;
    f32 scaleFactor;
    u32 cullMargin;
    f32 sizeScale;
    s16 speedY;
    f32 yOffset;

    sub = gCurrentActor->customState;
    offset = gTagBarrelRestOffset;
    hidden = 0;
    if (!(gCurrentActor->flags & 0x10)) {
        scaleFactor = gCurrentActor->sub4->scaleX / 0.15;
        gCurrentActor->floorY = gCurrentActor->y;
        actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
        gCurrentActor->attachMode = 0;
        gCurrentActor->flags |= 2;
        sub->baseY = gCurrentActor->y;
        sub->bobPhase = 0;
        sub->destMap = ((TagBarrelSpawnParams *)gCurrentActor->spawnData)->destMap;
        sub->flagIndex = ((TagBarrelSpawnParams *)gCurrentActor->spawnData)->flagIndex;
        sub->riseTimer = 0;
        if (gCurrentActor->actorType == ACTOR_BONUS_BARREL) {
            flag = flagLookupIdByIndex(sub->flagIndex);
            if (flagGet(flag, 0)) {
                actorDespawn(gCurrentActor);
            }
        }
        gCurrentActor->interactionType = 1;
        if (((TagBarrelSpawnParams *)gCurrentActor->spawnData)->appearMode == 1.0 || ((TagBarrelSpawnParams *)gCurrentActor->spawnData)->appearMode == 2.0) {
            gCurrentActor->state = BONUS_BARREL_GROW;
            sub->timer = 0x14;
            gCurrentActor->sub4->scaleX = 0.02f;
            gCurrentActor->sub4->scaleY = 0.02f;
            gCurrentActor->sub4->scaleZ = 0.02f;
            if (((TagBarrelSpawnParams *)gCurrentActor->spawnData)->appearMode == 2.0) {
                sub->spawnsKong = 1;
            } else {
                sub->spawnsKong = 0;
            }
        } else if (((TagBarrelSpawnParams *)gCurrentActor->spawnData)->hidden == 1) {
            gCurrentActor->state = BONUS_BARREL_HIDDEN;
            gCurrentActor->collisionMode = 1;
            gCurrentActor->flags &= ~0x8000;
            gCurrentActor->alpha = 0;
        } else {
            gCurrentActor->state = BONUS_BARREL_IDLE;
        }
        scaleFactor -= 1.0;
        if (scaleFactor < 0.0) {
            scaleFactor = 0.0f;
        }
        cullMargin = 80.0f * scaleFactor + 20.0f;
        gCurrentActor->cullMarginX = cullMargin;
        gCurrentActor->cullMarginY = cullMargin;
    }
    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        triggerId = gActorGlobalState.volumeTriggerQueueId[i];
        switch (*triggerId) {
            case 2:
                sub->riseTimer = 0x8C;
                break;
            default: // FAKE: empty default steers the trigger queue loop (pre-existing, now tagged): without it 294, as a continue form 4, as a plain if 301
                break;
        }
    }
    if (sub->riseTimer != 0) {
        sub->riseTimer--;
        sub->baseY += 1.0;
        actorListSetPosByActor(gCurrentActor, gCurrentActor->x, sub->baseY, gCurrentActor->z);
    }
    if (gCurrentActor->state != BONUS_BARREL_HIDDEN && gCurrentActor->state != BONUS_BARREL_FADE_IN) {
        tagBarrelCheckPlayerCollision();
    }
    if (gCurrentMap == MAP_HIDEOUT_HELM_LOBBY) {
        if (gCurrentActor->state != BONUS_BARREL_GROW && gCurrentActor->state != BONUS_BARREL_EJECT && gCurrentActor->state != BONUS_BARREL_BREAK && gCurrentActor->state != BONUS_BARREL_REARM) {
            if (gActivePlayerState->stateFlags & 0x40) {
                gCurrentActor->collisionMode = 2;
                gCurrentActor->flags |= 0x8000;
            } else {
                hidden = 1;
                gCurrentActor->collisionMode = 1;
                gCurrentActor->flags &= ~0x8000;
                gCurrentActor->alpha = 0;
            }
        }
    }
    if ((gCurrentActor->flags & 0x100) && (gCurrentActor->state == BONUS_BARREL_IDLE || gCurrentActor->state == BONUS_BARREL_ENTER || (gCurrentActor->state >= 0xA && gCurrentActor->state < 0xD)) && hidden == 0) {
        dist = (gPlayerSlots->camZ - gCurrentActor->z) * (gPlayerSlots->camZ - gCurrentActor->z) +
               ((gPlayerSlots->camX - gCurrentActor->x) * (gPlayerSlots->camX - gCurrentActor->x) +
                (gPlayerSlots->camY - gCurrentActor->y) * (gPlayerSlots->camY - gCurrentActor->y));
        if (dist < 40000.0f) {
            sizeScale = gCurrentActor->sub4->scaleX / 0.15;
            effectX = (randomNonNegative() >> 15) % (s32)(30.0f * sizeScale) - 15.0 * sizeScale + gCurrentActor->x;
            effectY = (randomNonNegative() >> 15) % (s32)(30.0f * sizeScale) - 15.0 * sizeScale + gCurrentActor->y;
            effectZ = (randomNonNegative() >> 15) % (s32)(30.0f * sizeScale) - 15.0 * sizeScale + gCurrentActor->z;
            effectSetDepth(1);
            effectSetFlags(4);
            if (gCurrentActor->state == BONUS_BARREL_IDLE) {
                effectSetCallback(effectZSpinMatrixUpdate);
                effectCreateAtPosition(&gEffectSpriteSparklePurple, 0.5f, effectX, effectY, effectZ);
            } else {
                effectSetSpeed((s32)(gCurrentActor->sub4->scaleX * 100.0f) + (sub->spinSpeed << 16));
                effectSetCallback(effectOrbitXZUpdate);
                effectCreateAtPosition(&gEffectSpriteSparklePurple, 0.5f, gCurrentActor->x, effectY, gCurrentActor->z);
            }
        }
    }
    actorUpdatePrevContactFlags(gCurrentActor);
    switch (gCurrentActor->state) {
    case BONUS_BARREL_IDLE:
        if (gActorGlobalState.bossFightPhase == 4) {
            gCurrentActor->state = BONUS_BARREL_ENTER;
            gCurrentActor->collisionMode = 1;
            sub->spinSpeed = 0;
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x261, 0xFF, 0x64, 1);
            camStartPath(NULL, 0x1F, 5);
            if (actorFindByType(0x25) != NULL) {
                actorSetCustomFloat(gCurrentActor, 6, 1.0f);
            } else {
                actorSetCustomFloat(gCurrentActor, 6, 0.0f);
            }
        } else {
            for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
                if (gActorGlobalState.volumeTriggerQueueOp[i] == 1 && *gActorGlobalState.volumeTriggerQueueId[i] == 1) {
                    gCurrentActor->state = BONUS_BARREL_HIDDEN;
                    gCurrentActor->collisionMode = 1;
                    gCurrentActor->flags &= ~0x8000;
                    gCurrentActor->alpha = 0;
                }
            }
        }
        break;
    case BONUS_BARREL_ENTER:
        sub->spinSpeed += 0x1E;
        if (sub->spinSpeed >= 0x191) {
            sub->spinSpeed = 0x190;
        }
        gCurrentActor->yaw += sub->spinSpeed;
        if (sub->spinSpeed >= 0xC9) {
            gCurrentActor->sub4->scaleX -= 0.005;
            gCurrentActor->sub4->scaleY -= 0.005;
            gCurrentActor->sub4->scaleZ -= 0.005;
            if (gCurrentActor->sub4->scaleX < 0.02) {
                gCurrentActor->state = BONUS_BARREL_WARP;
            }
        }
        break;
    case BONUS_BARREL_WARP:
        actorSetCustomFloat(gCurrentActor, 7, 1.0f);
        if (!(gScreenRenderFlags & 1) || gCurrentActor->actorType != ACTOR_HIDEOUT_BONUS) {
            mapSaveSlotAndTransition(sub->destMap, 0, 0, 3);
        }
        actorDespawn(gCurrentActor);
        break;
    case BONUS_BARREL_GROW:
        if (sub->timer != 0) {
            sub->timer -= 1;
        }
        if (sub->timer == 5) {
            gCurrentActor->collisionMode = 1;
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x262, 0xFF, 0x64, 1);
        }
        if (sub->timer == 0) {
            f32 growthLeft;

            gCurrentActor->sub4->scaleX += 0.005;
            gCurrentActor->sub4->scaleY += 0.005;
            gCurrentActor->sub4->scaleZ += 0.005;
            if (gCurrentActor->sub4->scaleX >= 0.15) {
                gCurrentActor->state = BONUS_BARREL_EJECT;
            }
            growthLeft = (0.15 - gCurrentActor->sub4->scaleX) / 0.13;
            sub->spinSpeed = growthLeft * 400.0f;
            gCurrentActor->yaw += sub->spinSpeed;
        }
        break;
    case BONUS_BARREL_EJECT:
        sub->timer = 0x32;
        sub->spinSpeed = 0;
        actorAppendCallback(gPrimaryPlayerActor, gCurrentActor, ACTOR_CB_SET_VISIBLE, 1, 0, NULL);
        if (((TagBarrelSpawnParams *)gCurrentActor->spawnData)->mountMode == 1.0) {
            speedY = gBarrelMountLaunchSpeedY;
        } else {
            speedY = 0xB4;
        }
        actorAppendPlayerLaunch(gCurrentActor, gPrimaryPlayerActor, (gCurrentActor->yaw + 0x800) & 0xFFF, speedY, 0);
        if (((TagBarrelSpawnParams *)gCurrentActor->spawnData)->mountMode == 1.0) {
            PlayerState *playerState = gPrimaryPlayerActor->customState;
            playerMountBarrel(gPrimaryPlayerActor, 0);
            playerState->isHoldingObject = 1;
            playerState->hitActorType = 0x31;
            playerState->hitActorId = -1;
            sfxAllocateChannel(0x48, 1.0f);
        }
        actorSetCustomFloat(gCurrentActor, 1, 0.0f);
        actorSetCustomInt(gCurrentActor, 7, 0);
        if (sub->spawnsKong != 0) {
            gCurrentActor->state = BONUS_BARREL_BREAK;
            if (tagBarrelGetKongType() == 2) {
                camStartPath(gPrimaryPlayerActor, 0x26, 5);
            }
        } else {
            gCurrentActor->interactionType = 1;
            gCurrentActor->state = BONUS_BARREL_REARM;
        }
        break;
    case BONUS_BARREL_BREAK:
        sub->timer--;
        if (sub->timer < 0x28) {
            offset.x = (randomLcgNext() / 1000 % 50 - 25.0) / 5.0;
            offset.y = (randomLcgNext() / 1000 % 50 - 25.0) / 5.0;
            offset.z = (randomLcgNext() / 1000 % 50 - 25.0) / 5.0;
        }
        if (sub->timer == 0) {
            tagBarrelDespawnEffects();
            if (sub->flagIndex != 0) {
                spawnFlag = flagLookupIdByIndex(sub->flagIndex);
            } else {
                spawnFlag = -1;
            }
            kong = tagBarrelGetKongType();
            switch (gCurrentMap) {
            case 0xBC:
                flagSet(0x28, 1, 2);
                break;
            case 0xBA:
                flagSet(0x32, 1, 2);
                break;
            default:
                yOffset = -8.0f;
                if (gCurrentMap == MAP_ANGRY_AZTEC_LOBBY) {
                    yOffset = -10.0f;
                }
                actorSpawnNodeEntryScaled(0x2D, gCurrentActor->x, gCurrentActor->y + yOffset, gCurrentActor->z, 0, kong, spawnFlag, NULL);
                sfxAllocateChannel(0x14, 1.0f);
                actorDespawn(gCurrentActor);
                break;
            }
        }
        break;
    case BONUS_BARREL_HIDDEN:
        for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
            if (gActorGlobalState.volumeTriggerQueueOp[i] == 1 && *gActorGlobalState.volumeTriggerQueueId[i] == 0) {
                gCurrentActor->collisionMode = 2;
                gCurrentActor->state = BONUS_BARREL_FADE_IN;
                sfxAllocateChannel(0x28, 1.0f);
            }
        }
        break;
    case BONUS_BARREL_FADE_IN:
        gCurrentActor->alpha += 0xA;
        if (gCurrentActor->alpha >= 0xF1) {
            gCurrentActor->flags |= 0x8000;
            gCurrentActor->state = BONUS_BARREL_IDLE;
        }
        break;
    case BONUS_BARREL_REARM:
        sub->timer--;
        if (sub->timer == 0) {
            gCurrentActor->collisionMode = 2;
            gCurrentActor->state = BONUS_BARREL_IDLE;
        }
        break;
    }
    if (gCurrentActor->state != BONUS_BARREL_HIDDEN) {
        billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0xC, 0xC, 1, 0x64, 0x78, 0, 1.0f);
    }
    gCurrentActor->yaw += 0x50;
    gCurrentActor->y = mathSinF(sub->bobPhase) * 5.0 + sub->baseY;
    sub->bobPhase += 0x3C;
    guTranslateF(gCurrentActor->modelMtx, offset.x, offset.y, offset.z);
    actorUpdateModelMatrix(gCurrentActor, 1);
}


void tagBarrelCheckDespawn(void) {
    TagBarrelActorState *sub = gCurrentActor->customState;

    if (!(gCurrentActor->flags & 0x10)) {
        if (flagGet(0x302, 0) != 0) {
            actorDespawn(gCurrentActor);
            return;
        }
    }
    tagBarrelActorUpdate();
    if (gCurrentActor->state == BONUS_BARREL_BREAK && sub->timer < 3) {
        flagSet(gTagBarrelDoneFlags[sub->flagIndex], 1, 2);
        tagBarrelDespawnEffects();
        actorDespawn(gCurrentActor);
    }
}

void tagBarrelUpdateStateCheck(void) {
    TagBarrelActorState *sub = gCurrentActor->customState;
    s32 flag;
    s32 count;
    s32 i;

    tagBarrelActorUpdate();
    if (flagGet(0x17F, 0) == 0) {
        gCurrentActor->state = BONUS_BARREL_HIDDEN;
        gCurrentActor->collisionMode = 1;
        gCurrentActor->flags &= ~0x8000;
        gCurrentActor->alpha = 0;
    } else {
        if (flagGet(0x187, 0) == 0) {
            count = 0;
            if (gCurrentActor->state == BONUS_BARREL_EJECT) {
                i = 0;
                do {
                    count += (flagGet(i + 0x182, 0) != 0);
                } while (++i != 4);
                if (count == 4) {
                    camStartPath(gPrimaryPlayerActor, 3, 1);
                    flagSet(0x187, 1, 0);
                }
            }
        }
        switch (sub->destMap) {
        case MAP_DIVE_CHALLENGE:
            flag = 0x182;
            break;
        case MAP_VINE_CHALLENGE:
            flag = 0x183;
            break;
        case MAP_ORANGE_CHALLENGE:
            flag = 0x184;
            break;
        case MAP_BARREL_CHALLENGE:
            flag = 0x185;
            break;
        }
        if (flagGet(flag, 0) != 0) {
            sub->spawnsKong = 1;
            sub->flagIndex = 0;
            if (gCurrentActor->state == BONUS_BARREL_IDLE) {
                gCurrentActor->state = BONUS_BARREL_HIDDEN;
                gCurrentActor->collisionMode = 1;
                gCurrentActor->flags &= ~0x8000;
                gCurrentActor->alpha = 0;
            }
        } else if (gCurrentActor->state == BONUS_BARREL_HIDDEN) {
            gCurrentActor->collisionMode = 2;
            gCurrentActor->state = BONUS_BARREL_FADE_IN;
        }
    }
    if (gCurrentActor->state == BONUS_BARREL_BREAK && sub->timer < 3) {
        tagBarrelDespawnEffects();
        actorDespawn(gCurrentActor);
    }
}

typedef struct RocketbarrelState {
    s16 timer;
    s16 pad2;
    Actor *rider;
} RocketbarrelState;




void rocketbarrelUpdate(void) {
    RocketbarrelState *state;
    s32 pad[3];

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->floorY = 99999.0f;
        collisionCheckGroundAtPoint(gCurrentActor->x, gCurrentActor->z, &gCurrentActor->floorY);
        if (*(s32 *)gCurrentActor->spawnData == 1) {
            if (tagBarrelIsSpecial(gCurrentActor) == 0) {
                gCurrentActor->state = ROCKETBARREL_HIDDEN;
                gCurrentActor->collisionMode = 1;
                gCurrentActor->flags &= ~0x8000;
                gCurrentActor->alpha = 0;
            }
        }
    }
    if ((gCurrentActor->state == ROCKETBARREL_IDLE) && (gActorGlobalState.bossFightPhase == 4)) {
        state->timer = 0xA;
        gCurrentActor->state = ROCKETBARREL_ENTER;
        gCurrentActor->collisionMode = 1;
        state->rider = gActorGlobalState.targetActor;
        gCurrentActor->flags |= 0x200000;
        switch (gCurrentMap) {
        case MAP_HIDEOUT_HELM:
        case 0xC9:
        case MAP_KROOL_FIGHT_DIDDY:
            break;
        default:
            sfxAllocateChannel(0x48, 1.0f);
            break;
        }
    }
    switch (gCurrentActor->state) {
    case ROCKETBARREL_IDLE: {
        s32 itemCount;
        if (gPlayerCharacterId[0] < 5) {
            itemCount = gPlayerInventoryTable[0].kong[gPlayerCharacterId[0]].moveLevel;
        }
        if (gPrimaryPlayerActor->actorType == ACTOR_PLAYER_DIDDY && itemCount >= 2) {
            gCurrentActor->flags |= 0x8000;
            gCurrentActor->interactionType = 1;
        } else {
            gCurrentActor->flags &= ~0x8000;
            gCurrentActor->alpha = 0x78;
            gCurrentActor->interactionType = 2;
        }
        billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0xC, 0xC, 1, 0x64, 0x78, 0, 1.0f);
        break;
    }
    case ROCKETBARREL_ENTER:
        state->timer--;
        if (state->timer == 0) {
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x1C6, 0xFF, 0x7F, 0);
            gCurrentActor->state = ROCKETBARREL_MOUNT;
            slotQueueUpdate(SLOT_ABILITY_ENERGY, (gGlobalCutsceneFlags & 2) ? 0 : 1, 0);
        }
        break;
    case ROCKETBARREL_MOUNT:
        tagBarrelDespawnEffects();
        gCurrentActor->flags &= ~0x8000;
        gCurrentActor->alpha = 0;
        actorAppendCallback(state->rider, gCurrentActor, ACTOR_CB_SET_VISIBLE, 1, 0, 0);
        actorAppendPlayerLaunch(gCurrentActor, state->rider, state->rider->yaw, gBarrelMountLaunchSpeedY, 0);
        playerMountBarrel(state->rider, gCurrentActor);
        gActivePlayerState->isHoldingObject = 1;
        gCurrentActor->state = ROCKETBARREL_IN_USE;
        break;
    case ROCKETBARREL_IN_USE:
        if (gActorGlobalState.notifyReceived != 0) {
            gCurrentActor->flags |= 0x8000;
            gCurrentActor->collisionMode = 2;
            gCurrentActor->flags &= ~0x200000;
            gCurrentActor->state = ROCKETBARREL_IDLE;
        }
        break;
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
    case 18:
    case 19:
        break;
    case ROCKETBARREL_HIDDEN: {
        s16 i;
        for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
            if (gActorGlobalState.volumeTriggerQueueOp[i] == 1) {
                gCurrentActor->collisionMode = 2;
                gCurrentActor->state = ROCKETBARREL_FADE_IN;
            }
        }
        break;
    }
    case ROCKETBARREL_FADE_IN:
        gCurrentActor->alpha += 10;
        if (gCurrentActor->alpha >= 0xF1) {
            gCurrentActor->flags |= 0x8000;
            gCurrentActor->state = ROCKETBARREL_IDLE;
        }
        break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

typedef struct CannonState {
    u8 shotsLeft;
    u8 resetTimer;
    u8 active;
    u8 used;
    Actor *rider;
    s16 aimYaw;
} CannonState;





void cannonUpdate(void) {
    CannonState *sub = gCurrentActor->customState;
    Actor *cam;
    f32 sinOff;
    f32 cosOff;
    s32 i;
    u8 resetFlag = 0;
    u8 latchFlag = 0;
    Actor *child;
    f32 x;
    f32 y;
    f32 pitch;
    f32 sinV;
    f32 z;
    f32 dz;
    f32 dx;
    f32 cosV;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->interactionType = 1;
        sub->active = 0;
        sub->aimYaw = 0;
        sub->resetTimer = 0;
        sub->used = 0;
    }
    if (gCurrentActor->state == CANNON_FIRING || gCurrentActor->state == CANNON_EXIT) {
        cam = ((PlayerState *)sub->rider->customState)->camActor;
        sub->aimYaw -= gPlayerPadState[0].stickX * 0.08 * gCannonYawStickScale * 4096.0 / 360.0;
        sub->aimYaw &= 0xFFF;
        sinOff = mathSinF(sub->aimYaw) * gCannonAimDistance;
        cosOff = mathCosF(sub->aimYaw) * gCannonAimDistance;
        gCannonAimPitch -= gPlayerPadState[0].stickY * 0.04 * gCannonPitchStickScale;
        if (gCannonAimPitch > 50.0) {
            gCannonAimPitch = 50.0f;
        }
        if (gCannonAimPitch < -50.0) {
            gCannonAimPitch = -50.0f;
        }
        x = gCurrentActor->x;
        y = gCurrentActor->y + gCannonEyeHeight;
        z = gCurrentActor->z;
        camSetFixedView(cam, x, y, z, x + sinOff, y + gCannonAimPitch, gCurrentActor->z + cosOff, 0);
        if (camIsCutsceneActive() == 0) {
            renderCallbacksRegister(playerViewDrawCrosshair, gPrimaryPlayerActor, 3);
            renderCallbacksRegister(playerViewDrawCenterMask, gPrimaryPlayerActor, 3);
        }
        actorSetTriangleEnableById(gCurrentActor, 0, 0);
    } else {
        actorSetTriangleEnableById(gCurrentActor, 0, 1);
    }
    if (sub->active != 0) {
        renderCallbacksRegister(renderRemainingShotsHUD, sub, 3);
    }
    child = gCurrentActor->parentActor;
    if (child != NULL && sub->active != 0 && child->state == COUNTDOWN_EXPIRED && sub->resetTimer == 0) {
        sub->resetTimer = 0x1E;
    }
    if (sub->resetTimer != 0) {
        sub->resetTimer--;
        if (sub->resetTimer == 0) {
            resetFlag = 1;
        }
    }
    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        if (gActorGlobalState.volumeTriggerQueueOp[i] == 1) {
            latchFlag = 1;
            sub->used = 1;
        }
    }
    if (resetFlag != 0 || latchFlag != 0) {
        sub->active = 0;
        if (gCurrentActor->state == CANNON_FIRING || gCurrentActor->state == CANNON_EXIT) {
            gCurrentActor->state = CANNON_EXIT;
        } else {
            gCurrentActor->state = CANNON_IDLE;
            gCurrentActor->collisionMode = 2;
        }
        child = gCurrentActor->parentActor;
        if (child != NULL) {
            actorDespawn(child);
            gCurrentActor->parentActor = NULL;
        }
        if (resetFlag) {
            csModelStateSetFirstByte(0x30, 0);
            csModelStateSetFirstByte(0x2F, 0);
            csModelStateSetFirstByte(0x31, 0);
        }
    }
    switch (gCurrentActor->state) {
    case CANNON_IDLE:
        gCurrentActor->interactionType = 1;
        if (gActorGlobalState.bossFightPhase == 5 && sub->used == 0) {
            gCurrentActor->state = CANNON_AWAIT_RIDER;
            gCurrentActor->interactionType = 2;
        }
        break;
    case CANNON_AWAIT_RIDER:
        if (gActorGlobalState.bossFightPhase == 4) {
            gCurrentActor->state = CANNON_FIRING;
            sub->shotsLeft = 6;
            sub->rider = gActorGlobalState.targetActor;
            if (sub->active == 0) {
                csModelStateSetFirstByte(0x30, 0xA);
                sub->active = 1;
                hudSpawnCountdownTimer(0xC8, 0x20, gCannonTimeLimit);
                hudCountdownTimerStart(gSpawnedActor);
                gCurrentActor->flags |= 0x200000;
            }
            gCurrentActor->flags &= ~4;
            gCurrentActor->collisionMode = 1;
        }
        break;
    case CANNON_FIRING:
        if ((gPlayerPadState[0].pressedButtons & 0x2000) && actorCountOwnedByClass(gCurrentActor, 4, 0) == 0 && sub->shotsLeft != 0) {
            projectileSetTargetCoords(gCurrentActor->x, gCurrentActor->y + gCannonEyeHeight, gCurrentActor->z);
            dz = gPlayerSlots->focusZ - gPlayerSlots->camZ;
            dx = gPlayerSlots->focusX - gPlayerSlots->camX;
            pitch = mathAtan2(gPlayerSlots->focusY - gPlayerSlots->camY, sqrtf(dz * dz + dx * dx));
            sinV = sinApprox(pitch) * gCannonShotSpeed;
            cosV = cosApprox(pitch) * gCannonShotSpeed;
            projectileSpawnNodeEntry(0x4A, 0, 0.6f, sub->aimYaw, cosV, sinV, gCurrentActor);
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x17, 0xFF, 0x7F, 0x19);
            sub->shotsLeft--;
            if (sub->shotsLeft == 0) {
                gCurrentActor->state = CANNON_EXIT;
            }
        }
        break;
    case CANNON_EXIT:
        if (actorCountOwnedByClass(gCurrentActor, 4, 0) == 0) {
            actorAppendCallback(sub->rider, gCurrentActor, ACTOR_CB_SET_VISIBLE, 1, 0, NULL);
            actorAppendMoveTarget3D(gCurrentActor, sub->rider, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z - 42.0f, 2, 1);
            sub->rider->flags &= ~8;
            playerResumeLocomotion(sub->rider);
            gCurrentActor->flags |= 4;
            gCurrentActor->state = CANNON_IDLE;
            gCurrentActor->collisionMode = 2;
        }
        break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

typedef struct TagBarrelData {
    /* 0x00 */ Actor *player;
    /* 0x04 */ u16 timer;
    /* 0x06 */ s8 selected;
    /* 0x07 */ s8 previous;
    /* 0x08 */ Actor *kongs[5];
    /* 0x1C */ Actor *marker;
    /* 0x20 */ s8 direction;
    /* 0x21 */ u8 pad21;
    /* 0x22 */ s16 baseYaw;
    /* 0x24 */ f32 baseY;
    /* 0x28 */ s16 bobPhase;
    /* 0x2A */ u8 pad2A[2];
    /* 0x2C */ f32 lightR;
    /* 0x30 */ f32 lightG;
    /* 0x34 */ f32 lightB;
    /* 0x38 */ s16 playerYaw;
    /* 0x3A */ u8 pad3A[2];
    /* 0x3C */ u32 frames;
} TagBarrelData;



void tagBarrelOrbitKongs(TagBarrelData *orbit) {
    s16 slotYaw;
    f32 centerX = gCurrentActor->x;
    f32 centerY = gCurrentActor->y - 10.0f;
    f32 centerZ = gCurrentActor->z;
    s32 i;
    f32 blend;
    f32 glow;
    f32 clamped;
    s16 baseYaw;
    s16 yaw;
    Actor *kong;

    blend = (u32)orbit->timer / 20.0f;
    baseYaw = gCurrentActor->yaw;
    baseYaw = (s16)(baseYaw + (819.2 * orbit->selected)) & 0xFFF;
    baseYaw = (s16)(baseYaw - (819.2 * blend) * orbit->direction) & 0xFFF;
    for (i = 0; i < 5; i++) {
        kong = orbit->kongs[i];
        slotYaw = (s16)(4096.0 - (i * 819.2)) & 0xFFF;
        yaw = (s16)(slotYaw + baseYaw) & 0xFFF;
        kong->x = (mathSinF(yaw) * 45.0f) + centerX;
        kong->z = (mathCosF(yaw) * 45.0f) + centerZ;
        kong->y = centerY;
        if (i == orbit->selected) {
            glow = 1.0f - blend;
        } else if (i == orbit->previous) {
            glow = blend;
        } else {
            glow = 0.0f;
        }
        glow -= 0.6;
        glow *= 2.5;
        if (glow < 0) {
            glow = 0.0f;
        } else {
            if (glow > 1.0f) {
                clamped = 1.0f;
            } else {
                clamped = glow;
            }
            glow = clamped;
        }
        kong->orbitGlow = (12.0f * glow) + 3.0f;
    }
}

void actorScriptStartByKongIndex(void *actor, u16 *kongIndex, s32 index) {
    index = index * 7;
    index += *kongIndex - 2;
    actorScriptStart(actor, gActorScriptIndexTable[index]);
}




void tagBarrelSpawnKongs(TagBarrelData *orbit) {
    s32 i;
    s32 actorType;
    s16 model;
    u16 *kongIndex;
    s32 script;

    actorSpawn(0x136, 0xA8);
    orbit->marker = gSpawnedActor;
    gSpawnedActor->x = gCurrentActor->x + mathSinF(gCurrentActor->yaw) * 35.0f;
    gSpawnedActor->y = gCurrentActor->y - 10.0f - 2.0f;
    gSpawnedActor->z = gCurrentActor->z + mathCosF(gCurrentActor->yaw) * 35.0f;

    for (i = 0; i < 5; i++) {
        if (flagGet(mapGetConfigValue(gCurrentActor->actorType, i), 0)) {
            actorType = 0x13C;
            model = gTagBarrelKongs[i].model;
        } else {
            actorType = 0x13D;
            model = 0xD2;
        }
        actorSpawn(actorType, model);
        orbit->kongs[i] = gSpawnedActor;
        gSpawnedActor->yaw = gCurrentActor->yaw;
        gSpawnedActor->flags |= 0x40000000;
        if (actorType == 0x13C) {
            kongIndex = gSpawnedActor->customState;
            *kongIndex = gTagBarrelKongs[i].kongIndex;
            playerKongStopAudioChannels(gSpawnedActor, *kongIndex);
            script = (i == orbit->selected) ? 0x8B : 0x8A;
            actorScriptStartByKongIndex(gSpawnedActor, kongIndex, script);
        } else {
            u8 *blankIndex = gSpawnedActor->customState;
            *blankIndex = i;
        }
    }
    tagBarrelOrbitKongs(orbit);
}

void tagBarrelUpdateSelectedKong(void) {
    KongAnimFrameTable anims;
    u8 *kongIndex;

    if (!(gCurrentActor->flags & 0x10)) {
        anims = gTagBarrelKongAnimFrames;
        kongIndex = gCurrentActor->customState;
        gCurrentActor->flags |= 0x1000;
        animSetLoopLimit(gCurrentActor, 0, 1);
        animSetFinished(gCurrentActor, 0, 1);
        animSetFrameAndSubframe(gCurrentActor, 0, anims.frame[*kongIndex], 0.0f);
        actorScriptStart(gCurrentActor, 0x329);
    }
    gCurrentActor->tintA = gCurrentActor->orbitGlow;
    gCurrentActor->yaw += 0x32;
    gCurrentActor->yaw &= 0xFFF;
    actorUpdateModelMatrix(gCurrentActor, 0);
}

// customState of the tag-barrel weapon model (tagBarrelInteractiveUpdate).
typedef struct TagBarrelWeaponState {
    u16 kind;
    u16 pad2;
    void (*callback)(Actor *, BoneRotation *, s32 *);
    u32 lastFrame;
} TagBarrelWeaponState;

// Two-component accessor of the same actor: 0x178 is its second component.
typedef struct TagBarrelWeaponActor {
    Actor base;
    void *chains;
} TagBarrelWeaponActor;



void tagBarrelInteractiveUpdate(void) {
    s32 count;
    TagBarrelWeaponState *extra;

    count = 0;
    extra = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->flags |= 0x1000;
        gCurrentActor->sub4->boneRotations = heapAlloc(0x100);
        heapClearBlock(gCurrentActor->sub4->boneRotations);
        kongChainInit(0, ((TagBarrelWeaponActor *)gCurrentActor)->chains, extra->kind);
        switch (extra->kind) {
        case ACTOR_PLAYER_DONKEY:
            extra->callback = playerWeaponAimTarget;
            break;
        case ACTOR_PLAYER_DIDDY:
            extra->callback = kongChainUpdateDiddy;
            break;
        case ACTOR_PLAYER_TINY:
            extra->callback = playerWeaponSpawnProjectile;
            break;
        }
    } else {
        if (extra->callback != NULL) {
            extra->callback(gCurrentActor, gCurrentActor->sub4->boneRotations, &count);
        }
    }
    gCurrentActor->sub4->boneRotations[count].weight = 0;
    gCurrentActor->tintA = gCurrentActor->orbitGlow;
    gCurrentActor->yaw = mathAngleBetweenPoints2D(gPlayerSlots->camX, gPlayerSlots->camZ, gCurrentActor->x, gCurrentActor->z);
    if (currentActorAnimTryIdleVariant(0, &extra->lastFrame) != 0) {
        if (extra->kind == ACTOR_PLAYER_DIDDY || extra->kind == ACTOR_PLAYER_TINY) {
            currentActorAnimTryIdleVariant(0x81, &extra->lastFrame);
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}


s32 tagBarrelCheckKongFlag(s32 kongType, s32 setFlag) {
    struct KongFlagInfo {
        s32 value;
        u32 isSet;
        s32 found;
        s32 pad;
    } info;
    struct KongFlagInfo *p = &info;
    s32 ret;

    info.isSet = 0;
    switch (gCurrentMap) {
    default:
        return 0;
    case MAP_JUNGLE_JAPES:
    case MAP_FRANTIC_FACTORY:
    case MAP_GLOOMY_GALLEON:
    case MAP_ANGRY_AZTEC:
    case MAP_TROFF_N_SCOFF:
    case MAP_FUNGI_FOREST:
        info.found = playerGetActorTypeFlag(&info.value);
        if (info.found != 0) {
            info.isSet = flagGet(info.value, 0);
            if (setFlag != 0 && info.isSet == 0) {
                flagSet(info.value, 1, 0);
                camStartPath(gPrimaryPlayerActor, 0x19, 4);
                gCurrentActor->collisionMode = 1;
                gCurrentActor->subState = KONG_SWAP_STEP_INTRO;
            }
        }
        ret = p->found != 0; // FAKE: alias p: found read as a uilod through p (lw v0,0x28(sp) at 0x7f60) is not copy-propagated into the test, so ret stays a candidate coloured $v0 (move v0,t3 at 0x7f6c); info.found propagates ret away (lw t3; sltu t4; beqzl t4)
        if (ret != 0) {
            return info.isSet == 0;
        }
        // ORIG: no final return; when found == 0 the target branches past the isSet test (beqz t3,0x7f7c at 0x7f68) to the epilogue (jr ra at 0x7f84) with ret in $v0 from move v0,t3 in the delay slot (0x7f6c); return 0 gives move v0,zero plus a b (2 lines), return ret 8, ret = isSet == 0 + return ret 8
    }
}



void tagBarrelStartSelection(TagBarrelData *data) {
    s32 pad1[2];
    Actor *player;
    PlayerState *playerState;
    s32 kong;
    s32 light;

    switch (gCurrentActor->subState) {
    case KONG_SWAP_STEP_INTRO:
        if (camIsCutsceneActive() == 0) {
            gCurrentActor->collisionMode = 2;
            gCurrentActor->subState = KONG_SWAP_STEP_WAIT;
        }
        break;
    case KONG_SWAP_STEP_WAIT:
    case KONG_SWAP_STEP_INTRO_PENDING:
        if (gActorGlobalState.bossFightPhase == 4) {
            data->player = gActorGlobalState.targetActor;
            data->player->collisionMode = 1;
            ((PlayerState *)data->player->customState)->stateFlags |= 0x20000000;
            gCurrentActor->subState = KONG_SWAP_STEP_ENTER;
            data->timer = 2;
            data->frames = 0;
        }
        break;
    case KONG_SWAP_STEP_ENTER:
        if (data->timer != 0) {
            data->timer--;
        } else {
            player = data->player;
            light = player->chunkIndex;
            playerState = player->customState;
            if (light == -1) {
                light = 0;
            }
            playerRestoreKongState(data->player, playerState);
            playerRevertAnimalTransformation(data->player, playerState);
            lightGetColor(&data->lightR, &data->lightG, &data->lightB, light);
            lightSetColor(1.0f, 1.0f, 1.0f, light);
            gCurrentActor->yaw = data->baseYaw;
            gCurrentActor->collisionMode = 1;
            kong = (s16)player->actorType;
            gGlobalPauseFlags &= ~0x30030;
            data->selected = 0;
            while (kong != gTagBarrelKongs[data->selected].kongIndex) {
                data->selected++;
            }
            data->previous = data->selected;
            if (gCurrentMap != MAP_HIDEOUT_HELM) {
                sfxAllocateChannel(0x65, 1.0f);
                sfxSetChannelParam(0x65, 0x7E - gTagBarrelKongChannelMasks[data->selected], 1);
            }
            flagSet(mapGetConfigValue(gCurrentActor->actorType, data->selected), 1, 0);
            tagBarrelSpawnKongs(data);
            camSaveYaw(playerState->camActor);
            data->playerYaw = player->yaw;
            player->yaw = gCurrentActor->yaw;
            eepromSavePlayerData();
            camStartPath(gCurrentActor, 0xE, 0xC);
            camSetHoldMode(playerState->camActor);
            slotQueueClearAllFlags();
            gCurrentActor->state = KONG_SWAP_BARREL_SELECT;
            gCurrentActor->subState = KONG_SWAP_STEP_WAIT;
        }
        break;
    }
}








void tagBarrelUpdateSelection(TagBarrelData *data) {
    s32 pad1;
    u16 prevTimer;
    s32 value;
    s32 pad2[3];
    Actor *player;
    PlayerState *playerState;
    s32 light;
    s32 i;
    s32 timedOut;
    s32 isKong;
    s32 kong;

    value = data->timer;
    prevTimer = value;
    if (value != 0) {
        data->timer = value - 1;
        tagBarrelOrbitKongs(data);
        value = data->timer;
    }
    data->frames++;
    if (value == 0 && hudCanRender() != 0) {
        isKong = data->kongs[data->selected]->actorType == 0x13C;
        timedOut = data->frames >= 9001;
        if (((gPlayerPadState[0].stickAbsX >= 0x29) && !timedOut) || !isKong) {
            data->timer = 20;
            if (data->kongs[data->selected]->actorType == 0x13C) {
                actorScriptStartByKongIndex(data->kongs[data->selected], data->kongs[data->selected]->customState, 0x8C);
            }
            data->previous = data->selected;
            if (isKong) {
                data->direction = (gPlayerPadState[0].stickX >= 0) ? 1 : -1;
            }
            data->selected += data->direction;
            if (data->selected < 0) {
                data->selected = 4;
            } else if (data->selected >= 5) {
                data->selected = 0;
            }
            if (data->kongs[data->selected]->actorType == 0x13C) {
                actorScriptStartByKongIndex(data->kongs[data->selected], data->kongs[data->selected]->customState, 0x8B);
            }
        } else {
            if (!timedOut && prevTimer != 0) {
                sfxSetChannelParam(0x65, 0x7E - gTagBarrelKongChannelMasks[data->selected], 3);
                sfxSetChannelParam(0x65, gTagBarrelKongChannelMasks[data->selected], 2);
                return;
            }
            if (((timedOut && isKong) || (gPlayerPadState[0].pressedButtons & 0xE000)) && screenWipeGetState() == 0) {
                if (isKong) {
                    player = data->player;
                    playerState = player->customState;
                    light = player->chunkIndex;
                    if (light == -1) {
                        light = 0;
                    }
                    lightSetColor(data->lightR, data->lightG, data->lightB, light);
                    gGlobalPauseFlags |= 0x30030;
                    sfxStopChannel(0x48, 0);
                    sfxStopChannel(0x6B, 0);
                    sfxStopChannel(0x49, 0);
                    sfxStopChannel(0x47, 0);
                    sfxStopChannel(0x65, 0);
                    actorDespawn(data->marker);
                    data->marker = NULL;
                    for (i = 0; i < 5; i++) {
                        actorDespawn(data->kongs[i]);
                        data->kongs[i] = NULL;
                    }
                    gCurrentActor->state = KONG_SWAP_BARREL_EXIT;
                    gCurrentActor->subState = KONG_SWAP_STEP_WAIT;
                    data->timer = 30;
                    playerState->stateFlags &= ~0x20000000;
                    kong = gTagBarrelKongs[data->selected].kongIndex;
                    playerSetKongByActorType(kong);
                    playerKongStopAudioChannels(player, kong);
                    playerState->gunDrawn = 0;
                    player->yaw = data->playerYaw;
                    camRestoreYaw(playerState->camActor);
                    camResetPlayer(player, 0);
                    screenWipeStart(SCREEN_WIPE_SPLIT);
                    healthRefill(0);
                    gPlayerSlots->healthHudFlags |= 0x11;
                    return;
                }
                sfxPlayOnFreeSlot(0x98, 0x7FFF, 63.0f, 1.0f, 0, 0);
            }
        }
    }
}

u8 *tagBarrelGetKongName(TagBarrelData *data, s32 slot) {
    s32 isKong = data->kongs[slot]->actorType == 0x13C;
    u8 *ret = NULL;

    if (isKong) {
        ret = textTableGetString(2, sKongNameTextIds[slot], 1);
    }
    return ret;
}

extern Gfx D_1000118;
extern Mtx D_20000C0;
extern Mtx D_2000180;
extern s16 gScreenWidth;
extern s16 gScreenHeight;


Gfx *tagBarrelRenderSelectionHud(Gfx *gfx, Actor *actor) {
    u8 padF8[0xC];
    f32 blend;
    s32 pad244;
    f32 textY;
    f32 pad1;
    f32 pad2;
    f32 prevExcess;
    f32 fade;
    f32 alphaExcess;
    f32 prevHalf;
    f32 prevRamp;
    f32 half;
    f32 alphaRamp;
    f32 textX;
    f32 prevX;
    f32 alpha;
    f32 prevAlpha;
    f32 clamped;
    f32 pad3;
    s32 pad4;
    TagBarrelData *data;
    s32 pad5;
    u8 pad70[0x38];
    u8 *text;
    s16 arrowY;

    data = actor->customState;
    textY = (gScreenHeight - 0x1E) * 4.0;
    if (actor->state != KONG_SWAP_BARREL_SELECT) {
        return gfx;
    }
    gSPDisplayList(gfx++, &D_1000118);
    gDPSetCombineMode(gfx++, G_CC_DECALRGBA, G_CC_DECALRGBA);
    gSPMatrix(gfx++, &D_20000C0, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPMatrix(gfx++, &D_2000180, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    arrowY = textY;
    gfx = renderRotatedSprite(gfx, ((gFrameCounter >> 1) % 12) + 0x83, 0, 2, 0x20, 0x10, 0xA0, arrowY, 5.0f, 5.0f, 0, 0.0f);
    gfx = renderRotatedSprite(gfx, ((gFrameCounter >> 1) % 12) + 0x83, 0, 2, 0x20, 0x10, (gScreenWidth - 0x28) * 4.0, arrowY, 5.0f, 5.0f, 0xB4, 0.0f);
    blend = data->timer * 0.05f;
    text = tagBarrelGetKongName(data, data->selected);
    textY -= textGetFontHeight(1) * 1.2f;
    gDPSetCombineLERP(gfx++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0);
    if (text != NULL) {
        fade = 1.0f - blend;
        half = fade * 0.5f;
        textX = half;
        if (data->direction < 0) {
            textX = 1.0f - half;
        }
        alphaRamp = 2.0f * fade;
        textX *= gScreenWidth * 4.0f;
        if (alphaRamp < 1.0f) {
            alpha = 0.0f;
        } else {
            alphaExcess = alphaRamp - 1.0f;
            if (alphaExcess > 1.0f) {
                clamped = 1.0f;
            } else {
                clamped = alphaExcess;
            }
            alpha = clamped;
        }
        alpha *= 255.0f;
        gDPSetPrimColor(gfx++, 0, 0, 255, 255, 255, (u32)alpha);
        gfx = hudDrawScaledText(gfx, textX, textY, 0.6f, text);
    }
    if (data->timer != 0) {
        text = tagBarrelGetKongName(data, data->previous);
        if (text != NULL) {
            prevHalf = 0.5f * blend;
            prevX = prevHalf;
            if (data->direction > 0) {
                prevX = 1.0f - prevHalf;
            }
            prevRamp = 2.0f * blend;
            prevX *= gScreenWidth * 4.0f;
            if (prevRamp < 1.0f) {
                prevAlpha = 0.0f;
            } else {
                prevExcess = prevRamp - 1.0f;
                if (prevExcess > 1.0f) {
                    clamped = 1.0f;
                } else {
                    clamped = prevExcess;
                }
                prevAlpha = clamped;
            }
            prevAlpha *= 255.0f;
            gDPSetPrimColor(gfx++, 0, 0, 255, 255, 255, (u32)prevAlpha);
            gfx = hudDrawScaledText(gfx, prevX, textY, 0.6f, text);
        }
    }
    return gfx;
}

void tagBarrelInitUnlockedKongs(Actor *actor) {
    s32 i;

    for (i = 0; i < 5; i++) {
        if (flagGet(mapGetConfigValue(actor->actorType, i), 0)) {
            actorSetSegmentFlag(actor, gTagBarrelKongs[i].action);
        }
    }
}


extern EffectGridAsset gEffectSpriteSparkleYellow;

void tagBarrelUpdate(void) {
    TagBarrelData *sub = gCurrentActor->customState;

    if (!(gCurrentActor->flags & 0x10)) {
        sub->baseYaw = gCurrentActor->yaw;
        sub->baseY = gCurrentActor->y;
        gCurrentActor->segmentFlags = 0;
        gCurrentActor->eyeHeight = 0;
        effectSetFrameDelay(2);
        effectSetDuration(-1);
        effectSetDepth(1);
        effectSetMaxDistance(0x3E8);
        effectSetFlags(4);
        effectCreateAtPosition(&gEffectSpriteSparkleYellow, 1.3f, gCurrentActor->x, gCurrentActor->y + 13.0, gCurrentActor->z);
        if (mapUsesChunkCulling()) {
            gCurrentActor->drawDistance = 0x7D0;
        } else {
            gCurrentActor->drawDistance = 0x15E;
        }
        gCurrentActor->floorY = gCurrentActor->y;
        actorUpdateFloorContactAndTilt(gCurrentActor, 0.0f);
        gCurrentActor->attachMode = 0;
        gCurrentActor->flags |= 2;
    }
    tagBarrelInitUnlockedKongs(gCurrentActor);
    tagBarrelUpdateInteractable();
    actorUpdatePrevContactFlags(gCurrentActor);
    switch (gCurrentActor->state) {
    case KONG_SWAP_BARREL_IDLE:
        if (sub->timer != 0) {
            sub->timer--;
            if (sub->timer == 0) {
                gCurrentActor->collisionMode = 2;
            }
        } else {
            tagBarrelStartSelection(sub);
        }
        if (gCurrentActor->subState == KONG_SWAP_STEP_INTRO_PENDING) {
            if (gPrimaryPlayerActor->contactFlags & 4 || playerKongHasWorldGoldenBanana() != 0) {
                gCurrentActor->subState = KONG_SWAP_STEP_WAIT;
            } else if (gPrimaryPlayerActor->attachMode != 1 && (gPrimaryPlayerActor->contactFlags & gPrimaryPlayerActor->prevContactFlags & 1)) {
                tagBarrelCheckKongFlag(gPrimaryPlayerActor->actorType, 1);
            }
        }
        break;
    case KONG_SWAP_BARREL_SELECT:
        tagBarrelUpdateSelection(sub);
        renderCallbacksRegister(tagBarrelRenderSelectionHud, gCurrentActor, 3);
        break;
    case KONG_SWAP_BARREL_EXIT:
        if (sub->timer != 0) {
            sub->timer--;
        } else {
            actorAppendPlayerLaunch(gCurrentActor, sub->player, sub->playerYaw, 180.0f, 0x46);
            actorAppendCallback(sub->player, gCurrentActor, ACTOR_CB_SET_VISIBLE, 1, 0, 0);
            slotQueuePopActiveMask();
            gCurrentActor->state = KONG_SWAP_BARREL_IDLE;
            gCurrentActor->subState = KONG_SWAP_STEP_WAIT;
            if (tagBarrelCheckKongFlag(gPrimaryPlayerActor->actorType, 0) != 0) {
                gCurrentActor->subState = KONG_SWAP_STEP_INTRO_PENDING;
            }
            sub->timer = 0x1E;
        }
        break;
    }
    billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0x1E, 0x1E, 1, 0x64, 0x78, 0, 1.0f);
    if (gCurrentActor->state != KONG_SWAP_BARREL_SELECT) {
        gCurrentActor->yaw += 0x32;
        gCurrentActor->yaw &= 0xFFF;
        gCurrentActor->y = mathSinF(sub->bobPhase) * 5.0f + sub->baseY;
        sub->bobPhase += 0x32;
        sub->bobPhase &= 0xFFF;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void tagBarrelWrapperUpdateA(void) {
    tagBarrelUpdate();
}

void tagBarrelWrapperUpdateB(void) {
    tagBarrelUpdate();
}

void tagBarrelWrapperUpdateC(void) {
    tagBarrelUpdate();
}
