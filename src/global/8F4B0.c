#include "common.h"
#include "actor.h"
#include "sched.h"
#include "proto/global/109660_background.h"
#include "proto/global/10E1D0_screen_transition.h"
#include "proto/global/114270_sprite_particles.h"
#include "proto/global/117190_menu_transition.h"
#include "proto/global/126260_command_queue.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/1332B0_volume_trigger.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/166A0_random.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2F550_map_render.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/55B20_map_chunk.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/68EA0_model_emitter.h"
#include "proto/global/699B0_particle_path.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/8D3E0_actor_list.h"
#include "proto/global/8F4B0.h"
#include "proto/global/CC800_player_setup.h"
#include "proto/global/F56F0_player_weapon.h"


void actorSpawnInitialSet(void) {
    actorSpawn(0xA, 0);
    actorSpawn(0xB, 0);
    actorSpawn(0xC, 0);
    actorSpawn(0xD, 0);
    actorSpawn(0xE, 0);
    actorSpawn(0xF, 0);
}

void actorVolumeTriggersUpdate(void) {
    volumeTriggerUpdateAll();
}

void actorSpawnNodesUpdate(void) {
    spawnNodesProcessVolumeTriggers();
    spawnNodesUpdate();
}
typedef struct {
    /* 0x00 */ u8 innerAngle;
    /* 0x01 */ u8 outerAngle;
    /* 0x02 */ s16 posX;
    /* 0x04 */ s16 posY;
    /* 0x06 */ s16 posZ;
    /* 0x08 */ s16 targetX;
    /* 0x0A */ s16 targetY;
    /* 0x0C */ s16 targetZ;
} LightPosEntry;

// This TU's .data (0x80750190-0x807501DB + 5-byte TU pad), in address order; gWeatherThunderMuted is also read
// by 7130 and boss 0.c.
u8 gWeatherThunderMuted = 0;
LightPosEntry gCutsceneSpotLights[3] = {
    { 9, 11, 108, 69, 108, 109, 0, 154 },
    { 19, 21, 109, 108, 156, 108, 0, 156 },
    { 18, 36, 108, 100, 114, 108, 0, 114 },
};
u8 gLightFlickerColors[9][3] = {
    { 0xFF, 0x4F, 0x00 },
    { 0xFF, 0xF6, 0x00 },
    { 0x4A, 0xFF, 0x00 },
    { 0x22, 0x93, 0x00 },
    { 0x00, 0xD3, 0xFF },
    { 0x00, 0x5C, 0xFF },
    { 0xFF, 0x5D, 0xCC },
    { 0x81, 0x00, 0xFF },
    { 0xFF, 0x00, 0x00 },
};

extern Actor *gCurrentActor;
u8 gWeatherLightningRequest;
u8 gCutsceneLightIndex;
enum LightFlickerMode {
    LIGHT_FLICKER_OFF = 0,
    LIGHT_FLICKER_SLOW = 1,
    LIGHT_FLICKER_FAST = 2
};

u8 gCutsceneLightFlickerMode;


void lightUpdateFromActorLighting(u8 *outR, u8 *outG, u8 *outB) {
    f32 pad;
    f32 targetX;
    f32 targetY;
    f32 targetZ;
    u8 idx;

    if (gCurrentActor->flags & 4) {
        switch (gCutsceneLightFlickerMode) {
        case LIGHT_FLICKER_OFF:
            *outR = 0xFF;
            *outG = 0xFF;
            *outB = 0xFF;
            break;
        case LIGHT_FLICKER_SLOW:
            if (!(gFrameCounter & 0xF)) {
                goto set_color;
            }
            break;
        case LIGHT_FLICKER_FAST:
            if (!(gFrameCounter & 3)) {
set_color:
                idx = mathCosF(gFrameCounter * 200) * 4.0f + 4.0f;
                *outR = gLightFlickerColors[idx][0];
                *outG = gLightFlickerColors[idx][1];
                *outB = gLightFlickerColors[idx][2];
            }
            break;
        }

        if ((gCutsceneLightIndex & 0x80) && (gCutsceneLightIndex & 0x7F)) {
            gCutsceneLightIndex &= 0x7F;
            targetX = gCutsceneSpotLights[gCutsceneLightIndex - 1].targetX;
            targetY = gCutsceneSpotLights[gCutsceneLightIndex - 1].targetY;
            targetZ = gCutsceneSpotLights[gCutsceneLightIndex - 1].targetZ;
            if (gCutsceneLightFlickerMode != LIGHT_FLICKER_OFF) {
                targetX += 80.0f * mathSinF(gFrameCounter * 400);
                targetZ += 80.0f * mathCosF(gFrameCounter * 200);
            }
            lightSetFovAngles(gCutsceneSpotLights[gCutsceneLightIndex - 1].innerAngle, gCutsceneSpotLights[gCutsceneLightIndex - 1].outerAngle);
            lightAdd(gCutsceneSpotLights[gCutsceneLightIndex - 1].posX, gCutsceneSpotLights[gCutsceneLightIndex - 1].posY, gCutsceneSpotLights[gCutsceneLightIndex - 1].posZ, targetX, targetY, targetZ, 0.0f, LIGHT_SPOT, *outR, *outG, *outB);
        }
    }
}

