// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx_keyboard.c
//      Purpose :   The CDP1871 keyboard encoder, the joystick, and typing.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The CDP1871 scans the keys. When one goes down it gives its code and asserts DA (EF3) ; INP 3 reads the code and
//      clears DA. RPT (EF2, once the machine has started) is asserted while the key is held. Only one is seen at a time :
//      another is ignored until it is up.
//
//      The code is the key's place, changed by SHIFT and CTRL ; the ROM makes it a character with the table at $057D. Here
//      a character from the PC's keyboard (US layout) is made the code that gives it, using that table, so each key gives
//      the character on it. The COMX gives capitals without SHIFT, and small letters with it : so do the letters here.
//
//          RETURN (CR), ESC or END (ESC, which stops a program), the cursor keys, BACKSPACE or DELETE (DEL), CTRL and a
//          letter (the control codes)
//
//      The joystick is wired across the cursor keys, with fire on the space bar (documents/limits.md), so a gamepad
//      presses those. The interrupt routine reads the keyboard once a frame, so it is updated once a frame.
//

#include <ctype.h>
#include "comx_local.h"
#include "usb_keycodes.h"

#define KEY_TABLE       (0x057D)                                                    // ROM : code -> character
#define RAW_CR          (0x80)                                                      // Codes of the other keys
#define RAW_ESC         (0x81)
#define RAW_UP          (0x82)
#define RAW_RIGHT       (0x83)
#define RAW_LEFT        (0x84)
#define RAW_DOWN        (0x85)
#define RAW_DEL         (0x86)
#define RAW_SPACE       (0x5F)                                                      // ($7F is a space to BASIC too, but games look for this)
#define MAX_HELD        (8)
#define TYPE_SIZE       (4096)
#define PATIENCE        (100)                                                       // Frames before typing gives up on a key being taken

static int16_t rawCode[256];                                                        // Character -> code, -1 none
static int current = -1;                                                            // The key held : its code, -1 none
static uint8_t latched;                                                             // What INP 3 gives
static bool dataAvailable;                                                          // DA
static bool waitForUp = false;                                                      // The menu's keys are still down

static char typing[TYPE_SIZE];
static int typePosition,typeLength;
static enum { TYPE_NEXT,TYPE_HELD,TYPE_RELEASED } typeState;
static int typeTimer;

static uint8_t heldButtons;                                                         // control.py's joystick
static int heldFrames;                                                              // For how long, 0 until changed

void COMXKeyboardWait(void) { waitForUp = true; }
void COMXHoldJoystick(uint8_t buttons,int frames) { heldButtons = buttons;heldFrames = frames; }

/**
 * @brief      Reset : no key, nothing typing. The codes come from the ROM's table.
 */
void KBCReset(void) {
    for (int i = 0;i < 256;i++) rawCode[i] = -1;
    for (int raw = 0x7F;raw >= 0;raw--) {                                           // $60-$7F (no SHIFT) first.
        const uint8_t c = comxROM[KEY_TABLE + raw];
        if (rawCode[c] < 0) rawCode[c] = raw;
    }
    rawCode['\r'] = rawCode['\n'] = RAW_CR;
    rawCode[0x1B] = RAW_ESC;
    rawCode[' '] = RAW_SPACE;
    current = -1;latched = 0;dataAvailable = false;
    typeLength = typePosition = 0;typeState = TYPE_NEXT;typeTimer = 0;
}

// *******************************************************************************************
//
//                                          The keys held
//
// *******************************************************************************************

/**
 * @brief      The codes of the keys the joystick is pressing.
 */
static int _Joystick(int *keys) {
    uint8_t buttons = heldButtons;
    if (heldFrames > 0 && --heldFrames == 0) heldButtons = 0;
    const HIDGAMEPAD *g = HIDReadGamepad(0);
    if (g != NULL && g->connected) {                                                // (Not the keyboard's letters)
        if (g->dy < 0) buttons |= 0x01;
        if (g->dy > 0) buttons |= 0x02;
        if (g->dx < 0) buttons |= 0x04;
        if (g->dx > 0) buttons |= 0x08;
        if (g->a || g->b || g->x || g->y) buttons |= 0x10;
    }
    static const uint8_t codes[5] = { RAW_UP,RAW_DOWN,RAW_LEFT,RAW_RIGHT,RAW_SPACE };
    int n = 0;
    for (int i = 0;i < 5;i++) if (buttons & (1 << i)) keys[n++] = codes[i];
    return n;
}

