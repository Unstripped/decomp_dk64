#include "common.h"
#include "actor.h"
#include "sched.h"
#include "text.h"
#include "proto/boot/3630_string.h"
#include "proto/boot/3D20_sprintf.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/1025E0_gfx_resource.h"
#include "proto/global/103AB0_view_effects.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/166A0_random.h"
#include "proto/global/450_main_loop.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/A7710_countdown_timer.h"

extern Actor *gCurrentActor;
extern Actor *gSpawnedActor;
extern PlayerState *gActivePlayerState;

typedef struct CountdownTimerState {
    /* 0x00 */ u64 startTime;
    /* 0x08 */ u32 elapsedSecs;
    /* 0x0C */ u32 totalSecs;
    /* 0x10 */ u8 textId;
} CountdownTimerState;

u64 gHudCountdownSavedElapsed;
u8 gHudCountdownHundredths;

void hudSpawnCountdownTimer(s16 x, s16 y, u8 seconds) {
    actorSpawn(0xB0, 0);
    if (x & 0x8000) {
        seconds--;
        gSpawnedActor->timerMode = 0xB;
    } else {
        gSpawnedActor->timerMode = 6;
    }
    x &= 0x7FFF;
    gCurrentActor->parentActor = gSpawnedActor;
    gActivePlayerState->countdownTimer = gSpawnedActor;
    ((CountdownTimerState *)gSpawnedActor->customState)->totalSecs = seconds;
    gSpawnedActor->x = x;
    gSpawnedActor->y = y;
    gSpawnedActor->state = COUNTDOWN_HOLD;
    gSpawnedActor->alpha = 0;
}

void hudCountdownTimerStart(Actor *actor) {
    actor->state = COUNTDOWN_RUNNING;
    actor->subState = COUNTDOWN_RUN_START;
    actor->alpha = 0xFF;
}

void hudCountdownTimerHold(Actor *actor) {
    if (actor != NULL) {
        actor->state = COUNTDOWN_HOLD;
        actor->subState = 0;
    }
}

void hudCountdownTimerSaveElapsed(Actor *actor) {
    gHudCountdownSavedElapsed = osGetTime() - ((CountdownTimerState *)actor->customState)->startTime;
}

void hudCountdownTimerResume(Actor *actor) {
    actor->state = COUNTDOWN_RESUME;
    actor->subState = 0;
}

extern Gfx D_1000118;
extern Mtx D_2000180;
extern EffectGridAsset gEffectSpriteSparklePurple;
extern PlayerStruct *gPlayerSlots;

