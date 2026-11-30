#include "common.h"
#include "compiler/ido/memory.h"
#include "actor.h"
#include "proto/boot/3D20_sprintf.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/104F0_eeprom.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/117190_menu_transition.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/15050_heap.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/ACDC0_pause_menu.h"
#include "proto/global/C4620_npc_kongs.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/EFDC0_player_state_enter.h"
#include "proto/global/F56F0_player_weapon.h"
#include "proto/global/F9450_grid_nodes.h"
#include "proto/global/FCCD0_slot_queue.h"
#include "proto/menu/0_main_state.h"

enum MenuStateStep {
    MENU_STATE_STEP_SHOW_TEXT = 0,
    MENU_STATE_STEP_AWAIT_TEXT = 1,
    MENU_STATE_STEP_AWAIT_SIGNAL = 2,
    MENU_STATE_STEP_HUB_CAM_FIRST = 3
};

enum MenuStateOptionsStep {
    MENU_STATE_OPTIONS_AWARD = 0,
    MENU_STATE_OPTIONS_OVERLAY = 1,
    MENU_STATE_OPTIONS_EXITED = 2,
    MENU_STATE_OPTIONS_PROGRESS_GRID = 3,
    MENU_STATE_OPTIONS_FIRST_ENTRY = 4,
    MENU_STATE_OPTIONS_LAUNCHED = 55
};

enum MenuStateMode {
    MENU_STATE_MODE_FIRST_VISIT = 0,
    MENU_STATE_MODE_NONE_PENDING = 1,
    MENU_STATE_MODE_ALL_AWARDED = 2,
    MENU_STATE_MODE_AWARD_PENDING = 3,
    MENU_STATE_MODE_OPTIONS = 4,
    MENU_STATE_MODE_BONUS_DURATION = 5
};

// The menu actor's 0x180 component: the medal menu's state machine and its falling effect.
typedef struct MenuState {
    /* 0x00 */ u8 mode;
    /* 0x01 */ u8 step;
    /* 0x02 */ u8 medalCount;
    /* 0x03 */ char pad3[3];
    /* 0x06 */ u8 fallState;
    /* 0x07 */ char pad7[1];
    /* 0x08 */ struct EffectNode *fallingEffect;
    /* 0x0C */ f32 velX;
    /* 0x10 */ f32 velY;
    /* 0x14 */ f32 velZ;
    /* 0x18 */ s8 prevStickY; // stick y of the previous frame (menuUpdateOptionsState)
    /* 0x19 */ s8 allMedals;
    /* 0x1A */ u8 pendingMedals;
} MenuState;

extern u8 gCurrentWorldId;

