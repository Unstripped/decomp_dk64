struct CollisionStaticTri;
#ifndef ACTOR_H
#define ACTOR_H

#include "common.h"

enum AudioOutputMode {
    AUDIO_OUTPUT_STEREO = 0,
    AUDIO_OUTPUT_MONO = 1,
    AUDIO_OUTPUT_SURROUND = 2
};

enum SpriteRingType {
    SPRITE_RING_EXPANDING = 0,
    SPRITE_RING_ADVANCING = 1
};

enum FloorSource {
    FLOOR_SOURCE_NONE = 0,
    FLOOR_SOURCE_MAP = 1,
    FLOOR_SOURCE_MODEL = 2,
    FLOOR_SOURCE_ACTOR = 3
};

enum FlagBank {
    FLAG_BANK_FILE = 0,
    FLAG_BANK_GLOBAL = 1,
    FLAG_BANK_TEMP = 2
};

enum EffectAnchorType {
    EFFECT_ANCHOR_NONE = 0,
    EFFECT_ANCHOR_MODEL_NODE = 1,
    EFFECT_ANCHOR_ACTOR_BONE = 2
};

enum BubbleSize {
    BUBBLE_MEDIUM = 0,
    BUBBLE_SMALL = 1,
    BUBBLE_LARGE = 2
};

enum BoneEffectType {
    BONE_FX_FIRE = 0,
    BONE_FX_GREY_SPARKS = 1,
    BONE_FX_FIRE_SKIP_LOW_BONES = 2,
    BONE_FX_GREY_SPARKS_SKIP_LOW_BONES = 3
};

enum ScreenFadeType {
    SCREEN_FADE_BLACK = 0,
    SCREEN_FADE_SPIN_TEXTURE = 1,
    SCREEN_FADE_GRADIENT = 2,
    SCREEN_FADE_SHRINK_TO_CENTER = 3
};

enum ProxPathOwnerKind {
    PROX_PATH_OWNER_ACTOR = 0,
    PROX_PATH_OWNER_MODEL_SLOT = 1
};

enum LightType {
    LIGHT_POINT = 0,
    LIGHT_SPOT = 1
};

enum HazardFloorKind {
    HAZARD_FLOOR_NONE = 0,
    HAZARD_FLOOR_DAMAGE = 1,
    HAZARD_FLOOR_LETHAL = 2
};

enum EepromField {
    EEPROM_FIELD_COLORED_BANANAS = 1,
    EEPROM_FIELD_BANANAS_DELIVERED = 2,
    EEPROM_FIELD_GOLDEN_BANANAS = 3,
    EEPROM_FIELD_MOVE_LEVEL = 4,
    EEPROM_FIELD_SLAM_LEVEL = 5,
    EEPROM_FIELD_WEAPON_FLAGS = 6,
    EEPROM_FIELD_AMMO_BELT_LEVEL = 7,
    EEPROM_FIELD_INSTRUMENT_FLAGS = 8,
    EEPROM_FIELD_COINS = 9,
    EEPROM_FIELD_MELONS = 12,
    EEPROM_FIELD_FILE_USED = 13,
    EEPROM_FIELD_PLAY_TIME = 14,
    EEPROM_FIELD_FILE_INDEX = 15,
    EEPROM_FIELD_SAVE_COUNT = 16,
    EEPROM_FIELD_JETPAC_HIGH_SCORE = 17,
    EEPROM_FIELD_ARCADE_INITIAL_0 = 18,
    EEPROM_FIELD_ARCADE_INITIAL_1 = 19,
    EEPROM_FIELD_ARCADE_INITIAL_2 = 20,
    EEPROM_FIELD_ARCADE_HIGH_SCORE = 21,
    EEPROM_FIELD_RAMBI_INITIAL_0 = 22,
    EEPROM_FIELD_RAMBI_INITIAL_1 = 23,
    EEPROM_FIELD_RAMBI_INITIAL_2 = 24,
    EEPROM_FIELD_RAMBI_HIGH_SCORE = 25,
    EEPROM_FIELD_ENGUARDE_INITIAL_0 = 26,
    EEPROM_FIELD_ENGUARDE_INITIAL_1 = 27,
    EEPROM_FIELD_ENGUARDE_INITIAL_2 = 28,
    EEPROM_FIELD_ENGUARDE_HIGH_SCORE = 29,
    EEPROM_FIELD_AUDIO_OUTPUT_MODE = 30,
    EEPROM_FIELD_LANGUAGE = 31,
    EEPROM_FIELD_CAM_AUTO_ROTATE = 32
};

enum AnimModelSlot {
    ANIM_MODEL_ANIM_STATE = 0,
    ANIM_MODEL_OVERRIDE = 1,
    ANIM_MODEL_STATE = 2
};

enum SlotId {
    SLOT_COLORED_BANANAS = 0,
    SLOT_COINS = 1,
    SLOT_AMMO = 2,
    SLOT_HOMING_AMMO = 3,
    SLOT_THROW_AMMO = 4,
    SLOT_ABILITY_ENERGY = 5,
    SLOT_CAMERA_FILM = 6,
    SLOT_INSTRUMENT_ENERGY = 7,
    SLOT_GOLDEN_BANANAS = 8,
    SLOT_GOLDEN_BANANA_TOTAL = 9,
    SLOT_BANANA_MEDALS = 10,
    SLOT_MINIGAME_COINS = 11,
    SLOT_BLUEPRINTS = 12,
    SLOT_DELIVERED_BANANAS = 13,
    SLOT_TEXT_NUMBER = 14,
    SLOT_ICON_FUNKY_HEAD = 17,
    SLOT_ICON_CANDY_HEAD = 18,
    SLOT_ICON_CRANKY_HEAD = 19,
    SLOT_ICON_DK_HEAD = 20,
    SLOT_ICON_DIDDY_HEAD = 21,
    SLOT_ICON_LANKY_HEAD = 22,
    SLOT_ICON_TINY_HEAD = 23,
    SLOT_ICON_CHUNKY_HEAD = 24
};

enum SlotDisplayMode {
    SLOT_DISPLAY_VALUE = 0,
    SLOT_DISPLAY_INFINITE = 1,
    SLOT_DISPLAY_UNAVAILABLE = 2
};

enum MapId {
    MAP_FUNKYS_STORE = 1,
    MAP_ARCADE = 2,
    MAP_CRANKYS_LAB = 5,
    MAP_JUNGLE_JAPES_MINECART = 6,
    MAP_JUNGLE_JAPES = 7,
    MAP_JUNGLE_JAPES_BOSS = 8,
    MAP_JETPAC = 9,
    MAP_KREMLING_KOSH_1 = 10,
    MAP_ANGRY_AZTEC_RACE = 14,
    MAP_SNIDES_HQ = 15,
    MAP_HIDEOUT_HELM = 17,
    MAP_TEETERING_TURTLE_TROUBLE_1 = 18,
    MAP_CANDYS_MUSIC_SHOP = 25,
    MAP_FRANTIC_FACTORY = 26,
    MAP_FRANTIC_FACTORY_RACE = 27,
    MAP_LEVEL_INTROS = 28,
    MAP_GLOOMY_GALLEON = 30,
    MAP_BATTY_BARREL_BANDIT_1 = 32,
    MAP_DK_ISLES = 34,
    MAP_ANGRY_AZTEC = 38,
    MAP_GLOOMY_GALLEON_RACE = 39,
    MAP_STARTUP = 40,
    MAP_TROFF_N_SCOFF = 42,
    MAP_FUNGI_FOREST = 48,
    MAP_BEAVER_BRAWL = 53,
    MAP_FUNGI_FOREST_MINECART = 55,
    MAP_STEALTHY_SNOOP_4 = 65,
    MAP_MAD_MAZE_MAUL_1 = 66,
    MAP_STASH_SNATCH_1 = 67,
    MAP_MAD_MAZE_MAUL_2 = 68,
    MAP_MAD_MAZE_MAUL_3 = 69,
    MAP_CRYSTAL_CAVES = 72,
    MAP_KRITTER_KARNAGE = 73,
    MAP_STASH_SNATCH_2 = 74,
    MAP_STASH_SNATCH_3 = 75,
    MAP_DK_RAP = 76,
    MAP_MINECART_MAYHEM_1 = 77,
    MAP_BUSY_BARREL_BARRAGE_1 = 78,
    MAP_BUSY_BARREL_BARRAGE_2 = 79,
    MAP_MAIN_MENU = 80,
    MAP_CRYSTAL_CAVES_RACE = 82,
    MAP_FUNGI_FOREST_BOSS = 83,
    MAP_CREEPY_CASTLE = 87,
    MAP_SPLISH_SPLASH_SALVAGE_1 = 96,
    MAP_SPEEDY_SWING_SORTIE_1 = 99,
    MAP_KRAZY_KONG_KLAMOUR_1 = 101,
    MAP_BIG_BUG_BASH_1 = 102,
    MAP_SEARCHLIGHT_SEEK_1 = 103,
    MAP_BEAVER_BOTHER_1 = 104,
    MAP_CREEPY_CASTLE_MINECART = 106,
    MAP_BATTLE_ARENA = 107,
    MAP_MONKEY_SMASH_ARENA_1 = 109,
    MAP_GLOOMY_GALLEON_BOSS = 111,
    MAP_KREMLING_KOSH_2 = 115,
    MAP_KREMLING_KOSH_3 = 116,
    MAP_KREMLING_KOSH_4 = 117,
    MAP_TEETERING_TURTLE_TROUBLE_2 = 118,
    MAP_TEETERING_TURTLE_TROUBLE_3 = 119,
    MAP_TEETERING_TURTLE_TROUBLE_4 = 120,
    MAP_BATTY_BARREL_BANDIT_2 = 121,
    MAP_BATTY_BARREL_BANDIT_3 = 122,
    MAP_BATTY_BARREL_BANDIT_4 = 123,
    MAP_MAD_MAZE_MAUL_4 = 124,
    MAP_STASH_SNATCH_4 = 125,
    MAP_STEALTHY_SNOOP_1 = 126,
    MAP_STEALTHY_SNOOP_2 = 127,
    MAP_STEALTHY_SNOOP_3 = 128,
    MAP_MINECART_MAYHEM_2 = 129,
    MAP_MINECART_MAYHEM_3 = 130,
    MAP_BUSY_BARREL_BARRAGE_3 = 131,
    MAP_SPLISH_SPLASH_SALVAGE_2 = 132,
    MAP_SPLISH_SPLASH_SALVAGE_3 = 133,
    MAP_SPEEDY_SWING_SORTIE_2 = 134,
    MAP_SPEEDY_SWING_SORTIE_3 = 135,
    MAP_BEAVER_BOTHER_2 = 136,
    MAP_BEAVER_BOTHER_3 = 137,
    MAP_SEARCHLIGHT_SEEK_2 = 138,
    MAP_SEARCHLIGHT_SEEK_3 = 139,
    MAP_SEARCHLIGHT_SEEK_4 = 140,
    MAP_KRAZY_KONG_KLAMOUR_2 = 141,
    MAP_KRAZY_KONG_KLAMOUR_3 = 142,
    MAP_KRAZY_KONG_KLAMOUR_4 = 143,
    MAP_PERIL_PATH_PANIC_1 = 144,
    MAP_PERIL_PATH_PANIC_2 = 145,
    MAP_PERIL_PATH_PANIC_3 = 146,
    MAP_PERIL_PATH_PANIC_4 = 147,
    MAP_BIG_BUG_BASH_2 = 148,
    MAP_BIG_BUG_BASH_3 = 149,
    MAP_BIG_BUG_BASH_4 = 150,
    MAP_INTRO_STORY = 153,
    MAP_FRANTIC_FACTORY_BOSS = 154,
    MAP_ARENA_AMBUSH = 155,
    MAP_MORE_KRITTER_KARNAGE = 156,
    MAP_FOREST_FRACAS = 157,
    MAP_BISH_BASH_BRAWL = 158,
    MAP_KAMIKAZE_KREMLINGS = 159,
    MAP_PLINTH_PANIC = 160,
    MAP_PINNACLE_PALAVER = 161,
    MAP_SHOCKWAVE_SHOWDOWN = 162,
    MAP_JUNGLE_JAPES_LOBBY = 169,
    MAP_HIDEOUT_HELM_LOBBY = 170,
    MAP_ANGRY_AZTEC_LOBBY = 173,
    MAP_GLOOMY_GALLEON_LOBBY = 174,
    MAP_FRANTIC_FACTORY_LOBBY = 175,
    MAP_TRAINING_GROUNDS = 176,
    MAP_DIVE_CHALLENGE = 177,
    MAP_FUNGI_FOREST_LOBBY = 178,
    MAP_ORANGE_CHALLENGE = 180,
    MAP_BARREL_CHALLENGE = 181,
    MAP_VINE_CHALLENGE = 182,
    MAP_ENGUARDE_BONUS = 184,
    MAP_CREEPY_CASTLE_RACE = 185,
    MAP_MONKEY_SMASH_ARENA_2 = 190,
    MAP_RAMBI_BONUS = 191,
    MAP_MONKEY_SMASH_ARENA_3 = 192,
    MAP_CREEPY_CASTLE_LOBBY = 193,
    MAP_CRYSTAL_CAVES_LOBBY = 194,
    MAP_CRYSTAL_CAVES_BOSS = 196,
    MAP_ANGRY_AZTEC_BOSS = 197,
    MAP_CREEPY_CASTLE_BOSS = 199,
    MAP_KROOL_FIGHT_DONKEY = 203,
    MAP_KROOL_FIGHT_DIDDY = 204,
    MAP_KROOL_FIGHT_LANKY = 205,
    MAP_KROOL_FIGHT_TINY = 206,
    MAP_KROOL_FIGHT_CHUNKY = 207,
    MAP_KROOL_FIGHT_TINY_SHRUNK = 214
};

enum HeadTrackMode {
    HEAD_TRACK_PLAYER = 0,
    HEAD_TRACK_PLAYER_YAW = 1,
    HEAD_TRACK_LOOK_AROUND = 2,
    HEAD_TRACK_POINT = 3,
    HEAD_TRACK_FORWARD = 5,
    HEAD_TRACK_CAMERA = 6,
    HEAD_TRACK_TARGET = 7,
    HEAD_TRACK_PLAYER_AT_ACTOR = 8
};

enum CollectableModelType {
    COLLECTABLE_BANANA_DIDDY = 10,
    COLLECTABLE_BANANA_DK = 13,
    COLLECTABLE_HOMING_AMMO_CRATE = 17,
    COLLECTABLE_BANANA_TINY = 22,
    COLLECTABLE_COIN_TINY = 28,
    COLLECTABLE_COIN_DK = 29,
    COLLECTABLE_BANANA_LANKY = 30,
    COLLECTABLE_BANANA_CHUNKY = 31,
    COLLECTABLE_COIN_LANKY = 35,
    COLLECTABLE_COIN_DIDDY = 36,
    COLLECTABLE_COIN_CHUNKY = 39,
    COLLECTABLE_BANANA_BUNCH_DK = 43,
    COLLECTABLE_THROW_AMMO = 86,
    COLLECTABLE_HEALTH = 87,
    COLLECTABLE_GOLDEN_BANANA = 116,
    COLLECTABLE_ABILITY_ENERGY = 142,
    COLLECTABLE_AMMO_CRATE = 143,
    COLLECTABLE_BANANA_MEDAL = 144,
    COLLECTABLE_AMMO_DIDDY = 145,
    COLLECTABLE_CAMERA_FILM = 152,
    COLLECTABLE_COINS_ALL_KONGS = 183,
    COLLECTABLE_KONG_ITEM_TINY = 221,
    COLLECTABLE_KONG_ITEM_DK = 222,
    COLLECTABLE_KONG_ITEM_CHUNKY = 223,
    COLLECTABLE_KONG_ITEM_DIDDY = 224,
    COLLECTABLE_KONG_ITEM_LANKY = 225,
    COLLECTABLE_MINIGAME_COIN = 236,
    COLLECTABLE_AMMO_TINY = 349,
    COLLECTABLE_AMMO_LANKY = 350,
    COLLECTABLE_AMMO_CHUNKY = 351,
    COLLECTABLE_AMMO_DK = 352,
    COLLECTABLE_CROWN = 397,
    COLLECTABLE_STATUS_ATTACK = 464,
    COLLECTABLE_RANDOM_EFFECT = 465,
    COLLECTABLE_BATTLE_CROWN = 466,
    COLLECTABLE_BANANA_BUNCH_LANKY = 517,
    COLLECTABLE_BANANA_BUNCH_CHUNKY = 518,
    COLLECTABLE_BANANA_BUNCH_TINY = 519,
    COLLECTABLE_BANANA_BUNCH_DIDDY = 520,
    COLLECTABLE_GOLDEN_BANANA_ALT = 648
};

