// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      sound_module.h
//      Purpose :   Sound : plays samples from a sample source through PWM audio (or SDL in
//                  the runtime).
//      Date :      7th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#include "common_module.h"

//
//      A sample source makes the next stereo sample, 16 bit signed. On the board it is called
//      in an interrupt on core 0 (SNDGetSampleFrequency() times a second), so it must be in
//      RAM (KEEPINRAM) and quick ; in the runtime it is called on SDL's audio thread.
//
typedef void (*SNDSOURCE)(int16_t *left,int16_t *right);

void SNDInitialise(void);                                                           // Start the sound output (silent).
void SNDSetSource(SNDSOURCE source);                                                // What is played, NULL for silence.
void SNDMute(bool mute);                                                            // Silence, the source not called (debugger)
APIX int SNDGetSampleFrequency(void);                                               // Samples a second of the output
