#include "common.h"
#include "actor.h"
#include "proto/global/70FD0_collision_geometry.h"
#include "proto/global/7A510_collision_interact.h"
#include "proto/global/7BA00_knockback_sound.h"
#include "proto/global/7CA80_actor_manager.h"


enum InteractionChain {
    INTERACTION_CHAIN_END = 0,
    INTERACTION_CHAIN_CONTINUE = 1,
    INTERACTION_CHAIN_STOP = 2
};

typedef struct InteractionEntry {
    s16 patternA;
    s16 patternB;
    s8 phase; // boss fight phase; -1 matches any; passed to handler
    s8 event; // registered hit event; -1 matches any; passed to handler
    void (*handler)(Actor *, Actor *, u8, u8);
    u8 chain;
} InteractionEntry;

typedef struct CollisionThresholdEntry {
    s16 animId;
    s16 frameMin;
    s16 frameMax;
    s16 interactionType;
    u8 damage;
    u8 nodeFlagSet;
    u8 flags;
    u8 padB;
} CollisionThresholdEntry;

typedef struct CollisionNodeFlagEntry {
    u16 actorType;
    u8 node;
    u8 pad3;
    u16 value;
} CollisionNodeFlagEntry;

// This TU's .data (0x80748E50-0x8074AC0C + 4-byte TU pad), in address order.
// Node-flag sets, each a list of model nodes ending in -1.
s8 sCollisionNodeFlagSets[29][9] = {
    { -1 },
    { 1, -1 },
    { 2, -1 },
    { 3, -1 },
    { 4, -1 },
    { 5, -1 },
    { 4, 7, -1 },
    { 4, 6, -1 },
    { 1, 2, -1 },
    { 6, -1 },
    { 1, 7, 8, -1 },
    { 1, 6, 7, -1 },
    { 1, 7, -1 },
    { 1, 6, 7, 8, 9, 10, 11, -1 },
    { 1, 8, 9, 11, 12, 13, -1 },
    { 10, -1 },
    { 9, -1 },
    { 9, -1 },
    { 12, -1 },
    { 8, -1 },
    { 1, 10, -1 },
    { 9, -1 },
    { 1, 2, 3, -1 },
    { 1, 2, 3, -1 },
    { 1, 10, 11, -1 },
    { 1, 8, 9, 11, 12, 13, 14, -1 },
    { 1, 6, 7, 10, -1 },
    { 1, 6, 7, 10, -1 },
    { 1, 6, 7, 8, 9, 10, 11, 13, -1 },
};
CollisionNodeFlagEntry sCollisionNodeValues[24] = {
    { 2, 11, 0, 8 },
    { 3, 14, 0, 8 },
    { 5, 10, 0, 8 },
    { 6, 10, 0, 8 },
    { 7, 10, 0, 8 },
    { 4, 13, 0, 8 },
    { 4, 6, 0, 8 },
    { 4, 7, 0, 8 },
    { 4, 8, 0, 8 },
    { 4, 9, 0, 8 },
    { 4, 10, 0, 8 },
    { 4, 11, 0, 8 },
    { 3, 8, 0, 8 },
    { 3, 9, 0, 8 },
    { 3, 11, 0, 8 },
    { 3, 12, 0, 8 },
    { 3, 13, 0, 8 },
    { 5, 6, 0, 8 },
    { 5, 7, 0, 8 },
    { 6, 6, 0, 8 },
    { 6, 7, 0, 8 },
    { 2, 7, 0, 8 },
    { 2, 8, 0, 8 },
    { 2, 10, 0, 8 },
};
// Per-animation hit windows, ending with animId -1.
CollisionThresholdEntry sCollisionAnimThresholds[595] = {
    { 0, 0, 1000, 1, 0, 1, 0, 0 },
    { 1, 0, 1000, 1, 0, 1, 0, 0 },
    { 2, 0, 1000, 1, 0, 1, 0, 0 },
    { 3, 0, 1000, 1, 0, 1, 0, 0 },
    { 4, 0, 1000, 1, 0, 1, 0, 0 },
    { 5, 0, 1000, 1, 0, 1, 0, 0 },
    { 6, 0, 1000, 1, 0, 1, 0, 0 },
    { 7, 0, 1000, 1, 0, 1, 0, 0 },
    { 8, 0, 1000, 1, 0, 1, 0, 0 },
    { 9, 0, 1000, 1, 0, 1, 0, 0 },
    { 10, 0, 1000, 1, 0, 1, 0, 0 },
    { 11, 0, 1000, 1, 0, 1, 0, 0 },
    { 12, 0, 1000, 1, 0, 1, 0, 0 },
    { 13, 0, 1000, 1, 0, 1, 0, 0 },
    { 14, 0, 1000, 1, 0, 1, 0, 0 },
    { 15, 0, 1000, 1, 0, 1, 0, 0 },
    { 16, 0, 1000, 2, 0, 1, 0, 0 },
    { 17, 0, 1000, 2, 0, 1, 0, 0 },
    { 18, 0, 1000, 1, 0, 1, 1, 0 },
    { 19, 0, 1000, 1, 0, 1, 0, 0 },
    { 20, 0, 1000, 1, 0, 1, 0, 0 },
    { 21, 0, 1000, 1, 0, 1, 0, 0 },
    { 22, 0, 1000, 1, 0, 1, 0, 0 },
    { 23, 0, 1000, 4, 1, 1, 1, 0 },
    { 24, 0, 1000, 1, 0, 1, 0, 0 },
    { 25, 0, 1000, 128, 3, 1, 1, 0 },
    { 26, 0, 1000, 1, 0, 1, 1, 0 },
    { 27, 0, 1000, 1, 0, 1, 1, 0 },
    { 28, 0, 1000, 1, 0, 1, 1, 0 },
    { 29, 0, 1000, 1, 0, 1, 1, 0 },
    { 30, 0, 1000, 1, 0, 1, 0, 0 },
    { 31, 0, 1000, 128, 3, 1, 0, 0 },
    { 32, 0, 1000, 128, 3, 1, 0, 0 },
    { 33, 0, 1000, 8, 3, 9, 0, 0 },
    { 34, 0, 1000, 1, 1, 1, 0, 0 },
    { 35, 0, 1000, 1, 1, 1, 0, 0 },
    { 36, 0, 1000, 1, 1, 1, 0, 0 },
    { 37, 0, 1000, 1, 1, 1, 0, 0 },
    { 38, 0, 1000, 1, 1, 1, 0, 0 },
    { 39, 0, 1000, 1, 1, 1, 0, 0 },
    { 40, 0, 1000, 1, 0, 1, 0, 0 },
    { 41, 0, 1000, 4, 1, 1, 1, 0 },
    { 42, 0, 1000, 1, 0, 1, 0, 0 },
    { 43, 0, 1000, 1, 0, 1, 0, 0 },
    { 44, 0, 1000, 1, 0, 17, 0, 0 },
    { 45, 0, 1000, 1, 0, 17, 0, 0 },
    { 46, 0, 1000, 1, 0, 17, 0, 0 },
    { 47, 0, 1000, 1, 0, 17, 0, 0 },
    { 48, 0, 1000, 1, 0, 1, 0, 0 },
    { 49, 0, 1000, 1, 0, 1, 0, 0 },
    { 50, 0, 1000, 1, 0, 1, 0, 0 },
    { 51, 0, 1000, 1, 0, 1, 0, 0 },
    { 52, 0, 1000, 1, 0, 3, 0, 0 },
    { 53, 0, 1000, 1, 0, 1, 0, 0 },
    { 54, 0, 1000, 1, 0, 1, 0, 0 },
    { 55, 0, 1000, 1, 0, 1, 0, 0 },
    { 56, 0, 1000, 1, 0, 1, 0, 0 },
    { 57, 0, 1000, 1, 0, 1, 0, 0 },
    { 58, 0, 1000, 1, 0, 1, 0, 0 },
    { 59, 0, 1000, 1, 0, 1, 0, 0 },
    { 60, 0, 1000, 1, 0, 1, 0, 0 },
    { 61, 0, 1000, 1, 0, 1, 0, 0 },
    { 62, 3, 19, 512, 1, 10, 0, 0 },
    { 62, 0, 1000, 1, 1, 1, 0, 0 },
    { 63, 0, 1000, 512, 1, 10, 0, 0 },
    { 63, 0, 1000, 1, 1, 1, 0, 0 },
    { 64, 6, 1000, 64, 3, 10, 0, 0 },
    { 64, 0, 1000, 1, 1, 1, 0, 0 },
    { 65, 0, 16, 512, 3, 1, 0, 0 },
    { 65, 0, 1000, 1, 1, 1, 0, 0 },
    { 66, 0, 1000, 512, 3, 1, 0, 0 },
    { 67, 0, 1000, 256, 3, 1, 0, 0 },
    { 68, 0, 1000, 1, 0, 1, 0, 0 },
    { 69, 0, 1000, 1024, 20, 24, 0, 0 },
    { 70, 0, 1000, 1, 0, 1, 0, 0 },
    { 71, 0, 1000, 1, 0, 1, 0, 0 },
    { 72, 0, 1000, 2, 0, 1, 0, 0 },
    { 73, 0, 1000, 2, 0, 1, 0, 0 },
    { 74, 0, 1000, 2, 0, 1, 0, 0 },
    { 75, 0, 1000, 2, 0, 1, 0, 0 },
    { 76, 0, 1000, 2, 0, 1, 1, 0 },
    { 77, 0, 1000, 2, 0, 1, 0, 0 },
    { 78, 0, 1000, 2, 0, 1, 0, 0 },
    { 79, 0, 1000, 2, 0, 1, 0, 0 },
    { 80, 0, 1000, 1, 0, 1, 0, 0 },
    { 81, 0, 1000, 1, 0, 1, 0, 0 },
    { 82, 0, 1000, 1, 0, 1, 0, 0 },
    { 83, 0, 1000, 1, 0, 1, 0, 0 },
    { 84, 0, 1000, 1, 0, 1, 0, 0 },
    { 85, 0, 1000, 1, 0, 1, 0, 0 },
    { 93, 0, 1000, 1, 0, 0, 0, 0 },
    { 106, 0, 1000, 1, 0, 0, 0, 0 },
    { 107, 0, 1000, 1, 0, 1, 0, 0 },
    { 108, 0, 1000, 1, 0, 1, 1, 0 },
    { 109, 0, 1000, 1, 0, 1, 0, 0 },
    { 113, 0, 1000, 1, 0, 1, 0, 0 },
    { 126, 0, 1000, 1, 0, 1, 0, 0 },
    { 127, 0, 1000, 1, 0, 1, 0, 0 },
    { 128, 0, 1000, 1, 0, 1, 0, 0 },
    { 129, 0, 1000, 1, 0, 1, 0, 0 },
    { 130, 0, 1000, 1, 0, 1, 0, 0 },
    { 131, 0, 1000, 1, 0, 1, 0, 0 },
    { 132, 0, 1000, 1, 0, 1, 0, 0 },
    { 133, 0, 1000, 1, 0, 1, 0, 0 },
    { 134, 0, 1000, 1, 0, 1, 0, 0 },
    { 114, 0, 1000, 1, 0, 1, 0, 0 },
    { 115, 0, 1000, 1, 0, 1, 0, 0 },
    { 116, 0, 1000, 1, 0, 1, 0, 0 },
    { 117, 0, 1000, 1, 0, 1, 0, 0 },
    { 118, 0, 1000, 1, 0, 1, 0, 0 },
    { 119, 0, 1000, 1, 0, 1, 0, 0 },
    { 120, 0, 1000, 1, 0, 1, 0, 0 },
    { 162, 0, 1000, 1, 0, 1, 0, 0 },
    { 163, 0, 1000, 1, 0, 1, 0, 0 },
    { 164, 0, 1000, 1, 0, 1, 0, 0 },
    { 165, 0, 1000, 1, 0, 1, 0, 0 },
    { 166, 0, 1000, 2, 0, 1, 0, 0 },
    { 167, 0, 1000, 1, 0, 1, 0, 0 },
    { 168, 0, 1000, 1, 0, 1, 0, 0 },
    { 169, 0, 1000, 1, 0, 1, 0, 0 },
    { 170, 0, 1000, 1, 0, 1, 0, 0 },
    { 171, 0, 1000, 1, 0, 1, 0, 0 },
    { 172, 0, 1000, 1, 0, 1, 0, 0 },
    { 173, 0, 1000, 1, 0, 1, 0, 0 },
    { 174, 0, 1000, 1, 0, 1, 0, 0 },
    { 176, 0, 1000, 1, 0, 1, 0, 0 },
    { 177, 0, 1000, 1, 0, 1, 0, 0 },
    { 178, 0, 1000, 1, 0, 1, 1, 0 },
    { 179, 0, 1000, 1, 0, 1, 0, 0 },
    { 180, 0, 1000, 1, 0, 1, 0, 0 },
    { 181, 0, 1000, 1, 0, 1, 0, 0 },
    { 182, 0, 1000, 1, 0, 1, 0, 0 },
    { 183, 0, 1000, 1, 0, 1, 1, 0 },
    { 184, 0, 1000, 4, 1, 1, 1, 0 },
    { 185, 0, 1000, 4, 2, 1, 1, 0 },
    { 186, 0, 1000, 1, 0, 1, 1, 0 },
    { 187, 0, 1000, 1, 0, 1, 1, 0 },
    { 188, 0, 1000, 1, 0, 1, 0, 0 },
    { 189, 0, 1000, 1, 0, 1, 1, 0 },
    { 190, 0, 1000, 1, 0, 1, 1, 0 },
    { 191, 0, 1000, 128, 3, 1, 1, 0 },
    { 192, 0, 1000, 1, 0, 1, 0, 0 },
    { 193, 0, 1000, 1, 0, 1, 1, 0 },
    { 194, 0, 1000, 1, 0, 1, 0, 0 },
    { 195, 0, 1000, 128, 3, 1, 1, 0 },
    { 196, 0, 1000, 1, 0, 1, 1, 0 },
    { 197, 0, 1000, 128, 3, 1, 1, 0 },
    { 198, 0, 1000, 8, 3, 1, 0, 0 },
    { 199, 0, 1000, 1, 0, 1, 0, 0 },
    { 200, 0, 1000, 1, 0, 1, 0, 0 },
    { 201, 0, 1000, 1, 0, 1, 0, 0 },
    { 202, 0, 1000, 1, 0, 1, 0, 0 },
    { 203, 0, 1000, 1, 0, 1, 0, 0 },
    { 204, 0, 1000, 1, 0, 2, 0, 0 },
    { 205, 0, 1000, 1, 0, 2, 0, 0 },
    { 206, 0, 1000, 4, 5, 2, 1, 0 },
    { 207, 0, 1000, 4, 5, 2, 0, 0 },
    { 208, 0, 1000, 1, 0, 15, 0, 0 },
    { 209, 0, 1000, 1, 0, 15, 0, 0 },
    { 210, 0, 1000, 1, 0, 15, 0, 0 },
    { 211, 0, 1000, 1, 0, 15, 0, 0 },
    { 212, 0, 1000, 1, 0, 1, 0, 0 },
    { 213, 0, 1000, 1, 0, 1, 0, 0 },
    { 214, 0, 1000, 1, 0, 1, 0, 0 },
    { 215, 0, 1000, 1, 0, 1, 0, 0 },
    { 216, 0, 1000, 1, 0, 3, 0, 0 },
    { 217, 0, 1000, 1, 0, 1, 0, 0 },
    { 218, 0, 1000, 1, 0, 1, 0, 0 },
    { 219, 0, 1000, 1, 0, 1, 0, 0 },
    { 220, 0, 1000, 1, 0, 1, 0, 0 },
    { 221, 0, 1000, 1, 0, 1, 0, 0 },
    { 222, 0, 1000, 1, 0, 1, 0, 0 },
    { 223, 0, 1000, 1, 0, 1, 0, 0 },
    { 224, 0, 1000, 1, 0, 1, 0, 0 },
    { 225, 0, 1000, 1, 0, 1, 0, 0 },
    { 226, 0, 1000, 1, 0, 1, 0, 0 },
    { 227, 0, 1000, 1, 0, 1, 0, 0 },
    { 228, 0, 1000, 1, 0, 1, 0, 0 },
    { 229, 0, 28, 512, 1, 14, 0, 0 },
    { 229, 0, 1000, 1, 0, 14, 0, 0 },
    { 230, 0, 23, 512, 1, 14, 0, 0 },
    { 230, 0, 100, 1, 0, 14, 0, 0 },
    { 231, 0, 1000, 32, 2, 14, 0, 0 },
    { 232, 0, 1000, 64, 3, 1, 0, 0 },
    { 233, 0, 1000, 128, 3, 1, 0, 0 },
    { 234, 0, 1000, 1, 0, 1, 0, 0 },
    { 235, 0, 1000, 1024, 20, 25, 0, 0 },
    { 236, 0, 1000, 512, 3, 1, 0, 0 },
    { 237, 0, 1000, 1, 0, 1, 0, 0 },
    { 238, 0, 1000, 512, 0, 1, 0, 0 },
    { 239, 0, 1000, 1, 0, 1, 0, 0 },
    { 240, 0, 1000, 1, 0, 1, 0, 0 },
    { 241, 0, 1000, 1, 0, 1, 0, 0 },
    { 242, 0, 1000, 1, 0, 1, 0, 0 },
    { 243, 0, 1000, 1, 0, 1, 0, 0 },
    { 244, 0, 1000, 1, 0, 1, 0, 0 },
    { 245, 0, 1000, 1, 0, 1, 0, 0 },
    { 246, 0, 1000, 2, 0, 1, 0, 0 },
    { 247, 0, 1000, 4, 1, 1, 1, 0 },
    { 248, 0, 1000, 1, 0, 1, 0, 0 },
    { 249, 0, 1000, 1, 0, 1, 0, 0 },
    { 250, 0, 1000, 1, 0, 4, 0, 0 },
    { 251, 0, 1000, 1, 0, 7, 0, 0 },
    { 252, 0, 1000, 1, 0, 7, 0, 0 },
    { 253, 0, 1000, 1, 0, 5, 0, 0 },
    { 254, 0, 1000, 1, 0, 5, 0, 0 },
    { 255, 0, 1000, 1, 0, 6, 0, 0 },
    { 256, 0, 1000, 1, 0, 6, 0, 0 },
    { 257, 0, 1000, 1, 0, 4, 0, 0 },
    { 258, 0, 1000, 1, 0, 4, 0, 0 },
    { 265, 0, 1000, 1, 0, 0, 0, 0 },
    { 278, 0, 1000, 1, 0, 0, 0, 0 },
    { 279, 0, 1000, 1, 0, 0, 0, 0 },
    { 280, 0, 1000, 1, 0, 0, 0, 0 },
    { 281, 0, 1000, 1, 0, 0, 0, 0 },
    { 282, 0, 1000, 1, 0, 1, 0, 0 },
    { 283, 0, 1000, 1, 0, 1, 0, 0 },
    { 284, 0, 1000, 1, 0, 1, 0, 0 },
    { 285, 0, 1000, 1, 0, 1, 0, 0 },
    { 289, 0, 1000, 1, 0, 1, 0, 0 },
    { 290, 0, 1000, 1, 0, 1, 0, 0 },
    { 291, 0, 1000, 1, 0, 1, 0, 0 },
    { 292, 0, 1000, 1, 0, 1, 0, 0 },
    { 293, 0, 1000, 1, 0, 1, 0, 0 },
    { 316, 0, 1000, 1, 0, 1, 0, 0 },
    { 317, 0, 1000, 2, 0, 1, 0, 0 },
    { 318, 0, 1000, 1, 0, 1, 0, 0 },
    { 319, 0, 1000, 1, 0, 1, 0, 0 },
    { 320, 0, 1000, 1, 0, 1, 0, 0 },
    { 321, 0, 1000, 1, 0, 1, 0, 0 },
    { 322, 0, 1000, 1, 0, 1, 0, 0 },
    { 323, 0, 1000, 1, 0, 1, 0, 0 },
    { 324, 0, 1000, 1, 0, 1, 0, 0 },
    { 325, 0, 1000, 1, 0, 1, 0, 0 },
    { 326, 0, 1000, 1, 0, 1, 0, 0 },
    { 327, 0, 1000, 1, 0, 1, 0, 0 },
    { 328, 0, 1000, 1, 0, 1, 0, 0 },
    { 330, 0, 1000, 1, 0, 1, 1, 0 },
    { 331, 0, 1000, 1, 0, 1, 0, 0 },
    { 332, 0, 1000, 1, 0, 1, 0, 0 },
    { 333, 0, 1000, 1, 0, 1, 0, 0 },
    { 334, 0, 1000, 1, 0, 1, 0, 0 },
    { 335, 0, 1000, 1, 0, 1, 1, 0 },
    { 336, 0, 1000, 4, 1, 1, 1, 0 },
    { 337, 0, 1000, 1, 0, 1, 1, 0 },
    { 338, 0, 20, 128, 3, 1, 1, 0 },
    { 338, 0, 1000, 1, 0, 1, 1, 0 },
    { 339, 0, 1000, 1, 0, 1, 0, 0 },
    { 340, 0, 1000, 1, 0, 1, 1, 0 },
    { 341, 0, 1000, 1, 0, 1, 0, 0 },
    { 342, 0, 1000, 128, 3, 1, 1, 0 },
    { 343, 0, 1000, 1, 0, 1, 1, 0 },
    { 344, 0, 1000, 128, 3, 1, 1, 0 },
    { 345, 0, 1000, 1, 0, 1, 0, 0 },
    { 346, 0, 1000, 1, 0, 1, 0, 0 },
    { 347, 0, 1000, 1, 0, 1, 0, 0 },
    { 348, 0, 1000, 1, 0, 1, 0, 0 },
    { 349, 0, 1000, 1, 0, 1, 0, 0 },
    { 350, 0, 1000, 1, 0, 1, 0, 0 },
    { 351, 0, 1000, 1, 0, 1, 0, 0 },
    { 352, 0, 1000, 1, 0, 1, 0, 0 },
    { 353, 0, 1000, 1, 0, 1, 0, 0 },
    { 354, 0, 1000, 1, 0, 1, 0, 0 },
    { 355, 0, 1000, 1, 0, 1, 0, 0 },
    { 356, 0, 1000, 4, 1, 1, 1, 0 },
    { 357, 0, 1000, 1, 0, 1, 0, 0 },
    { 358, 0, 1000, 1, 0, 1, 0, 0 },
    { 359, 0, 1000, 1, 0, 18, 0, 0 },
    { 360, 0, 1000, 1, 0, 18, 0, 0 },
    { 361, 0, 1000, 1, 0, 18, 0, 0 },
    { 362, 0, 1000, 1, 0, 18, 0, 0 },
    { 363, 0, 1000, 1, 0, 18, 0, 0 },
    { 364, 0, 1000, 1, 0, 3, 0, 0 },
    { 365, 0, 1000, 1, 0, 1, 0, 0 },
    { 366, 0, 1000, 1, 0, 1, 0, 0 },
    { 367, 0, 1000, 1, 0, 1, 0, 0 },
    { 368, 0, 1000, 1, 0, 1, 0, 0 },
    { 369, 0, 1000, 1, 0, 1, 0, 0 },
    { 370, 0, 1000, 1, 0, 1, 0, 0 },
    { 371, 0, 1000, 1, 0, 1, 0, 0 },
    { 372, 0, 1000, 1, 0, 1, 0, 0 },
    { 373, 0, 1000, 1, 0, 1, 0, 0 },
    { 374, 0, 1000, 1, 0, 1, 0, 0 },
    { 375, 0, 1000, 1, 0, 1, 0, 0 },
    { 376, 0, 1000, 1, 0, 1, 0, 0 },
    { 377, 0, 1000, 1, 0, 1, 0, 0 },
    { 378, 0, 1000, 512, 1, 13, 0, 0 },
    { 379, 0, 1000, 512, 1, 13, 0, 0 },
    { 380, 0, 1000, 64, 3, 13, 0, 0 },
    { 381, 0, 1000, 64, 3, 13, 0, 0 },
    { 382, 0, 1000, 128, 3, 13, 0, 0 },
    { 383, 0, 1000, 1, 0, 1, 0, 0 },
    { 384, 0, 1000, 1024, 20, 28, 0, 0 },
    { 385, 0, 1000, 1, 0, 1, 0, 0 },
    { 386, 0, 1000, 1, 0, 1, 0, 0 },
    { 387, 0, 1000, 2, 0, 1, 0, 0 },
    { 388, 0, 1000, 1, 0, 1, 0, 0 },
    { 389, 0, 1000, 1, 0, 1, 0, 0 },
    { 390, 0, 1000, 1, 0, 1, 0, 0 },
    { 391, 0, 1000, 1, 0, 1, 0, 0 },
    { 392, 0, 1000, 1, 0, 1, 0, 0 },
    { 393, 0, 1000, 1, 0, 1, 0, 0 },
    { 394, 0, 1000, 1, 0, 1, 1, 0 },
    { 395, 0, 1000, 1, 0, 1, 0, 0 },
    { 396, 0, 1000, 1, 0, 1, 0, 0 },
    { 397, 0, 1000, 1, 0, 1, 0, 0 },
    { 398, 0, 1000, 1, 0, 1, 0, 0 },
    { 399, 0, 1000, 1, 0, 1, 0, 0 },
    { 400, 0, 1000, 1, 0, 1, 0, 0 },
    { 401, 0, 1000, 1, 0, 1, 0, 0 },
    { 402, 0, 1000, 1, 0, 1, 0, 0 },
    { 410, 0, 1000, 1, 0, 0, 0, 0 },
    { 422, 0, 1000, 1, 0, 0, 0, 0 },
    { 423, 0, 1000, 1, 0, 0, 0, 0 },
    { 424, 0, 1000, 1, 0, 0, 0, 0 },
    { 425, 0, 1000, 1, 0, 0, 0, 0 },
    { 426, 0, 1000, 1, 0, 1, 0, 0 },
    { 427, 0, 1000, 1, 0, 1, 0, 0 },
    { 428, 0, 1000, 1, 0, 1, 0, 0 },
    { 429, 0, 1000, 1, 0, 1, 0, 0 },
    { 435, 0, 1000, 1, 0, 18, 0, 0 },
    { 436, 0, 1000, 1, 0, 18, 0, 0 },
    { 437, 0, 1000, 1, 0, 18, 0, 0 },
    { 438, 0, 1000, 1, 0, 18, 0, 0 },
    { 439, 0, 1000, 1, 0, 18, 0, 0 },
    { 440, 0, 1000, 1, 0, 18, 0, 0 },
    { 441, 0, 1000, 1, 0, 18, 0, 0 },
    { 442, 0, 1000, 1, 0, 1, 0, 0 },
    { 443, 0, 1000, 1, 0, 1, 0, 0 },
    { 453, 0, 1000, 1, 0, 1, 0, 0 },
    { 454, 0, 1000, 1, 0, 1, 0, 0 },
    { 455, 0, 1000, 1, 0, 1, 0, 0 },
    { 456, 0, 1000, 1, 0, 1, 0, 0 },
    { 457, 0, 1000, 1, 0, 1, 0, 0 },
    { 458, 0, 1000, 1, 0, 1, 0, 0 },
    { 459, 0, 1000, 1, 0, 1, 0, 0 },
    { 460, 0, 1000, 1, 0, 1, 0, 0 },
    { 461, 0, 1000, 1, 0, 1, 0, 0 },
    { 462, 0, 1000, 2, 0, 1, 0, 0 },
    { 463, 0, 1000, 1, 0, 1, 0, 0 },
    { 464, 0, 1000, 1, 0, 1, 0, 0 },
    { 465, 0, 1000, 1, 0, 1, 0, 0 },
    { 466, 0, 1000, 1, 0, 1, 0, 0 },
    { 467, 0, 1000, 1, 0, 1, 0, 0 },
    { 468, 0, 1000, 1, 0, 1, 0, 0 },
    { 469, 0, 1000, 1, 0, 1, 0, 0 },
    { 470, 0, 1000, 1, 0, 1, 0, 0 },
    { 471, 0, 1000, 1, 0, 1, 0, 0 },
    { 474, 0, 1000, 1, 0, 1, 1, 0 },
    { 475, 0, 1000, 1, 0, 1, 0, 0 },
    { 476, 0, 1000, 1, 0, 16, 0, 0 },
    { 477, 0, 1000, 1, 0, 16, 0, 0 },
    { 478, 0, 1000, 1, 0, 1, 0, 0 },
    { 479, 0, 1000, 1, 0, 1, 1, 0 },
    { 480, 0, 1000, 1, 0, 1, 0, 0 },
    { 481, 0, 1000, 4, 1, 1, 1, 0 },
    { 482, 0, 1000, 1, 0, 1, 0, 0 },
    { 483, 0, 1000, 1, 0, 1, 1, 0 },
    { 484, 0, 1000, 128, 3, 1, 1, 0 },
    { 485, 0, 1000, 1, 0, 1, 0, 0 },
    { 486, 0, 1000, 1, 0, 1, 1, 0 },
    { 487, 0, 1000, 1, 0, 1, 0, 0 },
    { 488, 0, 1000, 128, 3, 1, 1, 0 },
    { 489, 0, 1000, 1, 0, 1, 1, 0 },
    { 490, 0, 1000, 128, 3, 1, 1, 0 },
    { 491, 0, 1000, 1, 0, 1, 0, 0 },
    { 492, 0, 1000, 1, 0, 1, 0, 0 },
    { 493, 0, 1000, 1, 0, 1, 0, 0 },
    { 494, 0, 1000, 1, 0, 1, 0, 0 },
    { 495, 0, 1000, 1, 0, 1, 0, 0 },
    { 496, 0, 1000, 1, 0, 1, 0, 0 },
    { 497, 0, 1000, 1, 0, 1, 0, 0 },
    { 498, 0, 1000, 1, 0, 16, 0, 0 },
    { 499, 0, 1000, 1, 0, 16, 0, 0 },
    { 500, 0, 1000, 1, 0, 16, 0, 0 },
    { 501, 0, 1000, 1, 0, 16, 0, 0 },
    { 502, 0, 1000, 1, 0, 16, 0, 0 },
    { 503, 0, 1000, 1, 0, 16, 0, 0 },
    { 504, 0, 1000, 1, 0, 16, 0, 0 },
    { 505, 0, 1000, 1, 0, 16, 0, 0 },
    { 506, 0, 1000, 1, 0, 16, 0, 0 },
    { 507, 0, 1000, 1, 0, 16, 0, 0 },
    { 508, 0, 1000, 1, 0, 1, 0, 0 },
    { 509, 0, 1000, 1, 0, 1, 0, 0 },
    { 510, 0, 1000, 1, 0, 1, 0, 0 },
    { 511, 0, 1000, 1, 0, 1, 0, 0 },
    { 512, 0, 1000, 4, 1, 1, 1, 0 },
    { 513, 0, 1000, 1, 0, 1, 0, 0 },
    { 514, 0, 1000, 1, 0, 16, 0, 0 },
    { 515, 0, 1000, 1, 0, 16, 0, 0 },
    { 516, 0, 1000, 1, 0, 16, 0, 0 },
    { 517, 0, 1000, 1, 0, 16, 0, 0 },
    { 518, 0, 1000, 1, 0, 16, 0, 0 },
    { 519, 0, 1000, 1, 0, 1, 0, 0 },
    { 520, 0, 1000, 1, 0, 1, 0, 0 },
    { 521, 0, 1000, 1, 0, 3, 0, 0 },
    { 522, 0, 1000, 1, 0, 1, 0, 0 },
    { 523, 0, 1000, 1, 0, 1, 0, 0 },
    { 524, 0, 1000, 1, 0, 1, 0, 0 },
    { 525, 0, 1000, 1, 0, 1, 0, 0 },
    { 526, 0, 1000, 1, 0, 1, 0, 0 },
    { 527, 0, 1000, 1, 0, 1, 0, 0 },
    { 528, 0, 1000, 1, 0, 1, 0, 0 },
    { 529, 0, 1000, 1, 0, 1, 0, 0 },
    { 530, 0, 1000, 1, 0, 1, 0, 0 },
    { 531, 0, 1000, 1, 0, 1, 0, 0 },
    { 532, 0, 1000, 1, 0, 1, 0, 0 },
    { 533, 0, 1000, 1, 0, 1, 0, 0 },
    { 534, 0, 1000, 512, 1, 11, 0, 0 },
    { 535, 0, 1000, 512, 1, 11, 0, 0 },
    { 536, 0, 1000, 64, 2, 11, 0, 0 },
    { 537, 0, 1000, 64, 3, 1, 0, 0 },
    { 538, 0, 1000, 128, 3, 1, 0, 0 },
    { 539, 0, 1000, 256, 3, 1, 0, 0 },
    { 540, 0, 1000, 1, 0, 1, 0, 0 },
    { 541, 0, 1000, 1024, 20, 26, 0, 0 },
    { 542, 0, 1000, 1024, 20, 26, 0, 0 },
    { 543, 0, 1000, 1, 0, 1, 0, 0 },
    { 544, 0, 1000, 1, 0, 1, 0, 0 },
    { 545, 0, 1000, 4, 1, 1, 1, 0 },
    { 546, 0, 1000, 1, 0, 1, 0, 0 },
    { 547, 0, 1000, 2, 0, 1, 0, 0 },
    { 548, 0, 1000, 1, 0, 1, 0, 0 },
    { 549, 0, 1000, 1, 0, 1, 0, 0 },
    { 550, 0, 1000, 1, 0, 1, 0, 0 },
    { 551, 0, 1000, 1, 0, 1, 0, 0 },
    { 552, 0, 1000, 1, 0, 1, 0, 0 },
    { 553, 0, 1000, 1, 0, 1, 0, 0 },
    { 554, 0, 1000, 1, 0, 1, 0, 0 },
    { 564, 0, 1000, 1, 0, 0, 0, 0 },
    { 579, 0, 1000, 1, 0, 0, 0, 0 },
    { 580, 0, 1000, 1, 0, 0, 0, 0 },
    { 581, 0, 1000, 1, 0, 0, 0, 0 },
    { 582, 0, 1000, 1, 0, 0, 0, 0 },
    { 583, 0, 1000, 1, 0, 1, 0, 0 },
    { 584, 0, 1000, 1, 0, 1, 0, 0 },
    { 585, 0, 1000, 1, 0, 1, 0, 0 },
    { 586, 0, 1000, 1, 0, 1, 0, 0 },
    { 606, 0, 1000, 1, 0, 1, 0, 0 },
    { 607, 0, 1000, 1, 0, 1, 0, 0 },
    { 608, 0, 1000, 2, 0, 1, 0, 0 },
    { 609, 0, 1000, 1, 0, 1, 0, 0 },
    { 610, 0, 1000, 1, 0, 1, 0, 0 },
    { 611, 0, 1000, 1, 0, 1, 0, 0 },
    { 612, 0, 1000, 1, 0, 1, 0, 0 },
    { 613, 0, 1000, 1, 0, 1, 0, 0 },
    { 614, 0, 1000, 1, 0, 1, 0, 0 },
    { 615, 0, 1000, 1, 0, 1, 0, 0 },
    { 616, 0, 1000, 1, 0, 1, 0, 0 },
    { 617, 0, 1000, 1, 0, 1, 0, 0 },
    { 618, 0, 1000, 1, 0, 1, 0, 0 },
    { 619, 0, 1000, 1, 0, 1, 0, 0 },
    { 620, 0, 1000, 1, 0, 1, 1, 0 },
    { 621, 0, 1000, 1, 0, 1, 0, 0 },
    { 622, 0, 1000, 1, 0, 1, 0, 0 },
    { 623, 0, 1000, 1, 0, 1, 0, 0 },
    { 624, 0, 1000, 1, 0, 1, 0, 0 },
    { 625, 0, 1000, 1, 0, 1, 1, 0 },
    { 626, 0, 1000, 1, 0, 1, 0, 0 },
    { 627, 0, 1000, 1, 0, 1, 0, 0 },
    { 628, 0, 1000, 4, 1, 1, 1, 0 },
    { 629, 0, 1000, 1, 0, 1, 1, 0 },
    { 630, 0, 1000, 128, 3, 1, 1, 0 },
    { 631, 0, 1000, 1, 0, 1, 0, 0 },
    { 632, 0, 1000, 1, 0, 1, 1, 0 },
    { 633, 0, 1000, 1, 0, 1, 0, 0 },
    { 634, 0, 1000, 128, 3, 1, 1, 0 },
    { 635, 0, 1000, 128, 3, 1, 1, 0 },
    { 636, 0, 1000, 1, 0, 1, 1, 0 },
    { 637, 0, 1000, 1, 0, 1, 1, 0 },
    { 638, 0, 1000, 1, 0, 19, 0, 0 },
    { 639, 0, 1000, 1, 0, 19, 0, 0 },
    { 640, 0, 1000, 1, 0, 19, 0, 0 },
    { 641, 0, 1000, 1, 0, 19, 0, 0 },
    { 642, 0, 1000, 1, 0, 19, 0, 0 },
    { 643, 0, 1000, 1, 0, 1, 0, 0 },
    { 644, 0, 1000, 1, 0, 1, 0, 0 },
    { 645, 0, 1000, 4, 1, 1, 1, 0 },
    { 646, 0, 1000, 1, 0, 1, 0, 0 },
    { 647, 0, 1000, 1, 0, 1, 0, 0 },
    { 648, 0, 1000, 1, 0, 1, 0, 0 },
    { 649, 0, 1000, 1, 0, 1, 0, 0 },
    { 650, 0, 1000, 1, 0, 1, 0, 0 },
    { 651, 0, 1000, 1, 0, 1, 0, 0 },
    { 652, 0, 1000, 1, 0, 1, 0, 0 },
    { 653, 0, 1000, 1, 0, 1, 0, 0 },
    { 654, 0, 1000, 1, 0, 1, 0, 0 },
    { 655, 0, 1000, 1, 0, 1, 1, 0 },
    { 656, 0, 1000, 1, 0, 1, 1, 0 },
    { 657, 0, 1000, 1, 0, 1, 0, 0 },
    { 658, 0, 1000, 1, 0, 1, 0, 0 },
    { 659, 0, 1000, 1, 0, 3, 0, 0 },
    { 660, 0, 1000, 1, 0, 1, 0, 0 },
    { 661, 0, 1000, 1, 0, 1, 0, 0 },
    { 662, 0, 1000, 1, 0, 1, 0, 0 },
    { 663, 0, 1000, 1, 0, 1, 0, 0 },
    { 664, 0, 1000, 1, 0, 1, 0, 0 },
    { 665, 0, 1000, 1, 0, 1, 0, 0 },
    { 666, 0, 1000, 1, 0, 1, 0, 0 },
    { 667, 0, 1000, 1, 0, 1, 0, 0 },
    { 668, 0, 1000, 1, 0, 1, 0, 0 },
    { 669, 0, 1000, 1, 0, 1, 0, 0 },
    { 670, 0, 1000, 1, 0, 1, 0, 0 },
    { 671, 0, 1000, 1, 0, 1, 0, 0 },
    { 672, 0, 1000, 1, 0, 1, 0, 0 },
    { 673, 0, 1000, 1, 0, 1, 0, 0 },
    { 674, 0, 1000, 1, 0, 1, 0, 0 },
    { 675, 0, 1000, 512, 1, 11, 0, 0 },
    { 676, 0, 1000, 512, 1, 11, 0, 0 },
    { 677, 0, 1000, 512, 2, 11, 0, 0 },
    { 678, 0, 1000, 64, 3, 1, 0, 0 },
    { 679, 22, 29, 2048, 5, 12, 0, 0 },
    { 679, 0, 1000, 1, 0, 1, 0, 0 },
    { 680, 0, 1000, 128, 3, 1, 0, 0 },
    { 681, 0, 1000, 1, 0, 1, 0, 0 },
    { 682, 0, 1000, 1024, 20, 27, 0, 0 },
    { 683, 0, 1000, 1, 0, 1, 0, 0 },
    { 684, 0, 1000, 1, 0, 1, 0, 0 },
    { 685, 0, 1000, 1, 0, 1, 0, 0 },
    { 686, 0, 1000, 1, 0, 1, 0, 0 },
    { 687, 0, 1000, 2, 0, 1, 0, 0 },
    { 688, 0, 1000, 1, 0, 1, 0, 0 },
    { 689, 0, 1000, 1, 0, 1, 0, 0 },
    { 690, 0, 1000, 1, 0, 1, 0, 0 },
    { 691, 0, 1000, 1, 0, 1, 0, 0 },
    { 692, 0, 1000, 4, 1, 1, 1, 0 },
    { 693, 0, 1000, 1, 0, 1, 0, 0 },
    { 694, 0, 1000, 1, 0, 1, 0, 0 },
    { 695, 0, 1000, 1, 0, 1, 0, 0 },
    { 696, 0, 1000, 1, 0, 4, 0, 0 },
    { 697, 0, 1000, 1, 0, 6, 0, 0 },
    { 698, 0, 1000, 1, 0, 7, 0, 0 },
    { 699, 0, 1000, 1, 0, 4, 0, 0 },
    { 700, 0, 1000, 1, 0, 4, 0, 0 },
    { 701, 0, 1000, 1, 0, 4, 0, 0 },
    { 702, 0, 1000, 1, 0, 6, 0, 0 },
    { 703, 0, 1000, 1, 0, 7, 0, 0 },
    { 713, 0, 1000, 1, 0, 0, 0, 0 },
    { 740, 0, 1000, 1, 0, 0, 0, 0 },
    { 741, 0, 1000, 1, 0, 0, 0, 0 },
    { 742, 0, 1000, 1, 0, 0, 0, 0 },
    { 743, 0, 1000, 1, 0, 1, 0, 0 },
    { 744, 0, 1000, 1, 0, 1, 0, 0 },
    { 745, 0, 1000, 1, 0, 1, 0, 0 },
    { 749, 0, 1000, 2, 0, 1, 0, 0 },
    { 750, 0, 1000, 2, 0, 1, 0, 0 },
    { 753, 0, 1000, 16, 3, 8, 0, 0 },
    { 754, 0, 1000, 16, 3, 8, 0, 0 },
    { 755, 0, 1000, 16, 3, 8, 0, 0 },
    { 756, 0, 1000, 16, 3, 8, 0, 0 },
    { 758, 0, 1000, 16, 3, 8, 0, 0 },
    { 759, 0, 1000, 16, 3, 8, 0, 0 },
    { 760, 0, 1000, 16, 3, 8, 0, 0 },
    { 761, 0, 1000, 16, 3, 8, 0, 0 },
    { 762, 0, 1000, 16, 3, 8, 0, 0 },
    { 1453, 0, 1000, 1, 0, 22, 0, 0 },
    { 1454, 0, 1000, 1, 0, 22, 0, 0 },
    { 1455, 0, 1000, 16, 3, 23, 0, 0 },
    { 1456, 0, 1000, 1, 0, 22, 0, 0 },
    { 1457, 0, 1000, 1, 0, 22, 0, 0 },
    { 1677, 0, 1000, 1, 0, 1, 0, 0 },
    { 1678, 0, 1000, 1, 0, 1, 0, 0 },
    { 1679, 0, 1000, 1, 0, 1, 0, 0 },
    { 1680, 0, 1000, 1, 0, 1, 0, 0 },
    { 1684, 0, 1000, 4, 1, 1, 1, 0 },
    { 1685, 0, 1000, 1, 0, 1, 0, 0 },
    { 1686, 0, 1000, 1, 0, 1, 1, 0 },
    { 1687, 0, 1000, 1, 0, 1, 1, 0 },
    { 1688, 0, 1000, 128, 3, 1, 1, 0 },
    { 1689, 0, 1000, 1, 0, 19, 0, 0 },
    { 1690, 0, 1000, 1, 0, 19, 0, 0 },
    { 1691, 0, 1000, 1, 0, 19, 0, 0 },
    { 1692, 0, 1000, 1, 0, 1, 0, 0 },
    { 1693, 0, 1000, 1, 0, 1, 0, 0 },
    { 1694, 0, 1000, 1, 0, 1, 0, 0 },
    { 1695, 0, 1000, 1, 0, 1, 0, 0 },
    { 1696, 0, 1000, 4, 1, 1, 1, 0 },
    { 1697, 0, 1000, 1, 0, 1, 0, 0 },
    { 1698, 0, 1000, 1, 0, 1, 0, 0 },
    { 1699, 0, 1000, 1, 0, 1, 0, 0 },
    { 1700, 0, 1000, 1, 0, 1, 0, 0 },
    { 1709, 0, 1000, 1, 0, 1, 0, 0 },
    { 1710, 0, 1000, 512, 1, 1, 0, 0 },
    { 1711, 0, 1000, 512, 1, 1, 0, 0 },
    { 1712, 0, 1000, 128, 3, 1, 0, 0 },
    { 1713, 0, 1000, 512, 3, 1, 0, 0 },
    { 1714, 0, 1000, 512, 1, 1, 0, 0 },
    { 1715, 0, 1000, 256, 3, 1, 0, 0 },
    { 1716, 0, 1000, 1, 0, 1, 0, 0 },
    { 1717, 0, 1000, 1, 0, 1, 0, 0 },
    { 1718, 0, 1000, 1, 0, 1, 0, 0 },
    { 1719, 0, 1000, 4, 1, 1, 0, 0 },
    { 1720, 0, 1000, 1, 0, 1, 0, 0 },
    { 1726, 0, 1000, 1, 0, 1, 0, 0 },
    { -1, 0, 1000, 0, 0, 1, 0, 0 },
};
// Actor-pair interactions, the last entry chain 0.
InteractionEntry gActorInteractionTable[4] = {
    { -2, -1, -1, 12, actorTriggerPlayerKnockbackSound, 2 },
    { -2, -1, -1, 11, actorTriggerPlayerKnockbackSound, 2 },
    { -2, -1, -1, 5, actorTriggerPlayerKnockbackSound, 2 },
    { -8, -1, -1, 5, actorTriggerPlayerKnockbackSound, 0 },
};

