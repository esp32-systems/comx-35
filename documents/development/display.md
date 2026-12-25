# The COMX-35 display : page memory and character memory

The COMX-35's display is made by the CDP1869 (addresses, sound) and CDP1870 (colour video) Video Interface System. It is a character display : the **page memory** says which character is in each place on the screen, and the **character memory** says what each character looks like. Both are RAM, so every character can be redefined.

This describes how the emulator does it (`source/components/comx35/src/comx_video.c` and `comx_local.h`), from the data sheet and the COMX's ROM, checked against how MAME's CDP1869 behaves. The data sheet is `documents/reference/1869-1870-1876.pdf`.

## Memory map

| Address | Size | Contents |
| --- | --- | --- |
| $F400-$F7FF | (2K, through a window) | Character memory, 128 characters x 16 lines |
| $F800-$FFFF | 1K, mirrored twice | Page memory : one byte for each place on the screen |

## The screen

The COMX normally shows 24 rows of 40 characters (960 places). A character is 6 pixels wide, and 9 lines high on a PAL COMX (8 on an NTSC one) : so the picture is 240 x 216 pixels (PAL) or 240 x 192 (NTSC). Round it is the border, in the background colour.

### Page memory

Each byte of page memory is a character code :

| Bits | Meaning |
| --- | --- |
| 0-6 | The character (0-127) : which of the 128 in character memory is shown |
| 7 | PCB : a colour bit, used by the colour modes below |

The screen starts at the **home address** (HMA, set by `OUT 7`) : the top left character is page memory `HMA`, the next `HMA+1`, and so on, along each row and down. The address goes back to 0 after the last place on the page (960, for 40 x 24). So the COMX scrolls the screen by moving the home address a row (40) on, not by moving the characters ; the place for character (column, row) is

```
(HMA + row * 40 + column) mod 960
```

and the CPU writes it at `$F800` plus that. Page memory 960-1023 is not shown : the ROM uses the place at $3C0 (address $FBC0) when it loads characters (below).

The COMX ROM does not write the page memory directly when it prints : characters go into a buffer, and the frame interrupt copies them to the screen while nothing is being displayed.

### Character memory

Each character has 16 bytes, one for each line, from the top ; the COMX uses the first 9 (or 8). Each byte is :

| Bits | Meaning |
| --- | --- |
| 0-5 | The pixels : bit 5 is the left one, bit 0 the right one. 1 is the character's colour, 0 the background. |
| 6 | CCB0 : a colour bit for this line of the character |
| 7 | CCB1 : a colour bit for this line of the character |

So a character can have a different colour on each line.

## The CPU's access to character memory

The character memory is not in the CPU's memory map directly : it is reached through the window at $F400-$F7FF. Which byte is read or written depends on the page memory :

- **The line** is bits 0-3 of the address (0-15).
- **The character** is the code (bits 0-6) in a byte of page memory :
  - if **CMEM** is set (`OUT 5`, bit 0) : the page memory byte at the **page memory address** (PMA, set by `OUT 6`).
  - if CMEM is clear : the page memory byte at the address's own position (bits 0-9 of the address).

That is, the byte is character memory `(code AND $7F) * 16 + (address AND 15)`.

While CMEM is set, **every address in $F800-$FFFF is the page memory byte at the PMA**, so the program can set which character it is changing by writing the code to any of them.

### Changing a character, as the ROM does

The ROM's `LoadFont` (`$0C80`, used to load the font at start up, and by `SHAPE`) does this :

1. `OUT 5` with CMEM set (the rest of the word as before).
2. `OUT 6` with $FBC0 : the PMA is page memory $3C0, which is not on the screen.
3. For each character : write its code to $FBC0 (so page memory $3C0 holds it), then write its 9 (or 8) lines to $F400, $F401, ... $F408.
4. `OUT 5` with CMEM clear.

In 1802 code, redefining character `$41` (A) from 9 bytes at RE, as a routine called from BASIC with `CALL` (so P is 3). Interrupts are turned off while CMEM is set : the frame interrupt writes to the page memory, which would go to the PMA's cell and change the character being defined.

