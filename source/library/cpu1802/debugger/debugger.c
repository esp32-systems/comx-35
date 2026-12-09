// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      debugger.c
//      Purpose :   CDP1802 debugger : keys, running, stopping, stepping and breakpoints.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Modelled on the Neo6502 emulator's debugger (documents/library/debugspec.md), on
//      the board and in the runtime. Running, the CPU runs at full speed : the breakpoint
//      and the step over address have opcode $68 written over them (the bytes are put back
//      when it stops), which stops the CPU (cpu1802.breakHit). F6 is checked between calls
//      of CPUExecute(). While stopped, CPUExecute() waits here (keeping the display, USB
//      and keys going) until it is told to step or run.
//
// *******************************************************************************************
// *******************************************************************************************

#include "common_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#include "cpu1802_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

DEBUGGERSTATE dbg = {
    .running = true,
    .breakpoint = -1,                                                               // None : one would be patched into memory.
    .stepBreakpoint = -1
};

static bool startStopped = false,started = false;
static void (*resetHandler)(void) = CPUReset;                                       // What F1 does.

/**
 * @brief      Set what F1 does : resetting the whole machine, not just the CPU.
 *
 * @param[in]  handler  The function, NULL for CPUReset().
 */
void DBGSetResetHandler(void (*handler)(void)) {
    resetHandler = (handler != NULL) ? handler : CPUReset;
}
static bool stepRequest = false,resetRequest = false;
static uint32_t lastKeyCheck,lastDraw;

/**
 * @brief      Start stopped, in the debugger, rather than running.
 */
void DBGStartStopped(void) {
    startStopped = true;
}

// *******************************************************************************************
//
//                                  Breakpoints in memory
//
// *******************************************************************************************

static struct { uint8_t *where;uint8_t original; } patches[2];
static int patchCount = 0;

/**
 * @brief      Write $68 over an address, keeping what was there.
 */
static void Patch(int address) {
    if (address < 0) return;
    uint8_t *p = CPUPointer(address);
    for (int i = 0;i < patchCount;i++) if (patches[i].where == p) return;           // Already (both at the same place).
    patches[patchCount].where = p;
    patches[patchCount].original = *p;
    patchCount++;
    *p = DBG_BREAK_OPCODE;
}

/**
 * @brief      Put back what the patches replaced, last first.
 */
static void Unpatch(void) {
    while (patchCount > 0) {
        patchCount--;
        *patches[patchCount].where = patches[patchCount].original;
    }
}

// *******************************************************************************************
//
//                                  Running and stopping
//
// *******************************************************************************************

/**
 * @brief      Draw the screen, now.
 */
static void Redraw(void) {
    DBGDrawScreen();
    lastDraw = COMClock();
}

/**
 * @brief      Stop : the breakpoints out of memory, sound off, the screen showing the PC.
 */
static void Stop(void) {
    Unpatch();
    dbg.running = false;
    dbg.stepBreakpoint = -1;
    dbg.codeAddress = CPU_PC;
    DBGPlatformSound(false);
    Redraw();                                                                       // Drawn before it is shown.
    dbg.showing = true;
}

/**
 * @brief      Run one instruction (and an interrupt taken before it), with nothing patched,
 *             so a $68 in the program runs as it would on the chip.
 *
 * @return     Cycles
 */
static int StepOne(void) {
    cpu1802.breakEnabled = false;
    int cycles = CPUExecuteInstructions(1);
    if (cycles == 1) cycles += CPUExecuteInstructions(1);                           // Took an interrupt : and its first.
    cpu1802.breakEnabled = true;
    return cycles;
}

/**
 * @brief      Start running (F5, or stepping over a call). If the PC is on a breakpoint, or
 *             on a $68 in the program itself, that instruction is run first (a $68 as a
 *             NOP), then the breakpoints are patched in.
 *
 * @return     Cycles run getting off the breakpoint.
 */
static int Run(void) {
    int cycles = 0;
    uint16_t pc = CPU_PC;
    if (pc == dbg.breakpoint || pc == dbg.stepBreakpoint ||                         // On a breakpoint, or a $68 put in the
                CPUPeek(pc) == DBG_BREAK_OPCODE) {                                  // program (run as a NOP) : run it first.
        bool line = cpu1802.interrupt;                                              // An interrupt waiting is taken after it,
        cpu1802.interrupt = false;                                                  // not instead of it (so it does not
        cycles = StepOne();                                                         // return to the breakpoint, and stop
        if (line) cpu1802.interrupt = true;                                         // again).
    }
    Patch(dbg.breakpoint);
    Patch(dbg.stepBreakpoint);
    dbg.running = true;
    dbg.showing = false;
    DBGPlatformSound(true);
    return cycles;
}

