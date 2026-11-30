#include "common.h"
#include "compiler/ido/memory.h"
#include "actor.h"
#include "proto/boot/3630_string.h"
#include "proto/boot/3D20_sprintf.h"
#include "proto/global/104F0_eeprom.h"
#include "proto/global/10D2D0_health_hud.h"
#include "proto/global/117190_menu_transition.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/36880_model_slot.h"
#include "proto/global/450_main_loop.h"
#include "proto/global/CC800_player_setup.h"
#include "proto/global/F9450_grid_nodes.h"
#include "proto/global/FCCD0_slot_queue.h"


s16 gModelCountTotal; // every access is lh/sh at displacement 0; IDO 8-aligns the 0x800-byte buffer after it
u8 sEepromSlotBuffer[0x800];
u8 sEepromImage[0x800];
u8 gEepromSectorSlot[4];
s32 gEepromType;

// Bits of one save slot: gModelCountTotal + 0x678 rounded up to 64, then the 32-bit CRC (the slot's last word), rounded up to a byte.
#define EEPROM_SLOT_BITS ((((gModelCountTotal + 0x6B7) & ~0x3F) + 0x27) & ~7)
// Bit offset of the global section after the four slots, 64-bit aligned.
#define EEPROM_GLOBAL_BIT_OFFSET (((EEPROM_SLOT_BITS * 4) + 0x3F) & ~0x3F)

const u8 D_80757020[4] = "7.2";
const u8 D_80757024[30] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.- ";

const MenuHighScoreEntry sRambiDefaultHighScores[5] = {
    { 100, "AAA" }, { 90, "AAA" }, { 80, "AAA" }, { 70, "AAA" }, { 60, "AAA" },
};

const MenuHighScoreEntry sEnguardeDefaultHighScores[5] = {
    { 100, "AAA" }, { 90, "AAA" }, { 80, "AAA" }, { 70, "AAA" }, { 60, "AAA" },
};

u32 sCrc32Table[256] = {
    0x00000000, 0x77073096, 0xEE0E612C, 0x990951BA, 0x076DC419, 0x706AF48F, 0xE963A535, 0x9E6495A3,
    0x0EDB8832, 0x79DCB8A4, 0xE0D5E91E, 0x97D2D988, 0x09B64C2B, 0x7EB17CBD, 0xE7B82D07, 0x90BF1D91,
    0x1DB71064, 0x6AB020F2, 0xF3B97148, 0x84BE41DE, 0x1ADAD47D, 0x6DDDE4EB, 0xF4D4B551, 0x83D385C7,
    0x136C9856, 0x646BA8C0, 0xFD62F97A, 0x8A65C9EC, 0x14015C4F, 0x63066CD9, 0xFA0F3D63, 0x8D080DF5,
    0x3B6E20C8, 0x4C69105E, 0xD56041E4, 0xA2677172, 0x3C03E4D1, 0x4B04D447, 0xD20D85FD, 0xA50AB56B,
    0x35B5A8FA, 0x42B2986C, 0xDBBBC9D6, 0xACBCF940, 0x32D86CE3, 0x45DF5C75, 0xDCD60DCF, 0xABD13D59,
    0x26D930AC, 0x51DE003A, 0xC8D75180, 0xBFD06116, 0x21B4F4B5, 0x56B3C423, 0xCFBA9599, 0xB8BDA50F,
    0x2802B89E, 0x5F058808, 0xC60CD9B2, 0xB10BE924, 0x2F6F7C87, 0x58684C11, 0xC1611DAB, 0xB6662D3D,
    0x76DC4190, 0x01DB7106, 0x98D220BC, 0xEFD5102A, 0x71B18589, 0x06B6B51F, 0x9FBFE4A5, 0xE8B8D433,
    0x7807C9A2, 0x0F00F934, 0x9609A88E, 0xE10E9818, 0x7F6A0DBB, 0x086D3D2D, 0x91646C97, 0xE6635C01,
    0x6B6B51F4, 0x1C6C6162, 0x856530D8, 0xF262004E, 0x6C0695ED, 0x1B01A57B, 0x8208F4C1, 0xF50FC457,
    0x65B0D9C6, 0x12B7E950, 0x8BBEB8EA, 0xFCB9887C, 0x62DD1DDF, 0x15DA2D49, 0x8CD37CF3, 0xFBD44C65,
    0x4DB26158, 0x3AB551CE, 0xA3BC0074, 0xD4BB30E2, 0x4ADFA541, 0x3DD895D7, 0xA4D1C46D, 0xD3D6F4FB,
    0x4369E96A, 0x346ED9FC, 0xAD678846, 0xDA60B8D0, 0x44042D73, 0x33031DE5, 0xAA0A4C5F, 0xDD0D7CC9,
    0x5005713C, 0x270241AA, 0xBE0B1010, 0xC90C2086, 0x5768B525, 0x206F85B3, 0xB966D409, 0xCE61E49F,
    0x5EDEF90E, 0x29D9C998, 0xB0D09822, 0xC7D7A8B4, 0x59B33D17, 0x2EB40D81, 0xB7BD5C3B, 0xC0BA6CAD,
    0xEDB88320, 0x9ABFB3B6, 0x03B6E20C, 0x74B1D29A, 0xEAD54739, 0x9DD277AF, 0x04DB2615, 0x73DC1683,
    0xE3630B12, 0x94643B84, 0x0D6D6A3E, 0x7A6A5AA8, 0xE40ECF0B, 0x9309FF9D, 0x0A00AE27, 0x7D079EB1,
    0xF00F9344, 0x8708A3D2, 0x1E01F268, 0x6906C2FE, 0xF762575D, 0x806567CB, 0x196C3671, 0x6E6B06E7,
    0xFED41B76, 0x89D32BE0, 0x10DA7A5A, 0x67DD4ACC, 0xF9B9DF6F, 0x8EBEEFF9, 0x17B7BE43, 0x60B08ED5,
    0xD6D6A3E8, 0xA1D1937E, 0x38D8C2C4, 0x4FDFF252, 0xD1BB67F1, 0xA6BC5767, 0x3FB506DD, 0x48B2364B,
    0xD80D2BDA, 0xAF0A1B4C, 0x36034AF6, 0x41047A60, 0xDF60EFC3, 0xA867DF55, 0x316E8EEF, 0x4669BE79,
    0xCB61B38C, 0xBC66831A, 0x256FD2A0, 0x5268E236, 0xCC0C7795, 0xBB0B4703, 0x220216B9, 0x5505262F,
    0xC5BA3BBE, 0xB2BD0B28, 0x2BB45A92, 0x5CB36A04, 0xC2D7FFA7, 0xB5D0CF31, 0x2CD99E8B, 0x5BDEAE1D,
    0x9B64C2B0, 0xEC63F226, 0x756AA39C, 0x026D930A, 0x9C0906A9, 0xEB0E363F, 0x72076785, 0x05005713,
    0x95BF4A82, 0xE2B87A14, 0x7BB12BAE, 0x0CB61B38, 0x92D28E9B, 0xE5D5BE0D, 0x7CDCEFB7, 0x0BDBDF21,
    0x86D3D2D4, 0xF1D4E242, 0x68DDB3F8, 0x1FDA836E, 0x81BE16CD, 0xF6B9265B, 0x6FB077E1, 0x18B74777,
    0x88085AE6, 0xFF0F6A70, 0x66063BCA, 0x11010B5C, 0x8F659EFF, 0xF862AE69, 0x616BFFD3, 0x166CCF45,
    0xA00AE278, 0xD70DD2EE, 0x4E048354, 0x3903B3C2, 0xA7672661, 0xD06016F7, 0x4969474D, 0x3E6E77DB,
    0xAED16A4A, 0xD9D65ADC, 0x40DF0B66, 0x37D83BF0, 0xA9BCAE53, 0xDEBB9EC5, 0x47B2CF7F, 0x30B5FFE9,
    0xBDBDF21C, 0xCABAC28A, 0x53B39330, 0x24B4A3A6, 0xBAD03605, 0xCDD70693, 0x54DE5729, 0x23D967BF,
    0xB3667A2E, 0xC4614AB8, 0x5D681B02, 0x2A6F2B94, 0xB40BBE37, 0xC30C8EA1, 0x5A05DF1B, 0x2D02EF8D,
};
const u8 *gSaveSignature = D_80757020; // save-signature string "7.2"
s8 gEepromWriteInProgress = 0;
u8 gEepromCurrentSlot = 0;
s8 gEepromLoaded = 0;
void (*sEepromCommandHandlers[4])(void) = { eepromReadAllSectors, eepromSaveRecordsAll, eepromSaveRecordsOffset, eepromValidateSaveSlots };
s8 gEepromInitDone = 0;
s8 gSaveIconTimer = 0;
f32 gEepromWriteProgress = 0.0f;
s32 gEepromDefaultScores[5] = { 7650, 6100, 5950, 5050, 4300 };
u8 *gInitialsCharset = (u8 *)D_80757024;