u8 menuReturnFromOption = 0;
// Cam path per hub world for menuMainStateStep steps 3-8; 0 ends the sequence.
s32 menuHubCamPaths[14][6] = {
    { 3, 0, 0, 0, 0, 0 },
    { 4, 0, 0, 0, 0, 0 },
    { 6, 0, 0, 0, 0, 0 },
    { 8, 0, 0, 0, 0, 0 },
    { 10, 0, 0, 0, 0, 0 },
    { 6, 10, 0, 0, 0, 0 },
    { 3, 4, 8, 0, 0, 0 },
    { 6, 3, 4, 10, 8, 0 },
    { 6, 3, 4, 10, 8, 0 },
    { 6, 3, 4, 10, 8, 0 },
    { 6, 3, 4, 10, 8, 0 },
    { 6, 3, 4, 10, 8, 0 },
    { 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0 },
};
// csModel per pending medal count (1-8).
s32 menuMedalCsModels[8] = { 4, 2, 3, 0x10, 0x12, 0x13, 0x14, 0x15 };
// menuTransitionWithStateD target per options entry (steps 4-11).
u8 menuOptionTargetStates[12] = { 0x75, 0x7B, 0x89, 0x8A, 0x8F, 0x92, 0x96, 0x78 };
Mtx *menuGridMtx = NULL;
Vtx *menuFrameVtx = NULL;
s16 menuShowProgressGrid = 0;
Vtx menuFrameVtxTemplate[20] = {
    {{{ 120, 132, -10 }, 0, { 0, 0 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 1160, 132, -10 }, 0, { 0x2800, 0 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 1120, 180, -10 }, 0, { 0x2000, 0x800 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 160, 180, -10 }, 0, { 0x800, 0x800 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 120, 828, -10 }, 0, { 0, 0 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 1160, 828, -10 }, 0, { 0x2800, 0 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 1120, 780, -10 }, 0, { 0x2000, 0x800 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 160, 780, -10 }, 0, { 0x800, 0x800 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 1160, 132, -10 }, 0, { 0, 0 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 1160, 828, -10 }, 0, { 0x2800, 0 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 1120, 780, -10 }, 0, { 0x2000, 0x800 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 1120, 180, -10 }, 0, { 0x800, 0x800 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 120, 132, -10 }, 0, { 0, 0 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 120, 828, -10 }, 0, { 0x2800, 0 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 160, 780, -10 }, 0, { 0x2000, 0x800 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 160, 180, -10 }, 0, { 0x800, 0x800 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 320, 240, -10 }, 0, { 0, 0 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 960, 240, -10 }, 0, { 0x1000, 0 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 960, 720, -10 }, 0, { 0x1000, 0x1000 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
    {{{ 320, 720, -10 }, 0, { 0, 0x1000 }, { 0xFF, 0xFF, 0xFF, 0xFF } }},
};
s16 menuGridEdgeY[4] = { 0, 5, 25, 30 };
u8 menuGridRowColors[48] = {
    0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0x00, 0xFF, 0x80, 0x00,
    0xFF, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x80, 0x80, 0x80, 0x00, 0xFF, 0xFF,
    0x00, 0xFF, 0xFF, 0x80, 0x80, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0x00, 0xFF,
    0x80, 0x80, 0x80, 0x00, 0xFF, 0x00, 0x00, 0xFF, 0x00, 0x00, 0xFF, 0x00,
};
s8 menuGridRecolored = 0;


void menuStartNextCamPath(MenuState *menu) {
    s32 pathId = menuHubCamPaths[mapGetHubWorldIndex(gCurrentWorldId, 0)][menu->step - MENU_STATE_STEP_HUB_CAM_FIRST];

    if (pathId == 0) {
        csModelStateSetFirstByte(menuMedalCsModels[menu->pendingMedals - 1], 9);
        menu->mode = MENU_STATE_MODE_OPTIONS;
        menu->step = MENU_STATE_OPTIONS_AWARD;
        return;
    }
    if (pathId == 4) {
        menu->fallState = 1;
    }
    camStartPath(0, pathId, 1);
    menu->step++;
}


extern EffectGridAsset gEffectSpriteOrangeGrenade;

void menuSpawnFallingEffect(MenuState *menu) {
    menu->velY = 11.35f;
    menu->velX = -6.55f;
    menu->velZ = 6.6f;
    menu->fallState = 0;
    effectSetFrameDelay(0);
    effectSetDepth(1);
    effectSetDuration(-1);
    effectSetFrameDelay(0);
    menu->fallingEffect = effectCreateAtPosition(&gEffectSpriteOrangeGrenade, 0.3f, 181.0f, 3.0f, 82.0f);
}


void menuUpdateFallingActor(MenuState *menu) {
    struct EffectNode *effect = menu->fallingEffect;
    effect->x += menu->velX;
    effect->z += menu->velZ;
    menu->velY += -1.0f;
    effect->y += menu->velY;
    menu->fallState++;
    if (menu->fallState >= 0x16) {
        menu->fallState = 0;
        effectFreeAndUnlink(menu->fallingEffect);
        menu->fallingEffect = NULL;
    }
}

extern Actor *gPrimaryPlayerActor;

void menuExit(void) {
    playerResumeLocomotion(gPrimaryPlayerActor);
    mapTransitionToPreviousOrExit();
    camStartPath(0, 7, 1);
}

// Per-type view of the menu actor: components after the 0x174 customState (the s16 slide offset).
typedef struct MenuRenderActor {
    Actor base;
    /* 0x178 */ void *unk178;
    /* 0x17C */ ScriptedActorState *scriptState; // actorScriptedCommandUpdate
    /* 0x180 */ MenuState *menuState;
} MenuRenderActor;
extern Actor *gCurrentActor;


void menuMainStateStep(MenuState *menu, s32 playVoice) {
    s32 mode;

    switch (menu->step) {
    case MENU_STATE_STEP_SHOW_TEXT:
        if (currentActorTestClearFlag() != 0) {
            if (playVoice != 0) {
                currentActorClearFlag();
                resQueueAttachActor(gCurrentActor, 0xB, 0);
                if ((mode = menu->pendingMedals) == 1) {
                    mode = 1;
                } else if (mode >= 2) {
                    mode = 2;
                } else {
                    mode = 3;
                }
                gTextNumberArg = menu->pendingMedals;
                resQueueAttachActor(gCurrentActor, 0xB, mode);
            } else {
                if (menu->pendingMedals == 1) {
                    mode = 5;
                } else {
                    mode = 6;
                }
                gTextNumberArg = menu->pendingMedals;
                resQueueAttachActor(gCurrentActor, 0xB, mode);
            }
            menu->step++;
        }
        break;
    case MENU_STATE_STEP_AWAIT_TEXT:
        if (!(gCurrentActor->flags & 0x02000000)) {
            camResumePath();
            menu->step++;
        }
        break;
    case MENU_STATE_STEP_AWAIT_SIGNAL:
        if (currentActorTestClearFlag() != 0) {
            currentActorClearFlag();
            if (menu->pendingMedals != 0) {
                camStartPath(0, 5, 1);
                menu->step++;
            } else {
                menu->mode = MENU_STATE_MODE_OPTIONS;
                menu->step = MENU_STATE_OPTIONS_AWARD;
            }
        }
        break;
    case MENU_STATE_STEP_HUB_CAM_FIRST:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
        if (menu->fallState != 0) {
            if (menu->fallState == 1) {
                if (currentActorTestClearFlag() != 0) {
                    currentActorClearFlag();
                    menu->fallState = 2;
                }
            } else {
                menuUpdateFallingActor(menu);
            }
        }
        if (currentActorTestClearFlag() != 0) {
            currentActorClearFlag();
            menuStartNextCamPath(menu);
        }
        break;
    }
}

void menuTransitionStep(menu, targetState)
MenuState *menu;
u8 targetState;
{
    switch (menu->step) {
    case MENU_STATE_STEP_SHOW_TEXT:
        if (currentActorTestClearFlag() != 0) {
            resQueueAttachActor(gCurrentActor, 0xB, targetState);
            menu->step++;
        }
        break;
    case MENU_STATE_STEP_AWAIT_TEXT:
        if (!(gCurrentActor->flags & 0x02000000)) {
            camResumePath();
            menu->step++;
        }
        break;
    case MENU_STATE_STEP_AWAIT_SIGNAL:
        if (currentActorTestClearFlag() != 0) {
            currentActorClearFlag();
            menu->mode = MENU_STATE_MODE_OPTIONS;
            menu->step = MENU_STATE_OPTIONS_AWARD;
        }
        break;
    }
}

extern u8 D_1000118[];
extern u8 D_20000C0[];
extern u8 D_2000180[];


Gfx *menuDrawOptionsOverlay(Gfx *glist, MenuRenderActor *actor) {
    s32 y;
    MenuState *menu = actor->menuState;
    u8 textBuf[0x28];

    gSPDisplayList(glist++, D_1000118);
    gDPSetCombineMode(glist++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    if (menu->step >= MENU_STATE_OPTIONS_FIRST_ENTRY) {
        s32 i;
        gSPMatrix(glist++, D_2000180, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
        gSPMatrix(glist++, D_20000C0, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
        gDPPipeSync(glist++);
        y = 0xF0;
        for (i = 0; i < 8; i++) {
            if (i + MENU_STATE_OPTIONS_FIRST_ENTRY == menu->step) {
                gDPSetPrimColor(glist++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
            } else {
                gDPSetPrimColor(glist++, 0, 0, 0xFF, 0xFF, 0xFF, 0x80);
            }
            glist = hudDrawScaledText(glist, 0x280, y, 0.6f, textTableGetString(0x2A, i + 3, 1));
            y += 0x3C;
        }
    } else {
        gDPSetPrimColor(glist++, 0, 0, 0xFF, 0xFF, 0xFF, actor->base.fadeValue);
        _sprintf(textBuf, "q %s", textTableGetString(0x2A, 0, 1));
        glist = textDrawStringVtx(glist, TEXT_FONT_LABEL, 0x15E, 0x190, textBuf, 1);
        _sprintf(textBuf, "b %s", textTableGetString(0x2A, 1, 1));
        glist = textDrawStringVtx(glist, TEXT_FONT_LABEL, 0x15E, 0x1F4, textBuf, 1);
        if (menu->allMedals != 0) {
            _sprintf(textBuf, "n %s", textTableGetString(0x2A, 2, 1));
            glist = textDrawStringVtx(glist, TEXT_FONT_LABEL, 0x15E, 0x258, textBuf, 1);
        }
    }
    return glist;
}

extern OSContPad *gCurrentContPad;
extern u8 gCurrentPlayerIndex;


void menuUpdateOptionsState(MenuState *menu) {
    s32 i;
    s32 changed;
    KongInventory *playerSaveData;
    s32 awardFlag;

    changed = 0;
    menuShowProgressGrid = 0;
    switch (menu->step) {
    case MENU_STATE_OPTIONS_EXITED:
    case MENU_STATE_OPTIONS_LAUNCHED:
        break;
    case MENU_STATE_OPTIONS_AWARD:
        if (listContainsS16(4) != 0) {
            playerSaveData = &gPlayerInventoryTable[0].kong[gPlayerCharacterId[0]];
            for (i = 0; i < 8; i++) {
                if (flagGet(flagGridIndex(0x1D5, i, gPlayerCharacterId[0]), 0) != 0) {
                    awardFlag = flagGridIndex(0x1FD, i, gPlayerCharacterId[0]);
                    if (flagGet(awardFlag, 0) == 0) {
                        flagSet(awardFlag, 1, 0);
                        playerSaveData->goldenBananas[i]++;
                        changed = 1;
                    }
                }
            }
            slotQueueUpdateGoldenBananaTotal(0);
        }
        if (changed != 0) {
            eepromSavePlayerData();
        }
        if (camIsCutsceneActive() == 0) {
            menu->step++;
            playerStateQueueCallback(0x55, 0, 0);
        }
        break;
    case MENU_STATE_OPTIONS_OVERLAY:
        if (gPlayerPadState[gCurrentPlayerIndex].pressedButtons & 0x8000) {
            gCurrentActor->fadeValue = 0;
            menu->step = MENU_STATE_OPTIONS_PROGRESS_GRID;
        } else {
            menu->allMedals = 1;
            for (i = 0x1FD; i < 0x225; i++) {
                if (flagGet(i, 0) == 0) {
                    menu->allMedals = 0;
                    i = 0x224;
                }
            }
            {
                u8 alpha = gCurrentActor->fadeValue;
                s32 remaining = 0xFF - alpha;
                s32 fadeStep;
                if (remaining >= 9) {
                    fadeStep = 8;
                } else {
                    fadeStep = remaining;
                }
                gCurrentActor->fadeValue = alpha + fadeStep;
            }
            renderCallbacksRegister(menuDrawOptionsOverlay, gCurrentActor, 3);
            if (gPlayerPadState[gCurrentPlayerIndex].pressedButtons & 0x4000) {
                menuExit();
                menu->step = MENU_STATE_OPTIONS_EXITED;
            } else if (menu->allMedals != 0 && (gPlayerPadState[gCurrentPlayerIndex].pressedButtons & 8)) {
                menu->step = MENU_STATE_OPTIONS_FIRST_ENTRY;
            }
        }
        break;
    case MENU_STATE_OPTIONS_PROGRESS_GRID:
        menuShowProgressGrid = 1;
        if (gPlayerPadState[gCurrentPlayerIndex].pressedButtons & 0xC000) {
            menu->step = MENU_STATE_OPTIONS_OVERLAY;
        }
        break;
    default:
        if (gPlayerPadState[gCurrentPlayerIndex].pressedButtons & 0x4000) {
            menu->step = MENU_STATE_OPTIONS_OVERLAY;
        } else {
            if (gCurrentContPad->stick_y >= 0x29 && menu->prevStickY < 0x29) {
                menu->step--;
                sfxPlayOnFreeSlot(0x2A0, 0x7FFF, 64.0f, 1.0f, 0, 0);
            }
            if (gCurrentContPad->stick_y < -0x28 && menu->prevStickY >= -0x28) {
                menu->step++;
                sfxPlayOnFreeSlot(0x2A0, 0x7FFF, 64.0f, 1.0f, 0, 0);
            }
            menu->step = ((menu->step - MENU_STATE_OPTIONS_FIRST_ENTRY) & 7) + MENU_STATE_OPTIONS_FIRST_ENTRY;
        }
        if (gPlayerPadState[gCurrentPlayerIndex].pressedButtons & 0x8000) {
            menuTransitionWithStateD(menuOptionTargetStates[menu->step - MENU_STATE_OPTIONS_FIRST_ENTRY]);
            menuReturnFromOption = 1;
            menu->step = MENU_STATE_OPTIONS_LAUNCHED;
        }
        renderCallbacksRegister(menuDrawOptionsOverlay, gCurrentActor, 3);
        break;
    }
    menu->prevStickY = gCurrentContPad->stick_y;
}


void menuProcessOptionInput(MenuState *menu) {
    switch (menu->step) {
    case MENU_STATE_STEP_SHOW_TEXT:
        if (currentActorTestClearFlag() != 0) {
            currentActorClearFlag();
            menu->step++;
            gTextNumberArg = menuCalculateBonusDuration();
            resQueueAttachActor(gCurrentActor, 0xB, 8);
        }
        break;
    case MENU_STATE_STEP_AWAIT_TEXT:
        if (!(gCurrentActor->flags & 0x02000000)) {
            camResumePath();
            menu->step++;
        }
        break;
    }
}

extern s16 gPreviousMap;


void menuDispatchAction(void) {
    s32 pad;
    s32 targetState;
    s32 pad2;
    s32 camPathIndex;
    u8 returnedFromOption;
    MenuState *menu;

    targetState = -1;
    returnedFromOption = 0;
    menu = ((MenuRenderActor *)gCurrentActor)->menuState;
    if (!(gCurrentActor->flags & 0x10)) {
        camPathIndex = 1;
        menu->medalCount = flagCountRange(0x1FD, 0x28, 0);
        menu->pendingMedals = flagGridSumRows(0x1D5, 0, 7, gPlayerCharacterId[0]);
        menu->pendingMedals -= flagGridSumRows(0x1FD, 0, 7, gPlayerCharacterId[0]);
        if (gPreviousMap != MAP_LEVEL_INTROS) {
            if (flagGet(0x174, 0) == 0) {
                menu->mode = MENU_STATE_MODE_FIRST_VISIT;
                menu->step = MENU_STATE_STEP_SHOW_TEXT;
                camPathIndex = 0;
                playerWaypointPathStartPacked(gPrimaryPlayerActor, 0, 0, 0);
                flagSet(0x174, 1, 0);
            } else if (menu->medalCount == 0x28) {
                menu->mode = MENU_STATE_MODE_ALL_AWARDED;
                menu->step = MENU_STATE_STEP_SHOW_TEXT;
            } else if (menu->pendingMedals == 0) {
                menu->mode = MENU_STATE_MODE_NONE_PENDING;
                menu->step = MENU_STATE_STEP_SHOW_TEXT;
            } else {
                menu->mode = MENU_STATE_MODE_AWARD_PENDING;
                menu->step = MENU_STATE_STEP_SHOW_TEXT;
            }
            camStartPath(0, camPathIndex, 1);
        } else {
            menu->mode = MENU_STATE_MODE_BONUS_DURATION;
            menu->step = MENU_STATE_STEP_SHOW_TEXT;
        }
        currentActorClearFlag();
        menuSpawnFallingEffect(menu);
        returnedFromOption = menuReturnFromOption;
        menuReturnFromOption = 0;
    }
    switch (menu->mode) {
    case MENU_STATE_MODE_FIRST_VISIT:
        menuMainStateStep(menu, 1);
        break;
    case MENU_STATE_MODE_AWARD_PENDING:
        menuMainStateStep(menu, 0);
        break;
    case MENU_STATE_MODE_NONE_PENDING:
        targetState = 4;
        /* fallthrough */
    case MENU_STATE_MODE_ALL_AWARDED:
        if (targetState < 0) {
            targetState = 7;
        }
        if (returnedFromOption != 0) {
            targetState = 0xB;
        }
        menuTransitionStep(menu, targetState);
        break;
    case MENU_STATE_MODE_OPTIONS:
        menuUpdateOptionsState(menu);
        break;
    case MENU_STATE_MODE_BONUS_DURATION:
        menuProcessOptionInput(menu);
        break;
    }
    behaviourFrameBegin();
    actorScriptedCommandUpdate();
    actorUpdateModelMatrix(gCurrentActor, 0);
}
extern Vtx *menuGridVtx;

void menuUpdateProgressGrid(void) {
    s16 *pSlideY;
    s32 allMedals;
    s32 vtxIndex;
    s32 row;
    s32 col;
    s32 edge;
    s32 colorIndex;

    pSlideY = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        *pSlideY = 0xF0;
        gCurrentActor->state = 0;
        menuGridMtx = heapAlloc(2 * sizeof(Mtx));
        menuFrameVtx = heapAlloc(sizeof(menuFrameVtxTemplate));
        memcpy(menuFrameVtx, menuFrameVtxTemplate, sizeof(menuFrameVtxTemplate));
        *pSlideY = -0x3E8;
        menuGridVtx = heapAlloc(0x140 * sizeof(Vtx));
        allMedals = flagCountRange(0x1FD, 0x28, 0) == 0x28;
        vtxIndex = 0;
        for (row = 0; row < 5; row++) {
            for (col = 0; col < 8; col++) {
                colorIndex = row * 9;
                for (edge = 0; edge < 4; edge++) {
                    if (allMedals != 0) {
                        colorIndex = 0x15;
                    }
                    menuGridVtx[vtxIndex].v.ob[0] = (col * 30 + 40) << 2;
                    menuGridVtx[vtxIndex].v.ob[1] = (menuGridEdgeY[edge] + row * 30 + 0x2D) << 2;
                    menuGridVtx[vtxIndex].v.ob[2] = -0xA;
                    menuGridVtx[vtxIndex].v.tc[0] = (col * 30) << 6;
                    menuGridVtx[vtxIndex].v.tc[1] = (menuGridEdgeY[edge] + row * 30) << 6;
                    menuGridVtx[vtxIndex].v.cn[0] = menuGridRowColors[colorIndex];
                    menuGridVtx[vtxIndex].v.cn[1] = menuGridRowColors[colorIndex + 1];
                    menuGridVtx[vtxIndex].v.cn[2] = menuGridRowColors[colorIndex + 2];
                    menuGridVtx[vtxIndex].v.cn[3] = 0xFF;
                    menuGridVtx[vtxIndex].v.flag = 0;
                    vtxIndex++;
                    menuGridVtx[vtxIndex].v.ob[0] = (col * 30 + 70) << 2;
                    menuGridVtx[vtxIndex].v.ob[1] = (menuGridEdgeY[edge] + row * 30 + 0x2D) << 2;
                    menuGridVtx[vtxIndex].v.ob[2] = 0x16;
                    menuGridVtx[vtxIndex].v.tc[0] = (col * 30 + 30) << 6;
                    menuGridVtx[vtxIndex].v.tc[1] = (menuGridEdgeY[edge] + row * 30) << 6;
                    menuGridVtx[vtxIndex].v.cn[0] = menuGridRowColors[colorIndex++];
                    menuGridVtx[vtxIndex].v.cn[1] = menuGridRowColors[colorIndex++];
                    menuGridVtx[vtxIndex].v.cn[2] = menuGridRowColors[colorIndex];
                    menuGridVtx[vtxIndex].v.cn[3] = 0xFF;
                    menuGridVtx[vtxIndex].v.flag = 0;
                    vtxIndex++;
                    colorIndex++;
                }
            }
        }
        menuGridRecolored = allMedals;
    }
    if (menuShowProgressGrid != 0) {
        if (*pSlideY == -0x3E8) {
            sfxPlayOnFreeSlot(0x2A3, 0x7FFF, 63.0f, 1.0f, 0, 0);
        }
        *pSlideY += 0x80;
        if (*pSlideY > 0) {
            *pSlideY = 0;
        }
    } else {
        if (*pSlideY == 0) {
            sfxPlayOnFreeSlot(0x2A3, 0x7FFF, 63.0f, 1.0f, 0, 0);
        }
        *pSlideY -= 0x80;
        if (*pSlideY < -0x3E8) {
            *pSlideY = -0x3E8;
        }
    }
    menuShowProgressGrid = 0;
    if (*pSlideY >= -0x3E7) {
        renderCallbacksRegister(menuDrawProgressGrid, gCurrentActor, 3);
    }
}

extern u8 gGfxBufferIndex;

Gfx *menuDrawProgressGrid(Gfx *g, MenuRenderActor *actor) {
    s32 pad;
    void *tex;
    s32 i;
    s32 j;
    s32 x;
    s32 y;
    s16 *pSlideY = actor->base.customState;
    Vtx *v;
    s32 k;
    f32 mf[4][4];
    s8 allCollected;

    gDPPipeSync(g++);
    gSPDisplayList(g++, D_1000118);
    gDPSetCycleType(g++, G_CYC_2CYCLE);
    gDPSetRenderMode(g++, G_RM_NOOP, G_RM_OPA_SURF2);
    gDPSetPrimColor(g++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
    gDPSetCombineMode(g++, G_CC_MODULATEIA, G_CC_MODULATEIA_PRIM2);
    gSPMatrix(g++, D_20000C0, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    guTranslateF(mf, 8.0f, *pSlideY, 0.0f);
    guMtxF2L(mf, &menuGridMtx[gGfxBufferIndex]);
    gSPMatrix(g++, &menuGridMtx[gGfxBufferIndex], G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    gDPSetTextureFilter(g++, G_TF_POINT);
    tex = texCacheFindOrLoad(0xA3);
    v = menuGridVtx;
    i = 0;
    allCollected = 1;
    for (y = 0; y < 150; y += 30, i++) {
        j = 0;
        for (x = 0; x < 240; x += 30) {
            gDPPipeSync(g++);
            if (flagGet(flagGridIndex(0x1FD, j, i), 0) != 0) {
                gDPSetPrimColor(g++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
            } else {
                allCollected = 0;
                gDPSetPrimColor(g++, 0, 0, 0, 0, 0, 0);
            }
            gDPLoadTextureTile_4b(g++, tex, G_IM_FMT_I, 240, 150, x, y, x + 30, y + 30, 0,
                                  G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            gSPVertex(g++, osVirtualToPhysical(v), 8, 0);
            gSP2Triangles(g++, 0, 1, 2, 0, 1, 3, 2, 0);
            gSP2Triangles(g++, 2, 3, 4, 0, 3, 5, 4, 0);
            gSP2Triangles(g++, 4, 5, 6, 0, 5, 7, 6, 0);
            v += 8;
            j++;
        }
    }
    gDPPipeSync(g++);
    gDPSetCycleType(g++, G_CYC_1CYCLE);
    gDPSetCombineMode(g++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(g++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
    gDPSetTextureFilter(g++, G_TF_BILERP);
    tex = texCacheFindOrLoad(0xA2);
    gDPLoadTextureBlock(g++, tex, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 32, 0, G_TX_WRAP | G_TX_NOMIRROR,
                        G_TX_WRAP | G_TX_NOMIRROR, 5, 5, G_TX_NOLOD, G_TX_NOLOD);
    gSPVertex(g++, osVirtualToPhysical(menuFrameVtx), 20, 0);
    gSP2Triangles(g++, 0, 1, 2, 0, 0, 2, 3, 0);
    gSP2Triangles(g++, 4, 5, 6, 0, 4, 6, 7, 0);
    gSP2Triangles(g++, 8, 9, 10, 0, 8, 10, 11, 0);
    gSP2Triangles(g++, 12, 13, 14, 0, 12, 14, 15, 0);
    gDPPipeSync(g++);
    if (allCollected != 0 && (gFrameCounter & 0x1F) < 20) {
        tex = texCacheFindOrLoad(0x44);
        gDPSetPrimColor(g++, 0, 0, 0, 0xFF, 0, 0xFF);
        gDPSetRenderMode(g++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        gDPLoadTextureBlock(g++, tex, G_IM_FMT_IA, G_IM_SIZ_8b, 64, 64, 0, G_TX_WRAP | G_TX_NOMIRROR,
                            G_TX_WRAP | G_TX_NOMIRROR, 6, 6, G_TX_NOLOD, G_TX_NOLOD);
        gSP2Triangles(g++, 16, 17, 18, 0, 16, 18, 19, 0);
        if (menuGridRecolored == 0) {
            for (k = 0; k < 0x140; k++) {
                menuGridVtx[k].v.cn[0] = 0;
                menuGridVtx[k].v.cn[1] = 0xFF;
                menuGridVtx[k].v.cn[2] = 0xFF;
            }
            menuGridRecolored = 1;
        }
    }
    gSPMatrix(g++, D_2000180, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    return g;
}

void menuProgressGridNoop(void) {
}
