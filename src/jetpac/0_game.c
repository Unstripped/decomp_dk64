#include "common.h"
#include "jetpac.h"
#include "render.h"
#define PROTO_SKIP_flagGet // ORIG: this file was compiled against an int-returning flagGet (the caller narrows the result itself at 0x11d4)
#include "proto/boot/3D20_sprintf.h"
#include "proto/global/103AB0_view_effects.h"
#include "proto/global/104F0_eeprom.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/13A7A0_n_sndplayer.h"
#include "proto/global/14CF0_gfx_task.h"
#include "proto/global/15050_heap.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/450_main_loop.h"
#include "proto/global/F600_controller_input.h"
#include "proto/jetpac/0_game.h"
#include "proto/jetpac/1460_sprite_grid.h"
#include "proto/jetpac/1A60_player.h"
#include "proto/jetpac/3480_rocket_items.h"
#include "proto/jetpac/4FC0_enemies.h"
#include "proto/jetpac/6E00_text.h"

extern struct GfSndState *gLoopSfxHandles[];
extern ALBank *gSfxBank;
typedef struct {
    s16 pad0;
    s16 sfx;
} JetpacSoundEntry;

// .data 0x8002B090-0x8002BA80. Each sprite's pixels follow an 8-byte gsSPEndDisplayList; a pixel
// include also holds the lead-in of the sprite after it. 1A60 draws the explosion sprites.
Gfx D_8002B090[1] = { gsSPEndDisplayList() };
u8 D_8002B098[0x188] = {
#include "jetpac/D_8002B098.inc.c"
};
u8 D_8002B220[0x188] = {
#include "jetpac/D_8002B220.inc.c"
};
u8 D_8002B3A8[0x188] = {
#include "jetpac/D_8002B3A8.inc.c"
};
u8 D_8002B530[0x188] = {
#include "jetpac/D_8002B530.inc.c"
};
u8 D_8002B6B8[0x188] = {
#include "jetpac/D_8002B6B8.inc.c"
};
u8 D_8002B840[0x180] = {
#include "jetpac/D_8002B840.inc.c"
};
TextureDescriptor jetpacExplosionSprites[6] = {
    { D_8002B098, 0, 24, 24, 16, 4, 1, 0, 0, 0 },
    { D_8002B220, 0, 24, 24, 16, 4, 1, 0, 0, 0 },
    { D_8002B3A8, 0, 24, 24, 16, 4, 1, 0, 0, 0 },
    { D_8002B530, 0, 24, 24, 16, 4, 1, 0, 0, 0 },
    { D_8002B6B8, 0, 24, 24, 16, 4, 1, 0, 0, 0 },
    { D_8002B840, 0, 24, 24, 16, 4, 1, 0, 0, 0 },
};
JetpacSoundEntry jetpacSoundTable[7] = { { 0, 0xA3 }, { 0, 0xA4 }, { 0, 0xA0 }, { 0, 0x9F }, { 0, 0x9E }, { 0, 0xA1 }, { 0, 0xA2 } };
s32 jetpacBlinkPhase = 0;
u8 jetpacInitPending = 1;

extern u8 gGfxBufferIndex;
extern u8 gGameMode;
extern Gfx *gGfxTaskBuffers[];
extern s32 gGfxListCommandCount;
extern s32 gGfxSubListCommandCount;
extern FrameMatrices *gGfxCurrentFrameBuffer;
extern FrameMatrices gFrameMatrices[];
extern u8 gScreenRenderFlags;
extern f32 gScreenFadeProgress;
extern void *gSegment1Data;
extern Gfx D_1000090;
extern Gfx D_1000040;
extern Gfx D_2000080;

void jetpacRunFrame(void) {
    Gfx *glist;
    Gfx *gfxEnd;

    controllerStartRead();
    schedSubmitGfxTask(gGfxTaskBuffers[gGfxBufferIndex], gGfxListCommandCount, 3, 1, 0x4D2, 1);
    gGfxBufferIndex ^= 1;
    gFrameCounter++;
    gGfxCurrentFrameBuffer = &gFrameMatrices[gGfxBufferIndex];
    controllerUpdate();
    if ((gScreenRenderFlags & 1) && gScreenFadeProgress == 31.0f) {
        glist = gGfxTaskBuffers[gGfxBufferIndex];
    } else {
        jetpacBuildDisplayList(gGfxCurrentFrameBuffer, &glist);
    }
    glist = screenFadeUpdate(glist, SCREEN_FADE_BLACK);
    if (gGameMode != GAME_MODE_JETPAC) {
        gfxEnd = gGfxCurrentFrameBuffer->subDisplayList;
        gfxEndDisplayList(glist, gGfxBufferIndex, &gGfxListCommandCount, 0);
        gfxEndSubDisplayList(gfxEnd, gGfxCurrentFrameBuffer, &gGfxSubListCommandCount, 1);
    } else {
        gfxEndDisplayList(glist, gGfxBufferIndex, &gGfxListCommandCount, 1);
    }
}

