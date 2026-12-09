// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      system.c
//      Purpose :   System code
//      Date :      4th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include <runtime.h>
#include "cpu_debugger.h"

static SDL_Window *mainWindow = NULL;
static SDL_Surface *mainSurface = NULL;

static int startTime = 0,endTime = 0,frameCount = 0;

#define RED(x) ((((x) >> 8) & 0xF) * 17)
#define GREEN(x) ((((x) >> 4) & 0xF) * 17)
#define BLUE(x) ((((x) >> 0) & 0xF) * 17)

static const char *windowTitle = "COMX-35 Emulator";

/**
 * @brief      Set the window title (before SYSOpen(), which main() calls first : so this
 *             is for a runtime that calls SYSOpen() itself).
 */
void SYSSetTitle(const char *title) {
    windowTitle = title;
}

bool soundMuted = false;                                                            // SYSOpen() muted the sound : it stays off.

/**
 * @brief      Open the main window and start everything off
 *
 * @param[in]  muteSound  Mute sound on simulator
 *
 */
void SYSOpen(bool muteSound) {
    soundMuted = muteSound;

    if (!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD))    {              // Try to initialise SDL Video and Audio
        exit(printf( "SDL could not initialize! SDL_Error: %s\n", SDL_GetError()));
    }
    mainWindow = SDL_CreateWindow(windowTitle,                        // Try to create a window
                            640*AS_SCALEX,480*AS_SCALEY, 0);                         // (DVISetDisplayArea() may shrink it)
    if (mainWindow == NULL) {
        exit(printf( "Window could not be created! SDL_Error: %s\n", SDL_GetError() ));
    }

    mainSurface = SDL_GetWindowSurface(mainWindow);                                 // Get a surface to draw on.

    CTLFindControllers();                                                           // Have to be done after SDL Initialisation.
    SOUNDOpen();                                                                    // Open the sound device,
    if (!muteSound) SOUNDPlay();                                                    // and start it.

    SDL_HideCursor();                                                               // Hide mouse cursor
    startTime = COMClock();
}


static int isRunning = -1;                                                          // Is app running

/**
 * @brief      Check the SDL message queue, update gamepad and keyboard, update display.
 *
 * @return     { description_of_the_return_value }
 */
int SYSPollUpdate(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {                                                 // While events in event queue.
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {      // Exit if ESC/Ctrl+ESC pressed tbc,
            int ctrl = ((SDL_GetModState() & SDL_KMOD_LCTRL) != 0);                 // If control pressed
            if (ctrl == 0) isRunning = 0;                                           // Exit
        }
        if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) {   // Handle other keys, which may go up or down.
            KBDProcessEvent(event.key.scancode,SDL_GetModState(),event.type == SDL_EVENT_KEY_DOWN);
        }
        if (event.type == SDL_EVENT_GAMEPAD_ADDED) CTLFindControllers();             // Gamepads plugged in and out.
        if (event.type == SDL_EVENT_GAMEPAD_REMOVED) CTLRemoveController(event.gdevice.which);
        if (event.type == SDL_EVENT_QUIT) {                                         // Exit on Alt+F4 etc.
            isRunning = 0;
        }
    }
    mainSurface = SDL_GetWindowSurface(mainWindow);                                 // (It changes if the window is resized.)
    CTLUpdateController();                                                          // The gamepad, as a USB report.
    frameCount++;
    SYSRectangle(NULL,0x008);
    #ifdef CPU_DEBUGGER
    if (!DBGRender(mainSurface)) RNDRender(mainSurface);                            // The debugger's screen when it is stopped.
    #else
    RNDRender(mainSurface);
    #endif
    SDL_UpdateWindowSurface(mainWindow);                                            // And update the main window.  
    return isRunning;
}

/**
 * @brief      Close down everything
 */
void SYSClose(void) {
    endTime = COMClock();
    SDL_DestroyWindow(mainWindow);                                                  // Destroy working window
    SOUNDStop();                                                                    // Shut audio up.
    SOUNDClose();
    SDL_Quit();                                                                     // Exit SDL.
    if (frameCount > 0 && endTime > startTime) printf("Frame Rate %.2f\n",frameCount/((endTime-startTime)/1000.0));
}


/**
 * @brief      Resize the window (the display area has changed).
 */
void SYSResizeWindow(int width,int height) {
    if (mainWindow == NULL) return;
    SDL_SetWindowSize(mainWindow,width,height);
    SDL_SyncWindow(mainWindow);
    mainSurface = SDL_GetWindowSurface(mainWindow);
}

/**
 * @brief      Return the drawing surface
 *
 * @return     SDL Surface pointer
 */
SDL_Surface *SYSGetSurface(void) {
    return mainSurface;
}

/**
 * @brief      Draw arectangle on the working surface
 *
 * @param      rc      Rectangle dimensions
 * @param[in]  colour  Fill Colour
 */
void SYSRectangle(SDL_Rect *rc,int colour) {
    SDL_FillSurfaceRect(mainSurface,rc,SDL_MapSurfaceRGB(mainSurface,RED(colour),GREEN(colour),BLUE(colour)));
}


