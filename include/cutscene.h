#ifndef CUTSCENE_H
#define CUTSCENE_H

#include "common.h"
#include "actor.h"

enum CsCmdOp {
    CS_CMD_ROT_ADD = 0,
    CS_CMD_STATE_BYTE_SET = 1,
    CS_CMD_PATH_SPEED_SET = 2,
    CS_CMD_TIMER_SET = 3,
    CS_CMD_PATH_STEP = 4,
    CS_CMD_MODEL_STATE_BYTE_SET = 5,
    CS_CMD_VAR_SET = 6,
    CS_CMD_TABLE_CALL = 7,
    CS_CMD_POS_ADD = 8,
    CS_CMD_SNAP_TO_GROUND = 9,
    CS_CMD_PUSH_MODE_SET = 10,
    CS_CMD_PUSH_MIN_SET = 11,
    CS_CMD_PUSH_MAX_SET = 12,
    CS_CMD_PUSH_ARC_SET = 13,
    CS_CMD_SFX_SOURCE_START = 14,
    CS_CMD_SFX_PLAY = 15,
    CS_CMD_SFX_SOURCE_FREE = 16,
    CS_CMD_ANIM_START = 17,
    CS_CMD_ANIM_STOP = 18,
    CS_CMD_ANIM_TIME_CLEAR = 19,
    CS_CMD_ANIM_SPEED_SET = 20,
    CS_CMD_ANIM_DIRECTION_SET = 21,
    CS_CMD_ANIM_LOOP_MODE_SET = 22,
    CS_CMD_ANIM_FRAME_RESET = 23,
    CS_CMD_ANIM_MOTION_FLAGS_SET = 24,
    CS_CMD_PLAYER_QUEUE_STATE = 25,
    CS_CMD_ANIM_TIME_SET = 26,
    CS_CMD_POS_FROM_MODEL_NODE = 27,
    CS_CMD_MODEL_STATE_BYTE_ADD = 28,
    CS_CMD_POS_SET = 29,
    CS_CMD_ROT_SET = 30,
    CS_CMD_PATH_LOOP_MODE_SET = 31,
    CS_CMD_PATH_DIRECTION_SET = 32,
    CS_CMD_PATH_LOOP_LIMIT_SET = 33,
    CS_CMD_PATH_START = 34,
    CS_CMD_PATH_FREE = 35,
    CS_CMD_PATH_ACTIVE_SET = 36,
    CS_CMD_CAM_PATH_START = 37,
    CS_CMD_UPDATE_MODE_SET = 38,
    CS_CMD_NODE_ANIM_MODE_SET = 39,
    CS_CMD_NODE_FRAME_SET = 40,
    CS_CMD_CAM_SHAKE = 41,
    CS_CMD_PUSH_BOTH_SIDES_SET = 42,
    CS_CMD_DISTANCE_OVERRIDE_SET = 43,
    CS_CMD_PLAYER_DEST_POINT = 44,
    CS_CMD_ATTACHED_ACTORS_ALPHA_SET = 45,
    CS_CMD_MAP_CHUNK_ENABLED_SET = 46,
    CS_CMD_DEMO_PLAYBACK_START = 47,
    CS_CMD_MAP_TRANSITION = 48,
    CS_CMD_MAP_SAVE_SLOT_TRANSITION = 49,
    CS_CMD_MAP_EXIT_CURRENT = 50,
    CS_CMD_MAP_OFFSET_TARGET_SET = 51,
    CS_CMD_MAP_OFFSET_TARGET_ADD = 52,
    CS_CMD_ACTOR_TYPE_SCALE_FADE = 53,
    CS_CMD_ACTOR_TYPE_ALPHA_SET = 54,
    CS_CMD_PLAYER_FORCED_CONTACT = 55,
    CS_CMD_MAP_PORTAL_ENABLED_SET = 56,
    CS_CMD_FLOOR_GRABBABLE_SET = 57,
    CS_CMD_PLAYER_FLAGS_CLEAR = 59,
    CS_CMD_CAM_PATH_ACTOR_DESPAWN = 60,
    CS_CMD_COLLISION_REBUILD_MODE_SET = 61,
    CS_CMD_DEFERRED_PUSH_SET = 62,
    CS_CMD_CONTACT_CALLBACKS_SET = 63,
    CS_CMD_PAUSE_FLAGS_SET = 64,
    CS_CMD_GROUND_UPDATE = 65,
    CS_CMD_NODE_SCROLL_SPEED_SET = 66,
    CS_CMD_RIDER_DRIFT_SET = 67,
    CS_CMD_SHAKE_RADIUS_SET = 68,
    CS_CMD_ALPHA_FADE_SET = 69,
    CS_CMD_COLLISION_ENABLED_SET = 70,
    CS_CMD_FLOOR_ENABLED_SET = 71,
    CS_CMD_SFX_SOURCE_VOLUME_PAN = 72,
    CS_CMD_PLAYER_EVENT = 73,
    CS_CMD_DISABLED_PART_UPDATE = 74,
    CS_CMD_PROX_PATH_ENABLED_SET = 75,
    CS_CMD_ANIM_SPEED_ADD = 76,
    CS_CMD_MODEL_SPAWN = 77,
    CS_CMD_EFFECT_AT_MODEL_NODE = 78,
    CS_CMD_TRACKED_MODEL_ADD = 79,
    CS_CMD_SPAWN_POS_FROM_MODEL_NODE = 80,
    CS_CMD_GRID_MOVE_NODE = 81,
    CS_CMD_MODEL_UPDATE_MODE_SET = 84,
    CS_CMD_MAP_OFFSET_ENABLED_SET = 85,
    CS_CMD_SPAWN_NODE_SPAWN = 86,
    CS_CMD_LIGHT_COLOR_ADD = 87,
    CS_CMD_MAP_SLOT_RECORD_SET = 88,
    CS_CMD_SPAWN_NODE_STATE_SET = 89,
    CS_CMD_COLLISION_REBUILD_RADIUS_SET = 90,
    CS_CMD_PLAYER_RESPAWN = 91,
    CS_CMD_ZONE_ENTRY_DISABLED_SET = 92,
    CS_CMD_TRANSITION_FADE_SET = 93,
    CS_CMD_ACTOR_MESSAGE_SEND = 94,
    CS_CMD_PLAYER_FLAGS_SET = 95,
    CS_CMD_LIGHT_KEYFRAME_SET = 96,
    CS_CMD_SFX_CHANNEL_ALLOCATE = 97,
    CS_CMD_LIGHT_INDEX_SET = 98,
    CS_CMD_WEATHER_MODE_SET = 99,
    CS_CMD_WEATHER_STOP = 100,
    CS_CMD_STATE_BYTE_ADD = 101,
    CS_CMD_COUNTDOWN_SPAWN = 102,
    CS_CMD_COUNTDOWN_START = 103,
    CS_CMD_COUNTDOWN_DESPAWN = 104,
    CS_CMD_WATER_LEVEL_SET = 105,
    CS_CMD_WATER_LEVEL_ADD = 106,
    CS_CMD_SAVE_FLAG_SET = 107,
    CS_CMD_MODEL_SKIP_LIST_ADD = 108,
    CS_CMD_SCALE_XZ_SET = 109,
    CS_CMD_CAM_GLOBAL_PATHS_SET = 110,
    CS_CMD_SFX_CHANNEL_STOP = 111,
    CS_CMD_SEQ_CHANNEL_VOLUME_SET = 112,
    CS_CMD_SFX_CHANNEL_TEMPO_SET = 113,
    CS_CMD_ACTOR_LIST_STATE_SET = 114,
    CS_CMD_PLAYER_CALLBACK_PARAMS_SET = 115,
    CS_CMD_MODEL_FLAGS_SET = 116,
    CS_CMD_VOLUME_TRIGGER_ENABLED_SET = 117,
    CS_CMD_ATTACHED_ACTORS_DAMAGE = 118,
    CS_CMD_ANIM_SCALE_MODE_SET = 119,
    CS_CMD_PLAYER_SAVED_POS_FROM_NODE = 120,
    CS_CMD_TEMP_FLAG_SET = 121,
    CS_CMD_WATER_ALPHA_SET = 122,
    CS_CMD_VOLUME_TRIGGER_TO_NODE = 123,
    CS_CMD_SFX_NODE_SET = 124,
    CS_CMD_SFX_SOURCE_START_AT_NODE = 125,
    CS_CMD_SFX_PLAY_AT_NODE = 126,
    CS_CMD_PROX_PATH_END_BEHAVIOR_SET = 127,
    CS_CMD_SAVE_PLAYER_DATA = 128,
    CS_CMD_FLAG_BIT_SET = 129,
    CS_CMD_FLAG_BIT_CLEAR = 130,
    CS_CMD_SLOT_QUEUE_DISPLAY_MODE_SET = 131,
    CS_CMD_GLOBAL_SAVE_FLAG_SET = 132,
    CS_CMD_MAP_RESOLVE_NODE_ASSETS = 133,
    CS_CMD_MAP_THROW_HELD_SAVE_SLOT = 134,
    CS_CMD_MAP_EXIT_TO_PREVIOUS = 135,
    CS_CMD_GLOBAL_CS_FLAGS_SET = 136,
    CS_CMD_GLOBAL_CS_FLAGS_CLEAR = 137,
    CS_CMD_ACTOR_TYPE_MESSAGE_SEND = 138,
    CS_CMD_PLAYER_FLAGS2_CLEAR = 139,
    CS_CMD_PLAYER_FLAGS2_SET = 140,
    CS_CMD_MAP_WORLD_OR_LOBBY = 141,
    CS_CMD_BOX_BUFFER_FREE = 142,
    CS_CMD_TRI_BUFFER_RELEASE = 143,
    CS_CMD_INVULNERABLE_SET = 144,
    CS_CMD_PLAYER_SPEED_SET = 145,
    CS_CMD_PLAYER_FORCE_REVERT = 146,
    CS_CMD_CAM_ZONE_WEIGHT_SET = 147,
    CS_CMD_SPAWN_NODE_RESET = 148,
    CS_CMD_CAM_PATH_LOCK = 149,
    CS_CMD_SCRIPT_FLAG_SET = 150
};

