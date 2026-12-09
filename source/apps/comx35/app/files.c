// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      files.c
//      Purpose :   Reading and writing whole files.
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Files are in the root of the USB key on the board, and in the storage directory in
//      the runtime (source/runtime/storage, which links to the software directory). Names
//      are matched ignoring case, with or without .comx on the end. In the runtime, a name
//      that is a path to a file on the host (from the command line) is read from there.
//

#include "comx35.h"

/**
 * @brief      Compare names, ignoring case.
 */
static bool FILESameName(const char *a,const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (tolower((uint8_t)*a) != tolower((uint8_t)*b)) return false;
        a++;b++;
    }
    return *a == *b;
}

/**
 * @brief      Find a file, ignoring case, with or without .comx.
 *
 * @param[in]  name   Name wanted
 * @param      found  Its real name
 * @param[in]  size   Room for it
 *
 * @return     true if found.
 */
bool FILEFind(const char *name,char *found,int size) {
    char withExtension[FS_MAXFILENAMESIZE+8];
    snprintf(withExtension,sizeof(withExtension),"%s.comx",name);
    if (!USBIsFileSystemAvailable()) return false;
    int32_t dir = FSOpenDirectory("/");
    if (dir < 0) return false;
    FSOBJECTINFO info;
    bool isFound = false;
    while (!isFound && FSReadDirectory(dir,&info) == 0) {
        if (info.isDirectory) continue;
        if (FILESameName(info.name,name) || FILESameName(info.name,withExtension)) {
            snprintf(found,size,"%s",info.name);
            isFound = true;
        }
    }
    FSCloseDirectory(dir);
    return isFound;
}

/**
 * @brief      Read a whole file.
 *
 * @param[in]  name     Its name
 * @param      buffer   Where to put it
 * @param[in]  maxSize  Room there
 *
 * @return     Bytes read, -1 if it could not be found or read.
 */
int FILELoad(const char *name,uint8_t *buffer,int maxSize) {
    #ifdef RUNTIME
    FILE *f = fopen(name,"rb");                                                     // A file on the host.
    if (f != NULL) {
        int size = (int)fread(buffer,1,maxSize,f);
        fclose(f);
        return size;
    }
    #endif
    char found[FS_MAXFILENAMESIZE+1];
    if (!FILEFind(name,found,sizeof(found))) return -1;
    int32_t handle = FSOpen(found);
    if (handle < 0) return -1;
    int size = 0;
    while (size < maxSize) {
        int32_t n = FSRead(handle,buffer + size,maxSize - size);
        if (n <= 0) break;
        size += n;
    }
    FSClose(handle);
    return size;
}

/**
 * @brief      Write a whole file, replacing it if it is there (found as FILEFind() does) ;
 *             a new one has .comx added if the name has no extension.
 *
 * @return     true if it worked.
 */
bool FILESave(const char *name,const uint8_t *data,int size) {
    if (!USBIsFileSystemAvailable()) return false;
    char found[FS_MAXFILENAMESIZE+1];
    const char *target = found;
    if (!FILEFind(name,found,sizeof(found))) {                                      // New : .comx added if no extension
        snprintf(found,sizeof(found),strchr(name,'.') == NULL ? "%s.comx" : "%s",name);
    }
    if (FSCreate((char *)target) < 0) return false;
    int32_t handle = FSOpen((char *)target);
    if (handle < 0) return false;
    bool ok = FSWrite(handle,(void *)data,size) >= 0;
    FSClose(handle);
    return ok;
}
