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
//      The chip is run a scanline at a time by the machine (see documents/development/hardware.md) :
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
//
//      Memory as pages, for the renderer : 64 pages of 1K each, $0000-$FFFF, each a pointer
//      to its 1K. One table is memory as normal, the other with 32K of RAM (ASIC_CTL_RAM32) :
//      each line picks the one its control register says. Reading memory so is much faster
//      than calling the bus function for each byte. Not given (NULL), the bus function is
//      used (the cartridge test does that, so the ASIC's reads are noted).
//
#define ASIC_PAGE_SHIFT     (10)                                                    // 1K pages
#define ASIC_PAGES          (0x10000 >> ASIC_PAGE_SHIFT)                            // 64 of them
void ASICSetMemoryPages(const uint8_t *const *normal,const uint8_t *const *ram32);
void ASICReset(void);
uint8_t ASICRead(uint8_t port);                                                     // $F8-$FF (reading $FD acknowledges)
uint8_t ASICPeek(uint8_t port);                                                     // The same, without side effects
void ASICWrite(uint8_t port,uint8_t data);                                          // $F8-$FF
bool ASICIRQ(void);                                                                 // The Z80's INT line
int ASICCPUPixels(int line);                                                        // Pixel clocks the Z80 has in a line
void ASICEndLine(int line);                                                         // Sound, interrupts (after ASICVideoLine)
uint8_t ASICGetRegister(int n);                                                     // As last written, $F8 + n

//
//      The enhancements (documents/enhancements.md) : ports $00-$02, all $00 after a reset.
//
#define ASIC_CTL_RAM32      (0x01)                                                  // $00 : 32K of RAM at $8000-$FFFF
#define ASIC_CTL_ROMWRITE   (0x02)                                                  //       $0000-$7FFF can be written
#define ASIC_CTL_FAST       (0x04)                                                  //       the CPU runs faster
#define ASIC_CTL_WIDE       (0x08)                                                  //       all 32 tile columns shown
#define ASIC_CTL_SPRITES    (0x10)                                                  //       sprites
#define ASIC_CTL_TILEMASK   (0x20)                                                  //       the Tile Mask
#define ASIC_CTL_SOUND      (0x40)                                                  //       the sound's volume, noise, envelope
#define ASIC_EXT_CONTROL    (0)
#define ASIC_EXT_TILEMASK   (1)                                                     // $01 : the Tile Mask table (x 256)
#define ASIC_EXT_SPRITES    (2)                                                     // $02 : the sprite table (x 256)
void ASICWriteEnhanced(uint8_t port,uint8_t data);                                  // $00-$02
uint8_t ASICGetEnhanced(int n);                                                     // $00 + n, as last written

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
void ASICSoundWrite(uint8_t port,uint8_t data);                                     // $F8-$FB, $00, $10-$34
void ASICSoundRun(int pixels);                                                      // Run for this many pixel clocks
void ASICSoundRender(int16_t *stereo,int frames);                                   // The sound source
void ASICSoundClear(void);                                                          // Drop what is waiting
