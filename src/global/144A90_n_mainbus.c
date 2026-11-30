#include "common.h"
#include "audio_synth.h"
#include "proto/global/140600_syn_filter.h"

extern u8 gAuxBusStereo[];
extern u8 gAuxBusInvertCoefs[];

Acmd *n_alMainBusPull(s32 sampleCount, Acmd *ptr) {
    Acmd *result;
    s32 i;
    s32 unused;
    result = ptr;
    aClearBuffer(result++, 0x4E0, 0x2E0);
    for (i = 0; i < n_syn->maxAuxBusses; i++) {
        result = n_syn->mainBus->handler(sampleCount, result, i);
        if (gAuxBusStereo[i] != 0) {
            if (gAuxBusInvertCoefs[i] != 0) {
                aMix(result++, 0, 0x8000, 0x7C0, 0x4E0);
            } else {
                aMix(result++, 0, 0x7FFF, 0x7C0, 0x650);
            }
        } else {
            if (gAuxBusInvertCoefs[i] != 0) {
                aMix(result++, 0, 0x8000, 0x7C0, 0x650);
            } else {
                aMix(result++, 0, 0x7FFF, 0x7C0, 0x650);
            }
            aMix(result++, 0, 0x7FFF, 0x7C0, 0x4E0);
        }
        if (n_syn->auxBus[i].filter->lp.fgain > 0) {
            SynLPFilter *fx;

            fx = n_syn->auxBus[i].filter;
            if (fx->lp.first != 0) {
                rebuildLowPassCoefficients(&fx->lp, (f32)n_syn->outputRate);
            }
            aLoadADPCM(result++, 0x20, osVirtualToPhysical(fx->lp.coeff));
            {
                Acmd *cmd;

                cmd = result++;
                cmd->words.w0 = 0x0E0004E0;
                cmd->words.w1 = (u32)osVirtualToPhysical(fx->fstate[0]) & 0xFFFFFF & 0xFFFFFF; // ORIG: target masks twice at 0x2d0/0x2d4 (and t1,v0,at; and t3,t1,at)
            }
            {
                Acmd *cmd;

                cmd = result++;
                cmd->words.w0 = 0x0E000650;
                cmd->words.w1 = (u32)osVirtualToPhysical(fx->fstate[1]) & 0xFFFFFF & 0xFFFFFF; // ORIG: target masks twice at 0x314/0x318 (and t8,v0,at; and t0,t8,at)
            }
            fx->lp.first = 0;
        }
    }
    return result;
}
