// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vis_video.c
//      Purpose :   CDP1869/CDP1870 Video Interface System : registers, character memory
//                  access, and drawing the display a line at a time.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The display is drawn from the page memory (which character is where) and the
//      character memory (what each looks like), as they are when each line is drawn : on the
//      board this is on core 1, while the CPU runs on core 0, so it reads them as they are.
//      See documents/display.md for how it works.
//
//      The COMX's display is 240 pixels (40 characters of 6) by 216 lines (PAL : 24 rows of
//      9 lines) or 192 (NTSC : 24 rows of 8). It is shown in the middle of the 320 x 240
//      DVI display, with the background colour round it.
//

#include "comx35.h"
#include <math.h>

VISSTATE vis;

#define PAL_TOTAL_LINES     (312)
#define NTSC_TOTAL_LINES    (262)
#define PAL_FIRST_LINE      (44)                                                    // First line of the display
#define NTSC_FIRST_LINE     (36)
#define PAL_DISPLAY_LINES   (216)
#define NTSC_DISPLAY_LINES  (192)
#define DISPLAY_WIDTH       (240)
#define X_ORIGIN            ((DVI_WIDTH - DISPLAY_WIDTH) / 2)
#define BORDER              (6)                                                     // Border shown in the runtime : a character

static uint16_t palette[72];                                                        // RGB555 : 0-7 the plain colours, 8 + c*8 + l

/**
 * @brief      A colour, as MAME works it out : chroma c and luminance l, 3 bits each
 *             (bit 2 red, bit 1 blue, bit 0 green). Luminance is weighted as a TV does,
 *             the colour is then saturated as much as that allows.
 *
 * @return     RGB555
 */
static uint16_t VISGetRGB(int c,int l) {
    static const int weight[3] = { 59,11,30 };                                      // bit 0 G, bit 1 B, bit 2 R : % of white
    int luma = 0,chroma = 0;
    for (int i = 0;i < 3;i++) {
        if (l & (1 << i)) luma += weight[i];
        if (c & (1 << i)) chroma += weight[i];
    }
    double sat = (chroma == 0) ? 1.0 : (double)luma / chroma;
    if (sat < 0.4) sat = 0.4;
    if (sat > 1.0) sat = 1.0;
    int level[3];
    for (int i = 0;i < 3;i++) {
        int comp = (c >> i) & 1;
        double v = luma + sat * (comp * 100 - chroma);
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        level[i] = (int)(pow(v / 100.0,1.0 / 2.2) * 31.0 + 0.5);
    }
    return (uint16_t)((level[2] << 10) | (level[0] << 5) | level[1]);               // R, G, B
}

/**
 * @brief      Reset : everything off, the display on, PAL or NTSC.
 */
void VISReset(bool pal) {
    memset(&vis,0,sizeof(vis));
    vis.pal = pal;
    for (int i = 0;i < 8;i++) palette[i] = VISGetRGB(i,i);
    for (int c = 0;c < 8;c++) {
        for (int l = 0;l < 8;l++) palette[8 + c * 8 + l] = VISGetRGB(c,l);
    }
    SNDVISReset();
    int top = (DVI_HEIGHT - VISDisplayLines()) / 2;                                 // The picture, and a border of about
    DVISetDisplayArea(X_ORIGIN - BORDER,top - BORDER,                               // a character's width round it (the
                      DISPLAY_WIDTH + 2 * BORDER,VISDisplayLines() + 2 * BORDER);   // runtime's window shows just this).
}

/**
 * @brief      OUT 3 (the data byte), OUT 4-7 (the address bus, a 16 bit word).
 */
void VISOutput(int port,uint8_t data,uint16_t address) {
    switch (port) {
        case 3:
            vis.bkg = data & 7;
            vis.cfc = (data & 0x08) != 0;
            vis.dispoff = (data & 0x10) != 0;
            vis.col = (data >> 5) & 3;
            vis.freshorz = (data & 0x80) != 0;
            break;
        case 4:
            SNDVISOutput4(address);
            break;
        case 5:
            vis.cmem = (address & 0x01) != 0;
            vis.line9 = (address & 0x08) != 0;
            vis.line16 = (address & 0x20) != 0;
            vis.dblpage = (address & 0x40) != 0;
            vis.fresvert = (address & 0x80) != 0;
            SNDVISOutput5(address);
            break;
        case 6:
            vis.pma = address & 0x7FF;
            break;
        case 7:
            vis.hma = address & 0x7FC;
            break;
    }
}

