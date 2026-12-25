// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pv1000_machine.c
//      Purpose :   The PV-1000 : memory, I/O, and running a scanline at a time.
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Memory : the cartridge at $0000-$7FFF (an 8K or 16K one repeated through it), the
//      2K of RAM at $8000-$BFFF (8 times ; software uses $B800-$BFFF), nothing above. I/O
//      ports $F8-$FF are the ASIC ; the rest read $FF.
//
//      Everything comes from a 17.897727MHz crystal : the Z80 runs at a fifth of it, a
//      pixel clock is a quarter. A line is 288 pixel clocks (230.4 T-states), a frame 262
//      lines (59.30 a second). On the 192 lines of tiles the ASIC has the bus for 248 of a
//      line's 288 pixel clocks, so the Z80 only gets 32 T-states of them.
//
//      Each line the Z80 runs for its time, then the ASIC draws the line, makes its sound
//      and raises the interrupts in it : basic emulation, not cycle accurate.
//

#include "pv1000_local.h"
#include "sound_module.h"
#include <stdio.h>
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

#define FRAME_PIXELS    (ASIC_LINES * ASIC_LINE_PIXELS)
#define PIXEL_CLOCK     (ASIC_CRYSTAL / 4.0)

//
//      The cartridge is kept twice : as loaded (the media code fills cartridgeLoaded), and
//      as the Z80 sees it. They are only different if the enhancements made $0000-$7FFF
//      writable and the program wrote to it ; a reset copies the one loaded back.
//
static uint8_t cartridgeLoaded[CART_SIZE];                                          // As loaded, never written
static uint8_t cartridge[CART_SIZE];                                                // As the Z80 sees it
//
//      The RAM : 32K, $8000-$FFFF, for the enhancements. Normally only 2K of it is used,
//      at $B800-$BFFF (offset $3800), and it is seen 8 times over $8000-$BFFF.
//
#define RAM_ALL         (0x8000)                                                    // 32K
#define RAM_NORMAL      (0x3800)                                                    // $B800 : where the 2K is
static uint8_t ram[RAM_ALL];
static bool ram32 = false;                                                          // Control bit 0 : all 32K
static bool romWritable = false;                                                    // Control bit 1 : $0000-$7FFF
static bool fastCPU = false;                                                        // Control bit 2 : faster
//
//      The faster CPU (control bit 2) : T-states a line. The most is 30MHz's worth (the cap
//      on the PC) ; on the board it is fitted, frame by frame, to the time there is.
//
#define FAST_MAX_CYCLES (1931)                                                      // 30MHz / 59.30 / 262
#define FAST_MIN_CYCLES (231)                                                       // Never slower than normal
static int fastCycles = FAST_MAX_CYCLES;
static int speed = 1;
static int cyclesOver = 0;                                                          // T-states run past a line's end
static int pixelCredit = 0;                                                         // Fifths of a T-state, carried
static int currentLine = 0;
static bool portLog = false;
static uint8_t portWritten = 0;                                                     // Ports written (the log : the first is shown)
static uint32_t soundWrites[3];                                                     // Notes played on each square (the log)
static uint32_t frameCount = 0;
static bool drawNext = false;                                                       // Draw the next frame, flat out or not
uint64_t pvTimeCPU,pvTimeVideo;
uint64_t pvProfile[PROF_COUNT];
uint64_t pvTStates,pvBusyMicroseconds;                                               // Totals, for STATS

// *******************************************************************************************
//
//                                  Memory, as the Z80 sees it
//
// *******************************************************************************************

//
//      The cartridge test (plan phase 9 : make accesstest) : every Z80 access to memory and
//      ports is noted, and the ASIC's reads of memory, with the PC at the time.
//
#ifdef ACCESS_TEST
uint8_t pvAccess[0x10000];                                                          // ACC_ bits, each address
uint16_t pvAccessPC[0x10000];                                                       // The Z80's PC, the last one
uint8_t pvPortAccess[0x100];                                                        // ACC_IN, ACC_OUT, each port
uint16_t pvPortPC[0x100];
#define NOTE(a,f)       { pvAccess[a] |= (f);pvAccessPC[a] = z80.pc; }
#define NOTEPORT(p,f)   { pvPortAccess[p] |= (f);pvPortPC[p] = z80.pc; }
#else
#define NOTE(a,f)
#define NOTEPORT(p,f)
#endif

