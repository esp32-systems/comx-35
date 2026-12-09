// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      gamepad.c
//      Purpose :   Game controller interface : the first SDL gamepad is sent as a USB report
//                  of the Olimex SNES pad (081F:E401), so it goes through the same driver
//                  as on the board.
//      Date :      4th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include <runtime.h>

static SDL_Gamepad *pad = NULL;

/**
 * @brief      Open the first gamepad, if there is one (and none is open). Called at the
 *             start and when one is plugged in.
 */
void CTLFindControllers(void) {
    if (pad != NULL) return;
    int count;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    if (ids != NULL) {
        if (count > 0) pad = SDL_OpenGamepad(ids[0]);
        SDL_free(ids);
    }
}

/**
 * @brief      A gamepad has gone : close it, and look for another.
 */
void CTLRemoveController(SDL_JoystickID id) {
    if (pad != NULL && SDL_GetGamepadID(pad) == id) {
        SDL_CloseGamepad(pad);pad = NULL;
        CTLFindControllers();
    }
}

/**
 * @brief      Send the gamepad's state, each frame, as the SNES pad's report.
 */
void CTLUpdateController(void) {
    if (pad == NULL) return;
    static uint8_t packet[8];
    const int dead = 16384;
    int dx = SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTX),dy = SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTY);
    bool left = dx < -dead || SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    bool right = dx > dead || SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    bool up = dy < -dead || SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_DPAD_UP);
    bool down = dy > dead || SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    for (int i = 0;i < 8;i++) packet[i] = 0;
    packet[0] = left ? 0x00 : (right ? 0xFF : 0x7F);                                // Byte 0 : X, byte 1 : Y
    packet[1] = up ? 0x00 : (down ? 0xFF : 0x7F);
    if (SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_SOUTH)) packet[5] |= 0x20;     // Byte 5 : A B X Y
    if (SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_EAST))  packet[5] |= 0x40;
    if (SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_WEST))  packet[5] |= 0x10;
    if (SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_NORTH)) packet[5] |= 0x80;
    USBREPORT report = { .type = 'G',.vid = 0x081F,.pid = 0xE401,.data = packet,.length = 8 };
    USBDispatchPacket(&report);
}
