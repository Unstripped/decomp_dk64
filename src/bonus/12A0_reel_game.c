#include "common.h"
#include "actor.h"
#include "proto/bonus/12A0_reel_game.h"
#include "proto/global/1025E0_gfx_resource.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/13A7A0_n_sndplayer.h"
#include "proto/global/16550_inverse_trig.h"
#include "proto/global/166A0_random.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/9DD70.h"
#include "proto/global/A7710_countdown_timer.h"
#include "proto/global/EFDC0_player_state_enter.h"

enum BonusReelSpinState {
    REEL_SPIN_STOPPED = 0,
    REEL_SPIN_KICK = 1,
    REEL_SPIN_WIND_UP = 2,
    REEL_SPIN_RUNNING = 3,
    REEL_SPIN_STOPPING = 4,
    REEL_SPIN_SETTLE = 5
};

enum BonusReelGameStep {
    REEL_STEP_SETUP = 0,
    REEL_STEP_RUN = 1
};

enum BonusReelGameState {
    REEL_GAME_INSTRUCTIONS = 0,
    REEL_GAME_TIME_UP = 1,
    REEL_GAME_AWAIT_START = 2,
    REEL_GAME_NEW_ROUND = 3,
    REEL_GAME_START_SPIN = 4,
    REEL_GAME_AWAIT_STOP = 5,
    REEL_GAME_REEL_STOPPING = 6,
    REEL_GAME_CHECK_SYMBOLS = 7,
    REEL_GAME_WON = 8,
    REEL_GAME_LOST = 9
};


extern Gfx D_1000118;
extern Mtx D_2000080;
extern Mtx D_2000180;

typedef struct LB3Obj {
    Actor *act[4];
    s16 spinPhase;
    s16 spinStep;
    s16 counterShown;
    s16 hitsLeft;
    u8 counterState;
    u8 hitTextId;
    u8 reelsStarted;
    u8 pad1B;
    u8 timerSeconds;
    u8 lastRoundSpeed;
    u8 firstRoundSpeed;
    u8 pad1F;
    struct EffectNode *effect;
} LB3Obj;

typedef struct BonusEObj {
    Actor *controller;
    s16 spinSpeed;
} BonusEObj;

extern Actor *gCurrentActor;
extern Actor *gSpawnedActor;
extern Actor *gPrimaryPlayerActor;

