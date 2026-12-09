# The .comx file format

`.comx` files hold COMX-35 programs and data, as the COMX would have saved them to tape. The format was set by the emulators (Emma 02 and MAME both read it) ; the COMX itself only ever wrote cassettes. This describes it as the files in `software` use it, which is how this emulator loads and saves it (`source/apps/comx35/app/loader.c`).

All words are **two bytes, high byte first**.

## Header

| Offset | Size | Contents |
| --- | --- | --- |
| 0 | 1 | Type (below) |
| 1 | 4 | `COMX` (ASCII) |
| 5 | | Depends on the type |

| Type | Contents | Files in `software` |
| --- | --- | --- |
| 1 | Machine code | 6 |
| 2 | BASIC program | 271 |
| 3 | BASIC program (F&M BASIC), loaded at $6700 | 0 |
| 5 | Data : BASIC arrays and strings (DSAVE) | 1 |
| 6 | BASIC program, header relative to $4400 (F&M) | 2 |

## Type 1 : machine code

| Offset | Size | Contents |
| --- | --- | --- |
| 5 | 2 | Start address |
| 7 | 2 | End address : the first address *after* the code |
| 9 | 2 | Execute address |
| 11 | end - start | The bytes, for start to end - 1 |

For example `F&M Monitor.comx` is `01 COMX 9900 B000 A000` and 5,888 bytes ($9900-$AFFF) ; it is run with `CALL(@A000)`. Machine code called from BASIC with `CALL` returns with `SEP R5` (the Standard Call and Return Technique's return, `RETN`).

## Type 2 : BASIC program

| Offset | Size | Contents | Goes to |
| --- | --- | --- | --- |
| 5 | 2 | PROG_START : where the program starts (usually $440C) | $4281/2 |
| 7 | 2 | PROG_END : the end of the program | $4283/4 |
| 9 | 2 | ARRAYS_END | $4292/3 |
| 11 | 2 | ARRAYS_START | $4294/5 |
| 13 | 2 | HEAP_END : the end of the strings | $4299/A |
| 15 | PROG_END - $4400 | The memory from $4400 to PROG_END - 1 | $4400 |

The image starts at $4400, not at the program : it includes the 12 bytes before PROG_START, which the ROM keeps there. For example `Audiogram.comx` is `02 COMX 440C 540B 5414 5414 5414` and $540B - $4400 = 4,107 bytes, so the file is 15 + 4,107 = 4,122 bytes. Some programs have machine code before the BASIC : `Assembler.comx`'s program starts at $500C.

After loading, the ROM's PLOAD clears the variables (as `CLEAR`) ; the emulator does the same, by finishing at the same place in the ROM ($0E73).

In the program, each line is the line number (2 bytes), the length of the line (1 byte), then the tokens, ending with $0D ; a line number of $FFFF ends the program. Strings are $CF, the characters, $CE. See `basic_rom.md` for the tokens.

## Type 3 : BASIC program (F&M BASIC)

As type 2, but the image is loaded at $6700, not $4400 (MAME's "BASIC_FM"). There are none in `software`.

## Type 5 : data

| Offset | Size | Contents |
| --- | --- | --- |
| 5 | 2 | The length of the arrays |
| 7 | | The arrays, then the strings |

This is what `DSAVE` saves : the variables, not the program. They are loaded after the program in memory, as the ROM's `DLOAD` does : at PROG_END, which is also where the arrays start. Then :

- ARRAYS_START ($4294) = PROG_END
- ARRAYS_END ($4292) = PROG_END + the length of the arrays
- HEAP_END ($4299) = PROG_END + the number of bytes loaded

So the data only makes sense with the program that saved it. (MAME takes the start of the arrays from $4295/6, which looks like a mistake ; this emulator uses $4294/5, set to PROG_END.)

## Type 6 : BASIC program (F&M), relative

As type 2, but the five header words are offsets from $4400, not addresses. For example `F&M Pixel Tekenen.comx` is `06 COMX 050C 0A3C 0A45 0A45 0A45` : the program starts at $490C and ends at $4E3C, and there are $0A3C = 2,620 bytes. These need the F&M BASIC extension (an expansion ROM) to run, which is not emulated.

## Not .comx files

Some files in `software` with the `.comx` extension are not in this format, and are not loaded :

- `GetYourGadget-Disk.comx` starts `LIST` : a listing, as text.
- `Kleine letters data programma.comx` and `Shape lader.comx` start with zeros (type 0).

## Saving

`PSAVE "NAME"` writes type 2, `DSAVE "NAME"` type 5, as above, so a program saved and loaded again is the same. A program loaded from `software` and saved again gives the same file, byte for byte.

------

Paul Robson, 9 December 2026