struct Actor;

// Bone override lists of an actor's animation state (ActorSub4), applied when the model's
// bone matrices are built. Each list is heap-allocated by its owner and ends with a
// terminator record.
typedef struct BoneRotation {
    /* 0x0 */ s8 weight;   // constant writers use 0x7F or -0x80; 0 ends the list
    /* 0x1 */ u8 bone;
    /* 0x2 */ u16 rotX;    // binary angles, 0x10000 = one turn
    /* 0x4 */ u16 rotY;
    /* 0x6 */ u16 rotZ;
} BoneRotation; // size = 0x8

typedef struct BoneVector {
    /* 0x0 */ u8 bone;     // 0xFF ends the list
    /* 0x1 */ u8 lastBone; // last bone of the range, or 0xFF
    /* 0x2 */ u8 pad2[2];
    /* 0x4 */ f32 x;
    /* 0x8 */ f32 y;
    /* 0xC */ f32 z;
} BoneVector; // size = 0x10

// Animation clip asset (asset table 0xB), shared through controllerAnimCacheGetOrLoad's
// reference-counted cache. Only the fields animation code reads are named; its size is
// not known.
typedef struct AnimClip {
    /* 0x00 */ f32 speed;      // a slot's starting speed
    /* 0x04 */ u16 flags;      // a slot's starting flags
    /* 0x06 */ u16 frameDataOffset;       // advanced by 6 when the clip is loaded
    /* 0x08 */ u8 pad8[0xA];
    /* 0x12 */ u8 frameCount;
} AnimClip;

enum AnimId {
    ANIM_DIDDY_THROW = 234,
    ANIM_DIDDY_DRAW_GUNS = 274,
    ANIM_DIDDY_HOLSTER_GUNS = 276
};

// One playing animation: four of these follow the ActorSub4 head (controllerAnimInit).
typedef struct AnimSlot {
    /* 0x00 */ AnimClip *clip;
    /* 0x04 */ f32 frame;            // playback position, firstFrame..lastFrame
    /* 0x08 */ f32 frameFrac;        // frame - frameIndex
    /* 0x0C */ s16 frameIndex;
    /* 0x0E */ s16 nextFrameIndex;
    /* 0x10 */ s16 animId;
    /* 0x12 */ u8 pad12[2];
    /* 0x14 */ f32 firstFrame;
    /* 0x18 */ f32 lastFrame;        // clip->frameCount - 1
    /* 0x1C */ s16 flags;            // 2 loop, 4 ping-pong, 8 jump from jumpFrom to jumpTo
    /* 0x1E */ s16 jumpFrom;
    /* 0x20 */ s16 jumpTo;
    /* 0x22 */ u8 pad22[2];
    /* 0x24 */ f32 speed;            // frames per step, ramped from speedFrom to speedTo
    /* 0x28 */ f32 speedFrom;
    /* 0x2C */ f32 speedTo;
    /* 0x30 */ f32 speedRampTime;
    /* 0x34 */ f32 speedRampDuration; // 0: no ramp
} AnimSlot; // size = 0x38

// Animation state: the 0x90-byte head of the block controllerAnimInit allocates
// (boneCount * 0x80 + 0x170 bytes: this head, four 0x38-byte animation slots at 0x90,
// then two arrays of boneCount matrices at 0x170). Its tail (0x5C..0x8C) is the state of
// the animation script the actor runs (actorScriptExecute).
typedef struct ActorSub4 {
    /* 0x00 */ AnimSlot *model;          // current animation
    /* 0x04 */ AnimSlot *layer;          // layered animation, weighted by layerWeight
    /* 0x08 */ AnimSlot *blendFrom;      // previous animation while blendTime < blendDuration
    /* 0x0C */ AnimSlot *blendFromLayer; // previous layer, weighted by blendFromLayerWeight
    /* 0x10 */ f32 blendWeight;          // (blendDuration - blendTime) / blendDuration
    /* 0x14 */ Mtx *boneMtx[2];          // boneCount matrices each, indexed by gGfxBufferIndex
    /* 0x1C */ BoneRotation *boneRotations;
    /* 0x20 */ BoneVector *boneScales;
    /* 0x24 */ BoneVector *boneOffsets;
    /* 0x28 */ s16 layerWeight;          // steps by layerWeightStep towards layerWeightTarget
    /* 0x2A */ s16 blendFromLayerWeight;
    /* 0x2C */ s16 layerWeightTarget;
    /* 0x2E */ s16 layerWeightStep;
    /* 0x30 */ s16 motionFlags;          // 1: step by the frame delta
    /* 0x32 */ u8 pad32[2];
    union {
        struct {
            /* 0x34 */ f32 scaleX;
            /* 0x38 */ f32 scaleY;
            /* 0x3C */ f32 scaleZ;
        };
        /* 0x34 */ f32 scale[3]; // indexed by axis (raceManagerBehaviorUpdate's per-axis loop)
    };
    /* 0x40 */ f32 blendTime;
    /* 0x44 */ f32 blendDuration;
    /* 0x48 */ f32 speed;                // playback speed, ramped from speedFrom to speedTo
    /* 0x4C */ f32 speedFrom;
    /* 0x50 */ f32 speedTo;
    /* 0x54 */ f32 speedRampTime;
    /* 0x58 */ f32 speedRampDuration;    // 0: no ramp
    /* 0x5C */ u16 returnScriptId;       // script call: animId and offset to resume at
    /* 0x5E */ u8 pad5E[2];
    /* 0x60 */ s32 returnOffset;
    /* 0x64 */ u16 animId;               // id of the running script (actorScriptStart)
    /* 0x66 */ u8 pad66[2];
    /* 0x68 */ u8 *scriptStart;          // NULL: no script
    /* 0x6C */ u8 *scriptPc;
    /* 0x70 */ void (*scriptCommand)(struct Actor *); // run after the script each frame
    /* 0x74 */ u8 *scriptCommandPc;
    /* 0x78 */ s32 scriptWaitFlags;      // the script runs while this is 0
    /* 0x7C */ s32 loopCount;
    /* 0x80 */ f32 waitFrame;
    /* 0x84 */ s32 waitOnLayer;          // script waits watch layer instead of model
    /* 0x88 */ s32 scriptResult;         // comparison result of animation script commands
    /* 0x8C */ f32 scriptTimer;
} ActorSub4; // size = 0x90

// Head of the actor script asset (asset table 0xD, loaded by actorInit in 7CA80): byte offsets from the asset start
// of its sound, animation and index tables. actorScriptStart (19A00) reads script offsets as s32 words from the
// same start.
typedef struct ActorAssetHeader {
    /* 0x0 */ s32 pad0;
    /* 0x4 */ s32 soundTableOffset;
    /* 0x8 */ s32 animTableOffset;
    /* 0xC */ s32 indexTableOffset;
} ActorAssetHeader; // size = 0x10
extern ActorAssetHeader *gActorScriptAsset;

typedef struct ModelNode {
    /* 0x00 */ f32 x;
    /* 0x04 */ f32 y;
    /* 0x08 */ f32 z;
    /* 0x0C */ f32 scale;
    /* 0x10 */ s32 scaledX;
    /* 0x14 */ s32 scaledY;
    /* 0x18 */ s32 scaledZ;
    /* 0x1C */ s32 scaledRadius;
    /* 0x20 */ s32 mtxOffset;
    /* 0x24 */ u16 ignoredCollisionFlags;
    /* 0x26 */ u8 active;
    /* 0x27 */ u8 collisionSkipFlags;
    /* 0x28 */ struct ModelNode *next;
} ModelNode; // size = 0x2C

typedef struct ModelSubNode {
    /* 0x00 */ f32 x;
    /* 0x04 */ f32 y;
    /* 0x08 */ f32 z;
    /* 0x0C */ s32 scaledX;
    /* 0x10 */ s32 scaledY;
    /* 0x14 */ s32 scaledZ;
    /* 0x18 */ s32 mtxOffset;
    /* 0x1C */ struct ModelSubNode *next;
} ModelSubNode; // size = 0x20

typedef struct ActorSub140 {
    /* 0x00 */ s32 scaledX;
    /* 0x04 */ s32 scaledY;
    /* 0x08 */ s32 scaledZ;
    /* 0x0C */ s32 scaledRadius;
    /* 0x10 */ s32 scaledHeight;
    /* 0x14 */ f32 radius;
    /* 0x18 */ f32 height;
    /* 0x1C */ f32 pushTargetX; /* arc contact point x */
    /* 0x20 */ f32 pushTargetZ; /* arc contact point z */
    /* 0x24 */ u8 hasPushTarget;
    /* 0x25 */ u8 pad25;
    /* 0x26 */ s16 hitSlotId; // hit model entry id (actorBuildCollisionHit)
    /* 0x28 */ f32 hitTriX[3]; // hit triangle in the model's local space (x of the 3 vertices)
    /* 0x34 */ f32 hitTriY[3];
    /* 0x40 */ f32 hitTriZ[3];
    /* 0x4C */ f32 hitPosX; // actor position in the model's local space
    /* 0x50 */ f32 hitPosY;
    /* 0x54 */ f32 hitPosZ;
    /* 0x58 */ s16 hitBoxIndex; // hit box index in the slot's box table
    /* 0x5A */ s8 hitMtxIndex; // hit box bone
    /* 0x5B */ u8 pad5B;
    /* 0x5C */ s32 hitRadius;
    /* 0x60 */ s32 slotPushDist;
    /* 0x64 */ s16 maxPushDist;
    /* 0x66 */ s16 hitNormalYaw;
    /* 0x68 */ s32 actorPushDist;
    /* 0x6C */ u8 hasSlotHit;
    /* 0x6D */ u8 pad6D[3];
    /* 0x70 */ void *modelMtxF;
    /* 0x74 */ Mtx *nodeMtx[2]; /* per gfx buffer, indexed by gGfxBufferIndex */
    /* 0x7C */ s32 spheresFrame;
    /* 0x80 */ s32 posFrame;
    /* 0x84 */ s32 subNodesFrame;
    /* 0x88 */ s32 mtxFrame;
    /* 0x8C */ ModelNode *nodes;
    /* 0x90 */ ModelSubNode *subNodes;
    /* 0x94 */ s32 triangleCount;
    /* 0x98 */ void *triangles;
    /* 0x9C */ s32 boxCount;
    /* 0xA0 */ void *boxes;
    /* 0xA4 */ struct CollisionBox *box_start; /* transformed boxes (actorSub140BuildBoxes) */
    /* 0xA8 */ struct CollisionBox *box_end; /* one past the last valid box */
    /* 0xAC */ u8 pushBothSides; // copied to gCollisionPushBothSides; only ever zeroed (actorSub140 allocation), so never set in practice
    /* 0xAD */ u8 padAD[3];
    /* 0xB0 */ s32 boxContactX; // last box contact x/z (actorComputeBoxNormal)
    /* 0xB4 */ s32 boxContactZ;
    /* 0xB8 */ f32 hitBoxPosX; // actor position in the hit box's local space (actorCollisionReflectAndPush)
    /* 0xBC */ f32 hitBoxPosY;
    /* 0xC0 */ f32 hitBoxPosZ;
} ActorSub140; // size = 0xC4

// Animated-model asset header (controllerAnimStateLoadAsset relocates it, animListInit reads unk10).
typedef struct AnimInitData {
    /* 0x00 */ void *vertices;
    /* 0x04 */ void **displayLists; // pointer table; the first entry is the display list
    /* 0x08 */ void *bones;
    /* 0x0C */ void *unkC;
    /* 0x10 */ void *animTextures; // s16 animation node list (animListInit)
    /* 0x14 */ struct ControllerSubNode *segmentNodes;
    /* 0x18 */ u8 pad18[4];
    /* 0x1C */ s16 height; // model height; actorCheckPlayerProximityVertical scales it by sub4->scaleY
    /* 0x1E */ u8 pad1E[2];
    /* 0x20 */ u8 boneCount;
    /* 0x21 */ u8 displayListCount;
} AnimInitData; // size = 0x24

typedef struct ActorList {
    /* 0x00 */ struct Actor *items[4];
    /* 0x10 */ u8 count;
} ActorList; // size = 0x14

// Payloads of global callback nodes registered by the player's held-actor code (CEAE0.c);
// the step callback receives &node->heldFollow / &node->heldAlign.
typedef struct HeldActorFollowArg {
    /* 0x0 */ f32 blend;
    /* 0x4 */ struct Actor *player;
    /* 0x8 */ struct Actor *held;
} HeldActorFollowArg;

typedef struct HeldActorAlignArg {
    /* 0x0 */ struct Actor *player;
    /* 0x4 */ struct Actor *held;
} HeldActorAlignArg;

enum ActorCallbackType {
    ACTOR_CB_RIDER_POINT = 1,
    ACTOR_CB_HIT_RECEIVED = 2,
    ACTOR_CB_DAMAGE_REACTION_HEAVY = 4,
    ACTOR_CB_DAMAGE_REACTION = 8,
    ACTOR_CB_MOVE_TARGET_2D = 16,
    ACTOR_CB_MOVE_TARGET_3D = 32,
    ACTOR_CB_SET_VISIBLE = 64,
    ACTOR_CB_LAUNCH_WAIT = 128,
    ACTOR_CB_PLAYER_LAUNCH = 1024,
    ACTOR_CB_COLLISION_MODE = 2048,
    ACTOR_CB_GRAB_CANDIDATE = 4096,
    ACTOR_CB_PICKUP_RELEASE = 8192,
    ACTOR_CB_LAUNCH = 16384,
    ACTOR_CB_COLLISION_HIT = 32768,
    ACTOR_CB_SURFACE_HIT = 65536,
    ACTOR_CB_COLLISION_HIT_RECORD = 131072,
    ACTOR_CB_PUSH_DISTANCE = 262144,
    ACTOR_CB_CHILD_FREED = 524288,
    ACTOR_CB_DEST_POINT = 1048576,
    ACTOR_CB_HELD_ALIGN = 2097152,
    ACTOR_CB_FORCED_CONTACT_SPEED = 4194304,
    ACTOR_CB_EVENT = 8388608,
    ACTOR_CB_VOLUME_TRIGGER = 16777216,
    ACTOR_CB_NOTIFY = 33554432
};

typedef struct ActorCallbackNode {
    union {
        /* 0x00 */ void *callback; // global/held nodes: the step function (actorRegisterGlobalCallback, CEAE0.c, D5E10.c)
        /* 0x00 */ s32 eventType;  // event node (actor->callbacks): the event bit, e.g. 0x8000 collision hit (actorAllocCallbackNode, 7CA80.c)
    };
    union {
        /* 0x04 */ u8 subtype;         // event node (actor->callbacks): the event's subtype argument (actorAllocCallbackNode, 7CA80.c)
        /* 0x04 */ u8 dispatchPass; // global callback node (actorRegisterGlobalCallback): 0 = after the current actor's
                                    // tick, 1 = after the frame's actor passes (actorGlobalCallbacksDispatchAndFree, 7CA80.c)
    };
    /* 0x05 */ u8 unk5[3];
    union {
        struct {
            /* 0x08 */ struct Actor *source;
            /* 0x0C */ s32 payloadCount;
            /* 0x10 */ void *payload;
        };
        /* 0x08 */ HeldActorFollowArg heldFollow; // playerRegisterHeldActorFollow (CEAE0.c)
        /* 0x08 */ HeldActorAlignArg heldAlign; // playerRegisterHeldActorAlign (CEAE0.c)
    };
    /* 0x14 */ struct ActorCallbackNode *next;
    /* 0x18 */ struct ActorCallbackNode *prev;
} ActorCallbackNode; // size = 0x1C

