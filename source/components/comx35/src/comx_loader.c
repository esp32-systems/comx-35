// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comx_loader.c
//      Purpose :   COMX programs : .comx files, loaded and saved, and binaries.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      documents/comx-files.md says what is in one. It starts with a type and "COMX" ; words are high byte first.
//
//          1   Binary          start, end (not included), execute address ; the bytes.
//          2   BASIC           PROG_START, PROG_END, ARRAYS_END, ARRAYS_START, HEAP_END (to $4281, $4283, $4292, $4294,
//                              $4299) ; the program, at $4400.
//          3   BASIC (F&M)     As 2, loaded at $6700.
//          5   Data (DSAVE)    The length of the arrays ; the arrays and strings, which go where the arrays of the program
//                              in memory start ($4294).
//          6   BASIC (F&M)     As 2, the header's words relative to $4400.
//
//      A name is looked for as it is, then, whatever its case and with or without .comx, in the directory the last program
//      came from, then /software/comx-35, then the top one. A new file goes in the first of those there is.
//

#include <strings.h>
#include "comx_local.h"

#define BASIC_PROG_END      (0x4283)
#define BASIC_ARRAYS_END    (0x4292)
#define BASIC_ARRAYS_START  (0x4294)
#define BASIC_HEAP_END      (0x4299)
#define BASIC_LOAD          (0x4400)                                                // Where a program goes
#define FILE_SIZE           (0x10000)
#define TEXT_SIZE           (2048)

static const uint16_t pointers[5] = { 0x4281,BASIC_PROG_END,BASIC_ARRAYS_END,BASIC_ARRAYS_START,BASIC_HEAP_END };

static uint8_t file[FILE_SIZE];
static char loaded[FS_MAXFILENAMESIZE+1] = "";                                      // The last program
static char directory[FS_MAXFILENAMESIZE+1] = "";                                   // and where it was

static uint16_t _Word(const uint8_t *p) { return (p[0] << 8) | p[1]; }

// *******************************************************************************************
//
//                                              Files
//
// *******************************************************************************************

/**
 * @brief      A directory, a name in it, and an extension, joined. (Their lengths have been checked.)
 */
static void _Join(char *out,const char *where,const char *name,const char *extension) {
    strcpy(out,where);
    if (where[1] != '\0') strcat(out,"/");
    strcat(out,name);strcat(out,extension);
}

/**
 * @brief      Look for a file in a directory, whatever its case, with or without .comx.
 *
 * @param[out] found  Its whole name (FS_MAXFILENAMESIZE + 1)
 */
static bool _FindIn(const char *where,const char *name,char *found) {
    char withExtension[FS_MAXFILENAMESIZE+8];
    snprintf(withExtension,sizeof(withExtension),"%s.comx",name);
    const int32_t h = FSOpenDirectory((char *)where);
    if (h < 0) return false;
    static FSOBJECTINFO info;
    bool isFound = false;
    int32_t e;
    while (!isFound && ((e = FSReadDirectory(h,&info)) == 0 || e == FSERR_BADNAME)) {
        if (e != 0 || info.isDirectory || (strcasecmp(info.name,name) != 0 && strcasecmp(info.name,withExtension) != 0)) continue;
        isFound = strlen(where) + strlen(info.name) + 1 <= FS_MAXFILENAMESIZE;
        if (isFound) _Join(found,where,info.name,"");
    }
    FSCloseDirectory(h);
    return isFound;
}

static bool _IsDirectory(const char *name) {
    const int32_t h = FSOpenDirectory((char *)name);
    if (h >= 0) FSCloseDirectory(h);
    return h >= 0;
}

static bool _Find(const char *name,char *found) {
    if (!STGIsAvailable()) return false;
    const int32_t h = FSOpenMode((char *)name,FSMODE_READ);
    if (h >= 0) { FSClose(h);snprintf(found,FS_MAXFILENAMESIZE + 1,"%s",name);return true; }
    return (directory[0] != '\0' && _FindIn(directory,name,found)) || _FindIn("/software/comx-35",name,found) || _FindIn("/",name,found);
}

/**
 * @brief      Read a whole file into file[].
 *
 * @return     Bytes read, -1 if it can't be.
 */
