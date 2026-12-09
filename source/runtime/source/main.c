// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   Runtime main program.
//      Date :      4th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include "runtime.h"
#include "cpu_debugger.h"
#include <string.h>
#include <SDL3/SDL_main.h>                                                         // Only in the file with main() : SDL3 needs it on some platforms.

bool isAppRunning = true;

#define FRAME_RATE  (60)                                                            // As the board's display (640x480, 60Hz).

static uint32_t nextUpdateTime = 0,firstFrameTime = 0,frameNumber = 0;

/**
 * @brief      Is the app still running (for simulator)
 *
 * @return     true if the app is still running.
 */
bool COMAppRunning(void) {
    return isAppRunning;
}


/**
 * @brief      Yield, body executed at FRAME_RATE
 *
 * @return     true if a frame was drawn.
 */
bool SYSYield(void) {
    uint32_t now = COMClock();
    if (now >= nextUpdateTime) {                                                    // So do this to limit the repaint rate to the frame rate.
        if (firstFrameTime == 0 || now - nextUpdateTime > 100) {                    // First frame, or fallen behind : start timing again.
            firstFrameTime = now;frameNumber = 0;
        }
        frameNumber++;                                                              // Work out next VSync, from the first frame so
        if (frameNumber == FRAME_RATE) {                                            // it is FRAME_RATE exactly, not whole ms apart.
            firstFrameTime += 1000;frameNumber = 0;                                 // (A second's worth : start from there.)
        }
        nextUpdateTime = firstFrameTime + frameNumber * 1000 / FRAME_RATE;
        if (SYSPollUpdate() == 0) isAppRunning = false;                             // Redraw
        return true;
    }
    return false;
}

/**
 * @brief      Main program.
 *
 * @param[in]  argc  The count of arguments
 * @param      argv  The arguments array
 *
 * @return     { description_of_the_return_value }
 */

void MainApplication(void);

static int argCount = 0;
static char **argList = NULL;

/**
 * @brief      The command line, for the application (the board has none : 0 and NULL).
 */
int SYSGetArgumentCount(void) {
    return argCount;
}

char **SYSGetArguments(void) {
    return argList;
}

int main(int argc,char *argv[]) {
    argCount = argc;argList = argv;
    for (int i = 1;i < argc;i++) {                                                  // Options
        #ifdef CPU_DEBUGGER
        if (strcmp(argv[i],"-debug") == 0) DBGStartStopped();                       // -debug : start in the CPU debugger
        #endif
    }
    SYSOpen(false);                                                                 // Start SDL and Controller/Sound that use it
    MainApplication();                                                              // Run the program
    SYSClose();                                                                     // Close down
    return(0);
}
