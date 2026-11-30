#include "common.h"
#include "actor.h"
#include "sched.h"
#include "proto/boot/3D20_sprintf.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/103AB0_view_effects.h"
#include "proto/global/104F0_eeprom.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/117190_menu_transition.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/17B40_float_ceil.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2DE90_screen_wipe.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/ACDC0_pause_menu.h"
#include "proto/global/CC800_player_setup.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/F9450_grid_nodes.h"
#include "proto/global/FCCD0_slot_queue.h"

enum PauseIconKind {
    PAUSE_ICON_FADE = 0,
    PAUSE_ICON_FLY_IN = 1,
    PAUSE_ICON_FLY_IN_CAROUSEL = 2,
    PAUSE_ICON_ORBIT = 3,
    PAUSE_ICON_GROW_FADE = 4,
    PAUSE_ICON_ORBIT_SHADED = 5,
    PAUSE_ICON_WANDER = 6,
    PAUSE_ICON_FLY_IN_BOB = 7,
    PAUSE_ICON_ORBIT_BOB = 8,
    PAUSE_ICON_FLY_IN_BOB_MIRRORED = 9,
    PAUSE_ICON_CAROUSEL_SLOT = 10,
    PAUSE_ICON_LABEL_LEFT = 11,
    PAUSE_ICON_LABEL_RIGHT = 12,
    PAUSE_ICON_CHECK_FLY_IN = 13,
    PAUSE_ICON_CHECK_ORBIT = 14,
    PAUSE_ICON_ORBIT_PULSE = 15
};

enum PauseCounterFormat {
    PAUSE_COUNTER_PLAIN = 0,
    PAUSE_COUNTER_TWO_DIGIT = 1,
    PAUSE_COUNTER_CENTERED = 2
};

typedef struct HudTextEntry {
    /* 0x00 */ f32 flyX;
    /* 0x04 */ f32 flyY;
    /* 0x08 */ s16 x;
    /* 0x0A */ s16 y;
    /* 0x0C */ s16 offsetX;
    /* 0x0E */ s16 offsetY;
    /* 0x10 */ s8 style;
    /* 0x11 */ u8 text[7];
} HudTextEntry; // size = 0x18

typedef struct HudTextList {
    /* 0x00 */ HudTextEntry entries[10];
} HudTextList; // size = 0xF0

enum PausePage {
    PAUSE_PAGE_INVENTORY = 0,
    PAUSE_PAGE_KONG_LEVEL = 1,
    PAUSE_PAGE_LEVEL_TOTALS = 2,
    PAUSE_PAGE_COLLECTIBLE_TOTALS = 3
};

typedef struct HudEntry {
    /* 0x00 */ f32 fade;
    /* 0x04 */ f32 carouselProgress;
    /* 0x08 */ s16 worldIndex[2];
    /* 0x0C */ s16 slideY[2];
    /* 0x10 */ s16 carouselAngle;
    /* 0x12 */ s8 page;
    /* 0x13 */ s8 nextPage;
    /* 0x14 */ s8 kong;
    /* 0x15 */ s8 buffer;
    /* 0x16 */ s8 fadeDir;
    /* 0x17 */ s8 menuRow;
    /* 0x18 */ u8 saved;
} HudEntry;


extern Gfx D_1000118;
extern Mtx D_2000180;
extern Mtx D_20000C0;

extern HudTextList *sPauseTextLists[2];
extern s8 sPauseTextCounts[2];
extern Actor *gCurrentActor;
extern Actor *gSpawnedActor;
extern Actor *gPrimaryPlayerActor;
extern u8 **sPauseMenuStrings;
extern u8 **sPauseLevelNames;
extern s8 sPauseIconList;
extern u8 sPauseCounterTextWidth;
extern f32 sPauseLevelLabelHalfWidth;
extern s8 sPauseBumpStep;
extern s8 sPauseLastLevelSlot;
extern s16 D_807FC82A;
extern s16 D_807FC838;
extern s16 gWorldClearedFlags[];
extern s16 gKongUnlockFlags[];
extern s8 gPauseMenuMode;
extern s8 sPauseKongUnlocked[5];
extern s32 gCurrentMap;
extern s8 sPauseStickHeld;
extern s8 gPausingPlayer;
extern PlayerStruct *gPlayerSlots;
extern s8 gMpWinnerIndex;

f32 sqrtf(f32);

extern const char sLevelNameJungle[], sLevelNameTemple[], sLevelNameToy[], sLevelNameWreck[], sLevelNameForest[], sLevelNameCrystal[], sLevelNameSpooky[];
extern const char sLevelNameWorld[], sLevelNameHideout[], sLevelNameBonus[], sLevelNameMulti[], sLevelNameStory[], sLevelNameTest[], sLevelNameShared[];
extern EffectGridAsset gEffectSpriteDkHead, gEffectSpriteDiddyHead, gEffectSpriteLankyHead, gEffectSpriteTinyHead, gEffectSpriteChunkyHead;

const char *sLevelNames[14] = {
    sLevelNameJungle, sLevelNameTemple, sLevelNameToy, sLevelNameWreck, sLevelNameForest, sLevelNameCrystal, sLevelNameSpooky,
    sLevelNameWorld, sLevelNameHideout, sLevelNameBonus, sLevelNameMulti, sLevelNameStory, sLevelNameTest, sLevelNameShared,
};
void *gKongIconSprites[5] = { &gEffectSpriteDkHead, &gEffectSpriteDiddyHead, &gEffectSpriteLankyHead, &gEffectSpriteTinyHead, &gEffectSpriteChunkyHead };
s8 sPauseBumpStep = 0;
s8 sPauseKongUnlocked[5] = { 1, 1, 0, 0, 0 };
// counts 0..13 while the kong carousel page renders (never read in C; its period is the length of sPausePulseTable)
s8 sPauseCarouselFrame = 0;
u8 sPausePulseTable[14] = { 0, 1, 2, 3, 4, 5, 6, 7, 6, 5, 4, 3, 2, 1 };
// rgb(a) tint of the locked kong icons on the carousel, per kong
u8 sPauseKongColors[5][4] = {
    { 0xFF, 0x00, 0x00, 0xFF }, { 0xFF, 0x00, 0x00, 0xFF }, { 0x16, 0x99, 0xFF, 0xFF },
    { 0xB0, 0x45, 0xFF, 0xFF }, { 0x41, 0xFF, 0x25, 0xFF },
};
// level index shown at each pause page slot: Isles (7), the seven worlds (0..6), Helm (8)
s8 sPauseLevelOrder[9] = { 7, 0, 1, 2, 3, 4, 5, 6, 8 };
// totals page: the maximum shown beside each gPauseCollectibleCounts[] entry
s16 sPauseCollectibleTotals[10] = { 0xC8, 0xA, 8, 0x28, 1, 0x14, 1, 0x28, 1, 0 };
s8 sPauseMenuOpened = 0;
f32 sPauseBumpFade[8] = { 0.0f, -0.02f, 0.04f, -0.04f, 0.06f, 0.06f, -0.06f, -0.06f };
// Two per-kong tables in one object (a separate s16[5] would start 4-aligned at 0xD0, not 0xCE); 478F0, FCCD0,
// menu/3E10 and hudPauseMenuRefreshTotals read unlockFlag through it (the last two with a cursor at &unlockFlag[2], Q1372).
PauseKongTables sPauseKongTables = { { 0, 0x333, 0x666, 0x999, 0xCCC }, { 0, 6, 0x46, 0x42, 0x75 } };
// battle crown flag per level index (0..8); [9] is the Isles' second crown
s16 sPauseCrownFlags[10] = { 0x261, 0x262, 0x263, 0x264, 0x265, 0x268, 0x269, 0x266, 0x26A, 0x267 };
s8 gPauseMenuMode = 0;
s8 sPauseLastLevelSlot = 0;

s32 hudFindLevelSlot(s8 levelId) {
    s32 i;

    for (i = 0; i < 9; i++) {
        if (levelId == sPauseLevelOrder[i]) {
            return i;
        }
    }
    return 0;
}


extern OSContPad *gCurrentContPad;
extern u8 gSaveIconTimer;
extern s32 gMapPauseCount;
extern u8 gCurrentWorldId;
extern f32 sPauseBaseCamY;
extern s8 sPauseMenuOpened;
extern f32 sPauseBumpFade[];
extern s8 sPauseCarouselKong;
extern s16 sPauseCarouselTurnDelta;
extern f32 sPauseCarouselTimer;
extern s8 sPauseCarouselIndex;
extern s8 sPauseCarouselTarget;
extern s16 sPauseCarouselSpacing;
extern s8 sPauseCarouselCount;
extern s8 sPauseExitRequested;


