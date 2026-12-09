# Getting Started

The picture below shows the basic set up. There is no sound or microphone connections, and the SD Card is not currently implemented

Along the top, there is a data/power connection and a DVI/HDMI connector. 

If you want to load a file onto the board using UF2 files (boot mode) by holding boot and pressing and releasing reset, then releasing boot, you need a data connection connected into the USB-C connector on the left hand side of the board beneath the switch.

The slide switch is the main power, this position (e.g. towards the USB hubs) is on.

You can see 4 USB devices plugged into the hub, a Sandisk USB key, a keyboard, and a USB mouse (the COMX emulator does not use a mouse). The spare slot is for a game controller, the COMX's joystick. Currently only the Olimex type SNES controller is supported, though it isn't difficult to add others.

There are two groups of three wires. Neither are actually required to run any code or develop anything. On the left is the connection to a Pico based debugger, on the right the connection to the serial port.

<img src="./assets/wiring.jpg" alt="wiring" style="zoom: 33%;" />

## Power

There are 2 USB C sockets on the board, you can see these in the two images.  The one above has the USB cable plugged into the socket near the HDMI connector. This is for running and uploading via the debug pins.

The other one (the below picture) is plugged into the programming socket between the slide switch and the USB, this one is required for "Reset/Boot" uploading via UF2.

On my hardware it has to be set up as above (e.g. power near HDMI) or the USB times out on start up. 

I have changed the usage since this picture was taken ; I have magnetic data connectors that plug into the 2 USB C ports which make switching backwards and forwards much easier (and does not stress the sockets). 

## Debugging