extern s8 gSkipCutscenes;
extern u16 gWorldLobbyMaps[];
extern s32 gCurrentMap;

s32 cutsceneTriggerCheck(s16 cutsceneId) {
    s16 entryCutscene;
    s32 found;
    s32 i;
    s16 flagId;
    s32 spawnType;
    s32 extraParam;

    entryCutscene = -1;
    i = 0;
    found = 0;
    while (!found && i < 8) {
        if (gCurrentMap == gWorldLobbyMaps[i]) {
            found = 1;
        } else {
            i++;
        }
    }

    if (found) {
        flagId = i + 0x1C5;
        if (flagGet(flagId, 0) == 0) {
            extraParam = 0;
            switch (cutsceneId) {
            case MAP_JUNGLE_JAPES:
                spawnType = MAP_LEVEL_INTROS;
                entryCutscene = 0xF;
                break;
            case MAP_ANGRY_AZTEC:
                spawnType = MAP_LEVEL_INTROS;
                entryCutscene = 0x10;
                break;
            case MAP_FRANTIC_FACTORY:
                spawnType = MAP_LEVEL_INTROS;
                entryCutscene = 0x11;
                break;
            case MAP_GLOOMY_GALLEON:
                spawnType = MAP_LEVEL_INTROS;
                entryCutscene = 0x12;
                break;
            case MAP_FUNGI_FOREST:
                spawnType = MAP_LEVEL_INTROS;
                entryCutscene = 0x13;
                break;
            case MAP_CRYSTAL_CAVES:
                spawnType = MAP_LEVEL_INTROS;
                entryCutscene = 0x14;
                break;
            case MAP_CREEPY_CASTLE:
                spawnType = MAP_LEVEL_INTROS;
                entryCutscene = 0x15;
                extraParam = 0x15;
                break;
            case MAP_HIDEOUT_HELM:
                spawnType = MAP_LEVEL_INTROS;
                entryCutscene = 0x16;
                break;
            }
            if (entryCutscene != -1) {
                flagSet(flagId, 1, 0);
                if (gSkipCutscenes != 0) {
                    mapRequestTransition(cutsceneId, extraParam);
                    return 1;
                }
                menuTransitionToMap(spawnType, entryCutscene);
                return 1;
            }
        }
    }
    return 0;
}

enum WeatherMode {
    WEATHER_NONE = 0,
    WEATHER_SNOW = 1,
    WEATHER_RAIN = 2,
    WEATHER_STORM = 3,
    WEATHER_BANANAS = 4,
    WEATHER_FLUFF = 5,
    WEATHER_FADE_OUT = 255
};