extern CollisionTableSlot gActorTypeCollisionTables[];


void actorCollisionProcessHit(Actor *targetActor, ActorCallbackNode *node) {
    s32 done;
    Actor *attacker;
    CollisionInteractionEntry *interactions;
    CollisionTableEntry *table;
    u8 entryAllowed;
    s32 i;
    PlayerState *playerState;
    u8 hitPhase;
    u8 curPhase;

    attacker = node->source;
    i = 0;
    done = 0;
    if (actorTableContains(attacker) && attacker->instanceId == ((CollisionHitRecord *)node->payload)->sourceId) {
        table = gActorTypeCollisionTables[targetActor->actorType].table;
        if (table == NULL) {
            if (attacker->flags & 0x20000) {
                actorCollisionRecordDefaultHit(attacker);
            }
        } else {
            interactions = actorCollisionFindTableEntry(table, attacker->actorType, attacker->collisionFlags);
            if ((attacker->flags & 0x80000) || (targetActor->flags & 0x80000)) {
                if (targetActor == attacker->parentActor || attacker == targetActor->parentActor) {
                    return;
                }
            }
            if (interactions == NULL) {
                if (attacker->flags & 0x20000) {
                    actorCollisionRecordDefaultHit(attacker);
                }
            } else {
                while (!done) {
                    if ((interactions[i].targetMask & targetActor->interactionType) && (interactions[i].attackerMask & attacker->interactionType)) {
                        if (interactions[i].filter != NULL) {
                            entryAllowed = interactions[i].filter(targetActor, attacker, node);
                        } else {
                            entryAllowed = 1;
                        }
                        if (entryAllowed) {
                            hitPhase = interactions[i].phase;
                            curPhase = gActorGlobalState.bossFightPhase;
                            if (curPhase < hitPhase) {
                                gActorGlobalState.targetActor = attacker;
                                gActorGlobalState.bossFightPhase = interactions[i].phase;
                            }
                            if (gActorGlobalState.collisionEventCount < 0xF) {
                                gActorGlobalState.collisionEventActors[gActorGlobalState.collisionEventCount] = attacker;
                                gActorGlobalState.collisionEvents[gActorGlobalState.collisionEventCount] = interactions[i].event;
                                gActorGlobalState.collisionEventCount++;
                                if (attacker->collisionFlags & 1) {
                                    playerState = attacker->customState;
                                    if (playerState->surfaceTimer != 0) {
                                        if (gActorTypeCollisionTables[targetActor->actorType].invulnBlocksDamage != 0) {
                                            switch (gActorGlobalState.collisionEvents[gActorGlobalState.collisionEventCount - 1]) {
                                            case COLLISION_EVT_DAMAGE_REACTION:
                                            case COLLISION_EVT_DAMAGE_REACTION_HEAVY:
                                                gActorGlobalState.collisionEventCount--;
                                                break;
                                            }
                                        }
                                    }
                                    if ((targetActor->collisionFlags & 2) && actorTypeStopsPlayerOnContact(targetActor->actorType)) {
                                        attacker->renderFlags |= 0x1000;
                                    }
                                }
                            }
                            if (interactions[i].chain == INTERACTION_CHAIN_END || interactions[i].chain == INTERACTION_CHAIN_STOP) {
                                done = 1;
                            }
                        }
                    }
                    if (interactions[i].chain == INTERACTION_CHAIN_END) {
                        done = 1;
                    }
                    i++;
                }
                if (targetActor->flags & 0x20000000) {
                    gActorGlobalState.bossFightPhase = 1;
                }
                if (gActorGlobalState.bossFightPhase == 6 || gActorGlobalState.bossFightPhase == 7) {
                    actorApplyDamage(targetActor, attacker);
                }
                actorCollisionRunInteractionTable(targetActor, attacker);
            }
        }
    }
}

