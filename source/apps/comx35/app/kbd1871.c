// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      kbd1871.c
//      Purpose :   CDP1871 keyboard encoder : the host's keyboard (and the joystick), and
//                  typing text in.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The CDP1871 scans the key matrix. When a key goes down it puts its code on its
//      outputs and asserts DA (Data Available, EF3) ; INP 3 reads the code and clears DA.
//      RPT (EF2, once the machine is running) is asserted while the key is still held. Only
//      one key is seen at a time : another is ignored until it is released (N key lockout).
//
//      The code is the key's place in the matrix, changed by SHIFT and CTRL ; the ROM turns
//      it into a character with the table at $057D. Here, a character from the host is
//      turned back into the code that gives it, using that table : so each key gives the
//      character on it (US layout), whatever key that is on the COMX. The COMX gives
//      capitals without SHIFT, and small letters with it : so do the letter keys here.
//
//      Keys :  RETURN (CR), ESC or END (ESC/BREAK), cursor keys, BACKSPACE or DELETE (DEL),
//              CTRL and a letter (the control codes).
//
//      The interrupt routine reads the keyboard once a frame, so it is updated once a frame.
//

#include "comx35.h"
#include "usb_keycodes.h"

#define KEY_TABLE       (0x057D)                                                    // ROM : raw code -> character
#define KEY_LATCH       (0x41A3)                                                    // ROM : the key read, 0 when taken
#define MAX_HELD        (8)

static int16_t charToRaw[256];                                                      // Character -> raw code, -1 none
static int current = -1;                                                            // The key held, its raw code, -1 none
static uint8_t latched;                                                             // What INP 3 gives
static bool dataAvailable;                                                          // DA

static char typeBuffer[256];                                                        // Text being typed in
static int typePosition,typeLength;
static int typeState,typeTimer;                                                     // 0 next, 1 held, 2 released

/**
 * @brief      Reset : no key, nothing typing. The character table is made from the ROM.
 */
void KBDCReset(void) {
    for (int i = 0;i < 256;i++) charToRaw[i] = -1;
    for (int raw = 0x7F;raw >= 0;raw--) {                                           // $60-$7F (no SHIFT) first.
        uint8_t c = comxROM[KEY_TABLE + raw];
        if (charToRaw[c] < 0) charToRaw[c] = raw;
    }
    charToRaw['\r'] = KEY_RAW_CR;
    charToRaw[0x1B] = KEY_RAW_ESC;
    current = -1;latched = 0;dataAvailable = false;
    typeLength = typePosition = 0;typeState = 0;
}

/**
 * @brief      The raw code that gives a character.
 *
 * @return     Code, -1 if none does.
 */
int KBDCCharacterToRaw(uint8_t c) {
    return charToRaw[c];
}

/**
 * @brief      The raw codes of the keys held on the host's keyboard (and the joystick).
 *
 * @return     How many.
 */
static int KBDCHeldKeys(int *keys) {
    int count = 0;
    static const struct { uint8_t usb;uint8_t raw; } special[] = {
        { KEY_ENTER,KEY_RAW_CR },{ KEY_KPENTER,KEY_RAW_CR },{ KEY_ESC,KEY_RAW_ESC },{ KEY_END,KEY_RAW_ESC },
        { KEY_UP,KEY_RAW_UP },{ KEY_DOWN,KEY_RAW_DOWN },{ KEY_LEFT,KEY_RAW_LEFT },{ KEY_RIGHT,KEY_RAW_RIGHT },
        { KEY_BACKSPACE,KEY_RAW_DEL },{ KEY_DELETE,KEY_RAW_DEL }
    };
    for (unsigned i = 0;i < sizeof(special)/sizeof(special[0]) && count < MAX_HELD;i++) {
        if (KBDIsUSBKeyDown(special[i].usb)) keys[count++] = special[i].raw;
    }
    bool shift = KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
    bool ctrl = KBDIsUSBKeyDown(KEY_LEFTCTRL) || KBDIsUSBKeyDown(KEY_RIGHTCTRL);
    for (int usb = KEY_A;usb <= KEY_102ND && count < MAX_HELD;usb++) {
        if (usb == KEY_ENTER || usb == KEY_ESC || usb == KEY_BACKSPACE || usb == KEY_TAB) continue;
        if (usb > KEY_SLASH && usb != KEY_102ND) continue;
        if (!KBDIsUSBKeyDown(usb)) continue;
        uint8_t c = KBDUSBToCharacter(usb,shift);
        if (c == 0) continue;
        int raw;
        if (ctrl && isalpha(c)) {
            raw = toupper(c) & 0x1F;                                                // CTRL+letter : the control code
        } else {
            if (isalpha(c)) c ^= 0x20;                                              // COMX : capitals without SHIFT
            raw = charToRaw[c];
        }
        if (raw >= 0) keys[count++] = raw;
    }
    count += JOYGetRawKeys(keys + count,MAX_HELD - count);
    return count;
}

/**
 * @brief      A key goes down : its code is latched, DA asserted.
 */
static void KBDCPress(int raw) {
    current = raw;
    latched = (uint8_t)raw;
    dataAvailable = true;
}

/**
 * @brief      Type the next character of the text : held until it is read, released, and
 *             the next not pressed until the ROM has taken the last (its latch is 0).
 */
static void KBDCTypeNext(void) {
    switch (typeState) {
        case 0:                                                                     // Ready for the next
            if (memRAM[KEY_LATCH - RAM_START] != 0 && typeTimer++ < 100) return;
            while (typePosition < typeLength) {
                int raw = charToRaw[(uint8_t)typeBuffer[typePosition++]];
                if (raw >= 0) { KBDCPress(raw);typeState = 1;typeTimer = 0;return; }
            }
            typeLength = typePosition = 0;                                          // All typed.
            break;
        case 1:                                                                     // Held until read.
            if (!dataAvailable || ++typeTimer > 100) { current = -1;typeState = 2; }
            break;
        case 2:                                                                     // Released a frame.
            typeState = 0;typeTimer = 0;
            break;
    }
}

/**
 * @brief      Once a frame : what is being typed in, or the keys held.
 */
void KBDCUpdate(void) {
    if (typeLength > 0) { KBDCTypeNext();return; }
    int keys[MAX_HELD];
    int count = KBDCHeldKeys(keys);
    for (int i = 0;i < count;i++) {                                                 // The key held still is : the others
        if (keys[i] == current) return;                                             // are locked out.
    }
    if (count == 0) current = -1; else KBDCPress(keys[0]);
}

/**
 * @brief      INP 3 : the key code, DA cleared.
 */
uint8_t KBDCRead(void) {
    dataAvailable = false;
    return latched;
}

bool KBDCDataAvailable(void) {
    return dataAvailable;
}

bool KBDCRepeat(void) {
    return current >= 0;
}

/**
 * @brief      Type text in, as if it was typed : \r is RETURN.
 */
void KBDCType(const char *text) {
    int room = sizeof(typeBuffer) - 1 - typeLength;
    int n = (int)strlen(text);
    if (n > room) n = room;
    memcpy(typeBuffer + typeLength,text,n);
    typeLength += n;
    typeBuffer[typeLength] = '\0';
    typeState = 0;typeTimer = 0;
}

bool KBDCTyping(void) {
    return typeLength > 0;
}
