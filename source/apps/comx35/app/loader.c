// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      loader.c
//      Purpose :   Loading .comx files and binaries, and saving .comx files.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      See documents/comx_format.md. The file starts with a type byte and "COMX" ; words in
//      the header are high byte first.
//
//      1   Binary          start, end (not included), execute address ; the bytes.
//      2   BASIC           PROG_START, PROG_END, ARRAYS_END, ARRAYS_START, HEAP_END (to
//                          $4281, $4283, $4292, $4294, $4299) ; the program, at $4400.
//      3   BASIC (F&M)     As 2, loaded at $6700 (as MAME).
//      5   Data (DSAVE)    The length of the arrays ; the arrays and strings, which go
//                          where the arrays of the program in memory start ($4294).
//      6   BASIC (F&M)     As 2, the header words relative to $4400.
//

#include "comx35.h"

#define BASIC_PROG_START    (0x4281)                                                // BASIC's pointers
#define BASIC_PROG_END      (0x4283)
#define BASIC_ARRAYS_END    (0x4292)
#define BASIC_ARRAYS_START  (0x4294)
#define BASIC_HEAP_END      (0x4299)
#define BASIC_LOAD          (0x4400)                                                // Where the program image goes

static uint8_t fileBuffer[FILE_MAX_SIZE];

static uint16_t Word(const uint8_t *p) {
    return (uint16_t)((p[0] << 8) | p[1]);
}

/**
 * @brief      Copy bytes to memory (as the CPU would write them : not the ROM).
 */
static void Copy(uint16_t address,const uint8_t *data,int count) {
    for (int i = 0;i < count;i++) MEMWriteFunction((uint16_t)(address + i),data[i]);
}

/**
 * @brief      Fail, saying why.
 */
static bool Fail(LOADRESULT *result,const char *why) {
    result->type = 0;
    result->error = why;
    return false;
}

/**
 * @brief      Load a .comx file's contents into memory.
 *
 * @param[in]  data    The file
 * @param[in]  size    Its size
 * @param      result  What happened
 *
 * @return     true if it worked.
 */
bool LOADComxImage(const uint8_t *data,int size,LOADRESULT *result) {
    memset(result,0,sizeof(LOADRESULT));
    if (size < 7 || memcmp(data+1,"COMX",4) != 0) return Fail(result,"not a .comx file");
    int type = data[0];
    switch (type) {
        case COMX_BINARY: {
            if (size < 11) return Fail(result,"too short");
            result->start = Word(data+5);result->end = Word(data+7);result->exec = Word(data+9);
            int count = (int)result->end - result->start;
            if (count < 0) return Fail(result,"bad header");
            if (count > size - 11) count = size - 11;
            Copy(result->start,data+11,count);
            break;
        }
        case COMX_BASIC: case COMX_BASIC_FM: case COMX_BASIC_REL: {
            if (size < 15) return Fail(result,"too short");
            uint16_t base = (type == COMX_BASIC_REL) ? BASIC_LOAD : 0;
            uint16_t load = (type == COMX_BASIC_FM) ? 0x6700 : BASIC_LOAD;
            static const uint16_t pointers[5] = {
                BASIC_PROG_START,BASIC_PROG_END,BASIC_ARRAYS_END,BASIC_ARRAYS_START,BASIC_HEAP_END
            };
            for (int i = 0;i < 5;i++) MEMWriteWord(pointers[i],(uint16_t)(base + Word(data+5+i*2)));
            result->start = load;
            result->end = (uint16_t)(base + Word(data+7));
            int count = (int)result->end - load;
            if (count < 0) count = 0;
            if (count > size - 15) count = size - 15;
            Copy(load,data+15,count);
            break;
        }
        case COMX_DATA: {
            uint16_t arrayLength = Word(data+5);
            uint16_t start = MEMReadWord(BASIC_ARRAYS_START);
            int count = size - 7;
            Copy(start,data+7,count);
            MEMWriteWord(BASIC_HEAP_END,(uint16_t)(start + count));
            MEMWriteWord(BASIC_ARRAYS_END,(uint16_t)(start + arrayLength));
            result->start = start;result->end = (uint16_t)(start + count);
            break;
        }
        default:
            return Fail(result,"file type not supported");
    }
    result->type = type;
    return true;
}

