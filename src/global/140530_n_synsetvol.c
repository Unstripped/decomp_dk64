#include "common.h"
#include "audio_synth.h"
#include "proto/global/13E160_n_synthesizer.h"
#include "proto/global/140530_n_synsetvol.h"
#include "proto/global/1435C0_n_env.h"


void n_alSynSetVol(ALVoice *voice, s16 volume, s32 delta) {
    SynCoreParam *param;

    if (voice->pvoice != NULL) {
        param = __n_allocParam();
        if (param == NULL) {
            return;
        }
        param->delta = n_syn->paramSamples + voice->pvoice->delta;
        param->type = AL_FILTER_SET_VOLUME;
        param->data.i = volume;
        param->moredata.i = _n_timeToSamples(delta);
        param->next = NULL;
        n_alEnvmixerParam(voice->pvoice, AL_FILTER_ADD_UPDATE, param);
    }
}