void jetpacBuildDisplayList(FrameMatrices *frame, Gfx **outGlist) {
    Gfx *cmdGlist;
    Gfx *cmdBuffer;
    Gfx *glist;

    glist = gGfxTaskBuffers[gGfxBufferIndex];
    gSPSegment(glist++, 0, 0);
    gSPSegment(glist++, 2, osVirtualToPhysical(frame));
    gSPSegment(glist++, 1, osVirtualToPhysical(gSegment1Data));
    gSPDisplayList(glist++, &D_1000090);
    gSPDisplayList(glist++, &D_1000040);
    guOrtho(&frame->ortho, 0.0f, 320.0f, 0.0f, 240.0f, 1.0f, 10.0f, 1.0f);
    gDPPipeSync(glist++);
    glist = gfxSetFrameBufferColorImage(glist);
    gDPSetColorDither(glist++, G_CD_MAGICSQ);
    gDPSetAlphaDither(glist++, G_AD_PATTERN);
    gDPSetFillColor(glist++, 0x00010001);
    gDPFillRectangle(glist++, 0, 0, 319, 239);
    gSPMatrix(glist++, &D_2000080, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    cmdBuffer = heapAlloc(0x5DC0);
    heapFreeDeferred(cmdBuffer);
    cmdGlist = cmdBuffer;
    jetpacUpdateStateAndInput(&cmdGlist);
    gSPEndDisplayList(cmdGlist++);
    gSPDisplayList(glist++, cmdBuffer);
    *outGlist = glist;
}


void jetpacResetPlayers(void) {
    s32 i;
    for (i = 0; i < 2; i++) {
        JetpacPlayer *p = &jetpacGame.players[i];
        p->stage = -1;
        p->score = 0;
        if (i < jetpacGame.numPlayers) {
            if (jetpacGame.coinChallenge != 0) {
                p->lives = 3;
            } else {
                p->lives = 5;
            }
        } else {
            p->lives = -1;
        }
    }
    jetpacGame.activePlayer = 0;
}

void jetpacDrawScoreboard(Gfx **glist) {
    char buf[0x50];
    s32 mask;
    s32 i;
    JetpacPlayer *p;

    mask = jetpacIsSpawnDelay() & jetpacBlinkPhase;
    jetpacSetupTextRdp(glist);
    jetpacSetTextColor(0xFF, 0xFF, 0xFF, 0xFF);
    jetpacDrawString(glist, "1UP", 0x38, 0x18, mask != 0 && jetpacGame.activePlayer == 0);
    p = jetpacGame.players;
    for (i = 0; i < 2; i++) {
        if (p->lives > 0) {
            _sprintf(buf, "%d!", p->lives);
            jetpacDrawString(glist, buf, i * 0x70 + 0x60, 0x18, 0);
        }
        p++;
    }
    jetpacDrawString(glist, "2UP", 0xF8, 0x18, mask != 0 && jetpacGame.activePlayer == 1);
    jetpacSetTextColor(0, 0xFF, 0xFF, 0xFF);
    jetpacDrawString(glist, "HI", 0x98, 0x18, 0);
    jetpacSetTextColor(0xFF, 0xFF, 0, 0xFF);
    _sprintf(buf, "%06d", jetpacGame.players[0].score);
    jetpacDrawString(glist, buf, 0x28, 0x20, 0);
    _sprintf(buf, "%06d", jetpacGame.highScore);
    jetpacDrawString(glist, buf, 0x88, 0x20, 0);
    _sprintf(buf, "%06d", jetpacGame.players[1].score);
    jetpacDrawString(glist, buf, 0xE8, 0x20, 0);
}

void jetpacStartGame(void) {
    jetpacInitLedges();
    jetpacResetPlayers();
    jetpacStartStage();
}


void jetpacStateSelection(Gfx **glist) {
    s32 flags;
    char buf[0x24];

    jetpacDrawScoreboard(glist);
    jetpacSetTextColor(0xFF, 0xFF, 0xFF, 0xFF);
    jetpacDrawString(glist, "JETPAC GAME SELECTION", 0x50, 0x38, 0);
    jetpacDrawString(glist, "1@@@1@PLAYER@GAME", 0x50, 0x50, jetpacBlinkPhase != 0 && jetpacGame.numPlayers == 1);
    jetpacDrawString(glist, "2@@@2@PLAYER@GAME", 0x50, 0x60, jetpacBlinkPhase != 0 && jetpacGame.numPlayers == 2);
    jetpacDrawString(glist, "3@@@KEYBOARD", 0x50, 0x70, jetpacBlinkPhase != 0 && jetpacGame.controlType == 0);
    jetpacDrawString(glist, "4@@@KEMPSTON@JOYSTICK", 0x50, 0x80, jetpacBlinkPhase != 0 && jetpacGame.controlType != 0);
    jetpacDrawString(glist, "5   START GAME", 0x50, 0xB8, 0);
    _sprintf(buf, "%c1983 A.C.G. ALL RIGHTS RESERVED", 0x7F);
    jetpacDrawString(glist, buf, 0x20, 0xD8, 0);
    if (jetpacGame.coinChallenge != 0) {
        if (!(jetpacGame.pressedButtons & 0x1000) && jetpacGame.autoStartFrames < 0x78) {
            jetpacGame.autoStartFrames++;
            return;
        }
        jetpacGame.autoStartFrames = 0;
        jetpacStartGame();
        return;
    }
    flags = jetpacGame.pressedButtons;
    if (flags & 0x4000) {
        jetpacGame.numPlayers ^= 3;
    }
    if (flags & 0x8000) {
        jetpacGame.controlType ^= 1;
    }
    if (flags & 0x1000) {
        jetpacStartGame();
    }
}

void jetpacStateLanding(Gfx **glist) {
    jetpacDrawScoreboard(glist);
    jetpacUpdateRocketFlight();
    jetpacInitRdp(glist);
    jetpacDrawLedges();
    jetpacDrawRocket();
    jetpacGridDraw(glist);
}


void jetpacStateGameplay(Gfx **glist) {
    JetpacPlayer *player = &jetpacGame.players[jetpacGame.activePlayer];

    if (player->score >= 1000000) {
        player->score -= 1000000;
    }
    jetpacDrawScoreboard(glist);
    if (player->items[player->currentItem].update) { // FAKE: empty guard steers regalloc
    }
    jetpacPlayerStateUpdate();
    jetpacUpdateLasers();
    player->bonus.update(&player->bonus);
    {
        JetpacItem *it = &player->items[player->currentItem];
        it->update(it);
    }
    jetpacUpdateActors();
    jetpacInitRdp(glist);
    jetpacDrawLedges();
    jetpacDrawPlayer();
    jetpacDrawActors();
    jetpacDrawItems();
    jetpacDrawBonusItem();
    jetpacDrawLasers();
    jetpacGridDraw(glist);
    if (jetpacIsSpawnDelay() != 0) {
        jetpacGame.player.head.timer++;
    }
    if (jetpacGame.pressedButtons & 0x1000) {
        jetpacGame.gameState = JETPAC_STATE_PAUSE;
        jetpacGame.menuSelection = JETPAC_PAUSE_RESUME;
    }
}

void jetpacSaveHighScore(void) {
    eepromSetField(EEPROM_FIELD_JETPAC_HIGH_SCORE, 0, 0, 0, jetpacGame.highScore);
    eepromRequestSaveRecords();
}

s32 flagGet(s32, s32); // ORIG: int return seen by the caller: jetpacUpdateStateAndInput 0x11d4 andi t9,v0,0xff narrows the result into the u8 local


void jetpacStatePause(Gfx **glist) {
    jetpacDrawScoreboard(glist);
    jetpacSetTextColor(0xFF, 0xFF, 0xFF, 0xFF);
    jetpacDrawString(glist, "RETURN", 0x88, 0x70, jetpacBlinkPhase != 0 && jetpacGame.menuSelection == JETPAC_PAUSE_RESUME);
    jetpacDrawString(glist, "DELETE@HISCORE", 0x68, 0x80, jetpacBlinkPhase != 0 && jetpacGame.menuSelection == JETPAC_PAUSE_DELETE_HISCORE);
    jetpacDrawString(glist, "EXIT@@JETPAC", 0x70, 0x90, jetpacBlinkPhase != 0 && jetpacGame.menuSelection == JETPAC_PAUSE_EXIT);
    if (jetpacGame.pressedButtons & 0xE000) {
        switch (jetpacGame.menuSelection) {
        default:
        case JETPAC_PAUSE_EXIT:
            mapRequestTransition(jetpacGame.coinChallenge != 0 ? 5 : 0x50, 0);
            break;
        case JETPAC_PAUSE_RESUME:
            jetpacGame.gameState = JETPAC_STATE_GAMEPLAY;
            break;
        case JETPAC_PAUSE_DELETE_HISCORE:
            if (jetpacGame.highScore != 0) {
                eepromInitConfigs(1);
                jetpacGame.highScore = eepromGetField(EEPROM_FIELD_JETPAC_HIGH_SCORE, 0, 0, 0);
                jetpacSaveHighScore();
            }
            break;
        }
    }
    if (jetpacGame.pressedButtons & 0x400) {
        jetpacGame.menuSelection++;
    }
    if (jetpacGame.pressedButtons & 0x800) {
        jetpacGame.menuSelection--;
    }
    if (jetpacGame.menuSelection >= 3) {
        jetpacGame.menuSelection = JETPAC_PAUSE_EXIT;
    }
    if (jetpacGame.menuSelection < 0) {
        jetpacGame.menuSelection = JETPAC_PAUSE_DELETE_HISCORE;
    }
}

void jetpacStateTakeoff(Gfx **glist) {
    JetpacPlayer *player = &jetpacGame.players[jetpacGame.activePlayer];

    jetpacDrawScoreboard(glist);
    jetpacUpdateLasers();
    player->bonus.update(&player->bonus);
    jetpacUpdateRocketFlight();
    jetpacUpdateActors();
    jetpacInitRdp(glist);
    jetpacDrawLedges();
    jetpacDrawActors();
    jetpacDrawRocket();
    jetpacDrawBonusItem();
    jetpacDrawLasers();
    jetpacGridDraw(glist);
}

void jetpacStateGameOver(Gfx **glist) {
    s32 textCol;
    char textBuf[0x20];

    textCol = 7;
    jetpacDrawScoreboard(glist);
    if (jetpacGame.coinChallenge != 0 && flagGet(0x62, 2) != 0) {
        _sprintf(textBuf, "RAREWARE COIN COLLECTED");
        textCol = 5;
    } else {
        _sprintf(textBuf, "GAME OVER PLAYER %d", jetpacGame.activePlayer + 1);
    }
    jetpacSetTextColor(0xFF, 0xFF, 0xFF, 0xFF);
    jetpacDrawString(glist, textBuf, textCol * 8 + 0x20, 0x88, 0);
    if (jetpacGame.stateTimer >= 0x79) {
        if (jetpacGame.coinChallenge != 0) {
            if (jetpacGame.exitRequested == 0) {
                jetpacGame.exitRequested = 1;
                mapRequestTransition(MAP_CRANKYS_LAB, 0);
            }
        } else {
            jetpacNextPlayerOrGameOver(&jetpacGame.players[jetpacGame.activePlayer]);
        }
    }
}

void jetpacPlaySound(s32 soundId) {
    s32 i;

    for (i = soundId; i < 7; i++) {
        if (gLoopSfxHandles[i] != 0) {
            n_alSndpStop(gLoopSfxHandles[i]);
        }
    }
    n_alSndpPlay(gSfxBank, jetpacSoundTable[soundId].sfx, 0x7FFF, 0x3F, 1.0f, 0, &gLoopSfxHandles[soundId]);
}

void jetpacSetSoundPitch(s32 soundId, f32 pitch) {
    if (gLoopSfxHandles[soundId] != 0) {
        n_alSndpPostEvent(gLoopSfxHandles[soundId], SNDP_EVT_PITCH, *(s32 *)&pitch); // ORIG: target spills pitch to its home (sw a1,0x1c(sp) at 0xf40) and passes its bits (lw a2,0x1c(sp) at 0xf50)
    }
}

void jetpacStopSound(s32 soundId) {
    if (gLoopSfxHandles[soundId] != 0) {
        n_alSndpStop(gLoopSfxHandles[soundId]);
    }
}

void jetpacSetState(s32 state) {
    s32 pad;
    JetpacPlayer *player = &jetpacGame.players[jetpacGame.activePlayer];

    jetpacGame.stateSettleFrames = 0;
    switch (state) {
    case JETPAC_STATE_SELECTION:
    case JETPAC_STATE_PAUSE:
        break;
    case JETPAC_STATE_LANDING:
        jetpacPlaceRocketAboveScreen();
        break;
    case JETPAC_STATE_GAMEPLAY:
        if (jetpacGame.gameState == JETPAC_STATE_LANDING) {
            jetpacGame.stateSettleFrames = 3;
            player->lives--;
        }
        jetpacInitPlayer();
        jetpacInitActors();
        jetpacSetRocketSpriteFrames(player);
        break;
    case JETPAC_STATE_TAKEOFF:
        jetpacPlayer.player.head.state = JETPAC_ENTITY_SPAWNING;
        jetpacPlaceRocketOnPad();
        jetpacGame.stateSettleFrames = 3;
        player->lives++;
        break;
    case JETPAC_STATE_GAME_OVER:
        jetpacGame.stateTimer = 0;
        break;
    }
    jetpacGame.gameState = state;
}

void jetpacStartStage(void) {
    JetpacPlayer *player = &jetpacGame.players[jetpacGame.activePlayer];

    if (player->stage < 0) {
        player->lives--;
    }
    player->stage++;
    jetpacSpawnBonusItem(player);
    if ((player->stage & 3) == 0) {
        jetpacInitRocketParts(player);
        player->items[3].spawnState = 0;
        player->currentItem = 1;
        jetpacSetState(JETPAC_STATE_GAMEPLAY);
    } else {
        jetpacSpawnFuelPod(player);
        jetpacSetState(JETPAC_STATE_LANDING);
    }
}

extern OSContPad *gInputContPads;

void jetpacUpdateStateAndInput(Gfx **glist) {
    u8 *initPending = &jetpacInitPending;
    u8 flag;

    if (*initPending != 0) {
        jetpacGame.gameState = JETPAC_STATE_SELECTION;
        jetpacGame.stateTimer = 0;
        jetpacGame.stateSettleFrames = 3;
        jetpacGame.numPlayers = 1;
        jetpacGame.controlType = 0;
        *initPending = 0;
        jetpacGame.highScore = eepromGetField(EEPROM_FIELD_JETPAC_HIGH_SCORE, 0, 0, 0);
        flag = flagGet(0x61, 2);
        jetpacGame.coinChallenge = flag;
        if (flag != 0) {
            jetpacGame.autoStartFrames = 0;
        }
    }
    jetpacBlinkPhase = jetpacGame.stateTimer;
    jetpacBlinkPhase %= 60;
    jetpacBlinkPhase /= 30;
    jetpacGame.prevButtons = jetpacGame.buttons;
    jetpacGame.buttons = gInputContPads->button;
    if (gInputContPads->stick_x >= 0x1F) {
        jetpacGame.buttons |= 0x100;
    }
    if (gInputContPads->stick_x < -0x1E) {
        jetpacGame.buttons |= 0x200;
    }
    if (gInputContPads->stick_y >= 0x1F) {
        jetpacGame.buttons |= 0x800;
    }
    if (gInputContPads->stick_y < -0x1E) {
        jetpacGame.buttons |= 0x400;
    }
    jetpacGame.pressedButtons = BUTTONS_PRESSED(jetpacGame.buttons, jetpacGame.prevButtons);
    if (jetpacGame.stateSettleFrames < 3) {
        jetpacGame.stateSettleFrames++;
        return;
    }
    switch (jetpacGame.gameState) {
    case JETPAC_STATE_SELECTION:
        jetpacStateSelection(glist);
        break;
    case JETPAC_STATE_LANDING:
        jetpacStateLanding(glist);
        break;
    case JETPAC_STATE_GAMEPLAY:
        jetpacStateGameplay(glist);
        break;
    case JETPAC_STATE_PAUSE:
        jetpacStatePause(glist);
        break;
    case JETPAC_STATE_TAKEOFF:
        jetpacStateTakeoff(glist);
        break;
    case JETPAC_STATE_GAME_OVER:
        jetpacStateGameOver(glist);
        break;
    }
    jetpacGame.stateTimer++;
}

void jetpacNextPlayerOrGameOver(JetpacPlayer *player) {
    s32 other_idx = jetpacGame.activePlayer ^ 1;
    JetpacPlayer *other = &jetpacGame.players[other_idx];

    if (player->lives < 0 && jetpacGame.gameState != JETPAC_STATE_GAME_OVER) {
        if (jetpacGame.highScore < player->score) {
            jetpacGame.highScore = player->score;
            jetpacSaveHighScore();
        }
        jetpacSetState(JETPAC_STATE_GAME_OVER);
        return;
    }

    if (other->lives >= 0) {
        jetpacGame.activePlayer = other_idx;
        if (other->stage < 0) {
            jetpacStartStage();
            return;
        }
        jetpacSetState(JETPAC_STATE_GAMEPLAY);
        return;
    }
    if (player->lives >= 0) {
        jetpacSetState(JETPAC_STATE_GAMEPLAY);
        return;
    }
    jetpacSetState(JETPAC_STATE_SELECTION);
}

