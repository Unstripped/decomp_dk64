#include "common.h"
#include "segment.h"
#include "heap.h"
#include "proto/global/136820_fault.h"
#include "proto/global/15050_heap.h"
#include "proto/global/61AA0_render_caches.h"
#include "proto/global/FE40_asset_dma.h"



s32 sHeapReclaimFlag = 1;
s32 sHeapReclaimMatrixFlag = 0;
extern u8 sHeapFlags;
extern HeapPool gHeapPools[];
extern s32 gHeapPoolCount;
extern u16 gHeapPoolSizes[];
extern u16 gHeapPoolIndices[];
extern s32 gHeapBlockPoolCount;
extern DeferredFree gHeapDeferredFrees[];
extern s32 gHeapDeferredFreeCount;
extern s32 gHeapDeferredFreeDelay;
extern u8 *gHeapGuardBlock;
extern s32 gHeapSurvivorCount;
extern u8 **gHeapSurvivorList[];


extern u8 gHiResScale;
extern s32 gFramebuffers[];
extern s32 D_80744474;
extern u16 *gGfxDepthBuffer;
extern s32 gHeapPool16Index;
extern s32 gHeapPool32Index;
extern s32 gHeapPool48Index;
extern s32 gHeapPool4KIndex;
extern s32 gHeapUnused5A60;



