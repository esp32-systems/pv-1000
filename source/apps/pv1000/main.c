// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Casio PV-1000 emulator
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "pv1000.h"
#include <string.h>
#include <strings.h>
#include <stdlib.h>

static const char *cartOption = NULL;
static const char *screenshot = NULL;
static int speedOption = -1,framesOption = 0,startOption = -1;
static bool portLogOption = false;
#ifdef ACCESS_TEST
static const char *accessFile = NULL;                                               // -access <file> : the record
static uint32_t randomOption = 0;                                                   // -random <seed> : random presses
static uint32_t secondsOption = 0;                                                  // -seconds <n> : stop after n seconds
#endif

/**
 * @brief      Read the command line (the runtime's ; the board has none).
 */
static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-portlog") == 0) portLogOption = true;
        if (value == NULL) continue;
        if (strcmp(option,"-cart") == 0) cartOption = value;
        if (strcmp(option,"-speed") == 0) speedOption = (strcasecmp(value,"max") == 0) ? 0 : atoi(value);
        if (strcmp(option,"-screenshot") == 0) screenshot = value;
        if (strcmp(option,"-frames") == 0) framesOption = atoi(value);
        if (strcmp(option,"-start") == 0) startOption = atoi(value);
        #ifdef ACCESS_TEST
        if (strcmp(option,"-access") == 0) accessFile = value;
        if (strcmp(option,"-random") == 0) randomOption = strtoul(value,NULL,0);
        if (strcmp(option,"-seconds") == 0) secondsOption = atoi(value);
        #endif
    }
}

/**
 * @brief      Save the display as a 24 bit BMP (-screenshot).
 */
static void _Screenshot(const char *name) {
    uint8_t *fb = DSPGetFrameBuffer();
    FILE *f = fopen(name,"wb");
    if (f == NULL || fb == NULL) { LOG("Can't write %s",name);if (f) fclose(f);return; }
    uint32_t size = 54 + DSP_STRIDE * DSP_HEIGHT;
    uint8_t header[54] = { 'B','M' };
    #define PUT32(o,v) { header[o] = (v) & 0xFF;header[o+1] = ((v) >> 8) & 0xFF;header[o+2] = ((v) >> 16) & 0xFF;header[o+3] = (v) >> 24; }
    PUT32(2,size);PUT32(10,54);PUT32(14,40);PUT32(18,DSP_WIDTH);PUT32(22,DSP_HEIGHT);
    header[26] = 1;header[28] = 24;
    PUT32(34,DSP_STRIDE * DSP_HEIGHT);
    fwrite(header,1,54,f);
    for (int y = DSP_HEIGHT - 1;y >= 0;y--) fwrite(fb + y * DSP_STRIDE,1,DSP_STRIDE,f);
    fclose(f);
    LOG("Saved %s",name);
}

#ifdef ACCESS_TEST
/**
 * @brief      The cartridge test's record (-access) : the access bits of each address,
 *             then each port's, then the PCs (each two bytes, low first) in the same order.
 */
static void _AccessRecord(const char *name) {
    FILE *f = fopen(name,"wb");
    if (f == NULL) { LOG("Can't write %s",name);return; }
    fwrite(pvAccess,1,sizeof(pvAccess),f);
    fwrite(pvPortAccess,1,sizeof(pvPortAccess),f);
    for (int i = 0;i < 0x10000;i++) { fputc(pvAccessPC[i] & 0xFF,f);fputc(pvAccessPC[i] >> 8,f); }
    for (int i = 0;i < 0x100;i++) { fputc(pvPortPC[i] & 0xFF,f);fputc(pvPortPC[i] >> 8,f); }
    fclose(f);
    LOG("Saved %s",name);
}
#endif

/**
 * @brief      Run the PV-1000.
 *
 * @return     Never returns on the board.
 */
int MAINPROGRAM(void) {
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    STGInitialise();
    _Options();
    PVInitialise();
    if (speedOption >= 0) PVSetSpeed(speedOption);
    PVSetPortLog(portLogOption);
    if (cartOption != NULL) PVInsertCartridge(cartOption);
    #ifdef ACCESS_TEST
    if (randomOption != 0) PVJoystickRandom(randomOption);
    #endif
    LOG("Casio PV-1000 running : F12 the menu, F10 the debugger");
    uint64_t next = COMClockMicroseconds(),busy = 0,emulated = 0;
    uint32_t frames = 0,totalFrames = 0;
    while (COMAppRunning()) {
        PROFILE_START();
        CTLUpdate();                                                                // control.py's commands
        PROFILE_NEXT(PROF_CONTROL);
        bool menu = PVMenuUpdate() || CTLIsPaused();
        PROFILE_NEXT(PROF_MENU);
        uint64_t now = COMClockMicroseconds();
        if (PVIsFlatOut()) next = now;                                              // Flat out : no waiting.
        if (now >= next && !menu) {
            if (now - next > 200000) next = now;                                    // Too far behind : catch up.
            if (startOption >= 0) PVPressStart(totalFrames >= (uint32_t)startOption && totalFrames < (uint32_t)startOption + 10);
            if (framesOption > 0 && (int)totalFrames + 1 >= framesOption) PVDrawNextFrame();   // (The one shot.)
            PROFILE_NEXT(PROF_WAIT);
            PVRunFrame();
            _profileTime = COMGetCycleCount();                                      // (PVRunFrame() counts its own.)
            CTLFrameDone();
            next += PVFrameMicroseconds();
            emulated += PVFrameMicroseconds();
            busy += COMClockMicroseconds() - now;
            totalFrames++;
            #ifdef ACCESS_TEST
            if (secondsOption > 0 && COMClock() >= secondsOption * 1000) {          // Time up : the record, then stop.
                LOG("%u frames",totalFrames);
                if (accessFile != NULL) _AccessRecord(accessFile);
                SYSExit(0);
            }
            #endif
            if (framesOption > 0 && (int)totalFrames >= framesOption) {
                if (screenshot != NULL) _Screenshot(screenshot);
                #ifdef ACCESS_TEST
                if (accessFile != NULL) _AccessRecord(accessFile);
                #endif
                #ifdef RUNTIME
                SYSExit(0);
                #endif
                framesOption = 0;
            }
            if (++frames == 300) {                                                  // Every 300 frames, how busy.
                LOG("%u%% busy (Z80 %u%%, ASIC %u%%), %uK free",
                    (unsigned)(busy * 100 / emulated),
                    (unsigned)(pvTimeCPU * 100 / emulated),(unsigned)(pvTimeVideo * 100 / emulated),
                    (unsigned)(COMGetFreeSystemMemory() / 1024));
                frames = 0;busy = emulated = 0;pvTimeCPU = pvTimeVideo = 0;
            }
        }
        PROFILE_NEXT(PROF_WAIT);                                                    // (Waiting, and the frame's own.)
        COMUpdate();
        PROFILE_NEXT(PROF_UPDATE);
    }
    return 0;
}
