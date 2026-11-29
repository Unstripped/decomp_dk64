#ifndef SEGMENT_H
#define SEGMENT_H

#include "common.h"

enum OverlayId {
    OVERLAY_NONE = 1,
    OVERLAY_MENU = 2,
    OVERLAY_MULTIPLAYER = 3,
    OVERLAY_MINECART = 4,
    OVERLAY_RACE = 5,
    OVERLAY_CRITTER = 6,
    OVERLAY_BOSS = 7,
    OVERLAY_BONUS = 8,
    OVERLAY_ARCADE = 9,
    OVERLAY_JETPAC = 10
};

// ROM/VRAM/BSS bounds of one code segment: boot main() fills the table, loadOverlay
// and the boot DMA helpers read it.
typedef struct SegmentTableEntry {
    /* 0x00 */ u32 romStart;
    /* 0x04 */ u32 romEnd;
    /* 0x08 */ u32 vramStart;
    /* 0x0C */ u32 vramEnd;
    /* 0x10 */ u32 bssStart;
    /* 0x14 */ u32 bssEnd;
} SegmentTableEntry; // size = 0x18

extern SegmentTableEntry gSegmentTable[18];

#endif
