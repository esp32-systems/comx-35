# Limits

What isn't emulated, or isn't exactly.

## Not done

- **The cassette.** `PLOAD`, `PSAVE`, `DLOAD` and `DSAVE` with a name use files instead. Without one they wait for a tape that never comes : ESC stops them.
- **The expansion box**, and what goes in it : disks, printers, the 80 column card, more memory, the joystick card. `$C000` to `$F3FF` reads `$FF`, and a command that needs a card gives `ERR CODE 62`, as a COMX without one does.
- **F&M BASIC**, which was such a card. Programs saved by it (type 6) load, but what they use of it isn't there.

## The machine

- **Refreshing the memory** takes a little of the CPU's time on a COMX. It doesn't here, so it is a few percent faster.
- **The picture is made a line at a time**, so a program that changes the colours in the middle of a line isn't shown as it would be.
- **The CPU can use the video memory at any time.** On a COMX it has to wait until the display is off.
- **The CPU can read the page memory.** The data sheet suggests that it can't.
- **The joystick's wiring** isn't in any document that was found. It is taken to be across the cursor keys, with fire on the space bar.
- **How loud the sound is**, against a real one, is a guess. Tones above 88kHz are silent.
- **An NTSC COMX's pixels** are drawn the shape of a PAL one's, which is a little too wide.
- **It hasn't been compared with a real COMX.**

## The emulator

- **Starting up is flat out** if there is a program to load or text to type. By itself, it plays its tune.
- **Keys** are as on a US keyboard.
- **When it is late**, it doesn't draw every frame.
