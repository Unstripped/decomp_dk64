#include "common.h"
#include "proto/boot/3D20_sprintf.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/104F0_eeprom.h"
#include "proto/global/10D2D0_health_hud.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/C4620_npc_kongs.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/EFDC0_player_state_enter.h"
#include "proto/global/F56F0_player_weapon.h"
#include "proto/global/F600_controller_input.h"
#include "proto/global/F9450_grid_nodes.h"
#include "proto/global/FCCD0_slot_queue.h"
#include "proto/menu/1AF0_shop.h"
#include "sched.h"

enum ShopCaptionFade {
    SHOP_CAPTION_HIDDEN = 0,
    SHOP_CAPTION_FADE_IN = 1,
    SHOP_CAPTION_FADE_OUT = 2
};

enum CrankyShopPhase {
    CRANKY_PHASE_SHOP = 0,
    CRANKY_PHASE_REWARD = 255
};

enum CrankyArenaRewardState {
    CRANKY_REWARD_INTRO_TEXT = 0,
    CRANKY_REWARD_AWAIT_EXIT = 1,
    CRANKY_REWARD_EXITED = 2,
    CRANKY_REWARD_PROGRESS_TEXT = 3,
    CRANKY_REWARD_GRANT_TEXT = 4,
    CRANKY_REWARD_AWAIT_GRANT_TEXT = 5,
    CRANKY_REWARD_CELEBRATE = 6,
    CRANKY_REWARD_CLOSING_TEXT = 7
};

enum MenuShopPurchaseStep {
    SHOP_PURCHASE_STEP_AWAIT_SIGNAL = 0,
    SHOP_PURCHASE_STEP_PROMPT_OPEN = 1,
    SHOP_PURCHASE_STEP_PROMPT = 5,
    SHOP_PURCHASE_STEP_CONFIRMED = 10,
    SHOP_PURCHASE_STEP_DECLINED = 15
};

enum MenuShopOfferStep {
    SHOP_OFFER_STEP_SHOW_TEXT = 0,
    SHOP_OFFER_STEP_AWAIT_TEXT = 1
};

enum MenuShopMode {
    SHOP_MODE_OFFER = 0,
    SHOP_MODE_PURCHASE = 1,
    SHOP_MODE_DIALOGUE = 2,
    SHOP_MODE_EXITING = 3
};

enum MenuShopItemSlot {
    SHOP_SLOT_MOVES = 0,
    SHOP_SLOT_SLAM = 1,
    SHOP_SLOT_WEAPON = 2,
    SHOP_SLOT_AMMO_BELT = 3,
    SHOP_SLOT_INSTRUMENT = 4
};

enum MenuShopExitingStep {
    SHOP_EXITING_STEP_AWAIT_TEXT = 0,
    SHOP_EXITING_STEP_CHECK_REFILL = 1,
    SHOP_EXITING_STEP_AWAIT_REFILL_TEXT = 2,
    SHOP_EXITING_STEP_LEAVE = 3,
    SHOP_EXITING_STEP_AWAIT_SIGNAL = 4,
    SHOP_EXITING_STEP_DONE = 10
};

enum MenuShopDialogueStep {
    SHOP_DIALOGUE_STEP_SHOW_TEXT = 0,
    SHOP_DIALOGUE_STEP_AWAIT_TEXT = 1,
    SHOP_DIALOGUE_STEP_AWAIT_SIGNAL = 2
};

typedef struct MenuShopState {
    char pad0[4];
    s16 price;
    char pad6[4];
    u8 submenuEntered;
    s8 itemSlot;
    u8 hubWorld;
    u8 mode;
    u8 step;
    u8 nextMode;
    u8 melonsBefore;
    u8 itemLevel;
    u8 requirementUnmet;
} MenuShopState;

// Shop actors (Cranky/Funky/Candy): one component.
typedef struct MenuShopActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ MenuShopState *shop;
} MenuShopActor;

typedef struct {
    s16 slot;
    s16 level;
    s16 price;
} MenuShopOffer;
typedef struct { s16 unk0; s16 font; } MenuWidgetTextStyle;
typedef struct {
    s32 id[2];
} MenuTextIdPair;

