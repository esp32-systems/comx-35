# Hardware

`display.md` has the picture, and `rom.md` the ROM. The rest is here. It is from RCA's data sheets (MPM-201 for the CDP1802 ; the CDP1869, CDP1870 and CDP1871), the COMX-35 Technical Manual and the ROM.

## The parts

| Part | Does |
| --- | --- |
| CDP1802 | The CPU, at half the dot clock : 2.813MHz (PAL), 2.835MHz (NTSC) |
| CDP1869, CDP1870 | The video, and the sound |
| CDP1871 | The keyboard encoder |
| 16K of ROM, 32K of RAM | |
| 1K page memory, 2K character memory | The video's |

## Memory

| Address | |
| --- | --- |
| `$0000`-`$3FFF` | ROM |
| `$4000`-`$BFFF` | RAM. BASIC's program is at `$4400` |
| `$C000`-`$F3FF` | The expansion socket. Nothing is there : `$FF` |
| `$F400`-`$F7FF` | Character memory, through a window (`display.md`) |
| `$F800`-`$FFFF` | Page memory, twice |

## Input and output

| | |
| --- | --- |
| `INP 3` | The key's code. It clears DA |
| `OUT 1` | Chooses an expansion card |
| `OUT 3` | The colours, and the display's form : the byte |
| `OUT 4` | The tone : the address, R(X) |
| `OUT 5` | The noise, and the display's form : the address |
| `OUT 6`, `OUT 7` | The page memory address, and the home address : the address |
| EF1 | PREDISPLAY : from the line before the display to its last |
| EF2 | Until Q first goes high, whether it is NTSC. Then RPT : a key is held |
| EF3 | DA : there is a key to be read |
| EF4, Q | The cassette, in and out |
| INT | When the display ends |

## Time

A line is 360 dot clocks, which is 22.5 machine cycles.

### Refreshing the memory

The 32K is dynamic, and is refreshed by DMA OUT (Technical Manual, section 11). U20 counts the CPU's execute cycles, and asks at every second one. Its pins, in the manual, are those of a 4013 : one half divides by two, the other asks until the CPU answers. MAME does the same. Each takes a machine cycle, and adds 1 to R0. It starts with the first pulse on Q, when the start up has finished with R0 as its program counter.

An instruction of two cycles has one execute cycle, so it is one cycle in five. All 128 rows take about 1.8ms, and such memory allows 2ms. A BASIC loop takes 1.26 times as long as without it.

| | PAL | NTSC |
| --- | --- | --- |
| The dot clock | 5.626MHz | 5.67MHz |
| Lines in a frame | 312 | 262 |
| Frames a second | 50.1 | 60.1 |
| The display | Lines 44 to 259 | Lines 36 to 227 |

## Sound

| Bits of `OUT 4`'s word | |
| --- | --- |
| 0-3 | How loud |
| 4-6 | Range |
| 7 | Off |
| 8-14 | Divider |

The output changes every `(512 >> range) * (divider + 1)` dot clocks. Bits 8-11 of `OUT 5`'s word are how loud the noise is, 12-14 its range, and 15 turns it off. It is a 17 bit shift register, shifted every `4096 >> range` dot clocks.

## Keyboard

A key's code is its place, with SHIFT and CTRL changing it. The ROM has a table of them at `$057D`. CR is `$80`, ESC `$81`, the cursor keys `$82` (up), `$83` (right), `$84` (left) and `$85` (down), DEL `$86`, and the space bar `$7F`. While one is held, others aren't seen.
