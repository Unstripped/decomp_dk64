#include "common.h"
#include "compiler/ido/memory.h"
#include "actor.h"
#include "resqueue.h"
#include "proto/boot/3D20_sprintf.h"
#include "proto/global/100180_text_font.h"
#include "proto/global/112080_resource_parse.h"
#include "proto/global/119370_effect_grid.h"
#include "proto/global/15050_heap.h"
#include "proto/global/201B0_camera.h"
#include "proto/global/5650_timer_queue.h"
#include "proto/global/6AD90_collision.h"
#include "proto/global/7CA80_actor_manager.h"

extern Actor *gCurrentActor;
extern Actor *gSpawnedActor;
extern Actor *gActivePlayerActor;

// One span of language text: `length` bytes at `offset` into the resource payload.
typedef struct ResTextSpan {
    /* 0x00 */ s32 offset;
    /* 0x04 */ u16 length;
    /* 0x06 */ u8 pad6[2];
} ResTextSpan;

// One cell of an effect grid row.
typedef struct ResGridCell {
    /* 0x00 */ u16 effectId;
    /* 0x02 */ u8 sub;
    /* 0x03 */ u8 pad3;
} ResGridCell;

// Counted array read from a resource stream: text spans (one record per language)
// or grid cells.
typedef struct ResRecord {
    /* 0x00 */ u8 count;
    /* 0x01 */ u8 pad1[3];
    /* 0x04 */ union {
        u8 *bytes;
        ResTextSpan *spans;
        ResGridCell *cells;
    } data;
} ResRecord;

// flags & 1: text item (variant = records indexed by language);
// flags & 2: grid item (variant = one record of cells); flags & 4: has data.
typedef struct ResItem {
    /* 0x00 */ u8 flags;
    /* 0x01 */ u8 pad1[3];
    /* 0x04 */ void *data;
    /* 0x08 */ ResRecord *variant;
    /* 0x0C */ f32 duration;
} ResItem;

typedef struct ResItemList {
    /* 0x00 */ u8 count;
    /* 0x01 */ u8 pad1[3];
    /* 0x04 */ ResItem *items;
} ResItemList;

// A parsed resource (asset class 0xC).
typedef struct ResParsedList {
    /* 0x00 */ u8 count;
    /* 0x01 */ u8 pad1[3];
    /* 0x04 */ ResItemList *lists;
    /* 0x08 */ u16 length;
    /* 0x0A */ u8 padA[2];
    /* 0x0C */ u8 *payload;
} ResParsedList;

// Cache entry of the loaded-resource list.
typedef struct ResNode {
    /* 0x00 */ u16 id;
    /* 0x02 */ u8 refCount;
    /* 0x03 */ u8 pad3;
    /* 0x04 */ ResParsedList *parsed;
    /* 0x08 */ u8 kind;
    /* 0x09 */ u8 pad9[3];
    /* 0x0C */ struct ResNode *next;
} ResNode;

// A pending (resource id, kind index) request of a queue.
typedef struct ResQueueEntry {
    /* 0x00 */ u16 resId;
    /* 0x02 */ u8 kindIndex;
    /* 0x03 */ u8 pad3;
    /* 0x04 */ struct ResQueueEntry *next;
} ResQueueEntry;

// One queue per key actor, processed by a spawned actor 0x12B.
typedef struct ResQueueLink {
    /* 0x00 */ Actor *key;
    /* 0x04 */ Actor *actor;
    /* 0x08 */ ResQueueEntry *entries;
    /* 0x0C */ struct ResQueueLink *next;
} ResQueueLink;

ResNode *sResNodeListHead = NULL;
ResQueueLink *sResQueueHead = NULL;
u8 sLanguageIndex = 0;
u8 sResQueueValue = 0;

void streamReadBytes(s32 size, void *dst, u8 **src) {
    memcpy(dst, *src, size);
    *src += size;
}

void resParseRecord(ResRecord *rec, u8 **src) {
    s32 i;
    u8 *data;

    streamReadBytes(1, rec, src);
    data = rec->data.bytes = heapAlloc(rec->count * 8);
    for (i = 0; i < rec->count; i++) {
        streamReadBytes(8, data, src);
        data += 8;
    }
}

