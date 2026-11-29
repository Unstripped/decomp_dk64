#include "common.h"
#include "proto/critter/3340_banana_fairy.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/61AA0_render_caches.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/8CA50_anim_list.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/FCCD0_slot_queue.h"

enum RewardFairyState {
    REWARD_FAIRY_IDLE = 0,
    REWARD_FAIRY_WAIT_FIRST = 1,
    REWARD_FAIRY_FIRST_GRANT = 2,
    REWARD_FAIRY_WAIT_FINAL = 3,
    REWARD_FAIRY_FINAL_PATH = 4
};

enum FlutterFlyState {
    FLUTTER_FLY_HIDDEN = 0,
    FLUTTER_FLY_WANDER = 1,
    FLUTTER_FLY_RETREAT = 2,
    FLUTTER_FLY_WAIT_NEAR = 10,
    FLUTTER_FLY_DONE = 11,
    FLUTTER_FLY_WAIT_A_BUTTON = 100,
    FLUTTER_FLY_BUTTON_PATH = 101,
    FLUTTER_FLY_IDLE = 120
};

enum BananaFairyStep {
    BANANA_FAIRY_STEP_WAIT_APPROACH = 0,
    BANANA_FAIRY_STEP_REFUSED = 1,
    BANANA_FAIRY_STEP_GRANTING = 2,
    BANANA_FAIRY_STEP_BURST = 3,
    BANANA_FAIRY_STEP_GONE = 4,
    BANANA_FAIRY_STEP_SECRET_REVEAL = 10
};

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;
extern PlayerState *gActivePlayerState;

// This TU's .data (0x80029F80-0x80029FA0); IDO pads it to 16 bytes after critterFairyComboButtons.
s8 critterFairyComboStep = 0; // progress through critterFairyComboButtons
s8 critterFairySecretState = 0;
u16 D_80029F88[4] = { U_CBUTTONS, R_CBUTTONS, D_CBUTTONS, L_CBUTTONS }; // unreferenced
u16 critterFairyComboButtons[4] = { U_JPAD, D_JPAD, L_JPAD, R_JPAD }; // button sequence read by critterBananaFairyUpdate

void critterSetDigitFrames(s32 val) {
    s32 digit;
    f32 zero = 0.0f;
    s32 n = val;

    for (digit = 2; digit >= 0; digit--) {
        animSetLoopLimit(gCurrentActor, digit, 1);
        animSetSpeed(gCurrentActor, digit, zero);
        animSetFrameAndSubframe(gCurrentActor, digit, (n % 10) + 1, zero);
        animSetFinished(gCurrentActor, digit, 0);
        n /= 10;
    }
}


extern s32 gCurrentMap;
extern u8 gCurrentWorldId;
extern u16 gWorldBananaDeliveryGoals[];
extern s16 gWorldGoldenBananaGoals[];
extern s8 gWorldSecretGoalDiscounts[]; // per world: { discounted required count, kong id } byte pairs
extern u16 gLevelCollectibleCounts[];
extern f32 critterFairyPrevPlayerDist;
extern EffectGridAsset gEffectSpriteStarBurst;
extern EffectGridAsset gEffectSpriteGlintYellow;