void actorCollisionRunInteractionTable(Actor *actorA, Actor *actorB) {
    s32 done;
    s32 found;
    s32 i;
    s32 j;

    done = 0;
    for (i = 0; !done; i++) {
        if (actorCollisionPatternMatches(actorA->actorType, actorA->collisionFlags, gActorInteractionTable[i].patternA) &&
            actorCollisionPatternMatches(actorB->actorType, actorB->collisionFlags, gActorInteractionTable[i].patternB) &&
            ((gActorInteractionTable[i].phase == -1) || gActorInteractionTable[i].phase == gActorGlobalState.bossFightPhase)) {
            if (gActorInteractionTable[i].event != -1) {
                found = 0;
                for (j = 0; !found && j < gActorGlobalState.collisionEventCount;) {
                    if (actorB == gActorGlobalState.collisionEventActors[j] && gActorGlobalState.collisionEvents[j] == gActorInteractionTable[i].event) {
                        found = 1;
                    } else {
                        j++;
                    }
                }
            } else {
                found = 1;
            }
            if (found) {
                gActorInteractionTable[i].handler(actorA, actorB, gActorInteractionTable[i].phase, gActorInteractionTable[i].event);
                switch (gActorInteractionTable[i].chain) {
                case INTERACTION_CHAIN_END:
                case INTERACTION_CHAIN_STOP:
                    done = 1;
                    break;
                }
            }
        }
        if (gActorInteractionTable[i].chain == INTERACTION_CHAIN_END) {
            done = 1;
        }
    }
}

