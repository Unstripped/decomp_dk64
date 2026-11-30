#include "common.h"
#include "actor.h"
#include "proto/bonus/12A0_reel_game.h"
#include "proto/bonus/2690_minigames.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/1025E0_gfx_resource.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/131B0_rumble.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/936B0_projectile.h"
#include "proto/global/A7710_countdown_timer.h"
#include "proto/global/C4620_npc_kongs.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/EFDC0_player_state_enter.h"
#include "proto/global/F56F0_player_weapon.h"

enum BonusFireStatus {
    BONUS_FIRE_NONE = 0,
    BONUS_FIRE_PRESSED = 1,
    BONUS_FIRE_OUT_OF_AMMO = 2
};

enum SearchlightSeekTargetState {
    SEEK_TARGET_ROAM = 0,
    SEEK_TARGET_SHOT = 1
};

enum BugBashFlyState {
    BUG_FLY_FLYING = 0,
    BUG_FLY_SWATTED = 1
};

enum BonusTargetTurtleState {
    TARGET_TURTLE_PLAYING = 0,
    TARGET_TURTLE_ENDED = 1,
    TARGET_TURTLE_TURTLE_FELL = 2,
    TARGET_TURTLE_TIME_WARNING = 254,
    TARGET_TURTLE_TIME_UP = 255
};

enum BonusShootTargetState {
    SHOOT_TARGET_UP = 0,
    SHOOT_TARGET_HIT = 1
};

enum BonusLightFlashTargetState {
    FLASH_TARGET_SHOWN = 0,
    FLASH_TARGET_SHRINK = 1
};

enum BonusFlashPanicState {
    FLASH_PANIC_PLAYING = 0,
    FLASH_PANIC_TIME_UP = 1,
    FLASH_PANIC_CLEARED = 2,
    FLASH_PANIC_ENDED = 3
};

enum BonusBugSearchState {
    BUG_SEARCH_PLAYING = 0,
    BUG_SEARCH_SWING = 1,
    BUG_SEARCH_SWING_STRIKE = 2,
    BUG_SEARCH_SPAWN_TIMER = 3,
    BUG_SEARCH_START_TIMER = 4,
    BUG_SEARCH_CLEARED = 5,
    BUG_SEARCH_TIME_UP = 6,
    BUG_SEARCH_ENDED = 7
};

enum AimFireReloadStep {
    AIM_RELOAD_PROMPT = 0,
    AIM_RELOAD_PROMPTED = 1
};

typedef struct BonusShooterState {
    s16 phase;
    char pad2[2];
    struct EffectNode *ammoIcons[5];
    u8 ammoIconSlide[5];
    char pad1D;
    s16 crosshairX;
    s16 crosshairY;
    u8 aimSlot;
    u8 ammoCount;
    u8 bannerTextAlpha; // 0xFF on state 0xFE, then fades: text 0x1A entry 8 (target game) / 7 (Turtle Trouble)
    u8 reloadTextAlpha; // 0xFF when fire is pressed with no ammo, then fades: text 0x1A entry 6
    u8 showCrosshair;
} BonusShooterState;
// Actor storage beyond the 0x178-byte Actor view (bonus actors keep a second payload pointer here).
typedef struct BonusActorExt {
    Actor actor;
    void *gameState;
    s16 *controllerState;
} BonusActorExt;

extern Actor *gCurrentActor;


struct BonusTargetGameState;
typedef struct BonusTargetState {
    struct BonusTargetGameState *game;
    u32 lastFrame;
    u8 targetType;
    u8 slot;
    char padA[7];
    u8 unk11;
    char pad12[0xA];
    u8 unk1C;
} BonusTargetState;


typedef struct BonusTargetGameState {
    Actor *targets[8]; // one per spawn point (gMinecartTrackPoints[1..8]); bonusTargetGameUpdate rolls idx = random % 0xFF % 8
    s16 shownCount;
    s16 targetsLeft;
    u8 rollTimer;
    u8 counterTextId;
    char pad26;
    u8 spawnThreshold;
    u8 typeThreshold;
    u8 timeLimit;
    char pad2A[2];
    f32 targetAnimSpeed;
} BonusTargetGameState;
typedef struct {
    Actor *game;
    u8 slot;
} LightFlashTargetState;

extern u8 D_1000118[];
extern u8 D_2000180[];
extern u8 D_20000C0[];
extern u8 gCurrentPlayerIndex;
extern s16 gScreenWidth;
extern s16 gScreenHeight;
extern EffectGridAsset gEffectSpriteMelonWobble;

extern Actor *gSpawnedActor;

