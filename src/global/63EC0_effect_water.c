#include "common.h"
#include "actor.h"
#include "map.h"
#include "render.h"
#include "sched.h"
#include "water.h"
#include "proto/global/15050_heap.h"
#include "proto/global/166A0_random.h"
#include "proto/global/2F550_map_render.h"
#include "proto/global/55B20_map_chunk.h"
#include "proto/global/5E2F0_light.h"
#include "proto/global/63EC0_effect_water.h"
#include "proto/global/6AD90_collision.h"

enum WaterHeightMode {
    WATER_HEIGHT_WAVES = 0,
    WATER_HEIGHT_RIPPLE = 1,
    WATER_HEIGHT_RIPPLE_EDGE_FADE = 2
};

#define WRITE_GFX(pkt, _w0, _w1) { Gfx *_g = (Gfx *)(pkt); _g->words.w0 = (_w0); _g->words.w1 = (u32)(_w1); }

// One water surface type (WaterSurfaceDef.type indexes gWaterTypeTable).
typedef struct EffectTableEntry {
    void (*loadTextures)(u8);
    Gfx *(*buildGdl)(Gfx *, WaterSurface *, u8);
    void (*step)(WaterSurface *);
    void *texture;
    void *texture2; // the CI4 palette (row 1) or the second multi-block texture (row 7)
    u8 loaded;
    u8 heightMode;
    u8 drawPass;
    u8 pad17;
} EffectTableEntry; // size = 0x18

// This TU's .data (0x80748A90-0x80748B6C + 4-byte TU pad): the per-type effect table.
EffectTableEntry gWaterTypeTable[9] = {
    { effectInitTextureTableRGBA32, effectBuildGdlTexture32x32RGBA, effectNodeStepUVAndPos, NULL, NULL, 0, 0, 1, 0 },
    { effectInitTextureTableCI4, effectBuildGdlTexture64x64CI4, effectNodeUpdateAlphaOffset, NULL, NULL, 0, 0, 0, 0 },
    { effectInitTextureTable0, effectBuildMipmapGdl, effectNoopCallback1, NULL, NULL, 0, 1, 0, 0 },
    { effectInitTextureTableRGBA32, effectBuildGdlTexture32x32RGBAWithPrim, effectNodeStepUVAndPos, NULL, NULL, 0, 0, 1, 0 },
    { effectInitTextureTable2, effectBuildMipmapGdlDup, effectNoopCallback3, NULL, NULL, 0, 2, 0, 0 },
    { effectInitTextureTable3, effectBuildSingleTextureGdl, effectNodeUpdateAlphaOffset, NULL, NULL, 0, 0, 1, 0 },
    { effectInitTextureTable4, effectBuildSingleTextureGdlDup, effectNodeUpdateAlphaOffset, NULL, NULL, 0, 0, 0, 0 },
    { effectInitTextureTableDual, effectBuildMultiBlockTextureGdl, effectNodeUpdateDualAlphaOffset, NULL, NULL, 0, 0, 1, 0 },
    { effectInitTextureTable1, effectBuildMipmapGdlWrapper, effectNoopCallback2, NULL, NULL, 0, 1, 0, 0 },
};
s32 sMultiBlockTexShift = -2;

extern WaterSurface *gEffectNodeList;
extern u8 gGfxBufferIndex;
extern u8 gWaterRippleActive;
extern f32 gWaterRippleCenter[2];
extern f32 gWaterRippleMaxAmplitude;
extern f32 gWaterRippleAmplitude;
extern f32 gWaterRippleAmplitudeRate;
extern f32 gWaterRippleRadius;
extern f32 gWaterRippleRadiusRate;
extern f32 gWaterRippleMaxRadius;
extern f32 gWaterRippleFalloffStart;

extern s32 gCurrentMap;

void effectWaterInitNodes(MapFileHeader *mapData) {
    u8 pad[0x1C];
    s32 i;
    WaterSurfaceDef *base;
    WaterSurface **pNextNode;
    s32 count;

    for (i = 0; i < 9; i++) {
        gWaterTypeTable[i].loaded = 0;
    }
    pNextNode = &gEffectNodeList;
    gEffectNodeList = NULL;

    count = *(u8 *)(mapData->waterSurfacesOff + (u8 *)mapData + 3);
    gWaterRippleActive = 0;

    if (count == (count * 0)) { // FAKE: extra use of count steers the v0/v1 pick
        return;
    }
    base = (WaterSurfaceDef *)(mapData->waterSurfacesOff + (u8 *)mapData + 4);
    for (i = 0; i < count; i++) {
        WaterSurface *node = heapAlloc(sizeof(WaterSurface));
        s32 gridDimX;
        s32 gridDimZ;
        s32 gdlCmdCount;
        u8 waterType;
        EffectTableEntry *typeEntry;

        *pNextNode = node;
        node->sub = &base[i];
        node->gridStep = base[i].gridStep;
        node->level = 0.0f;
        node->levelStep = 0.0f;
        node->targetLevel = 0.0f;
        node->wavePhaseX = 0;
        node->wavePhaseZ = 0;
        node->wobblePhaseX = 0;
        node->wobblePhaseZ = 0;
        node->hazardFlags = 0;
        node->primAlpha = 0;
        node->targetAmpX = base[i].waveAmpX;
        node->targetAmpZ = base[i].waveAmpZ;
        node->ampStep = 0.0f;
        node->forceVisible = 0;
        pNextNode = &node->next;

        switch (gCurrentMap) {
        case MAP_FUNGI_FOREST_BOSS:
        case MAP_ANGRY_AZTEC_BOSS:
            if (i == 0) {
                node->forceVisible = 1;
            }
            break;
        }

        gridDimX = ((base[i].maxX - base[i].minX) / base[i].gridStep) + 1;
        gridDimZ = ((base[i].maxZ - base[i].minZ) / base[i].gridStep) + 1;
        node->vtxCount = (gridDimX + 1) * (gridDimZ + 1);

        node->meshVtx[0] = heapAlloc(node->vtxCount * sizeof(Vtx));
        effectWaterSetMeshPositionsUV(node->meshVtx[0], node);
        effectWaterSetMeshHeightsAlpha(node->meshVtx[0], node);

        node->meshVtx[1] = heapAlloc(node->vtxCount * sizeof(Vtx));
        effectWaterSetMeshPositionsUV(node->meshVtx[1], node);
        effectWaterSetMeshHeightsAlpha(node->meshVtx[1], node);

        gdlCmdCount = (gridDimX * gridDimZ) + (((gridDimX / 16) + 1) * gridDimZ * 2);
        gdlCmdCount += 0xC8;
        node->meshGdl[0] = heapAlloc(gdlCmdCount * sizeof(Gfx));
        node->meshGdl[1] = heapAlloc(gdlCmdCount * sizeof(Gfx));

        waterType = base[i].type;
        typeEntry = &gWaterTypeTable[waterType];
        if (typeEntry->loaded == 0) {
            typeEntry->loadTextures(waterType);
            typeEntry->loaded = 1;
        }
        node->next = NULL;
    }
}

