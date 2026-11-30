#include "common.h"
#include "actor.h"
#include "proto/bonus/0_controller.h"
#include "proto/bonus/12A0_reel_game.h"
#include "proto/boot/3630_string.h"
#include "proto/boot/3D20_sprintf.h"
#include "proto/global/1025E0_gfx_resource.h"
#include "proto/global/103AB0_view_effects.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/126260_command_queue.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/13A7A0_n_sndplayer.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/450_main_loop.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/9DD70.h"
#include "proto/global/A7710_countdown_timer.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/CC800_player_setup.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/FCCD0_slot_queue.h"

enum BonusMazePhase {
    BONUS_MAZE_INTRO_PATH = 0,
    BONUS_MAZE_RUNNING = 1,
    BONUS_MAZE_DONE = 2
};

enum BonusControllerState {
    BONUS_CTRL_RUNNING = 0,
    BONUS_CTRL_STOP_TIMER = 1,
    BONUS_CTRL_WIN = 18,
    BONUS_CTRL_COUNT_HIT = 39,
    BONUS_CTRL_SHOW_COUNTER = 40,
    BONUS_CTRL_LOSE = 55
};

extern Gfx D_1000118;
extern Gfx D_2000180;

enum BonusSetupStep {
    BONUS_SETUP_WAIT_CUE = 0,
    BONUS_SETUP_RULES = 1,
    BONUS_SETUP_STARTED = 2
};

// Bonus challenge controller component (Actor+0x178): setup step and the remaining-count HUD.
typedef struct BonusCounterState {
    /* 0x00 */ u16 setupStep;
    /* 0x02 */ s16 counterShown;
    /* 0x04 */ s16 countLeft;
    /* 0x06 */ u8 pad6[2];
    /* 0x08 */ u8 counterState;
    /* 0x09 */ u8 labelTextId;
} BonusCounterState;

typedef struct BonusCounterActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ BonusCounterState *counter;
} BonusCounterActor;