// customState of actor type 0xC: gActorUpdateFuncs[12] (7BBD0) is actorCutsceneDispatchEvents, which runs it as
// gCurrentActor; weatherSetMode and the light-level and stop helpers after it reach it through
// actorFindActiveByType(0xC). Holds the weather of the map (mode, density, wind) and its light colour fade.
typedef struct {
    /* 0x00 */ u8 weatherMode; // 0 none, 1 snow, 2 rain, 3 storm, 4 bananas, 5-7 drift particles, 0xFF fade out
    /* 0x01 */ u8 pad1[3];
    /* 0x04 */ f32 density;
    /* 0x08 */ s16 windAngle;
    /* 0x0A */ s16 padA;
    /* 0x0C */ f32 colorR; // light colour the fade ends on
    /* 0x10 */ f32 colorG;
    /* 0x14 */ f32 colorB;
    /* 0x18 */ u8 flashTimer; // lightning flash frames left
    /* 0x19 */ u8 pad19;
    /* 0x1A */ s16 mapChunk; // chunk whose light the fade sets and the weather spawns in, -1 every chunk
    /* 0x1C */ s16 fadeDuration;
    /* 0x1E */ s16 fadeTimer;
    /* 0x20 */ u8 unk20;
    /* 0x21 */ u8 sfxCooldown;
} WeatherActorState;

extern Actor *gCurrentActor;
extern s16 gVolumeTriggerFiredZ;
extern s16 gVolumeTriggerFiredX;
extern Actor *gPrimaryPlayerActor;
extern PlayerState *gActivePlayerState;
extern PlayerStruct *gPlayerSlots;
extern u16 gWorldBossMaps[];
extern u8 gCurrentWorldId;
extern s32 gHubReturnExit;
extern Actor *gActivePlayerActor;
extern u16 gVolumeTriggerPressedButtons;

