// *******************************************************************************************
// *******************************************************************************************
//
//      Name :       dvi_module.h
//      Purpose :    DVI Module external
//      Date :       4th December 2026
//      Author :     Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <ctype.h>
#include <common_module.h>

//
//      The DVI output is 640x480, 60Hz, shown as 320 x 240 pixels (each pixel is two DVI
//      pixels wide and two lines high). What is shown is drawn a line at a time by a line
//      renderer, which fills 320 RGB555 colours (blue in bits 0-4, green 5-9, red 10-14).
//
#define DVI_WIDTH       (320)                                                       // Pixels a line
#define DVI_HEIGHT      (240)                                                       // Lines

typedef bool (*DVILINERENDERER)(int line,uint16_t *rgb);                            // Draws a line (320 RGB555), true if it did.

void DVIInitialise(void);                                                           // Start the display on core 1.
APIX uint32_t DVIGetLateScanlines(void);                                            // Lines not ready in time (should be 0)
void DVISetLineRenderer(DVILINERENDERER renderer);                                  // What draws the display (in RAM).
void DVISetLineOverride(DVILINERENDERER override);                                  // Draws instead of it when it returns
                                                                                    // true (the debugger ; in RAM).
void DVISetDisplayArea(int x,int y,int width,int height);                           // The part of the 320 x 240 that matters :
                                                                                    // the runtime's window shows only it.
bool DVIRenderLine(int line,uint16_t *rgb);                                         // Draw a line (override, then renderer,
                                                                                    // else black) : the runtime uses this.
