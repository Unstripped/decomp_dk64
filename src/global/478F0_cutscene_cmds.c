#include "common.h"
#include "actor.h"
#include "cutscene.h"
#include "sched.h"
#include "proto/global/114270_sprite_particles.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/11BC10_effect_update.h"
#include "proto/global/1295B0_spawn_nodes.h"
#include "proto/global/135D30_flags.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/19A00_actor_script.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/2C700_spline.h"
#include "proto/global/36880_model_slot.h"
#include "proto/global/3C10_map_transition.h"
#include "proto/global/42630_cutscene_interp.h"
#include "proto/global/478F0_cutscene_cmds.h"
#include "proto/global/5230_frame_timing.h"
#include "proto/global/54150_model_anim.h"
#include "proto/global/55B20_map_chunk.h"
#include "proto/global/5E020_hash_table.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/63EC0_effect_water.h"
#include "proto/global/69E60_actor_physics.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/7130_sfx.h"
#include "proto/global/7CA80_actor_manager.h"
#include "proto/global/80150_barrels.h"
#include "proto/global/8D3E0_actor_list.h"
#include "proto/global/90D80_render_callbacks.h"
#include "proto/global/AA960_pickup_drops.h"
#include "proto/global/C0EE0_enemy_grid.h"
#include "proto/global/CEAE0_player_update.h"
#include "proto/global/FCCD0_slot_queue.h"

enum CsShopkeeperHead {
    CS_HEAD_CANDY = 0,
    CS_HEAD_CRANKY = 1,
    CS_HEAD_FUNKY = 2,
    CS_HEAD_SNIDE = 3
};

enum CsNodeAction {
    CS_NODE_ACTION_RESET = 0,
    CS_NODE_ACTION_ANIMATE = 1,
    CS_NODE_ACTION_SPAWN = 2
};

enum CsBurstLightMode {
    CS_BURST_LIGHT_FULL = 0,
    CS_BURST_AT_NODE = 10,
    CS_BURST_AT_CUTSCENE_POS = 11
};

extern Actor *gCurrentActor;
extern Actor *gPrimaryPlayerActor;
extern f32 gCsPosX;
extern f32 gCsPosY;
extern f32 gCsPosZ;
extern PlayerStruct *gPlayerSlots;
extern EffectGridAsset gEffectSpriteDustPuff;
extern EffectGridAsset sEffectSparkConfig;


void csCmdSpawnFixedNodeEffects(CsState *cs, s16 csId, s16 b, s16 c) {
    effectCreateAtModelNode(&gEffectSpriteDustPuff, 0.3f, csId, 1, EFFECT_ANCHOR_NONE);
    effectCreateAtModelNode(&gEffectSpriteDustPuff, 0.3f, csId, 2, EFFECT_ANCHOR_NONE);
    effectCreateAtModelNode(&gEffectSpriteDustPuff, 0.3f, csId, 3, EFFECT_ANCHOR_NONE);
}

extern ModelSlot *gModelSlots;

void csCmdSpawnSparksAtNodes(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 node;
    s16 slot;
    u8 type;
    f32 x;
    f32 y;
    f32 z;

    slot = hashTableLookup(csId);
    type = gModelSlots[slot].anim->entries[1].keyIndex;
    if (type == 0xD || type == 0x15 || type == 0x19) {
        for (node = 1; node < 15; node++) {
            modelSlotGetNodePos(csId, 1, node, &x, &y, &z);
            effectSetDepth(1);
            effectSetFrameDelay(2);
            effectSetSpeed(-(randomLcgNext() / 10000 % 50 + 0x14));
            effectSetColor(0xE1, 0x87, 0x38, 0xFF);
            effectSetCallback(effectSinkBySpeedUpdate);
            effectCreateAtPosition(&gEffectSpriteDustPuff, 0.5f, x, y + 2.0f, z);
        }
    }
}


void csCmdFlickerLight(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 x;
    f32 y;
    f32 z;
    s32 *p;
    f32 t;
    s32 g;

    if (cs->data == NULL) {
        p = heapAlloc(4);
        cs->data = p;
        *p = b;
    }
    p = cs->data;
    t = (20.0 - *p) / 20.0;
    if (t > 0.7) {
        t = 1.0f;
    }
    modelSlotGetNodePos(csId, 1, 1, &x, &y, &z);
    g = randomLcgNext() / 10000 % 200 + 0x37;
    lightAdd(x, y, z, 0.0f, 0.0f, 0.0f, t * 200.0, LIGHT_POINT, 0, g, randomLcgNext() / 10000 % 80 + 0xAF);
    (*p)++;
    if (*p == 0x14) {
        *p = 0;
    }
}

typedef struct CsBounce {
    /* 0x0 */ f32 vy;
    /* 0x4 */ f32 angle;
    /* 0x8 */ f32 speed;
    /* 0xC */ f32 padC;
} CsBounce;
extern f32 gCsScale;

void csCmdBouncePos(CsState *cs, s16 csId, s16 b, s16 c) {
    CsBounce *p;
    u8 hit;
    f32 groundY;

    if (cs->data == NULL) {
        p = heapAlloc(0x10);
        cs->data = p;
        p->vy = 7.0f;
        p->angle = randomLcgNext() / 10000 % 1548 + 0x5DC;
        p->speed = randomLcgNext() / 10000 % 100 / 40.0 + 2.5;
        gCsScale = randomLcgNext() / 10000 % 100 / 500.0 + 0.14;
    }
    p = cs->data;
    groundY = gCsPosY;
    hit = collisionCheckGroundAtPoint(gCsPosX, gCsPosZ, &groundY);
    p->vy = p->vy + -0.64;
    gCsPosX += p->speed * mathSinF(p->angle);
    gCsPosZ += p->speed * mathCosF(p->angle);
    if (p->vy < -10.0f) {
        p->vy = -10.0f;
    }
    gCsPosY += p->vy;
    if (hit != 0 && gCsPosY < groundY) {
        p->vy = (0.0 - p->vy) * 0.7;
        gCsPosY = groundY;
    }
}


void csCmdPeriodicNodeEffect(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 idx;

    if (gFrameCounter % c == 0) {
        idx = randomLcgNext() / 10000 % b + 1;
        effectSetColor(0xFF, 0xFF, 0xFF, 0x64);
        effectSetSpeed(-0x78);
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetDepth(1);
        effectSetFrameDelay(3);
        effectCreateAtModelNode(&sEffectSparkConfig, 1.5f, csId, idx, EFFECT_ANCHOR_NONE);
    }
}

void csPeriodicPointEffect(s32 a, s32 b, u32 c) {
    s32 idx;
    TargetVec3f *p;

    if (gFrameCounter % c == 0) {
        idx = randomLcgNext() / 10000 % b;
        effectSetColor(0xFF, 0xFF, 0xFF, 0x64);
        effectSetSpeed(-0x78);
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetDepth(1);
        effectSetFrameDelay(3);
        p = *gMinecartTrackPoints + idx;
        effectCreateAtPosition(&sEffectSparkConfig, 1.5f, p->x, p->y, p->z);
    }
}

void csCmdBobbingLights(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 *ang;
    f32 fy;

    if (cs->data == NULL) {
        ang = heapAlloc(2);
        cs->data = ang;
        *ang = 0;
    }
    ang = cs->data;
    // Each light bobs between the heights of two neighbouring track-1 points, blend 0..1 from the sine.
    fy = gMinecartTrackPoints[1][0].y + (gMinecartTrackPoints[1][1].y - gMinecartTrackPoints[1][0].y) * (mathSinF(*ang) * 0.5 + 0.5);
    lightSetRadius(0x5DC);
    lightAdd(gMinecartTrackPoints[1][0].x, fy, gMinecartTrackPoints[1][0].z, 0.0f, 0.0f, 0.0f, 500.0f, LIGHT_POINT, 0xFF, 0xFF, 0xFF);
    fy = gMinecartTrackPoints[1][2].y + (gMinecartTrackPoints[1][3].y - gMinecartTrackPoints[1][2].y) * (mathSinF(*ang + 0x514) * 0.5 + 0.5);
    lightSetRadius(0x5DC);
    lightAdd(gMinecartTrackPoints[1][2].x, fy, gMinecartTrackPoints[1][2].z, 0.0f, 0.0f, 0.0f, 500.0f, LIGHT_POINT, 0xFF, 0xFF, 0xFF);
    fy = gMinecartTrackPoints[1][4].y + (gMinecartTrackPoints[1][5].y - gMinecartTrackPoints[1][4].y) * (mathSinF(*ang + 0xA28) * 0.5 + 0.5);
    lightSetRadius(0x5DC);
    lightAdd(gMinecartTrackPoints[1][4].x, fy, gMinecartTrackPoints[1][4].z, 0.0f, 0.0f, 0.0f, 500.0f, LIGHT_POINT, 0xFF, 0xFF, 0xFF);
    *ang += 0x32;
}

void csCmdPeriodicPointEffect(CsState *cs, s16 csId, s16 b, s16 c) {
    csPeriodicPointEffect(0, b, c);
}

typedef struct CsCursor {
    /* 0x0 */ s32 timer;
    /* 0x4 */ s32 idx;
} CsCursor;
extern EffectGridAsset gEffectSpriteBurstOrange;

void csCmdPointCycleEffect(CsState *cs, s16 csId, s16 b, s16 c) {
    CsCursor *st;
    s32 idx;
    s32 x;
    s32 y;
    s32 z;

    if (cs->data == NULL) {
        st = heapAlloc(8);
        cs->data = st;
        st->timer = 0;
        st->idx = 0;
    }
    st = cs->data;
    if (st->timer == 0) {
        s32 len = gMinecartTrackPoints[1] - gMinecartTrackPoints[0];
        idx = ++st->idx;
        if (len == idx) {
            st->idx = 0;
            idx = 0;
        }
        x = (*gMinecartTrackPoints)[idx].x;
        y = (*gMinecartTrackPoints)[idx].y;
        z = (*gMinecartTrackPoints)[idx].z;
        effectSetFrameDelay(2);
        effectSetDepth(1);
        effectSetSpeed(0);
        effectSetCallback(timedLightPulse);
        effectCreateAtPosition(&gEffectSpriteBurstOrange, 0.667f, x, y + 10, z);
        st->timer = 0x19;
    }
    st->timer--;
}


void csCmdTagBarrelSpawnSmokeAndPuffs(CsState *cs, s16 csId, s16 b, s16 c) {
    ModelSlot *slot = &gModelSlots[hashTableLookup(csId)];
    tagBarrelSpawnSmokeAndPuffs(slot->x, slot->y, slot->z, slot->scale, 0, 1);
}

extern EffectGridAsset gEffectSpriteStarBurst;
extern EffectGridAsset gEffectSpriteBarrelDebrisDark;
extern EffectGridAsset gEffectSpriteBarrelDebrisLight;
extern EffectGridAsset gEffectSpriteBarrelDebrisPlank;

void csCmdSpawnBurstAtNodeOrPos(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;
    s32 r;
    s32 pad;
    f32 x;
    f32 y;
    f32 z;

    if (b == 1) {
        modelSlotGetNodePos(csId, 1, c, &x, &y, &z);
    } else {
        x = gCsPosX;
        y = gCsPosY;
        z = gCsPosZ;
    }
    effectSetDepth(0);
    effectSetDuration(1);
    effectSetSpeed(0x100C8);
    effectSetCallback(effectLightPulseOscillate);
    effectCreateAtPosition(&gEffectSpriteStarBurst, 1.5f, x, y, z);
    for (i = 0; i != 7; i++) {
        r = (s32)(randomLcgNext() / 10000) % 3;
        effectSetDepth(1);
        effectSetDuration(10);
        effectSetCallback(effectTumbleBounceUpdate);
        effectSetFrameDelay(2);
        effectSetSpeed(7);
        switch (r) { // NUMERIC: random variant pick
            case 0:
                effectCreateAtPosition(&gEffectSpriteBarrelDebrisDark, 0.5f, x, y, z);
                break;
            case 1:
                effectCreateAtPosition(&gEffectSpriteBarrelDebrisLight, 0.5f, x, y, z);
                break;
            case 2:
                effectCreateAtPosition(&gEffectSpriteBarrelDebrisPlank, 0.5f, x, y, z);
                break;
        }
    }
}


void csCmdPeriodicEffectPair(CsState *cs, s16 csId, s16 b, s16 c) {
    if ((gFrameCounter % 5) == 0) {
        effectSetSpeed(-0x78);
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetDepth(1);
        effectSetFrameDelay(3);
        effectSetColor(0xFF, 0xFF, 0xFF, 0x96);
        effectCreateAtModelNode(&sEffectSparkConfig, 1.0f, csId, 1, EFFECT_ANCHOR_NONE);
        effectSetSpeed(-0x78);
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetDepth(1);
        effectSetFrameDelay(3);
        effectSetColor(0xFF, 0xFF, 0xFF, 0x96);
        effectCreateAtModelNode(&sEffectSparkConfig, 1.0f, csId, 2, EFFECT_ANCHOR_NONE);
    }
}

extern EffectGridAsset gEffectSpriteFlame;

void csCmdLightPulse(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 *q;
    f32 t;
    f32 f;

    if (cs->data == NULL) {
        q = heapAlloc(8);
        cs->data = q;
    }
    q = cs->data;
    if (b == 1) {
        *q = 0;
    }
    t = (f32)(70 - *q) / 70.0f;
    (*q)++;
    if (t > 0.5) {
        f = 1.0 - 2.0 * (t - 0.5);
    } else {
        f = 2.0 * t;
    }
    lightAdd(gCsPosX, gCsPosY, gCsPosZ, 0.0f, 0.0f, 0.0f, 200.0f * f, LIGHT_POINT, 0xFF,
             (u32)((-80.0f * f) + 255.0f), (u32)((-205.0f * f) + 255.0f));
    if (t > 0.6 && (gFrameCounter % 6) == 0) {
        effectSetDuration(2);
        effectSetDepth(1);
        effectSetSpeed(-0x190);
        effectSetColor(0xFF, 0xFF, 0xFF, 1);
        effectSetCallback(effectFadeInSinkUpdate);
        effectCreateAtPosition(&gEffectSpriteFlame, 1.2f, gCsPosX, gCsPosY + 30.0, gCsPosZ);
    }
    if (t < 0.1) {
        cs->stateBytes[1] = 1;
    }
}

extern void *gPuffSprites[];

void csCmdSpawnEffectsAtPos(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 i;

    for (i = 0; i < 30; i++) {
        effectSetDepth(1);
        effectSetDuration(1);
        effectSetCallback(effectBurstParticleUpdate);
        effectSetStartDelay(i / 7);
        effectCreateAtPosition(gPuffSprites[i % 3], 1.4f, gCsPosX, gCsPosY, gCsPosZ);
    }
}

enum CsPeriodicSfxPhase {
    CS_PERIODIC_SFX_WINDUP = 0,
    CS_PERIODIC_SFX_LOOP = 1,
    CS_PERIODIC_SFX_DONE = 4
};

typedef struct {
    u32 phase;
    s32 frame;
    s32 ticks;
} CsSfxState;



void csCmdPeriodicSfxAlloc(CsState *cs, s16 csId, s16 b, s16 c) {
    CsSfxState *q;

    if (cs->data == NULL) {
        q = heapAlloc(0xC);
        cs->data = q;
        q->phase = CS_PERIODIC_SFX_WINDUP;
        q->frame = 0;
    }
    q = cs->data;
    switch (q->phase) {
        case CS_PERIODIC_SFX_WINDUP:
            q->frame++;
            if (q->frame == 4) {
                q->ticks = 0;
                q->phase++;
                if (cs->sfxSources[0] < 0) {
                    cs->sfxSources[0] = sfxSlotAllocateSource(csId, 0x12C, 0x3C, 1, 0x64, 1.0f, 0);
                }
            }
            break;
        case CS_PERIODIC_SFX_LOOP:
            q->frame++;
            if (q->frame == 7) {
                q->frame = 4;
                q->ticks++;
                if (q->ticks == 0x1E) {
                    q->ticks = 0;
                    q->phase++;
                    if (cs->sfxSources[0] >= 0) {
                        sfxSlotFreeSource(cs->sfxSources[0]);
                        cs->sfxSources[0] = -1;
                    }
                    sfxPlayFromTargetSlot(csId, 0x74, 0xFF, 0x7F, 0, 0x50, 0.3f);
                }
            }
            break;
        case 2:
            q->frame = 7;
            q->ticks++;
            if (q->ticks == 0x28) {
                q->ticks = 0;
                q->phase++;
                sfxPlayFromTargetSlot(csId, 0x74, 0xFF, 0x7F, 0, 0x50, 0.3f);
            }
            break;
        case 3:
            q->frame = 8;
            q->ticks++;
            if (q->ticks == 0x28) {
                q->ticks = 0;
                q->phase++;
                sfxPlayFromTargetSlot(csId, 0x75, 0xFF, 0x7F, 0, 0x50, 0.3f);
            }
            break;
        case CS_PERIODIC_SFX_DONE:
            q->frame = 9;
            break;
        default: // ORIG: the bound check branches to its own block 0x1708 (q->frame reload lw a2,4(v1)) before the join 0x170c
            break;
    }
    modelSlotSetNodeFrame(csId, 1, q->frame, 0);
}

s16 gCsSpotLightRed = 0xFF;
s16 gCsSpotLightGreen = 0;
s16 gCsSpotLightBlue = 0;

void csCmdNodeSpotLight(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 x1;
    f32 x0;
    f32 y1;
    f32 y0;
    f32 z1;
    f32 z0;

    modelSlotGetNodePos(csId, 1, 1, &x0, &y0, &z0);
    modelSlotGetNodePos(csId, 1, 2, &x1, &y1, &z1);
    lightAdd(x0, y0, z0, x1, y1, z1, 0.0f, LIGHT_SPOT, gCsSpotLightRed, gCsSpotLightGreen, gCsSpotLightBlue);
}


typedef struct CsFlicker {
    /* 0x0 */ s32 timer;
    /* 0x4 */ f32 red;
    /* 0x8 */ f32 green;
    /* 0xC */ f32 blue;
} CsFlicker;