void actorCutsceneDispatchEvents(void) {
    WeatherActorState *state;
    s32 i;
    f32 lerpT;
    s16 *eventData;
    u8 sfxVolume;
    s32 pathFlag;
    s16 mode;
    u8 hubWorld;

    state = gCurrentActor->customState;
    if (!(gCurrentActor->flags & 0x10)) {
        state->weatherMode = WEATHER_NONE;
        state->mapChunk = -1;
        state->sfxCooldown = 0;
        lightGetColor(&state->colorR, &state->colorG, &state->colorB, 0);
    }

    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        eventData = gActorGlobalState.volumeTriggerQueueId[i];
        switch (gActorGlobalState.volumeTriggerQueueOp[i]) {
        case CS_EVENT_WEATHER_RESET:
            state->fadeTimer = 0;
            state->weatherMode = WEATHER_FADE_OUT;
            break;
        case CS_EVENT_LIGHT_OVERRIDE_COLOR:
            lightSetOverrideColor(eventData[0] / 255.0, eventData[1] / 255.0, eventData[2] / 255.0);
            break;
        case CS_EVENT_LIGHT_SET_FADE_TARGET:
            state->colorR = eventData[0] / 255.0;
            state->colorG = eventData[1] / 255.0;
            state->colorB = eventData[2] / 255.0;
            state->mapChunk = eventData[3];
            break;
        case CS_EVENT_LIGHT_FADE_START:
            state->fadeDuration = eventData[3];
            state->fadeTimer = state->fadeDuration;
            break;
        case CS_EVENT_WEATHER_START:
            if ((gCurrentMap != MAP_FUNGI_FOREST) || !(gActivePlayerState->stateFlags & 0x200000)) {
                state->weatherMode = eventData[0];
                state->mapChunk = eventData[1];
                state->density = (f32)eventData[2] / 100.0;
                state->windAngle = eventData[3];
            }
            break;
        case CS_EVENT_WEATHER_STOP:
            if ((gCurrentMap != MAP_FUNGI_FOREST) || !(gActivePlayerState->stateFlags & 0x200000)) {
                state->weatherMode = WEATHER_FADE_OUT;
            }
            break;
        case CS_EVENT_MAP_TRANSITION:
            if (!(gGlobalPauseFlags & 0x400)) {
                if (eventData[2] != 0) {
                    transitionSetState(2);
                    screenSetTransitionFadeType(SCREEN_FADE_BLACK);
                }
                if (eventData[0] == MAP_HIDEOUT_HELM) {
                    if (cutsceneTriggerCheck(eventData[0]) == 0) {
                        mapRequestTransition(eventData[0], eventData[1]);
                    }
                } else {
                    mapRequestTransition(eventData[0], eventData[1]);
                }
                playerWaypointPathStartLineFromActor(gPrimaryPlayerActor, gVolumeTriggerFiredX, gVolumeTriggerFiredZ, 0x46);
            }
            break;
        case CS_EVENT_MAP_TRANSITION_FAST:
            if (!(gGlobalPauseFlags & 0x400)) {
                mapRequestTransitionFast(eventData[0], eventData[1]);
            }
            break;
        case CS_EVENT_SAVE_AND_TRANSITION:
            if (!(gGlobalPauseFlags & 0x400)) {
                mode = eventData[2];
                if (mode != 0) {
                    if (mode == 1) {
                        transitionSetState(2);
                    }
                    screenSetTransitionFadeType(SCREEN_FADE_BLACK);
                }
                mapSaveSlotAndTransition(eventData[0], eventData[1], 0, 0);
                playerWaypointPathStartLineFromActor(gPrimaryPlayerActor, gVolumeTriggerFiredX, gVolumeTriggerFiredZ, 0x46);
            }
            break;
        case CS_EVENT_EXIT_CURRENT_MAP:
            if (!(gGlobalPauseFlags & 0x400)) {
                mapTransitionExitCurrent(eventData[0], eventData[1]);
                playerWaypointPathStartLineFromActor(gPrimaryPlayerActor, gVolumeTriggerFiredX, gVolumeTriggerFiredZ, 0x46);
            }
            break;
        case CS_EVENT_PLAYER_RESPAWN:
            gActivePlayerState->respawnTimer = 1;
            playerRespawnResetPhysics(eventData[0]);
            break;
        case CS_EVENT_SAVE_AND_TRANSITION_EXTRA:
            if (!(gGlobalPauseFlags & 0x400)) {
                mapSaveSlotAndTransition(eventData[0], eventData[1], eventData[2], 2);
                playerWaypointPathStartLineFromActor(gPrimaryPlayerActor, gVolumeTriggerFiredX, gVolumeTriggerFiredZ, 0x46);
            }
            break;
        case CS_EVENT_RETURN_PREVIOUS_MAP:
            if (!(gGlobalPauseFlags & 0x400)) {
                mapTransitionToPreviousOrExit();
                playerWaypointPathStartLineFromActor(gPrimaryPlayerActor, gVolumeTriggerFiredX, gVolumeTriggerFiredZ, 0x46);
            }
            break;
        case CS_EVENT_MENU_OR_PREVIOUS_MAP:
            mapTransitionToMenuOrPrevious();
            break;
        case CS_EVENT_SET_TRANSITION_COUNTER:
            mapSetTransitionExtraCounter(eventData[0]);
            break;
        case CS_EVENT_REVERT_TRANSFORM:
            ((PlayerState *)gPlayerSlots->actor->customState)->stateFlags |= 0x40000800;
            break;
        case CS_EVENT_BOSS_MAP_TRANSITION:
            hubWorld = mapGetHubWorldIndex(gCurrentWorldId, 0);
            mapRequestTransition(gWorldBossMaps[hubWorld], gHubReturnExit);
            playerWaypointPathStartLineFromActor(gPrimaryPlayerActor, gVolumeTriggerFiredX, gVolumeTriggerFiredZ, 0x46);
            break;
        case CS_EVENT_PLAYER_WAYPOINT_PATH:
            if (eventData[1] != 0) {
                pathFlag = 0;
            } else {
                pathFlag = 0x8000;
            }
            playerWaypointPathStartPacked(gPrimaryPlayerActor, 0, eventData[0] + pathFlag, 0);
            break;
        case CS_EVENT_PLAY_SFX_IF_FAST:
            if (gPrimaryPlayerActor->speedXZ > 250.0f) {
                sfxPlayFromActorWithAltitudeCheck(gPrimaryPlayerActor, eventData[0], 0xFF, 0x7F, 0x1E);
            }
            break;
        case CS_EVENT_PLAY_SFX_CHANNEL:
            sfxAllocateChannel(eventData[0], 1.0f);
            break;
        case CS_EVENT_STOP_SFX_CHANNEL:
            sfxStopChannel(eventData[0], 0);
            break;
        case CS_EVENT_SET_PLAYER_GRAVITY:
            gActivePlayerActor->accelY = eventData[0] / 10.0;
            break;
        case CS_EVENT_SLIDE_SURFACE_SET:
            gActivePlayerActor->contactFlags |= 0x200;
            break;
        case CS_EVENT_SLIDE_SURFACE_CLEAR:
            gActivePlayerActor->contactFlags &= 0xFDFF;
            break;
        case CS_EVENT_CUTSCENE_LIGHT:
            gCutsceneLightIndex = eventData[0];
            gCutsceneLightFlickerMode = eventData[1];
            if (gCutsceneLightFlickerMode != LIGHT_FLICKER_OFF) {
                commandSetColor(0x35, 0x18, 0x28);
                commandSetParameters(0x320, 0x82, 0, 0x64, 0x64, 0x64);
            }
            break;
        case CS_EVENT_WORLD_HUB_TRANSITION:
            hubWorld = mapGetHubWorldIndex(gCurrentWorldId, 0);
            mapTransitionToWorldHub(hubWorld);
            break;
        case CS_EVENT_CAPTURE_PRESSED_BUTTONS:
            gVolumeTriggerPressedButtons = gPadPressedButtons[0];
            break;
        case CS_EVENT_REVERT_ABILITY:
            ((PlayerState *)gPlayerSlots->actor->customState)->stateFlags |= 0x80000000;
            break;
        case CS_EVENT_REQUEST_CHUNK_STREAMING:
            mapChunkRequestStreaming(eventData[1]);
            break;
        }
    }

    if (state->fadeTimer != 0) {
        state->fadeTimer--;
        lerpT = (f32)state->fadeTimer / (f32)state->fadeDuration;
        lightLerpColors(state->colorR, state->colorG, state->colorB, lerpT, state->mapChunk);
        if (state->fadeTimer == 0) {
            lightSetTargetColor(state->colorR, state->colorG, state->colorB, state->mapChunk);
        }
    }

    switch (state->weatherMode) {
    case 0x6:
        weatherSpawnDriftParticles(state->density, state->windAngle, state->mapChunk, 4);
        break;
    case 0x7:
        weatherSpawnDriftParticles(state->density, state->windAngle, state->mapChunk, 5);
        break;
    case WEATHER_FLUFF:
        weatherSpawnDriftParticles(state->density, state->windAngle, state->mapChunk, EFFECT_SPRITE_POOL_FLUFF);
        break;
    case WEATHER_SNOW:
        weatherSpawnSnow(state->density, state->windAngle, state->mapChunk);
        break;
    case WEATHER_BANANAS:
        weatherSpawnBananas(state->density, state->windAngle, 1.0f, state->mapChunk, 4.0f);
        break;
    case WEATHER_STORM:
        if (((randomNonNegative() >> 15) % 50) == 15) {
            gWeatherLightningRequest = 1;
        }
        /* fallthrough */
    case WEATHER_RAIN:
        if (state->sfxCooldown != 0) {
            state->sfxCooldown--;
        }
        if (gWeatherLightningRequest != 0) {
            state->flashTimer = 0x28;
            gWeatherLightningRequest = 0;
        }
        if (state->flashTimer != 0) {
            if ((state->flashTimer == 0x28) || (((randomNonNegative() >> 15) % 10) == 5)) {
                lightSetColor(1.0f, 1.0f, 1.0f, state->mapChunk);
                if ((gWeatherThunderMuted == 0) && (state->sfxCooldown == 0)) {
                    sfxVolume = 0x46;
                    if (gCurrentMap == MAP_CREEPY_CASTLE) {
                        sfxVolume = 0x2D;
                    }
                    sfxPlayWithRandomPan(0x9C, sfxVolume, 0x7F, 0x1E, (randomNonNegative() >> 15) % 3);
                    if (gCurrentMap == MAP_GLOOMY_GALLEON_BOSS) {
                        state->sfxCooldown = 0x50;
                    } else {
                        state->sfxCooldown = 0x32;
                    }
                }
                state->fadeTimer = (state->fadeTimer >= 5) ? state->fadeTimer : 4;
                state->fadeDuration = state->fadeTimer;
            }
            state->flashTimer--;
        }
        weatherSpawnRain(state->density, state->windAngle, 1.0f, state->mapChunk, 1.0f);
        break;
    case WEATHER_FADE_OUT:
        if (effectSpritePoolFadeOut() != 0) {
            state->weatherMode = WEATHER_NONE;
        }
        break;
    }

    modelEmittersUpdate();
    particleSpawnPathTrail();
    gCutsceneLightIndex |= 0x80;
}


