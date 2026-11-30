#include "common.h"
#include "actor.h"
#include "sched.h"
#include "proto/boot/3D20_sprintf.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/117190_menu_transition.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/13A7A0_n_sndplayer.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/36880_model_slot.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/450_main_loop.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/CC800_player_setup.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/EFDC0_player_state_enter.h"
#include "proto/global/F56F0_player_weapon.h"
#include "proto/global/F9450_grid_nodes.h"
#include "proto/global/FCCD0_slot_queue.h"
#include "proto/multiplayer/0_match.h"

// Match controller state (actor +0x174 of the controller actor).
typedef struct MpControllerState {
    u64 startTime;
    s32 timeLeft;
    s32 timeLimit;
    s32 blinkTimer;
    char pad14[4];
    Actor *spawnerActor;
    s16 spawnerDelay;
    char pad1E[2];
    ViewportLayout *viewports[4];
    Mtx *hudScaleMtx;
    u32 sfxLastTick;
    u8 sfxStep;
    char pad39[3];
    struct GfSndState *ambientSound;
    s16 volumeTarget;
    s16 volume;
    void *glyphFull;
    void *glyphHalf;
    u8 crownSpawnDelay;
    char pad4D[3];
    struct EffectNode *hudIcons[8];
    u8 hudIconsShown;
} MpControllerState;

extern u8 gSplitScreenMode;
extern s16 gScreenWidth;
extern s16 gScreenHeight;
extern u8 D_1000118[];
extern u8 D_20000C0[];

extern u8 gPlayerCount;
extern s8 gMpWinnerIndex;
typedef struct MpSpawnPoint {
    s16 x;
    s16 y;
    s16 z;
    s16 radius;
    s16 respawnTimer;
} MpSpawnPoint;

typedef struct MpMapEntry {
    s32 mapId;
    s32 count;
    MpSpawnPoint *items;
    s32 modelIds[5]; // -1 ends the list; mpResetMapModelStates reads at most 4
} MpMapEntry;

typedef struct MpHudIconTableEntry {
    void *asset;
    f32 scale;
    s32 param;
} MpHudIconTableEntry;

extern EffectGridAsset gEffectSpriteOrange;
extern EffectGridAsset gEffectSpriteCrate;

u8 mpSfxFlags = 0;
MpSpawnPoint D_80026F74[1] = { { 0x249, 0xEB, 0x244, 0x50, 0 } };
MpSpawnPoint D_80026F80[1] = { { 0x57E, 0x160, 0x579, 0xC8, 0 } };
MpSpawnPoint D_80026F8C[1] = { { 0x4B0, 0x25, 0x2BC, 0xAA, 0 } };
MpSpawnPoint D_80026F98[1] = { { 0x3E8, 0x50, 0x384, 0x5A, 0 } };
MpMapEntry mpMapSpawnTable[4] = {
    { 0x6B, 1, D_80026F74, { -1, -1, -1, -1, -1 } },
    { 0x6D, 1, D_80026F80, { 0x50, 0x51, 0x52, 0x53, -1 } },
    { 0xBE, 1, D_80026F8C, { 0x28, 0x46, 0x49, 0x52, 0x53 } },
    { 0xC0, 1, D_80026F98, { 0x26, 0x28, 0x27, 0x25, -1 } },
};
MpHudIconTableEntry mpHudIconTable[2] = {
    { &gEffectSpriteCrate, 0.3f, 12 },
    { &gEffectSpriteOrange, 0.5f, 0 },
};

extern s32 gCurrentMap;
extern Actor *gCurrentActor;
extern PlayerStruct *gPlayerSlots;

