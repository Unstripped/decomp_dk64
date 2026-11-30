#include "common.h"
#include "proto/global/13C920_csp_output_mode.h"

extern u8 gAudioSurroundEnabled;
extern u8 gAudioMonoEnabled;
extern u8 gAudioNarrowPanEnabled;
extern u8 gAuxBusStereo[];
extern u8 gAuxBusInvertCoefs[];
extern u8 gAuxBusOutputMode[];

void configureCSPOutputMode(u8 mode) {
    s32 i;

    gAudioSurroundEnabled = 0;
    gAudioMonoEnabled = 0;
    gAudioNarrowPanEnabled = 0;
    switch (mode) {
        case CSP_OUTPUT_MONO:
            gAudioMonoEnabled = 1;
            break;
        case CSP_OUTPUT_NARROW_PAN:
            gAudioNarrowPanEnabled = 1;
            break;
        case CSP_OUTPUT_SURROUND:
            gAudioSurroundEnabled = 1;
            break;
    }
    for (i = 0; i < 2; i++) {
        updateCSPOutputChannelMode(i, AUX_BUS_KEEP);
    }
}

void updateCSPOutputChannelMode(s32 chan, s32 outputMode) {
    if (outputMode == AUX_BUS_KEEP) {
        outputMode = gAuxBusOutputMode[chan];
    }
    gAuxBusStereo[chan] = 0;
    gAuxBusInvertCoefs[chan] = 0;
    switch (outputMode) {
        case AUX_BUS_INVERTED_IF_SURROUND:
            if (gAudioSurroundEnabled != 0) {
                gAuxBusInvertCoefs[chan] = 1;
            }
            break;
        case AUX_BUS_STEREO_IF_SURROUND:
            if (gAudioSurroundEnabled != 0) {
                gAuxBusStereo[chan] = 1;
            }
            break;
        case AUX_BUS_STEREO:
            if (gAudioMonoEnabled == 0) {
                gAuxBusStereo[chan] = 1;
            }
            break;
        case AUX_BUS_STEREO_INVERTED:
            if (gAudioMonoEnabled == 0) {
                gAuxBusStereo[chan] = 1;
                gAuxBusInvertCoefs[chan] = 1;
            }
            break;
    }
    gAuxBusOutputMode[chan] = outputMode;
}
