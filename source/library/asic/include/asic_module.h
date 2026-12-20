// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      asic_module.h
//      Purpose :   The NEC uPD65010G031 : the PV-1000's video, sound, interrupts and ports.
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The chip is run a scanline at a time by the machine (see documents/technical.md) :
//      the Z80 runs for the line's free time (ASICCPUPixels()), then ASICVideoLine() draws
//      the line, and ASICEndLine() makes its sound and raises the interrupts that fall in it.
//
//      Line 0 is the first line of tiles. There are 262 lines, of 288 pixel clocks.
//

#pragma once

#include <stdint.h>
#include <stdbool.h>

#define ASIC_LINES          (262)                                                   // Lines in a frame
#define ASIC_LINE_PIXELS    (288)                                                   // Pixel clocks in a line
#define ASIC_ACTIVE_LINES   (192)                                                   // Lines of tiles
#define ASIC_BUSREQ_PIXELS  (248)                                                   // The Z80 is stopped for these
#define ASIC_CRYSTAL        (17897727)                                              // Hz

typedef uint8_t (*ASICREADFUNCTION)(uint16_t address);                              // The bus, as the ASIC reads it
typedef uint8_t (*ASICJOYSTICKFUNCTION)(uint8_t rows);                              // Rows ($FD bits 0-3) -> columns

void ASICInitialise(ASICREADFUNCTION bus,ASICJOYSTICKFUNCTION joystick,int sampleRate);
void ASICReset(void);
uint8_t ASICRead(uint8_t port);                                                     // $F8-$FF (reading $FD acknowledges)
uint8_t ASICPeek(uint8_t port);                                                     // The same, without side effects
void ASICWrite(uint8_t port,uint8_t data);                                          // $F8-$FF
bool ASICIRQ(void);                                                                 // The Z80's INT line
int ASICCPUPixels(int line);                                                        // Pixel clocks the Z80 has in a line
void ASICEndLine(int line);                                                         // Sound, interrupts (after ASICVideoLine)
uint8_t ASICGetRegister(int n);                                                     // As last written, $F8 + n

//
//      Video (asic_video.c)
//
void ASICVideoReset(void);
void ASICVideoLine(int line);                                                       // Draw a line, if it is shown
void ASICVideoWait(void);                                                           // Until the lines passed on are drawn
void ASICSkipDrawing(bool skip);                                                    // Not drawn (the debugger, flat out)
void ASICRedrawAll(void);                                                           // Every line drawn again

//
//      Sound (asic_sound.c)
//
void ASICSoundSetRate(int rate);                                                    // The output's samples a second
void ASICSoundReset(void);
void ASICSoundWrite(uint8_t port,uint8_t data);                                     // $F8-$FB
void ASICSoundRun(int pixels);                                                      // Run for this many pixel clocks
void ASICSoundRender(int16_t *stereo,int frames);                                   // The sound source
void ASICSoundClear(void);                                                          // Drop what is waiting
