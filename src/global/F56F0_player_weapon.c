#include "common.h"
#include "actor.h"
#include "sched.h"
#include "proto/global/117190_menu_transition.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/17B90_anim_controller.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/89250_effect_spawn.h"
#include "proto/global/8F050_actor_config.h"
#include "proto/global/CC800_player_setup.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/E4090_player_input.h"
#include "proto/global/EFDC0_player_state_enter.h"
#include "proto/global/F56F0_player_weapon.h"
#include "proto/global/F9450_grid_nodes.h"

struct WaypointNode;
extern Actor *gCurrentActor;
extern Actor *gSpawnedActor;
extern Actor *gActivePlayerActor;
extern PlayerStruct *gPlayerSlots;
extern u8 gPlayerCount;
extern u8 gCurrentPlayerIndex;
extern PlayerState *gActivePlayerState;
extern s16 gCurrentCharacterIndex;
extern s32 gCurrentMap;

// This TU's .data (0x80752DF0-0x80753E94), in address order: IDO emits .data in definition order and
// starts every object on a 4-byte boundary. Between this TU's weapon tables and gWaypointPaths sit the
// per-kong tables (f32[7], or s16[8] with a zero pad entry) read by CEAE0, D5E10, E4090, EFDC0 and others.
// Target chain weight per player animation, indexed by animId - 0xA2 (kongChainUpdateDiddy);
// -0x80 rests the chain.
s8 gDiddyChainAnimWeights[0x130] = {
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,  0x00,  0x00,  0x00,  0x00,  0x00, -0x80, -0x80, -0x80,
     0x00, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,  0x00,  0x00, -0x80,  0x00, -0x80, -0x80,
    -0x80, -0x40, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80,  0x00,  0x00,  0x00, -0x80,  0x00, -0x80,  0x00, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,  0x00,  0x00, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,  0x00,  0x00, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,  0x00,  0x00, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80,  0x00, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80,  0x00, -0x80,  0x00, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80,  0x00,  0x00, -0x80, -0x80, -0x80, -0x80, -0x80,  0x00, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,  0x00,  0x00, -0x80,
     0x00, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,
    -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80, -0x80,  0x00,  0x00,  0x00,
};
u16 gWeaponRecoilAnglesDual[8] = { 0x0000, 0xF830, 0xF448, 0xEC78, 0xE890, 0xE890, 0xF448, 0x0000 };
u16 gWeaponRecoilAnglesBone4[4] = { 0xFA24, 0xF63C, 0xF448, 0xFA24 };
u16 gWeaponRecoilAnglesBone1[4] = { 0xFA24, 0xF63C, 0xF448, 0xFA24 };
u16 gWeaponRecoilAnglesBone1XY[6] = { 0x0000, 0xF448, 0xEC78, 0xE890, 0xF448, 0x0000 };
f32 gDiddyChainJitterForce = 0.0f;
s16 D_80752F50[8] = { 100, 100, 100, 100, 100, 100, 100, 0 }; // unreferenced
f32 D_80752F60[7] = { 180.0f, 180.0f, 180.0f, 180.0f, 180.0f, 180.0f, 180.0f }; // unreferenced
f32 gKongCeilingMaxHeights[7] = { 20.0f, 20.0f, 20.0f, 20.0f, 20.0f, 20.0f, 20.0f };
f32 gKongCeilingMinHeights[7] = { 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f };
f32 gKongSmallCeilingMaxHeights[7] = { 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f };
f32 gKongSmallCeilingMinHeights[7] = { 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f };
f32 gKongGiantCeilingMaxHeights[7] = { 20.0f, 20.0f, 20.0f, 20.0f, 20.0f, 20.0f, 20.0f };
f32 gKongGiantCeilingMinHeights[7] = { 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f };
f32 gKongSwimStrokeSpeeds[7] = { -20.0f, -20.0f, -20.0f, -20.0f, -20.0f, -20.0f, -20.0f };
f32 gKongQueuedDamageLaunchSpeedY[7] = { 200.0f, 200.0f, 200.0f, 200.0f, 180.0f, 180.0f, 100.0f };
f32 gKongSwimTurnSpeeds[7] = { 140.0f, 140.0f, 140.0f, 140.0f, 100.0f, 100.0f, 140.0f };
f32 gKongDeathLaunchSpeedY[7] = { 200.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f };
f32 gKongSwimStrokeMaxSpeeds[7] = { 40.0f, 40.0f, 100.0f, 40.0f, 40.0f, 40.0f, 40.0f };
s16 gKongDamageInvulnFrames[8] = { 100, 100, 100, 100, 100, 100, 100, 0 };
s16 D_807530C0[8] = { 5, 5, 5, 5, 5, 5, 5, 0 }; // unreferenced
s16 gKongEnemyAttackHitInvulnFrames[8] = { 80, 80, 80, 80, 80, 80, 80, 0 };
s16 gKongMinecartHitInvulnFrames[8] = { 30, 30, 30, 30, 30, 30, 30, 0 };
f32 gKongSwimPaddleSpeeds[7] = { 200.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f };
f32 gKongDamageAccelY[7] = { -20.0f, -20.0f, -20.0f, -20.0f, -20.0f, -20.0f, -20.0f };
f32 gKongDamageLaunchSpeedY[7] = { 200.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f };
f32 gKongSwimSpeeds[7] = { 140.0f, 140.0f, 140.0f, 140.0f, 140.0f, 140.0f, 140.0f };
s16 gKongTakeHitInvulnFrames[8] = { 100, 100, 100, 100, 100, 100, 100, 0 };
f32 gKongStopSpeeds[7] = { 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 10.0f };
f32 gKongHighTierEnterSpeeds[7] = { 40.0f, 30.0f, 50.0f, 30.0f, 30.0f, 30.0f, 0.0f };
f32 gKongHighTierExitSpeeds[7] = { 35.0f, 25.0f, 45.0f, 25.0f, 25.0f, 25.0f, 35.0f };
f32 gKongMaxTierEnterSpeeds[7] = { 85.0f, 55.0f, 85.0f, 65.0f, 55.0f, 55.0f, 0.0f };
f32 gKongMaxTierExitSpeeds[7] = { 80.0f, 50.0f, 80.0f, 60.0f, 50.0f, 50.0f, 10.0f };
f32 gKongTurnDecelRates[7] = { 140.0f, 140.0f, 140.0f, 140.0f, 140.0f, 140.0f, 300.0f };
f32 gKongSprintSpeeds[7] = { 220.0f, 230.0f, 300.0f, 230.0f, 200.0f, 200.0f, 230.0f };
f32 gKongAirAccel[7] = { 12.0f, 12.0f, 12.0f, 12.0f, 12.0f, 12.0f, 15.0f };
f32 gKongDecelRate[7] = { 8.0f, 10.0f, 10.0f, 10.0f, 8.0f, 8.0f, 15.0f };
s16 gKongTurnRate[8] = { 300, 400, 400, 400, 300, 300, 300, 0 };
f32 gKongSkidTurnDecelRates[7] = { 4.0f, 8.0f, 4.0f, 8.0f, 4.0f, 4.0f, 12.0f };
s16 gKongSkidTurnRates[8] = { 200, 400, 200, 400, 200, 200, 200, 0 };
s16 gKongPickupApproachRadius[8] = { 17, 10, 15, 10, 20, 20, 10, 0 };
f32 gKongCarryStopSpeeds[7] = { 15.0f, 15.0f, 15.0f, 15.0f, 15.0f, 15.0f, 15.0f };
f32 gKongCarryTargetSpeed[7] = { 90.0f, 60.0f, 60.0f, 60.0f, 100.0f, 100.0f, 60.0f };
f32 gKongCarryAirAccel[7] = { 1.5f, 1.0f, 1.0f, 1.0f, 12.0f, 12.0f, 1.0f };
f32 gKongCarryDecelRate[7] = { 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f };
s16 gKongCarryTurnRate[8] = { 300, 400, 400, 400, 300, 300, 200, 0 };
f32 gKongGunDrawnTargetSpeed[7] = { 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f };
s16 gKongCrouchTurnRate[8] = { 300, 400, 400, 400, 300, 300, 300, 0 };
f32 gKongHoldReleaseSpeeds[7] = { 0.0f, 30.0f, 30.0f, 30.0f, 30.0f, 30.0f, 30.0f };
f32 gKongHoldReleaseDecels[7] = { 2.5f, 2.0f, 2.0f, 2.0f, 2.0f, 2.0f, 2.0f };
f32 gKongHoldPutDownOffsets[7] = { 240.0f, 160.0f, 240.0f, 120.0f, 400.0f, 400.0f, 120.0f };
f32 gKongHoldPutDownAngles[7] = { 40.0f, 40.0f, 40.0f, 40.0f, 100.0f, 100.0f, 40.0f };
f32 gKongHoldThrowOffsets[7] = { 280.0f, 260.0f, 120.0f, 120.0f, 400.0f, 400.0f, 120.0f };
f32 gKongHoldThrowAngles[7] = { 0.0f, 80.0f, 40.0f, 40.0f, 100.0f, 100.0f, 40.0f };
f32 gKongThrowLaunchSpeedXZ[7] = { 120.0f, 120.0f, 120.0f, 120.0f, 120.0f, 120.0f, 120.0f };
f32 gKongThrowLaunchSpeedY[7] = { 160.0f, 160.0f, 160.0f, 160.0f, 160.0f, 160.0f, 160.0f };
s16 gKongBarrelThrowMaxFrames[8] = { 1000, 50, 1000, 1000, 50, 50, 1000, 0 };
f32 gKongUnderwaterRampTargetSpeed[7] = { 70.0f, 70.0f, 70.0f, 70.0f, 70.0f, 70.0f, 70.0f };
f32 gKongUnderwaterRampAirAccel[7] = { 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f };
f32 gKongUnderwaterRampDecelRate[7] = { 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f };
s16 gKongUnderwaterRampTurnRate[8] = { 300, 300, 300, 300, 300, 300, 300, 0 };
f32 gKongUnderwaterPaddleDecelRate[7] = { 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 20.0f };
s16 gKongUnderwaterPaddleTurnRate[8] = { 300, 300, 300, 300, 300, 300, 300, 0 };
f32 gKongArcContactTargetSpeed[7] = { 60.0f, 60.0f, 60.0f, 60.0f, 60.0f, 60.0f, 60.0f };
f32 gKongArcContactAirAccel[7] = { 3.0f, 3.0f, 3.0f, 3.0f, 3.0f, 3.0f, 3.0f };
s16 gKongArcContactTurnRate[8] = { 128, 128, 128, 128, 128, 128, 128, 0 };
f32 gKongSlideBounceSpeeds[7] = { 30.0f, 80.0f, 30.0f, 30.0f, 30.0f, 30.0f, 80.0f };
s16 gKongChargeStopDecelRates[8] = { 6, 12, 6, 6, 6, 6, 20, 0 };
s16 gKongRunAttackStopDecelRates[8] = { 20, 7, 7, 7, 7, 7, 7, 0 };
s16 gKongSteepSlideLaunchSpeeds[8] = { 250, 150, 150, 150, 150, 150, 150, 0 };
f32 gKongAccelY[7] = { -20.0f, -20.0f, -30.0f, -30.0f, -20.0f, -20.0f, -30.0f };
f32 gKongJumpReleaseAccelY[7] = { -30.0f, -30.0f, -30.0f, -30.0f, -20.0f, -20.0f, -30.0f };
f32 gKongJumpAccelY[7] = { -17.0f, -17.0f, -17.0f, -17.0f, -10.0f, -10.0f, -17.0f };
f32 gKongJumpVelocityY[7] = { 200.0f, 200.0f, 200.0f, 200.0f, 170.0f, 170.0f, 200.0f };
f32 gKongTerminalSpeedY[7] = { -400.0f, -400.0f, -400.0f, -400.0f, -400.0f, -400.0f, -400.0f };
f32 gKongAirJumpVelocity[7] = { 266.67f, 266.67f, 266.67f, 266.67f, 266.67f, 266.67f, 266.67f };
f32 gKongFlapGlideTargetSpeed[7] = { 120.0f, 120.0f, 120.0f, 120.0f, 120.0f, 120.0f, 120.0f };
f32 gKongFlapGlideAccelY[7] = { -17.78f, -17.78f, -17.78f, -17.78f, -17.78f, -17.78f, -17.78f };
f32 gKongFlapGlideFallAccelY[7] = { -25.0f, -25.0f, -25.0f, -25.0f, -25.0f, -25.0f, -25.0f };
f32 gKongHoverStartSpeedY[7] = { 20.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f };
f32 gKongHoverStartAccelY[7] = { -33.33f, -33.33f, -33.33f, -33.33f, -33.33f, -33.33f, -33.33f };
f32 gKongHoverLaunchVelocityY[7] = { 320.0f, 320.0f, 320.0f, 320.0f, 320.0f, 320.0f, 320.0f };
f32 gKongHoverTargetSpeeds[7] = { 70.0f, 70.0f, 70.0f, 70.0f, 70.0f, 70.0f, 70.0f };
f32 gKongLightGravity[7] = { -10.67f, -10.67f, -10.67f, -10.67f, -10.67f, -10.67f, -10.67f };
f32 gKongHoverFallAccelY[7] = { -14.0f, -14.0f, -14.0f, -14.0f, -14.0f, -14.0f, -14.0f };
f32 gKongCrouchHighJumpVelocityY[7] = { 260.0f, 300.0f, 260.0f, 300.0f, 260.0f, 260.0f, 260.0f };
f32 gKongCrouchHighJumpAccelY[7] = { -14.0f, -14.0f, -14.0f, -14.0f, -14.0f, -14.0f, -14.0f };
f32 gKongCrouchJumpFallAccelY[7] = { -14.0f, -14.0f, -14.0f, -14.0f, -14.0f, -14.0f, -14.0f };
f32 gKongCrouchLeapSpeeds[7] = { 150.0f, 150.0f, 150.0f, 150.0f, 150.0f, 150.0f, 150.0f };
f32 gKongCrouchLeapVelocityY[7] = { 160.0f, 160.0f, 160.0f, 160.0f, 160.0f, 160.0f, 160.0f };
f32 gKongCrouchLeapAccelY[7] = { -10.66f, -10.66f, -10.66f, -10.66f, -10.66f, -10.66f, -10.66f };
f32 gKongDiveLandDecelRates[7] = { 27.0f, 17.0f, 10.0f, 17.0f, 17.0f, 17.0f, 17.0f };
f32 gKongRideJumpVelocityY[7] = { 200.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f };
s16 gKongSlideLaunchGravityDelays[8] = { 15, 15, 15, 15, 15, 15, 15, 0 };
s16 gKongChargeLaunchSpeeds[8] = { 60, 120, 60, 60, 60, 60, 300, 0 };
s16 gKongChargeTargetSpeeds[8] = { 120, 120, 120, 120, 120, 120, 300, 0 };
s16 gKongChargeDecelRates[8] = { 12, 12, 12, 12, 12, 12, 30, 0 };
s16 gKongSlideLaunchSpeedSteps[8] = { 20, 20, 20, 20, 20, 20, 20, 0 };
s16 gKongSlideLaunchSpeedMax[8] = { 200, 200, 200, 200, 200, 200, 200, 0 };
s16 gKongChargeTurnRates[8] = { 300, 300, 300, 300, 300, 300, 30, 0 };
s16 gKongNormalSwimEnterDepths[8] = { 14, 8, 8, 8, 16, 16, 8, 0 };
s16 gKongNormalSwimExitDepths[8] = { 12, 6, 6, 6, 15, 15, 6, 0 };
s16 gKongNormalSwimSurfaceDepths[8] = { 13, 10, 10, 10, 17, 14, 10, 0 };
f32 gKongSwimEnterDepths[7] = { 14.0f, 8.0f, 8.0f, 2.5f, 31.0f, 16.0f, 8.0f };
s16 gKongSwimExitDepths[8] = { 12, 6, 6, 2, 30, 30, 6, 0 };
s16 gKongSwimSurfaceDepths[8] = { 10, 10, 10, 3, 33, 33, 10, 0 };
s16 gKongWaterEntryMaxFallHeights[8] = { 100, 100, 100, 100, 100, 100, 100, 0 };
s16 gKongWaterEntryMinSinkDepths[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
s16 gKongWaterEntryMaxSinkDepths[8] = { 75, 75, 75, 75, 75, 75, 75, 0 };
f32 gKongWaterJumpVelocityY[7] = { 226.0f, 226.0f, 226.0f, 226.0f, 190.0f, 190.0f, 226.0f };
f32 gKongWaterJumpAirAccel[7] = { 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f };
f32 gKongWaterJumpDecelRates[7] = { 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f };
s16 gKongSurfaceSwimThrustFrames[8] = { 20, 20, 20, 20, 18, 18, 18, 0 };
f32 gKongUnderwaterEntryThrustSpeeds[7] = { 30.0f, 30.0f, 30.0f, 30.0f, 30.0f, 30.0f, 30.0f };
f32 gKongSwimTopSpeeds[7] = { 90.0f, 90.0f, 90.0f, 90.0f, 90.0f, 90.0f, 90.0f };
f32 gKongSurfaceSwimRiseRates[7] = { 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f };
f32 gKongUnderwaterEntryDecelRates[7] = { 2.0f, 2.0f, 2.0f, 2.0f, 2.0f, 2.0f, 2.0f };
s16 gKongDiveFrames[8] = { 15, 15, 15, 15, 15, 15, 15, 0 };
s16 gKongDiveAngles[8] = { 500, 500, 500, 500, 500, 500, 500, 0 };
s16 gKongWaterEntryTurnRates[8] = { 128, 128, 128, 128, 128, 128, 128, 0 };
// 89250 reads it as gKongNormalWaterRippleDepths[actor->actorType - 2]
s16 gKongNormalWaterRippleDepths[8] = { 18, 12, 12, 10, 18, 18, 8, 0 };
// 89250 reads it as gKongWaterRippleDepths[actor->actorType - 2]
s16 gKongWaterRippleDepths[8] = { 18, 12, 12, 2, 50, 18, 8, 0 };
s16 gKongUnderwaterBuoyancyDepths[8] = { 20, 20, 20, 20, 20, 20, 20, 0 };
s16 gKongNormalUnderwaterFloorRadii[8] = { 14, 7, 10, 8, 18, 18, 6, 0 };
s16 gKongUnderwaterFloorRadii[8] = { 6, 6, 6, 1, 35, 6, 6, 0 };
f32 gKongSwimBuoyancy[7] = { 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f };
s16 gKongSwimIdleDelays[8] = { 20, 20, 20, 20, 20, 20, 20, 0 };
s16 gKongUnderwaterStrokeFrames[8] = { 16, 16, 16, 18, 20, 20, 16, 0 };
s16 gKongSurfaceStrokeFrames[8] = { 10, 10, 10, 10, 10, 10, 10, 0 };
f32 gKongSurfaceStrokeRepeatSpeeds[7] = { 50.0f, 50.0f, 50.0f, 50.0f, 50.0f, 50.0f, 50.0f };
f32 gKongSurfaceStrokeSpeeds[7] = { 80.0f, 80.0f, 80.0f, 80.0f, 80.0f, 80.0f, 80.0f };
f32 gKongUnderwaterStrokeSpeeds[7] = { 200.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f, 200.0f };
f32 gKongSwimAccel[7] = { 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 4.0f };
f32 gKongUnderwaterDecelRates[7] = { 2.0f, 2.0f, 2.0f, 1.8f, 2.0f, 2.0f, 2.0f };
s16 gKongStickTurnRates[8] = { 341, 341, 341, 341, 341, 341, 341, 0 };
s16 gKongStickRollAngles[8] = { 853, 853, 853, 853, 853, 853, 853, 0 };
s16 gKongUnderwaterIdleTurnPitchAngles[8] = { 113, 113, 113, 113, 113, 113, 113, 0 };
s16 gKongUnderwaterIdleRollAngles[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
s16 gKongProxPathReachBonus[8] = { 400, 0, 0, 0, 50, 50, 0, 0 };
s16 D_80753B84[8] = { 14, 14, 14, 14, 14, 14, 14, 0 }; // unreferenced
s16 D_80753B94[8] = { 6, 6, 6, 6, 6, 6, 6, 0 }; // unreferenced
f32 gKongPathForwardMinSpeeds[7] = { 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f };
f32 gKongPathForwardMaxSpeeds[7] = { 50.0f, 50.0f, 50.0f, 50.0f, 50.0f, 50.0f, 50.0f };
f32 gKongPathBackMinSpeeds[7] = { -5.0f, -5.0f, -5.0f, -5.0f, -5.0f, -5.0f, -5.0f };
f32 gKongPathBackMaxSpeeds[7] = { -50.0f, -50.0f, -50.0f, -50.0f, -50.0f, -50.0f, -50.0f };
f32 D_80753C14[7] = { -80.0f, -80.0f, -80.0f, -80.0f, -80.0f, -80.0f, -80.0f }; // unreferenced
f32 gKongPathAccelUp[7] = { 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f };
f32 gKongPathAccelDown[7] = { 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f };
f32 gKongPathAccelNeutral[7] = { 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f, 4.0f };
s16 D_80753C84[8] = { 8, 8, 8, 8, 8, 8, 8, 0 };
s16 gKongCannonLaunchSpeeds[8] = { 20, 20, 20, 20, 20, 20, 20, 0 };
s16 D_80753CA4[8] = { 20, 20, 20, 20, 20, 20, 20, 0 };
f32 gKongKnockbackSpeeds[7] = { 140.0f, 140.0f, 140.0f, 140.0f, 140.0f, 140.0f, 140.0f };
f32 gKongTargetLaunchGravity[7] = { -20.0f, -20.0f, -20.0f, -20.0f, -20.0f, -20.0f, -20.0f };
f32 D_80753CEC[7] = { 130.0f, 130.0f, 130.0f, 130.0f, 130.0f, 130.0f, 130.0f }; // unreferenced
f32 gKongCannonLaunchTimers[7] = { 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f };
f32 D_80753D24[7] = { 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f, 8.0f }; // unreferenced
s16 D_80753D40[8] = { 24, 24, 24, 24, 24, 24, 24, 0 }; // unreferenced
s16 gKongNormalWallContactOffsets[8] = { 30, 20, 2, 8, 5, 5, 20, 0 };
s16 gKongWallContactOffsets[8] = { 20, 20, 20, 2, 20, 20, 20, 0 };
f32 gKongNormalLedgeHangOffsets[7] = { 29.0f, 14.0f, 19.5f, 16.0f, 31.0f, 31.0f, 14.0f };
f32 gKongLedgeHangOffsets[7] = { 14.0f, 14.0f, 14.0f, 5.4f, 14.0f, 14.0f, 14.0f };
s16 gKongNormalLedgeHangMinFloorHeights[8] = { 15, 15, 15, 15, 5, 5, 15, 0 };
s16 gKongLedgeHangMinFloorHeights[8] = { 15, 15, 15, 15, 0, 0, 15, 0 };
f32 gKongLedgeShimmyMinSpeeds[7] = { 15.0f, 15.0f, 15.0f, 15.0f, 15.0f, 15.0f, 15.0f };
f32 gKongLedgeShimmyMaxSpeeds[7] = { 50.0f, 50.0f, 50.0f, 50.0f, 50.0f, 50.0f, 50.0f };
s16 gKongLedgeGrabOffsetY[8] = { 5, 0, 10, 0, 20, 20, 0, 0 };
f32 gKongLedgeGrabMaxSpeeds[7] = { 40.0f, 40.0f, 40.0f, 40.0f, 40.0f, 40.0f, 40.0f };
f32 gKongProjectileSpeed[7] = { 350.0f, 350.0f, 350.0f, 1100.0f, 350.0f, 350.0f, 350.0f };
f32 gKongThrowSpeeds[7] = { 400.0f, 400.0f, 400.0f, 400.0f, 400.0f, 400.0f, 400.0f };
s16 gKongMaxActiveProjectiles[8] = { 4, 4, 4, 4, 4, 4, 4, 0 };
s16 D_80753E74[8] = { 0, 0, 0, 0, 500, 0, 0, 0 }; // unreferenced
// unreferenced zeros up to gWaypointPaths (16-aligned: possibly a hidden TU start)
s32 D_80753E84[3] = { 0 };
extern struct WaypointPathTable D_807FD700; // path table header in the asm .bss blob
struct WaypointPathTable *gWaypointPaths = &D_807FD700;

void playerKongStopAudioChannels(Actor *actor, u16 actorType) {
    switch (actorType) {
    case ACTOR_NPC_DIDDY:
    case ACTOR_PLAYER_DIDDY:
        actorClearSegmentFlag(actor, 0);
        actorClearSegmentFlag(actor, 1);
        actorClearSegmentFlag(actor, 2);
        break;
    case ACTOR_NPC_CHUNKY:
    case ACTOR_PLAYER_CHUNKY:
        actorSetSegmentFlag(actor, 0);
        actorClearSegmentFlag(actor, 1);
        break;
    case ACTOR_NPC_LANKY:
    case ACTOR_PLAYER_LANKY:
        actorSetSegmentFlag(actor, 0);
        actorClearSegmentFlag(actor, 1);
        break;
    case ACTOR_NPC_TINY:
    case ACTOR_PLAYER_TINY:
        actorSetSegmentFlag(actor, 0);
        actorClearSegmentFlag(actor, 1);
        break;
    case ACTOR_NPC_DONKEY:
    case ACTOR_PLAYER_DONKEY:
        actorSetSegmentFlag(actor, 0);
        actorClearSegmentFlag(actor, 1);
        break;
    case ACTOR_PLAYER_KRUSHA:
        actorSetSegmentFlag(actor, 1);
        actorClearSegmentFlag(actor, 0);
        break;
    }
}


void playerKongPlayHolsterSfx(Actor *actor) {
    switch (gPlayerCharacterId[gCurrentPlayerIndex]) {
    case CHARACTER_DONKEY:
        sfxPlayFromActorWithAltitudeCheck(actor, 0x17C, 0xFF, 0x7F, 0x19);
        break;
    case CHARACTER_DIDDY:
        sfxPlayFromActorWithAltitudeCheck(actor, 0x17C, 0xC8, 0xA0, 5);
        break;
    case CHARACTER_LANKY:
        sfxPlayFromActorWithAltitudeCheck(actor, 0x17C, 0xFF, 0x7F, 5);
        break;
    case CHARACTER_TINY:
        sfxPlayFromActorWithAltitudeCheck(actor, 0x185, 0xFF, 0x7F, 0x19);
        break;
    default:
        sfxPlayFromActorWithAltitudeCheck(actor, 0x18F, 0xFF, 0x7F, 0x19);
        break;
    }
}

void playerKongHolsterGun(Actor *actor) {
    s32 pad;
    PlayerState *extra;

    switch (controllerLookupModelAssetId(actor)) {
    case MODEL_ASSET_DIDDY:
    case 2:
    case 3:
        actorClearSegmentFlag(actor, 0);
        actorClearSegmentFlag(actor, 1);
        break;
    case MODEL_ASSET_CHUNKY:
    case 0xD:
    case 0xE:
    case 0xF:
    case 0x10:
        actorSetSegmentFlag(actor, 0);
        actorClearSegmentFlag(actor, 1);
        break;
    case MODEL_ASSET_KRUSHA:
        actorSetSegmentFlag(actor, 1);
        actorClearSegmentFlag(actor, 0);
        break;
    case MODEL_ASSET_LANKY:
    case 7:
    case 8:
        actorSetSegmentFlag(actor, 0);
        actorClearSegmentFlag(actor, 1);
        break;
    case MODEL_ASSET_TINY:
    case 0xA:
    case 0xB:
        actorSetSegmentFlag(actor, 0);
        actorClearSegmentFlag(actor, 1);
        break;
    case MODEL_ASSET_DONKEY:
    case 5:
        actorSetSegmentFlag(actor, 0);
        actorClearSegmentFlag(actor, 1);
        break;
    }
    if (actor->collisionFlags & 1) {
        extra = actor->customState;
        if (extra->gunDrawn != 0) {
            playerKongPlayHolsterSfx(actor);
            extra->gunDrawn = 0;
        }
    }
}


void playerKongDrawGun(Actor *actor) {
    s32 pad;
    PlayerState *extra;

    switch (controllerLookupModelAssetId(actor)) {
    case MODEL_ASSET_DIDDY:
    case 2:
        actorSetSegmentFlag(actor, 0);
        actorSetSegmentFlag(actor, 1);
        break;
    case MODEL_ASSET_CHUNKY:
    case 0xD:
    case 0xE:
    case 0xF:
    case 0x10:
        actorClearSegmentFlag(actor, 0);
        actorSetSegmentFlag(actor, 1);
        break;
    case MODEL_ASSET_KRUSHA:
        actorClearSegmentFlag(actor, 1);
        actorSetSegmentFlag(actor, 0);
        break;
    case MODEL_ASSET_LANKY:
    case 7:
        actorClearSegmentFlag(actor, 0);
        actorSetSegmentFlag(actor, 1);
        break;
    case MODEL_ASSET_TINY:
    case 0xA:
        actorClearSegmentFlag(actor, 0);
        actorSetSegmentFlag(actor, 1);
        break;
    case MODEL_ASSET_DONKEY:
        actorClearSegmentFlag(actor, 0);
        actorSetSegmentFlag(actor, 1);
        break;
    }
    if (actor->collisionFlags & 1) {
        extra = actor->customState;
        if (extra->gunDrawn == 0) {
            switch (gPlayerCharacterId[gCurrentPlayerIndex]) {
            case CHARACTER_DONKEY:
                sfxPlayFromActorWithAltitudeCheck(actor, 0x186, 0xFF, 0x64, 0x19);
                sfxPlayFromActorWithAltitudeCheck(actor, 0x17C, 0xFF, 0x64, 0x19);
                break;
            case CHARACTER_DIDDY:
                sfxPlayFromActorWithAltitudeCheck(actor, 0x17C, 0xC8, 0xBE, 5);
                break;
            case CHARACTER_LANKY:
                sfxPlayFromActorWithAltitudeCheck(actor, 0x186, 0xFF, 0x7F, 0x19);
                sfxPlayFromActorWithAltitudeCheck(actor, 0x17C, 0xFF, 0xA0, 5);
                break;
            case CHARACTER_TINY:
                sfxPlayFromActorWithAltitudeCheck(actor, 0x185, 0xFF, 0x7F, 0x19);
                break;
            default:
                sfxPlayFromActorWithAltitudeCheck(actor, 0x18E, 0xFF, 0x7F, 0x19);
                break;
            }
            extra->gunDrawn = 1;
        }
        if (mpIsMatchType(0) != 0) {
            gPlayerInventoryTable[extra->playerIndex].kong[playerGetResolvedKongId(extra->playerIndex)].weaponFlags = 1;
            gridSpawnAmmoCrateItems(extra->playerIndex, 0, actor, 0x8F);
        }
    }
}


void playerKongClearFlagsByActorType(Actor *actor) {
    PlayerState *state = actor->customState;

    switch (actor->actorType) {
    case ACTOR_PLAYER_LANKY:
    case ACTOR_NPC_LANKY:
        state->stateFlags &= ~0x100;
    case ACTOR_PLAYER_DIDDY:
    case ACTOR_PLAYER_TINY:
    case ACTOR_PLAYER_CHUNKY:
    case ACTOR_NPC_DIDDY:
    case ACTOR_NPC_TINY:
    case ACTOR_NPC_CHUNKY:
        if (!(state->stateFlags & 0x40)) {
            controllerAnimFreeStateAsset(actor);
        }
        break;
    }
    actorSetInteractionTimer(gCurrentActor);
}

void playerKongSpawnTransformationSmoke(Actor *actor) {
    switch (actor->actorType) {
        case ACTOR_PLAYER_DONKEY:
        case ACTOR_NPC_DONKEY:
            playerKongHolsterGun(actor);
            actorSpawn(0xEF, 0xA6);
            actorCopyPoseAndScale(gSpawnedActor, actor, actor->sub4->scaleY * 1.25);
            gSpawnedActor->pitch = actor->pitch;
            gSpawnedActor->roll = actor->roll;
            gSpawnedActor->flags |= 0x40000000;
            break;
        case ACTOR_PLAYER_DIDDY:
        case ACTOR_NPC_DIDDY:
            playerKongHolsterGun(actor);
            controllerAnimLoadStateAsset(actor, 2);
            break;
        case ACTOR_PLAYER_LANKY:
        case ACTOR_NPC_LANKY:
            playerKongHolsterGun(actor);
            controllerAnimLoadStateAsset(actor, 7);
            break;
        case ACTOR_PLAYER_TINY:
        case ACTOR_NPC_TINY:
            playerKongHolsterGun(actor);
            controllerAnimLoadStateAsset(actor, 0xA);
            break;
        case ACTOR_PLAYER_CHUNKY:
        case ACTOR_NPC_CHUNKY:
            playerKongHolsterGun(actor);
            controllerAnimLoadStateAsset(actor, 0xD);
            break;
    }
}

extern s32 gGlobalCutsceneFlags;

void playerTransformAnimalStartSfx(Actor *actor) {
    PlayerState *extra = actor->customState;

    if (actor->actorType == ACTOR_PLAYER_CHUNKY) {
        controllerAnimLoadStateAsset(actor, 0x10);
        sfxPlayAtPositionPooled(actor->x, actor->y, actor->z, 0x2E2, 0xFF, 0xA0, 0, 0x32, 0.0f, 0);
        if (!(gGlobalCutsceneFlags & 2)) {
            sfxAllocateChannel(0x6C, 1.0f);
        }
    }
    extra->stateFlags |= 0x40;
}

void playerTransformAnimalEndSfx(Actor *actor) {
    PlayerState *extra = actor->customState;

    if (actor->actorType == ACTOR_PLAYER_CHUNKY) {
        controllerAnimFreeStateAsset(actor);
        sfxStopChannel(0x6C, 0);
    }
    extra->stateFlags &= ~0x40;
}


void playerFireWeaponPrimary(Actor *actor) {
    playerFireWeapon(0, 1);
}

void playerScriptCmdNop(Actor *actor) {}

void scriptCmdCompareSpeedXZ(Actor *actor) {
    f32 temp;

    scriptReadU32(&temp);
    actor->sub4->scriptResult = (s32)(actor->speedXZ - temp);
}




void scriptCmdCompareMoveTier(Actor *actor) {
    u8 temp;

    scriptReadU8(&temp);
    actor->sub4->scriptResult =
        playerSelectMoveTier(actor, actor->speedXZ, actor->speedXZ, gActivePlayerState->moveTier, gCurrentCharacterIndex) - temp;
}

void playerResumeLocomotionDecel(Actor *actor) {
    f32 value;

    playerResumeLocomotion(actor);
    value = gCurrentActor->speedXZ;
    gCurrentActor->speedXZ =
        gPlayerPadState[gCurrentPlayerIndex].stickMagNorm * (value - (value / 2)) + (value / 2);
}


void playerD0150Wrapper(Actor *actor) {
    playerEnterBarrelTransition(actor);
}

void playerKongCalculateHealthScale(Actor *actor) {
    f32 limit;
    u8 amount;
    f64 den;
    f32 base;
    f32 value;
    f32 high;
    f32 ratio;
    s32 count;

    scriptReadU32(&limit);
    scriptReadU8(&amount);
    base = actor->sub4->model->frame;
    actor->sub4->scriptResult = 0;
    if ((actor->contactFlags & 2) && ((actor->waterY - actor->floorY) > 12.0f)) {
        high = (actor->waterY < actor->floorY) ? actor->floorY : actor->waterY;
        value = actor->y - high;
        if (value < 0.0f) {
            value = 0.0f;
        }
    } else {
        value = actor->distToFloor;
    }
    count = mathCalculateRatioClamped(value * 40.0f, actor->speedY, actor->terminalSpeedY, actor->accelY);
    if (count == 0) {
        actor->sub4->scriptResult = 1;
        return;
    }
    ratio = ((f32)(u32)amount - base) / count;
    if (ratio < 0.0f) {
        ratio = 0.01f;
    }
    den = (actor->sub4->model->speed < 0.01) ? 0.01 : actor->sub4->model->speed;
    ratio = ratio / den;
    if (limit < ratio) {
        ratio = limit;
    }
    scriptSetActorRampTarget(actor, ratio, 0.0f);
}


s32 mathCalculateRatioClamped(f32 distance, f32 speed, f32 maxSpeed, f32 accel) {
    f32 quot;
    f32 val;
    f32 res;

    if ((distance < 0.0f) || (0.0f < maxSpeed) || (0.0f <= accel)) {
        return 0;
    }
    quot = (maxSpeed - speed) / accel;
    val = distance;
    val += ((speed + maxSpeed) / 2) * quot;
    if (val > 0.0f) {
        res = quot - val / maxSpeed;
    } else {
        res = (-sqrtf((speed * speed) - (2 * accel * distance)) - speed) / accel;
    }
    return (s32)(res + 0.5);
}


void playerWeaponCalculateTrajectory7(Actor *actor, BoneRotation *slots, s32 *count) {
    s32 index;
    u16 angle;
    angle = 7U;  // FAKE: the bound shares angle with the table value (one register)
    index = gActivePlayerState->recoilTimer - 0x14;
    if ((index >= 0) && ((u32) index < angle)) {
        angle = gWeaponRecoilAnglesDual[index];
        slots[*count].weight = 0x7F;
        slots[*count].bone = gActivePlayerState->lastFireHand != 0 ? 9 : 8;
        slots[*count].rotX = 0;
        slots[*count].rotY = gActivePlayerState->lastFireHand != 0 ? angle : -angle;
        slots[*count].rotZ = 0;
        *count += 1;
    }
}

void playerWeaponCalculateTrajectory4(Actor *actor, BoneRotation *slots, s32 *count) {
    s32 index;
    u16 angle;
    angle = 4U;  // FAKE: the bound shares angle with the table value (one register)
    index = gActivePlayerState->recoilTimer - 0x14;
    if ((index >= 0) && ((u32) index < angle)) {
        angle = gWeaponRecoilAnglesBone4[index];
        slots[*count].weight = 0x7F;
        slots[*count].bone = 4;
        slots[*count].rotX = 0;
        slots[*count].rotY = angle;
        slots[*count].rotZ = 0;
        *count += 1;
    }
}



void playerWeaponCalculateTrajectory22(Actor *actor, BoneRotation *slots, s32 *count) {
    s32 tableIndex;
    u16 angle;

    angle = 0x16;  // FAKE: the base shares the angle register with the table value (Q0214)
    tableIndex = gActivePlayerState->recoilTimer - angle;
    if ((tableIndex >= 0) && ((u32)tableIndex < 4U)) {
        angle = gWeaponRecoilAnglesBone1[tableIndex];
        slots[*count].weight = 0x7F;
        slots[*count].bone = 1;
        slots[*count].rotX = 0;
        slots[*count].rotY = angle;
        slots[*count].rotZ = 0;
        *count += 1;
    }
}

void playerWeaponCalculateTrajectory23(Actor *actor, BoneRotation *slots, s32 *count) {
    u16 angle;

    angle = gWeaponRecoilAnglesBone1XY[gActivePlayerState->recoilTimer];
    slots[*count].weight = 0x7F;
    slots[*count].bone = 1;
    slots[*count].rotX = angle;
    slots[*count].rotY = angle;
    slots[*count].rotZ = 0;
    *count += 1;
}

void playerWeaponCalculateTrajectory24(f32 force, f32 damping, KongSpring *spring, f32 *angle) {
    s32 pad[1];
    f32 cosTilt;

    cosTilt = cosApprox(spring->angle);
    spring->velocity += force * cosApprox(*angle) * cosTilt;
    spring->velocity -= damping * sinApprox(spring->angle);
    spring->velocity *= 0.93;
    spring->angle += spring->velocity;
    *angle += spring->angle + spring->offset;
}

f32 playerWeaponCalculateTrajectory25(Actor *actor, KongChain *state, f32 scale) {
    f32 delta;
    f32 sway;

    sway = mathCosF((s16)(actor->yaw - actor->moveYaw)) * (actor->speedXZ * 0.0076923077f);
    delta = sway - state->sway;
    state->sway = sway;
    return (delta + sway) * scale;
}

s32 playerWeaponCalculateTrajectory26(Actor *actor, KongChain *state, s32 mode) {
    s32 ret = (actor->flags & 0x100) != 0;

    if (ret != 0) {
        ret = state->holdTimer == 0;
        if (ret != 0) {
            return mode == state->kind;
        }
    } // ORIG: no final return; the target falls through with ret in $v0 (0x1170 sltu v0 -> beqz v0, 0x1188 move v0,t8 in the beqz delay slot, then 0x1198 jr ra)
}

f32 mathAngleRadDeltaTurns(f32 *prevAngle, f32 angle) {
    f32 diff;

    diff = angle - *prevAngle;
    *prevAngle = angle;
    if (diff > 3.1415927f) {
        diff = 6.2831855f - diff;
    } else if (diff < -3.1415927f) {
        diff = -(6.2831855f + diff);
    }
    diff *= 0.15915494f;
    return diff;
}

// Per-type view: 0x178 is this actor type's second component pointer (see Actor).
typedef struct F56AActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ KongChain *weaponState;
} F56AActor;


void playerWeaponAimTarget(Actor *actor, BoneRotation *slots, s32 *count) {
    KongChain *state = ((F56AActor *) actor)->weaponState;
    KongChainNode *node;
    s32 pad5[1];
    f32 posB[3];
    f32 posA[3];
    s32 value = -0x80;
    f32 accel0 = 0.0f;
    f32 accel1 = 0.0f;
    f32 angle;
    s32 active;
    s32 index;
    s32 i;
    f32 ret;
    f32 angle0;
    f32 angle1;
    s32 kind;
    s32 pad4[2];

    node = state->nodes;
    active = playerWeaponCalculateTrajectory26(actor, state, ACTOR_PLAYER_DONKEY);
    angle0 = 0.0f;
    angle1 = 0.0f;
    index = *count;
    kind = 0x14;
    actorGetNodePos(actor, 0xD, &posA[0], &posA[1], &posA[2]);
    actorGetNodePos(actor, 0xE, &posB[0], &posB[1], &posB[2]);
    angle = mathAtan2(posA[2] - posB[2], posA[0] - posB[0]);
    if (active == 0) {
        state->prevAngle = angle;
        state->prevY = posA[1];
        if ((state->holdTimer != 0) && (actor->flags & 0x100) && (state->kind == ACTOR_PLAYER_DONKEY)) {
            state->holdTimer -= 1;
        }
    } else {
        ret = mathAngleRadDeltaTurns(&state->prevAngle, angle);
        state->weight += (-128.0f - state->weight) * 0.3;
        value = (s8) state->weight;
        accel1 = 0.4f * ret;
        accel0 = playerWeaponCalculateTrajectory25(actor, state, 0.02f);
    }
    for (i = 0; i != 4; i++) {
        if (active != 0) {
            playerWeaponCalculateTrajectory24(accel0, 0.06f, &node->springX, &angle0);
            playerWeaponCalculateTrajectory24(accel1, 0.06f, &node->springY, &angle1);
        }
        slots[index].weight = value;
        slots[index].bone = kind;
        slots[index].rotX = (s32) ((node->springX.angle + node->springX.offset) * 10430.218905280077);
        slots[index].rotY = 0;
        slots[index].rotZ = (s32) ((node->springY.angle + node->springY.offset) * 10430.218905280077);
        node++;
        index++;
        kind++;
    }
    *count = index;
}


void playerWeaponSpawnProjectile(Actor *actor, BoneRotation *slots, s32 *count) {
    KongChain *state = ((F56AActor *) actor)->weaponState;
    KongChainNode *node;
    f32 target;
    f32 trajectory;
    s32 index;
    s32 kind;
    s8 value;
    s32 i;
    s32 k;
    f32 angle0;
    f32 angle1;
    f32 turnDelta;
    f32 angle;
    f32 pos[2][3];
    f32 turnSpeed;
    f32 velY;
    f32 accelY;
    KongChain *cur;
    s32 active;
    f32 boost;
    f32 accel0;
    f32 accel1;

    index = *count;
    turnDelta = 0;
    kind = 0x16;
    cur = state;
    active = playerWeaponCalculateTrajectory26(actor, state, ACTOR_PLAYER_TINY);
    value = -0x80;
    actorGetNodePos(actor, 0xD, &pos[0][0], &pos[0][1], &pos[0][2]);
    actorGetNodePos(actor, 0xE, &pos[1][0], &pos[1][1], &pos[1][2]);
    angle = mathAtan2(pos[0][2] - pos[1][2], pos[0][0] - pos[1][0]);
    if (active == 0) {
        for (k = 0; k != 2; k++) {
            cur[k].prevAngle = angle;
            cur[k].prevY = pos[k][1];
        }
        if ((state->holdTimer != 0) && (actor->flags & 0x100) && (state->kind == ACTOR_PLAYER_TINY)) {
            state->holdTimer -= 1;
        }
    } else {
        s16 idx = actor->sub4->model->animId;

        if (idx >= 0) {
            target = gDiddyChainAnimWeights[idx - 0x131];
        } else {
            target = -128.0f;
        }
        state->weight += (target - state->weight) * 0.3;
        value = state->weight;
        turnDelta = mathAngleRadDeltaTurns(&state->prevAngle, angle);
        trajectory = playerWeaponCalculateTrajectory25(actor, state, 0.02f);
    }
    for (k = 0; k != 2; k++, cur++) {
        accel1 = 0.0f;
        accel0 = 0.0f;
        angle0 = 0.0f;
        angle1 = 0.0f;
        node = cur->nodes;
        if (active != 0) {
            velY = pos[k][1] - cur->prevY;
            accelY = velY - cur->prevVelY;
            cur->prevY = pos[k][1];
            cur->prevVelY = velY;
            boost = 0.4f * turnDelta;
            turnSpeed = (turnDelta > 0) ? turnDelta : -turnDelta;
            if (k != 0) {
                accel0 = -trajectory;
                accel1 = -((turnSpeed * 0.3f) + (-0.015f * accelY - 0.0008f * velY));
            } else {
                accel0 = trajectory;
                accel1 = (turnSpeed * 0.3f) + (-0.015f * accelY - 0.0008f * velY);
            }
            accel0 += boost;
        }
        for (i = 0; i != 8; i++) {
            if (active != 0) {
                playerWeaponCalculateTrajectory24(accel1, 0.06f, &node->springX, &angle0);
                playerWeaponCalculateTrajectory24(accel0, 0.06f, &node->springY, &angle1);
            }
            slots[index].weight = value;
            slots[index].bone = kind;
            slots[index].rotX = 0;
            slots[index].rotY = (s32) ((node->springY.angle + node->springY.offset) * 10430.218905280077);
            slots[index].rotZ = (s32) ((node->springX.angle + node->springX.offset) * 10430.218905280077);
            node++;
            index++;
            kind++;
        }
    }
    *count = index;
}

void kongChainUpdateDiddy(Actor *actor, BoneRotation *slots, s32 *count) {
    KongChain *state;
    KongChainNode *node;
    s32 index;
    s32 kind;
    s32 active;
    s32 i;
    s32 pad;
    f32 angle0;
    f32 angle1;
    f32 jitterScale;
    f32 gain;
    f32 forceX;
    f32 forceY;
    f32 damping;
    f32 yawDelta;
    f32 z;
    f32 y;
    f32 x;
    s8 value;
    f32 target;
    f32 accelY;
    f32 result;
    f64 pad2;

    state = ((F56AActor *) actor)->weaponState;
    index = *count;
    kind = 0x1A;
    node = state->nodes;
    angle1 = 0.0f;
    angle0 = 0.0f;
    forceX = 0.0f;
    forceY = 0.0f;
    jitterScale = 0.0003f;
    gain = 1.0f;
    damping = 0.06f;
    active = playerWeaponCalculateTrajectory26(actor, state, ACTOR_PLAYER_DIDDY);
    value = -0x80;
    actorGetNodePos(actor, 5, &x, &y, &z);
    if (active == 0) {
        state->prevAngle = actor->yaw;
        state->prevY = y;
        gDiddyChainJitterForce = 0.0f;
        if ((state->holdTimer != 0) && (actor->flags & 0x100) && (state->kind == ACTOR_PLAYER_DIDDY)) {
            state->holdTimer -= 1;
        }
    } else {
        forceY = y - state->prevY;
        accelY = forceY - state->prevVelY;
        yawDelta = state->prevAngle - actor->yaw;
        if (actor->sub4->model->animId >= 0) {
            target = gDiddyChainAnimWeights[actor->sub4->model->animId - 0xA2];
        } else {
            target = -128.0f;
        }
        state->prevAngle = actor->yaw;
        state->weight = state->weight + (target - state->weight) * 0.3;
        value = state->weight;
        if (actor->state == PLAYER_STATE_UNDERWATER_SWIM) {
            damping = 0.01f;
            jitterScale = 0.0001f;
            gain = 0.4f;
        }
        result = playerWeaponCalculateTrajectory25(actor, state, 0.011f);
        state->prevY = y;
        state->prevVelY = forceY;
        forceX = (-result - ((0.005f * accelY) + (0.0008f * forceY))) * gain;
        if ((32.0f + ((1.0f - gain) * 8.0f)) < (randomNonNegative() >> 15) % 40) {
            gDiddyChainJitterForce = (0x14 - ((randomNonNegative() >> 15) % 40)) * jitterScale;
        }
        if (yawDelta > 2048.0f) {
            yawDelta = 4096.0f - yawDelta;
        } else if (yawDelta < -2048.0f) {
            yawDelta = -(4096.0f + yawDelta);
        }
        forceY = (1.0f - actor->speedXZ / 130.0f) * gDiddyChainJitterForce + 2e-05 * yawDelta;
    }
    for (i = 0; i != 11; i++) {
        if (active != 0) {
            playerWeaponCalculateTrajectory24(forceX, damping, &node->springX, &angle0);
            playerWeaponCalculateTrajectory24(forceY, damping, &node->springY, &angle1);
        }
        slots[index].weight = value;
        slots[index].bone = kind;
        slots[index].rotX = (s32) ((node->springX.angle + node->springX.offset) * 10430.218905280077);
        slots[index].rotY = (s32) ((node->springY.angle + node->springY.offset) * 10430.218905280077);
        slots[index].rotZ = 0;
        node++;
        index++;
        kind++;
    }
    *count = index;
}

void playerWeaponCrosshairUpdate(Actor *actor, BoneRotation *slots, s32 *count) {
    f32 x;
    s16 delta;
    CamState *camState;
    f32 y;
    f32 planarAngle;
    camState = ((PlayerState *)actor->customState)->camActor->customState;
    delta = (camState->orbitYaw - actor->yaw) - 0x800;
    x = gPlayerSlots[gCurrentPlayerIndex].camZ - gPlayerSlots[gCurrentPlayerIndex].focusZ;
    y = gPlayerSlots[gCurrentPlayerIndex].camX - gPlayerSlots[gCurrentPlayerIndex].focusX;
    planarAngle = mathAtan2(gPlayerSlots[gCurrentPlayerIndex].camY - gPlayerSlots[gCurrentPlayerIndex].focusY, sqrtf((x * x) + (y * y)));
    delta &= 0xFFF;
    if ((delta < 0xC00) && (delta >= 0x801)) {
        actor->yaw = (actor->yaw + delta) - 0xC00;
        delta = 0xC00;
    } else if ((delta >= 0x401) && (delta < 0x800)) {
        actor->yaw = (actor->yaw + delta) - 0x400;
        delta = 0x400;
    }
    slots[*count].weight = -128;
    slots[*count].bone = 2;
    slots[*count].rotY = (s16)(u32)((delta / 4095.0) * 65535.0);
    slots[*count].rotX = (s16)(u32)((planarAngle / 6.2831855f) * 65535.0);
    slots[*count].rotZ = 0;
    *count += 1;
}



void playerWeaponCrosshairRender(Actor *actor, BoneVector *entries, s32 *count) {
    f32 fade;
    f32 scaleY;
    f32 scaleX;
    s32 remaining;
    fade = gActivePlayerState->fadeLevel * 0.033333335f;
    if (fade < 1e-05) {
        fade = 1e-05f;
    }
    switch (actor->state) {
        case PLAYER_STATE_HURT_BY_LARGER:
        case PLAYER_STATE_MP_ELIMINATED:
            if (gActivePlayerState->squashScaleY > 0.01) {
                gActivePlayerState->squashScaleXZ *= 1.07;
                gActivePlayerState->squashScaleY *= 0.7;
            } else {
                actor->flags &= ~0x8000;
                if (gActivePlayerState->fadeLevel != 0) {
                    gActivePlayerState->fadeLevel--;
                }
                actor->alpha = 255.0f * fade;
            }
            scaleX = gActivePlayerState->squashScaleXZ;
            scaleY = gActivePlayerState->squashScaleY;
            break;
        default:
            scaleY = fade;
            scaleX = fade;
            if (gActivePlayerState->fadeLevel < 0x1E) {
                actor->flags |= 0x8000;
                remaining = 0x1E - gActivePlayerState->fadeLevel;
                gActivePlayerState->fadeLevel += (remaining >= 3) ? 2 : remaining;
                gActivePlayerState->squashScaleXZ = 1.0f;
                gActivePlayerState->squashScaleY = gActivePlayerState->squashScaleXZ;
            }
            break;
    }
    entries[*count].bone = 0;
    entries[*count].lastBone = 0xFF;
    entries[*count].x = scaleX;
    entries[*count].y = scaleY;
    entries[*count].z = scaleX;
    *count += 1;
}

void playerWeaponUpdateHomingTarget(Actor *actor, BoneRotation *slots, s32 *count) {
    s32 index;
    s8 v;
    u16 angle;
    u16 yaw;
    u16 scaled;
    f32 amplitude;
    f32 sine;
    index = *count;
    if (actor->contactFlags & 1) {
        gActivePlayerState->homingStrength += 2;
        if (gActivePlayerState->homingStrength >= 0x80) gActivePlayerState->homingStrength = 0x7F;
    } else {
        gActivePlayerState->homingStrength -= 2;
        if (gActivePlayerState->homingStrength < 0) gActivePlayerState->homingStrength = 0;
    }
    if (gActivePlayerState->homingStrength != 0) {
        yaw = (actor->floorSlopeYaw - 0x800) & 0xFFF;
        scaled = (0x400 - actor->floorSlopePitch) & 0xFFF;
        if (scaled >= 0x156) scaled = 0x155;
        scaled = scaled * 0x10;
        angle = mathAngleSignedDistance(actor->yaw, yaw);
        amplitude = mathCosF(angle) * scaled;
        sine = mathSinF(angle);
        v = gActivePlayerState->homingStrength * 6 / 10;
        if (v != 0) {
            slots[index].bone = 1;
            slots[index].rotY = 0;
            slots[index].weight = v;
            slots[index].rotX = (s16)amplitude;
            slots[index].rotZ = (s16)(-sine * scaled);
            index += 1;
        }
        v = gActivePlayerState->homingStrength * 3 / 10;
        if (v != 0) {
            slots[index].bone = 2;
            slots[index].rotY = 0;
            slots[index].weight = v;
            slots[index].rotX = (s16)amplitude;
            slots[index].rotZ = (s16)(-sine * scaled);
            index += 1;
        }
    }
    *count = index;
}


void playerWeaponFireGun(Actor *actor, BoneVector *entries, s32 *count, u8 kind0, u8 kind1, f32 charge, f32 amplitude) {
    f32 angle;

    angle = mathSinF((s16)(charge * 2048.0f));
    entries[*count].bone = kind0;
    entries[*count].lastBone = kind1;
    entries[*count].x = 1.0f;
    entries[*count].y = (angle * amplitude) + 1.0;
    entries[*count].z = 1.0f;
    *count += 1;
}


void playerWeaponReload(Actor *actor, PlayerState *ps, u16 weapon) {
    u8 state0;
    u8 state2;
    u16 bone;
    s32 selector;
    s32 shouldSpawn;

    switch (weapon) {
    case CHARACTER_DONKEY:
        state0 = ps->recoilTimer;
        if (state0 != 0) {
            if ((state0 == 0x10) && (ps->recentShotCount < 4)) {
                ps->recentShotCount = 0;
                return;
            }
        } else if (ps->recentShotCount >= 4) {
            effectSpawnBoneWhite(actor, 0xA, 0.3f, 0.0f, 0.0f, 0.0f, -10);
        }
        break;
    case CHARACTER_DIDDY:
        selector = ps->recoilTimer;
        shouldSpawn = 0;
        if ((selector != 0) && (selector != 3)) {
            if ((selector == 0x10) && (ps->recentShotCount < 6)) {
                ps->recentShotCount = 0;
            }
        } else if (ps->recentShotCount >= 6) {
            shouldSpawn = 1;
        }
        if (shouldSpawn != 0) {
            if (ps->recoilTimer != 0) {
                bone = ps->gunHand + 9;
            } else {
                bone = ps->lastFireHand + 9;
            }
            effectSpawnBoneWhite(actor, bone, 0.2f, 0.0f, 0.0f, 0.0f, -10);
            return;
        }
        break;
    case CHARACTER_CHUNKY:
    case CHARACTER_KRUSHA:
        state2 = ps->recoilTimer;
        if (state2 != 0) {
            if ((state2 == 0x10) && (ps->recentShotCount < 3)) {
                ps->recentShotCount = 0;
                return;
            }
        } else if (ps->recentShotCount >= 3) {
            effectSpawnBoneWhite(actor, 0xA, 0.6f, 0.0f, 0.0f, 0.0f, -10);
        }
        break;
    }
}


extern u8 gWaypointFlags;

void playerWeaponSpawnMuzzleFlash(Actor *actor, u16 weapon) {
    PlayerState *ps;
    s32 slotCount;
    s32 entryCount;
    ActorSub4 *sub;
    BoneRotation *slots;
    BoneVector *entries;
    BoneVector *offsets;
    f32 charge;
    f32 t;
    f32 v;

    ps = actor->customState;
    if ((actor->state != PLAYER_STATE_PARKED) && (actor->flags & 4)) {
        sub = actor->sub4;
        slots = sub->boneRotations;
        entries = sub->boneScales;
        offsets = sub->boneOffsets;
        slotCount = 0;
        entryCount = 0;
        if ((mpIsMatchType(0) != 0) && ((ps->fadeLevel != 0x1E) || (actor->state == PLAYER_STATE_HURT_BY_LARGER))) {
            playerWeaponCrosshairRender(actor, entries, &entryCount);
        }
        switch (weapon) {
        case CHARACTER_DONKEY:
            playerWeaponUpdateHomingTarget(actor, slots, &slotCount);
            playerWeaponAimTarget(actor, slots, &slotCount);
            if (ps->recoilTimer != 0) {
                playerWeaponCalculateTrajectory4(actor, slots, &slotCount);
            }
            break;
        case CHARACTER_DIDDY:
            switch (actor->state) {
            case PLAYER_STATE_RIDE:
            case PLAYER_STATE_RIDE_CROUCH:
            case PLAYER_STATE_RIDE_JUMP:
            case PLAYER_STATE_RIDE_LEAN_LEFT:
            case PLAYER_STATE_RIDE_LEAN_RIGHT:
                break;
            case PLAYER_STATE_FIRST_PERSON:
                playerWeaponCrosshairUpdate(actor, slots, &slotCount);
                break;
            default:
            case PLAYER_STATE_FIRST_PERSON_SWIM:
            case PLAYER_STATE_FAIRY_CAMERA:
            case PLAYER_STATE_FAIRY_CAMERA_SWIM:
            case 6:
                playerWeaponUpdateHomingTarget(actor, slots, &slotCount);
                break;
            }
            kongChainUpdateDiddy(actor, slots, &slotCount);
            if (ps->recoilTimer != 0) {
                playerWeaponCalculateTrajectory7(actor, slots, &slotCount);
            }
            break;
        case CHARACTER_LANKY:
            switch (actor->state) {
            case PLAYER_STATE_ATTACK:
                if (actor->subState != 0) {
                    t = actor->sub4->model->frame;
                    if (t < 6.0f) {
                        v = 0.0f;
                    } else {
                        v = t - 6.0f;
                    }
                    charge = v / 17.0 > 1.0 ? 1.0 : v / 17.0;
                    playerWeaponFireGun(actor, entries, &entryCount, 0xA, 0xB, charge, gCurrentMap == MAP_KROOL_FIGHT_LANKY ? 17.0 : 2.5);
                }
                break;
            case PLAYER_STATE_ATTACK_COMBO: {
                t = actor->sub4->model->frame;
                if (t < 6.0f) {
                    v = 0.0f;
                } else {
                    v = t - 6.0f;
                }
                charge = v / 17.0 > 1.0 ? 1.0 : v / 17.0;
                playerWeaponFireGun(actor, entries, &entryCount, 5, 6, charge, gCurrentMap == MAP_KROOL_FIGHT_LANKY ? 17.0 : 2.5);
                break;
            }
            case PLAYER_STATE_ATTACK_FINISHER: {
                t = actor->sub4->model->frame;
                if (t < 7.0f) {
                    v = 0.0f;
                } else {
                    v = t - 7.0f;
                }
                charge = v / 14.0 > 1.0 ? 1.0 : v / 14.0;
                playerWeaponFireGun(actor, entries, &entryCount, 9, 0xB, charge, 1.8f);
                playerWeaponFireGun(actor, entries, &entryCount, 4, 6, charge, 1.8f);
                break;
            }
            case PLAYER_STATE_RUN_ATTACK: {
                t = actor->sub4->model->frame;
                if (t < 4.0f) {
                    v = 0.0f;
                } else {
                    v = t - 4.0f;
                }
                charge = v / 6.0 > 1.0 ? 1.0 : v / 6.0;
                playerWeaponFireGun(actor, entries, &entryCount, 9, 0xB, charge, 1.3f);
                playerWeaponFireGun(actor, entries, &entryCount, 4, 6, charge, 1.3f);
                break;
            }
            }
            break;
        case CHARACTER_TINY:
            playerWeaponSpawnProjectile(actor, slots, &slotCount);
            if (ps->recoilTimer != 0) {
                playerWeaponCalculateTrajectory23(actor, slots, &slotCount);
            }
            break;
        case CHARACTER_CHUNKY:
        case CHARACTER_KRUSHA:
            if (ps->recoilTimer != 0) {
                playerWeaponCalculateTrajectory22(actor, slots, &slotCount);
            }
            break;
        case CHARACTER_RAMBI:
            break;
        }
        slots[slotCount].weight = 0;
        entries[entryCount].bone = 0xFF;
        offsets->bone = 0xFF;
        if (ps->recoilTimer != 0) {
            ps->recoilTimer -= 1;
            if (ps->gunDrawn != 0) {
                playerWeaponReload(actor, ps, weapon);
            }
        }
        if (ps->recoilTimer == 0) {
            ps->recentShotCount = 0;
        }
    }
}



void playerWaypointPathsLoad(s16 pathsId) {
    void *buffer;

    buffer = assetLoad(0x15, pathsId, 1, 0);
    playerWaypointPathsParse(buffer);
    if (buffer != NULL) {
        assetFreeBuffer(buffer, 0x4C, 0x56);
    }
}

typedef struct WaypointNode {
    s16 x;
    s16 y;
    s16 z;
    u8 timer0;
    u8 timer1;
    u8 timer2;
    u8 speed;
    s16 timer3;
    s16 timer4;
    s16 timer5;
    s16 delay;
} WaypointNode;

void actorSetPositionAndFacingAngle(Actor *actor, WaypointNode *node) {
    s16 angle;

    actorClearMovementFlags(actor);
    actor->x = node->x;
    actor->y = node->y;
    actor->z = node->z;
    angle = mathAngleBetweenPoints2D(node[1].x, node[1].z, node->x, node->z);
    actor->moveYaw = angle;
    actor->yaw = angle;
}

typedef struct WaypointPath {
    s16 count;
    u8 pad2[2];
    WaypointNode *nodes;
} WaypointPath;

typedef struct WaypointPathTable {
    s16 count;
    u8 pad2[2];
    WaypointPath *paths;
} WaypointPathTable;

extern u8 gPlayerInputSource;
extern u8 gScreenRenderFlags;
extern WaypointPath *gWaypointPathEntry;
extern WaypointNode *gWaypointCursor;
extern Actor *gWaypointActor;
extern s16 gWaypointIndex;
extern s16 gWaypointCallbackId;
extern void *gWaypointCallbackParam;

void playerWaypointPathStart(u8 pathIndex, Actor *actor, void *callbackParam, s16 callbackId, u8 skipPlace) {
    PlayerState *ps;

    ps = actor->customState;
    if (gWaypointPaths->count >= pathIndex) {
        gPlayerInputSource = INPUT_SOURCE_WAYPOINT_PATH;
        gScreenRenderFlags |= 0x10;
        gWaypointActor = actor;
        ps->stateFlags &= ~1;
        gWaypointIndex = 0;
        gWaypointPathEntry = gWaypointPaths->paths + pathIndex;
        gWaypointCursor = gWaypointPathEntry->nodes;
        gWaypointCallbackId = callbackId;
        gWaypointCallbackParam = callbackParam;
        if (skipPlace == 0) {
            actorSetPositionAndFacingAngle(actor, gWaypointCursor);
        }
    }
}


typedef struct F5DDeferredEntry {
    s16 count;
    u8 pad2[2];
    void *data;
} F5DDeferredEntry;


void deferredEntryFree(F5DDeferredEntry *entry) {
    heapFreeDeferred(entry->data);
    entry->count = 0;
}



void playerWaypointPathStartPacked(Actor *actor, void *callbackParam, s16 packedPath, s16 callbackId) {
    s32 skipPlace;

    if (packedPath & 0x8000) {
        skipPlace = 1;
    } else {
        skipPlace = 0;
    }
    packedPath &= 0x7FFF;
    playerWaypointPathStart(packedPath, actor, callbackParam, callbackId, skipPlace);
    gWaypointFlags = 0;
}



void playerWaypointPathStartLineFromPoint(Actor *actor, SpawnPoint *spawn, u8 length) {
    WaypointNode *p;
    WaypointNode *q;
    WaypointPath *entry;

    entry = &gWaypointPaths->paths[gWaypointPaths->count];
    entry->count = 2;
    entry->nodes = heapAlloc(2 * sizeof(WaypointNode));
    heapClearBlock(entry->nodes);
    q = entry->nodes + 1;
    p = entry->nodes;
    p->x = spawn->x;
    p->y = spawn->y;
    p->z = spawn->z;
    p->speed = 0x32;
    q->x = mathSinF((s16)((spawn->yaw / 255.0) * 4095.0)) * length + spawn->x;
    q->y = spawn->y;
    q->z = mathCosF((s16)((spawn->yaw / 255.0) * 4095.0)) * length + spawn->z;
    q->speed = 0x32;
    playerWaypointPathStart(gWaypointPaths->count, actor, NULL, 0, 0);
    gWaypointFlags = 0;
    gGlobalPauseFlags |= 0x400;
}


void playerWaypointPathStartLineFromActor(Actor *actor, s16 targetX, s16 targetZ, u8 length) {
    WaypointNode *p;
    s16 angle;
    WaypointNode *q;
    WaypointPath *entry;

    angle = mathAngleBetweenPoints2D(targetX, targetZ, actor->x, actor->z);
    entry = &gWaypointPaths->paths[gWaypointPaths->count];
    if (actor->state != PLAYER_STATE_LAUNCHED) {
        entry->count = 2;
        entry->nodes = heapAlloc(2 * sizeof(WaypointNode));
        heapClearBlock(entry->nodes);
        q = entry->nodes + 1;
        p = entry->nodes;
        p->x = actor->x;
        p->y = actor->y;
        p->z = actor->z;
        p->speed = 0x28;
        q->x = mathSinF(angle) * length + actor->x;
        q->y = actor->y;
        q->z = mathCosF(angle) * length + actor->z;
        q->speed = 0x28;
        playerWaypointPathStart(gWaypointPaths->count, actor, NULL, 0, 0);
        gWaypointFlags = 0;
        gGlobalPauseFlags |= 0x400;
    }
}


void playerWaypointSnapInput(void) {
    gWaypointFlags |= 2;
}

void timerDecrementOrSetFlag(u16 *flags, s16 *timer, u8 *count, u16 bit) {
    if (*timer != 0) {
        (*timer)--;
        return;
    }
    if (*count != 0) {
        (*count)--;
        *flags |= bit;
    }
}


#define WAYPOINT_MAX(a, b) ((a) > (b) ? (a) : (b))
#define WAYPOINT_MIN(a, b) ((a) < (b) ? (a) : (b))
#define WAYPOINT_CLAMP_S8(x) WAYPOINT_MIN(WAYPOINT_MAX(x, -128.0f), 127.0f)

extern u8 gGameMode;
extern u8 gLetterboxRetractTimer;

void playerStateWaypointAimUpdate(OSContPad *control, OSContPad *unused) {
    PlayerState *tgt;
    f32 ang;
    f32 camAng;
    f32 pitch;
    WaypointNode *cur;
    WaypointNode *next;
    f32 blend;
    f32 speed;
    s16 yawT;
    s32 eq;
    u8 close;
    s32 starting;
    s16 pitchT;

    cur = gWaypointCursor;
    tgt = gWaypointActor->customState;
    blend = 0.2f;
    next = gWaypointCursor + 1;  // FAKE: re-reads gWaypointCursor while cur holds it (one lw t0 at 0x3438); the ilod keeps next a variable (addiu t1,t0,18 at 0x3460), next = cur + 1 is copy-propagated into cur offsets (lh t7,18(t0); frame 0x50 -> 0x70)
    speed = (u32)cur->speed * 0.7;
    close = (gWaypointActor->x - next->x) * (gWaypointActor->x - next->x) + (gWaypointActor->z - next->z) * (gWaypointActor->z - next->z) < 100.0f;
    starting = !gWaypointFlags;
    if (starting & 1) {  // ORIG: target masks the 0/1 flag again (andi t4,a1,0x1 at 0x3504)
        gWaypointFlags |= 1;
        control->stick_x = 0;
        control->stick_y = 0;
    }
    if (close) {
        eq = gWaypointIndex + 2 == gWaypointPathEntry->count;
        if (eq) {
            if (gWaypointIndex && gWaypointIndex) {}  // FAKE: same-value read keeps the gWaypointIndex load live into this arm, so it outranks eq for $v0
            gPlayerInputSource = INPUT_SOURCE_PAD;
            if (gGameMode == GAME_MODE_PLAY) {
                gScreenRenderFlags &= 0xFFEF;
                gLetterboxRetractTimer = 0xFF;
            }
            if (gWaypointCallbackId != 0) {
                playerStateQueueCallback(gWaypointCallbackId, gWaypointCallbackParam, 0);
            }
            tgt->stateFlags |= 1;
            gGlobalPauseFlags &= ~0x400;
            playerInitMoveParams();
        } else {
            gWaypointIndex++;
            gWaypointCursor++;
            cur = gWaypointCursor;
            next = cur + 1;
        }
    }
    control->button = 0;
    timerDecrementOrSetFlag(&control->button, &cur->timer3, &cur->timer0, 0x8000);
    timerDecrementOrSetFlag(&control->button, &cur->timer4, &cur->timer1, 0x4000);
    timerDecrementOrSetFlag(&control->button, &cur->timer5, &cur->timer2, 0x2000);
    pitchT = 0;
    if (cur->delay != 0) {
        cur->delay--;
        yawT = 0;
    } else {
        if (gWaypointFlags & 2) {
            blend = 1.0f;
            gWaypointFlags &= 0xFFFD;
        }
        if (gWaypointActor->state == 0x4F) {
            ang = mathAngleBetweenPointsDeg(next->x, next->z, gWaypointActor->x, gWaypointActor->z) * 0.017453292f - (gWaypointActor->yaw * 3.1415927f) * 0.00048828125;
            pitch = mathCalculatePitchAngle(next->x, next->y, next->z, gWaypointActor->x, gWaypointActor->y, gWaypointActor->z, 0);
            control->button |= 0x4000;
            yawT = ang;
            pitchT = WAYPOINT_CLAMP_S8(sinApprox(pitch) * speed);
        } else {
            camAng = mathAngleBetweenPointsDeg(gPlayerSlots->focusX, gPlayerSlots->focusZ, gPlayerSlots->camX, gPlayerSlots->camZ);
            ang = mathAngleBetweenPointsDeg(next->x, next->z, gWaypointActor->x, gWaypointActor->z) * 0.017453292f - camAng * 0.017453292f;
            yawT = WAYPOINT_CLAMP_S8(sinApprox(ang) * speed);
            pitchT = WAYPOINT_CLAMP_S8(cosApprox(ang) * speed);
        }
    }
    control->stick_x += (yawT - control->stick_x) * blend;
    control->stick_y += (pitchT - control->stick_y) * blend;
}

void playerWaypointPathsParse(void *data) {
    u8 *next;
    WaypointNode *destination;
    u8 *source;
    WaypointPath *entry;
    s16 outer;
    s16 inner;

    if (data != NULL) {
        gWaypointPaths->count = *(s16 *)data;
        source = (u8 *)data + 2;
        gWaypointPaths->paths = heapAlloc((gWaypointPaths->count + 1) * sizeof(WaypointPath));
        entry = gWaypointPaths->paths;
        for (outer = 0; outer < gWaypointPaths->count; outer++) {
            entry->count = *(s16 *)source;
            next = source + 2;
            for (inner = 0; inner < entry->count; inner++) {
                if (inner == 0) {
                    entry->nodes = heapAlloc(entry->count * sizeof(WaypointNode));
                    destination = entry->nodes;
                } else {
                    destination++;
                }
                *destination = *(WaypointNode *)next;
                next += sizeof(WaypointNode);
            }
            source = next;
            entry++;
        }
    } else {
        gWaypointPaths->count = 0;
    }
}

