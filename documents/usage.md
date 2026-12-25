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
| Print Screen, or F12 | The menu |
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

Print Screen opens it over the display, and the COMX stops until it is closed. Up and Down choose, Left and Right change, Return does it, and Print Screen or Escape closes it. In a list of files Page Up and Page Down move faster, and Escape goes back.

| Item | |
| --- | --- |
| Reset | The memory is kept |
| Reset, clearing the memory | As if it had been turned off and on |
| Load and run a program | Choose a `.comx` file. The COMX starts again, and it is loaded and run |
| Load a program | The same, but it isn't run |
| Television | PAL (50 frames a second, 9 lines to a character), or NTSC (60, and 8). It starts again |
| Speed | Normal, 2, 4 or 8 times, or Turbo |

The settings are kept in `comx35.cfg` (on the SD card, in `/comx35`).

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
| F5, Scroll Lock | Run (until Scroll Lock or a breakpoint) |
| F7 | Step one instruction |
| F8 | Step over a call |
| F9 | Set a breakpoint at the code address |
| F2 | Code address back to PC |
| F1 | Reset |
| 0-9, A-F | Type a code address ; with SHIFT or CTRL, the memory address |
| TAB (held) | Show the COMX's display |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator, on the board over its USB-C cable or on the PC (`-r`, with the emulator started with `-control`). Run it alone for all the commands.

| Command | |
| --- | --- |
| `ls`, `get`, `put`, `rm`, `mv`, `mkdir` | Files on the SD card |
| `roms` | Put the ROM on the SD card |
| `load <file>` | Start again, load a program and run it. `norun` after it only loads it |
| `television [pal\|ntsc]` | Show which it is, or change it |
| `type <text>`, `ready`, `screen` | Type, wait for BASIC, and read the screen |
| `key <keys>`, `joy <buttons>` | Press keys, or hold the joystick |
| `menu`, `shot [file]` | What the menu shows ; save the display, as a PNG file |
| `reset`, `pause`, `resume`, `run <frames>`, `speed [n]` | |
| `regs`, `peek`, `poke`, `memory`, `vis` | The registers, memory, and the video and sound chips |
| `bench`, `cores` | How fast it goes, and what each core is doing |

```
python3 source/scripts/control.py put game.comx comx35/
python3 source/scripts/control.py load /comx35/game.comx
python3 source/scripts/control.py type 'PRINT 6*7\n'
```