// Cutscene script command: 16-bit opcode followed by three s16 parameters.
typedef struct CsCmd {
    /* 0x0 */ u16 op;
    /* 0x2 */ s16 a;
    /* 0x4 */ s16 b;
    /* 0x6 */ s16 c;
} CsCmd;

enum CsCondOp {
    CS_COND_ALWAYS = 0,
    CS_COND_STATE_BYTE_EQ = 1,
    CS_COND_PLAYER_STANDING_ON = 2,
    CS_COND_TIMER_EQ = 4,
    CS_COND_PREV_ROT_COMPARE = 5,
    CS_COND_TABLE_CALL = 6,
    CS_COND_VAR_COMPARE = 7,
    CS_COND_PUSH_CONTACT = 8,
    CS_COND_PUSH_INPUT = 9,
    CS_COND_PLAYER_ON_DYNAMIC_FLOOR = 10,
    CS_COND_PLAYER_AT_NODE = 11,
    CS_COND_MOVED = 12,
    CS_COND_PLAYER_STANDING_ON_PART = 13,
    CS_COND_ON_SCREEN_NEAR_PLAYER = 14,
    CS_COND_PATH_ACTIVE = 15,
    CS_COND_HIT_BY_CLASS = 16,
    CS_COND_ACTOR_STANDING_ON = 17,
    CS_COND_ACTOR_STANDING_ON_PART = 18,
    CS_COND_PLAYER_NEAR = 19,
    CS_COND_ACTOR_PART_COUNT = 20,
    CS_COND_ANIM_ACTIVE = 21,
    CS_COND_PAUSE_FLAGS = 22,
    CS_COND_PLAYER_STATE = 23,
    CS_COND_HIT_BY_ACTOR_TYPE = 24,
    CS_COND_PLAYER_ACTOR_TYPE = 25,
    CS_COND_PLAYER_SIZE_MODE = 26,
    CS_COND_PLAYER_SIZE_CHANGED = 27,
    CS_COND_ANIM_SPEED_COMPARE = 28,
    CS_COND_STATE_BYTE_COMPARE = 29,
    CS_COND_SPAWN_NODE_HAS_ACTOR = 30,
    CS_COND_NEVER = 31,
    CS_COND_PLAYER_CAM_NEAR = 32,
    CS_COND_PLAYER_SUBSTATE = 33,
    CS_COND_COLLECTED = 34,
    CS_COND_CAM_PATH_RUNNING = 35,
    CS_COND_SPAWN_NODE_STATE = 36,
    CS_COND_SLAM_LEVEL = 37,
    CS_COND_PLAYER_FLAGS = 38,
    CS_COND_PLAYER_PREV_FLAGS = 39,
    CS_COND_FIRST_UPDATE = 40,
    CS_COND_SPAWN_NODE_NEAR = 41,
    CS_COND_COUNTDOWN_EXPIRED = 42,
    CS_COND_COUNTDOWN_ACTIVE = 43,
    CS_COND_ACTOR_ID_ACTIVE = 44,
    CS_COND_SAVE_FLAG = 45,
    CS_COND_ACTOR_LIST_STATE = 46,
    CS_COND_SPAWN_NODE_COOLDOWN = 47,
    CS_COND_FLOOR_SLOPE = 48,
    CS_COND_MODEL_STATE_BYTE_EQ = 49,
    CS_COND_PREVIOUS_MAP = 50,
    CS_COND_PLAYER_ANIM_PROGRESS = 51,
    CS_COND_MOVE_LEVEL = 52,
    CS_COND_FLOOR_SURFACE = 53,
    CS_COND_TEMP_FLAG = 54,
    CS_COND_ANIM_KEY = 55,
    CS_COND_PLAYER_IS_KONG = 56,
    CS_COND_PLAYER_INTERACTION = 57,
    CS_COND_FLAG_BIT = 58,
    CS_COND_GLOBAL_SAVE_FLAG = 59,
    CS_COND_CAM_CHUNK = 60,
    CS_COND_SCRIPT_FLAG = 61
};

