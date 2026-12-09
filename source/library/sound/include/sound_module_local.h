// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      sound_module_local.h
//      Purpose :   Sound internals
//      Date :      7th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#define AUDIO_PIN_L         (26)                                                    // PWM5 A : left PWM audio
#define AUDIO_PIN_R         (27)                                                    // PWM5 B : right, the same PWM slice
#define AUDIO_AMP_VOLUME    (34)                                                    // High (or PWM) turns the amplifier down
#define AUDIO_AMP_SHUTDOWN  (35)                                                    // High turns the amplifier off

#define SAMPLE_DIVIDER      (1)                                                     // PWM clock divider, and wrap : a 13 bit sample
#define SAMPLE_WRAP         (8191)                                                  // every 8192 cycles (30.7kHz at 252MHz)