// Shop offers (slot, level, price), 7 per kong; menuSelectNextShopOffer's tables for shop actor types 0xBD, 0xBF, 0xBE.
MenuShopOffer gShopCrankyOffers[35] = {
    { 0, 1, 3 }, { 0, 2, 5 }, { 0, 3, 7 }, { -1, 0, 0 }, { 1, 2, 5 }, { -1, 0, 0 }, { 1, 3, 7 },
    { 0, 1, 3 }, { 0, 2, 5 }, { 0, 3, 7 }, { -1, 0, 0 }, { 1, 2, 5 }, { -1, 0, 0 }, { 1, 3, 7 },
    { 0, 1, 3 }, { -1, 0, 0 }, { 0, 2, 5 }, { -1, 0, 0 }, { 1, 2, 5 }, { 0, 3, 7 }, { 1, 3, 7 },
    { 0, 1, 3 }, { -1, 0, 0 }, { 0, 2, 5 }, { -1, 0, 0 }, { 1, 2, 5 }, { 0, 3, 7 }, { 1, 3, 7 },
    { 0, 1, 3 }, { -1, 0, 0 }, { 0, 2, 5 }, { -1, 0, 0 }, { 1, 2, 5 }, { 0, 3, 7 }, { 1, 3, 7 },
};
MenuShopOffer gShopCandyOffers[35] = {
    { -1, 0, 0 }, { 4, 1, 3 }, { -1, 0, 0 }, { 4, 2, 5 }, { -1, 0, 0 }, { 4, 3, 7 }, { 4, 4, 9 },
    { -1, 0, 0 }, { 4, 1, 3 }, { -1, 0, 0 }, { 4, 2, 5 }, { -1, 0, 0 }, { 4, 3, 7 }, { 4, 4, 9 },
    { -1, 0, 0 }, { 4, 1, 3 }, { -1, 0, 0 }, { 4, 2, 5 }, { -1, 0, 0 }, { 4, 3, 7 }, { 4, 4, 9 },
    { -1, 0, 0 }, { 4, 1, 3 }, { -1, 0, 0 }, { 4, 2, 5 }, { -1, 0, 0 }, { 4, 3, 7 }, { 4, 4, 9 },
    { -1, 0, 0 }, { 4, 1, 3 }, { -1, 0, 0 }, { 4, 2, 5 }, { -1, 0, 0 }, { 4, 3, 7 }, { 4, 4, 9 },
};
MenuShopOffer gShopFunkyOffers[35] = {
    { 2, 1, 3 }, { -1, 0, 0 }, { 3, 1, 3 }, { -1, 0, 0 }, { 2, 2, 5 }, { 3, 2, 5 }, { 2, 3, 7 },
    { 2, 1, 3 }, { -1, 0, 0 }, { 3, 1, 3 }, { -1, 0, 0 }, { 2, 2, 5 }, { 3, 2, 5 }, { 2, 3, 7 },
    { 2, 1, 3 }, { -1, 0, 0 }, { 3, 1, 3 }, { -1, 0, 0 }, { 2, 2, 5 }, { 3, 2, 5 }, { 2, 3, 7 },
    { 2, 1, 3 }, { -1, 0, 0 }, { 3, 1, 3 }, { -1, 0, 0 }, { 2, 2, 5 }, { 3, 2, 5 }, { 2, 3, 7 },
    { 2, 1, 3 }, { -1, 0, 0 }, { 3, 1, 3 }, { -1, 0, 0 }, { 2, 2, 5 }, { 3, 2, 5 }, { 2, 3, 7 },
};
u8 gShopInstrumentMelons[8] = { 2, 2, 2, 3, 3, 3 };
u16 gShopFunkyWeaponTextIds[4] = { 0, 0x12, 0x13, 0x14 };
u16 gShopCrankyTextLines[10] = { 0, 3, 4, 5, 6, 7, 8, 9, 0x1C };
u16 gShopCandyTextLines[10] = { 1, 2, 3, 7, 0xA, 0xB, 0xC, 0xE };
u16 gShopFunkyTextLines[10] = { 1, 2, 3, 4, 9, 0xA, 0xB, 0xC };
u16 gShopFunkyAmmoBeltTextLines[10] = { 1, 2, 7, 8, 9, 0xA, 0xD, 0xE };
MenuWidgetTextStyle gShopWidgetTextStyles[2] = { { 0, 1 }, { 0, 6 } };
s32 gShopWidgetMoveTextIds[5][4][2] = {
    { { 0, 0 }, { 6, 7 }, { 8, 9 }, { 0xA, 0xB } },
    { { 0, 0 }, { 0xC, 0xD }, { 0xE, 0xF }, { 0x10, 0x11 } },
    { { 0, 0 }, { 0x12, 0x13 }, { 0x14, 0x15 }, { 0x16, 0x17 } },
    { { 0, 0 }, { 0x18, 0x19 }, { 0x1A, 0x1B }, { 0x1C, 0x1D } },
    { { 0, 0 }, { 0x1E, 0x1F }, { 0x20, 0x21 }, { 0x22, 0x23 } },
};
s32 gShopWidgetSlamTextIds[4][2] = { { 0, 0 }, { 0, 1 }, { 2, 3 }, { 4, 5 } };
s32 gShopWidgetKongWeaponTextIds[5] = { 0x24, 0x25, 0x26, 0x27, 0x28 };
s32 gShopWidgetWeaponUpgradeTextIds[4] = { 0, 0, 0x2E, 0x2F };
s32 gShopWidgetAmmoBeltTextIds[3] = { 0, 0x30, 0x31 };
s32 gShopWidgetKongInstrumentTextIds[5] = { 0x29, 0x2A, 0x2B, 0x2C, 0x2D };
s32 gShopWidgetInstrumentUpgradeTextIds[5] = { 0, 0, 0x33, 0, 0x34 };
MenuTextIdPair gShopWidgetNoText = { { -1, -1 } };



s32 menuOtherKongHasUpgrade(MenuShopState *state, s32 bitOffset) {
    s32 found = 0;
    s32 i;

    for (i = 0; found == 0 && i != 5; i++) {
        if (i != gPlayerCharacterId[0]) {
            found |= gPlayerInventoryTable[0].kong[i].upgrades[state->itemSlot] & (1 << (bitOffset - 1));
        }
    }
    return found;
}

const u16 gShopCrankyMoveTextIds[5][4] = {
    { 0, 11, 15, 20 }, { 0, 12, 16, 21 }, { 0, 14, 19, 22 }, { 0, 13, 17, 23 }, { 0, 13, 18, 24 },
};

const u16 gShopCrankySlamTextIds[4] = { 0, 25, 26, 27 };

extern Gfx D_1000118[];
extern Mtx D_20000C0;

Gfx *menuDrawShopCostPrompt(Gfx *dl, MenuShopActor *actor) {
    MenuShopState *st = actor->shop;
    u8 buf[0x28];

    if (st->mode == SHOP_MODE_PURCHASE) {
        gSPDisplayList(dl++, D_1000118);
        gSPMatrix(dl++, &D_20000C0, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
        gDPPipeSync(dl++);
        gDPSetCombineLERP(dl++, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0);
        switch (st->step) {
        case SHOP_PURCHASE_STEP_PROMPT_OPEN:
            actor->base.fadeValue = 0;
            st->step = SHOP_PURCHASE_STEP_PROMPT;
        case SHOP_PURCHASE_STEP_PROMPT: {
            s32 diff = 0xFF - actor->base.fadeValue;

            actor->base.fadeValue += diff >= 9 ? 8 : diff;
            gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, actor->base.fadeValue);
            _sprintf(buf, "q %s", textTableGetString(0x24, 0x10, 1));
            dl = textDrawStringVtx(dl, TEXT_FONT_LABEL, 0x1F4, 0x190, buf, 1);
            _sprintf(buf, "b %s", textTableGetString(0x24, 0x11, 1));
            dl = textDrawStringVtx(dl, TEXT_FONT_LABEL, 0x1F4, 0x1F4, buf, 1);
            break;
        }
        }
    }
    return dl;
}


