// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      screen.c
//      Purpose :   CDP1802 debugger screen, as a grid of characters.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A grid of GRID_WIDTH x GRID_HEIGHT characters (the Neo6502 emulator's 5 x 7 font in
//      6 x 8 cells), which each platform shows (platform_runtime.c, platform_board.c) :
//
//          Rows 0-16, columns 0-28     Disassembly from the code address
//          Rows 0-15, columns 30-36    R0-RF, the one that is P highlighted, X marked
//          Rows 0-9,  columns 38-45    D, DF, P, X, T, IE, Q, EF1-4, INT, the breakpoint
//          Row 16,    columns 30-40    Machine cycles run
//          Row 11,    columns 38-41    IDLE, if waiting
//          Rows 18-25                  Memory from the data address, 38 columns, centred
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "cpu1802_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

#define CODE_LINES      (17)                                                        // Disassembly lines
#define MEMORY_LINES    (8)                                                         // Memory rows
#define MEMORY_WIDTH    (38)                                                        // Memory row : address, 8 bytes, 8 characters

DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];                                           // What is shown,
uint8_t dbgRowShift[GRID_HEIGHT];
static DBGCELL work[GRID_HEIGHT][GRID_WIDTH];                                       // and where the screen is drawn first : only
static uint8_t workShift[GRID_HEIGHT];                                              // the changes are copied, so the board's
                                                                                    // display (core 1) never sees it half drawn.
const uint16_t dbgColours[5] = { 0x004,0x0F0,0x0FF,0xFF0,0xF00 };                   // As the Neo6502's.

/**
 * @brief      Put text in the grid
 */
static void Text(int col,int row,const char *text,int colour,int background) {
    for (;*text != '\0' && col < GRID_WIDTH;text++,col++) {
        int c = (uint8_t)*text;
        if (c < 0x20 || c > 0x7F) c = '?';
        work[row][col].character = c;
        work[row][col].colours = (colour << 4) | background;
    }
}

/**
 * @brief      Put a hex number in the grid
 */
static void Hex(int col,int row,uint32_t value,int digits,int colour,int background) {
    char buffer[12];
    snprintf(buffer,sizeof(buffer),"%0*X",digits,(unsigned)value);
    Text(col,row,buffer,colour,background);
}

/**
 * @brief      A named value in the right hand column.
 */
static void Value(int row,const char *name,uint32_t value,int digits) {
    Text(38,row,name,DBG_ADDRESS,DBG_BACKGROUND);
    Hex(41,row,value,digits,DBG_DATA,DBG_BACKGROUND);
}

/**
 * @brief      Fill the grid with the debugger screen.
 */
void DBGDrawScreen(void) {
    for (int row = 0;row < GRID_HEIGHT;row++) {
        workShift[row] = 0;
        for (int col = 0;col < GRID_WIDTH;col++) {
            work[row][col].character = ' ';
            work[row][col].colours = DBG_BACKGROUND;
        }
    }

    char buffer[48];
    uint16_t pc = CPU_PC;
    uint16_t a = dbg.codeAddress;                                                   // Disassembly
    for (int row = 0;row < CODE_LINES;row++) {
        bool isPC = (a == pc);
        Hex(0,row,a,4,isPC ? DBG_HIGHLIGHT : DBG_ADDRESS,(a == dbg.breakpoint) ? DBG_BREAKPOINT : DBG_BACKGROUND);
        int size = DBGDisassemble(a,buffer);
        buffer[24] = '\0';
        Text(5,row,buffer,isPC ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
        a += size;
    }

    for (int i = 0;i < 16;i++) {                                                    // R0-RF
        char name[4];
        snprintf(name,sizeof(name),"R%X",i);
        Text(30,i,name,(i == cpu1802.p) ? DBG_HIGHLIGHT : DBG_ADDRESS,DBG_BACKGROUND);
        if (i == cpu1802.x) Text(32,i,"*",DBG_HIGHLIGHT,DBG_BACKGROUND);
        Hex(33,i,cpu1802.r[i],4,(i == cpu1802.p) ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
    }
    Value(0,"D",cpu1802.d,2);
    Value(1,"DF",cpu1802.df,1);
    Value(2,"P",cpu1802.p,1);
    Value(3,"X",cpu1802.x,1);
    Value(4,"T",cpu1802.t,2);
    Value(5,"IE",cpu1802.ie,1);
    Value(6,"Q",cpu1802.q,1);
    Text(38,7,"EF",DBG_ADDRESS,DBG_BACKGROUND);                                     // EF1-EF4, 1 if asserted
    for (int i = 0;i < 4;i++) Text(41+i,7,(cpu1802.ef & (1 << i)) ? "1" : "0",DBG_DATA,DBG_BACKGROUND);
    Value(8,"IN",cpu1802.interrupt,1);
    Text(38,9,"BP",DBG_ADDRESS,DBG_BACKGROUND);                                     // The breakpoint, if there is one.
    if (dbg.breakpoint >= 0) Hex(41,9,dbg.breakpoint,4,DBG_DATA,DBG_BACKGROUND);
    else Text(41,9,"----",DBG_DATA,DBG_BACKGROUND);
    if (cpu1802.idle) Text(38,11,"IDLE",DBG_HIGHLIGHT,DBG_BACKGROUND);
    Text(30,16,"CY",DBG_ADDRESS,DBG_BACKGROUND);
    Hex(33,16,(uint32_t)cpu1802.totalCycles,8,DBG_DATA,DBG_BACKGROUND);

    a = dbg.dataAddress;                                                            // Memory, centred.
    for (int row = CODE_LINES+1;row < CODE_LINES+1+MEMORY_LINES;row++) {
        workShift[row] = (GRID_WIDTH - MEMORY_WIDTH) * CELL_WIDTH / 2;
        Hex(0,row,a,4,DBG_ADDRESS,DBG_BACKGROUND);
        for (int col = 0;col < 8;col++) {
            uint8_t c = CPUPeek(a);
            Hex(5+col*3,row,c,2,DBG_DATA,DBG_BACKGROUND);
            char ch[2] = { (char)((c >= 0x20 && c < 0x7F) ? c : '.'),'\0' };
            Text(30+col,row,ch,DBG_DATA,DBG_BACKGROUND);
            a++;
        }
    }

    for (int row = 0;row < GRID_HEIGHT;row++) {                                     // Copy the changes to the screen.
        dbgRowShift[row] = workShift[row];
        for (int col = 0;col < GRID_WIDTH;col++) {
            if (work[row][col].character != dbgGrid[row][col].character ||
                        work[row][col].colours != dbgGrid[row][col].colours) dbgGrid[row][col] = work[row][col];
        }
    }
}
