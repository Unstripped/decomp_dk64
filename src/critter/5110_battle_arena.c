#include "common.h"
#include "proto/critter/5110_battle_arena.h"
#include "proto/global/1025E0_gfx_resource.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/A7710_countdown_timer.h"
#include "proto/global/FCCD0_slot_queue.h"

enum ArenaChallengeState {
    ARENA_CHALLENGE_WAIT_CAMERA = 0,
    ARENA_CHALLENGE_WAIT_INTRO = 1,
    ARENA_CHALLENGE_RUNNING = 2,
    ARENA_CHALLENGE_CLEARED = 3,
    ARENA_CHALLENGE_SHOW_RESULT = 254,
    ARENA_CHALLENGE_TIME_OUT = 255
};

typedef struct CritterBattleArenaState {
    s16 timer;
    u8 textGfxHandle;
    u8 pad3;
    s16 timeLimit;
} CritterBattleArenaState;

// This TU's .data (0x80029FA0-0x80029FB0). Global code (80150, 936B0, F9450) also decrements critterArenaTargetsLeft.
s8 critterArenaTargetsLeft = 0;
u16 critterArenaSavedAmmo = 0;
s8 critterArenaWon = 0;

s32 critterBitwiseNot(s32 val) {
    return ~val;
}

extern u8 gGameMode;
extern OSMesgQueue gPiDmaMesgQueue;
extern s32 gCurrentMap;
extern OSIoMesg gPiDmaIoMesg;
extern Actor *gCurrentActor;