extern u8 gGameMode;
f32 gCsStormRainRange = 900.0f;
extern u8 gAmbientAudioLevels[];
extern u8 gAmbientIndoors;
extern f32 gAmbientNearestPan;
extern f32 gAmbientNearestFx;
extern f32 gAmbientNearestDist;


void csCmdStormLightningRain(CsState *cs, s16 csId, s16 b, s16 c) {
    CsFlicker *f;
    f32 dist;
    f32 fade;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 ex;
    f32 ey;
    f32 ez;
    PlayerState *ps;

    ps = gPrimaryPlayerActor->customState;
    if (!(ps->stateFlags & 0x20000000)) {
        if (cs->data == NULL) {
            f = heapAlloc(0x10);
            cs->data = f;
            f->timer = 0;
            f->red = 0.0f;
            f->green = 0.0f;
            f->blue = 0.0f;
        }
        f = cs->data;
        dz = gPlayerSlots->camZ - gCsPosZ;
        dx = gPlayerSlots->camX - gCsPosX;
        dy = gPlayerSlots->camY - gCsPosY;
        dist = sqrtf(dz * dz + (dx * dx + dy * dy));
        if (gPlayerSlots->camChunk == 0xE && gGameMode != GAME_MODE_CAM_PATH) {
            fade = 1.0f;
        } else if (gPlayerSlots->camChunk == 7) {
            fade = 0.0f;
        } else {
            ex = gCsPosX - 1714.0f;
            ey = gCsPosY - 226.0f;
            ez = gCsPosZ - 3410.0f;
            dist -= sqrtf(ex * ex + ey * ey + ez * ez);
            if (dist < 0.0) {
                dist = 0.0f;
            }
            if (dist > 600.0f) {
                fade = 0.0f;
            } else {
                fade = 1.0 - dist / 600.0f;
            }
        }
        if (gPlayerSlots->camChunk == 0xE || (gPlayerSlots->camChunk == 0xB && dist < gCsStormRainRange)) {
            weatherSpawnRain(2.9f, -0x1E, fade, 0xE, fade < 0.05 ? 0.05 : fade);
        } else {
            gAmbientAudioLevels[0] = 0;
        }
        if ((randomNonNegative() >> 15) % 50 == 15) {
            f->timer = 0x28;
        }
        if (f->timer != 0) {
            f->timer--;
            if ((randomNonNegative() >> 15) % 10 == 5) {
                if (dist < 2200.0f) {
                    if (gAmbientIndoors != 0) {
                        if (gAmbientNearestDist < 600.0f) {
                            sfxPlayOnFreeSlot(0x9C, ((fade * 32767.0f * 60.0f / 255.0f) * (600.0 - gAmbientNearestDist)) / 1000.0, gAmbientNearestPan, 0.8f, 0x1E, gAmbientNearestFx);
                        }
                    } else {
                        sfxPlayWithRandomPan(0x9C, fade * 60.0f, 0x7F, 0x1E, (randomNonNegative() >> 15) % 3);
                    }
                }
                f->red = 1.0f;
                f->green = 1.0f;
                f->blue = 1.0f;
            }
        }
        f->red = (0.4 - f->red) * 0.2 + f->red;
        f->green = (0.3 - f->green) * 0.2 + f->green;
        f->blue = (0.3 - f->blue) * 0.2 + f->blue;
        lightSetColor(f->red, f->green, f->blue, 0xE);
    }
}

extern EffectGridAsset gEffectSpriteBlast;

void csCmdSpawnEffectAtNode(CsState *cs, s16 csId, s16 b, s16 c) {
    effectSetFrameDelay(2);
    effectSetDepth(1);
    effectCreateAtModelNode(&gEffectSpriteBlast, 1.5f, csId, b, EFFECT_ANCHOR_MODEL_NODE);
}



void csSplineLightStep(f32 *cursor, s16 path, s16 count, f32 step) {
    f32 frac;
    s32 i;
    u8 idx[4];
    f32 px;
    f32 py;
    f32 p0;
    f32 p1;
    f32 p2;
    f32 p3;
    *cursor -= step;
    if (*cursor < 0.0f) {
        *cursor = count;
    }
    i = *cursor;
    frac = *cursor - i;
    idx[0] = i - 1 < 0 ? 0 : i - 1;
    idx[1] = i;
    idx[2] = i + 1 >= count ? count - 1 : i + 1;
    idx[3] = i + 2 >= count ? count - 1 : i + 2;
    p0 = gMinecartTrackPoints[path][idx[0]].x;
    p1 = gMinecartTrackPoints[path][idx[1]].x;
    p2 = gMinecartTrackPoints[path][idx[2]].x;
    p3 = gMinecartTrackPoints[path][idx[3]].x;
    px = splineEvalCubic(frac, p0, p1, p2, p3);
    p0 = gMinecartTrackPoints[path][idx[0]].y;
    p1 = gMinecartTrackPoints[path][idx[1]].y;
    p2 = gMinecartTrackPoints[path][idx[2]].y;
    p3 = gMinecartTrackPoints[path][idx[3]].y;
    py = splineEvalCubic(frac, p0, p1, p2, p3);
    p0 = gMinecartTrackPoints[path][idx[0]].z;
    p1 = gMinecartTrackPoints[path][idx[1]].z;
    p2 = gMinecartTrackPoints[path][idx[2]].z;
    p3 = gMinecartTrackPoints[path][idx[3]].z;
    lightAdd(px, py, splineEvalCubic(frac, p0, p1, p2, p3), 0.0f, 0.0f, 0.0f, 250.0f, LIGHT_POINT, 0xFF, 0xFF, 0xFF);
}

void csCmdSplineLights(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 *p;

    if (cs->data == NULL) {
        p = heapAlloc(8);
        cs->data = p;
        p[0] = 0.0f;
        p[1] = 0.0f;
    }
    p = cs->data;
    csSplineLightStep(p, 2, 0x16, 1.0f);
    csSplineLightStep(p + 1, 4, 0x18, 0.8f);
}

f32 gCsSpotLightInnerAngle = 20.0f;
f32 gCsSpotLightOuterAngle = 35.0f;

void csCmdNodeSpotLightFov(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 x2;
    f32 x1;
    f32 y2;
    f32 y1;
    f32 z2;
    f32 z1;

    modelSlotGetNodePos(csId, 1, 1, &x1, &y1, &z1);
    modelSlotGetNodePos(csId, 1, 2, &x2, &y2, &z2);
    lightSetFovAngles(gCsSpotLightInnerAngle, gCsSpotLightOuterAngle);
    lightAdd(x1, y1, z1, x2, y2, z2, 0.0f, LIGHT_SPOT, gCsSpotLightRed, gCsSpotLightGreen, gCsSpotLightBlue);
}


void csCmdSpawnRandomEffectAtPos(CsState *cs, s16 csId, s16 b, s16 c) {
    effectSetDuration(-1);
    effectSetCallback(effectTimerCountdownAlphaUpdate);
    effectSetSpeed(0x50);
    effectCreateAtPosition(gPuffSprites[(randomNonNegative() >> 15) % 1000 % 3], 0.5f, gCsPosX, gCsPosY, gCsPosZ);
}

extern EffectGridAsset gEffectSpriteGlintYellow;

void csCmdRandomPointEffects(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 sel;

    if (randomLcgNext() / 10000 % b == 0) {
        sel = randomLcgNext() / 10000 % c;
        effectSetFrameDelay(2);
        effectSetSpeed(0x10064);
        effectSetCallback(effectLightFlickerDecay);
        effectSetColor(0xFF, 0xFF, 0xFF, 0xFF);
        effectCreateAtPosition(&gEffectSpriteGlintYellow, 1.2f, gMinecartTrackPoints[0][sel].x, gMinecartTrackPoints[0][sel].y, gMinecartTrackPoints[0][sel].z);
    }
    if (randomLcgNext() / 10000 % b == 0) {
        sel = randomLcgNext() / 10000 % c;
        effectSetFrameDelay(2);
        effectSetSpeed(0x10064);
        effectSetCallback(effectLightFlickerDecay);
        effectSetColor(0xFF, 0xFF, 0xFF, 0xFF);
        effectCreateAtPosition(&gEffectSpriteGlintYellow, 1.2f, gMinecartTrackPoints[1][sel].x, gMinecartTrackPoints[1][sel].y, gMinecartTrackPoints[1][sel].z);
    }
}

f32 gCsDripScale = 0.3f;
u8 gCsDripColor[4] = { 0, 0, 0, 0x96 };
extern EffectGridAsset gEffectSpriteWaterDrip;

void csCmdGroundPointEffect(CsState *cs, s16 csId, s16 b, s16 c) {
    u32 idx;
    f32 y;

    if ((randomLcgNext() / 10000U) % 10U == 0) {
        idx = (randomLcgNext() / 10000U) % c;
        y = gMinecartTrackPoints[b][idx].y;
        if (collisionCheckGroundAtPoint(gMinecartTrackPoints[b][idx].x, gMinecartTrackPoints[b][idx].z, &y)) {
            effectSetSpeed(y + 2.0);
            effectSetCallback(effectFallUpdate);
            effectSetDuration(-1);
            effectSetDepth(1);
            effectSetColor(0xFF, 0xFF, 0xFF, gCsDripColor[3]);
            effectCreateAtPosition(&gEffectSpriteWaterDrip, gCsDripScale, gMinecartTrackPoints[b][idx].x, gMinecartTrackPoints[b][idx].y,
                          gMinecartTrackPoints[b][idx].z);
        }
    }
}

extern EffectGridAsset gEffectSpriteStrawTuft;
extern EffectGridAsset gEffectSpriteStrawBundle;
extern EffectGridAsset D_80720E74;
extern EffectGridAsset gEffectSpriteStrawWisp;

void csCmdSpawnMultiRingParticles(CsState *cs, s16 csId, s16 b, s16 c) {
    u32 pad0;
    u32 pad1;
    u32 pad2;
    EffectGridAsset *p;
    s32 i;
    s32 sel;
    f32 x;
    f32 z;
    f32 scale;

    for (i = 0; i < 20; i++) {
        sel = (s32)(randomLcgNext() / 10000U) % 4;
        effectSetDepth(1);
        effectSetDuration(0x3C);
        effectSetCallback(effectTumbleBounceUpdate);
        effectSetFrameDelay(2);
        effectSetSpeed(2);
        switch (sel) { // NUMERIC: random variant pick
            case 0:
                p = &gEffectSpriteStrawTuft;
                break;
            case 1:
                p = &gEffectSpriteStrawBundle;
                break;
            case 2:
                p = &D_80720E74;
                break;
            case 3:
                p = &gEffectSpriteStrawWisp;
                break;
        }
        effectCreateAtPosition(p, 0.5f, gCsPosX, gCsPosY, gCsPosZ);
    }
    for (i = 0; i != 6; i++) {
        x = (f32)((randomLcgNext() / 1000U) % 150U) - 75.0;
        z = (f32)((randomLcgNext() / 1000U) % 150U) - 75.0;
        scale = (f32)((randomLcgNext() / 1000U) % 50U - 25.0) / 50.0;
        if (i == 0) {
            effectSetSpeed(0x100FA);
            effectSetCallback(effectLightPulseOscillate);
        } else {
            effectSetSpeed(-0xAA);
            effectSetCallback(effectSinkBySpeedUpdate);
        }
        effectSetDepth(1);
        effectSetFrameDelay(3);
        effectSetColor(0xFF, 0xFF, 0xFF, 0x64);
        effectCreateAtPosition(&sEffectSparkConfig, scale + 3.5, gCsPosX + x, gCsPosY + 30.0, gCsPosZ + z);
    }
}


void csCmdChanceNodeEffect(CsState *cs, s16 csId, s16 b, s16 c) {
    u32 node;

    if ((randomLcgNext() / 10000U) % b == 0) {
        node = (randomLcgNext() / 10000U) % c;
        effectSetFrameDelay(2);
        effectSetSpeed(0x10064);
        effectSetCallback(effectLightFlickerDecay);
        effectSetColor(0xFF, 0xFF, 0xFF, 0xFF);
        effectSetDepth(1);
        effectCreateAtModelNode(&gEffectSpriteGlintYellow, 0.5f, csId, node + 1, EFFECT_ANCHOR_NONE);
    }
}

typedef struct CsFloatPair {
    f32 a;
    f32 b;
} CsFloatPair;

extern EffectGridAsset gEffectSpriteGlintBlue;

void csCmdInterpolateFloatPair(CsState *cs, s16 csId, s16 b, s16 c) {
    u32 idx;
    CsFloatPair *p;
    f32 f;

    if (cs->data == NULL && c != 0) {
        p = heapAlloc(8);
        cs->data = p;
        p->a = 0.0f;
        p->b = 0.0f;
    }
    p = cs->data;

    idx = (randomLcgNext() / 10000U) % b;
    effectSetDepth(1);
    effectSetFrameDelay(3);
    effectSetSpeed(3);
    effectSetCallback(effectLightGrowShrinkUpdate);
    effectSetMaxDistance(0x7D0);
    effectCreateAtPosition(&gEffectSpriteGlintBlue, 2.5f, (*gMinecartTrackPoints)[idx].x, (*gMinecartTrackPoints)[idx].y, (*gMinecartTrackPoints)[idx].z);
    if (c != 0) {
        if (gPrimaryPlayerActor->state == PLAYER_STATE_LAUNCH_WAIT) {
            p->a = gPrimaryPlayerActor->y;
        }
        f = gPrimaryPlayerActor->y;
        if ((p->a - f > 200.0 || f < 10.0f) && p->b == 0.0) {
            mapSaveSlotAndTransition(MAP_CRYSTAL_CAVES, 0x1C, 0, 0);
            p->b = 1.0f;
        }
    }
}


extern f32 gCsRotY;

void csCmdPeriodicIntervalEffects(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 angle;
    s16 dist;
    s32 r1;
    s32 r2;
    f32 s;
    f32 d;

    if (gFrameCounter % b == 0) {
        r1 = randomNonNegative() >> 15;
        angle = r1 % 2048 + (gCsRotY * 4096.0f / 360.0f - 1024.0f);
        r2 = randomNonNegative() >> 15;
        dist = r2 % 32767 % 6 + 15;
        effectSetSpeed(-0x32 - (randomNonNegative() >> 15) % 80);
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetDepth(1);
        effectSetFrameDelay(2);
        s = mathSinF(angle);
        d = dist;
        effectCreateAtPosition(&sEffectSparkConfig, 1.0f, s * d + gCsPosX, gCsPosY + 50.0f, mathCosF(angle) * d + gCsPosZ);
    }
}

void csCmdSpawnEffectsAtNodeRange(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 i;

    for (i = 0; i < b; i++) {
        effectSetSpeed(-0x96 - ((randomNonNegative() >> 15) % 80));
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetDepth(1);
        effectSetFrameDelay(2);
        effectCreateAtModelNode(&sEffectSparkConfig, 1.0f, csId, i + 1, EFFECT_ANCHOR_NONE);
    }
}


void csCmdPeriodicSfx(CsState *cs, s16 csId, s16 b, s16 c) {
    if ((0x243 - cs->timers[0]) % 60 == 0) {
        sfxPlayFromTargetSlot(csId, 0x38, 0xFF, 0x7F, 0, 0x3C, 0.0f);
    }
}


void csCmdNodeTargetLights(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 x;
    f32 y;
    f32 z;

    modelSlotGetNodePos(csId, 1, 1, &x, &y, &z);
    lightSetRadius(0x9C4);
    lightSetTargetId(9);
    lightSetFlags(2);
    lightAdd(x, y, z, 0.0f, 0.0f, 0.0f, 600.0f, LIGHT_POINT, 0xFF, 0xFF, 0xFF);
    lightSetRadius(0x9C4);
    lightSetTargetId(0xA);
    lightSetFlags(2);
    lightAdd(x, y, z, 0.0f, 0.0f, 0.0f, 600.0f, LIGHT_POINT, 0xFF, 0xFF, 0xFF);
}

void csCmdExtraObjectAttach(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 *p;
    PlayerState *ps;
    Actor *cam;
    CamState *camState;
    u8 near = 0;

    if (cs->data == NULL) {
        p = heapAlloc(4);
        cs->data = p;
        *p = 1;
    }
    p = cs->data;
    ps = gPlayerSlots->actor->customState;
    cam = ps->camActor;
    camState = cam->customState;
    if (camState->hasWater != 0 && gPlayerSlots->camY < camState->waterY + 3.0f) {
        near = 1;
    }
    if (*p != 0 && near == 0) {
        if (b == 9) {
            mapChunkEffectSetFlag(9, 4, 1, 0);
            mapChunkEffectSetFlag(9, 5, 1, 0);
            mapChunkEffectSetFlag(9, 6, 1, 0);
        } else {
            mapChunkEffectSetFlag(0xF, 0xF, 1, 0);
            mapChunkEffectSetFlag(0xE, 0x11, 1, 0);
            mapChunkEffectSetFlag(0xD, 0x13, 1, 0);
            mapChunkEffectSetFlag(0xC, 0x15, 1, 0);
        }
        *p = 0;
    }
    if (*p == 0 && near != 0) {
        if (b == 9) {
            mapChunkEffectSetFlag(9, 4, 1, 1);
            mapChunkEffectSetFlag(9, 5, 1, 1);
            mapChunkEffectSetFlag(9, 6, 1, 1);
        } else {
            mapChunkEffectSetFlag(0xF, 0xF, 1, 1);
            mapChunkEffectSetFlag(0xE, 0x11, 1, 1);
            mapChunkEffectSetFlag(0xD, 0x13, 1, 1);
            mapChunkEffectSetFlag(0xC, 0x15, 1, 1);
        }
        *p = 1;
    }
}

extern EffectGridAsset gEffectSpriteCloud;

