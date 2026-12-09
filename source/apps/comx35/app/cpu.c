// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu.c
//      Purpose :   The COMX-35's CDP1802 : the emulator, with the machine's memory and I/O.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include "comx35.h"
#include "memory_access.h"

#define CPU_READ(a)             MEMRead(a)
#define CPU_WRITE(a,d)          MEMWrite(a,d)
#define CPU_FETCH(a)            MEMFetch(a)
#define CPU_POINTER(a)          MEMPointerInline(a)
#define CPU_INPUT(p)            MACInput(p)
#define CPU_OUTPUT(p,d,a)       MACOutput(p,d,a)
#define CPU_SETQ(q)             MACSetQ(q)
#define CPU_TRAP(pc)            (trapPages[(pc) >> 8] && TRAPCheck(pc))             // PLOAD etc. in the ROM

#include "cpu_execute.h"
