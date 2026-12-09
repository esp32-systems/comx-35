# Debugger specification

This specifies the machine code debugger first built for the 6309 in the Pugputer project, written so that a similar debugger can be built for another emulated processor. Here it has been built for the CDP1802 (`source/library/cpu1802/debugger`, documented in `cpu1802.md`) : the 1802 uses `$68` as its break opcode, `R(P)` as the PC, and steps over `SEP` calls ; the 6309 examples below are kept, as they explain the choices. It describes what to build and why, not the 6309 details. Where the 6309 version made a choice, it is given as the example. It is modelled on the Neo6502 emulator's debugger.

## Goals

- Works in both builds of an application : the RP2350 board (DVI display, USB keyboard) and the SDL3 runtime on a PC.
- Costs essentially nothing while the program is running. In particular, nothing is checked between instructions.
- Applications don't need to change, apart from one memory macro.
- It is always built in. The program runs normally until a key or a breakpoint stops it.

## Structure

The debugger has the files below, in a `debugger/` directory beside the CPU core's `src/` and `include/`.

| File | Contents |
| --- | --- |
| `cpu_debugger.h` | The public interface, and the break opcode. |
| `debugger_local.h` | The state structure, the screen grid, colours, and the platform functions. |
| `debugger.c` | Run control : keys, running, stopping, stepping, breakpoints. Processor independent apart from the register names. |
| `screen.c` | Fills a grid of characters with the debugger screen. Processor specific (the registers and flags). |
| `disassembler.c` | Disassembles one instruction, and finds the step over address. Processor specific. |
| `debugger_font.c` | The 5 x 7 font, characters $20-$7F, 5 column bytes each (bit 0 is the top row). Not `const`, so that it is in RAM on the board. |
| `platform_board.c` | Shows the grid through the DVI driver, and mutes the sound. Compiled when `RUNTIME` is not defined. |
| `platform_runtime.c` | Shows the grid in the SDL window, and pauses the audio. Compiled when `RUNTIME` is defined. |

### Build

- **Switch :** only applications with `CPU_DEBUGGER = 1` in their Makefile have the debugger (comx35). The makefiles pass `-DCPU_DEBUGGER=ON` (or `OFF`) to CMake, for the board and the runtime. After changing it, run `make cmake` for the board build.
- **Board :** with it on, the library's CMakeLists.txt globs `debugger/*.c` into the library and defines `CPU_DEBUGGER`. The include directory is always added.
- **Runtime :** the runtime's CMakeLists.txt does the same, and its calls to `DBGStartStopped()` (-debug) and `DBGRender()` are only compiled with `CPU_DEBUGGER`.

### Hooking the CPU core

The CPU core is a header (`cpu_execute.h`), which the application includes after defining its memory macros (`CPU_READ`, `CPU_WRITE` and `CPU_FETCH`).

When `CPU_DEBUGGER` is defined, the core changes as follows :

- The run loop is renamed `CPUExecuteInstructions(cycles)`. It still runs at full speed, and on the board it stays in RAM.
- `CPUExecute(cycles)` is defined as `return DBGExecute(cycles);`, so the application calls it as it always has.
- `CPUPeek(address)` is defined as `CPU_FETCH(address)`. This reads memory with no I/O side effects, and sees whatever pages are mapped in at the time.
- `CPUPointer(address)` is defined as `CPU_POINTER(address)`. This macro is the one thing the application has to add : a pointer to the byte that `CPU_FETCH` reads. The debugger uses it to patch in breakpoints. testcpu's is `&readMap[a >> 12][a & 0xFFF]`.
- If `CPU_POINTER` is not defined, the build fails with `#error`.

## Breakpoints : patching, not checking

A debugger that checks for breakpoints after each instruction has to call the CPU core one instruction at a time. Measured on the 6309, that runs at about 0.4 of full speed, because each call copies all the registers in and out. Instead, this debugger patches breakpoints into memory, as follows.

### The break opcode

- Choose an undefined opcode in the processor's first (unprefixed) opcode page, so that it is a single byte. The 6309 uses $1B.
- The CPU state has two flags : `breakEnabled`, which the debugger sets, and `breakHit`, which the core sets when it stops on a break.
- In the core, the break is handled on the undefined-opcode path, which is already off the normal fast path. That is why it costs nothing while running. If `breakEnabled` is set, the core :
  1. sets the PC back to the break opcode,
  2. sets `breakHit`,
  3. jumps to the end of the run loop, where the registers are written back,
  4. and returns.
