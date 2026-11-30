#define alCSPSendMidi alCSPSendMidi_unused
#include "common.h"
#include "seqplayer.h"
#undef alCSPSendMidi
#include "audio_config.h"
#include "segment.h"
#include "proto/global/13A7A0_n_sndplayer.h"
#include "proto/global/13CB50_csp_channel.h"
#include "proto/global/6710_audio_thread.h"
#include "proto/global/13D170_n_cseq.h"
#include "proto/global/137120_al_heap.h"
#include "proto/global/137630_oscillator.h"
#include "proto/global/137C10_n_csplayer.h"
#include "proto/global/13C920_csp_output_mode.h"
#include "proto/global/15050_heap.h"
#include "proto/global/FE40_asset_dma.h"

void alCSPSendMidi(); // ORIG: target passes seqPlayerSendMidi's s32 byte2 unmasked (lw t8,48(sp) at 0xc74, sw t8,16(sp) at 0xca0, no andi): the original TU had no u8 prototype for alCSPSendMidi in scope

void alCSPSetFXParam(ALCSPlayer *, u8, u8, u8, s32);
void alCSPSetChlPanVolume(ALCSPlayer *, f32, f32);
void alCSPSetChlFX2Mix(ALCSPlayer *, u8, u8);

extern ALCSeq gSeqCSeqs[];
extern ALCSeqMarker gSeqLoopMarkers[][4];


extern N_CSPlayer *gSeqPlayers[];
extern s32 sSeqRomOffsets[];

extern ALHeap gAudioHeap;
extern u8 gAudioHeapBuffer[];
extern ALBank *gSfxBank;
extern ALBank *gSfxBankHigh;
extern u16 D_8076BF30[];
extern void *gSeqBuffers[];
s32 gSeqBufferSizes[4] = { 0x407E, 0x11B6, 0x7B6, 0x156 };
void audioLoadSeqRomOffsets(void);

void audioInit(void) {
    GeSndpConfig sndp;
    ALBankFile *bankB;
    u8 *tmp;
    u32 len;
    AudioInitArgs args;
    s32 i;
    ALSeqpConfig seqp;
    AudioTaskConfig task;
    ALBankFile *bankA;
    N_CSPlayer *player;
    N_CSPlayer *arg;

    alHeapInit(&gAudioHeap, gAudioHeapBuffer, 0x7BD80);
    args.maxVVoices = 0x2C;
    args.maxPVoices = 0x1E;
    args.maxUpdates = 0x40;
    args.maxFXbusses = 1;
    args.dmaNew = NULL;
    args.fxType[0] = AL_FX_CUSTOM;
    args.fxType[1] = AL_FX_CUSTOM;
    args.outputRate = 0;
    args.heap = &gAudioHeap;
    task.outputRate = 22050;
    task.framesPerField = 2;
    task.cmdCount = 0xC00;
    audioThreadInit(&args, 0x14, &task);
    len = gSegmentTable[15].romEnd - gSegmentTable[15].romStart;
    tmp = heapAlloc(0x38000);
    dmaReadAssetDecompress(gSegmentTable[15].romStart, tmp, &len, 0xD, 0, 2, 0);
    bankA = alHeapDBAlloc(NULL, 0, &gAudioHeap, 1, len);
    dmaReadAssetDecompress(gSegmentTable[15].romStart, bankA, &len, 0xD, 0, 2, 0);
    alBnkfNew(bankA, (u8 *)gSegmentTable[14].romStart);
    gSfxBankHigh = bankA->bankArray[0];
    len = gSegmentTable[16].romEnd - gSegmentTable[16].romStart;
    dmaReadAssetDecompress(gSegmentTable[16].romStart, tmp, &len, 0xD, 0, 2, 0);
    heapFree(tmp);
    bankB = alHeapDBAlloc(NULL, 0, &gAudioHeap, 1, len);
    dmaReadAssetDecompress(gSegmentTable[16].romStart, bankB, &len, 0xD, 0, 2, 0);
    alBnkfNew(bankB, (u8 *)gSegmentTable[17].romStart);
    gSfxBank = bankB->bankArray[0];
    seqp.maxVoices = 0x2C;
    seqp.maxEvents = 0x40;
    seqp.debugFlags = 0;
    seqp.maxChannels = 0x10;
    seqp.heap = &gAudioHeap;
    oscSetupConfig(&seqp, 0x58);
    for (i = 0; i < 4; i++) {
        D_8076BF30[i] = 0xFFFF;
        gSeqBuffers[i] = alHeapDBAlloc(NULL, 0, &gAudioHeap, 1, gSeqBufferSizes[i]);
        player = alHeapDBAlloc(NULL, 0, &gAudioHeap, 1, 0x8C);
        gSeqPlayers[i] = player;
        if (gSeqBuffers[i] == NULL || (arg = player) == NULL) {
            arg = gSeqPlayers[i];
        }
        n_alCSPlayerNew(arg, &seqp);
        alCSPSetBank(&gSeqPlayers[i]->al, bankA->bankArray[0]);
    }
    audioLoadSeqRomOffsets();
    sndp.maxEvents = 0x40;
    sndp.maxSounds = 0x40;
    sndp.maxVoices = 0x14;
    sndp.maxStates = 8;
    sndp.heap = &gAudioHeap;
    n_alSndpNew(&sndp);
    configureCSPOutputMode(CSP_OUTPUT_SURROUND);
    updateCSPOutputChannelMode(0, AUX_BUS_STEREO);
    audioThreadStart();
}

