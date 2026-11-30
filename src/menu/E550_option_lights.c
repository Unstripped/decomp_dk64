#include "common.h"
#include "actor.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/117190_menu_transition.h"
#include "proto/global/12E800_behaviour.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/2C910.h"
#include "proto/global/35000_render_entry.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/8F4B0.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/ACDC0_pause_menu.h"
#include "proto/menu/E550_option_lights.h"

enum MenuSpotlightStep {
    SPOTLIGHT_STEP_AWAIT_CUE = 0,
    SPOTLIGHT_STEP_SCRIPTED = 1
};

enum MenuSpotlightState {
    SPOTLIGHT_STATE_STARTUP = 0
};

enum MenuLightFadeState {
    MENU_LIGHT_FADE_AWAIT_CUE = 0,
    MENU_LIGHT_FADE_BRIGHTEN = 1,
    MENU_LIGHT_FADE_DIM_TINT = 2,
    MENU_LIGHT_FADE_SHOW_DESC = 3,
    MENU_LIGHT_FADE_START_DEMO = 4,
    MENU_LIGHT_FADE_DEMO_STARTED = 5
};


extern Actor *gCurrentActor;
extern u8 menuSpotlightR;
extern u8 menuSpotlightG;
extern u8 menuSpotlightB;


void menuLightSpotlightActorUpdate(void) {
    behaviourFrameBegin();
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->state = SPOTLIGHT_STATE_STARTUP;
        gCurrentActor->subState = SPOTLIGHT_STEP_AWAIT_CUE;
        gCurrentActor->lightNodeId = 1;
        gCurrentActor->flags &= ~4;
    }
    if (gCurrentActor->flags & 4) {
        lightUpdateFromActorLighting(&menuSpotlightR, &menuSpotlightG, &menuSpotlightB);
    }
    switch (gCurrentActor->state) {
    case SPOTLIGHT_STATE_STARTUP:
        switch (gCurrentActor->subState) {
        case SPOTLIGHT_STEP_AWAIT_CUE:
            if (currentActorTestClearFlag() != 0) {
                currentActorClearFlag();
                actorScriptStart(gCurrentActor, 0x2A7);
                gCurrentActor->subState++;
            }
            break;
        }
        break;
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}

u8 menuOptionDescFade = 0;

void menuUpdateLightFadeActor(void) {
    if (!(gCurrentActor->flags & 0x10)) {
        gCurrentActor->fadeValue = 0;
        currentActorClearFlag();
        gCurrentActor->state = MENU_LIGHT_FADE_AWAIT_CUE;
    }
    behaviourFrameBegin();
    switch (gCurrentActor->state) {
    case MENU_LIGHT_FADE_AWAIT_CUE:
        if (currentActorTestClearFlag() != 0) {
            currentActorClearFlag();
            actorScriptStart(gCurrentActor, 0x2D6);
            gCurrentActor->state++;
            gCurrentActor->subState = 0;
            gGlobalPauseFlags &= ~0x30;
        }
        break;
    case MENU_LIGHT_FADE_BRIGHTEN:
        lightSetFovAngles(20.0f, 40.0f);
        if (gCurrentActor->fadeValue != 0xFF) {
            gCurrentActor->fadeValue += MIN(0xFF - gCurrentActor->fadeValue, 3);
        }
        lightAdd(gCurrentActor->x, gCurrentActor->y + 20.0f, gCurrentActor->z, gCurrentActor->x, gCurrentActor->y, gCurrentActor->z, 0.0f, LIGHT_SPOT, gCurrentActor->fadeValue, gCurrentActor->fadeValue, gCurrentActor->fadeValue);
        if (currentActorTestClearFlag() != 0) {
            currentActorClearFlag();
            gCurrentActor->flags |= 0x800000;
            gCurrentActor->state = MENU_LIGHT_FADE_DIM_TINT;
        }
        break;
    case MENU_LIGHT_FADE_DIM_TINT:
        gCurrentActor->tintR -= 8;
        gCurrentActor->tintG -= 8;
        gCurrentActor->tintB -= 8;
        if (gCurrentActor->tintR < 9) {
            gCurrentActor->tintR = 0;
            gCurrentActor->tintG = 0;
            gCurrentActor->tintB = 0;
            gCurrentActor->state = MENU_LIGHT_FADE_SHOW_DESC;
            menuOptionDescFade = 0;
        }
        break;
    case MENU_LIGHT_FADE_SHOW_DESC:
        if (menuOptionDescFade < 0xFF) {
            menuOptionDescFade++;
        }
        if (currentActorTestClearFlag() != 0) {
            currentActorClearFlag();
            gCurrentActor->state = MENU_LIGHT_FADE_START_DEMO;
        }
        break;
    case MENU_LIGHT_FADE_START_DEMO:
        menuSetDemoActive();
        gCurrentActor->state++;
        break;
    }
    if (gCurrentActor->state >= 3) {
        renderCallbacksRegister(menuRenderOptionDescription, gCurrentActor, 3);
    }
    actorUpdateModelMatrix(gCurrentActor, 0);
}