typedef struct ActorQueueEntry {
    /* 0x00 */ ActorCallbackNode *node;
    /* 0x04 */ struct Actor *target;
    /* 0x08 */ s32 delay;
} ActorQueueEntry; // size = 0xC

typedef struct ActorEntry {
    /* 0x00 */ struct Actor *actor;
    /* 0x04 */ s32 unk4;
} ActorEntry; // size = 0x8

extern ActorEntry gActiveActors[];
extern u16 gActiveActorCount;
extern struct Actor *gCamActor; // camera actor (camera state in customState), defined in 201B0.c

typedef struct ActorCollisionHit {
    f32 pos[3];
    f32 verts[9];
    s32 mtxIndex;
    s32 hitRadius;
    s32 maxClamp;
    struct Actor *source;
} ActorCollisionHit; // size = 0x40

enum VolumeTriggerOp {
    VOLUME_TRIGGER_ENABLE = 1,
    VOLUME_TRIGGER_DISABLE = 2
};

enum VolumeHookCameraOp {
    VOLUME_HOOK_CAM_PATH = 1,
    VOLUME_HOOK_LIGHT_EASE = 2
};

enum SpawnNodeTriggerOp {
    SPAWN_NODE_TRIGGER_SPAWN = 1,
    SPAWN_NODE_TRIGGER_RESET = 2
};

enum CutsceneEventOp {
    CS_EVENT_WEATHER_START = 1,
    CS_EVENT_WEATHER_STOP = 2,
    CS_EVENT_MAP_TRANSITION = 3,
    CS_EVENT_SAVE_AND_TRANSITION = 4,
    CS_EVENT_EXIT_CURRENT_MAP = 5,
    CS_EVENT_PLAYER_RESPAWN = 6,
    CS_EVENT_SAVE_AND_TRANSITION_EXTRA = 7,
    CS_EVENT_RETURN_PREVIOUS_MAP = 8,
    CS_EVENT_SET_TRANSITION_COUNTER = 9,
    CS_EVENT_REVERT_TRANSFORM = 10,
    CS_EVENT_BOSS_MAP_TRANSITION = 11,
    CS_EVENT_PLAYER_WAYPOINT_PATH = 12,
    CS_EVENT_PLAY_SFX_IF_FAST = 13,
    CS_EVENT_LIGHT_SET_FADE_TARGET = 14,
    CS_EVENT_LIGHT_OVERRIDE_COLOR = 15,
    CS_EVENT_LIGHT_FADE_START = 16,
    CS_EVENT_SET_PLAYER_GRAVITY = 17,
    CS_EVENT_SLIDE_SURFACE_SET = 18,
    CS_EVENT_SLIDE_SURFACE_CLEAR = 19,
    CS_EVENT_CUTSCENE_LIGHT = 20,
    CS_EVENT_MAP_TRANSITION_FAST = 21,
    CS_EVENT_PLAY_SFX_CHANNEL = 22,
    CS_EVENT_STOP_SFX_CHANNEL = 23,
    CS_EVENT_WORLD_HUB_TRANSITION = 24,
    CS_EVENT_MENU_OR_PREVIOUS_MAP = 25,
    CS_EVENT_REVERT_ABILITY = 26,
    CS_EVENT_REQUEST_CHUNK_STREAMING = 27,
    CS_EVENT_CAPTURE_PRESSED_BUTTONS = 28,
    CS_EVENT_WEATHER_RESET = 255
};

enum ActorMessageOp {
    ACTOR_MSG_COMMAND = 3
};

enum PlayerEventKind {
    PLAYER_EVENT_MAP_EXIT_JUMP = 0,
    PLAYER_EVENT_BOOSTED_JUMP = 1,
    PLAYER_EVENT_HOVER = 2,
    PLAYER_EVENT_WARP_FADE = 3,
    PLAYER_EVENT_ANIMAL_TRANSFORM = 4,
    PLAYER_EVENT_WARP_PAD = 5,
    PLAYER_EVENT_TWIRL = 6,
    PLAYER_EVENT_SPARKLE_MAP_EXIT = 7,
    PLAYER_EVENT_WARP_SHRINK = 9,
    PLAYER_EVENT_MAP_TRANSITION = 10
};

enum CollisionEvent {
    COLLISION_EVT_NONE = 0,
    COLLISION_EVT_MOVE_TARGET = 1,
    COLLISION_EVT_DEFAULT_HIT = 2,
    COLLISION_EVT_STOMP_BOUNCE = 3,
    COLLISION_EVT_TAKE_HIT = 4,
    COLLISION_EVT_DAMAGE_REACTION = 5,
    COLLISION_EVT_GRAB_CANDIDATE = 9,
    COLLISION_EVT_CHARGE_HIT = 10,
    COLLISION_EVT_LIGHT_HIT = 11,
    COLLISION_EVT_HEAVY_HIT = 13,
    COLLISION_EVT_NOTIFY = 14,
    COLLISION_EVT_DAMAGE_REACTION_HEAVY = 15
};

enum DragonBarrelGenOp {
    DRAGON_BARREL_GEN_SIZE_BARREL = 1,
    DRAGON_BARREL_GEN_STOP = 2,
    DRAGON_BARREL_GEN_TNT = 3
};

typedef struct ActorGlobalState {
    /* 0x000 */ u8 notifyReceived; // set by actorDispatchCallbacks for a 0x2000000 callback; cleared by actorGlobalStateClearEvents
    /* 0x001 */ u8 notifyValue[1]; // its subtype (A2F10 sends 1 to attached children, 936B0 0); a plain u8 changes C8C10 registers
    /* 0x002 */ u8 eventReceived;
    /* 0x003 */ u8 unk3;
    /* 0x004 */ f32 eventX;
    /* 0x008 */ f32 eventY;
    /* 0x00C */ f32 eventZ;
    /* 0x010 */ s16 eventValue0;
    /* 0x012 */ s16 eventValue1;
    /* 0x014 */ u8 eventSubtype;
    /* 0x015 */ u8 damaged;
    /* 0x016 */ u8 stompBounceReceived;
    /* 0x017 */ u8 takeHitReceived;
    /* 0x018 */ u8 unk18;
    /* 0x019 */ u8 chargeHitReceived;
    /* 0x01A */ u8 playerLaunchReceived;
    /* 0x01B */ u8 heavyHitReceived;
    /* 0x01C */ u8 grabCandidateReceived;
    /* 0x01D */ u8 unk1D[3];
    /* 0x020 */ struct Actor *grabCandidate;
    /* 0x024 */ u8 pickupReceived;
    /* 0x025 */ u8 releaseReceived;
    /* 0x026 */ u8 unk26[2];
    /* 0x028 */ struct Actor *holderActor;
    /* 0x02C */ u8 launchReceived;
    /* 0x02D */ u8 unk2D[3];
    /* 0x030 */ f32 launchSpeedY;
    /* 0x034 */ s16 launchSpeedXZ;
    /* 0x036 */ s16 launchYaw;
    /* 0x038 */ u8 childFreed;
    /* 0x039 */ u8 riderCount;
    /* 0x03A */ u8 unk3A[2];
    /* 0x03C */ f32 riderPoints[4][3];
    /* 0x06C */ s32 riderMtxOffsets[4];
    /* 0x07C */ struct Actor *riderActors[4];
    /* 0x08C */ u8 riderSpansNodes[4];
    /* 0x090 */ u8 collisionModeReceived;
    /* 0x091 */ u8 surfaceHitReceived;
    /* 0x092 */ s16 surfaceHitYaw;
    /* 0x094 */ s16 surfaceHitSpeed;
    /* 0x096 */ u8 unk96[2];
    /* 0x098 */ f32 surfaceHitPos[3];   // surface hit payload copy (12 bytes, from payload +0x4)
    /* 0x0A4 */ f32 surfaceHitVerts[9];  // surface hit payload copy (0x24 bytes, from payload +0x10)
    /* 0x0C8 */ s32 surfaceHitMtxIndex;
    /* 0x0CC */ struct Actor *surfaceHitActor;
    /* 0x0D0 */ s32 surfaceHitRadius;
    /* 0x0D4 */ s32 surfaceHitMaxClamp;
    /* 0x0D8 */ f32 destPointX;
    /* 0x0DC */ f32 destPointY;
    /* 0x0E0 */ f32 destPointZ;
    /* 0x0E4 */ u8 destPointReceived;
    /* 0x0E5 */ u8 forcedContactReceived;
    /* 0x0E6 */ u8 unkE6[2];
    /* 0x0E8 */ f32 forcedContactSpeed;
    /* 0x0EC */ struct Actor *destPointSource;
    /* 0x0F0 */ f32 heldAlignPitch;
    /* 0x0F4 */ f32 heldAlignYaw;
    /* 0x0F8 */ ActorCollisionHit collisionHits[4];
    /* 0x1F8 */ s32 collisionHitCount;
    /* 0x1FC */ struct Actor *targetActor;
    /* 0x200 */ u8 bossFightPhase;
    /* 0x201 */ u8 collisionEventCount;
    /* 0x202 */ u8 unk202[2];
    /* 0x204 */ struct Actor *collisionEventActors[16];
    /* 0x244 */ u8 collisionEvents[16];
    /* 0x254 */ u8 volumeTriggerQueueCount;
    /* 0x255 */ u8 unk255[3];
    /* 0x258 */ s32 volumeTriggerQueueOp[8];
    /* 0x278 */ s16 *volumeTriggerQueueId[8];
} ActorGlobalState;

// Path-follow state (Actor.floorContact; pathFollowUpdateHeading allocates it, actor teardown frees it); 0x14 bytes.
typedef struct PathFollowState {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ s32 point;
    /* 0x08 */ f32 pointFrac;
    /* 0x0C */ u8 done;
    /* 0x0D */ u8 padD;
    /* 0x0E */ s16 yaw;
    /* 0x10 */ s16 speed;
    /* 0x12 */ s16 pathId;
} PathFollowState; // size = 0x14

enum PlaybackLoopMode {
    PLAYBACK_LOOP_WRAP = 0,
    PLAYBACK_LOOP_PING_PONG = 1
};

enum PlaybackDirection {
    PLAYBACK_DIR_FORWARD = 0,
    PLAYBACK_DIR_REVERSE = 1
};

// One entry of an actor's segment-animation list (Actor.animList; 8CA50 animListInit builds it from
// the model asset, animListUpdate steps it, animSetSegments binds each node's current frame to its segment).
typedef struct AnimNode {
    /* 0x00 */ void **items;
    /* 0x04 */ void **buffers;
    /* 0x08 */ u8 segment;
    /* 0x09 */ u8 pad9;
    /* 0x0A */ s16 itemCount;
    /* 0x0C */ s16 frame;
    /* 0x0E */ u8 padE[0x2];
    /* 0x10 */ f32 speed;
    /* 0x14 */ f32 subframe;
    /* 0x18 */ s16 loopLimit;
    /* 0x1A */ s16 loopCount;
    /* 0x1C */ s16 startFrame;
    /* 0x1E */ s16 endFrame;
    /* 0x20 */ u8 direction;
    /* 0x21 */ u8 loopMode;
    /* 0x22 */ u8 finished;
    /* 0x23 */ u8 bindSegment;
    /* 0x24 */ struct AnimNode *next;
} AnimNode;

enum PlayerStateId {
    PLAYER_STATE_FIRST_PERSON = 2,
    PLAYER_STATE_FIRST_PERSON_SWIM = 3,
    PLAYER_STATE_FAIRY_CAMERA = 4,
    PLAYER_STATE_FAIRY_CAMERA_SWIM = 5,
    PLAYER_STATE_RIDE = 7,
    PLAYER_STATE_RIDE_CROUCH = 8,
    PLAYER_STATE_RIDE_JUMP = 9,
    PLAYER_STATE_RIDE_LEAN_LEFT = 10,
    PLAYER_STATE_RIDE_LEAN_RIGHT = 11,
    PLAYER_STATE_IDLE = 12,
    PLAYER_STATE_MOVE = 13,
    PLAYER_STATE_SKID_TURN = 14,
    PLAYER_STATE_SLIDE = 15,
    PLAYER_STATE_SLIDE_STEER_LEFT = 16,
    PLAYER_STATE_SLIDE_STEER_RIGHT = 17,
    PLAYER_STATE_SLIDE_STEER_FORWARD = 18,
    PLAYER_STATE_SLIDE_STEER_BACK = 19,
    PLAYER_STATE_SLIDE_AIRBORNE = 20,
    PLAYER_STATE_SLOPE_SLIDE = 21,
    PLAYER_STATE_SLOPE_SLIDE_BACKWARD = 22,
    PLAYER_STATE_JUMP = 23,
    PLAYER_STATE_MAP_EXIT_JUMP = 24,
    PLAYER_STATE_BOOSTED_JUMP = 25,
    PLAYER_STATE_FLAP_GLIDE = 26,
    PLAYER_STATE_HOVER = 27,
    PLAYER_STATE_GROUND_POUND = 28,
    PLAYER_STATE_CROUCH_LEAP = 29,
    PLAYER_STATE_FALL = 30,
    PLAYER_STATE_GUN_FALL = 31,
    PLAYER_STATE_LONG_FALL = 32,
    PLAYER_STATE_FELL_OUT = 33,
    PLAYER_STATE_ATTACK = 38,
    PLAYER_STATE_ATTACK_COMBO = 39,
    PLAYER_STATE_ATTACK_FINISHER = 40,
    PLAYER_STATE_RUN_ATTACK = 41,
    PLAYER_STATE_AIR_ATTACK = 42,
    PLAYER_STATE_BOUNCE = 48,
    PLAYER_STATE_HURT_DAMAGE = 49,
    PLAYER_STATE_HURT_LIGHT_HIT = 50,
    PLAYER_STATE_HURT_BY_LARGER = 52,
    PLAYER_STATE_DEATH = 54,
    PLAYER_STATE_HURT_SWIM = 55,
    PLAYER_STATE_CROUCH = 60,
    PLAYER_STATE_CROUCH_EXIT = 61,
    PLAYER_STATE_CROUCH_HIGH_JUMP = 62,
    PLAYER_STATE_SPRINT_IDLE = 63,
    PLAYER_STATE_SPRINT_MOVE = 64,
    PLAYER_STATE_SPRINT_JUMP = 65,
    PLAYER_STATE_LAUNCH_WAIT = 66,
    PLAYER_STATE_LAUNCH_WAIT_SWIM = 67,
    PLAYER_STATE_LAUNCHED = 68,
    PLAYER_STATE_HOLD_PICKUP = 71,
    PLAYER_STATE_HOLD_IDLE = 72,
    PLAYER_STATE_HOLD_MOVE = 73,
    PLAYER_STATE_HOLD_DROP = 74,
    PLAYER_STATE_HOLD_THROW = 75,
    PLAYER_STATE_HOLD_JUMP = 76,
    PLAYER_STATE_HOLD_JUMP_THROW = 77,
    PLAYER_STATE_SURFACE_SWIM = 78,
    PLAYER_STATE_UNDERWATER_SWIM = 79,
    PLAYER_STATE_SWIM_EXIT = 80,
    PLAYER_STATE_WATER_JUMP = 81,
    PLAYER_STATE_WARP_PAD = 82,
    PLAYER_STATE_WARP_FADE = 83,
    PLAYER_STATE_WARP_SHRINK = 84,
    PLAYER_STATE_SWING_HANG = 87,
    PLAYER_STATE_SWING_LEAP = 88,
    PLAYER_STATE_MAP_PATH_HANG = 89,
    PLAYER_STATE_MAP_PATH_JUMP_OFF = 90,
    PLAYER_STATE_LEDGE_HANG = 91,
    PLAYER_STATE_LEDGE_CLIMB = 92,
    PLAYER_STATE_GUN_IDLE = 93,
    PLAYER_STATE_GUN_MOVE = 94,
    PLAYER_STATE_GUN_JUMP = 97,
    PLAYER_STATE_GUN_CROUCH = 98,
    PLAYER_STATE_THRUST_FLIGHT = 99,
    PLAYER_STATE_FAIRY_PHOTO = 100,
    PLAYER_STATE_FAIRY_PHOTO_SWIM = 101,
    PLAYER_STATE_HURT_HIT = 102,
    PLAYER_STATE_PLAY_INSTRUMENT = 103,
    PLAYER_STATE_TWIRL = 110,
    PLAYER_STATE_FLOAT = 111,
    PLAYER_STATE_SPARKLE_MAP_EXIT = 118,
    PLAYER_STATE_PARKED = 119,
    PLAYER_STATE_STATUS_EFFECT = 124,
    PLAYER_STATE_SWIM_ANIMAL_SURFACE = 126,
    PLAYER_STATE_SWIM_ANIMAL_UNDERWATER = 127,
    PLAYER_STATE_SWIM_ANIMAL_SURFACE_CHARGE = 128,
    PLAYER_STATE_SWIM_ANIMAL_UNDERWATER_CHARGE = 129,
    PLAYER_STATE_SWIM_ANIMAL_LEAP = 130,
    PLAYER_STATE_FAIRY_REWARD = 131,
    PLAYER_STATE_MP_ELIMINATED = 132,
    PLAYER_STATE_MENU_KIOSK = 133,
    PLAYER_STATE_MENU_SCREEN = 134,
    PLAYER_STATE_SHRINK_TO_SAVED_POINT = 135,
    PLAYER_STATE_GROW_AT_SAVED_POINT = 136
};