// Cutscene script condition (CsNode.unk2, csCondEval): opcode (bit 15 negates the result) and three
// s16 arguments. Same layout as CsCmd; csCondEval indexes the arguments, which gives its compares
// the field-first `bne` operand order of the target (CsCmd's named fields do not).
typedef struct CsCond {
    /* 0x0 */ s16 op;
    /* 0x2 */ s16 arg[3];
} CsCond;

enum CsUpdateMode {
    CS_UPDATE_VISIBLE = 0,
    CS_UPDATE_ALWAYS = 1,
    CS_UPDATE_NEVER = 2,
    CS_UPDATE_NEAR_EYE = 3,
    CS_UPDATE_VISIBLE_NEAR_EYE = 4,
    CS_UPDATE_QUEUED = 5,
    CS_UPDATE_NEAR_PLAYER = 6
};

enum CsPushMode {
    CS_PUSH_NONE = 0,
    CS_PUSH_SLIDE = 1,
    CS_PUSH_ROTATE = 2
};

enum CsPushInput {
    CS_PUSH_INPUT_NONE = 0,
    CS_PUSH_INPUT_FORWARD = 1,
    CS_PUSH_INPUT_BACKWARD = 2
};

enum CollisionRebuildMode {
    COLLISION_REBUILD_ALWAYS = 0,
    COLLISION_REBUILD_PLAYER_NEAR_XZ = 1,
    COLLISION_REBUILD_PLAYER_IN_BOX = 2,
    COLLISION_REBUILD_ACTOR_IN_RADIUS = 3,
    COLLISION_REBUILD_PLAYER_IN_RADIUS = 4
};