void effectNodeSetTargetPosition(s32 nodeIndex, f32 targetX, f32 targetY, f32 targetZ) {
    WaterSurface *node = gEffectNodeList;

    if (node != NULL && nodeIndex != 0) {
        do {
            node = node->next;
            nodeIndex--;
            if (node == NULL) {
                break;
            }
        } while (nodeIndex != 0);
    }
    if (node != NULL) {
        node->targetAmpX = targetX;
        node->targetAmpZ = targetY;
        node->ampStep = targetZ;
    }
}

void effectNodeApproachTargetPos(WaterSurface *node) {
    if (node->sub->waveAmpX < node->targetAmpX) {
        node->sub->waveAmpX += node->ampStep;
        if (node->targetAmpX < node->sub->waveAmpX) {
            node->sub->waveAmpX = node->targetAmpX;
        }
    } else {
        node->sub->waveAmpX -= node->ampStep;
        if (node->sub->waveAmpX < node->targetAmpX) {
            node->sub->waveAmpX = node->targetAmpX;
        }
    }

    if (node->sub->waveAmpZ < node->targetAmpZ) {
        node->sub->waveAmpZ += node->ampStep;
        if (node->targetAmpZ < node->sub->waveAmpZ) {
            node->sub->waveAmpZ = node->targetAmpZ;
        }
    } else {
        node->sub->waveAmpZ -= node->ampStep;
        if (node->sub->waveAmpZ < node->targetAmpZ) {
            node->sub->waveAmpZ = node->targetAmpZ;
        }
    }
}

u8 effectGetTableFlag(WaterSurface *node) {
    return gWaterTypeTable[node->sub->type].heightMode;
}

void effectUpdateNodes(void) {
    WaterSurface *node = gEffectNodeList;

    while (node != NULL) {
        node->flags = 0;
        effectNodeApproachTargetPos(node);
        node = node->next;
    }
    if (!(gGlobalPauseFlags & 2)) {
        waterRippleStep();
    }
}

extern f32 gViewFarClip;
extern PlayerStruct *gPlayerSlots;

void effectWaterUpdateMeshes(f32 camX, f32 camY, f32 camZ, u8 playerIndex) {
    WaterSurface *node;
    PlanePoly *bspBounds;
    s32 hasInvertedMtx;
    f32 maxWaveHeight;
    PlanePoly frustumBounds[5];
    f32 baseHeight;
    s32 pad;
    f32 playerMtx[4][4];
    f32 invPlayerMtx[4][4];

    node = gEffectNodeList;
    hasInvertedMtx = 0;

    if (node != NULL) {
        do {
            if (effectCheckTargetActive(node->sub) != 0 && !(node->flags & 1)) {
                baseHeight = (f32)node->sub->surfaceY + node->level;
                maxWaveHeight = node->sub->waveAmpZ + node->sub->waveAmpX;
                if (node->sub->chunkCount == 1) {
                    bspBounds = &gMapChunks[node->sub->chunkIds[0]].frustum[0];
                } else {
                    if (hasInvertedMtx == 0) {
                        guMtxL2F(playerMtx, &gPlayerSlots[playerIndex].viewMtx[gGfxBufferIndex]);
                        hasInvertedMtx = 1;
                        matrix4Invert(invPlayerMtx, playerMtx);
                    }
                    bspBounds = frustumBounds;
                    effectNodeComputeBounds(node, camX, camY, camZ, playerIndex, invPlayerMtx, frustumBounds);
                }
                if (mapBspBoxInFrustum(node->sub->minX, (s16)(baseHeight - maxWaveHeight), node->sub->minZ, node->sub->maxX,
                                  (s32)(baseHeight + maxWaveHeight), node->sub->maxZ, camX, camY, camZ, gViewFarClip, bspBounds) != 0 || node->forceVisible != 0) {
                    if (node->sub->wobbleAmpX != 0.0 || node->sub->wobbleAmpZ != 0.0) {
                        effectWaterSetMeshPositionsUV(node->meshVtx[gGfxBufferIndex], node);
                    }
                    if (node->sub->waveAmpX != 0.0 || node->sub->waveAmpZ != 0.0) {
                        effectWaterSetMeshHeightsAlpha(node->meshVtx[gGfxBufferIndex], node);
                    }
                    effectWaterSetMeshColors(node->meshVtx[gGfxBufferIndex], node);
                    node->flags |= 1;
                }
            }
            node = node->next;
        } while (node != NULL);
    }
}

void effectNodeComputeBounds(WaterSurface *node, f32 camX, f32 camY, f32 camZ, u8 playerIndex, f32 (*invMtx)[4], PlanePoly *outBounds) {
    s32 rectLeft = 0;
    s32 rectTop = 0;
    s32 rectRight = 0;
    s32 rectBottom = 0;
    s32 outMinX;
    s32 outMinY;
    s32 outMaxX;
    s32 outMaxY;
    s32 i;
    s32 idx;
    f32 frustumWork[4][3];
    WaterSurfaceDef *target = node->sub;

    for (i = 0; i < target->chunkCount; i++) {
        idx = target->chunkIds[i];
        if (gMapChunks[idx].state == 1) {
            mapRectIntersect(rectLeft, rectTop, rectRight, rectBottom, gMapChunks[idx].clipLeft, gMapChunks[idx].clipTop, gMapChunks[idx].clipRight, gMapChunks[idx].clipBottom, &outMinX, &outMinY, &outMaxX, &outMaxY);
            rectLeft = outMinX;
            rectTop = outMinY;
            rectRight = outMaxX;
            rectBottom = outMaxY;
        }
    }
    mapScreenRectBuildFrustum(rectLeft, rectTop, rectRight, rectBottom, camX, camY, camZ, playerIndex, invMtx, outBounds, frustumWork);
    node->scissorLeft = rectLeft;
    node->scissorTop = rectTop;
    node->scissorRight = rectRight;
    node->scissorBottom = rectBottom;
}