- Otherwise the break behaves as on the real chip. On the 6309, that is the illegal instruction trap.

### Patching

- Patching happens when the program is run (F5, or F8 over a call) :
  1. Save the bytes at the breakpoint and at the step over address, using `CPUPointer()`.
  2. Write the break opcode over them.
  3. If both addresses point to the same byte, patch it only once.
- Unpatching happens when the CPU stops, and before a reset. The saved bytes are put back in the reverse order to the patching.
- While stopped, memory is exactly as the program left it, so the disassembly and the memory display are correct.

### Running and stepping

- Run from a breakpoint : if the PC is on the breakpoint (or on the step over address), step that one instruction first, then patch.
- Stepping clears `breakEnabled`, so a break opcode that is part of the program behaves as on the chip.
- A break opcode that is part of the program stops it while running. This is a feature : the opcode can be compiled into a program, as a breakpoint, to stop it in the debugger.

### Limitations (document them)

- A program that reads its own code while running sees the break opcode.
- With paging, the breakpoint goes into whichever page is mapped in when the program is run.
- ROM is writable, because the emulator's ROM is an array in RAM.

## Run control (debugger.c)

### State

```c
typedef struct {
    bool running;          // Running, not stopped
    bool showing;          // The debugger screen is shown
    uint16_t codeAddress;  // Top of the disassembly
    uint16_t dataAddress;  // Start of the memory dump
    int breakpoint;        // -1 for none
    int stepBreakpoint;    // Step over return address, -1 for none
} DEBUGGERSTATE;
```

### `DBGExecute(cycles)`

