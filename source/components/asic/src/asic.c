// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      asic.c
//      Purpose :   The uPD65010 : its ports, the interrupts, and the time the Z80 gets.
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ports (documents/development/hardware.md, section 5) :
//
//          $F8-$FA  W  square wave periods         $FB  W  sound control
//          $FC      W  interrupt enables           $FC  R  1000 JJMP : P2's inputs, causes
//          $FD      W  joystick rows, ack. P       $FD  R  1000 CCCC : columns, ack. M
//          $FE      W  tile map / pattern RAM      $FF  W  AAAF DBGR : patterns, display
//
//      Two interrupts share INT : the matrix scan one (M, bit 1), at the end of lines
//      195, 199 ... 255, and the prerender one (P, bit 0), at the end of line 255. Either
//      holds INT until acknowledged, or until its enable bit is cleared.
//
//      The other ports read $FF.
//
//      The enhancements (documents/enhancements.md) are ports $00-$02, write only : the
//      control register, and the Tile Mask's and the sprites' tables.
//

#include "asic_local.h"

#define IRQ_PRERENDER   (0x01)
#define IRQ_MATRIX      (0x02)
#define FIRST_IRQ_LINE  (195)
#define LAST_IRQ_LINE   (255)

ASICREADFUNCTION asicBus;
const uint8_t *const *asicPagesNormal;                                              // Memory as 1K pages (or NULL)
const uint8_t *const *asicPagesRAM32;
uint8_t asicRegister[8];
uint8_t asicEnhanced[3];
static ASICJOYSTICKFUNCTION joystickRead;
static uint8_t irqEnabled,irqActive;

/**
 * @brief      Set the ASIC up.
 *
 * @param[in]  bus         Reads memory, as the ASIC sees it (for the tiles)
 * @param[in]  joystick    Gives the columns for the rows selected
 * @param[in]  sampleRate  The sound output's rate
 */
void ASICInitialise(ASICREADFUNCTION bus,ASICJOYSTICKFUNCTION joystick,int sampleRate) {
    asicPagesNormal = asicPagesRAM32 = NULL;                                        // (Until given : the bus.)
    asicBus = bus;
    joystickRead = joystick;
    ASICSoundSetRate(sampleRate);
    ASICReset();
}

/**
 * @brief      Give the renderer memory as pages : faster than the bus function.
 *
 * @param[in]  normal  64 pointers, each to 1K : memory as normal
 * @param[in]  ram32   The same, with 32K of RAM ($8000-$FFFF)
 */
void ASICSetMemoryPages(const uint8_t *const *normal,const uint8_t *const *ram32) {
    asicPagesNormal = normal;
    asicPagesRAM32 = ram32;
}

/**
 * @brief      Reset : every register 0, except the tile map at $B800 (as every game
 *             uses), and no interrupts. (The real values at power on aren't known.)
 */
void ASICReset(void) {
    memset(asicRegister,0,sizeof(asicRegister));
    memset(asicEnhanced,0,sizeof(asicEnhanced));
    asicRegister[REG_TILEMAP] = 0xB8;
    irqEnabled = irqActive = 0;
    ASICSoundReset();
    ASICVideoReset();
}

static uint8_t _Columns(void) {
    return joystickRead(asicRegister[5] & 0x0F) & 0x0F;
}

uint8_t ASICPeek(uint8_t port) {
    if (port == 0xFC) return 0x80 | (_Columns() & 0x0C) | irqActive;
    if (port == 0xFD) return 0x80 | _Columns();
    return 0xFF;
}

uint8_t ASICRead(uint8_t port) {
    uint8_t n = ASICPeek(port);
    if (port == 0xFD) irqActive &= ~IRQ_MATRIX;                                     // Reading $FD : the matrix IRQ
    return n;
}

void ASICWrite(uint8_t port,uint8_t data) {
    if (port < 0xF8) return;
    asicRegister[port - 0xF8] = data;
    switch (port) {
        case 0xF8: case 0xF9: case 0xFA: case 0xFB:
            ASICSoundWrite(port,data);
            break;
        case 0xFC:                                                                  // Disabling acknowledges.
            irqEnabled = data & (IRQ_MATRIX | IRQ_PRERENDER);
            irqActive &= irqEnabled;
            break;
        case 0xFD:                                                                  // Writing $FD : the prerender IRQ
            irqActive &= ~IRQ_PRERENDER;
            break;
    }
}

bool ASICIRQ(void) {
    return irqActive != 0;
}

uint8_t ASICGetRegister(int n) {
    return asicRegister[n & 7];
}

/**
 * @brief      The enhancements' ports (documents/enhancements.md). Every write to the
 *             control register ($00) draws every line again, and goes to the sound too
 *             (bit 6). The sound's ports ($10-$14, $20-$24, $30-$34) go to the sound.
 *
 * @param[in]  port  $00-$02, $10-$14, $20-$24, $30-$34
 * @param[in]  data  The value
 */
void ASICWriteEnhanced(uint8_t port,uint8_t data) {
    if (port >= 0x10) {                                                             // The sound's blocks ($10-$14,
        ASICSoundWrite(port,data);                                                  // $20-$24, $30-$34)
        return;
    }
    if (port > 2) return;
    asicEnhanced[port] = data;
    if (port == 0) {                                                                // The control register : the
        ASICRedrawAll();                                                            // picture is drawn again, and
        ASICSoundWrite(port,data);                                                  // the sound needs bit 6.
    }
}

uint8_t ASICGetEnhanced(int n) {
    return (n >= 0 && n < 3) ? asicEnhanced[n] : 0;
}

/**
 * @brief      The time the Z80 has in a line : all of it, except on the lines of tiles
 *             when the display is on, where the ASIC has the bus for 248 pixel clocks.
 *
 * @param[in]  line  The line, 0 the first of tiles
 *
 * @return     Pixel clocks (a T-state is 1.25 of them).
 */
int ASICCPUPixels(int line) {
    if (asicEnhanced[0] & ASIC_CTL_FAST) return ASIC_LINE_PIXELS;                      // (Faster : never stopped.)
    if (line < ASIC_ACTIVE_LINES && !(asicRegister[REG_DISPLAY] & DISPLAY_OFF)) return ASIC_LINE_PIXELS - ASIC_BUSREQ_PIXELS;
    return ASIC_LINE_PIXELS;
}

/**
 * @brief      The end of a line, after ASICVideoLine() : make its sound, raise its interrupts.
 *
 * @param[in]  line  The line, 0 the first of tiles
 */
void ASICEndLine(int line) {
    ASICSoundRun(ASIC_LINE_PIXELS);
    if (line >= FIRST_IRQ_LINE && line <= LAST_IRQ_LINE && ((line - FIRST_IRQ_LINE) & 3) == 0) {
        irqActive |= IRQ_MATRIX & irqEnabled;
        if (line == LAST_IRQ_LINE) irqActive |= IRQ_PRERENDER & irqEnabled;
    }
}