void loadOverlay(u8 keepSurvivors, u8 overlayId, s32 bufferSize) {
    s32 sz;
    s32 id;
    s32 fbSize;
    u32 size;
    s32 romStart;
    s32 vram;
    s32 bssStart;
    u32 bssSize;
    u8 *addr[10];
    s32 sizes[8];
    u8 *pix;
    s32 pad;
    u64 saved[2];
    s32 fb1;
    u32 top;
    u8 **hp;
    HeapBlock *first;
    s32 total;
    u8 *dst;
    s32 fb;
    HeapBlock *blk;
    u32 *p;
    u8 *q;
    s32 i;
    s32 depthSize;

    fbSize = gHiResScale * 0x25800 * gHiResScale;
    gHeapPoolCount = 0;
    size = 0;
    gHeapBlockPoolCount = 0;
    gHeapPoolSizes[0] = 0;
    romStart = 0;
    vram = 0;
    gHeapPoolIndices[0] = 0;
    bssStart = 0;
    gHeapUnused5A60 = 0;
    gHeapDeferredFreeCount = 0;
    gHeapDeferredFreeDelay = 2;
    bssSize = 0;
    id = -1;
    switch (overlayId) {
        default:
            depthSize = fbSize;
            break;
        case 0:
            depthSize = 0;
            break;
        case OVERLAY_ARCADE:
            id = 8;
            depthSize = 0;
            break;
        case OVERLAY_JETPAC:
            id = 9;
            depthSize = 0;
            break;
        case OVERLAY_BOSS:
            id = 7;
            depthSize = fbSize;
            break;
        case OVERLAY_CRITTER:
            id = 6;
            depthSize = fbSize;
            break;
        case OVERLAY_RACE:
            id = 5;
            depthSize = fbSize;
            break;
        case OVERLAY_BONUS:
            id = 4;
            depthSize = fbSize;
            break;
        case OVERLAY_MINECART:
            id = 3;
            depthSize = fbSize;
            break;
        case OVERLAY_MULTIPLAYER:
            id = 2;
            depthSize = fbSize;
            break;
        case OVERLAY_MENU:
            id = 10;
            depthSize = fbSize;
            break;
    }
    if (id != -1) {
        vram = gSegmentTable[id].vramStart;
        romStart = gSegmentTable[id].romStart;
        bssStart = gSegmentTable[id].bssStart;
        bssSize = gSegmentTable[id].bssEnd - gSegmentTable[id].bssStart; // FAKE: re-reads the field the bssStart local holds (target loads it once, lw v1,16(v0) at 0x170); the local spelling gives bssStart a register from its init (move t4,zero for sw zero,228(sp) at 0xac), 120 lines
        size = (s32)gSegmentTable[id].bssStart; // FAKE: same bssStart re-read (one load at 0x170; size = bssStart scores 120); keeps the conversion on it (Q0733: 107 without)
        size -= vram;
    }
    gFramebuffers[0] = (size + bssSize + 0x8002403F) & ~0x3F;
    fb1 = ((size + bssSize + 0x8002403F) & ~0x3F) + fbSize;
    D_80744474 = fb1;
    gGfxDepthBuffer = (u16 *)(0x805FAE00 - depthSize);
    top = 0x805FAE00 - depthSize;
    for (i = 4; i >= 0; i--) {
        switch (i) { // NUMERIC: heap pool loop index (0 general pool, 1-4 block pools): the case sets the pool size
            case 0:
                sz = top - (fb1 + fbSize);
                break;
            case 1:
                sz = 0x3810;
                break;
            case 2:
                sz = 0xC010;
                break;
            case 3:
                sz = 0x2810;
                break;
            case 4:
                sz = 0x61620;
                break;
        }
        top -= sz;
        addr[i] = (u8 *)top;
        sizes[i] = sz;
    }
    if (keepSurvivors && gHeapSurvivorCount) {
        heapSortSurvivors();
        for (i = 1; i < gHeapSurvivorCount; i++) {
            q = *gHeapSurvivorList[i - 1];
            dst = q + ((HeapBlock *)q - 1)->size;
            hp = gHeapSurvivorList[i];
            q = *hp;
            *hp = dst + 0x10;
            total = 0x10 + ((HeapBlock *)((u32)q - 0x10))->size;
            heapMoveWords((u32)q - 0x10, (u32)dst, total);
            heapRebaseHandles((u32)q - 0x10, (u32)dst, total);
        }
        dst = addr[0];
        total = 0;
        first = (HeapBlock *)*gHeapSurvivorList[0] - 1;
        for (i = 0; i < gHeapSurvivorCount; i++) {
            hp = gHeapSurvivorList[i];
            p = (u32 *)*hp;
            total += ((HeapBlock *)p - 1)->size + 0x10;
            *hp = (u8 *)p + (s32)dst - (s32)first;
        }
        heapMoveWords((u32)first, (u32)dst, total);
        heapRebaseHandles((u32)first, (u32)dst, total);
        q = *gHeapSurvivorList[0] - 0x10;
        saved[0] = ((u64 *)q)[0]; // ORIG: target copies the header as 64-bit pairs (lw t7,-12/lw t6,-16 at 0x384/0x388, sw 0x84/0x80(sp) at 0x390/0x394)
        saved[1] = ((u64 *)q)[1]; // ORIG: target copies the header as 64-bit pairs (lw t9,12/lw t8,8 at 0x398/0x39c, sw 0x8c/0x88(sp) at 0x3a0/0x3a8)
    } else {
        gHeapSurvivorCount = 0;
        gHeapSurvivorList[0] = NULL;
    }
    heapInitGeneralPool(NULL, addr[0], sizes[0]);
    gHeapPool16Index = heapInitBlockPool(&gHeapPool16Index, addr[1], sizes[1], 0x10);
    gHeapPool32Index = heapInitBlockPool(&gHeapPool32Index, addr[2], sizes[2], 0x20);
    gHeapPool48Index = heapInitBlockPool(&gHeapPool48Index, addr[3], sizes[3], 0x30);
    gHeapPool4KIndex = heapInitBlockPool(&gHeapPool4KIndex, addr[4], sizes[4], 0x1000);
    if (gHeapSurvivorCount != 0) {
        q = NULL;
        for (i = 0; i < gHeapSurvivorCount; i++) {
            blk = (HeapBlock *)*gHeapSurvivorList[i] - 1;
            blk->physPrev = (HeapBlock *)q;
            q = (u8 *)blk;
        }
        ((u64 *)gHeapPools[0].start)[0] = saved[0]; // ORIG: target restores the 64-bit pair (lw 0x80/0x84(sp) at 0x4a8/0x4ac, sw 0/4(t8) at 0x4b4/0x4b8)
        ((u64 *)gHeapPools[0].start)[1] = saved[1]; // ORIG: target restores the 64-bit pair (lw 0x8c/0x88(sp) at 0x4c0/0x4c4, sw 12/8(t9) at 0x4c8/0x4cc)
        ((HeapBlock *)gHeapPools[0].start)->physPrev = NULL;
        sz = gHeapPools[0].size - 0x20;
        gHeapPools[0].freeList = (HeapBlock *)((u32)blk + blk->size + 0x10);
        sz = (u32)gHeapPools[0].start + (sz - (u32)gHeapPools[0].freeList);
        gHeapPools[0].freeList->physPrev = blk;
        gHeapPools[0].freeList->size = sz;
        gHeapPools[0].freeList->next = NULL;
        gHeapPools[0].freeList->prev = NULL;
        blk = (HeapBlock *)(gHeapPools[0].start + gHeapPools[0].size) - 1;
        blk->physPrev = gHeapPools[0].freeList;
    }
    gHeapGuardBlock = heapAlloc(0x10);
    heapLockBlock(gHeapGuardBlock);
    gRdpOutputBufferSize = (bufferSize == 0) ? 0x28000 : bufferSize;
    gRdpOutputBuffer = heapAlloc(gRdpOutputBufferSize + 0x80);
    heapLockBlock(gRdpOutputBuffer);
    if (size != 0) {
        if (bssStart) {
            bzero((void *)bssStart, bssSize);
        }
        dmaReadAssetDecompress(romStart, (void *)vram, &size, 1, 1, ASSET_COMPRESS_GZIP, NULL);
        osWritebackDCache((void *)vram, size);
        osInvalICache((void *)vram, size);
    }
    for (fb = 0; fb < 2; fb++) {
        pix = (u8 *)gFramebuffers[fb];
        p = (u32 *)(pix + (gHiResScale * 0x12C00 * gHiResScale) / 2 * 4); // FAKE: p (loop 2's survivor payload) reused for the framebuffer end: the inner-loop refs raise p's adjsave 30 -> 75, so p takes v1 before hp (30) and hp gets a3 (0x320-0x354); a separate end pointer ties them at 30 and hp takes v1 (9 lines)
        while (pix < (u8 *)p) {
            *(u32 *)pix = 0x10001;
            pix += 4;
        }
    }
}