void hudPauseMenuUpdate(void) {
    static s8 sPauseSaveCooldown = 0;
    HudEntry *hud;
    s32 i;
    s32 diff;
    s32 flag;
    s32 moved;
    s32 buttons;
    s8 x;
    s8 stickY;
    s32 hubWorld;
    s32 step;
    s32 credits;

    hud = gCurrentActor->customState;
    switch (gCurrentMap) {
        case MAP_JUNGLE_JAPES_MINECART:
        case MAP_ANGRY_AZTEC_RACE:
        case MAP_FRANTIC_FACTORY_RACE:
        case MAP_GLOOMY_GALLEON_RACE:
        case MAP_FUNGI_FOREST_MINECART:
        case MAP_CRYSTAL_CAVES_RACE:
        case MAP_CREEPY_CASTLE_MINECART:
        case MAP_CREEPY_CASTLE_RACE:
            gPauseMenuMode = 1;
            break;
        default:
            if (mapGetWorldIndex(gCurrentMap) == 9 || (gGlobalOverlayFlags & 0x10000000)) {
                gPauseMenuMode = 2;
            } else {
                gPauseMenuMode = 0;
            }
            break;
    }
    if (!(gCurrentActor->flags & 0x10)) {
        sPauseMenuStrings = heapAlloc(0x6C);
        for (i = 0; i < 0x1B; i++) {
            sPauseMenuStrings[i] = textTableGetString(0x24, i, 0);
        }
        sPauseLevelNames = heapAlloc(0x24);
        for (i = 0; i < 9; i++) {
            sPauseLevelNames[i] = textTableGetString(0x23, i, 0);
        }
        gMapPauseCount++;
        sPauseBaseCamY = gPlayerSlots->camY;
        sPauseSaveCooldown = 0;
        sPauseExitRequested = 0;
        sPauseMenuOpened = 1;
        sPauseLastLevelSlot = 7;
        while (sPauseLastLevelSlot >= 0 && flagGet(sPauseLastLevelSlot + 0x1C5, 0) == 0) {
            sPauseLastLevelSlot--;
        }
        sPauseLastLevelSlot++;
        hud->page = PAUSE_PAGE_INVENTORY;
        hud->menuRow = 0;
        hud->fadeDir = -1;
        hud->fade = 1.0f;
        hud->carouselProgress = 0.0f;
        hud->kong = playerGetResolvedKongId(0);
        hubWorld = mapGetHubWorldIndex(gCurrentWorldId, 1);
        hud->worldIndex[0] = hudFindLevelSlot(hubWorld);
        if (sPauseLastLevelSlot < hud->worldIndex[0]) {
            hud->worldIndex[0] = 0;
        }
        hud->worldIndex[1] = hud->worldIndex[0];
        hud->slideY[0] = 0;
        hud->slideY[1] = 0xF0;
        hud->buffer = 0;
        hud->carouselAngle = sPauseKongTables.carouselAngle[hud->kong];
        sPauseCarouselKong = hud->kong;
        sPauseCarouselTurnDelta = 0;
        sPauseCarouselTimer = 0.0f;
        sPauseLevelLabelHalfWidth = 0.0f;
        sPauseCarouselTarget = sPauseCarouselIndex = 0;
        sPauseTextLists[0] = heapAlloc(sizeof(HudTextList) * 2);
        sPauseTextLists[1] = sPauseTextLists[0] + 1;
        sPauseTextCounts[0] = 0;
        sPauseTextCounts[1] = 0;
        sPauseBumpStep = 0;
        sPauseStickHeld = 1;
        hudPauseMenuRefreshTotals();
        hudPauseMenuBuildPage(hud, 0);
        gGlobalPauseFlags &= 0xFFFEFFCF;
        screenWipeStart(SCREEN_WIPE_BLUR);
    }
    if (hud->fade == 0.0f && sPauseExitRequested == 0) {
        moved = hud->worldIndex[hud->buffer] != hud->worldIndex[1 - hud->buffer];
        buttons = *gPlayerSlots->pressedButtonsPtr;
        if (moved == 0 && hud->carouselProgress == 0.0f && sPauseCarouselIndex == sPauseCarouselTarget) {
            if (buttons & 0x5000) {
                sfxPlayOnFreeSlot(0x2C9, 0x7FFF, 63.0f, 1.0f, 0, 0);
                if (hud->page == PAUSE_PAGE_INVENTORY && hud->menuRow == 3) {
                    hud->menuRow = 2;
                } else {
                    hud->fadeDir = 1;
                    hud->nextPage = -1;
                }
                buttons = 0;
            }
            if (gPauseCollectibleCounts[0] > 0) {
                flag = 0;
                if (buttons & 0x10) {
                    hud->nextPage = hud->page + 1;
                    if (hud->nextPage >= 4) {
                        hud->nextPage = 0;
                    }
                    flag = 1;
                } else if (buttons & 0x2000) {
                    hud->nextPage--;
                    if (hud->nextPage < 0) {
                        hud->nextPage = 3;
                    }
                    flag = 1;
                }
                if (flag != 0) {
                    hud->fadeDir = 1;
                    sPauseBumpStep = 0;
                    buttons = 0;
                    sfxPlayOnFreeSlot(0x2C9, 0x7FFF, 63.0f, 1.0f, 0, 0);
                }
            }
        }
        switch (hud->page) {
            case PAUSE_PAGE_INVENTORY:
                if (hud->menuRow != 3) {
                    stickY = gCurrentContPad->stick_y;
                    if (stickY < -0x32) {
                        if (sPauseStickHeld == 0) {
                            hud->menuRow++;
                            buttons = 0;
                            if (hud->menuRow >= 3) {
                                hud->menuRow = 0;
                            }
                            sfxPlayOnFreeSlot(0x2A0, 0x7FFF, 63.0f, 1.0f, 0, 0);
                        }
                        sPauseStickHeld = 1;
                    } else if (stickY >= 0x33) {
                        if (sPauseStickHeld == 0) {
                            hud->menuRow--;
                            buttons = 0;
                            if (hud->menuRow < 0) {
                                hud->menuRow = 2;
                            }
                            sfxPlayOnFreeSlot(0x2A0, 0x7FFF, 63.0f, 1.0f, 0, 0);
                        }
                        sPauseStickHeld = 1;
                    } else {
                        sPauseStickHeld = 0;
                    }
                    if (buttons & 0x8000) {
                        if (hud->menuRow == 2) {
                            hud->menuRow = 3;
                        } else if (hud->menuRow == 1) {
                            if (gPauseMenuMode != 0) {
                                mapRequestTransition(gCurrentMap, 0);
                            } else if (hud->saved == 0) {
                                eepromSavePlayerData();
                                hud->saved = 1;
                            } else if (sPauseSaveCooldown == 0) {
                                sfxPlayOnFreeSlot(0x23C, 0x7FFF, 63.0f, 1.0f, 0, 0);
                                sPauseSaveCooldown = 0x2D;
                            }
                        } else {
                            hud->fadeDir = 1;
                            hud->nextPage = -1;
                        }
                    }
                } else if (buttons & 0x8000) {
                    hubWorld = mapGetHubWorldIndex(gCurrentWorldId, 1);
                    credits = hubWorld == 8 && menuGetTimerFlag() != 0;
                    sPauseExitRequested = 1;
                    if (gPauseMenuMode == 0 && hubWorld != 7 && hubWorld != 0xD && hubWorld != 9 && credits == 0) {
                        if (hubWorld == 0xA) {
                            menuReturnToTitle();
                        } else if (mapIsLobby(gCurrentMap) == 0) {
                            if ((gGlobalOverlayFlags & 1) && hubWorld == 8) {
                                flagSet(0x5C, 1, 2);
                                mapRequestTransition(MAP_DK_ISLES, 0xC);
                            } else if ((gGlobalOverlayFlags & 1) && gCurrentMap != 0x3C) {
                                mapRequestTransition(MAP_TROFF_N_SCOFF, 2);
                            } else {
                                mapTransitionToWorldHub(hubWorld);
                            }
                        }
                    } else if (gPauseMenuMode != 0) {
                        if (gPauseMenuMode == 2) {
                            mapTransitionToPreviousOrExit();
                        } else {
                            mapCheckAutoTransition();
                        }
                    } else if (hubWorld == 7 || credits != 0) {
                        menuResetAndTransitionToCredits();
                    }
                }
                break;
            case PAUSE_PAGE_KONG_LEVEL:
                hud->carouselAngle = sPauseKongTables.carouselAngle[sPauseCarouselKong] + (s16)(sPauseCarouselTimer * 0.5f * sPauseCarouselTurnDelta);
                hud->carouselAngle &= 0xFFF;
                if (sPauseCarouselTimer == 0.0f) {
                    sPauseCarouselTurnDelta = 0;
                    if (moved == 0) {
                        x = gCurrentContPad->stick_x;
                        if (x < -0x28) {
                            do {
                                sPauseCarouselTurnDelta -= 0x333;
                                sPauseCarouselKong += 1;
                                if (sPauseCarouselKong >= 5) {
                                    sPauseCarouselKong = 0;
                                }
                            } while (sPauseKongUnlocked[sPauseCarouselKong] == 0);
                        } else if (x >= 0x29) {
                            do {
                                sPauseCarouselTurnDelta += 0x333;
                                sPauseCarouselKong -= 1;
                                if (sPauseCarouselKong < 0) {
                                    sPauseCarouselKong = 4;
                                }
                            } while (sPauseKongUnlocked[sPauseCarouselKong] == 0);
                        }
                        if (sPauseCarouselKong != hud->kong) {
                            sPauseCarouselTimer = 2.0f;
                            sfxPlayOnFreeSlot(0x2C9, 0x7FFF, 63.0f, 1.0f, 0, 0);
                        }
                    }
                } else {
                    sPauseCarouselTimer -= 0.125f;
                    if (sPauseCarouselTimer < 0.0f) {
                        sPauseCarouselTimer = 0.0f;
                    }
                    hud->carouselProgress = sPauseCarouselTimer - 1.0f;
                    if (hud->carouselProgress < 0.0f) {
                        hud->carouselProgress = -hud->carouselProgress;
                    }
                    hud->carouselProgress = 1.0f - hud->carouselProgress;
                    hud->carouselProgress *= 1.3f;
                    if (hud->carouselProgress > 1.2f && sPauseCarouselKong != hud->kong) {
                        hud->kong = sPauseCarouselKong;
                        sfxPlayOnFreeSlot(0x2C9, 0x7FFF, 63.0f, 1.25f, 0, 0);
                        hudPauseMenuBuildPage(hud, 1);
                    }
                    if (sPauseCarouselKong == hud->kong && hud->carouselProgress > 1.0f) {
                        hud->carouselProgress = 1.0f;
                    }
                }
                hudPauseMenuSlidePage(hud, moved, buttons);
                break;
            case PAUSE_PAGE_LEVEL_TOTALS:
                hud->carouselAngle += 0x28;
                hud->carouselAngle &= 0xFFF;
                hudPauseMenuSlidePage(hud, moved, buttons);
                break;
            case PAUSE_PAGE_COLLECTIBLE_TOTALS:
                diff = step = -mathAngleSignedDistance(sPauseCarouselTarget * sPauseCarouselSpacing, hud->carouselAngle);
                flag = sPauseCarouselSpacing / 10; // FAKE: step limit reuses flag (a0, move a0,t5 at 0xc94); a dedicated s32 limit local grows frame 0x58->0x60 (credits holds the freed word)
                if (diff > 0) {
                    if (flag < diff) {
                        step = flag;
                    }
                    hud->carouselAngle += step;
                } else if (diff < 0) {
                    if (diff < -flag) {
                        step = -flag;
                    }
                    hud->carouselAngle += step;
                } else {
                    flag = 0;
                    x = gCurrentContPad->stick_x;
                    if (x < -0x28) {
                        sPauseCarouselTarget += 1;
                        if (sPauseCarouselTarget >= sPauseCarouselCount) {
                            sPauseCarouselTarget = 0;
                        }
                        flag = 1;
                    } else if (x >= 0x29) {
                        sPauseCarouselTarget -= 1;
                        if (sPauseCarouselTarget < 0) {
                            sPauseCarouselTarget = sPauseCarouselCount - 1;
                        }
                        flag = 1;
                    }
                    if (flag != 0 && sPauseCarouselTarget != sPauseCarouselIndex) {
                        sfxPlayOnFreeSlot(0x2C9, 0x7FFF, 63.0f, 1.0f, 0, 0);
                    }
                }
                hud->carouselAngle &= 0xFFF;
                flag = sPauseCarouselSpacing >> 1; // FAKE: half span reuses flag (a0, move a0,t9 at 0xdc0); a dedicated s32 half local grows frame 0x58->0x60 (credits holds the freed word)
                if (diff < 0) {
                    diff = -diff;
                }
                diff -= flag;
                if (diff < 0) {
                    diff = -diff;
                }
                if (flag < diff) {
                    diff = flag;
                }
                diff = flag - diff;
                hud->carouselProgress = diff / (f32)((f32)flag * 0.9);
                if (hud->carouselProgress > 1.0f && sPauseCarouselTarget != sPauseCarouselIndex) {
                    sPauseCarouselIndex = sPauseCarouselTarget;
                }
                break;
        }
    }
    if (hud->fadeDir == 1) {
        hud->fade += 0.13f;
        if (hud->fade > 1.3f) {
            hud->fade = 1.0f;
            if (hud->nextPage == -1) {
                hudFreeBuffers();
            } else {
                hud->page = hud->nextPage;
                hud->fadeDir = -1;
                hudPauseMenuBuildPage(hud, 0);
                sfxPlayOnFreeSlot(0x2C9, 0x7FFF, 63.0f, 1.25f, 0, 0);
            }
        }
    } else if (hud->fade > 0.0f && sPauseBumpStep == 0) {
        hud->fade -= 0.2f;
        if (hud->fade < 0.0f) {
            hud->fade = 0.0f;
            sPauseBumpStep = 3;
            sfxPlayOnFreeSlot(0x3C, 0x7FFF, 63.0f, 1.0f, 0, 0);
        }
    }
    sPauseSaveCooldown--;
    if (sPauseSaveCooldown < 0) {
        sPauseSaveCooldown = 0;
    }
    if (gSaveIconTimer == 0x1C) {
        sfxPlayOnFreeSlot(0x23C, 0x7FFF, 63.0f, 1.0f, 0, 0);
    }
    if (sPauseBumpStep != 0) {
        sPauseBumpStep -= 1;
        hud->fade = sPauseBumpFade[sPauseBumpStep];
        gPlayerSlots->camY = sPauseBaseCamY + hud->fade * 100.0;
    }
    renderCallbacksRegister(hudDrawDimOverlay, gCurrentActor, 1);
    renderCallbacksRegister(hudPauseMenuRender, gCurrentActor, 5);
}