/**
 * @brief      The code of a key on the PC's keyboard, -1 if the COMX has none for it.
 */
static int _Code(int usb,bool shift,bool ctrl) {
    static const char plain[]   = "abcdefghijklmnopqrstuvwxyz1234567890\r\033\b\t -=[]\\#;'`,./";
    static const char shifted[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\r\033\b\t _+{}|~:\"~<>?";
    uint8_t c = (shift ? shifted : plain)[usb - KEY_A];
    if (ctrl && isalpha(c)) return toupper(c) & 0x1F;
    if (isalpha(c)) c ^= 0x20;
    return rawCode[c];
}

/**
 * @brief      The codes of the keys held.
 *
 * @return     How many.
 */
static int _Held(int *keys) {
    static const struct { uint8_t usb,raw; } special[] = {
        { KEY_ENTER,RAW_CR },{ KEY_KPENTER,RAW_CR },{ KEY_ESC,RAW_ESC },{ KEY_END,RAW_ESC },
        { KEY_UP,RAW_UP },{ KEY_DOWN,RAW_DOWN },{ KEY_LEFT,RAW_LEFT },{ KEY_RIGHT,RAW_RIGHT },
        { KEY_BACKSPACE,RAW_DEL },{ KEY_DELETE,RAW_DEL }
    };
    if (waitForUp) {
        waitForUp = false;
        for (int u = 4;u < 256;u++) waitForUp |= KBDIsUSBKeyDown(u);
        if (waitForUp) return 0;
    }
    int count = _Joystick(keys);
    for (unsigned i = 0;i < sizeof(special) / sizeof(special[0]) && count < MAX_HELD;i++) {
        if (KBDIsUSBKeyDown(special[i].usb)) keys[count++] = special[i].raw;
    }
    const bool shift = KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
    const bool ctrl = KBDIsUSBKeyDown(KEY_LEFTCTRL) || KBDIsUSBKeyDown(KEY_RIGHTCTRL);
    for (int usb = KEY_A;usb <= KEY_SLASH && count < MAX_HELD;usb++) {
        if ((usb >= KEY_ENTER && usb <= KEY_TAB) || !KBDIsUSBKeyDown(usb)) continue;
        const int raw = _Code(usb,shift,ctrl);
        if (raw >= 0) keys[count++] = raw;
    }
    return count;
}

// *******************************************************************************************
//
//                                              Typing
//
// *******************************************************************************************

/**
 * @brief      Type some text, now. \\n is RETURN.
 */
void KBCType(const char *text) {
    if (typePosition == typeLength) typePosition = typeLength = 0;
    while (*text != '\0' && typeLength < TYPE_SIZE) typing[typeLength++] = *text++;
}

int KBCTyping(void) { return typeLength - typePosition; }

static void _Press(int raw) {
    current = raw;latched = raw;dataAvailable = true;
}

/**
 * @brief      A character is held until it is read, then let go for a frame. The next isn't pressed until the ROM
 *             has taken the last.
 */
static void _Type(void) {
    switch (typeState) {
        case TYPE_NEXT:
            if (comxRAM[KEY_LATCH - COMX_RAM_START] != 0 && typeTimer++ < PATIENCE) return;
            while (typePosition < typeLength) {
                const int raw = rawCode[(uint8_t)typing[typePosition]];
                if (raw >= 0) { _Press(raw);typeState = TYPE_HELD;typeTimer = 0;return; }
                typePosition++;                                                     // (There is no key for it.)
            }
            break;
        case TYPE_HELD:
            if (dataAvailable && ++typeTimer <= PATIENCE) return;
            current = -1;typeState = TYPE_RELEASED;
            break;
        case TYPE_RELEASED:
            typePosition++;typeState = TYPE_NEXT;typeTimer = 0;
            break;
    }
}

/**
 * @brief      Once a frame : what is being typed, or the keys held.
 */
void KBCUpdate(void) {
    if (KBCTyping() > 0) { _Type();return; }
    int keys[MAX_HELD + 5];
    const int count = _Held(keys);
    for (int i = 0;i < count;i++) if (keys[i] == current) return;                   // The one held still is : the others wait.
    if (count == 0) current = -1; else _Press(keys[0]);
}

// *******************************************************************************************
//
//                                      What the machine sees
//
// *******************************************************************************************

uint8_t KBCRead(void) {
    if (dataAvailable) TRAPKeyRead();
    dataAvailable = false;
    return latched;
}

bool KBCDataAvailable(void) { return dataAvailable; }
bool KBCRepeat(void) { return current >= 0; }