Gfx *bonusRenderReelHud(Gfx *gdl, Actor *actor) {
    LB3Obj *reelObj = actor->customState;

    gDPPipeSync(gdl++);
    gDPSetPrimColor(gdl++, 0, 0, 200, 200, 200, 255);
    gDPSetCombineMode(gdl++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetRenderMode(gdl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gSPDisplayList(gdl++, &D_1000118);
    gSPMatrix(gdl++, &D_2000080, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gSPMatrix(gdl++, &D_2000180, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    return hudDrawRollingCounter(
        textDrawAnimated(gdl, reelObj->hitTextId, TEXT_ANIM_HUD_LABEL, 30.0f, 36.0f, 0.0f, 1.5f),
        0x26, 0x32, &reelObj->counterShown, reelObj->hitsLeft, &reelObj->counterState);
}

Actor *bonusSpawnReel(s32 type, s16 x, s16 y, s16 z) {
    if (actorSpawn(0xDB, type) != 0) {
        BonusEObj *obj = gSpawnedActor->customState;
        gSpawnedActor->x = x;
        gSpawnedActor->y = y;
        gSpawnedActor->z = z;
        obj->controller = gCurrentActor;
    }
    return gSpawnedActor;
}

extern const u8 D_8002DC90[8];
extern const u8 D_8002DC98[8];
extern const u8 D_8002DCA0[8];
extern const u8 D_8002DCA8[8];

const u8 *sReelSymbolStrips[4] = { D_8002DC90, D_8002DC98, D_8002DCA0, D_8002DCA8 };

u8 bonusGetReelSymbol(LB3Obj *obj, u8 reelIndex) {
    return sReelSymbolStrips[reelIndex][obj->act[reelIndex]->reelSymbol];
}

extern void *gPuffSprites[];

void bonusSpawnEffectBurst(s16 x, s16 y, s16 z, s16 count) {
    s16 i;

    for (i = 0; i < count; i++) {
        effectSetDepth(1);
        effectSetCallback(effectConfettiPhysicsUpdate);
        effectSetSpeed(1);
        effectCreateAtPosition(gPuffSprites[(randomNonNegative() >> 15) % 1000 % 3], 0.3f, x, y, z);
    }
}


void bonusReelNextRound(LB3Obj *obj) {
    PlayerState *player = gPrimaryPlayerActor->customState;
    camSetTarget(player->camActor, gPrimaryPlayerActor, CAM_MODE_TARGET, 0, 0xAA, 0, 0, 0, 0, 0, 0.09f);
    gCurrentActor->state = REEL_GAME_NEW_ROUND;
    gCurrentActor->subState = REEL_STEP_RUN;
    gCurrentActor->yawSpeed = 0;
}

void bonusInitActors(LB3Obj *obj, u8 timerVal) {
    u8 i;

    for (i = 0; i < 4; i++) {
        obj->act[i]->state++;
        obj->act[i]->movePitch = timerVal;
    }
}

const u8 D_8002DC90[8] = { 0, 1, 2, 0, 3, 4, 0, 0 };
const u8 D_8002DC98[8] = { 4, 2, 3, 0, 1, 0, 0, 0 };
const u8 D_8002DCA0[8] = { 2, 0, 1, 4, 0, 3, 0, 0 };
const u8 D_8002DCA8[8] = { 3, 1, 0, 2, 0, 4, 0, 0 };

extern s32 gCurrentMap;
extern Actor *gActivePlayerActor;
extern u8 gGameMode;
extern struct GfSndState *gSfxFreeSlotHandles[];
extern EffectGridAsset gAButtonSprite;

void bonusReelGameUpdate(void) {
    PlayerState *player;
    LB3Obj *obj;
    u8 i;
    s32 startHits;

    startHits = 3;
    player = gPrimaryPlayerActor->customState;
    obj = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->x = 52.0f;
        gCurrentActor->z = 18.0f;
        obj->hitTextId = gfxResourceCreate(TEXT_FONT_LABEL, "HIT", TEXT_ANIM_HUD_LABEL, 0.0f, 0.0f, 0.0f);
        gfxResourceSetTimer(obj->hitTextId, 0.0f);
        obj->hitsLeft = startHits;
        obj->counterShown = startHits;
        obj->act[0] = bonusSpawnReel(0x90, -0x15, 1, 0x12);
        obj->act[1] = bonusSpawnReel(0x91, -7, 1, 0x12);
        obj->act[2] = bonusSpawnReel(0x92, 7, 1, 0x12);
        obj->act[3] = bonusSpawnReel(0x93, 0x15, 1, 0x12);
        playerStateQueueCallback(0x49, 0, 0);
        camSetTargetScaled(player->camActor, gPrimaryPlayerActor, CAM_MODE_TARGET_LOCKED, 0, 0xAA, 0, 0, 0, 0, 0, 1.0f);
        camStartPath(0, 1, 1);
        switch (gCurrentMap) {
        case MAP_BATTY_BARREL_BANDIT_1:
            obj->timerSeconds = 0x2D;
            obj->firstRoundSpeed = 0x20;
            obj->lastRoundSpeed = 0x20;
            break;
        case MAP_BATTY_BARREL_BANDIT_2:
            obj->timerSeconds = 0x2D;
            obj->firstRoundSpeed = 0x34;
            obj->lastRoundSpeed = 0x20;
            break;
        case MAP_BATTY_BARREL_BANDIT_3:
            obj->timerSeconds = 0x28;
            obj->firstRoundSpeed = 0x34;
            obj->lastRoundSpeed = 0x2A;
            break;
        case MAP_BATTY_BARREL_BANDIT_4:
            obj->timerSeconds = 0x23;
            obj->firstRoundSpeed = 0x40;
            obj->lastRoundSpeed = 0x37;
            break;
        }
    }
    if (obj->reelsStarted != 0 && gCurrentActor->parentActor->state == COUNTDOWN_EXPIRED) {
        gCurrentActor->state = REEL_GAME_TIME_UP;
        gCurrentActor->subState = REEL_STEP_SETUP;
    }
    switch (gCurrentActor->state) {
    case REEL_GAME_INSTRUCTIONS:
        switch (gCurrentActor->subState) {
        case REEL_STEP_SETUP:
            if (gGameMode != GAME_MODE_CAM_PATH) {
                resQueueAttachActor(gCurrentActor, 0, 3);
                gCurrentActor->subState += 1;
            }
            break;
        case REEL_STEP_RUN:
            if (!(gCurrentActor->flags & 0x02000000)) {
                gCurrentActor->state = REEL_GAME_NEW_ROUND;
                gCurrentActor->subState = REEL_STEP_SETUP;
                effectSetScreenSpace();
                effectSetFrameDelay(2);
                effectSetDuration(-1);
                obj->effect = effectCreateAtPosition(&gAButtonSprite, 1.0f, 40.0f, 200.0f, 5.0f);
            }
            break;
        }
        break;
    case REEL_GAME_NEW_ROUND:
        switch (gCurrentActor->subState) {
        case REEL_STEP_SETUP:
            hudSpawnCountdownTimer(0xDC, 0x2A, obj->timerSeconds);
            gCurrentActor->subState = REEL_STEP_RUN;
            /* fallthrough */
        case REEL_STEP_RUN:
            if (obj->act[3]->state == REEL_SPIN_STOPPED) {
                gCurrentActor->state = REEL_GAME_AWAIT_START;
            }
            break;
        }
        break;
    case REEL_GAME_START_SPIN:
        switch (gCurrentActor->subState) {
        case REEL_STEP_SETUP:
            obj->spinPhase = 0x400;
            obj->spinStep = 0x40;
            gCurrentActor->subState += 1;
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x179, 0xFF, 0x7F, 1);
            if (obj->reelsStarted == 0) {
                obj->reelsStarted = 1;
                hudCountdownTimerStart(gCurrentActor->parentActor);
                sfxAllocateChannel(8, 1.0f);
            }
            break;
        case REEL_STEP_RUN:
            gCurrentActor->roll = mathSinF(obj->spinPhase) * -1024.0f + 1024.0f;
            obj->spinPhase += obj->spinStep;
            if (obj->spinPhase >= 0x800) {
                obj->spinStep = -0x40;
                bonusInitActors(obj, obj->firstRoundSpeed + (obj->lastRoundSpeed - obj->firstRoundSpeed) * ((f32)(obj->hitsLeft - 1) / (startHits - 1)));
                gCurrentActor->soundSlots[0] = sfxPlayOnFreeSlot(0x24D, 0x7FFF, 64.0f, 1.0f, 0, 0);
                camSetTarget(player->camActor, gActivePlayerActor, CAM_MODE_TARGET, 0, 0x78, 0, 0, 0, 0, 0, 0.09f);
            } else if (obj->spinPhase < 0x400) {
                gCurrentActor->state = REEL_GAME_AWAIT_STOP;
                gCurrentActor->subState = REEL_STEP_SETUP;
            }
            break;
        }
        break;
    case REEL_GAME_AWAIT_STOP:
        if (gCurrentActor->yawSpeed == 4) {
            gCurrentActor->state = REEL_GAME_CHECK_SYMBOLS;
            gCurrentActor->subState = REEL_STEP_SETUP;
            break;
        }
        if (gCurrentActor->subState != 0) {
            bonusSpawnEffectBurst(obj->act[gCurrentActor->yawSpeed]->x, obj->act[gCurrentActor->yawSpeed]->y, obj->act[gCurrentActor->yawSpeed]->z + 20.0f, 0xF);
            obj->act[gCurrentActor->yawSpeed]->state += 1;
            gCurrentActor->yawSpeed += 1;
            gCurrentActor->state = REEL_GAME_REEL_STOPPING;
            gCurrentActor->subState = REEL_STEP_SETUP;
        }
        break;
    case REEL_GAME_CHECK_SYMBOLS:
        if (gSfxFreeSlotHandles[gCurrentActor->soundSlots[0]] != 0) {
            n_alSndpStop(gSfxFreeSlotHandles[gCurrentActor->soundSlots[0]]);
        }
        /* fallthrough */
    case REEL_GAME_TIME_UP:
        if (gCurrentActor->parentActor->state != COUNTDOWN_EXPIRED) {
            if (bonusGetReelSymbol(obj, 0) == 0 && bonusGetReelSymbol(obj, 0) == bonusGetReelSymbol(obj, 1) && bonusGetReelSymbol(obj, 1) == bonusGetReelSymbol(obj, 2) && bonusGetReelSymbol(obj, 2) == bonusGetReelSymbol(obj, 3)) {
                gfxResourceSetTimer(obj->hitTextId, 3.1415927f);
                obj->hitsLeft -= 1;
                if (obj->hitsLeft == 0) {
                    gPrimaryPlayerActor->subState = 1;
                    bonusEndWin(0, 0);
                    gCurrentActor->state = REEL_GAME_WON;
                    obj->spinPhase = 0;
                    obj->reelsStarted = 0;
                    camStartPath(0, 0, 0x11);
                } else {
                    textSpawnMarkerChecked(0, 0, 0xB4, textTableGetString(0x1A, 0xB, 1), 0, 0x28, 8, 8);
                    bonusReelNextRound(obj);
                }
            } else {
                textSpawnMarkerChecked(0, 0, 0xB4, textTableGetString(0x1A, 0xC, 1), 0, 0x28, 8, 8);
                bonusReelNextRound(obj);
            }
        } else {
            gPrimaryPlayerActor->subState = 2;
            bonusEndLose(0, 1);
            gCurrentActor->state = REEL_GAME_LOST;
            obj->spinPhase = 0;
            obj->reelsStarted = 0;
            camStartPath(0, 0, 0x11);
        }
        break;
    case REEL_GAME_WON:
        for (i = 0; i < 4; i++) {
            if (!((obj->spinPhase - i * 8 + 0x18) % 32)) {
                bonusSpawnEffectBurst(obj->act[i]->x, obj->act[i]->y, obj->act[i]->z + 20.0f, 0xF);
            }
        }
        /* fallthrough */
    case REEL_GAME_LOST:
        obj->spinPhase += 1;
        break;
    }
    if (gCurrentActor->state > 0 && gCurrentActor->state < 8) {
        renderCallbacksRegister(bonusRenderReelHud, gCurrentActor, 3);
    }
    if (gCurrentActor->state >= 8) {
        if (obj->effect != NULL) {
            effectFreeAndUnlink(obj->effect);
            obj->effect = NULL;
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}


void bonusReelUpdate(void) {
    BonusEObj *obj;
    s16 toNextSymbol;

    obj = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->roll = ((randomNonNegative() >> 15) % 6 * 0x3C000) / 360;
    }
    switch (gCurrentActor->state) {
    case REEL_SPIN_KICK:
        obj->spinSpeed = -0x18;
        gCurrentActor->state += 1;
        break;
    case REEL_SPIN_WIND_UP:
        if (obj->spinSpeed < 0) {
            gCurrentActor->roll += obj->spinSpeed;
            obj->spinSpeed += 2;
        } else {
            gCurrentActor->state += 1;
            obj->spinSpeed = gCurrentActor->movePitch;
        }
        break;
    case REEL_SPIN_STOPPING:
        toNextSymbol = 0x2AB - (gCurrentActor->roll % 0x2AB);
        if (toNextSymbol < obj->spinSpeed) {
            gCurrentActor->state += 1;
            if (obj->controller->state < 8) {
                obj->controller->state = REEL_GAME_AWAIT_STOP;
                obj->controller->subState = REEL_STEP_SETUP;
            }
            gCurrentActor->splineT = asinApprox((obj->spinSpeed - toNextSymbol) * 0.015625);
            gCurrentActor->yawSpeed = (gCurrentActor->roll + toNextSymbol) & 0xFFF;
            gCurrentActor->reelSymbol = gCurrentActor->yawSpeed / 0x2AB;
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x17A, 0xFF, 0x7F, 1);
        }
    case REEL_SPIN_RUNNING:
        gCurrentActor->roll += obj->spinSpeed;
        gCurrentActor->roll &= 0xFFF;
        break;
    case REEL_SPIN_SETTLE:
        if (gCurrentActor->splineT < 6.2831854820251465) {
            gCurrentActor->roll = sinApprox(gCurrentActor->splineT) * 90.0 + gCurrentActor->yawSpeed;
            gCurrentActor->splineT = gCurrentActor->splineT + 0.3;
        } else {
            gCurrentActor->roll = gCurrentActor->yawSpeed;
            gCurrentActor->state = REEL_SPIN_STOPPED;
        }
        break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void bonusEndWin(u8 useCutsceneCam, u8 textIndex) {
    sfxPlayOnFreeSlot(0x143, 0x7FFF, 63.0f, 1.0f, 0, 0);
    textSpawnMarkerChecked(0x81, 0, 0x78, textTableGetString(0x1A, textIndex, 1), 0, 0x28, 8, 8);
    gCurrentActor->parentActor->state = COUNTDOWN_STOPPED;
    sfxAllocateChannel(0x28, 1.0f);
    playerStateQueueCallback(0x44, 0, 0);
    gCurrentActor->state += 1;
    if (useCutsceneCam != 0) {
        camStartPathNearWall(gPrimaryPlayerActor, 5, 0x21, 5);
    }
}

void bonusEndLose(u8 useCutsceneCam, u8 textIndex) {
    gCurrentActor->parentActor->state = COUNTDOWN_STOPPED;
    textSpawnMarkerChecked(0x81, 0, 0x78, textTableGetString(0x1A, textIndex, 1), 0, 0x28, 8, 8);
    sfxAllocateChannel(0x57, 1.0f);
    playerStateQueueCallback(0x43, 0, 0);
    gCurrentActor->state += 1;
    if (useCutsceneCam != 0) {
        camStartPathNearWall(gPrimaryPlayerActor, 5, 0x21, 5);
    }
}
