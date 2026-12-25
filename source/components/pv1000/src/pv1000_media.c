// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pv1000_media.c
//      Purpose :   Files : the cartridge.
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Media files are on the storage (the SD card ; the runtime's storage directory). In
//      the runtime, a name that is a file on the PC is that file instead, so the command
//      line can name anything.
//
//      A cartridge is a ROM image : 8K, 16K or 32K, at $0000. A smaller one is repeated
//      through the 32K, as the address lines it doesn't use are ignored.
//

#include "pv1000_local.h"
#include "storage_module.h"
#ifdef RUNTIME
#include <stdio.h>
#include <sys/stat.h>
#endif

static char cartridgeName[FS_NAME_SIZE];
static bool haveCartridge = false;

#ifdef RUNTIME
static bool _IsHostFile(const char *name) {
    struct stat st;
    return stat(name,&st) == 0 && S_ISREG(st.st_mode);
}
#endif

/**
 * @brief      Read a whole file.
 *
 * @param[in]  name  The file
 * @param      size  Its size
 *
 * @return     Its bytes (malloc'd), or NULL.
 */
uint8_t *PVLoadFile(const char *name,uint32_t *size) {
    uint8_t *data = NULL;
    uint32_t n = 0,room = 0;
    #ifdef RUNTIME
    if (_IsHostFile(name)) {
        FILE *f = fopen(name,"rb");
        if (f == NULL) return NULL;
        fseek(f,0,SEEK_END);n = ftell(f);fseek(f,0,SEEK_SET);
        data = malloc(n + 1);
        if (data != NULL && fread(data,1,n,f) != n) { free(data);data = NULL; }
        fclose(f);
        *size = n;
        return data;
    }
    #endif
    if (!STGIsAvailable()) return NULL;
    int32_t h = FSOpen((char *)name);
    if (h < 0) return NULL;
    while (true) {
        if (n == room) {
            room = (room == 0) ? 0x8000 : room * 2;
            uint8_t *more = realloc(data,room);
            if (more == NULL) { free(data);FSClose(h);return NULL; }
            data = more;
        }
        int32_t got = FSRead(h,data + n,room - n);
        if (got <= 0) break;
        n += got;
    }
    FSClose(h);
    *size = n;
    return data;
}

/**
 * @brief      Put a cartridge in, and reset.
 *
 * @param[in]  name  The ROM file ; NULL none.
 *
 * @return     true if it is in.
 */
bool PVInsertCartridge(const char *name) {
    uint8_t *area = PVCartridgeArea();
    if (name == NULL) {
        memset(area,0xFF,CART_SIZE);
        haveCartridge = false;
        LOG("Cartridge : none");
        PVReset();
        return true;
    }
    uint32_t size;
    uint8_t *data = PVLoadFile(name,&size);
    if (data == NULL) { LOG("Can't load %s",name);return false; }
    if (size == 0 || size > CART_SIZE) { LOG("%s isn't a cartridge (up to 32K)",name);free(data);return false; }
    uint32_t block = 0x2000;                                                        // The ROM size : 8K, 16K or 32K
    while (block < size) block *= 2;
    memset(area,0xFF,CART_SIZE);
    for (uint32_t a = 0;a < CART_SIZE;a += block) memcpy(area + a,data,size);
    free(data);
    strncpy(cartridgeName,name,FS_NAME_SIZE - 1);
    cartridgeName[FS_NAME_SIZE - 1] = '\0';
    haveCartridge = true;
    LOG("Cartridge : %s (%uK)",cartridgeName,(unsigned)(size / 1024));
    PVReset();
    return true;
}

const char *PVGetCartridge(void) {
    return haveCartridge ? cartridgeName : NULL;
}
