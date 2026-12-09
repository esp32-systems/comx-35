# The Library and Applications

The code is in two parts : the library, in source/library, and applications that use it, in source/apps.

The library is made of several parts, but it is built as one CMake library called rp2350pc. An application just links to that and gets everything.

The higher parts of the library are abstracted from the Pico API. It is perfectly possible to use the API in any program that uses the library, but it isn't required. Such a program would not run on the runtime version of course.

## Parts of the Library

These are the current parts. In the runtime the functionality of the low level parts is partly handled by the runtime itself, to provide a functionally equivalent interface at a mid-level. Each has a document in the library directory.

|     Part     | Low  | Purpose                                                      |
| :----------: | ---- | ------------------------------------------------------------ |
|    Common    | Yes  | Provides some common hardware functions and logging facilities. |
|     DVI      | Yes  | DVI output on core 1 : 320 x 240 RGB, drawn a line at a time by the application. |
|     USB      | Yes  | Provides low level HID device interface (e.g. USB packets) and a simple File system on a USB key. |
|    PSRAM     | Yes  | This is the physical hardware interface to the PSRAM Chip (not used by the COMX). |
|   Keyboard   |      | Converts the USB keyboard (US layout, main block only) into a stream of ASCII characters, and the state of each key. CTRL+ALT+ALT GR reboots the board. |
|     HID      |      | The gamepad. |
|    Sound     |      | Plays samples from the application in stereo through PWM audio (SDL in the runtime). |
|   CPU1802    |      | Emulation of the RCA CDP1802 CPU, with memory and I/O defined by the application, and a debugger (F6). |

This library was copied from the Pugputer project, which had a V9958 video chip (VDP), an HD6309 CPU and an OPL3 sound chip in their places ; those have been removed, DVI and Sound changed to take what the application draws and plays, and the CPU1802 added. The COMX-35 itself (its video, sound, keyboard and so on) is the application, source/apps/comx35 : see emulator.md.

## Elements of a Part

Each part of the library, for example source/library/dvi, has two directories.

### include directory

There can be any number of files here, but there are always two, for example dvi_module.h and dvi_module_local.h ; the former is the interface applications use, and the latter is for library internals, say functions, types and structures you do not wish to expose. You can access pico functions in the library but they must be #ifndef RUNTIME/#endif wrapped ; the runtime does not provide virtually any of the SDK functionality.

### src directory

The source files for that part. Any .c, .s or .S file in here (or in a directory below it) is built automatically, so to stop a file being built, rename it (e.g. to .c.x).

Applications normally just include rp2350pc.h (in source/library/include), which includes every part's interface file.

The list of parts is in source/library/CMakeLists.txt (RP2350PC_PARTS). A new part needs adding there, and its interface file adding to rp2350pc.h.

## Applications

An application is a directory in source/apps containing three files ; comx35 is the one here.

### main.c

The application itself ; it can be split into as many C files as you like.

There are three things to note :

1) the main function is not called main() but is called MAINPROGRAM()
2) infinite loops are not while(true) but while (COMAppRunning())
3) routines call COMUpdate() periodically - this updates things that ... need updating, like the USB system, and the SDL 3 implementation of the runtime for development.

Some of these are related to the runtime system, which allows running of these apps on a PC. It uses SDL which is an event driven system, so it has to yield periodically to redraw the display, and infinite loops will make an app unable to close. MAINPROGRAM() exists because there is a wrapper main() in the runtime.

### CMakeLists.txt

The CMake file. It sets up the Pico SDK (from the environment directory), adds the library, and links the application to it :

    add_subdirectory(${ROOTDIR}/library rp2350pc)
    add_executable(comx35 main.c ${APP_SOURCES})
    target_link_libraries(comx35 PUBLIC rp2350pc)

comx35 adds every C file in its app directory (APP_SOURCES), and its include directory. The runtime does the same : it builds the application's top level C files, and any in its app and library directories, with its include directory.

### Makefile

This simplifies building using cmake as it provides the parameters etc. from the environment directory. It has the targets cmake, compile, upload, serial, all and run (see getstarted.md).

### build directory

This is created by cmake for building the application. git ignores it. The runtime version is built in build/emulator.

## Creating an Application

Copy comx35's Makefile and CMakeLists.txt into a new directory in source/apps, and change "comx35" in both to the new name. Then write main.c.

Attention needs to be paid to the first line of the Makefile

`include ../../environment/system.make`

This may need to be changed so that the environment directory can be found, if the application is not in source/apps.

------

Paul Robson 

4 December 2026
