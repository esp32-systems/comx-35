// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx_run.c
//      Purpose :   Running the COMX in real time, or faster.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A frame is 112,320 dot clocks (PAL : 50.1 a second) or 94,320 (NTSC : 60.1), so the next is due that
//      long after the last was. Starting up is flat out if there is a program to load, or text to type.
//
//      One that is late is still run, but isn't drawn, though 10 a second always are. If it is very late
//      it starts again from now. Faster than real, only as many are drawn as can be seen. While it is
//      paused (control.py) nothing runs, but for the frames RUN asked for.
//

#include "comx_local.h"
#include "commit.h"                                                                 // BUILD_COMMIT (made by the build)
#include "sound_module.h"

#define SEEN_US         (16000)                                                     // Faster than real, one is only drawn this often.
#define ALWAYS_US       (100000)                                                    // However late, one is drawn this often.
#define VERY_LATE       (10)                                                        // Frames

static int speed = 1;                                                               // Times real speed, 0 for flat out
static bool paused = false;
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static bool drawNext = false;                                                       // Whatever else, draw the next
static uint64_t nextTime = 0;                                                       // When the next is due
static uint32_t framesDrawn = 0;

//
//      Flat out it is silent, as the sound would be too fast.
//
static void _StartAgain(void) {
    SNDMute(paused || speed == 0);
    nextTime = COMClockMicroseconds();
}

void COMXStartClock(void) { _StartAgain(); }

void COMXSetSpeed(int times) {
    speed = (times < 0) ? 0 : (times > COMX_MAX_SPEED) ? COMX_MAX_SPEED : times;
    _StartAgain();
}

int COMXGetSpeed(void) { return speed; }

void COMXPause(bool on) {
    paused = on;framesLeft = 0;
    _StartAgain();
}

bool COMXIsPaused(void) { return paused; }

/**
 * @brief      Run some frames, then pause.
 */
void COMXRunFrames(uint32_t frames) { COMXPause(true);framesLeft = frames; }

uint32_t COMXFramesLeft(void) { return framesLeft; }
uint32_t COMXGetFramesDrawn(void) { return framesDrawn; }
void COMXDrawNextFrame(void) { drawNext = true; }
bool COMXIsRunningFast(void) { return speed == 0 || (!TRAPHasStarted() && LOADIsWaiting()); }
const char *COMXBuildCommit(void) { return BUILD_COMMIT; }

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 *
 * @return     true if it did.
 */
bool COMXUpdate(void) {
    static uint64_t lastDrawn = 0;
    static bool wasFast = false;
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    const bool fast = COMXIsRunningFast();                                          // Chosen, or it is starting up
    if (wasFast && !fast) _StartAgain();
    wasFast = fast;
    bool draw = true;
    if (!fast) {
        const uint64_t frame = COMXFrameMicroseconds() / speed;
        if (now < nextTime) return false;
        if (now - nextTime > frame * VERY_LATE) _StartAgain();
        else draw = now - nextTime < frame || now - lastDrawn >= ALWAYS_US;
    }
    if (fast || speed != 1) draw = now - lastDrawn >= SEEN_US;
    if (drawNext) { drawNext = false;draw = true; }
    if (draw) { lastDrawn = now;framesDrawn++; }
    COMXRunFrame(draw);
    if (!fast) nextTime += COMXFrameMicroseconds() / speed;
    if (framesLeft != 0) framesLeft--;
    return true;
}