void weatherTriggerLightningFlash(void) {
    gWeatherLightningRequest = 1;
}

void cutsceneLightReset(void) {
    gCutsceneLightIndex = 0;
    gCutsceneLightFlickerMode = LIGHT_FLICKER_OFF;
}

void weatherSetMode(s16 mode, s16 densityPct, s16 windAngle) {
    Actor *actor;
    WeatherActorState *actorState;

    actorFindActiveByType(0xC, &actor);
    actorState = actor->customState;
    actorState->weatherMode = mode;
    actorState->density = (f32)densityPct / 100.0;
    actorState->windAngle = windAngle;
}

void weatherSetLightLevel(f32 intensity) {
    Actor *actor;
    WeatherActorState *actorState;

    actorFindActiveByType(0xC, &actor);
    actorState = actor->customState;
    actorState->colorR = intensity;
    actorState->colorG = intensity;
    actorState->colorB = intensity;
    if (actorState->flashTimer == 0) {
        actorState->fadeDuration = 1;
        actorState->fadeTimer = actorState->fadeDuration;
    }
}

void weatherStop(void) {
    Actor *actor;
    WeatherActorState *actorState;

    actorFindActiveByType(0xC, &actor);
    actorState = actor->customState;
    actorState->weatherMode = WEATHER_FADE_OUT;
}


