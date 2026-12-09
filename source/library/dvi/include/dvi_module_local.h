// *******************************************************************************************
// *******************************************************************************************
//
//      Name :       dvi_module_local.h
//      Purpose :    DVI Module external
//      Date :       4th December 2026
//      Author :     Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/clocks.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "hardware/gpio.h"
#include "hardware/vreg.h"

#include "dvi.h"
#include "dvi_serialiser.h"
#include "common_dvi_pin_configs.h"

//
//      PicoDVI Configuration
//
#define VREG_VSEL VREG_VOLTAGE_1_20
#define DVI_TIMING dvi_timing_640x480p_60hz

#define FRAME_WIDTH 640                                                             // Size of the DVI signal (DVI_TIMING), not of any
#define FRAME_HEIGHT 480                                                            // mode : every mode is scaled/placed in this.


extern struct dvi_inst dvi0;

void __not_in_flash("main") dvi_core1_main();