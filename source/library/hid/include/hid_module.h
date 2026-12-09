// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      hid_module.h
//      Purpose :   Gamepad
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
 
#pragma once
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "common_module.h"
#include "usb_module.h"
#include "keyboard_module.h"

typedef struct _GamePad {
    bool        known;                                                              // Set when gamepad has been in receipt of a legal packet.
    int16_t     dx,dy;                                                              // Main control
    bool        a,b,x,y;                                                            // 4 x control buttons.
} HIDGAMEPAD;

void HIDInitialise(void);
APIX HIDGAMEPAD *HIDReadGamepad(uint32_t player);