void volumeHookModelStateUpdate(void) {
    s32 i;
    s16 *ptr;

    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        ptr = gActorGlobalState.volumeTriggerQueueId[i];
        if (gActorGlobalState.volumeTriggerQueueOp[i] == 1) {
            csModelStateSetFirstByte(ptr[0], ptr[1]);
        }
    }
    mapUpdateModelNodes();
}

void volumeHookActorEventUpdate(void) {
    s32 i;
    s16 *ptr;

    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        ptr = gActorGlobalState.volumeTriggerQueueId[i];
        if (gActorGlobalState.volumeTriggerQueueOp[i] == 1) {
            actorListDispatchEvent(ptr[1], ptr);
        }
    }
}



void volumeHookCameraLightUpdate(void) {
    s32 pad;
    CamState *camState;
    PlayerState *playerState;
    s32 hasEvent3;
    s16 i;
    s16 *ptr;
    s32 flags;

    playerState = gActivePlayerActor->customState;
    hasEvent3 = 0;
    camState = playerState->camActor->customState;
    for (i = 0; i < gActorGlobalState.volumeTriggerQueueCount; i++) {
        ptr = gActorGlobalState.volumeTriggerQueueId[i];
        switch ((u32)gActorGlobalState.volumeTriggerQueueOp[i]) {
        case VOLUME_HOOK_CAM_PATH:
            flags = (ptr[1] != 0) ? 4 : 0;
            camStartPath(0, ptr[0], flags | 1);
            break;
        case VOLUME_HOOK_LIGHT_EASE:
            lightEasePlayerTarget(ptr[0], ptr[1], ptr[2], ptr[3]);
            break;
        case 3:
            hasEvent3 = 1;
            if (!(playerState->stateFlags & 0x04000000)) {
                playerState->stateFlags |= 0x04000000;
            }
            break;
        }
    }
    if (hasEvent3 == 0) {
        playerState->stateFlags &= ~0x04000000;
    }
    if (camState->flags & 1) {
        lightAdd(gPlayerSlots->camX, gPlayerSlots->camY, gPlayerSlots->camZ, gPlayerSlots->focusX, gPlayerSlots->focusY, gPlayerSlots->focusZ, 0.0f, LIGHT_SPOT, 0xFF, 0xFF, 0xFF);
    }
}


extern u8 gGameMode;