s32 effectCheckTargetActive(WaterSurfaceDef *subNode) {
    s32 i;

    for (i = 0; i < subNode->chunkCount; i++) {
        if (gMapChunks[subNode->chunkIds[i]].state == 1) {
            return 1;
        }
    }
    return 0;
}

extern f32 *gChunkLightR;
extern f32 *gChunkLightG;
extern f32 *gChunkLightB;
extern f32 gLightBaseR;
extern f32 gLightBaseG;
extern f32 gLightBaseB;

void effectWaterApplyLights(f32 camX, f32 camY, f32 camZ) {
    WaterSurface *node;
    WaterSurfaceDef *target;
    u8 lightCount;
    s16 chunkIdx;
    s32 lights;
    Vtx *vtxBuffer;
    u8 flags;

    node = gEffectNodeList;
    while (node != NULL) {
        flags = node->flags;
        if ((flags & 1) && !(flags & 2)) {
            target = node->sub;
            chunkIdx = target->chunkIds[0];
            if (target->useLights != 0) {
                lights = lightCollectVolumesInBounds(camX, camY, camZ, target->minX,
                                       (s32)(((f32)target->surfaceY + node->level) - (target->waveAmpZ + target->waveAmpX)), target->minZ, target->maxX,
                                       (s32)(((f32)target->surfaceY + node->level) + (target->waveAmpZ + target->waveAmpX)), target->maxZ, chunkIdx, &lightCount);
                gLightBaseR = gChunkLightR[chunkIdx];
                gLightBaseG = gChunkLightG[chunkIdx];
                gLightBaseB = gChunkLightB[chunkIdx];
                if (gGlobalPauseFlags & 0x10) {
                    vtxBuffer = node->meshVtx[gGfxBufferIndex];
                    lightApplyToVertices((s32)vtxBuffer, (s32)(vtxBuffer + node->vtxCount), 1, gLightCandidates, lights, gMapChunks[chunkIdx].lightMode == 1);
                }
                node->flags |= 2;
            }
        }
        node = node->next;
    }
}

Gfx *effectWaterRenderSurfaces(Gfx *gdl, s32 viewMode, u8 waterType) {
    WaterSurface *water;

    water = gEffectNodeList;
    while (water != NULL) {
        if ((water->flags & 1) && (waterType == gWaterTypeTable[water->sub->type].drawPass)) {
            gdl = effectWaterSetScissor(gdl, water);
            gSPDisplayList(gdl++, osVirtualToPhysical(water->meshGdl[gGfxBufferIndex]));
            if (!(water->flags & 4)) {
                effectWaterBuildMeshGdl(water->meshGdl[gGfxBufferIndex], water->meshVtx[gGfxBufferIndex], water);
                water->flags |= 4;
            }
        }
        water = water->next;
    }
    return gdl;
}

Gfx *effectWaterSetScissor(Gfx *gdl, WaterSurface *water) {
    s32 index;

    gDPPipeSync(gdl++);
    if (water->sub->chunkCount == 1) {
        index = water->sub->chunkIds[0];
        gDPSetScissor(gdl++, G_SC_NON_INTERLACE, gMapChunks[index].clipLeft, gMapChunks[index].clipTop, gMapChunks[index].clipRight, gMapChunks[index].clipBottom);
    } else {
        gDPSetScissor(gdl++, G_SC_NON_INTERLACE, water->scissorLeft, water->scissorTop, water->scissorRight, water->scissorBottom);
    }
    return gdl;
}

extern s32 gWaterMeshTriCount;

void effectWaterBuildMeshGdl(Gfx *meshGdl, Vtx *meshVtx, WaterSurface *water) {
    s32 vtxStart;
    s32 vtxNext;
    s32 countX;
    Gfx *gdl;
    s32 x;
    s32 countZ;
    s32 segLen;
    s32 i;
    s32 k;
    u8 done;
    s32 total;

    gWaterMeshTriCount = 0;
    gdl = gWaterTypeTable[water->sub->type].buildGdl(meshGdl, water, water->sub->type);
    countX = ((water->sub->maxX - water->sub->minX) / water->gridStep) + 1;
    countZ = ((water->sub->maxZ - water->sub->minZ) / water->gridStep) + 1;
    total = (countX + 1) * (countZ + 1);
    vtxNext = countX + 1;
    vtxStart = 0;
    x = 0;
    done = 0;
    do {
        segLen = (countX - x + 1) >= 17 ? 16 : (countX - x + 1);
        gSPVertex(gdl++, osVirtualToPhysical(&meshVtx[vtxStart]), segLen, 0);
        gSPVertex(gdl++, osVirtualToPhysical(&meshVtx[vtxNext]), segLen, 16);
        k = 0;
        for (i = 0; i < segLen - 1; i++) {
            gSP2Triangles(gdl++, k + 1, k, k + 16, 0, k + 16, k + 17, k + 1, 0);
            gWaterMeshTriCount += 2;
            k++;
        }
        x += segLen - 1;
        vtxStart += segLen - 1; vtxNext += segLen - 1; // LAYOUT: same source line steers as1 scheduling of the two addu
        if (x == countX) {
            x = 0;
            vtxStart++;
            vtxNext++;
        }
        if (vtxNext == total) {
            done = 1;
        }
    } while (!done);
    gDPPipeSync(gdl++);
    gDPSetTextureLUT(gdl++, G_TT_NONE);
    gSPEndDisplayList(gdl++);
}