static int _Read(const char *name) {
    char found[FS_MAXFILENAMESIZE+1];
    if (!_Find(name,found)) return -1;
    const int32_t h = FSOpenMode(found,FSMODE_READ);
    if (h < 0) return -1;
    const int32_t size = FSRead(h,file,FILE_SIZE);
    FSClose(h);
    if (size < 0) return (size == FSERR_EOF) ? 0 : -1;
    snprintf(loaded,sizeof(loaded),"%s",found);
    snprintf(directory,sizeof(directory),"%s",found);
    char *slash = strrchr(directory,'/');
    if (slash == NULL) strcpy(directory,"/"); else slash[(slash == directory) ? 1 : 0] = '\0';
    return size;
}

/**
 * @brief      Write file[], over the file if it is there. A new one has .comx added, if it has no extension.
 */
static bool _Write(const char *name,int size) {
    char target[FS_MAXFILENAMESIZE+1];
    if (!STGIsAvailable()) return false;
    if (!_Find(name,target)) {
        const char *where = (directory[0] != '\0') ? directory : _IsDirectory("/software/comx-35") ? "/software/comx-35" : "/";
        if (strlen(where) + strlen(name) + 6 > FS_MAXFILENAMESIZE) return false;
        _Join(target,where,name,(strchr(name,'.') == NULL) ? ".comx" : "");
    }
    const int32_t h = FSOpenMode(target,FSMODE_WRITE | FSMODE_CREATE);
    if (h < 0) return false;
    const bool ok = FSWrite(h,file,size) == size;
    return FSClose(h) >= 0 && ok;
}

const char *COMXGetLoaded(void) { return loaded; }

// *******************************************************************************************
//
//                                      Into memory, and out
//
// *******************************************************************************************

/**
 * @brief      Copy bytes to memory, as the CPU would write them (so not to the ROM).
 */
static void _Copy(uint16_t address,const uint8_t *data,int count) {
    for (int i = 0;i < count;i++) MEMWrite((uint16_t)(address + i),data[i]);
}

static bool _Fail(LOADRESULT *result,const char *why) {
    result->type = 0;result->error = why;
    return false;
}

static int _Least(int a,int b) { return (a < b) ? a : b; }

/**
 * @brief      Put a .comx file's contents, in file[], into memory.
 */
static bool _Load(int size,LOADRESULT *r) {
    if (size < 7 || memcmp(file + 1,"COMX",4) != 0) return _Fail(r,"it isn't a .comx file");
    switch (file[0]) {
        case COMX_BINARY:
            if (size < 11) return _Fail(r,"it is too short");
            r->start = _Word(file + 5);r->end = _Word(file + 7);r->exec = _Word(file + 9);
            if (r->end < r->start) return _Fail(r,"its addresses are wrong");
            _Copy(r->start,file + 11,_Least(r->end - r->start,size - 11));
            break;
        case COMX_BASIC: case COMX_BASIC_FM: case COMX_BASIC_REL: {
            if (size < 15) return _Fail(r,"it is too short");
            const uint16_t base = (file[0] == COMX_BASIC_REL) ? BASIC_LOAD : 0;
            r->start = (file[0] == COMX_BASIC_FM) ? 0x6700 : BASIC_LOAD;
            r->end = base + _Word(file + 7);
            for (int i = 0;i < 5;i++) MEMWriteWord(pointers[i],base + _Word(file + 5 + i * 2));
            if (r->end > r->start) _Copy(r->start,file + 15,_Least(r->end - r->start,size - 15));
            break;
        }
        case COMX_DATA:
            r->start = MEMReadWord(BASIC_ARRAYS_START);
            r->end = r->start + size - 7;
            _Copy(r->start,file + 7,size - 7);
            MEMWriteWord(BASIC_HEAP_END,r->end);
            MEMWriteWord(BASIC_ARRAYS_END,r->start + _Word(file + 5));
            break;
        default:
            return _Fail(r,"it is a type that can't be loaded");
    }
    r->type = file[0];
    return true;
}

/**
 * @brief      Load a .comx file.
 *
 * @param[in]  name    Its name
 * @param[in]  kind    What it may be. That is checked before anything is loaded
 * @param[out] result  What happened
 */
bool LOADFile(const char *name,LOADKIND kind,LOADRESULT *result) {
    memset(result,0,sizeof(LOADRESULT));
    const int size = _Read(name);
    if (size < 0) return _Fail(result,"it can't be found");
    const bool isData = (size > 0 && file[0] == COMX_DATA);
    if (kind == LOAD_PROGRAM && isData) return _Fail(result,"it is data (use DLOAD)");
    if (kind == LOAD_DATA && !isData) return _Fail(result,"it isn't data");
    return _Load(size,result);
}

static void _PutWord(int at,uint16_t w) { file[at] = w >> 8;file[at + 1] = w; }

