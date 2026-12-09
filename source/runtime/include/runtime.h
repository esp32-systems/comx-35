// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      runtime.h
//      Purpose :   Runtime header
//      Date :      4th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

//
//      Low level stuff implemented directly.
//
#include "common_module.h"
#include "usb_module.h"
#include "dvi_module.h"
#include "psram_module.h"
#include "keyboard_module.h"
#include "sound_module.h"

#include <SDL3/SDL.h>
#include <unistd.h> 
#include <sys/stat.h>
#include <errno.h>
#include <stdarg.h>

#define AS_SCALEX 	(3)
#define AS_SCALEY   (2)

#define __in_flash()

void SYSOpen(bool muteSound);
int SYSPollUpdate(void);
void SYSClose(void);
void SYSRectangle(SDL_Rect *rc,int colour);
SDL_Surface *SYSGetSurface(void);

void RNDRender(SDL_Surface *surface);

void KBDProcessEvent(int scanCode,int modifiers,bool isDown);
void USBDispatchPacket(USBREPORT *r);
void CTLFindControllers(void);
void CTLRemoveController(SDL_JoystickID id);
void CTLUpdateController(void);
void SYSSetTitle(const char *title);
void SYSResizeWindow(int width,int height);
int SYSGetArgumentCount(void);
char **SYSGetArguments(void);

int32_t FSMapErrorCode(void);
int32_t FSGetValidateHandle(int32_t handle, bool isDirectory,void **fsObjectPtr);
void FSInitialise(void);
bool FSProcessFileName(char **pFileName);
int32_t FSAllocateRecord(bool isDirectory);
void FSFreeRecord(uint32_t handle);

#define CHECKFSAVAILABLE() {}

void SOUNDOpen(void);
void SOUNDClose(void);
extern bool soundMuted;                                                             // SYSOpen() muted the sound.
void SOUNDPlay(void);
void SOUNDStop(void);