Gfx *bonusRenderCounterHud(Gfx *gdl, Actor *actor) {
    BonusCounterState *counter = ((BonusCounterActor *)actor)->counter;

    if (hudCanRender()) {
        gSPDisplayList(gdl++, &D_1000118);
        gdl = playerViewSetPrimaryViewport(gdl);
        gDPSetCombineMode(gdl++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
        gDPSetPrimColor(gdl++, 0, 0, 255, 255, 255, 255);
        gSPMatrix(gdl++, &D_2000180, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gdl = hudDrawRollingCounter(
            textDrawAnimated(gdl, counter->labelTextId, TEXT_ANIM_HUD_LABEL, 30.0f, 36.0f, 0.0f, 1.5f),
            0x26, 0x32, &counter->counterShown, counter->countLeft, &counter->counterState);
    }
    return gdl;
}

void bonusInitSounds(void) {
    spawnNodeActivateAndSetState(1, ENEMY_DEAD, 0);
    spawnNodeActivateAndSetState(2, ENEMY_DEAD, 0);
    spawnNodeActivateAndSetState(3, ENEMY_DEAD, 0);
    spawnNodeActivateAndSetState(4, ENEMY_DEAD, 0);
    spawnNodeActivateAndSetState(5, ENEMY_DEAD, 0);
}

// Maze challenge component (Actor+0x178): looping sound (0x1E6) pitch, beep timer and camera path delay.
typedef struct BonusMazeState {
    /* 0x00 */ u16 beepTimer;
    /* 0x02 */ u8 pad2[2];
    /* 0x04 */ struct GfSndState *sndState;
    /* 0x08 */ s16 targetPitch;
    /* 0x0A */ s16 pitch;
    /* 0x0C */ u8 padC[0xC];
    /* 0x18 */ u16 pathDelay;
} BonusMazeState;

typedef struct BonusMazeActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ BonusMazeState *maze;
} BonusMazeActor;

extern Actor *gCurrentActor;
extern Actor *gActivePlayerActor;
extern Actor *gPrimaryPlayerActor;
extern s32 gCurrentMap;
extern s16 gPreviousMap;
extern u16 gEnemyDefeatCount;
extern u16 gMinigameCoinCount;
s32 sBonusChallengeResources[17] = {
    0x0E, 0x0F, 0x11, 0x10, 0x0D, 0x12, 0x13, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E,
};


void bonusControllerUpdate(void) {
    s16 i;
    BonusCounterState *counter;
    u8 challengeType;
    u8 targetCount;
    u8 *messageText;
    u8 hasMessage;
    u8 triggerKind;
    u8 endOnTrigger;
    u8 *msgBuf;
    s32 pad5C;
    s32 pad58;
    u8 *msgBufCount;
    s32 pad50;
    s32 pad4C;
    s32 sfxId;
    s32 pad44;

    counter = ((BonusCounterActor *)gCurrentActor)->counter;
    behaviourFrameBegin();
    challengeType = gBehaviourExtraState->challengeType;
    targetCount = gBehaviourExtraState->targetCount;
    commandQueuePush(gPrimaryPlayerActor, gPrimaryPlayerActor->x, gPrimaryPlayerActor->y + 30.0f, gPrimaryPlayerActor->z, 0xFF, 0xFF, 0xFF, 0xFF, 0);
    if (!(gCurrentActor->flags & 0x10)) {
        hasMessage = 0;
        currentActorClearFlag();
        gBehaviourAnimState->flags |= 0x80;
        slotQueueSetDisplayMode(SLOT_AMMO, 0, SLOT_DISPLAY_INFINITE);
        slotQueueSetDisplayMode(SLOT_ABILITY_ENERGY, 0, SLOT_DISPLAY_INFINITE);
        slotQueueSetDisplayMode(SLOT_THROW_AMMO, 0, SLOT_DISPLAY_UNAVAILABLE);
        gCurrentActor->state = BONUS_CTRL_RUNNING;
        hudSpawnCountdownTimer(0xDC, 0x2A, gBehaviourExtraState->timeLimit);
        switch (challengeType) {
        case 14:
            csModelStateSetByte((randomNonNegative() >> 15) % 32767 % 4, 1, 1);
            /* fallthrough */
        case BONUS_DEFEAT_ENEMIES:
        case 4:
        case 13:
tail:
            messageText = textTableGetString(0x1A, 2, 1);
            hasMessage = 1;
            break;
        case BONUS_FORCED_KONG:
            playerSetKongByActorType(8);
            gActivePlayerActor->state = PLAYER_STATE_IDLE;
            gActivePlayerActor->subState = 0;
            actorScriptStartByIndex(gActivePlayerActor, 9);
            gActivePlayerActor->speedXZ = 0.0f;
            playerInitMoveParams();
            goto tail;
        case 1:
        case 10:
        case 12:
        case 16:
            counter->counterShown = 0;
            break;
        case BONUS_SURVIVE_TIMER:
            bonusInitSounds();
            break;
        case 5:
            bonusInitSounds();
            /* fallthrough */
        case BONUS_COLLECT_COINS:
        case 6:
        case 7:
        case 8:
        case 11:
            gMinigameCoinCount = 0;
            messageText = textTableGetString(0x1A, 3, 1);
            hasMessage = 1;
            break;
        case BONUS_PICK_RANDOM_NODE:
            spawnNodeActivate((randomNonNegative() >> 15) % 32767 % 8 + 0x11, 0)->bonusPicked = 1;
            break;
        }
        if (hasMessage != 0) {
            counter->labelTextId = gfxResourceCreate(TEXT_FONT_LABEL, messageText, TEXT_ANIM_HUD_LABEL, 0.0f, 0.0f, 0.0f);
            gfxResourceSetTimer(counter->labelTextId, 0.0f);
            counter->countLeft = targetCount;
            counter->counterShown = targetCount;
        }
    }
    if (gCurrentActor->state == BONUS_CTRL_RUNNING) {
        for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
            if (gActorGlobalState.volumeTriggerQueueOp[i] == ACTOR_MSG_COMMAND) {
                endOnTrigger = 1;
                triggerKind = gActorGlobalState.volumeTriggerQueueId[i][1]; // low byte of the record's second s16 (1295B0 reads the same word as the actor state)
                switch (challengeType) {
                case BONUS_DEFEAT_ENEMIES:
                    if (counter->countLeft != 0) {
                        if (counter->countLeft >= 2) {
                            messageText = textTableGetString(0x1A, 0xF, 1);
                            msgBuf = heapAlloc(strlen(messageText) + 5);
                            heapFreeDeferred(msgBuf);
                            _sprintf(msgBuf, "%d %s", counter->countLeft, messageText);
                        } else {
                            msgBuf = textTableGetString(0x1A, 0x10, 1);
                        }
                        textSpawnMarkerChecked(0, 0, 0x8C, msgBuf, 0, 0x28, 8, 8);
                        endOnTrigger = 0;
                    }
                    break;
                case 16:
                    if (counter->counterShown == 0 && triggerKind != 0x28) {
                        textSpawnMarkerChecked(0, 0, 0x8C, textTableGetString(0x1A, 0x17, 1), 0, 0x28, 8, 8);
                        endOnTrigger = 0;
                    }
                    if (triggerKind == 0x28) {
                        endOnTrigger = 0;
                    }
                    break;
                case BONUS_COLLECT_COINS:
                    if (slotQueueGetValue(SLOT_MINIGAME_COINS, 0) < targetCount) {
                        if (counter->countLeft >= 2) {
                            messageText = textTableGetString(0x1A, 0x11, 1);
                            msgBufCount = heapAlloc(strlen(messageText) + 5);
                            _sprintf(msgBufCount, "%d %s", targetCount - slotQueueGetValue(SLOT_MINIGAME_COINS, 0), messageText);
                        } else {
                            msgBufCount = textTableGetString(0x1A, 0x12, 1);
                        }
                        textSpawnMarkerChecked(0, 0, 0x8C, msgBufCount, 0, 0x28, 8, 8);
                        endOnTrigger = 0;
                    }
                    break;
                case 7:
                case 8:
                case BONUS_PICK_RANDOM_NODE:
                case 11:
                case BONUS_FORCED_KONG:
                    endOnTrigger = 0;
                    break;
                case 12:
                case 13:
                    endOnTrigger = 0;
                    if (triggerKind != 0x12) {
                        if (triggerKind == 0x27) {
                            gCurrentActor->goalTriggerHits += 1;
                            if (gCurrentActor->goalTriggerHits >= 3) {
                                csModelStateSetFirstByte(2, 0xA);
                            }
                        } else {
                            bonusEndLose(1, 1);
                        }
                    }
                    break;
                }
                if (endOnTrigger != 0) {
                    bonusEndWin(1, 0xE);
                    spawnNodesSetRespawnHold(0);
                }
            }
        }
    }
    if (gCurrentActor->state == BONUS_CTRL_RUNNING) {
        switch (challengeType) {
        case BONUS_FORCED_KONG:
            volumeTriggerApplyActorState();
            /* fallthrough */
        case 4:
        case 11:
        case 13:
        case 14:
            if (counter->countLeft == 0) {
                bonusEndWin(1, 0xE);
            }
            /* fallthrough */
        case BONUS_DEFEAT_ENEMIES:
            if (MAX(0, targetCount - gEnemyDefeatCount) != counter->countLeft) {
                gfxResourceSetTimer(counter->labelTextId, 3.1415927f);
                counter->countLeft = MAX(0, targetCount - gEnemyDefeatCount);
            }
            goto render;
        case 7:
        case 8:
            volumeTriggerApplyActorState();
            goto render;
        case 5:
            if (gCurrentMap == MAP_SPLISH_SPLASH_SALVAGE_3 && counter->countLeft == 1) {
                if (gCurrentActor->subState == 0) {
                    gCurrentActor->subState += 1;
                    csSendActorMessagePayload(0, 0);
                    csSendActorMessagePayload(1, 0);
                    csSendActorMessagePayload(2, 0);
                }
            }
            /* fallthrough */
        case 6:
            if (counter->countLeft == 0) {
                bonusEndWin(1, 0xE);
            }
            /* fallthrough */
        case BONUS_COLLECT_COINS:
            if (MAX(0, targetCount - slotQueueGetValue(0xB, 0)) != counter->countLeft) {
                gfxResourceSetTimer(counter->labelTextId, 3.1415927f);
                counter->countLeft = MAX(0, targetCount - slotQueueGetValue(0xB, 0));
            }
render:
            if (counter->setupStep >= 2) {
                renderCallbacksRegister(bonusRenderCounterHud, gCurrentActor, 3);
            }
            break;
        case BONUS_PICK_RANDOM_NODE:
        case 10:
        case 12:
        case 16:
            volumeTriggerApplyActorState();
            break;
        }
    }
    switch (counter->setupStep) {
    case BONUS_SETUP_WAIT_CUE:
        if (currentActorTestClearFlag() != 0) {
            currentActorClearFlag();
            if (gPreviousMap == MAP_HIDEOUT_HELM) {
                resQueueSetValue(2);
            }
            resQueueAttachActor(gCurrentActor, 0, sBonusChallengeResources[challengeType]);
            counter->setupStep += 1;
        }
        break;
    case BONUS_SETUP_RULES:
        if (!(gCurrentActor->flags & 0x02000000)) {
            camResumePath();
            hudCountdownTimerStart(gCurrentActor->parentActor);
            switch (gCurrentMap) {
            case 3:
            case 0x23:
            case 0x32:
            case 0xA5:
            case 0xC9:
            case 0xCA:
            case 0xD1:
            case 0xD2:
            case 0xD3:
            case 0xD4:
                sfxId = 0x75;
                break;
            default:
                switch (challengeType) {
                case 1:
                    sfxId = 0x59;
                    break;
                case BONUS_DEFEAT_ENEMIES:
                    sfxId = 0x52;
                    break;
                default:
                    sfxId = 8;
                    break;
                }
                break;
            }
            sfxAllocateChannel(sfxId, 1.0f);
            counter->setupStep += 1;
        }
        break;
    }
    switch (gCurrentActor->state) {
    case BONUS_CTRL_RUNNING:
        if ((challengeType == 1 || challengeType == BONUS_DEFEAT_ENEMIES || challengeType == BONUS_COLLECT_COINS || challengeType == 16) && gPrimaryPlayerActor->y < 0.0f) {
            bonusEndLose(1, 1);
            return;
        }
        if (challengeType == 4 && gPrimaryPlayerActor->y < -20.0f) {
            sfxPlayFromActorWithAltitudeCheck(gCurrentActor, 0x362, 0xFF, 0x7F, 0);
            bonusEndLose(0, 1);
            camStartPath(gCurrentActor, 1, 1);
            return;
        }
        if (gPrimaryPlayerActor->state == 0x73) {
            if (challengeType == 1) {
                bonusEndLose(1, 0x13);
                return;
            }
            bonusEndLose(1, 1);
            return;
        }
        if (challengeType == BONUS_SURVIVE_TIMER && gPrimaryPlayerActor->state == PLAYER_STATE_HURT_DAMAGE) {
            bonusEndLose(1, 0x14);
            return;
        }
        if (gCurrentActor->parentActor->state == COUNTDOWN_EXPIRED) {
            if (challengeType == BONUS_SURVIVE_TIMER) {
                bonusEndWin(1, 0x15);
                return;
            }
            bonusEndLose(1, 0x16);
            return;
        }
        break;
    case BONUS_CTRL_STOP_TIMER:
        gCurrentActor->parentActor->state = COUNTDOWN_STOPPED;
        gCurrentActor->state += 1;
        break;
    case BONUS_CTRL_COUNT_HIT:
        gfxResourceSetTimer(counter->labelTextId, 3.1415927f);
        counter->countLeft -= 1;
        if (counter->countLeft == 0) {
            bonusEndWin(1, 0xE);
            return;
        }
        gCurrentActor->state = BONUS_CTRL_RUNNING;
        break;
    case BONUS_CTRL_SHOW_COUNTER:
        counter->counterShown = 1;
        gCurrentActor->state = BONUS_CTRL_RUNNING;
        break;
    case BONUS_CTRL_LOSE:
        bonusEndLose(1, 1);
        return;
    case BONUS_CTRL_WIN:
        bonusEndWin(1, 0xE);
        break;
    }
}

