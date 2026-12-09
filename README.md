# comx-35

An emulator for the COMX-35 home computer (1983 : RCA CDP1802 CPU, CDP1869/1870 video and sound, CDP1871 keyboard), which runs on a PC (SDL 3) and on the Olimex RP2350PC board, from the same source, with a CPU debugger built in.

```
cd source/apps/comx35
make run                                            # the PC version
make run ARGS="-load \"Appel Plukker\" -run"        # load and run a program
make cmake compile                                  # the RP2350PC version (build/comx35.uf2)
```

On the COMX, `PLOAD "NAME"` loads `NAME.comx` from the `software` directory (or the USB stick on the board), and `PSAVE "NAME"` saves one.

## Documents

| Document | Contents |
| --- | --- |
| [documents/emulator.md](documents/emulator.md) | How to use the emulator : building, the command line, loading and saving, keys, the joystick, the debugger, and known issues. |
| [documents/comx_format.md](documents/comx_format.md) | The .comx file format. |
| [documents/display.md](documents/display.md) | How the display, page memory and character memory work, and how the CPU reaches them. |
| [documents/basic_rom.md](documents/basic_rom.md) | The ROM (comx.rom) : how it works, with a disassembly (basic_rom.asm, basic_rom.listing). |
| [documents/getstarted.md](documents/getstarted.md), [documents/modules.md](documents/modules.md) | The RP2350PC framework (from the Pugputer project) it is built on : setting up, the library and applications. |
| documents/library/ | Each part of the library, including the CDP1802 ([cpu1802.md](documents/library/cpu1802.md)) and its debugger ([debugspec.md](documents/library/debugspec.md)). |
| documents/*.pdf | The COMX-35 Technical Manual, and the data sheets for the CDP1802, CDP1869/1870/1876 and CDP1871. |

## Layout

| Directory | Contents |
| --- | --- |
| source/apps/comx35 | The emulator : main.c, and a module for each part of the machine in app/ (see include/comx35.h). |
| source/library | The framework : DVI, USB, keyboard, gamepad, sound, and the CDP1802 CPU and debugger. |
| source/runtime | The SDL 3 version of the framework's low level parts. storage links to software. |
| source/environment | The makefiles. |
| software | COMX-35 programs, as .comx files. |