void effectWaterSetMeshHeightsAlpha(Vtx *vtx, WaterSurface *water) {
    s32 countX;
    s32 countZ;
    s16 maxX;
    s16 maxZ;
    s16 step;
    s16 minX;
    s16 minZ;
    s16 x;
    s16 z;
    s32 j;
    s32 i;
    f32 baseHeight;
    f32 heightScale;
    f32 h;
    u8 alphaMax;
    u8 alphaBase;
    u8 flag;

    step = water->gridStep;
    minX = water->sub->minX;
    maxX = water->sub->maxX;
    minZ = water->sub->minZ;
    maxZ = water->sub->maxZ;
    baseHeight = (f32)water->sub->surfaceY + water->level;
    heightScale = water->sub->waveAmpZ + water->sub->waveAmpX;
    alphaMax = water->sub->alphaRange;
    alphaBase = water->sub->alphaBase;
    flag = gWaterTypeTable[water->sub->type].heightMode;
    countX = ((maxX - minX) / step) + 1;
    countZ = ((maxZ - minZ) / step) + 1;
    z = minZ;
    for (j = 0; j <= countZ; j++) {
        x = minX;
        for (i = 0; i <= countX; i++) {
            if (maxX < x) {
                x = maxX;
            }
            if (maxZ < z) {
                z = maxZ;
            }
            h = effectWaterGetHeightAt(water, x, z, flag);
            vtx->v.ob[1] = h * 3.0f;
            vtx->v.cn[3] = (u32)(((h - baseHeight) / heightScale) * (f32)alphaMax + (f32)alphaBase);
            vtx++;
            x += step;
        }
        z += step;
    }
}

void effectWaterSetMeshColors(Vtx *vtx, WaterSurface *water) {
    u8 r;
    WaterSurfaceDef *sub;
    u8 g;
    u8 b;
    s32 minX;
    s32 minZ;
    s32 maxX;
    s32 maxZ;
    s32 step;
    u32 total;
    s32 count;

    r = water->sub->r;
    sub = water->sub;
    g = sub->g;
    b = sub->b;
    minX = sub->minX;
    minZ = sub->minZ;
    maxX = sub->maxX;
    maxZ = sub->maxZ;
    step = water->gridStep;
    total = (((maxX - minX) / step) + 2) * (((maxZ - minZ) / step) + 2);
    count = total - 1;
    if (total != 0) {
        do {
            vtx->v.cn[0] = r;
            vtx->v.cn[1] = g;
            vtx->v.cn[2] = b;
            vtx++;
        } while (count--);
    }
}


#define WATER_ABS(x) ((x) > 0 ? (x) : -(x))

f32 sqrtf(f32);

f32 effectWaterGetHeightAt(WaterSurface *water, s32 worldX, s32 worldZ, u8 type) {
    s32 phaseOffX;
    s32 phaseOffZ;
    f32 dx;
    f32 dz;
    f32 dist;
    f32 diff;
    f32 h;
    f32 r;
    f32 baseH;
    f32 edgeDist;

    switch (type) {
    case WATER_HEIGHT_WAVES:
        phaseOffX = (s32)(water->sub->waveFreqX * (f32)worldX);
        phaseOffZ = (s32)(water->sub->waveFreqZ * (f32)worldZ);
        return ((f32)water->sub->surfaceY + water->level + (water->sub->waveAmpX * mathSinF((s16)((water->wavePhaseX + phaseOffX) % 4095)))) + (mathSinF((s16)((water->wavePhaseZ + phaseOffZ) % 4095)) * water->sub->waveAmpZ);

    case WATER_HEIGHT_RIPPLE:
    case WATER_HEIGHT_RIPPLE_EDGE_FADE:
        if (gWaterRippleActive != 0) {
            dz = (f32)worldZ - gWaterRippleCenter[1];
            dx = (f32)worldX - gWaterRippleCenter[0];
            dist = sqrtf((dz * dz) + (dx * dx));
            if (dist < gWaterRippleRadius) {
                diff = gWaterRippleRadius - dist;
            } else {
                diff = -(gWaterRippleRadius - dist);
            }
            if (gWaterRippleRadius < gWaterRippleFalloffStart) {
                h = gWaterRippleAmplitude;
            } else if (gWaterRippleMaxRadius < gWaterRippleRadius) {
                h = 0.0f;
            } else {
                h = (f32)((f64)gWaterRippleAmplitude + ((0.0 - (f64)gWaterRippleAmplitude) * (f64)((gWaterRippleRadius - gWaterRippleFalloffStart) / (gWaterRippleMaxRadius - gWaterRippleFalloffStart))));
            }
            if ((f64)diff < 50.0) {
                baseH = (f32)water->sub->surfaceY + water->level;
                r = baseH + h;
            } else if ((f64)diff > 150.0) {
                baseH = (f32)water->sub->surfaceY + water->level;
                r = baseH;
            } else {
                baseH = (f32)water->sub->surfaceY + water->level;
                r = (f32)((f64)baseH + ((f64)h + ((0.0 - (f64)h) * (((f64)diff - 50.0) / 100))));
            }
        } else {
            baseH = (f32)water->sub->surfaceY + water->level;
            r = baseH;
        }

        if (type == WATER_HEIGHT_RIPPLE_EDGE_FADE) {
            edgeDist = (f32)WATER_ABS(worldX - water->sub->minX);

            dz = (f32)WATER_ABS(worldX - water->sub->maxX);
            if (dz < edgeDist) edgeDist = dz;

            dz = (f32)WATER_ABS(worldZ - water->sub->maxZ);
            if (dz < edgeDist) edgeDist = dz;

            dz = (f32)WATER_ABS(worldZ - water->sub->minZ);
            if (dz < edgeDist) edgeDist = dz;

            if ((f64)edgeDist < 100.0) {
                r = (f32)((f64)baseH + ((f64)(r - baseH) * ((f64)edgeDist / 100.0)));
            }
        }
        return r;

    default:
        return 0.0f;
    }
}
#undef WATER_ABS