1. **First call :**
   - set `breakEnabled`,
   - call `DBGPlatformStart()`,
   - and if `DBGStartStopped()` was called (the runtime's `-debug` option), stop.
2. **Check the keys** (see below).
3. **Loop :**
   - If a reset was asked for :
     1. unpatch,
     2. reset the CPU,
     3. set the code address to the PC,
     4. then repatch if running, or redraw if stopped.
   - If running, leave the loop.
   - If a run was asked for, run (see above), then leave the loop.
   - If a step was asked for :
     1. step,
     2. set the code address to the PC,
     3. redraw,
     4. and return the cycles.
   - If the application has closed (`COMAppRunning()` is false), return `cycles`, so that the application's loop can end.
   - Otherwise :
     1. call `COMUpdate()`, which keeps the display, USB and keyboard going,
     2. check the keys,
     3. and redraw every 100ms, so the cycle count stays current.
4. **Run at full speed :** call `CPUExecuteInstructions(cycles)`. If `breakHit` is set when it returns, clear it and stop.

While the program is stopped, `CPUExecute()` waits inside this function. The application's own loop doesn't have to know about the debugger.

### Stopping

Stopping does the following, in this order :

1. Unpatch.
2. Clear `running`, and the step breakpoint.
3. Set the code address to the PC.
4. Turn the sound off.
5. Redraw.
6. Set `showing`.

Redrawing comes before `showing` is set, because otherwise the old screen is shown for a frame.

### Stepping

- Step one instruction with `CPUExecuteInstructions(1)`.
- If an instruction is split across calls, keep calling until it finishes. For the 6309, that is a block transfer (TFM, `tfmResume`).
- Leave the CPU core's handling of pending interrupts as it is. An interrupt taken before the instruction is part of the step.

### Step over

- `DBGStepOverAddress(pc)` returns the address after a subroutine call, or -1 if the instruction at the PC isn't one. On the 6309 the calls are BSR, LBSR and JSR (all modes).
- If it returns an address, set the step breakpoint there and run. Otherwise, step.

### Keys

- Keys are read from the USB keyboard state (`KBDIsUSBKeyDown()`, by USB key code) on both platforms. The runtime turns SDL key events into USB reports.
- The state must include the modifier keys as codes $E0-$E7. `status.c` sets these from the modifier byte of the USB report.
- The keys are checked at most once a millisecond (when `COMClock()` changes). A key acts only when it goes down, so the debugger keeps the previous state.
- F6 is checked between calls of `CPUExecute()` while the program is running. The application should call it in slices of about 1000 cycles.

| Key | When | Does |
| --- | --- | --- |
| F1 | always | Reset |
| F5 | stopped | Run |
| F6 | running | Stop |
| F7 | stopped | Step |
| F8 | stopped | Step over |
| F9 | stopped | Set the breakpoint at the code address, or clear it if it is already there |
| F2 | stopped | Set the code address back to the PC |
| 0-9, A-F | stopped | Shift a hex digit into the code address. With SHIFT or CTRL held, into the data address. |
| TAB | stopped, held | Show the application's display instead of the debugger |

Keys pressed in the debugger also go into the keyboard queue, so the program may read them when it runs.

## The screen (screen.c)

### Drawing

- The screen is a grid of character cells : a character ($20-$7F) and a colour byte (foreground << 4 | background, as indexes into 5 colours).
- Each row has a pixel shift, which is used to centre the memory block.
- `DBGDrawScreen()` draws everything into a separate work grid. It then copies only the cells that differ into the grid that is shown.
- Never clear the grid that is shown. On the board, it is read by the other core while it is being drawn, and clearing it then repainting makes it flicker.

### Layout

The 6309 grid is 46 x 26 cells, each 6 x 8 pixels (276 x 208 pixels).

| Where | What |
| --- | --- |
| Rows 0-16, column 0 | Address : green ; yellow at the PC ; on red at the breakpoint |
| Rows 0-16, column 5 | Disassembly, cut to the longest possible instruction (24 characters on the 6309) |
| Column 30 (value at 33) | Registers, one a line, as the Neo6502's. Last of all, the cycle count (8 hex digits) and BP, the breakpoint (`----` if there is none). |
| Column 42 (value at 44) | Flags, one a line, as 0 or 1 |
| Below the flags | Any CPU wait state (CWAI or SYNC), in yellow |
| One blank row, then 8 rows, centred | Memory : the address, then 8 bytes in hex and as characters ('.' if a byte isn't printable) |

Size the grid to the processor :

- **Width :** the address, the longest disassembly, the register column and the flag column.
- **Height :** the number of register lines, then a blank row and the memory rows.

### Colours

The colours are 12-bit 0xRGB, as the Neo6502's :

| Use | Colour |
| --- | --- |
| Background | 004 |
| Addresses and labels | 0F0 |
| Data | 0FF |
| PC (highlight) | FF0 |
| Breakpoint | F00 |

### Disassembly conventions

- Mnemonics are in lower case. Register names are in upper case.
- The number of hex digits shows the operand size : 2 for 8 bits, 4 for 16 bits. Direct and extended addressing are then told apart without `<` or `>`.
- PC relative operands show the address they reach.
- Undefined opcodes show as `fcb $xx`. The break opcode shows as `break`.
- Test it against an assembler's listing : the length and mnemonic of every opcode in every mode (see `cpu6309/test/disasm.py`, which uses lwasm).

## Platforms

### Runtime (SDL3)

- `DBGRender(surface)` is called each frame by `SYSPollUpdate`. If the debugger is showing, it draws the grid, scaled to the largest whole number that fits and centred, and returns true. The runtime then skips its normal rendering.
- The sound uses `SOUNDStop()` and `SOUNDPlay()`. Playing respects the runtime's mute setting (`soundMuted`).
- The `-debug` command line option calls `DBGStartStopped()`.

### Board (RP2350)

- The DVI driver, on core 1, calls a hook set with `DVISetLineOverride(fn)` before drawing each line. `DBGRenderLine(line, rgb)` fills 320 RGB555 pixels. It returns true if the debugger is showing, and the driver then encodes that line instead of the VDP's.
- The hook, the grid, the font and the colour table must all be in RAM (`KEEPINRAM`, no `const` in flash). The hook must take well under one line time.
- The grid is centred in the 320 x 240 display.
- `SNDMute(true)` outputs silence and stops running the sound chip, so its timers stand still with the CPU.
- On the board, `COMUpdate()` runs USB, which is what lets the keyboard work while the program is stopped.

## Adapting it to another processor

1. Choose a single-byte undefined opcode for the break.
2. In the core, add the `breakEnabled`/`breakHit` handling on its undefined-opcode path. Add the `CPU_DEBUGGER` renaming and the `CPUPeek` and `CPUPointer` functions at the end of the core header.
3. Write the disassembler and `DBGStepOverAddress()` for the processor.
4. Change the register and flag lists in `screen.c`, and size the grid to fit them.
5. Handle any instruction that is split across calls (as the 6309's TFM is) when stepping.
6. Keep `debugger.c`, the platform files and the font as they are, renaming the `cpu6309` references.
7. Define `CPU_POINTER` in each application.

When it works, check these :

- It stops at a breakpoint, and memory has the original byte back.
- F5 from the breakpoint stops there again after one loop.
- Step over a call lands on the next instruction.
- No break opcodes are left in memory.
- The running speed is unchanged on the board.