Gfx *mpDrawTimer(Gfx *glistp, Actor *controller) {
    MpControllerState *state;
    f32 posX;
    f32 posY;

    state = controller->customState;
    if (gSplitScreenMode == SPLIT_SCREEN_SHARED_VIEW) {
        posX = 278.0f;
        posY = 210.0f;
    } else {
        posX = gScreenWidth * 0.5;
        posY = gScreenHeight * 0.5;
    }
    glistp = gfxInit2DDisplayList(glistp);
    gSPDisplayList(glistp++, &D_1000118);
    gSPMatrix(glistp++, &D_20000C0, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gDPPipeSync(glistp++);
    if (gSplitScreenMode == SPLIT_SCREEN_SHARED_VIEW) {
        gDPSetCombineMode(glistp++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
        gDPSetPrimColor(glistp++, 0, 0, 0, 120, 255, 80);
        glistp = renderRotatedSprite(glistp, 0x60, 4, 0, 0x40, 0x40, posX * 4.0f, posY * 4.0f, 3.7f, 2.0f, 0xB4, 0.0f);
    }
    gDPSetCombineMode(glistp++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(glistp++, 0, 0, 255, 255, 255, 255);
    return renderTimerMinutesSecondsHUD(glistp, posX, posY, state->timeLeft);
}

s32 mpCalcKillScore(PlayerInventory *score, s32 playerIndex) {
    s32 netKills;
    s32 i;

    netKills = -score->kills[playerIndex];
    for (i = 0; i < 4; i++) {
        if (i != playerIndex) {
            netKills += score->kills[i];
        }
    }
    return netKills;
}

s32 mpGetPlayerScore(s32 playerIndex) {
    s32 score;

    score = 0;
    switch (gMpSettings.gameMode) {
    case MP_MODE_COIN_HOARD:
    case MP_MODE_TIMED_CROWN:
        score = slotQueueGetValue(SLOT_COINS, playerIndex);
        break;
    case MP_MODE_SURVIVAL:
    case MP_MODE_CROWN_LIMIT:
        score = slotQueueGetValue(SLOT_INSTRUMENT_ENERGY, playerIndex);
        break;
    case MP_MODE_TIMED_KILLS:
    case MP_MODE_KILL_LIMIT:
        score = mpCalcKillScore(&gPlayerInventoryTable[playerIndex], playerIndex);
        break;
    }
    return score;
}

void mpDetermineWinner(MpControllerState *controllerState) {
    s32 score;
    s32 highestScore;
    s32 i;
    s32 winnerIndex;

    gMpSettings.matchPhase = MP_PHASE_DECIDED;
    winnerIndex = 0;
    highestScore = -99999;
    for (i = 0; i < gPlayerCount; i++) {
        score = mpGetPlayerScore(i);
        if (highestScore < score) {
            highestScore = score;
            winnerIndex = i;
        } else if (score == highestScore) {
            winnerIndex = -1;
        }
    }
    gGlobalPauseFlags |= 0x40001;
    menuReturnToTitleWithMode3();
    gMpWinnerIndex = winnerIndex;
}

void mpUpdateMatchTimer(void) {
    MpControllerState *state;
    u64 elapsedUs;

    state = gCurrentActor->customState;
    elapsedUs = (osGetTime() - state->startTime) * 64 / 3000;
    if (!(gGlobalPauseFlags & 2)) {
        state->timeLeft = state->timeLimit - elapsedUs / 1000000;
    }
    if (state->timeLeft <= 0) {
        state->timeLeft = 0;
        mpDetermineWinner(state);
    }
    renderCallbacksRegister(mpDrawTimer, gCurrentActor, 7);
}

void mpCheckScoreLimit(void) {
    s32 score;
    s32 i;

    for (i = 0; i < gPlayerCount; i++) {
        score = mpGetPlayerScore(i);
        if (score >= gMpSettings.limit || score < -999) {
            mpDetermineWinner(gCurrentActor->customState);
            return;
        }
    }
}

void mpCheckLastPlayerStanding(void) {
    s32 i;
    s32 aliveCount;

    aliveCount = 0;
    for (i = 0; i < gPlayerCount; i++) {
        if (mpGetPlayerScore(i) != 0) {
            aliveCount++;
        }
    }
    if (aliveCount < 2) {
        mpDetermineWinner(gCurrentActor->customState);
    }
}

Gfx *mpDrawGlyph(Gfx *glistp, s16 *pX, s16 y, void *texture, s32 count) {
    gDPLoadTextureBlock(glistp++, texture, G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 8, 0, G_TX_WRAP, G_TX_CLAMP, 3, 3, G_TX_NOLOD, G_TX_NOLOD);
    gSPTextureRectangle(glistp++, (*pX) << 2, y << 2, (*pX + count * 8) << 2, (y + 8) << 2, G_TX_RENDERTILE, 0, 0, 1 << 10, 1 << 10);
    *pX += count * 8;
    return glistp;
}

Gfx *mpDrawScoreGlyphs(Gfx *glistp, MpControllerState *controllerState, f32 spacing) {
    s16 glyphX;
    s32 i;
    s32 count;
    s32 half;
    s32 rem;
    s16 y;
    s32 alpha;
    ViewportLayout *viewport;
    PlayerInventory *inventory;

    gDPPipeSync(glistp++);
    gSPDisplayList(glistp++, &D_1000118);
    gDPSetRenderMode(glistp++, G_RM_XLU_SURF, G_RM_NOOP2);
    gDPSetCombineMode(glistp++, G_CC_DECALRGBA, G_CC_DECALRGBA);
    gSPMatrix(glistp++, &D_20000C0, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gDPSetTextureFilter(glistp++, G_TF_POINT);
    gDPSetTexturePersp(glistp++, G_TP_NONE);
    for (i = 0; i < gPlayerCount; i++) {
        viewport = controllerState->viewports[i];
        alpha = 0xFF;
        if (gPlayerSlots[i].viewFadingOut != 0) {
            alpha = gPlayerSlots[i].actor->alpha;
            if (alpha >= 0x100) {
                alpha = 0xFF;
            } else {
                alpha = gPlayerSlots[i].actor->alpha & 0xFF;
            }
        }
        if (gPlayerSlots[i].active == 0 || alpha == 0) {
            continue;
        }
        gDPSetPrimColor(glistp++, 0, 0, 255, 255, 255, alpha);
        inventory = &gPlayerInventoryTable[i];
        if (gSplitScreenMode == SPLIT_SCREEN_PER_PLAYER_VIEW) {
            glyphX = viewport->right - 0x30;
        } else {
            glyphX = (i + 1) * spacing - 20.0;
        }
        y = viewport->top + 8;
        if (inventory->health < 0) {
            count = 0;
        } else {
            count = inventory->health;
        }
        half = count / 2;
        if (half != 0) {
            glistp = mpDrawGlyph(glistp, &glyphX, y, controllerState->glyphFull, half);
        }
        rem = count - half * 2;
        if (rem != 0) {
            glistp = mpDrawGlyph(glistp, &glyphX, y, controllerState->glyphHalf, rem);
        }
    }
    return glistp;
}


Gfx *mpDrawPlayerScores(Gfx *glistp, Actor *controller) {
    u8 scoreStr[32];
    f32 posY;
    f32 posXStep;
    s32 i;
    MpControllerState *state;
    ViewportLayout *viewport;

    state = controller->customState;
    viewport = state->viewports[0];
    posXStep = (f32) gScreenWidth / (gPlayerCount + 1);
    posY = viewport->top + 8;
    gDPSetScissor(glistp++, G_SC_NON_INTERLACE, 0, 0, gScreenWidth, gScreenHeight);
    glistp = mpDrawScoreGlyphs(glistp, state, posXStep);
    if (gMpSettings.gameMode != MP_MODE_TIMED_CROWN) {
        gDPSetPrimColor(glistp++, 0, 0, 255, 255, 255, 180);
        gSPDisplayList(glistp++, &D_1000118);
        gSPMatrix(glistp++, &D_20000C0, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
        gSPMatrix(glistp++, state->hudScaleMtx, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gDPPipeSync(glistp++);
        gDPSetCombineMode(glistp++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
        gDPSetPrimColor(glistp++, 0, 0, 255, 255, 255, 180);
        posY += 8.0f;
        for (i = 0; i < gPlayerCount; i++) {
            _sprintf(scoreStr, "%d", mpGetPlayerScore(i));
            glistp = textDrawStringVtx(glistp, TEXT_FONT_LABEL, ((i + 1) * posXStep - (f32) ((f32) textGetStringWidth(TEXT_FONT_LABEL, scoreStr) * 0.25)) * 8.0f, posY * 8.0f, scoreStr, 4);
        }
    }
    return glistp;
}


Gfx *mpDrawPlayerViewportHud(Gfx *glist, Actor *controller) {
    MpControllerState *state;
    Gfx *gfx;
    f32 fx;
    f32 fy;
    s16 textY;
    f32 fontHeight;
    Gfx *curGlist;
    u8 textBuf[32];
    s32 playerIndex;
    s32 alpha;
    f32 fontHeight2;
    s32 bonusValue;
    ViewportLayout *rect;

    state = controller->customState;
    fontHeight = textGetFontHeight(1);
    fontHeight2 = textGetFontHeight(1);
    curGlist = mpDrawScoreGlyphs(glist, state, 0.0f);
    gSPDisplayList(curGlist++, &D_1000118);
    gSPMatrix(curGlist++, &D_20000C0, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gSPMatrix(curGlist++, state->hudScaleMtx, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPPipeSync(curGlist++);
    gDPSetCombineMode(curGlist++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    for (playerIndex = 0; playerIndex < gPlayerCount; playerIndex++) {
        rect = state->viewports[playerIndex];
        if (gPlayerSlots[playerIndex].actor->state == PLAYER_STATE_MP_ELIMINATED) {
            fx = rect->left + (rect->right - rect->left) * 0.5;
            fy = rect->top + (rect->bottom - rect->top) * 0.5;
            alpha = (u8) gPlayerSlots[playerIndex].actor->alpha;
            gDPSetPrimColor(curGlist++, 0, 0, 255, 255, 255, 0xFF - alpha);
            _sprintf(textBuf, "BAD LUCK");
            fx = fx - textGetStringWidth(TEXT_FONT_LABEL, textBuf) * 0.25;
            fy = fy - fontHeight * 0.25;
            curGlist = textDrawStringVtx(curGlist, TEXT_FONT_LABEL, fx * 8.0f, fy * 8.0f, textBuf, 4);
        } else {
            alpha = 0xFF;
        }
        if (alpha == 0) {
            continue;
        }
        gfx = curGlist++;
        gfx->words.w0 = 0xFA000000; gfx->words.w1 = (alpha & 0xFF) | 0xFFFFFF00; // LAYOUT: same-line packet stores (as1 stores w1 first)
        if (state->hudIconsShown == 0) {
            fx = rect->left + 4.0f;
            fy = rect->bottom - (8.0f + fontHeight2) * 0.5f;
            fy = fy * 8.0f;
            bonusValue = slotQueueGetValue(SLOT_HOMING_AMMO, playerIndex);
            if (bonusValue != 0) {
                gfx = curGlist++; gfx->words.w0 = 0xFA000000; gfx->words.w1 = (alpha & 0xFF) | 0x641E0000; // LAYOUT: same-line packet stores steer as1 scheduling
                _sprintf(textBuf, "%d", bonusValue);
            } else {
                _sprintf(textBuf, "%d", slotQueueGetValue(SLOT_AMMO, playerIndex));
            }
            textY = fy;
            curGlist = textDrawStringVtx(curGlist, TEXT_FONT_LABEL, fx * 8.0f, textY, textBuf, 4);
            if (bonusValue != 0) {
                gDPSetColor(curGlist++, G_SETPRIMCOLOR, (alpha & 0xFF) | 0xFFFFFF00);
            }
            _sprintf(textBuf, "%d", slotQueueGetValue(SLOT_THROW_AMMO, playerIndex));
            fx = rect->right - (textGetStringWidth(TEXT_FONT_LABEL, textBuf) + 8) * 0.5f;
            curGlist = textDrawStringVtx(curGlist, TEXT_FONT_LABEL, fx * 8.0f, textY, textBuf, 4);
        }
        _sprintf(textBuf, "%d", mpGetPlayerScore(playerIndex));
        fx = rect->right - (textGetStringWidth(TEXT_FONT_LABEL, textBuf) * 0.5f + 50.0f);
        fy = rect->top + (8.0 + (8.0f - fontHeight2 * 0.5f) * 0.5);
        fy = fy * 8.0f;
        curGlist = textDrawStringVtx(curGlist, TEXT_FONT_LABEL, fx * 8.0f, fy, textBuf, 4);
    }
    return curGlist;
}


Gfx *mpDrawHud(Gfx *glistp, Actor *controller) {
    s32 matchOver = gMpSettings.matchPhase >= 2;
    s32 paused = gGlobalPauseFlags & 3;

    gDPPipeSync(glistp++);
    gDPSetScissor(glistp++, G_SC_NON_INTERLACE, 0, 0, gScreenWidth, gScreenHeight);
    if (!paused) {
        if (gMpSettings.matchType == 0) {
            if ((gMpSettings.matchPhase == MP_PHASE_PLAYING) || matchOver) {
                glistp = mpDrawPlayerScores(glistp, controller);
            }
        } else if ((gMpSettings.matchPhase == MP_PHASE_PLAYING) || matchOver) {
            glistp = mpDrawPlayerViewportHud(glistp, controller);
        }
    }
    return glistp;
}

MpMapEntry *mpFindCurrentMapEntry(void) {
    s32 i;
    MpMapEntry *ret = NULL;

    for (i = 0; (i < sizeof(mpMapSpawnTable) / sizeof(mpMapSpawnTable[0])) && (ret == NULL); i++) {
        if (gCurrentMap == mpMapSpawnTable[i].mapId) {
            ret = &mpMapSpawnTable[i];
        }
    }
    return ret;
}

s32 mpRandomSpawnDelay(void) {
    return (((randomNonNegative() >> 15) % 0x7FFF) % 211) + 0x5A;
}

extern EffectGridAsset gEffectSpriteDkCoin;

s32 mpUpdateScoreEffects(void) {
    s32 i;
    s32 ret = -1;
    s32 totalScore;
    PlayerInventory *score;
    PlayerState *playerState;
    s32 boneIndex;

    for (i = 0; i < gPlayerCount; i++) {
        playerState = gPlayerSlots[i].actor->customState;
        score = &gPlayerInventoryTable[i];
        if (slotQueueGetValue(SLOT_COINS, i) != 0) {
            totalScore = score->healthDelta + score->health;
            if (playerState->scoreEffect == 0) {
                switch (gPlayerCharacterId[i]) {
                case CHARACTER_DONKEY:
                case CHARACTER_TINY:
                    boneIndex = 0xF;
                    break;
                case CHARACTER_DIDDY:
                case CHARACTER_LANKY:
                case CHARACTER_CHUNKY:
                case CHARACTER_KRUSHA:
                    boneIndex = 0xD;
                    break;
                }
                effectSetDepth(1);
                effectSetDuration(-1);
                effectSetFrameDelay(2);
                effectSetColor(0xFF, 0xFF, 0xFF, 0x7F);
                effectSetCallback(effectScaleWithOwnerUpdate);
                playerState->scoreEffect = effectCreateAtActorBone(&gEffectSpriteDkCoin, 0.5f, gPlayerSlots[i].actor, boneIndex, EFFECT_ANCHOR_ACTOR_BONE);
                score->crownBestHealth = totalScore;
            }
            if (score->crownBestHealth < totalScore) {
                score->crownBestHealth = totalScore;
            }
            ret = i;
        } else if (playerState->scoreEffect != 0) {
            effectFreeAndUnlink(playerState->scoreEffect);
            playerState->scoreEffect = 0;
            score->crownBestHealth = 0;
        }
    }
    return ret;
}


s32 mpFindModelSlotByType(s32 slotType) {
    s32 slotIndex;
    f32 slotX;
    f32 slotY;
    f32 slotZ;
    s16 angleA;
    s16 angleB;

    slotIndex = 0;
    angleA = 0;
    angleB = 0;
    return modelSlotFindByType(slotType, &slotIndex, &slotX, &slotY, &slotZ, &angleA, &angleB);
}



void mpUpdateCrownSpawns(MpControllerState *controllerState) {
    s32 leaderIndex;
    MpSpawnPoint *spawnPoint;

    spawnPoint = mpFindCurrentMapEntry()->items;
    if (menuIsTransitionType6() == 0 || (gGlobalPauseFlags & 2)) {
        return;
    }
    if (gMpSettings.gameMode == MP_MODE_TIMED_CROWN) {
        mpUpdateMatchTimer();
    }
    leaderIndex = mpUpdateScoreEffects();
    if (leaderIndex == -1) {
        if (controllerState->crownSpawnDelay == 0 && actorFindByType(ACTOR_BATTLE_CROWN) == 0 && mpFindModelSlotByType(0x1D2) == 0) {
            if (delayedSpawnQueueContains(0x1D2, 0, spawnPoint->x, spawnPoint->y, spawnPoint->z) == 0) {
                delayedSpawnQueueAddModel(0x1D2, spawnPoint->x, spawnPoint->y, spawnPoint->z, 10);
            }
        }
    } else if (gMpSettings.gameMode == MP_MODE_CROWN_LIMIT && mpGetPlayerScore(leaderIndex) >= gMpSettings.limit) {
        mpDetermineWinner(controllerState);
    }
    if (controllerState->crownSpawnDelay != 0) {
        controllerState->crownSpawnDelay--;
    }
}


void mpUpdateItemSpawns(void) {
    MpMapEntry *mapEntry;
    s32 pad;
    s32 itemIndex;
    MpSpawnPoint *items;
    MpSpawnPoint *item;
    s32 j;
    s32 k;
    s32 clusterCount;
    s32 itemCount;
    s16 spawnDelay;
    s16 angle;
    f32 baseY;
    f32 radius;
    f32 angleStep;
    f32 centerX;
    f32 centerZ;
    s16 spawnY;

    mapEntry = mpFindCurrentMapEntry();
    items = mapEntry->items;
    mpUpdateMatchTimer();
    if (menuIsTransitionType6() != 0 && !(gGlobalPauseFlags & 2)) {
        for (itemIndex = 0; itemIndex < mapEntry->count; itemIndex++) {
            item = &items[itemIndex];
            if (item->respawnTimer != 0) {
                item->respawnTimer--;
            } else {
                if (item->radius == 0) {
                    clusterCount = 1;
                } else {
                    clusterCount = ((randomNonNegative() >> 15) % 0x7FFF % 3) + 1;
                }
                for (j = 0; j < clusterCount; j++) {
                    itemCount = ((randomNonNegative() >> 15) % 0x7FFF % 3) + 1;
                    spawnDelay = mpRandomSpawnDelay();
                    radius = (randomFloat() * 0.8 + 0.2) * item->radius;
                    angle = (randomNonNegative() >> 15) % 4096;
                    centerX = item->x;
                    baseY = item->y - 23;
                    centerZ = item->z;
                    centerX += radius * mathSinF(angle);
                    centerZ += radius * mathCosF(angle);
                    if (itemCount >= 2) {
                        angle = (randomNonNegative() >> 15) % 4096;
                        radius = 15.0f;
                        angleStep = 4096.0f / itemCount;
                    } else {
                        radius = 0.0f;
                        angleStep = 0.0f;
                        angle = 0;
                    }
                    spawnY = baseY;
                    for (k = 0; k < itemCount; k++) {
                        f32 x = centerX + mathSinF(angle) * radius;
                        f32 z = centerZ + mathCosF(angle) * radius;
                        delayedSpawnQueueAddActor(0x7A, spawnDelay, x, spawnY, z);
                        angle += angleStep;
                        angle &= 0xFFF;
                    }
                }
                item->respawnTimer = mpRandomSpawnDelay();
            }
        }
    }
}


void mpUpdateRandomSpawner(MpControllerState *controllerState) {
    s32 spawnNodeId;

    spawnNodeId = 0;
    if (controllerState->spawnerActor != NULL) {
        if (controllerState->spawnerActor->state == 0x40) {
            controllerState->spawnerActor = NULL;
            spawnNodeId = 1;
        }
    } else {
        spawnNodeId = 1;
    }

    if (controllerState->spawnerDelay == 0) {
        if (spawnNodeId != 0) {
            controllerState->spawnerDelay = (((randomNonNegative() >> 15) % 0x7FFF) % 271) + 30;
        }
    } else {
        controllerState->spawnerDelay--;
    }

    if (spawnNodeId != 0 && controllerState->spawnerDelay == 0) {
        spawnNodeId = (((randomNonNegative() >> 15) % 0x7FFF) % 3) + 1;
        if (spawnNodeId == 3) {
            spawnNodeId += (((randomNonNegative() >> 15) % 0x7FFF) % 5);
        }
        controllerState->spawnerActor = spawnNodeActivate(spawnNodeId, 0);
        if (controllerState->spawnerActor == NULL) {
            controllerState->spawnerActor = spawnNodeSpawnById(spawnNodeId, 0, 0, 0, 0, 0, 0);
        }
        if (controllerState->spawnerActor != NULL) {
            controllerState->spawnerActor->state = 0x36;
            controllerState->spawnerActor->subState = 0;
        }
    }
}


void mpApplyPendingEffect(s32 playerIndex) {
    Actor *playerActor;
    PlayerState *playerState;
    Actor *otherActor;
    PlayerState *otherState;
    s32 i;

    playerActor = gPlayerSlots[playerIndex].actor;
    playerState = playerActor->customState;
    switch (playerState->pendingPickupEffect) {
    case MP_PICKUP_LARGE:
        playerSetSizeMode(playerActor, PLAYER_SIZE_LARGE);
        gridCollectItem(playerIndex, COLLECTABLE_ABILITY_ENERGY, 0);
        break;
    case MP_PICKUP_KNOCKBACK_OTHERS:
        for (i = 0; i < gPlayerCount; i++) {
            otherActor = gPlayerSlots[i].actor;
            otherState = otherActor->customState;
            if (i != playerIndex && otherState->surfaceTimer == 0 && otherActor->state != PLAYER_STATE_MP_ELIMINATED) {
                playerStateQueueCallback(PLAYER_CALLBACK_STATUS_EFFECT, playerActor, i);
                otherState->statusEffectTimer = 0x96;
            }
        }
        break;
    case MP_PICKUP_SPRINT:
        playerState->stateFlags |= 0x20;
        playerState->stateFlags &= ~0x08000000;
        gridCollectItem(playerIndex, COLLECTABLE_ABILITY_ENERGY, 0);
        break;
    case MP_PICKUP_LIGHT_PULSE:
        actorSpawnEffectChild(playerActor->x, playerActor->y, playerActor->z, 0.1f, 0.1f, playerActor, 1);
        break;
    case MP_PICKUP_RANDOM:
        switch ((randomNonNegative() >> 15) % 5U) { // NUMERIC: random pickup effect roll 0-4 ((randomNonNegative() >> 15) % 5U), one effect per case
        case 0:
            playerSetSizeMode(playerActor, PLAYER_SIZE_SMALL);
            gridCollectItem(playerIndex, COLLECTABLE_ABILITY_ENERGY, 0);
            break;
        case 1:
            playerState->statusEffectTimer = 0x96;
            playerState->stateFlags |= 0x80;
            break;
        case 2:
            playerState->stateFlags |= 0x08000000;
            playerState->stateFlags &= ~0x20;
            playerState->statusEffectTimer = 0x96;
            break;
        case 3:
            playerAddHealthDelta(playerIndex, 0x40);
            break;
        case 4:
            actorSpawnEffectChild(playerActor->x, playerActor->y, playerActor->z, 0.1f, 0.1f, playerActor, 1);
            break;
        }
        break;
    }
    playerState->pendingPickupEffect = -1;
}



void mpResetMapModelStates(void) {
    MpMapEntry *mapEntry;
    s32 i;

    mapEntry = mpFindCurrentMapEntry();
    for (i = 0; i < 4 && mapEntry->modelIds[i] != -1; i++) {
        csModelStateSetFirstByte(mapEntry->modelIds[i], 0);
    }
}


void mpFreeHudIcons(MpControllerState *controllerState) {
    s32 i;

    if (controllerState->hudIconsShown != 0) {
        for (i = 0; i < gPlayerCount * 2; i++) {
            if (controllerState->hudIcons[i] != 0) {
                effectFreeAndUnlink(controllerState->hudIcons[i]);
            }
            controllerState->hudIcons[i] = 0;
        }
    }
    controllerState->hudIconsShown = 0;
}

extern ALBank *gSfxBank;
extern SchedStruct gScheduler;
extern u64 gLastPauseDuration;

void mpUpdate(void) {
    MpControllerState *state;
    s32 i;
    s32 j;
    s32 k;
    s32 spawnCrown;
    ViewportLayout *vp;
    f32 x;
    f32 y;
    s32 sfxId;
    s32 volumeDecay;
    s32 volumeRamp;
    s32 volumeBoost;

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        spawnCrown = 0;
        playerResetSpawnGlobals();
        for (i = 0; i < gPlayerCount; i++) {
            state->viewports[i] = cameraFindViewportEntry(i);
        }
        gMpSettings.matchPhase = MP_PHASE_PLAYING;
        state->startTime = osGetTime();
        state->sfxLastTick = gScheduler.tickCount;
        state->sfxStep = 0;
        state->volume = 0;
        state->volumeTarget = 0;
        n_alSndpPlay(gSfxBank, 0x1E6, 0, 0x40, 1.0f, 0x80, &state->ambientSound);
        mpSfxFlags = 0;
        switch (gMpSettings.gameMode) {
        case MP_MODE_TIMED_CROWN:
        case MP_MODE_CROWN_LIMIT:
            spawnCrown = 1;
            /* fallthrough */
        case MP_MODE_COIN_HOARD:
            if (spawnCrown != 0) {
                MpSpawnPoint *spawnPoint = mpFindCurrentMapEntry()->items;
                delayedSpawnQueueAddModel(0x1D2, spawnPoint->x, spawnPoint->y, spawnPoint->z, 10);
            }
            break;
        case MP_MODE_SURVIVAL:
            for (i = 0; i < gPlayerCount; i++) {
                slotQueueAddValue(SLOT_INSTRUMENT_ENERGY, i, gMpSettings.limit);
            }
            slotQueueInit(0);
            break;
        }
        if (gMpSettings.matchType == 0 && gCurrentMap == MAP_BATTLE_ARENA) {
            delayedSpawnQueueAddRandomEffectPickup(0x24E, 0xD4, 0x205);
            delayedSpawnQueueAddRandomEffectPickup(0x24E, 0xD4, 0x285);
            delayedSpawnQueueAddRandomEffectPickup(0x212, 0xD4, 0x24E);
            delayedSpawnQueueAddRandomEffectPickup(0x28E, 0xD4, 0x247);
        }
        state->hudScaleMtx = heapAlloc(0x40);
        guScale(state->hudScaleMtx, 0.5f, 0.5f, 1.0f);
        state->timeLimit = gMpSettings.limit;
        state->timeLimit = state->timeLimit * 60; // the target stores timeLimit twice (raw value, then * 60)
        gCurrentActor->renderFlags |= 2;
        state->glyphFull = assetLoad(0xE, 0xB9, 0, 0);
        state->glyphHalf = assetLoad(0xE, 0xBA, 0, 0);
        state->blinkTimer = 0;
    }
    state->startTime += gLastPauseDuration;
    switch (gMpSettings.matchPhase) {
    case MP_PHASE_PLAYING:
        switch (gMpSettings.gameMode) {
        case MP_MODE_TIMED_CROWN:
        case MP_MODE_CROWN_LIMIT:
            mpUpdateCrownSpawns(state);
            break;
        case MP_MODE_COIN_HOARD:
            mpUpdateItemSpawns();
            break;
        case MP_MODE_TIMED_KILLS:
            mpUpdateMatchTimer();
            break;
        case MP_MODE_KILL_LIMIT:
            mpCheckScoreLimit();
            break;
        case MP_MODE_SURVIVAL:
            mpCheckLastPlayerStanding();
            break;
        }
        break;
    case MP_PHASE_DECIDED:
    case MP_PHASE_LEAVING:
        break;
    }
    if (gMpSettings.matchType == 0) {
        for (i = 0; i < gPlayerCount; i++) {
            mpApplyPendingEffect(i);
        }
        if (gPlayerCount == 2) {
            mpUpdateRandomSpawner(state);
        }
    } else if ((gGlobalPauseFlags & 2) || ((s16) (state->blinkTimer * 0.033333335f) & 1)) {
        mpFreeHudIcons(state);
    } else if (state->hudIconsShown == 0) {
        for (j = 0; j < 2; j++) {
            for (k = 0; k < gPlayerCount; k++) {
                if (gPlayerSlots[k].active == 0) {
                    continue;
                }
                vp = state->viewports[k];
                effectSetScreenSpace();
                effectSetDuration(-1);
                effectSetFrameDelay(0);
                effectSetStartFrame(mpHudIconTable[j].param);
                if (j == 0) {
                    x = vp->left + 0xB;
                } else {
                    x = vp->right - 0xB;
                }
                y = vp->bottom - 0xB;
                state->hudIcons[j * gPlayerCount + k] = effectCreateAtPosition(mpHudIconTable[j].asset, mpHudIconTable[j].scale, x, y, -10.0f);
            }
        }
        state->hudIconsShown = 1;
    }
    state->blinkTimer += 1;
    state->blinkTimer = state->blinkTimer % 180;
    volumeDecay = state->volumeTarget - 100;
    if (volumeDecay < 0x1F40) {
        state->volumeTarget = 0x1F40;
    } else {
        state->volumeTarget = volumeDecay;
    }
    volumeRamp = state->volume + 0x3E8;
    if (state->volumeTarget < volumeRamp) {
        state->volume = state->volumeTarget;
    } else {
        state->volume = volumeRamp;
    }
    n_alSndpPostEvent(state->ambientSound, SNDP_EVT_VOL, state->volume);
    if (mpSfxFlags & 0x80) {
        state->volumeTarget = 0x7FFF;
        mpSfxFlags &= ~0x80;
    }
    if (mpSfxFlags & 7) {
        if (gScheduler.tickCount - state->sfxLastTick >= 6) {
            state->sfxLastTick = gScheduler.tickCount;
            state->sfxStep = 0;
            sfxId = 0x1E8;
            if (mpSfxFlags & 4) {
                sfxId = 0x1EA;
            } else if (mpSfxFlags & 3) {
                if ((mpSfxFlags & 2) * 300 + 500 < (randomNonNegative() >> 15) % 1000) {
                    if (((randomNonNegative() >> 15) % 1000) & 1) {
                        sfxId = 0x1E7;
                    } else {
                        sfxId = 0x1EA;
                    }
                }
            }
            sfxPlayOnFreeSlot(sfxId, 0x7FFF, 64.0f, 1.0f, 0x14, 0x80);
        }
        volumeBoost = state->volumeTarget + 0x4650;
        if (volumeBoost >= 0x8000) {
            state->volumeTarget = 0x7FFF;
        } else {
            state->volumeTarget = volumeBoost;
        }
        mpSfxFlags &= ~7;
    }
    if (state->sfxStep * 35 + 0x384 < gScheduler.tickCount - state->sfxLastTick) {
        sfxPlayOnFreeSlot(0x1E9, state->sfxStep * 3000 + 0x511F, 64.0f, 1.0f, 0xA, 0x80);
        state->sfxStep++;
        if (state->sfxStep == 5) {
            state->sfxStep = 0;
            state->sfxLastTick = gScheduler.tickCount;
        }
    }
    renderCallbacksRegister(mpDrawHud, gCurrentActor, 7);
}


void mpSetFlags(u8 flags) {
    mpSfxFlags |= flags;
}

extern PlayerState *gActivePlayerState;

void mpResetPlayerOnRespawn(Actor *playerActor, PlayerState *kongState, PlayerInventory *playerScore) {
    playerScore->abilityEnergy = 0;
    playerScore->ammo = 0;
    playerScore->throwAmmo = 0;
    playerScore->homingAmmo = 0;
    kongState->surfaceTimer = 90;
    playerKongHolsterGun(playerActor);
    playerActor->flags &= ~0x20000000;
    kongState->hitSourcePlayerIndex = -1;
    kongState->hitSourceSpawnNodeId = 0;
    if (mpIsMatchType(0) != 0) {
        gActivePlayerState->fadeLevel = 0;
    }
    if (gMpSettings.gameMode == MP_MODE_TIMED_CROWN || gMpSettings.gameMode == MP_MODE_CROWN_LIMIT) {
        slotQueueAddValue(SLOT_COINS, kongState->playerIndex, -10);
    }
}

void mpDeductDeathPenalty(PlayerState *kongState) {
    if (gMpSettings.gameMode == MP_MODE_COIN_HOARD) {
        slotQueueAddValue(SLOT_COINS, kongState->playerIndex, -3);
    }
}

void mpDropCrownOnHit(u8 playerIndex, s8 delta) {
    s32 pad0;
    MpControllerState *ctrl;
    s32 healthAfter;
    s32 healthLost;
    Actor *playerActor;
    PlayerInventory *score;

    playerActor = gPlayerSlots[playerIndex].actor;
    score = &gPlayerInventoryTable[playerIndex];
    healthAfter = score->health + score->healthDelta + delta;
    healthLost = score->crownBestHealth - healthAfter;
    if (slotQueueGetValue(SLOT_COINS, playerIndex) != 0 && (healthAfter <= 0 || healthLost >= 2)) {
        ctrl = actorFindByType(0x13E)->customState;
        ctrl->crownSpawnDelay = 1;
        slotQueueAddValue(SLOT_COINS, playerIndex, -10);
        if (gMpSettings.gameMode == MP_MODE_CROWN_LIMIT) {
            mpResetMapModelStates();
        }
        actorSpawnNodeEntryScaled(0x7A, playerActor->x, playerActor->y, playerActor->z, playerActor->yaw, 1, -1, 0);
        score->crownBestHealth = 0;
    }
}

void mpApplyDeathPenalty(s32 playerIndex) {
    Actor *playerActor;
    playerActor = gPlayerSlots[playerIndex].actor;
    playerActor->collisionMode = 12;
    switch (gMpSettings.gameMode) {
    case MP_MODE_COIN_HOARD:
        slotQueueAddValue(SLOT_COINS, playerIndex, -3);
        break;
    case MP_MODE_CROWN_LIMIT:
        slotQueueAddValue(SLOT_INSTRUMENT_ENERGY, playerIndex, -0x40);
        /* fallthrough */
    case MP_MODE_TIMED_CROWN:
        mpDropCrownOnHit(playerIndex, 0);
        break;
    case MP_MODE_SURVIVAL:
        slotQueueAddValue(SLOT_INSTRUMENT_ENERGY, playerIndex, -1);
        break;
    }
}


s32 mpFindFurthestSpawn(s32 playerIndex) {
    s32 i;
    s32 j;
    s32 bestSpawn;
    f32 bestDist;
    f32 nearestDist;
    SpawnPoint *spawn;
    Actor *playerActor;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 dist;

    bestSpawn = 0;
    bestDist = 0.0f;

    for (i = 0; i < 4; i++) {
        nearestDist = 9999999.0f;
        spawn = mapGetSpawnPoint(i);
        for (j = 0; j < gPlayerCount; j++) {
            playerActor = gPlayerSlots[j].actor;
            if (gPlayerSlots[j].active != 0 && playerActor->state != PLAYER_STATE_MP_ELIMINATED) {
                dx = spawn->x - playerActor->x;
                dy = spawn->y - playerActor->y;
                dz = spawn->z - playerActor->z;
                dist = dx * dx + dy * dy + dz * dz;
                if (dist < nearestDist) {
                    nearestDist = dist;
                }
            }
        }
        if (bestDist < nearestDist) {
            bestDist = nearestDist;
            bestSpawn = i;
        }
    }
    return bestSpawn;
}


void mpRespawnPlayer(Actor *playerActor, s32 playerIndex) {
    if (gMpSettings.gameMode == MP_MODE_SURVIVAL && mpGetPlayerScore(playerIndex) == 0) {
        gPlayerInventoryTable[playerIndex].health = 0;
        playerActor->subState++;
        playerStateQueueCallback(PLAYER_CALLBACK_MP_ELIMINATED, 0, playerIndex);
        playerActor->collisionMode = 1;
        return;
    }
    playerSyncInventoryOnSpawn(mpFindFurthestSpawn(playerIndex));
    gPlayerSlots[playerIndex].healthHudFlags |= 1;
    playerResumeLocomotion(playerActor);
}


void mpCreditKill(u8 victimIndex, s8 delta) {
    s32 pad[3];
    PlayerInventory *victimScore;
    PlayerStruct *victimPlayer;
    Actor *killer;
    PlayerState *killerState;

    victimScore = &gPlayerInventoryTable[victimIndex];
    victimPlayer = &gPlayerSlots[victimIndex];
    if (victimScore->health + victimScore->healthDelta > 0) {
        if (victimPlayer->queuedActor != NULL) {
            killer = actorResolveKillCreditOwner(victimPlayer->queuedActor);
            if (killer != NULL && killer->collisionFlags == ACTOR_CLASS_PLAYER) {
                killerState = killer->customState;
                if (victimScore->health + victimScore->healthDelta + delta <= 0) {
                    gPlayerInventoryTable[killerState->playerIndex].kills[victimIndex]++;
                }
            }
        }
    }
    if (gMpSettings.gameMode == MP_MODE_TIMED_CROWN || gMpSettings.gameMode == MP_MODE_CROWN_LIMIT) {
        mpDropCrownOnHit(victimIndex, delta);
    }
}