void csCmdPeriodicProximityEffects(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 scale = 0.0f;
    s32 i;

    if (!(gFrameCounter & 0xF)) {
        for (i = 1; i != 0xB; i++) {
            effectSetDepth(1);
            effectSetFrameDelay(2);
            effectSetCallback(effectProximityFadeUpdate);
            effectSetSpeed(0x2BC);
            effectSetMaxDistance(0x2BC);
            effectCreateAtModelNode(&gEffectSpriteCloud, scale + 1.1, csId, i, EFFECT_ANCHOR_MODEL_NODE);
            scale += 0.05;
        }
    }
}

typedef struct CsPointHitState {
    /* 0x00 */ s32 idx;
    /* 0x04 */ s32 timer;
    /* 0x08 */ s32 active;
    /* 0x0C */ s32 delay;
    /* 0x10 */ s32 count;
    /* 0x14 */ s32 introWave;
    /* 0x18 */ s32 stopped;
    /* 0x1C */ s32 countingDown;
} CsPointHitState;


f32 gCsTrackPointProximityRadius = 700.0f;
s32 gCsDropWaveInterval = 0x320;
s32 gCsDropWaveCount = 0xA;
s32 gCsDropWaveDelay = 0x14;
s32 gCsDropHeight = 0xC8;
f32 gCsDropScale = 0.5f;
u8 gCsTrackGlintDisabled = 0;
s32 gCsDropSpread = 0x50;
s32 gCsDropFirstWaveCount = 0x28;
s32 gCsDropFirstWaveDelay = 3;
f32 D_80748118 = 80.0f;

void csCmdPointHitEffectSpawn(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 start;
    u8 hit;
    CsPointHitState *p;
    s32 pad0;
    f32 t;
    s32 pad1;
    Actor *a;
    u8 ok;
    s32 pad2;
    s32 s;
    f32 u;
    s32 pad3[2];
    f32 vec[3];

    hit = 0;
    if (cs->data == NULL) {
        p = heapAlloc(0x1C);
        cs->data = p;
        p->idx = 0;
        p->timer = gCsDropWaveInterval;
        p->active = 0;
        p->delay = 0;
        p->count = 0;
        p->introWave = 0;
        p->stopped = 0;
        p->countingDown = 0;
    }
    p = cs->data;
    if (b == 0) {
        if (gCsTrackGlintDisabled != 0) {
            return;
        }
        if (p->active != 0 && p->introWave == 0) {
            return;
        }
        start = p->idx;
        p->idx++;
        if (p->idx == 0x36) {
            p->idx = 0;
        }
        while (!hit && start != p->idx) {
            if (sqrtf((gPlayerSlots->camX - gMinecartTrackPoints[0][p->idx].x) * (gPlayerSlots->camX - gMinecartTrackPoints[0][p->idx].x) + (gPlayerSlots->camY - gMinecartTrackPoints[0][p->idx].y) * (gPlayerSlots->camY - gMinecartTrackPoints[0][p->idx].y) +
                      (gPlayerSlots->camZ - gMinecartTrackPoints[0][p->idx].z) * (gPlayerSlots->camZ - gMinecartTrackPoints[0][p->idx].z)) < gCsTrackPointProximityRadius) {
                effectSetDepth(1);
                effectSetFrameDelay(3);
                effectSetSpeed(0);
                effectSetCallback(effectLightGrowShrinkUpdate);
                effectSetMaxDistance(0x320);
                effectCreateAtPosition(&gEffectSpriteGlintBlue, 2.5f, gMinecartTrackPoints[0][p->idx].x, gMinecartTrackPoints[0][p->idx].y, gMinecartTrackPoints[0][p->idx].z);
                hit = 1;
            } else {
                p->idx++;
                if (p->idx == 0x36) {
                    p->idx = 0;
                }
            }
        }
        return;
    }
    if ((~gGlobalPauseFlags & 0x10) || gPrimaryPlayerActor->state == 0x63) {
        if (p->timer < 200) {
            p->timer = gCsDropWaveInterval;
        }
        sfxStopChannel(0x54, 0);
        p->active = 0;
        return;
    }
    if (p->active != 0) {
        if (p->delay == 0) {
            if (p->introWave != 0) {
                t = (randomNonNegative() >> 15) % 800 - 400.0;
                u = (randomNonNegative() >> 15) % 800 - 400.0;
                actorListSpawnNodeEntry(0x5C, 1820.0f + t, 500.0f, 3614.0f + u, 0, gCsDropScale, 0, vec);
            } else {
                t = (randomNonNegative() >> 15) % gCsDropSpread - gCsDropSpread * 0.5;
                u = (randomNonNegative() >> 15) % gCsDropSpread - gCsDropSpread * 0.5;
                actorListSpawnNodeEntry(0x5C, gPrimaryPlayerActor->x + t, gPrimaryPlayerActor->y + gCsDropHeight, gPrimaryPlayerActor->z + u, 0, gCsDropScale, 0, vec);
            }
            if (p->introWave) {
                p->delay = gCsDropFirstWaveDelay;
            } else {
                p->delay = gCsDropWaveDelay;
            }
            p->count--;
            if (p->count == 0) {
                if (flagGet(0x12B, 0) == 0) {
                    p->timer = 0x50;
                } else {
                    p->timer = gCsDropWaveInterval;
                    sfxStopChannel(0x54, 0);
                }
                p->active = 0;
                p->introWave = 0;
                flagSet(0x12B, 1, 0);
            }
        } else {
            p->delay--;
        }
        if (p->introWave != 0) {
            return;
        }
        if (gPrimaryPlayerActor->state == 0x63) {
            return;
        }
        s = gPrimaryPlayerActor->chunkIndex;
        if (s == 0 || s == 7 || s == 2 || s == 3) {
            sfxStopChannel(0x54, 0);
            p->timer = gCsDropWaveInterval;
            p->active = 0;
        }
    } else {
        if (p->stopped == 0 && flagGet(0x12C, 0)) {
            p->stopped = 1;
        }
        if (gPrimaryPlayerActor->chunkIndex == 0xD) {
            ok = 0;
            a = spawnNodeActivate(0x1F, 0);
            if (a != NULL && a->state == 0x27 && a->sub4->animId == 0x362 && a->subState == 2) {
                p->timer = 0x65;
                ok = 1;
            }
        } else {
            ok = 1;
        }
        if (ok == 0 && p->countingDown == 0) {
            return;
        }
        if (p->stopped != 0) {
            return;
        }
        s = gPrimaryPlayerActor->chunkIndex;
        if (s == 0) {
            return;
        }
        if (s == 7 || s == 2 || s == 3) {
            return;
        }
        p->countingDown = 1;
        p->timer--;
        if (p->timer == 0x64) {
            if (flagGet(0x12C, 0) == 0) {
                sfxAllocateChannel(0x54, 1.0f);
            }
        }
        if (p->timer == 0x32) {
            if (flagGet(0x12B, 0) == 0) {
                camStartPath(0, 0x17, 1);
                p->introWave = 1;
            }
        }
        if (p->timer == 0) {
            p->active = 1;
            p->countingDown = 0;
            p->count = p->introWave ? gCsDropFirstWaveCount : gCsDropWaveCount;
            p->delay = 0;
        }
    }
}


void csCmdPlayerProximityPointCheck(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 *p;
    s32 cnt;
    s32 start;
    s32 hit;
    PlayerStruct *pl;
    f32 dx;
    f32 dy;
    f32 dz;

    hit = 0;
    if (cs->data == NULL) {
        p = heapAlloc(4);
        cs->data = p;
        *p = 0;
    }
    p = cs->data;
    start = *p;
    cnt = gMinecartTrackPoints[1] - gMinecartTrackPoints[0];
    (*p)++;
    if (*p == cnt) {
        *p = 0;
    }
    while (hit == 0 && start != *p) {
        pl = gPlayerSlots;
        dz = pl->camZ - gMinecartTrackPoints[0][*p].z;
        dx = pl->camX - gMinecartTrackPoints[0][*p].x;
        dy = pl->camY - gMinecartTrackPoints[0][*p].y;
        if (sqrtf(dz * dz + (dx * dx + dy * dy)) < gCsTrackPointProximityRadius) {
            hit = 1;
            effectSetDepth(1);
            effectSetFrameDelay(3);
            effectSetSpeed(0);
            effectSetCallback(effectLightGrowShrinkUpdate);
            effectSetMaxDistance(0x320);
            effectCreateAtPosition(&gEffectSpriteGlintBlue, 2.5f, gMinecartTrackPoints[0][*p].x, gMinecartTrackPoints[0][*p].y, gMinecartTrackPoints[0][*p].z);
        } else {
            (*p)++;
            if (*p == cnt) {
                *p = 0;
            }
        }
    }
}

f32 gCsExplosionDebrisHeight = 40.0f;
f32 gCsExplosionDebrisSpeedXZBase = 600.0f;
f32 gCsExplosionDebrisSpeedYBase = 150.0f;
f32 gCsExplosionDebrisScale = 0.5f;
s32 gCsExplosionDebrisSpeedXZRange = 0x258;
s32 gCsExplosionDebrisSpeedYRange = 0x1F4;
s32 D_80748134 = 0x190;
f32 D_80748138 = 3.0f;
s32 D_8074813C = 0x64;
f32 gCsExplosionSmokeScale = 7.0f;
f32 gCsExplosionSparkScale = 1.5f;
s32 gCsExplosionSmokeCount = 0xA;
f32 gCsExplosionSparkHeight = 60.0f;
s32 gCsExplosionLightRadius = 0x1C2;
u8 D_80748154[20] = { 0, 0, 0, 2, 0, 0xC8, 0, 0, 0, 0xC8, 0, 0, 0, 0xFF, 0, 0, 0, 0xFF, 0, 0 };
extern EffectGridAsset gEffectSpriteSmokeCloud;

void csCmdSpawnDirectionalEffects(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;
    f32 fx;
    f32 fy;
    f32 fz;
    s32 pad0;
    f32 vec[3];
    f64 pad1[2];

    for (i = 0; i < gCsExplosionSmokeCount; i++) {
        fx = randomLcgNext() / 1000 % 100 - 50.0;
        fy = randomLcgNext() / 1000 % 100 - 50.0;
        fz = randomLcgNext() / 1000 % 100 - 50.0;
        effectSetStartDelay(i);
        effectSetDepth(1);
        if (i == 0) {
            effectSetSpeed(gCsExplosionLightRadius + 0x10000);
            effectSetCallback(effectLightFlickerDecay);
            effectSetFrameDelay(D_80748154[3]);
        } else {
            effectSetCallback(effectSpinBillboardingUpdate);
        }
        effectCreateAtPosition(&gEffectSpriteSmokeCloud, gCsExplosionSmokeScale, gCsPosX + fx, gCsPosY + fy, gCsPosZ + fz);
    }
    for (i = 0; i < 0xC; i++) {
        effectSetCallback(effectDecelDriftFadeUpdate);
        effectSetSpeed(i);
        effectSetDepth(1);
        effectSetColor(0x8C, 0x8C, 0x8C, 0xFF);
        effectSetFrameDelay(3);
        effectCreateAtPosition(&sEffectSparkConfig, gCsExplosionSparkScale, gCsPosX, gCsPosY + gCsExplosionSparkHeight, gCsPosZ);
    }
    for (i = 0; i != 0x1130; i += 0x190) {
        vec[0] = (randomNonNegative() >> 0xF) % gCsExplosionDebrisSpeedXZRange + gCsExplosionDebrisSpeedXZBase;
        vec[1] = i;
        vec[2] = (randomNonNegative() >> 0xF) % gCsExplosionDebrisSpeedYRange + gCsExplosionDebrisSpeedYBase;
        actorListSpawnNodeEntry(0x5A, gCsPosX, gCsPosY + gCsExplosionDebrisHeight, gCsPosZ, 0, gCsExplosionDebrisScale, 0, vec);
    }
}


void csCmdSpawnScaledSphereEffects(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 pad0;
    f32 x;
    f32 y;
    f32 z;
    f32 scale;
    s32 i;
    s32 n;
    s32 pad1[5];
    f32 vec[3];
    s32 pad2;

    if (b != 0) {
        for (i = 1; i != 7; i++) {
            modelSlotGetNodePos(csId, 1, i, &x, &y, &z);
            effectSetStartDelay(i);
            effectSetDepth(1);
            effectSetCallback(effectSpinBillboardingUpdate);
            effectSetColor(0xFF, 0xFF, 0xFF, 0x96);
            effectCreateAtPosition(&gEffectSpriteSmokeCloud, 1.5f, x, y, z);
        }
        return;
    }
    scale = 0.3f;
    n = 7;
    if (c != 0) {
        scale = 0.2f;
        n = 10;
    }
    for (i = 1; i < n; i++) {
        vec[0] = randomNonNegative() % 300 + 300;
        vec[1] = i * 0x2A8;
        vec[2] = randomNonNegative() % 500 + 150;
        if (c == 0) {
            modelSlotGetNodePos(csId, 1, i, &x, &y, &z);
            y += 10.0;
        } else {
            x = randomFloat() * 30.0 + gCsPosX - 15.0;
            y = randomFloat() * 40.0 + gCsPosY;
            z = randomFloat() * 30.0 + gCsPosZ - 15.0;
        }
        actorListSpawnNodeEntry(0x5A, x, y, z, 0, scale, 0, vec);
    }
}

void csCmdSpawnModelNodeEffects(CsState *cs, s16 csId, s16 b, s16 c) {
    effectSetSpeed(-0x78);
    effectSetCallback(effectSinkBySpeedUpdate);
    effectSetDepth(1);
    effectSetFrameDelay(3);
    effectCreateAtModelNode(&sEffectSparkConfig, 1.5f, csId, 1, EFFECT_ANCHOR_NONE);
}

void csCmdGetModelNodeAndProject(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 x;
    f32 y;
    f32 z;
    s32 r;
    s32 g;

    modelSlotGetNodePos(csId, 1, 2, &x, &y, &z);
    if (b != 0) {
        r = 0;
        g = 0;
    } else {
        r = 0xFF;
        g = 0xC8;
    }
    lightAdd(x, y, z, 0.0f, 0.0f, 0.0f, 80.0f, LIGHT_POINT, 0xFF, r, g);
}


void csCmdSpawnRandomJitterEffects(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 sc;

    for (i = 0; i != 6; i++) {
        dx = (f32)(randomLcgNext() / 1000 % 20) - 10.0;
        dy = (f32)(randomLcgNext() / 1000 % 20) - 10.0;
        dz = (f32)(randomLcgNext() / 1000 % 20) - 10.0;
        sc = randomLcgNext() / 1000 % 50 - 25.0;
        sc = sc / 50.0;
        effectSetSpeed(-0xAA);
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetDepth(1);
        effectSetFrameDelay(3);
        effectSetStartDelay(i << 1);
        effectCreateAtPosition(&sEffectSparkConfig, sc + 1.5, gCsPosX + dx, gCsPosY + dy, gCsPosZ + dz);
    }
}


void csCmdSpawnEffectAtRandomNode(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 node;
    f32 x;
    f32 y;
    f32 z;

    node = randomLcgNext() / 1000 % 10 + 1;
    effectSetSpeed(-0x28A - randomLcgNext() / 1000 % 200);
    effectSetCallback(effectSinkBySpeedUpdate);
    effectSetDepth(1);
    effectSetFrameDelay(9);
    effectSetColor(0xFF, 0xFF, 0xFF, 0x64);
    effectSetStartFrame(5);
    modelSlotGetNodePos(csId, 1, node, &x, &y, &z);
    effectCreateAtPosition(&sEffectSparkConfig, 1.5f, x, y - 70.0f, z);
}

extern EffectGridAsset gEffectSpriteBurstGreen;

void csCmdPointListEffect(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 *q;
    s32 idx;
    s32 x;
    s32 y;
    s32 z;
    TargetVec3f *p;

    q = cs->data;
    if (q == NULL) {
        q = heapAlloc(4);
        cs->data = q;
        *q = 0;
        q = cs->data;
    }
    (*q)++;
    if (*q == c) {
        *q = 0;
    }
    idx = *q;
    p = gMinecartTrackPoints[b] + idx;
    x = p->x;
    y = p->y;
    z = p->z;
    effectSetFrameDelay(2);
    effectSetDepth(1);
    effectSetColor(0xFF, 0xFF, 0xFF, 0xC8);
    effectCreateAtPosition(&gEffectSpriteBurstGreen, 1.0f, x, y + 10, z);
}

u8 gCsFallingSparkleColor[4] = { 0, 0, 0, 0x78 };
f32 gCsFallingSparkleScale = 3.0f;

void csCmdSpawnFallingSparkles(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;

    for (i = 1; i != 0xF; i++) {
        effectSetSpeed(-0x78);
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetDepth(1);
        effectSetFrameDelay(3);
        effectSetColor(0xFF, 0xFF, 0xFF, gCsFallingSparkleColor[3]);
        effectCreateAtModelNode(&sEffectSparkConfig, gCsFallingSparkleScale, csId, i, EFFECT_ANCHOR_NONE);
    }
}

extern EffectGridAsset gEffectSpritePlankRed;

void csCmdSpawnTumbleBounceRing(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;
    f32 t;

    for (i = 0; i < 12; i++) {
        effectSetDepth(1);
        effectSetDuration(0x3C);
        effectSetCallback(effectTumbleBounceUpdate);
        effectSetFrameDelay(2);
        effectSetSpeed(4);
        t = randomLcgNext() / 1000 % 80;
        effectCreateAtPosition(&gEffectSpritePlankRed, 1.0f, gCsPosX, gCsPosY + t, gCsPosZ);
    }
    for (i = 1; i != 6; i++) {
        effectSetSpeed(-0x78);
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetDepth(1);
        effectSetFrameDelay(3);
        effectSetColor(0xFF, 0xFF, 0xFF, 0x78);
        effectCreateAtModelNode(&sEffectSparkConfig, 3.0f, csId, i, EFFECT_ANCHOR_NONE);
    }
}

extern EffectGridAsset gEffectSpriteSparkleYellow;

