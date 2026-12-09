# COMX-35 Emulator

An emulator of the COMX-35 home computer (1983 : RCA CDP1802 CPU, CDP1869/CDP1870 video and sound, CDP1871 keyboard encoder). It runs in two ways, from the same source :

- **The runtime** : a program for a PC (Linux, macOS, Windows/MSYS2) using SDL 3.
- **The board** : the Olimex RP2350PC, with a DVI/HDMI display, PWM sound, and USB keyboard, gamepad and memory stick.

It is built on the RP2350PC framework from the Pugputer project (see `getstarted.md` and `modules.md`), with the CDP1802 debugger built in.

## Building and running

The emulator is the application in `source/apps/comx35`.

In the runtime :

```
cd source/apps/comx35
make run
make run ARGS="-load \"Appel Plukker\" -run"
```

`make run` builds the runtime in `build/emulator`, copies it to `build/comx35` in the project root, and runs it from `source/runtime`. `ARGS` passes options to it. The copy can be run from anywhere : `build/comx35 -fastboot -load "Appel Plukker" -run`.

On the board :

```
cd source/apps/comx35
make cmake          # the first time, or after changing the compiler or CPU_DEBUGGER
make compile        # build/comx35.uf2 and build/comx35.elf
make upload         # by the debug probe (openocd), or copy the UF2 in boot mode
```

The Pico SDK and PicoDVI are downloaded the first time it is built (into the top level `build` directory).

## Starting up

The COMX starts with its title screen : the COMX logo, with music and changing colours. **Press any key** to go on to BASIC (`COMX BASIC V1.01`, `READY`). When something is given on the command line, the emulator presses RETURN for you.

## Command line (runtime)

```
runtime [options] [file.comx]
```

| Option | Does |
| --- | --- |
| `file.comx` | As `-load file.comx`. |
| `-load <file>` | Load a `.comx` file once the COMX has started. |
| `-run` | And run it : `RUN` for BASIC, `CALL(@exec)` for machine code (type 1). |
| `-bin <file>,<addr>` | Load a binary file (just the bytes) at a hex address, once the COMX has started (`@` can be used instead of `,`). |
| `-exec <addr>` | Then run machine code at a hex address, by typing `CALL(@addr)`. |
| `-type <text>` | Type text in once started : `\n` or `\|` is RETURN. Characters are typed as given, so BASIC needs capitals (`PRINT`, not `print`). |
| `-speed <n>` | The speed of the CPU : a percentage (`-speed 200`) or a multiple (`-speed 2x`, `-speed 0.5x`). The default is 100. |
| `-ntsc`, `-pal` | Video standard : PAL (the default, 50Hz, 9 line characters) or NTSC (60Hz, 8 line characters). |
| `-mute` | No sound. |
| `-fastboot` | Run flat out (not in real time) while starting up : the title screen is skipped (a key is pressed), and once BASIC is reached and anything the command line types (`RUN`, `CALL`, `-type`) has been typed, it goes back to the set speed. The emulated timing is unchanged (the interrupt is still once an emulated frame), so it is only quicker. |
| `-debug` | Start stopped, in the debugger. |
| `-help` | List these. |

Hex addresses can be written `4400`, `$4400` or `0x4400`.

"Once the COMX has started" means the first time the ROM waits for a key, at the BASIC prompt (see `traps.c`). So, to load and run a game :

```
make run ARGS="-load \"Appel Plukker\" -run"
make run ARGS="-load \"F&M Monitor English\" -run"
make run ARGS="-bin ../../software/mycode.bin,5000 -exec 5000"
make run ARGS="-speed 4x -type \"10 PRINT 1\n20 GOTO 10\nRUN\n\""
```

### Finding files

A file name from the command line is tried as a path on the PC first (relative to the current directory, unless it is absolute). If that is not a file, it is looked for in the storage directory, as BASIC's `PLOAD` does (below).

The board has no command line : programs are loaded with `PLOAD`.

### The speed

`-speed` changes how many CPU cycles are run in each scan line. The scan lines, frames and so the frame interrupt stay in step with real time (50 a second PAL, 60 NTSC). So the keyboard, the screen updates, `TIME` and the sound timing are unchanged : only the CPU runs faster or slower. If the PC (or the board) cannot keep up with a high speed, the emulation as a whole slows down.

