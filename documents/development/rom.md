# COMX-35 System ROM (`comx_11.u21`) – reverse-engineering notes

*16 KiB image, CDP1802, **BASIC V1.01**, © 1983 COMX World Operations Ltd.*  
Companion to `comx35_basic_rom_annotated.asm` (complete disassembly of all 16,384 bytes).

## 1. How this was done (and how far to trust it)

1. A CDP1802 decoder and a **recursive-descent disassembler** were written, with knowledge of the ROM's idioms (SCRT calls, inline operands, stack-built stubs, `SEP Rn` coroutines).
2. A small **CDP1802 emulator** with stubbed hardware (frame interrupt, EF1–EF4, CDP1871 keyboard, VIS ports) was written. It boots this ROM to the `READY` prompt, accepts typed input and runs BASIC programs. The splash screen (`COPYRIGHT ~ 1983 BY / C O M X / WORLD OPERATIONS LTD`) and `BASIC V1.01 / READY` render correctly, which validates the memory map, video/keyboard handling and SCRT.
3. About 6,600 instruction addresses were observed *executing*; those are authoritative instruction starts and seed the static disassembly (≈ 9,450 instructions, ≈ 85 % of the ROM as code, the rest is tables, font, strings and padding).
4. Data tables were decoded numerically (e.g. the floating-point constants were checked against π/180, √½, ln 2 …).

**Confidence.** Boot, console/video output, keyboard/ISR, SCRT, the register-file macro, program/variable/token formats, tokenizer table, dispatch tables, error mechanism and most statement handlers were read in full or confirmed by running them. The floating-point engine (`$3A00–$3DC0`), the string routines and the tape/sound code are only **named and partially described**; their inner algorithms were not reverse-engineered line by line. Names ending in `?` or generic `SUB_xxxx` / `L_xxxx` labels are mechanical. Hardware register meanings (CDP1869/70) are inferred from usage.

## 2. Memory map and hardware

| Range | Use |
|---|---|
| `$0000–$3FFF` | this ROM |
| `$4000–$BDFF` | RAM (BASIC probes the top downward from page `$BD` at `$1E1D`) |
| `$C000…` | expansion ROM / expansion box (probed at `$0DB9` via `OUT 1`) |
| `$F400–$F7FF` | CDP1869 character RAM (font is copied here by `LoadFont`) |
| `$F800–$FFFF` | page RAM; the 40×24 text screen is `$F800–$FBBF` (bit 7 of a cell = colour bit) |

* **VIS (CDP1869/1870).** `OUT 4…7` take their data from the **address bus** – the 16-bit value of `R(X)` – while `OUT 3` takes the data byte `M(R(X))` – hence the ubiquitous `LDI hi / PHI / LDI lo / PLO / SEX / OUT n`. Shadow copies live at `$41C0` (OUT 3), `$41C3/4` (OUT 5). `OUT 5` bit 0 switches CPU access to character RAM (its high byte holds the noise fields); `OUT 6` = page-memory pointer, `OUT 7` = home address, `OUT 4` = tone word, `OUT 3` = colour/background/constant-tone byte (shadow `$41C0`).
* **Flags.** `EF1` = video pre-display (sync), `EF2` = keyboard repeat, `EF3` = key available (CDP1871 `DA`, `INP 3` = raw code), `EF4` = cassette input; `Q` = cassette output. `OUT 1` selects expansion devices.
* **Interrupt** (`R1 = $0496`) once per frame: video write queue, keyboard scan with auto-repeat, 24-bit countdown timer (see §5).

## 3. Programming idioms (needed to read the code)

| Idiom | Meaning |
|---|---|
| `D4 hh ll` | **SCRT CALL** – `R4 = $2E14`, return with `D5` (`R5 = $31EB`), `R6` = link, old `R6` pushed on `R2`. Inline data after a call is consumed by the callee through `R6` (`CALL PrintInline` + zero-terminated text; `CALL ERROR` + one error-code byte). |
| `SEX Rn / DIS #$2n`, `SEX Rn / RET #$2n` | inline-operand **DI / EI** macros (X=2, P=n). `OUT 3,#$F0`-style immediate outputs at reset use the same trick with `RB`. |
| `SEP RD ; .DB n` (`$3302`) | **register-file macro**: `n<$80` stores D to `$42(n|$80)`, `n≥$80` loads D from `$42n`. `$4280–$42FF` is BASIC's block of working registers (pointers, flags). With `INC RD` first (`RD = $3303`) the first inline byte is the low byte of a vector in page `$33` and more operands follow – the **page-$33 operation library** (§6a). |
| `LDI $D3 … STXD … SEP R2` | **code built on the stack and executed**: used for computed jumps through 16-bit tables (`$0298`, console control codes) and as tiny "execute this instruction" helpers. |
| `LDI hh / PHI R7 / LDI ll / PLO R7 / SEP R7` | console helpers run as **coroutines** (`R7` PC, return with `SEP R3`). |
| `GLO R3 / STXD … INC R2 / LDX / ADI 3 / PLO R3` | page-relative "return address" bytes in the expression parser (`$1B04–$1B9A`). |
| `CALL $42A3` | **self-modifying dispatch**: the handler address is copied into `$42A4/5`, `$42A3` = `CALL xxxx; RETURN` in RAM. `$428A` (CHIN) and `$428E` (CHOUT) are similar RAM vectors (`CALL $1409` / `CALL $1406` by default). |

## 4. Boot sequence

`$0000` six NOPs, `SEP RB` (so `DIS #$BB; OUT 3,#$F0` forms an immediate OUT) → VIS init, `R2=$4FFF`, copy `$0057–$0077` to `$41C0` (variable/hook image), EF2 test patches the video-mode word → `LoadFont` ×2 (128 glyphs × 9 bytes from `$0605`) → splash screen (copyright strings at `$00D7`) with a beep and a timed wait for a key (`INP 3 ≠ $5F` continues) → clear page RAM, clear RAM `$4100…`, set `R1`=ISR → `$1000: LBR $1E00` (**ColdStart**: SCRT registers, `RD=$3302`, `R9=$4370`, RAM probe) → `$1003` (**BasicStart**: banner `BASIC V1.01`, `NEW`) → `CmdLoop` (`READY`, `LineInput` with `:` prompt, `TOKENIZE`, then `ProgEnterLine` for numbered lines or `ExecStatement` for immediate mode).

## 5. Console, keyboard, interrupt

* **ConPutc** (`$0258`, entry `$0010`): char in `RF.1`; CR/LF, control codes `$80–$86` via the jump table at `$0299` (up, right, down, left, CR, CLS, …), printable chars through `VramWriteQueued`, 40-column wrap, scroll (`$02D0`). Cursor state is saved/loaded at `$4193–$419A` (`ConLoadState`/`ConSaveState`).
* **ConGetc** (`$037D`, entry `$000D`): waits for `$41A3`, translates raw → char with the table at `$057D` (ENTER = raw `$80` → `$84` → returns `$0D`).
* **ISR**: (1) `$4100–$418F` ring of 3-byte `[hi,lo,value]` page-RAM writes performed during the interrupt (avoids display glitches), (2) keyboard (`$41A3` last key, `$41A4` raw, `$41A5` repeat counter; raw `$81` = BREAK → `$41A8`), (3) timer: 24-bit down counter `$419E–$41A0`, enabled by `$419D`; at zero a stub chains to a user handler address in `$41A1/2` and sets `$4298 = $FF`.
* **Font**: 128 glyphs × 9 bytes at `$0605–$0A84`, ASCII-indexed (`glyph = $0605 + 9·code`), pixels in bits 5–1.

## 6. BASIC internals

**Program storage** (from `$440C`, pointers `$4281/2` start, `$4283/4` end): each line is `[no.hi][no.lo][len][tokens…][$0D]` where `len` counts the length byte through `$0D`. The program ends with the sentinel line `FF FF 03 84 0D` (written by `NEW`). Example: `10 PRINT A+1` → `00 0A 0B 86 D1 41 C8 D2 00 00 00 01 0D`.

**Token classes**

