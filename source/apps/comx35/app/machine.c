// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      machine.c
//      Purpose :   The COMX-35 : timing, the interrupt, the EF flags, the I/O ports, reset.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The CDP1869/70 make a frame of 312 lines (PAL, 50Hz) or 262 (NTSC, 60Hz), each 360
//      dot clocks (5.626MHz PAL, 5.67MHz NTSC). The CPU clock is half the dot clock, and a
//      machine cycle is 8 CPU clocks : so 22.5 machine cycles a line.
//
//      EF1     PREDISPLAY : asserted from the line before the display to its last line.
//      EF2     After reset, until the start up has finished (IDEN, below) : asserted if
//              NTSC. After : the keyboard's RPT (a key is held).
//      EF3     The keyboard's DA (a key is waiting to be read).
//      EF4     Cassette input : not emulated, never asserted.
//      Q       Cassette output. Q going high clears IDEN.
//      INT     Set at the end of the display (PREDISPLAY going inactive), unless IDEN is
//              set ; cleared when the CPU takes the interrupt.
//
//      INP 3 reads the keyboard. OUT 3-7 go to the CDP1869/70 (OUT 3 the data, OUT 4-7 the
//      address bus). OUT 1 selects an expansion card : none are emulated.
//
//      The speed (-speed) changes the machine cycles run each line ; the lines and frames
//      stay in step with real time, so the interrupt rate (and the keyboard) do not change.
//      The memory refresh DMA (which takes a little time from the CPU) is not emulated.
//

#include "comx35.h"

#define CYCLES_PER_LINE     (45 << 15)                                              // 22.5 machine cycles, 16.16

static bool iden;                                                                   // Start up : no interrupts, EF2 PAL/NTSC
static uint32_t cyclesPerLine = CYCLES_PER_LINE;                                    // At the set speed, 16.16
static int32_t cycleBalance;                                                        // Cycles owed, 16.16

/**
 * @brief      Set up (once).
 */
void MACInitialise(void) {
    TRAPInitialise();
    MACSetSpeed(options.speed);
    MEMReset(true);
    MACReset();
    if (options.comxFile != NULL || options.binFile != NULL ||                     // Something to do (or a fast boot) :
                options.execAddress >= 0 || options.type != NULL ||                 // press a key to leave the title screen.
                options.fastBoot) {
        KBDCType("\r");
    }
}

/**
 * @brief      Reset (power on, or the debugger's F1) : the ROM starts again. RAM is kept.
 */
void MACReset(void) {
    MEMReset(false);
    VISReset(!options.ntsc);
    KBDCReset();
    TRAPReset();
    iden = true;
    cycleBalance = 0;
    CPUSetInterrupt(false);
    cpu1802.ef = 0;
    CPUReset();
}

/**
 * @brief      The CPU speed.
 *
 * @param[in]  percent  100 is the real machine's.
 */
void MACSetSpeed(int percent) {
    if (percent < 1) percent = 1;
    cyclesPerLine = (uint32_t)((uint64_t)CYCLES_PER_LINE * percent / 100);
}

/**
 * @return     The time a frame takes on the real machine, in microseconds.
 */
uint32_t MACFrameMicroseconds(void) {
    uint64_t dot = options.ntsc ? 5670000 : 5626000;
    return (uint32_t)((uint64_t)VISTotalLines() * 360 * 1000000 / dot);
}

/**
 * @return     true while -fastboot is running flat out : until BASIC is reached, and what the
 *             command line has it type (RUN, CALL) has been typed.
 */
bool MACIsFastBooting(void) {
    return options.fastBoot && (!TRAPHasStarted() || KBDCTyping());
}

/**
 * @brief      Q has changed : going high ends the start up (IDEN).
 */
void MACSetQ(bool q) {
    if (q && iden) iden = false;
}

/**
 * @brief      Update EF2 and EF3 (keyboard, or PAL/NTSC).
 */
static void MACUpdateFlags(void) {
    CPUSetEF(CPU_EF2,iden ? options.ntsc : KBDCRepeat());
    CPUSetEF(CPU_EF3,KBDCDataAvailable());
}

/**
 * @brief      INP n
 */
uint8_t MACInput(int port) {
    if (port == 3) {
        uint8_t key = KBDCRead();
        MACUpdateFlags();                                                           // DA is cleared.
        return key;
    }
    return 0xFF;
}

/**
 * @brief      OUT n : the data byte M(R(X)), and the address bus R(X).
 */
void MACOutput(int port,uint8_t data,uint16_t address) {
    if (port >= 3) VISOutput(port,data,address);
}

/**
 * @brief      Run one frame.
 */
void MACRunFrame(void) {
    int lines = VISTotalLines();
    int first = VISFirstDisplayLine(),displayEnd = first + VISDisplayLines();
    VISStartFrame();
    KBDCUpdate();
    MACUpdateFlags();
    for (int line = 0;line < lines;line++) {
        CPUSetEF(CPU_EF1,line >= first - 1 && line < displayEnd);                   // PREDISPLAY
        if (line == displayEnd && !iden) CPUSetInterrupt(true);                     // Its end : the interrupt.
        cycleBalance += cyclesPerLine;
        int cycles = cycleBalance >> 16;
        if (cycles > 0) cycleBalance -= CPUExecute(cycles) << 16;
    }
}
