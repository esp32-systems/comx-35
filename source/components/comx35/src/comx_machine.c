// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx_machine.c
//      Purpose :   The COMX-35 : its frame, interrupts, flags and resets.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The CDP1869 and CDP1870 make a frame of 312 lines (PAL, 50Hz) or 262 (NTSC, 60Hz), each 360 dot clocks
//      (5.626MHz PAL, 5.67MHz NTSC). The CPU's clock is half the dot clock, and a machine cycle is 8 of those : so a
//      line is 22.5 machine cycles.
//
//          EF1     PREDISPLAY : asserted from the line before the display to its last line.
//          EF2     From a reset until its start up is done (Q goes high) : asserted if it is NTSC. Then the
//                  keyboard's RPT (a key is held).
//          EF3     The keyboard's DA (a key is waiting to be read).
//          EF4     Cassette input : there is no cassette, so never.
//          INT     At the end of the display, but not in the start up. The CPU taking it clears it.
//
//      INP 3 reads the keyboard. OUT 3-7 go to the CDP1869 and CDP1870 (OUT 3 the data, OUT 4-7 the address bus). OUT 1
//      selects an expansion card : there are none.
//

#include "comx_local.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

uint8_t comxROM[COMX_ROM_SIZE];
uint8_t comxRAM[COMX_RAM_SIZE];
uint8_t comxPage[COMX_PAGE_SIZE];
uint8_t comxChars[COMX_CHARS_SIZE];
bool comxNTSC = false;
uint32_t comxResets = 0;
uint64_t comxTimeCPU,comxTimeVideo,comxTimeOther;
uint64_t comxCycles;

bool comxStarting;                                                                  // The start up : no interrupts or refresh, and EF2 is NTSC
static uint64_t halfCycles;                                                         // The time the lines have got to, in half machine cycles
static int line;                                                                    // Being scanned
static uint32_t frames;

// *******************************************************************************************
//
//                                      Starting, and resetting
//
// *******************************************************************************************

void COMXSetROM(const uint8_t *rom) { memcpy(comxROM,rom,COMX_ROM_SIZE); }

/**
 * @brief      Reset : the ROM starts again. The memory is kept.
 */
void COMXReset(void) {
    comxResets++;
    VISReset();
    COMXSoundReset();
    KBCReset();
    TRAPReset();
    comxStarting = true;halfCycles = 0;
    CPUSetInterrupt(false);
    cpu1802.ef = 0;
    CPUReset();
    MACUpdateFlags();
}

void COMXStart(void) {
    memset(comxRAM,0,sizeof(comxRAM));
    memset(comxPage,0,sizeof(comxPage));
    memset(comxChars,0,sizeof(comxChars));
    frames = 0;
    COMXReset();
}

#ifdef CPU_DEBUGGER
/**
 * @brief      The debugger's lines for the machine : its VIS registers, and the line being scanned.
 */
static void _DebugInfo(int item,const char **name,char *value) {
    static const char *names[] = { "OUT3","OUT5","OUT4","OUT6","OUT7","LINE" };
    static const int ports[] = { 3,5,4,6,7 };
    *name = names[item];
    if (item < 5) sprintf(value," %04X",vis.last[ports[item]]); else sprintf(value," %d",line);
}
#endif

void COMXInitialise(void) {
    #ifdef CPU_DEBUGGER
    static const DBGMACHINE machine = { COMXPeek,CPURun,CPUStep,COMXReset,_DebugInfo };
    DBGSetMachine(&machine);
    #endif
    COMXSoundInitialise();
    COMXStart();
}

bool COMXIsNTSC(void) { return comxNTSC; }

void COMXSetNTSC(bool on) {
    comxNTSC = on;
    COMXStart();
    COMXRedraw();
}

// *******************************************************************************************
//
//                                              Memory
//
// *******************************************************************************************

uint8_t COMXPeek(uint16_t address) { return MEMRead(address); }
void COMXPoke(uint16_t address,uint8_t data) { MEMWrite(address,data); }

uint8_t *COMXGetMemory(int which,int *size) {
    static const int sizes[] = { COMX_RAM_SIZE,COMX_PAGE_SIZE,COMX_CHARS_SIZE };
    uint8_t *memories[] = { comxRAM,comxPage,comxChars };
    if (which < 0 || which > 2) return NULL;
    *size = sizes[which];
    return memories[which];
}

uint16_t COMXGetVISRegister(int port) { return vis.last[port & 7]; }

// *******************************************************************************************
//
//                                          The CPU's I/O
//
// *******************************************************************************************

/**
 * @brief      Q has changed : going high ends the start up.
 */
void MACSetQ(bool q) { if (q) comxStarting = false; }

void MACUpdateFlags(void) {
    CPUSetEF(CPU_EF2,comxStarting ? comxNTSC : KBCRepeat());
    CPUSetEF(CPU_EF3,KBCDataAvailable());
}

uint8_t MACInput(int port) {
    if (port != 3) return 0xFF;
    const uint8_t key = KBCRead();
    MACUpdateFlags();                                                               // DA is cleared.
    return key;
}

void MACOutput(int port,uint8_t data,uint16_t address) {
    if (port >= 3) VISOutput(port,data,address);
}

// *******************************************************************************************
//
//                                              A frame
//
// *******************************************************************************************

/**
 * @brief      Run the CPU to a time. It can take several goes, as the debugger may stop it.
 *
 * @return     false if it was reset on the way, or it is all being closed.
 */
static bool _RunTo(uint64_t until) {
    const uint32_t resets = comxResets;
    const uint64_t from = cpu1802.totalCycles;
    while (cpu1802.totalCycles < until) {
        #ifdef CPU_DEBUGGER
        DBGExecute(until);
        #else
        CPURun(until);
        #endif
        if (comxResets != resets || !COMAppRunning()) return false;
    }
    comxCycles += cpu1802.totalCycles - from;
    return true;
}

/**
 * @brief      Run one frame.
 *
 * @param[in]  draw  Whether to draw it
 */
void COMXRunFrame(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    const uint64_t start = COMClockMicroseconds();
    uint64_t video = 0,cpu = 0;
    const int lines = TOTAL_LINES,first = FIRST_LINE,end = first + DISPLAY_LINES;
    frames++;
    VISStartFrame(draw);
    KBCUpdate();
    MACUpdateFlags();
    for (line = 0;line < lines;line++) {
        CPUSetEF(CPU_EF1,line >= first - 1 && line < end);                          // PREDISPLAY
        if (line == end && !comxStarting) CPUSetInterrupt(true);                        // Its end : the interrupt
        const uint64_t a = COMClockMicroseconds();
        VISDrawLine(line);
        const uint64_t b = COMClockMicroseconds();
        halfCycles += DOTS_PER_LINE / 8;
        if (!_RunTo(halfCycles / 2)) break;
        cpu += COMClockMicroseconds() - b;video += b - a;
        COMXSoundRun(DOTS_PER_LINE);
    }
    comxTimeCPU += cpu;comxTimeVideo += video;
    comxTimeOther += COMClockMicroseconds() - start - cpu - video;
}

uint32_t COMXGetFrameCount(void) { return frames; }
int COMXFrameMicroseconds(void) { return (int64_t)TOTAL_LINES * DOTS_PER_LINE * 1000000 / DOT_CLOCK; }