void critterBattleArenaUpdate(void) {
    u16 *throwAmmo = &gPlayerInventoryTable[0].throwAmmo;
    u16 ammo;
    CritterBattleArenaState *challengeState;
    s32 *alignedBuf;
    void (*dcacheFunc)(void *, s32);
    s32 pad2;
    s32 mapChallengeIdx;
    s32 rewardFlag;
    s32 dmaBuffer[6];
    s32 pad3;
    s32 dmaRomOffset;
    s32 pad4[4];
    s32 returnMap;
    s32 returnExit;

    challengeState = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        critterArenaWon = 0;
        camStartPath(0, 0, 1);
        ammo = *throwAmmo;
        critterArenaSavedAmmo = ammo;
        *throwAmmo = 0;
        slotQueueSetShownValue(SLOT_THROW_AMMO, 0, 0);
        switch (gCurrentMap) {
        case MAP_DIVE_CHALLENGE:
            challengeState->timeLimit = 0x3C;
            critterArenaTargetsLeft = 1;
            break;
        case MAP_VINE_CHALLENGE:
            challengeState->timeLimit = 0x3C;
            critterArenaTargetsLeft = 1;
            break;
        case MAP_ORANGE_CHALLENGE:
            challengeState->timeLimit = 0x3C;
            critterArenaTargetsLeft = 5;
            break;
        case MAP_BARREL_CHALLENGE:
            challengeState->timeLimit = 0x3C;
            critterArenaTargetsLeft = 5;
            break;
        }
        gCurrentActor->state = ARENA_CHALLENGE_WAIT_CAMERA;
    }

    switch (gCurrentActor->state) {
    case ARENA_CHALLENGE_WAIT_CAMERA:
        if ((gGameMode == GAME_MODE_CAM_PATH) && (camIsPathPaused() != 0)) {
            switch (gCurrentMap) {
            case MAP_DIVE_CHALLENGE:
                mapChallengeIdx = 0;
                break;
            case MAP_VINE_CHALLENGE:
                mapChallengeIdx = 1;
                break;
            case MAP_ORANGE_CHALLENGE:
                mapChallengeIdx = 2;
                break;
            case MAP_BARREL_CHALLENGE:
                mapChallengeIdx = 3;
                break;
            }
            resQueueAttachActor(gCurrentActor, 0x19, mapChallengeIdx);
            gCurrentActor->state = ARENA_CHALLENGE_WAIT_INTRO;
            hudSpawnCountdownTimer(0xDC, 0x2A, challengeState->timeLimit);
        }
        break;
    case ARENA_CHALLENGE_WAIT_INTRO:
        if (!(gCurrentActor->flags & 0x02000000)) {
            camResumePath();
            gCurrentActor->state = ARENA_CHALLENGE_RUNNING;
            hudCountdownTimerStart(gCurrentActor->parentActor);
            sfxAllocateChannel(8, 1.0f);
        }
        break;
    case ARENA_CHALLENGE_RUNNING:
        alignedBuf = dmaBuffer;
        while ((s32)alignedBuf & 7) {
            alignedBuf++;
        }
        dcacheFunc = (void (*)(void *, s32))critterBitwiseNot(~(s32)osWritebackDCache);
        if (critterArenaTargetsLeft <= 0) {
            gCurrentActor->state = ARENA_CHALLENGE_CLEARED;
        }
        dcacheFunc(alignedBuf, 0x10);
        dmaRomOffset = critterBitwiseNot(-0xDC1);
        ((void (*)(void *, s32, s32, s32, void *, s32, void *))critterBitwiseNot(~(s32)osPiStartDma))(&gPiDmaIoMesg, 0, 0, dmaRomOffset, alignedBuf, 0x10, &gPiDmaMesgQueue);
        if (gCurrentActor->parentActor->state == COUNTDOWN_EXPIRED) {
            gCurrentActor->state = ARENA_CHALLENGE_TIME_OUT;
        }
        ((void (*)(void *, s32, s32))critterBitwiseNot(~(s32)osRecvMesg))(&gPiDmaMesgQueue, 0, 1);
        ((void (*)(void *, s32))critterBitwiseNot(~(s32)osInvalDCache))(alignedBuf, 0x10);
        alignedBuf[0] += alignedBuf[1];
        if (alignedBuf[0] != 0x0A78F00E) {
            rewardFlag = (gCurrentMap == MAP_VINE_CHALLENGE) ? 0x184 : 0x183;
            flagSet(rewardFlag, 0, 0);
        }
        break;
    case ARENA_CHALLENGE_CLEARED:
        gCurrentActor->parentActor->state = COUNTDOWN_HOLD;
        challengeState->textGfxHandle = gfxResourceCreate(TEXT_FONT_LABEL, "WELL DONE!", TEXT_ANIM_WAVE, 160.0f, 100.0f, 0.0f);
        sfxPlayOnFreeSlot(0x143, 0x7FFF, 63.0f, 1.0f, 0, 0);
        challengeState->timer = 0x78;
        gCurrentActor->state = ARENA_CHALLENGE_SHOW_RESULT;
        critterArenaWon = 1;
        break;
    case ARENA_CHALLENGE_SHOW_RESULT:
        if (challengeState->timer > 0) {
            challengeState->timer--;
            if (challengeState->timer == 0) {
                if (critterArenaWon != 0) {
                    if (gCurrentMap == MAP_ORANGE_CHALLENGE) {
                        critterArenaSavedAmmo = 0x14;
                    }
                    switch (gCurrentMap) {
                    case MAP_DIVE_CHALLENGE:
                        rewardFlag = 0x182;
                        break;
                    case MAP_VINE_CHALLENGE:
                        rewardFlag = 0x183;
                        break;
                    case MAP_ORANGE_CHALLENGE:
                        rewardFlag = 0x184;
                        break;
                    case MAP_BARREL_CHALLENGE:
                        rewardFlag = 0x185;
                        break;
                    }
                    flagSet(rewardFlag, 1, 0);
                }
                ammo = critterArenaSavedAmmo;
                *throwAmmo = ammo;
                slotQueueSetShownValue(SLOT_THROW_AMMO, 0, ammo);
                mapFindPreviousSavedMap(&returnMap, &returnExit);
                mapTransitionExitCurrent(returnMap, 0);
            }
        }
        break;
    case ARENA_CHALLENGE_TIME_OUT:
        critterArenaWon = 0;
        challengeState->textGfxHandle = gfxResourceCreate(TEXT_FONT_LABEL, "TIME OUT!", TEXT_ANIM_WAVE, 160.0f, 100.0f, 0.0f);
        challengeState->timer = 0x78;
        gCurrentActor->state = ARENA_CHALLENGE_SHOW_RESULT;
        break;
    }
    renderCallbacksRegister(&critterRenderCenterImage, gCurrentActor, 3);
}

extern Gfx D_1000118;
extern Mtx D_2000180;

Gfx *critterRenderCenterImage(Gfx *glistp, Actor *actor) {
    CritterBattleArenaState *challengeState = actor->customState;

    gSPDisplayList(glistp++, &D_1000118);
    gDPPipeSync(glistp++);
    gDPSetPrimColor(glistp++, 0, 0, 200, 200, 200, 255);
    gDPSetCombineMode(glistp++, G_CC_MODULATEIDECALA_PRIM, G_CC_MODULATEIDECALA_PRIM);
    gDPSetRenderMode(glistp++, G_RM_OPA_SURF, G_RM_TEX_EDGE2);
    gSPMatrix(glistp++, &D_2000180, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    if (actor->state == ARENA_CHALLENGE_SHOW_RESULT) {
        glistp = textDrawAnimated(glistp, challengeState->textGfxHandle, TEXT_ANIM_WAVE, 160.0f, 100.0f, 0.0f, 1.5f);
    }
    return glistp;
}