void playerCameraUpdateFromTarget(void) {
    static s16 swayPhase;
    CamState *camState;
    s16 angleA;
    s16 angleB;
    s16 angleDiff;
    f32 angleRad;
    f32 pitchRad;
    f32 stepFactor;
    f32 scaleFactor;
    s16 maxDiff;
    PlayerStruct *player;
    f32 dx;
    f32 dz;
    f32 clampedPitch;
    f32 curAngle;
    s32 stateVal;
    s16 angleDiffRaw;
    s32 minLimit;
    s32 clampedDiff;
    camState = gCurrentActor->customState;
    angleDiff = 0;
    maxDiff = 0x1E;
    stepFactor = 0.08f;
    scaleFactor = 8.0f;
    player = &gPlayerSlots[camState->playerIndex];
    player->skyRoll = gCurrentActor->lastRoll;
    gCurrentActor->lastRoll = gCurrentActor->pitch;
    player->camYInt = player->camY;
    angleRad = mathAngleBetweenPointsRad(player->camZ, player->camX, player->focusZ, player->focusX);
    dz = player->focusZ - player->camZ;
    dx = player->focusX - player->camX;
    pitchRad = mathAngleBetweenPointsRad(0.0f, player->camY, sqrtf((dz * dz) + (dx * dx)), player->focusY) + 3.1415927f;
    clampedPitch = pitchRad;
    if (pitchRad > 6.2831855f) {
        clampedPitch = pitchRad - 6.2831855f;
    }
    if (clampedPitch > 3.1415927f) {
        clampedPitch = 3.1415927f - (clampedPitch - 3.1415927f);
    }
    player->bgRotX = 6.2831855f - angleRad;
    player->bgRotY = 6.2831855f - clampedPitch;
    playerCopyCameraToEye(camState->playerIndex);
    angleA = mathAngleBetweenPoints2D(player->camX, player->camZ, player->focusX, player->focusZ);
    camUpdate(gCurrentActor, &player->camX, &player->camY, &player->camZ, &player->focusX, &player->focusY, &player->focusZ, &player->upX, &player->upY, &player->upZ);
    angleB = mathAngleBetweenPoints2D(player->camX, player->camZ, player->focusX, player->focusZ);
    if (gPrimaryPlayerActor != camState->followActor) {
        return;
    }
    if ((gCurrentMap == 0x1F) || (gCurrentMap == 0x33)) {
        gCurrentActor->pitch = mathSinF(swayPhase) * 100.0f;
        if (gCurrentMap == 0x1F) {
            if (swayPhase < 0x1E) {
                sfxPlayOnFreeSlot(0x15, 0x7FFF, 64.0f, 1.0f, 10, 128);
            }
            if ((swayPhase >= 0x800) && (swayPhase < 0x81E)) {
                sfxPlayOnFreeSlot(0x14, 0x7FFF, 64.0f, 1.0f, 10, 128);
            }
        }
        swayPhase += 0x1E;
        swayPhase &= 0xFFF;
        return;
    }
    if (gGameMode != GAME_MODE_CAM_PATH) {
        stateVal = camState->followActor->state;
        switch (stateVal) {
        case PLAYER_STATE_THRUST_FLIGHT:
            stepFactor = 0.02f;
            scaleFactor = 15.0f;
            goto calc_angle;
        case PLAYER_STATE_RIDE:
        case PLAYER_STATE_RIDE_CROUCH:
        case PLAYER_STATE_RIDE_JUMP:
        case PLAYER_STATE_RIDE_LEAN_LEFT:
        case PLAYER_STATE_RIDE_LEAN_RIGHT:
        case PLAYER_STATE_SLIDE:
        case PLAYER_STATE_SLIDE_STEER_LEFT:
        case PLAYER_STATE_SLIDE_STEER_RIGHT:
        case PLAYER_STATE_SLIDE_STEER_FORWARD:
        case PLAYER_STATE_SLIDE_STEER_BACK:
        case PLAYER_STATE_SLIDE_AIRBORNE:
            maxDiff = 0x64;
            stepFactor = 0.1f;
        case PLAYER_STATE_UNDERWATER_SWIM:
        case 0x69:
        case 0x6D:
        calc_angle:
            angleDiff = angleDiffRaw = angleA - angleB;
            if (angleDiffRaw > 0x800) {
                angleDiff = angleDiffRaw - 0x1000;
            } else if (angleDiffRaw < -0x800) {
                angleDiff = angleDiffRaw + 0x1000;
            }
        }
        minLimit = -maxDiff;
        clampedDiff = MAX(angleDiff, minLimit);
        clampedDiff = (clampedDiff < maxDiff) ? MAX(angleDiff, minLimit) : maxDiff;
        curAngle = gCurrentActor->pitch;
        gCurrentActor->pitch = (((clampedDiff * scaleFactor) - curAngle) * stepFactor) + curAngle;
    }
}