void effectWaterSetMeshPositionsUV(Vtx *vtx, WaterSurface *water) {
    s32 countX;
    s32 countZ;
    s16 maxX;
    s16 maxZ;
    s16 step;
    s16 minX;
    s16 minZ;
    s16 x;
    s16 z;
    s32 j;
    s32 i;
    s16 posX;
    s16 posZ;
    s32 offX;
    s32 offZ;
    s32 tcX;
    s32 tcZ;

    step = water->gridStep;
    minX = water->sub->minX;
    maxX = water->sub->maxX;
    minZ = water->sub->minZ;
    maxZ = water->sub->maxZ;
    countX = ((maxX - minX) / step) + 1;
    countZ = ((maxZ - minZ) / step) + 1;
    z = minZ;
    for (j = 0; j <= countZ; j++) {
        x = minX;
        for (i = 0; i <= countX; i++) {
            if (maxX < x) {
                x = maxX;
            }
            if (maxZ < z) {
                z = maxZ;
            }
            offX = (s32)(water->sub->wobbleFreqX * (f32)x);
            offZ = (s32)(water->sub->wobbleFreqZ * (f32)z);
            posX = (mathSinF((water->wobblePhaseX + offX) & 0xFFF) * water->sub->wobbleAmpX) + (f32)x;
            posZ = (mathSinF((water->wobblePhaseZ + offZ) & 0xFFF) * water->sub->wobbleAmpZ) + (f32)z;
            vtx->v.ob[0] = posX * 3;
            vtx->v.ob[2] = posZ * 3;
            tcX = (s32)((f32)x * water->sub->texScale);
            tcZ = (s32)((f32)z * water->sub->texScale);
            vtx->v.tc[0] = tcX % 0x7FFF;
            vtx->v.tc[1] = tcZ % 0x7FFF;
            vtx++;
            x += step;
        }
        z += step;
    }
}

s32 mathBitwiseNot(s32 val) {
    return ~val;
}

extern s8 gWaitPointId;
extern OSMesgQueue gPiDmaMesgQueue;
extern OSIoMesg gPiDmaIoMesg;

void effectUpdateAndDispatch(void) {
    u32 dmaBuf[6];
    u32 pad[2];
    u32 *dmaWords;
    WaterSurface *node;
    u32 romAddr;

    dmaWords = dmaBuf;
    node = gEffectNodeList;
    if ((u32)dmaWords & 7) {
        dmaWords++;
    }
    romAddr = mathBitwiseNot(-0xF81);
    osWritebackDCache(dmaWords, 0x10);
    osPiStartDma(&gPiDmaIoMesg, 0, 0, romAddr, dmaWords, 0x10, &gPiDmaMesgQueue);
    gWaitPointId = 6;
    osRecvMesg(&gPiDmaMesgQueue, NULL, OS_MESG_BLOCK);
    gWaitPointId = 0;
    osInvalDCache(dmaWords, 0x10);
    dmaWords[0] -= 0x3E0EF0F0;
    dmaWords[1] -= 0x3E0EF0F0;
    if (dmaWords[0] != 0x3050A14A || dmaWords[1] != 0xBCFCF506) {
        // ROM check failed: DMA random ROM bytes over random RDRAM.
        u32 devAddr = randomLcgNext();
        u32 dramOffset = randomLcgNext();
        osPiStartDma(&gPiDmaIoMesg, 0, 0, devAddr & 0xFFFF, (void *)((dramOffset & 0xFFFFE) + 0x80500000), (randomLcgNext() & 0xFF) + 0x100, &gPiDmaMesgQueue);
    }
    if (node != NULL) {
        do {
            f32 target = node->targetLevel;
            if (target != node->level) {
                if (node->level < target) {
                    node->level += node->levelStep;
                    if (target < node->level) {
                        node->level = target;
                    }
                } else {
                    node->level -= node->levelStep;
                    if (node->level < target) {
                        node->level = target;
                    }
                }
            }
            gWaterTypeTable[node->sub->type].step(node);
            node = node->next;
        } while (node != NULL);
    }
}

void effectNodeSetSubVal(s32 nodeIndex, u8 val) {
    WaterSurface *node = gEffectNodeList;
    while (node != NULL && nodeIndex != 0) {
        node = node->next;
        nodeIndex--;
    }
    if (node != NULL) {
        node->sub->alphaBase = val;
    }
}

void effectNodeSetUnk4A(s32 nodeIndex, u8 val) {
    WaterSurface *node = gEffectNodeList;
    while (node != NULL && nodeIndex != 0) {
        node = node->next;
        nodeIndex--;
    }
    if (node != NULL) {
        node->hazardFlags = val;
    }
}

u8 effectNodeGetUnk4B(s32 nodeIndex) {
    WaterSurface *node = gEffectNodeList;
    while (node != NULL && nodeIndex != 0) {
        node = node->next;
        nodeIndex--;
    }
    if (node != NULL) {
        return node->primAlpha;
    }
    return 0;
}

void effectNodeSetUnk4B(s32 nodeIndex, u8 val) {
    WaterSurface *node = gEffectNodeList;
    while (node != NULL && nodeIndex != 0) {
        node = node->next;
        nodeIndex--;
    }
    if (node != NULL) {
        node->primAlpha = val;
    }
}

void effectNodeSetTargetAndStep(s32 nodeIndex, f32 target, f32 step) {
    WaterSurface *node = gEffectNodeList;
    while (node != NULL && nodeIndex != 0) {
        node = node->next;
        nodeIndex--;
    }
    if (node != NULL) {
        node->targetLevel = target;
        node->levelStep = step;
    }
}

void effectNodeAddTargetAndStep(s32 nodeIndex, f32 delta, f32 step) {
    WaterSurface *node = gEffectNodeList;
    while (node != NULL && nodeIndex != 0) {
        node = node->next;
        nodeIndex--;
    }
    if (node != NULL) {
        node->targetLevel += delta;
        node->levelStep = step;
    }
}

void effectNodeCopyValues(f32 *dst) {
    WaterSurface *node = gEffectNodeList;
    s32 i;
    for (i = 0; node != NULL && i < 32; i++) {
        dst[i] = node->targetLevel;
        node = node->next;
    }
}

void effectNodeSetValues(f32 *src) {
    WaterSurface *node = gEffectNodeList;
    s32 i;
    for (i = 0; node != NULL && i < 32; i++) {
        node->targetLevel = src[i];
        node->level = node->targetLevel;
        node = node->next;
    }
}