void csCmdSpawnOrbitingPuffs(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;
    f32 y;

    y = 0.0f;
    for (i = 0; i != 6; i++) {
        effectSetStartDelay(i << 1);
        effectSetDepth(1);
        effectSetDuration(7);
        effectSetCallback(effectCircleRiseFadeUpdate);
        effectSetFrameDelay(1);
        effectSetSpeed(y);
        effectCreateAtPosition(&gEffectSpriteSparkleYellow, 0.5f, gCsPosX, gCsPosY, gCsPosZ);
        effectSetSpeed(y + 2048.0f);
        effectCreateAtPosition(&gEffectSpriteSparkleYellow, 0.5f, gCsPosX, gCsPosY, gCsPosZ);
        y += 682.0f;
    }
}

typedef struct CsBlink {
    /* 0x0 */ u32 time;
    /* 0x4 */ s32 state;
} CsBlink;

void csCmdBlinkNodeFrames(CsState *cs, s16 csId, s16 b, s16 c) {
    CsBlink *p;

    if (cs->data == NULL) {
        p = heapAlloc(8);
        cs->data = p;
        p->time = 0;
        p->state = 0;
    }
    p = cs->data;
    if (p->time + 50 < gFrameCounter) {
        if ((randomNonNegative() >> 15) % 1000 >= 0x353) {
            p->state = 1;
            p->time = gFrameCounter;
        }
    }
    if (p->state == 0) {
        return;
    }
    switch (p->state) { // NUMERIC: blink frame counter 1-7: odd frames set node frame 1, 2, 1, 0
        case 1:
            modelSlotSetNodeFrame(csId, 1, 1, 0);
            break;
        case 3:
            modelSlotSetNodeFrame(csId, 1, 2, 0);
            break;
        case 5:
            modelSlotSetNodeFrame(csId, 1, 1, 0);
            break;
        case 7:
            modelSlotSetNodeFrame(csId, 1, 0, 0);
            p->state = 0;
            break;
    }
    if (p->state != 0) {
        p->state++;
    }
}


void csCmdSpawnPointParticles(CsState *cs, s16 csId, s16 b, s16 c) {
    effectSetFrameDelay(2);
    if (b != 0) {
        effectCreateAtPosition(&gEffectSpriteBlast, 3.0f, gCsPosX, gCsPosY, gCsPosZ);
    } else {
        effectCreateAtModelNode(&gEffectSpriteBlast, 3.0f, csId, 1, EFFECT_ANCHOR_NONE);
    }
}

extern EffectGridAsset gEffectSpriteBubble;

void csCmdSpawnDustPuffs(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;
    f32 dx;
    f32 dy;
    f32 dz;

    if (!((randomLcgNext() / 10000U) & 1)) {
        for (i = 0; i != 12; i++) {
            dx = (f32)((randomLcgNext() / 10000U) % 200U) * 0.25 - 2.0;
            dy = (f32)((randomLcgNext() / 10000U) % 200U) * 0.25 - 2.0;
            dz = (f32)((randomLcgNext() / 10000U) % 200U) * 0.25 - 2.0;
            effectSetDepth(1);
            effectSetSpeed(BUBBLE_SMALL);
            effectSetDuration(-1);
            effectSetCallback(effectWobbleRiseUpdate);
            effectCreateAtPosition(&gEffectSpriteBubble, 0.0f, gCsPosX + dx, gCsPosY + dy, gCsPosZ + dz);
        }
    }
}


typedef struct CsLookAt {
    /* 0x00 */ f32 mtx[4][4];
    /* 0x40 */ f32 y;
} CsLookAt;

#define RAND_FRACTION(n) ((f32)((randomNonNegative() >> 15) % (n)) / (f64)(n))

void csCmdCameraLookAtMatrixUpdate(CsState *cs, s16 csId, s16 b, s16 c) {
    u32 pad[21];
    f32 rx;
    f32 rz;
    f32 x;
    f32 y;
    f32 z;
    CsLookAt *m;

    if (cs->data == NULL && (cs->runFlags & 1)) {
        m = heapAlloc(0x44);
        cs->data = m;
        modelSlotGetNodePos(csId, 1, 1, &x, &m->y, &z);
        m->y -= 10.0;
        guRotateF(m->mtx, gCsRotY, 0.0f, 1.0f, 0.0f);
    }
    if (!(cs->runFlags & 1) || (randomLcgNext() / 10000U) % 20U != 0) {
        return;
    }
    m = cs->data;
    rx = RAND_FRACTION(100);
    rz = RAND_FRACTION(100);
    guMtxXFMF(m->mtx, rx * 100.0 + -50.0, 0.0f, rz * 150.0 + -75.0, &x, &y, &z);
    x *= gCsScale;
    z *= gCsScale;
    x += gCsPosX;
    z += gCsPosZ;
    effectSetDepth(1);
    effectSetSpeed(BUBBLE_LARGE);
    effectSetDuration(-1);
    effectSetCallback(effectWobbleRiseUpdate);
    effectCreateAtPosition(&gEffectSpriteBubble, 0.0f, x, m->y, z);
}

typedef struct CsOrbitCounters { // angle counters; mathSinF takes their low 16 bits
    /* 0x0 */ s32 scaleX;
    /* 0x4 */ s32 scaleY;
    /* 0x8 */ s32 bob;
} CsOrbitCounters;
extern EffectGridAsset gEffectSpriteCandyHead;
extern EffectGridAsset gEffectSpriteCrankyHead;
extern EffectGridAsset gEffectSpriteSnideHead;
extern EffectGridAsset gEffectSpriteFunkyHead;
extern EffectGridAsset gEffectSpriteArrow;

void csCmdSpawnOrbitingSparks(CsState *cs, s16 csId, s16 b, s16 c) {
    EffectGridAsset *tex;
    f32 sa;
    f32 sb;
    CsOrbitCounters *p;
    f32 sx;
    f32 sz;

    sx = mathSinF((s16)((gCsRotY + 90.0f) * 4096.0f / 360.0f)) * 15.0f;
    sz = mathCosF((s16)((gCsRotY + 90.0f) * 4096.0f / 360.0f)) * 15.0f;
    if (cs->data == NULL) {
        p = heapAlloc(0xC);
        cs->data = p;
        p->scaleX = 0;
        p->scaleY = 0;
        p->bob = 0;
    }
    p = cs->data;
    effectSetDepth(1);
    switch (b) {
        case CS_HEAD_CANDY:
            tex = &gEffectSpriteCandyHead;
            break;
        case CS_HEAD_CRANKY:
            tex = &gEffectSpriteCrankyHead;
            break;
        case CS_HEAD_FUNKY:
            tex = &gEffectSpriteFunkyHead;
            break;
        case CS_HEAD_SNIDE:
            tex = &gEffectSpriteSnideHead;
            break;
    }
    sa = mathSinF(p->scaleX) * 0.1;
    sb = mathSinF(p->scaleY) * 0.1;
    p->scaleX += 0x32;
    p->scaleY += 0x64;
    effectSetScale(sa + 1.0, sb + 1.0);
    effectSetMaxDistance(0x578);
    effectSetFlags(4);
    effectCreateAtPosition(tex, 0.0f, gCsPosX + sx, mathSinF(p->bob) * 10.0 + (gCsPosY + 80.0), gCsPosZ + sz);
    p->bob += 0x64;
    if (gGameFrameCounter % 12U == 0) {
        effectSetDepth(1);
        effectSetSpeed(0x5A);
        effectSetCallback(effectZRotationMatrixUpdate);
        effectSetMaxDistance(0x578);
        effectSetFlags(4);
        effectCreateAtPosition(&gEffectSpriteArrow, 2.0f, gCsPosX + sx, gCsPosY + 30.0, gCsPosZ + sz);
    }
}


void csCmdSpawnSphereEffects(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 n;
    s32 i;
    f32 x;
    f32 y;
    f32 z;
    f32 len;
    f32 r;
    f32 pad[2];
    f32 scale;

    n = c & 0xFF;
    switch ((s16)(b >> 8)) { // NUMERIC: size tier from the high byte of command argument b: 0 scale 1, 1 scale 4
        case 0:
            scale = 1;
            break;
        case 1:
            scale = 4;
            break;
    }
    r = b & 0xFF;
    for (i = 0; i < n; i++) {
        effectSetStartDelay(randomFloat() * (c >> 8));
        do {
            x = 2.0f * randomFloat() - 1.0f;
            y = 2.0f * randomFloat() - 1.0f;
            z = 2.0f * randomFloat() - 1.0f;
            len = sqrtf(x * x + y * y + z * z);
        } while (len < 0.05f);
        len = r / len;
        x *= len;
        y *= len;
        z *= len;
        y += r;
        effectCreateAtPosition(&gEffectSpriteDustPuff, scale * 1.5, gCsPosX + x, gCsPosY + y, gCsPosZ + z);
    }
}

extern EffectGridAsset gEffectSpriteDebrisGrey;
extern EffectGridAsset gEffectSpriteDebrisGreen;
extern EffectGridAsset gEffectSpriteExplosion;

void csCmdSpawnPuffBurst(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;
    s16 hi;
    f32 dz;
    s32 n;
    f32 dx;
    f32 r;
    f32 dy;
    f32 base;
    EffectGridAsset *tbl;
    f32 spread;
    f32 scale;

    hi = b >> 8;
    switch (hi) { // NUMERIC: size tier from the high byte of command argument b (hi = b >> 8): 0 scale 1, 1 scale 4
        case 0:
            scale = 1;
            break;
        case 1:
            scale = 4.0f;
            break;
    }
    base = b & 0xFF;
    spread = base;
    tbl = &gEffectSpriteDebrisGrey;
    n = 0x14;
    switch (c) {
        case 1:
            break;
        case 2:
            scale *= 1.75;
            break;
        case 3:
            scale *= 1.75;
            break;
        case 4:
            n = 0x28;
            scale *= 4.0;
            spread *= 1.5;
            break;
        default:
            tbl = &gEffectSpriteDebrisGreen;
            scale *= 1.75;
            break;
    }
    for (i = 0; i < n; i++) {
        dx = 2.0f * randomFloat() - 1.0f;
        dy = 2.0f * randomFloat() - 1.0f;
        dz = 2.0f * randomFloat() - 1.0f;
        dx *= spread;
        dy *= spread;
        dz *= spread;
        dy += base;
        effectSetDepth(1);
        effectSetDuration(0x3C);
        effectSetCallback(effectTumbleBounceUpdate);
        effectSetFrameDelay(2);
        effectSetSpeed(2);
        effectCreateAtPosition(tbl, (randomFloat() * 0.5 + 0.2) * scale, gCsPosX + dx, gCsPosY + dy, gCsPosZ + dz);
        if (i < 6) {
            dx = 2.0f * randomFloat() - 1.0f;
            dy = 2.0f * randomFloat() - 1.0f;
            dz = 2.0f * randomFloat() - 1.0f;
            dx *= spread;
            dy *= spread;
            dz *= spread;
            dy += base;
            r = randomLcgNext() / 1000 % 50 - 25.0;
            r = r / 50.0;
            if (i == 0) {
                effectSetSpeed(0x100FA);
                effectSetCallback(effectLightPulseOscillate);
            } else {
                effectSetSpeed(-0xAA);
                effectSetCallback(effectSinkBySpeedUpdate);
            }
            effectSetFrameDelay(3);
            effectSetColor(0xFF, 0xFF, 0xFF, 0x64);
            effectCreateAtPosition(&sEffectSparkConfig, (r + 3.5) * scale, gCsPosX + dx, gCsPosY + dy, gCsPosZ + dz);
        }
    }
    effectSetDepth(1);
    effectCreateAtPosition(&gEffectSpriteExplosion, scale * 2.5, gCsPosX, gCsPosY + b, gCsPosZ);
}



s32 csIsCamChunk4OrC(void) {
    s16 chunk = gPlayerSlots->camChunk;

    if (chunk == 4 || chunk == 0xC) {
        return 1;
    }
    return 0;
}


enum CsFadePhase {
    CS_FADE_WAIT = 0,
    CS_FADE_RISE = 1,
    CS_FADE_FALL = 2
};

typedef struct CsFade {
    /* 0x0 */ u8 phase;
    /* 0x2 */ u16 timer;
    /* 0x4 */ f32 level;
} CsFade;


extern PlayerState *gActivePlayerState;
extern s32 gCurrentMap;
extern s16 gFogNear;
extern f32 gCsFadeLevel;

void csCmdSfxFadeLoop(CsState *cs, s16 csId, s16 b, s16 c) {
    CsFade *q;
    u8 flag;

    if (cs->data == NULL) {
        q = heapAlloc(8);
        cs->data = q;
        q->phase = CS_FADE_WAIT;
        q->timer = 0;
        q->level = 0.0f;
    }
    q = cs->data;
    if (gCurrentMap == MAP_ANGRY_AZTEC) {
        flag = 1;
    } else {
        flag = 0;
    }
    switch (q->phase) {
        case CS_FADE_WAIT:
            if (q->timer == 0) {
                if (csIsCamChunk4OrC() != 0 || flag == 0) {
                    q->phase = CS_FADE_RISE;
                    q->timer = 0x190;
                    q->level = 0.0f;
                    if (flag != 0) {
                        cs->sfxSources[0] = sfxSlotAllocateSource(csId, 0x11F, 0, 1, 0, 1.0f, 0);
                    }
                }
            } else {
                q->timer--;
            }
            break;
        case CS_FADE_RISE:
            q->level += 0.01;
            if (q->level > 1.0) {
                q->level = 1.0f;
                if (--q->timer == 0 || (csIsCamChunk4OrC() == 0 && flag != 0)) {
                    q->phase = CS_FADE_FALL;
                }
            }
            if (flag != 0) {
                sfxSetChannelPriority(cs->sfxSources[0], q->level * 200.0f);
            }
            break;
        case CS_FADE_FALL:
            q->level -= 0.01;
            if (q->level < 0.0) {
                q->phase = CS_FADE_WAIT;
                q->timer = 0x190;
                q->level = 0.0f;
                if (flag != 0) {
                    sfxSlotFreeSource(cs->sfxSources[0]);
                    cs->sfxSources[0] = -1;
                }
            } else if (flag != 0) {
                sfxSetChannelPriority(cs->sfxSources[0], q->level * 200.0f);
            }
            break;
    }
    if ((gPrimaryPlayerActor->state == PLAYER_STATE_LAUNCH_WAIT && gActivePlayerState->hitActorType == 0x62) || gPrimaryPlayerActor->state == PLAYER_STATE_PLAY_INSTRUMENT) {
        q->phase = CS_FADE_WAIT;
        q->timer = 0x190;
        q->level = 0.0f;
        if (flag != 0) {
            if (cs->sfxSources[0] != -1) {
                sfxSlotFreeSource(cs->sfxSources[0]);
                cs->sfxSources[0] = -1;
            }
        }
    }
    gFogNear = q->level * -25.0f + 995.0f;
    gCsFadeLevel = q->level;
    if (q->level != 0.0f) {
        renderCallbacksRegister(renderScrollingBackdropQuad, &q->level, 5);
    }
}


void csCmdSpawnFallingWhiteSparks(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;

    for (i = 1; i != 8; i++) {
        effectSetSpeed(-0x78);
        effectSetCallback(effectSinkBySpeedUpdate);
        effectSetDepth(1);
        effectSetFrameDelay(3);
        effectSetColor(0xFF, 0xFF, 0xFF, 0x96);
        effectCreateAtModelNode(&sEffectSparkConfig, 3.5f, csId, i, EFFECT_ANCHOR_NONE);
    }
}


extern u8 gCurrentWorldId;
extern u8 gWorldRequiredKongs[];
extern s16 gWorldClearedFlags[];
extern PauseKongTables sPauseKongTables;

void csCmdHubWorldItemsAdjust(CsState *cs, s16 csId, s16 b, s16 c) {
    static s8 sHubItemsFrames[8] = { 1, 2, 3, 4 };
    static s8 sHubItemsCycle = 0;
    s32 idx;
    s32 slot;
    s32 add;
    s32 frame;

    if (b == 0) {
        idx = mapGetHubWorldIndex(gCurrentWorldId, 0);
        if (idx >= 8) {
            idx = 0;
        }
        slot = gWorldRequiredKongs[idx];
        if (flagGet(gWorldClearedFlags[idx], 0)) {
            modelSlotSetNodeFrame(csId, 1, 0xB, 0);
            modelSlotSetNodeFrame(csId, 2, 0xB, 0);
        } else if (mapHasCollectedSufficientItems()) {
            modelSlotSetNodeFrame(csId, 1, sHubItemsFrames[slot], 0);
            modelSlotSetNodeFrame(csId, 2, sHubItemsFrames[slot], 0);
        } else {
            modelSlotSetNodeFrame(csId, 1, 0xA, 0);
            modelSlotSetNodeFrame(csId, 2, 0xA, 0);
        }
    } else {
        sHubItemsCycle++;
        if (sHubItemsCycle >= 0x15) {
            sHubItemsCycle = 0;
        }
        slot = sHubItemsCycle >> 2;
        frame = sHubItemsFrames[slot];
        if (slot > 0 && flagGet(sPauseKongTables.unlockFlag[slot], 0) == 0) {
            add = 5;
        } else {
            add = 0;
        }
        modelSlotSetNodeFrame(csId, 1, frame + add, 0);
        modelSlotSetNodeFrame(csId, 2, frame + add, 0);
    }
}


extern EffectGridAsset gEffectSpriteTwinkle;

void csCmdSpawnRandomNodeParticles(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;
    u8 idx;

    for (i = 0; i < b; i++) {
        idx = (randomNonNegative() >> 15) % 32767 % (c + 1);
        effectSetDepth(1);
        effectSetMaxDistance(0x7D0);
        effectSetCallback(effectSinePulseSpinUpdate);
        effectSetDuration(8);
        effectCreateAtPosition(&gEffectSpriteTwinkle, 1.0f, (*gMinecartTrackPoints)[idx].x, (*gMinecartTrackPoints)[idx].y, (*gMinecartTrackPoints)[idx].z);
    }
}
extern u16 gWorldBananaDeliveryGoals[];
extern u16 gLevelCollectibleCounts[];