## Loading and saving from BASIC

The COMX's `PLOAD`, `DLOAD`, `PSAVE` and `DSAVE` use the cassette, which is not emulated. Followed by a name in quotes, they use a file instead :

| Command | Does |
| --- | --- |
| `PLOAD "NAME"` | Load a program (`.comx` type 1, 2, 3 or 6). A BASIC program replaces the one in memory, as PLOAD does ; machine code (type 1) is just loaded, and the log says where to `CALL` it. |
| `DLOAD "NAME"` | Load data (arrays and strings, type 5) for the program in memory. |
| `PSAVE "NAME"` | Save the BASIC program (type 2). |
| `DSAVE "NAME"` | Save the arrays and strings (type 5). |

Names are matched ignoring case, with or without `.comx` : `PLOAD "APPEL PLUKKER"` loads `Appel Plukker.comx`. A new file has `.comx` added if its name has no extension. If the file cannot be found or is the wrong type, the COMX gives the error it gives for a bad tape : `ERR CODE 57` (PLOAD, PSAVE) or `ERR CODE 58` (DLOAD, DSAVE).

The files are :

- **Runtime** : the `software` directory, found when it is first needed : `storage` or `software` in the current directory, else `storage`, `software` or `runtime/storage` next to the program or in a directory above it. (`source/runtime/storage` is a link to `software`.) The log says which (`Storage : ...`). So `PSAVE` writes into `software`.
- **Board** : in the top directory of the USB memory stick.

Without a name, these commands go to the ROM's cassette routines and wait for a tape that will never come. Press ESC (END) to stop.

See `comx_format.md` for the file format.

## Keyboard

The PC's keys give the character on them (US layout), and the emulator presses the COMX key that gives that character. As on the COMX, letters give capitals without SHIFT and small letters with it.

| PC key | COMX |
| --- | --- |
| Letters, digits, punctuation | The same character |
| RETURN, keypad ENTER | CR |
| END, CTRL+ESC | ESC (BREAK : stops a program). ESC alone also, on the board. |
| Cursor keys | The cursor keys (and the joystick) |
| BACKSPACE, DELETE | DEL |
| CTRL + letter | The control codes |
| ESC (runtime) | Closes the emulator |

The COMX's keyboard encoder only sees one key at a time : while one is held, others are ignored. Keys repeat when held, as on the COMX (the ROM does the repeating).

## Joystick

The COMX-35 has a joystick built into its keyboard. Its four directions work the cursor keys, and the fire button works the SPACE bar (see below). A USB gamepad (the Olimex SNES style pad on the board ; any gamepad SDL knows in the runtime) is the joystick : its D-pad or left stick for the directions, any of its four buttons for fire. The PC's cursor keys and space bar do the same thing.

## Debugger

F6 stops the CPU and shows the debugger (`-debug` starts it stopped). It is the framework's debugger (`library/debugspec.md`), with the CDP1802 (`library/cpu1802.md`) :

| Key | Does |
| --- | --- |
| F1 | Reset the COMX (RAM is kept). Works when running, too. |
| F5 | Run (from a breakpoint, or a `$68` you have put in the program, that instruction is run first : a `$68` runs as a NOP) |
| F6 | Stop |
| F7 | Step one instruction |
| F8 | Step over a call (a `SEP` to another register, or a `CALL`) |
| F9 | Set or clear the breakpoint at the top of the disassembly |
| F2 | Disassembly back to the PC |
| 0-9, A-F | Shift the code address in a hex digit (with SHIFT or CTRL, the memory address) |
| TAB (held) | Show the COMX's display |

The screen shows the disassembly, R0-RF (the one that is the PC, R(P), highlighted, the one that is R(X) marked `*`), D, DF, P, X, T, IE, Q, EF1-EF4, the INT line, the breakpoint, the cycle count, and memory.

The ROM uses the Standard Call and Return Technique : `SEP R4` followed by an address is a call, shown as `CALL $nnnn` ; `SEP R5` is shown as `RETN` ; the ROM's `SEP RD` is followed by one byte (an address in page $42 to load or store), shown as `SEP RD,$nn`. Code that uses R4 for something else is shown wrongly.

