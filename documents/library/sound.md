# Sound

## Required Modules

- Common module
- DVI module (the sample rate depends on the clock speed it sets)

## Purpose

Plays samples from a sample source in stereo through the RP2350PC's PWM audio. It is in two files :

- src/sound.c : the PWM output on the board.
- source/runtime/source/sound/sound.c : the output in the runtime, using SDL 3.

## Usage Notes

SNDInitialise() starts the output, silent. SNDSetSource(function) sets what is played : function(&left,&right) makes the next sample, 16 bit signed ; NULL is silence. On the board it is called by an interrupt on core 0, SNDGetSampleFrequency() times a second, so it must be in RAM (KEEPINRAM) and quick ; in the runtime it is called on SDL's audio thread. The COMX's is SNDVISSample() (apps/comx35/app/vis_sound.c), the CDP1869's tone and noise.

SNDMute(true) outputs silence and stops calling the source, until SNDMute(false) ; the debugger uses it while the program is stopped (in the runtime, it pauses the SDL audio instead). SNDGetSampleFrequency() is the output's sample rate : 30,761 a second on the board, 44,100 in the runtime.

## Hardware

- GPIO 26 (left) and 27 (right) are PWM slice 5 A and B. They go through RC filters to the headphone socket and the PAM8003 amplifier (speaker connectors LSPK1 and RSPK1).
- The PWM counts to 8192 with no clock divider : a 13 bit sample every 8,192 cycles, 30,761 a second at 252MHz. The PWM wrap interrupt makes each sample. It runs on core 0 (core 1 draws the display), from RAM.
- GPIO 35 (AMP_SHDN) high turns the amplifier off, low on. The amplifier turns itself off when headphones are plugged in.
- GPIO 34 (AMP_VOL) low gives the amplifier full volume ; high, or PWM, would turn it down. It is held low.
- The ES8311 codec is not used.

## Revision

Written by Paul Robson, last revised 9 December 2026 (for the COMX-35 : a sample source replaces the OPL3).