void resParseVariant(ResItem *item, u8 **src) {
    if (item->flags & 1) {
        ResRecord *rec;
        s32 i;

        rec = item->variant = heapAlloc(8);
        for (i = 0; i < 1; i++) {
            resParseRecord(rec, src);
            rec++;
        }
    } else if (item->flags & 2) {
        ResRecord *rec;
        ResGridCell *cell;
        s32 i;

        rec = item->variant = heapAlloc(8);
        streamReadBytes(1, rec, src);
        cell = rec->data.cells = heapAlloc(rec->count * 4);
        for (i = 0; i < rec->count; i++) {
            streamReadBytes(4, cell, src);
            cell++;
        }
    }
}

void resParseItem(ResItemList *list, u8 **src) {
    s32 i;
    ResItem *item;

    streamReadBytes(1, list, src);
    item = list->items = heapAlloc(list->count * 16);
    for (i = 0; i < list->count; i++, item++) {
        streamReadBytes(1, item, src);
        if (item->flags & 4) {
            item->data = heapAlloc(4);
            streamReadBytes(4, item->data, src);
        } else {
            item->data = NULL;
        }
        resParseVariant(item, src);
        streamReadBytes(4, &item->duration, src);
    }
}

void resParseItemList(ResParsedList *parsed, u8 **src) {
    s32 i;
    ResItemList *list;

    list = parsed->lists = heapAlloc(parsed->count * 8);
    for (i = 0; i < parsed->count; i++) {
        resParseItem(list, src);
        list++;
    }
}

ResParsedList *resParseList(u8 *src) {
    void *payload;
    s32 length;
    ResParsedList *header;

    header = heapAlloc(0x10);
    streamReadBytes(1, header, &src);
    resParseItemList(header, &src);
    streamReadBytes(2, &header->length, &src);
    length = header->length;
    payload = heapAlloc(length);
    header->payload = payload;
    memcpy(payload, src, length);
    return header;
}

ResQueueLink *resQueueGetOrCreate(Actor *key) {
    ResQueueLink **link;
    ResQueueActorState *state;

    link = &sResQueueHead;
    while ((*link != NULL) && ((*link)->key != key)) {
        link = &(*link)->next;
    }
    if (*link == NULL) {
        *link = heapAlloc(0x10);
        heapClearBlock(*link);
        (*link)->key = key;
        actorSpawn(ACTOR_TEXT_BOX, 0);
        gSpawnedActor->state = TEXT_BOX_OPEN;
        (*link)->actor = gSpawnedActor;
        state = gSpawnedActor->customState;
        state->key = key;
    }
    return *link;
}

void resQueueAddEntry(ResQueueLink *queue, u16 resId, u8 kindIndex) {
    ResQueueEntry **entry;

    entry = &queue->entries;
    while (*entry != NULL) {
        entry = &(*entry)->next;
    }
    *entry = heapAlloc(8);
    (*entry)->resId = resId;
    (*entry)->kindIndex = kindIndex;
    (*entry)->next = NULL;
    if (queue->actor->state == TEXT_BOX_CLOSE) {
        queue->actor->state = TEXT_BOX_OPEN;
    }
}

void resQueueAttachActor(Actor *targetActor, u16 resId, u8 kindIndex) {
    ResQueueActorState *state;
    ResQueueLink *queue;

    queue = resQueueGetOrCreate(targetActor);
    state = queue->actor->customState;
    state->queueFlags = sResQueueValue;
    sResQueueValue = 0;
    resQueueAddEntry(queue, resId, kindIndex);
    targetActor->flags |= 0x2000000;
}

ResNode *resNodeFindById(u16 id) {
    ResNode *node;

    node = sResNodeListHead;
    while ((node != NULL) && (node->id != id)) {
        node = node->next;
    }
    return node;
}

void resNodeDecRef(u16 id) {
    ResNode *node;

    node = resNodeFindById(id);
    if (node != NULL) {
        node->refCount--;
    }
}

