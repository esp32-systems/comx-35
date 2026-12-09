// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      memory.c
//      Purpose :   COMX-35 memory : ROM, RAM, page memory.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include "comx35.h"
#include "memory_access.h"

uint8_t memROM[ROM_SIZE];                                                           // In RAM, so breakpoints can go in it.
uint8_t memRAM[RAM_SIZE];
uint8_t pageRAM[PAGERAM_SIZE];
uint8_t charRAM[CHARRAM_SIZE];

/**
 * @brief      Reset the memory : the ROM copied in, RAM cleared if asked (power on).
 *
 * @param[in]  clearRAM  Clear RAM, page and character memory.
 */
void MEMReset(bool clearRAM) {
    memcpy(memROM,comxROM,ROM_SIZE);
    if (clearRAM) {
        memset(memRAM,0,RAM_SIZE);
        memset(pageRAM,0,PAGERAM_SIZE);
        memset(charRAM,0,CHARRAM_SIZE);
    }
}

uint8_t MEMReadFunction(uint16_t address) {
    return MEMRead(address);
}

void MEMWriteFunction(uint16_t address,uint8_t data) {
    MEMWrite(address,data);
}

uint8_t *MEMPointer(uint16_t address) {
    return MEMPointerInline(address);
}

/**
 * @brief      Words, high byte first, as BASIC keeps its pointers.
 */
uint16_t MEMReadWord(uint16_t address) {
    return (uint16_t)((MEMRead(address) << 8) | MEMRead((uint16_t)(address+1)));
}

void MEMWriteWord(uint16_t address,uint16_t data) {
    MEMWrite(address,(uint8_t)(data >> 8));
    MEMWrite((uint16_t)(address+1),(uint8_t)data);
}