enum EnemyState {
    ENEMY_STAND = 0,
    ENEMY_WANDER = 1,
    ENEMY_PATROL_LOOP = 2,
    ENEMY_PATROL_PINGPONG = 3,
    ENEMY_LURK = 4,
    ENEMY_FLEE_TO_POINT = 7,
    ENEMY_FOLLOW_PATH = 8,
    ENEMY_WANDER_RANDOM_SPEED = 9,
    ENEMY_FLEE = 16,
    ENEMY_IDLE_ANIM = 17,
    ENEMY_ATTACHED = 21,
    ENEMY_SPIN_RISE = 22,
    ENEMY_LEAP_IN = 23,
    ENEMY_WAYPOINT_PAUSE = 25,
    ENEMY_PERCH = 28,
    ENEMY_CHASE = 35,
    ENEMY_IN_RANGE = 36,
    ENEMY_SHOOT = 37,
    ENEMY_SWOOP = 38,
    ENEMY_ATTACK = 39,
    ENEMY_KNOCKBACK = 49,
    ENEMY_KNOCKBACK_HOP = 50,
    ENEMY_CHARGE = 51,
    ENEMY_APPROACH = 52,
    ENEMY_SEARCH = 53,
    ENEMY_EMERGE = 54,
    ENEMY_DYING = 55,
    ENEMY_SQUASHED = 57,
    ENEMY_DISENGAGE = 58,
    ENEMY_DESPAWN = 59,
    ENEMY_DESPAWN_RESET = 60,
    ENEMY_HOLD_ENTER = 61,
    ENEMY_WANDER_RESUME = 62,
    ENEMY_HOLD = 63,
    ENEMY_DEAD = 64
};

enum EnemyIdleStep {
    IDLE_STEP_START = 0,
    IDLE_STEP_SLOW = 1,
    IDLE_STEP_WAIT = 2
};

enum EnemyDyingStep {
    DYING_STEP_KNOCKBACK = 0,
    DYING_STEP_DROP = 1,
    DYING_STEP_FADE = 2,
    DYING_STEP_GONE = 3
};

enum EnemyDeathHopStep {
    DEATH_HOP_SLIDE = 0,
    DEATH_HOP_DROP = 1,
    DEATH_HOP_FALL = 2,
    DEATH_HOP_FADE = 3,
    DEATH_HOP_GONE = 4
};

enum EnemyActionStep {
    ACTION_STEP_START = 0,
    ACTION_STEP_WINDUP = 1,
    ACTION_STEP_ACTIVE = 2,
    ACTION_STEP_RECOVER = 3,
    ACTION_STEP_END = 4
};

enum ActorType {
    ACTOR_PLAYER_DONKEY = 2,
    ACTOR_PLAYER_DIDDY = 3,
    ACTOR_PLAYER_LANKY = 4,
    ACTOR_PLAYER_TINY = 5,
    ACTOR_PLAYER_CHUNKY = 6,
    ACTOR_PLAYER_KRUSHA = 7,
    ACTOR_PLAYER_RAMBI = 8,
    ACTOR_PLAYER_ENGUARDE = 9,
    ACTOR_BLAST_BARREL = 17,
    ACTOR_RAMBI_CRATE = 18,
    ACTOR_THROWABLE_BARREL = 19,
    ACTOR_CRATE = 21,
    ACTOR_CANNON_BARREL = 23,
    ACTOR_CHUNKY_SIZE_BARREL = 25,
    ACTOR_TNT_BARREL = 26,
    ACTOR_BONUS_BARREL = 28,
    ACTOR_MINECART = 29,
    ACTOR_BRIDGE = 31,
    ACTOR_HELI_ROPE = 33,
    ACTOR_BONUS_TARGET_GAME = 34,
    ACTOR_LONG_BRIDGE = 39,
    ACTOR_TINY_SIZE_BARREL = 40,
    ACTOR_SNAKE_BONUS_BARREL_GUN = 46,
    ACTOR_HEALTH_DROP = 47,
    ACTOR_JETPACK_BARREL = 49,
    ACTOR_AMMO_CRATE_DROP = 51,
    ACTOR_THROW_AMMO_DROP = 52,
    ACTOR_MINIGAME_COIN_DROP = 54,
    ACTOR_LANKY_SPEED_BARREL = 56,
    ACTOR_DK_INVINCIBILITY_BARREL = 57,
    ACTOR_CHUNKY_ROCK = 61,
    ACTOR_DONKEY_MINECART = 62,
    ACTOR_URN_TYPE_1 = 63,
    ACTOR_URN_TYPE_2 = 64,
    ACTOR_URN_TYPE_3 = 65,
    ACTOR_URN_TYPE_4 = 66,
    ACTOR_CHUNKY_CANNONBALL = 67,
    ACTOR_HELI_VINE = 69,
    ACTOR_DK_KEY = 72,
    ACTOR_CHUNKY_MINECART = 80,
    ACTOR_FLOUR_BARREL = 85,
    ACTOR_CROWN = 86,
    ACTOR_BONUS_MINECART = 87,
    ACTOR_DIDDY_BANANA_BALLOON = 91,
    ACTOR_DRAGON_CHUNKY_SIZE_BARREL = 96,
    ACTOR_DRAGON_BARREL_GENERATOR = 97,
    ACTOR_KONG_SWAP_BARREL = 98,
    ACTOR_HIDEOUT_BONUS = 107,
    ACTOR_CHUNKY_BANANA_BALLOON = 111,
    ACTOR_TINY_BANANA_BALLOON = 112,
    ACTOR_LANKY_BANANA_BALLOON = 113,
    ACTOR_DONKEY_BANANA_BALLOON = 114,
    ACTOR_CHAIN_ROPE = 116,
    ACTOR_RANDOM_EFFECT_DROP = 118,
    ACTOR_OPPONENT_KNOCKBACK_DROP = 119,
    ACTOR_SPEED_BOOST_DROP = 120,
    ACTOR_ABILITY_ENERGY_DROP = 121,
    ACTOR_BATTLE_CROWN = 122,
    ACTOR_BONUS_PERIL_PATH_PANIC_GAME = 124,
    ACTOR_BONUS_LIGHT_FLASH_GAME = 125,
    ACTOR_FLY_SWATTER = 126,
    ACTOR_BONUS_SPOT_LIGHT = 127,
    ACTOR_ENGUARDE_CRATE = 129,
    ACTOR_WORMS_APPLE = 130,
    ACTOR_BOAT_CRATE = 132,
    ACTOR_TRAINING_THROW_BARREL = 133,
    ACTOR_TRAINING_BARREL = 134,
    ACTOR_WORLD_KONG_SWAP_BARREL = 136,
    ACTOR_TROFF_KONG_SWAP_BARREL = 137,
    ACTOR_MOUND = 139,
    ACTOR_KROOL_BANANA_BALLOON = 147,
    ACTOR_RING_ROPE = 148,
    ACTOR_SKIN_BARREL = 149,
    ACTOR_BIG_CANNON_BARREL = 167,
    ACTOR_EXPLODING_CHASER = 175,
    ACTOR_CHASER_ENEMY = 182,
    ACTOR_ARMYDILLO = 185,
    ACTOR_PROJECTILE_ENEMY = 187,
    ACTOR_PLAYER_CAMERA = 188,
    ACTOR_CRANKY_SHOP = 189,
    ACTOR_FUNKY_SHOP = 190,
    ACTOR_CANDY_SHOP = 191,
    ACTOR_NPC_DONKEY = 196,
    ACTOR_NPC_DIDDY = 197,
    ACTOR_NPC_LANKY = 198,
    ACTOR_NPC_TINY = 199,
    ACTOR_NPC_CHUNKY = 200,
    ACTOR_BONUS_REEL_GAME = 218,
    ACTOR_CANNONBALL_BURST_EMITTER = 220,
    ACTOR_FLAME_BURST_EMITTER = 223,
    ACTOR_SPOTLIGHT_FOLLOWER_SUBMERGED = 240,
    ACTOR_KONG_ITEM_ENEMY_DONKEY = 241,
    ACTOR_KONG_ITEM_ENEMY_DIDDY = 242,
    ACTOR_KONG_ITEM_ENEMY_LANKY = 243,
    ACTOR_KONG_ITEM_ENEMY_TINY = 244,
    ACTOR_KONG_ITEM_ENEMY_CHUNKY = 245,
    ACTOR_SPOTLIGHT_FOLLOWER = 249,
    ACTOR_SCRIPTED = 254,
    ACTOR_BONUS_CONTROLLER = 256,
    ACTOR_DOGADON = 294,
    ACTOR_TEXT_BOX = 299
};

enum ScriptedMoveState {
    SCRIPTED_MOVE_FOLLOW_PATH = 12,
    SCRIPTED_MOVE_RIDE_ACTOR = 13,
    SCRIPTED_MOVE_LERP_XZ = 14,
    SCRIPTED_MOVE_LERP_XYZ = 15,
    SCRIPTED_MOVE_FALL = 29
};

enum CountdownTimerPhase {
    COUNTDOWN_STOPPED = 0,
    COUNTDOWN_HOLD = 1,
    COUNTDOWN_RUNNING = 2,
    COUNTDOWN_RESUME = 3,
    COUNTDOWN_TEN_SECONDS_LEFT = 4,
    COUNTDOWN_EXPIRED = 5
};

enum CountdownRunStep {
    COUNTDOWN_RUN_START = 0,
    COUNTDOWN_RUN_TICKING = 1,
    COUNTDOWN_RUN_WARNED = 255
};

enum CarryObjectPhase {
    CARRY_OBJECT_RESTING = 0,
    CARRY_OBJECT_HELD = 1,
    CARRY_OBJECT_DROPPED = 2,
    CARRY_OBJECT_THROWN = 3,
    CARRY_OBJECT_BREAK = 4,
    CARRY_OBJECT_SPIN = 5,
    CARRY_OBJECT_AWAIT_RESPAWN = 10,
    CARRY_OBJECT_HIDDEN = 99
};

// Actor.state of the bonus reel game's controller (bonus/12A0 bonusReelGameUpdate); the A button
// (playerInputHandleAButtonReelGame, E4090) starts the spin and stops the reels.
enum BonusReelGameState {
    REEL_GAME_INSTRUCTIONS = 0,
    REEL_GAME_TIME_UP = 1,
    REEL_GAME_AWAIT_START = 2,
    REEL_GAME_NEW_ROUND = 3,
    REEL_GAME_START_SPIN = 4,
    REEL_GAME_AWAIT_STOP = 5,
    REEL_GAME_REEL_STOPPING = 6,
    REEL_GAME_CHECK_SYMBOLS = 7,
    REEL_GAME_WON = 8,
    REEL_GAME_LOST = 9
};

enum TextScreenKind {
    TEXT_SCREEN_GAME_OVER = 0,
    TEXT_SCREEN_NO_REWARD = 1,
    TEXT_SCREEN_TARGET_COURSE = 2,
    TEXT_SCREEN_TARGET_GAME = 3,
    TEXT_SCREEN_GATED_TARGET_GAME = 4
};

enum ProjectileKind {
    PROJECTILE_KIND_REVERSE_CONTROLS = 1,
    PROJECTILE_KIND_STATUS_EFFECT = 2,
    PROJECTILE_KIND_SLOW = 3
};

enum BannerId {
    BANNER_ROUND = 0,
    BANNER_DONKEY = 30,
    BANNER_DIDDY = 31,
    BANNER_LANKY = 32,
    BANNER_TINY = 33,
    BANNER_CHUNKY = 34,
    BANNER_KING = 35,
    BANNER_K = 36,
    BANNER_ROOL = 37,
    BANNER_KONG = 38
};

enum ActorClass {
    ACTOR_CLASS_PLAYER = 1,
    ACTOR_CLASS_ENEMY = 2,
    ACTOR_CLASS_PROJECTILE = 4,
    ACTOR_CLASS_OBJECT = 8,
    ACTOR_CLASS_NPC = 64,
    ACTOR_CLASS_BOSS = 128
};

