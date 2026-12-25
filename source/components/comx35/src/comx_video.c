// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx_video.c
//      Purpose :   The CDP1869 and CDP1870's picture.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It is 40 or 20 characters across, from the page memory (which character is where) and the character memory (what
//      each looks like), as they are when each line is scanned : documents/development/display.md says how.
//
//      The picture is 240 pixels by 216 lines (PAL) or 192 (NTSC), in a border of the background colour. A pixel is
//      drawn 4 wide and 3 high, about its shape on a TV : 240 of the lines fill the display's 720. Only lines that have
//      changed are drawn.
//

#include <math.h>
#include "comx_local.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define SCALE_X         (4)
#define SCALE_Y         (3)
#define LINES           (DSP_HEIGHT / SCALE_Y)                                      // Shown, with the border's
#define BORDER          (6)                                                         // Pixels each side : a character
#define WIDTH           (240 + 2 * BORDER)
#define LEFT            ((DSP_WIDTH - WIDTH * SCALE_X) / 2)

typedef struct {
    uint8_t columns,background;                                                     // 0 columns : it is all background
    uint8_t bits[40],ink[40];                                                       // The 6 pixels of each character, and their colour
} LINEDATA;

VISSTATE vis;

static LINEDATA shown[LINES];                                                       // What is on the display
static bool isShown[LINES];                                                         // and whether it is
static bool drawing,redraw = true;
static uint32_t pixels[72][3];                                                      // Each colour, 4 pixels (12 bytes) : 0-7 plain, then 8 of each background's

// *******************************************************************************************
//
//                                          The colours
//
// *******************************************************************************************

/**
 * @brief      A colour, from its chroma c and luminance l, 3 bits each (bit 2 red, bit 1 blue, bit 0 green) :
 *             the luminance is weighted as a TV does, then there is as much colour as that allows.
 */
static uint32_t _Colour(int c,int l) {
    static const int weight[3] = { 59,11,30 };                                      // Green, blue, red : % of white
    int luma = 0,chroma = 0;
    for (int i = 0;i < 3;i++) {
        if (l & (1 << i)) luma += weight[i];
        if (c & (1 << i)) chroma += weight[i];
    }
    float saturation = (chroma == 0) ? 1.0f : (float)luma / chroma;
    if (saturation < 0.4f) saturation = 0.4f;
    if (saturation > 1.0f) saturation = 1.0f;
    int level[3];
    for (int i = 0;i < 3;i++) {
        float v = luma + saturation * (((c >> i) & 1) * 100 - chroma);
        v = (v < 0) ? 0 : (v > 100) ? 100 : v;
        level[i] = (int)(powf(v / 100.0f,1.0f / 2.2f) * 255.0f + 0.5f);
    }
    return (level[2] << 16) | (level[0] << 8) | level[1];
}

static void _MakeColours(void) {
    for (int i = 0;i < 72;i++) {
        const uint32_t rgb = (i < 8) ? _Colour(i,i) : _Colour((i - 8) >> 3,i & 7);
        uint8_t *p = (uint8_t *)pixels[i];
        for (int x = 0;x < SCALE_X;x++) { *p++ = rgb;*p++ = rgb >> 8;*p++ = rgb >> 16; }
    }
}

// *******************************************************************************************
//
//                                          The registers
//
// *******************************************************************************************

void VISReset(void) {
    memset(&vis,0,sizeof(vis));
    if (pixels[7][0] == 0) _MakeColours();
}

/**
 * @brief      OUT 3 (the data byte), OUT 4-7 (the address bus, a word).
 */
void VISOutput(int port,uint8_t data,uint16_t address) {
    vis.last[port] = (port == 3) ? data : address;
    switch (port) {
        case 3:
            vis.bkg = data & 7;
            vis.cfc = (data & 0x08) != 0;
            vis.dispOff = (data & 0x10) != 0;
            vis.col = (data >> 5) & 3;
            vis.freshorz = (data & 0x80) != 0;
            break;
        case 5:                                                                     // (And the noise, as OUT 4 is the tone : comx_sound.c)
            vis.cmem = (address & 0x01) != 0;
            vis.line9 = (address & 0x08) != 0;
            vis.line16 = (address & 0x20) != 0;
            vis.dblpage = (address & 0x40) != 0;
            vis.fresvert = (address & 0x80) != 0;
            break;
        case 6: vis.pma = address & 0x7FF;break;
        case 7: vis.hma = address & 0x7FC;break;
    }
}

// *******************************************************************************************
//
//                                      What is on each line
//
// *******************************************************************************************

static inline int _CharacterLines(void) {
    if (vis.line16 && !vis.dblpage) return 16;
    return vis.line9 ? 8 : 9;
}

/**
 * @brief      Where a row of characters is.
 *
 * @param[in]  row   Row
 * @param[out] size  Where the page ends, and starts again
 *
 * @return     Its address in the page memory, or -1 if there is no such row
 */
