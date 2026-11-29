#include "common.h"
#include "actor.h"
#include "text.h"
#include "proto/boot/3630_string.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/1025E0_gfx_resource.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/450_main_loop.h"
#include "proto/global/CEAE0_player_update.h"

extern Actor *gCurrentActor;
extern Actor *gSpawnedActor;
extern Actor *gActivePlayerActor;
extern Actor *gPrimaryPlayerActor;
extern u8 gPlayerCount;
extern u8 gCurrentPlayerIndex;
extern s32 gCurrentMap;
extern u8 gCurrentWorldId;
extern u8 gScreenRenderFlags;
extern s16 gScreenWidth;
extern s16 gScreenHeight;
extern u8 gGfxBufferIndex;

// This TU's .data (0x80754AD0-0x80754AF0), in address order.
TextObject *gGfxResourceList = NULL;
s16 gGfxResourceNextId = 0;
f32 D_80754AD8[2] = { 1.5707964f, -1.5707964f }; // unreferenced
s32 D_80754AE0[4] = { 0 }; // unreferenced zeros before 103AB0's 16-aligned data

void textDrawStringCentered(Gfx *glist, s16 font, u8 *str, s16 y, u8 flags) {
    s16 width;
    s16 height;

    width = (gScreenWidth - textGetStringWidth(font, str)) * 2;
    height = y * 4;
    textDrawStringVtx(glist, font, width, height, str, flags);
}

void textDrawStringLeftAligned(Gfx *glist, s16 font, u8 *str, s16 y) {
    textDrawStringVtx(glist, font, 0x60, (s16)(y * 4), str, 1);
}

void gfxResourceListReset(void) {
    gGfxResourceList = NULL;
    gGfxResourceNextId = 0;
}

TextObject *gfxResourceFindById(s16 resourceId) {
    TextObject *node;

    node = gGfxResourceList;
    while ((node != NULL) && (resourceId != node->id)) {
        node = node->next;
    }
    return node;
}

TextObjectElem *gfxResourceCopyEntry(TextObjectElem *dst, s16 resourceId, s16 entryIndex) {
    *dst = gfxResourceFindById(resourceId)->elems[entryIndex];
    return dst;
}

f32 gfxResourceGetTimer(s16 resourceId) {
    return gfxResourceFindById(resourceId)->timer;
}

void gfxResourceSetTimer(s16 resourceId, f32 timer) {
    gfxResourceFindById(resourceId)->timer = timer;
}


void gfxResourceFree(s16 resourceId) {
    TextObject *cur;
    TextObject *prev;

    cur = gGfxResourceList;
    prev = NULL;
    while ((cur != NULL) && (resourceId != cur->id)) {
        prev = cur;
        cur = cur->next;
    }
    if (prev != NULL) {
        prev->next = cur->next;
    } else {
        gGfxResourceList = cur->next;
    }
    heapFree(cur->text);
    heapFree(cur->elems);
    heapFree(cur);
}

extern u8 gHiResScale;

s16 gfxResourceCreate(s16 font, void *str, u8 mode, f32 posX, f32 posY, f32 posZ) {
    TextObject *node;
    TextObject *tail;
    u16 id;
    TextObjectElem *entries;
    u8 *name;
    u8 count;
    s16 i;

    textGetStringWidth(font, str);
    node = heapAlloc(sizeof(TextObject));
    heapClearBlock(node);
    if (gGfxResourceList == NULL) {
        gGfxResourceList = node;
        node->next = NULL;
        gGfxResourceNextId = 0;
    } else {
        tail = gGfxResourceList;
        while (tail->next != NULL) {
            tail = tail->next;
        }
        tail->next = node;
        node->next = NULL;
    }
    id = gGfxResourceNextId & 0xFFFF;
    node->id = id;
    gGfxResourceNextId++;
    name = heapAlloc(strlen(str) + 1);
    node->text = name;
    _strcpy(name, str);
    count = textCountNonSpace(str);
    node->count = count;
    entries = heapAlloc(count * sizeof(TextObjectElem));
    node->elems = entries;
    heapClearBlock(entries);
    node->font = font;
    i = 0;
    if (node->count > 0) {
        do {
            if (mode == TEXT_ANIM_SCATTER_PULSE) {
                node->elems[i].x = (randomNonNegative() >> 15) % 1440 - 80;
                node->elems[i].y = (randomNonNegative() >> 15) % 1120 - 80;
                node->elems[i].rotZ = (randomNonNegative() >> 15) % 6283 / 1000.0;
                node->easeRate = 0.1f;
            } else {
                node->elems[i].x = posX * 4.0f;
                node->elems[i].y = posY * 4.0f;
                node->elems[i].z = posZ * 4.0f;
                node->elems[i].scale = (gHiResScale == 2) ? 1.0 : 0.1;
                node->easeRate = 0.2f;
            }
            i++;
        } while (i < node->count);
    }
    return node->id;
}

