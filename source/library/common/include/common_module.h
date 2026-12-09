// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      common_module.h
//      Purpose :   Common include files
//      Date :      4th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>

#define APIX

#ifdef DEBUG
#define LOG   COMPrint
#define ASSERT(x) if (!(x)) ERROR("Assert")
#else
#define LOG(...)    {}
#define ASSERT(x)   {}
#endif

#define ERROR(x) COMError(x,__LINE__,__FILE__)

typedef void (*COMUPDATEFUNCTION)(void);

void COMInitialise(void);
APIX void COMWrite(char *s);
void COMPrint(char *format,...);
void COMError(char *msg,int line,char *fileName);

APIX uint32_t COMClock(void);
APIX uint32_t COMGetFreeSystemMemory(void);
APIX void COMWait(uint32_t ms);

bool COMAppRunning(void);
void COMAddUpdateFunction(COMUPDATEFUNCTION updateFunc);
void COMUpdate(void);
APIX char *COMPlatformName(void);

#ifdef RUNTIME
bool SYSYield(void);
#define MAINPROGRAM MainApplication
#define KEEPINRAM(x) x
#else
#define MAINPROGRAM main
#define KEEPINRAM(x) __not_in_flash_func(x)
#endif

#ifdef RUNTIME
#define USEFLASH
#else
#include "pico/stdlib.h"
#include "hardware/watchdog.h"
#include "pico/multicore.h"
#define USEFLASH __in_flash()
#endif