void eepromInitModelCount(void) {
    s32 i;

    gModelCountTotal = 0;
    for (i = 0; i != 8; i++) {
        gModelCountTotal += modelTypeCountGet(i);
    }
}

extern s8 gWaitPointId;
extern OSMesgQueue gSleepTimerQueue;

void sleepMilliseconds(f32 ms) {
    OSTimer timer;
    u64 pad;
    OSMesg timerMsg;
    OSMesg received;
    u64 duration;

    duration = (u64)(ms * 1000.0f);
    duration = (duration * 3000) / 64;
    osSetTimer(&timer, duration, 0, &gSleepTimerQueue, timerMsg);
    gWaitPointId = 1;
    osRecvMesg(&gSleepTimerQueue, &received, 1);
    gWaitPointId = 0;
}

extern s8 gMainThreadHalted;
extern OSMesgQueue gEepromCmdQueue;

void eepromDispatchCommand(s32 cmd) {
    if (osGetThreadId(NULL) == 9) {
        sEepromCommandHandlers[cmd]();
        return;
    }
    if (gMainThreadHalted == 0) {
        osSendMesg(&gEepromCmdQueue, (void *)cmd, 0);
    }
}





u32 eepromCalculateCrc32(u8 *data, u16 length) {
    u32 crc = 0xFFFFFFFF;

    while (length--) {
        crc = sCrc32Table[(*data++ ^ crc) & 0xFF] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFF;
}


u8 eepromGetSectorForSlot(s32 slot) {
    u8 i;

    for (i = 0; i < 4; i++) {
        if (slot == gEepromSectorSlot[i]) {
            return i;
        }
    }
    return 0;
}



void eepromCopySlot(void) {
    u8 original;
    u8 replacement;
    u8 *src;
    u8 *dst;

    original = eepromGetSectorForSlot(gEepromCurrentSlot);
    replacement = eepromGetSectorForSlot(3);
    if (((menuIsTransitionType6() != 0) || (menuIsTransitionType7Or9() != 0)) && (original != replacement)) {
        src = &sEepromSlotBuffer[(EEPROM_SLOT_BITS / 8) * original];
        dst = &sEepromSlotBuffer[(EEPROM_SLOT_BITS / 8) * replacement];
        memcpy(dst, src, EEPROM_SLOT_BITS / 8);
        gEepromSectorSlot[replacement] ^= gEepromSectorSlot[original];
        gEepromSectorSlot[original] ^= gEepromSectorSlot[replacement];
        gEepromSectorSlot[replacement] ^= gEepromSectorSlot[original];
    }
}

void eepromWriteBitfield(value, bitOffset, bitCount)
u32 value;
unsigned short bitOffset;
unsigned char bitCount;
{
    u32 mask;
    u32 val;
    u8 bit;
    u32 *ptr;

    mask = -1;
    val = 0;
    bit = bitOffset & 0x1F;
    ptr = (u32 *)sEepromSlotBuffer + (bitOffset >> 5);
    if (bitCount) {
        do {
            mask ^= 1 << bit;
            val |= (value & 1) << bit;
            value >>= 1;
            bit++;
            bitCount--;
            if ((bit >= 0x20) || !bitCount) {
                *ptr = (*ptr & mask) | val;
                ptr++;
                bit = 0;
                val = 0;
                mask = -1;
            }
        } while (bitCount);
    }
}

s32 eepromReadBitfield(bitOffset, bitCount)
unsigned short bitOffset;
unsigned char bitCount;
{
    u32 *ptr;
    u32 data;
    u32 result;
    u8 start;
    u8 bit;
    u8 shift;
    u8 orig;

    result = 0;
    start = bitOffset & 0x1F;
    shift = 0;
    bit = bitOffset & 0x1F;
    data = 0;
    orig = bitCount;
    ptr = (u32 *)sEepromSlotBuffer + (bitOffset >> 5);
    if (bitCount) {
        do {
            data |= 1 << bit;
            bit++;
            bitCount--;
            if ((bit >= 0x20) || !bitCount) {
                result |= ((*ptr & data) >> start) << shift;
                bit = 0;
                ptr++;
                data = 0;
                start = 0;
                shift = -(bitCount - orig);
            }
        } while (bitCount);
    }
    return result;
}

void eepromGetKongFieldOffset(s32 field, u8 index, u8 subIndex, u16 *offset, u8 *width) {
    *offset = gModelCountTotal + *offset + (index * 0xA1) + 0x320;
    *width = 0;
    switch (field) {
    case 11:
        if (*width == 0) *width = 1;
        *offset += 3;
    case 10:
        if (*width == 0) *width = 3;
        *offset += 8;
    case EEPROM_FIELD_COINS:
        if (*width == 0) *width = 8;
        *offset += 4;
    case EEPROM_FIELD_INSTRUMENT_FLAGS:
        if (*width == 0) *width = 4;
        *offset += 2;
    case EEPROM_FIELD_AMMO_BELT_LEVEL:
        if (*width == 0) *width = 2;
        *offset += 3;
    case EEPROM_FIELD_WEAPON_FLAGS:
        if (*width == 0) *width = 3;
        *offset += 2;
    case EEPROM_FIELD_SLAM_LEVEL:
        if (*width == 0) *width = 2;
        *offset += 2;
    case EEPROM_FIELD_MOVE_LEVEL:
        if (*width == 0) *width = 2;
        *offset += 0x18;
    case EEPROM_FIELD_GOLDEN_BANANAS:
        if (*width == 0) {
            *width = 3;
            *offset += subIndex * 3;
        }
        *offset += 0x38;
    case EEPROM_FIELD_BANANAS_DELIVERED:
        if (*width == 0) {
            *width = 7;
            *offset += subIndex * 7;
        }
        *offset += 0x38;
    case EEPROM_FIELD_COLORED_BANANAS:
        if (*width == 0) {
            *width = 7;
            *offset += subIndex * 7;
        }
    }
}

void eepromGetSaveDataSectionOffset(s32 field, u8 index, u16 *offset, u8 *width) {
    *offset = gModelCountTotal + *offset + 0x645;
    *width = 0;
    switch (field) {
    case EEPROM_FIELD_FILE_INDEX:
        if (*width == 0) {
            *width = 2;
        }
        *offset += 0x18;
    case EEPROM_FIELD_SAVE_COUNT:
        if (*width == 0) {
            *width = 0x18;
        }
        *offset += 0x16;
    case EEPROM_FIELD_PLAY_TIME:
        if (*width == 0) {
            *width = 0x16;
        }
        *offset += 1;
    case EEPROM_FIELD_FILE_USED:
        if (*width == 0) {
            *width = 1;
        }
        *offset += 2;
    case EEPROM_FIELD_MELONS:
        if (*width == 0) {
            *width = 2;
        }
    }
}

void eepromGetGlobalFieldOffset(s32 field, u8 index, u16 *offset, u8 *width) {
    *offset = (((((((gModelCountTotal + 0x6B7) & 0xFFC0) + 0x27) & 0xFFF8) * 4) + 0x3F) & 0xFFC0) + 0x40;
    *width = 0;
    switch (field) {
    case EEPROM_FIELD_CAM_AUTO_ROTATE: if (*width == 0) *width = 1; *offset += 3;
    case EEPROM_FIELD_LANGUAGE: if (*width == 0) *width = 3; *offset += 2;
    case EEPROM_FIELD_AUDIO_OUTPUT_MODE: if (*width == 0) *width = 2; *offset += 0x2D;
    case EEPROM_FIELD_ENGUARDE_HIGH_SCORE: if (*width == 0) { *width = 9; *offset += index * 9; } *offset += 0x19;
    case EEPROM_FIELD_ENGUARDE_INITIAL_2: if (*width == 0) { *width = 5; *offset += index * 5; } *offset += 0x19;
    case EEPROM_FIELD_ENGUARDE_INITIAL_1: if (*width == 0) { *width = 5; *offset += index * 5; } *offset += 0x19;
    case EEPROM_FIELD_ENGUARDE_INITIAL_0: if (*width == 0) { *width = 5; *offset += index * 5; } *offset += 0x2D;
    case EEPROM_FIELD_RAMBI_HIGH_SCORE: if (*width == 0) { *width = 9; *offset += index * 9; } *offset += 0x19;
    case EEPROM_FIELD_RAMBI_INITIAL_2: if (*width == 0) { *width = 5; *offset += index * 5; } *offset += 0x19;
    case EEPROM_FIELD_RAMBI_INITIAL_1: if (*width == 0) { *width = 5; *offset += index * 5; } *offset += 0x19;
    case EEPROM_FIELD_RAMBI_INITIAL_0: if (*width == 0) { *width = 5; *offset += index * 5; } *offset += 0x4B;
    case EEPROM_FIELD_ARCADE_HIGH_SCORE: if (*width == 0) { *width = 0xF; *offset += index * 0xF; } *offset += 0x19;
    case EEPROM_FIELD_ARCADE_INITIAL_2: if (*width == 0) { *width = 5; *offset += index * 5; } *offset += 0x19;
    case EEPROM_FIELD_ARCADE_INITIAL_1: if (*width == 0) { *width = 5; *offset += index * 5; } *offset += 0x19;
    case EEPROM_FIELD_ARCADE_INITIAL_0: if (*width == 0) { *width = 5; *offset += index * 5; } *offset += 0x11;
    case EEPROM_FIELD_JETPAC_HIGH_SCORE: if (*width == 0) *width = 0x12;
    }
}

void eepromCalculateTotalModelCount(s32 field, s32 index, u8 count, u16 *offset, u8 *width) {
    s32 i;

    *offset += 0x320;
    for (i = 0; i < count; i++) {
        *offset += modelTypeCountGet(i);
    }
    *width = 1;
}

void eepromGetSectorOffset(u16 *offset, u8 *width, s32 field, u8 index, u8 subIndex, u8 sector) {
    u16 base;
    base = sector;
    base *= EEPROM_SLOT_BITS;
    *offset = base;
    if (field >= 0x11) {
        eepromGetGlobalFieldOffset(field, subIndex, offset, width);
        return;
    }
    if (field >= 0xC) {
        eepromGetSaveDataSectionOffset(field, subIndex, offset, width);
        return;
    }
    if (field > 0) {
        eepromGetKongFieldOffset(field, index, subIndex, offset, width);
        return;
    }
    eepromCalculateTotalModelCount(field, index, subIndex, offset, width);
}


s32 eepromScaleFieldValue(s32 field, u32 value, s32 encode) {
    f32 scale;

    switch (field) {
    case EEPROM_FIELD_JETPAC_HIGH_SCORE:
        scale = 5.0f;
        if (encode != 0) {
            scale = 1.0f / scale;
        }
        value = value * scale;
        break;
    case EEPROM_FIELD_ARCADE_HIGH_SCORE:
        scale = 50.0f;
        if (encode != 0) {
            scale = 1.0f / scale;
        }
        value = value * scale;
        break;
    case EEPROM_FIELD_ARCADE_INITIAL_0:
    case EEPROM_FIELD_ARCADE_INITIAL_1:
    case EEPROM_FIELD_ARCADE_INITIAL_2:
    case EEPROM_FIELD_RAMBI_INITIAL_0:
    case EEPROM_FIELD_RAMBI_INITIAL_1:
    case EEPROM_FIELD_RAMBI_INITIAL_2:
    case EEPROM_FIELD_ENGUARDE_INITIAL_0:
    case EEPROM_FIELD_ENGUARDE_INITIAL_1:
    case EEPROM_FIELD_ENGUARDE_INITIAL_2:
        if (encode != 0) {
            value = _strchr(gInitialsCharset, value) - gInitialsCharset;
        } else {
            value = gInitialsCharset[value];
        }
        break;
    }
    return value;
}


void eepromSetField(s32 field, u8 index, u8 subIndex, u8 slot, s32 value) {
    u16 offset;
    u8 width;

    eepromGetSectorOffset(&offset, &width, field, index, subIndex, eepromGetSectorForSlot(slot));
    eepromWriteBitfield(eepromScaleFieldValue(field, value, 1), offset, width);
}


s32 eepromGetField(s32 field, u8 index, u8 subIndex, u8 slot) {
    s32 value;
    u16 offset;
    u8 width;

    value = eepromGetSectorForSlot(slot);
    eepromGetSectorOffset(&offset, &width, field, index, subIndex, value);
    value = eepromReadBitfield(offset, width);
    return eepromScaleFieldValue(field, value, 0);
}


s32 eepromGetNextSaveCount(u8 slot) {
    return eepromGetField(EEPROM_FIELD_SAVE_COUNT, 0, 0, slot) + 1;
}


void eepromClearSlotData(slot, save)
unsigned char slot;
int save;
{
    u8 *dst = sEepromSlotBuffer;
    u32 slotId;
    s32 size;
    s32 sector;

    slotId = slot;
    sector = eepromGetSectorForSlot(slotId);
    size = EEPROM_SLOT_BITS / 8;
    dst += sector * size;
    gEepromCurrentSlot = slotId;
    bzero(dst, size);
    eepromSetField(EEPROM_FIELD_MELONS, 0, 0, slot, 1);
    eepromSetField(EEPROM_FIELD_FILE_INDEX, 0, 0, slot, slotId);
    if (save != 0) {
        eepromDispatchCommand(1);
    }
}

void eepromSetCurrentSlot(u8 slotId, s32 save) {
    u32 slot = slotId;

    gEepromCurrentSlot = slot;
    eepromClearSlotData(slot, 0);
    if (eepromGetField(EEPROM_FIELD_FILE_INDEX, 0, 0, 3) == slotId) {
        eepromClearSlotData(3, 0);
    }
    if (save != 0) {
        eepromDispatchCommand(1);
    }
}

extern MenuHighScoreEntry gRambiHighScores[];
extern MenuHighScoreEntry gEnguardeHighScores[];

void eepromInitConfigs(u8 mask) {
    s32 i;

    if (mask & 1) {
        eepromSetField(EEPROM_FIELD_JETPAC_HIGH_SCORE, 0, 0, 0, 0);
    }
    if (mask & 2) {
        for (i = 0; i != 5; i++) {
            eepromSetField(EEPROM_FIELD_ARCADE_HIGH_SCORE, 0, i, 0, gEepromDefaultScores[i]);
            eepromSetField(EEPROM_FIELD_ARCADE_INITIAL_0, 0, i, 0, ' ');
            eepromSetField(EEPROM_FIELD_ARCADE_INITIAL_1, 0, i, 0, ' ');
            eepromSetField(EEPROM_FIELD_ARCADE_INITIAL_2, 0, i, 0, ' ');
        }
    }
    if (mask & 4) {
        for (i = 0; i != 5; i++) {
            eepromSetField(EEPROM_FIELD_RAMBI_HIGH_SCORE, 0, i, 0, sRambiDefaultHighScores[i].score);
            eepromSetField(EEPROM_FIELD_RAMBI_INITIAL_0, 0, i, 0, sRambiDefaultHighScores[i].initials[0]);
            eepromSetField(EEPROM_FIELD_RAMBI_INITIAL_1, 0, i, 0, sRambiDefaultHighScores[i].initials[1]);
            eepromSetField(EEPROM_FIELD_RAMBI_INITIAL_2, 0, i, 0, sRambiDefaultHighScores[i].initials[2]);
            gRambiHighScores[i] = sRambiDefaultHighScores[i];
        }
    }
    if (mask & 8) {
        for (i = 0; i != 5; i++) {
            eepromSetField(EEPROM_FIELD_ENGUARDE_HIGH_SCORE, 0, i, 0, sEnguardeDefaultHighScores[i].score);
            eepromSetField(EEPROM_FIELD_ENGUARDE_INITIAL_0, 0, i, 0, sEnguardeDefaultHighScores[i].initials[0]);
            eepromSetField(EEPROM_FIELD_ENGUARDE_INITIAL_1, 0, i, 0, sEnguardeDefaultHighScores[i].initials[1]);
            eepromSetField(EEPROM_FIELD_ENGUARDE_INITIAL_2, 0, i, 0, sEnguardeDefaultHighScores[i].initials[2]);
            gEnguardeHighScores[i] = sEnguardeDefaultHighScores[i];
        }
    }
    if (mask & 0x10) {
        eepromSetField(EEPROM_FIELD_AUDIO_OUTPUT_MODE, 0, 0, 0, 0);
    }
    if (mask & 0x20) {
        eepromSetField(EEPROM_FIELD_LANGUAGE, 0, 0, 0, 0);
    }
}


void eepromResetGlobalData(void) {
    flagsClearAllBank1();
    eepromInitConfigs(0xFF);
}


void eepromRequestValidateSlots(void) {
    eepromDispatchCommand(3);
}

extern u8 sLanguageIndex;
extern u8 gCamAutoRotate;


void eepromValidateSaveSlots(void) {
    u32 globalOk;
    u8 found;
    u16 off;
    s32 i;
    u32 crc;
    u16 len;
    u32 hit;
    u8 valid[4];
    u8 sectorOrder[4];
    s32 j;
    u16 idx;
    u32 ok;
    u32 stored;
    u8 *data;
    u8 failed;
    u8 version;

    failed = 0;
    memcpy(sEepromSlotBuffer, sEepromImage, 0x800);
    for (i = 0; i < 4; i++) {
        gEepromSectorSlot[i] = i;
        sectorOrder[i] = 0xFF;
    }
    for (i = 0; i < 4; i++) {
        ok = 1;
        off = (EEPROM_SLOT_BITS / 8) * i;
        data = off + sEepromImage;
        idx = (((i + 1) * (EEPROM_SLOT_BITS / 8)) / 4) - 1;
        stored = ((u32 *)sEepromImage)[idx];
        len = (EEPROM_SLOT_BITS / 8) - 4;
        crc = eepromCalculateCrc32(data, len);
        if (stored != crc) {
            ok = 0;
            eepromClearSlotData((u8)i & 0xFF, 0);  // ORIG: andi s3,s4,0xff at 0x14ec ((u8)i) then andi a0,s3,0xff at 0x14f4 (& 0xFF) for this unprototyped K&R call
            eepromSetField(EEPROM_FIELD_FILE_INDEX, 0, 0, i, 0xFF);
        }
        failed |= (ok == 0);
        valid[i] = ok;
    }
    for (i = 0; i < 4; i++) {
        if (valid[i] != 0) {
            if (eepromGetField(EEPROM_FIELD_FILE_USED, 0, 0, i) != 0) {
                found = version = eepromGetField(EEPROM_FIELD_FILE_INDEX, 0, 0, i);
                for (j = 0; j < 4 && found == version; j++) {
                    if (j != i && valid[j] != 0) {
                        if (eepromGetField(EEPROM_FIELD_FILE_USED, 0, 0, j) != 0 && eepromGetField(EEPROM_FIELD_FILE_INDEX, 0, 0, j) == version) {
                            if ((u32)eepromGetField(EEPROM_FIELD_SAVE_COUNT, 0, 0, i) > (u32)eepromGetField(EEPROM_FIELD_SAVE_COUNT, 0, 0, j)) {
                                continue;
                            }
                            found = 0xFF;
                            eepromClearSlotData((u8)i & 0xFF, 0);  // ORIG: andi a0,s3,0xff at 0x1630 re-masks the (u8)i value (andi s3,s4,0xff at 0x156c) for this unprototyped K&R call
                            eepromSetField(EEPROM_FIELD_FILE_INDEX, 0, 0, i, 0xFF);
                            failed |= 1;
                        }
                    }
                }
                sectorOrder[i] = found;
            }
        }
    }
    for (i = 0; i < 4; i++) {
        hit = 0;
        for (j = 0; j < 4 && hit == 0; j++) {
            if (sectorOrder[j] == i) {
                hit = 1;
            }
        }
        if (hit == 0) {
            for (j = 0; j < 4 && hit == 0; j++) {
                if (sectorOrder[j] == 0xFF) {
                    sectorOrder[j] = i;
                    hit = 1;
                    eepromSetField(EEPROM_FIELD_FILE_INDEX, 0, 0, j, i);
                }
            }
        }
    }
    for (i = 0; i < 4; i++) {
        gEepromSectorSlot[i] = sectorOrder[i];
    }
    globalOk = 1;
    off = EEPROM_GLOBAL_BIT_OFFSET / 8;
    idx = ((EEPROM_GLOBAL_BIT_OFFSET / 8) + 0x40) / 4 - 1;
    stored = ((u32 *)sEepromImage)[idx];
    crc = eepromCalculateCrc32(sEepromImage + off, 0x3C);
    if (stored != crc) {
        globalOk = 0;
        eepromResetGlobalData();
    }
    failed |= (globalOk == 0);
    sLanguageIndex = eepromGetField(EEPROM_FIELD_LANGUAGE, 0, 0, 0);
    gCamAutoRotate = eepromGetField(EEPROM_FIELD_CAM_AUTO_ROTATE, 0, 0, 0);
    if (sLanguageIndex > 0) {
        sLanguageIndex = 0;
        eepromSetField(EEPROM_FIELD_LANGUAGE, 0, 0, 0, sLanguageIndex);
    }
    if (failed != 0) {
        eepromDispatchCommand(1);
    }
}


void eepromResetAllSlots(void) {
    s32 pad;
    s32 slot;
    u8 *p;
    s32 i;

    p = gEepromSectorSlot;
    slot = gEepromCurrentSlot;
    for (i = 0; i < 4; i++) {
        *p++ = i;
    }
    bzero(sEepromSlotBuffer, 0x800);
    eepromResetGlobalData();
    for (i = 0; i != 4; i++) {
        eepromClearSlotData((u8)i, i == 3);
    }
    gEepromCurrentSlot = slot;
}

extern OSMesgQueue gSiMesgQueue;

void eepromReadAllSectors(void) {
    s32 failed;
    u8 *dst;
    s32 sector;

    failed = 0;
    dst = sEepromImage;
    if (gEepromType != 2) {
        eepromResetAllSlots();
        gEepromLoaded = 1;
        return;
    }
    gEepromWriteInProgress = 1;
    for (sector = 0; (sector < 0x100) && (failed == 0); sector++, dst += 8) {
        failed |= osEepromRead(&gSiMesgQueue, sector, dst);
        sleepMilliseconds(15.0f);
        if (gMainThreadHalted != 0) {
            gEepromWriteInProgress = 0;
            return;
        }
    }
    gEepromWriteInProgress = 0;
    gEepromLoaded = 1;
    if (failed == 0) {
        failed = _strcasecmp(sEepromImage + (((EEPROM_GLOBAL_BIT_OFFSET + 0x207) & ~7) / 8), gSaveSignature);
    }
    if (failed != 0) {
        eepromResetAllSlots();
    }
    eepromRequestValidateSlots();
}


void eepromSaveRecords(s32 recordsOnly) {
    s32 j;
    u16 sector;
    s32 offset;
    u16 len;
    u16 idx;
    u16 a;
    u16 b;
    u8 i;
    u8 workingData[0x800];
    u8 savedData[0x800];
    volatile u8 *contReadPending; // controller-read-pending flag; this runs on eepromThreadMain while the main thread (controllerUpdate) clears it
    s32 pad;
    contReadPending = &gContReadPending;
    if (gEepromType == 2) {
        _sprintf((((EEPROM_GLOBAL_BIT_OFFSET + 0x207) & ~7) / 8) + sEepromSlotBuffer, gSaveSignature);
        memcpy(workingData, sEepromSlotBuffer, 0x800);
        memcpy(savedData, sEepromImage, 0x800);
        if (recordsOnly == 0) {
            eepromCopySlot();
            for (i = 0; i < 4; i++) {
                a = i * (EEPROM_SLOT_BITS / 8);
                b = (((i + 1) * (EEPROM_SLOT_BITS / 8)) / 4) - 1;
                len = (EEPROM_SLOT_BITS / 8) - 4;
                ((u32 *)workingData)[b] = eepromCalculateCrc32(a + workingData, len);
            }
            sector = 0;
            offset = gModelCountTotal;
            offset += 0x6B7;
            offset = (offset & ~0x3FU) + 0x27;
            offset = ((offset & ~7U) * 4) + 0x3F;
            offset &= ~0x3FU;
            offset /= 8;
        } else {
            offset = EEPROM_GLOBAL_BIT_OFFSET;
            offset /= 8;
            sector = offset / 8;
        }
        a = offset;
        b = ((offset + 0x40) / 4) - 1;
        offset = sector << 3;
        ((u32 *)workingData)[b] = eepromCalculateCrc32(a + workingData, 0x3C);
        bzero(strlen(gSaveSignature) - (0x800 - (EEPROM_GLOBAL_BIT_OFFSET / 8)) + workingData + 0x840, (0x800 - (EEPROM_GLOBAL_BIT_OFFSET / 8)) - strlen(gSaveSignature) - 0x40);
        osWritebackDCacheAll();
        memcpy(&((u64 *)sEepromImage)[sector], &((u64 *)workingData)[sector], 0x800 - offset);
        while (*contReadPending != 0) {
            sleepMilliseconds(1.0f);
        }
        if (gModelCountTotal & ~0x3FU) {}  // FAKE: one dead read of gModelCountTotal through the unsigned 64-byte mask past memcpy: a use of &gModelCountTotal after memcpy so -8 wins the exact adjsave tie (s4 = -8, s7 = &gModelCountTotal at 0x1b28/0x1b38, s7 reused for &gEepromWriteInProgress at 0x1e0c, Q0900) and an unsigned -64 use after the calls that keeps the arm-0 masks uncoloured (li at,-64 at 0x1c64/0x1c88, Q0555)
        if (gMainThreadHalted != 0) {
            gEepromWriteInProgress = 0;
        } else {
            gEepromWriteInProgress = 1;
            for (idx = sector; idx < 0x100; idx += 2) {
                gSaveIconTimer = 0x1E;
                gEepromWriteProgress = (f32)(u32)idx * 0.00390625f;
                if (((u64 *)savedData)[idx] != ((u64 *)workingData)[idx] ||
                    ((u64 *)savedData)[idx + 1] != ((u64 *)workingData)[idx + 1]) {
                    for (j = 0; j < 2; j++) {
                        if (gMainThreadHalted != 0) {
                            gEepromWriteInProgress = 0;
                            return;
                        }
                        osEepromWrite(&gSiMesgQueue, idx + j, workingData + idx * 8 + j * 8);
                        sleepMilliseconds(15.0f);
                    }
                }
            }
            gEepromWriteInProgress = 0;
        }
    }
}


void eepromSaveRecordsAll(void) {
    eepromSaveRecords(0);
}

void eepromSaveRecordsOffset(void) {
    eepromSaveRecords(1);
}

extern u8 D_807FC952; // gPlayerInventoryTable[0].kong[0].weaponFlags; that spelling CSEs into the table base (lbu 2(s0)), the target loads this label

void eepromRefillHalfConsumables(void) {
    s32 i;

    if (anyKongUsesAbilityEnergy() != 0) {
        gPlayerInventoryTable[0].abilityEnergy = slotQueueGetMaxValue(SLOT_ABILITY_ENERGY, 0) * 0.5;
    }
    if (flagGet(0x184, 0) != 0) {
        gPlayerInventoryTable[0].throwAmmo = slotQueueGetMaxValue(SLOT_THROW_AMMO, 0) * 0.5;
    }
    if (flagGet(0x179, 0) != 0) {
        gPlayerInventoryTable[0].cameraFilm = slotQueueGetMaxValue(SLOT_CAMERA_FILM, 0) * 0.5;
    }
    if (D_807FC952 != 0) {
        gPlayerInventoryTable[0].ammo = slotQueueGetMaxValue(SLOT_AMMO, 0) * 0.5;
    }
    for (i = 0; i < 5; i++) {
        gPlayerCharacterId[0] = i;
        if (gPlayerInventoryTable[0].kong[i].instrumentFlags != 0) {
            gPlayerInventoryTable[0].kong[i].instrumentEnergy = slotQueueGetMaxValue(SLOT_INSTRUMENT_ENERGY, 0) * 0.5;
        }
    }
    gPlayerCharacterId[0] = CHARACTER_DONKEY;
}

extern u8 gActivePlayerCount;
extern s32 gPlayTimeBaseSeconds;
extern u16 gLevelCollectibleCounts[];
extern u8 gPlayerCount;

void eepromLoadPlayerData(u8 slot, s32 fromCopy) {
    s32 pad;
    s32 i;
    KongInventory *entry;
    s32 j;
    s32 k;

    entry = gPlayerInventoryTable[0].kong;
    gActivePlayerCount = 1;
    playerResetSpawnGlobals();
    memcpy(sEepromSlotBuffer, sEepromImage, 0x800);
    gEepromCurrentSlot = slot;
    gPlayerCharacterId[0] = CHARACTER_DONKEY;
    if (eepromGetField(EEPROM_FIELD_FILE_USED, 0, 0, slot) == 0) {
        eepromClearSlotData(slot & 0xFF, 0);  // ORIG: the target re-masks the u8 slot for this unprototyped (K&R) call, andi a0,s5,0xff at 0x24e0
    }
    if (fromCopy != 0) {
        eepromCopySlot();
    }
    gPlayerCount = 0;
    gPlayerInventoryTable[0].melons = eepromGetField(EEPROM_FIELD_MELONS, 0, 0, slot);
    healthRefill(0);
    collectibleCountsClear();
    gPlayTimeBaseSeconds = eepromGetField(EEPROM_FIELD_PLAY_TIME, 0, 0, slot);
    for (i = 0; i != 5; i++, entry++) {
        for (j = 0; j != 5; j++) {
            entry->upgrades[j] = eepromGetField(j + 4, i, 0, slot);
        }
        entry->coins = eepromGetField(EEPROM_FIELD_COINS, i, 0, slot);
        entry->unk5 = eepromGetField(0xA, i, 0, slot);
        if (eepromGetField(0xB, i, 0, slot) != 0) {
            entry->unk5 |= 0x80;
        }
        for (k = 0; k != 8; k++) {
            entry->coloredBananas[k] = eepromGetField(EEPROM_FIELD_COLORED_BANANAS, i, k, slot);
            gLevelCollectibleCounts[k] += entry->bananasDelivered[k] = eepromGetField(EEPROM_FIELD_BANANAS_DELIVERED, i, k, slot);
            entry->goldenBananas[k] = eepromGetField(EEPROM_FIELD_GOLDEN_BANANAS, i, k, slot);
        }
    }
    if (fromCopy != 0) {
        eepromRefillHalfConsumables();
    }
    gPlayerCharacterId[0] = CHARACTER_DONKEY;
}

void eepromRequestSaveRecords(void) {
    eepromDispatchCommand(2);
}


void eepromSavePlayerData(void) {
    KongInventory *entry;
    u32 total;
    u32 saveCount;
    s32 i;
    s32 j;
    s32 k;

    if (gPlayerCount == 1) {
        if (menuIsTransitionType7Or9() != 0 || menuIsTransitionType6() != 0) {
            entry = gPlayerInventoryTable[0].kong;
            total = playTimeGetSeconds();
            saveCount = eepromGetNextSaveCount(gEepromCurrentSlot);
            if (total >= 0x400000U) {
                total = -1;
            }
            eepromSetField(EEPROM_FIELD_FILE_USED, 0, 0, gEepromCurrentSlot, 1);
            eepromSetField(EEPROM_FIELD_PLAY_TIME, 0, 0, gEepromCurrentSlot, total);
            eepromSetField(EEPROM_FIELD_MELONS, 0, 0, gEepromCurrentSlot, gPlayerInventoryTable[0].melons);
            eepromSetField(EEPROM_FIELD_FILE_INDEX, 0, 0, gEepromCurrentSlot, gEepromCurrentSlot);
            eepromSetField(EEPROM_FIELD_SAVE_COUNT, 0, 0, gEepromCurrentSlot, saveCount);
            for (i = 0; i < 5; i++, entry++) {
                for (j = 0; j < 5; j++) {
                    eepromSetField(j + 4, i, 0, gEepromCurrentSlot, entry->upgrades[j]);
                }
                eepromSetField(EEPROM_FIELD_COINS, i, 0, gEepromCurrentSlot, entry->coins);
                eepromSetField(0xA, i, 0, gEepromCurrentSlot, entry->unk5 & 0x7F);
                eepromSetField(0xB, i, 0, gEepromCurrentSlot, (entry->unk5 >> 7) & 1);
                for (k = 0; k < 8; k++) {
                    eepromSetField(EEPROM_FIELD_COLORED_BANANAS, i, k, gEepromCurrentSlot, entry->coloredBananas[k]);
                    eepromSetField(EEPROM_FIELD_BANANAS_DELIVERED, i, k, gEepromCurrentSlot, entry->bananasDelivered[k]);
                    eepromSetField(EEPROM_FIELD_GOLDEN_BANANAS, i, k, gEepromCurrentSlot, entry->goldenBananas[k]);
                }
            }
            eepromDispatchCommand(1);
        }
    }
}

void eepromThreadMain(void *arg) {
    OSMesg msg;

    while (TRUE) {
        osRecvMesg(&gEepromCmdQueue, &msg, 1);
        sEepromCommandHandlers[(s32)msg]();
    }
}

extern OSMesg gSleepTimerMesgs[];
extern OSThread gEepromThread;
extern OSMesg gEepromCmdMesgs[];

void eepromInit(void) {
    eepromInitModelCount();
    gEepromType = osEepromProbe(&gSiMesgQueue);
    osCreateMesgQueue(&gSleepTimerQueue, gSleepTimerMesgs, 8);
    osCreateMesgQueue(&gEepromCmdQueue, gEepromCmdMesgs, 8);
    osCreateThread(&gEepromThread, 9, eepromThreadMain, NULL, gEepromCmdMesgs, 0xC);
    osStartThread(&gEepromThread);
    gEepromInitDone = 1;
    eepromDispatchCommand(0);
}

extern u8 sEepromScratchSlotBuffer[];

u8 *eepromGetSectionBuffer(u8 section) {
    u8 *result;

    result = NULL;
    switch (section) {
    case FLAG_BANK_FILE:
        if ((menuIsTransitionType3Or4() != 0) || (gPlayerCount >= 2)) {
            flagsClearAllBank2();
            bzero(sEepromScratchSlotBuffer, EEPROM_SLOT_BITS / 8);
            result = sEepromScratchSlotBuffer;
        } else {
            result = sEepromSlotBuffer + ((EEPROM_SLOT_BITS / 8) * eepromGetSectorForSlot(gEepromCurrentSlot));
        }
        break;
    case FLAG_BANK_GLOBAL:
        result = sEepromSlotBuffer + (EEPROM_GLOBAL_BIT_OFFSET / 8);
        break;
    }
    return result;
}

u8 eepromReadChecksumBit(u16 bit, u8 index) {
    u8 result;
    u16 offset;
    u8 width;

    result = 0;
    if (menuIsTransitionType6() != 0) {
        eepromGetSectorOffset(&offset, &width, 0, 0, index, eepromGetSectorForSlot(gEepromCurrentSlot));
        result = eepromReadBitfield((offset + bit) & 0xFFFF, 1);
    }
    return result;
}


void eepromWriteChecksumBit(u16 bit, u8 value, u8 index) {
    u16 offset;
    u8 width;

    if (menuIsTransitionType6() != 0) {
        eepromGetSectorOffset(&offset, &width, 0, 0, index, eepromGetSectorForSlot(gEepromCurrentSlot));
        eepromWriteBitfield(value, (offset + bit) & 0xFFFF, 1);
    }
}