| Token | Meaning |
|---|---|
| `$80–$B4` | statements (see table below); `$B5 AND, $B6 XOR, $B7 OR, $B9 CHR$, $BA MID$, $BB ^, $BC TAB, $BD >=, $BE <=, $BF <>, $C0 STEP, $C1 TO, $C2 ',', $C3 ';', $C4 ')', $C5 THEN, $C6 <, $C7 >, $C8 +, $C9 -, $CA *, $CB /, $CC =, $CD :` |
| `$D4–$F0` | functions (SIN COS ( ATN EXP LOG SQR INT PEEK ABS RND USR INUM FNUM ASC LEN MOD NOT PI FVAL STR$ MEM KEY …) |
| `$D1 nn` / `$D7 nn` | numeric / string variable (single-letter name) |
| `$D2 b3 b2 b1 b0` | integer constant (32-bit big-endian) |
| `$D3 e m2 m1 m0` | floating-point constant (4-byte format below) |
| `$CF … $CE` | string literal |
| `$D0 hh hh hh hh` / `$E2 hh hh` | hex literal (4 / 2 ASCII hex digits); `LIST` shows `@hhhh` / `#hh` |
| `$E6 b×8 $B8` | 8-bit binary literal `\01010101\` |
| `$B4 hh ll xx xx` | resolved line reference: `RUN` overwrites a 5-byte line-number constant with the target line's address so GOTO/GOSUB/TIMOUT jump without searching (same byte value as the keyword `TOUT`) |

**Numbers.** Variables `A…Z` are a fixed table of 4-byte floats at `$4300 + 4·n`. Format: `[exp, bias $80][sign|mant bits 22..16, implicit leading 1][mant][mant]`, zero = exponent 0 (`1.5 = 81 40 00 00`, `-3 = 82 C0 00 00`, `100 = 87 48 00 00`, `0.1 = 7D 4C CC CD`). Constant tables for the math library use a 6-byte form `[exp][mant×4][sign]`, value = ±mant/2³¹·2^(exp−$80) (`$3DC2`). Powers of ten (32-bit) at `$3FCC`. `INUM`/`FNUM`/`DEFINT`/`FIXED n` select integer/float behaviour and decimals.

**Evaluation.** `R9` is the value stack (4-byte entries from `$4370`, grows upward with `INC R9`); `$4374/5` receives error codes; `RB` is the text pointer; `R8.1` holds type/mode bits (bit0 running, bit1 line was numbered, bit2 = value is float, bit3 = value is integer, bit5 = PRINT suppress-newline, bit6 trace). The expression parser is a chain of precedence levels at `$1B00–$1B9A` that calls `FuncDispatch` (`$1B9B`) for every term/function token ≥ `$D0` using `$1500 + 2·token`.

**Statement execution.** `ExecStatement`/`$1C3D` fetch the token, copy the handler address from the dispatch table (`$1500 + 2·(token−$80)`) into the RAM stub and `CALL` it; `StmtPoll` (`$1C64`) checks BREAK and the timer after each statement.

**Errors.** `CALL $1076 ; .DB code` – prints `ERR CODE n` and, when running, `AT LINE n`, then resets the stack and returns to `READY`. There are no text messages.

### 6a. Page-$33 operation library (`INC RD ; SEP RD ; .DB op, args…`)

Reverse-engineered by reading `$3302–$33F7` and by dumping the stack around live calls in the emulator.

| Op | Routine | Effect |
|---|---|---|
| `$1D` | `RdSaveRegs` → `$3AD4` | operand list of `$8n` bytes (n = register) ended by `00`; **pushes a restore stub on the R2 stack** (`LDI hi/PHI Rn/LDI lo/PLO Rn … SEP R3`) built from the registers' *current* values. Undo with `INC R2 ; SEP R2`. Verified: for list `87 88 8C` the stack held `F8 15 BC F8 0D AC F8 06 B8 F8 00 A8 F8 42 B7 F8 DC A7 D3`. Used by ~20 routines as a cheap "push registers / pop registers". |
| `$20` | `RdIntAdd` | 32-bit add of the two top value-stack entries |
| `$39` / `$7A` | `RdIntShl` / `RdIntShr` | shift top entry left / right one bit |
| `$4B` / `$61` | `RdIntNeg` / `RdIntSub` | negate / subtract |
| `$8E` / `$9A` / `$AF` | `RdIntZero` / `RdIntZext` / `RdIntAddByte` | clear entry / zero-extend / add `RF.1` with carry |
| `$C4–$F7` | vector table `LBR impl` (3 bytes each) | FP-engine entries (`$35F3, $36E1, $36E8, $36EE`), `$32A7–$32AD`, `$3CC7` and the value-move helpers at `$3E69–$3EA9` |
| `$D9 $DF $F1 $F4` | `FPMOV_*` | take a 16-bit **inline address** of a number (e.g. `DD F4 3D C1` loads the constant at `$3DC1` while popping the stack) and move it between memory, the R9 stack and the working registers R7:RC / R8 |


### 6b. Floating-point engine

Numbers on the value stack are 4-byte floats (§6). Arithmetic goes through two wrappers that take an **inline operation byte**: `CALL $3B00 ; .DB op` (`FpCallA`) and `CALL $3B03 ; .DB op` (`FpCallB`). The wrapper unpacks the operand(s) into the `R7:RC` / `R8:…` working registers (sign kept in `$42CB`, scratch exponent/mantissa slots `$42B9`, `$42E1`, `$42FA`…), jumps through the vector table at `$3B4E`, then repacks with `FpPack` (`$3F4E`); `FpNormalize` (`$3BD8`) renormalises and raises error 15 on overflow.

| Op | Kernel | Meaning | How it was confirmed |
|---|---|---|---|
| `$4E` | `$3D6B` | subtract (negate, then fall into add) | `6-7` hits `$3D6B` and `$3D6F` |
| `$51` | `$3D6F` | add | `6+7` |
| `$54` | `$3A6F` → `$3A8E` | multiply (exponents added) | `6*7` |
| `$57` | `$3A72` → `$3AA2` | divide (exponents subtracted, **error 8** on zero divisor) | `6/3`, `1/0` |
| `$5A $5D` | `$3402 $3405` | SIN, COS | `SIN(1)=.841471`, `COS(1)=.540303` |
| `$60` | `$3700` | ATN | `ATN(1)=.785399` |
| `$63` | `$3801` | EXP | `EXP(1)=2.71828` |
| `$66` | `$3600` | LOG | `LOG(2)=.693147` |
| `$69` | `$3C71` | SQR (Newton iteration with five divisions) | `SQR(2)=1.41422` |
| `$6C` | `$3900` | number → decimal text (every `PRINT`, `STR$`, `LIST` of a float constant) | called once per `PRINT` |

* SIN, COS, ATN, EXP, LOG and SQR share one handler at `$2999`: the six BASIC entries load different low bytes (`$BD/$C3/$C9/$CF/$D5/$DB`) and `PLO R3` selects the matching `CALL FpCallB` site (`$29BD–$29DB`).
* `A^B` (`OpPower`, `$3C02`) is computed as `EXP(B·LOG A)`, so `2^3` prints `7.99999`. Results are printed with 6 significant digits.
* Series coefficients and conversion factors (π/180, π/2, √½, 2/ln 2, ln 2, 1/ln 2) are in the 6-byte constant table at `$3DC2`; the kernels fetch them with the page-`$33` loaders (`DD F4 hh ll`, §6a).
* The kernels' internal algorithms (the polynomial evaluation inside `$3402…$3C71`) are **not** commented in detail.


### 6s. Details verified or corrected during the comment pass

* **RND.** `FnRnd` (`$2900`) keeps a 16-bit seed at `$42BE/F` (0 after reset). Each call does `seed := (seed × $358D + $3619) mod 65536` (checked in the emulator for several seeds; the first value from seed 0 is 13849). `RND(n)` (token `(` follows) returns `seed MOD n` as an integer (`RND(0)` → ERR 8, `RND(1)` → 0); plain `RND` builds a float in [0,1) from the seed.
* **RENUMBER.** The count printed before ` COMP BR` is the number of references `ScanProgram` could not track: it zeroes `RE` at its start and increments it for every GOTO/GOSUB/EXIT/TIMOUT (`$87 $8B $AE $A2`) whose operand is not a plain constant followed by CR or `:`. Cached jumps (`$B4 hi lo` + the line number kept in the last two bytes) are created by `RUN` (`$1F76`) and reset to `$D2 00 00` after any program change (`$3100`).
* **`INT(x)`** (`$1F00`) is floor: the 24-bit mantissa is shifted right by `$98 − exponent` and back, and 1 is subtracted when a negative number lost fraction bits. **`ToInteger`** (`$2B20`) rounds half up on the magnitude, ERR 15 above 2³¹.
* **`AND` / `OR` / `XOR`** (`$1A0A`) convert both operands to integers and operate on the low 8 bits only (the upper three result bytes are 0).
* **`USR(addr[,x[,y]])`** (`$2C03`) stores `addr` in the RAM stub at `$42A3` (jump address `$42A4/5`), loads `R8 := x`, `RA := y`, calls it, and returns `RA:R8` as a 32-bit integer; other argument counts → ERR 36. **`MOD`** (`$1A80`) is `a − (a/b)·b` on integers (ERR 49 unless two arguments).
* **Console control-code table** (`$0299`) has **7** entries (codes `$80–$86`: up, right, down, left, CR, CLS, left); `ConPutPrintable` starts at `$02A7` (earlier versions of this file showed it as data).
* **Code that was shown as data** and is now disassembled: `$0DA2`, `TapePutBody` `$0FEC`, `$16FC` (a second `LDI 0 / STR RF / SEP R5` return stub), `$1B5B` (`LBR OpSub`), `$33DC` and `$33E2` (two more `LBR` entries of the page-`$33` vector table). `$3FFC–$3FFF` (`FB C4 3A EC`) are filler: disassembled they would branch into the powers-of-ten table. The statement and function dispatch tables (`$1500`, `$15A0`) are now `.DW` entries with handler names.
* **Constants.** `PI` is the float `$82 $49 $0F $CF`. `$3DC2–$3E64` holds the 6-byte constants table (series coefficients).


### 6r. Tape write side and the file format (verified from a recorded PSAVE)

I decoded the Q waveform of `PSAVE` of `10 PRINT 1` back into bytes (10 cells per byte: start cell 1, 8 data bits LSB first, even-parity cell): no parity errors, two blocks, laid out exactly as below.

| Layer | Content |
|---|---|
| Block on tape | leader of 0-cells (49 152 for the first block, 4 096 for the following ones), then a **block sequence byte** (0, 1, 2 ...), then 256 stream bytes |
| Stream | `$11` (PSAVE) or `$12` (DSAVE), **length high, length low**, then **length+1** image bytes, then `$13` (end marker) and `$0280` (640) zero bytes |
| PSAVE image | RAM from `$4400` up to the end of the page that contains PROG_END (`$4283/4`): the 12-byte system header at `$4400-$440B` followed by the tokenised program. In the recording the image starts `00 00 1B 00 ... 00 0A 08 86 D2 00 00 00 01 0D FF FF 03 84 0D` (line 10, `PRINT` token `$86`, integer constant `$D2 00000001`, CR, then the `FF FF 03 84 0D` end sentinel) and the length field is `$0100` (257 bytes) |
| DSAVE image | the variable heap: a 6-byte header at PROG_END (three little-endian offsets from PROG_END: HEAP_END, ARRAYS_END, ARRAYS_START) followed by the bytes PROG_END..HEAP_END; length = HEAP_END - PROG_END |

In the recording the first block held the sequence byte `00`, type `$11`, length `$0100`, and 253 image bytes; the second block (sequence `01`) held the last 4 image bytes, the `$13` end marker and zeros. Each program therefore costs at least one page (256 bytes plus 3-byte header) on tape.

**Software layers.** `TapePutByte`/`TapeGetByte` (`$0FD2/$0FCF`) set RF.0 and jump by `PLO R3` to the bodies at `$0FEC` / `$0FE2`. Two 3-byte **control blocks** hold the state: read side `$4260-$4262` = block sequence read, buffer page `$40`, byte counter; write side `$4263-$4265` = block sequence number, buffer page `$40`, byte counter. `TapeStmtEnd` clears one of them to `00 40 00`; its inline operand (`$60` for PLOAD/DLOAD, `$63` for PSAVE/DSAVE) selects which. `TapeBufPut` (`$1AD7`) stores the byte at `$4000 + counter`, increments the counter, and when 256 bytes are collected calls `TapeWriteBlock` and increments the block number. `PSAVE`/`DSAVE` (`$1672/$1675`) call `TapeOpenCheck` (closes a still-open file with `PREV FILE CLOSED`), then a computed jump to `PsaveBody` (`$167D`) or `DsaveBody` (`$1697`). `TapeCloseFile` (`$14B4`) writes `$13` plus 640 zero bytes so the last block is flushed, and clears the file-open bit `$429D` bit 3. `PLOAD` checks the type byte `$11` (else ERR 57) and `DLOAD` `$12` (else ERR 58); a length that does not fit in memory gives ERR 50.


### 6q. Tape reading, verified by replay

`TapeBitIn` (`$10D8`, a coroutine entered through R8 = `$10D9`) measures only the **high time** of each pulse on EF4: it waits for EF4 high, then counts down from `$1A` with a 6-cycle loop (156 cycles = 0.44 ms at 2.813 MHz). A pulse that ends before the count expires is a **0** (nominal 60 cycles = 0.17 ms), one that outlasts it is a **1** (nominal 168 cycles = 0.48 ms, only 34 us above the threshold, which is why the signal must be clean). Each 1 also increments R7.0, which the caller uses as a parity counter.

`TapeReadBlock` (`$1343`): wait for EF1 low, DI, toggle Q 64 times (about 24 ms of click, apparently a motor/monitor strobe), save registers, then: **leader** = 8 consecutive 0-cells (any 1 restarts the count); wait for a **start cell (1)**; read **9 cells** LSB first (8 data + parity) into R7.1; parity is good when the number of 1-cells including the parity cell is even (R7.0 starts at 9, so the test is bit 0 of 9+ones); a bad parity sets the error flag RF.0 = `$FF`. The first byte after the leader of each block is the **header byte**, stored at (RC-2) (the block-sequence byte); the next **256 bytes are stored downward** from `$40FF` to `$4000` (`TapeIoByte` later reads them back from `$40FF` upwards in stream order). At the end it waits for EF1, delays, and returns DF = bit 7 of the error flag: DF = 1 prints `TAPE READ  ERROR`.

**Replay test.** I recorded the Q line while `PSAVE` ran on a one-line program (`10 PRINT 1`, 116 212 edges) and fed it back into EF4 while `PLOAD` ran in the emulator: the program loaded and `LIST` printed `10 PRINT 1` (program end `$441B`). When I shortened a single 1-cell (turning it into a 0), `PLOAD` printed **TAPE READ  ERROR** and, because the routine does not abort, kept the bad block: `LIST` then printed garbage and the program end pointer became `$5F00`. A read error therefore does not stop the load; the corrupted data stay in memory.

**Chip register bit names -- what could be confirmed.** The EMMA 02 COMX pages ([sound](https://emma02.hobby-site.com/comx_sound.html), [video](https://emma02.hobby-site.com/comx_video.html)) document: OUT 3 bit 5 = COLB0 and bit 6 = COLB1 (colour mapping, matching what `COLOR` writes); character RAM bits 6-7 = CCB0/CCB1 (one of 4 colours per character line, matching the mask in `COLOR`); PCB (bit 7 of the character number) = colour-set select; OUT 4: bits 14-8 tone divider, bit 7 off, bits 6-4 range, bits 3-0 volume (matches `TONE`); OUT 5: bit 15 = noise **off**, bits 14-12 = noise range, bits 11-8 = noise volume (matches `NOISE`, whose word is written to the high byte); video must be accessed in the non-display period (EF1). The page says nothing about the rest of OUT 3, the OUT 5 low byte, OUT 6 and OUT 7, and I could not reach the CDP1869 data sheet from here (the RCA databook PDFs I could open do not contain the register table), so the descriptions of OUT 3 bits 0-4 and 7, and OUT 5 bits 0, 3 and 7 in section 6n stay **inferred from the code** (their behaviour is as stated; their data-sheet names are not confirmed).


### 6p. Number literals, tape timing in seconds, TONE/MUSIC pitch in Hz

**Number literals (`NumParse`, `$3500`).** This is the tokenizer's converter, not a run-time parser (`INPUT`/`FVAL` use `InputOneItem`). A literal becomes `$D2` + 4 bytes big-endian when it has no point and no exponent (verified: `5` -> `D2 00 00 00 05`, `123456` -> `D2 00 01 E2 40`, `2147483647` -> `D2 7F FF FF FF`), otherwise `$D3` + the 4-byte float (`7.5` -> `D3 83 70 00 00`, `1E3` -> `D3 8A 7A 00 00`, `.5` -> `D3 80 00 00 00`). The mantissa is accumulated as a 32-bit integer; a digit is rejected (**ERR 44**) when the top nibble is not zero or the value would reach 2^31, so integers stop at 2147483647 and decimals at **9 significant digits** (`3.14159265` is accepted, `3.141592653` is ERR 44). The exponent takes `E`, an optional sign and **one or two digits**; a third digit starts a new constant (`1E100` tokenises as `1E10` followed by the integer `0`, a silent trap). `1E` alone is the integer 1 followed by the variable `E`; `1E+` gives **ERR 45**. The decimal scale (exponent minus fraction digits) is applied by repeated x10 or /10 on the float (`FpShiftStep`), and a result outside about 1.7E38 / 1E-38 gives **ERR 15** (`1E99`, `1E-50`, `1E40` all fail).

**Tape timing.** Measured by running `PSAVE` of a one-line program in the emulator and logging every change of the Q line (machine cycles of the 1802; one cycle is 8 clock periods = 2.844 us at 2.813 MHz; the emulator counts long branches as 2 instead of 3 cycles, so times are accurate to about 1%).

| Item | Cycles | Time at 2.813 MHz |
|---|---|---|
| 0-cell (Q high 60, low 80-84) | 140-144 | 0.40-0.41 ms (about 2.44 kHz) |
| 1-cell (high 168, low 186-196) | 354-376 | 1.01-1.07 ms (about 0.98 kHz) |
| byte frame | 10 cells: start cell **1**, 8 data bits LSB first, parity cell | $00 byte = 1666 cycles = 4.7 ms; $FF byte about 3400 cycles = 9.7 ms; average text/program byte roughly 6-8 ms (about 140 bytes/s, 1100-1400 bit/s) |
| leader, first block of a file | **49 152 cells** (R9.1 = $C0 x 256 loop passes) | about **19.6 s** of zero cells |
| leader, later blocks | 4 096 cells | about 1.6 s |
| block | 256 data bytes from `$4000` | about 2-3 s |
| end marker | `$13` plus `$0280` zero bytes | about 3 s |

So even a one-line program takes about 24 s on tape, nearly all of it the first leader. (The leader count follows from the loop at `$0F93`: `DEC R9` on the 16-bit register until R9.1 reaches 0.)

**TONE/MUSIC pitch.** The OUT 4 word is `((x-1)&$7F)<<8 | ((range-1)<<4 & $70) | amp'`. The pitch is **f = (2 813 000 / (512 >> (range-1))) / x**, with x = the TONE `freq` argument (1-128) or, for MUSIC, the divider from the table at `$0B4D`; range 1-8 gives input frequencies 5494, 10988, 21977, 43953, 87906, 175 813, 351 625 and 703 250 Hz (range arguments above 8 wrap, since only 3 bits are kept). The formula comes from the EMMA 02 documentation of COMX BASIC (see sources) and the ROM confirms it: the MUSIC table holds the dividers 86, 76, 69, 64, 57, 51, 46 for C D E F G A B, which are just-intonation ratios (9/8, 5/4, 4/3, 3/2, 5/3, 15/8), and with the formula range 3 gives **C = 255.5 Hz, D 289, E 318, F 343, G 386, A 431, B 478 Hz** -- scientific pitch (C = 256 Hz, so A about 427) to within 0.2%. The chip data sheet's own formula contains an extra divide-by-2 for the square wave; the ROM-derived result above only fits without it. The 2.813 MHz clock value is taken from the same EMMA 02 pages (they list 2.813 and 2.835 MHz for different models); I could not confirm it from the ROM itself.


### 6o. Measured accuracy of the transcendental functions

Each value was evaluated with `PRINT f(x)` in the emulator and compared with double-precision results (44 points: SIN/COS at 0.1, 0.5, 1.5, 2, 3, 4, 5, 6, 10, 20; EXP at 0.1 ... 30 and -0.5 ... -30; LOG from 0.1 to 1E5; ATN from 0.1 to 1000). Relative error of the printed value: **SIN/COS <= 5.8E-6 (worst: SIN(0.1)), EXP <= 7.9E-6, LOG <= 2.2E-6, ATN <= 3.5E-6** -- i.e. at the limit of the 6-digit output. The largest errors are print-format artefacts, not kernel errors: plain-decimal output keeps only six places after the point, so `EXP(-5)` prints `.006738` (4 significant digits) (`EXP(-10)` below 1E-4 switches to the `E` format: `.453999E-04`). Results needed for this: SIN(100) = -.506362 (true -.506366), SIN(3.14159) = 0 (below the 1E-4 cut-off), COS(0) = 1, SIN(1E-5) = 0.


### 6n. CDP1869/70 video registers and the small routines

**Register usage found in the code** (the chip's data-sheet field names are given where the code evidence matches them; they are not otherwise verifiable from the ROM):

| Port | Data | What the ROM does |
|---|---|---|
| OUT 3 | one data byte, shadow at `$41C0` | `$F0` at reset (display off), `$E0` in normal operation. Bits 0-2 = background colour (`SCREEN n` -> (n-1)&7); bit 3 = colour-tone/format bit (`CTONE n`); bit 4 = display off / character-RAM access mode (set by `LoadFont`, cleared again afterwards); bits 5-6 = colour group (`COLOR n`, `$41C0 AND $9F` then group<<5); bit 7 always 1 |
| OUT 4 | 16-bit word | tone: high byte = frequency, low byte = range<<4 / amplitude (`TONE`, `ToneOut $0B5E`); a zero word silences it |
| OUT 5 | 16-bit word, low half at `$41C3`, high half at `$41C4` | low byte `$80` (or `$88` if EF2 was high at reset): bit 0 = character-RAM (CMEM) access, set only by `LoadFont`; bit 3 = 8-line instead of 9-line characters (together with `$41CA` = 8 instead of 9 bytes per glyph); bit 7 always 1. High byte = noise (`NOISE`): range<<4 / amplitude |
| OUT 6 | 16-bit address | page-memory address; used only by `LoadFont` to point at the hidden cell `$FBC0` |
| OUT 7 | 16-bit address | **home address**: the start of the displayed page. Reset sets `$F800`. The console scrolls by adding `$28` (40) to it, wrapping from `$FB98` to `$F800`, i.e. the scroll is done by the hardware (the code also blanks the new bottom row with 40 spaces); `CPOS` and the cursor arithmetic work modulo 960 cells |

`COLOR n` computes a colour index, builds the glyph mask `$41CB = idx<<6 | $3F`, reloads 99 ROM glyphs (`LoadFont`, first code `$21`, ROM `$072E`) through that mask so that bits 6-7 of each character-RAM line carry the colour bits, resets `$41CB` to `$FF`, and sets bits 5-6 of the OUT 3 byte from the group.

**Routines that used to be only `SUB_xxxx`** (now named in the listing):

| Address | Name | Purpose |
|---|---|---|
| `$0BD3` | ScreenBody | `SCREEN n` body (ERR 68 unless exactly 1 argument) |
| `$0C17` | ColorBody | `COLOR n` body (ERR 67) |
| `$0DF5` | TapeLoadBegin | start of PLOAD/DLOAD: clears the tape control block, sets `$429D` bit 2 |
| `$14A0` | EditCursorLeft | space then cursor-left code, used by EDIT |
| `$16E2` | TapeStmtEnd | statement must end (else ERR 42), initialises the 3-byte tape control block (`00 40 00`) whose low address is the inline byte after the CALL |
| `$1A6C` | NewResetState | second half of NEW |
| `$1AB5` | InitIoVectors | copies the RAM CHIN/CHOUT vector stubs (`$1ACF`) to `$428A-$4291` |
| `$2DB8` | KeywordMatch | tokenizer: compare text with a keyword-table entry, skipping spaces |
| `$2ECC` | CheckNameChar | digit -> 0, letter -> 1, else ERR 27 |
| `$30D5` | PopAddr16 | pop a 16-bit address from the value stack (ERR 6 if larger) |
| `$31B8/$31C4` | PushBoolSkipTop / PushOneInt | boolean-result helpers |
| `$3B4D` | FpCallJump | computed jump into the FP vector table |
| `$3FB0` | FpSignOfTop | sign test that accepts integers or floats |


### 6m. SIN / COS / ATN / LOG / EXP and EDIT, verified

* **SIN/COS** (`$3402/$3405`): degree mode (`$429C`) multiplies by pi/180 first. SIN returns exactly 0 for |x| < 1E-4 (so `SIN(3.14159)` prints `0`). The argument is reduced by repeatedly subtracting pi/2 (constant `$3DCE` = -pi/2) while counting quadrants in RE, so very large arguments are slow; odd quadrants use pi/2 - x and the second quadrant bit sets the sign. The sine/cosine is a Horner polynomial in x^2 with the cosine-series coefficients at `$3DD4-$3DF2`. `SIN(100)` prints -.506362 (true -.506366).
* **LOG** (`$3600`): x <= 0 -> ERR 8. Splits x = m*2^e with m in [sqrt(1/2), sqrt 2), z = (m - sqrt(1/2))/(m + sqrt(1/2)), log2(m) = z*(2.88539 + z^2*(0.96147 + z^2*0.59898)), result (e - 0.5 + log2(m)) * ln 2.
* **ATN** (`$3700`): |x| > 1 is replaced by 1/x and the result subtracted from pi/2; the series is a degree-17 odd polynomial with coefficients `$3DF8-$3E22` (-0.00287, 0.0162, -0.0429, 0.0753, -0.1066, 0.1421, -0.1999, 0.3333, 1). In degree mode the result is divided by pi/180. `ATN(1)*4` prints 3.1416, `ATN(100)` 1.5608.
* **EXP** (`$3801`): y = x/ln 2, integer part n and fraction f; 2^f by a rational approximation (constants `$3E4C-$3E5E`), exponent += n. `EXP(1)` = 2.71828, `EXP(88)` = 1.65163E+38, but `EXP(-100)` stops with **ERR 15** (underflow is an error, not 0). `SQR(2)` prints 1.41422 (the last digit is off because Newton iteration stops on exact equality).
* `$3500` is not a floating-point routine: it is the **text-to-number parser** used by INPUT/FVAL/READ (digits, `.`, `E` exponent; ERR 44 too many digits, ERR 45 bad exponent).

**EDIT, tested live** (`EDIT n`). The line is listed into a buffer and shown with a leading space; the cursor starts at the first character (the line number). Keys (raw codes of the emulator): any ordinary character just **moves the cursor right** over the text and echoes it (it does not replace anything); cursor-left key ($86) moves back; `I` inserts the characters you type at the cursor; `C` changes (overwrites) the next characters with the characters you type; `D` deletes as many characters as the number of keys typed after it (cursor-left reduces the count); each of I/C/D is ended with the accept key ($87) and the line is redisplayed; the key `$8D` (ENTER-like code at `$42CF`) abandons the edit (or cancels an I/C/D in progress). A second accept key ($87) with no operation active tokenises the buffer and re-enters it as a program line (`CALL TOKENIZE`, `ExecStatement`); a bad result, e.g. an inserted letter in front of PRINT, gives ERR 27 and leaves the old line. Deleting the line number makes the text run as an immediate statement (output looked garbled in the emulator; not investigated). Letters are shown in lower case when typed as lower-case keys.


### 6k. EXIT

`EXIT n` (`$32D0`) = "abandon the innermost loop/subroutine and go to line n". It discards the 4-byte statement return, reads the frame marker on the R2 stack and drops the frame: marker `$23` (FOR) -> 16 bytes, marker `$2F` (GOSUB) -> 4 bytes, anything else -> `ERR 10`. It then joins `StGoto` (`$312A`), which evaluates `n`. A bare `EXIT` (no line number) gives `ERR 9`; `EXIT n` with no frame gives `ERR 10`.

Verified: `10 FOR I=1 TO 5 / 20 IF I=3 EXIT 100 / 30 PRINT I / 40 NEXT I / 100 PRINT 99 / 110 NEXT I` prints 1 2 99 then ERR 26 at 110 (the FOR frame really is gone, whereas a plain `GOTO 100` would leave the frame and let `NEXT I` continue). `10 GOSUB 100 / 20 PRINT 7 / 100 PRINT 5 / 110 EXIT 20` prints 5, 7; the return address is discarded. In nested FORs `EXIT` removes only the innermost frame.

### 6l. String "arrays", and the floating-point kernel

* **String elements are not arrays.** `DIM A$(n)` always gives `ERR 3` (DIM only accepts numeric names). `A$(n)` is simply a separate string variable whose heap record is `[name][index][len][chars][$0D]`, with the index a byte (0-255) taken from the subscript (`ParseSubscript`, `$3178`). `A$` is the same variable as `A$(0)` (verified: assigning `A$(0)="ZERO"` replaces `A$="PLAIN"`). Elements are created on assignment, so there is no bounds error: `A$(5)="Z"` is fine without a DIM; reading an unassigned element gives `ERR 54`; `A$(-1)` gives `ERR 6`; `A$(256)` is accepted (wraps to index 0). Two subscripts `B$(1,2)` give `ERR 35`. The index may be an expression/variable. Elements work with `LEN`, `MID$`, `PRINT`, concatenation.
* **Unpacked floating-point format** used inside the kernels: operand A = sign in R7.1, 16-bit exponent in RC, 32-bit mantissa as the top 4 bytes of the R9 value stack; operand B = sign R8.1, exponent R8.0, mantissa under A. Mantissa is normalised so bit 30 is the leading one (bit 31 only appears transiently as overflow); `FpNormalize` (`$3BD8`) shifts right once if bit 7 is set, otherwise left until bit 6 is set, adjusting RC; an exponent that no longer fits gives `ERR 15`. `FpPack` (`$3F4E`) rounds (adds $40 to the low guard byte) and packs back to the 4-byte `[exp][sign|m1][m2][m3]` form.
* **ADD/SUB** (`$3D6B/$3D6F`): SUB flips B's sign and falls into ADD. The operand with the smaller exponent is swapped to B, its mantissa shifted right by the exponent difference (difference >= 30 means it vanishes), one mantissa is negated if the signs differ, the mantissae are added with `INT_ADD`, a negative sum is negated and takes B's sign, and the result is normalised.
* **MUL/DIV** (`$3A6F/$3A72`): both load a branch offset ($8E / $A2) into RF.1, share the zero tests and finish through `FpNormalize`. MUL: exponents add (`RC + R8.0 - $81`), then a 32x32 shift-and-add (`$3F12`) over four multiplier bytes. DIV: divisor zero -> `ERR 8`; exponents subtract; 30 restoring-division steps (`$3B72..$3BC3`) build the quotient in RA:RB. Result sign is the XOR of the signs.
* **SQR** (`$3C71`): negative -> `ERR 15`, zero -> 0; otherwise Newton's method `x := (x + a/x)/2`, iterated until the new value equals the previous one exactly (compare routine at `$3CC7` returns 0 / 1 / $81 for equal / greater / less).
* **A^B** (`$3C02`): `EXP(B*LOG|A|)`; a negative base is accepted only when B is an integer (exponent <= $98 and no fractional bits), odd integer powers flip the sign back. This is why `2^3` prints 7.99999.
* **FPMOV helpers** (`$3E69-$3EA9`): copy a 4-byte float between the value stack, the machine stack, an inline constant address and the operand registers. They are the targets of the page-$33 vector table.
* The SIN/COS/ATN/EXP/LOG polynomial kernels (`$3402-$3BFF`) still use the generic labels: each evaluates a series with coefficients from the `$3DC2` table (listed with decimal values in the listing) through the `FpAdd`/`FpMul` wrappers; the argument-reduction steps (mod pi/2 for SIN/COS, mod ln 2 for EXP, exponent split for LOG) were not individually traced.


### 6j. NEW, TRACE, KEY (and why there is no ON)

* **NEW** (`$1A47`): writes the sentinel line `FF FF 03 84 0D` at `$440C`, sets `PROG_END = $4411`, switches FIXED off (`$42BD := $FF`) and FORMAT off (`$42B3 := 0`), resets the DEFINT letter `$42BC := $41`, zeroes `$429D` and clears the screen. It does **not** clear variables: `A=5 : NEW : PRINT A` prints 5. Verified in the emulator: `FIXED(2)` makes `PRINT 1/3` print `.33`, and after `NEW` it prints `.333334` again; `FORMAT(5)` right-justifies `7` in a field and `NEW` cancels it.
* **TRACE n** (`$2E00`): `n<>0` sets bit 6 of R8.1, `0` clears it. The test is in the line header (`$1C0F`): every line executed prints `TR [line]` on its own row before it runs. Observed: `5 TRACE(1)`, `10 PRINT 1`, `20 PRINT 2`, `RUN` gives `TR [10]`, `1`, `TR [20]`, `2`, `TR [65535]` (the end sentinel is traced too). A `TRACE(0)` line is itself traced (`TR [15]`) and is the last line shown. Line 5 is not shown because tracing was off when it started.
* **KEY** (`$163F`): non-blocking. Returns 0 when nothing is pending. Otherwise it clears `$41A3`, sets `$41A5 := 8`, translates through `KeyTranslate` and returns the character code. Polling loop that works: `10 A=KEY` / `20 IF A=0 GOTO 10`. A raw key `$01` returned 1.
* **IF ... THEN <line number>** is not accepted: `IF A=0 THEN 10` stops with `ERR CODE 42` (junk after the statement, `$1C9A`). THEN must be followed by a statement, so use `IF A=0 GOTO 10`. This also explains why RENUMBER leaves `IF...THEN` alone (§6h).
* **ON ... GOTO/GOSUB does not exist.** The keyword table at `$1100` has no `ON` token (statement tokens `$80-$B4`), so multi-way branches need chained `IF`s. `EXIT` (`$AE`, handler `$32D0`) pops the innermost FOR/GOSUB frame; with no frame it gives ERR 10.


### 6i. CPOS, TIME/TIMOUT, SHAPE, LoadFont

* **`CPOS(row,col)`** (`$0F00`) – **row first, column second** (verified: `CPOS(10,23):PRINT CHR$(90);` puts the character at column 23, row 10). Row = arg & `$1F` and, if ≥ 24, minus 24 (`CPOS(39,10)` → row 7); column = arg & `$3F` and, if ≥ 40, minus 40. Exactly two arguments (ERR 29). The position only lasts for output on the same command line.
* **`TIME(n)`** (`$1600`): one argument; the low 24 bits go to `$419E–$41A0` and `$419D` enables the timer; the frame interrupt decrements it each frame; at zero the enable is cleared and `$4298` is set to `$FF`. `TIME(0)` stops it and clears the flag. Unit = video frames.
* **`TIMOUT line`** (`$0EE9`): stores the target line at `$4296/7`. After every statement `StmtPoll` (`$1C64`) tests `$4298`; if set it clears it and runs the target as a **subroutine** (`LineBegin`, like `GOSUB`) – end it with `RETURN` to resume (verified); `END` inside it ends the program. **Verified blind spot:** a line consisting only of `GOTO` itself never returns to `StmtPoll`, so `30 GOTO 30` is never interrupted, whereas `30 A=A+1:GOTO 30`, a `FOR` loop, or a two-line loop is.
* **`SHAPE(code,"hex")`** (`$0A85`): needs 2·9 = 18 hex digits (`$41CA` = 9 bytes per glyph; 8 if EF2 was high at reset); fewer gives ERR 14, extras are ignored, bad syntax ERR 72. It calls `LoadFont` for one glyph.
* **`LoadFont`** (`$0C80`, corrected): in `R8.0` = first character code, `R9.0` = glyph count, `RD` = data. It switches the CDP1869 into character-RAM access (`OUT 5` CMEM bit, `OUT 3` bit 4), points the page-memory address at the hidden cell `$FBC0` (`OUT 6`), and for each glyph line waits for `EF1` (blanking), writes the **character code into `$FBC0`** and then the data byte (ANDed with the mask `$41CB`) into character RAM at `$F400+line`; the code in that cell is what selects the target glyph on real hardware. The glyph slot stride is 16 bytes. Shadows `$41C0`, `$41C3/4` are restored afterwards. (My emulator does not model the char-code selection, so every `SHAPE` lands at `$F400`.)


### 6h. String store, CALL/USR, RENUMBER

* **String assignment** (`StringAssign` `$2FE1`, `StringStore` `$2B6B`): one subscript only (second → ERR 35), `=` required (ERR 34). `StringStore` deletes an existing record by sliding the heap down, then **appends** `[name][index][len][chars][$0D]` at the heap end (ERR 48 if the stack is reached). Verified by dumping the heap: after `A$="X"`, `B$="YY"`, `A$="Q"` the order is `B$` then `A$`; `A$=""` is `41 00 01 0D`; `S$(1)`/`S$(2)` records use the index byte.
* **`CALL(addr[,r8[,ra]])` / `USR(addr[,r8[,ra]])`** (`$2C00`/`$2C03`): machine-code call through the `$42A3` stub, so the routine must return with `SEP R5` (SCRT). 1 argument = address; 2 = also `R8`; 3 = also `RA`; other counts ERR 36; parentheses are mandatory. The result is the 32-bit value `RA:R8` (`USR(20736,300,5)` with a routine of just `D5` = 327980); with fewer than 3 arguments `RA` is stale. `CALL` discards the result. Tested with routines poked into RAM at `$5000`/`$5100`.
* **`RENUMBER n`** (`$221C`): `n` is both first number and step (default 10). Line headers are copied above the heap as an old-number map (ERR 63), numbers rewritten, `GOTO`/`GOSUB` constants fixed up by `ScanProgram` (unknown target → ERR 64), and `<n> COMP BR` reports computed branches that were left alone. **`IF … THEN line` targets are not updated** (verified: `40 IF A=1 THEN 10` keeps `10`).


### 6g. INPUT, DATA/READ, string functions

Verified in the emulator (`probe9.py`-`probe12.py` in the tools zip) and by reading `$26C8`, `$3000`, `$3D00`, `$22D9`, `$240D`, `$2A00`, `$28AF`.

* **INPUT** (`$26C8`, program only, else ERR 17). Prompt syntax is `INPUT "NAME" A$` – the quoted prompt is followed **directly** by the variable (`,` or `;` after it → ERR 21); `?` is appended. Typed numeric input is a full **expression**: `2+3` → 5, a variable name gives its value. Several variables may share a line (`3,4`) or be entered on separate `?` lines; trailing junk (`3 4`) → ERR 19. String input stores the text as typed; typing a string-variable name (`B$`) substitutes its contents, an unknown one → ERR 33. Numeric items run through `InputOneItem` (`$3000`, shared with `READ`: `StLet` resolves the variable, `ExprEval` evaluates the typed text).
* **DATA / READ** (`$3234` / `$3D00`). `DATA` is skipped at run time; `READ` keeps its pointer in `$42B1/2` (`$42B0` = valid flag) and calls `FindData` (`$22D9`), which scans line by line for a line whose **first statement** is `DATA` (`$9B`) – `10 A=1:DATA 5` is not found (ERR 32). Items are full expressions (`DATA 2+3,4*5` → 5, 20) and may continue over several lines; strings must be quoted; `READ` may precede the `DATA` in the listing; running out → ERR 32; text into a numeric variable → ERR 54; `RESTORE` resets the pointer.
* **String evaluation** (`StringEval` `$240D` / `StringExpr` `$2418`): builds the result in the work buffer `$4200` (CR-terminated, 127 chars max, overflow → ERR 54). Terms: `"literal"`, string variable (`FindStringVar` `$309B`; unset → ERR 54), `MID$`, `CHR$(n[,n…])` (one character per argument), `STR$(n)`; `+` concatenates. Numeric/strings mixed (`"A"+5`) → ERR 54.
* **MID$(s,start[,len])** (`$2A00`): `s` must be a string **variable** (`MID$("HELLO",2,3)` → ERR 25); 1-based; `start`=0 or past the end → empty; `len` clipped (`MID$(A$,5,9)` of `HELLO` = `O`).
* **LEN(strvar)** (`$306D`): also variable-only (`LEN("ABC")` → ERR 1). **ASC(s)** gives the first character code (13 for an empty string).
* **FVAL(s)** (`$28E0`): evaluates the string **as a BASIC expression** (tokenises it, then `ExprEval`), and only inside a running program (immediate mode → ERR 17): `"12.5"`→12.5, `"2+3*4"`→14, `"A+1"` with A=10 → 11, `"ABC"` → the value of variable `A`. `FVAL` and `ASC` share one handler; `RF.1` ($E0/$C5) becomes the low byte of the next PC via `PLO R3`.
* **STR$(n)** (`$246E`): prints the number into the work buffer by temporarily redirecting CHOUT to `EditCaptureOut`, so `FIXED` applies. **Observed bug:** the capture advances `RE`, not the buffer pointer `R7`, so anything concatenated *after* `STR$` is lost – `A$="AB"+STR$(12)` is `AB12`, but `A$=STR$(12)+"C"` is empty.


### 6f. PRINT, LET, IF, expressions, LIST, EDIT

Read from the code and checked in the emulator (`probe8.py`).

**Expressions** (`ExprEval` `$1B04`, a linear *continuation-byte cascade*: each operator block pushes `GLO R3`, evaluates an operand, and the operand code returns with `INC R2 / LDX / ADI 3 / PLO R3` into the 3-byte operator call placed right after the `BR`):

| Operator | Routine | Notes |
|---|---|---|
| unary `-` | `OpNeg` `$311A` | `-2^2 = -4` |
| `+` `-` | `OpAdd` `$148F`, `OpSub` `$1CE9` | left to right: `10-4-3 = 3` |
| `*` `/` | `OpMul` `$23EF`, `OpDiv` `$147E` | float → `FpMul/FpDiv`; integer → `IntMul` `$3980` / `IntDiv` `$3A00` |
| `^` | `OpPower` `$3C02` | left associative: `2^3^2 = 64` (printed `63.9998`) |
| `AND` `OR` `XOR` | `OpAnd/OR/XOR` `$1A0A/$1A04/$1A07` | **one precedence level, strictly left to right**: `4 OR 2 AND 1 = 0`; bitwise on integers (`6 AND 3 = 2`, `6 XOR 3 = 5`) |

`NOT(x)` and `MOD(a,b)` are *functions* with parentheses (`NOT(0) = 255`, `NOT(5) = 250`: an 8-bit complement; `MOD(7,3) = 1`), not infix operators. **Relational operators are not part of the expression grammar**: they are parsed inside `IF` only (`PRINT 3<4` → ERR 30, `A=3>2` → ERR 42).

**PRINT** (`$2800`): string items (`$D7 $BA $B9 $CF $ED`), `TAB(n)` (spaces, or **backspaces** when moving left: `PRINT "ABCDEF";TAB(3);"X"` → `ABCXEF`), numeric items via `NumLayout`/`PrintIntstr`. `,` pads to the next 8-column zone (`PRINT "A","B","C"` → `A       B       C`); a trailing `,` or `;` suppresses the newline (R8.1 bit 5); any other token after an item → ERR 30.

**LET** (`$2500`/`AssignVar` `$250A`): numeric variable address = `$4300 + 4·(letter−'A')`; letter+digit names are looked up with `FindVar2` or created on the fly (6-byte record, arrays/strings moved up 6 bytes, ERR 48 if out of memory, ERR 59 for a bad digit constant); a variable is **integer if its letter is below the `DEFINT` letter** (`$42BC`), otherwise float. Called from `INPUT` it only resolves the address.

**IF** (`$2600`): `IF expr relop expr [THEN] target`, relops `> < = <> <= >=` (anything else ERR 16). The difference is computed with `FpSub`/`INT_SUB` and its sign/zero decides. String comparisons work only when the left operand starts with a string *variable*, `MID$`, `STR$` or `CHR$` (a literal on the left gives ERR 9) and only for `=` and `<>` (ERR 47). True → continue in `StmtLoop` (`$1C3D`) after an optional `THEN`; false → skip to the next line (`$1C9E`).

**LIST** (`$1570`): `LIST`, `LIST n`, `LIST n,m` using `ParseLineno`/`LinenoFind`/`LineEndPtr`, then `DetokenizeLine` (`$1700`): line number, then per token: strings re-quoted, `in\` literals, `@hhhh`/`#hh` hex, variables (`$D7` gets a `$`), integer and float constants, **cached `$B4` jump targets printed as the target line number**, keywords/operators from the table at `$1100` (spacing from the flag bits), `REM` text copied raw. `$42AF` is the "separator space needed" flag; `PollBreak` lets BREAK stop a long listing.

**EDIT** (`$1808`, read from the code only): redirects CHOUT to `EditCaptureOut` (`$29EC`) so that `LIST` of the line is captured in `$4200`, restores the vector, shows the text and runs a key loop (cursor-left `$86`, delete/insert, overwrite); the accept key re-tokenises (`TOKENIZE`) and executes the buffer with `ExecStatement`, which re-enters the numbered line.


### 6e. Control flow: FOR/NEXT, GOSUB/RETURN frames

`FOR` and `GOSUB` are **recursive**: each handler stays on the machine stack (`R2`) while the loop body / subroutine runs inside a nested `CALL StmtPoll`/`LineBegin`. `NEXT` and `RETURN` do not jump; they *unwind* the stack (`INC R2` ×3, `R6` := saved link, `SEP R5`) back into the owning handler. Frames below were verified by dumping the stack in the emulator (low → high addresses).

| Construct | Frame |
|---|---|
| `FOR I=1 TO 3` (at `NEXT`) | 3 SCRT links (`R6` = `$1C64`, `$2365`, `$42A2`) · limit (4 B float) · step (4 B) · `R8` type bytes (2 B) · saved `RB` = loop-body pointer (2 B) · variable address (2 B, at `R2+$13`) = 16-byte frame |
| `GOSUB 100` | saved `RB` (return text pointer, 2 B) · `R6` link `$1C64` · older frames |

* `FOR` (`$2300`): only legal inside a running program (else ERR 11); evaluates `var=start` with `AssignVar` (`$250A`), requires `TO` (else ERR 12), evaluates limit and optional `STEP` (default 1), builds the frame, then `CALL StmtPoll` at `$2362`.
* `NEXT` (`$2F00`): finds the variable address and compares it with the frame at `R2+$13` (mismatch/no frame → ERR 26), then unwinds into `$2365`: new value = old + step (`INT_ADD` or `FpAdd`), compare with the limit (`INT_SUB`/`FpSub`) and test the *sign of (limit − value)* against the step sign: continue → `RB` := saved body pointer and back to `$2362`; finished → pop the 16-byte frame and return to `StmtPoll` after the `NEXT`.
* `GOSUB` (`$2F3C`): pushes `RB`, resolves the line (cached `$B4 hh ll` or `EvalIntExpr` + `GotoLineFind`), memory check (ERR 13), `CALL LineBegin`. `RETURN` unwinds to `$2F68`, which restores `RB` and returns to `StmtPoll`.
* `LineBegin` (`$1C08`) stores the line number in `$4288/9`, prints `TR [n]` if TRACE is on, and enters `StmtLoop` (`$1C3D`).
* Consequence (verified): leaving a loop with `GOTO` leaves its frame on the stack. Running `10 FOR I=1 TO 2` / `20 GOTO 10` made `R2` fall from `$B1CE` to `$5525` over a few million instructions (about one 16-byte frame plus links per pass), heading for the program/variable area; unbounded `GOSUB` recursion consumes stack the same way. `EXIT` and `RETURN`/`NEXT` unwinding are the only things that remove frames; the memory checks (ERR 13 in `GOSUB`, ERR 11 in `FOR`) are the only guard.


### 6d. Variables, arrays and strings (heap layout)

Verified by creating variables in the emulator and dumping RAM. Pointers: `PROG_END` (`$4283/4`), `ARRAYS_START` (`$4294/5`, initially `PROG_END+9`, moves up as 2-character variables such as `A1` are created), `ARRAYS_END` (`$4292/3`, = start of the string area) and `HEAP_END` (`$4299/A`); `CLD` sets all three to `PROG_END+9`. `MEM` = `R2` - `HEAP_END`.

```
[program][9 spare bytes][2-char numeric vars][numeric array records][string records]<-HEAP_END
2-char var    : [letter][digit][4-byte float]            A1=9 -> 41 01 84 10 00 00   (6 bytes, from PROG_END+9 to ARRAYS_START)
numeric array : [name][len lo][len hi][ndim][last bound][data..]   len = record length - 3 (16-bit little endian), data = 4-byte floats, 1-based, row-major
scalar string : [name][00][len][chars][$0D]           len = chars+1        A$="HELLO" -> 41 00 06 48 45 4C 4C 4F 0D
string element: [name][index][len][chars][$0D]        one record per assigned element   S$(1)="AB" -> 53 01 03 41 42 0D
```
Examples: `DIM Q(3)` -> `51 0E 00 01 03` (len = $000E) + 12 data bytes (17 bytes); `DIM R(2,3)` -> `52 1A 00 02 03` + 24 data bytes (29 bytes; the descriptor holds the last dimension, `R(1,2)` is data slot 2); `Q(2)=7` -> `83 60 00 00` in the 2nd slot. Numeric scalars `A..Z` are not on the heap (fixed table at `$4300`); names are single letters. A subscript outside the bounds raises error 2; an oversize `DIM` error 3. Multi-dimensional *string* arrays and the exact meaning of the `00` flag byte were not examined.


### 6c. Number output (`PRINT`, `STR$`, `LIST`)

*Algorithm (from the code at `$3900–$3970`, `$3239–$32A6`).* `FpkFormat` scales the float by repeated division by 10.0 (or multiplication by ten) until its exponent byte is in `$9C…$9F` (≈ 9-digit integer), counting the decimal exponent in `R7`; the scaled value is turned into a 32-bit integer and `NumToStr` extracts **10 decimal digits** by repeated `INT_SUB` of the powers of ten at `$3FCC`. Digits, a sign code (`$0B` = `+`, `$0D` = `−`, i.e. ASCII − `$20`) and the exponent are left in `$42C0…` (`$42C0` sign, `$42C1–$42C8` digits, `$42C9` exponent sign code, `$42CA/B` exponent tens/units); **`NumLayout` (`$1FC5`)** formats them: fixed notation when the exponent is < 7 (positive) or ≥ −3 (negative) with **rounding** (+5 carried through the digits) to at most 6 significant digits, otherwise E-format with **truncation**; `FIXED n` (`$42BD`) pads decimals with zeros; it finishes in `NumPadField` (`$3EAC`) for `FORMAT` padding. `PrintIntstr` (`$2FB1`) is the separate plain-integer printer used for line numbers and error codes.

*Observed behaviour (emulator, default settings).*

| Input | Output | Rule |
|---|---|---|
| `999999`, `123456.7`, `0.1`, `.000123` | `999999`, `123457`, `.1`, `.000123` | plain decimal for 10⁻⁴ ≤ \|x\| < 10⁶, ≤ 6 significant digits (rounded), no leading zero below 1, trailing zeros dropped |
| `1000000`, `1E10`, `-1E10` | `.1E+07`, `.1E+11`, `-.1E+11` | otherwise `.dddddd` `E±nn`: mantissa in [0.1, 1) |
| `123456789`, `16777216` | `.123456E+09`, `.167772E+08` | mantissa digits are **truncated** to 6 in E-format |
| `1E-5`, `0.0000012`, `1E-10` | `.1E-04`, `.12E-05`, `.1E-09` | small numbers switch to E-format below 10⁻⁴ |
| `1/3`, `2/3` | `.333334`, `.666667` | float rounding noise from the 23-bit mantissa |
| `FIXED 5` then `1/3`, `1` | `.33333`, `1.00000` | `FIXED n` = n decimals (stored in `$42BD`); `FIXED 0` prints `3.` for 2.5 |
| `FORMAT 8` then `PRINT 42;7` | `      42       7` | `FORMAT n` right-justifies each printed number in n columns (`$42B3`, `NumPadField` `$3EAC`, text buffer `$43E0`); only `PRINT` pads, `FORMAT 0` = off |
| `FORMAT 3` then `PRINT 12345`, `PRINT -12345` | `***`, `-**` | overflow prints n asterisks (a leading `-` is kept) |


### Statement table (token → handler)

| Token | Keyword | Handler |
|---|---|---|
| `$80` | REM | `$31F9` (StRem) |
| `$81` | CLS | `$321E` (StCls) |
| `$82` | NEW | `$1A47` (NEW) |
| `$83` | RUN | `$1F76` (StRun) |
| `$84` | END | `$10CC` (StEnd) |
| `$85` | LET | `$2500` (StLet) |
| `$86` | PRINT | `$2800` (StPrint) |
| `$87` | GOTO | `$312A` (StGoto) |
| `$88` | IF | `$2600` (StIf) |
| `$89` | INPUT | `$26C8` (StInput) |
| `$8A` | LIST | `$1570` (StList) |
| `$8B` | GOSUB | `$2F3C` (StGosub) |
| `$8C` | RETURN | `$2F30` (StReturn) |
| `$8D` | WAIT | `$31D2` (StWait) |
| `$8E` | DIM | `$2100` (StDim) |
| `$8F` | FOR | `$2300` (StFor) |
| `$90` | NEXT | `$2F00` (StNext) |
| `$91` | FIXED | `$2EE7` (StFixed) |
| `$92` | POKE | `$2ABD` (StPoke) |
| `$93` | DEG | `$33FA` (StDeg) |
| `$94` | RAD | `$33FD` (StRad) |
| `$95` | MUSIC | `$41CC` (RAM stub → ROM) |
| `$96` | DEFINT | `$38E4` (StDefint) |
| `$97` | PSAVE | `$1672` (StPsave) |
| `$98` | PLOAD | `$0E00` (StPload) |
| `$99` | DEFUS | `$3EFE` (StDefus) |
| `$9A` | EOP | `$25DA` (StEop) |
| `$9B` | DATA | `$3234` (StData) |
| `$9C` | READ | `$3D00` (StRead) |
| `$9D` | RESTORE | `$25F4` (StRestore) |
| `$9E` | EOD | `$25DD` (StEod) |
| `$9F` | CLD | `$2BE9` (StCld) |
| `$A0` | DSAVE | `$1675` (StDsave) |
| `$A1` | DLOAD | `$0E03` (StDload) |
| `$A2` | TIMOUT | `$0EE9` (StTimout) |
| `$A3` | NOISE | `$41D4` (RAM stub → ROM) |
| `$A4` | SCREEN | `$0BC8` (StScreen) |
| `$A5` | COLOR | `$0BFC` (StColor) |
| `$A6` | CTONE | `$0D63` (StCtone) |
| `$A7` | TRACE | `$2E00` (StTrace) |
| `$A8` | CALL | `$2C00` (StCall) |
| `$A9` | VOLUME | `$0D37` (StVolume) |
| `$AA` | TONE | `$41D0` (RAM stub → ROM) |
| `$AB` | SHAPE | `$0A85` (StShape) |
| `$AC` | DOS | `$0DD9` (StDos) |
| `$AD` | POUT | `$0DD4` (StPout) |
| `$AE` | EXIT | `$32D0` (StExit) |
| `$AF` | TIME | `$1600` (StTime) |
| `$B0` | CPOS | `$0F00` (StCpos) |
| `$B1` | RENUMBER | `$221C` (StRenumber) |
| `$B2` | EDIT | `$1808` (StEdit) |
| `$B3` | FORMAT | `$32F0` (StFormat) |
| `$B4` | TOUT | `$14D4` (StTout) |

### Function / term table (token → handler)

| Token | Name | Handler |
|---|---|---|
| `$D0` | (D0) | `$2D03` (FnHexconst4) |
| `$D1` | NUMVAR | `$2C6A` (FnNumvar) |
| `$D2` | INTCONST | `$2BB8` (FnIntconst) |
| `$D3` | FPCONST | `$2BB8` (FnIntconst) |
| `$D4` | SIN | `$2999` (FnSin) |
| `$D5` | COS | `$299C` (FnCos) |
| `$D6` | ( | `$2DF3` (FnLpar) |
| `$D7` | STRVAR | `$2400` (FnStrvar) |
| `$D8` | ATN | `$299F` (FnAtn) |
| `$D9` | EXP | `$29A2` (FnExp) |
| `$DA` | LOG | `$29A5` (FnLog) |
| `$DB` | SQR | `$29A8` (FnSqr) |
| `$DC` | INT | `$1F00` (FnInt) |
| `$DD` | PEEK | `$30E8` (FnPeek) |
| `$DE` | ABS | `$3FA5` (FnAbs) |
| `$DF` | RND | `$2900` (FnRnd) |
| `$E0` | USR | `$2C03` (FnUsr) |
| `$E1` | INUM | `$2B03` (FnInum) |
| `$E2` | (E2) | `$2D00` (FnHexconst2) |
| `$E3` | FNUM | `$27C1` (FnFnum) |
| `$E4` | ASC | `$28B2` (FnAsc) |
| `$E5` | LEN | `$306D` (FnLen) |
| `$E6` | \ | `$1BCA` (FnBinconst) |
| `$E7` | SGN | `$2A74` (FnSgn) |
| `$E8` | MOD | `$1A80` (FnMod) |
| `$E9` | (E9) | `$15E2` (NopReturn) |
| `$EA` | NOT | `$19ED` (FnNot) |
| `$EB` | PI | `$24E2` (FnPi) |
| `$EC` | FVAL | `$28AF` (FnFval) |
| `$ED` | STR$ | `$246E` (FnStrs) |
| `$EE` | MEM | `$3037` (FnMem) |
| `$EF` | (EF) | `$15E2` (NopReturn) |
| `$F0` | KEY | `$163F` (FnKey) |

## 7. Sound, video, tape, expansion

* **Syntax note:** commands taking arguments use parentheses – `TONE(10,15,4)`, `VOLUME(3)`, `CPOS(5,5)`; without them `ParseArglist` raises error 5. Wrong argument counts: 67 COLOR, 68 SCREEN, 69 CTONE, 70 VOLUME, 71 NOISE, 72 TONE/MUSIC.
* **TONE(freq,range,amp)** / **MUSIC(note,range,amp)** (`$0B11/$0B0B`, via RAM stubs `$41D0/$41CC`): `OUT 4` word = `((freq-1)&$7F)<<8 | ((range-1)<<4 & $70) | amp'` – verified: `TONE(10,15,4)`→`$0964`, `TONE(128,15,8)`→`$7F68`, `MUSIC(3,15,4)`→`$4464`. `MUSIC` takes the divider from the 8-byte table at `$0B4D` (notes 1–7 = C D E F G A B).
* **VOLUME(n)** (`$0D37`): level 1–4 in `$41C9`; amplitudes are scaled `amp' = (amp >> (4-n)) + 1` (0 stays 0).
* **NOISE(range,amp)** (`$0B82`): high byte of the `OUT 5` word `= ((range-1)<<4 & $70) | amp'` – `NOISE(3,8)`→`$2880`.
* **CTONE(n)** (`$0D63`): bit 3 of the `OUT 3` byte; **SCREEN(n)** (`$0BC8`): low 3 bits of the `OUT 3` byte (`SCREEN(2)`→`$E1`, `CTONE(1)`→`$E8`); **COLOR(n)** (`$0BFC`) re-issues `OUT 5` and reloads glyphs; **SHAPE** (`$0A85`) defines a user character from a hex string; **CPOS** (`$0F00`) positions the cursor.
* **BREAK** silences tone and noise (`ToneOut`/`NoiseOut` with zeros) before raising error 0.
* **Tape** (`PSAVE/PLOAD/DSAVE/DLOAD`), reverse-engineered from the bit-level code:
  * *Signal.* Q = cassette out, EF4 = cassette in. `TapeBitOut` (`$14E3`, coroutine on `R8`) sends one **cell**: Q high for *N* loop counts then low for *N*; `N = $0C` for a 0 and `$27` for a 1 (frequency-shift keying; a 1 is 3.25× longer). `TapeBitIn` (`$10D8`) measures the pulse width on EF4 against a threshold (`$1A`) and returns the bit in DF.
  * *Byte frame.* start bit `1`, 8 data bits LSB-first, parity bit (parity count kept in `R7.0`).
  * *Block.* leader of 16 zero cells (192 for the first block of a file), then 256 bytes of the buffer `$4000–$40FF` (`TapeWriteBlock` `$0F72`; `TapeReadBlock` `$1343` stores bytes downward from `$40FF` and sets the error flag on parity failure → `TAPE READ  ERROR`).
  * *Stream layer.* `TapeIoByte` (`$0EAD`) is a byte stream over the block buffer with the counter at `$4262`; `TapePutByte`/`TapeGetByte` (`$0FD2/$0FCF`) are the entry points used by `PSAVE/DSAVE/PLOAD/DLOAD` and by redirected `PRINT` output.
  * *File handling.* `$429D` bit 3 = file open, bit 1 = tape output active. `TapeCloseFile` (`$14B4`) writes end marker `$13` plus `$0280` zero bytes. **`TOUT`** (`$14D4`) ends redirected output: it puts the CHOUT stub address back to `$1406` (screen) and clears the flag. Starting a save while a file is open prints `PREV FILE CLOSED`.
* **POUT/DOS** and the `$41D8/$41DC` hooks call into expansion ROM at `$C000+` (probe `$0DB9`); error 62 when absent.

## 8. Error codes

Columns: code, number of raise sites, raise-site addresses (the byte after `CALL $1076` is the code), and a meaning where it was reproduced in the emulator (blank = only the raise sites are known; check the listing around them).

| Code | Sites | Raise-site addresses | Meaning |
|---|---|---|---|
| 0 | 1 | `0B07` | BREAK key pressed |
| 1 | 1 | `3069` |  |
| 2 | 1 | `2791` | subscript out of range |
| 3 | 1 | `2105` | out of memory (DIM too large) |
| 4 | 1 | `38FB` |  |
| 5 | 2 | `315E` `37EC` | argument out of range / bad argument list |
| 6 | 1 | `30E4` | value out of range (TAB(-1), TIMOUT 99999) |
| 7 | 1 | `1BC0` |  |
| 8 | 3 | `3606` `3A47` `3AA8` | divide by zero / LOG(0) |
| 9 | 1 | `1BA3` | syntax: operand/argument missing |
| 10 | 1 | `32DE` |  |
| 11 | 1 | `230A` | FOR/NEXT mismatch |
| 12 | 1 | `2327` |  |
| 13 | 1 | `2F61` |  |
| 14 | 1 | `2D5C` | bad hex digit |
| 15 | 6 | `2B67` `382A` `39D5` `3BFE` `3C77` `3F60` | overflow / illegal argument |
| 16 | 1 | `268C` |  |
| 17 | 1 | `26CD` | bad numeric input / INPUT outside a program |
| 19 | 1 | `301F` |  |
| 21 | 1 | `250F` | unknown statement / bad LET |
| 22 | 1 | `1E7D` | unterminated string |
| 24 | 1 | `1EEF` |  |
| 25 | 1 | `2A70` | bad string function arguments (MID$) |
| 26 | 1 | `2F38` | NEXT/RETURN without FOR/GOSUB |
| 27 | 1 | `2ED1` |  |
| 28 | 1 | `2DFB` | missing ')' |
| 29 | 3 | `0F07` `1607` `2AC4` | wrong argument count (POKE, CPOS, TIME...) |
| 30 | 1 | `2889` | unexpected token after statement |
| 31 | 1 | `3D4C` |  |
| 32 | 1 | `22F2` |  |
| 33 | 1 | `2E74` |  |
| 34 | 1 | `2FFC` |  |
| 35 | 1 | `3194` |  |
| 36 | 1 | `2C66` |  |
| 37 | 1 | `24DE` |  |
| 38 | 1 | `1BE0` | bad binary literal |
| 39 | 1 | `1D1B` |  |
| 42 | 2 | `16E7` `1C9A` | line-number error (RENUMBER/RESTORE n) |
| 43 | 1 | `1C7C` |  |
| 44 | 1 | `3545` |  |
| 45 | 1 | `356C` |  |
| 46 | 2 | `1FC1` `3150` | line number not found |
| 47 | 1 | `2645` |  |
| 48 | 2 | `255B` `2BB4` |  |
| 49 | 1 | `1AB1` |  |
| 50 | 1 | `0E4E` |  |
| 54 | 1 | `242D` | type mismatch |
| 57 | 1 | `0E12` | tape: wrong file type for PLOAD/DLOAD |
| 58 | 1 | `0E28` | tape: wrong file type for DLOAD |
| 59 | 2 | `2537` `31A4` |  |
| 61 | 1 | `0DF1` |  |
| 62 | 1 | `0DB1` | expansion hardware not present (POUT/DOS) |
| 63 | 1 | `2254` |  |
| 64 | 1 | `22D5` |  |
| 65 | 1 | `31B3` |  |
| 67 | 1 | `0C1E` | COLOR: wrong argument count |
| 68 | 1 | `0BDA` | SCREEN: wrong argument count |
| 69 | 1 | `0D75` | CTONE: wrong argument count |
| 70 | 1 | `0D47` | VOLUME: wrong argument count |
| 71 | 1 | `0B96` | NOISE: wrong argument count |
| 72 | 2 | `0AF6` `0B2C` | TONE/MUSIC: wrong argument count |

## 9. Named routine index

| Address | Name | Callers |
|---|---|---|
| `$0000` | RESET | 2 |
| `$000D` | ConGetcEntry | 2 |
| `$0010` | ConPutcEntry | 2 |
| `$0013` | ResetStage2 | 0 |
| `$0035` | ResetCopyHooks | 2 |
| `$0057` | RamInitImage | 0 |
| `$007B` | ResetInitVideo | 2 |
| `$00BC` | SplashAfterFont1 | 0 |
| `$00D9` | SplashText | 0 |
| `$010B` | VramPutCell | 2 |
| `$0112` | SplashDraw | 0 |
| `$01AD` | SplashWaitKey | 2 |
| `$01AE` | SplashBeepStep | 0 |
| `$01C5` | SplashBeepLoop | 2 |
| `$01F0` | ColdClearScreen | 2 |
| `$0223` | ColdClearRam | 2 |
| `$0258` | ConPutc | 2 |
| `$027C` | ConCtrlDispatch | 2 |
| `$0299` | CtrlCodeTable | 0 |
| `$02A7` | ConPutPrintable | 4 |
| `$02D0` | ConScrollUp | 2 |
| `$0314` | ConDone | 22 |
| `$0322` | ConCr | 6 |
| `$032C` | ConLf | 2 |
| `$0357` | ConLeft | 0 |
| `$0373` | ConRight | 0 |
| `$037D` | ConGetc | 2 |
| `$03CD` | ConLoadState | 0 |
| `$03F3` | ConSaveState | 0 |
| `$041C` | ConUp | 0 |
| `$0441` | ConCls | 0 |
| `$046C` | VramWriteQueued | 0 |
| `$0496` | ISR | 0 |
| `$0561` | IsrBreakKey | 2 |
| `$0571` | KeyTranslate | 4 |
| `$0605` | FontRomLo | 0 |
| `$072E` | FontRom21 | 0 |
| `$0845` | FontRomHi | 0 |
| `$0AFA` | BreakHandler | 2 |
| `$0B25` | ToneArgs | 2 |
| `$0B5E` | ToneOut | 2 |
| `$0B8F` | NoiseArgs | 2 |
| `$0BAA` | NoiseOut | 2 |
| `$0BD3` | ScreenBody | 2 |
| `$0C17` | ColorBody | 2 |
| `$0C80` | LoadFont | 4 |
| `$0D0F` | ScaleAmplitude | 4 |
| `$0D40` | VolumeArgs | 2 |
| `$0D6E` | CtoneArgs | 2 |
| `$0DA2` | ExpansionSlotArg | 0 |
| `$0DA7` | ExpansionEntry | 0 |
| `$0DB9` | ExpansionProbe | 4 |
| `$0DF5` | TapeLoadBegin | 2 |
| `$0EAD` | TapeIoByte | 2 |
| `$0F72` | TapeWriteBlock | 2 |
| `$0FCF` | TapeGetByte | 10 |
| `$0FD2` | TapePutByte | 14 |
| `$0FE2` | TapeGetBody | 0 |
| `$0FEC` | TapePutBody | 0 |
| `$1003` | BasicStart | 0 |
| `$103E` | CmdLoop | 4 |
| `$1052` | CmdReadAndRun | 6 |
| `$1076` | ERROR | 152 |
| `$10CF` | ErrRestoreStack | 2 |
| `$10D8` | TapeBitIn | 2 |
| `$10D9` | TapeBitInResume | 0 |
| `$10EA` | TapeRestoreRegs | 2 |
| `$1100` | KeywordTable | 0 |
| `$1343` | TapeReadBlock | 4 |
| `$13B9` | TapeOpenCheck | 2 |
| `$13E3` | TapeSaveRegs | 4 |
| `$1403` | IoVec1403 | 2 |
| `$1406` | ChoutDefault | 2 |
| `$1409` | ChinDefault | 2 |
| `$143A` | TosClear | 40 |
| `$1445` | PollBreak | 6 |
| `$1451` | ResetHooks | 2 |
| `$1475` | RamStubSrc | 0 |
| `$147E` | OpDiv | 2 |
| `$148F` | OpAdd | 2 |
| `$14A0` | EditCursorLeft | 6 |
| `$14AA` | PutStrvarName | 2 |
| `$14B4` | TapeCloseFile | 4 |
| `$14E3` | TapeBitOut | 0 |
| `$15E2` | NopReturn | 0 |
| `$167D` | PsaveBody | 0 |
| `$1697` | DsaveBody | 0 |
| `$16E2` | TapeStmtEnd | 4 |
| `$16FC` | StoreZeroRfReturn | 0 |
| `$1700` | DetokenizeLine | 4 |
| `$18D0` | InitCtrlCodes | 2 |
| `$18FC` | LineInput | 6 |
| `$1989` | EditBufferOp | 2 |
| `$1A04` | OpOr | 2 |
| `$1A07` | OpXor | 2 |
| `$1A0A` | OpAnd | 2 |
| `$1A47` | NEW | 4 |
| `$1A6C` | NewResetState | 2 |
| `$1AB5` | InitIoVectors | 2 |
| `$1AD7` | TapeBufPut | 2 |
| `$1B00` | ExprClearType | 10 |
| `$1B04` | ExprEval | 14 |
| `$1B9B` | FuncDispatch | 4 |
| `$1C00` | ProgEnterLine | 2 |
| `$1C08` | LineBegin | 6 |
| `$1C3D` | StmtLoop | 6 |
| `$1C64` | StmtPoll | 2 |
| `$1CA4` | KeywordLookup | 2 |
| `$1CE9` | OpSub | 2 |
| `$1CFA` | ExecStatement | 4 |
| `$1D1F` | ProgInsert | 2 |
| `$1D90` | LineEndPtr | 4 |
| `$1DA6` | LinenoFind | 4 |
| `$1DB5` | LoadInt4 | 4 |
| `$1DBA` | LoadInt2 | 2 |
| `$1DBC` | LoadInt2D | 2 |
| `$1DC4` | ParseLineno | 4 |
| `$1DF0` | DtSpace | 4 |
| `$1E00` | ColdStart | 2 |
| `$1E31` | TOKENIZE | 8 |
| `$1EDD` | KeywordPrint | 2 |
| `$1FC5` | NumLayout | 6 |
| `$20ED` | NumEformatPrep | 4 |
| `$2211` | ArgByteCheck | 4 |
| `$2214` | ArgByteCheck2 | 2 |
| `$22D9` | FindData | 2 |
| `$23EF` | OpMul | 2 |
| `$240D` | StringEval | 18 |
| `$2418` | StringExpr | 4 |
| `$250A` | AssignVar | 4 |
| `$2700` | ArrayElemAddr | 4 |
| `$2795` | FindArray | 4 |
| `$27CB` | ToFloat | 14 |
| `$28C5` | AscBody | 0 |
| `$28E0` | FvalBody | 0 |
| `$29EC` | EditCaptureOut | 0 |
| `$2A00` | MidBody | 2 |
| `$2ADC` | SkipTok1 | 6 |
| `$2ADD` | SkipTok2 | 2 |
| `$2ADF` | SkipToken | 6 |
| `$2B00` | EvalNumExpr | 10 |
| `$2B20` | ToInteger | 18 |
| `$2B6B` | StringStore | 6 |
| `$2CD3` | PUTCHAR | 74 |
| `$2D44` | HEXDIGIT | 8 |
| `$2D60` | ScanProgram | 6 |
| `$2D70` | ScanNextToken | 12 |
| `$2DB8` | KeywordMatch | 4 |
| `$2E13` | ScrtCallExit | 2 |
| `$2E14` | ScrtCall | 0 |
| `$2E34` | PrintQuoted | 2 |
| `$2E42` | NEWLINE | 20 |
| `$2E49` | InputString | 2 |
| `$2E90` | FindVar2 | 4 |
| `$2ECC` | CheckNameChar | 4 |
| `$2F78` | FindLine | 6 |
| `$2FB1` | PrintIntstr | 16 |
| `$2FE1` | StringAssign | 4 |
| `$3000` | InputOneItem | 4 |
| `$309B` | FindStringVar | 8 |
| `$30C9` | EvalIntExpr | 8 |
| `$30D2` | EvalIntArg | 18 |
| `$30D5` | PopAddr16 | 6 |
| `$311A` | OpNeg | 2 |
| `$3143` | GotoLineEval | 2 |
| `$3146` | GotoLineFind | 4 |
| `$3154` | ParseArglist | 26 |
| `$3178` | ParseSubscript | 12 |
| `$3198` | ForVarLookup | 4 |
| `$31B7` | PushTrueFalse | 2 |
| `$31B8` | PushBoolSkipTop | 4 |
| `$31BC` | PushBool | 4 |
| `$31C4` | PushOneInt | 2 |
| `$31EA` | ScrtRetExit | 2 |
| `$31EB` | ScrtReturn | 0 |
| `$3200` | PutHexnib | 4 |
| `$320F` | PutHexbyte | 4 |
| `$322B` | PrintInline | 26 |
| `$3239` | NumToStr | 16 |
| `$3247` | NumToStrNeg | 2 |
| `$3301` | RegfileRet | 14 |
| `$3302` | RegfileOp | 0 |
| `$3303` | RegfileOp2 | 0 |
| `$331D` | RdSaveRegs | 0 |
| `$3320` | RdIntAdd | 0 |
| `$3339` | RdIntShl | 0 |
| `$334B` | RdIntNeg | 0 |
| `$3361` | RdIntSub | 0 |
| `$337A` | RdIntShr | 0 |
| `$338E` | RdIntZero | 0 |
| `$339A` | RdIntZext | 0 |
| `$33AF` | RdIntAddByte | 0 |
| `$33C4` | RdVectorTable | 0 |
| `$3402` | FpkSin | 2 |
| `$3405` | FpkCos | 2 |
| `$3500` | NumParse | 4 |
| `$3600` | FpkLog | 2 |
| `$3700` | FpkAtn | 2 |
| `$37E1` | ArgFloat1 | 12 |
| `$37E4` | ArgFloat1Int | 12 |
| `$3801` | FpkExp | 2 |
| `$38C9` | FindLineGe | 4 |
| `$3900` | FpkFormat | 2 |
| `$3980` | IntMul | 12 |
| `$39F7` | FpFlipSign | 8 |
| `$3A00` | IntDiv | 6 |
| `$3A6F` | FpMul | 52 |
| `$3A72` | FpDiv | 20 |
| `$3AD4` | SaveRegsImpl | 2 |
| `$3B00` | FpCallA | 20 |
| `$3B03` | FpCallB | 22 |
| `$3B4D` | FpCallJump | 2 |
| `$3B4E` | FpOpVectors | 0 |
| `$3BC9` | FpShiftStep | 6 |
| `$3BD8` | FpNormalize | 8 |
| `$3C02` | OpPower | 2 |
| `$3C71` | FpkSqr | 2 |
| `$3D6B` | FpSub | 10 |
| `$3D6F` | FpAdd | 54 |
| `$3E69` | FpmovF1 | 2 |
| `$3E6D` | FpmovD9 | 2 |
| `$3E71` | FpmovDc | 2 |
| `$3E77` | FpmovF4 | 2 |
| `$3E7B` | FpmovDf | 2 |
| `$3E81` | FpmovF7 | 2 |
| `$3E8A` | FpmovE2 | 4 |
| `$3E90` | FpmovE5 | 2 |
| `$3E94` | FpmovE8 | 2 |
| `$3E9B` | FpmovCopy4 | 6 |
| `$3EAC` | NumPadField | 2 |
| `$3F4E` | FpPack | 4 |
| `$3F7B` | DeleteLine | 2 |
| `$3FB0` | FpSignOfTop | 2 |
| `$3FB5` | FpAbsSign | 4 |
| `$3FC2` | FpTestSign | 4 |
| `$3FCC` | DecPowersTable | 0 |
| `$3FF4` | PutDigit | 12 |
| `$3FF6` | PutCharBuf | 12 |

## 10. Known gaps / suggestions for further work

* The routine-by-routine comment pass now covers all but a handful of small helpers; the inner polynomial/Newton loops of the FP kernels and `NumLayout`'s rounding loop are commented at the level of intent, not instruction by instruction. Comments marked "?" or phrased loosely (the splash screen sound words, plain `RND`'s float construction, parts of `IntDiv`) are readings of the code, not emulator-verified.
* Exact CDP1869/70 register bit meanings should be confirmed against the datasheet/MAME's `cdp1869` driver.
* The sound formulas are verified, but actual pitch in Hz was not computed (depends on the video clock); tape timing is known in loop counts only (`$0C`/`$27`), not in seconds.
* Names with `?` are guesses; everything else was checked against code or against the emulator.