void audioLoadSeqRomOffsets(void) {
    u32 size1;
    u32 size2;
    s32 pad;
    s32 offset;

    size1 = 0x80;
    dmaReadAssetDecompress(gSegmentTable[11].romStart, sSeqRomOffsets, &size1, 0, 0, ASSET_COMPRESS_NONE, 0);
    offset = sSeqRomOffsets[0];
    size2 = 0x2C0;
    dmaReadAssetDecompress(gSegmentTable[11].romStart + offset, sSeqRomOffsets, &size2, 0, 0, ASSET_COMPRESS_NONE, 0);
}

void seqPlayerPlay(u8 playerIndex) {
    if (alCSPGetState(&gSeqPlayers[playerIndex]->al) == 0) {
        alCSPPlay(&gSeqPlayers[playerIndex]->al);
    }
}

s32 seqPlayerGetState(u8 playerIndex) {
    return alCSPGetState(&gSeqPlayers[playerIndex]->al);
}

void seqPlayerSetEventQueue(u8 playerIndex, OSMesgQueue *queue) {
    alCSPSetEventQueue(gSeqPlayers[playerIndex], queue);
}

typedef struct Struct806011D4 {
    s32 a, b, c;
} Struct806011D4;

void func_806011D4(Struct806011D4 unused) {
}

void seqPlayerSetChannelState(u8 playerIndex, s32 channel, u8 value) {
    setCSPChannelStateValue(gSeqPlayers[playerIndex], channel, value);
}

void seqPlayerDisableChannel(u8 playerIndex, s32 channel) {
    alCSPChannelResetControl(&gSeqPlayers[playerIndex]->al, channel);
}

void seqPlayerEnableChannel(u8 playerIndex, s32 channel) {
    enableCSPChannel(gSeqPlayers[playerIndex], channel);
}

void seqPlayerSetChannelControl(u8 playerIndex, u8 channel, u8 value) {
    alCSPChannelSetControl(&gSeqPlayers[playerIndex]->al, channel, value);
}

void seqPlayerSetChannelPortamento(u8 playerIndex, u8 channel, u8 portamento) {
    setCSPChannelPortamento(&gSeqPlayers[playerIndex]->al, channel, portamento);
}
void seqPlayerSetChannelControlMask(u8 playerIndex, s32 chanMask, u8 value) {
    s32 i;

    for (i = 0; i < 16; i++) {
        if (chanMask & (1 << i)) {
            seqPlayerSetChannelControl(playerIndex, i, value);
        }
    }
}

void seqPlayerSetChannelStopControl(u8 playerIndex, u8 channel, u8 control) {
    setCSPChannelStopControl(&gSeqPlayers[playerIndex]->al, channel, control);
}

