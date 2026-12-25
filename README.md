# comx-35

### COMX-35 emulation on the ESP32-P4-PC board

This is an emulator for the COMX-35, a home computer of 1983 built round RCA's CDP1802. It runs on the Olimex ESP32-P4-PC (HDMI, USB keyboard and gamepads, SD card) and, with the same code, on a PC. Its ROM isn't here : `documents/roms.md` says which it is, and where it goes. `documents/limits.md` says how close it is to a real one.

| | |
| :-: | --- |
| **Programs** | `.comx` files load at once, from the menu or with `PLOAD "NAME"`. `PSAVE "NAME"` makes one. |
| **The picture** | The CDP1869 and CDP1870's, a line at a time, for a PAL COMX or an NTSC one. |
| **The sound** | The tone and the noise. |
| **The menu (Print Screen)** | Programs, the television, and the speed. |
| **The debugger (Scroll Lock)** | The registers, code disassembled, the video chips and memory. Step, step over, run to a breakpoint, reset. |

```
make -C source/comx35 run         on the PC
make -C source/comx35 upload      on the board
```

## Documents

| In `documents/` | |
| --- | --- |
| `install.md` | Putting a ready made version on the board, or on Windows |
| `roms.md` | The ROM it needs, and where it goes |
| `usage.md` | How to build it and use it, the options, programs, the keys, and `control.py` |
| `comx-files.md` | What is in a `.comx` file |
| `limits.md` | What isn't emulated, or isn't exactly |
| `enhancements.md` | What it has that a real one doesn't |
| `validation.md` | Programs that were tried |
| `todo.md` | What is left to do |
| `components/` | A page for each part |
| `development/` | For working on it. Start with `aistatus.md` |

It is under the MIT licence (`LICENSE`), with some parts by others (`NOTICE`).
