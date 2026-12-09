// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_debugger.h
//      Purpose :   CDP1802 debugger, on the board and in the runtime.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Compiled when CPU_DEBUGGER is defined (the library and the runtime define it).
//      cpu_execute.h then calls its run loop CPUExecuteInstructions(), and defines
//      CPUExecute() to call DBGExecute(), which runs it at full speed : breakpoints are
//      opcode $68 patched into memory, which the emulator stops on. F6 stops it ; the
//      runtime's -debug option starts it stopped. See documents/library/cpu1802.md
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

struct SDL_Surface;

#define DBG_BREAK_OPCODE    (0x68)                                                  // Stops the CPU (undefined on the 1802).

void DBGSetResetHandler(void (*handler)(void));                                    // What F1 does (default CPUReset)
void DBGStartStopped(void);                                                         // Start in the debugger (-debug)
int DBGExecute(int cycles);                                                         // CPUExecute(), under the debugger
int DBGDisassemble(uint16_t address,char *buffer);                                  // One instruction, returns its length.
int DBGStepOverAddress(uint16_t address);                                           // After a call (SEP) there, else -1.
void DBGSetInlineBytes(int reg,int count);                                          // SEP Rn is followed by count inline
                                                                                    // bytes (SCRT : R4 2 bytes, the default).
bool DBGRender(struct SDL_Surface *surface);                                        // Runtime, each frame : draws the debugger
                                                                                    // screen if it is showing (true if it did).
bool DBGRenderLine(int line,uint16_t *rgb);                                         // Board, each display line : 320 RGB555
                                                                                    // colours, true if the debugger is showing.

//
//      Defined in cpu_execute.h, with the application's memory macros.
//
int CPUExecuteInstructions(int cycles);                                             // The emulator's run loop.
uint8_t CPUPeek(uint16_t address);                                                  // Read memory, no I/O (CPU_FETCH).
uint8_t *CPUPointer(uint16_t address);                                              // Where that byte is (CPU_POINTER).
