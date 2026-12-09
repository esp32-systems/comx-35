// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      traps.c
//      Purpose :   ROM traps : loading and saving files by name from BASIC, and doing what
//                  the command line asks once the machine has started.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The CPU checks trapPages[] before each instruction : if the PC's page has a trap in
//      it, TRAPCheck() is called, which may act instead of the instruction.
//
//      PLOAD, DLOAD, PSAVE and DSAVE normally use the cassette (which is not emulated).
//      Followed by a name in quotes (PLOAD "GAME") they load or save the file of that name
//      (with or without .comx, any case) instead. The statement handlers are entered with
//      R3 the PC, RB pointing after the keyword, and return with SEP R5 (Standard Call and
//      Return). A string in a program is $CF, the characters, $CE.
//
//      The first time the ROM waits for a key (ConGetc, $037D) it has started : then the
//      files on the command line are loaded, and RUN, CALL(@xxxx) or text typed in.
//

#include "comx35.h"

#define TRAP_CONGETC        (0x037D)                                                // Waiting for a key
#define TRAP_PLOAD          (0x0E00)                                                // Statement handlers
#define TRAP_DLOAD          (0x0E03)
#define TRAP_PSAVE          (0x1672)
#define TRAP_DSAVE          (0x1675)
#define ROM_PLOAD_DONE      (0x0E73)                                                // PLOAD loaded : CLEAR, carry on.
#define ROM_ERROR_57        (0x0E12)                                                // call Error with code 57
#define ROM_ERROR_58        (0x0E28)                                                // and 58.
#define BASIC_PROG_END      (0x4283)
#define BASIC_ARRAYS_END    (0x4292)
#define BASIC_ARRAYS_START  (0x4294)

bool trapPages[256];
static bool started = false;                                                        // The command line has been done.

/**
 * @brief      Set up the trap pages.
 */
void TRAPInitialise(void) {
    memset(trapPages,0,sizeof(trapPages));
    trapPages[TRAP_CONGETC >> 8] = true;
    trapPages[TRAP_PLOAD >> 8] = true;                                              // (DLOAD is on the same page)
    trapPages[TRAP_PSAVE >> 8] = true;                                              // (and DSAVE)
}

/**
 * @return     true once BASIC has been reached (and the command line done).
 */
bool TRAPHasStarted(void) {
    return started;
}

/**
 * @brief      Reset : nothing to do (the command line is only done once).
 */
void TRAPReset(void) {
}

/**
 * @brief      Read a quoted name at RB : spaces, $CF, the name, $CE. RB is left after it.
 *
 * @param      name  The name
 * @param[in]  size  Room for it
 *
 * @return     true if there was one.
 */
static bool TRAPGetName(char *name,int size) {
    uint16_t rb = cpu1802.r[0xB];
    while (MEMReadFunction(rb) == ' ') rb++;
    if (MEMReadFunction(rb) != 0xCF) return false;
    rb++;
    int n = 0;
    uint8_t c;
    while (c = MEMReadFunction(rb),c != 0xCE && c != 0x0D) {
        if (n < size-1) name[n++] = (char)c;
        rb++;
    }
    if (c == 0xCE) rb++;
    name[n] = '\0';
    while (MEMReadFunction(rb) == ' ') rb++;
    cpu1802.r[0xB] = rb;
    return n > 0;
}

/**
 * @brief      Return from the statement handler (SEP R5).
 */
static void TRAPReturn(void) {
    cpu1802.p = 5;
}

/**
 * @brief      Give a BASIC error, by going to the ROM's code that gives it.
 */
static void TRAPError(uint16_t errorCode) {
    CPU_PC = errorCode;
}

/**
 * @brief      PLOAD "name"
 */
