// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      generic.c
//      Purpose :   Handle USB Generic Reports (in practice, Gamepads)
//      Date :      4th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include "hid_module.h"
#include "hid_module_local.h"

#define DEVICE(v,p)         ((v)<<8|(p))
#define MAXMONITORPACKETSIZE    (16)                                                // Max size of trackable data packets.

#define min(a,b) (((a) < (b)) ? (a):(b))

static void HIDMonitorDevice(USBREPORT *r);

static uint8_t lastPacket[MAXMONITORPACKETSIZE];                                    // Last data packet received
static uint8_t lastPacketSize;
static bool    acceptedPacket = false;                                              // False when no packet yet received

HIDGAMEPAD gp;                                                                      // Current gamepad status

/**
 * @brief      Handle generic reports
 *
 * @param      r     USB Generic report.
 */
void HIDProcessGenericReport(USBREPORT *r) {

    //HIDMonitorDevice(r);                                                          // When uncommented debug info about byte changes will be on log.

    switch(DEVICE(r->vid,r->pid)) {                                                 // Figure out the device to decode HID

        case DEVICE(0x081F,0xE401):                                                 // This is the SNES look keypad that plugs into the USB.
            HIDGeneric_081f_e401(r);break;
    }
}

/**
 * @brief      Read a gamepad
 *
 * @param[in]  player  Player number (indexed from zero)
 *
 * @return     Address of gamepad structure : known is false if there is no gamepad
 *             (there is no keyboard stand in : the application has the keyboard).
 */
HIDGAMEPAD *HIDReadGamepad(uint32_t player) {
    if (player != 0) return NULL;                                                   // Only 1 gamepad at present
    if (!gp.known) {                                                                // None (yet) : centred, nothing pressed.
        gp.dx = gp.dy = 0;gp.a = gp.b = gp.x = gp.y = false;
    }
    return &gp;
}

/**
 * @brief      Debugger / Packet analysis of input data from generic device.
 *
 * @param      r     USB Report
 */
static void HIDMonitorDevice(USBREPORT *r) {
    if (acceptedPacket) {                                                           // Need something to compare against.
        int compSize = min(r->length,min(lastPacketSize,MAXMONITORPACKETSIZE));     // How much data to compare.
        for (int i = 0;i < compSize;i++) {                                          // Scan for changed data.
            if (r->data[i] != lastPacket[i]) {
                LOG("ID:%04x:%04x Offset:%d Was:$%02x [%08b] Now:$%02x [%08b]",r->vid,r->pid,i,lastPacket[i],lastPacket[i],r->data[i],r->data[i]);
            }
        }
    }
    lastPacketSize = min(r->length,MAXMONITORPACKETSIZE);                           // Update the last packet record, so we can compare it :)
    acceptedPacket = true; 
    for (int i = 0;i < lastPacketSize;i++) {
        lastPacket[i] = r->data[i];
    }
}

