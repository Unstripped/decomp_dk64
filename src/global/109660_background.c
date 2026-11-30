#include "common.h"
#include "actor.h"
#include "sched.h"
#include "proto/global/103AB0_view_effects.h"
#include "proto/global/109660_background.h"
#include "proto/global/17800_matrix_rotation.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/8F4B0.h"
#include "proto/global/90D80_render_callbacks.h"

enum BgColorMode {
    BG_COLOR_WHITE = 0,
    BG_COLOR_LIT = 1
};

extern Actor *gPrimaryPlayerActor;
extern PlayerStruct *gPlayerSlots;
extern u8 gPlayerCount;
extern s32 gCurrentMap;
extern s16 gScreenWidth;
extern s16 gScreenHeight;
extern u8 gGfxBufferIndex;

// Height-keyed tint for map 0xE's rotated background (gfxGetBackgroundTint), highest pos first.
typedef struct {
    s16 pos;
    u8 r;
    u8 g;
    u8 b;
    u8 pad;
} TintKeyframe;

// This TU's .data (0x80754CE0-0x80754F80), in address order: IDO emits .data in definition order
// and starts every object on a 4-byte boundary; function-local statics follow the file-scope data
// (gfxBuildScrollingBackground's sBgScrollX/sBgScrollY at 0x80754F70/0x80754F74).
s16 gBgScrollShakeY = 0; // added to sBgScrollY by gfxBuildScrollingBackground; written by menu/3E10.c
f32 gBgRotatedScale = 1.0f; // gfxDrawRotatedTiledBackground scale divisor
f32 gBackgroundBlend = 0.0f;
s16 gBgScrollTileAssets[] = { 0x4C3, 0x4C4, 0x4C0, 0x4BF, 0x4C6, 0x4C5, 0x4C1, 0x4C2 }; // scrolling background tile assets

// Background render-state display list; nothing references it.
Gfx D_80754D00[] = {
    gsSPClearGeometryMode(0xFFFFFF),
    gsSPSetGeometryMode(G_SHADE | G_SHADING_SMOOTH),
    gsDPPipeSync(),
    gsDPSetCycleType(G_CYC_1CYCLE),
    gsSPSetOtherMode(G_SETOTHERMODE_L, G_MDSFT_RENDERMODE, 29, 0x504240),
    gsDPSetCombineMode(G_CC_MODULATEIDECALA_PRIM, G_CC_MODULATEIDECALA_PRIM),
    gsDPSetTexturePersp(G_TP_PERSP),
    gsDPSetTextureFilter(G_TF_BILERP),
    gsSPTexture(0x8000, 0x8000, 0, G_TX_RENDERTILE, G_ON),
    gsDPPipeSync(),
    gsSPEndDisplayList(),
};

