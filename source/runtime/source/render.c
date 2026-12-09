// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      render.c
//      Purpose :   Graphic display renderer : shows the lines the DVI line renderer draws,
//                  as the board does.
//      Date :      4th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include <runtime.h>

/**
 * @brief      Start the display. On the board this sets up DVI on core 1 ; here the lines
 *             are drawn by RNDRender() each frame.
 */
void DVIInitialise(void) {
}

/**
 * @return     Lines not ready in time : there are none here.
 */
uint32_t DVIGetLateScanlines(void) {
    return 0;
}

static int areaX = 0,areaY = 0,areaWidth = DVI_WIDTH,areaHeight = DVI_HEIGHT;      // What the window shows

/**
 * @brief      Show only part of the display : the window is resized to fit it.
 */
void DVISetDisplayArea(int x,int y,int width,int height) {
    if (x < 0 || y < 0 || width <= 0 || height <= 0 || x + width > DVI_WIDTH || y + height > DVI_HEIGHT) return;
    areaX = x;areaY = y;areaWidth = width;areaHeight = height;
    SYSResizeWindow(width * AS_SCALEX * 2,height * AS_SCALEY * 2);
}

/**
 * @brief      Render the display area, a line at a time (320 RGB555), as the board does.
 *
 * @param      surface  The surface to render it on
 */
void RNDRender(SDL_Surface *surface) {
    static uint16_t colours[DVI_WIDTH];
    int w = AS_SCALEX * 2,h = AS_SCALEY * 2;
    for (int y = areaY;y < areaY + areaHeight;y++) {
        DVIRenderLine(y,colours);
        SDL_Rect rc;
        rc.y = (y - areaY) * h;rc.h = h;
        for (int x = areaX;x < areaX + areaWidth;) {                                // Runs of the same colour.
            int run = 1;
            while (x + run < areaX + areaWidth && colours[x + run] == colours[x]) run++;
            uint16_t c = colours[x];
            int r = (c >> 10) & 31,g = (c >> 5) & 31,b = c & 31;
            rc.x = (x - areaX) * w;rc.w = run * w;
            SDL_FillSurfaceRect(surface,&rc,SDL_MapSurfaceRGB(surface,(r << 3) | (r >> 2),(g << 3) | (g >> 2),(b << 3) | (b >> 2)));
            x += run;
        }
    }
}