/**
 * @brief      Load a .comx file.
 *
 * @param[in]  name    Its name
 * @param[in]  kind    LOAD_ANY, LOAD_PROGRAM (not data) or LOAD_DATA : the type is checked
 *                     before anything is loaded.
 * @param      result  What happened
 */
bool LOADComxFile(const char *name,int kind,LOADRESULT *result) {
    memset(result,0,sizeof(LOADRESULT));
    int size = FILELoad(name,fileBuffer,sizeof(fileBuffer));
    if (size < 0) return Fail(result,"file not found");
    bool isData = (size > 0 && fileBuffer[0] == COMX_DATA);
    if (kind == LOAD_PROGRAM && isData) return Fail(result,"a data file (use DLOAD)");
    if (kind == LOAD_DATA && !isData) return Fail(result,"not a data file");
    return LOADComxImage(fileBuffer,size,result);
}

/**
 * @brief      Load a binary file, at an address.
 */
bool LOADBinaryFile(const char *name,uint16_t address,LOADRESULT *result) {
    memset(result,0,sizeof(LOADRESULT));
    int size = FILELoad(name,fileBuffer,sizeof(fileBuffer));
    if (size < 0) return Fail(result,"file not found");
    if (address + size > 0x10000) size = 0x10000 - address;
    Copy(address,fileBuffer,size);
    result->type = COMX_BINARY;
    result->start = address;result->end = (uint16_t)(address + size);result->exec = address;
    return true;
}

/**
 * @brief      Save the BASIC program as a .comx file (type 2), as PSAVE would.
 *
 * @return     0, or the BASIC error number.
 */
int SAVEProgram(const char *name) {
    uint16_t end = MEMReadWord(BASIC_PROG_END);
    if (end < BASIC_LOAD) return 57;
    int count = end - BASIC_LOAD;
    fileBuffer[0] = COMX_BASIC;memcpy(fileBuffer+1,"COMX",4);
    static const uint16_t pointers[5] = {
        BASIC_PROG_START,BASIC_PROG_END,BASIC_ARRAYS_END,BASIC_ARRAYS_START,BASIC_HEAP_END
    };
    for (int i = 0;i < 5;i++) {
        uint16_t w = MEMReadWord(pointers[i]);
        fileBuffer[5+i*2] = (uint8_t)(w >> 8);fileBuffer[6+i*2] = (uint8_t)w;
    }
    for (int i = 0;i < count;i++) fileBuffer[15+i] = MEMReadFunction((uint16_t)(BASIC_LOAD + i));
    return FILESave(name,fileBuffer,15 + count) ? 0 : 57;
}

/**
 * @brief      Save the arrays and strings as a .comx file (type 5), as DSAVE would.
 *
 * @return     0, or the BASIC error number.
 */
int SAVEData(const char *name) {
    uint16_t start = MEMReadWord(BASIC_ARRAYS_START);
    uint16_t arraysEnd = MEMReadWord(BASIC_ARRAYS_END);
    uint16_t end = MEMReadWord(BASIC_HEAP_END);
    if (end < start || arraysEnd < start) return 58;
    int count = end - start;
    fileBuffer[0] = COMX_DATA;memcpy(fileBuffer+1,"COMX",4);
    fileBuffer[5] = (uint8_t)((arraysEnd - start) >> 8);fileBuffer[6] = (uint8_t)(arraysEnd - start);
    for (int i = 0;i < count;i++) fileBuffer[7+i] = MEMReadFunction((uint16_t)(start + i));
    return FILESave(name,fileBuffer,7 + count) ? 0 : 58;
}
