// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx_local.h
//      Purpose :   The COMX-35 : shared between its parts.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdio.h>
#include <string.h>
#include "comx35.h"

extern uint8_t comxROM[COMX_ROM_SIZE];
extern uint8_t comxRAM[COMX_RAM_SIZE];
extern uint8_t comxPage[COMX_PAGE_SIZE];
extern uint8_t comxChars[COMX_CHARS_SIZE];

//
//      The CDP1869 and CDP1870's registers (comx_video.c, and comx_sound.c), and what their bits are.
//
typedef struct {
    uint16_t last[8];                                                               // As they were written
    uint8_t  bkg;                                                                   // OUT 3 : background colour 0-7
    bool     cfc;                                                                   // colour format control
    bool     dispOff,dispOffNow;                                                    // display off (from the next frame)
    uint8_t  col;                                                                   // which bit is which colour, 0-3
    bool     freshorz;                                                              // 40 columns (else 20)
    bool     cmem;                                                                  // OUT 5 : character memory through the PMA
    bool     line9;                                                                 // 1 : 8 line characters
    bool     line16;                                                                // 16 line characters
    bool     dblpage;                                                               // double page
    bool     fresvert;                                                              // single lines (else doubled)
    uint16_t pma;                                                                   // OUT 6 : page memory address
    uint16_t hma;                                                                   // OUT 7 : home address
} VISSTATE;

extern VISSTATE vis;
extern bool comxNTSC;
extern bool comxStarting;                                                           // The start up : no interrupts or refresh

#define DOTS_PER_LINE       (360)                                                   // Of the dot clock. A machine cycle is 16 of them.
#define DOT_CLOCK           (comxNTSC ? 5670000 : 5626000)
#define TOTAL_LINES         (comxNTSC ? 262 : 312)
#define FIRST_LINE          (comxNTSC ? 36 : 44)                                    // Of the display
#define DISPLAY_LINES       (comxNTSC ? 192 : 216)

void VISReset(void);
void VISOutput(int port,uint8_t data,uint16_t address);                             // OUT 3-7
void VISStartFrame(bool draw);
void VISDrawLine(int line);                                                         // The line about to be scanned
int VISTextRow(int row,uint8_t *codes);                                             // A row's codes : how many (0 : there isn't one)

//
//      The memory, as the CPU has it (documents/development/hardware.md).
//
//      $0000-$3FFF     ROM
//      $4000-$BFFF     RAM
//      $C000-$F3FF     Expansion : nothing is fitted, it reads $FF
//      $F400-$F7FF     Character memory : the character is the one in page memory at the address (or at the
//                      PMA, while CMEM is set), the line is address bits 0-3
//      $F800-$FFFF     Page memory, 1K, twice. While CMEM is set, all of it is the byte at the PMA.
//
static inline __attribute__((always_inline)) int MEMPageAddress(uint16_t a) {
    return (vis.cmem ? vis.pma : a) & (COMX_PAGE_SIZE - 1);
}

static inline int MEMCharacterAddress(uint16_t a) {
    return ((comxPage[MEMPageAddress(a)] & 0x7F) << 4) | (a & 0x0F);
}

static inline __attribute__((always_inline)) uint8_t MEMRead(uint16_t a) {
    if (a < COMX_RAM_START) return comxROM[a];
    if (a < COMX_RAM_START + COMX_RAM_SIZE) return comxRAM[a - COMX_RAM_START];
    if (a >= 0xF800) return comxPage[MEMPageAddress(a)];
    if (a >= 0xF400) return comxChars[MEMCharacterAddress(a)];
    return 0xFF;
}

static inline __attribute__((always_inline)) void MEMWrite(uint16_t a,uint8_t d) {
    if (a < COMX_RAM_START) return;
    if (a < COMX_RAM_START + COMX_RAM_SIZE) { comxRAM[a - COMX_RAM_START] = d;return; }
    if (a >= 0xF800) { comxPage[MEMPageAddress(a)] = d;return; }
    if (a >= 0xF400) comxChars[MEMCharacterAddress(a)] = d;
}

//
//      Words, high byte first, as BASIC keeps its pointers.
//
static inline uint16_t MEMReadWord(uint16_t a) { return (MEMRead(a) << 8) | MEMRead(a + 1); }
static inline void MEMWriteWord(uint16_t a,uint16_t w) { MEMWrite(a,w >> 8);MEMWrite(a + 1,w); }

//
//      The machine, as the CPU's instructions see it (comx_machine.c).
//
uint8_t MACInput(int port);
void MACOutput(int port,uint8_t data,uint16_t address);
void MACSetQ(bool q);
void MACUpdateFlags(void);                                                          // EF2 and EF3
extern uint32_t comxResets;                                                         // How many times it has been reset

//
//      The keyboard (comx_keyboard.c).
//
#define KEY_LATCH           (0x41A3)                                                // ROM's : the key it has read, 0 when it is taken
void KBCReset(void);
void KBCUpdate(void);                                                               // Once a frame
uint8_t KBCRead(void);                                                              // INP 3
bool KBCDataAvailable(void);                                                        // DA (EF3)
bool KBCRepeat(void);                                                               // RPT (EF2 once it has started)
void KBCType(const char *text);                                                     // Now, whether or not BASIC is ready
int KBCTyping(void);                                                                // Characters left

//
//      Places in the ROM where the emulator does the work (comx_traps.c).
//
extern bool trapPages[256];                                                         // Pages with one in them
bool TRAPCheck(uint16_t pc);                                                        // true if it did something instead
void TRAPReset(void);
bool TRAPHasStarted(void);                                                          // It is past its title
bool TRAPIsWaiting(void);                                                           // For a key
void TRAPKeyRead(void);

//
//      Files (comx_loader.c).
//
#define COMX_BINARY     (1)                                                         // .comx file types
#define COMX_BASIC      (2)
#define COMX_BASIC_FM   (3)
#define COMX_DATA       (5)
#define COMX_BASIC_REL  (6)

typedef struct {
    int type;                                                                       // COMX_xxx, 0 failed
    uint16_t start,end,exec;                                                        // Where it went (binary : exec)
    const char *error;                                                              // Why it failed
} LOADRESULT;

typedef enum { LOAD_ANY,LOAD_PROGRAM,LOAD_DATA } LOADKIND;                          // What it may be
bool LOADFile(const char *name,LOADKIND kind,LOADRESULT *result);
int LOADSaveProgram(const char *name);                                              // 0, or BASIC's error number
int LOADSaveData(const char *name);
void LOADStarted(void);                                                             // BASIC is ready : load what was asked for, and type
bool LOADIsWaiting(void);                                                           // There is something to do then
int LOADTextLeft(void);

//
//      Sound (comx_sound.c), and the time.
//
void COMXSoundReset(void);
void COMXSoundRun(int dots);                                                        // That much more, with the registers as they are
