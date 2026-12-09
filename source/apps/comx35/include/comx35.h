// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx35.h
//      Purpose :   COMX-35 emulator : the interfaces of its modules.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The emulator is a set of modules, one for each part of the machine :
//
//          memory.c        The memory map : ROM, RAM, page and character memory access.
//          cpu.c           The CDP1802 : its memory and I/O wired to the other modules.
//          vis_video.c     CDP1869/1870 video : the registers, and drawing the display.
//          vis_sound.c     CDP1869 sound : the tone and noise generators.
//          kbd1871.c       CDP1871 keyboard encoder : the host keyboard, typing text in.
//          joystick.c      The built in joystick, from a USB gamepad (or the cursor keys).
//          machine.c       Timing : scan lines, interrupts, EF flags, reset, the speed.
//          loader.c        .comx files, and binaries, into memory ; saving them.
//          traps.c         ROM traps : PLOAD/PSAVE/DLOAD/DSAVE "name", start up actions.
//          options.c       The command line.
//          files.c         Reading and writing files (the USB key, or storage).
//          rom.c           The COMX-35 BASIC ROM (made by scripts/makerom.py).
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "rp2350pc.h"

//
//      ---------------------------------------- Memory --------------------------------------
//
#define ROM_SIZE        (0x4000)                                                    // $0000-$3FFF
#define RAM_START       (0x4000)                                                    // $4000-$BFFF, 32K
#define RAM_SIZE        (0x8000)
#define CHARRAM_START   (0xF400)                                                    // $F400-$F7FF character memory
#define PAGERAM_START   (0xF800)                                                    // $F800-$FFFF page memory (1K mirrored)
#define PAGERAM_SIZE    (0x400)
#define CHARRAM_SIZE    (0x800)                                                     // 128 characters x 16 lines

extern const uint8_t comxROM[ROM_SIZE];                                             // rom.c
extern uint8_t memROM[ROM_SIZE];                                                    // Copy, writable for breakpoints
extern uint8_t memRAM[RAM_SIZE];
extern uint8_t pageRAM[PAGERAM_SIZE];
extern uint8_t charRAM[CHARRAM_SIZE];

void MEMReset(bool clearRAM);
uint8_t MEMReadFunction(uint16_t address);                                          // CPU's view (as CPU_READ)
void MEMWriteFunction(uint16_t address,uint8_t data);                               // CPU's view (as CPU_WRITE)
uint8_t *MEMPointer(uint16_t address);                                              // Where a byte is (debugger)
uint16_t MEMReadWord(uint16_t address);                                             // Big endian, as BASIC holds them
void MEMWriteWord(uint16_t address,uint16_t data);

//
//      --------------------------------- CDP1869/70 video -----------------------------------
//
typedef struct _VISState {
    uint8_t  bkg;                                                                   // OUT 3 : background colour 0-7
    bool     cfc;                                                                   //         colour format control
    bool     dispoff,dispoffLatch;                                                  //         display off (latched at vblank)
    uint8_t  col;                                                                   //         colour mode 0-3
    bool     freshorz;                                                              //         40 columns (else 20)
    bool     cmem;                                                                  // OUT 5 : character memory via PMA
    bool     line9;                                                                 //         1 : 8 line characters
    bool     line16;                                                                //         16 line characters
    bool     dblpage;                                                               //         double page
    bool     fresvert;                                                              //         single lines (else doubled)
    uint16_t pma;                                                                   // OUT 6 : page memory address
    uint16_t hma;                                                                   // OUT 7 : home address
    bool     pal;                                                                   // PAL (else NTSC) timing
} VISSTATE;

extern VISSTATE vis;

void VISReset(bool pal);
void VISOutput(int port,uint8_t data,uint16_t address);                             // OUT 3-7
uint8_t VISReadCharacterRAM(uint16_t address);                                      // CPU $F400-$F7FF
void VISWriteCharacterRAM(uint16_t address,uint8_t data);
void VISStartFrame(void);                                                           // Vertical blank : latches
bool VISRenderLine(int line,uint16_t *rgb);                                         // DVI line renderer, 320 RGB555
int VISFirstDisplayLine(void);                                                      // Scan line display starts on
int VISDisplayLines(void);                                                          // Lines of display (216 / 192)
int VISTotalLines(void);                                                            // Lines a frame (312 / 262)

//
//      ---------------------------------- CDP1869 sound -------------------------------------
//
void SNDVISReset(void);
void SNDVISOutput4(uint16_t value);                                                 // OUT 4 : tone
void SNDVISOutput5(uint16_t value);                                                 // OUT 5 : noise (high byte)
void SNDVISSample(int16_t *left,int16_t *right);                                    // The sample source