/**
 * @brief      The character memory byte the CPU sees at an address ($F400-$F7FF). The
 *             character is the one in the page memory at the PMA (CMEM set) or the address,
 *             the line is address bits 0-3.
 *
 * @return     Index into charRAM
 */
static inline int VISCharacterIndex(uint16_t address) {
    int pma = vis.cmem ? (vis.dblpage ? vis.pma : (vis.pma & 0x3FF)) : address;
    uint8_t pmd = pageRAM[pma & (PAGERAM_SIZE-1)];
    return ((pmd & 0x7F) << 4) | (address & 0x0F);
}

uint8_t VISReadCharacterRAM(uint16_t address) {
    return charRAM[VISCharacterIndex(address)];
}

void VISWriteCharacterRAM(uint16_t address,uint8_t data) {
    charRAM[VISCharacterIndex(address)] = data;
}

/**
 * @brief      Vertical blank : the display off bit takes effect.
 */
void VISStartFrame(void) {
    vis.dispoffLatch = vis.dispoff;
}

int VISFirstDisplayLine(void) {
    return vis.pal ? PAL_FIRST_LINE : NTSC_FIRST_LINE;
}

int VISDisplayLines(void) {
    return vis.pal ? PAL_DISPLAY_LINES : NTSC_DISPLAY_LINES;
}

int VISTotalLines(void) {
    return vis.pal ? PAL_TOTAL_LINES : NTSC_TOTAL_LINES;
}

/**
 * @brief      The lines in a character.
 */
static inline int VISCharacterLines(void) {
    if (vis.line16 && !vis.dblpage) return 16;
    return vis.line9 ? 8 : 9;
}

/**
 * @brief      Draw a line of the display, for the DVI driver (on the board, core 1).
 *
 * @param[in]  line  DVI line, 0-239
 * @param      rgb   320 RGB555 colours
 *
 * @return     true (it always draws it).
 */
bool KEEPINRAM(VISRenderLine)(int line,uint16_t *rgb) {
    int displayLines = VISDisplayLines();
    uint16_t background = palette[vis.bkg];
    for (int i = 0;i < DVI_WIDTH;i++) rgb[i] = background;
    int y = line - (DVI_HEIGHT - displayLines) / 2;                                 // Line of the display
    if (y < 0 || y >= displayLines || vis.dispoffLatch) return true;

    int charLines = VISCharacterLines();
    int rowHeight = vis.fresvert ? charLines : charLines * 2;
    int row = y / rowHeight;
    int cols = vis.freshorz ? 40 : 20;
    int rows = displayLines / rowHeight;
    if (row >= rows) return true;                                                   // Part row at the bottom : not shown
    int cma = (y % rowHeight) / (vis.fresvert ? 1 : 2);                             // Line of the character

    int pmemsize = cols * rows;                                                     // The address wraps at the end of the page.
    if (vis.dblpage) pmemsize *= 2;
    if (vis.line16) pmemsize *= 2;
    int address = vis.hma + row * cols;
    if (address >= pmemsize && vis.hma < pmemsize) address -= pmemsize;

    int width = vis.freshorz ? 6 : 12;
    uint16_t *out = rgb + X_ORIGIN;
    for (int col = 0;col < cols;col++) {
        uint8_t pmd = pageRAM[address & (PAGERAM_SIZE-1)];
        if (++address == pmemsize) address = 0;
        uint8_t data = charRAM[((pmd & 0x7F) << 4) | cma];
        if ((data & 0x3F) == 0) { out += width;continue; }                          // Nothing set : background.
        int ccb0 = (data >> 6) & 1,ccb1 = (data >> 7) & 1,pcb = (pmd >> 7) & 1;
        int r,b,g;
        switch (vis.col) {                                                          // Which bit is which colour
            case 0:  r = ccb0;b = ccb1;g = pcb;break;
            case 1:  r = ccb0;b = pcb;g = ccb1;break;
            default: r = pcb;b = ccb0;g = ccb1;break;
        }
        int pen = (r << 2) | (b << 1) | g;
        if (vis.cfc) pen += (vis.bkg + 1) * 8;
        uint16_t ink = palette[pen];
        for (int bit = 0x20;bit != 0;bit >>= 1) {
            if (data & bit) {
                out[0] = ink;
                if (width == 12) out[1] = ink;
            }
            out += width / 6;
        }
    }
    return true;
}