typedef struct {
    u8 *text[2];
    u8 alpha;
    char pad9[7];
    Mtx mtx[2];
    s32 timer;
    MenuShopActor *shopActor;
} MenuWidgetState;

extern Actor *gCurrentActor;

void menuSetBitgridValue(MenuShopState *state, s32 slot) {
    gPlayerInventoryTable[0].kong[slot].upgrades[state->itemSlot] = state->itemLevel;
}

void menuSetBitgridBit(MenuShopState *state, s32 slot) {
    u8 *ptr = &gPlayerInventoryTable[0].kong[slot].upgrades[state->itemSlot];
    *ptr |= 1 << (state->itemLevel - 1);
}

void menuApplyUpgradeToAllKongs(MenuShopState *state, u8 asBit) {
    s32 i = 0;

    do {
        if (asBit) {
            menuSetBitgridBit(state, i);
        } else {
            menuSetBitgridValue(state, i);
        }
        i++;
    } while (i < 5);
}

extern PlayerStruct *gPlayerSlots;

void menuApplyPurchase(MenuShopState *state, u8 *inventory) {
    s16 queueItemId = -1;
    u8 usedEnergyBefore = kongUsesAbilityEnergy(gPlayerCharacterId[0]);

    switch (state->itemSlot) {
    case SHOP_SLOT_WEAPON:
    case SHOP_SLOT_INSTRUMENT:
        if (state->itemLevel >= 2) {
            menuApplyUpgradeToAllKongs(state, 1);
        } else {
            menuSetBitgridBit(state, gPlayerCharacterId[0]);
        }
        break;
    case SHOP_SLOT_SLAM:
    case SHOP_SLOT_AMMO_BELT:
        menuApplyUpgradeToAllKongs(state, 0);
        break;
    default:
        menuSetBitgridValue(state, gPlayerCharacterId[0]);
        break;
    }
    if (state->itemSlot == SHOP_SLOT_INSTRUMENT) {
        u8 newMelons = gShopInstrumentMelons[state->itemLevel];
        if (gPlayerInventoryTable[0].melons < newMelons) {
            gPlayerInventoryTable[0].melons = newMelons;
            healthRefill(0);
            gPlayerSlots->healthHudFlags |= 0x11;
        }
    }
    switch (state->itemSlot) {
    case SHOP_SLOT_WEAPON:
    case SHOP_SLOT_AMMO_BELT:
        queueItemId = 2;
        break;
    case SHOP_SLOT_INSTRUMENT:
        queueItemId = 7;
        break;
    case SHOP_SLOT_MOVES:
        if (usedEnergyBefore == 0 && kongUsesAbilityEnergy(gPlayerCharacterId[0]) != 0) {
            queueItemId = 5;
        }
        break;
    }
    slotQueueAddValue(SLOT_COINS, 0, -state->price);
    if (queueItemId >= 0) {
        slotQueueAddValue(queueItemId, 0, 0x270F);
    }
    eepromSavePlayerData();
}


extern u8 gCurrentWorldId;

void menuSelectNextShopOffer(MenuShopState *state, u8 *inventory, s32 firstVisit) {
    MenuShopOffer *tbl;
    s32 found = 0;
    s32 count = 6;
    s32 i;

    if (flagGet(0x1CB, 0) == 0) {
        do {
            count--;
            if (count < 0) {
                break;
            }
        } while (flagGet(count + 0x1C5, 0) == 0);
    }
    count++;
    state->hubWorld = mapGetHubWorldIndex(gCurrentWorldId, 0);
    switch (gCurrentActor->actorType) {
    case ACTOR_CRANKY_SHOP:
        tbl = gShopCrankyOffers;
        break;
    case ACTOR_CANDY_SHOP:
        tbl = gShopCandyOffers;
        break;
    case ACTOR_FUNKY_SHOP:
        tbl = gShopFunkyOffers;
        break;
    }
    tbl += gPlayerCharacterId[0] * 7;
    for (i = 0; i < count && found == 0; i++) {
        if (tbl[i].slot >= 0) {
            switch (tbl[i].slot) {
            case SHOP_SLOT_WEAPON:
            case SHOP_SLOT_INSTRUMENT:
                if (!(inventory[tbl[i].slot] & (1 << (tbl[i].level - 1)))) {
                    found = 1;
                }
                break;
            default:
                if (inventory[tbl[i].slot] < tbl[i].level) {
                    found = 1;
                }
                break;
            }
            if (found != 0) {
                state->itemSlot = tbl[i].slot;
                gTextNumberArg = (state->price = tbl[i].price);
                state->itemLevel = tbl[i].level;
            }
        }
    }
    if (found == 0) {
        state->price = 0;
        state->itemSlot = -1;
        gTextNumberArg = state->price;
        if (count >= 7) {
            state->itemSlot = -2;
        }
    }
    state->melonsBefore = gPlayerInventoryTable[0].melons;
}


s32 menuGetOptionAvailability(MenuShopState *state, s32 hasSecondAction) {
    s32 ret = 0;

    state->nextMode = SHOP_MODE_EXITING;
    if (state->itemSlot >= 0) {
        s32 val = slotQueueGetValue(1, 0);
        ret = 2;
        if (val >= state->price) {
            state->nextMode = SHOP_MODE_PURCHASE;
        } else {
            ret = 3;
        }
    } else if (state->itemSlot == -2) {
        ret = 1;
    }

    if (state->submenuEntered != 0) {
        ret += 4;
    }

    return ret;
}