typedef struct Actor {
    /* 0x000 */ void *animState;
    /* 0x004 */ ActorSub4 *sub4;
    /* 0x008 */ Mtx *boneMtx;               // sub4->boneMtx[gGfxBufferIndex] (actorCheckWorldBounds)
    /* 0x00C */ f32 modelMtx[4][4];
    /* 0x04C */ void *overrideModel;        // drawn instead of animState when set
    /* 0x050 */ void *stateModel;           // drawn instead of both when set
    /* 0x054 */ s32 instanceId;
    /* 0x058 */ u32 actorType;
    /* 0x05C */ u16 collisionFlags;
    /* 0x05E */ u8 unk5E[2];
    /* 0x060 */ u32 flags;
    /* 0x064 */ u32 renderFlags;
    /* 0x068 */ u16 flags2;
    /* 0x06A */ u16 contactFlags;
    /* 0x06C */ u16 prevContactFlags;
    union {
        /* 0x06E */ s16 soundSlots[2];
        /* 0x06E */ s16 beepFrames;    // lock-on cursor: frames since its last beep, which plays once this passes the
                                       // beepInterval of the cursor (BC3B0.c actorUpdateLockOnCursor)
    };
    union {
        /* 0x072 */ s16 soundTimer;       // sound frame timer: counts up while sound 0x131 plays (its pitch, 7130.c), down holding 0x130 (race/36B0.c)
        /* 0x072 */ s16 soundAnimId; // anim id slot 0's script sound is bound to, stopped when the anim changes (19A00.c, 7130.c)
    };
    /* 0x074 */ f32 soundVolume;
    /* 0x078 */ u8 floorTriSurface[4];
    /* 0x07C */ f32 x;
    /* 0x080 */ f32 y;
    /* 0x084 */ f32 z;
    /* 0x088 */ f32 prevX;
    /* 0x08C */ f32 prevY;
    /* 0x090 */ f32 prevZ;
    /* 0x094 */ f32 attachWorldX;
    /* 0x098 */ f32 attachWorldZ;
    /* 0x09C */ f32 peakY;
    /* 0x0A0 */ f32 prevPeakY;
    /* 0x0A4 */ f32 floorY;
    /* 0x0A8 */ f32 meshFloorY;
    /* 0x0AC */ f32 waterY;
    /* 0x0B0 */ s8 waterPathId[4];
    /* 0x0B4 */ f32 distToFloor;
    /* 0x0B8 */ f32 speedXZ;
    /* 0x0BC */ f32 prevSpeedXZ;
    /* 0x0C0 */ f32 speedY;
    /* 0x0C4 */ f32 accelY;
    /* 0x0C8 */ f32 terminalSpeedY;
    /* 0x0CC */ u8 floorNodeId;
    /* 0x0CD */ u8 lightNodeId;
    /* 0x0CE */ s16 boundingRadius;
    /* 0x0D0 */ u8 floorSurfaceType;
    /* 0x0D1 */ u8 floorSlopeType;
    /* 0x0D2 */ u8 padD2[2];
    /* 0x0D4 */ void *floorTiltEntry;
    /* 0x0D8 */ s16 floorTiltYaw;
    /* 0x0DA */ s16 floorTiltPitch;
    /* 0x0DC */ s16 floorSlopeYaw;
    /* 0x0DE */ s16 floorSlopePitch;
    /* 0x0E0 */ f32 floorSlopeFactor;
    /* 0x0E4 */ s16 pitch;
    /* 0x0E6 */ s16 yaw;
    /* 0x0E8 */ s16 roll;
    /* 0x0EA */ s16 targetYaw;
    union {
        struct {
            union {
                /* 0x0EC */ s16 unkEC;      // per-type scratch, held: critter text 0x10A zeroes it at spawn, nothing reads it (critter/4840.c)
                /* 0x0EC */ s16 arrowAngle; // screen angle in degrees of the hint arrows actorDrawAnimatedEffect draws (90D80.c;
                                            // written by C8C10.c, 9DD70.c, A6280.c, race/A960.c)
                /* 0x0EC */ s16 lastRoll;   // camera actor: the pitch (up-vector roll) applied last frame, read as skyRoll (201B0.c, 8F4B0.c)
                /* 0x0EC */ s16 alphaStep;  // flying enemy: alpha fade step per frame, random 15..21 (B7490.c swoop/return)
                /* 0x0EC */ s16 sideAngle;  // minecart type 0x11C escort: side offset angle, times yawSpeed = -1/+1 (minecart/25F0.c)
                /* 0x0EC */ s16 waypointYaw; // K. Rool Chunky phase 0x127: yaw toward the next waypoint, faced away (+0x800) while
                                             // it backs there at speed -150 (boss/C920.c)
                /* 0x0EC */ s16 flybySfxStage; // sound 0x128 played as it passes the camera: flame projectiles 0x1E/0x3B/0x63/0x6C
                                               // 0 = not yet, 1 = played (936B0.c); minecart follower 0x11F 0/2 = play it when near,
                                               // 1 = wait until far, 3 = done (minecart/25F0.c)
                /* 0x0EC */ s16 orbitRadius; // type 0xAA: radius of its orbit around the midpoint to the player, half that distance (A6280.c)
                /* 0x0EC */ s16 attackArc;  // type 0x106 armored enemy: max angle to the target to attack (behaviourIsTargetWithinAngle),
                                            // 6000, -1 = any once its armor piece is knocked off (B2CE0.c)
                /* 0x0EC */ s16 hoverHeight; // type 0x108: height above the player, 60 at spawn (x/z follow the player only at 60),
                                             // sinks to 16 while shown (yawSpeed), rises again and despawns past 60 (C8C10.c)
            };
            /* 0x0EE */ s16 moveYaw;
        };
        /* 0x0EC */ u32 animLastFrame; // currentActorAnimTryIdleVariant frame cursor (actorSparkCutsceneUpdate, A6280.c)
    };
    /* 0x0F0 */ s16 movePitch;
    /* 0x0F2 */ s16 arcMoveYaw;
    /* 0x0F4 */ s16 arcYawMin;
    /* 0x0F6 */ s16 arcYawMax;
    /* 0x0F8 */ s16 arcSpeedCapMax;
    /* 0x0FA */ s16 arcSpeedCap;
    /* 0x0FC */ u8 hasArcBounds;
    /* 0x0FD */ u8 collisionHit;
    /* 0x0FE */ u8 padFE[2];
    /* 0x100 */ f32 attachLocalX; // attach point in the model node's local space (collisionAttachActorToObjectNode)
    /* 0x104 */ f32 attachLocalY;
    /* 0x108 */ f32 attachLocalZ;
    /* 0x10C */ s16 cutsceneId;
    /* 0x10E */ u8 attachPartId;
    /* 0x10F */ s8 attachBone; // attached model bone (modelSlotBuildTransformMatrix), -1 = none
    /* 0x110 */ u8 attachMode;
    /* 0x111 */ u8 unk111[3];
    /* 0x114 */ ActorList *riderList;
    /* 0x118 */ struct PathFollowState *pathFollow;
    /* 0x11C */ struct Actor *parentActor;
    /* 0x120 */ f32 collisionScaleOverride;
    /* 0x124 */ void *spawnData;
    /* 0x128 */ s16 alpha;
    /* 0x12A */ s16 drawDistance;
    /* 0x12C */ s16 chunkIndex;
    /* 0x12E */ u8 pad12E;
    /* 0x12F */ u8 attachNodeIndex;
    /* 0x130 */ u8 cullMarginX;
    /* 0x131 */ u8 cullMarginY;
    /* 0x132 */ s16 interactionType;
    /* 0x134 */ s16 health;
    /* 0x136 */ s16 damage;
    /* 0x138 */ s32 callbackMask;
    /* 0x13C */ ActorCallbackNode *callbacks;
    /* 0x140 */ ActorSub140 *collision;
    /* 0x144 */ u8 collisionMode;
    /* 0x145 */ u8 unk145;
    /* 0x146 */ s16 segmentFlags;
    /* 0x148 */ void *segmentBuffers[2]; // per gfx buffer (renderActorEntryBuildDisplayList indexes gGfxBufferIndex)
    /* 0x150 */ struct CollisionStaticTri *floorTriangle;
    /* 0x154 */ u8 state;
    union {
        /* 0x155 */ u8 subState;         // step / in-state counter of `state`, reset with every state change
        /* 0x155 */ u8 projectileKind; // type 0x116: ProjectileConfig.type, read by playerHandleDamageReaction (7CA80.c)
        /* 0x155 */ u8 menuCharacter;  // type 0x151: selected character index (menuCharacterSelectUpdateActor, 3E10.c)
        /* 0x155 */ u8 optionCursor;   // type 0x157: highlighted option, 2 = quit chosen (hudTwoOptionMenuUpdate, ACDC0.c)
        /* 0x155 */ u8 counterValue;   // type 0x58: number shown by textUpdateTwoDigitCounter (9DD70.c)
    };
    /* 0x156 */ u8 mirrorCount;
    /* 0x157 */ u8 unk157;
    /* 0x158 */ AnimNode *animList;
    /* 0x15C */ s16 spawnTimer;
    /* 0x15E */ u8 eyeHeight;
    union {
        /* 0x15F */ u8 unk15F;        // per-type scratch byte, held: fairy 0xE4 zeroes it at init, nothing reads it (BDEE0.c)
        /* 0x15F */ u8 fadeValue;     // 0..0xFF level ramped in/out: text marker (9DD70.c), options menu (menu/0.c),
                                      // shop cost prompt (menu/1AF0.c), menu light (menu/E550.c)
        /* 0x15F */ u8 orbitGlow;     // tag-barrel kong highlight 3..15, copied into tintA (80150.c)
        /* 0x15F */ u8 ringCountdown; // type 0x107 sprite ring: rings (or frames) left, nonzero = hurts (936B0.c, 9BF30.c)
        /* 0x15F */ u8 wavesLeft;     // type 0x102 shockwave: generations still to spawn (936B0.c, A2F10.c)
        /* 0x15F */ u8 targetNumber;  // numbered targets: spawner's expected number, each target's own (C8C10.c, 9DD70.c)
        /* 0x15F */ u8 sequenceIndex; // next entry of the gTargetCourseTargetIds actor sequence (C2A90.c, A6280.c)
        /* 0x15F */ u8 followerCount; // minecart follower spawner: followers alive (minecart/25F0.c)
        /* 0x15F */ u8 savedYaw;      // camera actor: orbit yaw in 1/255 turns for the next reset (201B0.c, CC800.c)
        /* 0x15F */ u8 stageStatus;   // K. Rool Tiny phase boss/minions: 1 = active, 2 = done (boss/B100.c)
        /* 0x15F */ u8 dropMode;      // bouncing drops: 1 = not collectable on the first bounce, 2 = never expires (AA960.c)
        /* 0x15F */ u8 timerMode;     // type 0xB0 countdown timer: 6 = seconds only, 0xB = mm:ss:hh, also runs on camera paths (A7710.c)
        /* 0x15F */ u8 textScreenId;  // type 0x156 text screen: which screen, picks the button actions (ACDC0.c)
        /* 0x15F */ u8 reelSymbol;    // bonus slot reel: symbol index under the payline (bonus/12A0.c)
        /* 0x15F */ u8 bannerId;      // type 0x104 banner: text / sprite / round number to show (A2F10.c, 1295B0.c)
        /* 0x15F */ u8 formationIndex; // type 0x94 group: 0 = leader, 1..11 children, group = index / 3 (A2F10.c)
        /* 0x15F */ u8 debrisUpright; // type 0xED tumble debris: nonzero = drawn upright, 0 = flipped (B2CE0.c)
        /* 0x15F */ u8 pathHandle;    // behaviour state 8: pathPlayback handle from pathPlaybackStart, walked every frame (12E800.c)
        /* 0x15F */ u8 camSegListIndex; // camera path look / follow actor: gCamActivePaths->segLists index, clamps the spline keys
                                      // around yawSpeed (camComputeEyeFocus, 201B0.c); zeroed by look actors Mad Jack 0xD8 at
                                      // init (boss/52B0.c) and the race opponent 0xC0 after its result path (race/0.c)
        /* 0x15F */ u8 hasOwnHitNode; // type 0xFF light pulse: nonzero = own model node sized with the pulse, hurts players even
                                      // while attached to a host; 1 from fastGrow (89250.c, A2F10.c)
        /* 0x15F */ u8 bonusPicked;   // 1 = the one of spawn nodes 0x11..0x18 the bonus controller picked (challenge 9, bonus/0.c);
                                      // melee patrol enemy 0xEE on map 0xA5: defeating it sets cs model state 0 to 0xA (B2CE0.c)
        /* 0x15F */ u8 goalTriggerHits; // bonus controller 0x100, challenges 12/13: volume trigger 0x27 hits, the third sets cs
                                        // model state 2 to 0xA (bonus/0.c)
        /* 0x15F */ u8 isPlaying;     // type 0x2E Turtle Trouble game: 1 while state 0 (shots accepted), else 0, set every frame (bonus/2690.c)
        /* 0x15F */ u8 carriesKongItem; // kong item enemies 0xF1..0xF5: 1 = its kong's flag-grid 0x1D5 item of this world is not
                                        // collected yet, spawned (sfxSpawnTableNodes) on defeat (B5EC0.c)
        /* 0x15F */ u8 followNode;    // scripted actor state 0xD (command 26): node of the target actor it sits on, 0 = its origin (C4620.c)
        /* 0x15F */ u8 goalMetAndPhase; // type 0xE9 count goal (maps 6/0x37/0x6A): bit 7 = count reached (reward spawned at
                                        // timer 0x5A), bits 0-6 = phase: 0 wait for flags 0x2000000, 1 wait for its clear, 2 done (C8C10.c)
        /* 0x15F */ u8 itemRaise;     // type 0x108: extra height 20 while it holds the flag item it spawned (movePitch), added to y (C8C10.c)
        /* 0x15F */ u8 camEyeYawDeg;  // minecart escort 0x11C: camera eye yaw in degrees for camSetTarget, 180 counted down by 12 (minecart/25F0.c)
        /* 0x15F */ u8 trackIndex;    // minecart follower 0x11F: gMinecartTrackPoints track it chases (yawSpeed = point index), from
                                      // the player cart's route cursor (minecart/25F0.c)
    };
    union {
        /* 0x160 */ f64 splineT;
        /* 0x160 */ u32 frameCursor; // currentActorAnimTryIdleVariant frame cursor (critterFlutterFlyUpdate, 3340.c)
    };
    /* 0x168 */ s16 yawSpeed;
    /* 0x16A */ u8 tintR;
    /* 0x16B */ u8 tintG;
    /* 0x16C */ u8 tintB;
    /* 0x16D */ u8 tintA;
    /* 0x16E */ u8 shadowScale[6];
    // Component pointers: actorAllocate stores one pointer per entry of the type's component
    // list (gActorTypeComponents[type], 0 to 5 entries) from 0x174 on, the component data from the
    // next 8-byte boundary. 0x174 is the first component; 0x178, 0x17C... are pointers only
    // for types with that many components (for 1-component types 0x178 is already the
    // component's data), so they stay in per-type views { Actor base; T *unk178; ... }.
    /* 0x174 */ void *customState;
} Actor; // size = 0x178, the block actorAllocate gives a type with no components

// Second component (Actor 0x178) of the pulsing actor types: actorUpdatePulseIntensity (BB300) ramps the light
// intensity through phase; behaviourPulseEnemyUpdate (BB300) keeps a yaw sway there. Reached through per-type views
// { Actor base; PulseState *pulse; } (A6280, BB300).
typedef struct PulseState {
    /* 0x0 */ u8 intensity;
    /* 0x1 */ u8 phase;
    /* 0x2 */ s16 yawSway; // +-0x8C on a sharp turn, added to yaw and decayed by 1% per frame
} PulseState;

// customState of the drop-and-bounce pickups: actorDropBounceExpireUpdate (AA960) counts the bounces, sets
// collectable on landing and flagId from the spawn data; gridCollectActorsInRange (F9450) passes flagId to
// flagTempRegister. sprite is the attached EffectNode (effectSpawnAttachedSprite).
typedef struct DropBounceState {
    /* 0x0 */ u8 bounceCount;
    /* 0x1 */ u8 collectable;
    /* 0x2 */ u8 pad2[2];
    /* 0x4 */ struct EffectNode *sprite;
    /* 0x8 */ u16 expireTimer;
    /* 0xA */ s16 flagId;
} DropBounceState; // size = 0xC

enum ParticlePathId {
    PARTICLE_PATH_ACTOR_NODE = 254,
    PARTICLE_PATH_NONE = 255
};

// Third component (Actor 0x17C) of the scripted actors (C4620.c behaviours; cutscene commands 0x33, 0x34
// and 0x3C address it in camPathCommandDispatch, 2C910.c).
typedef struct ScriptedActorState {
    /* 0x00 */ u16 animAssetId; // controllerAnimInit asset; also selects the kind's behaviour
    /* 0x02 */ s16 yawFrom;
    /* 0x04 */ s16 yawTo;
    /* 0x06 */ s16 pitchFrom;
    /* 0x08 */ s16 pitchTo;
    /* 0x0A */ s16 rollFrom;
    union {
        /* 0x0C */ s16 rollTo;
        struct {
            /* 0x0C */ u8 rollToHi;
            /* 0x0D */ u8 rollToLo; // cutscene command 0x3C ORs into this byte (lbu/sb 13, 2C910)
        };
    };
    /* 0x0E */ s16 zoneTo;
    /* 0x10 */ s16 zoneFrom;
    /* 0x12 */ u8 pad12[2];
    /* 0x14 */ f32 scaleFrom;
    /* 0x18 */ s16 unk18;
    /* 0x1A */ s16 unk1A;
    /* 0x1C */ u16 lerpSteps;
    /* 0x1E */ u16 lerpTimer;
    /* 0x20 */ u8 pad20[2];
    /* 0x22 */ u8 particleScalePct;
    /* 0x23 */ u8 yawSteps;
    /* 0x24 */ u8 yawTimer;
    /* 0x25 */ u8 pitchSteps;
    /* 0x26 */ u8 pitchTimer;
    /* 0x27 */ u8 rollSteps;
    /* 0x28 */ u8 rollTimer;
    /* 0x29 */ u8 scaleSteps;
    /* 0x2A */ u8 scaleTimer;
    /* 0x2B */ u8 pad2B;
    /* 0x2C */ u8 anchorNode;
    /* 0x2D */ u8 pathId;
    /* 0x2E */ u8 pathSpeed;
    /* 0x2F */ u8 pathPlayback;
    /* 0x30 */ u8 particlePath;
    /* 0x31 */ u8 particleCount;
    /* 0x32 */ u8 particleColor;
    /* 0x33 */ u8 particleSprite;
} ScriptedActorState; // size = 0x34

typedef struct ScriptedActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ void *chains;
    /* 0x17C */ ScriptedActorState *scriptState;
} ScriptedActor;

// One damped spring of a kong chain node (F56F0 steps it: playerWeaponCalculateTrajectory24).
typedef struct KongSpring {
    /* 0x0 */ f32 offset; // rest angle: the per-kind table value, mirrored for the second chain
    /* 0x4 */ f32 angle;
    /* 0x8 */ f32 velocity;
} KongSpring;