void heapSortSurvivors(void) {
    s32 i;
    s32 j;
    s32 swapped;
    u8 ***list = gHeapSurvivorList;

    for (i = 1; i < gHeapSurvivorCount; i++) {
        swapped = 0;
        for (j = gHeapSurvivorCount - 1; j >= i; j--) {
            if (*list[j] < *list[j - 1]) {
                u8 **a = list[j];
                list[j] = list[j - 1];
                list[j - 1] = a;
                swapped++;
            }
        }
        if (swapped == 0) {
            break;
        }
    }
}

void heapMoveWords(u32 src, u32 dst, u32 size) {
    u32 *s = (u32 *)src;
    u32 *d = (u32 *)dst;
    u32 i = size >> 2;

    if (dst < src) {
        for (; i != 0; i--) {
            *d++ = *s++;
        }
    } else {
        d += i;
        s += i;
        for (; i != 0; i--) {
            *--d = *--s;
        }
    }
}

void heapRebaseHandles(u32 oldBase, u32 newBase, u32 size) {
    s32 i;
    for (i = 0; i < gHeapSurvivorCount; i++) {
        s32 offset = (s32)gHeapSurvivorList[i] - (s32)oldBase;
        if (offset >= 0 && (u32)offset < size) {
            gHeapSurvivorList[i] = (u8 **)(offset + newBase);
        }
    }
}