//
//      A memory read. $0000-$7FFF the cartridge ; $8000-$FFFF the RAM, all 32K of it with
//      the enhancement, or else the 2K, seen 8 times in $8000-$BFFF, and nothing above.
//
static inline __attribute__((always_inline)) uint8_t _Read(uint16_t a) {
    if (a < 0x8000) return cartridge[a];                                            // The cartridge
    if (ram32) return ram[a - 0x8000];                                              // 32K of RAM
    if (a < 0xC000) return ram[RAM_NORMAL | (a & (RAM_SIZE - 1))];                  // The 2K, mirrored
    return 0xFF;                                                                    // Nothing there
}

//
//      A memory write : the same, except the cartridge, which can only be written with the
//      enhancement.
//
static inline __attribute__((always_inline)) void _Write(uint16_t a,uint8_t d) {
    if (a < 0x8000) {                                                               // The cartridge : read only,
        if (romWritable) cartridge[a] = d;                                          // unless made writable.
    } else if (ram32) {
        ram[a - 0x8000] = d;                                                        // 32K of RAM
    } else if (a < 0xC000) {
        ram[RAM_NORMAL | (a & (RAM_SIZE - 1))] = d;                                 // The 2K, mirrored
    }
}

uint8_t PVReadMemory(uint16_t address) { return _Read(address); }
void PVWriteMemory(uint16_t address,uint8_t data) { _Write(address,data); }
uint32_t PVGetFrameCount(void) { return frameCount; }
int PVGetLine(void) { return currentLine; }
uint8_t *PVCartridgeArea(void) { return cartridgeLoaded; }                         // (Copied in by PVReset().)

// *******************************************************************************************
//
//                                          I/O
//
// *******************************************************************************************

//
//      An I/O read : only the low 8 bits of the port matter. $F8-$FF are the ASIC ; the
//      rest (the enhancements' ports too, which are write only) read $FF.
//
static uint8_t _In(uint16_t port) {
    uint8_t p = port & 0xFF;
    NOTEPORT(p,ACC_IN);
    if (p < 0xF8) return 0xFF;
    uint8_t n = ASICRead(p);
    Z80SetIRQ(ASICIRQ());
    return n;
}

//
//      Set the machine's side of the enhancements from the control register (port $00) :
//      the memory and the CPU's speed. The ASIC does the video's side.
//
static void _SetControl(uint8_t control) {
    ram32 = (control & ASIC_CTL_RAM32) != 0;
    romWritable = (control & ASIC_CTL_ROMWRITE) != 0;
    fastCPU = (control & ASIC_CTL_FAST) != 0;
}

//
//      An I/O write : only the low 8 bits of the port matter. $00-$02 and $10-$14, $20-$24,
//      $30-$34 are the enhancements, $F8-$FF the ASIC ; the rest do nothing.
//
static void _Out(uint16_t port,uint8_t data) {
    uint8_t p = port & 0xFF;
    NOTEPORT(p,ACC_OUT);
    if (p <= 2) {                                                                   // The enhancements
        ASICWriteEnhanced(p,data);
        if (p == 0) _SetControl(data);
        return;
    }
    if (p >= 0x10 && p < 0x40 && (p & 0x0F) <= 4) {                                 // The sound's blocks : $10-$14,
        ASICWriteEnhanced(p,data);                                                  // $20-$24, $30-$34
        return;
    }
    if (p < 0xF8) return;
    if (portLog && p >= 0xFB && p != 0xFD && (!(portWritten & (1 << (p - 0xF8))) || ASICGetRegister(p - 0xF8) != data)) {
        portWritten |= 1 << (p - 0xF8);
        LOG("Frame %u line %d PC %04X : OUT $%02X,$%02X",frameCount,currentLine,z80.pc,p,data);
    }
    if (p <= 0xFA && (data & 0x3F) != 0x3F && ASICGetRegister(p - 0xF8) != data) soundWrites[p - 0xF8]++;
    ASICWrite(p,data);
    Z80SetIRQ(ASICIRQ());
}

#ifdef ACCESS_TEST
static uint8_t _NoteRead(uint16_t a,uint8_t f) { NOTE(a,f);return _Read(a); }
static void _NoteWrite(uint16_t a,uint8_t d) { NOTE(a,ACC_WRITE);_Write(a,d); }
#define Z80_READ(a)         _NoteRead(a,ACC_READ)
#define Z80_FETCH(a)        _NoteRead(a,ACC_FETCH)
#define Z80_WRITE(a,d)      _NoteWrite(a,d)
#else
#define Z80_READ(a)         _Read(a)
#define Z80_FETCH(a)        _Read(a)
#define Z80_WRITE(a,d)      _Write(a,d)
#endif
#define Z80_IN(p)           _In(p)
#define Z80_OUT(p,d)        _Out(p,d)
#include "z80_execute.h"

