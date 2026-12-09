// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      usb_module_local.h
//      Purpose :   USB code common header files.
//      Date :      4th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#ifndef RUNTIME
#include "pico/stdlib.h"
#include "hardware/watchdog.h"
#include "bsp/board_api.h"
#include <ff.h>
#include "tusb.h"
#include "diskio.h"
#endif

#define CHECKFSAVAILABLE() if (!USBIsFileSystemAvailable()) return FSERR_STORAGE    // Wait FS, error if times out.

#define INPUSBKEY_TIMEOUT   (10*1000)                                               // USB Key timeout, in ms.
#define USBHANDLERCOUNT     (4)                                                     // Max # report handlers supported
#define USB_SETTLE_MIN      (2000)                                                  // USBWaitForDevices() : at least this long (ms) after
#define USB_SETTLE_QUIET    (2000)                                                  // USBInitialise(), and this long with no mounts or
#define USB_SETTLE_MAX      (8000)                                                  // unmounts, but no longer than this.

void USBHIDAppTask(void);
void USBDispatchReport(uint8_t type,uint16_t vid, uint16_t pid, uint8_t *report, uint16_t len);
int32_t FSGetValidateHandle(int32_t handle, bool isDirectory,void **fsObjectPtr);
void USBUpdate(void);

void FSInitialise(void);
bool FSProcessFileName(char **pFileName);
int32_t FSAllocateRecord(bool isDirectory);
void FSFreeRecord(int32_t handle);
char *FSCDMapCurrentName(char *name);

#ifndef RUNTIME
int32_t FSMapErrorCode(FRESULT res);
#endif

#define USE_BLINK_FEEDBACK
#define BLINK_LED_PIN     25                                                        // Blinked during USB boot. 