// Per-model cutscene playback state (ModelSlot.unk7C: heapAlloc(0xA4) + csStateInit, 42630.c). csStateUpdate hands the
// same pointer to csCmdExec (gCsCmdTable handlers) and csCondEval (gCsCondTable handlers, 478F0.c).
typedef struct CsState {
    /* 0x00 */ void *data; // heap block (csStateFree heapFree()s it)
    /* 0x04 */ u32 alphaStepFrame;
    /* 0x08 */ f32 riderDriftX;
    /* 0x0C */ f32 riderDriftZ;
    /* 0x10 */ s16 sfxSources[2];
    /* 0x14 */ f32 vars[8];
    /* 0x34 */ f32 rotYDelta;
    /* 0x38 */ s32 pathHandle;
    /* 0x3C */ f32 unk3C;
    /* 0x40 */ s16 unk40[2];
    /* 0x44 */ s16 timers[2]; // countdown timers: set by a cutscene command, decremented while non-zero (42630)
    /* 0x48 */ u8 stateBytes[3]; // read and written as bytes (478F0 csCmdBeatSyncAnimation: [0] == 2, csCmdLightPulse: [1] = 1 near the end)
    /* 0x4B */ u8 nextStateBytes[3]; // next unk48: csStateTickTimers copies unk48 in, csStateEndUpdate copies it back
    /* 0x4E */ u8 transformChanged; // set when csStateUpdate moved the model, cleared each tick
    /* 0x4F */ u8 floorGrabbable;
    /* 0x50 */ u8 pushMode;
    /* 0x51 */ u8 pushContact;
    /* 0x52 */ u8 pushInput;
    /* 0x53 */ u8 prevPushInput;
    /* 0x54 */ u8 updateMode;
    /* 0x55 */ u8 pad55[3];
    union {
        /* 0x58 */ s32 updateRangeSq;    // update modes 3/4/6: squared range to the nearest player (csSetObjectTrackParam, modelPendingQueueInsert)
        /* 0x58 */ s32 queueKey; // update mode 5: key of its model pending queue entry (csSetObjectTrackParam, modelPendingQueueInsert)
    };
    /* 0x5C */ u8 hitId;
    /* 0x5D */ u8 unk5D;
    /* 0x5E */ u16 hitActorType;
    /* 0x60 */ u8 alphaOverride;
    /* 0x61 */ u8 pad61;
    /* 0x62 */ s16 alphaTarget;
    /* 0x64 */ s16 alpha;
    /* 0x66 */ u8 alphaStep;
    /* 0x67 */ u8 collisionRebuildMode;
    /* 0x68 */ s16 collisionRebuildRadiusX;
    /* 0x6A */ s16 collisionRebuildRadiusY;
    /* 0x6C */ s16 collisionRebuildRadiusZ;
    /* 0x6E */ u8 contactCallbacks;
    /* 0x6F */ u8 deferredPush;
    /* 0x70 */ u8 collisionEnabled;
    /* 0x71 */ u8 floorEnabled;
    /* 0x72 */ u8 pad72[2];
    /* 0x74 */ f32 pushSpeed;
    /* 0x78 */ f32 pushSpeedMax;
    /* 0x7C */ f32 pushAccel;
    /* 0x80 */ s16 pushMinX;
    /* 0x82 */ s16 pushMinZ;
    /* 0x84 */ s16 pushMaxX;
    /* 0x86 */ s16 pushMaxZ;
    /* 0x88 */ s16 pushArcMin;
    /* 0x8A */ s16 pushArcMax;
    /* 0x8C */ f32 pushDirX;
    /* 0x90 */ f32 pushDirZ;
    /* 0x94 */ Actor *camPathActor;
    /* 0x98 */ s16 lightYOffset;
    /* 0x9A */ u8 runFlags;
    /* 0x9B */ u8 modelFlags;
    /* 0x9C */ s16 unk9C;
    /* 0x9E */ u8 pad9E[2];
    /* 0xA0 */ struct CsNode *nodes;
} CsState; // size = 0xA4

typedef struct CsPlayer {
    /* 0x0 */ u8 pad0[4];
    /* 0x4 */ Actor *unk4;
} CsPlayer;

// Cutscene command handler (table gCsCmdTable, indexed by the command's a field).
typedef void (*CsCmdFunc)(CsState *, s16, s16, s16);

// Cutscene condition/command list node (one script step).
typedef struct CsNode {
    /* 0x00 */ u8 condCount;
    /* 0x01 */ u8 pad1;
    /* 0x02 */ CsCond conds[5];
    /* 0x2A */ u8 cmdCount;
    /* 0x2B */ u8 pad2B;
    /* 0x2C */ CsCmd cmds[4];
    /* 0x4C */ struct CsNode *next;
} CsNode; // size = 0x50

// Countdown state of the cutscene countdown command (csCmdCountdownTimer, 478F0; heapAlloc(0x20) into
// CsState.data), drawn by 90D80's renderHitCounterHUD/renderCountdownTimerHUD callbacks.
typedef struct CsCountdown {
    /* 0x00 */ u64 last;
    /* 0x08 */ s64 duration;
    /* 0x10 */ s64 left;
    /* 0x18 */ s64 fired;
} CsCountdown; // size = 0x20

#endif
