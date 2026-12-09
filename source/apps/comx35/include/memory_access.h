// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      memory_access.h
//      Purpose :   The COMX-35 memory map, inline (for the CPU, and memory.c).
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      $0000-$3FFF     ROM (BASIC and the operating system)
//      $4000-$BFFF     RAM, 32K
//      $C000-$F3FF     Expansion : nothing fitted, reads $FF
//      $F400-$F7FF     Character memory, through the CDP1869 (see vis_video.c)
//      $F800-$FFFF     Page memory (the screen), 1K, mirrored. While CMEM is set (OUT 5 bit
//                      0), every address here is the cell at the PMA (OUT 6) instead.
//

#pragma once
#include "comx35.h"

static uint8_t noMemory = 0xFF;                                                     // What is not there (debugger)

static inline __attribute__((always_inline)) int MEMPageAddress(uint16_t a) {
    if (vis.cmem) a = vis.dblpage ? vis.pma : (vis.pma & 0x3FF);                    // CMEM : the PMA's cell
    return a & (PAGERAM_SIZE-1);
}

static inline __attribute__((always_inline)) uint8_t MEMRead(uint16_t a) {
    if (a < RAM_START) return memROM[a];
    if (a < RAM_START + RAM_SIZE) return memRAM[a - RAM_START];
    if (a >= PAGERAM_START) return pageRAM[MEMPageAddress(a)];
    if (a >= CHARRAM_START) return VISReadCharacterRAM(a);
    return 0xFF;
}

static inline __attribute__((always_inline)) void MEMWrite(uint16_t a,uint8_t d) {
    if (a < RAM_START) return;
    if (a < RAM_START + RAM_SIZE) { memRAM[a - RAM_START] = d;return; }
    if (a >= PAGERAM_START) { pageRAM[MEMPageAddress(a)] = d;return; }
    if (a >= CHARRAM_START) VISWriteCharacterRAM(a,d);
}

static inline __attribute__((always_inline)) uint8_t MEMFetch(uint16_t a) {         // Code : no character memory side effects
    if (a < RAM_START) return memROM[a];
    if (a < RAM_START + RAM_SIZE) return memRAM[a - RAM_START];
    if (a >= PAGERAM_START) return pageRAM[a & (PAGERAM_SIZE-1)];
    return 0xFF;
}

static inline uint8_t *MEMPointerInline(uint16_t a) {
    if (a < RAM_START) return &memROM[a];
    if (a < RAM_START + RAM_SIZE) return &memRAM[a - RAM_START];
    if (a >= PAGERAM_START) return &pageRAM[a & (PAGERAM_SIZE-1)];
    noMemory = 0xFF;
    return &noMemory;
}