#ifdef CPU_DEBUGGER
int Z80Execute(int cycles) { return DBGExecute(cycles); }
#else
int Z80Execute(int cycles) { return Z80ExecuteInstructions(cycles); }
#endif

// *******************************************************************************************
//
//                                      Set up
//
// *******************************************************************************************

#ifdef CPU_DEBUGGER
//
//      The debugger's lines : the ASIC's registers, the line and the interrupt.
//
static void _DebugInfo(int line,char *buffer) {
    if (line == 0) sprintf(buffer,"FC%02X FE%02X FF%02X",ASICGetRegister(4),ASICGetRegister(6),ASICGetRegister(7));
    if (line == 1) sprintf(buffer,"LN%03d FD%02X IRQ%d X%02X",currentLine,ASICGetRegister(5),ASICIRQ() ? 1 : 0,ASICGetEnhanced(0));
}

static uint8_t _DebugPeek(uint16_t address) {
    return _Read(address);
}
#endif

static uint8_t _Bus(uint16_t address) {
    NOTE(address,ACC_VIDEO);
    return _Read(address);
}

//
//      Memory as the ASIC's renderer reads it : 64 pages of 1K, as normal and with 32K of
//      RAM. The cartridge is $0000-$7FFF in both. As normal, $8000-$BFFF is the 2K again
//      and again, and $C000-$FFFF nothing ($FF) ; with 32K of RAM, $8000-$FFFF is all RAM.
//      (These are what _Read() does, a page at a time. They never change : the cartridge
//      and the RAM stay where they are.)
//
static const uint8_t *pagesNormal[ASIC_PAGES],*pagesRAM32[ASIC_PAGES];
static uint8_t nothing[1 << ASIC_PAGE_SHIFT];                                       // $FF : no memory there

static void _SetPages(void) {
    const int size = 1 << ASIC_PAGE_SHIFT;
    memset(nothing,0xFF,sizeof(nothing));
    for (int p = 0;p < ASIC_PAGES;p++) {
        int a = p * size;                                                           // Where the page starts
        if (a < 0x8000) {                                                           // The cartridge, both
            pagesNormal[p] = pagesRAM32[p] = cartridge + a;
        } else {
            pagesRAM32[p] = ram + (a - 0x8000);                                     // 32K : all RAM
            pagesNormal[p] = (a < 0xC000) ? ram + (RAM_NORMAL | (a & (RAM_SIZE - 1)))   // The 2K, mirrored
                                          : nothing;                                // ... then nothing
        }
    }
}

/**
 * @brief      Set up the machine, and reset it.
 *
 * @return     true (there is nothing that can fail).
 */
bool PVInitialise(void) {
    memset(cartridgeLoaded,0xFF,sizeof(cartridgeLoaded));
    #ifdef CPU_DEBUGGER
    DBGSetMachine(_DebugPeek,_DebugInfo,PVReset);
    #endif
    ASICInitialise(_Bus,PVJoystickColumns,SNDGetSampleFrequency());
    #ifndef ACCESS_TEST                                                             // (The test notes the ASIC's
    _SetPages();                                                                    // reads : so it uses _Bus().)
    ASICSetMemoryPages(pagesNormal,pagesRAM32);
    #endif
    SNDSetSource(ASICSoundRender);
    PVReset();
    return true;
}

/**
 * @brief      Reset : the cartridge as it was loaded (it may have been written), the RAM
 *             cleared, the enhancements off, the ASIC and the Z80 reset.
 */
void PVReset(void) {
    memcpy(cartridge,cartridgeLoaded,sizeof(cartridge));
    memset(ram,0,sizeof(ram));
    _SetControl(0);                                                                 // (ASICReset() clears $00-$02.)
    ASICReset();
    if (PVGetCartridge() == NULL) ASICWrite(0xFF,0x08);                             // No cartridge : a black screen
    Z80Reset();
    Z80SetIRQ(false);
    cyclesOver = 0;pixelCredit = 0;currentLine = 0;
    portWritten = 0;
    LOG("Reset");
}

void PVSetPortLog(bool on) { portLog = on; }
void PVDrawNextFrame(void) { drawNext = true; }

// *******************************************************************************************
//
//                                      Speed
//
// *******************************************************************************************

void PVSetSpeed(int times) {
    if (times < 0) times = 0;
    if (times > PV_MAX_SPEED) times = PV_MAX_SPEED;
    speed = times;
}

int PVGetSpeed(void) { return speed; }
bool PVIsFlatOut(void) { return speed == 0; }