void csCmdShowRemainingDigits(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;
    s32 v;
    s32 n;
    s32 t;

    n = mapGetHubWorldIndex(gCurrentWorldId, 0);
    if (n >= 8) {
        n = 7;
    }
    v = gWorldBananaDeliveryGoals[n] - gLevelCollectibleCounts[n];
    if (v < 0) {
        v = 0;
    }
    t = v; // FAKE: redundant alias, keeps v in v1 until the clamp and gives the digit loop its own s2 copy (move s2,v1 at 0x69e8)
    for (i = 1; i != 4; i++) {
        modelSlotSetNodeFrame(csId, i, (10 - i + t % 10) % 10, 0);
        t /= 10;
    }
}



typedef struct CsPartF32 {
    /* 0x00 */ f32 frames;
    /* 0x04 */ f32 t;
    /* 0x08 */ f32 x;
    /* 0x0C */ f32 y;
    /* 0x10 */ f32 z;
    /* 0x14 */ f32 dx;
    /* 0x18 */ f32 dy;
    /* 0x1C */ f32 dz;
    /* 0x20 */ f32 t2;
    /* 0x24 */ f32 rate;
} CsPartF32;

void csCmdCameraVectorTargetUpdate(CsState *cs, s16 csId, s16 b, s16 c) {
    PlayerState *p;
    EffectNode *obj;
    CsPartF32 *q;
    s32 fast;
    s16 ang;
    s32 i;
    f32 t;
    f32 sinA;
    f32 ex;
    f32 ez;
    f32 negCos;
    f32 x[2]; // per axis, [0]: the cutscene point every spark flies to, [1]: this spark start
    f32 y[2];
    f32 z[2];
    s32 pad;

    ang = gCsRotY * 4096.0f / 360.0f;
    if (c == 2) {
        effectSetDepth(0);
        effectCreateAtPosition(&gEffectSpriteGlintYellow, 0.5f, randomFloat() * 35.0 + gCsPosX - 15.0, randomFloat() * 35.0 + gCsPosY, randomFloat() * 35.0 + gCsPosZ - 15.0);
        return;
    }
    p = gPlayerSlots->actor->customState;
    p->savedX = gCsPosX;
    p->savedY = gCsPosY + 15.0;
    p->savedZ = gCsPosZ;
    p->heading[0] = mathSinF(ang);
    p->heading[1] = ang;
    p->heading[2] = mathCosF(ang);
    if (c == 0) {
        fast = 1;
        sfxPlayOnFreeSlot(0xF2, 0x5DC0, 63.0f, 1.0f, 0, 0);
    } else {
        fast = 0;
        sfxPlayOnFreeSlot(0x2EB, 0x7D00, 63.0f, 0.6f, 0, 0);
    }
    negCos = -p->heading[2];
    sinA = p->heading[0];
    x[0] = gCsPosX; y[0] = gCsPosY + 15.0; z[0] = gCsPosZ; // LAYOUT: one line keeps as1's x/y/z[0] load order (Q0183)
    ex = x[0] + p->heading[0] * 50.0;
    ang = 0;
    ez = z[0] + p->heading[2] * 50.0;
    for (i = 0; i != 4; i++) {
        t = mathCosF(ang) * 100.0;
        x[1] = t * negCos + ex;
        z[1] = t * sinA + ez;
        y[1] = y[0] + mathSinF(ang) * 100.0;
        ang += 0x400;
        effectSetDuration(-1);
        effectSetDepth(0);
        effectSetCallback(effectLerpPathUpdate);
        obj = effectCreateAtPosition(gPuffSprites[((randomNonNegative() >> 15) % 1000) % 3], 1.8f, x[0], y[0], z[0]);
        q = obj->allocation = heapAlloc(0x28);
        q->frames = (randomNonNegative() >> 15) % 5 + 10;
        q->t = 0.0f;
        q->x = x[1];
        q->y = y[1];
        q->z = z[1];
        q->dx = x[0] - x[1];
        q->dy = y[0] - y[1];
        q->dz = z[0] - z[1];
        q->t2 = 0.0f;
        if (fast != 0) {
            q->rate = 0.09090909f;
        } else {
            q->rate = 0.033333335f;
        }
    }
}


s32 D_8074817C = 0;
s16 sStepSequenceModelMap[16][2] = {
    { 0x28, 0x19 },
    { 0x29, 0x1F },
    { 0x2A, 0x1B },
    { 0x2B, 0x26 },
    { 0x2C, 0x1C },
    { 0x2D, 0x28 },
    { 0x2E, 0x27 },
    { 0x2F, 0x24 },
    { 0x30, 0x1A },
    { 0x31, 0x25 },
    { 0x32, 0x23 },
    { 0x33, 0x1E },
    { 0x34, 0x1D },
    { 0x35, 0x21 },
    { 0x36, 0x22 },
    { 0x37, 0x20 },
};

// cs->data: s32[2] heap block: [0] steps counted in sequence, [1] the previous cs->stateBytes[0] (-1: none yet).
void csCmdStepSequenceProgress(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 *st;
    u8 found;
    u8 odd;
    s32 ok;
    s32 i;

    if (cs->data == NULL) {
        st = heapAlloc(8);
        cs->data = st;
        st[0] = 0;
        st[1] = -1;
    }
    st = cs->data;
    if (st[1] == -1) {
        st[1] = cs->stateBytes[0];
    } else {
        ok = 0;
        odd = st[1] & 1;
        if (odd) {
            if (cs->stateBytes[0] + 1 == st[1]) {
                ok = 1;
            }
        } else {
            if (cs->stateBytes[0] == st[1] + 1) {
                ok = 1;
            }
        }
        if (ok) {
            if (++st[0] == 8) {
                cs->nextStateBytes[0] = 100;
            }
        } else {
            found = 0;
            i = 0;
            while (!found) {
                if (sStepSequenceModelMap[i][0] == st[1]) {
                    found = 1;
                } else {
                    i++;
                }
            }
            csModelStateTrySetByte(sStepSequenceModelMap[i][1], 0x28, 0);
            i = 0;
            found = 0;
            while (!found) {
                if (sStepSequenceModelMap[i][0] == cs->stateBytes[0]) {
                    found = 1;
                } else {
                    i++;
                }
            }
            csModelStateTrySetByte(sStepSequenceModelMap[i][1], 0x28, 0);
        }
        st[1] = -1;
    }
}


s16 gCsModelKeyValues[13][2] = {
    { 0x3F, 0x32 },
    { 0x42, 0x1E },
    { 0x44, 0xA },
    { 0x46, 1 },
    { 0x47, 0x1E },
    { 0x49, 0xA },
    { 0x4B, 1 },
    { 0x40, 0x28 },
    { 0x43, 0x14 },
    { 0x45, 6 },
    { 0x41, 0x28 },
    { 0x48, 0x14 },
    { 0x4A, 6 },
};

void csCmdLookupSlotKey(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 key;
    s32 found;
    s16 (*p)[2];

    key = gModelSlots[hashTableLookup(csId)].csModelId;
    found = 0;
    p = gCsModelKeyValues;
    do {
        if (key == (*p)[0]) {
            found = 1;
        } else {
            p++;
        }
    } while (found == 0);
    csModelStateTrySetByte(0x3D, (*p)[1], 1);
}

void csCmdSetParam49(CsState *cs, s16 csId, s16 b, s16 c) {
    cs->vars[0] = cs->stateBytes[1];
}

extern s16 gCsModelIds[];
s16 gCsModelStepOrder[16] = { 0x53, 0x52, 0x55, 0x56, 0x5A, 0x5E, 0x5D, 0x59, 0x58, 0x5C, 0x5B, 0x57, 0x50, 0x54, 0x51, 0x4F };

void csCmdModelStepAnimation(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 *st;
    s32 found;
    s32 i;

    if (cs->data == NULL) {
        st = heapAlloc(8);
        cs->data = st;
        st[0] = 0;
        st[1] = 0;
    }
    st = cs->data;
    if (cs->stateBytes[1] != st[1]) {
        found = 0;
        i = 0;
        while (found == 0) {
            if (gCsModelStepOrder[i] == cs->stateBytes[1]) {
                found = 1;
            } else {
                i++;
            }
        }
        if (i < 15) {
            csModelStateTrySetByte(gCsModelStepOrder[i + 1], 0xA, 0);
            csSetObjectTrackParam(gModelSlots[hashTableLookup(gCsModelIds[gCsModelStepOrder[i + 1]])].csState, 0, 0);
        }
        if (i > 0) {
            csModelStateTrySetByte(gCsModelStepOrder[i - 1], 0x14, 0);
        }
        st[1] = cs->stateBytes[1];
    }
}

void csCmdSetModelSlotByte5F(CsState *cs, s16 csId, s16 b, s16 c) {
    csModelStateTrySetByte(0x5F, gModelSlots[hashTableLookup(csId)].csModelId, 1);
}

extern u64 gLastPauseDuration;
extern u64 osGetTime(void);

void csCmdCountdownTimer(CsState *cs, s16 csId, s16 b, s16 c) {
    CsCountdown *t;
    u64 elapsed;

    if (cs->data == NULL) {
        cs->data = heapAlloc(0x20);
        t = cs->data;
        t->last = osGetTime();
        t->duration = b;
        t->left = 0;
        t->fired = 0;
    }
    t = cs->data;
    t->last += gLastPauseDuration;
    elapsed = (osGetTime() - t->last) * 64;
    t->left = t->duration - elapsed / 3000 / 1000000;
    if (t->fired == 0 && (u64)t->left < (u64)c) {
        t->fired = 1;
        cs->nextStateBytes[0] = 0x14;
    }
    if (t->left == 0) {
        heapFreeDeferred(cs->data);
        cs->nextStateBytes[0] = 0x1E;
        cs->data = NULL;
    }
    renderCallbacksRegister(renderCountdownTimerHUD, t, 5);
}

void csCmdNop(CsState *cs, s16 csId, s16 b, s16 c) {
}

u8 gCsModelCycleOrder[24] = { 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x27, 0x1E, 0x1F, 0x21, 0x20, 0x22, 0x24, 0x23, 0x25, 0 };

void csCmdFindSlotIdMatch(CsState *cs, s16 csId, s16 b, s16 c) {
    u8 found;
    s32 i;
    s16 id;
    u8 *p;

    found = 0;
    i = 0;
    id = gModelSlots[hashTableLookup(csId)].csModelId;
    while (!found) {
        if (id == gCsModelCycleOrder[i]) {
            found = 1;
        } else {
            i++;
        }
    }
    if (i == 0x16) {
        p = gCsModelCycleOrder;
    } else {
        p = gCsModelCycleOrder + ++i;
    }
    csModelStateTrySetByte(*p, 0xA, 0);
}


extern u64 osGetTime(void);
typedef struct CsFxEnt {
    /* 0x0 */ u8 state;
    /* 0x1 */ u8 pad1;
    /* 0x2 */ s16 timer;
    /* 0x4 */ u8 active;
    /* 0x5 */ u8 pad5;
} CsFxEnt; /* 0x6 */
typedef struct CsFx {
    /* 0x00 */ u64 last;
    /* 0x08 */ s64 duration;
    /* 0x10 */ s64 left;
    /* 0x18 */ CsFxEnt ent[9];
    /* 0x4E */ u8 unk4E;
    /* 0x4F */ u8 cool;
} CsFx; /* 0x50 */
extern f32 gSfxVoiceModCounter[];

void csCmdStepCameraFrac(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 pad0;
    s32 sixth;
    u8 ok;
    s16 st;
    f32 frac;
    u8 animFlag;
    s32 i;
    CsFx *t;
    s32 pad1;
    u8 allDone;
    f32 x;
    f32 y;
    f32 z;
    u8 count;
    u8 timerRan;
    s32 pad2;
    s32 pad3;
    u64 elapsed;

    allDone = 1;
    timerRan = 0;
    count = 0;
    if (cs->data == NULL) {
        t = heapAlloc(0x50);
        cs->data = t;
        t->unk4E = 0;
        t->ent[0].state = 0;
        t->ent[1].state = 1;
        t->ent[2].state = 3;
        t->ent[3].state = 1;
        t->ent[4].state = 2;
        t->ent[5].state = 1;
        t->ent[6].state = 3;
        t->ent[7].state = 0;
        t->ent[8].state = 1;
        for (i = 0; i != 9; i++) {
            t->ent[i].active = 1;
            t->ent[i].timer = 0x8C;
        }
        t->cool = 0;
        t->last = osGetTime();
        t->duration = 0x3C;
        t->left = 0;
        cs->sfxSources[0] = sfxSlotAllocateSource(csId, 0x12F, 0, 1, 0xFF, 1.0f, 0);
    }
    t = cs->data;
    t->last += gLastPauseDuration;
    for (i = 0; i != 9; i++) {
        if (t->ent[i].active != 0) {
            count++;
            modelAnimEntryGetState(csId, i + 1, &st, &frac, &animFlag);
            if (st == t->ent[i].state && frac < 0.1 && t->ent[i].timer == 0) {
                modelAnimEntrySetUnkC(csId, i + 1, 0);
                modelAnimEntrySetTime(csId, i + 1, st, 0);
                t->ent[i].active = 0;
                modelSlotGetNodePos(csId, 1, i + 1, &x, &y, &z);
                sfxPlayAtPositionPooled(x, y, z, 0x1AE, 0xFF, 0x7F, 0x14, 0x50, 0.7f, 0);
            }
            if (t->ent[i].timer != 0) {
                t->ent[i].timer--;
                timerRan = 1;
            }
        }
        ok = t->ent[i].state == 0;
        sixth = i == 6 && t->ent[i].state == 2;
        ok |= sixth;
        if (t->ent[i].active != 0 || ok == 0) {
            allDone = 0;
        }
    }
    if (timerRan != 0) {
        t->last = osGetTime();
    }
    if (cs->sfxSources[0] != -1) {
        gSfxVoiceModCounter[cs->sfxSources[0]] = count;
        if (count == 0) {
            sfxSlotFreeSource(cs->sfxSources[0]);
            cs->sfxSources[0] = -1;
        }
    }
    if (cs->hitId != 0 && cs->hitActorType == 0x26) {
        if (t->ent[cs->hitId - 1].active == 0 && t->cool == 0) {
            t->ent[cs->hitId - 1].state++;
            t->ent[cs->hitId - 1].state = t->ent[cs->hitId - 1].state % 4;
            t->ent[cs->hitId - 1].active = 1;
            modelAnimEntrySetUnkC(csId, cs->hitId, 0x19);
            t->cool = 5;
        }
    }
    if (t->cool != 0) {
        t->cool--;
    }
    elapsed = (osGetTime() - t->last) * 64;
    t->left = t->duration - elapsed / 3000 / 1000000;
    if ((u64)t->left <= 0 || allDone) {
        heapFreeDeferred(cs->data);
        if (allDone != 0) {
            cs->nextStateBytes[0] = 0x28;
        } else {
            cs->nextStateBytes[0] = 0x1E;
        }
        cs->data = NULL;
    }
    renderCallbacksRegister(renderCountdownTimerHUD, t, 5);
}

typedef struct CsNodePair {
    /* 0x0 */ s16 a;
    /* 0x2 */ s16 b;
} CsNodePair;
s16 gCsPairStateIds[6][2] = {
    { 1, 4 },
    { 2, 7 },
    { 3, 6 },
    { 5, 9 },
    { 8, 0xB },
    { 0xA, 0xC },
};
CsNodePair gCsPairSlotNodes[15] = {
    { 0x15, 0x16 },
    { 0x17, 0x18 },
    { 0xD, 0xE },
    { 0xF, 0x10 },
    { 5, 6 },
    { 7, 8 },
    { 0x11, 0x12 },
    { 0x13, 0x14 },
    { 9, 0xA },
    { 0xB, 0xC },
    { 1, 2 },
    { 3, 4 },
};

void csCmdResolveNodePair(CsState *cs, s16 csId, s16 b, s16 c) {
    u8 *p;
    u8 found;
    s16 idx;
    s32 row;
    s32 col;
    CsNodePair *pr;

    found = 0;
    if (cs->data == NULL) {
        p = heapAlloc(0xA);
        cs->data = p;
        for (row = 0; row < 6; row++) { p[row] = 0; } // LAYOUT: body on the for line
        p[6] = 1;
        p[9] = 0;
    }
    p = cs->data;
    for (row = 0; row < 6 && !found; row++) {
        for (col = 0; col < 2 && !found; col++) {
            if (gCsPairStateIds[row][col] == cs->stateBytes[1]) {
                found = 1;
            }
        }
    }
    row--;
    col--;
    if (!(p[row] & (1 << col))) {
        if ((p[row] |= (1 << col)) == 3) {
            pr = &gCsPairSlotNodes[(s16)(row * 2 + col)];
            modelSlotSetNodeFrame(csId, pr->a, 0, 0);
            modelSlotSetNodeFrame(csId, pr->b, 0, 0);
            sfxPlayOnFreeSlot(0x2A1, 0x7FFF, 63.0f, 1.0f, 0, 0);
            p[9]++;
            if (p[9] == 6) {
                cs->nextStateBytes[1] = 0x32;
            }
        } else if (p[6] != 0) {
            idx = row * 2 + col;
            pr = &gCsPairSlotNodes[idx];
            modelSlotSetNodeFrame(csId, pr->a, 0, 0);
            modelSlotSetNodeFrame(csId, pr->b, 0, 0);
            p[8] = idx;
            p[7] = row;
        } else {
            p[p[7]] = 0;
            p[row] = 0;
            modelSlotSetNodeFrame(csId, gCsPairSlotNodes[p[8]].a, 1, 0);
            modelSlotSetNodeFrame(csId, gCsPairSlotNodes[p[8]].b, 1, 0);
            sfxPlayOnFreeSlot(0x2A2, 0x7FFF, 63.0f, 1.0f, 0, 0);
        }
        p[6] ^= 1;
    }
}

void csCmdEnemyGridCellSet(CsState *cs, s16 csId, s16 b, s16 c) {
    enemyGridCellSet(gModelSlots[hashTableLookup(csId)].csModelId, b);
}

