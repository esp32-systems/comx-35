# Using the COMX-35 emulator

This emulates a COMX-35, PAL or NTSC. It runs on the Olimex ESP32-P4-PC board, and on a PC with Linux or Windows.

`install.md` has how to install a ready made version. `roms.md` has the ROM it needs.

## Building it

For the PC it needs CMake, a C compiler, SDL3 and libcurl. For the board it needs PlatformIO.

```
make -C source/comx35 run          build it for the PC, and run it with disks/ as its storage
make -C source/comx35 emulator     only build it : build/comx35
make -C source/comx35 upload       build it for the board, and send it over USB-C
make -C source/comx35 compile      only build that
```

Options go after `ARGS=`, in quotes : `make -C source/comx35 run ARGS="-ntsc"`.

## Options

| Option | Does |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-load <file>` | Start, and load a program : its place on the storage, or only its name |
| `-run` | And run it : `RUN`, or `CALL` for machine code |
| `-ntsc`, `-pal` | Which COMX. Without one, the last that the menu chose, and at first PAL |
| `-bin <file>,<address>` | Load the bytes of a file at an address, in hex |
| `-call <address>` | And `CALL(@address)` : run machine code there |
| `-speed <n>` | Run at n times the speed, 1 to 16. 0 or `max` is as fast as it will go |
| `-type <text>` | Type this, when BASIC is ready. `\n` is RETURN |
| `-frames <n>` | Close after n frames (a 50th of a second each, or a 60th) |
| `-screenshot <file>` | Save the display, as a PPM file, when it closes |
| `-dump <file>` | Save the 32K of RAM, the page and character memory, and the registers, when it closes |
| `-wav <file>` | Record the sound |
| `-control [port]` | Listen for `control.py` on TCP port 6565, or another |
| `-debug` | Start in the debugger, stopped |
| `-headless` | No window or sound |
| `-storage <dir>` | The storage directory, instead of the current one |

`build/comx35 --help` lists them all.

```
build/comx35 -storage disks -load "Appel Plukker" -run
build/comx35 -headless -type 'PRINT 6*7\n' -frames 500 -screenshot out.ppm
```

## Keys

| Key | Does |
| --- | --- |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger : stop, and run again |
| Ctrl-F12 | Turbo : as fast as it will go, and back to normal |
| Ctrl-Escape | Start the COMX again, clearing the memory |
| Escape, or End | ESC, which stops a program |
| Return | CR |
| Backspace, or Delete | DEL |
| Ctrl and a letter | The control codes |

Each key gives the character on it (a US keyboard). As on the COMX, letters are capitals without Shift, and small with it. The COMX sees one key at a time.

**A COMX starts with its title and a tune. Press any key for BASIC.**

A USB gamepad is the joystick : its directions press the cursor keys, and any of its four buttons the space bar.

## The menu

Ctrl-F11 opens it over the display, and the COMX stops until it is closed. Up and Down choose, Left and Right change, Return does it, and Ctrl-F11 or Escape closes it. In a list of files Page Up and Page Down move faster, and Escape goes back.

| Item | |
| --- | --- |
| Reset | The memory is kept |
| Reset, clearing the memory | As if it had been turned off and on |
| Load and run a program | Choose a `.comx` file. The COMX starts again, and it is loaded and run |
| Load a program | The same, but it isn't run |
| Television | PAL (50 frames a second, 9 lines to a character), or NTSC (60, and 8). It starts again |
| Speed | Normal, 2, 4 or 8 times, or Turbo |

The settings are kept in `comx35.cfg` (on the SD card, in `/software/comx-35`).

## Programs

They are `.comx` files (`comx-files.md` says what is in one). From the menu, or with `-load`, or from BASIC :

| Command | Does |
| --- | --- |
| `PLOAD "NAME"` | Load a program. A BASIC one replaces what is there. Machine code is only loaded, and the log says where to `CALL` it |
| `PSAVE "NAME"` | Save the BASIC program |
| `DLOAD "NAME"`, `DSAVE "NAME"` | The same for data : the arrays and strings |

- **The case doesn't matter**, nor does the `.comx`.
- **It is looked for** in the folder that the last program came from, then `comx35`, then the top one. What is saved goes in the first of those that there is.
- **If it isn't there**, or is the wrong sort, the COMX gives the error that it gives for a bad tape : `ERR CODE 57`, or `58` for data.

## The debugger

Scroll Lock stops the CDP1802 and shows the debugger : the code around the PC, the registers (the one that is the PC is highlighted, and R(X) has a `*`), the EF flags, memory, and what was last sent to the video and sound chips.

The ROM calls with `SEP R4` and an address, shown as `CALL`, returns with `SEP R5` (`RETN`), and has a byte after `SEP RD`. A program that uses R4, R5 or RD for something else is shown wrongly.

| Key | |
| --- | --- |
| F5, Escape, Scroll Lock | Run (until Scroll Lock or a breakpoint) |
| F7 | Step one instruction |
| F8 | Step over a call |
| F9 | Set a breakpoint at the code address |
| F2 | Code address back to PC |
| F1 | Reset |
| 0-9, A-F | Type a code address ; with SHIFT or CTRL, the memory address |
| Up, Down | The memory, a screenful back or on |
| TAB (held) | Show the COMX's display |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py try game.comx        copy a program to the SD card, and run it
control.py type 'PRINT 6*7\n'   type
control.py shot                 save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