s32 actorCollisionPatternMatches(s16 actorType, s16 actorFlags, s16 pattern) {
    if (pattern == actorType) {
        return 1;
    }
    switch (pattern) {
    case -1:
        if (actorFlags == 1) {
            return 1;
        }
        break;
    case -2:
        if (actorFlags == 2) {
            return 1;
        }
        break;
    case -8:
        if (actorFlags == 0x80) {
            return 1;
        }
        break;
    case -3:
        if (actorFlags == 4) {
            return 1;
        }
        break;
    case -4:
        if (actorFlags == 8) {
            return 1;
        }
        break;
    case -5:
        if (actorFlags == 0x10) {
            return 1;
        }
        break;
    case -6:
        if (actorFlags == 0x20) {
            return 1;
        }
        break;
    case -7:
        if (actorFlags == 0x40) {
            return 1;
        }
        break;
    }
    return 0;
}


void actorCollisionRecordDefaultHit(Actor *actor) {
    if (gActorGlobalState.bossFightPhase < 2) {
        gActorGlobalState.targetActor = actor;
        gActorGlobalState.bossFightPhase = 1;
    }
    if (gActorGlobalState.collisionEventCount < 0xF) {
        gActorGlobalState.collisionEventActors[gActorGlobalState.collisionEventCount] = actor;
        gActorGlobalState.collisionEvents[gActorGlobalState.collisionEventCount] = COLLISION_EVT_DEFAULT_HIT;
        gActorGlobalState.collisionEventCount++;
    }
}