Gfx *renderActorSpriteCallback(Gfx *gfx, Actor *actor) {
    CountdownTimerState *timer;
    u8 pad[0x18];
    f32 angle;
    u8 pad2[8];
    f32 sinAngle;
    s32 animMode;
    s32 offset;

    timer = actor->customState;
    if (hudCanRender() != 0) {
        gSPDisplayList(gfx++, &D_1000118);
        gDPSetCombineMode(gfx++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
        gDPSetPrimColor(gfx++, 0, 0, 0xFF, 0xFF, 0xFF, actor->alpha);
        gSPMatrix(gfx++, &D_2000180, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        animMode = actor->timerMode;
        if (animMode == 0xB) {
            gfx = playerViewSetPrimaryViewport(gfx);
            gfx = textDrawStringVtx(gfx, 0x86, actor->x * 4.0f, gPlayerSlots->rect[3] * 4 - 0x3C,
                                    gfxResourceFindById(timer->textId)->text, 1);
        } else {
            angle = 6.28318548202514648 - 2.0 * actor->splineT;
            offset = 8;
            if (actor->yawSpeed == 3) {
                offset = -7;
            }
            gfx = textDrawAnimated(gfx, timer->textId, animMode, actor->x + offset, actor->y + 5.0f, 0.0f, 1.0f);
            if (actor->state == COUNTDOWN_RUNNING) {
                gfx = playerViewSetPrimaryViewport(gfx);
                effectSetScreenSpace();
                sinAngle = sinApprox(angle);
                effectCreateAtPosition(&gEffectSpriteSparklePurple, 0.5f, sinAngle * 40.0 + (40.0f + actor->x),
                                       cosApprox(angle) * 25.0 + actor->y, 0.0f);
            }
        }
    }
    return gfx;
}

extern u64 gLastPauseDuration;
extern u64 gCamPathTimeDelta;
extern s32 gCurrentMap;

void hudCountdownTimerUpdate(void) {
    f32 nextBeepAngle;
    f32 angle;
    u8 text[0x20];
    CountdownTimerState *timer;
    s32 pad;
    u64 usec;
    s32 secsLeft;

    timer = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        if (gCurrentActor->timerMode == 6) {
            _sprintf(text, "%.2d", timer->totalSecs);
        } else {
            _sprintf(text, "%.2d:%.2d:00", timer->totalSecs / 60, timer->totalSecs % 60);
        }
        timer->textId = gfxResourceCreate(gCurrentActor->timerMode == 0xB ? 6 : 3, text, gCurrentActor->timerMode, 0.0f, 0.0f, 0.0f);
    }
    if (gCurrentActor->state == COUNTDOWN_RESUME) {
        timer->startTime = osGetTime() - gHudCountdownSavedElapsed;
        gCurrentActor->state = COUNTDOWN_RUNNING;
        gCurrentActor->subState = COUNTDOWN_RUN_TICKING;
    }
    timer->startTime += gLastPauseDuration;
    if (gCurrentActor->timerMode == 0xB) {
        timer->startTime += gCamPathTimeDelta;
    }
    usec = OS_CYCLES_TO_USEC(osGetTime() - timer->startTime);
    timer->elapsedSecs = usec / 1000000;
    if (gCamPathTimeDelta == 0) {
        gHudCountdownHundredths = usec / 10000 % 100;
    }
    nextBeepAngle = (s32)((gfxResourceGetTimer(timer->textId) - 1.5707964f) / 3.1415927f) * 3.1415927f + 3.1415927f + 1.5707964f;
    angle = usec / 10000.0 / 100.0 * 3.1415927410125732 + 1.5707963705062866;
    gfxResourceSetTimer(timer->textId, 0.0f);
    secsLeft = timer->totalSecs - timer->elapsedSecs;
    switch (gCurrentActor->state) {
    case COUNTDOWN_HOLD:
        if (gCurrentActor->alpha < 0xFF) {
            if (gCurrentActor->alpha + 3 >= 0x100) {
                gCurrentActor->alpha = 0xFF;
            } else {
                gCurrentActor->alpha += 3;
            }
        }
        gfxResourceSetTimer(timer->textId, 1.5707964f);
        gCurrentActor->yawSpeed = 0;
        break;
    case COUNTDOWN_TEN_SECONDS_LEFT:
        gCurrentActor->state = COUNTDOWN_RUNNING;
        gCurrentActor->subState = COUNTDOWN_RUN_WARNED;
        // fallthrough
    case COUNTDOWN_RUNNING:
        if (gCurrentActor->subState == COUNTDOWN_RUN_START) {
            gCurrentActor->subState++;
            timer->startTime = osGetTime();
            timer->elapsedSecs = 0;
            angle = 1.5707964f;
        }
        secsLeft = timer->totalSecs - timer->elapsedSecs;
        if (secsLeft >= 0) {
            gfxResourceSetTimer(timer->textId, angle < 0.0f ? 0.0f : angle);
            gCurrentActor->splineT = angle < 0.0f ? 0.0f : angle;
            if (nextBeepAngle <= angle) {
                if (timer->elapsedSecs >= timer->totalSecs
                    && (gCurrentActor->timerMode == 6 || timer->totalSecs < timer->elapsedSecs || gHudCountdownHundredths >= 91)) {
                    gCurrentActor->state = COUNTDOWN_EXPIRED;
                    gCurrentActor->subState = 0;
                } else if (gCurrentActor->timerMode == 6) {
                    if ((s32)(nextBeepAngle / 3.1415927f) & 1) {
                        sfxPlayOnFreeSlot(0x8E, 0x58EF, 63.0f, 1.0f, 5, 0);
                    } else {
                        sfxPlayOnFreeSlot(0x8F, 0x58EF, 63.0f, 1.0f, 5, 0);
                    }
                }
                if (secsLeft == 10) {
                    gCurrentActor->state = COUNTDOWN_TEN_SECONDS_LEFT;
                }
            }
            if (gCurrentActor->timerMode == 6) {
                _sprintf(text, "%.2d", secsLeft);
            } else if (gCurrentActor->state != COUNTDOWN_EXPIRED) {
                _sprintf(text, "%.2d:%.2d:%.2d", secsLeft / 60, secsLeft % 60, 99 - gHudCountdownHundredths);
            } else {
                _sprintf(text, "00:00:00");
            }
            gCurrentActor->yawSpeed = strlen(text);
            gfxResourceSetString(timer->textId, text);
        } else {
            gCurrentActor->state = COUNTDOWN_EXPIRED;
            gCurrentActor->subState = 0;
            gfxResourceSetString(timer->textId, "00:00:00");
        }
        break;
    case COUNTDOWN_EXPIRED:
        switch (gCurrentMap) {
        case MAP_BEAVER_BRAWL:
        case MAP_KRITTER_KARNAGE:
        case MAP_ARENA_AMBUSH:
        case MAP_MORE_KRITTER_KARNAGE:
        case MAP_FOREST_FRACAS:
        case MAP_BISH_BASH_BRAWL:
        case MAP_KAMIKAZE_KREMLINGS:
        case MAP_PLINTH_PANIC:
        case MAP_PINNACLE_PALAVER:
        case MAP_SHOCKWAVE_SHOWDOWN:
            switch (gCurrentActor->subState) { // NUMERIC: frames since the timer expired (alarm sfx every 7 frames on the listed maps)
            case 0:
            case 7:
            case 14:
            case 21:
            case 28:
            case 35:
            case 42:
                sfxPlayOnFreeSlot(0x3BD, 0x7FFF, 63.0f, 1.15f, 1, 0x80);
                break;
            }
            gCurrentActor->subState++;
            break;
        case 0x13:
        case 0x15:
        case 0x16:
        case 0x17:
        case 0x18:
        case MAP_KROOL_FIGHT_DONKEY:
        case MAP_KROOL_FIGHT_DIDDY:
        case MAP_KROOL_FIGHT_LANKY:
        case MAP_KROOL_FIGHT_TINY:
        case MAP_KROOL_FIGHT_CHUNKY:
            break;
        default:
            if (gCurrentActor->subState == 0) {
                sfxPlayOnFreeSlot(0x1BB, 0x7FFF, 63.0f, 1.0f, 0, 0);
                gCurrentActor->subState++;
            }
            break;
        }
        gCurrentActor->yawSpeed = 0;
        if (secsLeft <= 0 && secsLeft >= -2) {
            gfxResourceSetTimer(timer->textId, ((randomNonNegative() >> 15) % 180) / 180.0 * 3.1415927410125732 + 1.5707963705062866);
        }
        break;
    }
    renderCallbacksRegister(renderActorSpriteCallback, gCurrentActor, 7);
}

void hudCountdownTimerHostUpdate(void) {
}
