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

static uint8_t cartridge[CART_SIZE];
static uint8_t ram[RAM_SIZE];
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

static inline __attribute__((always_inline)) uint8_t _Read(uint16_t a) {
    if (a < 0x8000) return cartridge[a];
    if (a < 0xC000) return ram[a & (RAM_SIZE - 1)];
    return 0xFF;
}

static inline __attribute__((always_inline)) void _Write(uint16_t a,uint8_t d) {
    if (a >= 0x8000 && a < 0xC000) ram[a & (RAM_SIZE - 1)] = d;
}

uint8_t PVReadMemory(uint16_t address) { return _Read(address); }
void PVWriteMemory(uint16_t address,uint8_t data) { _Write(address,data); }
uint32_t PVGetFrameCount(void) { return frameCount; }
int PVGetLine(void) { return currentLine; }
uint8_t *PVCartridgeArea(void) { return cartridge; }

// *******************************************************************************************
//
//                                          I/O
//
// *******************************************************************************************

static uint8_t _In(uint16_t port) {
    uint8_t p = port & 0xFF;
    NOTEPORT(p,ACC_IN);
    if (p < 0xF8) return 0xFF;
    uint8_t n = ASICRead(p);
    Z80SetIRQ(ASICIRQ());
    return n;
}

static void _Out(uint16_t port,uint8_t data) {
    uint8_t p = port & 0xFF;
    NOTEPORT(p,ACC_OUT);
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
    if (line == 1) sprintf(buffer,"LN%03d FD%02X IRQ%d",currentLine,ASICGetRegister(5),ASICIRQ() ? 1 : 0);
}

static uint8_t _DebugPeek(uint16_t address) {
    return _Read(address);
}
#endif

static uint8_t _Bus(uint16_t address) {
    NOTE(address,ACC_VIDEO);
    return _Read(address);
}

/**
 * @brief      Set up the machine, and reset it.
 *
 * @return     true (there is nothing that can fail).
 */
bool PVInitialise(void) {
    memset(cartridge,0xFF,sizeof(cartridge));
    #ifdef CPU_DEBUGGER
    DBGSetMachine(_DebugPeek,_DebugInfo,PVReset);
    #endif
    ASICInitialise(_Bus,PVJoystickColumns,SNDGetSampleFrequency());
    SNDSetSource(ASICSoundRender);
    PVReset();
    return true;
}

/**
 * @brief      Reset : the RAM cleared, the ASIC and the Z80 reset.
 */
void PVReset(void) {
    memset(ram,0,sizeof(ram));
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
    pixelCredit += ASICCPUPixels(line) * 4;                                         // T-states = pixels x 4/5
    int cycles = pixelCredit / 5;
    pixelCredit -= cycles * 5;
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
    pvBusyMicroseconds += COMClockMicroseconds() - start;
    if (portLog && frameCount % 600 == 0) {
        LOG("Frame %u : notes on $F8 %u, $F9 %u, $FA %u ; $FB = $%02X",frameCount,soundWrites[0],soundWrites[1],soundWrites[2],ASICGetRegister(3));
        memset(soundWrites,0,sizeof(soundWrites));
    }
    PROFILE_NEXT(PROF_FRAME);
}