s32 heapInitGeneralPool(s32 *owner, u8 *start, s32 size) {
    HeapBlock *blk;
    HeapBlock *end;

    gHeapPools[gHeapPoolCount].owner = owner;
    gHeapPools[gHeapPoolCount].start = start;
    gHeapPools[gHeapPoolCount].freeList = (HeapBlock *)start;
    gHeapPools[gHeapPoolCount].size = size;
    gHeapPools[gHeapPoolCount].blockSize = 0;
    blk = (HeapBlock *)start;
    *(u64 *)blk = 0; // ORIG: target stores a 64-bit zero pair (li t5,0 at 0x8c0, li t4,0 at 0x8cc; sw t5,4 at 0x8c4, sw t4,0 at 0x8e0)
    *(u64 *)&blk->next = 0; // ORIG: target stores a 64-bit zero pair (li t7/t6,0 at 0x8d0/0x8d4; sw t6,8 at 0x8e4, sw t7,12 at 0x8e8)
    blk->size = size - 0x20;
    end = (HeapBlock *)(start + size);
    end -= 1;
    *(u64 *)end = 0; // ORIG: target stores a 64-bit zero pair (li t8,0 at 0x8ec, li t9,0 at 0x8f4; sw -16/-12(t0) at 0x8f0/0x900)
    *(u64 *)&end->next = 0; // ORIG: target reuses the t4/t5 64-bit zero pair (sw t4,-8(t0) at 0x8f8, sw t5,-4(t0) at 0x904)
    end->physPrev = blk;
    ((u8 *)end)[0xB] = 2;
    return gHeapPoolCount++;
}


s32 heapInitBlockPool(s32 *owner, u8 *start, u32 size, u16 blockSize) {
    u32 bs;
    u32 stride;
    u32 rem;
    HeapBlock *cur;
    HeapBlock *prev;
    HeapBlock *next;
    HeapBlock *end;

    blockSize = (blockSize + 0xF) & ~0xF;
    bs = blockSize;
    stride = blockSize + 0x10;
    rem = size % stride;
    if (rem == 0) {
        rem = stride;
    }
    size = size - rem + 0x10;
    gHeapPools[gHeapPoolCount].size = size;
    gHeapPools[gHeapPoolCount].blockSize = bs;
    gHeapPools[gHeapPoolCount].owner = owner;
    gHeapPools[gHeapPoolCount].start = start;
    gHeapPools[gHeapPoolCount].freeList = (HeapBlock *)start;
    cur = (HeapBlock *)start;
    end = (HeapBlock *)(start + size - 0x10);
    prev = NULL;
    do {
        next = (HeapBlock *)((u8 *)cur + stride);
        cur->physPrev = prev;
        cur->prev = prev;
        cur->size = bs;
        cur->next = next;
        prev = cur;
        cur = next;
    } while (cur < end);
    prev->next = NULL;
    *(u64 *)end = 0; // ORIG: target stores a 64-bit zero pair (li t4/t5,0 at 0xa04/0xa08; sw t5,4 at 0xa10, sw t4,0 at 0xa14)
    *(u64 *)&end->next = 0; // ORIG: target stores a 64-bit zero pair (li t6,0 at 0xa0c, li t7,0 at 0xa1c; sw t6,8 at 0xa18, sw t7,12 at 0xa2c)
    end->size = rem - 0x10;
    ((u8 *)end)[0xB] = 2;
    end->physPrev = prev;
    gHeapPoolCount++;
    gHeapBlockPoolCount++;
    heapSortPools();
    return gHeapPoolCount - 1;
}

void heapSortPools(void) {
    u32 i;
    u32 j;
    u32 prev;

    for (i = 1; i <= gHeapBlockPoolCount; i++) {
        prev = gHeapPoolSizes[i - 1];
        gHeapPoolSizes[i] = 0xFFFF;
        for (j = 0; j < gHeapPoolCount; j++) {
            if (prev < gHeapPools[j].blockSize && gHeapPools[j].blockSize < gHeapPoolSizes[i]) {
                gHeapPoolSizes[i] = gHeapPools[j].blockSize;
                gHeapPoolIndices[i] = j;
            }
        }
    }
}

