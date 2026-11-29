#include "common.h"
#include "actor.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/61AA0_render_caches.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/80150_barrels.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/8F4B0.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/BA790_enemy_chaser.h"

enum ChaserEnemyState {
    CHASER_ENEMY_BURST = 56
};

enum ChaserBurstStep {
    CHASER_BURST_START = 0,
    CHASER_BURST_PRE_BLAST = 1,
    CHASER_BURST_BLAST = 2,
    CHASER_BURST_POST_BLAST = 3,
    CHASER_BURST_REMAINS = 4,
    CHASER_BURST_CLEAR = 5
};

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;

// Actor whose second component (0x178) points to an s16 countdown (explodingChaserUpdate).
typedef struct CountdownActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ s16 *countdown;
} CountdownActor;

extern u8 gGameMode;
extern s16 gSfxSourceVoice[];
extern s16 gSfxVoiceSoundId[];

extern EffectGridAsset gEffectSpriteChaserRemains;


s32 chaserEnemyStep(s32 aggroRange, s32 unused) {
    u8 ret;
    s16 yawDiff;
    s32 step;
    f32 lightRadius;
    s32 tmp; // ORIG: scratch local with four switch-case roles (case 0x33 move flags, case 0/4 chase script id, case 0x37 fade step and light step); the fade and light steps spill to this one home (sw v0/zero,64(sp) at 0x494/0x49c/0x4a0, sw t7/v1,64(sp) at 0x618/0x61c, reloaded at 0x4b8/0x620); a separate fade or light local grows the frame 0x50 -> 0x58 when declared before this one and leaves the home to the other step after it, and a local of its own for the move flags (s0 at 0x298/0x2ac) or the script id (s0 at 0x360/0x370) removes this home at every declaration position
    u32 alpha;
    s16 angle;
    s32 size;

    ret = 0;
    if (gCurrentActor->moveYaw < gCurrentActor->yaw) {
        yawDiff = gCurrentActor->yaw - gCurrentActor->moveYaw;
    } else {
        yawDiff = gCurrentActor->moveYaw - gCurrentActor->yaw;
    }
    if (gActorGlobalState.bossFightPhase == 9 || gActorGlobalState.damaged != 0) {
        if (gCurrentActor->state != ENEMY_DYING && gCurrentActor->state != CHASER_ENEMY_BURST) {
            switch (gCurrentActor->actorType) {
            case ACTOR_EXPLODING_CHASER:
                if (gGameMode == GAME_MODE_CAM_PATH) {
                    if (gCurrentActor->flags & 4) {
                        gCurrentActor->state = CHASER_ENEMY_BURST;
                        gCurrentActor->subState = 0;
                    } else {
                        behaviourSetFloorAndState40();
                    }
                } else {
                    gCurrentActor->state = ENEMY_DYING;
                    gCurrentActor->subState = 0;
                }
                break;
            case ACTOR_CHASER_ENEMY:
                sfxSpawnTableNodes(gCurrentActor);
                tagBarrelDespawnEffects();
                behaviourSetFloorAndState40();
                break;
            }
        }
    }
    if (yawDiff >= 0x1F5 && yawDiff < 0xE0C) {
        effectSpawnSpeedDustAtBone(0.5f, 0x32, (gFrameCounter & 1) + 2);
        gCurrentActor->speedXZ /= 2;
        if (gCurrentActor->soundSlots[0] == -1) {
            sfxPlayActorSound(gCurrentActor, 0x122, 0, 0, 0, 0xFF, 1.0f, 0);
        }
    } else {
        if (gCurrentActor->soundSlots[0] != -1 && gSfxVoiceSoundId[gSfxSourceVoice[gCurrentActor->soundSlots[0]]] == 0x122) {
            sfxStopSlotSound(gCurrentActor, 0);
        }
    }
    switch (gCurrentActor->state) {
    case ENEMY_CHARGE:
        if (gActorGlobalState.bossFightPhase == 2) {
            gCurrentActor->speedY = 150.0f;
            gCurrentActor->moveYaw = gActorGlobalState.targetActor->moveYaw;
        }
        if (gCurrentActor->subState) {
            tmp = 0;
        } else {
            tmp = 2;
        }
        actorMoveWithinZone(ENEMY_CHARGE, gBehaviourTargetActor->x, gBehaviourTargetActor->z, tmp, 6.0f);
        if (gCurrentActor->actorType == ACTOR_CHASER_ENEMY) {
            enemyAggroStateUpdate(aggroRange, 0x24E, 0x24D);
        }
        break;
    case ENEMY_STAND:
    case ENEMY_LURK:
        sfxStopSlotSound(gCurrentActor, 0);
        if (gCurrentActor->subState == 0) {
            actorUpdateFloorContactAndTilt(gCurrentActor, 6.0f);
            gCurrentActor->subState = 1;
        }
        if (gGameMode != GAME_MODE_CAM_PATH) {
            if (gCurrentActor->actorType == ACTOR_CHASER_ENEMY) {
                tmp = 0x24D;
            } else {
                tmp = 0x24C;
            }
            enemyAggroStateUpdate(aggroRange, 0x24E, tmp);
        }
        if (gCurrentActor->state == ENEMY_CHARGE) {
            ret = 1;
            gCurrentActor->speedXZ = gBehaviourExtraState->chaseSpeed;
            angle = mathAngleBetweenPoints2D(gBehaviourTargetActor->x, gBehaviourTargetActor->z, gCurrentActor->x, gCurrentActor->z);
            gCurrentActor->yaw = angle;
            gCurrentActor->moveYaw = angle;
        }
        break;
    case CHASER_ENEMY_BURST:
        switch (gCurrentActor->subState) {
        case CHASER_BURST_PRE_BLAST:
            break;
        case CHASER_BURST_START:
            actorScriptStart(gCurrentActor, 0x24B);
            gCurrentActor->subState++;
            break;
        case CHASER_BURST_BLAST:
            tagBarrelSpawnActorSmokePuffs(0, 1);
            behaviourSetFloorAndState40();
            break;
        }
        break;
    case ENEMY_DYING:
        step = gCurrentActor->subState;
        if (step >= 2) {
            if (step - 0x82 < 0) {
                tmp = 0;
            } else {
                tmp = step - 0x82;
            }
            if (step * 6 >= 0x23) {
                size = 0x22;
            } else {
                size = (step * 6) & 0xFF;
            }
            alpha = (u32)((1.0 - tmp * 0.03125) * 230.0) & 0xFF;
            if (alpha != 0) {
                billboardSubmit(gCurrentActor, 0x3C3, 0x40, 0x40, size, size, 1, 0x96, alpha, 0, 1.0f);
            } else {
                behaviourSetFloorAndState40();
            }
            step = gCurrentActor->subState;
            if (step >= 0x17) {
                tmp = 0x16;
            } else {
                tmp = step;
            }
            lightRadius = (22.0 - tmp) / 20.0 * 200.0;
            if (lightRadius > 130.0) {
                lightRadius = 200.0f;
            }
            lightAdd(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0.0f, 0.0f, 0.0f, lightRadius, LIGHT_POINT, 0xFF, 0xFF, 0xFF);
            step = gCurrentActor->subState;
        }
        if (step < 4) {
            actorMoveWithinZone(ENEMY_CHARGE, gBehaviourTargetActor->x, gBehaviourTargetActor->z, 0x20, 6.0f);
            step = gCurrentActor->subState;
        }
        switch (step) {
        case CHASER_BURST_START:
            actorScriptStart(gCurrentActor, 0x24B);
            gCurrentActor->subState++;
            break;
        case CHASER_BURST_BLAST:
            sfxSpawnTableNodes(gCurrentActor);
            tagBarrelSpawnActorSmokePuffs(1, 1);
            actorSetNodeFlag(gCurrentActor, 3);
            camStartShakeFromPoint(gCamActor, 5, 0x14, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 200.0f, 400.0f);
            gCurrentActor->subState++;
            break;
        case CHASER_BURST_REMAINS:
            sfxStopSlotSound(gCurrentActor, 0);
            gCurrentActor->moveYaw = gCurrentActor->yaw;
            sfxPlayActorSound(gCurrentActor, 0x136, 0, 0, 0, 0xFF, 1.0f, 0);
            effectSetDuration(5);
            effectSetDepth(1);
            effectSetColor(0xFF, 0xFF, 0xFF, 1);
            effectSetFrameDelay(1);
            effectSetScale(-0.4f, 0.4f);
            effectSetCallback(effectSparkSpawnUpdate);
            effectCreateAtPosition(&gEffectSpriteChaserRemains, 0.3f, gCurrentActor->x, gCurrentActor->floorY + 7.0f, gCurrentActor->z);
            gCurrentActor->flags &= ~4;
            gCurrentActor->subState++;
            break;
        case CHASER_BURST_PRE_BLAST:
        case CHASER_BURST_POST_BLAST:
            break;
        case CHASER_BURST_CLEAR:
            gCurrentActor->callbackMask = 0;
            actorClearNodeFlag(gCurrentActor, 3);
            /* fallthrough */
        default:
            gCurrentActor->subState++;
            break;
        }
        break;
    default:
        behaviourUpdateContactAndState(0x24E);
        break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
    return ret;
}


void chaserEnemyUpdate(void) {
    behaviourFrameBegin();
    chaserEnemyStep(0x2710, 0);
}

extern u8 gGameMode;
extern s32 gCurrentMap;


void explodingChaserUpdate(void) {
    s16 *countdown = ((CountdownActor *)gCurrentActor)->countdown;
    s16 i;
    s32 state;
    s32 aggroRange;

    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        actorClearNodeFlag(gCurrentActor, 3);
        *countdown = -gBehaviourExtraState->unkAWide;
    }
    if (gGameMode == GAME_MODE_CAM_PATH) {
        for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
            if (gActorGlobalState.volumeTriggerQueueOp[i] == ACTOR_MSG_COMMAND) {
                gCurrentActor->collisionMode = 0x24;
                actorScriptStart(gCurrentActor, 0x24F);
            }
        }
        lightUpdateFromActorLighting(&gCurrentActor->tintR, &gCurrentActor->tintG, &gCurrentActor->tintB);
    }
    state = gCurrentActor->state;
    if (state != ENEMY_DYING && state != CHASER_ENEMY_BURST) {
        if (*countdown > 0) {
            (*countdown)--;
            if (*countdown == 0xA) {
                sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x150, 0xFF, 0x7F, 0x1E, 0x32, 0.3f, 0);
            }
            if (*countdown == 0) {
                gActorGlobalState.bossFightPhase = 9;
            }
        }
    }
    if (gCurrentMap == MAP_JUNGLE_JAPES_MINECART) {
        aggroRange = 0x9C40;
    } else {
        aggroRange = 0x2710;
    }
    if (chaserEnemyStep(aggroRange, *countdown) != 0) {
        *countdown = -*countdown;
    }
}
