# AI status

**Version 1.0 is released**, and its own files were tried on Linux, Windows (Wine) and the board, where it keeps to full speed (25th December 2026).

Read this first. It is for whoever picks the project up.

## What it is

An emulator of the COMX-35 for the Olimex ESP32-P4-PC, and for the PC with SDL3. Everything works but what is in `../limits.md`.

It follows the reference design, `/aux/systems/common/reference.md`.

## Where things are

| | |
| --- | --- |
| `source/comx35` | The application : options, the ROM, keys, menu, settings |
| `source/components/comx35` | The machine : `components/comx35.md` has its files |
| `source/components/cpu1802` | The CPU, and its debugger |
| The other components | The X16's |
| `hardware.md`, `display.md` | How the COMX works |
| `rom.md` | How its ROM works |
| `disks`, `documents/reference` | Programs, and the ROM, its disassembly and RCA's data sheets. Not committed |

## Working rules

- **The board is shared.** Use it only when the owner says so for that time, and as `/aux/systems/board.md` says. `make compile` is always all right.
- **Commit at the end of each stage, and push it.** It is https://github.com/esp32-systems/comx-35. GitHub builds each push, and makes the releases : `github.md`, which says what to check first.
- Build for the PC and the board, and run `tests.md`, before each commit.
- Change a document in the same commit as what it describes. Take things out of `todo.md` when they are done.
- No code is copied from MAME or Emma 02.

## Known traps

- **It is always the first `ConGetc` (`$037D`) that says BASIC is ready.** The title waits for its key another way.
- **Typing** waits for the ROM's `$41A3` to be 0 before it presses the next key, or keys are lost.
- **Interrupts must be off while CMEM is set** in a test program : the interrupt writes to the page memory.
- **`cpu1802.totalCycles` only moves at the end of `CPURun()`**, so a register written in the middle of a line counts from its start or its end.