s32 csCondSyncActorAnim(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 i;
    Actor *actor;

    for (i = 0; i < gActiveActorCount; i++) {
        actor = gActiveActors[i].actor;
        if (!(actor->flags & 0x2000) && actor->actorType == ACTOR_PLAYER_LANKY && actor->attachMode == 1 && csId == actor->cutsceneId) {
            if (b != actor->attachPartId && actor->attachPartId != 0) {
                modelAnimEntryStart(csId, actor->attachPartId, 2);
                csSendActorMessagePayload(actor->attachPartId + 4, 0);
                return 1;
            }
        }
    }
    return 0;
}




void csCmdStepMultiModelAnimations(CsState *cs, s16 csId, s16 b, s16 c) {
    CsFx *p;
    CsFxEnt *e;
    s16 j;
    s16 anim;
    f32 animT;
    u8 animFlag;
    s32 i;
    Actor *pl;
    s32 best;
    u8 allDone = 1;
    u8 n = 0;
    f32 x;
    f32 y;
    f32 z;
    f32 d;
    f32 bestD;

    if (cs->data == NULL) {
        p = cs->data = heapAlloc(0x50);
        p->unk4E = 0;
        if (flagGet(0x146, 0) != 0) {
            for (i = 0; i < 9; i++) { p->ent[i].state = 3; } // LAYOUT: body on the for line
        } else {
            p->ent[2].state = 2;
            p->ent[5].state = 2;
            p->ent[7].state = 2;
            p->ent[0].state = 0;
            p->ent[1].state = 3;
            p->ent[3].state = 0;
            p->ent[4].state = 1;
            p->ent[6].state = 3;
            p->ent[8].state = 1;
        }
        for (i = 0; i < 9; i++) {
            p->ent[i].active = 1;
            p->ent[i].timer = 10;
        }
        p->cool = 0;
    }
    p = cs->data;
    for (i = 0; i < 9; i++) {
        if (p->ent[i].active != 0) {
            j = i + 1;
            n++;
            modelAnimEntryGetState(csId, j, &anim, &animT, &animFlag);
            if (anim == p->ent[i].state && animT < 0.1 && p->ent[i].timer == 0) {
                modelAnimEntrySetUnkC(csId, j, 0);
                modelAnimEntrySetTime(csId, j, anim, 0);
                p->ent[i].active = 0;
                modelSlotGetNodePos(csId, 1, i + 1, &x, &y, &z);
                sfxPlayAtPositionPooled(x, y, z, 0x1AE, 0xFF, 0x7F, 0x14, 0x50, 0.7f, 0);
            }
            if (p->ent[i].timer != 0) {
                p->ent[i].timer--;
            }
        }
        if (p->ent[i].active != 0 || p->ent[i].state != 3) {
            allDone = 0;
        }
    }
    if (flagGet(0x146, 0) != 0) {
        p->cool = 0x14;
    }
    if (p->cool == 0) {
        pl = gPlayerSlots->actor;
        if (pl->state == PLAYER_STATE_GROUND_POUND && pl->subState < 7 && gPlayerCharacterId[0] == CHARACTER_DONKEY && pl->attachMode == 1) {
            if (csId == pl->cutsceneId) {
                bestD = 100000.0f;
                best = -1;
                for (i = 0; i < 9; i++) {
                    modelSlotGetNodePos(csId, 1, i + 1, &x, &y, &z);
                    x = gPrimaryPlayerActor->x - x;
                    z = gPrimaryPlayerActor->z - z;
                    d = x * x + z * z;
                    if (d < bestD) {
                        best = i;
                        bestD = d;
                    }
                }
                if (best >= 0) {
                    e = &p->ent[best];
                    e->state++;
                    e->state %= 4;
                    e->active = 1;
                    modelAnimEntrySetUnkC(csId, best + 1, 0x19);
                    p->cool = 0x14;
                }
            }
        }
    }
    if (p->cool != 0) {
        p->cool--;
    }
    if (allDone != 0) {
        csModelStateSetFirstByte(0xF, 0xA);
        heapFreeDeferred(cs->data);
        cs->nextStateBytes[0] = 0x28;
        cs->data = NULL;
    }
}


void func_8002D6F8(s16);
void csCmdFreeModelSlotIndex(CsState *cs, s16 csId, s16 b, s16 c) {
    func_8002D6F8(csId);
}

void csCmdVarAdd(CsState *cs, s16 csId, s16 b, s16 c) {
    cs->vars[b] = cs->vars[b] + cs->vars[c];
}

void csCmdCopyTargetPosSub10(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 t = -10.0 - cs->vars[b];
    t = t / -10.0;
    cs->vars[c] = t * -1.0;
}

void csCmdVarIncrement(CsState *cs, s16 csId, s16 b, s16 c) {
    cs->vars[b] = -1.0 - cs->vars[b];
    cs->vars[b] = 0.0 - cs->vars[b];
}

void csCmdStoreAttachLocalPos(CsState *cs, s16 csId, s16 b, s16 c) {
    cs->vars[b] = gPrimaryPlayerActor->attachLocalX;
    cs->vars[b + 1] = gPrimaryPlayerActor->attachLocalY;
    cs->vars[b + 2] = gPrimaryPlayerActor->attachLocalZ;
}

extern f32 gCsRotX;
extern f32 gCsRotZ;
extern f32 gCsGroundOffset;
typedef struct CsSavedTransform {
    /* 0x00 */ f32 v[10];
} CsSavedTransform;
void csCmdTransformSave(CsState *cs, s16 csId, s16 b, s16 c) {
    CsSavedTransform *p;

    if (cs->data == NULL) {
        p = heapAlloc(0x28);
        cs->data = p;
    }
    p = cs->data;
    p->v[0] = gCsPosX;
    p->v[1] = gCsPosY;
    p->v[2] = gCsPosZ;
    p->v[3] = gCsRotX;
    p->v[4] = gCsRotY;
    p->v[5] = gCsRotZ;
    p->v[6] = gCsScale;
    p->v[7] = gCsScale;
    p->v[8] = gCsScale;
    p->v[9] = gCsGroundOffset;
}

void csCmdTransformRestore(CsState *cs, s16 csId, s16 b, s16 c) {
    CsSavedTransform *p = cs->data;

    gCsPosX = p->v[0];
    gCsPosY = p->v[1];
    gCsPosZ = p->v[2];
    gCsRotX = p->v[3];
    gCsRotY = p->v[4];
    gCsRotZ = p->v[5];
    gCsScale = p->v[6];
    gCsScale = p->v[7];
    gCsScale = p->v[8];
    gCsGroundOffset = p->v[9];
}

void csCmdVarSlotDelta(CsState *cs, s16 csId, s16 b, s16 c) {
    CsSavedTransform *p = cs->data;
    s32 idx;
    f32 sx;
    f32 sy;
    f32 sz;

    idx = hashTableLookup(csId);
    sx = gModelSlots[idx].x;
    sy = gModelSlots[idx].y;
    sz = gModelSlots[idx].z;

    cs->vars[c] = (p->v[0] - sx) / b;
    cs->vars[c + 1] = (p->v[1] - sy) / b;
    cs->vars[c + 2] = (p->v[2] - sz) / b;
}

extern s16 gCsModelIds[];
void csCmdPosFromNode(CsState *cs, s16 csId, s16 b, s16 c) {
    modelSlotGetNodePos(gCsModelIds[b], 1, c, &gCsPosX, &gCsPosY, &gCsPosZ);
}

void csCmdSlotQueueSelectPlayer(CsState *cs, s16 csId, s16 b, s16 c) {
    slotQueueSelectPlayerResource(b);
    if (c != 0) {
        slotQueueCancel(SLOT_DELIVERED_BANANAS, 0);
    } else {
        slotQueueUpdate(SLOT_DELIVERED_BANANAS, 1, 0);
    }
}

void csCmdSetSpawnRespawnHold(CsState *cs, s16 csId, s16 b, s16 c) {
    spawnNodesSetRespawnHold(3);
}

f32 gCsLightColorMin[3] = { 0.3f, 0.3f, 0.6f };
f32 gCsLightColorMax[3] = { 1.0f, 1.0f, 1.0f };
s32 D_80748298 = 0x1000000;
s32 D_8074829C = 0;
s32 D_807482A0 = 0;
f32 gCsLightColorStep = 0.01f;
s32 D_807482A8 = 0;
s32 D_807482AC = 0;
extern s32 gMapChunkCount;
void csCmdStepLightColor(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 r, g, bl;
    s32 i;
    if (c != 0) {
        for (i = 0; i < gMapChunkCount; i++) {
            lightSetColor(gCsLightColorMin[0], gCsLightColorMin[1], gCsLightColorMin[2], i);
        }
    } else {
        lightGetColor(&r, &g, &bl, 0);
        if (b != 0) {
            r += gCsLightColorStep;
            g += gCsLightColorStep;
            if (gCsLightColorMax[0] < r) {
                r = gCsLightColorMax[0];
            }
            if (gCsLightColorMax[1] < g) {
                g = gCsLightColorMax[1];
            }
            bl += gCsLightColorStep;
            if (gCsLightColorMax[2] < bl) {
                bl = gCsLightColorMax[2];
            }
        } else {
            r -= gCsLightColorStep;
            g -= gCsLightColorStep;
            if (r < gCsLightColorMin[0]) {
                r = gCsLightColorMin[0];
            }
            if (g < gCsLightColorMin[1]) {
                g = gCsLightColorMin[1];
            }
            bl -= gCsLightColorStep;
            if (bl < gCsLightColorMin[2]) {
                bl = gCsLightColorMin[2];
            }
        }
        for (i = 0; i < gMapChunkCount; i++) {
            lightSetColor(r, g, bl, i);
        }
    }
}

void csCmdSetCartDamage(CsState *cs, s16 csId, s16 b, s16 c) {
    PlayerState *ps = gPlayerSlots->actor->customState;
    ps->cartDamage = b;
}

void csCmdNoop(CsState *cs, s16 csId, s16 b, s16 c) {
}

void csCmdAllocSlotPointer(CsState *cs, s16 csId, s16 b, s16 c) {
}

void csCmdEnableEffectNodes5And6(CsState *cs, s16 csId, s16 b, s16 c) {
    effectNodeSetUnk4A(5, 1);
    effectNodeSetUnk4A(6, 1);
}

void csCmdResetEffectNodes5And6(CsState *cs, s16 csId, s16 b, s16 c) {
    effectNodeSetUnk4B(5, 0xFF);
    effectNodeSetUnk4B(6, 0xFF);
}

void csCmdEffectNodeStepAlpha(CsState *cs, s16 csId, s16 b, s16 c) {
    u8 v = effectNodeGetUnk4B(5);
    effectNodeSetUnk4B(5, v < 0xFC ? v + 3 : 0xFF);
    effectNodeSetUnk4B(6, v < 0xFC ? v + 3 : 0xFF);
    effectNodeSetUnk4A(5, 0);
    effectNodeSetUnk4A(6, 0);
}

extern Actor *gSpawnedActor;
void csCmdSpawnActorNodeByCase(CsState *cs, s16 csId, s16 b, s16 c) {
    Actor *a;
    switch (b) {
        case CS_NODE_ACTION_SPAWN:
            spawnNodeSpawnById(8, 0, 0, 0, 0, 0, 0);
            gSpawnedActor->flags &= ~4;
            break;
        case CS_NODE_ACTION_ANIMATE:
            a = spawnNodeActivate(8, 0);
            if (a != NULL) {
                a->flags |= 4;
                actorScriptStart(a, 0x35C);
                scriptSetActorRampTarget(a, 0.9f, 0.0f);
            }
            break;
        case CS_NODE_ACTION_RESET:
            a = spawnNodeActivate(8, 0);
            if (a != NULL) {
                a->state = ENEMY_DESPAWN_RESET;
            }
            break;
    }
}


void csCmdSetPositionPreset(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 x, y, z;
    switch (b) { // NUMERIC: position preset index: each case is the spot actor 5 is moved to
        case 0:
            x = 0x3A4; y = 6; z = 0x16A;
            break;
        case 1:
            x = 0x439; y = 0x7A; z = 0x20A;
            break;
        case 2:
            x = 0x35D; y = 0x7A; z = 0x237;
            break;
        case 3:
            x = 0x502; y = 0x11; z = 0x120;
            break;
        case 4:
            x = 0x28A; y = 0x12; z = 0x172;
            break;
    }
    actorListSetPosById(5, x, y, z);
}

u8 csCondVarLess(CsState *cs, s16 csId, s16 b, s16 c) {
    return cs->vars[b] < cs->vars[c];
}

u8 csCondCollectedSufficientItems(CsState *cs, s16 csId, s16 b, s16 c) {
    return mapHasCollectedSufficientItems();
}

u8 csCondWorldHubFlagSet(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 idx = mapGetHubWorldIndex(gCurrentWorldId, 0);
    if (idx >= 8) {
        idx = 0;
    }
    return flagGet(gWorldClearedFlags[idx], 0);
}


u8 csCondActorFacingPos(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 ang = mathAngleBetweenPoints2D((s16)gCsPosX, (s16)gCsPosZ, (s16)gPrimaryPlayerActor->x, (s16)gPrimaryPlayerActor->z);
    return mathAngleDistance(ang, gPrimaryPlayerActor->yaw) < 0x384;
}

extern u8 gPlayerCount;

s32 csFindPlayerSlotByModel(s32 cutsceneId, s32 b) {
    s32 i;
    Actor *actor;

    for (i = 0; i < gPlayerCount; i++) {
        if (gPlayerSlots[i].active != 0) {
            actor = gPlayerSlots[i].actor;
            if (actor->attachMode == 1 && actor->cutsceneId == cutsceneId && actor->attachPartId == b) {
                return i;
            }
        }
    }
    return -1;
}


s32 csCondFindPlayerSlotByModel(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 x, y, z;
    f32 rotX, rotY, rotZ, extra0, extra1;
    s32 id;
    s32 idx;
    u32 pad0;
    u32 pad1;

    idx = csFindPlayerSlotByModel(csId, c);
    if (idx < 0) {
        return 0;
    }
    id = gCsModelIds[b];
    if (csFindPlayerSlotByModel(id, c) != -1) {
        return 0;
    }
    modelSlotGetTransformVectors(id, &x, &y, &z, &rotX, &rotY, &rotZ, &extra0, &extra1, 1);
    actorAppendEvent(0, gPlayerSlots[idx].actor, PLAYER_EVENT_WARP_SHRINK, rotY * 11.377778f, 0, x, y, z);
    return 0;
}

u8 csCondIsMpGameMode5(CsState *cs, s16 csId, s16 b, s16 c) {
    return gMpSettings.gameMode == MP_MODE_CROWN_LIMIT;
}

s32 csCondDepositItem(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 q;
    s32 idx = csFindPlayerSlotByModel(csId, b);
    if (idx < 0) {
        return 0;
    }
    if (slotQueueGetValue(SLOT_COINS, idx)) {
        slotQueueAddValue(SLOT_INSTRUMENT_ENERGY, idx, 1);
        q = (f32)slotQueueGetValue(SLOT_INSTRUMENT_ENERGY, idx) / (f32)gMpSettings.limit;
        q = LERP(0.5f, 1.0f, q); // sfx pitch rises from 0.5 to 1.0 with the deposit count
        sfxPlayOnFreeSlot(0x2A1, 0x7FFF, 63.0f, q, 5, 0);
        return 1;
    }
    return 0;
}

s32 csCondPlayerNearFixedPoint(CsState *cs, s16 csId, s16 b, s16 c) {
    f64 dz = gPlayerSlots->camZ - 1274.0;
    f64 dx = gPlayerSlots->camX - 3081.0;
    if (dz * dz + dx * dx < 10000.0) {
        return 1;
    }
    return 0;
}

void csCmdDecayTargetPosCoord(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 absv;
    f32 ratio;

    if (cs->vars[b] > 0.0f) {
        absv = cs->vars[b];
    } else {
        absv = -cs->vars[b];
    }
    ratio = (f64)absv / cs->vars[c + 1];
    if (cs->vars[b] > 0.0) {
        if (cs->vars[c] < ratio) {
            cs->vars[c] = cs->vars[c] + 0.1;
        }
    } else if (-ratio < cs->vars[c]) {
        cs->vars[c] = cs->vars[c] - 0.1;
    }
    gCsRotX += cs->vars[c];
    if (gCsRotX > 8.0) {
        gCsRotX = 8.0f;
    }
    if (gCsRotX < -8.0) {
        gCsRotX = -8.0f;
    }
}

void csCmdRotXAdjust(CsState *cs, s16 csId, s16 b, s16 c) {
    if (gCsRotX > 1.2 || gCsRotX < -1.2) {
        if (gCsRotX > 0.0) {
            if (cs->vars[b] > -1.0) {
                cs->vars[b] = cs->vars[b] - 0.1;
            }
        } else if (cs->vars[b] < 1.0) {
            cs->vars[b] = cs->vars[b] + 0.1;
        }
        gCsRotX += cs->vars[b];
    } else {
        gCsRotX = 0.0f;
        cs->vars[b] = 0.0f;
    }
}


void csCmdSpawnFourNodeEntries(CsState *cs, s16 csId, s16 b, s16 c) {
    actorSpawnNodeEntryScaled(0x2F, gCsPosX, gCsPosY + 15.0f, gCsPosZ, 0, 1, -1, 0);
    actorSpawnNodeEntryScaled(0x2F, gCsPosX, gCsPosY + 15.0f, gCsPosZ, 0x400, 1, -1, 0);
    actorSpawnNodeEntryScaled(0x2F, gCsPosX, gCsPosY + 15.0f, gCsPosZ, 0x800, 1, -1, 0);
    actorSpawnNodeEntryScaled(0x2F, gCsPosX, gCsPosY + 15.0f, gCsPosZ, 0xC00, 1, -1, 0);
    effectSetDepth(1);
    effectCreateAtPosition(&sEffectSparkConfig, 2.5f, gCsPosX, gCsPosY + 30.0f, gCsPosZ);
}