s32 menuIsSpecialMovePurchased(MenuShopState *state) {
    s32 ret = gCurrentActor->actorType == ACTOR_CRANKY_SHOP;

    if (ret != 0) {
        ret = state->submenuEntered == 0;
        if (ret != 0) {
            return state->itemSlot < 0;
        }
    }
}

void menuResetSubmenuState(MenuShopState *state, s32 *outAvailability) {
    *outAvailability = 0;
    state->nextMode = SHOP_MODE_PURCHASE;
    state->itemSlot = -1;
}


void menuFormatShopPurchaseText(MenuShopState *state, void *inventory, s32 hasSecondAction) {
    u16 *textLines;
    u16 textParam1;
    s32 availability;
    u16 entry2;
    u16 entry3;
    u16 entry6;
    u16 entry7;
    s32 otherSlotOwned;
    u16 introTextId;
    u16 priceOrCount;
    s32 flagCount;
    u16 funkyEntry3;

    if (currentActorTestClearFlag() != 0) {
        textLines = NULL;
        availability = menuGetOptionAvailability(state, hasSecondAction);
        currentActorClearFlag();
        state->requirementUnmet = 0;
        state->step++;
        switch (gCurrentActor->actorType) {
        case ACTOR_CANDY_SHOP:
            entry2 = 3;
            entry3 = 7;
            entry6 = 0xC;
            entry7 = 0xE;
            if (state->itemSlot >= 0) {
                otherSlotOwned = menuOtherKongHasUpgrade(state, 1);
                if (((u8 *)inventory)[state->itemSlot] & 1) {
                    entry3 = 9;
                    if (gPlayerInventoryTable[0].melons < gShopInstrumentMelons[((u8 *)inventory)[state->itemSlot] + 1]) {
                        entry2 = 6;
                        entry6 = 0xD;
                        entry7 = 0xF;
                        state->requirementUnmet = 1;
                    } else {
                        entry2 = 5;
                        entry3 = 8;
                    }
                } else if (otherSlotOwned == 0) {
                    entry2 = 4;
                }
            }
            gShopCandyTextLines[2] = entry2;
            gShopCandyTextLines[3] = entry3;
            gShopCandyTextLines[6] = entry6;
            gShopCandyTextLines[7] = entry7;
            textLines = gShopCandyTextLines;
            textParam1 = 9;
            break;
        case ACTOR_CRANKY_SHOP:
            introTextId = 0;
            hasSecondAction = 0;
            priceOrCount = gTextNumberArg;
            availability = menuGetOptionAvailability(state, hasSecondAction);
            if (availability == 0 || availability == 1) {
                availability = 0;
                priceOrCount = 0xF;
            }
            textParam1 = 8;
            textLines = gShopCrankyTextLines;
            if (state->submenuEntered == 0) {
                if (flagGet(0x61, 2) != 0) {
                    flagSet(0x61, 0, 2);
                    menuResetSubmenuState(state, &availability);
                    if (flagGet(0x17B, 0) != 0) {
                        introTextId = 0x20;
                    } else if (flagGet(0x62, 2) != 0) {
                        flagSet(0x62, 0, 2);
                        introTextId = 0x22;
                    } else {
                        introTextId = 0x21;
                    }
                } else {
                    flagCount = flagCountRange(0x225, 0x28, 0);
                    if (flagCount >= 0xF) {
                        menuResetSubmenuState(state, &availability);
                        if (flagGet(0x17B, 0) != 0) {
                            introTextId = 0x20;
                        } else {
                            introTextId = 2;
                            priceOrCount = flagCount;
                        }
                    }
                }
            }
            gTextNumberArg = priceOrCount;
            gShopCrankyTextLines[0] = introTextId;
            break;
        case ACTOR_FUNKY_SHOP:
            textLines = gShopFunkyTextLines;
            if (state->itemSlot == SHOP_SLOT_AMMO_BELT) {
                textLines = gShopFunkyAmmoBeltTextLines;
            } else {
                entry2 = 3;
                funkyEntry3 = 4;
                if (state->itemSlot >= 0 && (((u8 *)inventory)[state->itemSlot] & 1)) {
                    entry2 = 5;
                    funkyEntry3 = 6;
                }
                gShopFunkyTextLines[2] = entry2;
                gShopFunkyTextLines[3] = funkyEntry3;
            }
            textParam1 = 7;
            break;
        }
        if (hasSecondAction != 0) {
            resQueueAttachActor(gCurrentActor, textParam1, textLines[8]);
        }
        resQueueAttachActor(gCurrentActor, textParam1, textLines[availability]);
        if (availability == 2 || availability == 3 || availability == 6 || availability == 7) {
            slotQueueInit(0);
            slotQueueUpdate(SLOT_COINS, 1, 0);
            slotQueueUpdate(SLOT_TEXT_NUMBER, 1, 0);
        }
    }
}


void menuDispatchSubmenuAction(MenuShopState *state, u8 *inventory, s32 firstVisit) {
    switch (state->step) {
    case SHOP_OFFER_STEP_SHOW_TEXT:
        menuFormatShopPurchaseText(state, inventory, firstVisit);
        break;
    case SHOP_OFFER_STEP_AWAIT_TEXT:
        if (!(gCurrentActor->flags & 0x02000000)) {
            state->step = 0;
            state->mode = state->nextMode;
            camResumePath();
        }
        break;
    }
}


extern Actor *gPrimaryPlayerActor;

