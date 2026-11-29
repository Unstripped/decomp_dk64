#ifndef BOSS_H
#define BOSS_H
#include "actor.h"

enum BossScriptOp {
    BOSS_OP_CHASE = 35,
    BOSS_OP_DEFEATED = 55,
    BOSS_OP_GOTO_WAYPOINT = 65,
    BOSS_OP_PATROL = 66,
    BOSS_OP_TELEPORT = 73,
    BOSS_OP_TELEPORT_RANDOM = 74,
    BOSS_OP_NEXT_WAYPOINT = 75,
    BOSS_OP_FARTHEST_WAYPOINT = 76,
    BOSS_OP_LOOP_MARK = 79,
    BOSS_OP_LOOP = 80,
    BOSS_OP_SCRIPT_START = 81,
    BOSS_OP_WAIT_GROUND = 82,
    BOSS_OP_WAIT_SIGNAL = 83,
    BOSS_OP_WAIT_FLAG = 84,
    BOSS_OP_WAIT_FRAMES = 85,
    BOSS_OP_SHOW = 88,
    BOSS_OP_HIDE = 89,
    BOSS_OP_ATTACH_RESOURCE = 90,
    BOSS_OP_SET_TYPE_BYTE = 92,
    BOSS_OP_SET_SPEED = 93,
    BOSS_OP_END_CUTSCENE = 94,
    BOSS_OP_CAM_PATH = 95,
    BOSS_OP_SET_VAR = 98,
    BOSS_OP_COUNT_DOWN = 99,
    BOSS_OP_SET_BYTE_VAR = 100,
    BOSS_OP_SET_TIMER = 101,
    BOSS_OP_LOOP_IF_FLAG = 102,
    BOSS_OP_RANDOM_WAYPOINT = 103,
    BOSS_OP_CLEAR_FLAG = 104,
    BOSS_OP_SET_FLAG = 105,
    BOSS_OP_HALT = 106,
    BOSS_OP_START_ROUND = 108,
    BOSS_OP_NOP = 109
};

enum BossHoldStep {
    BOSS_HOLD_LOAD = 0,
    BOSS_HOLD_COUNT = 1
};

// Boss script component (actor component 2, Actor+0x178): per-phase opcode script position.
typedef struct BossScriptState {
    /* 0x00 */ Actor *linkedActor;
    /* 0x04 */ s16 unk4;
    /* 0x06 */ char pad6[2];
    /* 0x08 */ s16 vars[5];
    union {
        /* 0x12 */ u16 flags;      // bit 0 per boss: Army Dillo cannon side, round boss round started, Pufftoss phase 4 taken
        /* 0x12 */ u16 stagesDone; // K. Rool Tiny phase: stages finished 0..3 (flags 0x51..0x53), the active minion's bit index
    };
    /* 0x14 */ u8 phase;
    /* 0x15 */ u8 scriptPos;
    /* 0x16 */ u8 loopPos;
    /* 0x17 */ u8 pad17;
    union {
        /* 0x18 */ u8 byteVars[8];
        struct {
            /* 0x18 */ u8 pad18[4];
            /* 0x1C */ struct GfSndState *sndHandle; // Pufftoss voice handle (bossPufftossStep: n_alSndpStop/n_alSndpPlay)
        };
    };
} BossScriptState;

#endif