Gfx *bonusRenderCrosshair(Gfx *gdl, Actor *actor) {
    BonusShooterState *bonusExt = actor->customState;
    s16 crosshairX = bonusExt->crosshairX;
    s16 crosshairY = bonusExt->crosshairY;
    s32 pad;

    gDPPipeSync(gdl++);
    gDPSetCombineMode(gdl++, G_CC_DECALRGBA, G_CC_DECALRGBA);
    gDPSetRenderMode(gdl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gSPDisplayList(gdl++, D_1000118);
    gSPMatrix(gdl++, D_20000C0, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gdl = renderRotatedSprite(gdl, (gFrameCounter >> 1) % 12 + 0x83, 0, 2, 0x20, 0x10, crosshairX - 0x34, crosshairY - 0x34, 3.2f, 3.2f, 0xE1, 0.0f);
    gdl = renderRotatedSprite(gdl, (gFrameCounter >> 1) % 12 + 0x83, 0, 2, 0x20, 0x10, crosshairX + 0x34, crosshairY - 0x34, 3.2f, 3.2f, 0x13B, 0.0f);
    gdl = renderRotatedSprite(gdl, (gFrameCounter >> 1) % 12 + 0x83, 0, 2, 0x20, 0x10, crosshairX + 0x34, crosshairY + 0x34, 3.2f, 3.2f, 0x2D, 0.0f);
    gdl = renderRotatedSprite(gdl, (gFrameCounter >> 1) % 12 + 0x83, 0, 2, 0x20, 0x10, crosshairX - 0x34, crosshairY + 0x34, 3.2f, 3.2f, 0x87, 0.0f);
    return gdl;
}

Gfx *bonusRenderTargetGameHud(Gfx *gdl, Actor *actor) {
    BonusShooterState *bonusExt = actor->customState;
    BonusTargetGameState *targetExt = ((BonusActorExt *)actor)->gameState;
    s32 pad1[4];
    u8 *textStr;
    s32 pad2[6];
    s32 textX;
    s32 pad3[4];
    s32 textX2;

    if (actor->state == TARGET_TURTLE_PLAYING) {
        if (bonusExt->showCrosshair != 0) {
            gdl = bonusRenderCrosshair(gdl, actor);
        }
    }
    gSPDisplayList(gdl++, D_1000118);
    gDPPipeSync(gdl++);
    gDPSetPrimColor(gdl++, 0, 0, 200, 200, 200, 255);
    gDPSetCombineMode(gdl++, G_CC_MODULATEIDECALA_PRIM, G_CC_MODULATEIDECALA_PRIM);
    gDPSetRenderMode(gdl++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2);
    gSPMatrix(gdl++, D_2000180, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    if (actor->state != TARGET_TURTLE_ENDED) {
        gdl = hudDrawRollingCounter(textDrawAnimated(gdl, targetExt->counterTextId, TEXT_ANIM_HUD_LABEL, 30.0f, 36.0f, 0.0f, 1.5f), 0x26, 0x32, &targetExt->shownCount, targetExt->targetsLeft, &targetExt->rollTimer);
    }
    if (bonusExt->reloadTextAlpha != 0) {
        textX = gScreenWidth >> 1;
        textStr = textTableGetString(0x1A, 6, 1);
        gDPPipeSync(gdl++);
        gDPSetRenderMode(gdl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        gDPSetPrimColor(gdl++, 0, 0, 0, 0, 0, bonusExt->reloadTextAlpha);
        gDPSetCombineLERP(gdl++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0);
        textX -= textGetStringWidth(TEXT_FONT_LABEL, textStr) >> 1;
        gdl = textDrawStringVtx(gdl, TEXT_FONT_LABEL, textX << 2, (gScreenHeight - textGetFontHeight(1)) * 2, textStr, 1);
        bonusExt->reloadTextAlpha -= (bonusExt->reloadTextAlpha < 8) ? bonusExt->reloadTextAlpha : 8;
    }
    if (bonusExt->bannerTextAlpha != 0) {
        textX2 = gScreenWidth >> 1;
        textStr = textTableGetString(0x1A, 8, 1);
        gDPSetRenderMode(gdl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        gDPSetPrimColor(gdl++, 0, 0, 0, 0, 0, bonusExt->bannerTextAlpha);
        gDPSetCombineLERP(gdl++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0);
        textX2 -= textGetStringWidth(TEXT_FONT_LABEL, textStr) >> 1;
        gdl = textDrawStringVtx(gdl, TEXT_FONT_LABEL, textX2 << 2, (textGetFontHeight(1) + gScreenHeight) * 2, textStr, 1);
        bonusExt->bannerTextAlpha -= (bonusExt->bannerTextAlpha < 8) ? bonusExt->bannerTextAlpha : 8;
    }
    return gdl;
}

// customState of a Turtle Trouble turtle (actor 0x12D), riding node 1 of its snake.
typedef struct TurtleTroubleTurtle {
    Actor *snake;
    u8 fallen;
    u8 warned;
    u8 slot;
    char pad7;
    s16 labelText;
    char padA[2];
    f32 fallSpeed;
} TurtleTroubleTurtle;
// customState of a Turtle Trouble snake (actor 0x12C).
typedef struct TurtleTroubleSnake {
    Actor *game;
    Actor *turtle;
    f32 spinTarget;
    f32 spinSpeed;
    s8 slowDelay;
    u8 slowDelayStart;
    char pad12[2];
    f32 fallBlend;  // 0 -> 1 in 0.1 steps once the turtle has fallen; bones 4-6 weight
    f32 tiredBlend; // eases toward the slowdown factor (unk155 == 0) or 0; bones 0xC/0xE weight
    u8 hitTimer;
} TurtleTroubleSnake;
// Turtle Trouble game state (the game actor's second component at 0x178).
typedef struct TurtleTroubleGameState {
    Actor *snakes[6];
    char pad18[2];
    u8 timeLimit;
    u8 slowDelayMin;
    u8 slowDelayMax;
    char pad1D[3];
    f32 spinDecay;
} TurtleTroubleGameState;

Gfx *bonusRenderTurtleTroubleHud(Gfx *gdl, Actor *actor) {
    BonusShooterState *bonusExt = actor->customState;
    TurtleTroubleGameState *game = ((BonusActorExt *)actor)->gameState;
    s32 hasSetupGfx = 0;
    s32 textX;
    u8 *textStr;
    s32 i;
    Actor *turtleActor;
    TurtleTroubleTurtle *turtle;
    Actor *snakeActor;
    TurtleTroubleSnake *snake;

    if (actor->state == TARGET_TURTLE_PLAYING) {
        if (bonusExt->showCrosshair != 0) {
            gdl = bonusRenderCrosshair(gdl, actor);
        }
    }
    if (bonusExt->reloadTextAlpha != 0) {
        textX = gScreenWidth >> 1;
        textStr = textTableGetString(0x1A, 6, 1);
        gDPPipeSync(gdl++);
        gDPSetRenderMode(gdl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        gDPSetPrimColor(gdl++, 0, 0, 0, 0, 0, bonusExt->reloadTextAlpha);
        gDPSetCombineLERP(gdl++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0);
        textX -= textGetStringWidth(TEXT_FONT_LABEL, textStr) >> 1;
        gdl = textDrawStringVtx(gdl, TEXT_FONT_LABEL, textX << 2, (gScreenHeight - textGetFontHeight(1)) * 2, textStr, 1);
        bonusExt->reloadTextAlpha -= (bonusExt->reloadTextAlpha < 8) ? bonusExt->reloadTextAlpha : 8;
    }
    if (bonusExt->bannerTextAlpha != 0) {
        textX = gScreenWidth >> 1;
        textStr = textTableGetString(0x1A, 7, 1);
        gDPPipeSync(gdl++);
        gDPSetRenderMode(gdl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        gDPSetPrimColor(gdl++, 0, 0, 0, 0, 0, bonusExt->bannerTextAlpha);
        gDPSetCombineLERP(gdl++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0);
        textX -= textGetStringWidth(TEXT_FONT_LABEL, textStr) >> 1;
        gdl = textDrawStringVtx(gdl, TEXT_FONT_LABEL, textX << 2, (textGetFontHeight(1) + gScreenHeight) * 2, textStr, 1);
        bonusExt->bannerTextAlpha -= (bonusExt->bannerTextAlpha < 8) ? bonusExt->bannerTextAlpha : 8;
    }
    for (i = 0; i < 6; i++) {
        snakeActor = game->snakes[i];
        snake = snakeActor->customState;
        turtleActor = snake->turtle;
        turtle = turtleActor->customState;
        if (turtle->warned != 0 && actor->state == TARGET_TURTLE_PLAYING) {
            if (turtle->labelText < 0) {
                turtle->labelText = gfxResourceCreate(TEXT_FONT_LABEL, textTableGetString(0x1A, 9, 1), TEXT_ANIM_WORLD, turtleActor->x * 0.25, turtleActor->y * 0.25, turtleActor->z * 0.25);
            }
            if (hasSetupGfx == 0) {
                gSPDisplayList(gdl++, D_1000118);
                gDPPipeSync(gdl++);
                gDPSetCombineMode(gdl++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
                gDPSetPrimColor(gdl++, 0, 0, 255, 255, 255, 255);
                gDPSetRenderMode(gdl++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2);
                gSPSetGeometryMode(gdl++, G_SHADE | G_SHADING_SMOOTH);
                gDPSetCycleType(gdl++, G_CYC_1CYCLE);
                gSPMatrix(gdl++, D_2000180, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                hasSetupGfx = 1;
            }
            gdl = textDrawAnimated(gdl, turtle->labelText, TEXT_ANIM_WORLD, turtleActor->x, turtleActor->y + 20.0f, turtleActor->z, 0.1f);
        } else if (turtle->labelText >= 0) {
            gfxResourceFree(turtle->labelText);
            turtle->labelText = -1;
        }
    }
    return gdl;
}

void bonusSpawnTarget(s16 x, s16 y, s16 z, u8 slotIndex, BonusTargetGameState *gameCtx) {
    u8 targetType;
    BonusTargetState *targetExt;

    if (gameCtx->typeThreshold < ((randomNonNegative() >> 0xF) % 100)) {
        targetType = 1;
    } else {
        targetType = 0;
    }
    if (actorSpawn(0xBA, targetType ? 0x32 : 0x33) != 0) {
        targetExt = gSpawnedActor->customState;
        actorScriptStart(gSpawnedActor, targetType ? 0x211 : 0x20F);
        scriptSetActorRampTarget(gSpawnedActor, gameCtx->targetAnimSpeed, 0.0f);
        gSpawnedActor->x = x;
        gSpawnedActor->y = y - 0x19;
        gSpawnedActor->z = z;
        gSpawnedActor->yaw = 0xC00;
        targetExt->slot = slotIndex;
        targetExt->targetType = targetType;
        targetExt->game = gameCtx;
        gameCtx->targets[slotIndex] = gSpawnedActor;
    }
}

void bonusDespawnTarget(BonusTargetState *targetExt, BonusTargetGameState *gameCtx) {
    gameCtx->targets[targetExt->slot] = NULL;
    actorDespawn(gCurrentActor);
}

void bonusResetAmmo(BonusShooterState *ammo) {
    s16 i;
    s16 y;
    y = 0x118;
    for (i = 0; i < 5; i++) {
        if (ammo->ammoIcons[i] != NULL) {
            effectFreeAndUnlink(ammo->ammoIcons[i]);
        }
        ammo->ammoIconSlide[i] = 0;
        effectSetScreenSpace();
        effectSetDuration(-1);
        effectSetFrameDelay(2);
        effectSetStartFrame(i * 3);
        effectSetCallback(effectSpriteMatrixUpdate);
        effectSetSpeed((s32)&ammo->ammoIconSlide[i]);
        ammo->ammoIcons[i] = effectCreateAtPosition(&gEffectSpriteMelonWobble, 1.0f, y, 210.0f, -10.0f);
        y -= 0x1E;
    }
    sfxPlayOnFreeSlot(0x3E4, 0x7FFF, 63.0f, 1.0f, 5, 0);
}

void bonusFireProjectile(f32 targetX, f32 targetY, f32 targetZ) {
    sfxPlayOnFreeSlot(0x59, 0x7FFF, 63.0f, 1.0f, 0x1E, 0);
    projectileSetTargetCoords(gCurrentActor->x, gCurrentActor->y - 10.0f, gCurrentActor->z);
    projectileAimAndSpawn(0x23, 1, 0.6f, targetX, targetY, targetZ, 385.0f, gCurrentActor);
}

u8 bonusAimAndFire(f32 aimX, f32 aimY, f32 aimZ) {
    BonusShooterState *bonusExt = gCurrentActor->customState;
    f32 screenX;
    f32 screenY;
    s16 ammoIndex;
    f32 distance;
    u8 pad1;
    u8 pad2;
    u8 pad3;
    u8 fireStatus;

    fireStatus = BONUS_FIRE_NONE;
    bonusExt->showCrosshair = 1;
    camProjectToScreen(aimX, aimY, aimZ, &screenX, &screenY, 0, 4.0f, 0);
    bonusExt->crosshairX = screenX;
    bonusExt->crosshairY = screenY;
    gCurrentActor->yaw = mathAngleEaseToward(gCurrentActor->yaw, mathAngleBetweenPoints2D(aimX, aimZ, gCurrentActor->x, gCurrentActor->z), 10.0f);
    distance = sqrtf((gCurrentActor->x - aimX) * (gCurrentActor->x - aimX) + (gCurrentActor->z - aimZ) * (gCurrentActor->z - aimZ));
    gCurrentActor->roll = mathAngleEaseToward(gCurrentActor->roll, mathAtan2(gCurrentActor->y - aimY, distance) * 2048.0 / 3.1415927f + 150.0, 5.0f);
    if ((gPlayerPadState[0].pressedButtons & 0xE000) != 0) {
        if (gCurrentActor->state == 0) {
            fireStatus = BONUS_FIRE_PRESSED;
            if (bonusExt->aimSlot != 0) {
                if (bonusExt->ammoCount != 0 && bonusExt->ammoIconSlide[0] == 0) {
                    bonusFireProjectile(aimX, aimY, aimZ);
                    bonusExt->ammoCount--;
                    effectFreeAndUnlink(bonusExt->ammoIcons[bonusExt->ammoCount]);
                    rumbleRequest(0, 0xFF, 3);
                    bonusExt->ammoIcons[bonusExt->ammoCount] = NULL;
                    for (ammoIndex = 0; ammoIndex < bonusExt->ammoCount; ammoIndex++) {
                        bonusExt->ammoIconSlide[ammoIndex] = 10;
                    }
                } else if (bonusExt->ammoCount == 0) {
                    if (gCurrentActor->subState == AIM_RELOAD_PROMPT) {
                        fireStatus = BONUS_FIRE_OUT_OF_AMMO;
                        gCurrentActor->subState = AIM_RELOAD_PROMPTED;
                    }
                }
            } else if (bonusExt->ammoCount < 5) {
                bonusExt->ammoCount = 5;
                bonusResetAmmo(bonusExt);
                gCurrentActor->subState = AIM_RELOAD_PROMPT;
            }
        }
    }
    return fireStatus;
}

extern s32 gCurrentMap;
extern PlayerState *gActivePlayerState;

extern u8 gGameMode;


void bonusTargetGameUpdate(void) {
    BonusShooterState *bonusExt = gCurrentActor->customState;
    BonusTargetGameState *game = ((BonusActorExt *)gCurrentActor)->gameState;
    TargetVec3f *p;
    f32 ang;
    u8 idx;

    if (!(gCurrentActor->flags & 0x10)) {
        game->counterTextId = gfxResourceCreate(TEXT_FONT_LABEL, textTableGetString(0x1A, 2, 1), TEXT_ANIM_HUD_LABEL, 0.0f, 0.0f, 0.0f);
        gfxResourceSetTimer(game->counterTextId, 0.0f);
        bonusExt->ammoCount = 5;
        bonusExt->phase = -2;
        bonusExt->aimSlot = 0;
        playerStateQueueCallback(0x48, 0, 0);
        camSetTarget(gActivePlayerState->camActor, gCurrentActor, CAM_MODE_TARGET, 0x800, -7, 0, 0x16, 0x2C, 4, 0, 0.05f);
        camStartPath(0, 0, 1);
        gCurrentActor->roll = 0x310;
        switch (gCurrentMap) {
        case MAP_KREMLING_KOSH_1:
            game->spawnThreshold = 0x55;
            game->typeThreshold = 0x46;
            game->targetAnimSpeed = 0.85f;
            game->shownCount = 0x12;
            game->targetsLeft = game->shownCount;
            game->timeLimit = 0x3C;
            break;
        case MAP_KREMLING_KOSH_2:
            game->spawnThreshold = 0x5A;
            game->typeThreshold = 0x46;
            game->targetAnimSpeed = 1.0f;
            game->shownCount = 0x16;
            game->targetsLeft = game->shownCount;
            game->timeLimit = 0x3C;
            break;
        case MAP_KREMLING_KOSH_3:
            game->spawnThreshold = 0x57;
            game->typeThreshold = 0x50;
            game->targetAnimSpeed = 1.2f;
            game->shownCount = 0x19;
            game->targetsLeft = game->shownCount;
            game->timeLimit = 0x3C;
            break;
        case MAP_KREMLING_KOSH_4:
            game->spawnThreshold = 0x5C;
            game->typeThreshold = 0x50;
            game->targetAnimSpeed = 1.3f;
            game->shownCount = 0x1C;
            game->targetsLeft = game->shownCount;
            game->timeLimit = 0x3C;
            break;
        }
    }
    if (bonusExt->phase > 0) {
        bonusExt->aimSlot = 0;
        if (gCurrentActor->state == TARGET_TURTLE_PLAYING && (gPlayerPadState[0].stickAbsX >= 0x1F || gPlayerPadState[0].stickAbsY >= 0x1F)) {
            ang = mathAtan2(gPlayerPadState[0].stickY, gPlayerPadState[0].stickX) / 6.2831855f * 8.0 + 5.5;
            if (ang > 9.0f) {
                ang -= 8.0f;
            }
            bonusExt->aimSlot = ang;
        }
        p = *gMinecartTrackPoints + bonusExt->aimSlot;
        if (bonusAimAndFire(p->x, p->y, p->z) == BONUS_FIRE_OUT_OF_AMMO) {
            bonusExt->reloadTextAlpha = 0xFF;
            sfxPlayOnFreeSlot(0x3BC, 0x7FFF, 63.0f, 1.0f, 0, 0);
        }
        switch (gCurrentActor->state) {
        case TARGET_TURTLE_PLAYING:
            if (gCurrentActor->parentActor->state == COUNTDOWN_EXPIRED) {
                gCurrentActor->state = TARGET_TURTLE_TIME_UP;
            }
            if (game->targetsLeft == 0) {
                bonusEndWin(0, 0);
                camStartPath(0, 1, 0x11);
                gCurrentActor->state = TARGET_TURTLE_ENDED;
            } else if (game->spawnThreshold < (randomNonNegative() >> 0xF) % 100) {
                idx = ((randomNonNegative() >> 0xF) % 0xFF) % 8;
                if (game->targets[idx] == NULL) {
                    p = *gMinecartTrackPoints + idx + 1;
                    bonusSpawnTarget(p->x, p->y, p->z, idx, game);
                }
            }
            if (gCurrentActor->parentActor->state == COUNTDOWN_TEN_SECONDS_LEFT && gCurrentActor->parentActor->subState != COUNTDOWN_RUN_WARNED) {
                gCurrentActor->state = TARGET_TURTLE_TIME_WARNING;
            }
            break;
        case TARGET_TURTLE_TIME_WARNING:
            bonusExt->bannerTextAlpha = 0xFF;
            sfxPlayOnFreeSlot(0x142, 0x7FFF, 63.0f, 1.0f, 0, 0);
            gCurrentActor->state = TARGET_TURTLE_PLAYING;
            break;
        case TARGET_TURTLE_TIME_UP:
            bonusEndLose(0, 5);
            camStartPath(0, 1, 0x11);
            gCurrentActor->state = TARGET_TURTLE_ENDED;
            break;
        }
    } else {
        switch (bonusExt->phase) {
        case -2:
            if (gGameMode != GAME_MODE_CAM_PATH) {
                bonusExt->phase++;
                hudSpawnCountdownTimer(0xDC, 0x2A, game->timeLimit);
                resQueueAttachActor(gCurrentActor, 0, 1);
            }
            break;
        case -1:
            if (!(gCurrentActor->flags & 0x2000000)) {
                bonusExt->phase = 1;
                hudCountdownTimerStart(gCurrentActor->parentActor);
                bonusResetAmmo(bonusExt);
                sfxAllocateChannel(8, 1.0f);
            }
            break;
        }
    }
    if (bonusExt->phase >= -1) {
        renderCallbacksRegister(bonusRenderTargetGameHud, gCurrentActor, 3);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}



void bonusTurtleTroubleGameUpdate(void) {
    BonusShooterState *bonusExt = gCurrentActor->customState;
    TurtleTroubleGameState *game = ((BonusActorExt *)gCurrentActor)->gameState;
    TargetVec3f *p;
    f32 y;
    f32 z;

    if (!(gCurrentActor->flags & 0x10)) {
        bonusExt->ammoCount = 5;
        bonusExt->phase = -2;
        playerStateQueueCallback(0x48, 0, 0);
        camSetTarget(gActivePlayerState->camActor, gCurrentActor, CAM_MODE_TARGET, 0x800, 0x1A, 0, 0x1F, 0x15, 0x10, 0, 0.05f);
        camStartPath(0, 0, 1);
        gCurrentActor->roll = 0x9A;
        switch (gCurrentMap) {
        case MAP_TEETERING_TURTLE_TROUBLE_1:
            game->spinDecay = 0.5f;
            game->timeLimit = 0x2D;
            game->slowDelayMin = 0x1E;
            game->slowDelayMax = 0x46;
            break;
        case MAP_TEETERING_TURTLE_TROUBLE_2:
            game->spinDecay = 0.8f;
            game->timeLimit = 0x2D;
            game->slowDelayMin = 0x14;
            game->slowDelayMax = 0x46;
            break;
        case MAP_TEETERING_TURTLE_TROUBLE_3:
            game->spinDecay = 1.0f;
            game->timeLimit = 0x3C;
            game->slowDelayMin = 0x14;
            game->slowDelayMax = 0x46;
            break;
        case MAP_TEETERING_TURTLE_TROUBLE_4:
            game->spinDecay = 1.5f;
            game->timeLimit = 0x3C;
            game->slowDelayMin = 0x14;
            game->slowDelayMax = 0x46;
            break;
        }
        bonusTurtleTroubleSpawnSnakes(game);
    }
    if (gCurrentActor->state == TARGET_TURTLE_PLAYING) {
        gCurrentActor->isPlaying = 1;
    } else {
        gCurrentActor->isPlaying = 0;
    }
    if (bonusExt->phase > 0) {
        bonusExt->aimSlot = 0;
        if (gCurrentActor->state == TARGET_TURTLE_PLAYING && (gPlayerPadState[0].stickAbsX >= 0x1F || gPlayerPadState[0].stickAbsY >= 0x1F)) {
            if (gPlayerPadState[0].stickY > 0) {
                if (gPlayerPadState[0].stickX < -0x28) {
                    bonusExt->aimSlot = 1;
                } else if (gPlayerPadState[0].stickX >= 0x29) {
                    bonusExt->aimSlot = 3;
                } else {
                    bonusExt->aimSlot = 2;
                }
            } else if (gPlayerPadState[0].stickX < -0x28) {
                bonusExt->aimSlot = 4;
            } else if (gPlayerPadState[0].stickX >= 0x29) {
                bonusExt->aimSlot = 5;
            } else {
                bonusExt->aimSlot = 6;
            }
        }
        p = *gMinecartTrackPoints + bonusExt->aimSlot;
        y = p->y;
        z = p->z;
        if (bonusExt->aimSlot != 0) {
            y += 27.0f;
            z -= 8.0f;
        }
        switch (bonusAimAndFire(p->x, y, z)) {
        case BONUS_FIRE_PRESSED:
            if (bonusExt->aimSlot) {
                Actor *snakeActor = game->snakes[bonusExt->aimSlot - 1];
                TurtleTroubleSnake *snake = snakeActor->customState;
                if (snake->hitTimer == 0) {
                    snake->hitTimer = 6;
                }
            }
            break;
        case BONUS_FIRE_OUT_OF_AMMO:
            bonusExt->reloadTextAlpha = 0xFF;
            sfxPlayOnFreeSlot(0x3BC, 0x7FFF, 63.0f, 1.0f, 0, 0);
            break;
        }
        switch (gCurrentActor->state) {
        case TARGET_TURTLE_PLAYING:
            if (gCurrentActor->parentActor->state == COUNTDOWN_EXPIRED) {
                gCurrentActor->state = TARGET_TURTLE_TIME_UP;
            }
            if (gCurrentActor->parentActor->state == COUNTDOWN_TEN_SECONDS_LEFT && gCurrentActor->parentActor->subState != COUNTDOWN_RUN_WARNED) {
                gCurrentActor->state = TARGET_TURTLE_TIME_WARNING;
            }
            break;
        case TARGET_TURTLE_TURTLE_FELL:
            bonusEndLose(0, 1);
            camStartPath(0, 1, 0x11);
            gCurrentActor->state = TARGET_TURTLE_ENDED;
            gCurrentActor->subState = 0;
            break;
        case TARGET_TURTLE_TIME_WARNING:
            bonusExt->bannerTextAlpha = 0xFF;
            gCurrentActor->state = TARGET_TURTLE_PLAYING;
            break;
        case TARGET_TURTLE_TIME_UP:
            bonusEndWin(0, 0);
            camStartPath(0, 1, 0x11);
            gCurrentActor->state = TARGET_TURTLE_ENDED;
            gCurrentActor->subState = 1;
            break;
        }
    } else {
        switch (bonusExt->phase) {
        case -2:
            if (gGameMode != GAME_MODE_CAM_PATH) {
                bonusExt->phase++;
                hudSpawnCountdownTimer(0xDC, 0x2A, game->timeLimit);
                resQueueAttachActor(gCurrentActor, 0, 2);
            }
            break;
        case -1:
            if (!(gCurrentActor->flags & 0x2000000)) {
                bonusExt->phase = 1;
                hudCountdownTimerStart(gCurrentActor->parentActor);
                bonusResetAmmo(bonusExt);
                sfxAllocateChannel(8, 1.0f);
            }
            break;
        }
    }
    if (bonusExt->phase >= -1) {
        renderCallbacksRegister(bonusRenderTurtleTroubleHud, gCurrentActor, 3);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void bonusTargetUpdate(void) {
    BonusTargetState *target = gCurrentActor->customState;
    BonusTargetGameState *game = target->game;
    s32 step;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->collisionMode = 0x24;
    }
    currentActorAnimTryIdleVariant(0, &target->lastFrame);
    switch (gCurrentActor->state) {
    case SHOOT_TARGET_UP:
        if (gActorGlobalState.damaged != 0) {
            if (game->targetsLeft - ((target->targetType != 0) ? 2 : 1) < 0) {
                game->targetsLeft = 0;
            } else {
                step = (target->targetType != 0) ? 2 : 1;
                game->targetsLeft -= step;
            }
            gfxResourceSetTimer(game->counterTextId, 3.1415927f);
            actorScriptStart(gCurrentActor, (target->targetType != 0) ? 0x212 : 0x210);
            gCurrentActor->state = SHOOT_TARGET_HIT;
            gCurrentActor->subState = 0;
        } else if (gCurrentActor->subState != 0) {
            bonusDespawnTarget(target, game);
        }
        break;
    case SHOOT_TARGET_HIT:
        if (gCurrentActor->subState != 0) {
            bonusDespawnTarget(target, game);
        }
        break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void bonusTurtleTroubleSpawnSnakes(TurtleTroubleGameState *game) {
    s32 i;
    TurtleTroubleSnake *snake;
    Actor *snakeActor;
    TargetVec3f *pos;

    for (i = 1; i != 7; i++) {
        if (actorSpawn(0x12C, 0x15) != 0) {
            snake = gSpawnedActor->customState;
            snake->game = gCurrentActor;
            snake->slowDelayStart = (((randomNonNegative() >> 0xF) % 0x7FFF) % (game->slowDelayMax - game->slowDelayMin + 1)) + game->slowDelayMin;
            pos = *gMinecartTrackPoints + i;
            actorScriptStart(gSpawnedActor, 0x1F5);
            gSpawnedActor->x = pos->x;
            gSpawnedActor->y = pos->y;
            gSpawnedActor->z = pos->z;
            gSpawnedActor->flags |= 0x1000;
            gSpawnedActor->yaw = 0x800;
            game->snakes[i - 1] = gSpawnedActor;
            snakeActor = gSpawnedActor;
            if (actorSpawn(0x12D, 0x16) != 0) {
                TurtleTroubleTurtle *turtle = gSpawnedActor->customState;
                turtle->snake = snakeActor;
                turtle->slot = i - 1;
                snake->turtle = gSpawnedActor;
                turtle->labelText = -1;
            }
        }
    }
}


void bonusTurtleTroubleSnakeUpdate(void) {
    TurtleTroubleSnake *snake = gCurrentActor->customState;
    BonusShooterState *shooter = snake->game->customState;
    TurtleTroubleGameState *game = ((BonusActorExt *)snake->game)->gameState;
    TurtleTroubleTurtle *turtle;
    s32 pad;
    s32 n;
    BoneRotation *rot;
    f32 invScale;
    s32 pad2;
    f32 fx;
    f32 fy;
    f32 zOffset;
    s32 i;
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->collisionMode = 0x24;
        snake->spinSpeed = 275.0f;
        snake->spinTarget = 275.0f;
        snake->slowDelay = snake->slowDelayStart;
        gCurrentActor->sub4->boneRotations = heapAlloc(0x38);
        heapClearBlock(gCurrentActor->sub4->boneRotations);
    }
    turtle = snake->turtle->customState;
    if (gActorGlobalState.bossFightPhase == 4 && turtle->fallen == 0 && snake->slowDelay == -1) {
        snake->spinTarget = 275.0f;
        snake->slowDelay = snake->slowDelayStart;
        turtle->warned = 0;
    }
    if (shooter->phase > 0 && snake->game->state == TARGET_TURTLE_PLAYING) {
        if (turtle->fallen == 0) {
            if (snake->slowDelay >= 0) {
                snake->slowDelay--;
            }
            if (snake->slowDelay < 0) {
                snake->spinTarget -= game->spinDecay;
            }
        } else {
            snake->spinTarget += 40.0f;
            snake->game->state = TARGET_TURTLE_TURTLE_FELL;
        }
    }
    snake->spinSpeed = snake->spinSpeed + (snake->spinTarget - snake->spinSpeed) * 0.3;
    if (turtle->fallen != 0) {
        if (snake->fallBlend < 1.0f) {
            snake->fallBlend += 0.1f;
        } else if (snake->fallBlend > 1.0f) {
            snake->fallBlend = 1.0f;
        }
    } else if (snake->hitTimer != 0) {
        snake->hitTimer--;
        if (snake->hitTimer == 0) {
            actorScriptStart(gCurrentActor, 0x1F6);
        }
    }
    if (gCurrentActor->sub4->boneRotations != NULL) {
        n = 0;
        rot = gCurrentActor->sub4->boneRotations;
        invScale = 1.0f - ((snake->spinSpeed - 40.0f) / 235.0f);
        fx = mathSinF(snake->turtle->yaw) * (5000.0f * invScale + 150.0f);
        fy = mathCosF(snake->turtle->yaw) * (5000.0f * invScale + 150.0f);
        zOffset = snake->fallBlend * 128.0f + -128.0f;
        if (fx < 0.0f) {
            fx = 65535.0f + fx;
        }
        if (fy < 0.0f) {
            fy = 65535.0f + fy;
        }
        for (i = 4; i < 7; i++, n++) {
            rot[n].bone = i;
            rot[n].weight = zOffset;
            rot[n].rotX = fx;
            rot[n].rotY = 0;
            rot[n].rotZ = fy;
            if (fx > 32767.0f) {
                fx = fx + (65535.0f - fx) * 0.5;
            } else {
                fx = fx * 0.5;
            }
            if (fy > 32767.0f) {
                fy = fy + (65535.0f - fy) * 0.5;
            } else {
                fy = fy * 0.5;
            }
        }
        switch (gCurrentActor->subState) {
        case 0:
            snake->tiredBlend = snake->tiredBlend + (invScale - snake->tiredBlend) * 0.1;
            break;
        case 1:
        case 2:
            snake->tiredBlend = snake->tiredBlend + (0.0 - snake->tiredBlend) * 0.1;
            break;
        }
        rot[n].weight = snake->tiredBlend * -128.0f;
        rot[n].bone = 0xE;
        rot[n].rotX = 0x61A8;
        rot[n].rotY = 0;
        rot[n].rotZ = 0;
        n++;
        for (i = 0xC; i < 0xD; i++, n += 2) {
            rot[n].weight = snake->tiredBlend * -128.0f;
            rot[n].bone = i;
            rot[n].rotX = 0xD8F0;
            rot[n].rotY = 0;
            rot[n].rotZ = 0;
        }
        rot[n].weight = 0;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

s16 sTurtleWarnSfx[] = { 0x1B3, 0x1B4, 0x1B5 };

void bonusTurtleTroubleTurtleUpdate(void) {
    TurtleTroubleTurtle *turtle = gCurrentActor->customState;
    TurtleTroubleSnake *snake = turtle->snake->customState;
    f32 wobble;
    f64 bounceVolume;
    s16 idx;
    s32 volume;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->yaw = (randomNonNegative() >> 0xF) % 4096;
        gCurrentActor->accelY = -10.0f;
        gCurrentActor->contactFlags &= 0xFFFE;
        controllerAnimSetStateIfChanged(gCurrentActor, 0x688, 0.0f, 0.0f);
        scriptSetActorRampTarget(gCurrentActor, 1.0, 0.0f);
    }
    if (snake->slowDelay == -1 && turtle->fallen == 0) {
        if (snake->spinSpeed < 220.0f) {
            if (turtle->warned == 0) {
                volume = 0x7F;
                turtle->warned = 1;
                idx = turtle->slot % 3;
                if (turtle->slot / 3 != 0) {
                    idx = 2 - idx;
                    volume = 0x64;
                }
                idx = sTurtleWarnSfx[idx];
                sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, idx, 0xFF, volume, 0, 0, 0.0f, 0);
            }
            if (snake->spinSpeed < 40.0f) {
                turtle->fallen = 1;
                sfxPlayAtPositionPooled(gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0x1ED, 0xFF, 0x7F, 0, 0, 0.0f, 0);
                sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x76, 0xFF, 0x7F, 0x1E);
                gCurrentActor->moveYaw = gCurrentActor->yaw;
                gCurrentActor->speedXZ = 10.0f;
                actorScriptStart(turtle->snake, 0x1F7);
            }
        }
    }
    if (turtle->fallen == 0) {
        actorGetNodePos(turtle->snake, 1, &gCurrentActor->x, &gCurrentActor->y, &gCurrentActor->z);
    } else {
        if ((gCurrentActor->contactFlags & 1) && !(gCurrentActor->prevContactFlags & 1)) {
            gCurrentActor->speedY = turtle->fallSpeed * -0.8f;
            bounceVolume = -turtle->fallSpeed * 1.5;
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0xFF, (bounceVolume > 255.0) ? 255.0 : bounceVolume, 0x7F, 0xA);
        }
        gCurrentActor->speedY = gCurrentActor->speedY + gCurrentActor->accelY;
        turtle->fallSpeed = gCurrentActor->speedY;
        actorUpdatePrevContactFlags(gCurrentActor);
        actorApplyVelocity(gCurrentActor);
        actorUpdateFloorContactAndTilt(gCurrentActor, 0);
    }
    gCurrentActor->yaw += snake->spinSpeed;
    if (gCurrentActor->yaw >= 0x1000) {
        gCurrentActor->yaw -= 0x1000;
    }
    wobble = 30000.0f / snake->spinSpeed;
    gCurrentActor->pitch = mathSinF(gCurrentActor->yaw) * -wobble;
    gCurrentActor->roll = mathCosF(gCurrentActor->yaw) * wobble;
    wobble = wobble * 0.006666667f;
    wobble = (wobble < 1.0f) ? 1.0f : ((wobble > 2.5f) ? 2.5f : wobble);
    scriptSetActorRampTarget(gCurrentActor, wobble, 0.0f);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

typedef struct {
    s16 flashTimer;
    char pad2[2];
    f32 lightLevel;
    s8 slotOrder[6];
    s16 timeLimit;
    char pad10;
    u8 counterTextId;
    u8 rollTimer;
    char pad13;
    s16 shownCount;
    s16 targetsLeft;
} BonusLightFlashState;

s16 sLightFlashTargetModels[] = { 4, 1, 6, 9, 0xC, 0xD5 }; // bonusLightFlashSpawnTargets spawn ids (6)
s16 sLightFlashTargetScripts[] = { 0x336, 0x339, 0x342, 0x33F, 0x33C, -1 }; // light-flash target script per slot, started at spawn and on re-arm (slot 5: none)
s16 sLightFlashTargetHitScripts[] = { 0x338, 0x33B, 0x344, 0x341, 0x33E, -1 }; // light-flash target script per slot when shot (slot 5: none)
s16 sLightFlashDarkSfx[] = { 0x22C, 0x29B, 0xB9, 0xC2 };

void bonusLightFlashGameUpdate(void) {
    static s8 sFlashResetTime = 0x32;
    static s16 sDarkBeepTimer = 0;
    static s16 sDarkTicks = 0;
    BonusShooterState *bonusExt = gCurrentActor->customState;
    BonusLightFlashState *game = ((BonusActorExt *)gCurrentActor)->gameState;
    TargetVec3f *p;
    f32 y;
    f32 z;
    s32 pad;
    s32 i;
    s32 j;
    s32 r;

    if (!(gCurrentActor->flags & 0x10)) {
        bonusExt->ammoCount = 5;
        bonusExt->phase = -2;
        switch (gCurrentMap) {
        case MAP_KRAZY_KONG_KLAMOUR_1:
            game->targetsLeft = 0xA;
            sFlashResetTime = 0x30;
            break;
        case MAP_KRAZY_KONG_KLAMOUR_2:
            game->targetsLeft = 0xF;
            sFlashResetTime = 0x30;
            break;
        case MAP_KRAZY_KONG_KLAMOUR_3:
            game->targetsLeft = 5;
            sFlashResetTime = 0x1E;
            break;
        case MAP_KRAZY_KONG_KLAMOUR_4:
            game->targetsLeft = 0xA;
            sFlashResetTime = 0x1E;
            break;
        }
        game->shownCount = game->targetsLeft;
        game->timeLimit = 0x3C;
        game->rollTimer = 0;
        game->counterTextId = gfxResourceCreate(TEXT_FONT_LABEL, textTableGetString(0x1A, 2, 1), TEXT_ANIM_HUD_LABEL, 0.0f, 0.0f, 0.0f);
        gfxResourceSetTimer(game->counterTextId, 0.0f);
        game->flashTimer = 0x3C;
        game->lightLevel = 1.0f;
        playerStateQueueCallback(0x48, 0, 0);
        camSetTarget(gActivePlayerState->camActor, gCurrentActor, CAM_MODE_TARGET, 0x800, 0x1A, 0, 0x1F, 0x15, 0x10, 0, 0.05f);
        camStartPath(0, 0, 1);
        gCurrentActor->roll = 0x9A;
        gCurrentActor->flags |= 0x800000;
        gCurrentActor->tintR = 0xFF;
        gCurrentActor->tintG = 0xFF;
        gCurrentActor->tintB = 0xFF;
        i = 0;
        do {
            game->slotOrder[i] = i | 0x80;
        } while (++i < 6);
        bonusLightFlashSpawnTargets(gCurrentActor);
    }
    if (bonusExt->phase > 0) {
        if (gCurrentActor->state == FLASH_PANIC_PLAYING) {
            game->flashTimer -= 1;
        } else {
            game->flashTimer = 0x3C;
        }
        if (game->flashTimer > 0) {
            game->lightLevel = game->lightLevel + 0.2f;
        } else {
            game->lightLevel = game->lightLevel - 0.2f;
        }
        if (game->lightLevel > 1.0) {
            game->lightLevel = 1.0f;
        }
        if (game->lightLevel < 0.0) {
            game->lightLevel = 0.0f;
        }
        lightSetColor(game->lightLevel, game->lightLevel, game->lightLevel, 0);
        if (game->lightLevel == 0.0f) {
            if (--sDarkBeepTimer <= 0) {
                sfxPlayOnFreeSlot(0x1A1, 0x7FFF, 63.0f, 1.0f, 0x50, 0);
                sDarkBeepTimer = (randomLcgNext() & 3) + 2;
            }
            if (++sDarkTicks == 0xE) {
                sfxPlayOnFreeSlot(sLightFlashDarkSfx[randomLcgNext() & 3], 0x7FFF, 63.0f, 1.0f, 0x14, 0);
            }
        } else {
            if (randomFloat() < 0.5f) {
                sDarkTicks = 0;
            } else {
                sDarkTicks = -100;
            }
            sDarkBeepTimer = 1;
        }
        if (game->flashTimer < -0x1E) {
            game->flashTimer = sFlashResetTime;
            i = 0;
            do {
                game->slotOrder[i] = -1;
                i++;
            } while (i < 6);
            for (i = 0; i != 6; i++) {
                j = i;
                r = randomLcgNext() & 7;
                while (r >= 0) {
                    if (game->slotOrder[j] == -1) {
                        r -= 1;
                        if (r >= 0) {
                            j += 1;
                        }
                    } else {
                        j += 1;
                    }
                    if (j >= 6) {
                        j = 0;
                    }
                }
                game->slotOrder[j] = i | 0x80;
            }
        }
        bonusExt->aimSlot = 0;
        if (gCurrentActor->state == FLASH_PANIC_PLAYING && (gPlayerPadState[0].stickAbsX >= 0x1F || gPlayerPadState[0].stickAbsY >= 0x1F)) {
            if (gPlayerPadState[0].stickY > 0) {
                if (gPlayerPadState[0].stickX < -0x28) {
                    bonusExt->aimSlot = 1;
                } else if (gPlayerPadState[0].stickX >= 0x29) {
                    bonusExt->aimSlot = 3;
                } else {
                    bonusExt->aimSlot = 2;
                }
            } else if (gPlayerPadState[0].stickX < -0x28) {
                bonusExt->aimSlot = 4;
            } else if (gPlayerPadState[0].stickX >= 0x29) {
                bonusExt->aimSlot = 5;
            } else {
                bonusExt->aimSlot = 6;
            }
        }
        p = *gMinecartTrackPoints + bonusExt->aimSlot;
        y = p->y;
        z = p->z;
        if (bonusExt->aimSlot != 0) {
            y += 27.0f;
            z -= 8.0f;
        }
        switch (bonusAimAndFire(p->x, y, z)) {
        case BONUS_FIRE_PRESSED:
            break;
        case BONUS_FIRE_OUT_OF_AMMO:
            bonusExt->reloadTextAlpha = 0xFF;
            sfxPlayOnFreeSlot(0x3BC, 0x7FFF, 63.0f, 1.0f, 0, 0);
            break;
        }
        switch (gCurrentActor->state) {
        case FLASH_PANIC_PLAYING:
            if (game->shownCount == 0) {
                gCurrentActor->state = FLASH_PANIC_CLEARED;
            }
            if (gCurrentActor->parentActor->state == COUNTDOWN_EXPIRED) {
                gCurrentActor->state = FLASH_PANIC_TIME_UP;
            }
            break;
        case FLASH_PANIC_TIME_UP:
            bonusEndLose(0, 1);
            camStartPath(0, 1, 0x11);
            gCurrentActor->state = FLASH_PANIC_ENDED;
            break;
        case FLASH_PANIC_CLEARED:
            bonusEndWin(0, 0);
            camStartPath(0, 1, 0x11);
            gCurrentActor->state = FLASH_PANIC_ENDED;
            break;
        }
    } else {
        switch (bonusExt->phase) {
        case -2:
            if (gGameMode != GAME_MODE_CAM_PATH) {
                bonusExt->phase++;
                hudSpawnCountdownTimer(0xDC, 0x2A, game->timeLimit);
                resQueueAttachActor(gCurrentActor, 0, 9);
            }
            break;
        case -1:
            if (!(gCurrentActor->flags & 0x2000000)) {
                bonusExt->phase = 1;
                hudCountdownTimerStart(gCurrentActor->parentActor);
                bonusResetAmmo(bonusExt);
                sfxAllocateChannel(8, 1.0f);
            }
            break;
        }
    }
    renderCallbacksRegister(bonusRenderMiniGameHud, gCurrentActor, 3);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

typedef struct {
    s16 spawnTimer;
    char pad2;
    u8 counterTextId;
    s16 timeLimit;
    u8 rollTimer;
    char pad7;
    s16 shownCount;
    s16 fairiesLeft;
} PathPanicGameState;

typedef struct BugBashGameState {
    f32 centerX;
    f32 centerZ;
    f32 offsetX;
    f32 offsetZ;
    f32 velX;
    f32 velZ;
    s16 bobAngle;
    char pad1A[2];
    f32 lean;
    char pad20[2];
    s16 timeLimit;
    u8 unk24;
    u8 counterTextId;
    u8 rollTimer;
    char pad27;
    s16 shownCount;
    s16 fliesLeft;
    s8 spawnDelay;
    s8 respawnTimers[1];
} BugBashGameState;

Gfx *bonusRenderMiniGameHud(Gfx *gdl, Actor *actor) {
    BonusShooterState *bonusExt = actor->customState;
    BonusLightFlashState *lightFlash = ((BonusActorExt *)actor)->gameState;
    PathPanicGameState *pathPanic = ((BonusActorExt *)actor)->gameState;
    BugBashGameState *bugBash = actor->customState;

    if (actor->actorType != ACTOR_FLY_SWATTER && actor->state == FLASH_PANIC_PLAYING && bonusExt->showCrosshair != 0) {
        gdl = bonusRenderCrosshair(gdl, actor);
    }
    gSPDisplayList(gdl++, D_1000118);
    gDPPipeSync(gdl++);
    gDPSetPrimColor(gdl++, 0, 0, 200, 200, 200, 255);
    gDPSetCombineMode(gdl++, G_CC_MODULATEIDECALA_PRIM, G_CC_MODULATEIDECALA_PRIM);
    gDPSetRenderMode(gdl++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2);
    gSPMatrix(gdl++, D_2000180, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    switch (actor->actorType) {
    case ACTOR_BONUS_LIGHT_FLASH_GAME:
        if (actor->state != FLASH_PANIC_ENDED) {
            gdl = hudDrawRollingCounter(textDrawAnimated(gdl, lightFlash->counterTextId, TEXT_ANIM_HUD_LABEL, 30.0f, 36.0f, 0.0f, 1.5f), 0x26, 0x32, &lightFlash->shownCount, lightFlash->targetsLeft, &lightFlash->rollTimer);
        }
        break;
    case ACTOR_BONUS_PERIL_PATH_PANIC_GAME:
        if (actor->state != FLASH_PANIC_ENDED) {
            gdl = hudDrawRollingCounter(textDrawAnimated(gdl, pathPanic->counterTextId, TEXT_ANIM_HUD_LABEL, 30.0f, 36.0f, 0.0f, 1.5f), 0x26, 0x32, &pathPanic->shownCount, pathPanic->fairiesLeft, &pathPanic->rollTimer);
        }
        break;
    case ACTOR_FLY_SWATTER:
        switch (actor->state) {
        case BUG_SEARCH_ENDED:
            break;
        case BUG_SEARCH_PLAYING:
        case BUG_SEARCH_SWING:
        case BUG_SEARCH_SWING_STRIKE:
            gdl = hudDrawRollingCounter(textDrawAnimated(gdl, bugBash->counterTextId, TEXT_ANIM_HUD_LABEL, 30.0f, 36.0f, 0.0f, 1.5f), 0x26, 0x32, &bugBash->shownCount, bugBash->fliesLeft, &bugBash->rollTimer);
            break;
        }
        break;
    }
    return gdl;
}

void bonusLightFlashSpawnTargets(void *ownerActor) {
    Actor *owner = ownerActor;
    s32 i;
    BonusLightFlashState *game = ((BonusActorExt *)owner)->gameState;

    for (i = 1; i != 7; i++) {
        if (actorSpawn(0x147, sLightFlashTargetModels[i - 1]) != 0) {
            LightFlashTargetState *subExt = gSpawnedActor->customState;
            s16 *actorProp = ((BonusActorExt *)gSpawnedActor)->controllerState;
            TargetVec3f *pt;
            f32 scale;

            *actorProp = sLightFlashTargetModels[i - 1];
            subExt->game = owner;
            subExt->slot = i - 1;
            pt = *gMinecartTrackPoints + (game->slotOrder[subExt->slot] & 0x7F) + 1;
            gSpawnedActor->x = pt->x;
            gSpawnedActor->y = pt->y;
            gSpawnedActor->z = pt->z;
            gSpawnedActor->state = FLASH_TARGET_SHOWN;
            gSpawnedActor->flags |= 0x1000;
            gSpawnedActor->yaw = 0x800;
            if (i != 6) {
                playerKongHolsterGun(gSpawnedActor);
                actorScriptStart(gSpawnedActor, sLightFlashTargetScripts[i - 1]);
            }
            scale = (i != 6) ? 0.25f : 0.04f;
            gSpawnedActor->sub4->scaleX = scale;
            gSpawnedActor->sub4->scaleY = scale;
            gSpawnedActor->sub4->scaleZ = scale;
        }
    }
}

void bonusLightFlashTargetUpdate(void) {
    f32 scale;
    LightFlashTargetState *subExt;
    Actor *owner;
    BonusLightFlashState *game;
    f32 lightR;
    f32 lightG;
    f32 lightB;
    TargetVec3f *p;
    s8 isHit;
    s8 slotEntry;

    subExt = gCurrentActor->customState;
    owner = subExt->game;
    game = ((BonusActorExt *)owner)->gameState;
    if (!(gCurrentActor->flags & 0x10)) {
        if (subExt->slot != 5) {
            actorClearAllNodeFlags(gCurrentActor);
            actorAppendModelNode(gCurrentActor, 0.0f, 50.0f, 0.0f, 80.0f, -1);
        }
        gCurrentActor->collisionMode = 0x24;
    }
    p = *gMinecartTrackPoints + (game->slotOrder[subExt->slot] & 0x7F) + 1;
    gCurrentActor->x = p->x;
    gCurrentActor->y = p->y;
    gCurrentActor->z = p->z;
    lightGetColor(&lightR, &lightG, &lightB, 0);
    if (lightR < 0.1f) {
        gCurrentActor->collisionMode = 0;
    } else {
        gCurrentActor->collisionMode = 0x24;
    }
    isHit = 0;
    if (gActorGlobalState.damaged == 1 && game->flashTimer >= -9) {
        isHit = 1;
    }
    if (subExt->slot != 5) {
        slotEntry = game->slotOrder[subExt->slot];
        if (slotEntry & 0x80) {
            game->slotOrder[subExt->slot] = slotEntry & 0x7F;
            actorScriptStart(gCurrentActor, sLightFlashTargetScripts[subExt->slot]);
        } else if (lightR < 0.05f && gCurrentActor->sub4->scriptStart != NULL) {
            actorScriptStart(gCurrentActor, 0);
        }
        if (isHit != 0) {
            actorScriptStart(gCurrentActor, sLightFlashTargetHitScripts[subExt->slot]);
            sfxPlayOnFreeSlot(0x2A2, 0x7FFF, 63.0f, 1.0f, 0, 0);
            if (game->targetsLeft != 0) {
                game->targetsLeft += 1;
            }
        }
        actorKongChainUpdate();
    } else {
        gCurrentActor->flags |= 0x1000;
        gCurrentActor->yaw += 0x12C;
        if (game->flashTimer < -28) {
            gCurrentActor->state = FLASH_TARGET_SHOWN;
        }
        scale = gCurrentActor->sub4->scaleX;
        if (gCurrentActor->state == FLASH_TARGET_SHRINK) {
            scale = scale - 0.005;
            if (scale < 0.0) {
                scale = 0.0f;
            }
        } else {
            scale = 0.04f;
        }
        gCurrentActor->sub4->scaleX = scale;
        gCurrentActor->sub4->scaleY = scale;
        gCurrentActor->sub4->scaleZ = scale;
        if (isHit != 0) {
            sfxPlayOnFreeSlot(0x2A1, 0x7FFF, 63.0f, 1.0f, 0, 0);
            game->flashTimer = 0;
            game->targetsLeft -= 1;
            gCurrentActor->state = FLASH_TARGET_SHRINK;
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

// customState of the Peril Path Panic klaptraps (0x148) and fairies (0x149).
typedef struct {
    Actor *game;
    s8 caughtTimer; // fairy: 8 when a klaptrap snaps it, counts down (shrinks below 4, despawns at 0); klaptrap: spawn slot 1-6, never read
    char pad5;
    s16 snapTimer;
} PathPanicActorState;

s16 sPathPanicSnapDelay = 0;

void bonusPerilPathPanicGameUpdate(void) {
    static s8 sPathPanicFairyLane = 0;
    BonusShooterState *bonusExt = gCurrentActor->customState;
    PathPanicGameState *game = ((BonusActorExt *)gCurrentActor)->gameState;
    TargetVec3f *p;
    f32 y;
    f32 z;
    s32 n;
    s32 i;

    if (!(gCurrentActor->flags & 0x10)) {
        bonusExt->ammoCount = 5;
        bonusExt->phase = -2;
        sPathPanicFairyLane = 0;
        switch (gCurrentMap) {
        case MAP_PERIL_PATH_PANIC_1:
            game->fairiesLeft = 6;
            sPathPanicSnapDelay = 0x15;
            break;
        case MAP_PERIL_PATH_PANIC_2:
            game->fairiesLeft = 8;
            sPathPanicSnapDelay = 0x12;
            break;
        case MAP_PERIL_PATH_PANIC_3:
            game->fairiesLeft = 0xA;
            sPathPanicSnapDelay = 0xF;
            break;
        case MAP_PERIL_PATH_PANIC_4:
            game->fairiesLeft = 0xC;
            sPathPanicSnapDelay = 0xC;
            break;
        }
        game->timeLimit = 0x3C;
        game->rollTimer = 0;
        game->shownCount = game->fairiesLeft;
        game->counterTextId = gfxResourceCreate(TEXT_FONT_LABEL, textTableGetString(0x1A, 4, 1), TEXT_ANIM_HUD_LABEL, 0.0f, 0.0f, 0.0f);
        gfxResourceSetTimer(game->counterTextId, 0.0f);
        game->spawnTimer = 0x1E;
        playerStateQueueCallback(0x48, 0, 0);
        camSetTarget(gActivePlayerState->camActor, gCurrentActor, CAM_MODE_TARGET, 0x800, 0x1A, 0, 0x1F, 0x15, 0x10, 0, 0.05f);
        camStartPath(0, 0, 1);
        gCurrentActor->roll = 0x9A;
        for (i = 1; i != 7; i++) {
            if (actorSpawn(0x148, 0x21) != 0) {
                PathPanicActorState *u = gSpawnedActor->customState;

                u->game = gCurrentActor;
                u->caughtTimer = i;
                p = *gMinecartTrackPoints + i;
                gSpawnedActor->x = p->x;
                gSpawnedActor->y = p->y;
                gSpawnedActor->z = p->z + 45.0;
                gSpawnedActor->state = 0;
                gSpawnedActor->yaw = 0x800;
                gSpawnedActor->sub4->scaleX = 0.45f;
                gSpawnedActor->sub4->scaleY = 0.45f;
                gSpawnedActor->sub4->scaleZ = 0.45f;
            }
        }
    }
    if (bonusExt->phase > 0) {
        if (game->spawnTimer > 0) {
            game->spawnTimer--;
        } else {
            if (actorSpawn(0x149, 0x3D) != 0) {
                PathPanicActorState *u = gSpawnedActor->customState;

                n = sPathPanicFairyLane;
                u->game = gCurrentActor;
                p = *gMinecartTrackPoints + (n + n + n) + 1; // ORIG: the target computes n + n + n (addu t6,v1,v1 / addu t7,t6,v1 at 0x401c-0x4020) before the *12 sll/subu/sll chain (Q0337, like osTvType + osTvType in Q0656/Q0708)
                gSpawnedActor->x = p->x + 50.0;
                gSpawnedActor->y = p->y + 12.0;
                gSpawnedActor->z = p->z - 5.0;
                gSpawnedActor->yaw = -0x400;
                gSpawnedActor->sub4->scaleX = 0.08f;
                gSpawnedActor->sub4->scaleY = 0.08f;
                gSpawnedActor->sub4->scaleZ = 0.08f;
            }
            n = sPathPanicFairyLane;
            game->spawnTimer = 0x5A;
            sPathPanicFairyLane = 1 - n;
        }
        bonusExt->aimSlot = 0;
        if (gCurrentActor->state == FLASH_PANIC_PLAYING && (gPlayerPadState[0].stickAbsX >= 0x1F || gPlayerPadState[0].stickAbsY >= 0x1F)) {
            if (gPlayerPadState[0].stickY > 0) {
                if (gPlayerPadState[0].stickX < -0x28) {
                    bonusExt->aimSlot = 1;
                } else if (gPlayerPadState[0].stickX >= 0x29) {
                    bonusExt->aimSlot = 3;
                } else {
                    bonusExt->aimSlot = 2;
                }
            } else if (gPlayerPadState[0].stickX < -0x28) {
                bonusExt->aimSlot = 4;
            } else if (gPlayerPadState[0].stickX >= 0x29) {
                bonusExt->aimSlot = 5;
            } else {
                bonusExt->aimSlot = 6;
            }
        }
        p = *gMinecartTrackPoints + bonusExt->aimSlot;
        y = p->y;
        z = p->z;
        if (bonusExt->aimSlot != 0) {
            y += 27.0f;
            z -= 8.0f;
        }
        switch (bonusAimAndFire(p->x, y, z)) {
        case BONUS_FIRE_PRESSED:
            break;
        case BONUS_FIRE_OUT_OF_AMMO:
            bonusExt->reloadTextAlpha = 0xFF;
            sfxPlayOnFreeSlot(0x3BC, 0x7FFF, 63.0f, 1.0f, 0, 0);
            break;
        }
        switch (gCurrentActor->state) {
        case FLASH_PANIC_PLAYING:
            if (game->shownCount == 0) {
                gCurrentActor->state = FLASH_PANIC_CLEARED;
            }
            if (gCurrentActor->parentActor->state == COUNTDOWN_EXPIRED) {
                gCurrentActor->state = FLASH_PANIC_TIME_UP;
            }
            break;
        case FLASH_PANIC_TIME_UP:
            bonusEndLose(0, 1);
            camStartPath(0, 1, 0x11);
            gCurrentActor->state = FLASH_PANIC_ENDED;
            break;
        case FLASH_PANIC_CLEARED:
            bonusEndWin(0, 0);
            camStartPath(0, 1, 0x11);
            gCurrentActor->state = FLASH_PANIC_ENDED;
            break;
        }
    } else {
        switch (bonusExt->phase) {
        case -2:
            if (gGameMode != GAME_MODE_CAM_PATH) {
                bonusExt->phase++;
                hudSpawnCountdownTimer(0xDC, 0x2A, game->timeLimit);
                resQueueAttachActor(gCurrentActor, 0, 0xB);
            }
            break;
        case -1:
            if (!(gCurrentActor->flags & 0x2000000)) {
                bonusExt->phase = 1;
                hudCountdownTimerStart(gCurrentActor->parentActor);
                bonusResetAmmo(bonusExt);
                sfxAllocateChannel(8, 1.0f);
            }
            break;
        }
    }
    renderCallbacksRegister(bonusRenderMiniGameHud, gCurrentActor, 3);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

// Defined after bonusPerilPathPanicGameUpdate: its static sPathPanicFairyLane sits at .data+0x44, between these and sPathPanicSnapDelay.
s32 D_8002D908 = 0;
f32 sSearchlightTargetSpeed = 0.0f;

void bonusPerilPathPanicKlaptrapUpdate(void) {
    PathPanicActorState *actorExt;
    Actor *targetActor;
    f32 dx;
    f32 dy;
    s32 animScript;
    AnimSlot *animSub;
    ActorSub4 *modelData;
    PathPanicActorState *targetExt;
    s32 i;

    actorExt = gCurrentActor->customState;
    modelData = gCurrentActor->sub4;
    animSub = modelData->model;
    if (!(gCurrentActor->flags & 0x10)) {
        actorScriptStart(gCurrentActor, 0x239);
        gCurrentActor->collisionMode = 0x24;
        modelData = gCurrentActor->sub4; // ORIG: the target reloads sub4 only on this path (lw t2,0(s4) / lw v0,4(t2) at 0x4484-0x4488); without it the lhu animId reuses the first v0 and the block shrinks by 16 bytes
    }
    animScript = modelData->animId;
    if (animScript == 0x239) {
        for (i = 0; i < gActiveActorCount; i++) {
            targetActor = gActiveActors[i].actor;
            if (targetActor->actorType == 0x149) {
                dx = targetActor->x - gCurrentActor->x;
                dy = targetActor->y - gCurrentActor->y;
                if (dx < 5.0 && dx > -5.0 && dy < 20.0f && dy > -20.0) {
                    targetExt = targetActor->customState;
                    targetExt->caughtTimer = 8;
                    actorScriptStart(gCurrentActor, 0x23B);
                }
            }
        }
    }
    if ((animScript == 0x239 || animScript == 0x23B || (animScript == 0x238 && animSub != NULL && animSub->frame > 48.0f)) && gActorGlobalState.damaged == 1) {
        actorScriptStart(gCurrentActor, 0x23C);
        actorExt->snapTimer = ((randomLcgNext() & 7) + 6) * sPathPanicSnapDelay;
    }
    if (animScript == 0x23A) {
        actorExt->snapTimer -= 1;
        if (actorExt->snapTimer == 0) {
            actorScriptStart(gCurrentActor, 0x238);
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void bonusPerilPathPanicFairyUpdate(void) {
    s32 pad;
    PathPanicActorState *subExt;
    Actor *owner;
    PathPanicGameState *ownerExt;
    TargetVec3f *p;

    subExt = gCurrentActor->customState;
    owner = subExt->game;
    ownerExt = ((BonusActorExt *)owner)->gameState;
    if (!(gCurrentActor->flags & 0x10)) {
        actorScriptStart(gCurrentActor, 0x2B5);
    }
    if (subExt->caughtTimer == 0 || subExt->caughtTimer >= 5) {
        gCurrentActor->x = gCurrentActor->x - 1.5;
    }
    p = *gMinecartTrackPoints + 3;
    if (gCurrentActor->x < p->x - 50.0) {
        if (ownerExt->fairiesLeft > 0) {
            ownerExt->fairiesLeft -= 1;
        }
        actorDespawn(gCurrentActor);
    }
    if (subExt->caughtTimer != 0) {
        subExt->caughtTimer -= 1;
        if (subExt->caughtTimer < 4) {
            if (subExt->caughtTimer == 3) {
                sfxPlayOnFreeSlot(0x2D2, 0x7FFF, 63.0f, 7.12f, 0, 1);
            }
            gCurrentActor->sub4->scaleX *= 0.8f;
            gCurrentActor->sub4->scaleY *= 0.8f;
            gCurrentActor->sub4->scaleZ *= 0.8f;
        }
        if (subExt->caughtTimer == 0) {
            actorDespawn(gCurrentActor);
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

extern Actor *gPrimaryPlayerActor;
extern PlayerStruct *gPlayerSlots;
extern OSContPad *gCurrentContPad;
typedef struct {
    Actor *game;
    f32 goalX;
    f32 goalZ;
    s16 fleeTimer;
    s16 retargetTimer;
} BugBashActorState;

void bonusBigBugBashGameUpdate(void) {
    s32 pad0[4];
    f32 fx;
    f32 fz;
    f32 diffDelta;
    AnimSlot *animData = gCurrentActor->sub4->model;
    BugBashGameState *game = gCurrentActor->customState;
    s32 i;
    s32 padz[2];
    BugBashActorState *swatter;
    s16 spawnAngle;

    if (!(gCurrentActor->flags & 0x10)) {
        gPrimaryPlayerActor->state = PLAYER_STATE_PARKED;
        gPrimaryPlayerActor->subState = 0;
        game->centerX = gCurrentActor->x + 10.0;
        game->centerZ = gCurrentActor->z + 8.0;
        gCurrentActor->y = gCurrentActor->y + 50.0;
        switch (gCurrentMap) {
        case MAP_BIG_BUG_BASH_1:
            game->fliesLeft = 4;
            break;
        case MAP_BIG_BUG_BASH_2:
            game->fliesLeft = 6;
            break;
        case MAP_BIG_BUG_BASH_3:
            game->fliesLeft = 8;
            break;
        case MAP_BIG_BUG_BASH_4:
            game->fliesLeft = 0xA;
            break;
        }
        game->rollTimer = 0;
        game->timeLimit = 0x3C;
        game->shownCount = game->fliesLeft;
        fx = 0.0;
        game->counterTextId = gfxResourceCreate(TEXT_FONT_LABEL, textTableGetString(0x1A, 2, 1), TEXT_ANIM_HUD_LABEL, fx, fx, fx);
        gfxResourceSetTimer(game->counterTextId, fx);
        lightSetColor(1.0f, 1.0f, 1.0f, -1);
        gCurrentActor->roll = 0;
        gCurrentActor->yaw = 0x800;
        controllerAnimSetStateIfChanged(gCurrentActor, 0x5FB, 0.0f, 0.0f);
        gCurrentActor->sub4->scaleX = 0.2f;
        gCurrentActor->sub4->scaleY = 0.2f;
        gCurrentActor->sub4->scaleZ = 0.2f;
        camStartPath(0, 0, 1);
        gCurrentActor->state = BUG_SEARCH_SPAWN_TIMER;
        game->lean = 0.0f;
        game->velX = 0.0f;
        game->velZ = 0.0f;
        game->offsetX = 0.0f;
        game->offsetZ = 0.0f;
        actorSpawn(0x14C, 0x55);
        swatter = gSpawnedActor->customState;
        swatter->game = gCurrentActor;
        game->spawnDelay = 0x3C;
        i = 0;
        do {
            game->respawnTimers[i] = 1;
            i++;
        } while (i != 1);
    }
    for (i = 0; i < 1; i++) {
        if (game->respawnTimers[i] > 0) {
            game->respawnTimers[i] -= 1;
            if (game->respawnTimers[i] == 0 && actorSpawn(0x14A, 0x53) != 0) {
                BugBashActorState *fly = gSpawnedActor->customState;

                fly->game = gCurrentActor;
                fly->goalX = gSpawnedActor->x;
                fly->goalZ = gSpawnedActor->z;
                fly->retargetTimer = 2;
                spawnAngle = mathAngleBetweenPoints2D(game->centerX, game->centerZ, gCurrentActor->x, gCurrentActor->z) + 0x800;
                fly->goalX = mathSinF(spawnAngle) * 70.0 + game->centerX;
                fly->goalZ = mathCosF(spawnAngle) * 70.0 + game->centerZ;
                if (game->spawnDelay == 0) {
                    gSpawnedActor->x = fly->goalX;
                    gSpawnedActor->y = gCurrentActor->y - 30.0;
                    gSpawnedActor->z = fly->goalZ;
                } else {
                    gSpawnedActor->x = game->centerX - 30.0;
                    gSpawnedActor->z = game->centerX;
                    gSpawnedActor->y = gCurrentActor->y - 30.0;
                }
            }
        }
    }
    if (game->spawnDelay != 0) {
        game->spawnDelay -= 1;
    }
    game->bobAngle += 0x19;
    if (gCurrentActor->state < 2) {
        f32 cosYaw;
        f32 stickY;

        fz = mathSinF(gPlayerSlots[gCurrentPlayerIndex].camYawInt);
        cosYaw = mathCosF(gPlayerSlots[gCurrentPlayerIndex].camYawInt);
        fx = gCurrentContPad->stick_x * 0.04f;
        stickY = gCurrentContPad->stick_y * 0.04f;

        diffDelta = (fx * cosYaw - stickY * fz) - game->velX;
        game->velX += diffDelta * 0.125f;
        game->velZ += ((fx * fz + stickY * cosYaw) - game->velZ) * 0.25f;
        game->offsetX += game->velX;
        game->offsetZ -= game->velZ;
    }
    switch (gCurrentActor->state) {
    case BUG_SEARCH_PLAYING: {
        f32 prev = game->lean;

        game->lean += (-diffDelta * 4.0f - game->lean) * 0.125f;
        if (game->lean < 0.0f) {
            if (game->lean < -8.0f) {
                game->lean = -8.0f;
            }
            if (prev >= 0.0f) {
                controllerAnimSetStateIfChanged(gCurrentActor, 0x5FC, 0.0f, 0.0f);
            }
            if (animData != NULL) {
                controllerApplyMotionWindow(gCurrentActor, animData, -game->lean);
            }
        } else {
            if (game->lean > 8.0f) {
                game->lean = 8.0f;
            }
            if (prev < 0.0f) {
                controllerAnimSetStateIfChanged(gCurrentActor, 0x5FB, 0.0f, 0.0f);
            }
            if (animData != NULL) {
                controllerApplyMotionWindow(gCurrentActor, animData, game->lean);
            }
        }
        if (game->shownCount == 0) {
            gCurrentActor->state = BUG_SEARCH_CLEARED;
        }
        if (gCurrentActor->parentActor->state == COUNTDOWN_EXPIRED) {
            gCurrentActor->state = BUG_SEARCH_TIME_UP;
        }
        if (gCurrentActor->state == BUG_SEARCH_PLAYING && (*gPlayerSlots[gCurrentPlayerIndex].pressedButtonsPtr & 0xE000)) {
            sfxPlayOnFreeSlot(0x25, 0x7FFF, 63.0f, 0.51f, 0, 0);
            controllerAnimSetStateIfChanged(gCurrentActor, 0x5FD, 0.0f, 1.0f);
            gCurrentActor->state = BUG_SEARCH_SWING;
        }
        break;
    }
    case BUG_SEARCH_SWING:
    case BUG_SEARCH_SWING_STRIKE:
        if (animData->frame > 10.0f && animData->frame < 14.0f) {
            gCurrentActor->state = BUG_SEARCH_SWING_STRIKE;
        } else {
            gCurrentActor->state = BUG_SEARCH_SWING;
        }
        if (animData->speed == 0.0f) {
            controllerAnimSetStateIfChanged(gCurrentActor, 0x5FC, 0.0f, 1.0f);
            gCurrentActor->state = BUG_SEARCH_PLAYING;
            game->lean = 0.0f;
        }
        break;
    case BUG_SEARCH_SPAWN_TIMER:
        if (gGameMode != GAME_MODE_CAM_PATH) {
            gCurrentActor->state = BUG_SEARCH_START_TIMER;
            hudSpawnCountdownTimer(0xDC, 0x2A, game->timeLimit);
            resQueueAttachActor(gCurrentActor, 0, 0xA);
        }
        break;
    case BUG_SEARCH_START_TIMER:
        if (!(gCurrentActor->flags & 0x2000000)) {
            gCurrentActor->state = BUG_SEARCH_PLAYING;
            hudCountdownTimerStart(gCurrentActor->parentActor);
            sfxAllocateChannel(8, 1.0f);
        }
        break;
    case BUG_SEARCH_CLEARED:
    case BUG_SEARCH_TIME_UP:
        if (gCurrentActor->state == BUG_SEARCH_TIME_UP) {
            bonusEndLose(0, 1);
        } else {
            bonusEndWin(0, 0);
        }
        camStartPath(0, 1, 0x11);
        gCurrentActor->state = BUG_SEARCH_ENDED;
        break;
    }
    fx = game->offsetX * 0.85;
    fz = game->offsetZ - 40.0;
    diffDelta = sqrtf(fx * fx + fz * fz);

    if (diffDelta > 80.0f) {
        diffDelta = 80.0f / diffDelta;
        game->offsetX = (fx * diffDelta) / 0.85;
        game->offsetZ = (fz * diffDelta) + 40.0;
    }
    gCurrentActor->x = mathSinF(game->bobAngle) * 5.0 + (game->centerX + game->offsetX * 0.8);
    gCurrentActor->z = 2.0 * mathCosF(game->bobAngle * 2) + (game->centerZ + game->offsetZ * 0.9);
    gPrimaryPlayerActor->x = game->centerX + game->offsetX * 0.5f;
    gPrimaryPlayerActor->y = gCurrentActor->y;
    gPrimaryPlayerActor->z = game->centerZ + game->offsetZ * 0.5f;
    renderCallbacksRegister(bonusRenderMiniGameHud, gCurrentActor, 3);
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void bonusBigBugBashFlyUpdate(void) {
    BugBashActorState *flyExt = gCurrentActor->customState;
    Actor *targetActor = flyExt->game;
    BugBashGameState *targetExt = targetActor->customState;
    f32 flySpeed;
    f32 wanderRadius;
    f32 dx;

    if (!(gCurrentActor->flags & 0x10)) {
        actorScriptStart(gCurrentActor, 0x32F);
        gCurrentActor->sub4->scaleX = 0.06f;
        gCurrentActor->sub4->scaleY = 0.06f;
        gCurrentActor->sub4->scaleZ = 0.06f;
        sfxPlayActorSound(gCurrentActor, 0x10E, 0x3C, 1, 0, 0xFF, 1.0f, 0);
    }
    if (gCurrentActor->state == BUG_FLY_FLYING) {
        if (targetExt->spawnDelay == 0) {
            if (flyExt->fleeTimer > 0) {
                if (flyExt->fleeTimer == 0x28) {
                    sfxPlayFromActorDirect(gCurrentActor, 0x801, 0xFF, 3.0f, 2, 0);
                }
                flyExt->fleeTimer--;
                flySpeed = 5.0f;
            } else {
                flySpeed = 3.0f;
            }
            gCurrentActor->yaw -= mathAngleSignedDistance(mathAngleBetweenPoints2D(gCurrentActor->x, gCurrentActor->z, flyExt->goalX, flyExt->goalZ) + 0x800, gCurrentActor->yaw) >> 3;
            gCurrentActor->x += mathSinF(gCurrentActor->yaw) * flySpeed;
            gCurrentActor->z += mathCosF(gCurrentActor->yaw) * flySpeed;
            flyExt->retargetTimer--;
            if (flyExt->retargetTimer <= 0) {
                s16 angle;

                if (flyExt->fleeTimer > 0) {
                    flyExt->retargetTimer = (randomLcgNext() & 7) + 0xA;
                } else {
                    flyExt->retargetTimer = (randomLcgNext() & 0x3F) + 0xF;
                }
                angle = mathAngleBetweenPoints2D(targetExt->centerX, targetExt->centerZ, flyExt->goalX, flyExt->goalZ);
                angle += ((randomLcgNext() & 7) << 8) + 0x400;
                wanderRadius = randomFloat() * 70.0;
                flyExt->goalX = mathSinF(angle) * wanderRadius + targetExt->centerX;
                flyExt->goalZ = mathCosF(angle) * wanderRadius + targetExt->centerZ;
            }
        } else {
            if (targetExt->spawnDelay == 0x28) {
                sfxPlayFromActorDirect(gCurrentActor, 0x801, 0xFF, 3.0f, 2, 0);
            }
            gCurrentActor->y = mathSinF(targetExt->bobAngle) * 5.0 + (targetActor->y - 30.0);
        }
    } else {
        gCurrentActor->alpha -= 4;
        if (gCurrentActor->alpha < 5) {
            gCurrentActor->alpha = 0;
            actorDespawn(gCurrentActor);
        }
    }
    if (targetActor->state == BUG_SEARCH_SWING_STRIKE) {
        f32 dz;
        dx = mathSinF(targetActor->yaw) * 65.0f + targetActor->x;
        dz = mathCosF(targetActor->yaw) * 65.0f + targetActor->z;
        dx -= gCurrentActor->x;
        dz -= gCurrentActor->z;
        if (gCurrentActor->state == BUG_FLY_FLYING) {
            if (dx < 12.0 && dx > -12.0 && dz < 12.0 && dz > -12.0) {
                s32 i;

                sfxStopSlotSound(gCurrentActor, 0);
                actorScriptStart(gCurrentActor, 0x331);
                if (targetExt->fliesLeft != 0) {
                    targetExt->fliesLeft--;
                }
                for (i = 0; i < 1; i++) {
                    if (targetExt->respawnTimers[i] == 0) {
                        targetExt->respawnTimers[i] = 0x1E;
                        i = 1;
                    }
                }
                gCurrentActor->state = BUG_FLY_SWATTED;
                sfxPlayFromActorDirect(gCurrentActor, 0x16, 0xFF, 1.0f, 0x14, 0);
                gCurrentActor->alpha = 0xFF;
                gCurrentActor->flags &= ~0x8000;
            } else if (dx * dx + dz * dz < 900.0f) {
                flyExt->fleeTimer = 0x3C;
                flyExt->retargetTimer = 1;
            }
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

void bonusBigBugBashSwatterShadowUpdate(void) {
    BugBashActorState *link = gCurrentActor->customState;
    Actor *targetActor = link->game;
    AnimSlot *selfAnim = gCurrentActor->sub4->model;
    AnimSlot *targetAnim = targetActor->sub4->model;
    s16 animId;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->roll = 0;
        gCurrentActor->yaw = 0x800;
        controllerAnimSetStateIfChanged(gCurrentActor, 0x5FB, 0, 0);
        gCurrentActor->sub4->scaleX = 0.2f;
        gCurrentActor->sub4->scaleY = 0.2f;
        gCurrentActor->sub4->scaleZ = 0.2f;
    }
    gCurrentActor->x = targetActor->x;
    gCurrentActor->y = targetActor->y - 35.0;
    gCurrentActor->z = targetActor->z;
    if (selfAnim != NULL) {
        if (targetAnim != NULL) {
            animId = targetAnim->animId;
            if (animId == 0x5FD) {
                animId = 0x5FE;
            }
            if (animId != selfAnim->animId) {
                controllerAnimSetStateIfChanged(gCurrentActor, animId, 0, 0);
            }
            controllerApplyMotionWindow(gCurrentActor, selfAnim, targetAnim->frame);
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

typedef struct {
    f32 lightLevel;
    f32 centerX;
    f32 centerZ;
    f32 offsetX;
    f32 offsetZ;
    f32 velX;
    f32 velZ;
    s16 bobAngle;
    s16 fireCooldown;
    s16 timeLimit;
    u8 unk22;
    u8 counterTextId;
    u8 rollTimer;
    u8 pad25;
    s16 shownCount;
    s16 targetsLeft;
    s8 respawnTimers[1];
} SearchlightGameState;

typedef struct {
    Actor *game;
    s16 heading;
    char pad6[2];
    f32 radius;
    s16 retargetTimer;
} SearchlightTargetState;


void bonusSearchlightSeekGameUpdate(void) {
    f32 sinYaw;
    f32 cosYaw;
    f32 x;
    f32 y;
    f32 z;
    f32 velX;
    f32 stickY;
    SearchlightGameState *subExt = gCurrentActor->customState;
    SearchlightTargetState *spawnExt;
    s32 i;
    f32 dist;
    s16 spawnAngle;
    f32 velZ;
    f32 scale;
    if (!(gCurrentActor->flags & 0x10)) {
        gPrimaryPlayerActor->state = PLAYER_STATE_PARKED;
        gPrimaryPlayerActor->subState = 0;
        gPrimaryPlayerActor->collisionMode = 1;
        subExt->lightLevel = 1.0f;
        subExt->centerX = gCurrentActor->x;
        subExt->centerZ = gCurrentActor->z;
        switch (gCurrentMap) {
            case MAP_SEARCHLIGHT_SEEK_1:
                subExt->targetsLeft = 4;
                sSearchlightTargetSpeed = 1.0f;
                break;
            case MAP_SEARCHLIGHT_SEEK_2:
                subExt->targetsLeft = 6;
                sSearchlightTargetSpeed = 1.3f;
                break;
            case MAP_SEARCHLIGHT_SEEK_3:
                subExt->targetsLeft = 8;
                sSearchlightTargetSpeed = 1.6f;
                break;
            case MAP_SEARCHLIGHT_SEEK_4:
                subExt->targetsLeft = 0xA;
                sSearchlightTargetSpeed = 1.9f;
                break;
        }
        subExt->rollTimer = 0;
        subExt->shownCount = subExt->targetsLeft;
        subExt->timeLimit = 0x3C;
        subExt->counterTextId = gfxResourceCreate(TEXT_FONT_LABEL, textTableGetString(0x1A, 2, 1), TEXT_ANIM_HUD_LABEL, 0.0f, 0.0f, 0.0f);
        gfxResourceSetTimer(subExt->counterTextId, 0.0f);
        gCurrentActor->sub4->scaleX = 0.33f;
        gCurrentActor->sub4->scaleY = 0.33f;
        gCurrentActor->sub4->scaleZ = 0.33f;
        camSetTarget(gActivePlayerState->camActor, gCurrentActor, CAM_MODE_TARGET, 0x800, 0x1A, 0, 0x1F, 0x15, 0x10, 0, 0.05f);
        camStartPath(0, 0, 1);
        gCurrentActor->state = BUG_SEARCH_SPAWN_TIMER;
        subExt->velX = 0.0;
        subExt->velZ = 0.0;
        subExt->offsetX = 0.0;
        subExt->offsetZ = 0.0;
        subExt->lightLevel = 1.0;
        i = 0;
        do {
            subExt->respawnTimers[i] = 1;
            i++;
        } while (i != 1);
    }
    for (i = 0; i < 1; i++) {
        if (subExt->respawnTimers[i] > 0) {
            subExt->respawnTimers[i] -= 1;
            if (subExt->respawnTimers[i] == 0 && actorSpawn(0x14B, 0x21) != 0) {
                spawnExt = gSpawnedActor->customState;
                spawnExt->game = gCurrentActor;
                spawnExt->retargetTimer = 2; // ORIG: the target stores 2 (sh t8,12(s0) at 0x5bc0) before the random retarget value
                spawnExt->retargetTimer = (randomLcgNext() & 0x3F) + 0xF;
                spawnExt->heading = randomLcgNext() & 0xF;
                spawnExt->radius = randomFloat() * 40.0 + 15.0;
                spawnAngle = spawnExt->heading * 0xC8 - 0x578;
                gSpawnedActor->x = mathSinF(spawnAngle) * spawnExt->radius + subExt->centerX;
                gSpawnedActor->y = gCurrentActor->y;
                gSpawnedActor->z = mathCosF(spawnAngle) * spawnExt->radius + subExt->centerZ;
            }
        }
    }
    subExt->bobAngle += 0x19;
    if (gCurrentActor->state == BUG_SEARCH_PLAYING || gCurrentActor->state == BUG_SEARCH_SWING) {
        subExt->lightLevel = subExt->lightLevel - 0.03333333333333333;
        if (subExt->lightLevel < 0.0) {
            subExt->lightLevel = 0.0;
        }
    } else {
        subExt->lightLevel = subExt->lightLevel + 0.03333333333333333;
        if (subExt->lightLevel > 1.0) {
            subExt->lightLevel = 1.0;
        }
    }
    lightSetColor(subExt->lightLevel, subExt->lightLevel, subExt->lightLevel, -1);
    switch (gCurrentActor->state) {
        case BUG_SEARCH_PLAYING:
            sinYaw = mathSinF(gPlayerSlots[gCurrentPlayerIndex].camYawInt);
            cosYaw = mathCosF(gPlayerSlots[gCurrentPlayerIndex].camYawInt);
            velX = subExt->velX;
            velZ = subExt->velZ;
            z = gCurrentContPad->stick_x * 0.06f; // FAKE: z (the aim/clamp z home) also holds the scaled stick_x: its 5-block web scores 4.5 over the velX error var's 4.0 and takes $f2 (mul.s at 0x5e18); an honest stickX local scores 3.0 in bb43 and ranks below that var (Q1049, Q0739; pre-existing, tagged)
            stickY = gCurrentContPad->stick_y * 0.06f;
            velX = ((z * cosYaw) - (stickY * sinYaw)) - velX; // FAKE: velX (the velX pre-read) also holds the x velocity error ($f12, sub.s at 0x5e48): its counted pre-read def + use score 4.0 over the subExt->velX load ($f14, 3.0); a separate errX is copy-propagated into the update (error in a $f6 temp, load in $f12) and, after spawnAngle or block-scoped, keeps frame 0x88 and every home (Q1049, Q1666 census part 1 fails; pre-existing, tagged)
            subExt->velX = subExt->velX + velX * 0.155f;
            subExt->velZ = subExt->velZ + ((z * sinYaw + stickY * cosYaw) - velZ) * 0.25f;
            subExt->offsetX = subExt->offsetX + subExt->velX;
            subExt->offsetZ = subExt->offsetZ - subExt->velZ;
            if (subExt->shownCount == 0) {
                gCurrentActor->state = BUG_SEARCH_CLEARED;
            }
            if (gCurrentActor->parentActor->state == COUNTDOWN_EXPIRED) {
                gCurrentActor->state = BUG_SEARCH_TIME_UP;
            }
            if (subExt->fireCooldown > 0) {
                subExt->fireCooldown = subExt->fireCooldown - 1;
            }
            if (subExt->fireCooldown <= 0 && (*gPlayerSlots[gCurrentPlayerIndex].pressedButtonsPtr & 0xE000)) {
                sfxPlayOnFreeSlot(0x59, 0x7FFF, 63.0f, 1.0f, 0x1E, 0);
                x = mathSinF(gPlayerSlots->camYawInt) * 30.0f + gPlayerSlots->camX; // ORIG: the target stores the aim point into the clamp's x/y homes (swc1 $f6,124(sp) at 0x5f5c, swc1 $f10,120(sp) at 0x5f68); separate aim locals grow the frame
                y = gPlayerSlots->camY - 25.0f;
                z = mathCosF(gPlayerSlots->camYawInt) * 30.0f + gPlayerSlots->camZ; // FAKE: z also holds the aim point z ($f2, add.s at 0x5f90 -> mfc1 a2 at 0x5f94, never stored to z's home 116(sp)): this block keeps z one 5-block web, so the stick role (line 2004) and the clamp z keep $f2; a separate aimZ after spawnAngle or block-scoped keeps frame 0x88 and every home and only recolours them (Q1666 census fails; pre-existing, now tagged)
                projectileSetTargetCoords(x, y, z);
                projectileAimAndSpawn(0x23, 1, 0.8f, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 625.0f, gCurrentActor);
                subExt->fireCooldown = 0x1E;
            }
            break;
        case BUG_SEARCH_SPAWN_TIMER:
            if (gGameMode != GAME_MODE_CAM_PATH) {
                gCurrentActor->state = BUG_SEARCH_START_TIMER;
                hudSpawnCountdownTimer(0xDC, 0x2A, subExt->timeLimit);
                resQueueAttachActor(gCurrentActor, 0, 0xC);
            }
            break;
        case BUG_SEARCH_START_TIMER:
            if (!(gCurrentActor->flags & 0x02000000)) {
                gCurrentActor->state = BUG_SEARCH_PLAYING;
                hudCountdownTimerStart(gCurrentActor->parentActor);
                sfxAllocateChannel(8, 1.0f);
            }
            break;
        case BUG_SEARCH_CLEARED:
        case BUG_SEARCH_TIME_UP:
            if (gCurrentActor->state == BUG_SEARCH_TIME_UP) {
                bonusEndLose(0, 1);
            } else {
                bonusEndWin(0, 0);
            }
            camStartPath(0, 1, 0x11);
            gCurrentActor->state = BUG_SEARCH_ENDED;
            break;
    }
    x = subExt->offsetX; // ORIG: the target spills offsetX/offsetZ across sqrtf into the aim point's x/z homes (swc1 $f0,124(sp) at 0x60a8, swc1 $f2,116(sp) at 0x60ac); separate locals grow the frame
    z = subExt->offsetZ;
    dist = sqrtf(x * x + z * z);
    if (dist > 110.0f) {
        scale = 110.0f / dist;
        subExt->offsetX = x * scale;
        subExt->offsetZ = z * scale;
    }
    gCurrentActor->x = mathSinF(subExt->bobAngle) * 5.0 + (subExt->centerX + subExt->offsetX);
    gCurrentActor->z = mathCosF(subExt->bobAngle * 2) * 2.0 + (subExt->centerZ + subExt->offsetZ);
    gPrimaryPlayerActor->x = subExt->centerX + subExt->offsetX * 0.5f;
    gPrimaryPlayerActor->y = gCurrentActor->y;
    gPrimaryPlayerActor->z = subExt->centerZ + subExt->offsetZ * 0.5f;
    renderCallbacksRegister(bonusSearchlightSeekRenderHud, gCurrentActor, 3);
    lightAdd(gCurrentActor->x, gCurrentActor->y + 25.0, gCurrentActor->z, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 25.0f, LIGHT_SPOT, 0xFF, 0xFF, 0xFF);
}


void bonusSearchlightSeekTargetUpdate(void) {
    s32 pad[3];
    f32 speed;
    s32 pad2[3];
    f32 targetX, targetZ;
    s16 angle;
    s32 i;
    Actor *gameActor;
    SearchlightTargetState *target = gCurrentActor->customState;
    SearchlightGameState *game;

    gameActor = target->game;
    game = gameActor->customState;

    if (!(gCurrentActor->flags & 0x10)) {
        actorScriptStart(gCurrentActor, 0x232);
        gCurrentActor->collisionMode = 0x24;
        gCurrentActor->sub4->scaleX = 0.25f;
        gCurrentActor->sub4->scaleY = 0.25f;
        gCurrentActor->sub4->scaleZ = 0.25f;
    }
    if (gCurrentActor->state == SEEK_TARGET_ROAM) {
        speed = sSearchlightTargetSpeed;
        angle = target->heading * 0xC8 - 0x578;
        targetX = mathSinF(angle) * target->radius + game->centerX;
        targetZ = mathCosF(angle) * target->radius + game->centerZ;
        gCurrentActor->yaw -= mathAngleSignedDistance(mathAngleBetweenPoints2D(gCurrentActor->x, gCurrentActor->z, targetX, targetZ) + 0x800, gCurrentActor->yaw) >> 5;
        gCurrentActor->x += mathSinF(gCurrentActor->yaw) * speed;
        gCurrentActor->z += mathCosF(gCurrentActor->yaw) * speed;
        target->retargetTimer--;
        if (target->retargetTimer <= 0) {
            target->retargetTimer = (randomLcgNext() & 0x3F) + 0xF;
            target->heading += (randomLcgNext() & 0xF) + 3;
            target->radius = 40.0 * randomFloat() + 10.0;
        }
        if (gActorGlobalState.damaged == 1) {
            gCurrentActor->alpha = 0xFF;
            gCurrentActor->flags &= ~0x8000;
            actorScriptStart(gCurrentActor, 0x332);
            gCurrentActor->state = SEEK_TARGET_SHOT;
            sfxPlayOnFreeSlot(0x16, 0x7FFF, 63.0f, 1.0f, 0, 0);
            if (game->targetsLeft != 0) {
                game->targetsLeft--;
            }
            for (i = 0; i < 1; i++) {
                if (game->respawnTimers[i] == 0) {
                    game->respawnTimers[i] = 0x1E;
                    i = 1;
                }
            }
        }
    } else {
        gCurrentActor->alpha -= 4;
        if (gCurrentActor->alpha < 5) {
            gCurrentActor->alpha = 0;
            actorDespawn(gCurrentActor);
        }
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

Gfx *bonusSearchlightSeekRenderHud(Gfx *gdl, Actor *actor) {
    SearchlightGameState *subExt;
    f32 projX;
    f32 projY;
    s32 state;
    s16 screenX;
    s16 screenY;

    subExt = actor->customState;
    camProjectToScreen(actor->x, actor->y, actor->z, &projX, &projY, 0, 1.0f, gCurrentPlayerIndex);
    screenX = (f32)(projX * 4.0);
    screenY = (f32)(projY * 4.0);
    gDPPipeSync(gdl++);
    gDPSetCombineMode(gdl++, G_CC_DECALRGBA, G_CC_DECALRGBA);
    gDPSetRenderMode(gdl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gSPDisplayList(gdl++, D_1000118);
    gSPMatrix(gdl++, D_20000C0, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    state = actor->state;
    if (state == 0 || state == 1) {
        gdl = renderRotatedSprite(gdl, (gFrameCounter >> 1) % 12 + 0x83, 0, 2, 0x20, 0x10, screenX - 0x34, screenY - 0x34, 3.2f, 3.2f, 0xE1, 0.0f);
        gdl = renderRotatedSprite(gdl, (gFrameCounter >> 1) % 12 + 0x83, 0, 2, 0x20, 0x10, screenX + 0x34, screenY - 0x34, 3.2f, 3.2f, 0x13B, 0.0f);
        gdl = renderRotatedSprite(gdl, (gFrameCounter >> 1) % 12 + 0x83, 0, 2, 0x20, 0x10, screenX + 0x34, screenY + 0x34, 3.2f, 3.2f, 0x2D, 0.0f);
        gdl = renderRotatedSprite(gdl, (gFrameCounter >> 1) % 12 + 0x83, 0, 2, 0x20, 0x10, screenX - 0x34, screenY + 0x34, 3.2f, 3.2f, 0x87, 0.0f);
    }
    gSPMatrix(gdl++, D_2000180, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    switch (actor->state) {
    case BUG_SEARCH_ENDED:
        break;
    case BUG_SEARCH_PLAYING:
    case BUG_SEARCH_SWING:
        gdl = textDrawAnimated(gdl, subExt->counterTextId, TEXT_ANIM_HUD_LABEL, 30.0f, 36.0f, 0.0f, 1.5f);
        gdl = hudDrawRollingCounter(gdl, 0x26, 0x32, &subExt->shownCount, subExt->targetsLeft, &subExt->rollTimer);
        break;
    }
    return gdl;
}