s32 heapReleasePool(s32 idx) {
    HeapBlock *blk;
    HeapBlock *tail;
    u8 *start;
    s32 ok;
    u16 bs;
    s32 tailEnd;
    s32 poolEnd;

    ok = 1;
    start = gHeapPools[idx].start;
    if (idx != 0) {
        if (gHeapPoolCount >= 2) {
            bs = gHeapPools[idx].blockSize;
            if (bs != 0) {
                tail = gHeapPools[idx].freeList;
                blk = tail->next;
                while (blk != NULL) {
                    tail = blk;
                    if (blk->prev != blk->physPrev) {
                        ok = 0;
                        break;
                    }
                    blk = tail->next;
                }
                tailEnd = bs + (s32)tail + 0x20;
                if (tailEnd == (s32)start) {} // FAKE: second use keeps the tailEnd sum a coloured candidate in a0; the start use ties start with the bs conversion so start keeps a3 and bs t0
                poolEnd = (s32)start + gHeapPools[idx].size;
                if (tailEnd != poolEnd) {
                    ok = 0;
                }
            } else {
                ok = 0;
            }
            if (ok != 0 && start == (u8 *)gHeapPools[idx].freeList) {
                gHeapPoolCount--;
                if (bs != 0) {
                    gHeapBlockPoolCount--;
                }
                *gHeapPools[gHeapPoolCount].owner = *gHeapPools[idx].owner;
                gHeapPools[idx].owner = gHeapPools[gHeapPoolCount].owner;
                gHeapPools[idx].start = gHeapPools[gHeapPoolCount].start;
                gHeapPools[idx].freeList = gHeapPools[gHeapPoolCount].freeList;
                gHeapPools[idx].size = gHeapPools[gHeapPoolCount].size;
                gHeapPools[idx].blockSize = gHeapPools[gHeapPoolCount].blockSize;
                heapSortPools();
            } else {
                return idx;
            }
        }
    }
    return 0;
}

void *heapAlloc(u32 size) { while (1) { // LAYOUT: loop header on the function line; a later .loc line makes as1 schedule the prologue differently
        s32 n;
        HeapPool *pool;
        HeapBlock *blk;
        HeapBlock *res;

        size = (size + 0xF) & ~0xF;
        n = gHeapBlockPoolCount;
        if (n != 0) {
            while (size < gHeapPoolSizes[n]) {
                n--;
            }
            if (size == gHeapPoolSizes[n] && n != 0) {
                n = gHeapPoolIndices[n];
                pool = &gHeapPools[n];
                blk = pool->freeList;
                if (blk != NULL) {
                    pool->freeList = blk->next;
                    if (pool->freeList != NULL) {
                        pool->freeList->prev = NULL;
                    }
                    ((u8 *)blk)[0xB] = 0;
                    sHeapReclaimFlag = 1;
                    return blk + 1;
                }
            }
        }
        blk = heapBestFitAlloc(0, size);
        res = blk + 1;
        if (blk != NULL) {
            sHeapReclaimFlag = 1;
            return res;
        }
        if (sHeapReclaimFlag != 0 && heapReclaimMatrixCache() != 0) {
            sHeapReclaimMatrixFlag = 1;
            continue;
        }
        sHeapReclaimFlag = 1;
        return NULL;
    }
}

u8 heapGetFlags(void) {
    return sHeapFlags;
}

void heapClearReclaimFlag(void) {
    sHeapReclaimFlag = 0;
}

s32 heapReclaimMatrixCache(void) {
    return matrixCacheDecayLimit();
}

s32 heapFreeBytes(void) {
    s32 total = 0;
    HeapBlock *block;

    for (block = gHeapPools[0].freeList; block != NULL; block = block->next) {
        total += block->size + 0x10;
    }
    return total;
}

