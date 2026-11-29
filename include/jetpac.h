#ifndef JETPAC_H
#define JETPAC_H

#include "common.h"
#include "render.h"

/* Jetpac overlay types shared by src/jetpac/. */

typedef struct JetpacExplosion {
    /* 0x00 */ s32 x;
    /* 0x04 */ s32 y;
    /* 0x08 */ s32 timer;
    /* 0x0C */ u8 color[4];
} JetpacExplosion; // size 0x10

enum JetpacEntityState {
    JETPAC_ENTITY_FREE = 0,
    JETPAC_ENTITY_SPAWNING = 1,
    JETPAC_ENTITY_ACTIVE = 3,
    JETPAC_ENTITY_EXPLODING = 4
};

/* Position, motion, colour and hitbox shared by JetpacActor and JetpacPlayerActor. */
typedef struct JetpacHead {
    /* 0x00 */ f32 x;
    /* 0x04 */ f32 y;
    /* 0x08 */ f32 vx;
    /* 0x0C */ f32 vy;
    /* 0x10 */ u8 color[4];
    /* 0x14 */ s32 state;
    /* 0x18 */ s32 flip;
    /* 0x1C */ s32 boxX1;
    /* 0x20 */ s32 boxY1;
    /* 0x24 */ s32 boxX2;
    /* 0x28 */ s32 boxY2;
    /* 0x2C */ s32 timer;
} JetpacHead; // size 0x30

/* Enemies (jetpacActors) and lasers (jetpacLasers). */
typedef struct JetpacActor {
    /* 0x00 */ JetpacHead head;
    /* 0x30 */ JetpacExplosion explosion;
    /* 0x40 */ u32 lifetime;
    /* 0x44 */ s32 points;
    /* 0x48 */ void (*update)(struct JetpacActor *);
    /* 0x4C */ TextureDescriptor *sprite;
} JetpacActor; // size 0x50

/* The jetman (jetpacPlayer): JetpacActor's head, then player state. */
typedef struct JetpacPlayerActor {
    /* 0x00 */ JetpacHead head;
    /* 0x30 */ s32 flying;
    /* 0x34 */ s32 ledge;
    /* 0x38 */ s32 fireCooldown;
    /* 0x3C */ JetpacExplosion explosion;
} JetpacPlayerActor; // size 0x4C

/* jetpacPlayer: the jetman followed by his lasers. */
typedef struct JetpacState {
    /* 0x00 */ JetpacPlayerActor player;
    /* 0x4C */ JetpacActor lasers[4];
} JetpacState;

enum JetpacBonusKind {
    JETPAC_BONUS_COIN = 6
};

/* Rocket parts and bonus items. */
typedef struct JetpacItem {
    /* 0x00 */ TextureDescriptor *sprites[2];
    /* 0x08 */ f32 x;
    /* 0x0C */ f32 y;
    /* 0x10 */ f32 vx;
    /* 0x14 */ f32 vy;
    /* 0x18 */ u8 color[4];
    /* 0x1C */ s32 spawnState;
    /* 0x20 */ s32 flip;
    /* 0x24 */ s32 boxX1;
    /* 0x28 */ s32 boxY1;
    /* 0x2C */ s32 boxX2;
    /* 0x30 */ s32 boxY2;
    /* 0x34 */ s32 timer;
    /* 0x38 */ s32 carryState;
    /* 0x3C */ s32 points;
    /* 0x40 */ s32 kind;
    /* 0x44 */ void (*update)(struct JetpacItem *);
    /* 0x48 */ void (*draw)(struct JetpacItem *, s32);
} JetpacItem; // size 0x4C

typedef struct JetpacPlayer {
    /* 0x000 */ s32 stage;
    /* 0x004 */ s32 score;
    /* 0x008 */ s32 lives;
    /* 0x00C */ s32 rocketProgress;
    /* 0x010 */ s32 currentItem;
    /* 0x014 */ JetpacItem items[4];
    /* 0x144 */ s32 bonusDelay;
    /* 0x148 */ JetpacItem bonus;
} JetpacPlayer; // size 0x194

typedef struct JetpacLedge {
    /* 0x00 */ f32 x;
    /* 0x04 */ f32 y;
    /* 0x08 */ f32 unk8;
    /* 0x0C */ f32 unkC;
    /* 0x10 */ u8 color[4];
    /* 0x14 */ u8 pad14[8];
    /* 0x1C */ s32 boxX1;
    /* 0x20 */ s32 boxY1;
    /* 0x24 */ s32 boxX2;
    /* 0x28 */ s32 boxY2;
    /* 0x2C */ u8 pad2C[4];
    /* 0x30 */ s32 length;
} JetpacLedge; // size 0x34

enum JetpacPauseOption {
    JETPAC_PAUSE_EXIT = 0,
    JETPAC_PAUSE_RESUME = 1,
    JETPAC_PAUSE_DELETE_HISCORE = 2
};

enum JetpacGameState {
    JETPAC_STATE_SELECTION = 0,
    JETPAC_STATE_LANDING = 1,
    JETPAC_STATE_GAMEPLAY = 2,
    JETPAC_STATE_PAUSE = 3,
    JETPAC_STATE_TAKEOFF = 4,
    JETPAC_STATE_GAME_OVER = 5
};

/* jetpacGame; jetpacLedges, jetpacPlayer, jetpacLasers and jetpacActors are symbols inside it. */
typedef struct JetpacGlobal {
    /* 0x000 */ u32 buttons;
    /* 0x004 */ u32 prevButtons;
    /* 0x008 */ u32 pressedButtons;
    /* 0x00C */ s8 menuSelection;
    /* 0x00D */ u8 padD[0x18 - 0xD];
    /* 0x018 */ s32 highScore;
    /* 0x01C */ JetpacPlayer players[2];
    /* 0x344 */ s32 activePlayer;
    /* 0x348 */ s32 numPlayers;
    /* 0x34C */ s32 controlType;
    /* 0x350 */ JetpacLedge ledges[4];
    /* 0x420 */ JetpacPlayerActor player;
    /* 0x46C */ JetpacActor lasers[4];
    /* 0x5AC */ JetpacActor actors[6];
    /* 0x78C */ s32 gameState;
    /* 0x790 */ u32 stateTimer;
    /* 0x794 */ u32 stateSettleFrames;
    /* 0x798 */ u8 coinChallenge;
    union {
        /* 0x799 */ u8 autoStartFrames; // coin challenge, game select: frames waited without start, 0x78 starts the game (jetpac/0.c)
        /* 0x799 */ u8 exitRequested;   // coin challenge, game over: set once mapRequestTransition(5, 0) is sent (jetpac/0.c)
    };
} JetpacGlobal;

/* One cell of the 32x24 sprite grid. */
typedef struct JetpacCellItem {
    /* 0x00 */ s32 x;
    /* 0x04 */ s32 y;
    /* 0x08 */ s32 flip;
    /* 0x0C */ TextureDescriptor *texture;
} JetpacCellItem;

typedef struct JetpacCell {
    /* 0x00 */ JetpacCellItem items[6];
    /* 0x60 */ s32 count;
    /* 0x64 */ u8 color[4];
} JetpacCell;

extern JetpacGlobal jetpacGame;
extern JetpacState jetpacPlayer;
extern JetpacCell jetpacGrid[24][32];

#endif