uint32_t PVFrameMicroseconds(void) {
    uint32_t us = (uint32_t)(FRAME_PIXELS * 1000000.0 / PIXEL_CLOCK + 0.5);          // 16,864
    return speed == 0 ? us : us / speed;
}

// *******************************************************************************************
//
//                                      Running
//
// *******************************************************************************************

/**
 * @brief      Run one scanline.
 *
 * @param[in]  line  The line, 0 the first of tiles
 */
static void _Scanline(int line) {
    PROFILE_START();
    uint64_t t0 = COMClockMicroseconds();
    currentLine = line;
    int cycles;
    if (fastCPU) {                                                                  // Faster (control bit 2) : the
        cycles = fastCycles;                                                        // T-states set for it, with no
    } else {                                                                        // stop for the video.
        pixelCredit += ASICCPUPixels(line) * 4;                                     // T-states = pixels x 4/5
        cycles = pixelCredit / 5;
        pixelCredit -= cycles * 5;
    }
    if (PVGetCartridge() != NULL) pvTStates += cycles;
    Z80SetIRQ(ASICIRQ());
    while (cyclesOver < cycles && PVGetCartridge() != NULL) {                       // (Nothing to run without one.)
        int done = Z80Execute(cycles - cyclesOver);
        if (done == 0) break;                                                       // (The debugger : closing.)
        cyclesOver += done;
    }
    cyclesOver -= cycles;
    if (cyclesOver < 0) cyclesOver = 0;
    uint64_t t1 = COMClockMicroseconds();
    PROFILE_NEXT(PROF_Z80);
    ASICVideoLine(line);
    PROFILE_NEXT(PROF_VIDEO);
    ASICEndLine(line);
    PROFILE_NEXT(PROF_SOUND);
    Z80SetIRQ(ASICIRQ());
    pvTimeCPU += t1 - t0;pvTimeVideo += COMClockMicroseconds() - t1;
}

/**
 * @brief      The faster CPU, on the board : fit the T-states a line to the time there is.
 *             After each frame at real speed with it on, if the frame took more than 80%
 *             of its time, fewer ; if less, a few more (up to the 30MHz cap). Elsewhere (the
 *             PC, or not at real speed) it stays at the cap.
 *
 * @param[in]  took  Microseconds the frame took to run
 */
static void _FitFastCPU(uint32_t took) {
    #ifdef RUNTIME
    fastCycles = FAST_MAX_CYCLES;                                                   // The PC : the cap
    #else
    if (!fastCPU || speed != 1) return;
    uint32_t budget = PVFrameMicroseconds() * 8 / 10;                               // 80% of a frame's time
    if (took > budget) {
        fastCycles = fastCycles * budget / took;                                    // Too slow : scale down
    } else {
        fastCycles += fastCycles / 32 + 1;                                          // Time spare : creep up
    }
    if (fastCycles < FAST_MIN_CYCLES) fastCycles = FAST_MIN_CYCLES;
    if (fastCycles > FAST_MAX_CYCLES) fastCycles = FAST_MAX_CYCLES;
    #endif
}

int PVFastCycles(void) { return fastCycles; }

/**
 * @brief      Read the joysticks, then run a frame. Flat out, it is drawn every 20ms only
 *             (but always when forced : a screenshot).
 */
void PVRunFrame(void) {
    static uint32_t lastDrawn = 0;
    static bool wasShowing = false;
    bool draw = !PVIsFlatOut() || drawNext || COMClock() - lastDrawn >= 20;
    drawNext = false;
    #ifdef CPU_DEBUGGER
    bool showing = DBGIsShowing();                                                  // Not over the debugger : all
    if (showing) draw = false;                                                      // drawn again when it goes.
    if (wasShowing && !showing) ASICRedrawAll();
    wasShowing = showing;
    #endif
    if (draw) lastDrawn = COMClock();
    ASICSkipDrawing(!draw);
    uint64_t start = COMClockMicroseconds();
    PROFILE_START();
    PVJoystickUpdate();
    PROFILE_NEXT(PROF_FRAME);
    for (int line = 0;line < ASIC_LINES;line++) _Scanline(line);
    _profileTime = COMGetCycleCount();
    frameCount++;
    uint32_t took = COMClockMicroseconds() - start;
    pvBusyMicroseconds += took;
    _FitFastCPU(took);
    if (portLog && frameCount % 600 == 0) {
        LOG("Frame %u : notes on $F8 %u, $F9 %u, $FA %u ; $FB = $%02X",frameCount,soundWrites[0],soundWrites[1],soundWrites[2],ASICGetRegister(3));
        memset(soundWrites,0,sizeof(soundWrites));
    }
    PROFILE_NEXT(PROF_FRAME);
}
