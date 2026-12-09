// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      options.c
//      Purpose :   The command line (the runtime : the board has none).
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include "comx35.h"

OPTIONS options = {
    .ntsc = false,.speed = 100,.comxFile = NULL,.run = false,
    .binFile = NULL,.binAddress = -1,.execAddress = -1,.type = NULL,.mute = false,.fastBoot = false
};

static const char *help =
    "COMX-35 emulator\n\n"
    "  comx35 [options] [file.comx]\n\n"
    "  file.comx          Load a .comx file once the COMX has started (as -load)\n"
    "  -load <file>       Load a .comx file once the COMX has started\n"
    "  -run               and run it (RUN, or CALL(@exec) for machine code)\n"
    "  -bin <file>,<addr> Load a binary file at a (hex) address once the COMX has started\n"
    "  -exec <addr>       Then CALL(@addr) : run machine code at a (hex) address\n"
    "  -type <text>       Type text in once started (\\n or | is RETURN)\n"
    "  -speed <n>         CPU speed : a percentage (200) or a multiple (2x, 0.5x)\n"
    "  -ntsc / -pal       Video standard (PAL is the default)\n"
    "  -mute              No sound\n"
    "  -fastboot          Run flat out until BASIC is reached (and RUN etc. typed)\n"
    "  -debug             Start in the debugger\n"
    "  -help              This\n";

/**
 * @brief      A hex address : 4400, $4400 or 0x4400.
 *
 * @return     The address, -1 if it is not one.
 */
static int OPTHex(const char *s) {
    if (*s == '$') s++;
    else if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    if (*s == '\0') return -1;
    char *end;
    long v = strtol(s,&end,16);
    if (*end != '\0' || v < 0 || v > 0xFFFF) return -1;
    return (int)v;
}

/**
 * @brief      A speed : percent, or a multiple ending in x.
 *
 * @return     Percent, -1 if it is not one.
 */
static int OPTSpeed(const char *s) {
    char *end;
    double v = strtod(s,&end);
    if (*end == 'x' || *end == 'X') { v *= 100;end++; }
    else if (*end == '%') end++;
    if (*end != '\0' || v < 1 || v > 100000) return -1;
    return (int)(v + 0.5);
}

/**
 * @brief      Text to type : \n (two characters) or | become RETURN.
 */
static const char *OPTText(const char *s) {
    static char buffer[256];
    int n = 0;
    while (*s != '\0' && n < (int)sizeof(buffer)-1) {
        if (s[0] == '\\' && s[1] == 'n') { buffer[n++] = '\r';s += 2;continue; }
        buffer[n++] = (*s == '|') ? '\r' : *s;
        s++;
    }
    buffer[n] = '\0';
    return buffer;
}

static bool OPTError(const char *message,const char *option) {
    printf("%s : %s\n\n%s",message,option,help);
    return false;
}

/**
 * @brief      Read the command line.
 *
 * @return     false if the emulator should not run (-help, or a mistake).
 */
bool OPTParse(int argc,char *argv[]) {
    for (int i = 1;i < argc;i++) {
        const char *a = argv[i];
        bool hasValue = (i + 1 < argc);
        if (strcmp(a,"-debug") == 0) continue;                                      // The runtime does this one.
        if (strcmp(a,"-help") == 0 || strcmp(a,"-h") == 0 || strcmp(a,"--help") == 0) {
            printf("%s",help);return false;
        }
        if (strcmp(a,"-ntsc") == 0) { options.ntsc = true;continue; }
        if (strcmp(a,"-pal") == 0) { options.ntsc = false;continue; }
        if (strcmp(a,"-run") == 0) { options.run = true;continue; }
        if (strcmp(a,"-mute") == 0) { options.mute = true;continue; }
        if (strcmp(a,"-fastboot") == 0) { options.fastBoot = true;continue; }
        if (strcmp(a,"-load") == 0) {
            if (!hasValue) return OPTError("Missing file",a);
            options.comxFile = argv[++i];continue;
        }
        if (strcmp(a,"-type") == 0) {
            if (!hasValue) return OPTError("Missing text",a);
            options.type = OPTText(argv[++i]);continue;
        }
        if (strcmp(a,"-speed") == 0) {
            if (!hasValue || (options.speed = OPTSpeed(argv[i+1])) < 0) return OPTError("Bad speed",a);
            i++;continue;
        }
        if (strcmp(a,"-exec") == 0) {
            if (!hasValue || (options.execAddress = OPTHex(argv[i+1])) < 0) return OPTError("Bad address",a);
            i++;continue;
        }
        if (strcmp(a,"-bin") == 0) {
            if (!hasValue) return OPTError("Missing file",a);
            static char name[512];
            snprintf(name,sizeof(name),"%s",argv[++i]);
            char *sep = strrchr(name,',');
            if (sep == NULL) sep = strrchr(name,'@');
            if (sep == NULL || (options.binAddress = OPTHex(sep+1)) < 0)
                return OPTError("Use -bin <file>,<hex address>",argv[i]);
            *sep = '\0';
            options.binFile = name;
            continue;
        }
        if (a[0] == '-') return OPTError("Unknown option",a);
        options.comxFile = a;                                                       // A file on its own.
    }
    return true;
}
