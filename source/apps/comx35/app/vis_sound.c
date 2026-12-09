// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vis_sound.c
//      Purpose :   CDP1869 sound : a square wave tone generator and a white noise generator.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      OUT 4 (the address bus word) :  bits 0-3 tone amplitude, 4-6 tone frequency range,
//                                      7 tone off, 8-14 tone divider.
//      OUT 5 (the address bus word) :  bits 8-11 noise amplitude, 12-14 noise frequency
//                                      range, 15 noise off (bits 0-7 are the display's).
//
//      The tone's output changes every (512 >> range) * (divider + 1) clocks of the dot
//      clock (5.626MHz PAL, 5.67MHz NTSC), so its frequency is (dot clock / 2) / that : the
//      COMX's TONE and MUSIC (see basic_rom.md). The noise is a 17 bit shift register,
//      shifted every 4096 >> range clocks. Amplitudes are 0-15, linear (as MAME).
//
//      SNDVISSample() is the sample source, called by the sound output (an interrupt on the
//      board, SDL's audio thread in the runtime) : the registers are read as they are.
//

#include "comx35.h"

#define AMPLITUDE_SCALE     (1000)                                                  // Each generator's level, at 15 : 15000.

static volatile uint16_t toneRegister = 0x0080,noiseRegister = 0x8000;              // Both off
static uint32_t tonePhase,noisePhase;                                               // In 1/65536 of a dot clock
static bool toneOutput;
static uint32_t lfsr = 0x08144;

void SNDVISReset(void) {
    toneRegister = 0x0080;noiseRegister = 0x8000;
    lfsr = 0x08144;
}

void SNDVISOutput4(uint16_t value) {
    toneRegister = value;
}

void SNDVISOutput5(uint16_t value) {
    noiseRegister = value;
}

/**
 * @brief      The next sample : tone and noise, mono, on both sides.
 */
void KEEPINRAM(SNDVISSample)(int16_t *left,int16_t *right) {
    static uint32_t clocksPerSample = 0;                                            // Dot clocks a sample, 16.16
    static bool lastPAL = false;
    if (clocksPerSample == 0 || lastPAL != vis.pal) {
        lastPAL = vis.pal;
        uint64_t dot = vis.pal ? 5626000 : 5670000;
        clocksPerSample = (uint32_t)((dot << 16) / SNDGetSampleFrequency());
    }
    int level = 0;
    uint16_t tone = toneRegister,noise = noiseRegister;

    int toneAmp = tone & 15;
    if ((tone & 0x80) == 0 && toneAmp != 0) {
        uint32_t period = (uint32_t)(512 >> ((tone >> 4) & 7)) * (((tone >> 8) & 0x7F) + 1);
        tonePhase += clocksPerSample;
        uint32_t whole = tonePhase >> 16;
        if (whole >= period) {
            uint32_t toggles = whole / period;
            if (toggles & 1) toneOutput = !toneOutput;
            tonePhase -= (toggles * period) << 16;
        }
        level += toneOutput ? toneAmp : -toneAmp;
    }

    int noiseAmp = (noise >> 8) & 15;
    if ((noise & 0x8000) == 0 && noiseAmp != 0) {
        uint32_t period = 4096 >> ((noise >> 12) & 7);
        noisePhase += clocksPerSample;
        while ((noisePhase >> 16) >= period) {
            noisePhase -= period << 16;
            uint32_t bit = (lfsr ^ (lfsr >> 3) ^ (lfsr >> 4) ^ (lfsr >> 9) ^ (lfsr >> 10) ^
                            (lfsr >> 12) ^ (lfsr >> 13) ^ (lfsr >> 14) ^ (lfsr >> 16)) & 1;
            lfsr = (lfsr >> 1) | (bit << 16);
        }
        level += (lfsr & 1) ? noiseAmp : -noiseAmp;
    }
    *left = *right = (int16_t)(level * AMPLITUDE_SCALE);
}
