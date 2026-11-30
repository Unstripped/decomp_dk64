#include "common.h"
#include "actor.h"
#include "boss.h"
#include "sched.h"
#include "proto/boot/3D20_sprintf.h"
#include "proto/boss/3840_script.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/103AB0_view_effects.h"
#include "proto/global/10D2D0_health_hud.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/117190_menu_transition.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/13A7A0_n_sndplayer.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C910.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/450_main_loop.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/A7710_countdown_timer.h"
#include "proto/global/FCCD0_slot_queue.h"
#include "proto/global/7130_sfx.h"

enum BossTeleportStep {
    BOSS_TELEPORT_FADE_OUT = 0,
    BOSS_TELEPORT_MOVE = 1,
    BOSS_TELEPORT_FADE_IN = 2
};

typedef struct {
    u8 map;
    u8 pad1;
    s16 flag;
    u8 stage;
    u8 nextStage;
} BossStageEntry;

s16 sBossRoundFirstCamPath[5] = { 4, 3, 6, 20, 4 };
s16 sBossRoundRetryCamPath[5] = { 45, 45, 45, 45, 45 };
s16 sBossRoundRepeatCamPath[5] = { 4, 3, 6, 3, 4 };
s16 sBossRoundTimeUpCamPath[5] = { 11, 11, 11, 11, 11 };
BossStageEntry sBossStageTable[8] = {
    { 0x08, 0, 0x68, 0, 20 },
    { 0x53, 0, 0x69, 0, 20 },
    { 0x6F, 0, 0x6B, 0, 20 },
    { 0x9A, 0, 0x6A, 0, 20 },
    { 0xC4, 0, 0x6D, 11, 0 },
    { 0xC5, 0, 0x67, 11, 20 },
    { 0xC7, 0, 0x6C, 3, 1 },
    { 0 },
};

void bossInitScriptData(const u8 *data) {
    s16 i;
    u8 (*dst)[2];

    if (gBehaviourAnimState->path != NULL) {
        heapFree(gBehaviourAnimState->path);
    }
    gBehaviourExtraState->pathCount = *data;
    gBehaviourAnimState->path = heapAlloc(*data * 2);
    dst = gBehaviourAnimState->path;
    for (i = 0; i < *data; i++) {
        (*dst)[0] = data[i + 1];
        (*dst)[1] = 0;
        dst++;
    }
}

typedef struct BossB_Struct_800278F4 {
    char pad0[8];
    f32 x;
    f32 y;
} BossB_Struct_800278F4;

void bossLerpCoords(BossB_Struct_800278F4 *coords, f32 factor, s16 targetY, s16 targetX) {
    coords->y += ((f32)targetY - coords->y) * factor;
    coords->x += ((f32)targetX - coords->x) * factor;
}

void bossPickRandomWaypoint(BossScriptState *state, const u8 *waypointRanges) {
    u8 prev = gBehaviourWorkState->waypointIndex;
    do {
        s32 rand = randomNonNegative() >> 15;
        u8 offset = state->scriptPos;
        gBehaviourWorkState->waypointIndex = waypointRanges[offset] + ((rand % 65536) % (waypointRanges[offset + 1] - waypointRanges[offset] + 1));
    } while (gBehaviourWorkState->waypointIndex == prev);
    state->scriptPos += 2;
}

extern Actor *gCurrentActor;

void bossPickFarthestWaypoint(BossScriptState *state, const u8 *waypointRanges) {
    s16 i;
    s32 maxDist = 0;

    for (i = waypointRanges[state->scriptPos]; i <= waypointRanges[state->scriptPos + 1]; i++) {
        u8 idx = gBehaviourAnimState->path[i][0];
        Actor *actor = gCurrentActor;
        ZoneEntry *pt = &gBehaviourZone->entries[idx];
        f32 dz = actor->z - pt->z;
        f32 dx = actor->x - pt->x;
        f32 dy = actor->y - pt->y;
        s32 dist = sqrtf((dz * dz) + ((dx * dx) + (dy * dy)));

        if (dist > maxDist) {
            maxDist = dist;
            gBehaviourWorkState->waypointIndex = i;
        }
    }
    state->scriptPos += 2;
}


// Boss actor: Actor plus its component pointers (0x178 script state, 0x17C per-boss state).
typedef struct BossActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ BossScriptState *scriptState;
    /* 0x17C */ void *typeState;
} BossActor;

extern Actor *gPrimaryPlayerActor;
extern u8 gGameMode;
extern u8 gScreenRenderFlags;
extern s8 gLetterboxRetractTimer;