void resNodeFree(ResRow *row) {
    struct EffectNode *effect;
    s32 isGrid;
    ResGlyph *current;
    ResGlyph *glyph;

    glyph = row->glyphs;
    isGrid = row->kind & 2;
    while (glyph != NULL) {
        current = glyph;
        glyph = glyph->next;
        if (isGrid != 0) {
            effect = current->effect;
            if (effect != NULL) {
                effectFreeAndUnlink(effect);
            }
        }
        heapFreeDeferred(current);
    }
    heapFreeDeferred(row);
}

void resNodeListFree(ResQueueActorState *state) {
    ResRow *row;
    ResRow *current;

    row = state->rows;
    while (row != NULL) {
        current = row;
        row = row->next;
        resNodeFree(current);
    }
    state->rows = NULL;
    state->rowState = 0;
}

void resQueueRemove(Actor *targetActor) {
    Actor *actor;
    ResQueueActorState *state;
    ResQueueLink **link;
    ResQueueLink *found;
    ResQueueEntry *entry;
    ResQueueEntry *current;

    link = &sResQueueHead;
    found = NULL;
    while ((*link != NULL) && ((*link)->key != targetActor)) {
        link = &(*link)->next;
    }
    if (*link != NULL) {
        found = *link;
        *link = found->next;
    }
    if (found != NULL) {
        actor = found->actor;
        state = actor->customState;
        resNodeListFree(state);
        resNodeDecRef(state->resId);
        entry = found->entries;
        while (entry != NULL) {
            current = entry;
            entry = entry->next;
            heapFreeDeferred(current);
        }
        heapFreeDeferred(found);
        heapFreeDeferred(state->mtxBuf);
        actorDespawn(actor);
        targetActor->flags &= ~0x2000000;
    }
}

void resFreeRecordData(ResRecord *rec) {
    heapFreeDeferred(rec->data.bytes);
}

void resFreeRecord(ResItem *item) {
    s32 i;
    s32 flags;
    void *data;

    data = item->data;
    if (data != NULL) {
        heapFreeDeferred(data);
    }
    flags = item->flags;
    if (flags & 1) {
        for (i = 0; i < 1; i++) {
            resFreeRecordData(&item->variant[i]);
        }
        heapFreeDeferred(item->variant);
    } else if (flags & 2) {
        heapFreeDeferred(item->variant->data.bytes);
        heapFreeDeferred(item->variant);
    }
}

void resFreeRecordList(ResItemList *list) {
    s32 i;

    for (i = 0; i < list->count; i++) {
        resFreeRecord(&list->items[i]);
    }
    heapFreeDeferred(list->items);
}

void resFreeRecordListArray(ResParsedList *parsed) {
    s32 i;

    for (i = 0; i < parsed->count; i++) {
        resFreeRecordList(&parsed->lists[i]);
    }
    heapFreeDeferred(parsed->lists);
    heapFreeDeferred(parsed->payload);
    heapFreeDeferred(parsed);
}

void resNodeDestroy(ResNode *node) {
    resFreeRecordListArray(node->parsed);
    heapFreeDeferred(node);
}

void resListTick(void) {
    ResNode **link;
    ResNode *node;

    link = &sResNodeListHead;
    while (*link != NULL) {
        if ((*link)->kind == 1 && (*link)->refCount != 0) {
            (*link)->refCount--;
        }
        if ((*link)->refCount == 0) {
            node = *link;
            *link = node->next;
            resNodeDestroy(node);
        } else {
            link = &(*link)->next;
        }
    }
}

ResParsedList *resNodeGetOrLoad(u16 id, s32 kind) {
    ResNode *node;
    ResParsedList *parsed;
    void *asset;
    ResNode **link;

    node = resNodeFindById(id);
    if (node == NULL) {
        asset = assetLoad(0xC, id, 1, 1);
        link = &sResNodeListHead;
        while (*link != NULL) {
            link = &(*link)->next;
        }
        parsed = resParseList(asset);
        assetFreeBuffer(asset, 0x1F1, 0x50);
        node = heapAlloc(0x10);
        *link = node;
        node->parsed = parsed;
        node->id = id;
        node->kind = kind;
        node->refCount = 0;
        node->next = NULL;
    }
    if (node->kind != 0) {
        if (node->kind == 1) {
            node->refCount = 2;
        }
    } else {
        node->refCount++;
    }
    return node->parsed;
}