f32 effectNodeGetValue(s32 nodeIndex) {
    WaterSurface *node = gEffectNodeList;
    while (node != NULL && nodeIndex != 0) {
        node = node->next;
        nodeIndex--;
    }
    if (node != NULL) {
        return node->level;
    }
    return 0.0f;
}

void waterRippleStart(f32 centerX, f32 centerZ, f32 maxAmplitude, f32 amplitudeRate, f32 radiusRate, f32 maxRadius) {
    if (gWaterRippleActive == 0) {
        gWaterRippleCenter[0] = centerX;
        gWaterRippleCenter[1] = centerZ;
        gWaterRippleAmplitude = 0.0f;
        gWaterRippleMaxAmplitude = maxAmplitude;
        gWaterRippleAmplitudeRate = amplitudeRate;
        gWaterRippleRadius = 0.0f;
        gWaterRippleRadiusRate = radiusRate;
        gWaterRippleMaxRadius = maxRadius;
        gWaterRippleFalloffStart = (maxRadius * 2) / 3.0f;
        gWaterRippleActive = 1;
    }
}

void waterRippleStep(void) {
    if (gWaterRippleActive != 0) {
        gWaterRippleAmplitude += gWaterRippleAmplitudeRate;
        if (gWaterRippleMaxAmplitude < gWaterRippleAmplitude) {
            gWaterRippleAmplitude = gWaterRippleMaxAmplitude;
        }
        gWaterRippleRadius += gWaterRippleRadiusRate;
        if (gWaterRippleMaxRadius < gWaterRippleRadius) {
            gWaterRippleActive = 0;
        }
    }
}

void waterRippleStop(void) {
    gWaterRippleActive = 0;
}

void effectInitTextureTableRGBA32(u8 tableIndex) {
    gWaterTypeTable[tableIndex].texture = assetLoad(7, 0x3C5, 1, 0);
}