s32 menuExitSubmenu(MenuShopState *state, u8 *inventory, s32 flagId) {
    s32 firstVisit = flagGet(flagId, 0) == 0;

    menuSelectNextShopOffer(state, inventory, firstVisit);
    state->mode = SHOP_MODE_OFFER;
    state->step = SHOP_OFFER_STEP_SHOW_TEXT;
    if (flagGet(0x61, 2) == 0) {
        if (firstVisit != 0) {
            playerWaypointPathStartPacked(gPrimaryPlayerActor, gCurrentActor, 0, 0x1B);
            camStartPath(0, 0, 1);
        } else {
            camStartPath(0, 4, 1);
            playerStateQueueCallback(0x1B, gCurrentActor, 0);
        }
    } else {
        playerStateQueueCallback(0x1B, gCurrentActor, 0);
        camStartPath(0, 0xB, 1);
    }
    currentActorClearFlag();
    gCurrentActor->flags |= 0x10000000;
    return firstVisit;
}



void menuTransitionToSubmenu(MenuShopState *state, u8 *inventory) {
    state->submenuEntered = 1;
    camStartPath(0, 0xF, 1);
    currentActorClearFlag();
    menuSelectNextShopOffer(state, inventory, 0);
    state->mode = SHOP_MODE_OFFER;
    state->step = SHOP_OFFER_STEP_SHOW_TEXT;
    playerStateQueueCallback(0x1B, gCurrentActor, 0);
}



void menuUpdateShopPurchaseStep(MenuShopState *state, u8 *inventory) {
    s32 textParam1;
    s32 textParam2;

    switch (state->step) {
    case SHOP_PURCHASE_STEP_AWAIT_SIGNAL:
        if (currentActorTestClearFlag() != 0) {
            currentActorClearFlag();
            state->step++;
        }
        break;
    case SHOP_PURCHASE_STEP_PROMPT_OPEN:
    case SHOP_PURCHASE_STEP_PROMPT:
        renderCallbacksRegister(menuDrawShopCostPrompt, gCurrentActor, 3);
        break;
    case SHOP_PURCHASE_STEP_CONFIRMED:
        if (menuIsSpecialMovePurchased(state) == 0) {
            slotQueueCancel(SLOT_COINS, 0);
            slotQueueCancel(SLOT_TEXT_NUMBER, 0);
            menuApplyPurchase(state, inventory);
            switch (state->itemSlot) {
            case SHOP_SLOT_MOVES:
            case SHOP_SLOT_SLAM:
                playerStateQueueCallback(0x52, 0, 0);
                gGlobalPauseFlags &= ~0x10030;
                gPlayerSlots->actor->flags |= 0x40000000;
                break;
            case SHOP_SLOT_INSTRUMENT:
                actorSpawn(0x144, 0);
                playerStateQueueCallback(PLAYER_CALLBACK_PLAY_INSTRUMENT, 0, 0);
                break;
            case SHOP_SLOT_WEAPON:
            case SHOP_SLOT_AMMO_BELT:
                actorSpawn(0x144, 0);
                actorScriptStartByIndex(gPlayerSlots->actor, 0x85);
                break;
            }
            camStartPath(gPlayerSlots->actor, 2, 1);
            state->mode = SHOP_MODE_DIALOGUE;
            state->step = SHOP_DIALOGUE_STEP_SHOW_TEXT;
        } else {
            camStartPath(0, 0xA, 1);
            flagSet(0x61, 1, 2);
            state->step++;
        }
        break;
    case SHOP_PURCHASE_STEP_DECLINED:
        textParam1 = -1;
        switch (gCurrentActor->actorType) {
        case ACTOR_CRANKY_SHOP:
            textParam1 = 8;
            if (menuIsSpecialMovePurchased(state) != 0) {
                state->submenuEntered = 1;
                menuTransitionToSubmenu(state, inventory);
                return;
            }
            textParam2 = 0xA;
            break;
        case ACTOR_CANDY_SHOP:
            textParam1 = 9;
            textParam2 = 0x11;
            break;
        case ACTOR_FUNKY_SHOP:
            textParam1 = 7;
            textParam2 = 0x10;
            break;
        }
        slotQueueCancel(SLOT_COINS, 0);
        slotQueueCancel(SLOT_TEXT_NUMBER, 0);
        camStartPath(gPlayerSlots->actor, 3, 1);
        state->mode = SHOP_MODE_EXITING;
        state->step = SHOP_EXITING_STEP_AWAIT_TEXT;
        resQueueAttachActor(gCurrentActor, textParam1, textParam2);
        break;
    }
}


void menuUpdateShopDialogueStep(MenuShopState *state, void *inventory, s32 flagId) {
    s32 textParam2;
    s32 textParam1;
    s32 extraTextParam;

    switch (state->step) {
    case SHOP_DIALOGUE_STEP_SHOW_TEXT:
        if (currentActorTestClearFlag() != 0) {
            extraTextParam = -1;
            gGlobalPauseFlags |= 0x10030;
            gPlayerSlots->actor->flags &= ~0x40000000;
            textParam1 = 0;
            textParam2 = -1;
            currentActorClearFlag();
            switch (state->itemSlot) {
            case SHOP_SLOT_MOVES:
                textParam2 = gShopCrankyMoveTextIds[gPlayerCharacterId[0]][((u8 *)inventory)[state->itemSlot]];
            case SHOP_SLOT_SLAM:
                if (textParam2 == -1) {
                    textParam2 = gShopCrankySlamTextIds[((u8 *)inventory)[state->itemSlot]];
                }
                textParam1 = 8;
                break;
            case SHOP_SLOT_INSTRUMENT:
                if (state->itemLevel == 1) {
                    if (menuOtherKongHasUpgrade(state, 1) == 0) {
                        extraTextParam = 0x15;
                    }
                    textParam2 = 0x12;
                } else if (gPlayerInventoryTable[0].melons == state->melonsBefore + 1) {
                    textParam2 = 0x14;
                } else {
                    textParam2 = 0x13;
                }
                textParam1 = 9;
                break;
            case SHOP_SLOT_WEAPON:
                textParam2 = gShopFunkyWeaponTextIds[state->itemLevel];
            case SHOP_SLOT_AMMO_BELT:
                if (textParam2 == -1) {
                    gTextNumberArg = slotQueueGetMaxValue(SLOT_AMMO, 0);
                    textParam2 = 0x15;
                }
                textParam1 = 7;
                break;
            }
            resQueueAttachActor(gCurrentActor, textParam1, textParam2);
            if (extraTextParam >= 0) {
                resQueueAttachActor(gCurrentActor, textParam1, extraTextParam);
            }
            state->step++;
        }
        break;
    case SHOP_DIALOGUE_STEP_AWAIT_TEXT:
        if (!(gCurrentActor->flags & 0x02000000)) {
            flagSet(flagId, 1, 0);
            camResumePath();
            state->step++;
        }
        break;
    case SHOP_DIALOGUE_STEP_AWAIT_SIGNAL:
        if (currentActorTestClearFlag() != 0) {
            menuTransitionToSubmenu(state, inventory);
        }
        break;
    }
}


