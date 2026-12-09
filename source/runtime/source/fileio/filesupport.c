// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      filesupport.c
//      Purpose :   File I/O Support routines
//      Date :      4th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include "usb_module.h"
#include "usb_module_local.h"
#include "sys/stat.h"
#include "errno.h"
#include "dirent.h"
#include <SDL3/SDL.h>

#define MAXFILESDIRS    (8)                                                         // Max # of files/directories open.

//
//      Each represents a file or directory.
//
struct _filedirRecord {
    enum { Unused, File, Directory } type;                                          // What each record holds.
    union {
        FILE *file;                                                                 // FatFS file structure
        DIR  *directory;                                                            // Directory object structure.
    } ff;
} fsObject[MAXFILESDIRS];

/**
 * @brief      Initialise the file system wrapper.
 */
void FSInitialise(void) {
    for (int i = 0;i < MAXFILESDIRS;i++) fsObject[i].type = Unused;                 // Set all types to unused.
    FSCDInitialise();                                                               // Initialise the chdir() tracking.
}

/**
 * @brief      Validate a handle and convert it to the appropriate form (DIR or
 *             FIL) as a void.
 *
 * @param[in]  handle       File or Directory Handle
 * @param[in]  isDirectory  if true, expecting a directory, if false, expecting
 *                          a file.
 * @param      fsObjectPtr  pointer to a pointer to store the FIL or DIR
 *                          reference.
 *
 * @return     Error Code or 0
 */
int32_t FSGetValidateHandle(int32_t handle, bool isDirectory,void **fsObjectPtr) {
    if (handle < 0 || handle >= MAXFILESDIRS) return FSERR_BADHANDLE;               // Handle out of range.
    if (fsObject[handle].type == Unused) return FSERR_BADHANDLE;                    // Not actually in use
    if (fsObject[handle].type != (isDirectory ? Directory:File)) return FSERR_TYPE; // Wrong type of handle.
    *fsObjectPtr = (void *)&(fsObject[handle].ff);                                  // Return pointer to file/directory part.
    return 0;
}

/**
 * @brief      Map a FATFS Error code onto a USB Module one.
 *
 * @return     Error code (or 0 if no error)
 */
int32_t FSMapErrorCode(void) {
    int32_t e;
    switch(errno) {
        case 0:
            e = 0;break;
        case ENOENT:
            e = FSERR_EXIST;break;
        default:
            e = FSERR_SYSTEM;break;
    }
    return e;
}

/**
 * @brief      Is there a directory at this path ?
 */
static bool FSIsDirectory(const char *path) {
    struct stat st;
    return stat(path,&st) == 0 && S_ISDIR(st.st_mode);
}

/**
 * @brief      Find the storage directory, the first time it is needed, so the program
 *             can be run from anywhere :
 *
 *             1) storage, or software, in the current directory (make run runs it from
 *                source/runtime, where storage links to software ; or the project root).
 *             2) Next to the program, or in the directories above it : storage, software,
 *                or runtime/storage (so build/comx35 finds software, and
 *                source/apps/comx35/build/emulator/runtime finds source/runtime/storage).
 *             3) Otherwise storage in the current directory, as before.
 *
 * @return     The directory, ending in a separator (or empty for the current one).
 */
static const char *FSStorageDirectory(void) {
    static char storage[1024];
    static bool found = false;
    if (found) return storage;
    found = true;
    static const char *names[] = { "storage","software","runtime/storage",NULL };
    for (int i = 0;i < 2;i++) {                                                     // The current directory
        if (FSIsDirectory(names[i])) {
            snprintf(storage,sizeof(storage),"%s/",names[i]);
            printf("Storage : %s\n",storage);
            return storage;
        }
    }
    const char *base = SDL_GetBasePath();                                           // Where the program is, and above.
    if (base != NULL) {
        char up[512] = "";
        for (int level = 0;level < 6;level++) {
            for (int i = 0;names[i] != NULL;i++) {
                snprintf(storage,sizeof(storage),"%s%s%s",base,up,names[i]);
                if (FSIsDirectory(storage)) {
                    strncat(storage,"/",sizeof(storage)-strlen(storage)-1);
                    printf("Storage : %s\n",storage);
                    return storage;
                }
            }
            strncat(up,"../",sizeof(up)-strlen(up)-1);
        }
    }
    strcpy(storage,"storage/");                                                     // Not found : as it always was.
    return storage;
}

/**
 * @brief      Preprocess a file or directory name
 *
 * @param      pFileName  pointer to the file name string.
 *
 * @return     true if valid, false if too long.
 */

bool FSProcessFileName(char **pFileName) {
    static char buffer[512];
    char *p;
    char *name = FSCDMapCurrentName(*pFileName);                                    // Make it absolute.
    if (name == NULL) return false;                                                 // Too long.
    if (snprintf(buffer,sizeof(buffer),"%s%s",FSStorageDirectory(),name) >= (int)sizeof(buffer))  // Prefix with storage directory
        return false;                                                               // Too long.
    while (p = strstr(buffer,"//"),p != NULL) {                                     // Remove any double slashes. Don't think Linux minds
        memmove(p,p+1,strlen(p+1)+1);                                               // but Windows uses it as a server marker ?
                                                                                    // (memmove : strcpy must not overlap.)
    }
    #if BACKSLASH==1                                                                // Make windows slashes correct. 
    p = buffer;
    while (*p != '\0') {
        if (*p == '/') *p = '\\';
        p++;
    }
    #endif
    *pFileName = buffer;
    return true;
}

/**
 * @brief      Allocate a record to be used to hold a file or directory object
 *
 * @param[in]  isDirectory  true for directory, false for file
 *
 * @return     handle of the record to used or -1 if none available.
 */
int32_t FSAllocateRecord(bool isDirectory) {
    for (int32_t i = 0;i < MAXFILESDIRS;i++) {
        if (fsObject[i].type == Unused) {
            fsObject[i].type = isDirectory ? Directory : File;
            return i;
        }
    }
    return -1;
}

/**
 * @brief      Free a record in the file/directory structure.
 *
 * @param[in]  handle  The handle
 */
void FSFreeRecord(int32_t handle) {
    fsObject[handle].type = Unused;
}
