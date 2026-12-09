// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      hid.c
//      Purpose :   Gamepad USB reports
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include "hid_module.h"
#include "hid_module_local.h"

/**
 * @brief      Handle USB HID reports, send to the appropriate code.
 *
 * @param      r     USB HID report
 *
 * @return     False as we don't consume them.
 */
static bool _HIDReportHandler(USBREPORT *r) {
    switch(r->type) {
        case 'G':
            HIDProcessGenericReport(r);break;
    }
    return false;
}

/**
 * @brief      Start the gamepad, and the keyboard.
 */
void HIDInitialise(void) {
    static bool isInitialised = false;                                              // Only initialise once.
    if (isInitialised) return;
    isInitialised = true;
    gp.known = false;                                                               // Not recognised a gamepad packet.
    KBDInitialise();                                                                // Keyboard, USB and common.
    USBInstallHandler(_HIDReportHandler);                                           // Add a handler for USB HID reports.
}