void actorApplyDamage(Actor *target, Actor *attacker) {
    if ((target->health -= attacker->damage) <= 0) {
        gActorGlobalState.bossFightPhase = 9;
        return;
    }
    if (gActorGlobalState.bossFightPhase == 6) {
        gActorGlobalState.bossFightPhase = 4;
    }
    if (gActorGlobalState.bossFightPhase == 7) {
        gActorGlobalState.bossFightPhase = 5;
    }
}

CollisionInteractionEntry *actorCollisionFindTableEntry(CollisionTableEntry *table, s16 actorType, s16 actorFlags) {
    s32 pattern;
    CollisionInteractionEntry *entries;
    s32 match;

    do {
        pattern = table->pattern;
        entries = table->entries;
        match = actorCollisionPatternMatches(actorType, actorFlags, pattern);
        table++;
    } while (!match && pattern != 0);
    return entries;
}

void actorCollisionCheckBoundingBoxes(Actor *actor) {
    s16 animId;
    s16 frame;
    s32 index;
    s32 retry;
    s32 done;
    CollisionThresholdEntry *entry;
    PlayerState *playerState;
    u8 pad;
    u8 valid;

    done = 0;
    index = 0;
    animId = actor->sub4->model->animId;
    playerState = actor->customState;
    frame = actor->sub4->model->frame;
    retry = 0;
    valid = 1;

    if (animId == -1) {
        actor->interactionType = 0;
        return;
    }

    if (playerState->animThresholdIndex != -1) {
        index = playerState->animThresholdIndex;
        retry = 1;
    }

    do {
        if (sCollisionAnimThresholds[index].animId == -1) {
            done = 1;
        } else if (animId == sCollisionAnimThresholds[index].animId) {
            if ((frame >= sCollisionAnimThresholds[index].frameMin) && (frame <= sCollisionAnimThresholds[index].frameMax)) {
                entry = &sCollisionAnimThresholds[index];
                actor->interactionType = entry->interactionType;
                actor->damage = entry->damage;
                if (entry->flags & 1) {
                    actor->renderFlags |= 0x80;
                } else {
                    actor->renderFlags &= ~0x80;
                }
                actorCollisionUpdateNodeFlags(actor, entry->nodeFlagSet);
                if (valid) {
                    playerState->animThresholdIndex = index;
                } else {
                    playerState->animThresholdIndex = -1;
                }
                return;
            }
            valid = 0;
        }

        if (retry) {
            index = 0;
            retry = 0;
            done = 0;
        } else {
            index++;
        }
    } while (!done);

    actor->interactionType = 0;
    actor->damage = 0;
}