void critterBananaFairyUpdate(void) {
    s32 worldIndex;
    s32 pad;
    s32 requiredCount;
    s16 *timerPtr;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 dist;
    f32 padF1;
    f32 padF2;
    s8 hasSecretDiscount;
    s8 canSecretUnlock;

    timerPtr = gCurrentActor->customState;
    canSecretUnlock = 0;
    hasSecretDiscount = 0;
    worldIndex = mapGetHubWorldIndex(gCurrentWorldId, 0);
    if (worldIndex >= 8) {
        worldIndex = 7;
    }
    if (gCurrentMap == MAP_TROFF_N_SCOFF) {
        requiredCount = gWorldBananaDeliveryGoals[worldIndex];
    } else {
        requiredCount = gWorldGoldenBananaGoals[worldIndex];
    }
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->renderFlags |= 0x20;
        if (gCurrentMap == MAP_TROFF_N_SCOFF) {
            actorScriptStart(gCurrentActor, 0x39F);
            gCurrentActor->subState = BANANA_FAIRY_STEP_GONE;
            if (gLevelCollectibleCounts[worldIndex] < requiredCount) {
                slotQueueUpdate(SLOT_COLORED_BANANAS, 1, 0);
            }
        } else {
            slotQueueUpdate(SLOT_GOLDEN_BANANA_TOTAL, 1, 0);
            if (flagGet(worldIndex + 0x1CD, 0) != 0) {
                gCurrentActor->subState = BANANA_FAIRY_STEP_GONE;
            }
            actorScriptStart(gCurrentActor, 0x39E);
            critterSetDigitFrames(requiredCount);
        }
        *timerPtr = 0;
        critterFairyPrevPlayerDist = 0.0f;
        critterFairySecretState = 0;
        critterFairyComboStep = 0;
    } else if (critterFairySecretState != 0) {
        s8 *pair = &gWorldSecretGoalDiscounts[worldIndex + worldIndex];

        if (gPlayerCharacterId[0] == pair[1]) {
            if (inventoryGetGoldenBananaTotal() < requiredCount && worldIndex != 7) {
                requiredCount = pair[0];
                hasSecretDiscount = 1;
            }
            if (worldIndex == 7) {
                if (critterFairySecretState == 1) {
                    canSecretUnlock = 1;
                } else {
                    requiredCount = gWorldSecretGoalDiscounts[7 * 2];
                    hasSecretDiscount = 1;
                }
            }
        }
    }
    gCurrentActor->eyeHeight = 0x23;
    if (gCurrentMap != MAP_TROFF_N_SCOFF) {
        dx = gPrimaryPlayerActor->x - gCurrentActor->x;
        dy = 2.0 * (gPrimaryPlayerActor->y - gCurrentActor->y);
        dz = gPrimaryPlayerActor->z - gCurrentActor->z;
        dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dist < 300.0 && flagGet(0x17E, 0) == 0) {
            resQueueSetValue(1);
            resQueueAttachActor(gCurrentActor, 0x1D, 0);
            camStartPath(gCurrentActor, 1, 1);
            flagSet(0x17E, 1, 0);
        } else if (canSecretUnlock != 0 && dist < 200.0 && camIsCutsceneActive() == 0 && gPrimaryPlayerActor->state == 0x24 && gPrimaryPlayerActor->subState == 2 && dz > -35.0) {
            if (dx > -27.0 && dx < 27.0 && (gPrimaryPlayerActor->yaw < 0x200 || gPrimaryPlayerActor->yaw >= 0xE01)) {
                critterFairySecretState = 2;
                sfxPlayOnFreeSlot(0x145, 0x7FFF, 63.0f, 1.0f, 0x1E, 0);
                camStartShake(gCamActor, 0xA, 0xA);
                gCurrentActor->subState = BANANA_FAIRY_STEP_SECRET_REVEAL;
                *timerPtr = 0;
                actorScriptStart(gCurrentActor, 0x3A1);
            }
        }
        switch (gCurrentActor->subState) {
        case BANANA_FAIRY_STEP_SECRET_REVEAL:
            *timerPtr += 1;
            if (*timerPtr == 0xA) {
                critterSetDigitFrames(requiredCount);
                sfxPlayOnFreeSlot(0xE, 0x7FFF, 63.0f, 1.0f, 0x1E, 0);
            }
            if (*timerPtr >= 0x2E) {
                gCurrentActor->subState = BANANA_FAIRY_STEP_WAIT_APPROACH;
                if (inventoryGetGoldenBananaTotal() < requiredCount) { // ORIG: target calls inventoryGetGoldenBananaTotal (jal 0x5ec), compares with requiredCount (slt 0x5f8) and branches over this empty body to the case merge (beqz 0x5fc / b 0x604 to 0x994)
                }
            }
            break;
        case BANANA_FAIRY_STEP_WAIT_APPROACH:
            if (gCurrentMap == MAP_HIDEOUT_HELM_LOBBY && gPlayerCharacterId[0] != CHARACTER_CHUNKY) {
                critterFairyPrevPlayerDist = 0.0f;
            }
            if (dist < 70.0 && critterFairyPrevPlayerDist >= 70.0) {
                s16 kindIndex;

                resQueueSetValue(1);
                camStartPath(gCurrentActor, 0x1B, 5);
                if (inventoryGetGoldenBananaTotal() < requiredCount) {
                    resQueueAttachActor(gCurrentActor, 0x1D, 1);
                    actorScriptStart(gCurrentActor, 0x3A1);
                    gCurrentActor->subState = BANANA_FAIRY_STEP_REFUSED;
                } else {
                    flagSet(worldIndex + 0x1CD, 1, 0);
                    kindIndex = hasSecretDiscount != 0 ? worldIndex + 2 : 2;
                    resQueueAttachActor(gCurrentActor, 0x1D, kindIndex);
                    actorScriptStart(gCurrentActor, 0x3A0);
                    gCurrentActor->subState = BANANA_FAIRY_STEP_GRANTING;
                    *timerPtr = 0;
                }
            }
            break;
        case BANANA_FAIRY_STEP_REFUSED:
            if (dist > 110.0) {
                gCurrentActor->subState = BANANA_FAIRY_STEP_WAIT_APPROACH;
            }
            break;
        case BANANA_FAIRY_STEP_GRANTING:
            if (camIsPathPaused() == 0 && *timerPtr >= 0x14) {
                if (*timerPtr == 0x32) {
                    actorScriptStart(gCurrentActor, 0x3A2);
                }
                if (*timerPtr >= 0x3D) {
                    effectSetDepth(0);
                    effectSetDuration(1);
                    effectCreateAtPosition(&gEffectSpriteGlintYellow, 0.5f, (randomFloat() * 35.0 + gCurrentActor->x) - 15.0, randomFloat() * 35.0 + gCurrentActor->y, (randomFloat() * 35.0 + gCurrentActor->z) - 15.0);
                }
                if (*timerPtr >= 0x51) {
                    gCurrentActor->sub4->scaleX *= 0.9;
                    gCurrentActor->sub4->scaleY = gCurrentActor->sub4->scaleX;
                    gCurrentActor->sub4->scaleZ = gCurrentActor->sub4->scaleX;
                }
                *timerPtr += 1;
            } else {
                if (*timerPtr < 0x14) {
                    *timerPtr += 1;
                }
            }
            break;
        case BANANA_FAIRY_STEP_BURST:
            gCurrentActor->sub4->scaleX = 0.0f;
            gCurrentActor->sub4->scaleY = 0.0f;
            gCurrentActor->sub4->scaleZ = 0.0f;
            sfxStopSlotSound(gCurrentActor, 0);
            gCurrentActor->subState = BANANA_FAIRY_STEP_GONE;
            effectSetDepth(0);
            effectSetDuration(1);
            effectCreateAtPosition(&gEffectSpriteStarBurst, 0.5f, gCurrentActor->x, gCurrentActor->y + 7.0f, gCurrentActor->z);
            break;
        case BANANA_FAIRY_STEP_GONE:
            gCurrentActor->sub4->scaleX = 0.0f;
            gCurrentActor->sub4->scaleY = 0.0f;
            gCurrentActor->sub4->scaleZ = 0.0f;
            break;
        }
        critterFairyPrevPlayerDist = dist;
        if (gPadPressedButtons[0] != 0) {
            if (gPadPressedButtons[0] & critterFairyComboButtons[critterFairyComboStep]) {
                critterFairyComboStep += 1;
                if (critterFairyComboStep == 4) {
                    critterFairyComboStep = 0;
                    sfxPlayOnFreeSlot(0x1EE, 0x7FFF, 63.0f, 1.0f, 0x1E, 0);
                    critterFairySecretState = 1;
                }
            } else {
                critterFairyComboStep = 0;
            }
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
    if (gCurrentActor->subState != BANANA_FAIRY_STEP_GONE) {
        gCurrentActor->flags |= 4;
    } else {
        gCurrentActor->flags &= ~4;
        gCurrentActor->collisionMode = 1;
    }
}