/**
 * @brief      Save the BASIC program (type 2), as PSAVE would.
 */
int LOADSaveProgram(const char *name) {
    const uint16_t end = MEMReadWord(BASIC_PROG_END);
    if (end < BASIC_LOAD) return 57;
    file[0] = COMX_BASIC;memcpy(file + 1,"COMX",4);
    for (int i = 0;i < 5;i++) _PutWord(5 + i * 2,MEMReadWord(pointers[i]));
    for (int i = 0;i < end - BASIC_LOAD;i++) file[15 + i] = MEMRead(BASIC_LOAD + i);
    return _Write(name,15 + end - BASIC_LOAD) ? 0 : 57;
}

/**
 * @brief      Save the arrays and strings (type 5), as DSAVE would.
 */
int LOADSaveData(const char *name) {
    const uint16_t start = MEMReadWord(BASIC_ARRAYS_START),arraysEnd = MEMReadWord(BASIC_ARRAYS_END);
    const uint16_t end = MEMReadWord(BASIC_HEAP_END);
    if (end < start || arraysEnd < start) return 58;
    file[0] = COMX_DATA;memcpy(file + 1,"COMX",4);
    _PutWord(5,arraysEnd - start);
    for (int i = 0;i < end - start;i++) file[7 + i] = MEMRead(start + i);
    return _Write(name,7 + end - start) ? 0 : 58;
}

// *******************************************************************************************
//
//                              What to do once BASIC is ready
//
// *******************************************************************************************

static char program[FS_MAXFILENAMESIZE+1] = "";                                     // A .comx,
static bool runProgram;
static char binary[FS_MAXFILENAMESIZE+1] = "";                                      // bytes,
static uint16_t binaryAddress;
static int callAddress = -1;                                                        // what to CALL,
static char text[TEXT_SIZE] = "";                                                   // and what to type

bool LOADIsWaiting(void) { return program[0] != '\0' || binary[0] != '\0' || callAddress >= 0 || text[0] != '\0'; }
int LOADTextLeft(void) { return strlen(text); }

static void _LeaveTitle(void) { if (KBCTyping() == 0) KBCType("\r"); }                // Any key does it.

/**
 * @brief      Start the COMX again, and load a program when BASIC is ready.
 *
 * @param[in]  name  A .comx file
 * @param[in]  run   And run it
 *
 * @return     false if there is no such file.
 */
bool COMXLoad(const char *name,bool run) {
    char found[FS_MAXFILENAMESIZE+1];
    if (!_Find(name,found)) return false;
    strcpy(program,found);runProgram = run;
    COMXStart();
    _LeaveTitle();
    return true;
}

bool COMXLoadBinary(const char *name,uint16_t address) {
    if (!_Find(name,binary)) { binary[0] = '\0';return false; }
    binaryAddress = address;
    COMXStart();
    _LeaveTitle();
    return true;
}

void COMXCall(uint16_t address) {
    callAddress = address;
    if (!TRAPHasStarted()) _LeaveTitle();
}

void COMXTypeText(const char *t) {
    if (TRAPHasStarted()) { KBCType(t);return; }
    snprintf(text + strlen(text),TEXT_SIZE - strlen(text),"%s",t);
    _LeaveTitle();
}

int COMXTypingLeft(void) { return KBCTyping() + LOADTextLeft(); }
bool COMXIsReady(void) { return TRAPIsWaiting() && KBCTyping() == 0; }

static void _TypeCall(uint16_t address) {
    char command[24];
    snprintf(command,sizeof(command),"CALL(@%04X)\r",address);
    KBCType(command);
}

/**
 * @brief      BASIC is ready, for the first time.
 */
void LOADStarted(void) {
    LOADRESULT r;
    if (binary[0] != '\0') {
        const int size = _Read(binary);
        if (size >= 0) _Copy(binaryAddress,file,_Least(size,0x10000 - binaryAddress));
        else LOG("%s can't be read",binary);
    }
    if (program[0] != '\0') {
        if (!LOADFile(program,LOAD_ANY,&r)) LOG("%s : %s",program,r.error);
        else if (runProgram && r.type == COMX_BINARY) _TypeCall(r.exec);
        else if (runProgram && r.type != COMX_DATA) KBCType("RUN\r");
        else if (r.type == COMX_BINARY) LOG("Machine code : run it with CALL(@%04X)",r.exec);
    }
    if (callAddress >= 0) _TypeCall(callAddress);
    KBCType(text);
    program[0] = binary[0] = text[0] = '\0';callAddress = -1;
}