extern Gfx D_1000118[];
extern Mtx D_20000C0;
extern s16 gScreenWidth;
extern s16 gScreenHeight;
extern u8 gHiResScale;

Gfx *menuRenderOptionDescription(Gfx *dl, void *actor) {
    void *tex;
    s32 alpha;
    s32 y;
    s32 xo;
    s32 yo;
    s32 x;
    u8 *headerStr;
    u8 *descStr1;
    u8 *descStr2;
    s32 fontHeight;

    headerStr = textTableGetString(0xD, 0, 1);
    descStr1 = textTableGetString(0xD, 1, 1);
    descStr2 = textTableGetString(0xD, 2, 1);
    fontHeight = textGetFontHeight(1);
    gDPPipeSync(dl++);
    gSPDisplayList(dl++, D_1000118);
    gDPSetRenderMode(dl++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
    gDPSetCombineMode(dl++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gSPMatrix(dl++, &D_20000C0, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    alpha = menuOptionDescFade * 15;
    if (alpha > 0xFF) {
        alpha = 0xFF;
    }
    gDPSetPrimColor(dl++, 0, 0, alpha, alpha, alpha, 0xFF);
    gDPSetTextureFilter(dl++, G_TF_POINT);
    gDPSetTexturePersp(dl++, G_TP_NONE);
    tex = texCacheFindOrLoad(0xB0);
    yo = (gScreenHeight - 82.0f) * 0.5f;
    y = 0; do {  // LAYOUT: one source line removes a scheduling barrier before the loop.
        xo = (gScreenWidth - 204.0f) * 0.5f;
        for (x = 0; x != 0xCC; x += 0x66) {
            gDPLoadTextureTile_4b(dl++, tex, G_IM_FMT_I, 204, 0, x, y, x + 0x66, y + 0x29, 0, G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            gSPTextureRectangle(dl++, xo << 2, yo << 2, (xo + 0x66) << 2, (yo + 0x29) << 2, 0, x << 5, y << 5, 0x400, 0x400);
            xo += 0x66;
        }
        y += 0x29;
        yo += 0x29;
    } while (y != 0x52);
    gDPSetTextureFilter(dl++, G_TF_BILERP);
    gDPSetTexturePersp(dl++, G_TP_PERSP);
    xo = (gScreenWidth - textGetStringWidth(TEXT_FONT_LABEL, headerStr)) * 0.5f;
    yo = (gScreenHeight - 82.0f) * 0.5f - fontHeight;
    gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, alpha);
    gDPSetRenderMode(dl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineLERP(dl++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0);
    dl = textDrawStringVtx(dl, TEXT_FONT_LABEL, xo * 4, yo * 4, headerStr, 0);
    xo = gScreenWidth * 0.5f;
    yo = gHiResScale * 0xC8;
    dl = hudDrawScaledText(dl, xo * 4, yo * 4, 0.5, descStr1);
    yo += fontHeight * 0.5;
    return hudDrawScaledText(dl, xo * 4, yo * 4, 0.5, descStr2);
}