Gfx *effectBuildGdlTexture32x32RGBA(Gfx *dlist, WaterSurface *node, u8 tableIndex) {
    gDPPipeSync(dlist++);
    gDPLoadTextureBlock(dlist++, gWaterTypeTable[tableIndex].texture, G_IM_FMT_RGBA, G_IM_SIZ_32b, 32, 32, 0, G_TX_WRAP, G_TX_WRAP, 5, 5, 14, 14);
    gDPSetCombineLERP(dlist++, TEXEL1, 0, TEXEL0, 0, 0, 0, 0, TEXEL0, COMBINED, 0, SHADE, 0, COMBINED, 0, SHADE, 0);
    gDPSetCycleType(dlist++, G_CYC_2CYCLE);
    gSPClearGeometryMode(dlist++, ~0);
    gSPSetGeometryMode(dlist++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gDPSetTextureLOD(dlist++, G_TL_TILE);
    gSPTexture(dlist++, 0xFFFF, 0xFFFF, 1, 1, G_ON);
    gDPSetRenderMode(dlist++, G_RM_PASS, G_RM_ZB_XLU_SURF2);
    gDPSetTileSize(dlist++, 1, 0, (s32)node->sub->tileScrollS, 0x7C, 0x7C);
    gDPSetTile(dlist++, G_IM_FMT_RGBA, G_IM_SIZ_32b, 8, 0, 1, 0, G_TX_WRAP, 5, 14, G_TX_WRAP, 5, 14);
    WRITE_GFX(dlist++, (((s32)node->sub->tileScrollT & 0xFFF) | 0xF2000000) | (((s32)node->sub->tileScrollT & 0xFFF) << 12), 0x0207C07C);
    gDPSetTile(dlist++, G_IM_FMT_RGBA, G_IM_SIZ_32b, 8, 0, 2, 0, G_TX_WRAP, 5, 13, G_TX_WRAP, 5, 13);
    return dlist;
}

Gfx *effectBuildGdlTexture32x32RGBAWithPrim(Gfx *dlist, WaterSurface *node, u8 tableIndex) {
    gDPPipeSync(dlist++);
    gDPLoadTextureBlock(dlist++, gWaterTypeTable[tableIndex].texture, G_IM_FMT_RGBA, G_IM_SIZ_32b, 32, 32, 0, G_TX_WRAP, G_TX_WRAP, 5, 5, 14, 14);
    gDPSetCombineLERP(dlist++, TEXEL1, 0, TEXEL0, 0, 0, 0, 0, TEXEL0, COMBINED, 0, SHADE, 0, COMBINED, 0, PRIMITIVE, 0);
    gDPSetPrimColor(dlist++, 0, 0, 0, 0, 0, node->sub->alphaBase);
    gDPSetCycleType(dlist++, G_CYC_2CYCLE);
    gSPClearGeometryMode(dlist++, ~0);
    gSPSetGeometryMode(dlist++, G_ZBUFFER | G_SHADE | G_FOG | G_SHADING_SMOOTH);
    gDPSetTextureLOD(dlist++, G_TL_TILE);
    gSPTexture(dlist++, 0xFFFF, 0xFFFF, 1, 1, G_ON);
    gDPSetRenderMode(dlist++, G_RM_FOG_SHADE_A, G_RM_ZB_XLU_SURF2);
    gDPSetTileSize(dlist++, 1, 0, (s32)node->sub->tileScrollS, 0x7C, 0x7C);
    gDPSetTile(dlist++, G_IM_FMT_RGBA, G_IM_SIZ_32b, 8, 0, 1, 0, G_TX_WRAP, 5, 14, G_TX_WRAP, 5, 14);
    WRITE_GFX(dlist++, (((s32)node->sub->tileScrollT & 0xFFF) | 0xF2000000) | (((s32)node->sub->tileScrollT & 0xFFF) << 12), 0x0207C07C);
    gDPSetTile(dlist++, G_IM_FMT_RGBA, G_IM_SIZ_32b, 8, 0, 2, 0, G_TX_WRAP, 5, 13, G_TX_WRAP, 5, 13);
    return dlist;
}

void effectNodeStepUVAndPos(WaterSurface *node) {
    node->sub->tileScrollS -= node->sub->tileScrollStepS;
    if (node->sub->tileScrollS < 0.0) {
        node->sub->tileScrollS = 255.0f;
    }
    node->sub->tileScrollT -= node->sub->tileScrollStepT;
    if (node->sub->tileScrollT < 0.0) {
        node->sub->tileScrollT = 255.0f;
    }
    node->wavePhaseX += node->sub->waveSpeedX;
    node->wavePhaseZ += node->sub->waveSpeedZ;
    node->wobblePhaseX += node->sub->wobbleSpeedX;
    node->wobblePhaseZ += node->sub->wobbleSpeedZ;
}

void effectInitTextureTableCI4(u8 tableIndex) {
    gWaterTypeTable[tableIndex].texture = assetLoad(0x19, 0x2EE, 1, 0);
    gWaterTypeTable[tableIndex].texture2 = assetLoad(0x19, 0x2EF, 1, 0);
}

Gfx *effectBuildGdlTexture64x64CI4(Gfx *dlist, WaterSurface *node, u8 tableIndex) {
    EffectTableEntry *entry = &gWaterTypeTable[tableIndex];
    gDPPipeSync(dlist++);
    gDPLoadTextureBlock_4b(dlist++, entry->texture, G_IM_FMT_CI, 64, 64, 0, G_TX_WRAP, G_TX_WRAP, 6, 6, G_TX_NOLOD, G_TX_NOLOD);
    gDPSetCombineMode(dlist++, G_CC_MODULATEIA, G_CC_MODULATEIA);
    gDPSetCycleType(dlist++, G_CYC_1CYCLE);
    gSPClearGeometryMode(dlist++, ~0);
    gSPSetGeometryMode(dlist++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gDPSetTextureLOD(dlist++, G_TL_LOD);
    gSPTexture(dlist++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPSetRenderMode(dlist++, G_RM_ZB_OPA_SURF, G_RM_ZB_OPA_SURF2);
    gDPSetTileSize(dlist++, G_TX_RENDERTILE, 0, (s32)node->sub->tileScrollS, 0xFC, 0xFC);
    gDPSetTile(dlist++, G_IM_FMT_RGBA, G_IM_SIZ_32b, 8, 0, 1, 0, G_TX_WRAP, 5, 14, G_TX_WRAP, 5, 14);
    gDPLoadTLUT_pal16(dlist++, 0, entry->texture2);
    gDPSetTextureLUT(dlist++, G_TT_RGBA16);
    return dlist;
}

void effectNodeUpdateAlphaOffset(WaterSurface *node) {
    node->sub->tileScrollS -= node->sub->tileScrollStepS;
    if (node->sub->tileScrollS < 0.0) {
        node->sub->tileScrollS = 255.0f;
    }
    node->wavePhaseX += node->sub->waveSpeedX;
    node->wavePhaseZ += node->sub->waveSpeedZ;
    node->wobblePhaseX += node->sub->wobbleSpeedX;
    node->wobblePhaseZ += node->sub->wobbleSpeedZ;
}

void effectInitTextureTable0(u8 tableIndex) {
    gWaterTypeTable[tableIndex].texture = assetLoad(0x19, 0xF0, 1, 0);
}

Gfx *effectBuildMipmapGdl(Gfx *glist, WaterSurface *node, u8 tableIndex) {
    gDPPipeSync(glist++);
    gDPSetTextureImage(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, gWaterTypeTable[tableIndex].texture);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD);
    gDPLoadSync(glist++);
    gDPLoadBlock(glist++, G_TX_LOADTILE, 0, 0, 0x54F, 0);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_WRAP, 5, G_TX_NOLOD, G_TX_WRAP, 5, G_TX_NOLOD);
    gDPSetTileSize(glist++, G_TX_RENDERTILE, 2, 2, 0x7E, 0x7E);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 4, 0x100, 1, 0, G_TX_WRAP, 4, 1, G_TX_WRAP, 4, 1);
    gDPSetTileSize(glist++, 1, 2, 2, 0x3E, 0x3E);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 2, 0x140, 2, 0, G_TX_WRAP, 3, 2, G_TX_WRAP, 3, 2);
    gDPSetTileSize(glist++, 2, 2, 2, 0x1E, 0x1E);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, 0x150, 3, 0, G_TX_WRAP, 2, 3, G_TX_WRAP, 2, 3);
    gDPSetTileSize(glist++, 3, 2, 2, 0xE, 0xE);
    gDPSetCombineMode(glist++, G_CC_TRILERP, G_CC_MODULATEIA2);
    gDPSetCycleType(glist++, G_CYC_2CYCLE);
    gSPClearGeometryMode(glist++, ~0);
    gSPSetGeometryMode(glist++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gDPSetTextureLOD(glist++, G_TL_LOD);
    gSPTexture(glist++, 0xFFFF, 0xFFFF, 3, G_TX_RENDERTILE, G_ON);
    gDPSetRenderMode(glist++, G_RM_PASS, G_RM_ZB_OPA_SURF2);
    return glist;
}

void effectNoopCallback1(WaterSurface *node) {
}

void effectInitTextureTable1(u8 tableIndex) {
    gWaterTypeTable[tableIndex].texture = assetLoad(0x19, 0xAF4, 1, 0);
}

Gfx *effectBuildMipmapGdlWrapper(Gfx *glist, WaterSurface *node, u8 tableIndex) {
    return effectBuildMipmapGdl(glist, node, tableIndex);
}

void effectNoopCallback2(WaterSurface *node) {
}

void effectInitTextureTable2(u8 tableIndex) {
    gWaterTypeTable[tableIndex].texture = assetLoad(0x19, 0x75C, 1, 0);
}