void hudFreeBuffers(void) {
    s32 i;
    PlayerState *ps;

    ps = gPrimaryPlayerActor->customState;
    gGlobalPauseFlags |= 0x40;
    if (!(ps->stateFlags & 0x20000000)) {
        gGlobalPauseFlags |= 0x10030;
    }
    heapFree(sPauseTextLists[0]);
    sPauseTextLists[0] = NULL;
    sPauseTextLists[1] = NULL;
    sPauseTextCounts[0] = 0;
    sPauseTextCounts[1] = 0;
    for (i = 0; i < 0x1B; i++) {
        heapFreeDeferred(sPauseMenuStrings[i]);
    }
    heapFreeDeferred(sPauseMenuStrings);
    for (i = 0; i < 9; i++) {
        heapFreeDeferred(sPauseLevelNames[i]);
    }
    heapFreeDeferred(sPauseLevelNames);
}

Gfx *hudSetupTextState(Gfx *dl) {
    gSPDisplayList(dl++, &D_1000118);
    gSPMatrix(dl++, &D_2000180, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPMatrix(dl++, &D_20000C0, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gDPPipeSync(dl++);
    gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
    gDPSetCombineMode(dl++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    return dl;
}

const char sLevelNameJungle[7] = "JUNGLE";
const char sLevelNameTemple[7] = "TEMPLE";
const char sLevelNameToy[4] = "TOY";
const char sLevelNameWreck[6] = "WRECK";
const char sLevelNameForest[7] = "FOREST";
const char sLevelNameCrystal[8] = "CRYSTAL";
const char sLevelNameSpooky[7] = "SPOOKY";
const char sLevelNameWorld[6] = "WORLD";
const char sLevelNameHideout[8] = "HIDEOUT";
const char sLevelNameBonus[6] = "BONUS";
const char sLevelNameMulti[6] = "MULTI";
const char sLevelNameStory[6] = "STORY";
const char sLevelNameTest[5] = "TEST";
const char sLevelNameShared[7] = "SHARED";


extern u8 gCurrentWorldId;
extern s8 sPauseCollectibleSlots[];
extern f32 sPauseCarouselSlotX[];
extern f32 sPauseCarouselSlotY[];
extern f32 sPauseCarouselSlotScale[];

Gfx *hudPauseMenuRender(Gfx *dl, Actor *actor) {
    u8 buf[0x40];
    HudEntry *hud;
    s16 j;
    s16 i;
    s16 y;
    s16 slotDy;
    s32 off;
    s32 slot;
    HudTextList *it;
    PlayerInventory *tab;
    Gfx *ret;
    Gfx *list;
    s32 hubWorld;
    s16 ang;
    s16 alpha;
    s16 y0;
    s8 pips;
    u8 centerX;
    f32 fa;
    f32 fb;
    f32 fc;
    f32 fd;
    f32 fadeInput0 = 0.0f; // FAKE: dead initializer; first appearance orders fadeInput0 ahead of fadeInput4 for uopt colouring (Q0584)
    f32 fadeInput4;
    s32 cnt;

    hud = actor->customState;
    tab = gPlayerInventoryTable;
    hubWorld = mapGetHubWorldIndex(gCurrentWorldId, 1);
    list = heapAlloc(0x1F40);
    heapFreeDeferred(list);
    gSPDisplayList(dl++, list);
    ret = dl;
    dl = hudSetupTextState(list);
    for (i = 0; i < 2; i++) {
        it = sPauseTextLists[i];
        if (it != NULL) {
            for (j = 0; j < sPauseTextCounts[i]; j++) {
                fa = hud->fade;
                if ((it->entries + j)->style == 2) {
                    fa += hud->carouselProgress;
                }
                off = (it->entries + j)->x; // FAKE: (it->entries + j)->f member-access spelling (all 8 reads in this loop) keeps mul.s $f8,$f0,$f6 at 0x131c and lh t6,12(v0) at 0x132c; it->entries[j] flips the mul.s operands and rotates the loop-1 ring (272) (Q0816)
                y = (it->entries + j)->y;
                off = (u16)(off * 4) + (s16)(s64)(s32)(fa * (it->entries + j)->flyX); // FAKE: narrow through a 64-bit pair to preserve the ugen scratch-register order.
                y *= 4;
                y += (u16)(s32)(fa * (it->entries + j)->flyY); // FAKE: no-op (u16) (y is s16) keeps mfc1 t4 / addu t9,t7,t4 at 0x1350/0x1358 in the ugen scratch ring
                off = (s16)((u32)off + (it->entries + j)->offsetX * 4); // FAKE: no-op (u32)off orders addu t8,s0,t7 at 0x1364; the (s16) store gives its move s0,t8 (Q0374)
                y += (it->entries + j)->offsetY * 4;
                y += hud->slideY[i] * 4;
                dl = textDrawStringVtx(dl, TEXT_FONT_LABEL, off, y, (it->entries + j)->text, 1);
            }
        }
    }

    if (list == NULL) {} // FAKE: keeps list in memory
    switch (hud->page) {
        case PAUSE_PAGE_INVENTORY:
            centerX = tab->melons * 0x34 - 0x34;
            pips = tab->health;
            y0 = 0xA0;
            y0 -= (s16)(y0 * 2 * hud->fade);
            for (j = 0; j < tab->melons; j++) {
                s32 off;
                f32 fa;
                f32 fc;
                f32 fd;
                f32 fe;
                f32 fh;
                s16 y;
                fb = centerX;
                off = (j << 10) + gFrameCounter * 200;
                ang = off;
                fa = mathSinF(ang) * 0.3f + 3.0f;
                fc = mathSinF(off + 0x800) * 0.3f + 3.0f;
                fd = mathSinF((off >> 1) + 0x200) * 10.0f;
                fe = mathSinF(ang);
                fa *= 0.75f;
                fd *= 0.75f;
                fc *= 0.75f;
                fe = (fe * 0.5f + 0.5f) * 30.0f * 0.75f;
                gDPPipeSync(dl++);
                gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, 0x50);
                y = (j * 0x69 + 0x280) + fd - fb;
                fh = -fc;
                dl = renderRotatedSprite(dl, 0x5D, 0, 2, 0x30, 0x2A, y, y0 + (s16)fe, fa, fh, 0, 0.0f);
                gDPPipeSync(dl++);
                gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
                if (pips > 0) {
                    s32 m;
                    if (pips - 1 < 3) {
                        m = pips - 1;
                    } else {
                        m = 3;
                    }
                    dl = renderRotatedSprite(dl, m + 0x5A, 0, 2, 0x30, 0x2A, y, y0 + fe, fa, fh, 0, 0.0f);
                }
                if (pips - 4 < 0) {
                    pips = 0;
                } else {
                    pips -= 4;
                }
            }
            gDPPipeSync(dl++);
            y = 0x198;
            alpha = (1.0f - hud->fade) * 255.0f;
            if (alpha < 0) {
                alpha = 0;
            }
            if (alpha >= 0x100) {
                alpha = 0xFF;
            }
            if (hud->menuRow != 3) {
                for (j = 0; j < 3; j++) {
                    if (j == hud->menuRow) {
                        gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, alpha);
                    } else {
                        gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, alpha >> 1);
                    }
                    if (j == 2 && (hubWorld == 7 || (hubWorld == 8 && menuGetTimerFlag() != 0 && gPauseMenuMode == 0))) {
                        j++;
                    }
                    i = j; // ORIG: i's own home 0x158(sp) holds the string index (sh at 0x1858/0x186c/0x1894); a dedicated local gives 228
                    if (j == 1 && gPauseMenuMode != 0) {
                        i = 4;
                    }
                    if (i == 2 && gPauseMenuMode != 0) {
                        i = 5;
                    }
                    dl = hudDrawScaledText(dl, 0x280, y, 0.7f, sPauseMenuStrings[i]);
                    y += 0x44;
                }
            } else {
                gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, alpha);
                dl = hudDrawScaledText(dl, 0x280, 0x198, 0.7f, sPauseMenuStrings[7]);
                _sprintf(buf, "q %s", sPauseMenuStrings[16]);
                dl = hudDrawScaledText(dl, 0x280, 0x1E8, 1.0, buf);
                _sprintf(buf, "b %s", sPauseMenuStrings[17]);
                dl = hudDrawScaledText(dl, 0x280, 0x238, 1.0, buf);
            }
            break;
        case PAUSE_PAGE_KONG_LEVEL:
            for (i = 0; i < 2; i++) {
                s32 angv;
                s32 slide;
                slide = hud->slideY[i] * 4;
                angv = -hud->carouselAngle;
                fa = 1.0f - hud->fade; // FAKE: reuses the loop-1 fly-in factor fa ($f0, lwc1 at 0x12f0) for the case-1 carousel scale ($f0, sub.s at 0x19e4); its home sp+0x12C is never stored; a dedicated f32 adds a frame word (0x1A0 -> 0x1A8, homes +8) and matches only in a dropped local slot (the slotBase word, now slot)
                if (slide < 0x3B6 && slide >= -0x3B5) {
                    if (fa > 0.05f) {
                        f32 fe;
                        f32 ff;
                        s16 sa;
                        s16 yy;
                        fb = 180.0f * fa; // FAKE: reuses the case-0 melon-row centre fb (temp spill sp+0xA8 at 0x14b0) for the carousel radius ($f20, mul.s at 0x1a18); its home sp+0x128 is never stored; a dedicated f32 adds a frame word (0x1A0 -> 0x1A8) and matches only in the slotBase word
                        fa *= 3.0f;
                        fc = 32.0f * fa;
                        fc = 480.0f + fc;
                        fd = 6.0f * fa; // FAKE: reuses the fade-max fd of cases 1/2 ($f0, mov.s at 0x1bf4/0x1bf8) for the slot x offset ($f24, mul.s at 0x1a4c); its home sp+0x120 is never stored; a dedicated f32 adds a frame word (0x1A0 -> 0x1A8) and matches only in the slotBase word
                        fe = 30.0f * fa;
                        ff = fa * 1.33;
                        for (j = 0; j < 5; j++) {
                            sa = angv;
                            yy = mathSinF(sa) * fb;
                            yy += 0x280;
                            slotDy = mathCosF(sa) * fb;
                            yy += 0x20;
                            slot = j + i * 5;
                            sPauseCarouselSlotX[slot] = yy - fd;
                            sPauseCarouselSlotY[slot] = (s16)((s16)(fc - slotDy) + slide) - fe;
                            sPauseCarouselSlotScale[slot] = ff;
                            if (sPauseKongUnlocked[j] != 0) {
                                sPauseCarouselSlotScale[slot] *= 0.75;
                            }
                            angv += 0x333;
                        }
                        gDPPipeSync(dl++);
                    }
                    dl = hudDrawItemLabel(dl, hud, i);
                }
                if (hud->worldIndex[i] != 8) {
                    fd = (hud->carouselProgress < hud->fade) ? hud->fade : hud->carouselProgress;
                    fc = 780.0f;
                    if (slide == 0) {
                        fc += fd * 400.0;
                    }
                    j = tab->kong[hud->kong].goldenBananas[sPauseLevelOrder[hud->worldIndex[i]]]; // FAKE: reuses the loop index j for the golden-banana count; a dedicated s16 local or the read inlined into hudDrawCountPair fails fdiff
                    dl = hudDrawCountPair(0x2A8, slide + fc, j, 5, dl, 0, 0.8f);
                }
            }
            sPauseCarouselFrame++;
            if (sPauseCarouselFrame >= 0xE) {
                sPauseCarouselFrame = 0;
            }
            break;
        case PAUSE_PAGE_LEVEL_TOTALS:
            for (i = 0; i < 2; i++) {
                off = hud->slideY[i] * 4; // FAKE: reuses the loop-1 x local off ($s0) for the case-2 slide; a dedicated s32 slide (block or function scope, shared with case 1, or in the slotBase word) re-colours loop 1 (lh v1,8(v0) for lh s0,8(v0) at 0x1318, list in s8): 66-213
                if (off < 0x3B6 && off >= -0x3B5) {
                    dl = hudDrawItemLabel(dl, hud, i);
                }
                cnt = 0;
                for (j = 0; j < 5; j++) {
                    cnt += tab->kong[j].goldenBananas[sPauseLevelOrder[hud->worldIndex[i]]];
                }
                if (hud->worldIndex[i] != 8) {
                    fadeInput4 = hud->carouselProgress;
                    fadeInput0 = hud->fade;
                    if (fadeInput4 < fadeInput0) {
                        fd = fadeInput0;
                    } else {
                        fd = fadeInput4;
                    }
                    fc = 780.0f;
                    if (off == 0) {
                        fc += fd * 400.0;
                    }
                    dl = hudDrawCountPair(0x2B0, off + fc, cnt, 0x19, dl, 0, 0.8f);
                }
            }
            break;
        case PAUSE_PAGE_COLLECTIBLE_TOTALS:
            dl = hudDrawScaledText(hudDrawScaledText(dl, 0x280, 0x74, 0.5f, sPauseMenuStrings[sPauseCollectibleSlots[sPauseCarouselIndex] + 18]), 0x280, 0x3C, 0.65, sPauseMenuStrings[6]);
            {
                f32 fb;
                fadeInput4 = hud->carouselProgress;
                fadeInput0 = hud->fade;
                if (fadeInput4 < fadeInput0) {
                    fc = fadeInput0; // FAKE: reuses the y-position fc of cases 1/2 for the case-3 fade max ($f14, mov.s at 0x1f08-0x1f14); its home sp+0x124 is never stored; a dedicated f32 adds a frame word (0x1A0 -> 0x1A8) and matches only in the slotBase word; via fd (fade max of cases 1/2) 23, via fa 9
                } else {
                    fc = fadeInput4;
                }
                fb = (1.0f - fc) * 0.65f;
                if (fb < 0.01f) {
                    fb = 0.01f;
                }
                dl = hudDrawCountPair(0x280, 0x33C, gPauseCollectibleCounts[sPauseCollectibleSlots[sPauseCarouselIndex]], sPauseCollectibleTotals[sPauseCollectibleSlots[sPauseCarouselIndex]], dl, 1, fb);
            }
            break;
    }
    gSPEndDisplayList(dl);
    if (sPauseKongUnlocked == 0) {}  // FAKE: block split at the function end (if (1) {} matches): uopt colours the case-2 gPlayerInventoryTable address in $t2 (lui t2 at 0x1408); without it $t1, and $t2 joins the loop-1 ugen ring (347)
    return ret;
}