void critterBananaFairyRewardUpdate(void) {
    f32 dx;
    f32 dz;
    Actor *savedActor;
    s32 inRangeIntro;
    s32 inRangeReward;

    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        sfxPlayActorSound(gCurrentActor, 0x10F, 0x46, 1, 0, 0x1E, 1.0f, 0);
        gCurrentActor->state = REWARD_FAIRY_IDLE;
        if (flagGet(0x179, 0) == 0) {
            gCurrentActor->state = REWARD_FAIRY_WAIT_FIRST;
        } else if (flagGet(0x189, 0) != 0) {
            actorScriptStart(gCurrentActor, 0x2B5);
        } else if (flagCountRange(0x24D, 0x14, 0) == 0x14) {
            actorScriptStart(gCurrentActor, 0x2B5);
            gCurrentActor->state = REWARD_FAIRY_WAIT_FINAL;
        }
    }
    dx = gCurrentActor->x - gPrimaryPlayerActor->x;
    dz = gCurrentActor->z - gPrimaryPlayerActor->z;
    switch (gCurrentActor->state) {
    case REWARD_FAIRY_WAIT_FIRST:
        inRangeIntro = ((dx * dx + dz * dz) < 10000.0f) != 0;
        if (inRangeIntro) {
            flagSet(0x179, 1, 0);
            camStartPath(gPrimaryPlayerActor, 0, 1);
            currentActorClearFlag();
            gCurrentActor->state = REWARD_FAIRY_FIRST_GRANT;
        }
        break;
    case REWARD_FAIRY_FIRST_GRANT:
        savedActor = gCurrentActor;
        if (gCurrentActor->subState != 0) {
            gCurrentActor->subState++;
            if (gCurrentActor->subState < 0x4B) {
                gCurrentActor = gPrimaryPlayerActor;
                if (!(gFrameCounter & 3)) {
                    effectSpawnBurst(0);
                }
                gCurrentActor = savedActor;
            } else {
                gCurrentActor = gPrimaryPlayerActor;
                gPrimaryPlayerActor->state = 0x2D;
                gPrimaryPlayerActor->subState = 0;
                actorScriptStartByIndex(gPrimaryPlayerActor, 0x42);
                sfxPlayFromActorWithAltitudeCheck(gPrimaryPlayerActor, 0xF2, 0xFF, 0x7F, 0);
                gCurrentActor = savedActor;
                gCurrentActor->subState = 0;
                sfxStopSlotSound(gPrimaryPlayerActor, 1);
            }
        } else if (currentActorTestClearFlag() != 0) {
            gCurrentActor->subState = 1;
            sfxPlayActorSound(gPrimaryPlayerActor, 0x104, 0x3C, 1, 1, 0xFF, 1.0f, 0);
            slotQueueUpdate(SLOT_CAMERA_FILM, 0, 0);
            slotQueueAddValue(SLOT_CAMERA_FILM, gActivePlayerState->playerIndex, 0x3E7);
        }
        break;
    case REWARD_FAIRY_WAIT_FINAL:
        inRangeReward = ((dx * dx + dz * dz) < 10000.0f) != 0;
        if (inRangeReward) {
            camStartPath(gCurrentActor, 1, 1);
            currentActorClearFlag();
            gCurrentActor->state = REWARD_FAIRY_FINAL_PATH;
        }
        break;
    case REWARD_FAIRY_FINAL_PATH:
        break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}



