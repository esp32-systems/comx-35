// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   COMX-35 emulator : main program.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include "comx35.h"
#include "cpu_debugger.h"
#ifdef RUNTIME
#include <runtime.h>
#endif

/**
 * @return     A time in microseconds.
 */
static uint64_t TimeMicroseconds(void) {
    #ifdef RUNTIME
    return SDL_GetTicksNS() / 1000;
    #else
    return time_us_64();
    #endif
}

/**
 * @brief      Wait, keeping the display, USB and keys going.
 */
static void WaitUntil(uint64_t when) {
    while (COMAppRunning()) {
        COMUpdate();
        uint64_t now = TimeMicroseconds();
        if (now >= when) break;
        #ifdef RUNTIME
        if (when - now > 2000) SDL_Delay(1);                                        // Do not use all the host's CPU.
        #endif
    }
}

int MAINPROGRAM(int argc,char *argv[]) {
    #ifdef RUNTIME
    if (!OPTParse(SYSGetArgumentCount(),SYSGetArguments())) return 0;
    #endif
    DVIInitialise();                                                                // The display (it sets the clock speed),
    KBDInitialise();                                                                // the keyboard, USB,
    HIDInitialise();                                                                // the gamepad,
    SNDInitialise();                                                                // and the sound.
    MACInitialise();                                                                // The COMX, reset.
    DVISetLineRenderer(VISRenderLine);
    if (!options.mute) SNDSetSource(SNDVISSample);
    #ifdef CPU_DEBUGGER
    DBGSetResetHandler(MACReset);                                                   // F1 resets the whole machine.
    DBGSetInlineBytes(0xD,1);                                                       // The ROM's SEP RD is followed by a byte.
    #endif

    uint64_t next = TimeMicroseconds();
    int frames = 0;
    while (COMAppRunning()) {
        MACRunFrame();
        if (MACIsFastBooting()) {                                                   // -fastboot : flat out, no waiting,
            if (++frames % 10 == 0) COMUpdate();                                    // just keeping the display etc. going.
            next = TimeMicroseconds();
            continue;
        }
        uint64_t now = TimeMicroseconds();
        next += MACFrameMicroseconds();
        if (now > next + 100000) next = now;                                        // Fallen behind (or the debugger) : start again.
        WaitUntil(next);
    }
    return 0;
}
