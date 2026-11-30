#ifndef ARCADE_H
#define ARCADE_H

#include "common.h"

enum ArcadeStage {
    ARCADE_STAGE_NONE = 0,
    ARCADE_STAGE_BARRELS = 1,
    ARCADE_STAGE_RIVETS = 2,
    ARCADE_STAGE_LIFTS = 3,
    ARCADE_STAGE_CONVEYORS = 4
};

enum ArcadeScreenMode {
    ARCADE_SCREEN_TITLE = 0,
    ARCADE_SCREEN_INTRO = 1,
    ARCADE_SCREEN_HOW_HIGH = 2,
    ARCADE_SCREEN_NAME_ENTRY = 3,
    ARCADE_SCREEN_PAUSE = 4,
    ARCADE_SCREEN_PLAY = 5
};

// Types shared by the arcade overlay (ovl08): 0.c (game code) and E220.c (sprite pixels and
// entity templates).

enum ArcadePlayerState {
    ARCADE_PLAYER_WAIT = 0,
    ARCADE_PLAYER_WALK = 2,
    ARCADE_PLAYER_JUMP = 3,
    ARCADE_PLAYER_LAND = 4,
    ARCADE_PLAYER_CLIMB = 5,
    ARCADE_PLAYER_DEAD = 8
};

enum ArcadeOilFireState {
    ARCADE_OIL_FIRE_BURN = 2,
    ARCADE_OIL_FIRE_FLARE = 3
};

enum ArcadeKongState {
    ARCADE_KONG_ACTIVE = 2,
    ARCADE_KONG_CLIMB_AWAY = 5,
    ARCADE_KONG_DEFEATED = 8,
    ARCADE_KONG_GRAB_BARREL = 9,
    ARCADE_KONG_HOLD_BARREL = 10,
    ARCADE_KONG_DROP_BARREL = 11,
    ARCADE_KONG_STOMP = 12
};

enum ArcadeHammerState {
    ARCADE_HAMMER_GROUND = 0,
    ARCADE_HAMMER_HELD = 2
};

enum ArcadeFireballState {
    ARCADE_FIREBALL_WALK = 2,
    ARCADE_FIREBALL_FALL = 3,
    ARCADE_FIREBALL_LADDER_DOWN = 5,
    ARCADE_FIREBALL_LADDER_UP = 6
};

enum ArcadeEntityType {
    ARCADE_ENTITY_FREE = 0,
    ARCADE_ENTITY_BARREL = 1,
    ARCADE_ENTITY_FIREBALL = 2,
    ARCADE_ENTITY_SPRING = 3,
    ARCADE_ENTITY_CEMENT_PAN = 4,
    ARCADE_ENTITY_BONUS_ITEM = 5,
    ARCADE_ENTITY_HAMMER = 6,
    ARCADE_ENTITY_HAMMER_SMASH = 7,
    ARCADE_ENTITY_KONG_HEAD = 8,
    ARCADE_ENTITY_NAME_CURSOR = 9,
    ARCADE_ENTITY_BARREL_STACK = 10,
    ARCADE_ENTITY_RIVET = 11,
    ARCADE_ENTITY_RETRACTABLE_LADDER = 12,
    ARCADE_ENTITY_PLAYER = 13,
    ARCADE_ENTITY_BONUS_BOX = 14,
    ARCADE_ENTITY_KONG_STARS = 15,
    ARCADE_ENTITY_OIL_DRUM = 16,
    ARCADE_ENTITY_LIFT_MOTOR = 17,
    ARCADE_ENTITY_CONVEYOR_PULLEY = 18,
    ARCADE_ENTITY_OIL_FIRE = 19,
    ARCADE_ENTITY_SCORE_POPUP = 20,
    ARCADE_ENTITY_KONG_INTRO = 21,
    ARCADE_ENTITY_KONG_STAGE1 = 22,
    ARCADE_ENTITY_KONG_STAGE2 = 23,
    ARCADE_ENTITY_KONG_STAGE3 = 24,
    ARCADE_ENTITY_KONG_STAGE4 = 25,
    ARCADE_ENTITY_PAULINE_UPPER = 26,
    ARCADE_ENTITY_PAULINE_LOWER = 27,
    ARCADE_ENTITY_PANEL_TILE = 28,
    ARCADE_ENTITY_HELP_BUBBLE = 29,
    ARCADE_ENTITY_COIN = 30
};

enum ArcadeBarrelState {
    ARCADE_BARREL_WAIT = 0,
    ARCADE_BARREL_HELD = 1,
    ARCADE_BARREL_ROLL = 2,
    ARCADE_BARREL_FALL = 3,
    ARCADE_BARREL_LADDER = 5,
    ARCADE_BARREL_BOUNCE = 7
};

// One Donkey Kong arcade entity (gArcadeEntities[80]; templates gArcadePlayerTemplate..gArcadeBarrelStackTemplate in E220.c); 0x20 bytes.
typedef struct ArcadeEntity {
    /* 0x00 */ f32 x;
    /* 0x04 */ f32 y;
    /* 0x08 */ f32 vx;
    /* 0x0C */ f32 vy;
    /* 0x10 */ f32 animTimer;
    /* 0x14 */ void *sprite;
    /* 0x18 */ u8 type;
    /* 0x19 */ u8 state;
    /* 0x1A */ u8 facing; // bit0: texture S flip (barrels: set = rolling left, vx = 1 - 2 * facing); bit1: player last moved right
    /* 0x1B */ u8 flipY; // texture T flip (arcadeRenderEntity)
    /* 0x1C */ u8 param; // per-type: rank, spawn index, timer or flag bits
    /* 0x1D */ u8 param2; // per-type: jump start y, linked entity index, name-entry cursor
    /* 0x1E */ u8 width; // sprite texture width (arcadeRenderEntity)
    /* 0x1F */ u8 height; // sprite texture height
} ArcadeEntity;

#endif