Gfx *effectBuildMipmapGdlDup(Gfx *glist, WaterSurface *node, u8 tableIndex) {
    gDPPipeSync(glist++);
    gDPSetTextureImage(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, gWaterTypeTable[tableIndex].texture);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD);
    gDPLoadSync(glist++);
    gDPLoadBlock(glist++, G_TX_LOADTILE, 0, 0, 0x54F, 0);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_WRAP, 5, G_TX_NOLOD, G_TX_WRAP, 5, G_TX_NOLOD);
    gDPSetTileSize(glist++, G_TX_RENDERTILE, 2, 2, 0x7E, 0x7E);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 4, 0x100, 1, 0, G_TX_WRAP, 4, 1, G_TX_WRAP, 4, 1);
    gDPSetTileSize(glist++, 1, 2, 2, 0x3E, 0x3E);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 2, 0x140, 2, 0, G_TX_WRAP, 3, 2, G_TX_WRAP, 3, 2);
    gDPSetTileSize(glist++, 2, 2, 2, 0x1E, 0x1E);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, 0x150, 3, 0, G_TX_WRAP, 2, 3, G_TX_WRAP, 2, 3);
    gDPSetTileSize(glist++, 3, 2, 2, 0xE, 0xE);
    gDPSetCombineMode(glist++, G_CC_TRILERP, G_CC_MODULATEIA2);
    gDPSetCycleType(glist++, G_CYC_2CYCLE);
    gSPClearGeometryMode(glist++, ~0);
    gSPSetGeometryMode(glist++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gDPSetTextureLOD(glist++, G_TL_LOD);
    gSPTexture(glist++, 0xFFFF, 0xFFFF, 3, G_TX_RENDERTILE, G_ON);
    gDPSetRenderMode(glist++, G_RM_PASS, G_RM_ZB_OPA_SURF2);
    return glist;
}

void effectNoopCallback3(WaterSurface *node) {
}

void effectInitTextureTable3(u8 tableIndex) {
    gWaterTypeTable[tableIndex].texture = assetLoad(7, 0x3B9, 1, 0);
}

Gfx *effectBuildSingleTextureGdl(Gfx *glist, WaterSurface *node, u8 tableIndex) {
    gDPPipeSync(glist++);
    gDPLoadTextureBlock(glist++, gWaterTypeTable[tableIndex].texture, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 32, 0, G_TX_WRAP, G_TX_WRAP, 5, 5, G_TX_NOLOD, G_TX_NOLOD);
    gDPSetCombineMode(glist++, G_CC_MODULATEIA, G_CC_MODULATEIA);
    gDPSetCycleType(glist++, G_CYC_1CYCLE);
    gSPClearGeometryMode(glist++, ~0);
    gSPSetGeometryMode(glist++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gDPSetTextureLOD(glist++, G_TL_LOD);
    gSPTexture(glist++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPSetRenderMode(glist++, G_RM_ZB_OPA_SURF, G_RM_ZB_OPA_SURF2);
    gDPSetTileSize(glist++, G_TX_RENDERTILE, 0, (s32)node->sub->tileScrollS, 0x7C, 0x7C);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, 1, 0, G_TX_WRAP, 5, 14, G_TX_WRAP, 5, 14);
    return glist;
}

void effectInitTextureTable4(u8 tableIndex) {
    gWaterTypeTable[tableIndex].texture = assetLoad(7, 0x3D2, 1, 0);
}

Gfx *effectBuildSingleTextureGdlDup(Gfx *glist, WaterSurface *node, u8 tableIndex) {
    gDPPipeSync(glist++);
    gDPLoadTextureBlock(glist++, gWaterTypeTable[tableIndex].texture, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 32, 0, G_TX_WRAP, G_TX_WRAP, 5, 5, G_TX_NOLOD, G_TX_NOLOD);
    gDPSetCombineMode(glist++, G_CC_MODULATEIA, G_CC_MODULATEIA);
    gDPSetCycleType(glist++, G_CYC_1CYCLE);
    gSPClearGeometryMode(glist++, ~0);
    gSPSetGeometryMode(glist++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gDPSetTextureLOD(glist++, G_TL_LOD);
    gSPTexture(glist++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPSetRenderMode(glist++, G_RM_ZB_OPA_SURF, G_RM_ZB_OPA_SURF2);
    gDPSetTileSize(glist++, G_TX_RENDERTILE, 0, (s32)node->sub->tileScrollS, 0x7C, 0x7C);
    gDPSetTile(glist++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, 1, 0, G_TX_WRAP, 5, 14, G_TX_WRAP, 5, 14);
    return glist;
}

void effectInitTextureTableDual(u8 tableIndex) {
    gWaterTypeTable[tableIndex].texture = assetLoad(7, 0x3BA, 1, 0);
    gWaterTypeTable[tableIndex].texture2 = assetLoad(7, 0x3DB, 1, 0);
}


Gfx *effectBuildMultiBlockTextureGdl(Gfx *glist, WaterSurface *node, u8 tableIndex) {
    gDPPipeSync(glist++);
    gDPLoadTextureBlock(glist++, gWaterTypeTable[tableIndex].texture, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 32, 0, G_TX_WRAP, G_TX_WRAP, 5, 5, 14, 14);
    gDPLoadMultiBlock(glist++, gWaterTypeTable[tableIndex].texture2, 256, 1, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 32, 0, G_TX_WRAP, G_TX_WRAP, 5, 5, sMultiBlockTexShift, sMultiBlockTexShift);

    gDPSetPrimColor(glist++, 0, node->primAlpha, 255, 255, 255, 100);
    gDPSetCombineMode(glist++, G_CC_TEMPLERP, G_CC_MODULATEI_PRIM2);
    gDPSetCycleType(glist++, G_CYC_2CYCLE);
    gSPClearGeometryMode(glist++, ~0);
    gSPSetGeometryMode(glist++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gDPSetTextureLOD(glist++, G_TL_TILE);
    gSPTexture(glist++, 0xFFFF, 0xFFFF, 1, G_TX_RENDERTILE, G_ON);
    gDPSetRenderMode(glist++, G_RM_PASS, G_RM_ZB_XLU_SURF2);

    return glist;
}

void effectNodeUpdateDualAlphaOffset(WaterSurface *node) {
    node->sub->tileScrollS -= node->sub->tileScrollStepS;
    if (node->sub->tileScrollS < 0.0) {
        node->sub->tileScrollS = 255.0f;
    }
    node->sub->tileScrollT -= node->sub->tileScrollStepT;
    if (node->sub->tileScrollT < 0.0) {
        node->sub->tileScrollT = 255.0f;
    }
    node->wavePhaseX += node->sub->waveSpeedX;
    node->wavePhaseZ += node->sub->waveSpeedZ;
    node->wobblePhaseX += node->sub->wobbleSpeedX;
    node->wobblePhaseZ += node->sub->wobbleSpeedZ;
}