void *heapAllocFromPool(s32 pool, s32 size) {
    HeapBlock *blk = heapBestFitAlloc(pool, (size + 0xF) & ~0xF);

    if (blk != NULL) {
        blk++;
        return blk;
    }
    return NULL;
}

HeapBlock *heapBestFitAlloc(s32 pool, u32 size) {
    HeapBlock *blk;
    HeapBlock *best;
    HeapBlock *newBlk;
    HeapBlock *next;
    HeapBlock *prev;
    u32 bestSize;
    u32 rem;

    if (size == 0) {
        return (HeapBlock *)gHeapGuardBlock - 1;
    }
    best = NULL;
    bestSize = -1;
    blk = gHeapPools[pool].freeList;
    if (blk == NULL) {
        return NULL;
    }
    do {
        if (blk->size >= size && blk->size < bestSize) {
            best = blk;
            bestSize = blk->size;
        }
        blk = blk->next;
    } while (blk != NULL);
    if (best != NULL) {
        rem = best->size - size;
        if (rem >= 0x10) {
            newBlk = (HeapBlock *)((u8 *)best + rem);
            *(u64 *)newBlk = 0; // ORIG: target stores a 64-bit zero pair (li t0/t1,0 at 0xf44/0xf48; sw t1,4 at 0xf4c, sw t0,0 at 0xf50)
            *(u64 *)&newBlk->next = 0; // ORIG: target stores a 64-bit zero pair (li t2/t3,0 at 0xf54/0xf58; sw t3,12 at 0xf5c, sw t2,8 at 0xf60)
            newBlk->size = size;
            newBlk->physPrev = best;
            best->size = rem - 0x10;
            ((HeapBlock *)((u8 *)newBlk + size))[1].physPrev = newBlk;
            return newBlk;
        }
        prev = best->prev;
        next = best->next;
        *(u64 *)&best->next = 0; // ORIG: target stores a 64-bit zero pair (li t6/t7,0 hoisted to 0xf2c/0xf30; sw t6,8 at 0xf88, sw t7,12 at 0xf90)
        if (prev != NULL) {
            prev->next = next;
        } else {
            gHeapPools[pool].freeList = next;
        }
        if (next != NULL) {
            next->prev = prev;
        }
        return best;
    }
    return NULL;
}

void heapFree(void *ptr) {
    HeapBlock *block = (HeapBlock *)ptr - 1;

    if (ptr != gHeapGuardBlock) {
        if (((u8 *)block)[0xB] == 0) {
            heapFreeToPool(block);
        }
    }
}

void heapFreeDeferred(void *ptr) {
    HeapBlock *block = (HeapBlock *)ptr - 1;

    if (ptr != gHeapGuardBlock) {
        if (((u8 *)block)[0xB] == 0) {
            heapQueueDeferredFree(block);
        }
    }
}

void heapQueueDeferredFree(void *ptr) {
    DeferredFree *entry;
    s32 count = gHeapDeferredFreeCount;

    while (count >= 0xA00) {
        heapTickDeferredFrees();
        count = gHeapDeferredFreeCount;
    }
    entry = &gHeapDeferredFrees[count];
    entry->ptr = ptr;
    entry->delay = gHeapDeferredFreeDelay;
    gHeapDeferredFreeCount = count + 1;
}


