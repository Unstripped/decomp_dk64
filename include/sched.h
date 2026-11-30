#ifndef SCHED_H
#define SCHED_H

#include "common.h"

enum SchedMessage {
    SCHED_MSG_RETRACE = 666,
    SCHED_MSG_RSP_DONE = 667,
    SCHED_MSG_RDP_DONE = 668,
    SCHED_MSG_START_AUDIO_OR_YIELD = 670,
    SCHED_MSG_AUDIO_TIMER = 671
};

// Scheduler task / client node (0x5C bytes)
typedef struct TaskNode {
    /* 0x00 */ struct TaskNode *next;
    /* 0x04 */ s32 state;
    /* 0x08 */ u32 flags;
    /* 0x0C */ void *framebuffer;
    /* 0x10 */ OSTask task;
    /* 0x50 */ struct SchedClient *client;
    /* 0x54 */ OSMesgQueue *msgQ;
    /* 0x58 */ OSMesg msg;
} TaskNode;

// Scheduler client registration (0x10 bytes), linked from SchedStruct.clientList
typedef struct SchedClient {
    /* 0x00 */ struct SchedClient *next;
    /* 0x04 */ OSMesgQueue *msgQ;
    /* 0x08 */ s32 id;
    /* 0x0C */ s32 kind;
} SchedClient;

// Scheduler context (0x298 bytes)
typedef struct SchedStruct {
    /* 0x000 */ OSMesgQueue interruptQ;
    /* 0x018 */ OSMesg intMsgs[16];
    /* 0x058 */ OSMesgQueue cmdQ;
    /* 0x070 */ OSMesg cmdMsgs[16];
    /* 0x0B0 */ OSThread thread;
    /* 0x260 */ SchedClient *clientList;
    /* 0x264 */ TaskNode *audioListHead;
    /* 0x268 */ TaskNode *gfxListHead;
    /* 0x26C */ TaskNode *audioListTail;
    /* 0x270 */ TaskNode *gfxListTail;
    /* 0x274 */ TaskNode *curRSPTask;
    /* 0x278 */ TaskNode *curRDPTask;
    /* 0x27C */ u32 frameCount;
    /* 0x280 */ u32 tickCount;
    /* 0x284 */ s32 retraceCount; // retraces since boot, incremented by the scheduler thread; polled by frameTimingUpdate
    /* 0x288 */ u64 rdpStartTime;
    /* 0x290 */ u64 rspGfxStartTime;
} SchedStruct;

// Scheduler config copied in schedCreate (0xC bytes)
typedef struct {
    s32 unk0;
    s32 unk4;
    s32 unk8;
} SchedConfig;

enum RumblePakState {
    RUMBLE_PAK_NONE = 0,
    RUMBLE_PAK_READY = 1,
    RUMBLE_PAK_WRONG_DEVICE = 2,
    RUMBLE_PAK_FAILED = 3
};

// Rumble-pak state struct (0x14 bytes each), array at gRumbleInfo
typedef struct {
    /* 0x00 */ s32 pakState;
    /* 0x04 */ u8 motorOn;
    /* 0x05 */ u8 intensity;
    /* 0x06 */ u8 pad06[2];
    /* 0x08 */ u32 pwmAccum;
    /* 0x0C */ s32 duration;
    /* 0x10 */ u16 heat;
    /* 0x12 */ u8 overheated;
    /* 0x13 */ u8 pad13;
} RumbleInfo;

struct Actor;

// Player struct array (stride 0x2F0) pointed to by gPlayerSlots
// Health HUD state block (PlayerStruct.healthHud, healthHudReset in 10D2D0.c).
typedef struct HealthHudInit {
    /* 0x0 */ f32 unk0;
    /* 0x4 */ s16 reveal;
    /* 0x6 */ s16 flags;
    /* 0x8 */ u8 mode;
    /* 0x9 */ u8 unk9;
    /* 0xA */ u8 unkA;
} HealthHudInit; // size = 0xC

