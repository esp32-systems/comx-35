// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The COMX-35 emulator
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Runs the COMX in real time, a frame (a 50th of a second, or a 60th) at a time. Scroll Lock stops it, in the
//      debugger (the runtime's -debug starts it stopped), and Print Screen opens the menu. In the runtime
//      the options in help.txt can be given.
//

#include "comx35.h"
#include "input.h"
#include "menu.h"
#include "roms_module.h"
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

static ROMFILE romFiles[] = {                                                       // In /systems/roms/comx-35
    { "comx35.rom",COMX_ROM_SIZE,NULL },
    { NULL,0,NULL }
};

static const char *loadOption = NULL,*typeOption = NULL,*screenshot = NULL,*dumpFile = NULL;
static int framesOption = 0,speedOption = -1,callOption = -1;
static bool runOption = false;
#ifdef RUNTIME
static const char *binaryOption = NULL,*wavOption = NULL;
#endif

/**
 * @return     An address, in hex : 4400, $4400, @4400 or 0x4400.
 */
static int _Address(const char *s) {
    if (*s == '$' || *s == '@') s++;
    return strtol(s,NULL,16) & 0xFFFF;
}

/**
 * @brief      Read the command line (the runtime's ; the board has none), over the settings.
 */
static void _Options(void) {
    bool ntsc = COMXIsNTSC();
    for (int i = 0;i < COMArgumentCount();i++) {
        char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-ntsc") == 0) ntsc = true;
        if (strcmp(option,"-pal") == 0) ntsc = false;
        if (strcmp(option,"-run") == 0) runOption = true;
        if (value == NULL) continue;
        if (strcmp(option,"-load") == 0) loadOption = value;
        if (strcmp(option,"-call") == 0) callOption = _Address(value);
        if (strcmp(option,"-type") == 0) typeOption = value;
        if (strcmp(option,"-speed") == 0) speedOption = (strcasecmp(value,"max") == 0) ? 0 : atoi(value);
        if (strcmp(option,"-frames") == 0) framesOption = atoi(value);
        if (strcmp(option,"-screenshot") == 0) screenshot = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        #ifdef RUNTIME
        if (strcmp(option,"-bin") == 0) binaryOption = value;
        if (strcmp(option,"-wav") == 0) wavOption = value;
        #endif
    }
    if (ntsc != COMXIsNTSC()) COMXSetNTSC(ntsc);
}

/**
 * @brief      Text from the command line, with \\n made a new line.
 */
static void _Unescape(char *out,const char *in,int size) {
    int n = 0;
    while (*in != '\0' && n < size - 1) {
        if (in[0] == '\\' && in[1] == 'n') { out[n++] = '\n';in += 2; }
        else out[n++] = *in++;
    }
    out[n] = '\0';
}

#ifdef RUNTIME
/**
 * @brief      -bin <file>,<address> : bytes to load.
 */
static void _Binary(void) {
    char name[FS_MAXFILENAMESIZE+1];
    snprintf(name,sizeof(name),"%s",binaryOption);
    char *comma = strrchr(name,',');
    if (comma == NULL) { LOG("-bin needs a file, a comma and an address");return; }
    *comma = '\0';
    if (!COMXLoadBinary(name,_Address(comma + 1))) LOG("%s can't be found",name);
}
#endif

/**
 * @brief      Save the display, for -screenshot : a PPM file, red, green and blue bytes (the
 *             frame buffer is blue, green, red).
 *
 * @return     false if it can't be.
 */
static bool _SavePicture(void) {
    FILE *f = fopen(screenshot,"wb");
    if (f == NULL) { LOG("Can't write %s",screenshot);return false; }
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

/**
 * @brief      Save memory, for -dump : the RAM, the page memory, the character memory and the registers.
 *
 * @return     false if it can't be.
 */
static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    int size;
    for (int i = 0;i < 3;i++) {
        const uint8_t *memory = COMXGetMemory(i,&size);
        fwrite(memory,1,size,f);
    }
    fwrite(cpu1802.r,1,sizeof(cpu1802.r),f);
    const uint8_t r[] = { cpu1802.d,cpu1802.df,cpu1802.p,cpu1802.x,cpu1802.t,cpu1802.ie,cpu1802.q,cpu1802.ef };
    fwrite(r,1,sizeof(r),f);
    return fclose(f) == 0;
}

/**
 * @brief      Get its ROM, from the storage : it waits until it is there.
 *
 * @return     false if it never will be, or it is being closed.
 */
static bool _LoadROM(void) {
    CTLSetWaiting(true);
    if (!ROMLoad("comx-35",romFiles,CTLUpdate)) return false;
    CTLSetWaiting(false);
    return true;
}

/**
 * @brief      Run the COMX.
 *
 * @return     Never returns on the board.
 */
int MAINPROGRAM(void) {
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    STGInitialise();
    if (!_LoadROM()) return 1;
    static const CTLMENU menu = { MEN_ROWS,MEN_COLUMNS,MENIsOpen,MENGetSelected,MENGetText };
    CTLSetMenu(&menu);INPInitialise();
    COMXSetROM(romFiles[0].data);
    COMXInitialise();
    SETLoad();
    _Options();
    if (speedOption >= 0) COMXSetSpeed(speedOption);
    #ifdef RUNTIME
    if (binaryOption != NULL) _Binary();
    if (wavOption != NULL) COMXRecordSound(wavOption);
    #endif
    if (loadOption != NULL && !COMXLoad(loadOption,runOption)) LOG("%s can't be found",loadOption);
    if (callOption >= 0) COMXCall(callOption);
    if (typeOption != NULL) {
        static char text[2048];
        _Unescape(text,typeOption,sizeof(text));
        COMXTypeText(text);
    }
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);                                                          // Commands work in the debugger too.
    #endif
    LOG("COMX-35, %s : Print Screen the menu, Scroll Lock the debugger",COMXIsNTSC() ? "NTSC" : "PAL");
    COMXStartClock();
    while (COMAppRunning()) {
        CTLUpdate();                                                                // Commands from control.py
        if (MENUpdate()) { COMUpdate();continue; }                                  // It is open : the COMX is stopped
        INPUpdate();
        const int next = COMXGetFrameCount() + 1;
        if (framesOption > 0 && next >= framesOption) COMXDrawNextFrame();
        const bool frame = COMXUpdate();
        if (frame && framesOption > 0 && next >= framesOption) break;
        COMUpdate();
    }
    COMXRecordSoundEnd();
    if (screenshot != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