typedef struct KongChainNode {
    /* 0x00 */ KongSpring springX;
    /* 0x0C */ KongSpring springY;
} KongChainNode;

// Kong actor second component (Actor 0x178), filled by kongChainInit (CC800) per kind: DK (2) one chain of
// 4 nodes, Diddy (3) one of 11, Tiny (5) two mirrored chains of 8; F56F0 steps it.
typedef struct KongChain {
    /* 0x000 */ f32 prevAngle;
    /* 0x004 */ f32 prevY;
    /* 0x008 */ f32 prevVelY;
    /* 0x00C */ f32 sway;
    /* 0x010 */ f32 weight;
    /* 0x014 */ u8 holdTimer;
    /* 0x015 */ u8 pad15[3];
    /* 0x018 */ s32 kind; // the kong's actor type
    /* 0x01C */ KongChainNode nodes[12];
} KongChain; // size = 0x13C

// Kong (player) actor: its second component pointer (0x178) is the KongChain array kongChainInit fills.
typedef struct KongActor {
    /* 0x000 */ Actor base;
    /* 0x178 */ KongChain *chains;
} KongActor;

typedef struct ZoneVertex {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 z;
} ZoneVertex;

typedef struct ZoneEntry {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 z;
    /* 0x6 */ u8 flags;
    /* 0x7 */ u8 radius;
    /* 0x8 */ u8 height;
    /* 0x9 */ u8 pad9;
} ZoneEntry; // size = 0xA

typedef struct Zone {
    /* 0x00 */ s16 minX;
    /* 0x02 */ s16 minZ;
    /* 0x04 */ s16 maxX;
    /* 0x06 */ s16 maxZ;
    /* 0x08 */ s16 vertexCount;
    /* 0x0A */ u8 padA[2];
    /* 0x0C */ ZoneVertex *vertices;
    /* 0x10 */ s16 entryCount;
    /* 0x12 */ u8 pad12[2];
    /* 0x14 */ ZoneEntry *entries;
    /* 0x18 */ u8 id;
    /* 0x19 */ u8 floorQueryMode;
    /* 0x1A */ u8 pad1A[2];
    /* 0x1C */ Actor *occupant;
    /* 0x20 */ u8 attachedCount;
    /* 0x21 */ u8 pad21[3];
} Zone; // size = 0x24

// The map's zone table (gZoneTable): count + array of Zone (1295B0.c, C2A90.c).
typedef struct ZoneTable {
    /* 0x0 */ s16 count;
    /* 0x2 */ u8 pad2[2];
    /* 0x4 */ Zone *zones;
} ZoneTable;

enum BonusChallengeType {
    BONUS_DEFEAT_ENEMIES = 0,
    BONUS_COLLECT_COINS = 2,
    BONUS_SURVIVE_TIMER = 3,
    BONUS_PICK_RANDOM_NODE = 9,
    BONUS_FORCED_KONG = 15
};

// Map spawn node; a behaviour actor's gBehaviourAnimState and gBehaviourExtraState both point
// at its node (behaviourFrameBegin: both = gBehaviourWorkState->node).
typedef struct SpawnNode {
    /* 0x00 */ u8 baseEntryIndex;
    /* 0x01 */ u8 pad1;
    /* 0x02 */ s16 yaw;
    /* 0x04 */ s16 x;
    /* 0x06 */ s16 y;
    /* 0x08 */ s16 z;
    /* 0x0A */ union {
        s16 unkAWide; // lh users (armadillo patrol, explodingChaserUpdate, actorUpdateLockOnCursor, behaviourPickRandomTargetY)
        u8 stateIdIndex; // spawn controller (actor type 0xFE): its controller state id is sSpawnControllerStateIds[stateIdIndex] (spawnNodeInitActorFromEntry, 1295B0.c)
        struct {
            u8 followerSpawnInterval; // minecart follower, state 6: frames between 0x11F follower spawns (minecartFollowerBehaviour, minecart/25F0.c)
            u8 followerPhaseFrames;   // minecart follower: state-6 phase length, loaded into the timer; 0 ends it (minecartFollowerChildBehaviour, minecart/25F0.c)
        };
        u8 attachNode; // zone-occupant model node to ride, 0 = none (behaviourAttachToZoneOccupant, behaviourRockingWalk, behaviourFairyIdle1-3, BDEE0.c)
        struct {
            u8 targetCount; // bonus: items to collect (bonusControllerUpdate, bonus/0.c)
            u8 timeLimit;   // bonus: hudSpawnCountdownTimer seconds (bonusControllerUpdate, bonusMazeChallengeUpdate, bonus/0.c)
        };
        struct {
            u8 hoverHeight; // fly patrol: seeds FlyPatrolComponent.hoverHeight (behaviourFlyPatrolWithCallback, actorAirPatrolStep, B7490.c)
            u8 climbRate;   // fly patrol: y += climbRate / 32 (or / 64) per frame below the hover height; 0 -> 0x28 (same functions)
        };
        struct {
            u8 burstLength;   // emitters: frames (shots) per burst, loaded into timer (actorUpdatePeriodicParticleEmitter, actorUpdateAimedProjectileEmitter, actorUpdateBurstProjectileEmitter, BC3B0.c)
            u8 burstInterval; // emitters: frames between bursts (same functions)
        };
    };
    /* 0x0C */ u8 targetSpeed;
    union {
        /* 0x0D */ u8 chaseSpeed;            // run/chase speed (actorSetTargetSpeed, behaviourSetChaseState, speedXZ users)
        /* 0x0D */ u8 burstStartDelay; // burst emitter: frames before the first burst (actorUpdateBurstProjectileEmitter, BC3B0.c)
    };
    /* 0x0E */ u8 zoneId;
    /* 0x0F */ u8 scale;
    /* 0x10 */ u8 actorState;
    /* 0x11 */ u8 pathCount;
    /* 0x12 */ u8 initialState;
    /* 0x13 */ u8 id;
    union {
        /* 0x14 */ u8 respawnDelay;
        /* 0x14 */ u8 challengeType; // bonus controller: challenge kind 0..16, selects the setup, trigger and win/lose rules (bonusControllerUpdate, bonus/0_controller.c)
    };
    /* 0x15 */ u8 pad15[3];
    /* 0x18 */ Actor *actor;
    /* 0x1C */ Zone *zone;
    /* 0x20 */ u8 (*path)[2];
    /* 0x24 */ s16 respawnTimer;
    /* 0x26 */ s16 animId0;
    /* 0x28 */ s16 animId1;
    /* 0x2A */ s16 animId2;
    /* 0x2C */ f32 turnAnimScale;
    /* 0x30 */ f32 shadowScale;
    /* 0x34 */ f32 nearTurnSpeedScale;
    /* 0x38 */ f32 animSpeedScale;
    /* 0x3C */ f32 minAnimSpeed;
    /* 0x40 */ s16 chunkIndex;
    /* 0x42 */ u8 state;
    /* 0x43 */ u8 spawnCount;
    /* 0x44 */ u8 entryIndex;
    /* 0x45 */ u8 pad45;
    /* 0x46 */ u16 flags;
} SpawnNode; // size = 0x48

// The map's spawn node list (gSpawnNodeList): count + array of SpawnNode (1295B0.c).
typedef struct SpawnNodeList {
    /* 0x0 */ s16 count;
    /* 0x2 */ u8 pad2[2];
    /* 0x4 */ SpawnNode *nodes;
} SpawnNodeList;

// One 0x18-byte row of the spawn table gSpawnEntryTable, indexed by SpawnNode.entryIndex
// (spawnNodeInitActorFromEntry and the spawn paths in 1295B0.c; behaviourUpdateShadowAlpha in 12E800.c).
typedef struct SpawnEntry {
    /* 0x00 */ u16 actorType;
    /* 0x02 */ u16 spawnArg;
    /* 0x04 */ s16 scriptId;
    /* 0x06 */ u8 pad6[2];
    /* 0x08 */ u32 actorFlags;
    /* 0x0C */ u8 headYawLimit;
    /* 0x0D */ u8 headPitchMinDist;
    /* 0x0E */ u8 spawnRange;
    /* 0x0F */ u8 wanderInterval;
    /* 0x10 */ u8 turnRate;
    /* 0x11 */ u8 moveYawRate;
    /* 0x12 */ u8 wanderDegrees;
    /* 0x13 */ u8 acceleration;
    /* 0x14 */ u8 shadowScaleX; // shadow billboard width scale (behaviourUpdateShadowAlpha); copied to Actor.unk16E[0]
    /* 0x15 */ u8 shadowScaleZ; // shadow billboard depth scale; copied to Actor.unk16E[1]
    /* 0x16 */ u8 engageState;
    /* 0x17 */ u8 animSpeedDivisor;
} SpawnEntry; // size = 0x18

// gBehaviourWorkState: actor component 31 (gActorComponentSizes[31] = 0x40), the first component of every
// actor type whose update calls behaviourFrameBegin.
typedef struct BehaviourWorkState {
    /* 0x00 */ SpawnNode *node;
    /* 0x04 */ Actor *targetActor; // behaviourFrameBegin copies it to gBehaviourTargetActor
    /* 0x08 */ s16 targetYaw; // yaw actorTurnTowardTarget eases toward
    /* 0x0A */ s16 targetX;
    /* 0x0C */ s16 targetY;
    /* 0x0E */ s16 targetZ;
    /* 0x10 */ s16 lastValidX; // spawn position, then the last position inside the zone (restored on leaving it)
    /* 0x12 */ s16 lastValidY;
    /* 0x14 */ s16 lastValidZ;
    /* 0x16 */ s16 targetAnimId; // target model animId when last synced (behaviourFrameBegin)
    /* 0x18 */ u16 stepCount;
    /* 0x1A */ u16 flags;
    /* 0x1C */ u16 prevFlags; // flags before the current zone update
    /* 0x1E */ u8 turnRate; // SpawnEntry.turnRate
    /* 0x1F */ u8 moveYawRate; // SpawnEntry.moveYawRate
    union {
        /* 0x20 */ u8 searchTimer;       // chase countdown: reachable-point retry cooldown, state 0x35 search time (behaviourCheckTargetCollisionMode, enemyAggroStateUpdate, 12E800.c)
        /* 0x20 */ u8 stuckFrames; // patrol: +2 per frame while x/z do not move, > 0x10 forces the waypoint reached (patrolPathStep, 12E800.c)
    };
    /* 0x21 */ u8 wanderDegrees; // SpawnEntry.wanderDegrees
    /* 0x22 */ u8 wanderTimer; // counts down to the next wander turn
    /* 0x23 */ u8 wanderInterval; // SpawnEntry.wanderInterval
    union {
        /* 0x24 */ u8 wanderAngle; // random 0..179, in 2-degree steps
        /* 0x24 */ u8 routeRow; // race opponents: current route row (race/0.c)
    };
    /* 0x25 */ u8 waypointIndex; // current zone entry / path step (bit 7: direction in 12E800)
    /* 0x26 */ s16 targetSpeed;
    union {
        /* 0x28 */ u32 idleAnimFrame; // gFrameCounter when the idle variant last played (currentActorAnimTryIdleVariant)
        /* 0x28 */ u32 animBounceState; // boss/8520.c: packed anim frame (& 0xF), direction bit 0x80, flag 0x8000
    };
    /* 0x2C */ s16 timer;
    union {
        /* 0x2E */ s16 countdown;       // countdown: set, decremented to 0 (BC3B0.c, BDEE0.c, C2A90.c, C8C10.c, CB230.c, race/0.c, boss/9230.c)
        /* 0x2E */ s16 riseSpeed;   // Army Dillo rocket rise: +10/+4 per frame, capped 0x12C, copied to speedY (bossArmydilloStep, boss/0.c)
        /* 0x2E */ s16 spinSpeed;   // Mad Jack state 0x46: signed yaw step, eased by +-2 within +-0x32 (bossMadJackStep, boss/52B0.c)
        /* 0x2E */ s16 emergeDepth; // state 0x36 emerge: distance below the node the rise starts from (behaviourUpdateContactAndState, 12E800.c)
    };
    /* 0x30 */ f32 scale;
    /* 0x34 */ u8 lastMoveTier; // playerSelectMoveTier result last applied (0xFF = none)
    /* 0x35 */ u8 acceleration; // SpawnEntry.acceleration
    /* 0x36 */ u8 chaseState;
    /* 0x37 */ u8 engageState; // SpawnEntry.engageState
    /* 0x38 */ u8 stationaryFrames;
    /* 0x39 */ u8 emergeTimer;
    /* 0x3A */ u8 pad3A[6];
} BehaviourWorkState; // size = 0x40

enum MpPickupEffect {
    MP_PICKUP_LARGE = 0,
    MP_PICKUP_KNOCKBACK_OTHERS = 1,
    MP_PICKUP_SPRINT = 2,
    MP_PICKUP_LIGHT_PULSE = 3,
    MP_PICKUP_RANDOM = 4
};

