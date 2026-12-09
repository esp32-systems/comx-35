// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      joystick.c
//      Purpose :   The COMX-35's built in joystick, from a USB gamepad.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The joystick on the COMX-35's keyboard is read through the keyboard encoder : its
//      four directions are the cursor keys, and its fire button is SPACE (see
//      documents/emulator.md : this is how the emulator does it). So a gamepad's directions
//      press the cursor keys, and any of its buttons SPACE ; the host's cursor keys and
//      space bar do the same.
//

#include "comx35.h"

/**
 * @brief      The keys the gamepad is pressing.
 *
 * @param      keys  Raw key codes (CDP1871)
 * @param[in]  max   Room for this many (at least 3)
 *
 * @return     How many.
 */
int JOYGetRawKeys(int *keys,int max) {
    HIDGAMEPAD *gp = HIDReadGamepad(0);
    int count = 0;
    if (gp == NULL || !gp->known || max < 3) return 0;
    if (gp->dx < 0) keys[count++] = KEY_RAW_LEFT;
    if (gp->dx > 0) keys[count++] = KEY_RAW_RIGHT;
    if (gp->dy < 0) keys[count++] = KEY_RAW_UP;
    if (gp->dy > 0) keys[count++] = KEY_RAW_DOWN;
    if (gp->a || gp->b || gp->x || gp->y) keys[count++] = KEY_RAW_SPACE;
    return count;
}
