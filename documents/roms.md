# ROMs

The COMX-35 needs one. It isn't in the repository, or built in.

## Where it goes

**`/systems/roms/comx-35/comx35.rom` on the SD card.** Make the two directories, and put it there.

- If it is missing, or is the wrong size, the display says so. It starts by itself when it is there.
- Or send it from the PC to a board that is running, even one that is waiting for it : `python3 source/scripts/control.py roms`.
- **On the PC** the "SD card" is the `-storage` directory, so it is `systems/roms/comx-35/` in that. If it isn't there, `build/roms/comx-35/`, beside the program, is looked in. That is where `getroms.py` puts it.

## What is needed

| File | Bytes | What it is | SHA-256 |
| --- | --- | --- | --- |
| `comx35.rom` | 16384 | The system ROM, BASIC V1.01 (MAME's `comx_11.u21`) | `eaaafa987aadff060dce0224c19d91cf6093e0bf2e167d765d75b7c55e3fb397` |

## Getting it

- **From your own COMX-35.**
- No place was found that is known to be allowed to give it away.

If you have it under another name, or in a zip file, this finds it by its SHA-256, and puts it in `build/roms/comx-35` with the right name :

```
python3 source/scripts/getroms.py <directory or .zip>
```

## May it be published?

Nothing was found that says so. It is "(C) 1983 COMX World Operations Ltd". The same goes for the programs.