#define BOSS_ACTOR ((BossActor *)gCurrentActor)

u8 bossScriptStep(const u8 *script, u16 turnSpeed, f32 fwdSpeed) {
    PlayerState *playerData;
    BossScriptState *scriptState;
    u8 advanceScript;
    u8 didLoop;
    u8 pos;

    playerData = gPrimaryPlayerActor->customState;
    scriptState = BOSS_ACTOR->scriptState;
    didLoop = 0;
    advanceScript = 1;
    switch (BOSS_ACTOR->base.state) {
    case BOSS_OP_WAIT_FLAG:
        advanceScript = 0;
        if (BOSS_ACTOR->base.subState != 0) {
            if (currentActorTestClearFlag() != 0) {
                advanceScript = 1;
            }
        } else {
            currentActorClearFlag();
            BOSS_ACTOR->base.subState = 1;
        }
        break;
    case BOSS_OP_CAM_PATH:
        camStartPath(gCurrentActor, script[scriptState->scriptPos++], 1);
        break;
    case BOSS_OP_END_CUTSCENE:
        if (gGameMode == GAME_MODE_CAM_PATH) {
            camEndPath(playerData->camActor);
        }
        gLetterboxRetractTimer = 0;
        BOSS_ACTOR->base.flags &= ~4;
        gScreenRenderFlags |= 0x10;
        scriptState->unk4 = script[scriptState->scriptPos++] * 30;
        break;
    case BOSS_OP_SET_SPEED:
        actorSetTargetSpeed(gCurrentActor, script[scriptState->scriptPos++]);
        break;
    case BOSS_OP_SET_TYPE_BYTE:
        {
            u8 *p = BOSS_ACTOR->typeState;
            *p = script[scriptState->scriptPos++];
        }
        break;
    case BOSS_OP_ATTACH_RESOURCE:
        resQueueAttachActor(gCurrentActor, script[scriptState->scriptPos], script[scriptState->scriptPos + 1]);
        scriptState->scriptPos += 2;
        break;
    case BOSS_OP_PATROL:
patrol:
        actorMoveWithinZone(BOSS_OP_PATROL, gBehaviourWorkState->targetX, gBehaviourWorkState->targetZ, turnSpeed, fwdSpeed);
        if (patrolPathStep(BOSS_ACTOR->base.state, 0) == 0) {
            advanceScript = 0;
        }
        break;
    case BOSS_OP_SET_FLAG:
        gBehaviourWorkState->flags |= 0x20;
        break;
    case BOSS_OP_SHOW:
        BOSS_ACTOR->base.flags |= 4;
        break;
    case BOSS_OP_HIDE:
        BOSS_ACTOR->base.flags &= ~4;
        break;
    case BOSS_OP_SCRIPT_START:
        actorScriptStart(gCurrentActor, (script[scriptState->scriptPos] << 8) + script[scriptState->scriptPos + 1]);
        scriptState->scriptPos += 2;
        break;
    case BOSS_OP_WAIT_FRAMES:
        advanceScript = 0;
        if (BOSS_ACTOR->base.subState == 0) {
            pos = scriptState->scriptPos;
            scriptState->vars[0] = (script[pos] << 8) + script[pos + 1];
            scriptState->scriptPos = pos + 2;
            BOSS_ACTOR->base.subState = 1;
        } else {
            scriptState->vars[0] -= 1;
            if (scriptState->vars[0] == 0) {
                advanceScript = 1;
            }
        }
        break;
    case BOSS_OP_CHASE:
        advanceScript = 0;
        if (BOSS_ACTOR->base.subState == 0) {
            pos = scriptState->scriptPos;
            scriptState->vars[0] = script[pos];
            scriptState->scriptPos = pos + 1;
            BOSS_ACTOR->base.subState = 1;
            actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->chaseSpeed);
        } else {
            actorMoveWithinZone(BOSS_OP_CHASE, gBehaviourWorkState->targetActor->x, gBehaviourWorkState->targetActor->z, turnSpeed, fwdSpeed);
            scriptState->vars[0] -= 1;
            if ((scriptState->vars[0] == 0) || (playerData->stateFlags & 0x80000)) {
                playerData->stateFlags &= ~0x80000;
                advanceScript = 1;
                actorSetTargetSpeed(gCurrentActor, gBehaviourExtraState->targetSpeed);
            }
        }
        break;
    case BOSS_OP_WAIT_GROUND:
        if (!(BOSS_ACTOR->base.contactFlags & 1)) {
            advanceScript = 0;
        }
        break;
    case BOSS_OP_WAIT_SIGNAL:
        if (BOSS_ACTOR->base.subState == 0) {
            advanceScript = 0;
        }
        break;
    case BOSS_OP_LOOP_MARK:
        scriptState->loopPos = scriptState->scriptPos;
        break;
    case BOSS_OP_LOOP:
        scriptState->scriptPos = scriptState->loopPos;
        break;
    case BOSS_OP_LOOP_IF_FLAG:
        if (gBehaviourWorkState->flags & 8) {
            scriptState->scriptPos = scriptState->loopPos;
        }
        break;
    case BOSS_OP_COUNT_DOWN:
        pos = scriptState->scriptPos;
        if (scriptState->vars[script[pos]] != 0) {
            scriptState->vars[script[pos]] -= 1;
            advanceScript = 0;
        } else {
            scriptState->scriptPos = pos + 1;
        }
        break;
    case BOSS_OP_SET_VAR:
        scriptState->vars[script[scriptState->scriptPos]] = script[scriptState->scriptPos + 1];
        scriptState->scriptPos += 2;
        didLoop = 1;
        break;
    case BOSS_OP_SET_BYTE_VAR:
        scriptState->byteVars[script[scriptState->scriptPos]] = script[scriptState->scriptPos + 1];
        scriptState->scriptPos += 2;
        didLoop = 1;
        break;
    case BOSS_OP_CLEAR_FLAG:
        gBehaviourWorkState->flags &= ~0x10;
        didLoop = 1;
        break;
    case BOSS_OP_SET_TIMER:
        gBehaviourWorkState->timer = script[scriptState->scriptPos++];
        didLoop = 1;
        break;
    case BOSS_OP_RANDOM_WAYPOINT:
        bossPickRandomWaypoint(scriptState, script);
        advanceScript = 0;
        BOSS_ACTOR->base.state = BOSS_OP_PATROL;
        BOSS_ACTOR->base.subState = 0;
        goto patrol;
    case BOSS_OP_FARTHEST_WAYPOINT:
        bossPickFarthestWaypoint(scriptState, script);
        advanceScript = 0;
        BOSS_ACTOR->base.state = BOSS_OP_PATROL;
        BOSS_ACTOR->base.subState = 0;
        goto patrol;
    case BOSS_OP_NEXT_WAYPOINT:
        gBehaviourWorkState->waypointIndex++;
        if (script[scriptState->scriptPos + 1] < gBehaviourWorkState->waypointIndex) {
            gBehaviourWorkState->waypointIndex = script[scriptState->scriptPos];
        }
        scriptState->scriptPos += 2;
        advanceScript = 0;
        BOSS_ACTOR->base.state = BOSS_OP_PATROL;
        BOSS_ACTOR->base.subState = 0;
        goto patrol;
    case BOSS_OP_GOTO_WAYPOINT:
        gBehaviourWorkState->waypointIndex = script[scriptState->scriptPos++];
        advanceScript = 0;
        BOSS_ACTOR->base.state = BOSS_OP_PATROL;
        BOSS_ACTOR->base.subState = 0;
        goto patrol;
    case BOSS_OP_TELEPORT:
    case BOSS_OP_TELEPORT_RANDOM:
        advanceScript = 0;
        switch (BOSS_ACTOR->base.subState) {
        case BOSS_TELEPORT_FADE_OUT:
            BOSS_ACTOR->base.alpha -= 0xA;
            if (BOSS_ACTOR->base.alpha < 0) {
                BOSS_ACTOR->base.alpha = 0;
                BOSS_ACTOR->base.subState++;
            }
            break;
        case BOSS_TELEPORT_MOVE:
            if (BOSS_ACTOR->base.state == BOSS_OP_TELEPORT) {
                gBehaviourWorkState->waypointIndex = script[scriptState->scriptPos++];
            } else {
                bossPickRandomWaypoint(scriptState, script);
            }
            patrolPathStep(BOSS_OP_TELEPORT, 0);
            BOSS_ACTOR->base.x = gBehaviourWorkState->targetX;
            BOSS_ACTOR->base.z = gBehaviourWorkState->targetZ;
            BOSS_ACTOR->base.subState++;
            break;
        case BOSS_TELEPORT_FADE_IN:
            BOSS_ACTOR->base.alpha += 0xA;
            if (BOSS_ACTOR->base.alpha >= 0x100) {
                BOSS_ACTOR->base.alpha = 0xFF;
                advanceScript = 1;
            }
            break;
        }
        break;
    case BOSS_OP_NOP:
        break;
    default:
        advanceScript = 0;
        break;
    }
    if (advanceScript != 0) {
        BOSS_ACTOR->base.state = script[scriptState->scriptPos++];
        BOSS_ACTOR->base.subState = 0;
    }
    return didLoop;
}



