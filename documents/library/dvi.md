# DVI Interface

## Required Modules

- Common module

## Purpose

This is the low level driver for DVI output. It shows 320 x 240 pixels at 640 x 480, 60Hz, using core 1. What is shown is drawn a line at a time by a function the application gives it.

## Usage Notes

DVIInitialise() sets up the DVI system on core 1 and returns (it sets the system clock, so call it first).

DVISetLineRenderer(function) sets what draws the display. Before each line, core 1 calls function(line,rgb), line 0-239, which fills rgb with 320 RGB555 colours (blue in bits 0-4, green 5-9, red 10-14) and returns true. If there is no renderer (NULL) the display is black. The COMX's is VISRenderLine() (apps/comx35/app/vis_video.c).

DVISetLineOverride(function) lets something else draw instead : the debugger uses it. It is called first ; if it returns true its line is shown, if false the renderer's.

Both run on core 1, so they must be in RAM (KEEPINRAM), as must anything they read, and have the time of a line (below).

DVIRenderLine(line,rgb) draws a line as core 1 does (the override, else the renderer, else black). The runtime draws its window with it, so the display looks the same.

DVISetDisplayArea(x,y,width,height) says which part of the 320 x 240 matters. The runtime's window shows only that part (and is resized to fit it) ; on the board it does nothing. The COMX sets it to its picture, 240 x 216 (PAL) or 240 x 192 (NTSC), with a 6 pixel border round it.

DVIGetLateScanlines() returns the number of lines that core 1 did not have ready in time (libdvi shows these as red). It should stay at 0.

## How it works

The display is 240 lines, and libdvi shows each line twice (DVI_VERTICAL_REPEAT is 2), so core 1 has the time of two DVI lines, about 16,000 cycles, to make each one. There are 8 TMDS line buffers (DVI_N_TMDS_BUFFERS in source/library/CMakeLists.txt), so core 1 can get several lines ahead.

Each pixel is shown twice (640 DVI pixels), so it is a pair of TMDS symbols for each channel. There are 32 levels (5 bits) a channel ; each pair, from a table of 32, is DC balanced on its own, so any pairs can follow each other, and its two values average to within 1 (of 255) of the exact level. Encoding is one table lookup a pixel for each channel.

The drawing code runs from RAM, so core 1 does not wait for flash while core 0 runs from it.

## Revision

Written by Paul Robson, last revised 9 December 2026 (for the COMX-35 : the line renderer replaces the V9958).