typedef struct FlutterState {
    f32 timer;
    f32 unk4;
    f32 startX;
    f32 startY;
    f32 startZ;
    f32 targetX;
    f32 targetY;
    f32 targetZ;
    f32 homeX;
    f32 homeY;
    f32 homeZ;
} FlutterState;


void critterFlutterFlyUpdate(void) {
    f32 dx;
    f32 dz;
    f32 k;
    f32 pad;
    f32 t;
    f32 pad2;
    s32 near;
    s32 angle;
    FlutterState *flutter;
    AnimSlot *model;

    flutter = gCurrentActor->customState;
    model = gCurrentActor->sub4->model;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->state = FLUTTER_FLY_IDLE;
        if (flagGet(0x189, 0) != 0) {
            if (flagGet(0x23, 1) == 0) {
                gCurrentActor->state = FLUTTER_FLY_WANDER;
            } else if (flagGet(0x18A, 0) == 0) {
                if (flagGet(0x24, 1) != 0) {
                    gCurrentActor->state = FLUTTER_FLY_WAIT_NEAR;
                } else {
                    gCurrentActor->state = FLUTTER_FLY_WAIT_A_BUTTON;
                }
            }
            actorScriptStart(gCurrentActor, 0x43B);
        } else {
            gCurrentActor->state = FLUTTER_FLY_HIDDEN;
        }
        flutter->homeX = gCurrentActor->x;
        flutter->homeY = gCurrentActor->y;
        flutter->homeZ = gCurrentActor->z;
        flutter->unk4 = 0.028571429f;
        flutter->timer = 2.0f;
        flutter->targetX = flutter->homeX;
        flutter->targetZ = flutter->homeZ;
    }
    dx = gCurrentActor->x - gPrimaryPlayerActor->x;
    dz = gCurrentActor->z - gPrimaryPlayerActor->z;
    if (gCurrentActor->state != FLUTTER_FLY_WANDER) {
        gCurrentActor->yaw -= mathAngleSignedDistance(mathAngleBetweenPoints2D(gPrimaryPlayerActor->x, gPrimaryPlayerActor->z, gCurrentActor->x, gCurrentActor->z), gCurrentActor->yaw) >> 3;
    }
    gCurrentActor->eyeHeight = 0xF;
    switch (gCurrentActor->state) {
    case FLUTTER_FLY_HIDDEN:
        if (flagGet(0x189, 0) != 0) {
            actorScriptStart(gCurrentActor, 0x43B);
            gCurrentActor->state = FLUTTER_FLY_WANDER;
        }
        break;
    case FLUTTER_FLY_WAIT_A_BUTTON:
        near = (dx * dx) + (dz * dz) < 2500.0f;
        if (near != 0 && (gPadPressedButtons[0] & 0x8000)) {
            camStartPath(gCurrentActor, 4, 1);
            currentActorClearFlag();
            gCurrentActor->state = FLUTTER_FLY_BUTTON_PATH;
        }
        if (flagGet(0x24, 1) != 0) {
            gCurrentActor->state = FLUTTER_FLY_WAIT_NEAR;
        }
        break;
    case FLUTTER_FLY_BUTTON_PATH:
        if (camIsCutsceneActive() == 0) {
            gCurrentActor->state = FLUTTER_FLY_WAIT_A_BUTTON;
        }
        break;
    case FLUTTER_FLY_WANDER:
        t = model->frame / 19.0;
        if (t < flutter->timer) {
            flutter->startX = gCurrentActor->x;
            flutter->startY = flutter->homeY;
            flutter->startZ = gCurrentActor->z;
            angle = randomFloat() * 4096.0;
            k = randomFloat() * 65.0;
            flutter->targetX = (mathCosF(angle) * k) + flutter->homeX;
            flutter->targetY = flutter->homeY;
            flutter->targetZ = (mathSinF(angle) * k) + flutter->homeZ;
        }
        flutter->timer = t;
        t = (t - 0.5) * 2.5;
        if (t > 1.0) {
            t = 1.0f;
        }
        if (t < 0.0) {
            t = 0.0f;
        }
        gCurrentActor->x = flutter->startX + (t * (flutter->targetX - flutter->startX));
        gCurrentActor->z = flutter->startZ + (t * (flutter->targetZ - flutter->startZ));
        if (gActorGlobalState.bossFightPhase == 4) {
            actorScriptStart(gCurrentActor, 0x43C);
            gCurrentActor->state = FLUTTER_FLY_RETREAT;
            flutter->timer = 0.0f;
        }
        break;
    case FLUTTER_FLY_RETREAT:
        flutter->timer += 1.0;
        if (flutter->timer > 49.0) {
            camStartPath(gCurrentActor, 2, 1);
            currentActorClearFlag();
            flutter->timer = 0.0f;
            gCurrentActor->state = FLUTTER_FLY_WAIT_A_BUTTON;
        } else if (flutter->timer < 20.0) {
            k = sqrtf((dx * dx) + (dz * dz));
            if (k > 1.0) {
                k = 3.0 / k;
                gCurrentActor->x += dx * k;
                gCurrentActor->z += dz * k;
            }
        }
        break;
    case FLUTTER_FLY_WAIT_NEAR:
        near = (dx * dx) + (dz * dz) < 2500.0f;
        if (near != 0) {
            gCurrentActor->state = FLUTTER_FLY_DONE;
            camStartPath(gCurrentActor, 3, 1);
        }
        break;
    case FLUTTER_FLY_DONE:
        break;
    }
    currentActorAnimTryIdleVariant(0, &gCurrentActor->frameCursor);
    if (gCurrentActor->state == FLUTTER_FLY_HIDDEN) {
        gCurrentActor->flags &= ~4;
    } else {
        gCurrentActor->flags |= 4;
        actorUpdateFloorContactAndTilt(gCurrentActor, 0);
        billboardSubmit(gCurrentActor, 0x3C8, 0x40, 0x40, 0x23, 0xF, 1, 0x4B, 0x78, gCurrentActor->yaw, 1.0f);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