void seqPlayerSetChannelStopControlMask(u8 playerIndex, s32 chanMask, u8 control) {
    s32 i;

    for (i = 0; i < 16; i++) {
        if (chanMask & (1 << i)) {
            setCSPChannelStopControl(&gSeqPlayers[playerIndex]->al, i, control);
        }
    }
}

void seqPlayerEnableChannelMask(u8 playerIndex, s32 chanMask, s32 enable) {
    s32 i;

    for (i = 0; i < 16; i++) {
        if (chanMask & (1 << i)) {
            if (enable != 0) {
                seqPlayerEnableChannel(playerIndex, i);
            } else {
                seqPlayerDisableChannel(playerIndex, i);
            }
        }
    }
}

void seqPlayerSetChannelMask(u8 playerIndex, s32 chanMask, s32 enable) {
    s32 i;

    for (i = 0; i < 16; i++) {
        if (chanMask & (1 << i)) {
            if (enable != 0) {
                gSeqPlayers[playerIndex]->chanMask |= chanMask;
            } else {
                gSeqPlayers[playerIndex]->chanMask &= chanMask ^ 0xFFFF;
            }
        }
    }
}

void seqPlayerSetChannelFX2MixMask(u8 playerIndex, s32 chanMask, s32 fxMix) {
    s32 i;

    for (i = 0; i < 16; i++) {
        if (chanMask & (1 << i)) {
            alCSPSetChlFX2Mix(&gSeqPlayers[playerIndex]->al, i, fxMix);
        }
    }
}

void seqPlayerSetChannelLowpassGain(u8 playerIndex, u8 channel, u8 val) {
    alCSPSendMidi(&gSeqPlayers[playerIndex]->al, 0, (u8)(channel | AL_MIDI_ControlChange), CSP_CTRL_LOWPASS_GAIN, val);
}

void seqPlayerSetChannelLowpassKeyOffset(u8 playerIndex, u8 channel, u8 val) {
    alCSPSendMidi(&gSeqPlayers[playerIndex]->al, 0, (u8)(channel | AL_MIDI_ControlChange), CSP_CTRL_LOWPASS_KEY_OFFSET, val);
}

void seqPlayerSetChannelRspFxLevel(u8 playerIndex, u8 channel, u8 val) {
    alCSPSendMidi(&gSeqPlayers[playerIndex]->al, 0, (u8)(channel | AL_MIDI_ControlChange), CSP_CTRL_RSP_FX_LEVEL, val);
}
void seqPlayerSetTempo(u8 playerIndex, s32 tempo) {
    alCSPSetTempo(&gSeqPlayers[playerIndex]->al, tempo);
}
s32 seqPlayerGetTempo(u8 playerIndex) {
    return alCSPGetTempo(&gSeqPlayers[playerIndex]->al);
}
void seqPlayerSetFXParam(u8 playerIndex, u8 b0, u8 b1, u8 b2, s32 w3) {
    alCSPSetFXParam(&gSeqPlayers[playerIndex]->al, b0, b1, b2, w3);
}

void seqPlayerSetChannelPanVolume(u8 playerIndex, f32 pan, f32 volume) {
    alCSPSetChlPanVolume(&gSeqPlayers[playerIndex]->al, pan, volume);
}

void seqPlayerAddDeltaTime(u8 playerIndex, s32 delta) {
    gSeqPlayers[playerIndex]->nextDelta += delta;
}

s32 seqPlayerGetCurTime(u8 playerIndex) {
    return gSeqPlayers[playerIndex]->curTime;
}
void seqPlayerFindMarkers(u8 playerIndex, u8 byte, s32 delta) {
    __n_alCSeqNextDelta(&gSeqCSeqs[playerIndex], gSeqLoopMarkers[playerIndex], byte, delta);
}

void seqPlayerSetMarkerLocation(u8 playerIndex, u8 markerIndex) {
    alCSeqSetLoc(&gSeqCSeqs[playerIndex], &gSeqLoopMarkers[playerIndex][markerIndex]);
}

void seqPlayerSendMidi(u8 playerIndex, s32 ticks, u8 status, u8 byte1, s32 byte2) {
    alCSPSendMidi(&gSeqPlayers[playerIndex]->al, ticks, status, byte1, byte2);
}
