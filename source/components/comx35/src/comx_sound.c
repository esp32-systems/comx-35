// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx_sound.c
//      Purpose :   The CDP1869's sound : its tone and noise.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      OUT 4 (the address bus) :   bits 0-3 the tone's amplitude, 4-6 its frequency range, 7 tone off, 8-14 its divider.
//      OUT 5 (the address bus) :   bits 8-11 the noise's amplitude, 12-14 its frequency range, 15 noise off (bits 0-7 are
//                                  the display's).
//
//      The tone changes every (512 >> range) * (divider + 1) dot clocks. The noise is a 17 bit shift register, shifted
//      every 4096 >> range. Amplitudes are 0-15.
//
//      They run with the machine, a line at a time. A sample is the average over its time. The sound output takes them
//      from a ring, which holds up to a few frames. Flat out there is no sound. At twice the speed it plays at twice the
//      pitch, and so on.
//

#include "comx_local.h"

#define RING            (8192)                                                      // (a power of 2)
#define MOST            (4800)                                                      // Kept waiting, at most
#define VOLUME          (1000)                                                      // Of a step : each is 15000 at the most.
#define TOO_HIGH        (64)                                                        // Dot clocks : a tone changing faster can't be heard, or sampled.

static int16_t ring[RING];
static volatile uint32_t in,out;                                                    // Written, read
static uint32_t phase;                                                              // Dot clocks x the sample rate
static int32_t total,count;                                                         // The sample being made
static int rate;
static int toneLeft,noiseLeft;                                                      // Dot clocks until each changes
static bool toneHigh;
static uint32_t shifter;
static FILE *recording = NULL;                                                      // -wav
static uint32_t recorded;                                                           // Samples in it

static void _Source(int16_t *stereo,int frames) {
    static int16_t value = 0;
    for (int i = 0;i < frames;i++) {
        if (out != in) { value = ring[out & (RING - 1)];__atomic_store_n(&out,out + 1,__ATOMIC_RELEASE); }
        else value -= value / 64;                                                   // Nothing : fade, without a click
        *stereo++ = value;*stereo++ = value;
    }
}

void COMXSoundInitialise(void) {
    rate = SNDGetSampleFrequency();
    SNDSetSource(_Source);
}

/**
 * @brief      Both off. (After the registers have been cleared.)
 */
void COMXSoundReset(void) {
    vis.last[4] = 0x0080;vis.last[5] = 0x8000;
    shifter = 0x08144;toneLeft = noiseLeft = 1;toneHigh = false;
}

/**
 * @brief      A sample is done.
 */
static void _Sample(int16_t y) {
    if (recording != NULL) { fwrite(&y,2,1,recording);recorded++; }
    if (in - out < MOST) { ring[in & (RING - 1)] = y;__atomic_store_n(&in,in + 1,__ATOMIC_RELEASE); }
}

void COMXSoundRun(int dots) {
    if (rate <= 0 || (COMXIsRunningFast() && recording == NULL)) return;
    const int clock = DOT_CLOCK * ((recording != NULL || COMXGetSpeed() == 0) ? 1 : COMXGetSpeed());
    const uint16_t tone = vis.last[4],noise = vis.last[5];
    const int tonePeriod = (512 >> ((tone >> 4) & 7)) * (((tone >> 8) & 0x7F) + 1);
    const int noisePeriod = 4096 >> ((noise >> 12) & 7);
    const int toneLevel = ((tone & 0x80) || tonePeriod < TOO_HIGH) ? 0 : tone & 15;
    const int noiseLevel = (noise & 0x8000) ? 0 : (noise >> 8) & 15;
    if (toneLeft > tonePeriod) toneLeft = tonePeriod;
    if (noiseLeft > noisePeriod) noiseLeft = noisePeriod;
    while (dots > 0) {
        int n = (clock - (int)phase + rate - 1) / rate;                             // To the end of this sample, or something changing
        if (n > dots) n = dots;
        if (toneLevel != 0 && n > toneLeft) n = toneLeft;
        if (noiseLevel != 0 && n > noiseLeft) n = noiseLeft;
        if (n < 0) n = 0;                                                           // (The speed has just gone down.)
        total += ((toneHigh ? toneLevel : -toneLevel) + ((shifter & 1) ? noiseLevel : -noiseLevel)) * n;
        count += n;phase += n * rate;dots -= n;
        if (toneLevel != 0 && (toneLeft -= n) <= 0) { toneLeft = tonePeriod;toneHigh = !toneHigh; }
        if (noiseLevel != 0 && (noiseLeft -= n) <= 0) {
            const uint32_t s = shifter;
            noiseLeft = noisePeriod;
            shifter = (s >> 1) | (((s ^ (s >> 3) ^ (s >> 4) ^ (s >> 9) ^ (s >> 10) ^ (s >> 12) ^ (s >> 13) ^ (s >> 14) ^ (s >> 16)) & 1) << 16);
        }
        if ((int)phase < clock) continue;
        phase -= clock;
        if (count != 0) _Sample(total * VOLUME / count);
        total = count = 0;
    }
}

void COMXSoundClear(void) { __atomic_store_n(&out,in,__ATOMIC_RELEASE); }

/**
 * @brief      Record the sound (whatever the speed), as a .wav, 16 bit mono.
 */
bool COMXRecordSound(const char *name) {
    static const uint8_t blank[44];
    recording = fopen(name,"wb");
    if (recording == NULL) { LOG("Can't write %s",name);return false; }
    recorded = 0;
    fwrite(blank,1,sizeof(blank),recording);                                        // (Its header, when it is known)
    return true;
}

void COMXRecordSoundEnd(void) {
    if (recording == NULL) return;
    const uint32_t bytes = recorded * 2;
    uint32_t header[11] = { 0x46464952,bytes + 36,0x45564157,0x20746D66,16,0x00010001,rate,rate * 2,0x00100002,0x61746164,bytes };
    fseek(recording,0,SEEK_SET);
    fwrite(header,1,sizeof(header),recording);
    fclose(recording);
    recording = NULL;
}