```
        sex r3               ; interrupts off : X=2, P=3 (the byte after DIS)
        dis
        db  $23
        ldi $00              ; R7 = $0081 : the OUT 5 word with CMEM (bit 0) set
        phi r7               ; (bit 7, FRESVERT, as the COMX has it ; add bit 3 if NTSC)
        ldi $81
        plo r7
        sex r7
        out 5                ; OUT 5 : CMEM on (R7 is then $0082)
        ldi $FB              ; R7 = $FBC0
        phi r7
        ldi $C0
        plo r7
        out 6                ; OUT 6 : PMA = $3C0
        ldi $FB              ; RF = $FBC0
        phi rf
        ldi $C0
        plo rf
        ldi $41              ; the character's code into page memory $3C0
        str rf
        ldi $F4              ; RF = $F400 : its line 0
        phi rf
        ldi $00
        plo rf
loop:   lda re               ; copy a line
        str rf
        inc rf
        glo rf
        xri $09              ; 9 lines
        bnz loop
        ldi $00              ; R7 = $0080 : CMEM off again
        phi r7
        ldi $80
        plo r7
        out 5
        sex r3               ; interrupts on again : X=2, P=3
        ret
        db  $23
        sep r5               ; return to BASIC
```

(This is tested : `-bin` of it at $5000 and `-call 5000` makes `A` a box. Its colour bits, 6 and 7, are 0 here, so with the COMX's colour settings it shows black on text BASIC prints, and red on what is typed in.)

`OUT 4`-`OUT 7` output the 16 bit value of R(X) itself (the address bus), not the byte it points to ; `OUT 3` outputs the byte at R(X). Both increment R(X).

The COMX does all this only while nothing is being displayed (EF1 inactive, below) : on the real chips, the display has the memories while it is drawing them. The emulator allows access at any time.

From BASIC, `SHAPE(code,"hex")` defines a character : 9 bytes (18 hex digits) on a PAL COMX, 8 on an NTSC one ; only bits 0-5 of each show (and bits 6-7 are its colours, see `COLOR`).

## The registers

### OUT 3 (the byte at R(X))

| Bit | Meaning |
| --- | --- |
| 0-2 | The background colour (bit 0 green, bit 1 blue, bit 2 red) |
| 3 | CFC : colour format control (below) |
| 4 | DISPOFF : the display off (only the background), from the next frame |
| 5-6 | COL : which colour bit is which colour (below) |
| 7 | FRESHORZ : 1 for 40 characters a row (6 pixels wide), 0 for 20 (12 pixels) |

### OUT 5 (the address bus word)

| Bit | Meaning |
| --- | --- |
| 0 | CMEM : the CPU's access to character memory goes through the PMA |
| 3 | 1 for 8 line characters, 0 for 9 (the COMX sets this if it is NTSC) |
| 5 | 16 line characters |
| 6 | DBLPAGE : double page (2K page memory : the COMX has only 1K) |
| 7 | FRESVERT : 1 for single lines, 0 to show each line twice (12 rows of double height characters) |
| 8-15 | The noise generator (sound) |

### OUT 6, OUT 7 (the address bus word)

| Register | Meaning |
| --- | --- |
| `OUT 6` | PMA : page memory address (11 bits) for CPU access with CMEM |
| `OUT 7` | HMA : home address, the page memory shown top left (bits 2-10 : a multiple of 4) |

(`OUT 4` is the tone generator.)

### Timing : EF1

The CDP1870's PREDISPLAY is on **EF1** : asserted from the line before the display starts until its last line (PAL : lines 43-259 of 312 ; NTSC : 35-227 of 262). When it ends, the COMX's frame interrupt is taken (50 times a second PAL, 60 NTSC) : the interrupt routine updates the screen, and reads the keyboard.

## Colours

There are 8 colours : bit 2 red, bit 1 blue, bit 0 green (0 black, 1 green, 2 blue, 3 cyan, 4 red, 5 yellow, 6 magenta, 7 white).

A pixel that is set takes its colour from three bits : PCB (bit 7 of the page memory byte), and CCB0 and CCB1 (bits 6 and 7 of the character memory byte). COL (`OUT 3` bits 5-6) says which is which :

| COL | Red | Blue | Green |
| --- | --- | --- | --- |
| 0 | CCB0 | CCB1 | PCB |
| 1 | CCB0 | PCB | CCB1 |
| 2, 3 | PCB | CCB0 | CCB1 |

Pixels that are not set are the background colour (`OUT 3` bits 0-2), as is the border.

If **CFC** is set, the colours are different : the background colour sets the hue, and the three bits set the brightness (8 levels). The emulator works these colours out as MAME does : brightness weighted as a TV does (red 30%, green 59%, blue 11%), then as much colour as that allows, with gamma.

## Display sizes

| FRESHORZ | Columns | Character width |
| --- | --- | --- |
| 1 | 40 | 6 pixels |
| 0 | 20 | 12 pixels |

The rows are the lines of the display (216 PAL, 192 NTSC) divided by the height of a character : 9 (or 8, or 16) lines, doubled if FRESVERT is 0. So the COMX's title screen, which is 20 columns with double height lines, is 20 x 12.