typedef struct CsShakeCounter {
    /* 0x0 */ s32 armed;
    /* 0x4 */ s32 shakesLeft;
} CsShakeCounter;
typedef struct CsAnimPair {
    /* 0x0 */ s32 lastAnimA;
    /* 0x4 */ s32 lastAnimB;
} CsAnimPair;

void csCmdCamShakeOnAnim(CsState *cs, s16 csId, s16 b, s16 c) {
    u32 pad[4];
    s16 pad16;
    s16 anim;
    f32 animT;
    u8 animFlag;
    CsShakeCounter *p;
    PlayerState *ps;

    ps = gPlayerSlots->actor->customState;
    if (cs->data == NULL) {
        p = heapAlloc(8);
        cs->data = p;
        p->armed = 0;
        p->shakesLeft = 0;
    }
    p = cs->data;
    modelAnimEntryGetState(csId, 1, &anim, &animT, &animFlag);
    if (anim == 0) {
        p->shakesLeft = 10;
    }
    if (anim == 2 && animT >= 0.8) {
        if (p->shakesLeft != 0) {
            camStartShakeFromPoint(ps->camActor, 4, 0xB, gCsPosX, gCsPosY, gCsPosZ, 200.0f, 600.0f);
            p->shakesLeft--;
        }
    } else {
        p->armed = 0;
    }
    if (anim == 2) {
        cs->contactCallbacks = 1;
    } else {
        cs->contactCallbacks = 0;
    }
}

extern s16 gSfxSourceVoice[];
extern f32 gSfxVoicePitch[];

void csCmdPlayAnimSlotB(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 anim;
    f32 animT;
    u8 animFlag;
    u8 slot;

    if (cs->sfxSources[0] >= 0) {
        modelAnimEntryGetState(csId, b, &anim, &animT, &animFlag);
        slot = gSfxSourceVoice[cs->sfxSources[0]];
        gSfxVoicePitch[slot] = mathSinF((s16)((anim + animT) * 2048.0 - 1024.0)) * 0.3 + 1.3;
        gSfxVoiceModCounter[slot] = 1.0f;
    }
}

void csCmdPlayAnimSlot1(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 anim;
    f32 animT;
    u8 animFlag;
    u8 slot;

    if (cs->sfxSources[0] >= 0) {
        modelAnimEntryGetState(csId, 1, &anim, &animT, &animFlag);
        slot = gSfxSourceVoice[cs->sfxSources[0]];
        gSfxVoicePitch[slot] = mathSinF((s16)((anim << 11) / 27)) + 0.3;
        gSfxVoiceModCounter[slot] = 2.0f;
    }
}


void csCmdAllocAnimTracking(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 anim;
    f32 animT;
    u8 animFlag;
    s32 *p;

    if (cs->data == NULL) {
        p = heapAlloc(4);
        cs->data = p;
        *p = 0;
    }
    p = cs->data;
    modelAnimEntryGetState(csId, 1, &anim, &animT, &animFlag);
    if (*p == 0xB) {
        if (anim == 3) {
            *p = 3;
            sfxPlayFromTargetSlot(csId, 0x257, 0x78, 0x7F, 0xA, 0x50, 0.3f);
        }
    } else if (anim == 0xB) {
        *p = 0xB;
        sfxPlayFromTargetSlot(csId, 0x258, 0x78, 0x7F, 0xA, 0x50, 0.3f);
    }
}


void csCmdCameraShakeOnModelAnim(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 x;
    f32 y;
    f32 z;
    s16 anim;
    f32 animT;
    u8 animFlag;
    CsAnimPair *p;

    if (cs->data == NULL) {
        p = heapAlloc(8);
        cs->data = p;
        p->lastAnimA = 0;
        p->lastAnimB = 0;
    }
    p = cs->data;
    modelAnimEntryGetState(csId, 2, &anim, &animT, &animFlag);
    anim = anim + animT;
    if (anim == 0x28 || anim == 0x32) {
        if (anim != p->lastAnimA) {
            p->lastAnimA = anim;
            modelSlotGetNodePos(csId, 1, 3, &x, &y, &z);
            sfxPlayAtPositionPooled(x, y, z, 0x32, 0xFF, 0x7F, 0xA, 0x50, 0.3f, 0);
        }
    }
    modelAnimEntryGetState(csId, 3, &anim, &animT, &animFlag);
    if (anim == 0x14 || anim == 0x18) {
        if (anim != p->lastAnimB) {
            p->lastAnimB = anim;
            modelSlotGetNodePos(csId, 1, 2, &x, &y, &z);
            sfxPlayAtPositionPooled(x, y, z, 0x332, 0xFF, 0x7F, 0, 0x50, 0.3f, 0);
        }
    }
}

void csCmdSpawnSparksOnModelAnim(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 x;
    f32 y;
    f32 z;
    s16 anim;
    f32 animT;
    u8 animFlag;
    s32 *p;

    if (cs->data == NULL) {
        p = heapAlloc(4);
        cs->data = p;
        *p = 0;
    }
    p = cs->data;
    modelAnimEntryGetState(csId, 2, &anim, &animT, &animFlag);
    anim = anim + animT;
    if (anim == 0x22 || anim == 0x2E) {
        if (anim != *p) {
            *p = anim;
            modelSlotGetNodePos(csId, 1, 2, &x, &y, &z);
            sfxPlayAtPositionPooled(x, y, z, 0x257 + (anim == 0xA), 0xFF, 0x7F, 0xA, 0x50, 0.3f, 0);
        }
    }
}

void csCmdSpawnPuffsOnModelAnim(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 x;
    f32 y;
    f32 z;
    s16 anim;
    f32 animT;
    u8 animFlag;
    s32 *p;

    if (cs->data == NULL) {
        p = heapAlloc(4);
        cs->data = p;
        *p = 0;
    }
    p = cs->data;
    modelAnimEntryGetState(csId, 2, &anim, &animT, &animFlag);
    anim = anim + animT;
    if (anim != *p) {
        switch (anim) { // NUMERIC: model animation frame: puff sfx 0x3A every 12 frames
            case 0:
            case 0xC:
            case 0x18:
            case 0x24:
                *p = anim;
                modelSlotGetNodePos(csId, 1, 2, &x, &y, &z);
                sfxPlayAtPositionPooled(x, y, z, 0x3A, 0x50, 0x7F, 0, 0x50, 0.3f, 0);
                break;
        }
    }
}

void csCmdSfxOnAnimChange(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 anim;
    f32 animT;
    u8 animFlag;
    s32 *p;

    if (cs->data == NULL) {
        p = heapAlloc(4);
        cs->data = p;
        *p = 0x64;
    }
    p = cs->data;
    modelAnimEntryGetState(csId, 1, &anim, &animT, &animFlag);
    if (anim != *p) {
        *p = anim;
        sfxPlayFromTargetSlot(csId, 0x129, 0xFF, 0x7F, 3, 0x50, 0.3f);
    }
}

typedef struct {
    f32 x, y, z;
} CsTrailPoint;

typedef struct {
    CsTrailPoint pts[30];
    s32 anim[2];
} CsTrail;

extern f32 gCsPrevPosX;
extern f32 gCsPrevPosY;
extern f32 gCsPrevPosZ;
s16 gCsTrailHeadIndex = 0;

void csCmdSpawnParticleTrail(CsState *cs, s16 csId, s16 b, s16 c) {
    u32 pad0;
    u32 pad1;
    u32 pad2;
    CsTrail *tr;
    s16 idx;
    s16 prev;
    s32 i;
    s32 snd;
    f32 groundY;
    f32 floorY;
    s16 pad3;
    s16 anim;
    f32 animT;
    u8 animFlag;
    CsTrailPoint *pts;

    if (cs->data == NULL) {
        tr = heapAlloc(0x170);
        cs->data = tr;
        for (i = 0; i < 30; i++) {
            tr->pts[i].x = gCsPrevPosX;
            tr->pts[i].y = gCsPrevPosY;
            tr->pts[i].z = gCsPrevPosZ;
        }
    }
    tr = cs->data;
    pts = tr->pts;
    groundY = gCsPosY;
    if (collisionCheckGroundAtPoint(gCsPosX, gCsPosZ, &groundY)) {
        if (collisionGetWaterSurface(&floorY)) {
            gCsPosY = floorY;
        }
    } else {
        prev = gCsTrailHeadIndex - 1;
        if (prev < 0) {
            prev = 29;
        }
        gCsPosY = pts[prev].y;
    }
    pts[gCsTrailHeadIndex].x = gCsPosX;
    pts[gCsTrailHeadIndex].y = gCsPosY;
    pts[gCsTrailHeadIndex].z = gCsPosZ;
    idx = gCsTrailHeadIndex + 1;
    if (idx == 30) {
        idx = 0;
    }
    gCsRotY = mathAngleBetweenPointsRad(pts[idx].x, pts[idx].z, gCsPosX, gCsPosZ) * 57.29577637f + 270.0;
    if (gCsRotY > 360.0) {
        gCsRotY -= 360.0;
    }
    gCsTrailHeadIndex = idx;
    snd = 0x15;
    for (i = 0; i < 2; i++) {
        modelAnimEntryGetState(csId, i + 1, &anim, &animT, &animFlag);
        if (anim != tr->anim[i]) {
            tr->anim[i] = anim;
            if (anim == 0) {
                sfxPlayFromTargetSlot(csId, snd, 0xFF, 0x7F, 3, 0x46, 0.3f);
            }
        }
        snd = 0x14;
    }
}


void csCmdSetCeilAndFloorAtPos(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 ceil;
    f32 floor;
    u8 active;
    u8 state;

    state = 2;
    ceil = gCsPosY + 20.0f;
    if (collisionCheckGroundAtPoint(gCsPosX, gCsPosZ, &ceil) != 0 && collisionGetWaterSurface(&floor) != 0) {
        if (floor < ceil) {
            state = 0;
            gCsPosY = ceil;
        } else {
            state = 1;
            gCsPosY = floor;
        }
    }
    if (b != 0) {
        active = modelAnimEntryIsActive(csId, 1);
        if (state == 1 && active == 0) {
            modelAnimEntryStart(csId, 1, -1);
            modelAnimEntryStart(csId, 2, -1);
            return;
        }
        if (state == 0 && active != 0) {
            modelAnimEntryStop(csId, 1);
            modelAnimEntryStop(csId, 2);
        }
    }
}

typedef struct {
    s32 pause;
    s32 cooldown;
    s32 angle;
} CsSineState;


void csCmdSineMotionUpdate(CsState *cs, s16 csId, s16 b, s16 c) {
    CsSineState *p;
    s32 ang;
    s32 dist;

    if (cs->data == NULL) {
        p = heapAlloc(0xC);
        cs->data = p;
        p->pause = 0;
        p->cooldown = 0;
        p->angle = 0xDAC;
    }
    p = cs->data;
    effectNodeSetTargetAndStep(0, mathSinF(p->angle) * 60.0 + 40.0, 20.0f);
    if (p->pause == 0) {
        ang = p->angle;
        if (ang >= 0x2BC && ang < 0x2C6) {
            sfxPlayOnFreeSlot(0x359, 0x7FFF, 63.0f, 0.6f, 0, 0);
            ang = p->angle;
        }
        if ((ang >= 0x2EE && ang < 0x2F8) || (ang >= 0x960 && ang < 0x96A)) {
            if (cs->sfxSources[0] >= 0) {
                sfxSlotFreeSource(cs->sfxSources[0]);
                cs->sfxSources[0] = -1;
                ang = p->angle;
            }
        }
        if ((ang >= 0x410 && ang < 0x41A) || (ang >= 0xE74 && ang < 0xE7E)) {
            cs->sfxSources[0] = sfxSlotAllocateSource(csId, 0x138, 1, 1, 0x78, 1.0f, -1);
            ang = p->angle;
        }
        dist = ang - 0x400 > 0 ? ang - 0x400 : 0x400 - ang;
        if (dist < 10 || (ang - 0xC00 > 0 ? ang - 0xC00 : 0xC00 - ang) < 10) {
            if (p->cooldown == 0) {
                p->pause = 0x12C;
            }
        }
        if (p->cooldown != 0) {
            p->cooldown--;
        }
        p->angle = (p->angle + 10) & 0xFFF;
    } else {
        p->pause--;
        if (p->pause == 0) {
            p->cooldown = 10;
        }
    }
}

s32 gCsBeatRampPeak = 0x50;
s32 gCsBeatRampInterval = 1;
s32 gCsBeatTopSpeedHold = 0x1E;
s32 gCsBeatCoastSpeed = 0x19;
s32 gCsBeatInitialPeriod = 0x82;
s32 gCsBeatPeriodStep = 5;
f32 gCsBeatStopTolerance = 0.08f;
s32 gCsBeatRampStep = 2;
s32 D_807482D4 = 2;
f32 gCsBeatAltStopTime = 0.95f;

enum CsBeatPhase {
    CS_BEAT_RAMP_UP = 0,
    CS_BEAT_TOP_SPEED = 1,
    CS_BEAT_COAST_TO_STOP = 2,
    CS_BEAT_WAIT = 3
};

typedef struct {
    s32 phase;
    s32 timer;
    s32 parity;
    s32 period;
    s32 lastBeat;
    s32 ambientTimer;
} CsBeatState;


void csCmdBeatSyncAnimation(CsState *cs, s16 csId, s16 b, s16 c) {
    CsBeatState *p;
    s16 frame;
    s16 anim;
    s32 pad;
    f32 animT;
    f32 target;
    u8 animFlag;
    f32 d;

    if (cs->data == NULL) {
        p = heapAlloc(0x18);
        cs->data = p;
        p->phase = CS_BEAT_RAMP_UP;
        p->timer = 0;
        p->parity = 0;
        p->period = gCsBeatInitialPeriod;
        p->lastBeat = 0;
        p->ambientTimer = 0x14;
    }
    p = cs->data;
    frame = modelAnimEntryGetUnkC(csId, 1);
    switch (p->phase) {
        case CS_BEAT_RAMP_UP:
            if (p->timer == 0) {
                p->timer = gCsBeatRampInterval;
                frame = frame + gCsBeatRampStep;
                modelAnimEntrySetUnkC(csId, 1, frame);
                if (frame >= gCsBeatRampPeak) {
                    p->phase = CS_BEAT_TOP_SPEED;
                    p->timer = gCsBeatTopSpeedHold;
                }
            } else {
                p->timer--;
            }
            break;
        case CS_BEAT_TOP_SPEED:
            p->timer--;
            if (p->timer == 0) {
                p->phase = CS_BEAT_COAST_TO_STOP;
            }
            break;
        case CS_BEAT_COAST_TO_STOP:
            if (gCsBeatCoastSpeed < frame) {
                frame = frame - 1;
                modelAnimEntrySetUnkC(csId, 1, frame);
            } else {
                modelAnimEntryGetState(csId, 1, &anim, &animT, &animFlag);
                if (p->parity != 0) {
                    target = 0.5f;
                } else {
                    target = gCsBeatAltStopTime;
                }
                d = target < animT ? animT - target : -(animT - target);
                if (d < gCsBeatStopTolerance) {
                    modelAnimEntrySetUnkC(csId, 1, 0);
                    modelAnimEntrySetTime(csId, 1, anim, target);
                    p->phase = CS_BEAT_WAIT;
                    p->timer = p->period;
                    p->parity ^= 1;
                    modelAnimEntryStart(csId, 2, 1);
                }
            }
            break;
        case CS_BEAT_WAIT:
            p->timer--;
            if (cs->stateBytes[0] == 2) {
                p->timer = 0;
                cs->nextStateBytes[0] = 1;
                p->period = p->period - gCsBeatPeriodStep;
            }
            if (p->timer == 0) {
                p->phase = CS_BEAT_RAMP_UP;
                p->timer = 0;
                modelAnimEntryStart(csId, 2, 1);
            }
            break;
    }
    modelAnimEntryGetState(csId, 1, &anim, &animT, &animFlag);
    if (p->lastBeat != (anim & 2)) {
        sfxPlayFromTargetSlot(csId, 0x1DF, 0xFF, frame * 0.25 + 5.0, 0, 0x50, 0.3f);
        p->lastBeat = anim & 2;
    }
    p->ambientTimer--;
    if (p->ambientTimer <= 0) {
        sfxPlayOnFreeSlot(0x34E + ((randomNonNegative() >> 15) % 100 >= 0x33), 0x7FFF, 63.0f, 1.0f, 0x1E, 0);
        p->ambientTimer = (randomNonNegative() >> 15) % 30 + 0x3C;
    }
}


void csCmdAnimProgressFromCounter(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 t;
    s32 idx;

    idx = mapGetHubWorldIndex(gCurrentWorldId, 0);
    t = (f32)(u32)gLevelCollectibleCounts[idx] / (f32)(u32)gWorldBananaDeliveryGoals[idx];
    if (t > 1.0) {
        t = 1.0f;
    }
    if (b == 0) {
        t = 1.0f - t;
    }
    modelAnimEntrySetTime(csId, 1, 0, t);
    modelAnimEntrySetUnkC(csId, 1, 0);
}


void csCmdAnimProgressFromHubItems(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 anim;
    f32 cur;
    u8 flag;
    f32 ratio;
    u8 idx;

    idx = mapGetHubWorldIndex(gCurrentWorldId, 0);
    ratio = (f32)gLevelCollectibleCounts[idx] / (f32)gWorldBananaDeliveryGoals[idx];
    if (ratio > 1.0) {
        ratio = 1.0f;
    }
    if (b == 0) {
        ratio = 1.0f - ratio;
    }
    modelAnimEntryGetState(csId, 1, &anim, &cur, &flag);
    modelAnimEntrySetUnkC(csId, 1, 0);
    if (cur > ratio) {
        cur = cur - 0.1;
        if (cur < ratio) {
            cur = ratio;
        }
    } else {
        cur = cur + 0.1;
        if (ratio < cur) {
            cur = ratio;
        }
    }
    if (b != 0) {
        if (cur >= 0.999 && ratio >= 0.999) {
            cs->stateBytes[0] = 0x14;
        }
    } else {
        if (cur <= 0.001 && ratio <= 0.001) {
            cs->stateBytes[0] = 0x14;
        }
    }
    modelAnimEntrySetTime(csId, 1, anim, cur);
    modelAnimEntryStart(csId, 1, 1);
}