Gfx *hudDrawCountPair(s16 x, s16 y, s16 n1, s16 n2, Gfx *dl, s8 flag, f32 scale) {
    Mtx *mtx;
    s32 w;
    f32 m1[4][4];
    f32 m2[4][4];
    u8 buf1[8];
    u8 buf2[8];

    mtx = heapAlloc(sizeof(Mtx));
    heapFreeDeferred(mtx);
    if (n1 >= 0x64) {
        w = 0x7C;
    } else if (n1 >= 10) {
        w = 0x5C;
    } else {
        w = 0x3C;
    }
    if (flag != 0) {
        x = x - w * scale;
    }
    guScaleF(m1, scale, scale, 1.0f);
    guTranslateF(m2, x, y, 0.0f);
    guMtxCatF(m1, m2, m1);
    guMtxF2L(m1, mtx);
    gSPMatrix(dl++, mtx, G_MTX_PUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    _sprintf(buf1, "%d", n1);
    _sprintf(buf2, "%d", n2);
    dl = textDrawStringVtx(dl, TEXT_FONT_LABEL, 0, -0x28, buf1, 0x80);
    dl = textDrawStringVtx(dl, TEXT_FONT_LABEL, w, 0x28, buf2, 0);
    gSPPopMatrix(dl++, G_MTX_MODELVIEW);
    gDPPipeSync(dl++);
    return renderRotatedSprite(dl, 0x9F, 0, 2, 0x20, 0x20, x + (w - 0x10) * scale, y + 45.0f * scale, scale * 3.125, scale * 3.125, 0, 0.0f);
}

extern s8 sPauseCarouselKong;
extern f32 sPauseCarouselTimer;
extern s8 sPauseCarouselTarget;
extern s16 sPauseCarouselSpacing;
extern s8 sPauseCarouselCount;
extern void *gKongIconSprites[];
extern EffectGridAsset gControlStickSprite;
extern EffectGridAsset gZButtonSprite;
extern EffectGridAsset gCDownButtonSprite;
extern EffectGridAsset gCUpButtonSprite;
extern EffectGridAsset gRButtonSprite;
extern EffectGridAsset gFairySprite;
extern EffectGridAsset gEffectSpriteKey;
extern EffectGridAsset gCrownSprite;
extern EffectGridAsset gEffectSpriteRareCoin;
extern EffectGridAsset gEffectSpriteNintendoCoin;
extern EffectGridAsset gEffectSpriteQuestionMark;
extern EffectGridAsset gEffectSpriteBananaBunchRainbow;
extern EffectGridAsset gCheckMarkSprite;



void hudPauseMenuBuildPage(HudEntry *hud, s32 refresh) {
    // per collectible: a slotQueue sprite index (small ints) or a sprite sheet of 124780.c
    static void *sTotalsPageIcons[8] = { (void *)9, &gCrownSprite, &gEffectSpriteKey, (void *)0xA, &gEffectSpriteRareCoin, &gFairySprite, &gEffectSpriteNintendoCoin, (void *)0xC };
    s32 saved;
    KongInventory *playerKong;
    KongInventory *pageKong;
    s32 i;
    s32 idx;
    s32 pad1;
    s32 sum;
    f32 f;
    s32 goldenSum;
    s8 foundCount;
    s16 flagId;
    s8 found[4];
    s32 kind;
    void *kongIcon;
    s32 j;
    s32 pad2;
    s32 x;
    s32 cnt;
    KongInventory *inv;

    saved = gPlayerCharacterId[0];
    playerKong = &gPlayerInventoryTable[0].kong[playerGetResolvedKongId(0)];
    gPlayerCharacterId[0] = hud->kong;
    pageKong = &gPlayerInventoryTable[0].kong[hud->kong];
    idx = hud->worldIndex[hud->buffer];
    sPauseTextCounts[hud->buffer] = 0;
    idx = sPauseLevelOrder[idx];
    if (refresh == 0) {
        sPauseCarouselKong = hud->kong;
        sPauseCarouselTarget = sPauseCarouselIndex;
        hud->carouselAngle = 0;
        hud->carouselProgress = 0.0f;
        sPauseCarouselTimer = 0.0f;
    }
    sPauseIconList = 1;
    switch (hud->page) {
    case PAUSE_PAGE_INVENTORY:
        gPlayerCharacterId[0] = saved;
        idx = mapGetHubWorldIndex(gCurrentWorldId, 1);
        if (idx >= 9) {
            idx = 7;
        }
        if (idx != 7 && flagGet(0x18B, 0)) {
            hudPauseMenuAddCounter(hud, 0x1E, 0x1E, 0xC, -0xA, playerKong->coloredBananas[idx], 1, PAUSE_COUNTER_PLAIN);
            hudPauseMenuSpawnIcon(hud, SLOT_COLORED_BANANAS, 0x1E, 0x1E, 0.75f, 2, PAUSE_ICON_FLY_IN);
        }
        if (flagGet(0x184, 0)) {
            hudPauseMenuAddCounter(hud, 0x1E, 0x5A, 0xC, -0xA, gPlayerInventoryTable[0].throwAmmo, 1, PAUSE_COUNTER_TWO_DIGIT);
            hudPauseMenuSpawnIcon(hud, SLOT_THROW_AMMO, 0x1E, 0x5A, 0.75f, 2, PAUSE_ICON_FLY_IN);
        }
        if (playerKong->weaponFlags != 0) {
            hudPauseMenuAddCounter(hud, 0x1E, 0x7D, 0xC, -0xA, gPlayerInventoryTable[0].ammo, 1, PAUSE_COUNTER_TWO_DIGIT);
            hudPauseMenuSpawnIcon(hud, SLOT_AMMO, 0x1E, 0x7D, 0.65f, 2, PAUSE_ICON_FLY_IN);
        }
        if (kongUsesAbilityEnergy(gPlayerCharacterId[0])) {
            f = slotQueueGetCountStep(SLOT_ABILITY_ENERGY);
            hudPauseMenuAddCounter(hud, 0x1E, 0xA0, 0xC, -0xA, (s32)floatCeil(gPlayerInventoryTable[0].abilityEnergy / f), 1, PAUSE_COUNTER_TWO_DIGIT);
            hudPauseMenuSpawnIcon(hud, SLOT_ABILITY_ENERGY, 0x1E, 0xA0, 0.65f, 2, PAUSE_ICON_FLY_IN);
        }
        if (flagGet(0x18C, 0)) {
            hudPauseMenuAddCounter(hud, 0x122, 0x5A, -0xF, -0xA, playerKong->coins, 1, 0x80);
            hudPauseMenuSpawnIcon(hud, SLOT_COINS, 0x122, 0x5A, 0.75f, 2, PAUSE_ICON_FLY_IN);
        }
        if (pageKong->instrumentFlags & 1) {
            hudPauseMenuAddCounter(hud, 0x122, 0x7D, -0xC, -0xA, pageKong->instrumentEnergy, 2, 0x81);
            hudPauseMenuSpawnIcon(hud, SLOT_INSTRUMENT_ENERGY, 0x122, 0x7D, 0.75f, 2, PAUSE_ICON_FLY_IN_BOB);
        }
        if (flagGet(0x179, 0)) {
            hudPauseMenuAddCounter(hud, 0x122, 0xA0, -0xC, -0xA, gPlayerInventoryTable[0].cameraFilm, 1, 0x81);
            hudPauseMenuSpawnIcon(hud, SLOT_CAMERA_FILM, 0x122, 0xA0, 0.65f, 2, PAUSE_ICON_FLY_IN);
        }
        if (gPauseCollectibleCounts[0] > 0) {
            hudPauseMenuAddCounter(hud, 0x91, 0xBE, 0xF, -0xA, gPauseCollectibleCounts[0], 1, PAUSE_COUNTER_PLAIN);
            hudPauseMenuSpawnIcon(hud, SLOT_GOLDEN_BANANA_TOTAL, 0x91, 0xBE, 1.0f, 2, PAUSE_ICON_FLY_IN);
        }
        gPlayerCharacterId[0] = hud->kong;
        break;
    case PAUSE_PAGE_KONG_LEVEL:
        if (idx != 7) {
            i = idx;
            if (idx != 8) {
                hudPauseMenuAddCounter(hud, 0x1E, 0x2A, 0xC, -0xA, pageKong->coloredBananas[idx] + pageKong->bananasDelivered[idx], 2, PAUSE_COUNTER_PLAIN);
                hudPauseMenuSpawnIcon(hud, SLOT_COLORED_BANANAS, 0x1E, 0x2A, 0.75f, 2, PAUSE_ICON_FLY_IN_CAROUSEL);
            } else {
                i = 7;
            }
            if (gPauseCollectibleCounts[3] > 0) {
                if (idx != 8) {
                    sPauseIconList = (gPlayerInventoryTable[0].kong[gPlayerCharacterId[0]].coloredBananas[idx] + gPlayerInventoryTable[0].kong[gPlayerCharacterId[0]].bananasDelivered[idx]) >= 0x4B;
                } else {
                    sPauseIconList = flagGridSumRows(0x225, i, i, gPlayerCharacterId[0]);
                }
                hudPauseMenuSpawnIcon(hud, SLOT_BANANA_MEDALS, 0x113, 0x7D, 0.75f, 2, PAUSE_ICON_FLY_IN_CAROUSEL);
                if (flagGridSumRows(0x225, i, i, gPlayerCharacterId[0])) {
                    hudPauseMenuSpawnIcon(hud, (s32)&gCheckMarkSprite, 0x113, 0x7D, 0.35f, 2, PAUSE_ICON_CHECK_FLY_IN);
                }
            }
        }
        if (refresh == 0) {
            for (i = 0; i < 5; i++) {
                if (sPauseKongUnlocked[i]) {
                    kongIcon = gKongIconSprites[i];
                } else {
                    kongIcon = &gEffectSpriteQuestionMark;
                }
                hudPauseMenuSpawnIcon(hud, (s32)kongIcon, i, i, 0.75f, 2, PAUSE_ICON_CAROUSEL_SLOT);
                hudPauseMenuSpawnIcon(hud, (s32)kongIcon, i + 5, i + 5, 0.75f, 2, PAUSE_ICON_CAROUSEL_SLOT);
            }
        }
        if (idx != 8) {
            hudPauseMenuSpawnIcon(hud, SLOT_GOLDEN_BANANA_TOTAL, 0x91, 0xCB, 1.0f, 2, PAUSE_ICON_FLY_IN_CAROUSEL);
            sum = 0;
            for (i = 0; i < 5; i++) {
                if (flagGridSumRows(0x1D5, 0, 7, i)) {
                    sum = 1;
                }
            }
            if (sum) {
                i = idx;
                sPauseIconList = flagGet(flagGridIndex(0x1D5, i, gPlayerCharacterId[0]), 0);
                hudPauseMenuSpawnIcon(hud, SLOT_BLUEPRINTS, 0x26, 0x7D, 0.75f, 2, PAUSE_ICON_FLY_IN_CAROUSEL);
                if (flagGet(flagGridIndex(0x1FD, i, gPlayerCharacterId[0]), 0)) {
                    hudPauseMenuSpawnIcon(hud, (s32)&gCheckMarkSprite, 0x26, 0x7D, 0.35f, 2, PAUSE_ICON_CHECK_FLY_IN);
                }
            }
        }
        if (refresh == 0) {
            hud->carouselAngle = sPauseKongTables.carouselAngle[hud->kong];
            hudPauseMenuSpawnIcon(hud, (s32)&gControlStickSprite, 0xA0, 0x78, 0.75f, 2, PAUSE_ICON_FADE);
            if (sPauseLastLevelSlot > 0) {
                hudPauseMenuSpawnIcon(hud, (s32)&gCUpButtonSprite, 0xA0, 0x19, 0.5f, 2, PAUSE_ICON_LABEL_LEFT);
                hudPauseMenuSpawnIcon(hud, (s32)&gCDownButtonSprite, 0xA0, 0x19, 0.5f, 2, PAUSE_ICON_LABEL_RIGHT);
            }
        }
        break;
    case PAUSE_PAGE_LEVEL_TOTALS:
        sum = 0;
        goldenSum = 0;
        for (i = 0; i < 5; i++) {
            sum += gPlayerInventoryTable[0].kong[i].coloredBananas[idx] + gPlayerInventoryTable[0].kong[i].bananasDelivered[idx];
            goldenSum += gPlayerInventoryTable[0].kong[i].goldenBananas[idx];
        }
        foundCount = 0;
        for (i = 0; i < 4; i++) {
            found[i] = 0;
        }
        for (i = 0; gSpawnFlagConditions[i].map != 0xFF; i++) {
            j = mapGetHubWorldIndex(gSpawnFlagConditions[i].map, 1);
            if (idx == j) {
                flagId = gSpawnFlagConditions[i].flag;
                if (flagId >= 0x24D && flagId < 0x261 && foundCount < 4) {
                    found[foundCount++] = flagGet(flagId, 0);
                }
            }
        }
        if (idx != 7) {
            j = idx;
            if (idx != 8) {
                hudPauseMenuAddCounter(hud, 0x24, 0x2A, 0xC, -0xA, sum, 1, PAUSE_COUNTER_PLAIN);
                hudPauseMenuSpawnIcon(hud, (s32)&gEffectSpriteBananaBunchRainbow, 0x24, 0x2A, 0.75f, 2, PAUSE_ICON_FLY_IN);
            } else {
                j = 7;
            }
            for (i = 0; i < 5; i++) {
                if (idx != 8) {
                    inv = &gPlayerInventoryTable[0].kong[i];
                    sPauseIconList = (inv->coloredBananas[idx] + inv->bananasDelivered[idx]) >= 0x4B;
                } else {
                    sPauseIconList = flagGridSumRows(0x225, j, j, i);
                }
                hudPauseMenuSpawnIcon(hud, SLOT_BANANA_MEDALS, sPauseKongTables.carouselAngle[i], 0, 0.75f, 2, PAUSE_ICON_ORBIT);
                if (flagGridSumRows(0x225, j, j, i)) {
                    hudPauseMenuSpawnIcon(hud, (s32)&gCheckMarkSprite, sPauseKongTables.carouselAngle[i], 0, 0.35f, 2, PAUSE_ICON_CHECK_ORBIT);
                }
            }
            if (gPauseCollectibleCounts[1] > 0) {
                sPauseIconList = flagGet(sPauseCrownFlags[idx], 0);
                hudPauseMenuSpawnIcon(hud, (s32)&gCrownSprite, 0xA0, 0x78, 1.0f, 2, PAUSE_ICON_GROW_FADE);
            }
            if (flagGet(0x179, 0)) {
                sPauseIconList = found[0];
                hudPauseMenuSpawnIcon(hud, (s32)&gFairySprite, 0x3C, 0x78, 1.0f, 2, PAUSE_ICON_WANDER);
                sPauseIconList = found[1];
                hudPauseMenuSpawnIcon(hud, (s32)&gFairySprite, 0x104, 0x78, 1.0f, 2, PAUSE_ICON_WANDER);
            }
        } else {
            if (gPauseCollectibleCounts[1] > 0) {
                sPauseIconList = flagGet(sPauseCrownFlags[idx], 0);
                hudPauseMenuSpawnIcon(hud, (s32)&gCrownSprite, 0xA0, 0x55, 1.0f, 2, PAUSE_ICON_GROW_FADE);
                sPauseIconList = flagGet(sPauseCrownFlags[9], 0);
                hudPauseMenuSpawnIcon(hud, (s32)&gCrownSprite, 0xA0, 0x91, 1.0f, 2, PAUSE_ICON_GROW_FADE);
            }
            if (flagGet(0x179, 0)) {
                sPauseIconList = found[0];
                hudPauseMenuSpawnIcon(hud, (s32)&gFairySprite, 0x3C, 0x5A, 1.0f, 2, PAUSE_ICON_WANDER);
                sPauseIconList = found[1];
                hudPauseMenuSpawnIcon(hud, (s32)&gFairySprite, 0x46, 0x96, 1.0f, 2, PAUSE_ICON_WANDER);
                sPauseIconList = found[2];
                hudPauseMenuSpawnIcon(hud, (s32)&gFairySprite, 0x104, 0x5A, 1.0f, 2, PAUSE_ICON_WANDER);
                sPauseIconList = found[3];
                hudPauseMenuSpawnIcon(hud, (s32)&gFairySprite, 0xFA, 0x96, 1.0f, 2, PAUSE_ICON_WANDER);
            }
        }
        if (idx != 8) {
            hudPauseMenuSpawnIcon(hud, SLOT_GOLDEN_BANANA_TOTAL, 0x91, 0xCB, 1.0f, 2, PAUSE_ICON_FLY_IN_CAROUSEL);
        }
        if (refresh == 0 && sPauseLastLevelSlot > 0) {
            hudPauseMenuSpawnIcon(hud, (s32)&gCUpButtonSprite, 0xA0, 0x19, 0.5f, 2, PAUSE_ICON_LABEL_LEFT);
            hudPauseMenuSpawnIcon(hud, (s32)&gCDownButtonSprite, 0xA0, 0x19, 0.5f, 2, PAUSE_ICON_LABEL_RIGHT);
        }
        break;
    case PAUSE_PAGE_COLLECTIBLE_TOTALS:
        sPauseCarouselCount = 0;
        for (i = 0; i < 8; i++) {
            if (gPauseCollectibleCounts[i] > 0) {
                sPauseCarouselCount++;
            }
        }
        sPauseCarouselSpacing = 0x1000 / sPauseCarouselCount;
        x = 0;
        cnt = 0;
        for (i = 0; i < 8; i++) {
            if (gPauseCollectibleCounts[i] > 0) {
                if (i != 5) {
                    f = 0.75f;
                    kind = 5;
                } else {
                    f = 1.0f;
                    kind = 8;
                }
                hudPauseMenuSpawnIcon(hud, (s32)sTotalsPageIcons[i], x, 0, f, 2, kind);
                x += sPauseCarouselSpacing;
                sPauseCollectibleSlots[cnt] = i;
                cnt++;
            }
        }
        hud->carouselAngle = sPauseCarouselSpacing * sPauseCarouselIndex;
        hudPauseMenuSpawnIcon(hud, (s32)&gControlStickSprite, 0xA0, 0x78, 0.75f, 2, PAUSE_ICON_FADE);
        break;
    }
    if (refresh == 0 && gPauseCollectibleCounts[0] > 0) {
        hudPauseMenuSpawnIcon(hud, (s32)&gZButtonSprite, 0x2D, 0xC8, 1.0f, 2, PAUSE_ICON_FLY_IN);
        hudPauseMenuSpawnIcon(hud, (s32)&gRButtonSprite, 0x113, 0xC8, 1.0f, 2, PAUSE_ICON_FLY_IN);
    }
    gPlayerCharacterId[0] = saved;
}

void hudPauseMenuSpawnIcon(HudEntry *hud, s32 sprite, s32 x, s32 y, f32 scale, u8 mode, s32 kind) {
    EffectNode *obj;
    f32 *buf;
    f32 dx;
    f32 dy;
    f32 len;
    f32 fy;

    effectSetFrameDelay(mode);
    effectSetScreenSpace();
    effectSetDuration(-1);
    effectSetSpeed((s32)hud);
    effectSetCallback(hudPauseMenuIconUpdate);
    effectSetFlags(0x101);
    fy = x;
    if (sprite < 0) {
        obj = effectCreateAtPosition((void *)sprite, scale, fy, (f32)y, -10.0f);
    } else {
        obj = effectCreateAtPosition(slotQueueGetSpriteAsset(sprite), scale, fy, (f32)y, -10.0f);
    }
    sprite = 7;
    if (kind == PAUSE_ICON_WANDER) {
        sprite = 10;
    }
    buf = heapAlloc(sprite * 4);
    obj->allocation = buf;
    if (kind == PAUSE_ICON_FLY_IN_BOB_MIRRORED) {
        kind = PAUSE_ICON_FLY_IN_BOB;
        obj->scaleX = -obj->scaleX;
    }
    buf[0] = kind;
    buf[1] = hud->buffer;
    buf[2] = obj->x;
    buf[3] = obj->y;
    switch (kind) {
    case PAUSE_ICON_FLY_IN:
    case PAUSE_ICON_FLY_IN_CAROUSEL:
    case PAUSE_ICON_FLY_IN_BOB:
    case PAUSE_ICON_CHECK_FLY_IN:
        dx = 640.0f - buf[2];
        dy = 480.0f - buf[3];
        len = sqrtf(dx * dx + dy * dy);
        buf[4] = -(dx / len) * (1040.0f - len);
        buf[5] = -(dy / len) * (1040.0f - len);
        buf[6] = obj->scaleY;
        if (kind == PAUSE_ICON_CHECK_FLY_IN) {
            buf[0] = 2.0f;
            obj->blue = 0;
            obj->green = 0;
            obj->red = 0xFF;
        }
        break;
    case PAUSE_ICON_WANDER:
        buf[4] = 0.0f;
        buf[5] = 0.0f;
        buf[6] = 0.0f;
        buf[7] = 0.0f;
        buf[8] = randomFloat() * 4096.0f;
        if (x < 0xA0) {
            obj->scaleX = -obj->scaleX;
        }
        buf[9] = 0.0f;
        break;
    case PAUSE_ICON_CAROUSEL_SLOT:
        buf[2] = fy;
        break;
    case PAUSE_ICON_CHECK_ORBIT:
        buf[0] = 3.0f;
        obj->blue = 0;
        obj->green = 0;
        obj->red = 0xFF;
    default:
        buf[4] = scale;
        buf[5] = 0.0f;
        break;
    }
    if (sPauseIconList == 0) {
        obj->red = 0x64;
        obj->green = 0x64;
        obj->blue = 0x64;
    }
    sPauseIconList = 1;
}

void hudPauseMenuAddCounter(HudEntry *hud, s16 x, s16 y, s16 dx, s16 dy, s32 value, s32 style, s32 format) {
    f32 fx;
    s32 idx;
    f32 fy;
    s32 pad3;
    s32 i;
    f32 len;
    s32 pad4;
    HudTextEntry *list;
    s8 rightAlign;
    u8 buf[11];

    rightAlign = 0;
    if (format & 0x80) {
        rightAlign = 1;
        format &= ~0x80;
    }
    switch (format) {
    case PAUSE_COUNTER_TWO_DIGIT:
        _sprintf(buf, "%02d", value);
        break;
    case PAUSE_COUNTER_CENTERED:
        _sprintf(buf, "%d", value);
        dx -= textGetStringWidth(TEXT_FONT_LABEL, buf) >> 1;
        break;
    default:
        _sprintf(buf, "%d", value);
        break;
    }
    if (rightAlign != 0) {
        dx -= textGetStringWidth(TEXT_FONT_LABEL, buf);
    }
    sPauseCounterTextWidth = textGetStringWidth(TEXT_FONT_LABEL, buf);
    idx = sPauseTextCounts[hud->buffer];
    list = sPauseTextLists[hud->buffer]->entries;
    fx = 640.0f - (f32)(x * 4);
    fy = 480.0f - (f32)(y * 4);
    len = sqrtf(fx * fx + fy * fy);
    list[idx].flyX = -(fx / len) * (1040.0f - len);
    list[idx].flyY = -(fy / len) * (1040.0f - len);
    list[idx].x = x;
    list[idx].y = y;
    list[idx].offsetX = dx;
    list[idx].offsetY = dy;
    list[idx].style = style;
    for (i = 0; buf[i] != 0; i++) {
        list[idx].text[i] = buf[i];
    }
    list[idx].text[i] = 0;
    sPauseTextCounts[hud->buffer]++;
}

Gfx *hudDrawItemLabel(Gfx *dl, HudEntry *entry, s32 itemIndex) {
    u8 padHi[0xC];
    s32 kong;
    u8 *label;
    u8 pad[0x1C];
    s32 y2;
    s32 y;

    y = entry->slideY[itemIndex] * 4;
    label = sPauseLevelNames[sPauseLevelOrder[entry->worldIndex[itemIndex]]];
    if (entry->page == PAUSE_PAGE_KONG_LEVEL) {
        kong = entry->kong;
    } else {
        kong = 5;
    }
    gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
    y2 = y + 0x40;
    dl = hudDrawScaledText(hudDrawScaledText(dl, 0x280, y2, 0.7f, label), 0x280, y2 + 0x38, 0.5f, sPauseMenuStrings[kong + 9]);
    sPauseLevelLabelHalfWidth = (f32)textGetStringWidth(TEXT_FONT_LABEL, label) * 1.4;
    return dl;
}

Gfx *hudDrawScaledText(Gfx *dl, s16 x, s16 y, f32 scale, void *text) {
    f32 m1[4][4];
    f32 m2[4][4];
    Mtx *mtx;

    mtx = heapAlloc(0x40);
    heapFreeDeferred(mtx);
    guScaleF(m1, scale, scale, 1.0f);
    guTranslateF(m2, x, y, 0.0f);
    guMtxCatF(m1, m2, m1);
    guMtxF2L(m1, mtx);
    gSPMatrix(dl++, mtx, G_MTX_PUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    dl = textDrawStringVtx(dl, TEXT_FONT_LABEL, 0, 0, text, 0x80);
    gSPPopMatrix(dl++, G_MTX_MODELVIEW);
    return dl;
}


s32 hudPauseMenuSlidePage(HudEntry *hud, s32 sliding, s32 buttons) {
    s32 idx;
    s32 slot;
    s32 delta;

    if (sliding == 0) {
        delta = 0;
        if (buttons & U_CBUTTONS) {
            delta = 1;
        } else if (buttons & D_CBUTTONS) {
            delta = -1;
        }
        if (delta != 0) {
            idx = hud->buffer;
            slot = hud->worldIndex[idx];
            slot += delta;
            if (slot < 0) {
                slot = sPauseLastLevelSlot;
            }
            if (slot > sPauseLastLevelSlot) {
                slot = 0;
            }
            if (slot != hud->worldIndex[idx]) {
                hud->buffer = 1 - idx;
                hud->worldIndex[hud->buffer] = slot;
                hud->slideY[hud->buffer] = delta * 0xFA;
                hudPauseMenuBuildPage(hud, 0);
                sfxPlayOnFreeSlot(0x2C9, 0x7FFF, 63.0f, 1.0f, 0, 0);
            }
        }
    }
    if (sliding != 0) {
        delta = hud->slideY[hud->buffer];
        if (delta > 0x14) {
            delta = 0x14;
        }
        if (delta < -0x14) {
            delta = -0x14;
        }
        hud->slideY[0] -= delta;
        hud->slideY[1] -= delta;
        if (hud->slideY[hud->buffer] == 0) {
            hud->worldIndex[1 - hud->buffer] = hud->worldIndex[hud->buffer];
            sPauseTextCounts[1 - hud->buffer] = 0;
            sliding = 0;
            sfxPlayOnFreeSlot(0x97, 0x4650, 63.0f, 1.0f, 0, 0);
            sPauseBumpStep = 3;
        }
    }
    return sliding;
}


void hudPauseMenuRefreshTotals(void) {
    s16 *p;
    s16 *p0;
    s32 n;
    s32 i;
    s32 k;
    s32 m;

    p0 = &D_807FC82A - 1; do { // LAYOUT: one-line loop setup steers as1 lui/addiu order (Q0149)
        *p0++ = 0;
    } while (p0 < &gPauseCollectibleCounts[1] + 6);
    n = 0;
    for (k = 0; k < 5; k++) {
        for (i = 0; i < 14; i++) {
            n += gPlayerInventoryTable[0].kong[k].goldenBananas[i];
        }
    }
    gPauseCollectibleCounts[0] = n;
    n = 0;
    p = gWorldClearedFlags; do { // LAYOUT: one-line loop setup steers as1 lui/addiu order (Q0149)
        if (flagGet(*p, 0) != 0) {
            n++;
        }
        p++;
    } while (p < gKongUnlockFlags);
    gPauseCollectibleCounts[2] = n;
    gPauseCollectibleCounts[5] = flagCountRange(0x24D, 0x14, 0);
    gPauseCollectibleCounts[3] = flagCountRange(0x225, 0x28, 0);
    m = 0;
    p = sPauseCrownFlags; do { // LAYOUT: one-line loop setup steers as1 lui/addiu order (Q0149)
        if (*p >= 0 && flagGet(*p, 0) != 0) {
            m++;
        }
        p++;
    } while (p < sPauseCrownFlags + 10);
    gPauseCollectibleCounts[1] = m;
    gPauseCollectibleCounts[6] = flagGet(0x84, 0);
    gPauseCollectibleCounts[4] = flagGet(0x17B, 0);
    gPauseCollectibleCounts[7] = flagCountRange(0x1FD, 0x28, 0);
    sPauseKongUnlocked[0] = 1;
    for (i = 1, p = &sPauseKongTables.unlockFlag[2]; i < 5; i++, p++) {
        sPauseKongUnlocked[i] = flagGet(p[-1], 0);
    }
    D_807FC838 = 1;
}

Gfx *hudDrawDimOverlay(Gfx *dl, Actor *actor) {
    return gfxFillScreenColor(dl, 0, 0, 0, 0x46);
}

// Per-icon state hudPauseMenuSpawnIcon heapAllocs into the icon effect's allocation (f32 slots).
typedef struct {
    f32 kind;
    f32 buffer;
    f32 startX;
    f32 startY;
    union {
        f32 offsetX;   // kinds 1/2/7: fly-out x offset; kind 6: wander x offset (both added to startX)
        f32 baseScale; // default kinds: the spawn's scale (kinds 3/4/5/8/15 scale by it)
    };
    f32 offsetY;
    union {
        f32 baseScaleY;    // kinds 1/2/7: the effect's spawn scaleY (kind 7 wobbles around it)
        f32 wanderTargetX; // kind 6: x offset offsetX steps toward
    };
    f32 wanderTargetY;
    f32 wanderAngle;
    f32 wanderPause;
} HudIconState;


void hudPauseMenuIconUpdate(EffectNode *effect, u8 *done) {
    HudEntry *src;
    HudIconState *item;
    f32 t;
    f32 tmp; // scratch float: orbit radius, type-8 and type-15 wobble sines, squared target distance, heading-step draw, wander radius, clamped x and y steps
    s32 type;
    s32 bounceStep;
    s32 ang;
    s32 n; // scratch int: case-10 carousel slot index, case 3/5/8/15 brightness
    s32 kongCount = sizeof(sPauseKongColors) / sizeof(sPauseKongColors[0]);

    src = effect->data;
    if (effect->allocation != NULL) {
        t = src->fade;
        item = effect->allocation;
        bounceStep = src->slideY[(s32)item->buffer] * 4.0;
        type = (s32)item->kind;
        switch (type) {
        case PAUSE_ICON_FADE:
        case PAUSE_ICON_GROW_FADE:
        case PAUSE_ICON_LABEL_LEFT:
        case PAUSE_ICON_LABEL_RIGHT:
            t = 1.0 - src->fade;
            if (t < 0.0f) {
                t = 0.0f;
            }
            if (t > 1.0f) {
                t = 1.0f;
            }
            effect->alpha = (s32)(t * 255.0f);
            if (type == PAUSE_ICON_GROW_FADE) {
                effect->scaleX = item->baseScale * t * 4.0;
                effect->scaleY = effect->scaleX;
            }
            effect->x = item->startX;
            effect->y = item->startY + bounceStep;
            if (type == PAUSE_ICON_LABEL_LEFT) {
                effect->x = 600.0 - sPauseLevelLabelHalfWidth;
            }
            if (type == PAUSE_ICON_LABEL_RIGHT) {
                effect->x = sPauseLevelLabelHalfWidth + 680.0;
            }
            t = 0.0f;
            break;
        case PAUSE_ICON_FLY_IN:
        case PAUSE_ICON_FLY_IN_CAROUSEL:
        case PAUSE_ICON_FLY_IN_BOB:
            if (type != PAUSE_ICON_FLY_IN) {
                t += src->carouselProgress;
            }
            if (type == PAUSE_ICON_FLY_IN_BOB) {
                ang = (gFrameCounter * 0x78) & 0xFFF;
                effect->scaleY = mathSinF(ang) * 0.35 + item->baseScaleY;
            }
            effect->x = item->offsetX * t + item->startX;
            effect->y = item->offsetY * t + item->startY + bounceStep;
            break;
        case PAUSE_ICON_ORBIT:
        case PAUSE_ICON_ORBIT_SHADED:
        case PAUSE_ICON_ORBIT_BOB:
        case PAUSE_ICON_ORBIT_PULSE:
            t = 1.0 - src->fade;
            if (t < 0.0f) {
                t = 0.0f;
            }
            if (t > 1.0f) {
                t = 1.0f;
            }
            ang = (s32)(item->startX * 0.25) - src->carouselAngle;
            tmp = 180.0f;
            if (type != PAUSE_ICON_ORBIT) {
                tmp = 240.0f;
            }
            tmp *= t;
            effect->scaleX = item->baseScale * t * 4.0;
            effect->scaleY = effect->scaleX;
            t = 0.0;
            effect->x = mathSinF(ang) * tmp + 640.0;
            effect->y = (480.0 - mathCosF(ang) * tmp) + bounceStep;
            if (type == PAUSE_ICON_ORBIT_BOB) {
                ang = (gFrameCounter * 0x78) & 0xFFF;
                tmp = mathSinF(ang);
                effect->y += tmp * 10.0f;
            }
            if (type == PAUSE_ICON_ORBIT_PULSE) {
                ang = (gFrameCounter * 0x78) & 0xFFF;
                tmp = mathSinF(ang);
                effect->scaleY = effect->scaleY * (1.0 + tmp * 0.2);
            }
            if (type == PAUSE_ICON_ORBIT_SHADED || type == PAUSE_ICON_ORBIT_BOB || type == PAUSE_ICON_ORBIT_PULSE) {
                n = 0xFF - (s32)((effect->y - 240.0) * 1.5);
                if (n < 0x5F) {
                    n = 0x5F;
                }
                if (n >= 0x100) {
                    n = 0xFF;
                }
                effect->red = n;
                effect->green = n;
                effect->blue = n;
            }
            break;
        case PAUSE_ICON_WANDER:
            tmp = (item->offsetY - item->wanderTargetY) * (item->offsetY - item->wanderTargetY) + (item->offsetX - item->wanderTargetX) * (item->offsetX - item->wanderTargetX);
            if (tmp < 400.0f) {
                item->wanderPause = item->wanderPause - 1.0;
                if (item->wanderPause < 0.0) {
                    tmp = randomFloat();
                    item->wanderAngle = item->wanderAngle + (1000.0 + tmp * 2000.0);
                    ang = (s32)item->wanderAngle & 0xFFF;
                    item->wanderAngle = ang;
                    tmp = (randomFloat() * 40.0 + 20.0) * 4.0;
                    item->wanderTargetX = mathSinF(ang) * (tmp * 0.8);
                    item->wanderTargetY = mathCosF(ang) * tmp;
                    if (randomFloat() < 0.25) {
                        item->wanderPause = randomFloat() * 40.0 + 15.0;
                    } else {
                        item->wanderPause = 0;
                    }
                }
            }
            tmp = (item->wanderTargetX - item->offsetX) * 0.1;
            if (tmp < -8.0) tmp = -8.0f; // LAYOUT: one-line if steers as1 scheduling of the hoisted item->offsetY load
            if (tmp > 8.0) {
                tmp = 8.0f;
            }
            item->offsetX += tmp;
            tmp = (item->wanderTargetY - item->offsetY) * 0.1;
            if (tmp < -8.0) {
                tmp = -8.0f;
            }
            if (tmp > 8.0) {
                tmp = 8.0f;
            }
            item->offsetY += tmp;
            ang = (gFrameCounter * 0x78) & 0xFFF;
            effect->x = item->offsetX + item->startX;
            effect->y = mathSinF(ang) * 10.0f + (item->startY + item->offsetY + bounceStep + 960.0f * t);
            t = 0.0f;
            break;
        case PAUSE_ICON_CAROUSEL_SLOT:
            n = (s32)item->startX;
            effect->x = sPauseCarouselSlotX[n];
            effect->y = sPauseCarouselSlotY[n];
            effect->scaleX = sPauseCarouselSlotScale[n];
            effect->scaleY = sPauseCarouselSlotScale[n];
            sPauseCarouselSlotX[n] = -200.0f;
            sPauseCarouselSlotY[n] = -200.0f;
            if (n >= kongCount) {
                n -= kongCount;
            }
            if (sPauseKongUnlocked[n] == 0) {
                effect->red = sPauseKongColors[n][0];
                effect->green = sPauseKongColors[n][1];
                effect->blue = sPauseKongColors[n][2];
            }
            break;
        }
        if ((s32)item->buffer != src->buffer && (bounceStep < -0x3C0 || bounceStep >= 0x3C1)) {
            *done = 1;
        }
        if (t > 1.0f || src->fade > 1.0f) {
            *done = 1;
        }
    }
}

Gfx *hudDrawTextScreen(Gfx *dl, Actor *actor) {
    u8 buf[0x28];
    s32 remaining;
    s32 val;

    remaining = 0xFF - actor->alpha;
    if (remaining >= 9) {
        val = 8;
    } else {
        val = remaining;
    }
    actor->alpha += val;
    if (actor->alpha >= 0x80) {
        val = 0x7F;
    } else {
        val = actor->alpha;
    }
    dl = hudSetupTextState(gfxFillScreenColor(dl, 0, 0, 0, val));
    gDPSetCombineLERP(dl++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0);
    gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, actor->alpha);
    dl = textDrawStringVtx(dl, TEXT_FONT_LABEL, 0x168, 0x104, sPauseMenuStrings[0], 1);
    _sprintf(buf, "q %s", sPauseMenuStrings[1]);
    dl = textDrawStringVtx(dl, TEXT_FONT_LABEL, 0x208, 0x190, buf, 1);
    _sprintf(buf, "b %s", sPauseMenuStrings[2]);
    return textDrawStringVtx(dl, TEXT_FONT_LABEL, 0x208, 0x21C, buf, 1);
}

void hudSpawnTextScreen(u8 textId) {
    actorSpawn(0x156, 0);
    gSpawnedActor->textScreenId = textId;
    gSpawnedActor->renderFlags |= 2;
    gGlobalPauseFlags |= 0x40001;
}

void hudFreeTextAndDespawn(void) {
    s16 i;

    gGlobalPauseFlags |= 0x40;
    for (i = 0; i < 3; i++) {
        heapFreeDeferred(sPauseMenuStrings[i]);
    }
    heapFreeDeferred(sPauseMenuStrings);
    actorDespawn(gCurrentActor);
}

void hudTextScreenUpdate(void) {
    s32 i;

    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->yawSpeed = 0x1E;
        gCurrentActor->alpha = 0;
        gCurrentActor->flags &= ~0x8000;
        sPauseMenuStrings = heapAlloc(0xC);
        for (i = 0; i < 3; i++) {
            sPauseMenuStrings[i] = textTableGetString(0x24, i + 0xF, 0);
        }
    }
    if (gCurrentActor->yawSpeed != 0) {
        gCurrentActor->yawSpeed--;
    } else if (gCurrentActor->state == 0) {
        if (gContPadCur.button & 0x8000) {
            switch (gCurrentActor->textScreenId) {
                case TEXT_SCREEN_TARGET_COURSE:
                    camStartPath(0, 0x20, 1);
                    hudFreeTextAndDespawn();
                    break;
                case TEXT_SCREEN_TARGET_GAME:
                case TEXT_SCREEN_GATED_TARGET_GAME:
                    spawnNodesSendVolumeTrigger(3, 7, 0x30, 0, 0);
                    hudFreeTextAndDespawn();
                    break;
                default:
                    mapRequestTransition(gCurrentMap, 0);
                    break;
            }
            gCurrentActor->state = 1;
        } else if (gContPadCur.button & 0x4000) {
            switch (gCurrentActor->textScreenId) {
                case TEXT_SCREEN_TARGET_GAME:
                case TEXT_SCREEN_GATED_TARGET_GAME:
                    spawnNodesSendVolumeTrigger(3, 7, 0x3C, 0, 0);
                case TEXT_SCREEN_TARGET_COURSE:
                    hudFreeTextAndDespawn();
                    break;
                case TEXT_SCREEN_NO_REWARD:
                    mapCheckAutoTransition();
                    break;
                default:
                    mapTransitionToPreviousOrExit();
                    break;
            }
            gCurrentActor->state = 1;
        }
    }
    renderCallbacksRegister(hudDrawTextScreen, gCurrentActor, 5);
}

