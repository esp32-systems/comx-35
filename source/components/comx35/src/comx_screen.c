// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx_screen.c
//      Purpose :   The screen as text, read from the page memory.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The characters' codes are ASCII, but the COMX's own shapes, and those a program makes, can be anything. Bit 7 is
//      a colour.
//

#include "comx_local.h"

/**
 * @brief      Read the screen.
 *
 * @param[out] chars    Its characters (COMX_MAX_CELLS), ASCII, a row after another
 *
 * @return     false if the display is off.
 */
bool COMXGetTextScreen(uint8_t *chars,int *columns,int *rows) {
    if (vis.dispOffNow) return false;
    uint8_t codes[40];
    *rows = 0;
    int n;
    while (*rows < 27 && (n = VISTextRow(*rows,codes)) != 0) {
        *columns = n;
        for (int i = 0;i < n;i++) {
            const uint8_t c = codes[i] & 0x7F;
            chars[*rows * n + i] = (c == 0) ? ' ' : (c < 0x20) ? 0 : c;
        }
        (*rows)++;
    }
    return *rows > 0;
}