void csCmdAnimStepInterpolate(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 anim;
    f32 t;
    u8 flag;
    s32 *p;
    f32 v;
    f32 w;

    if (cs->data == NULL) {
        p = heapAlloc(4);
        cs->data = p;
        *p = 0;
    }
    p = cs->data;
    modelAnimEntryGetState(csId, 1, &anim, &t, &flag);
    if (anim != *p) {
        switch (anim) { // NUMERIC: model anim frame index from modelAnimEntryGetState: sfx 0x8E at frame 15, 0x8F at frame 0
            case 0xF:
                sfxPlayAtPositionPooled(gModelSlots[csId].x, gModelSlots[csId].y + 300.0f, gModelSlots[csId].z, 0x8E, 0xFF, 0x50, 0, 0x50, 0.3f, 0);
                break;
            case 0:
                sfxPlayAtPositionPooled(gModelSlots[csId].x, gModelSlots[csId].y + 300.0f, gModelSlots[csId].z, 0x8F, 0xFF, 0x64, 0, 0x50, 0.3f, 0);
                break;
        }
        *p = anim;
    }
    v = (anim + t) / 31.0 * 11.0;
    w = (v - (s32)v) * 64.0;
    modelSlotSetNodeFrame(csId, 1, (s32)v, (s32)w);
    modelSlotSetNodeFrame(csId, 2, (s32)v, (s32)w);
    modelSlotSetNodeFrame(csId, 3, (s32)v, (s32)w);
    modelSlotSetNodeFrame(csId, 4, (s32)v, (s32)w);
}



void csCmdFindNearestActorToCamera(CsState *cs, s16 csId, s16 b, s16 c) {
    Actor *best;
    f32 bestDist;
    Actor *a;
    f32 dx;
    f32 dy;
    f32 dz;
    PlayerState *ps;
    f32 d;
    u16 id;
    s32 i;

    best = NULL;
    bestDist = 99999.0f;
    ps = gPrimaryPlayerActor->customState;
    if (cs->hitId != 0) {
        id = cs->hitActorType;
        for (i = 0; i < gActiveActorCount; i++) {
            a = gActiveActors[i].actor;
            if (a->actorType == id) {
                dx = a->x - gCsPosX;
                dy = a->y - gCsPosY;
                dz = a->z - gCsPosZ;
                d = dx * dx + dy * dy + dz * dz;
                if (d < bestDist) {
                    bestDist = d;
                    best = a;
                }
            }
        }
        if (best != NULL) {
            actorAppendCallback(best, 0, ACTOR_CB_DAMAGE_REACTION, 0, 0, NULL);
        }
        if (b == 0 && best != NULL && best->actorType == ACTOR_FLOUR_BARREL) {
            ps->stateFlags &= 0xFFDFFFFF;
        }
    }
}


typedef struct CsPatBuf {
    /* 0x0 */ u8 buf[4];
    /* 0x4 */ u8 head;
    /* 0x5 */ u8 tail;
} CsPatBuf;

void csCmdPatternBufferMatch(CsState *cs, s16 csId, s16 b, s16 c) {
    CsPatBuf *p;
    u8 full;
    u8 pat[4];
    s8 i;

    full = 0;
    if (cs->data == NULL) {
        p = heapAlloc(6);
        cs->data = p;
        p->head = 0;
        p->tail = 0;
    }
    p = cs->data;
    if (b == -1) {
        p->head = 0;
        p->tail = 0;
        return;
    }
    switch (gModelSlots[hashTableLookup(csId)].csModelId) {
        case 0x41:
            pat[0] = 2; pat[1] = 4; pat[2] = 3; pat[3] = 1;
            break;
        case 0x40:
            pat[0] = 4; pat[1] = 2; pat[2] = 1; pat[3] = 3;
            break;
        case 0x3F:
            pat[0] = 1; pat[1] = 3; pat[2] = 2; pat[3] = 4;
            break;
    }
    p->buf[p->head] = b;
    i = p->head;
    p->head++;
    if (p->head == 4) {
        p->head = 0;
    }
    if (p->head == p->tail) {
        full = 1;
        p->tail++;
        if (p->tail == 4) {
            p->tail = 0;
        }
    }
    if (full) {
        s32 k;
        for (k = 0; k < 4; k++) {
            if (pat[k] != p->buf[i]) {
                return;
            }
            i--;
            if (i < 0) {
                i = 3;
            }
        }
        cs->nextStateBytes[0] = 5;
    }
}

typedef struct CsSeqBuf {
    /* 0x0 */ u8 buf[5];
    /* 0x5 */ u8 head;
    /* 0x6 */ u8 tail;
} CsSeqBuf;

void csSeqMatch(CsState *cs, s16 csId, s16 val, u8 *pat, s32 len, s16 okId, s16 failId) {
    CsSeqBuf *p;
    s8 i;
    s32 cnt;
    s32 j;

    if (cs->data == NULL) {
        p = heapAlloc(7);
        cs->data = p;
        p->head = 0;
        p->tail = 0;
    }
    p = cs->data;
    p->buf[p->head] = val;
    i = p->head;
    p->head++;
    if (len == p->head) {
        p->head = 0;
    }
    if (p->head == p->tail) {
        p->tail++;
        if (len == p->tail) {
            p->tail = 0;
        }
        cnt = len;
    } else {
        cnt = p->head - p->tail;
    }
    for (j = len - cnt; j < len; j++) {
        if (pat[j] != p->buf[i]) {
            if (failId != -1) {
                cs->nextStateBytes[0] = failId;
            }
            p->head = 0;
            p->tail = 0;
            return;
        }
        i--;
        if (i < 0) {
            i = len - 1;
        }
    }
    if (okId != -1 && len == cnt) {
        cs->nextStateBytes[0] = okId;
    }
}

void csCmdSeqMatchPattern4(CsState *cs, s16 csId, s16 val, s16 c) {
    u8 pat[4] = { 4, 3, 2, 1 };

    csSeqMatch(cs, csId, val, pat, 4, 5, 0x14);
}

void csCmdSeqMatchPattern5(CsState *cs, s16 csId, s16 val, s16 c) {
    u8 pat[5] = { 2, 3, 1, 1, 2 };

    csSeqMatch(cs, csId, val, pat, 5, 4, 0x14);
}

void csCmdSeqMatchPattern3(CsState *cs, s16 csId, s16 val, s16 c) {
    u8 pat[3] = { 3, 4, 1 };

    csSeqMatch(cs, csId, val, pat, 3, 7, 0x14);
}

void csCmdSeqMatchPattern4B(CsState *cs, s16 csId, s16 val, s16 c) {
    u8 pat[4] = { 3, 2, 1, 0 };

    csSeqMatch(cs, csId, val, pat, 3, 7, 0x14);
}

void csCmdRandomizeCutsceneTimer(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 old;

    old = cs->alphaTarget;
    cs->alphaStep = 0xFF;
    cs->alphaOverride = 1;
    if ((randomNonNegative() >> 15) % 100 > 40) {
        cs->alphaTarget = 0;
    } else {
        cs->alphaTarget = 0xFF;
    }
    if (old != cs->alphaTarget) {
        sfxPlayOnFreeSlot(0x8A, 0xBB8, 63.0f, 1.0f, 0x1E, 0);
    }
}


void csCmdSpawnBurstColoredLights(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 *q;
    f32 x;
    f32 y;
    f32 z;
    f64 g;
    f64 bl;

    if (b != CS_BURST_AT_CUTSCENE_POS) {
        modelSlotGetNodePos(csId, 1, 1, &x, &y, &z);
    }
    cs->lightYOffset = y - gCsPosY;
    if (cs->data == NULL) {
        q = heapAlloc(4);
        cs->data = q;
        *q = 0;
    }
    q = cs->data;
    switch (b) {
        case CS_BURST_AT_NODE:
        case CS_BURST_AT_CUTSCENE_POS:
            sfxPlayAtPositionPooled(x, y, z, 0x305, 0x64, 0x7F, 0, 0, 0.0f, 0);
            actorSpawn(0xB3, 0x5D);
            gSpawnedActor->sub4->scaleX = gSpawnedActor->sub4->scaleX * 3.2;
            gSpawnedActor->sub4->scaleY = gSpawnedActor->sub4->scaleY * 3.2;
            gSpawnedActor->sub4->scaleZ = gSpawnedActor->sub4->scaleZ * 3.2;
            gSpawnedActor->flags |= 0x400;
            actorScriptStart(gSpawnedActor, 0x335);
            if (b == CS_BURST_AT_CUTSCENE_POS) {
                gSpawnedActor->x = gCsPosX;
                gSpawnedActor->y = gCsPosY;
                gSpawnedActor->z = gCsPosZ;
                break;
            }
            gSpawnedActor->x = x;
            gSpawnedActor->y = y;
            gSpawnedActor->z = z;
        case 1:
        case 3:
        case 4:
            if (*q >= 2) {
                *q -= 2;
            } else {
                *q = 0;
                break;
            }
        case CS_BURST_LIGHT_FULL:
            if (b == CS_BURST_LIGHT_FULL) {
                *q = 0xFF;
            }
            lightSetRadius(0x1388);
            g = c != 0 ? *q * 0.27 : *q;
            bl = c != 0 ? *q * 0.63 : *q;
            lightAdd(x, y - 50.0f, z, 0.0f, 0.0f, 0.0f, 240.0f, LIGHT_POINT, (u32)g, (u32)bl, *q);
            break;
    }
}


void csCmdSlotQueuePurchaseFlag(CsState *cs, s16 csId, s16 b, s16 c) {
    if (slotQueueGetValue(SLOT_COINS, 0) >= 2) {
        slotQueueUpdate(SLOT_COINS, 0, 0);
        slotQueueAddValue(SLOT_COINS, 0, -2);
        flagSet(0x83, 1, 0);
    }
}

void csCmdSumFlagsE6ThroughEA(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 sum;

    sum = flagGet(0xE6, 0);
    sum += flagGet(0xE8, 0);
    sum += flagGet(0xE9, 0);
    sum += flagGet(0xE7, 0);
    sum += flagGet(0xEA, 0);
    cs->nextStateBytes[0] = sum;
}

s32 csCondFlags82Or83(CsState *cs, s16 csId, s16 b, s16 c) {
    if (flagGet(0x82, 0) == 0) {
        return 1;
    }
    if (flagGet(0x83, 0) != 0) {
        return 1;
    }
    return 0;
}


u8 csCondCheckSlotMapIndex(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 idx;
    u8 v;

    idx = mapGetHubWorldIndex(gCurrentWorldId, 0);
    if (idx >= 8) {
        idx = 0;
    }
    v = gWorldRequiredKongs[idx];
    return gPlayerCharacterId[0] == v;
}

extern s16 gWorldGoldenBananaGoals[];

u8 csCondCheckFrameTimingMap(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 idx;

    idx = frameTimingGetMapIndex();
    return (s16)inventoryGetGoldenBananaTotal() >= gWorldGoldenBananaGoals[idx];
}


u8 csCondCheckKongItems(CsState *cs, s16 csId, s16 b, s16 c) {
    u32 padA, padB;
    s32 idx;
    u8 res = 0;
    s32 cur;
    KongInventory *row;
    s32 lim;

    switch (b) {
        default:
            idx = 0;
            break;
        case ACTOR_PLAYER_DIDDY:
            idx = 1;
            break;
        case ACTOR_PLAYER_LANKY:
            idx = 2;
            break;
        case ACTOR_PLAYER_TINY:
            idx = 3;
            break;
        case ACTOR_PLAYER_CHUNKY:
            idx = 4;
            break;
    }
    cur = frameTimingGetMapIndex();
    row = &gPlayerInventoryTable[0].kong[idx];
    lim = row->unk5 & 0x7F;
    if (lim == cur) {
        res = 1;
        if (c == 0 && (row->unk5 & 0x80)) {
            res = 0;
        }
    } else if (cur < lim) {
        res = 1;
    }
    if (res == 1 && c == 2) {
        row->unk5 &= 0x7F;
    }
    return res;
}

s32 csCondCheckAllKongs(CsState *cs, s16 csId, s16 b, s16 c) {
    s32 res = 0;
    u8 i;

    for (i = 2; i < 7; i++) {
        if (csCondCheckKongItems(cs, csId, i, 1) == 0) {
            res = 1;
        }
    }
    return res;
}

enum CsBobPulsePhase {
    CS_BOB_PULSE_GROW = 0,
    CS_BOB_PULSE_SHOW = 1,
    CS_BOB_PULSE_PAUSED = 2,
    CS_BOB_PULSE_SHRINK = 3
};

// Per-effect state of csEffectBobAndPulseUpdate, heapAlloc'd into EffectNode.allocation on the first frame.
typedef struct CsBobPulseState {
    /* 0x0 */ s16 phase;
    /* 0x2 */ s16 unk2;
    /* 0x4 */ f32 baseY; // spawn height the effect bobs around
} CsBobPulseState;

extern s8 gCsHintFinished;
extern s8 gCsHintIndex;

void csEffectBobAndPulseUpdate(EffectNode *e, u8 *flag) {
    CsBobPulseState *s;

    if (e->allocation == NULL) {
        s = heapAlloc(8);
        e->allocation = s;
        s->phase = CS_BOB_PULSE_GROW;
        s->unk2 = 0;
        s->baseY = e->y;
    }
    s = e->allocation;
    switch (s->phase) {
        case CS_BOB_PULSE_GROW:
            e->scaleX = e->scaleX + 0.015;
            if (e->scaleX > 0.5) {
                e->scaleX = 0.5f;
                s->phase = CS_BOB_PULSE_SHOW;
            }
            break;
        case CS_BOB_PULSE_SHOW:
            if (camIsPathPaused() != 0) {
                s->phase = CS_BOB_PULSE_PAUSED;
            }
            if (camIsCutsceneActive() == 0) {
                s->phase = CS_BOB_PULSE_PAUSED;
            }
            break;
        case CS_BOB_PULSE_PAUSED:
            if (camIsPathPaused() == 0 || camIsCutsceneActive() == 0) {
                s->phase = CS_BOB_PULSE_SHRINK;
                sfxPlayOnFreeSlot(0x2E8, 0x7FFF, 63.0f, 1.0f, 0, 0);
            }
            break;
        case CS_BOB_PULSE_SHRINK:
            e->scaleX = e->scaleX - 0.015;
            if (e->scaleX < 0.0) {
                gCsHintFinished = 1;
                e->scaleX = 0.0f;
                *flag = 1;
            }
            break;
    }
    if (s->phase != CS_BOB_PULSE_SHRINK) {
        e->y = mathSinF((gFrameCounter * 0x3C) & 0xFFF) * 2.75f + s->baseY;
    }
    e->scaleY = e->scaleX;
}

extern EffectGridAsset gEffectSpriteWrinkly;

void csCmdSpawnActorAtPoint(CsState *cs, s16 csId, s16 b, s16 c) {
    effectSetColor(0xFF, 0xFF, 0xFF, 0x80);
    effectSetCallback(csEffectBobAndPulseUpdate);
    effectSetDuration(-1);
    effectSetDepth(1);
    effectSetFrameDelay(2);
    effectCreateAtPosition(&gEffectSpriteWrinkly, 0.0f, gCsPosX, gCsPosY + 17.5, gCsPosZ);
    actorSpawn(0x9C, 0x53);
    gSpawnedActor->x = gCsPosX;
    gSpawnedActor->y = gCsPosY;
    gSpawnedActor->z = gCsPosZ;
    gSpawnedActor->yaw = gCsRotY * 4096.0f / 360.0f;
    if (gCurrentMap == MAP_FUNGI_FOREST_LOBBY || (gCurrentMap == MAP_ANGRY_AZTEC_LOBBY && b == 4)) {
        gSpawnedActor->yaw += 0x800;
    }
    camStartPath(gSpawnedActor, 0x22, 5);
    sfxAllocateChannel(0xAB, 1.0f);
    sfxPlayOnFreeSlot(0x2EA, 0x7FFF, 63.0f, 1.0f, 0, 0);
    gCsHintIndex = b;
    gCsHintFinished = 0;
}


u8 csCondAudioFlag(CsState *cs, s16 csId, s16 b, s16 c) {
    if (gCsHintFinished) {
        sfxStopChannel(0xAB, 0);
    }
    return gCsHintFinished;
}


u8 csCondActorInFront(CsState *cs, s16 csId, s16 b, s16 c) {
    f32 s;
    f32 d;
    f32 co;
    f32 r;
    s16 angle;

    angle = gCsRotY * 4096.0f / 360.0f;
    s = mathSinF(angle);
    co = mathCosF(angle);
    d = gCsPosX * s + gCsPosZ * co;
    d = -d;
    r = (gPrimaryPlayerActor->x * s + co * gPrimaryPlayerActor->z) + d;

    return r > 6.0;
}

u8 csCondTrue(CsState *cs, s16 csId, s16 b, s16 c) {
    return 1;
}

extern s8 gActiveRingIdx;

void csCmdSetFlag1C1Or1C2(CsState *cs, s16 csId, s16 b, s16 c) {
    s16 flag;

    if (gActiveRingIdx == 5) {
        flag = 0x1C1;
    } else {
        flag = 0x1C2;
    }
    flagSet(flag, 1, 0);
}

extern u8 gCurrentPlayerIndex;

u8 csCondKongHasHubItems(CsState *cs, s16 csId, s16 b, s16 c) {
    PlayerInventory *p = &gPlayerInventoryTable[gCurrentPlayerIndex];
    s32 idx = mapGetHubWorldIndex(gCurrentWorldId, 0);

    return p->kong[gPlayerCharacterId[gCurrentPlayerIndex]].coloredBananas[idx] > 0;
}


u8 csCondCountFlags261Ge4(CsState *cs, s16 csId, s16 b, s16 c) {
    return flagCountRange(0x261, 0xA, 0) >= 4;
}