Gfx *bonusSetupHudGdl(Gfx *gdl, u8 unused) {
    gSPDisplayList(gdl++, &D_1000118);
    gDPSetCombineMode(gdl++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(gdl++, 0, 0, 255, 255, 255, 255);
    return gdl;
}


s32 bonusGetSoundForMap(void) {
    switch (gCurrentMap) {
    case MAP_BEAVER_BRAWL:
        return 0x261;
    case MAP_KRITTER_KARNAGE:
        return 0x262;
    case MAP_ARENA_AMBUSH:
        return 0x263;
    case MAP_MORE_KRITTER_KARNAGE:
        return 0x264;
    case MAP_KAMIKAZE_KREMLINGS:
        return 0x265;
    case MAP_FOREST_FRACAS:
        return 0x266;
    case MAP_BISH_BASH_BRAWL:
        return 0x267;
    case MAP_PLINTH_PANIC:
        return 0x268;
    case MAP_PINNACLE_PALAVER:
        return 0x269;
    case MAP_SHOCKWAVE_SHOWDOWN:
        return 0x26A;
    default:
        return -1;
    }
}

extern ALBank *gSfxBank;
extern PlayerState *gActivePlayerState;

void bonusMazeChallengeUpdate(void) {
    BonusMazeState *maze;

    maze = ((BonusMazeActor *)gCurrentActor)->maze;
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        maze->beepTimer = 0x12C;
        maze->pitch = 0;
        maze->targetPitch = 0;
        n_alSndpPlay(gSfxBank, 0x1E6, 0, 0x40, 1.0f, 0x80, &maze->sndState);
        hudSpawnCountdownTimer(0xDC, 0x2A, gBehaviourExtraState->timeLimit);
        spawnNodeActivateAndSetState(1, ENEMY_DEAD, 0x10);
        spawnNodeActivateAndSetState(2, ENEMY_DEAD, 0x10);
        spawnNodeActivateAndSetState(3, ENEMY_DEAD, 0x10);
        spawnNodeActivateAndSetState(4, ENEMY_DEAD, 0x10);
        gCurrentActor->state = BONUS_MAZE_INTRO_PATH;
        gCurrentActor->subState = 0;
        camRequestPathLength();
        maze->pathDelay = camStartPath(0, 0, 1);
    }
    switch (gCurrentActor->state) {
    case BONUS_MAZE_INTRO_PATH:
        if (maze->pathDelay != 0) {
            maze->pathDelay--;
        } else {
            hudCountdownTimerStart(gCurrentActor->parentActor);
            gCurrentActor->state = BONUS_MAZE_RUNNING;
        }
        break;
    case BONUS_MAZE_RUNNING:
        if (gCurrentActor->parentActor->state == COUNTDOWN_EXPIRED) {
            textSpawnMarkerChecked(0x81, 0, 0x78, textTableGetString(0x1A, 0x15, 1), 0, 0x28, 8, 8);
            spawnNodesSetRespawnHold(0);
            sfxAllocateChannel(0x28, 1.0f);
            actorSpawnNodeEntryScaled(0x56, 588.0f, 240.0f, 582.0f, 0, 0, bonusGetSoundForMap(), 0);
            gCurrentActor->state = BONUS_MAZE_DONE;
        }
        if (gPrimaryPlayerActor->state == 0x39) {
            mapTransitionToPreviousOrExit();
            playerAddHealthDelta(0, 0x40);
            gCurrentActor->state = BONUS_MAZE_DONE;
        }
        break;
    }
    {
        s32 decayedPitch = maze->targetPitch - 0x96;
        maze->beepTimer--;
        if (decayedPitch < 0x1F40) {
            maze->targetPitch = 0x1F40;
        } else {
            maze->targetPitch = decayedPitch;
        }
    }
    {
        s32 steppedPitch = maze->pitch + 0x3E8;
        if (maze->targetPitch < steppedPitch) {
            maze->pitch = maze->targetPitch;
        } else {
            maze->pitch = steppedPitch;
        }
    }
    n_alSndpPostEvent(maze->sndState, SNDP_EVT_VOL, maze->pitch);
    if (gActivePlayerState->stateFlags & 0xC0000) {
        if (maze->beepTimer < 0x129) {
            maze->beepTimer = 0x12C;
            if (gActivePlayerState->stateFlags & 0x40000) {
                if (((randomNonNegative() >> 15) % 1000) & 1) {
                    sfxPlayOnFreeSlot(0x1E7, 0x7FFF, 64.0f, 1.0f, 0x14, 0x80);
                } else {
                    sfxPlayOnFreeSlot(0x1EA, 0x7FFF, 64.0f, 1.0f, 0x14, 0x80);
                }
            } else {
                sfxPlayOnFreeSlot(0x1E8, 0x7FFF, 64.0f, 1.0f, 0x14, 0x80);
            }
        }
        {
            s32 boostedPitch = maze->targetPitch + 0x4650;
            if (boostedPitch >= 0x8000) {
                maze->targetPitch = 0x7FFF;
            } else {
                maze->targetPitch = boostedPitch;
            }
        }
        gActivePlayerState->stateFlags &= ~0xC0000;
    }
    switch (maze->beepTimer) { // NUMERIC: beep countdown frames: beeps at 80, 60, 40, 20 and 0 frames left
    case 0x0:
    case 0x14:
    case 0x28:
    case 0x3C:
    case 0x50:
        sfxPlayOnFreeSlot(0x1E9, 0x7FFF - maze->beepTimer * 0x96, 64.0f, 1.0f, 0xA, 0x80);
        if (maze->beepTimer == 0) {
            maze->beepTimer = 0xC8;
        }
        break;
    }
}
