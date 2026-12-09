// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      dvi_driver.c
//      Purpose :   Pico DVI Driver : shows the lines drawn by the line renderer.
//      Date :      4th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include "dvi_module.h"

#ifndef RUNTIME
#include "dvi_module_local.h"

struct dvi_inst dvi0;                                                               // PicoDVI structure
#endif

//
//      Each line is 320 RGB555 colours, each shown twice (640 DVI pixels). libdvi shows each
//      line twice (DVI_VERTICAL_REPEAT 2), so there are 240 lines a frame, and the time of
//      two DVI lines to make each.
//
//      Each pixel is a pair of TMDS symbols (it is shown twice) for each channel. There are
//      32 levels (5 bits) a channel ; each pair is DC balanced on its own, so any pairs can
//      follow each other, and its two values average to within 1 (of 255) of level*255/31.
//      Encoding is one table lookup a pixel for each channel. Found by search.
//
static const uint32_t _levelSymbolsFlash[32] = {
    0x7fd00,0xc1f07,0x43df0,0x7dd08,0xf83e0,0x79b18,0x7bb10,0x90fe8,
    0xf07c1,0x719c6,0xcc731,0xa7263,0x485de,0x1cc73,0x21a7b,0x1fa83,
    0xe0f83,0xe1179,0xe3171,0xb7a21,0x58d9c,0xb3a31,0xb1ac6,0x8fcc1,
    0x85e17,0xbbc11,0xb9c19,0x07e1e,0x822f7,0xbc20f,0xbe207,0x802ff,
};

static volatile DVILINERENDERER _renderer = NULL;                                   // Draws the display
static volatile DVILINERENDERER _override = NULL;                                   // Draws instead (the debugger)

/**
 * @brief      Set the function that draws the display, a line at a time. On the board it
 *             is called on core 1, so it must be in RAM (KEEPINRAM), as must what it reads.
 *
 * @param[in]  renderer  The function, NULL for none (black).
 */
void DVISetLineRenderer(DVILINERENDERER renderer) {
    _renderer = renderer;
}

/**
 * @brief      Draw lines with a function, rather than the renderer, whenever it returns true
 *             (the debugger). It is called on core 1, so it must be in RAM.
 *
 * @param[in]  override  The function, NULL for none.
 */
void DVISetLineOverride(DVILINERENDERER override) {
    _override = override;
}

/**
 * @brief      Draw a line : the override if it draws it, else the renderer, else black.
 *
 * @param[in]  line  Line 0-239
 * @param      rgb   320 RGB555 colours
 *
 * @return     true if something drew it.
 */
bool KEEPINRAM(DVIRenderLine)(int line,uint16_t *rgb) {
    DVILINERENDERER override = _override,renderer = _renderer;
    if (override != NULL && override(line,rgb)) return true;
    if (renderer != NULL && renderer(line,rgb)) return true;
    for (int i = 0;i < DVI_WIDTH;i++) rgb[i] = 0;
    return false;
}

#ifndef RUNTIME

/**
 * @brief      The part of the display that matters : the board always shows it all.
 */
void DVISetDisplayArea(int x,int y,int width,int height) {
}

static uint32_t _levelSymbols[32];                                                  // In RAM, for core 1.
static uint16_t _line[DVI_WIDTH] __attribute__((aligned(4)));                       // The line being drawn.

/**
 * @brief      Encode a line of RGB555 colours to the three TMDS channels.
 *
 * @param[in]  colours  320 colours
 * @param      tmds     The TMDS buffer : blue, green, red, each FRAME_WIDTH/2 words.
 */
static void __not_in_flash_func(_DVIEncodeLine)(const uint16_t *colours,uint32_t *tmds) {
    uint32_t *b = tmds,*g = tmds + FRAME_WIDTH / DVI_SYMBOLS_PER_WORD,*r = tmds + 2 * FRAME_WIDTH / DVI_SYMBOLS_PER_WORD;
    for (int i = 0;i < FRAME_WIDTH / 2;i++) {
        uint32_t c = colours[i];
        b[i] = _levelSymbols[c & 31];g[i] = _levelSymbols[(c >> 5) & 31];r[i] = _levelSymbols[(c >> 10) & 31];
    }
}

/**
 * @return     The number of lines that were not ready in time and were shown red.
 */
uint32_t DVIGetLateScanlines(void) {
    return dvi0.late_scanline_ctr;
}

/**
 * @brief      Core 1 : draw each line and queue it for output.
 */
void __not_in_flash("main") dvi_core1_main() {
    uint32_t *tmdsbuf;
    for (int i = 0;i < 32;i++) _levelSymbols[i] = _levelSymbolsFlash[i];
    dvi_register_irqs_this_core(&dvi0, DMA_IRQ_0);
    dvi_start(&dvi0);
    while (true) {
        for (int y = 0;y < DVI_HEIGHT;y++) {
            DVIRenderLine(y,_line);                                                 // Draw before waiting for a buffer,
            queue_remove_blocking_u32(&dvi0.q_tmds_free, &tmdsbuf);                // using time that would be spent waiting.
            _DVIEncodeLine(_line,tmdsbuf);
            queue_add_blocking_u32(&dvi0.q_tmds_valid, &tmdsbuf);
        }
    }
}

#endif
