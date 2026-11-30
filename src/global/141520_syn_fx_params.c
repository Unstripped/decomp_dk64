#include "common.h"
#include "audio_synth.h"
#include "proto/global/13E160_n_synthesizer.h"
#include "proto/global/140600_syn_filter.h"
#include "proto/global/141520_syn_fx_params.h"
#include "proto/global/141EF0_syn_output_pull.h"
#include "proto/global/1435C0_n_env.h"


void n_alSynSetFXMix(ALVoice *voice, u8 val) {
    SynCoreParam *param;

    if (voice->pvoice != NULL) {
        param = __n_allocParam();
        if (param == NULL) {
            return;
        }
        param->delta = n_syn->paramSamples + voice->pvoice->delta;
        param->type = AL_FILTER_SET_FXAMT;
        param->data.i = val;
        param->next = NULL;
        n_alEnvmixerParam(voice->pvoice, AL_FILTER_ADD_UPDATE, param);
    }
}

void *n_alSynGetFXDelay(s16 busIndex) {
    N_ALMainBus *mainBus;

    mainBus = n_syn->mainBus;
    if (mainBus->handler == n_alFxPull) {
        return n_syn->auxBus[busIndex].fx;
    } else {
        return NULL;
    }
}

SynLPFilter *n_alSynGetFXFeedback(s16 busIndex) {
    N_ALMainBus *mainBus;

    mainBus = n_syn->mainBus;
    if (mainBus->handler == n_alFxPull) {
        return n_syn->auxBus[busIndex].filter;
    } else {
        return NULL;
    }
}

void n_alSynSetFXParam(void *fxType, s16 paramId, void *paramVal) {
    SynFx *fx = fxType;

    n_alFxParamHdl(fx, paramId, paramVal);
}

void n_alSynSetFXFilterParam(SynLPFilter *filter, s16 paramId, void *valuePtr) {
    if (paramId == FX_PARAM_FILTER_GAIN) {
        filter->lp.fgain = (s16)(s32)((f32)*(s32 *)valuePtr * 0.1f);
    } else if (paramId == FX_PARAM_FILTER_CUTOFF) {
        filter->lp.fc = (s16)*(s32 *)valuePtr;
    }
    rebuildLowPassCoefficients(&filter->lp, (f32)n_syn->outputRate);
}
