// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx_module.h
//      Purpose :   The COMX-35 : its memory, video, sound, keyboard and CDP1802, interface.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Written from RCA's data sheets, the technical manual and the ROM (documents/development/hardware.md). MAME and
//      Emma 02 were read, to see how the hardware behaves : no code is taken from them.
//

#pragma once

#include "common_module.h"
#include "storage_module.h"

#define COMX_ROM_SIZE       (0x4000)                                                // $0000-$3FFF
#define COMX_RAM_START      (0x4000)                                                // $4000-$BFFF, 32K
#define COMX_RAM_SIZE       (0x8000)
#define COMX_PAGE_SIZE      (0x400)                                                 // Page memory : which character is where
#define COMX_CHARS_SIZE     (0x800)                                                 // Character memory : 128 characters x 16 lines
#define COMX_MAX_SPEED      (16)                                                    // Times real speed ; 0 is flat out

void COMXSetROM(const uint8_t *rom);                                                // Give it the ROM, before :
void COMXInitialise(void);
void COMXStart(void);                                                               // From power up : the memory is cleared
void COMXReset(void);                                                               // The reset button : it is kept
bool COMXIsNTSC(void);
void COMXSetNTSC(bool on);                                                          // An NTSC COMX, or a PAL one, from power up
void COMXRunFrame(bool draw);                                                       // A frame, and the keyboard
uint32_t COMXGetFrameCount(void);                                                   // Since it was started
int COMXFrameMicroseconds(void);
uint8_t COMXPeek(uint16_t address);                                                 // As the CPU would read it now
void COMXPoke(uint16_t address,uint8_t data);
uint8_t *COMXGetMemory(int which,int *size);                                        // 0 the RAM, 1 page memory, 2 character memory, whatever the CPU sees
uint16_t COMXGetVISRegister(int port);                                              // What was last written by OUT 3-7
bool COMXIsRunningFast(void);                                                       // Flat out : chosen, or starting up to load something
void COMXRedraw(void);                                                              // Draw all the picture again

void COMXTypeText(const char *text);                                                // Type, as on the keyboard. It leaves the title for BASIC first.
int COMXTypingLeft(void);                                                           // Characters
bool COMXIsReady(void);                                                             // All is typed, and it is waiting for a key
void COMXKeyboardWait(void);                                                        // Ignore the keys down now, until they go up
void COMXHoldJoystick(uint8_t buttons,int frames);                                  // Up 1, down 2, left 4, right 8, fire 10
#define COMX_MAX_CELLS      (40 * 27)
bool COMXGetTextScreen(uint8_t *chars,int *columns,int *rows);                      // false : the display is off

//
//      Programs (comx_loader.c)
//
bool COMXLoad(const char *name,bool run);                                           // Start it again, and load a .comx when BASIC is ready
bool COMXLoadBinary(const char *name,uint16_t address);                             // The same, for bytes at an address
void COMXCall(uint16_t address);                                                    // CALL it, after that
const char *COMXGetLoaded(void);                                                    // The last program loaded, or ""

void COMXSoundInitialise(void);
void COMXSoundClear(void);                                                          // Drop what hasn't been played
bool COMXRecordSound(const char *name);                                             // To a .wav (the PC)
void COMXRecordSoundEnd(void);

extern uint64_t comxTimeCPU,comxTimeVideo,comxTimeOther;                            // Microseconds spent, ever
extern uint64_t comxCycles;                                                         // Machine cycles run, ever

//
//      Running it at the right speed (comx_run.c)
//
bool COMXUpdate(void);                                                              // Run a frame if it is time : true if it did
void COMXSetSpeed(int times);                                                       // 1-16 ; 0 flat out
int COMXGetSpeed(void);
void COMXPause(bool on);
bool COMXIsPaused(void);
void COMXRunFrames(uint32_t frames);                                                // Run them, then pause
uint32_t COMXFramesLeft(void);
uint32_t COMXGetFramesDrawn(void);                                                  // Ever
void COMXDrawNextFrame(void);                                                       // Whatever the speed (a screenshot)
void COMXStartClock(void);                                                          // Time starts again from now
const char *COMXBuildCommit(void);