static int _RowAddress(int row,int *size) {
    const int columns = vis.freshorz ? 40 : 20;
    const int rows = DISPLAY_LINES / (_CharacterLines() * (vis.fresvert ? 1 : 2));
    if (row >= rows) return -1;                                                     // (Part of one, at the bottom, isn't shown.)
    *size = columns * rows * (vis.dblpage ? 2 : 1) * (vis.line16 ? 2 : 1);
    const int address = vis.hma + row * columns;
    return (address >= *size && vis.hma < *size) ? address - *size : address;
}

/**
 * @brief      Work out a line of the display.
 *
 * @param[in]  y     Line, from the display's first
 * @param[out] d     It. All background is 0 columns
 */
static void _Line(int y,LINEDATA *d) {
    memset(d,0,sizeof(LINEDATA));
    d->background = vis.bkg;
    if (y < 0 || y >= DISPLAY_LINES || vis.dispOffNow) return;
    const int repeat = vis.fresvert ? 1 : 2,height = _CharacterLines() * repeat;
    const int cma = (y % height) / repeat;                                          // Line of the character
    int size,address = _RowAddress(y / height,&size);
    if (address < 0) return;
    d->columns = vis.freshorz ? 40 : 20;
    for (int i = 0;i < d->columns;i++) {
        const uint8_t code = comxPage[address & (COMX_PAGE_SIZE - 1)];
        if (++address == size) address = 0;
        const uint8_t data = comxChars[((code & 0x7F) << 4) | cma];
        d->bits[i] = data & 0x3F;
        if (d->bits[i] == 0) continue;
        const int ccb0 = (data >> 6) & 1,ccb1 = data >> 7,pcb = code >> 7;
        int pen;                                                                    // Red x 4, blue x 2, green : which bit is which colour
        switch (vis.col) {
            case 0:  pen = (ccb0 << 2) | (ccb1 << 1) | pcb;break;
            case 1:  pen = (ccb0 << 2) | (pcb << 1) | ccb1;break;
            default: pen = (pcb << 2) | (ccb0 << 1) | ccb1;break;
        }
        d->ink[i] = vis.cfc ? pen + (vis.bkg + 1) * 8 : pen;
    }
}

/**
 * @brief      The characters' codes in a row, for reading the screen as text.
 */
int VISTextRow(int row,uint8_t *codes) {
    int size,address = _RowAddress(row,&size);
    if (address < 0) return 0;
    for (int i = 0;i < (vis.freshorz ? 40 : 20);i++) {
        codes[i] = comxPage[address & (COMX_PAGE_SIZE - 1)];
        if (++address == size) address = 0;
    }
    return vis.freshorz ? 40 : 20;
}

// *******************************************************************************************
//
//                                          Drawing them
//
// *******************************************************************************************

void COMXRedraw(void) { redraw = true; }

/**
 * @brief      Vertical blank : the display off bit takes effect.
 */
void VISStartFrame(bool draw) {
    vis.dispOffNow = vis.dispOff;
    drawing = draw;
    #ifdef CPU_DEBUGGER
    static bool wasShowing = false;
    const bool showing = DBGIsShowing();                                            // Not over the debugger
    if (showing) drawing = false;
    if (wasShowing && !showing) redraw = true;
    wasShowing = showing;
    #endif
    if (!drawing || !redraw) return;
    redraw = false;
    memset(isShown,0,sizeof(isShown));
    DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0x000000);
    DSPFlush(0,DSP_HEIGHT);
}

/**
 * @brief      Draw a line of the frame, if it is one that shows, and has changed.
 */
void VISDrawLine(int line) {
    const int y = line - FIRST_LINE,row = y + (LINES - DISPLAY_LINES) / 2;
    if (!drawing || row < 0 || row >= LINES) return;
    #ifdef CPU_DEBUGGER
    if (DBGIsShowing()) { drawing = false;return; }                                 // (It has just stopped.)
    #endif
    static LINEDATA d;
    _Line(y,&d);
    if (isShown[row] && memcmp(&d,&shown[row],sizeof(d)) == 0) return;
    isShown[row] = true;shown[row] = d;
    uint8_t *buffer = DSPRowBuffer();
    uint32_t *p = (uint32_t *)(buffer + LEFT * DSP_BYTES_PER_PIXEL);
    const uint32_t *paper = pixels[d.background];
    #define PIXEL(c)    { *p++ = (c)[0];*p++ = (c)[1];*p++ = (c)[2]; }
    const int width = (d.columns == 20) ? 2 : 1;
    for (int i = 0;i < BORDER;i++) PIXEL(paper)
    if (d.columns == 0) for (int i = 0;i < 240;i++) PIXEL(paper)
    for (int c = 0;c < d.columns;c++) {
        const uint32_t *ink = pixels[d.ink[c]];
        for (int bit = 0x20;bit != 0;bit >>= 1) {
            const uint32_t *colour = (d.bits[c] & bit) ? ink : paper;
            for (int i = 0;i < width;i++) PIXEL(colour)
        }
    }
    for (int i = 0;i < BORDER;i++) PIXEL(paper)
    DSPRowOutput(buffer,LEFT * DSP_BYTES_PER_PIXEL,WIDTH * SCALE_X * DSP_BYTES_PER_PIXEL,row * SCALE_Y,SCALE_Y);
}