extern const char *gCharacterNames[];

void textLayoutAppendRows(ResQueueActorState *state, u8 *textBytes, u16 length) {
    s32 pad;
    ResRow **rowLink;
    ResGlyph **rowLines;
    ResGlyph *line;
    ResGlyph **lineLink;
    u32 width;
    s32 i;
    u16 flags;
    u8 character;
    u8 textBuffer[0xC];
    u8 *text;
    f32 height;
    ResGlyph *p;

    rowLink = &state->rows;
    line = NULL;
    lineLink = &line;
    flags = 0;
    width = 0;
    character = 1;
    height = textGetFontHeight(6);
    while (*rowLink != NULL) {
        rowLink = &(*rowLink)->next;
    }
    *rowLink = heapAlloc(0x20);
    heapClearBlock(*rowLink);
    (*rowLink)->kind = 1;
    (*rowLink)->height = height;
    rowLines = &(*rowLink)->glyphs;
    for (i = 0; i <= length; i++) {
        if ((i == length) || ((textBytes[i] == ' ') && (character == 0))) {
            if (((*rowLink)->width == 0.0f) || ((f64)((*rowLink)->width + width) < 124.8f)) {
                (*rowLink)->width += width;
            } else {
                while ((line != NULL) && (line->code == ' ')) {
                    p = line;
                    line = p->next;
                    heapFreeDeferred(p);
                }
                if (line != NULL) {
                    rowLink = &(*rowLink)->next;
                    *rowLink = heapAlloc(0x20);
                    heapClearBlock(*rowLink);
                    (*rowLink)->kind = 1;
                    (*rowLink)->height = height;
                    rowLines = &(*rowLink)->glyphs;
                    (*rowLink)->width = 0.0f;
                    for (p = line; p != NULL; p = p->next) {
                        (*rowLink)->width += p->width;
                    }
                }
            }
            width = 0;
            character = 1;
            if (line != NULL) {
                *rowLines = line;
                rowLines = lineLink;
            }
            line = NULL;
            lineLink = &line;
            if (i != length) {
                i--;
            }
        } else if ((textBytes[i] > 0) && (textBytes[i] < 0x10)) {
            flags ^= 1 << textBytes[i];
        } else {
            character = 0;
            switch (textBytes[i]) {
            case '~':
                _sprintf(textBuffer, "%s", gCharacterNames[gActivePlayerActor->actorType - 2]);
                break;
            case '@':
                _sprintf(textBuffer, "%d", gTextNumberArg);
                break;
            default:
                _sprintf(textBuffer, "%c", textBytes[i]);
                break;
            }
            for (text = textBuffer; *text != 0; text++) {
                *lineLink = heapAlloc(0xA8);
                heapClearBlock(*lineLink);
                (*lineLink)->width = textGetCharAdvance(6, *text);
                (*lineLink)->attr = flags;
                (*lineLink)->code = *text;
                width += (*lineLink)->width;
                width &= 0xFFFF;
                lineLink = &(*lineLink)->next;
            }
        }
    }
}

void textLayoutAppendCommandList(ResQueueActorState *state, ResItem *item, ResParsedList *parsed) {
    s32 i;
    s32 byteOffset;
    ResRecord *rec;
    ResTextSpan *span;
    u8 *text;

    rec = &item->variant[sLanguageIndex];
    for (i = 0, byteOffset = 0; i < rec->count; i++, byteOffset += sizeof(ResTextSpan)) {
        span = (ResTextSpan *)(rec->data.bytes + byteOffset);
        text = span->offset + parsed->payload;
        textLayoutAppendRows(state, text, span->length);
    }
}

