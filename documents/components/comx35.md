# COMX-35

`source/components/comx35`

The machine : memory, the CDP1869, CDP1870 and CDP1871, the CPU's frame, programs, and running at the right speed.

## Usage

```c
COMXSetROM(rom);                    // Before :
COMXInitialise();
COMXSetNTSC(true);                  // Change the machine, and start it
COMXLoad(name,true);                // Start it again, load a .comx and run it
bool ran = COMXUpdate();            // Call it all the time : it runs a frame when one is due
COMXTypeText("PRINT 6*7\n");        // It leaves the title for BASIC, if it has to
```

## Details

- **A line at a time.** The line is drawn from the video memory as it is when the line starts, then the CPU runs for the line's 22.5 machine cycles, and the sound for as long.
- **Only lines that have changed** are drawn on the display.
- **Traps** : before each instruction the page of the PC is looked up, and in four of the ROM's a function checks for `PLOAD` and the others, and for the ROM waiting for a key.
- **What was asked for** (a program, bytes, a `CALL`, text) is done the first time the ROM waits for a key.

## Files

| File in `src/` | |
| --- | --- |
| `comx_machine.c` | A frame, the interrupt, the EF flags, resets |
| `comx_cpu.c` | The CPU, with this machine's memory and I/O |
| `comx_local.h` | The memory map |
| `comx_video.c` | The registers and the picture (`../development/display.md`) |
| `comx_sound.c` | The tone and noise, and recording |
| `comx_keyboard.c` | Keys, the gamepad, and typing |
| `comx_loader.c` | `.comx` files, loaded and saved |
| `comx_traps.c` | The ROM's traps |
| `comx_run.c` | Frames at the right speed, pausing |
| `comx_screen.c` | The text on the screen |
