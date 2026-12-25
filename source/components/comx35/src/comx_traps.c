// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx_traps.c
//      Purpose :   Places in the ROM where the emulator does the work.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The CPU looks at trapPages[] before each instruction : if the PC's page has a trap in it TRAPCheck() is called,
//      which may do something instead.
//
//      PLOAD, DLOAD, PSAVE and DSAVE use the cassette, which isn't emulated. Followed by a name in quotes (PLOAD "GAME")
//      they load or save the file of that name. They are entered with R3 the PC and RB pointing after the keyword, and
//      return with SEP R5 (Standard Call and Return). A string in a program is $CF, the characters, $CE.
//
//      The first time the ROM waits for a key (ConGetc, $037D) it has started : then what was asked for is loaded, and
//      text typed.
//

#include "comx_local.h"

#define TRAP_CONGETC        (0x037D)                                                // Waiting for a key
#define TRAP_PLOAD          (0x0E00)                                                // Statements
#define TRAP_DLOAD          (0x0E03)
#define TRAP_PSAVE          (0x1672)
#define TRAP_DSAVE          (0x1675)
#define ROM_PLOAD_DONE      (0x0E73)                                                // PLOAD has loaded : CLEAR, and carry on
#define ROM_ERROR_57        (0x0E12)                                                // Gives error 57,
#define ROM_ERROR_58        (0x0E28)                                                // and 58
#define BASIC_PROG_END      (0x4283)
#define BASIC_ARRAYS_START  (0x4294)

bool trapPages[256] = {
    [TRAP_CONGETC >> 8] = true,[TRAP_PLOAD >> 8] = true,[TRAP_PSAVE >> 8] = true
};
static bool started = false;
static bool waiting = false;                                                        // For a key

void TRAPReset(void) { started = waiting = false; }
bool TRAPHasStarted(void) { return started; }
bool TRAPIsWaiting(void) { return waiting; }
void TRAPKeyRead(void) { waiting = false; }

/**
 * @brief      Read a quoted name at RB, which is left after it.
 *
 * @return     true if there was one.
 */
static bool _GetName(char *name,int size) {
    uint16_t rb = cpu1802.r[0xB];
    while (MEMRead(rb) == ' ') rb++;
    if (MEMRead(rb++) != 0xCF) return false;
    int n = 0;
    uint8_t c;
    while (c = MEMRead(rb),c != 0xCE && c != 0x0D) {
        if (n < size - 1) name[n++] = c;
        rb++;
    }
    if (c == 0xCE) rb++;
    name[n] = '\0';
    while (MEMRead(rb) == ' ') rb++;
    cpu1802.r[0xB] = rb;
    return n > 0;
}

static void _Return(void) { cpu1802.p = 5; }                                        // SEP R5

static void _Pload(const char *name) {
    LOADRESULT r;
    if (!LOADFile(name,LOAD_PROGRAM,&r)) {
        LOG("PLOAD \"%s\" : %s",name,r.error);
        CPU_PC = ROM_ERROR_57;
    } else if (r.type == COMX_BINARY) {                                             // Machine code : nothing else changes.
        LOG("PLOAD \"%s\" : machine code, run it with CALL(@%04X)",name,r.exec);
        _Return();
    } else CPU_PC = ROM_PLOAD_DONE;                                                 // As the ROM does : CLEAR, and carry on.
}

/**
 * @brief      DLOAD "name" : the data goes after the program, as the ROM does it.
 */
static void _Dload(const char *name) {
    const uint16_t arrays = MEMReadWord(BASIC_ARRAYS_START);
    MEMWriteWord(BASIC_ARRAYS_START,MEMReadWord(BASIC_PROG_END));
    LOADRESULT r;
    if (LOADFile(name,LOAD_DATA,&r)) { _Return();return; }
    MEMWriteWord(BASIC_ARRAYS_START,arrays);
    LOG("DLOAD \"%s\" : %s",name,r.error);
    CPU_PC = ROM_ERROR_58;
}

static void _Save(const char *name,bool program) {
    const int error = program ? LOADSaveProgram(name) : LOADSaveData(name);
    if (error == 0) { _Return();return; }
    LOG("%s \"%s\" : it can't be saved",program ? "PSAVE" : "DSAVE",name);
    CPU_PC = (error == 57) ? ROM_ERROR_57 : ROM_ERROR_58;
}

/**
 * @brief      Check for a trap, before the instruction at the PC is run.
 *
 * @return     true if it was done instead (the PC or P has changed).
 */
bool TRAPCheck(uint16_t pc) {
    char name[FS_MAXFILENAMESIZE+1];
    switch (pc) {
        case TRAP_CONGETC:
            waiting = (comxRAM[KEY_LATCH - COMX_RAM_START] == 0);
            if (!started) { started = true;LOADStarted(); }
            return false;                                                           // It runs as usual.
        case TRAP_PLOAD: case TRAP_DLOAD: case TRAP_PSAVE: case TRAP_DSAVE:
            if (!_GetName(name,sizeof(name))) return false;                         // No name : the cassette.
            if (pc == TRAP_PLOAD) _Pload(name);
            else if (pc == TRAP_DLOAD) _Dload(name);
            else _Save(name,pc == TRAP_PSAVE);
            return true;
    }
    return false;
}