void gfxResourceSetString(s16 resourceId, void *str) { // str: u8 buffer or char literal, as in gfxResourceCreate
    _strcpy(gfxResourceFindById(resourceId)->text, str);
}


void mathRadianEaseToward(f32 *pAngle, f32 *pTarget) {
    while (*pTarget < 0.0f) {
        *pTarget += 6.2831855f;
    }
    while (*pTarget >= 6.2831855f) {
        *pTarget -= 6.2831855f;
    }
    *pAngle = (mathAngleEaseToward(*pAngle * 2048.0 / 3.1415927410125732, *pTarget * 2048.0 / 3.1415927410125732, 5.0f) * 3.1415927f) / 2048.0;
}

extern TextFontInfo gTextFonts[];

Gfx *textDrawAnimated(Gfx *glist, s16 resourceId, s32 animMode, f32 baseX, f32 baseY, f32 baseZ, f32 scale) {
    TextObject *node;
    f32 phase;
    f32 curX;
    f32 centeredX;
    f32 waveRadius;
    s16 charIndex;
    s16 strPos;
    s32 interpolatePos;
    f32 phaseStep;
    s32 interpolateScale;
    u8 ch;

    strPos = 0;
    curX = baseX;
    node = gfxResourceFindById(resourceId);
    charIndex = 0;
    centeredX = (gScreenWidth - textGetStringWidth(node->font, node->text) * scale) / 2 + -3;
    waveRadius = gScreenWidth >> 3;
    phase = node->phase;
    phaseStep = 6.2831855f / node->count;
    interpolatePos = 1;
    interpolateScale = 1;
    while ((ch = node->text[strPos++])) {
        if (ch != ' ') {
            u8 glyphAdv;
            u8 halfAdv;

            glyphAdv = textGetCharAdvance(node->font, ch) * scale;
            halfAdv = glyphAdv / 2;
            switch (animMode) {
                case TEXT_ANIM_HUD_LABEL:
                    node->elems[charIndex].targetX = (halfAdv + curX) * 4.0f;
                    node->elems[charIndex].targetY = baseY * 4.0f;
                    curX += glyphAdv;
                    node->elems[charIndex].targetScale = sinApprox(node->timer) * 0.5 + scale;
                    if (node->timer > 0.0f) {
                        node->timer -= 0.1;
                    } else {
                        node->timer = 0.0f;
                    }
                    break;
                case TEXT_ANIM_SWING:
                    interpolatePos = 0;
                    interpolateScale = 0;
                    node->elems[charIndex].x = (curX + 20.0f) * 4.0f;
                    node->elems[charIndex].y = baseY * 4.0f;
                    curX += 28.0f;
                    node->elems[charIndex].rotZ = sinApprox(node->timer) * 0.35;
                    node->elems[charIndex].scale = 1.5f;
                    break;
                case TEXT_ANIM_SHIMMER:
                    interpolatePos = 0;
                    interpolateScale = 0;
                    node->elems[charIndex].x = (halfAdv + centeredX) * 4.0f;
                    node->elems[charIndex].y = baseY * 4.0f;
                    centeredX += glyphAdv;
                    node->elems[charIndex].rotZ = 0.0f;
                    node->elems[charIndex].scale = sinApprox(phase) * 0.05 + 1.0;
                    phase += phaseStep;
                    node->phase += 0.1;
                    break;
                case TEXT_ANIM_CENTERED:
                    node->elems[charIndex].targetX = (halfAdv + centeredX) * 4.0f;
                    node->elems[charIndex].targetY = baseY * 4.0f;
                    centeredX += glyphAdv;
                    node->elems[charIndex].targetScale = 1.0f;
                    break;
                case TEXT_ANIM_SCATTER_PULSE:
                    node->elems[charIndex].targetX = (halfAdv + centeredX) * 4.0f;
                    node->elems[charIndex].targetY = baseY * 4.0f;
                    centeredX += glyphAdv;
                    node->elems[charIndex].targetRotZ = 0.0f;
                    node->elems[charIndex].targetScale = sinApprox(phase) * 0.3 + 1.2;
                    phase += phaseStep;
                    node->phase += 0.04;
                    break;
                case TEXT_ANIM_ARC:
                    phase -= halfAdv * 0.013f;
                    node->elems[charIndex].targetX = (sinApprox(phase) * waveRadius + curX) * 4.0f;
                    node->elems[charIndex].targetY = (cosApprox(phase) * waveRadius + baseY) * 4.0f;
                    node->elems[charIndex].targetRotZ = 3.1415927f - phase;
                    phase -= glyphAdv * 0.013f;
                    break;
                case TEXT_ANIM_WAVE:
                    node->elems[charIndex].targetX = (halfAdv + centeredX) * 4.0f;
                    node->elems[charIndex].targetY = (sinApprox(phase * 2) * 5.0 + baseY) * 4.0;
                    centeredX += glyphAdv;
                    phase += phaseStep;
                    node->elems[charIndex].rotZ = sinApprox(phase * 2) * 0.5;
                    node->phase -= 0.01;
                    node->elems[charIndex].targetScale = scale;
                    break;
                case TEXT_ANIM_WORLD:
                    node->elems[charIndex].targetX = curX - halfAdv * 4;
                    node->elems[charIndex].targetY = baseY;
                    node->elems[charIndex].targetZ = baseZ;
                    curX -= glyphAdv * 4;
                    phase += phaseStep;
                    node->elems[charIndex].targetScale = sinApprox(phase) * (0.2 * scale) + scale;
                    node->elems[charIndex].targetRotZ = 3.1415927f;
                    node->phase -= 0.08;
                    break;
                case TEXT_ANIM_WORLD_DEPTH:
                    node->elems[charIndex].targetX = curX;
                    node->elems[charIndex].targetY = baseY;
                    node->elems[charIndex].targetZ = glyphAdv + baseZ;
                    baseZ += glyphAdv * 4;
                    phase += phaseStep;
                    node->elems[charIndex].targetScale = sinApprox(phase) * (0.2 * scale) + scale;
                    node->elems[charIndex].targetRotX = 1.5707964f;
                    node->elems[charIndex].targetRotY = -1.5707964f;
                    node->elems[charIndex].targetRotZ = 0.0f;
                    node->phase -= 0.08;
                    break;
            }
            if (interpolatePos != 0) {
                node->elems[charIndex].x = node->elems[charIndex].x + (node->elems[charIndex].targetX - node->elems[charIndex].x) * node->easeRate;
                node->elems[charIndex].y = node->elems[charIndex].y + (node->elems[charIndex].targetY - node->elems[charIndex].y) * node->easeRate;
                node->elems[charIndex].z = node->elems[charIndex].z + (node->elems[charIndex].targetZ - node->elems[charIndex].z) * node->easeRate;
                mathRadianEaseToward(&node->elems[charIndex].rotX, &node->elems[charIndex].targetRotX);
                mathRadianEaseToward(&node->elems[charIndex].rotY, &node->elems[charIndex].targetRotY);
                mathRadianEaseToward(&node->elems[charIndex].rotZ, &node->elems[charIndex].targetRotZ);
            }
            if (interpolateScale != 0) {
                node->elems[charIndex].scale = node->elems[charIndex].scale + (node->elems[charIndex].targetScale - node->elems[charIndex].scale) * node->easeRate;
            }
            charIndex += 1;
        } else {
            switch (animMode) {
                case TEXT_ANIM_ARC:
                    phase -= gTextFonts[node->font].spaceWidth * 0.013f;
                    break;
                case TEXT_ANIM_WAVE:
                case TEXT_ANIM_SCATTER_PULSE:
                case TEXT_ANIM_CENTERED:
                case TEXT_ANIM_SHIMMER:
                case TEXT_ANIM_HUD_LABEL:
                    centeredX += gTextFonts[node->font].spaceWidth;
                    break;
                case TEXT_ANIM_SWING:
                    curX += 32.0f;
                    break;
                case TEXT_ANIM_WORLD_DEPTH:
                    baseZ += gTextFonts[node->font].spaceWidth;
                    break;
                default:
                    curX += gTextFonts[node->font].spaceWidth;
                    break;
            }
            phase -= gTextFonts[node->font].spaceWidth * 0.019;
        }
        if (phase < 0.0f) {
            phase += 6.2831855f;
        }
    }
    gDPPipeSync(glist++);
    gSPSetOtherMode(glist++, G_SETOTHERMODE_L, G_MDSFT_RENDERMODE, 29, 0x00504240);
    switch (animMode) {
        case TEXT_ANIM_WORLD:
        case TEXT_ANIM_WORLD_DEPTH:
            return textObjectDrawRotated(glist, node);
        case 0xFF:
            node->phase += 0.04;
            return textObjectDrawRotated(glist, node);
        case TEXT_ANIM_HUD_LABEL:
            if (hudCanRender() == 0) {
                return glist;
            }
            break;
        case TEXT_ANIM_ARC:
            node->phase += 0.02;
            break;
    }
    node->phase += 0.04;
    return textObjectDrawFlat(glist, node);
}