void heapFreeToPool(HeapBlock *block) {
    s32 i;
    s32 off;
    HeapPool *pool;
    HeapBlock *cur;

    for (i = 0; i < gHeapPoolCount; i++) {
        off = (s32)block - (s32)gHeapPools[i].start;
        if (off >= 0 && (u32)off < (u32)gHeapPools[i].size) {
            break;
        }
    }
    pool = &gHeapPools[i];
    cur = pool->freeList;
    if (cur != NULL) {
        while (cur->next != NULL && cur->next < block) {
            cur = cur->next;
        }
    }
    if (cur != NULL && cur < block) {
        block->prev = cur;
        block->next = cur->next;
        cur->next = block;
        if (block->next != NULL) {
            block->next->prev = block;
        }
    } else {
        block->prev = NULL;
        block->next = cur;
        if (cur != NULL) {
            cur->prev = block;
        }
        pool->freeList = block;
        if (block->next != NULL) {
            block->next->prev = block;
        }
    }
    if (pool->blockSize == 0) {
        heapCoalesce(block->next);
        heapCoalesce(block);
    }
}

void heapCoalesce(HeapBlock *block) {
    HeapBlock *temp;

    if (block != NULL && block->prev != NULL && block->prev == block->physPrev) {
        temp = (HeapBlock *)((u8 *)(block + 1) + block->size);
        temp->physPrev = block->prev;
        temp = block->prev;
        temp->size = temp->size + block->size + 0x10;
        temp->next = block->next;
        if (temp->next != NULL) {
            temp->next->prev = temp;
        }
    }
}

void heapUnlockBlock(u8 *ptr) {
    ptr[-5] = 0;
}

void heapLockBlock(u8 *ptr) {
    ptr[-5] = 1;
}


void heapRegisterSurvivor(u8 **handle) {
    HeapBlock *b;

    b = (HeapBlock *)*handle;
    b = b - 1;
    if (1) { // FAKE: steers uopt candidate order (address web before the handle param)
        ((u8 *)b)[0xB] = 2;
        gHeapSurvivorList[gHeapSurvivorCount] = handle;
        gHeapSurvivorCount++;
        if (gHeapSurvivorCount == 0x20) {
            faultSetMessage(0xD, 0, 0, 0);
        }
    }
}

void heapUnregisterSurvivor(u8 **handle) {
    HeapBlock *b;
    s32 i;

    b = (HeapBlock *)*handle - 1;
    ((u8 *)b)[0xB] = 0;
    for (i = 0; i < gHeapSurvivorCount; i++) {
        if (gHeapSurvivorList[i] == handle) {
            break;
        }
    }
    gHeapSurvivorCount--;
    gHeapSurvivorList[i] = gHeapSurvivorList[gHeapSurvivorCount];
    gHeapSurvivorList[gHeapSurvivorCount] = NULL;
}

s32 heapBlockSize(void *ptr) {
    return ((HeapBlock *)ptr - 1)->size;
}

void heapClearBlock(void *ptr) {
    u64 *cur = ptr;
    u16 count = (u32)((HeapBlock *)ptr - 1)->size >> 3;

    while (count--) {
        *cur++ = 0;
    }
}

void heapFillBlock(s32 *ptr, s32 val) {
    s32 *cur = ptr;
    u16 count = (u32)((HeapBlock *)ptr - 1)->size >> 2;

    while (count--) {
        *cur++ = val;
    }
}

void heapTickDeferredFreesHook(s32 notExpected, s32 addrBias) {
}

void heapTickDeferredFrees(void) {
    s32 i = 0;
    s32 flag = 0;
    s32 notExpected = 0x3791DFFF;
    s32 addrBias = 0x4BFFD668;

    heapTickDeferredFreesHook(notExpected, addrBias);
    if (~notExpected != *(s32 *)(addrBias + 0x54002C80)) {
        flag = 1;
    }
    while (i < gHeapDeferredFreeCount) {
        if (--gHeapDeferredFrees[i].delay == 0 && flag == 0) {
            heapFreeToPool(gHeapDeferredFrees[i].ptr);
            gHeapDeferredFreeCount--;
            gHeapDeferredFrees[i].ptr = gHeapDeferredFrees[gHeapDeferredFreeCount].ptr;
            gHeapDeferredFrees[i].delay = gHeapDeferredFrees[gHeapDeferredFreeCount].delay;
        } else {
            i++;
        }
    }
}

void heapCodeEnd(void) {
}
