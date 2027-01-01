# Changes

Newest first.

## 1st January 2027 : version 1.5

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.4

- **On the SD card, everything but the ROMs is in `/software/comx-35`**, which was `/comx-35`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/comx-35`.
- **The function keys are the computer's own again** : of those that controlled the emulator only Ctrl-F12 (turbo) is left, and the rest is in the menu (Print Screen).
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.3

- **On the SD card, the ROMs go in `/systems/roms/comx-35`**, which were in `/roms`. **Everything else is in `/comx-35`**, which was `/comx35`. Move yours, or it won't find them.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/comx-35`**, if it is there and nothing has been chosen yet, and not at the top of the card.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.2

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- **The debugger shows memory as separate bytes**, not run together.
- **`control.py` is the same in every one of these emulators.** What is only for this one is in `machine.py`, beside it. All the commands are in `documents/control.md`. Some have changed : `joy up 10` is `joy up:10`, `load <file>`, for one on the storage, is `start`, `run` takes its frames in decimal. It can `try` a file from the PC, and `shot` takes PNG or PPM.
- **The debugger's keys are the same in every one of these emulators.** Up and Down move its memory, and Escape runs it. They are all in `documents/usage.md`.
- **The debugger's cycles are those since the frame began**, in decimal.

## 26th December 2026 : version 1.1

- **It runs at a COMX's speed.** A COMX refreshes its memory by DMA, which takes one machine cycle in about five. That wasn't here, so programs ran about 25% too fast. R0 counts the refreshes, as it should : some programs use it as a random number.
- **The board's green LED flashes while something loads.**
- **Space, and the joystick's fire, give the code that games look for** (`$5F`), so Space Invaders can be shot in.
- **The menu doesn't flash** as the selection moves : only the rows that changed are drawn.
- **In a list of files, a letter goes to the first name that starts with it**, and again to the next.
- **The debugger's disassembly is in lower case**, but for its hex numbers.

## 25th December 2026 : version 1.0

- **Version 1.0 is released.**

## 25th December 2026 : the reference design, and the ESP32-P4-PC

It was for the Olimex RP2350PC. It is now for the ESP32-P4-PC, and follows `common/reference.md`. No program's memory changed (`../validation.md`).

- **The ROM is a file**, in `/roms/comx35` on the SD card, and no longer built in or in the repository (`../roms.md`).
- **The programs, the ROM's disassembly and the manuals are out of the repository** too, as they aren't ours to publish. They are still in the owner's copy, in `disks` and `documents/reference`.
- **The shared parts** (common, display, USB, HID, keyboard, sound, storage, ROMs, network, the build and the runtime) are the X16's. The RP2350PC's are gone.
- **A menu**, on Print Screen or F12 : programs, PAL or NTSC, and the speed. The settings are kept.
- **The debugger** is the X16's, with the 1802's registers, on Scroll Lock, which was F6. It no longer writes into memory for a breakpoint.
- **ESC** is the COMX's ESC. It closed the PC's program before.
- **The picture is drawn as it is scanned**, a line at a time. It was drawn from what was there at any time.
- **The sound runs with the machine.** Each sample is an average, so high tones no longer make false low ones.
- **`-speed`** is how many times the whole machine's speed, with 0 for flat out. It was a percentage, of the CPU alone.
- **Options** : `-call` was `-exec`. `-mute` and `-fastboot` have gone : it is always fast if there is something to load. `-frames`, `-screenshot`, `-dump`, `-wav`, `-storage`, `-headless` and `-control` are new.
- **Programs are looked for** in the last one's folder, `comx35` and the top one.
- **`control.py`**, and `runtests.py`.