//
//      ------------------------------- CDP1871 keyboard -------------------------------------
//
#define KEY_RAW_CR      (0x80)                                                      // Raw codes of the D8 keys.
#define KEY_RAW_ESC     (0x81)
#define KEY_RAW_UP      (0x82)
#define KEY_RAW_RIGHT   (0x83)
#define KEY_RAW_LEFT    (0x84)
#define KEY_RAW_DOWN    (0x85)
#define KEY_RAW_DEL     (0x86)
#define KEY_RAW_SPACE   (0x7F)                                                      // SPACE (no SHIFT)

void KBDCReset(void);
void KBDCUpdate(void);                                                              // Once a frame : the keys held.
uint8_t KBDCRead(void);                                                             // INP 3
bool KBDCDataAvailable(void);                                                       // DA (EF3)
bool KBDCRepeat(void);                                                              // RPT (EF2 once running)
void KBDCType(const char *text);                                                    // Type text in (\r is RETURN)
bool KBDCTyping(void);                                                              // Still typing it.
int KBDCCharacterToRaw(uint8_t c);                                                  // ASCII -> raw code, -1 none

//
//      ------------------------------------- Joystick ---------------------------------------
//
int JOYGetRawKeys(int *keys,int max);                                               // Raw codes of the keys it presses

//
//      ----------------------------------- The machine --------------------------------------
//
void MACInitialise(void);
void MACReset(void);                                                                // Power on / reset
void MACRunFrame(void);                                                             // One frame (50/60 a second)
void MACSetQ(bool q);                                                               // Q has changed
uint8_t MACInput(int port);                                                         // INP 1-7
void MACOutput(int port,uint8_t data,uint16_t address);                             // OUT 1-7
void MACSetSpeed(int percent);                                                      // CPU speed, 100 is normal
uint32_t MACFrameMicroseconds(void);                                                // Real time of a frame
bool MACIsFastBooting(void);                                                        // -fastboot, and still starting

//
//      ------------------------------------- Loading ----------------------------------------
//
#define COMX_BINARY     (1)                                                         // .comx file types
#define COMX_BASIC      (2)
#define COMX_BASIC_FM   (3)
#define COMX_DATA       (5)
#define COMX_BASIC_REL  (6)

typedef struct _LoadResult {
    int type;                                                                       // COMX_xxx, 0 failed
    uint16_t start,end,exec;                                                        // Where it went (binary : exec)
    const char *error;                                                              // Why it failed
} LOADRESULT;

bool LOADComxImage(const uint8_t *data,int size,LOADRESULT *result);               // A .comx file, in memory.
#define LOAD_ANY        (0)                                                         // What LOADComxFile() accepts
#define LOAD_PROGRAM    (1)
#define LOAD_DATA       (2)
bool LOADComxFile(const char *name,int kind,LOADRESULT *result);                    // A .comx file
bool LOADBinaryFile(const char *name,uint16_t address,LOADRESULT *result);         // A binary, at an address
int SAVEProgram(const char *name);                                                  // PSAVE : 0 or error
int SAVEData(const char *name);                                                     // DSAVE

//
//      ------------------------------------- Files ------------------------------------------
//
#define FILE_MAX_SIZE   (0x10000)

int FILELoad(const char *name,uint8_t *buffer,int maxSize);                         // Bytes read, -1 if not found
bool FILESave(const char *name,const uint8_t *data,int size);
bool FILEFind(const char *name,char *found,int size);                               // Case insensitive, adds .comx

//
//      ------------------------------------ ROM traps ---------------------------------------
//
extern bool trapPages[256];                                                         // Pages with a trap in them
bool TRAPCheck(uint16_t pc);                                                        // true if it acted.
bool TRAPHasStarted(void);                                                          // Reached BASIC (command line done)
void TRAPReset(void);
void TRAPInitialise(void);

//
//      ------------------------------------- Options -----------------------------------------
//
typedef struct _Options {
    bool ntsc;                                                                      // NTSC timing, not PAL
    int speed;                                                                      // CPU speed, percent
    const char *comxFile;                                                           // .comx to load after boot,
    bool run;                                                                       // and run it.
    const char *binFile;                                                            // Binary to load,
    int binAddress;                                                                 // at this address,
    int execAddress;                                                                // run from here (-1 none).
    const char *type;                                                               // Text to type after boot
    bool mute;                                                                      // No sound
    bool fastBoot;                                                                  // Flat out until started
} OPTIONS;

extern OPTIONS options;

bool OPTParse(int argc,char *argv[]);                                               // false to stop (help, error)