void menuUpdateShopExitingStep(MenuShopState *state, u8 *inventory, s32 flagId) {
    s32 slotIndex;
    s32 camPathId;
    s32 textParam1;
    s32 textParam2;
    s32 queueItemId;
    s32 itemSlot;

    switch (state->step) {
    case SHOP_EXITING_STEP_AWAIT_TEXT:
        if (!(gCurrentActor->flags & 0x02000000)) {
            camResumePath();
            state->step++;
            flagSet(flagId, 1, 0);
        }
        break;
    case SHOP_EXITING_STEP_AWAIT_REFILL_TEXT:
        if (!(gCurrentActor->flags & 0x02000000)) {
            slotIndex = -1;
            camResumePath();
            state->step = SHOP_EXITING_STEP_AWAIT_SIGNAL;
            switch (gCurrentActor->actorType) {
            case ACTOR_FUNKY_SHOP:
                slotIndex = 2;
            case ACTOR_CANDY_SHOP:
                if (slotIndex < 0) {
                    slotIndex = 7;
                }
                slotQueueUpdate(slotIndex, 0, 0);
                break;
            }
        }
        break;
    case SHOP_EXITING_STEP_CHECK_REFILL:
        if (currentActorTestClearFlag() != 0) {
            camPathId = 1;
            queueItemId = -1;
            itemSlot = -1;
            currentActorClearFlag();
            playerResumeLocomotion(gPrimaryPlayerActor);
            switch (gCurrentActor->actorType) {
            case ACTOR_FUNKY_SHOP:
                textParam1 = 7;
                textParam2 = 0x11;
                queueItemId = 2;
                itemSlot = SHOP_SLOT_WEAPON;
            case ACTOR_CANDY_SHOP:
                if (queueItemId < 0) {
                    textParam1 = 9;
                    textParam2 = 0x10;
                    queueItemId = 7;
                    itemSlot = SHOP_SLOT_INSTRUMENT;
                }
                if (itemSlot >= 0 && (inventory[itemSlot] & 1)) {
                    if (slotQueueGetValue(queueItemId, 0) < slotQueueGetMaxValue(queueItemId, 0)) {
                        resQueueAttachActor(gCurrentActor, textParam1, textParam2);
                        slotQueueAddValue(queueItemId, 0, 0x3E7);
                        state->step = SHOP_EXITING_STEP_AWAIT_TEXT;
                        camPathId = 5;
                    }
                }
                break;
            }
            state->step += 2;
            camStartPath(0, camPathId, 1);
        }
        break;
    case SHOP_EXITING_STEP_AWAIT_SIGNAL:
        if (currentActorTestClearFlag() != 0) {
            currentActorClearFlag();
    case SHOP_EXITING_STEP_LEAVE: // ORIG: jump-table entry 3 (.rodata 0xb4) targets 0x1514, the one jal mapTransitionToPreviousOrExit inside the case-4 body; split cases emit a second copy (+32 bytes)
            mapTransitionToPreviousOrExit();
            state->step = SHOP_EXITING_STEP_DONE;
        }
        break;
    }
}


void menuDispatchCurrentMenuAction(MenuShopState *state, u8 *inventory, s32 flagId) {
    s32 firstVisit = flagGet(flagId, 0) == 0;

    switch (state->mode) {
    case SHOP_MODE_OFFER:
        menuDispatchSubmenuAction(state, inventory, firstVisit);
        break;
    case SHOP_MODE_PURCHASE:
        menuUpdateShopPurchaseStep(state, inventory);
        break;
    case SHOP_MODE_DIALOGUE:
        menuUpdateShopDialogueStep(state, inventory, flagId);
        break;
    case SHOP_MODE_EXITING:
        menuUpdateShopExitingStep(state, inventory, flagId);
        break;
    }
}

extern s32 gCurrentMap;