// gActivePlayerState: typedef only; other files still declare gActivePlayerState with their own types.
typedef struct PlayerState {
    /* 0x000 */ s16 prevState;
    /* 0x002 */ u8 pad2[2];
    /* 0x004 */ f32 maxSpeed;
    /* 0x008 */ s16 moveDir;
    /* 0x00A */ s16 targetYaw;
    /* 0x00C */ s16 prevPrevTargetYaw;
    /* 0x00E */ s16 prevTargetYaw;
    /* 0x010 */ s16 actionTimer;
    /* 0x012 */ s16 subTimer;
    /* 0x014 */ s16 pitchAngle;
    /* 0x016 */ s16 homingStrength;
    /* 0x018 */ s16 unk18;
    /* 0x01A */ u8 pad1A[2];
    /* 0x01C */ f32 slideSpeed;
    /* 0x020 */ f32 actualSpeedXZ;
    /* 0x024 */ s16 swimFrames;
    /* 0x026 */ s16 traction;
    /* 0x028 */ s16 sharpTurn;
    /* 0x02A */ u8 pad2A[2];
    /* 0x02C */ f32 airAccel;
    /* 0x030 */ f32 decelRate;
    /* 0x034 */ f32 stopSpeed;
    /* 0x038 */ f32 targetSpeed;
    /* 0x03C */ s16 airTimer;
    /* 0x03E */ s16 approachTimer;
    /* 0x040 */ s16 approachYaw;
    /* 0x042 */ u8 fallTimer;
    /* 0x043 */ u8 pad43[5];
    /* 0x048 */ s16 turnRate;
    /* 0x04A */ u8 pad4A[2];
    /* 0x04C */ s16 moveTier;
    /* 0x04E */ s16 animIndex;
    union {
        /* 0x050 */ s16 gravityDelay;     // air states: frames playerApplyGravity holds gravity off (CEAE0.c; set in EFDC0.c/E4090.c)
        /* 0x050 */ s16 idleDelay; // swim states 0x7F/0x4F: frames still before the idle animation (D5E10.c; playerWarpToSpawnPoint, CC800.c)
    };
    /* 0x052 */ u8 pad52[2];
    /* 0x054 */ f32 jumpVelocityY;
    /* 0x058 */ s32 jumpTimer;
    /* 0x05C */ u32 jumpStartTime;
    /* 0x060 */ u32 lastZPressTick;
    /* 0x064 */ s16 unk64;
    /* 0x066 */ u8 pad66[2];
    /* 0x068 */ f32 slideLaunchSpeed;
    /* 0x06C */ f32 launchSpeedXZ;
    /* 0x070 */ s16 launchYaw;
    /* 0x072 */ u8 pad72[2];
    /* 0x074 */ f32 launchSpeedY;
    /* 0x078 */ f32 pickupStepX;
    /* 0x07C */ f32 pickupStepZ;
    /* 0x080 */ s16 pickupYaw;
    /* 0x082 */ u8 pad82[2];
    /* 0x084 */ u32 idleAnimFrame;
    /* 0x088 */ Actor *actor;
    /* 0x08C */ u8 gunDrawn;
    /* 0x08D */ u8 hitStatus;
    /* 0x08E */ u8 recoilTimer;
    /* 0x08F */ u8 recentShotCount;
    /* 0x090 */ u8 gunHand;
    /* 0x091 */ u8 lastFireHand;
    /* 0x092 */ u8 pad92[2];
    /* 0x094 */ f32 forwardSpeed;
    /* 0x098 */ f32 walkFacingYaw;
    /* 0x09C */ f32 walkStartX;
    /* 0x0A0 */ f32 walkStartZ;
    /* 0x0A4 */ f32 walkEndX;
    /* 0x0A8 */ f32 walkEndZ;
    /* 0x0AC */ f32 walkProgress;
    /* 0x0B0 */ f32 launchTargetX;
    /* 0x0B4 */ f32 launchTargetY;
    /* 0x0B8 */ f32 launchTargetZ;
    /* 0x0BC */ s16 hitActorType;
    /* 0x0BE */ s16 hitActorId;
    /* 0x0C0 */ s16 twirlTimer;
    union {
        /* 0x0C2 */ s16 slopeFrames;    // frames on a slope, >= 0x15 slides (playerUpdateSlopeSlidePhysics, CEAE0.c)
        /* 0x0C2 */ s16 rideSpin; // state 0x38: spin added to the ridden actor, decays by 7 (playerStateRidingActor, D5E10.c; EFDC0.c)
    };
    /* 0x0C4 */ struct GfSndState *sfxHandle;
    /* 0x0C8 */ s16 chargeTimer;
    /* 0x0CA */ u8 barrelCooldown;
    /* 0x0CB */ u8 padCB;
    /* 0x0CC */ s16 tumblePhase;
    /* 0x0CE */ u8 padCE[2];
    /* 0x0D0 */ u32 bubbleFrame;
    /* 0x0D4 */ s16 surfaceTimer;
    /* 0x0D6 */ s16 breathTimer;
    /* 0x0D8 */ u8 prevHasArcBounds;
    /* 0x0D9 */ u8 padD9[3];
    /* 0x0DC */ Actor *damageSource;
    /* 0x0E0 */ f32 wallContactX;
    /* 0x0E4 */ f32 wallContactZ;
    /* 0x0E8 */ u8 stateStep;
    /* 0x0E9 */ u8 padE9;
    /* 0x0EA */ s16 wallNormalYaw;
    /* 0x0EC */ s16 hangFacingYaw;
    /* 0x0EE */ u8 padEE[2];
    /* 0x0F0 */ f32 ledgeY;
    /* 0x0F4 */ f32 prevLedgeY;
    /* 0x0F8 */ u8 hangInputDelay;
    /* 0x0F9 */ u8 padF9[3];
    /* 0x0FC */ s32 invulnTimer;
    /* 0x100 */ s32 respawnTimer;
    /* 0x104 */ Actor *camActor;
    union {
        /* 0x108 */ f32 tumbleTimer;     // frame countdown per tumble phase (playerStateKnockbackTumble, D5E10.c)
        /* 0x108 */ f32 wiggleSide; // last stick side, 0.0f/1.0f (playerInputWiggleOffStatusEffect, E4090.c)
    };
    /* 0x10C */ s8 ledgeHangOffset;
    /* 0x10D */ u8 pad10D;
    /* 0x10E */ s16 headScreenX;
    /* 0x110 */ s16 headScreenY;
    /* 0x112 */ s16 feetScreenY;
    /* 0x114 */ s16 depthCenter;
    /* 0x116 */ s16 depthFeet;
    /* 0x118 */ s16 depthLeft;
    /* 0x11A */ s16 depthRight;
    /* 0x11C */ u8 stateTimer;
    /* 0x11D */ u8 swimStrokeTriggered;
    /* 0x11E */ s16 animThresholdIndex;
    /* 0x120 */ s32 lastFrame;
    /* 0x124 */ f32 pathExitSpeedXZ;
    /* 0x128 */ f32 unk128;
    /* 0x12C */ u8 unk12C;
    /* 0x12D */ u8 pad12D[3];
    /* 0x130 */ Actor *pathOwner;
    /* 0x134 */ u8 pathIndex;
    /* 0x135 */ u8 pad135[3];
    /* 0x138 */ f32 pathDist;
    /* 0x13C */ f32 pathAttachX;
    /* 0x140 */ f32 pathAttachY;
    /* 0x144 */ f32 pathAttachZ;
    /* 0x148 */ f32 pathAttachBlend;
    /* 0x14C */ f32 leapSpeedXZ;
    /* 0x150 */ f32 leapSpeedY;
    /* 0x154 */ s16 leapYaw;
    /* 0x156 */ u8 pad156[2];
    /* 0x158 */ Actor *leapTarget;
    /* 0x15C */ f32 pathAttachMtx[4][4];
    /* 0x19C */ s16 pathYawMin;
    /* 0x19E */ s16 pathYawMax;
    /* 0x1A0 */ u16 aimPitch;
    /* 0x1A2 */ u8 thrustApplied;
    /* 0x1A3 */ u8 isHoldingObject;
    /* 0x1A4 */ u8 playerIndex;
    /* 0x1A5 */ u8 pad1A5[3];
    /* 0x1A8 */ Actor *countdownTimer;
    /* 0x1AC */ Actor *heldActor;
    /* 0x1B0 */ Actor *queuedHeldActor;
    /* 0x1B4 */ s32 queuedHeldActorId;
    /* 0x1B8 */ u16 heldActorType;
    /* 0x1BA */ u8 pad1BA[2];
    /* 0x1BC */ f32 holdPitch;
    /* 0x1C0 */ f32 targetScale[3];
    /* 0x1CC */ f32 currentScale[3];
    /* 0x1D8 */ f32 scaleChangeRate;
    /* 0x1DC */ f32 targetScaleFactor;
    /* 0x1E0 */ f32 scaleStep;
    /* 0x1E4 */ s32 scaleMode;
    /* 0x1E8 */ f32 underwaterTint;
    /* 0x1EC */ u8 photoSubjectStatus;
    /* 0x1ED */ u8 pad1ED;
    /* 0x1EE */ s16 savedActorType;
    /* 0x1F0 */ s32 stateFlags;
    /* 0x1F4 */ s32 stateFlags2;
    /* 0x1F8 */ s32 prevStateFlags;
    /* 0x1FC */ u8 cartDamage;
    /* 0x1FD */ u8 canRevertTransform;
    /* 0x1FE */ u16 transformTimer;
    /* 0x200 */ s16 statusEffectTimer;
    /* 0x202 */ u8 pad202[2];
    /* 0x204 */ f32 warpX;
    /* 0x208 */ f32 warpY;
    /* 0x20C */ f32 warpZ;
    /* 0x210 */ f32 warpEffectX;
    /* 0x214 */ f32 warpEffectY;
    /* 0x218 */ f32 warpEffectZ;
    /* 0x21C */ s16 warpYaw;
    /* 0x21E */ u16 fadeLevel;
    union {
        /* 0x220 */ f32 heading[3];    // cutscene spark heading: [0] sine, [1] angle (s16 yaw as a float), [2] cosine (csCmdCameraVectorTargetUpdate, 478F0.c; func_806DF280, D5E10.c)
        /* 0x220 */ f32 targetPos[3]; // target point from the B-press event (playerInputCheckBButtonTarget, E4090.c; playerStateThrowCarried, D5E10.c)
    };
    /* 0x22C */ f32 savedX;
    /* 0x230 */ f32 savedY;
    /* 0x234 */ f32 savedZ;
    /* 0x238 */ f32 floatBaseY;
    union {
        /* 0x23C */ u16 stateCountdown;    // frame countdown ending a state step (D5E10.c death/tag-barrel states; EFDC0.c, E4090.c)
        /* 0x23C */ u16 rampLevel; // ramped magnitude: sparkle spin (playerStateTransformSparkles), model scale (playerStateWarpShrink), D5E10.c
        /* 0x23C */ u16 bobPhase;  // sine angle of the Y bob (playerStatePonytailFloat, D5E10.c)
    };
    /* 0x23E */ u8 sparkTimer;
    /* 0x23F */ u8 padHintTimer;
    /* 0x240 */ u8 attachmentExitTimer;
    /* 0x241 */ u8 pad241;
    /* 0x242 */ u16 destMap;
    /* 0x244 */ u8 idleTimeoutFlag;
    /* 0x245 */ u8 damageCooldown;
    /* 0x246 */ s8 hitSourceSpawnNodeId;
    /* 0x247 */ s8 hitSourcePlayerIndex;
    /* 0x248 */ s8 attackerPlayerIndex;
    /* 0x249 */ s8 attackerSpawnNodeId;
    /* 0x24A */ u8 attackTimer;
    /* 0x24B */ u8 pad24B;
    /* 0x24C */ u16 hitModelId;
    /* 0x24E */ u16 hitStrength;
    /* 0x250 */ s32 effectTimer;
    /* 0x254 */ void *effectObj;
    /* 0x258 */ f32 squashScaleXZ;
    /* 0x25C */ f32 squashScaleY;
    /* 0x260 */ struct EffectNode *scoreEffect; // multiplayer score/crown effect (mpUpdateScoreEffects)
    /* 0x264 */ s32 pendingPickupEffect;
    /* 0x268 */ u8 transitionTimer;
    /* 0x269 */ u8 pad269[3];
} PlayerState;

// One kong's 0x5E-byte row of gPlayerInventoryTable (EEPROM fields 1-0xB; see 104F0.c).
// The table's declarations still differ per file; this is the row type, not a new extern.
typedef struct KongInventory {
    union {
        /* 0x00 */ u8 upgrades[5]; // eeprom load/save walk all five bytes (104F0)
        struct {
            /* 0x00 */ u8 moveLevel;       // special moves bought (0-3); users read it as unk0[0]
            /* 0x01 */ u8 slamLevel;       // slam ring tiers and shake strength (D5E10); E4090 slam handlers switch on 2/3
            /* 0x02 */ u8 weaponFlags;     // bit 0 gun owned, bit 1 homing; 7 = all (CC800); the projectile spawn param (19A00)
            /* 0x03 */ u8 ammoBeltLevel;   // ammo cap 50 << level, throw cap 20 + 5 * level (FCCD0); users read it as unk0[3]
            /* 0x04 */ u8 instrumentFlags; // bit 0 instrument owned (playback, pause-menu counter); 0xF = all (CC800)
        };
    };
    /* 0x05 */ u8 unk5;
    /* 0x06 */ u16 coins; // HUD slot 1 (max 999)
    /* 0x08 */ u16 instrumentEnergy; // HUD slot 7
    /* 0x0A */ u16 coloredBananas[14]; // per world, held (HUD slot 0)
    /* 0x26 */ u16 bananasDelivered[14]; // per world, turned in (C2A90); with coloredBananas >= 75 sets the medal
    /* 0x42 */ u16 goldenBananas[14]; // per world (HUD slot 8; slot 9 shows the total)
} KongInventory; /* sizeof 0x5E */

// One player's 0x306-byte block of gPlayerInventoryTable: eight kong rows, then the shared counters.
typedef struct PlayerInventory {
    /* 0x000 */ KongInventory kong[8];
    /* 0x2F0 */ u16 ammo; // HUD slot 2: standard shots
    /* 0x2F2 */ u16 homingAmmo; // HUD slot 3: used instead of ammo while weaponFlags bit 1 is set
    /* 0x2F4 */ u16 throwAmmo; // HUD slot 4: thrown projectiles (projectileTrySpawnFromSlot)
    /* 0x2F6 */ u16 abilityEnergy; // HUD slot 5: drained per frame by special moves, shown in units of 150
    /* 0x2F8 */ u16 cameraFilm; // HUD slot 6: one per camera shot
    /* 0x2FA */ s8 crownBestHealth; // multiplayer: best total (health + healthDelta) while holding the crown
    /* 0x2FB */ s8 health; // melon pips left
    /* 0x2FC */ u8 melons; // melon count (health capacity = melons * per-melon)
    /* 0x2FD */ s8 healthDelta; // pending change, applied by healthApplyPendingDelta
    /* 0x2FE */ u16 kills[4]; // multiplayer: kills of each player
} PlayerInventory; // size = 0x306

// Per-player inventory (4 players at 0x807FC950); gCurrentKongInventory points at the current kong's row.
extern PlayerInventory gPlayerInventoryTable[];
extern KongInventory *gCurrentKongInventory;

enum CharacterId {
    CHARACTER_DONKEY = 0,
    CHARACTER_DIDDY = 1,
    CHARACTER_LANKY = 2,
    CHARACTER_TINY = 3,
    CHARACTER_CHUNKY = 4,
    CHARACTER_KRUSHA = 5,
    CHARACTER_RAMBI = 6,
    CHARACTER_ENGUARDE = 7
};

// Character (kong) id of each of the 4 players (0x8074E77C-F): indexes gKongCharacterTable (CC800) and
// PlayerInventory.kong; single player uses [0].
extern u8 gPlayerCharacterId[];

// One row of the two five-entry high-score tables gRambiHighScores / gEnguardeHighScores (EEPROM fields 0x16-0x19 and
// 0x1A-0x1D, see 104F0.c eepromInitConfigs; defaults sRambiDefaultHighScores / sEnguardeDefaultHighScores).
typedef struct MenuHighScoreEntry {
    /* 0x0 */ s16 score;
    /* 0x2 */ u8 initials[4]; // initials as characters, [3] the string terminator (menuLoadHighScores writes 0); stored on EEPROM as indices into gInitialsCharset
} MenuHighScoreEntry; /* sizeof 0x6 */

// Collectible totals (0x807FC828), recomputed by hudPauseMenuRefreshTotals (ACDC0): [0] golden bananas over all
// kongs, [1] set flags of sPauseCrownFlags, [2] set flags of the gWorldClearedFlags list, [3] flags 0x225-0x24C, [4] flag 0x17B,
// [5] flags 0x24D-0x260, [6] flag 0x84, [7] flags 0x1FD-0x224, [8] always 1. The first seven weigh into
// menuCalculateGamePercentage (3E10) and the 117190 gate totals; the pause menu's page 3 shows the first eight.
extern s16 gPauseCollectibleCounts[9];

// The pause menu's per-kong tables, sPauseKongTables (ACDC0.c, 0x807505A4).
typedef struct PauseKongTables {
    /* 0x00 */ s16 carouselAngle[5]; // carousel angle of each kong's icon (steps of 0x333 around the 0x1000 turn)
    /* 0x0A */ s16 unlockFlag[5]; // flag set once each kong is freed (sPauseKongUnlocked); DK's 0 is never read
} PauseKongTables; // size = 0x14

// One entry of the per-map flag tables (135D30.c: gMapObjectFlags, gSpawnFlagConditions, gTriggerOnceFlags, gFlagTempEntries).
typedef struct FlagTableEntry {
    /* 0x0 */ u8 map;
    /* 0x1 */ u8 pad1;
    /* 0x2 */ s16 id;
    /* 0x4 */ s16 flag;
    /* 0x6 */ u8 value;
    /* 0x7 */ u8 active;
} FlagTableEntry; // size = 0x8
// 0x1F entries, ended by map 0xFF (hudPauseMenu's scan in ACDC0.c).
extern FlagTableEntry gSpawnFlagConditions[0x1F];

enum ModelAssetId {
    MODEL_ASSET_DIDDY = 1,
    MODEL_ASSET_DONKEY = 4,
    MODEL_ASSET_LANKY = 6,
    MODEL_ASSET_TINY = 9,
    MODEL_ASSET_CHUNKY = 12,
    MODEL_ASSET_CRANKY = 17,
    MODEL_ASSET_FUNKY = 18,
    MODEL_ASSET_CANDY = 19,
    MODEL_ASSET_RAMBI = 20,
    MODEL_ASSET_ENGUARDE = 24,
    MODEL_ASSET_ARMYDILLO = 56,
    MODEL_ASSET_PROJECTILE_ENEMY = 58,
    MODEL_ASSET_MAD_JACK = 59,
    MODEL_ASSET_PUFFTOSS = 60,
    MODEL_ASSET_BANANA_FAIRY = 61,
    MODEL_ASSET_SPOTLIGHT_FOLLOWER = 94,
    MODEL_ASSET_BANANA_SIGN = 101,
    MODEL_ASSET_KROOL = 104,
    MODEL_ASSET_CHAIN_ROPE = 128,
    MODEL_ASSET_KRUSHA = 219
};