enum PlayerSizeMode {
    PLAYER_SIZE_SMALL = 0,
    PLAYER_SIZE_NORMAL = 1,
    PLAYER_SIZE_LARGE = 2
};

enum PlayerCallbackId {
    PLAYER_CALLBACK_HAZARD_SURFACE_DAMAGE = 0,
    PLAYER_CALLBACK_WATER_JUMP = 1,
    PLAYER_CALLBACK_SWIM_EXIT = 2,
    PLAYER_CALLBACK_HOLD_PICKUP = 3,
    PLAYER_CALLBACK_FIRST_PERSON = 5,
    PLAYER_CALLBACK_FAIRY_CAMERA = 6,
    PLAYER_CALLBACK_FIRST_PERSON_SWIM = 7,
    PLAYER_CALLBACK_FAIRY_CAMERA_SWIM = 8,
    PLAYER_CALLBACK_LEDGE_HANG = 10,
    PLAYER_CALLBACK_MAP_PATH_HANG = 11,
    PLAYER_CALLBACK_SWING_HANG = 12,
    PLAYER_CALLBACK_PATH_EXIT_JUMP = 13,
    PLAYER_CALLBACK_HIT = 14,
    PLAYER_CALLBACK_AIR_ATTACK = 15,
    PLAYER_CALLBACK_BOUNCE = 16,
    PLAYER_CALLBACK_RUN_ATTACK = 19,
    PLAYER_CALLBACK_LAUNCH_WAIT = 22,
    PLAYER_CALLBACK_LAUNCH = 23,
    PLAYER_CALLBACK_UNDERWATER_SWIM = 24,
    PLAYER_CALLBACK_LOCK_MOVEMENT = 25,
    PLAYER_CALLBACK_WARP_PAD = 28,
    PLAYER_CALLBACK_WARP_FADE = 29,
    PLAYER_CALLBACK_WARP_SHRINK = 30,
    PLAYER_CALLBACK_BOOSTED_JUMP = 32,
    PLAYER_CALLBACK_SLOPE_SLIDE = 33,
    PLAYER_CALLBACK_SLOPE_SLIDE_BACKWARD = 34,
    PLAYER_CALLBACK_CROUCH_EXIT = 36,
    PLAYER_CALLBACK_STATUS_EFFECT = 39,
    PLAYER_CALLBACK_LIGHT_HIT = 43,
    PLAYER_CALLBACK_LONG_FALL = 44,
    PLAYER_CALLBACK_FELL_OUT = 45,
    PLAYER_CALLBACK_DAMAGE = 46,
    PLAYER_CALLBACK_PARAM_DAMAGE = 47,
    PLAYER_CALLBACK_HEAVY_DAMAGE = 48,
    PLAYER_CALLBACK_HIT_BY_LARGER = 49,
    PLAYER_CALLBACK_FALL_DAMAGE = 53,
    PLAYER_CALLBACK_REVERT_KONG = 59,
    PLAYER_CALLBACK_BLOCK_LOWER = 60,
    PLAYER_CALLBACK_ENTER_WATER = 61,
    PLAYER_CALLBACK_DIVE = 62,
    PLAYER_CALLBACK_HAZARD_FLOOR_CONTACT = 63,
    PLAYER_CALLBACK_PLAY_INSTRUMENT = 83,
    PLAYER_CALLBACK_FAIRY_REWARD = 88,
    PLAYER_CALLBACK_SHRINK_TO_SAVED_POINT = 89,
    PLAYER_CALLBACK_GROW_AT_SAVED_POINT = 90,
    PLAYER_CALLBACK_MP_ELIMINATED = 91,
    PLAYER_CALLBACK_BLOCK_ALL = 92
};