void bossClearMinigame(void) {
    mapTransitionToMenuOrPrevious();
}

extern void *gPuffSprites[];

void bossSpawnParticleRing(u16 flag, s16 x, s16 y, s16 z, s16 yaw, u8 initialState) {
    s16 i;

    sfxAllocateChannel(0x36, 1.0f);
    if (flagGet(flag, 0) != 0) {
        bossClearMinigame();
        return;
    }
    for (i = 0; i < 6; i++) {
        effectSetCallback(effectWispHomeUpdate);
        effectSetDuration(-1);
        effectSetDepth(1);
        effectSetSpeed((s32)gBehaviourTargetActor);
        effectCreateAtPosition(gPuffSprites[((randomNonNegative() >> 15) % 1000) % 3], 1.8f, gBehaviourTargetActor->x, gBehaviourTargetActor->y + (f32)gBehaviourTargetActor->eyeHeight, gBehaviourTargetActor->z);
    }
    actorSpawnNodeEntryScaled(0x48, x, y, z, yaw, initialState, (s16)flag, 0);
}



void bossStartCountdownTimer(void) {
    // Bit 15 of x selects the alternate timer style, which also starts one second short.
    hudSpawnCountdownTimer(0x8000 | 0x7D, 0xD2, 0xB4);
    hudCountdownTimerStart(gCurrentActor->parentActor);
}