// Sky quad vertex sets (8 vertices, 4 colour bands) selected per sky type through gSkyQuadVtx.
Vtx D_80754D58[] = {
    {{{ -320, 0, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 0, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ -320, 480, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 480, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 500, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ -320, 500, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 800, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ -320, 800, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
};

Vtx D_80754DD8[] = {
    {{{ -320, 0, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 0, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ -320, 400, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 400, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 440, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ -320, 440, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 800, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ -320, 800, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
};

Vtx D_80754E58[] = {
    {{{ -320, 0, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 0, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ -320, 492, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 492, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 552, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ -320, 552, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ 320, 960, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
    {{{ -320, 960, -10 }, 0, { 0, 0 }, { 0, 0, 0, 0 } }},
};

Vtx *gSkyQuadVtx[] = {
    D_80754E58, D_80754E58, D_80754E58, D_80754E58, D_80754DD8, D_80754D58, D_80754E58, D_80754D58,
};

// Per sky type, four RGB bands (gfxDrawBackgroundQuad's BG_BLEND colours).
u8 gSkyQuadColors[][12] = {
    { 0x00, 0x40, 0xFF, 0xFF, 0x8F, 0x11, 0xFF, 0x8F, 0x11, 0x00, 0x2C, 0x00 },
    { 0x46, 0x82, 0xFA, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x2C, 0x00 },
    { 0x46, 0x82, 0xFA, 0x96, 0x96, 0xFA, 0x96, 0x96, 0xFA, 0x00, 0x2C, 0x00 },
    { 0x46, 0x82, 0xFA, 0xFF, 0xFA, 0xFA, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },
    { 0x00, 0x01, 0x75, 0xFF, 0xFF, 0xFF, 0x1E, 0x7D, 0x19, 0x00, 0x2D, 0x00 },
    { 0x46, 0x82, 0xFA, 0x9D, 0xC4, 0xFF, 0x00, 0x19, 0xFF, 0x00, 0x19, 0x23 },
    { 0x00, 0x00, 0xA5, 0x00, 0x00, 0x00, 0x28, 0x0A, 0x14, 0x00, 0x00, 0x00 },
    { 0xFF, 0x00, 0x00, 0xFF, 0xBE, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0xFF },
};

TintKeyframe gTintKeyframes[] = {
    { 0x14B4, 0xFF, 0x00, 0x00 },
    { 0x0E10, 0x00, 0xFF, 0x00 },
    { 0x076C, 0x00, 0x00, 0xFF },
    { 0x0000, 0xFF, 0x00, 0x00 },
};

extern FillRectEntry gSplitScreenDividerRects[];
extern u8 gSplitScreenMode;
extern u8 gSplitScreenViewMask;
extern u8 gHiResScale;

Gfx *gfxDrawSplitScreenDividers(Gfx *dl) {
    s32 i;

    i = 0;
    gDPPipeSync(dl++);
    gDPSetRenderMode(dl++, G_RM_NOOP, G_RM_NOOP2);
    gDPSetCycleType(dl++, G_CYC_FILL);
    gDPSetFillColor(dl++, 0x10001);
    for (; gSplitScreenDividerRects[i].players != -1; i++) {
        if (((gSplitScreenDividerRects[i].players == 2) && (gPlayerCount >= 2) && (gSplitScreenDividerRects[i].viewMask & gSplitScreenViewMask)) || ((gPlayerCount == gSplitScreenDividerRects[i].players) && (gSplitScreenMode == gSplitScreenDividerRects[i].splitMode) && (gSplitScreenDividerRects[i].viewMask & gSplitScreenViewMask))) {
            gDPFillRectangle(dl++, gSplitScreenDividerRects[i].x0 * gHiResScale, gSplitScreenDividerRects[i].y0 * gHiResScale,
                             (gSplitScreenDividerRects[i].x1 + 1) * gHiResScale - 1, (gSplitScreenDividerRects[i].y1 + 1) * gHiResScale - 1);
        }
    }
    gDPPipeSync(dl++);
    return dl;
}

extern f32 gLightOverrideR;
extern f32 gLightOverrideG;
extern f32 gLightOverrideB;

void lightSetOverrideColor(f32 r, f32 g, f32 b) {
    gLightOverrideR = r;
    gLightOverrideG = g;
    gLightOverrideB = b;
}


extern Mtx D_2000080;
extern Mtx D_2000180;

// Channel `off` of the sky colour table, blended from skyTypeA to skyTypeB by alpha and scaled by mul.
#define BG_BLEND(off, mul) \
    ((u32)((mul) * ((f32)gSkyQuadColors[skyTypeA][off] + (alpha * (f32)(gSkyQuadColors[skyTypeB][off] - gSkyQuadColors[skyTypeA][off])))))

Gfx *gfxDrawBackgroundQuad(Gfx *gdl, f32 rotX, f32 angle, Mtx *mtx, u8 skyTypeA, u8 skyTypeB, u8 colorMode, s8 lightIndex, f32 alpha) {
    f32 y;
    u32 color0;
    u32 color1;
    u32 color2;
    u32 color3;
    f32 red;
    f32 green;
    f32 blue;
    Vtx **vtxList;
    f32 mtxA[4][4];
    f32 mtxB[4][4];
    s32 offset;
    CamState *camState;

    y = -(256.0f - (cosApprox(angle) * 300.0f)) - 80.0f;
    camState = gCamActor->customState;
    if (skyTypeA == 5) {
        y += 0.08 * gPlayerSlots->camYInt - 75.0;
    }

    switch (colorMode) {
    case BG_COLOR_WHITE:
        blue = 1.0f;
        green = 1.0f;
        red = 1.0f;
        break;
    case BG_COLOR_LIT:
        if (gLightOverrideR >= 0.0f) {
            red = gLightOverrideR;
            green = gLightOverrideG;
            blue = gLightOverrideB;
        } else {
            if (lightIndex == -1) {
                lightIndex = gPrimaryPlayerActor->chunkIndex;
            }
            lightGetColor(&red, &green, &blue, lightIndex);
        }
        break;
    }
    if ((camState->hasWater != 0) && (gPlayerSlots->eyeY < (camState->waterY + 3.0f))) {
        red *= 0.1;
        green *= 0.1;
        blue *= 0.3;
    }

    color0 = ((BG_BLEND(0, red) & 0xFF) << 24) | ((BG_BLEND(1, green) & 0xFF) << 16) | (BG_BLEND(2, blue) & 0xFF) << 8 | 0xFF;
    color1 = ((BG_BLEND(3, red) & 0xFF) << 24) | ((BG_BLEND(4, green) & 0xFF) << 16) | (BG_BLEND(5, blue) & 0xFF) << 8 | 0xFF;
    color2 = ((BG_BLEND(6, red) & 0xFF) << 24) | ((BG_BLEND(7, green) & 0xFF) << 16) | (BG_BLEND(8, blue) & 0xFF) << 8 | 0xFF;
    color3 = ((BG_BLEND(9, red) & 0xFF) << 24) | ((BG_BLEND(10, green) & 0xFF) << 16) | (BG_BLEND(11, blue) & 0xFF) << 8 | 0xFF;

    gDPPipeSync(gdl++);
    gSPSetOtherMode(gdl++, G_SETOTHERMODE_L, G_MDSFT_RENDERMODE, 29, 0x552048);
    gDPSetCombineMode(gdl++, G_CC_SHADE, G_CC_SHADE);
    gDPSetCycleType(gdl++, G_CYC_1CYCLE);
    gSPClearGeometryMode(gdl++, 0xFFFFFF);
    gSPSetGeometryMode(gdl++, G_SHADE | G_SHADING_SMOOTH);
    gSPMatrix(gdl++, &D_2000080, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPMatrix(gdl++, &D_2000180, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPViewport(gdl++, osVirtualToPhysical(&gPlayerSlots->viewport[gGfxBufferIndex]));
    gDPSetScissor(gdl++, G_SC_NON_INTERLACE, gPlayerSlots->rect[0], gPlayerSlots->rect[1], gPlayerSlots->rect[2], gPlayerSlots->rect[3]);

    offset = gSkyQuadVtx[skyTypeA][2].v.ob[1];
    vtxList = &gSkyQuadVtx[skyTypeA];
    guTranslateF(mtxA, 0.0f, -offset, 0.0f);
    matrixMakeRotationZ(mtxB, (((0x1000 - gPlayerSlots->skyRoll) & 0xFFF) * 360) / 4096);
    guMtxCatF(mtxA, mtxB, mtxA);
    guTranslateF(mtxB, 160.0f, offset + y, 0.0f);
    guMtxCatF(mtxA, mtxB, mtxA);
    guMtxF2L(mtxA, mtx);

    gSPMatrix(gdl++, mtx, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPVertex(gdl++, osVirtualToPhysical(*vtxList), 8, 0);
    gSPModifyVertex(gdl++, 0, G_MWO_POINT_RGBA, color0);
    gSPModifyVertex(gdl++, 1, G_MWO_POINT_RGBA, color0);
    gSPModifyVertex(gdl++, 2, G_MWO_POINT_RGBA, color1);
    gSPModifyVertex(gdl++, 3, G_MWO_POINT_RGBA, color1);
    gSPModifyVertex(gdl++, 4, G_MWO_POINT_RGBA, color2);
    gSPModifyVertex(gdl++, 5, G_MWO_POINT_RGBA, color2);
    gSPModifyVertex(gdl++, 6, G_MWO_POINT_RGBA, color3);
    gSPModifyVertex(gdl++, 7, G_MWO_POINT_RGBA, color3);
    gSP2Triangles(gdl++, 0, 1, 3, 0, 0, 3, 2, 0);
    gSP2Triangles(gdl++, 2, 3, 4, 0, 2, 4, 5, 0);
    gSP2Triangles(gdl++, 5, 4, 6, 0, 5, 6, 7, 0);
    gDPPipeSync(gdl++);
    return gdl;
}

typedef struct ColorBytesView {
    u8 pad0[0xC];
    s8 r;
    s8 g;
    s8 b;
} ColorBytesView;

void gfxDrawSkybox(ColorBytesView *colorView, s8 r, s8 g, s8 b) {
    colorView->r = r;
    colorView->g = g;
    colorView->b = b;
}

extern void *gBgRotatedTexture;
extern Mtx gBgOrthoMtx;
extern void *gBgScrollTileTextures[8];

void gfxBackgroundReset(void) {
    gBgRotatedTexture = NULL;
    guOrtho(&gBgOrthoMtx, 0.0f, gScreenWidth * 16.0f - 1.0, gScreenHeight * 16.0f - 1.0, 0.0f, -20000.0f, 20000.0f, 1.0f);
    gLightOverrideR = -1.0f;
    gBgScrollTileTextures[0] = NULL;
}

void lensFlareAddFromAngle(s16 azimuthAngle, s16 elevationAngle, u8 colorMode) {
    f32 lightR;
    f32 lightG;
    f32 lightB;
    s16 x;
    s16 y;
    s16 z;
    s32 pad;

    x = mathSinF(azimuthAngle) * 32767.0;
    z = mathCosF(azimuthAngle) * 32767.0;
    y = elevationAngle - 8.0 * gPlayerSlots->camYInt;
    if (colorMode != 0) {
        if (colorMode == 1) {
            lightGetColor(&lightR, &lightG, &lightB, gPrimaryPlayerActor->chunkIndex);
            if (lightR > 0.5) {
                lensFlareAddSource(x, y, z, 0.0f, 0.0f, 0.0f, 0.0f, (u32)(lightR * 255.0f), (u32)(lightG * 255.0f), (u32)(lightB * 255.0f));
            }
        }
    } else {
        lensFlareAddSource(x, y, z, 0.0f, 0.0f, 0.0f, 0.0f, 0xFF, 0xFF, 0xFF);
    }
}

extern Mtx D_2000100;

Gfx *gfxDrawSkySprite(Gfx *dl, s16 azimuthAngle, s16 elevationAngle, u8 mode) {
    s16 x;
    s16 y;
    s16 z;
    f32 screenX, screenY;
    u8 alpha;
    f32 lightR, lightG, lightB;

    alpha = 0xFF;
    if (mode == 1) {
        lightGetColor(&lightR, &lightG, &lightB, gPrimaryPlayerActor->chunkIndex);
        lightR = (1.0 < (1.0 - lightG) / 0.7) ? 1.0 : (1.0 - lightG) / 0.7;
        alpha = lightR * 255.0;
    } else if (mode == 2) {
        lightR = gBackgroundBlend - 0.5;
        if (lightR < 0.0) {
            lightR = 0.0f;
        }
        lightR *= 512.0;
        if (lightR > 255.0) {
            lightR = 255.0f;
        }
        alpha = lightR;
    }
    gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, alpha);
    x = mathSinF(azimuthAngle) * 32767.0;
    z = mathCosF(azimuthAngle) * 32767.0;
    y = elevationAngle - 8.0 * gPlayerSlots->camYInt;
    camProjectToScreen(x, y, z, &screenX, &screenY, 0, 4.0f, 0);
    if ((screenX > -320.0f) && (screenX < 1600.0f) && (screenY > -240.0f) && (screenY < 1200.0f)) {
        dl = playerViewGfxSetup(dl, 0);
        gSPSetOtherMode(dl++, G_SETOTHERMODE_L, G_MDSFT_RENDERMODE, 29, 0x504240);
        gSPMatrix(dl++, &D_2000100, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
        dl = renderRotatedSprite(dl, 0x35, 3, 1, 0x40, 0x40, (s32)screenX, (s32)screenY, 4.0f, 4.0f, 0, 0.0f);
    }
    return dl;
}

typedef struct RectSpan {
    f32 v[3][2];
} RectSpan;

void gfxWrapRectSpan(RectSpan *spans, u8 *pCount, u8 axis, f32 maxCoord) {
    RectSpan orig[4];
    s32 i;
    u8 out;
    f32 pos;
    f32 tex;

    out = 0;
    for (i = 0; i < *pCount; i++) {
        orig[i] = spans[i];
    }
    for (i = 0; i < *pCount; i++) {
        if ((orig[i].v[0][axis] < 0.0f) || (maxCoord < orig[i].v[1][axis])) {
            pos = (orig[i].v[0][axis] < 0.0f) ? orig[i].v[0][axis] + maxCoord : orig[i].v[0][axis];
            spans[out].v[0][axis] = pos;
            spans[out].v[0][axis ^ 1] = orig[i].v[0][axis ^ 1];
            spans[out].v[1][axis] = maxCoord;
            spans[out].v[1][axis ^ 1] = orig[i].v[1][axis ^ 1];
            spans[out].v[2][axis] = orig[i].v[2][axis];
            spans[out].v[2][axis ^ 1] = orig[i].v[2][axis ^ 1];
            tex = spans[out].v[2][axis] + (maxCoord - pos);
            out++;
            pos = (orig[i].v[0][axis] < 0.0f) ? orig[i].v[1][axis] : orig[i].v[1][axis] - maxCoord;
            spans[out].v[0][axis] = 0.0f;
            spans[out].v[0][axis ^ 1] = orig[i].v[0][axis ^ 1];
            spans[out].v[1][axis] = pos;
            spans[out].v[1][axis ^ 1] = orig[i].v[1][axis ^ 1];
            spans[out].v[2][axis] = tex;
            spans[out].v[2][axis ^ 1] = orig[i].v[2][axis ^ 1];
            out++;
        } else {
            spans[out] = orig[i];
            out++;
        }
    }
    *pCount = out;
}

void gfxGetBackgroundTint(s16 yPos, u8 *outR, u8 *outG, u8 *outB) {
    u8 idx;
    TintKeyframe *key;
    f32 t;

    switch (gCurrentMap) {
        case MAP_ANGRY_AZTEC_RACE:
            idx = 0;
            while (yPos < gTintKeyframes[idx + 1].pos) {
                idx++;
            }
            key = &gTintKeyframes[idx];
            t = (f32)(yPos - gTintKeyframes[idx + 1].pos) / (f32)(key->pos - gTintKeyframes[idx + 1].pos);
            *outR = gTintKeyframes[idx + 1].r + (f32)(key->r - gTintKeyframes[idx + 1].r) * t;
            *outG = gTintKeyframes[idx + 1].g + (f32)(key->g - gTintKeyframes[idx + 1].g) * t;
            *outB = gTintKeyframes[idx + 1].b + (f32)(key->b - gTintKeyframes[idx + 1].b) * t;
            return;
        case MAP_STEALTHY_SNOOP_4:
        case MAP_MAD_MAZE_MAUL_1:
        case MAP_STASH_SNATCH_1:
        case MAP_MAD_MAZE_MAUL_2:
        case MAP_MAD_MAZE_MAUL_3:
        case MAP_STASH_SNATCH_2:
        case MAP_STASH_SNATCH_3:
        case MAP_MAD_MAZE_MAUL_4:
        case MAP_STASH_SNATCH_4:
        case MAP_STEALTHY_SNOOP_1:
        case MAP_STEALTHY_SNOOP_2:
        case MAP_STEALTHY_SNOOP_3:
            *outR = 0x3F;
            *outG = 0x3F;
            *outB = 0x3F;
            return;
        default:
            *outR = 0xFF;
            *outG = 0xFF;
            *outB = 0xFF;
            return;
    }
}

extern Mtx gBgRotatedMtx[];

Gfx *gfxDrawRotatedTiledBackground(Gfx *glist, f32 rotX, f32 rotY, s32 assetId, f32 width, f32 height) {
    f32 scrollU;
    f32 scrollV;
    s32 i;
    RectSpan spans[5];
    u8 count;
    Actor *playerActor;
    PlayerState *playerState;
    f32 invScale;
    f32 mtxA[4][4];
    f32 mtxB[4][4];
    u8 r;
    u8 g;
    u8 b;
    f32 scale;
    f32 roll;

    scale = 5.6f / gBgRotatedScale;
    playerActor = gPlayerSlots->actor;
    playerState = playerActor->customState;
    guScaleF(mtxA, scale, scale, scale);
    guTranslateF(mtxB, -2560.0f, -1920.0f, 0.0f);
    guMtxCatF(mtxA, mtxB, mtxA);
    roll = (0x1000 - playerState->camActor->pitch) & 0xFFF;
    roll *= 360.0f / 4096.0f;
    guRotateF(mtxB, roll, 0, 0, 1);
    guMtxCatF(mtxA, mtxB, mtxA);
    guTranslateF(mtxB, 2560.0f, 1920.0f, 0.0f);
    guMtxCatF(mtxA, mtxB, mtxA);
    guMtxF2L(mtxA, &gBgRotatedMtx[gGfxBufferIndex]);
    rotX = 6.2831855f - rotX;
    rotY = (width / height) * (6.2831855f - rotY);
    if (gBgRotatedTexture == NULL) {
        gBgRotatedTexture = assetLoad(0xE, assetId, 0, 0);
    }
    gSPMatrix(glist++, &gBgRotatedMtx[gGfxBufferIndex], G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPMatrix(glist++, &gBgOrthoMtx, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gDPPipeSync(glist++);
    gSPSetOtherMode(glist++, G_SETOTHERMODE_L, G_MDSFT_RENDERMODE, 29, 0x404240);
    gDPSetCombineMode(glist++, G_CC_MODULATEI_PRIM, G_CC_MODULATEI_PRIM);
    gDPSetCycleType(glist++, G_CYC_1CYCLE);
    gfxGetBackgroundTint(playerActor->y, &r, &g, &b);
    gDPSetPrimColor(glist++, 0, 0, r, g, b, 0xFF);
    gSPClearGeometryMode(glist++, 0xFFFFFF);
    gSPSetGeometryMode(glist++, G_SHADE | G_SHADING_SMOOTH);
    scrollU = rotX * 0.15915494f * gBgRotatedScale;
    scrollV = rotY * 0.15915494f * gBgRotatedScale;
    invScale = 1.0f / scale;
    while (scrollU > 1.0f) {
        scrollU -= 1.0f;
    }
    while (scrollV > 1.0f) {
        scrollV -= 1.0f;
    }
    scrollU = scrollU * width;
    scrollV = scrollV * height;
    spans[0].v[0][0] = scrollU - 460.0f * invScale * 0.5f;
    spans[0].v[0][1] = scrollV - 380.0f * invScale * 0.5f;
    spans[0].v[1][0] = 460.0f * invScale * 0.5f + scrollU;
    spans[0].v[1][1] = 380.0f * invScale * 0.5f + scrollV;
    spans[0].v[2][0] = -70.0f * invScale;
    spans[0].v[2][1] = -70.0f * invScale;
    count = 1;
    gfxWrapRectSpan(spans, &count, 0, width);
    gfxWrapRectSpan(spans, &count, 1, height);
    for (i = 0; i < count; i++) {
        gfxDrawTexturedTileGridSimple(&glist, gBgRotatedTexture, 0, width, height, 0x20, 0x20, spans[i].v[0][0], spans[i].v[0][1], spans[i].v[1][0], spans[i].v[1][1], spans[i].v[2][0], spans[i].v[2][1], 0x10, 0x10);
    }
    return glist;
}

Gfx *gfxBuildScrollingBackground(Gfx *dl) {
    static s16 sBgScrollX = 0;
    static s16 sBgScrollY = 0;
    s32 x;
    s32 i;
    s32 j;
    s32 n;
    s32 y;
    s32 y2;
    u16 k;
    s16 scroll;
    void *tex;

    gSPClearGeometryMode(dl++, 0xFFFFFF);
    gSPSetGeometryMode(dl++, G_SHADE | G_SHADING_SMOOTH);
    gDPSetCycleType(dl++, G_CYC_1CYCLE);
    gSPSetOtherMode(dl++, G_SETOTHERMODE_L, G_MDSFT_RENDERMODE, 29, 0x504240);
    gDPSetCombineMode(dl++, G_CC_MODULATEIDECALA_PRIM, G_CC_MODULATEIDECALA_PRIM);
    gDPSetTexturePersp(dl++, G_TP_NONE);
    gDPSetTextureFilter(dl++, G_TF_POINT);
    gSPTexture(dl++, 0x8000, 0x8000, 0, G_TX_RENDERTILE, G_ON);
    gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
    gDPPipeSync(dl++);
    scroll = sBgScrollY + gBgScrollShakeY;
    if (scroll < 0) {
        scroll += 0x200;
    }
    if (scroll >= 0x200) {
        scroll -= 0x200;
    }
    if (gBgScrollTileTextures[0] == NULL) {
        for (n = 0; n < 8; n++) {
            gBgScrollTileTextures[n] = assetLoad(0x19, gBgScrollTileAssets[n], 0, 0);
        }
    }
    k = 0;
    for (j = 0x40; j >= 0; j -= 0x40) {
        i = 0;
        y = (j << 2) - scroll;
        do {
            gDPPipeSync(dl++);
            tex = gBgScrollTileTextures[k];
            gDPLoadTextureBlock(dl++, (u32)tex + 0x80000000, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 64, 0, G_TX_CLAMP, G_TX_CLAMP, 0, 0, G_TX_NOLOD, G_TX_NOLOD);
            x = (i << 2) - sBgScrollX;
            for (n = 0; n < 4; n++) {
                y2 = y;
                gSPScisTextureRectangle(dl++, x, y2, x + 0x80, y2 + 0x100, 0, 0, 0x7FF, 0x400, -0x400);
                y2 += 0x200;
                gSPScisTextureRectangle(dl++, x, y2, x + 0x80, y2 + 0x100, 0, 0, 0x7FF, 0x400, -0x400);
                y2 += 0x200;
                gSPScisTextureRectangle(dl++, x, y2, x + 0x80, y2 + 0x100, 0, 0, 0x7FF, 0x400, -0x400);
                x += 0x200;
            }
            k++;
            i += 0x20;
        } while (i != 0x80);
    }
    sBgScrollX += 4;
    sBgScrollY += 4;
    if (sBgScrollX >= 0x200) {
        sBgScrollX = 0;
    }
    if (sBgScrollY >= 0x200) {
        sBgScrollY = 0;
    }
    gDPPipeSync(dl++);
    gDPSetTexturePersp(dl++, G_TP_PERSP);
    gDPSetTextureFilter(dl++, G_TF_BILERP);
    return dl;
}

extern s16 gGfxScreenLeft;
extern s16 gGfxScreenTop;
extern s16 gGfxScreenRight;
extern s16 gGfxScreenBottom;

Gfx *gfxClearScreenSetViewportScissor(Gfx *glist) {
    gDPPipeSync(glist++);
    gDPSetRenderMode(glist++, G_RM_NOOP, G_RM_NOOP2);
    gDPSetFillColor(glist++, 0x00010001);
    gDPSetCycleType(glist++, G_CYC_FILL);
    gDPSetScissor(glist++, G_SC_NON_INTERLACE, gGfxScreenLeft, gGfxScreenTop, gGfxScreenRight, gGfxScreenBottom);
    gDPFillRectangle(glist++, gGfxScreenLeft, gGfxScreenTop, gGfxScreenRight - 1, gGfxScreenBottom - 1);
    gDPPipeSync(glist++);
    gDPSetScissor(glist++, G_SC_NON_INTERLACE, gPlayerSlots->rect[0], gPlayerSlots->rect[1], gPlayerSlots->rect[2], gPlayerSlots->rect[3]);
    gDPSetCycleType(glist++, G_CYC_1CYCLE);
    return glist;
}

extern f32 gScreenFadeRate;
extern u8 gTransitionFadeType;
extern s16 gViewProbeHitsFarPlane;

Gfx *gfxDrawMapBackground(Gfx *dl, f32 rotX, f32 rotY, Mtx *mtx, s16 player) {
    f32 x;
    f32 intensity;
    f32 z;
    f32 dist;

    gDPPipeSync(dl++);
    if ((gScreenFadeRate != 0.0f) && (gTransitionFadeType == SCREEN_FADE_SHRINK_TO_CENTER)) {
        dl = gfxClearScreenSetViewportScissor(dl);
    }
    switch (gCurrentMap) {
    case MAP_FUNGI_FOREST_BOSS:
    case MAP_FRANTIC_FACTORY_BOSS:
    case MAP_ANGRY_AZTEC_BOSS:
    case 0xC6:
        return dl;
    case MAP_ANGRY_AZTEC_RACE:
        dl = gfxDrawRotatedTiledBackground(dl, rotX, rotY, 0x2D, 320.0f, 240.0f);
        break;
    case 0x3:
    case 0xB:
    case MAP_STEALTHY_SNOOP_4:
    case MAP_MAD_MAZE_MAUL_1:
    case MAP_STASH_SNATCH_1:
    case MAP_MAD_MAZE_MAUL_2:
    case MAP_MAD_MAZE_MAUL_3:
    case MAP_STASH_SNATCH_2:
    case MAP_STASH_SNATCH_3:
    case MAP_MAD_MAZE_MAUL_4:
    case MAP_STASH_SNATCH_4:
    case MAP_STEALTHY_SNOOP_1:
    case MAP_STEALTHY_SNOOP_2:
    case MAP_STEALTHY_SNOOP_3:
        dl = gfxDrawRotatedTiledBackground(dl, rotX, rotY, 0x2E, 320.0f, 240.0f);
        break;
    case MAP_ANGRY_AZTEC:
        switch (gPlayerSlots->camChunk) { // NUMERIC: map chunk index of the camera (PlayerStruct.camChunk, mapChunkFindByPosition) on this map
        case 0:
        case 1:
        case 3:
        case 6:
        case 8:
        case 10:
            dl = gfxClearScreenSetViewportScissor(dl);
            break;
        default:
            lensFlareAddFromAngle(0x3E8, 0x4E20, 0);
            dl = gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 0, 0, BG_COLOR_WHITE, -1, 0.0f);
            break;
        }
        break;
    case MAP_GLOOMY_GALLEON:
        if (((gPlayerSlots->camChunk != 7) && (gPlayerSlots->camChunk != 6) && (gPlayerSlots->camChunk != 8) && (gPlayerSlots->camChunk != 0)) || (gViewProbeHitsFarPlane != 0)) {
            dl = gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 0, 0, ((gPrimaryPlayerActor->chunkIndex == 9) || (gPrimaryPlayerActor->chunkIndex == 0xB) || (gPrimaryPlayerActor->chunkIndex == 3)) ? 1 : 0, 9, 0.0f);
        }
        break;
    case MAP_GLOOMY_GALLEON_RACE:
        lensFlareAddFromAngle(0xBB8, 0x2328, 0);
        dl = gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 0, 0, BG_COLOR_WHITE, -1, 0.0f);
        break;
    case 0x4:
        dl = gfxClearScreenSetViewportScissor(dl);
        break;
    case MAP_TRAINING_GROUNDS:
        dl = gfxClearScreenSetViewportScissor(dl);
        break;
    case MAP_JUNGLE_JAPES:
        switch (gPlayerSlots->camChunk) { // NUMERIC: map chunk index of the camera (PlayerStruct.camChunk, mapChunkFindByPosition) on this map
        case 8:
        case 9:
        case 12:
        case 16:
            dl = gfxClearScreenSetViewportScissor(dl);
            break;
        case 11:
        case 14:
            lensFlareAddFromAngle(0, 0x7530, 1);
            dl = gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 4, 4, BG_COLOR_LIT, -1, 0.0f);
            break;
        default:
            lensFlareAddFromAngle(0, 0x7530, 0);
            dl = gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 4, 4, BG_COLOR_WHITE, -1, 0.0f);
            break;
        }
        break;
    case MAP_JUNGLE_JAPES_BOSS:
        dl = gfxDrawSkySprite(gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 3, 3, BG_COLOR_LIT, -1, 0.0f), 0, 0x7D00, 0);
        break;
    case MAP_FUNGI_FOREST:
        if ((gPlayerSlots->camChunk >= 0xC) && (gPlayerSlots->camChunk < 0x12)) {
            dl = gfxClearScreenSetViewportScissor(dl);
        } else {
            lensFlareAddFromAngle(0, 0x5DC0, 1);
            dl = gfxDrawSkySprite(gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 2, 2, BG_COLOR_LIT, -1, 0.0f), 0, 0x5DC0, 1);
        }
        break;
    case MAP_FUNGI_FOREST_MINECART:
        dl = gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 1, 1, BG_COLOR_LIT, -1, 0.0f);
        break;
    case MAP_DK_ISLES:
        if (camIsCutsceneActive() != 0) {
            x = gPlayerSlots->camX;
            z = gPlayerSlots->camZ;
        } else {
            x = gPrimaryPlayerActor->x;
            z = gPrimaryPlayerActor->z;
        }
        dist = sqrtf(((x - 3000.0f) * (x - 3000.0f)) + ((z - 5000.0f) * (z - 5000.0f)));
        if (dist < 2500.0f) {
            intensity = ((2500.0f - dist) / 1000.0f > 1.0) ? 1.0 : (2500.0f - dist) / 1000.0f;
            weatherSetMode(2.0f + intensity, intensity * 400.0f, intensity * 30.0f);
            weatherSetLightLevel(intensity * -0.6 + 1.0);
        } else {
            weatherStop();
            weatherSetLightLevel(1.0f);
        }
        lensFlareAddFromAngle(0xBB8, 0x4E20, 0);
        dl = gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 5, 6, BG_COLOR_LIT, -1, 0.0f);
        break;
    case MAP_INTRO_STORY:
    case 0xAC:
        lensFlareAddFromAngle(0xBB8, 0x4E20, 0);
        dl = gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 5, 5, BG_COLOR_LIT, -1, 0.0f);
        break;
    case MAP_GLOOMY_GALLEON_BOSS:
        dl = gfxDrawSkySprite(gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 6, 6, BG_COLOR_LIT, -1, 0.0f), 0xC8, 0x4268, 0);
        break;
    case MAP_CREEPY_CASTLE:
        dl = gfxDrawSkySprite(gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 6, 6, BG_COLOR_LIT, -1, 0.0f), 0x3E8, 0x2EE0, 0);
        break;
    case 0xD5:
        lensFlareAddFromAngle(0x8FC, 0x1388, 0);
        dl = gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 7, 7, BG_COLOR_WHITE, -1, 0.0f);
        break;
    case 0xD0:
        gDPSetFillColor(dl++, 0xFFFFFFFF);
        goto fill;
    case 0x36:
        gDPSetFillColor(dl++, 0xFFC1FFC1);
        goto fill;
    case MAP_MAIN_MENU:
        lensFlareAddFromAngle(0x8FC, 0x1388, 1);
        dl = gfxDrawSkySprite(gfxDrawBackgroundQuad(dl, rotX, rotY, mtx, 7, 6, BG_COLOR_WHITE, -1, gBackgroundBlend), 0xC8, 0x2EE0, 2);
        break;
    default:
        gDPSetFillColor(dl++, 0x10001);
    fill:
        gDPSetRenderMode(dl++, G_RM_NOOP, G_RM_NOOP2);
        gDPSetCycleType(dl++, G_CYC_FILL);
        gDPFillRectangle(dl++, gPlayerSlots[player].rect[0], gPlayerSlots[player].rect[1], gPlayerSlots[player].rect[2] - 1, gPlayerSlots[player].rect[3] - 1);
        gDPPipeSync(dl++);
        gDPSetCycleType(dl++, G_CYC_1CYCLE);
        break;
    }
    gBackgroundBlend = 0.0f;
    gDPPipeSync(dl++);
    return dl;
}

Gfx *gfxDrawPlayerViewBackground(Gfx *glist, s16 player) {
    s32 clearView;

    if ((gPlayerCount >= 2) || !(gGlobalPauseFlags & 0x10)) {
        if (gCurrentMap == MAP_MAIN_MENU) {
            glist = gfxBuildScrollingBackground(glist);
        } else {
            clearView = !(gGlobalPauseFlags & 2);
            if (gPlayerCount >= 2) {
                s32 forceClear;
                switch (gCurrentMap) {
                case MAP_MONKEY_SMASH_ARENA_2:
                    forceClear = 0;
                    break;
                default:
                    forceClear = 1;
                    break;
                }
                forceClear |= (gMpSettings.matchPhase >= 2);
                clearView |= forceClear;
            }
            if (clearView == 0) {
                return glist;
            }
            gDPPipeSync(glist++);
            gDPSetRenderMode(glist++, G_RM_NOOP, G_RM_NOOP2);
            gDPSetFillColor(glist++, 0x00010001);
            gDPSetCycleType(glist++, G_CYC_FILL);
            gDPFillRectangle(glist++, gPlayerSlots[player].rect[0], gPlayerSlots[player].rect[1], gPlayerSlots[player].rect[2] - 1, gPlayerSlots[player].rect[3] - 1);
            gDPPipeSync(glist++);
            gDPSetCycleType(glist++, G_CYC_1CYCLE);
        }
    } else {
        glist = gfxDrawMapBackground(glist, gPlayerSlots[player].bgRotX, gPlayerSlots[player].bgRotY, &gPlayerSlots[player].bgMtx[gGfxBufferIndex], player);
    }
    return glist;
}

void gfxSetBackgroundBlend(f32 blend) {
    if (blend < 0.0) {
        blend = 0.0f;
    }
    if (blend > 1.0) {
        blend = 1.0f;
    }
    gBackgroundBlend = blend;
}
