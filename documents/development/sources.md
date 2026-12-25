# Sources

No code was copied from another emulator. MAME (`comx35.cpp`, `cdp1869.cpp`, `cdp1871.cpp`, the COMX quickload) and Emma 02 (its documents and source) were read, to see how the hardware behaves.

## The framework

| Source | Used for |
| --- | --- |
| commander-x16 (the owner's) | common, display, usb, hid, keyboard, sound, storage, roms, network, the debugger, the build and the runtime |
| camputers-lynx (the owner's) | The menu, settings, `control` and `control.py` |

## The licence, and what may be published

- **MIT** (`LICENSE`), with the parts by others in `NOTICE`.
- **The manuals, the ROM, its disassembly and the programs aren't ours to publish**, so they aren't in the repository. The owner's copy has them in `documents/reference` and `disks`.

## documents/reference

| File | What it is |
| --- | --- |
| `COMX35TechnicalManual.pdf` | The COMX-35 Technical Manual |
| `1802.pdf`, `1869-1870-1876.pdf`, `1871.pdf` | RCA's data sheets |
| `comx.rom` | The ROM |
| `basic_rom.asm`, `basic_rom.listing` | Its disassembly, made for this project. `rom.md` is what was found out |
| `rp2350` | The documents of the RP2350PC version's framework |