// One row of the per-character table gKongCharacterTable (CC800 data, 0x10 per character id): the kong actor type, the
// character index the row selects (gCurrentCharacterIndex), its model, and the actor flags.
typedef struct KongCharacterEntry {
    /* 0x0 */ s32 actorType;
    /* 0x4 */ s32 characterIndex;
    /* 0x8 */ s32 model;
    /* 0xC */ s32 actorFlags;
} KongCharacterEntry; // size = 0x10

extern const KongCharacterEntry gKongCharacterTable[];

// One loaded animation-asset cache slot (controllerAnimStateLoadAsset/controllerAnimFreeModel, 17B90);
// gModelCache[32] spans .bss 0x807FB630..0x807FB7B0 (D_807FB634 is the [0].asset split label).
typedef struct ControllerStateEntry {
    /* 0x00 */ u16 assetId;
    /* 0x02 */ u16 refCount;
    /* 0x04 */ void *asset;
    /* 0x08 */ u8 cullSwap;
    /* 0x09 */ u8 pad9[3];
} ControllerStateEntry; // size = 0xC
extern ControllerStateEntry gModelCache[32];

// One animation-clip cache slot (actorInit 7CA80; controllerAnimCacheGetOrLoad/controllerAnimCacheFree, 17B90);
// gAnimClipCache[32] spans .bss 0x807FB7B0..0x807FB930, gAnimClipCacheCount counts the used slots (packed from 0).
typedef struct AnimCacheEntry {
    /* 0x00 */ s32 id; // clip asset id, 0xFFFF when free
    /* 0x04 */ s32 refCount;
    /* 0x08 */ void *asset;
} AnimCacheEntry; // size = 0xC
extern AnimCacheEntry gAnimClipCache[32];
extern u16 gAnimClipCacheCount;

// camSetTarget's parameter block inside CamState (0x44).
typedef struct CamTargetBlock {
    /* 0x00 */ struct Actor *eyeActor;
    /* 0x04 */ struct Actor *focusActor;
    /* 0x08 */ s16 eyeYaw;
    /* 0x0A */ s16 eyeDist;
    /* 0x0C */ s16 focusYaw;
    /* 0x0E */ s16 focusDist;
    /* 0x10 */ s16 eyeHeight;
    /* 0x12 */ s16 focusHeight;
    /* 0x14 */ s16 framesLeft;
    /* 0x16 */ u8 pad16[2];
    /* 0x18 */ f32 stepRatio;
} CamTargetBlock;

// Camera follow height/distance per zoom set and zoom level: gCamZoomTable[23][4] is data of
// src/global/2F550_map_render.c, read only by 201B0 (camSetZoomLevel, camSetZoomForDistance).
typedef struct CamZoomEntry {
    /* 0x0 */ u16 height;
    /* 0x2 */ u16 distance;
} CamZoomEntry;

extern CamZoomEntry gCamZoomTable[][4];

enum CamMode {
    CAM_MODE_FOLLOW = 1,
    CAM_MODE_ZONE = 2,
    CAM_MODE_FIRST_PERSON = 3,
    CAM_MODE_TARGET = 4,
    CAM_MODE_SWIM = 5,
    CAM_MODE_TARGET_LOCKED = 6,
    CAM_MODE_FIXED_EYE = 7,
    CAM_MODE_TARGET_EYE = 8,
    CAM_MODE_HOLD = 9,
    CAM_MODE_THRUST_FLIGHT = 10,
    CAM_MODE_FAIRY_CAMERA = 11,
    CAM_MODE_PATH_ATTACHED = 12,
    CAM_MODE_GUN_CROUCH = 13
};

// customState of the camera actor (type 0xBC, component 4: 0x100 bytes, gActorComponentSizes[4]);
// reached as gCamActor->customState or PlayerState.camActor->customState.
typedef struct CamState {
    /* 0x00 */ struct Actor *followActor;
    /* 0x04 */ struct Actor *secondTarget;
    /* 0x08 */ u16 roomHeight;
    /* 0x0A */ u16 prevRoomHeight;
    /* 0x0C */ f32 ceilingY;
    /* 0x10 */ s16 targetMoveSpeed;
    /* 0x12 */ s16 secondTargetX;
    /* 0x14 */ s16 secondTargetZ;
    /* 0x16 */ u8 pad16[0x2];
    /* 0x18 */ f32 floorMargin;
    /* 0x1C */ f32 unk1C;
    /* 0x20 */ f32 fixedEyeX;
    /* 0x24 */ f32 fixedEyeY;
    /* 0x28 */ f32 fixedEyeZ;
    /* 0x2C */ f32 fixedFocusX;
    /* 0x30 */ f32 fixedFocusY;
    /* 0x34 */ f32 fixedFocusZ;
    /* 0x38 */ f32 snapEyeX;
    /* 0x3C */ f32 snapEyeY;
    /* 0x40 */ f32 snapEyeZ;
    /* 0x44 */ CamTargetBlock target;
    /* 0x60 */ f32 followAccel;
    /* 0x64 */ u8 pad64[0x8];
    /* 0x6C */ f32 followBaseY;
    /* 0x70 */ f32 targetFloorY;
    /* 0x74 */ u8 pad74[0x4];
    /* 0x78 */ f32 focusX;
    /* 0x7C */ f32 focusY;
    /* 0x80 */ f32 focusZ;
    /* 0x84 */ f32 eyeGoalX;
    /* 0x88 */ f32 eyeGoalY;
    /* 0x8C */ f32 eyeGoalZ;
    /* 0x90 */ f32 waterY;
    /* 0x94 */ f32 lookAheadDist;
    /* 0x98 */ f32 stickLookY;
    /* 0x9C */ s16 eyeRaiseFrames;
    /* 0x9E */ s16 lookAheadYaw;
    /* 0xA0 */ f32 followDist;
    /* 0xA4 */ f32 followDistGoal;
    /* 0xA8 */ f32 camYaw;
    /* 0xAC */ u32 flags;
    /* 0xB0 */ s16 pendingTurn;
    /* 0xB2 */ s16 orbitYaw;
    /* 0xB4 */ s16 savedOrbitYaw;
    /* 0xB6 */ u8 padB6[0x2];
    /* 0xB8 */ f32 followHeightGoal;
    /* 0xBC */ s16 aimHeightBase;
    /* 0xBE */ u8 padBE[0x2];
    /* 0xC0 */ s32 shakeStrength;
    /* 0xC4 */ s16 activeZone;
    /* 0xC6 */ s16 triggeredZone;
    /* 0xC8 */ s16 clampYawFrom;
    /* 0xCA */ s16 clampYawTo;
    /* 0xCC */ f32 prevTargetX;
    /* 0xD0 */ f32 prevTargetY;
    /* 0xD4 */ f32 prevTargetZ;
    /* 0xD8 */ f32 targetAnchorX;
    /* 0xDC */ f32 targetAnchorY;
    /* 0xE0 */ f32 targetAnchorZ;
    /* 0xE4 */ f32 followBlendRate;
    /* 0xE8 */ s16 blendRampFramesLeft;
    /* 0xEA */ s16 blendRampFrames;
    /* 0xEC */ u8 activeZoneFlags;
    /* 0xED */ u8 activeZoneType;
    /* 0xEE */ u8 preferredZoomLevel;
    /* 0xEF */ u8 zoomLevel;
    /* 0xF0 */ u8 savedZoomLevel;
    /* 0xF1 */ u8 repositionFrames;
    /* 0xF2 */ u8 shakeFrames;
    /* 0xF3 */ u8 mode;
    /* 0xF4 */ u8 occludedFrames;
    /* 0xF5 */ u8 snapBehindFrames;
    /* 0xF6 */ u8 fastBlendFrames;
    /* 0xF7 */ u8 settleFrames;
    /* 0xF8 */ u8 unkF8;
    /* 0xF9 */ u8 railEnd;
    /* 0xFA */ u8 hasWater;
    /* 0xFB */ u8 playerIndex;
    /* 0xFC */ u8 wallCollisionMode;
    /* 0xFD */ u8 activeZoneLink;
    /* 0xFE */ u8 padFE[0x1];
    /* 0xFF */ u8 clearYawFails;
} CamState; // size = 0x100

// One floor probe result: collisionRecordTriangleS (6AD90) appends to sCamFloorHits, camSortFloorHits (201B0)
// sorts them by height and camFloorSnap reads the first.
typedef struct CamFloorHit {
    /* 0x0 */ f32 height;
    /* 0x4 */ s16 angle;
    /* 0x6 */ u8 flags;
    /* 0x7 */ u8 unk7;
} CamFloorHit; // size = 0x8

extern CamFloorHit sCamFloorHits[];
extern u8 sCamFloorHitCount;

// One row of the floor tilt table sActorTiltTable[19] (69E60.c), indexed by an actor's floorSlopeType or
// floorSurfaceType; actorAllocate (7CA80) points a new actor's floorTiltEntry at entry 1.
typedef struct {
    s16 slopeDivisor;
    u8 maxPitchDegAlt;
    u8 maxPitchDeg;
    u8 unk4[2]; // two more pitch limits between maxPitchDeg and minPitchDeg (unread)
    u8 minPitchDeg;
    u8 unk7;
    u8 reflective; // actorFloorIsReflective's per-surface flag
    u8 pad9;
} ActorTiltTableEntry;

// customState of the mirror actor 0x7B: triggerZoneSpawnTrigger (684C0) fills the plane fields from its
// TriggerZoneData; actorMirrorParentModelY/actorMirrorParentModelAxis (A2F10) reflect the parent's model.
typedef struct MirrorActorState {
    /* 0x00 */ struct Actor *parent;
    /* 0x04 */ s32 parentInstanceId;
    /* 0x08 */ u32 parentType;
    /* 0x0C */ s16 planeOffset;
    /* 0x0E */ u8 axisFlags;
    /* 0x0F */ u8 alpha;
} MirrorActorState; // size = 0x10

enum SplitScreenMode {
    SPLIT_SCREEN_PER_PLAYER_VIEW = 0,
    SPLIT_SCREEN_SHARED_VIEW = 1
};

// Viewport layout entry (gViewportLayouts[], cameraFindViewportEntry).
typedef struct ViewportLayout {
    /* 0x0 */ u8 playerCount;
    /* 0x1 */ u8 splitScreenMode;
    /* 0x2 */ u8 viewMask;
    /* 0x3 */ u8 playerIndex;
    /* 0x4 */ s16 left;
    /* 0x6 */ s16 top;
    /* 0x8 */ s16 right;
    /* 0xA */ s16 bottom;
} ViewportLayout;

// Split-screen divider rectangle (gSplitScreenDividerRects, defined in CC800, read by gfxDrawSplitScreenDividers;
// terminated by players == -1); coordinates in low-res pixels.
typedef struct {
    s8 players; // player count it applies to; 2 = any multiplayer count
    u8 splitMode;
    u8 viewMask;
    u8 pad3;
    s16 x0;
    s16 y0;
    s16 x1;
    s16 y1;
} FillRectEntry;

enum SpawnPointKind {
    SPAWN_POINT_PLACE = 0,
    SPAWN_POINT_WAYPOINT_PATH = 1,
    SPAWN_POINT_UNDERWATER = 2
};

// Spawn position (mapGetSpawnPoint).
typedef struct SpawnPoint {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 z;
    /* 0x6 */ u8 yaw;
    /* 0x7 */ u8 camMode;
    /* 0x8 */ u8 spawnKind;
    /* 0x9 */ u8 flags;
} SpawnPoint;

// Spawn request read by actorSpawnFromInfo (7CA80.c); spawnArg onward is passed to the type's init function.
typedef struct ActorSpawnInfo {
    s32 type;
    s32 spawnArg;
    s32 scriptId;
    f32 x;
    f32 y;
    f32 z;
    s16 yaw;
    s16 spawnTimer;
    void *spawnData;
} ActorSpawnInfo;

extern BehaviourWorkState *gBehaviourWorkState;
extern Actor *gBehaviourTargetActor;
extern SpawnNode *gBehaviourAnimState;
extern SpawnNode *gBehaviourExtraState;
extern const SpawnEntry gSpawnEntryTable[];
extern Zone *gBehaviourZone; // gBehaviourAnimState->zone, latched by behaviourFrameBegin
extern ZoneTable *gZoneTable;
extern SpawnNodeList *gSpawnNodeList;
extern ActorGlobalState gActorGlobalState;
// Cutscene condition flag (0x807F6903, defined in 42630.c): cutscene command 0x96 sets it, condition 0x3D
// reads it; playerInputCheckMultiplayerPlayerTarget (E4090.c) handles gActorGlobalState.unk14 3/5 only while it is 0.
extern u8 gCsCondFlag;


// One overlap of the source actor's collision node sourceNodeIndex with the receiving actor's node nodeIndex
// (both 1-based); sourceId is the source's instanceId. collisionHitRecordsFlush (79890.c) hands the array to
// the receiving actor as the payload of a 0x8000 callback node (payloadCount records), which
// actorCollisionProcessHit (7A510.c) and the 7AF60 interaction predicates read.
typedef struct CollisionHitRecord {
    f32 dist;
    f32 localX;
    f32 localY;
    f32 localZ;
    s32 sourceNodeIndex;
    s32 nodeIndex;
    s32 sourceId;
} CollisionHitRecord;

// Per-actor-type collision tables (gActorTypeCollisionTables, defined in 7BBD0.c, read by 7A510.c): a slot's table
// is a list of attacker patterns ending with pattern 0, each naming a list of interactions whose
// last entry has chain 0.
typedef s32 (*CollisionFilterFn)(Actor *, Actor *, ActorCallbackNode *);

typedef struct CollisionInteractionEntry {
    s16 targetMask;
    s16 attackerMask;
    CollisionFilterFn filter;
    u8 phase;
    u8 event;
    u8 chain;
    u8 padB;
} CollisionInteractionEntry;

typedef struct CollisionTableEntry {
    s16 pattern;
    CollisionInteractionEntry *entries;
} CollisionTableEntry;

typedef struct CollisionTableSlot {
    CollisionTableEntry *table;
    u8 invulnBlocksDamage;
    u8 pad5[3];
} CollisionTableSlot;

// Per-actor-type health and damage (gActorTypeStats, defined in 7BBD0.c).
typedef struct ActorTypeStat {
    s16 health;
    s16 damage;
} ActorTypeStat;

enum MpMatchPhase {
    MP_PHASE_INACTIVE = 0,
    MP_PHASE_PLAYING = 1,
    MP_PHASE_DECIDED = 2,
    MP_PHASE_LEAVING = 3
};

enum MpGameMode {
    MP_MODE_TIMED_KILLS = 0,
    MP_MODE_KILL_LIMIT = 1,
    MP_MODE_COIN_HOARD = 2,
    MP_MODE_TIMED_CROWN = 3,
    MP_MODE_SURVIVAL = 4,
    MP_MODE_CROWN_LIMIT = 5
};

typedef struct MpSettings {
    s32 matchType;
    s32 gameMode;
    s32 matchPhase;
    s32 limit;
    s32 playerControllerSlots[4];
    s32 mapIndex;
} MpSettings; /* size 0x24 */

extern MpSettings gMpSettings;

// Per-player pad record (gPlayerPadState at 0x807FD610).
typedef struct PadInputState {
    /* 0x00 */ s32 stickHeldFrames;
    /* 0x04 */ f32 stickMag;
    /* 0x08 */ f32 stickMagNorm;
    /* 0x0C */ f32 stickMagDelta;
    /* 0x10 */ f32 stickMagHistory[4];
    /* 0x20 */ s16 stickAngleHistory[4];
    /* 0x28 */ s16 stickAngle;
    /* 0x2A */ u16 heldButtons;
    /* 0x2C */ u16 pressedButtons;
    /* 0x2E */ s8 stickX;
    /* 0x2F */ s8 stickY;
    /* 0x30 */ u8 stickAbsX;
    /* 0x31 */ u8 stickAbsY;
    /* 0x32 */ u8 pad32[2];
} PadInputState; // size = 0x34

extern PadInputState gPlayerPadState[];

#endif