## The emulation

See `display.md` for the display, and the source for the details (each module in `source/apps/comx35/app` is one part of the machine, see `comx35.h`).

- **CPU** : all the CDP1802's instructions, with their timing in machine cycles (2, 3 for long branches and skips), the interrupt, IDL, the EF flags and Q.
- **Memory** : 16K ROM, 32K RAM, 2K character memory, 1K page memory. `$C000-$F3FF` (the expansion area) reads `$FF`.
- **Video** : the CDP1869/1870, at character level, drawn a line at a time from the page and character memory : 40 or 20 columns, 8, 9 or 16 line characters, single or double height lines, the colour modes (COL, CFC, PCB, CCB0/1), the background, display off, the home address (scrolling). The colours are worked out as MAME does.
- **Sound** : the CDP1869's tone (square wave) and white noise generators, with their amplitudes.
- **Keyboard** : the CDP1871 : DA and RPT, the key codes, one key at a time.
- **Timing** : 312 lines (PAL) or 262 (NTSC) of 22.5 machine cycles a frame ; PREDISPLAY on EF1, the interrupt at its end ; EF2 is PAL/NTSC at start up, then the keyboard's repeat.

## Known issues and limits

- **Cassette** : not emulated. `PLOAD` etc. with a name use files instead ; without one they wait for ever (ESC stops them).
- **The joystick's wiring** : the COMX-35 manual and data sheets do not describe how the built in joystick is connected. The emulator takes it to be in parallel with the cursor keys, with fire as SPACE (Emma 02 also maps the joystick to the cursor keys). Programs that read it some other way will not see it.
- **Expansion box, disk, printer, 80 column card, F&M joycard** : not emulated. `OUT 1` (selecting a card) does nothing, and the expansion memory reads `$FF`. So `.comx` type 6 (F&M BASIC) files load, but need the F&M BASIC extension to run.
- **Memory refresh DMA** : the COMX steals a little CPU time for refreshing its memory ; this is not emulated, so the CPU is a few percent faster than a real one.
- **Display timing** : the display is drawn from memory as it is at the time each line is shown (on the board, by the other core), not to the exact cycle. Programs that change the display registers in the middle of the screen are not shown as on a real COMX. The CPU may access the character memory at any time ; on a real COMX it should wait for the display to be off (EF1).
- **Page memory reads** : the CPU can read the page memory here ; on a real COMX the data sheet suggests it cannot (MAME has no read).
- **Sound** : the generators are made at the output's sample rate (44.1kHz in the runtime, about 30.7kHz on the board), so the highest tone ranges alias. The level of the sound relative to a real COMX is a guess. Cassette output (Q) is not heard.
- **Keyboard** : US layout only. Characters the COMX has no key for (`{ } ~ \``, `|`) do nothing.
- **ESC** closes the runtime, as in all the framework's programs : use END or CTRL+ESC for the COMX's ESC.
- **The disassembler** shows every `SEP R4` (`$D4`) as a `CALL` with an address, even in code (such as the title screen) that uses R4 differently.
- **Files** : `.comx` types 0 and "LIST" files in the software directory are not supported (they are not in the format, see `comx_format.md`).
- **Window size** : the runtime's window shows just the COMX's picture : 240 x 216 pixels (PAL) or 240 x 192 (NTSC), each pixel 6 x 4 (1440 x 864, or 1440 x 768). The border round the picture (in the background colour), which a TV would show some of, is not shown. On the board the picture is in the middle of the 320 x 240 display, with the border.

## Sources

- `COMX35TechnicalManual.pdf`, `1802.pdf`, `1869-1870-1876.pdf`, `1871.pdf` (in this directory).
- `basic_rom.md`, `basic_rom.asm`, `basic_rom.listing` : the disassembly of the ROM (`comx.rom`).
- MAME (`src/mame/comx/comx35.cpp`, `src/devices/sound/cdp1869.cpp`, `src/devices/machine/cdp1871.cpp`, the COMX quickload) and Emma 02 (its COMX documentation and source), for how the hardware behaves.

------

Paul Robson, 9 December 2026