The board is set up for debugging. There are two connectors from the 'standard debug device' (the little 1" square box). On the right, there are three connections to the USB serial port. On the left, the debug connector. 

The picture below is the same image with the connectors removed so you can see the colouring of the plugs in the connectors, my debugger is sold by "Pi Hut" in the UK, so I don't know if the colours are standard.

The RP2350PC does not come with the pins soldered in to the connector nearest the toggle switch (or my prototype didn't) so you may have to solder in 3 x 0.1" pins to make this connection.

<img src="./assets/Connections to RP2350PC.jpg" alt="Connections to RP2350PC" style="zoom: 33%;" />

## Setting up the Toolchain

You need a C compiler for the RP2350. The Pico SDK and PicoDVI do not need installing ; they are downloaded automatically the first time you build (see README.md). This needs git and an internet connection.

ARM uses the same compiler as the RP2040.

For RISC-V on Debian or Ubuntu, install the distribution packages :

   sudo apt install gcc-riscv64-unknown-elf libstdc++-riscv64-unknown-elf

Both are needed : the Pico SDK compiles some C++ even when the application is all C. pico.linux.make is set up for these (PICO_TOOLCHAIN_PATH=/usr, PICO_GCC_TRIPLE=riscv64-unknown-elf ; the SDK does not look for the riscv64 name by itself). Every application builds with them (gcc 15.3, December 2026).

Alternatively, the CORE-V RISC-V compiler is here https://embecosm.com/downloads/tool-chain-downloads/#corev and the usage is described here https://www.cnx-software.com/2024/08/31/using-risc-v-cores-on-the-raspberry-pi-pico-2-board-and-rp2350-mcu-from-blinking-an-led-to-building-linux/ . I used the Ubuntu 22.04 one which works fine on Arch Linux. I just downloaded it and extracted it somewhere ; the lines to use it are commented out in pico.linux.make.

Whichever compiler you use, run *make cmake* in the application (or *make clean build* at the top level) after changing it, as the compiler is fixed when CMake configures.

Which processor to build for (TARGET=ARM or TARGET=RISCV) and the location of the compilers are set in pico.linux.make and pico.macOS.make (thanks to Giovanni who wrote and tested this) in the source/environment directory. 

There is a pico.Windows.make for MSYS2 on Windows, but only the runtime has been set up for Windows (see Runtime on Windows below) ; its board settings (compiler location, serial port, upload) are a guess, and fixes would be much appreciated.

## Using the ToolChain

It is fairly easy to put the board into upload mode ; move the USB connector to the one next to the slide switch, and put your finger on the outermost of the two buttons (Boot) and rock on and off the reset button.

There are UF2s for 'blinky', which just flashes the green LED for ever, in the source/prebuilt directory, for both ARM and RISCV. This is the quickest way to check the board is working.

OpenOcd is also required if you are going to upload via the debugger rather than rebooting and file copying which is okay occasionally but a bit annoying to do all the time.  This is the one downloadable from the raspberry pi site which has been customised. 

If you are uploading from the debugger you have to have previously booted it using a UF2 and the file system using the core processor you want to use - so to switch from ARM to RISCV you have to upload a RISCV built UF2 manually - you can't simply change, recompile and upload over debugger, it will crash.

## Code

This is a brief description of how the code is organised. There is a fuller description in modules.md.

## Library and Applications

The code is divided into a library and applications. The library (source/library) is made of several parts, from the low level hardware (DVI, USB, PSRAM) up to input handling and the CDP1802 CPU, but it is built as a single library. Applications go in source/apps ; comx35, the COMX-35 emulator, is the one here (see emulator.md).

Each application is built using cmake. Its Makefile has several options 

- make cmake : this rebuilds the Make structure so you can actually build it
- make compile : this compiles the code
- make upload : this uploads it to the board using openocd
- make serial : this starts the serial TTY program picocom to see what's coming off the board, there are many options for this.
- make all : does compile upload serial to run a program
- make run : compiles the application for the runtime and runs it on the PC

PWM audio works, playing the COMX's CDP1869 sound (see library/sound.md) ; there is nothing for the Codec chip yet.

### Runtime

The runtime is a PC/SDL based version of the low level parts of the library (e.g. common, dvi and usb) so that programs can be developed without having to upload all the time. It is not an emulator of the board, but it runs the application's code with the same display, keyboard, gamepad, sound and files, which is good for fast testing (the COMX emulator times itself, so it runs at the COMX's speed in both). Run it with *make run* in the application's directory ; *make run ARGS="..."* passes options to the application. It needs the SDL 3 development files (e.g. the libsdl3-dev package on Debian/Ubuntu, sdl3 on Arch, or sdl3 from Homebrew on macOS).

### Runtime on Windows

The runtime builds on Windows with MSYS2, which provides make, gcc, CMake and SDL 3. This has been checked by compiling it for Windows on Linux, but not yet run on a Windows PC, so please report what goes wrong.

1. Install MSYS2 from https://www.msys2.org

2. Open the **MSYS2 UCRT64** shell from the Start menu (not the plain MSYS2 one : the UCRT64 compiler is the one that has everything the runtime uses). Install the tools :

   ```
   pacman -Syu
   pacman -S make git python mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-sdl3
   ```

   (pacman -Syu may close the shell to finish updating ; if so open it again and run it a second time.)

3. Get the source, in that shell :

   ```
   git clone <this repository>
   cd comx-35/source/apps/comx35
   ```

   Your Windows drives are at /c, /d and so on, so C:\Users\you\code is /c/Users/you/code.

4. Run it with *make run*, as on Linux. The makefiles see Windows and use pico.Windows.make and common.Windows.make ; *make run* gives CMake Windows paths (via cygpath) and the MSYS makefiles.

Always build from the UCRT64 shell : make, cmake or gcc from anywhere else (cmd, PowerShell, another MinGW) won't find the right compiler or SDL 3. If CMake was first run from somewhere else, delete the application's build/emulator directory and run *make run* again.

Files the program reads and writes are in source/runtime/storage, as on Linux (a link to the software directory : on Windows, git may make it a small text file, in which case make storage a directory and copy the .comx files into it) ; names use \ on Windows (BACKSLASH=1), which the runtime does for you.

------

Paul Robson

4 December 2026