extern PlayerStruct *gPlayerSlots;
extern u8 gBossRoundNumber;
extern Gfx D_1000118;

Gfx *bossDrawRoundText(Gfx *glist, Actor *actor) {
    f32 scaleMtx[4][4];
    f32 transMtx[4][4];
    Mtx *mtx;
    u8 textBuf[16];

    mtx = heapAlloc(sizeof(Mtx));
    heapFreeDeferred(mtx);
    guScaleF(scaleMtx, 0.6f, 0.6f, 1.0f);
    guTranslateF(transMtx, 100.0f, gPlayerSlots->rect[3] * 4 - 0x3C, 0.0f);
    guMtxCatF(scaleMtx, transMtx, scaleMtx);
    guMtxF2L(scaleMtx, mtx);
    gSPMatrix(glist++, mtx, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    _sprintf(textBuf, "ROUND %d", gBossRoundNumber);
    gSPDisplayList(glist++, &D_1000118);
    gDPPipeSync(glist++);
    gDPSetCombineMode(glist++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(glist++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
    glist = playerViewSetPrimaryViewport(glist);
    return textDrawStringVtx(glist, TEXT_FONT_LABEL, 0, 0, textBuf, 0);
}

static void bossRoundDummy(void) {}


void bossResetAudioChannels(void) {
    flagSet(0x51, 0, 2);
    flagSet(0x52, 0, 2);
    flagSet(0x53, 0, 2);
    flagSet(0x54, 0, 2);
}

typedef struct BossSoundState {
    s32 lastTick;
    struct GfSndState *sndHandleA;
    struct GfSndState *sndHandleB;
    u8 stepCount;
    u8 flags;
    s16 curVolume;
    s16 targetVolume;
} BossSoundState;

extern Actor *gActivePlayerActor;
extern EffectGridAsset gEffectSpriteStarBurst;
extern ALBank *gSfxBank;
extern SchedStruct gScheduler;
extern s32 gCurrentMap;

void volumeTriggerApplyActorState(void);  // ORIG: target keeps the BOSS_ACTOR state switch value in v0 right after jal volumeTriggerApplyActorState (lbu v0,0x154(a2) at 0x1268, beql v0 at 0x127c): the original TU declared the callee void (an s32 return in scope moves it to v1)


void bossRoundFrame(const u8 *script) {
    BossScriptState *scriptState;
    u8 mapOffset;
    s16 mapFlag;
    BossSoundState *sound;

    scriptState = BOSS_ACTOR->scriptState;
    mapOffset = gCurrentMap - MAP_KROOL_FIGHT_DONKEY;
    sound = BOSS_ACTOR->typeState;
    if (gPrimaryPlayerActor->y < 30.0f) {
        gPrimaryPlayerActor->x = 780.0f;
        gPrimaryPlayerActor->y = 50.0f;
        gPrimaryPlayerActor->z = 750.0f;
        effectCreateAtPosition(&gEffectSpriteStarBurst, 1.0f, gPrimaryPlayerActor->x, gPrimaryPlayerActor->y, gPrimaryPlayerActor->z);
    }
    if (!(BOSS_ACTOR->base.flags & 0x10)) {
        slotQueueSetDisplayMode(SLOT_ABILITY_ENERGY, 0, SLOT_DISPLAY_INFINITE);
        slotQueueSetDisplayMode(SLOT_AMMO, 0, SLOT_DISPLAY_INFINITE);
        BOSS_ACTOR->base.flags &= ~0x20000;
        if ((scriptState->phase == 0) || (BOSS_ACTOR->base.actorType != ACTOR_DOGADON)) {
            if (flagGet(0x5A, 2) == 0) {
                healthRefill(0);
            }
            gBossRoundNumber++;
            if (gBossRoundNumber >= 0xD) {
                sfxStopChannel(0x2B, 0);
                healthRefill(0);
                flagSet(0x55, 0, 2);
                menuTransitionToMap(0xD7, 0);
                gBossRoundNumber = 0;
                BOSS_ACTOR->base.state = BOSS_OP_HALT;
                BOSS_ACTOR->base.subState = 0;
            }
        }
        n_alSndpPlay(gSfxBank, 0x1E6, 0, 0x40, 1.0f, 0x80, &sound->sndHandleA);
        n_alSndpPlay(gSfxBank, 0x119, 0, 0x40, 1.0f, 0x80, &sound->sndHandleB);
    }
    volumeTriggerApplyActorState();
    switch (BOSS_ACTOR->base.state) {
    case BOSS_OP_DEFEATED:
        if (BOSS_ACTOR->base.subState == 0) {
            hudCountdownTimerHold(BOSS_ACTOR->base.parentActor);
        }
        break;
    case BOSS_OP_HALT:
        if (BOSS_ACTOR->base.subState == 0) {
            actorScriptStart(gCurrentActor, 0);
            BOSS_ACTOR->base.subState++;
        }
        break;
    case BOSS_OP_START_ROUND:
        scriptState->flags |= 1;
        bossStartCountdownTimer();
        if ((scriptState->phase != 0) && (BOSS_ACTOR->base.actorType == ACTOR_DOGADON)) {
            hudCountdownTimerResume(BOSS_ACTOR->base.parentActor);
        }
        BOSS_ACTOR->base.state = script[scriptState->scriptPos++];
        BOSS_ACTOR->base.subState = 0;
        break;
    default:
        if ((BOSS_ACTOR->base.parentActor != NULL) && (BOSS_ACTOR->base.parentActor->state == COUNTDOWN_EXPIRED)) {
            bossResetAudioChannels();
            BOSS_ACTOR->base.state = BOSS_OP_HALT;
            BOSS_ACTOR->base.subState = 0;
            camStartPath(gCurrentActor, sBossRoundTimeUpCamPath[mapOffset], 1);
            flagSet(0x5A, 1, 2);
        }
        break;
    }
    if (!(BOSS_ACTOR->base.flags & 0x10)) {
        if (menuIsTransitionTypeC() != 0) {
            flagSet(0x55, 0, 2);
        }
        if ((flagGet(0x5D, 2) == 0) || (flagGet(0x5C, 2) != 0)) {
            bossResetAudioChannels();
            gBossRoundNumber = 1;
            if (flagGet(0x5D, 2) == 0) {
                camStartPath(gCurrentActor, 0x19, 1);
                flagSet(0x5D, 1, 2);
            } else {
                camStartPath(gCurrentActor, sBossRoundFirstCamPath[0], 1);
            }
            flagSet(0x5C, 0, 2);
            flagSet(0x55, 1, 2);
        } else {
            mapFlag = mapOffset + 0x55;
            if (flagGet(mapFlag, 2) == 0) {
                camStartPath(gCurrentActor, sBossRoundFirstCamPath[mapOffset], 1);
                flagSet(mapFlag, 1, 2);
            } else if (flagGet(0x5A, 2) != 0) {
                if (flagGet(0x5B, 2) != 0) {
                    camStartPath(gCurrentActor, sBossRoundRetryCamPath[mapOffset], 1);
                    flagSet(0x5A, 0, 2);
                } else {
                    sfxStopChannel(0x2B, 0);
                    BOSS_ACTOR->base.state = BOSS_OP_HALT;
                    BOSS_ACTOR->base.subState = 0;
                    flagSet(0x5B, 1, 2);
                    menuTransitionToMap(0xD7, 1);
                    gBossRoundNumber -= 1;
                }
            } else {
                camStartPath(gCurrentActor, sBossRoundRepeatCamPath[mapOffset], 1);
            }
        }
    }
    if ((gActivePlayerActor->state == PLAYER_STATE_PLAY_INSTRUMENT) || (sfxGetChannelVolume(0xF) > 0.1)) {
        sound->curVolume = 0x1D4C;
        if (sound->targetVolume - 0x3E8 < 0x1D4C) {
            sound->targetVolume = 0x1D4C;
        } else {
            sound->targetVolume -= 0x3E8;
        }
    } else {
        if (sound->curVolume - 0x64 < 0x1F40) {
            sound->curVolume = 0x1F40;
        } else {
            sound->curVolume -= 0x64;
        }
        if (sound->curVolume < sound->targetVolume + 0x3E8) {
            sound->targetVolume = sound->curVolume;
        } else {
            sound->targetVolume += 0x3E8;
        }
    }
    n_alSndpPostEvent(sound->sndHandleA, SNDP_EVT_VOL, sound->targetVolume);
    n_alSndpPostEvent(sound->sndHandleB, SNDP_EVT_VOL, sound->targetVolume);
    if (sound->flags & 0x17) {
        s16 snd = 0x1E8;
        if ((gScheduler.tickCount - sound->lastTick) >= 6U) {
            sound->lastTick = gScheduler.tickCount;
            sound->stepCount = 0;
            if (sound->flags & 0x10) {
                snd = 0x42B;
            } else if (sound->flags & 4) {
                snd = 0x1EA;
            } else if (sound->flags & 2) {
                snd = 0x1E7;
            }
            sfxPlayOnFreeSlot(snd, 0x58EF, 64.0f, 1.0f, 0x14, 0x80);
        }
        if (sound->curVolume + 0x4650 >= 0x8000) {
            sound->curVolume = 0x7FFF;
        } else {
            sound->curVolume += 0x4650;
        }
        sound->flags &= ~0x1F;
    }
    if (sound->flags & 8) {
        if ((gScheduler.tickCount - sound->lastTick) >= 6U) {
            if (sound->stepCount == 0) {
                sound->lastTick = gScheduler.tickCount;
            }
            sound->stepCount++;
            switch (sound->stepCount) { // NUMERIC: beat counter: sound->stepCount++ once per 6 scheduler ticks while sound flag 8 is set, sfx 0x1E9 on beats 1/16/29/41/52/62, cleared on beat 62
            case 0x3E:
                sound->stepCount = 0;
                sound->flags &= ~8;
            case 1:
            case 0x10:
            case 0x1D:
            case 0x29:
            case 0x34:
                sfxPlayOnFreeSlot(0x1E9, 0x58EF, 64.0f, 1.0f, 0, 0x80);
                break;
            }
        }
        if (sound->curVolume + 0x4650 >= 0x8000) {
            sound->curVolume = 0x7FFF;
        } else {
            sound->curVolume += 0x4650;
        }
    }
    if ((scriptState->flags & 1) && (hudCanRender() != 0)) {
        renderCallbacksRegister(bossDrawRoundText, gCurrentActor, 3);
    }
}


void bossSetCannonsVisible(u8 enable) {
    if (enable) {
        actorSetNodeFlag(gCurrentActor, 2);
        actorSetNodeFlag(gCurrentActor, 3);
    } else {
        actorClearNodeFlag(gCurrentActor, 2);
        actorClearNodeFlag(gCurrentActor, 3);
    }
}

void bossUpdateStageState(s16 *outStage) {
    s16 i = 0;
    while (sBossStageTable[i].map != 0 && gCurrentMap != sBossStageTable[i].map) {
        i++;
    }
    if (sBossStageTable[i].map != 0 && sBossStageTable[i].stage == *outStage) {
        if (flagGet(sBossStageTable[i].flag, 2) != 0) {
            *outStage = sBossStageTable[i].nextStage;
        }
    }
}

void bossPlayStageMusic(void) {
    s16 i = 0;
    while (sBossStageTable[i].map != 0 && gCurrentMap != sBossStageTable[i].map) {
        i++;
    }
    if (sBossStageTable[i].map != 0) {
        flagSet(sBossStageTable[i].flag, 1, 2);
    }
}