void menuUpdateCrankyShopActor(void) {
    s32 i;
    s32 count;
    s32 camPathId;
    MenuShopState *st;
    s32 pad;
    u8 *inventory;
    s32 flagId;
    s32 scriptId;

    behaviourFrameBegin();
    if (gCurrentMap == MAP_CRANKYS_LAB) {
        st = ((MenuShopActor *)gCurrentActor)->shop;
        inventory = gPlayerInventoryTable[0].kong[gPlayerCharacterId[0]].upgrades;
        if (!(gCurrentActor->flags & 0x10)) {
            if (flagGet(0x180, 0) != 0) {
                gCurrentActor->subState = CRANKY_PHASE_SHOP;
            } else {
                gCurrentActor->subState = CRANKY_PHASE_REWARD;
            }
        }
        if (gCurrentActor->subState != CRANKY_PHASE_REWARD) {
            flagId = 0x17F;
            if (mapGetHubWorldIndex(gCurrentWorldId, 0) != 7) {
                flagId = 0x177;
            }
            scriptId = 0x26E;
            if (!(gCurrentActor->flags & 0x10)) {
                if (menuExitSubmenu(st, inventory, flagId) != 0) {
                    scriptId = 0x26F;
                }
                actorScriptStart(gCurrentActor, scriptId);
            }
            menuDispatchCurrentMenuAction(st, inventory, flagId);
        } else {
            if (!(gCurrentActor->flags & 0x10)) {
                st->hubWorld = 7;
                if (flagGet(0x17F, 0) == 0) {
                    actorScriptStart(gCurrentActor, 0x26E);
                    camStartPath(0, 5, 1);
                    gCurrentActor->state = CRANKY_REWARD_INTRO_TEXT;
                    flagSet(0x64, 1, 2);
                } else {
                    count = 0;
                    i = 0;
                    do {
                        count += flagGet(i + 0x182, 0) != 0;
                        i++;
                    } while (i != 4);
                    if (count != 4) {
                        camPathId = 0;
                        gCurrentActor->state = CRANKY_REWARD_PROGRESS_TEXT;
                    } else {
                        camPathId = 6;
                        gCurrentActor->state = CRANKY_REWARD_GRANT_TEXT;
                        st->itemSlot = SHOP_SLOT_SLAM;
                        st->price = 0;
                        st->itemLevel = 1;
                        menuApplyPurchase(st, inventory);
                        flagSet(0x180, 1, 0);
                    }
                    playerWaypointPathStartPacked(gPrimaryPlayerActor, gCurrentActor, 0, 0x1B);
                    camStartPath(0, camPathId, 1);
                    currentActorClearFlag();
                    actorScriptStart(gCurrentActor, 0x26E);
                }
            }
            switch (gCurrentActor->state) {
            case CRANKY_REWARD_INTRO_TEXT:
                if (currentActorTestClearFlag() != 0) {
                    resQueueAttachActor(gCurrentActor, 8, 0x1C);
                    gCurrentActor->state = CRANKY_REWARD_AWAIT_EXIT;
                }
                break;
            case CRANKY_REWARD_AWAIT_EXIT:
                if (!(gCurrentActor->flags & 0x02000000)) {
                    playerResumeLocomotion(gPrimaryPlayerActor);
                    currentActorClearFlag();
                    camStartPath(0, 1, 1);
                    mapTransitionToPreviousOrExit();
                    gCurrentActor->state = CRANKY_REWARD_EXITED;
                }
                break;
            case CRANKY_REWARD_PROGRESS_TEXT:
                if (currentActorTestClearFlag() != 0) {
                    resQueueAttachActor(gCurrentActor, 8, 0x1D);
                    gCurrentActor->state = CRANKY_REWARD_AWAIT_EXIT;
                }
                break;
            case CRANKY_REWARD_GRANT_TEXT:
                if (currentActorTestClearFlag() != 0) {
                    resQueueAttachActor(gCurrentActor, 8, 0x1E);
                    gCurrentActor->state = CRANKY_REWARD_AWAIT_GRANT_TEXT;
                }
                break;
            case CRANKY_REWARD_AWAIT_GRANT_TEXT:
                if (!(gCurrentActor->flags & 0x02000000)) {
                    camResumePath();
                    gCurrentActor->state = CRANKY_REWARD_CELEBRATE;
                }
                break;
            case CRANKY_REWARD_CELEBRATE:
                if (currentActorTestClearFlag() != 0) {
                    playerStateQueueCallback(0x52, 0, 0);
                    gGlobalPauseFlags &= ~0x10030;
                    gPlayerSlots->actor->flags |= 0x40000000;
                    gCurrentActor->state = CRANKY_REWARD_CLOSING_TEXT;
                    currentActorClearFlag();
                    camStartPath(gPlayerSlots->actor, 2, 1);
                }
                break;
            case CRANKY_REWARD_CLOSING_TEXT:
                if (currentActorTestClearFlag() != 0) {
                    gGlobalPauseFlags |= 0x10030;
                    gTextNumberArg = 0xF;
                    resQueueAttachActor(gCurrentActor, 8, 0x1F);
                    gCurrentActor->state = CRANKY_REWARD_AWAIT_EXIT;
                }
                break;
            }
        }
    }
    if (gCurrentActor->flags & 0x10000000) {
        behaviourFrameBegin();
        actorScriptedCommandUpdate();
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

s32 menuDecodeAddressConstant(s32 val) {
    return val + 0x21F44F;
}



void menuUpdateCandyShopActor(void) {
    MenuShopState *st;
    u8 *inventory;
    s32 pad[4];
    s32 *dest;

    behaviourFrameBegin();
    if (gCurrentMap == MAP_CANDYS_MUSIC_SHOP) {
        st = ((MenuShopActor *)gCurrentActor)->shop;
        inventory = gPlayerInventoryTable[0].kong[gPlayerCharacterId[0]].upgrades;

        if (!(gCurrentActor->flags & 0x10)) {

            s32 *cur = (s32 *)controllerUpdate;
            s32 *end = (s32 *)controllerLatchPad;
            s32 sum = 0;

            if ((u32)cur < (u32)end) {
                do {
                    sum += *cur;
                    cur++;
                } while ((u32)cur < (u32)end);
            }

            if (sum != 0xA1C0EB24) {
                dest = (s32 *)menuDecodeAddressConstant((s32)csCmdExec + 0xFFDE0BB1);
                *dest = menuDecodeAddressConstant(0x03BE0BB9);
            }
            menuExitSubmenu(st, inventory, 0x175);
        }
        menuDispatchCurrentMenuAction(st, inventory, 0x175);
    }
    if (gCurrentActor->flags & 0x10000000) {
        behaviourFrameBegin();
        actorScriptedCommandUpdate();
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}
void menuUpdateFunkyShopActor(void) {
    behaviourFrameBegin();
    if (gCurrentMap == MAP_FUNKYS_STORE) {
        MenuShopState *st = ((MenuShopActor *)gCurrentActor)->shop;
        u8 *inventory = gPlayerInventoryTable[0].kong[gPlayerCharacterId[0]].upgrades;

        if (!(gCurrentActor->flags & 0x10)) {
            menuExitSubmenu(st, inventory, 0x176);
        }
        menuDispatchCurrentMenuAction(st, inventory, 0x176);
    }
    if (gCurrentActor->flags & 0x10000000) {
        behaviourFrameBegin();
        actorScriptedCommandUpdate();
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}


extern Mtx D_2000180;

Gfx *menuDrawTransformedWidgets(Gfx *dl, Actor *widgetActor) {
    MenuWidgetState *widget = widgetActor->customState;
    s32 i;

    gSPDisplayList(dl++, D_1000118);
    gSPMatrix(dl++, &D_2000180, G_MTX_LOAD | G_MTX_PUSH);
    gDPPipeSync(dl++);
    gDPSetCombineLERP(dl++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0);
    gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, widget->alpha);

    for (i = 0; i < 2; i++) {
        if (widget->text[i] != NULL) {
            gSPMatrix(dl++, &widget->mtx[i], G_MTX_LOAD | G_MTX_PUSH);
            dl = textDrawStringVtx(dl, gShopWidgetTextStyles[i].font, 0, 0, widget->text[i], 0x80);
            gSPPopMatrix(dl++, G_MTX_MODELVIEW);
        }
    }
    return dl;
}


void menuUpdateTransformedWidgets(void) {
    MenuWidgetState *widget = gCurrentActor->customState;
    s32 done = 0;
    MenuShopState *st = NULL;
    f32 mA[4][4];
    f32 mB[4][4];
    MenuTextIdPair textIds;
    s32 i;
    s32 lineHeight;

    if (widget->shopActor == NULL) {
        widget->shopActor = (MenuShopActor *)spawnNodeActivate(1, 0);
    }
    if (widget->shopActor != NULL) {
        st = widget->shopActor->shop;
    }
    if (st != NULL) {
        if (!(gCurrentActor->flags & 0x10)) {
            textIds = gShopWidgetNoText;
            guScaleF(mA, 0.6f, 0.6f, 1.0f);
            guTranslateF(mB, 640.0f, 800.0f, 0.0f);
            guMtxCatF(mA, mB, mA);
            guMtxF2L(mA, &widget->mtx[0]);
            lineHeight = textGetFontHeight(gShopWidgetTextStyles[1].font);
            guTranslateF(mB, 0.0f, lineHeight * 4, 0);
            guMtxCatF(mA, mB, mA);
            guMtxF2L(mA, &widget->mtx[1]);
            if (st->itemSlot == SHOP_SLOT_MOVES) {
                for (i = 0; i < 2; i++) {
                    textIds.id[i] = gShopWidgetMoveTextIds[gPlayerCharacterId[0]][st->itemLevel][i];
                }
            } else if (st->itemSlot == SHOP_SLOT_SLAM) {
                for (i = 0; i < 2; i++) {
                    textIds.id[i] = gShopWidgetSlamTextIds[st->itemLevel][i];
                }
            } else if (st->itemSlot == SHOP_SLOT_WEAPON) {
                widget->timer = 0x82;
                if (st->itemLevel >= 2) {
                    textIds.id[0] = gShopWidgetWeaponUpgradeTextIds[st->itemLevel];
                } else {
                    textIds.id[0] = gShopWidgetKongWeaponTextIds[gPlayerCharacterId[0]];
                }
            } else if (st->itemSlot == SHOP_SLOT_AMMO_BELT) {
                widget->timer = 0x82;
                textIds.id[0] = gShopWidgetAmmoBeltTextIds[st->itemLevel];
            } else if (st->itemSlot == SHOP_SLOT_INSTRUMENT) {
                widget->timer = 0x82;
                if (st->itemLevel == 1) {
                    textIds.id[0] = gShopWidgetKongInstrumentTextIds[gPlayerCharacterId[0]];
                } else if (st->requirementUnmet == 0) {
                    textIds.id[0] = gShopWidgetInstrumentUpgradeTextIds[st->itemLevel];
                } else {
                    textIds.id[0] = 0x32;
                }
            }
            for (i = 0; i < 2; i++) {
                if (textIds.id[i] >= 0) {
                    widget->text[i] = textTableGetString(0x27, textIds.id[i], 0);
                } else {
                    widget->text[i] = NULL;
                }
            }
        }
        if (widget->timer != 0) {
            widget->timer--;
            if (widget->timer == 0) {
                done = 1;
            }
        }
        switch (widget->timer) { // NUMERIC: frames left of the 130-frame caption timer: fade in at 120, fade out at 30
        case 0x78:
            gCurrentActor->state = SHOP_CAPTION_FADE_IN;
            break;
        case 0x1E:
            gCurrentActor->state = SHOP_CAPTION_FADE_OUT;
            break;
        }
        switch (gCurrentActor->state) {
        case SHOP_CAPTION_FADE_IN:
            widget->alpha += (0xFF - widget->alpha > 0x10) ? 0x10 : 0xFF - widget->alpha;
            break;
        case SHOP_CAPTION_FADE_OUT:
            widget->alpha -= (widget->alpha > 0x10) ? 0x10 : widget->alpha;
            break;
        }
        if (done == 0) {
            if (gCurrentActor->state != SHOP_CAPTION_HIDDEN) {
                renderCallbacksRegister(menuDrawTransformedWidgets, gCurrentActor, 3);
            }
            if (gCurrentActor->actorType == 0x140) {
                actorUpdateModelMatrix(gCurrentActor, 0);
            }
        } else {
            actorDespawn(gCurrentActor);
        }
    }
}


void menuUpdateOverlayWidgetActor(void) {
    menuUpdateTransformedWidgets();
}
