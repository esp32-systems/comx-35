// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx_cpu.c
//      Purpose :   The COMX-35's CDP1802 : its memory and I/O.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The CPU's code is built in here, with these (cpu1802/include/cpu_execute.h).
//

#include "comx_local.h"

#define CPU_READ(a)             MEMRead(a)
#define CPU_WRITE(a,d)          MEMWrite(a,d)
#define CPU_INPUT(p)            MACInput(p)
#define CPU_OUTPUT(p,d,a)       MACOutput(p,d,a)
#define CPU_SETQ(q)             MACSetQ(q)
#define CPU_TRAP(pc)            (trapPages[(pc) >> 8] && TRAPCheck(pc))             // PLOAD etc. in the ROM
#define CPU_REFRESH()           (!comxStarting)                                     // The memory's, by DMA

#include "cpu_execute.h"
