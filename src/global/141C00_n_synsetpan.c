#include "common.h"
#include "audio_synth.h"
#include "proto/global/13E160_n_synthesizer.h"
#include "proto/global/141C00_n_synsetpan.h"
#include "proto/global/1435C0_n_env.h"


void n_alSynSetPan(ALVoice *voice, u8 priority) {
    SynCoreParam *param;

    if (voice->pvoice != NULL) {
        param = __n_allocParam();
        if (param == NULL) {
            return;
        }
        param->delta = n_syn->paramSamples + voice->pvoice->delta;
        param->type = AL_FILTER_SET_PAN;
        param->data.i = priority;
        param->next = NULL;
        n_alEnvmixerParam(voice->pvoice, AL_FILTER_ADD_UPDATE, param);
    }
}

void n_alSynAllocVoicePriorityB(ALVoice *voice, u8 priority) {
    SynCoreParam *param;

    if (voice->pvoice != NULL) {
        param = __n_allocParam();
        if (param == NULL) {
            return;
        }
        param->delta = n_syn->paramSamples + voice->pvoice->delta;
        param->type = SYN_PARAM_SET_RSP_FX_LEVEL;
        param->data.i = priority;
        param->next = NULL;
        n_alEnvmixerParam(voice->pvoice, AL_FILTER_ADD_UPDATE, param);
    }
}

s32 __n_alCSeqGetNextDelta(ALCSeq *seq, s32 *ticks) {
    u32 i;
    s32 result = -1;
    s32 delta = seq->lastDeltaTicks;

    if (seq->validTracks == 0) {
        return 0;
    }
    for (i = 0; i < 16; i++) {
        if ((seq->validTracks >> i) & 1) {
            if (seq->deltaFlag != 0) {
                seq->evtDeltaTicks[i] -= delta;
            }
            if (seq->evtDeltaTicks[i] < (u32)result) {
                result = seq->evtDeltaTicks[i];
            }
        }
    }
    seq->deltaFlag = 0;
    *ticks = result;
    return 1;
}