extern struct EffectGridAsset *gEffectGridAssets[];

void resGridBuildGroups(ResQueueActorState *state, ResItem *item, ResParsedList *unused) {
    ResRow **link;
    ResGlyph **entry;
    ResRecord *source;
    ResGridCell *cell;
    s32 i;
    s32 pad;
    s16 width;
    s16 height;

    link = &state->rows;
    source = item->variant;
    while (*link != NULL) {
        link = &(*link)->next;
    }
    *link = heapAlloc(0x20);
    heapClearBlock(*link);
    (*link)->kind = 2;
    entry = &(*link)->glyphs;
    for (i = 0; i < source->count; i++) {
        cell = &source->data.cells[i];
        effectGridGetScaledDimensions(gEffectGridAssets[cell->effectId], &width, &height);
        if ((f64)((*link)->width + width) >= 124.8f) {
            link = &(*link)->next;
            *link = heapAlloc(0x20);
            heapClearBlock(*link);
            (*link)->kind = 2;
            entry = &(*link)->glyphs;
        }
        *entry = heapAlloc(0xA8);
        heapClearBlock(*entry);
        (*entry)->width = width;
        (*entry)->attr = cell->effectId;
        (*entry)->code = cell->sub;
        (*link)->width += (*entry)->width;
        (*link)->height = (height < (*link)->height) ? (*link)->height : height;
        entry = &(*entry)->next;
    }
}

void resApplyKind(Actor *actor, u16 resId, u8 kindIndex) {
    ResQueueActorState *state;
    ResParsedList *parsed;
    ResRow **link;
    ResItem *item;
    s32 i;

    state = actor->customState;
    if (actor->flags & 0x10) {
        resNodeDecRef(state->resId);
    }
    parsed = resNodeGetOrLoad(resId, 0);
    link = &state->rows;
    state->resId = resId;
    item = parsed->lists[kindIndex].items;
    for (i = 0; i < parsed->lists[kindIndex].count; i++) {
        while (*link != NULL) {
            link = &(*link)->next;
        }
        if (item->flags & 1) {
            textLayoutAppendCommandList(state, item, parsed);
        } else if (item->flags & 2) {
            resGridBuildGroups(state, item, parsed);
        }
        if (*link != NULL) {
            (*link)->data = item->data;
        }
        while ((*link != NULL) && ((*link)->next != NULL)) {
            link = &(*link)->next;
        }
        (*link)->timer = item->duration * 30.0f;
        item++;
    }
}

u8 *textTableGetString(s32 tableId, s32 rowIndex, s32 flags) {
    ResItem *row;
    ResRecord *choice;
    ResTextSpan *span;
    u8 *source;
    s32 length;
    u8 *dest;
    ResParsedList *table;

    table = resNodeGetOrLoad(tableId, 1);
    row = table->lists[rowIndex].items;
    choice = row->variant + sLanguageIndex;
    span = choice->data.spans;
    source = span->offset + table->payload;
    length = span->length;
    dest = heapAlloc(length + 1);
    if (flags & 1) {
        heapFreeDeferred(dest);
    }
    memcpy(dest, source, length);
    dest[length] = 0;
    return dest;
}

void resQueueProcessNext(Actor *actor, Actor *key) {
    ResQueueActorState *state;
    ResQueueLink *queue;
    ResQueueEntry *entry;

    state = actor->customState;
    queue = resQueueGetOrCreate(key);
    if (queue->entries == NULL) {
        key->flags &= ~0x2000000;
        if (state->queueFlags & 1) {
            timerQueueAdd(camResumePathCallback, 0x1E, 0, 0, 0);
        }
        actor->state = TEXT_BOX_CLOSE;
        return;
    }
    resApplyKind(actor, queue->entries->resId, queue->entries->kindIndex);
    entry = queue->entries;
    queue->entries = entry->next;
    heapFreeDeferred(entry);
}

void resListReset(void) {
    sResNodeListHead = NULL;
    sResQueueHead = NULL;
}

void resQueueSetValue(u8 val) {
    sResQueueValue = val;
}