static void TRAPPload(const char *name) {
    LOADRESULT r;
    if (!LOADComxFile(name,LOAD_PROGRAM,&r)) {
        LOG("PLOAD \"%s\" : %s",name,r.error);
        TRAPError(ROM_ERROR_57);
        return;
    }
    LOG("PLOAD \"%s\" : type %d, $%04X-$%04X",name,r.type,r.start,r.end);
    if (r.type == COMX_BINARY) {                                                    // Machine code : nothing else changes.
        LOG("Machine code : run it with CALL(@%04X)",r.exec);
        TRAPReturn();
    } else {
        CPU_PC = ROM_PLOAD_DONE;                                                    // As the ROM, CLEAR and carry on.
    }
}

/**
 * @brief      DLOAD "name" : the data goes after the program, as the ROM does it.
 */
static void TRAPDload(const char *name) {
    uint16_t arrays = MEMReadWord(BASIC_ARRAYS_START);
    MEMWriteWord(BASIC_ARRAYS_START,MEMReadWord(BASIC_PROG_END));
    LOADRESULT r;
    if (!LOADComxFile(name,LOAD_DATA,&r)) {
        MEMWriteWord(BASIC_ARRAYS_START,arrays);
        LOG("DLOAD \"%s\" : %s",name,r.error);
        TRAPError(ROM_ERROR_58);
        return;
    }
    LOG("DLOAD \"%s\" : $%04X-$%04X",name,r.start,r.end);
    TRAPReturn();
}

/**
 * @brief      Do what the command line asked, now the machine has started.
 */
static void TRAPStarted(void) {
    started = true;
    char command[32];
    LOADRESULT r;
    if (options.binFile != NULL) {
        if (LOADBinaryFile(options.binFile,(uint16_t)options.binAddress,&r)) {
            LOG("Loaded %s at $%04X-$%04X",options.binFile,r.start,r.end);
        } else {
            LOG("Cannot load %s : %s",options.binFile,r.error);
        }
    }
    if (options.comxFile != NULL) {
        if (LOADComxFile(options.comxFile,LOAD_ANY,&r)) {
            LOG("Loaded %s : type %d, $%04X-$%04X",options.comxFile,r.type,r.start,r.end);
            if (r.type == COMX_BINARY) LOG("Machine code : run it with CALL(@%04X)",r.exec);
            if (options.run) {
                if (r.type == COMX_BINARY) {
                    snprintf(command,sizeof(command),"CALL(@%04X)\r",r.exec);
                    KBDCType(command);
                } else if (r.type != COMX_DATA) {
                    KBDCType("RUN\r");
                }
            }
        } else {
            LOG("Cannot load %s : %s",options.comxFile,r.error);
        }
    }
    if (options.execAddress >= 0) {
        snprintf(command,sizeof(command),"CALL(@%04X)\r",options.execAddress);
        KBDCType(command);
    }
    if (options.type != NULL) KBDCType(options.type);
}

/**
 * @brief      Check for a trap, at the PC, before the instruction there is run.
 *
 * @param[in]  pc    The PC
 *
 * @return     true if it acted instead (the PC or P has changed).
 */
bool TRAPCheck(uint16_t pc) {
    char name[FS_MAXFILENAMESIZE];
    switch (pc) {
        case TRAP_CONGETC:
            if (!started) TRAPStarted();
            return false;                                                           // ConGetc runs as usual.
        case TRAP_PLOAD:
            if (!TRAPGetName(name,sizeof(name))) return false;                      // No name : the cassette.
            TRAPPload(name);
            return true;
        case TRAP_DLOAD:
            if (!TRAPGetName(name,sizeof(name))) return false;
            TRAPDload(name);
            return true;
        case TRAP_PSAVE:
        case TRAP_DSAVE: {
            if (!TRAPGetName(name,sizeof(name))) return false;
            int error = (pc == TRAP_PSAVE) ? SAVEProgram(name) : SAVEData(name);
            LOG("%s \"%s\" : %s",(pc == TRAP_PSAVE) ? "PSAVE" : "DSAVE",name,error ? "failed" : "saved");
            if (error != 0) TRAPError(error == 57 ? ROM_ERROR_57 : ROM_ERROR_58); else TRAPReturn();
            return true;
        }
    }
    return false;
}