Gfx *hudDrawTwoOptionMenu(Gfx *dl, Actor *actor) {
    static u8 sOptionShades[2] = { 0x80, 0xFF };
    u8 sel;
    u8 c;

    dl = hudSetupTextState(dl);
    sel = actor->optionCursor == 0;
    c = sOptionShades[sel];
    gDPSetPrimColor(dl++, 0, 0, c, c, c, 255);
    dl = hudDrawScaledText(dl, 0x280, 0x1B8, 0.7f, sPauseMenuStrings[0]);
    c = sOptionShades[1 - sel];
    gDPSetPrimColor(dl++, 0, 0, c, c, c, 255);
    return hudDrawScaledText(dl, 0x280, 0x208, 0.7f, sPauseMenuStrings[3]);
}

void hudTwoOptionMenuUpdate(void) {
    s32 i;
    u16 btn;

    if (!(gCurrentActor->flags & 0x10)) {
        sPauseMenuStrings = heapAlloc(0x10);
        i = 0;
        do {
            sPauseMenuStrings[i] = textTableGetString(0x24, i, 0);
            i++;
        } while (i != 4);
        gGlobalPauseFlags &= ~0x10030;
        screenWipeStart(SCREEN_WIPE_BLUR);
        sPauseStickHeld = 0;
        gCurrentActor->optionCursor = 0;
    }
    i = gPausingPlayer;
    if (gPlayerSlots[i].contPad->stick_y >= 0x33 || gPlayerSlots[i].contPad->stick_y < -0x32) {
        if (!(sPauseStickHeld & 1)) {
            gCurrentActor->optionCursor = 1 - gCurrentActor->optionCursor;
            sPauseStickHeld |= 1;
            sfxPlayOnFreeSlot(0x2A0, 0x7FFF, 63.0f, 1.0f, 0, 0);
        }
    } else {
        sPauseStickHeld &= ~1;
    }
    btn = *gPlayerSlots[i].pressedButtonsPtr;
    if (btn & 0x8000) {
        if (gCurrentActor->optionCursor == 0) {
            gGlobalPauseFlags |= 0x10070;
            for (i = 0; i < 4; i++) {
                heapFreeDeferred(sPauseMenuStrings[i]);
            }
            heapFreeDeferred(sPauseMenuStrings);
        } else if (gCurrentActor->optionCursor == 1) {
            gMpWinnerIndex = -1;
            menuReturnToTitleWithMode3();
            gCurrentActor->optionCursor = 2;
        }
    }
    renderCallbacksRegister(hudDrawDimOverlay, gCurrentActor, 1);
    renderCallbacksRegister(hudDrawTwoOptionMenu, gCurrentActor, 5);
}