void actorCollisionUpdateNodeFlags(Actor *actor, u8 flagIndex) {
    s32 match;
    s16 i;
    s8 *ptr;

    actorCollisionOverrideNodeFlagSet(actor, &flagIndex);
    actorClearAllNodeFlags(actor);
    ptr = sCollisionNodeFlagSets[flagIndex];
    if (*ptr != -1) {
        do {
            actorSetNodeFlag(actor, *ptr);
            match = 0;
            for (i = 0; i < 24 && !match;) {
                if ((actor->actorType == sCollisionNodeValues[i].actorType) && (*ptr == sCollisionNodeValues[i].node)) {
                    actorSetNodeValue(actor, *ptr, sCollisionNodeValues[i].value);
                    match = 1;
                } else {
                    actorSetNodeValue(actor, *ptr, 0);
                    i++;
                }
            }
            ptr++;
        } while (*ptr != -1);
    }
}

extern s32 gCurrentMap;
void actorCollisionOverrideNodeFlagSet(Actor *actor, u8 *outFlagIndex) {
    if ((gCurrentMap == MAP_FUNGI_FOREST_BOSS) && (actor->actorType == ACTOR_PLAYER_CHUNKY) && (actor->state == 0x1E)) {
        *outFlagIndex = 0x15;
    }
}


extern ActorTypeStat gActorTypeStats[];

void actorInitHealth(Actor *actor) {
    actor->health = gActorTypeStats[actor->actorType].health;
}

void actorInitDamage(Actor *actor) {
    actor->damage = gActorTypeStats[actor->actorType].damage;
}

u8 actorGetInvulnBlocksDamage(Actor *actor) {
    return gActorTypeCollisionTables[actor->actorType].invulnBlocksDamage;
}

s32 actorTypeStopsPlayerOnContact(s16 actorType) {
    if ((actorType == 0xBB) || (actorType == 0xEB) || (actorType == 0x123)) {
        return 0;
    }
    return 1;
}
