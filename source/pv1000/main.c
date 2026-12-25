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
//
//      Runs the PV-1000 in real time, 59.30 frames a second. Scroll Lock stops it, in the debugger (the
//      runtime's -debug starts it stopped), and Print Screen opens the menu. It has no ROM of its own :
//      a cartridge is all there is.
//
//      In the runtime, these options can be given too (help.txt) :
//
//          -cart <file>        The cartridge. -load is the same
//          -speed <n>          Run at n times the speed, 1-16 ; 0 (or max) is flat out
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save memory, all 64K as the Z80 sees it, when it closes
//          -wav <file>         Record the sound, and don't play it
//          -start <n>          Press Start for 10 frames, from frame n
//          -portlog            Log the writes to the ASIC's ports
//

#include "pv1000.h"
#include "input.h"
#include "menu.h"
#include "asic_module.h"                                                          // (-wav : the sound source)
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

static const char *cartOption = NULL;
static const char *screenshot = NULL,*dumpFile = NULL;
static int speedOption = -1,framesOption = 0,startOption = -1;
static bool portLogOption = false;
#ifdef RUNTIME
static const char *wavOption = NULL;                                                // -wav <file> : record the sound
static FILE *wavFile = NULL;
static uint32_t wavSamples = 0;                                                     // Written so far
#define WAV_FRAME_US    (16864)                                                     // A frame, at real speed
static uint64_t wavDue = 0;                                                         // Samples x 1,000,000 owed
#endif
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
        if (strcmp(option,"-cart") == 0 || strcmp(option,"-load") == 0) cartOption = value;
        if (strcmp(option,"-speed") == 0) speedOption = (strcasecmp(value,"max") == 0) ? 0 : atoi(value);
        if (strcmp(option,"-screenshot") == 0) screenshot = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-frames") == 0) framesOption = atoi(value);
        if (strcmp(option,"-start") == 0) startOption = atoi(value);
        #ifdef RUNTIME
        if (strcmp(option,"-wav") == 0) wavOption = value;
        #endif
        #ifdef ACCESS_TEST
        if (strcmp(option,"-access") == 0) accessFile = value;
        if (strcmp(option,"-random") == 0) randomOption = strtoul(value,NULL,0);
        if (strcmp(option,"-seconds") == 0) secondsOption = atoi(value);
        #endif
    }
}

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
 * @brief      Save memory, for -dump.
 *
 * @return     false if it can't be.
 */
static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    for (int a = 0;a < 0x10000;a++) fputc(PVReadMemory(a),f);
    return fclose(f) == 0;
}

#ifdef RUNTIME
//
//      -wav <file> : the sound recorded, as a WAV (16 bit mono, at the sound output's rate).
//      The sound output isn't used, so it is right whatever the speed is : each frame, the samples
//      its time is worth are taken from the sound source, and written. The header is written again at the end, with the size.
//
static void _WavHeader(void) {
    uint32_t rate = SNDGetSampleFrequency(),bytes = wavSamples * 2;
    uint8_t h[44] = { 'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,
                      1,0,1,0 };                                                    // PCM, mono
    #define WPUT32(o,v) { h[o] = (v) & 0xFF;h[o+1] = ((v) >> 8) & 0xFF;h[o+2] = ((v) >> 16) & 0xFF;h[o+3] = (v) >> 24; }
    WPUT32(4,36 + bytes);WPUT32(24,rate);WPUT32(28,rate * 2);
    h[32] = 2;h[34] = 16;                                                           // 2 bytes a sample, 16 bits
    memcpy(h + 36,"data",4);WPUT32(40,bytes);
    fseek(wavFile,0,SEEK_SET);
    fwrite(h,1,sizeof(h),wavFile);
    fseek(wavFile,0,SEEK_END);
}

static void _WavOpen(void) {
    wavFile = fopen(wavOption,"wb");
    if (wavFile == NULL) { LOG("Can't write %s",wavOption);return; }
    _WavHeader();                                                                   // (Room for it : filled in later.)
}

static void _WavFrame(void) {
    if (wavFile == NULL) return;
    wavDue += (uint64_t)SNDGetSampleFrequency() * WAV_FRAME_US;                      // This frame's samples
    int16_t stereo[2 * 256];
    while (wavDue >= 1000000) {
        int n = (int)(wavDue / 1000000);
        if (n > 256) n = 256;
        ASICSoundRender(stereo,n);
        for (int i = 0;i < n;i++) fwrite(&stereo[2 * i],2,1,wavFile);               // The left : mono
        wavSamples += n;wavDue -= (uint64_t)n * 1000000;
    }
}

static void _WavClose(void) {
    if (wavFile == NULL) return;
    _WavHeader();
    fclose(wavFile);
    LOG("Saved %s",wavOption);
    wavFile = NULL;
}
#endif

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

#ifdef ACCESS_TEST
/**
 * @return     true if the cartridge test's time is up.
 */
static bool _TestDone(void) { return secondsOption > 0 && COMClock() >= secondsOption * 1000; }
#endif

/**
 * @brief      The first frame is about to be run, or the next : anything the options want of it.
 */
static void _BeforeFrame(void) {
    const int frame = PVGetFrameCount();
    if (startOption >= 0) PVPressStart(frame >= startOption && frame < startOption + 10);
    if (framesOption > 0 && frame + 1 >= framesOption) PVDrawNextFrame();           // (The last one's is the picture.)
}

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
    PVInitialise();
    static const CTLMENU menu = { MEN_ROWS,MEN_COLUMNS,MENIsOpen,MENGetSelected,MENGetText };
    CTLSetMenu(&menu);INPInitialise();
    SETLoad();
    _Options();
    if (speedOption >= 0) PVSetSpeed(speedOption);
    PVSetPortLog(portLogOption);
    if (cartOption != NULL) PVInsertCartridge(cartOption);
    #ifdef RUNTIME
    if (wavOption != NULL) { SNDMute(true);_WavOpen(); }                            // (Or it would be taken twice.)
    #endif
    #ifdef ACCESS_TEST
    if (randomOption != 0) PVJoystickRandom(randomOption);
    #endif
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);                                                          // Commands work in the debugger too.
    #endif
    LOG("Casio PV-1000 running : Print Screen the menu, Scroll Lock the debugger");
    while (COMAppRunning()) {
        PROFILE_START();
        CTLUpdate();                                                                // Commands from control.py
        PROFILE_NEXT(PROF_CONTROL);
        if (MENUpdate()) { COMUpdate();continue; }                                  // It is open : the PV-1000 is stopped
        INPUpdate();
        _BeforeFrame();
        PROFILE_NEXT(PROF_MENU);
        const bool frame = PVUpdate();
        _profileTime = PVCycleCount();                                              // (PVRunFrame() counts its own.)
        #ifdef RUNTIME
        if (frame) _WavFrame();
        #endif
        if (frame && framesOption > 0 && (int)PVGetFrameCount() >= framesOption) break;
        #ifdef ACCESS_TEST
        if (_TestDone()) break;
        #endif
        COMUpdate();
        PROFILE_NEXT(PROF_UPDATE);
    }
    #ifdef RUNTIME
    _WavClose();
    #endif
    #ifdef ACCESS_TEST
    LOG("%u frames",PVGetFrameCount());
    if (accessFile != NULL) _AccessRecord(accessFile);
    #endif
    if (screenshot != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