// *******************************************************************************************
//
//                                          Keys
//
// *******************************************************************************************

static const uint8_t hexKeys[16] = {
    KEY_0,KEY_1,KEY_2,KEY_3,KEY_4,KEY_5,KEY_6,KEY_7,KEY_8,KEY_9,KEY_A,KEY_B,KEY_C,KEY_D,KEY_E,KEY_F
};
static bool wasDown[256];
static bool runRequest = false;

/**
 * @brief      Check the keys (at most once a millisecond), acting on those that have gone
 *             down : the keyboard state, as USB key codes, on the board and in the runtime.
 */
static void Keys(void) {
    uint32_t now = COMClock();
    if (now == lastKeyCheck) return;
    lastKeyCheck = now;
    bool keys[256];                                                                 // The keys down, by USB code.
    for (int i = 0;i < 256;i++) keys[i] = KBDIsUSBKeyDown(i);
    #define PRESSED(k)  (keys[k] && !wasDown[k])
    bool changed = false;
    if (PRESSED(KEY_F1)) resetRequest = true;                                       // F1 : reset
    if (!dbg.running) {
        for (int i = 0;i < 16;i++) {                                                // Hex digits into the code address,
            if (PRESSED(hexKeys[i])) {                                              // with SHIFT or CTRL the data address.
                bool data = KBDIsKeyDown(KBD_MODIFIER);
                uint16_t *a = data ? &dbg.dataAddress : &dbg.codeAddress;
                *a = (uint16_t)((*a << 4) | i);
                changed = true;
            }
        }
        if (PRESSED(KEY_F2)) { dbg.codeAddress = CPU_PC;changed = true; }       // F2 : back to the PC
        if (PRESSED(KEY_F5)) runRequest = true;                                     // F5 : run
        if (PRESSED(KEY_F7)) stepRequest = true;                                    // F7 : step
        if (PRESSED(KEY_F8)) {                                                      // F8 : step over a call
            dbg.stepBreakpoint = DBGStepOverAddress(CPU_PC);
            if (dbg.stepBreakpoint < 0) stepRequest = true; else runRequest = true;
        }
        if (PRESSED(KEY_F9)) {                                                      // F9 : the breakpoint here, or
            dbg.breakpoint = (dbg.breakpoint == dbg.codeAddress) ? -1 : dbg.codeAddress;   // none if it was here.
            changed = true;
        }
        bool showing = !keys[KEY_TAB];                                              // TAB held : the display.
        if (showing != dbg.showing) { dbg.showing = showing;changed = true; }
    } else {
        if (PRESSED(KEY_F6)) Stop();                                                // F6 : stop
    }
    for (int i = 0;i < 256;i++) wasDown[i] = keys[i];
    if (changed) Redraw();
}

// *******************************************************************************************
//
//                                      CPUExecute()
//
// *******************************************************************************************

/**
 * @brief      CPUExecute(), under the debugger.
 *
 * @param[in]  cycles  Cycles to run
 *
 * @return     Cycles run. When stopped it waits here, so it can return having run nothing
 *             only if the application has been closed, or when it stops.
 */
int DBGExecute(int cycles) {
    if (!started) {                                                                 // First time : set up, stopping if -debug.
        started = true;
        cpu1802.breakEnabled = true;
        DBGPlatformStart();
        if (startStopped) Stop();
    }
    Keys();
    int done = 0;
    while (true) {
        if (resetRequest) {                                                         // F1
            resetRequest = false;
            bool wasRunning = dbg.running;
            Unpatch();
            (*resetHandler)();
            dbg.codeAddress = CPU_PC;
            if (wasRunning) { Patch(dbg.breakpoint); } else Redraw();
        }
        if (dbg.running) break;
        if (runRequest) {                                                           // F5, F8 on a call
            runRequest = false;
            done += Run();
            break;
        }
        if (stepRequest) {                                                          // F7, F8 not on a call
            stepRequest = false;
            done += StepOne();
            dbg.codeAddress = CPU_PC;
            Redraw();
            return done;
        }
        if (!COMAppRunning()) return cycles;                                        // Closed : let the application end.
        COMUpdate();                                                                // Display, USB, keys.
        Keys();
        if (COMClock() - lastDraw >= 100) Redraw();                                 // Keep the cycle count etc. current.
    }
    done += CPUExecuteInstructions(cycles);                                         // Full speed.
    if (cpu1802.breakHit) {                                                         // Stopped on a $68.
        cpu1802.breakHit = false;
        Stop();
    }
    return done;
}