typedef struct {
    /* 0x000 */ u8 active;
    /* 0x001 */ u8 pad1[3];
    /* 0x004 */ struct Actor *actor;
    /* 0x008 */ Mtx viewMtx[2];
    /* 0x088 */ Mtx projMtx[2];
    /* 0x108 */ Mtx bgMtx[2]; // per-buffer sky quad matrix (gfxDrawBackgroundQuad)
    /* 0x188 */ u16 perspNorm;
    /* 0x18A */ u8 pad18A[0x190 - 0x18A];
    /* 0x190 */ LookAt lookAt[2]; // per-buffer guLookAtHilite output (gSPLookAtX/Y)
    /* 0x1D0 */ Hilite hilite[2]; // per-buffer specular highlight tile offsets
    /* 0x1F0 */ Gfx hiliteDl[2][2]; // per-buffer segment-5 display list (gDPSetHilite1Tile)
    /* 0x210 */ f32 camX;
    /* 0x214 */ f32 camY;
    /* 0x218 */ f32 camZ;
    /* 0x21C */ f32 eyeX;
    /* 0x220 */ f32 eyeY;
    /* 0x224 */ f32 eyeZ;
    /* 0x228 */ f32 focusX;
    /* 0x22C */ f32 focusY;
    /* 0x230 */ f32 focusZ;
    /* 0x234 */ f32 eyeFocusX;
    /* 0x238 */ f32 eyeFocusY;
    /* 0x23C */ f32 eyeFocusZ;
    /* 0x240 */ f32 upX;
    /* 0x244 */ f32 upY;
    /* 0x248 */ f32 upZ;
    /* 0x24C */ f32 camWaterY;
    /* 0x250 */ Vp viewport[2];
    s16 rect[4];
    s16 rectWidth;
    s16 rectHeight;
    /* 0x27C */ f32 fov;
    /* 0x280 */ f32 aspect;
    /* 0x284 */ f32 nearClip;
    /* 0x288 */ f32 farClip;
    /* 0x28C */ f32 prevFov;
    /* 0x290 */ s16 camChunk;
    /* 0x292 */ u8 pad292[2];
    /* 0x294 */ OSContPad *contPad;
    /* 0x298 */ u16 *pressedButtonsPtr;
    s16 queuedState;
    u8 pad29E[2];
    struct Actor *queuedActor;
    s32 queuedActorId;
    s32 queuedParam0;
    s32 queuedParam1;
    s32 queuedParam2;
    /* 0x2B4 */ f32 headX;
    /* 0x2B8 */ f32 headY;
    /* 0x2BC */ f32 headZ;
    u8 sizeMode;
    /* 0x2C1 */ u8 sizeModeDirty;
    /* 0x2C2 */ u8 pad2C2[2];
    /* 0x2C4 */ f32 camYaw;
    /* 0x2C8 */ s16 camYawInt;
    /* 0x2CA */ s16 camYInt;
    /* 0x2CC */ s16 skyRoll;
    /* 0x2CE */ u8 pad2CE[2];
    /* 0x2D0 */ f32 camResetYaw;
    /* 0x2D4 */ f32 bgRotX;
    /* 0x2D8 */ f32 bgRotY;
    union {
        /* 0x2DC */ HealthHudInit healthHud; // health HUD state (healthHudReset, 10D2D0.c)
        struct {
            /* 0x2DC */ f32 unk2DC;
            /* 0x2E0 */ u16 healthHudReveal; // health HUD flash phase (sinApprox * 65535)
            /* 0x2E2 */ u16 healthHudFlags; // HUD flags
            /* 0x2E4 */ u8 healthHudMode;
            /* 0x2E5 */ u8 healthHudTimer;
            /* 0x2E6 */ u8 unk2E6;
            /* 0x2E7 */ u8 pad2E7;
        };
    };
    /* 0x2E8 */ u8 camHasWater;
    /* 0x2E9 */ u8 camResetTimer;
    u8 viewFadingOut;
    u8 rumbleDisabled;
    u8 pad2EC[4];
} PlayerStruct;

typedef PlayerStruct RumblePlayer;

#endif
