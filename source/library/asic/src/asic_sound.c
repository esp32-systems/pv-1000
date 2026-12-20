// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      asic_sound.c
//      Purpose :   The uPD65010's sound : three square waves, XOR mode and mute.
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The three channels count ticks of the crystal / 1024 (17,478Hz, every 256 pixel
//      clocks). A channel's counter runs to 63 - P (P is bits 0-5 of $F8, $F9 or $FA),
//      then its output changes, so it plays 8739Hz / (63 - P). P = 63 stops it ; setting
//      it to 63 while it plays changes the output once.
//
//      $FB : bit 1 sound on (off : all three silent, though they still count), bit 0 XOR
//      mode, where the first two outputs are 1 XOR 2 and 2 XOR 3. The mix is square 1 at
//      -6dB, square 2 at -3dB and square 3 at 0dB.
//
//      The machine (core 0 on the board) only notes each write to $F8-$FB, with its time
//      in pixel clocks, and counts the time (ASICSoundRun). The waveform is made when the
//      sound output asks for samples (ASICSoundRender : on the board the sound task, core 1 ;
//      in the runtime SDL's audio thread) : the channels are run a tick at a time, each
//      write done when its time comes. That runs about a frame behind the machine, so the
//      writes are there in time. If the machine gets far ahead (flat out) the sound skips
//      on to it ; if it stops (paused, the menu) the sound waits, holding its level.
//
//      Each sample is the average of the ticks it covers, and the DC is taken out (as the
//      real output's capacitors do).
//

#include "asic_local.h"

#define PIXELS_PER_TICK (256)
#define TICK_RATE       (ASIC_CRYSTAL / 1024)                                       // 17,478 a second
#define FRAME_PIXELS    (ASIC_LINES * ASIC_LINE_PIXELS)                             // 75,456
#define LAG             (FRAME_PIXELS + FRAME_PIXELS / 2)                           // How far behind the sound runs
#define TOO_FAR         (FRAME_PIXELS * 6)                                          // Further : skip on
#define EVENTS          (1024)                                                      // Writes waiting
#define EVENT_RESET     (0)                                                         // (Not a port : a reset.)

typedef struct {
    uint8_t period;                                                                 // 63 - P : 0 stopped
    uint8_t counter;
    uint8_t output;                                                                 // 0 or 1
} CHANNEL;

typedef struct {
    uint32_t time;                                                                  // Pixel clocks (wrapping)
    uint8_t port,data;
} EVENT;

static const int weight[3] = { 6000,8485,12000 };                                  // -6dB, -3dB, 0dB

//
//      The machine's side.
//
static volatile uint32_t machineTime = 0;                                           // Pixel clocks run
static EVENT events[EVENTS];
static volatile uint32_t eventsIn = 0,eventsOut = 0;                                // Counts : in - out waiting
//
//      The output's side.
//
static CHANNEL channel[3];
static uint8_t control;
static int level;                                                                   // The output now
static int sampleRate = 48000;
static bool started = false;
static uint32_t soundTime;                                                          // The next tick's time
static int tickLeft;                                                                // Of the tick, in sampleRate units
static int32_t dcIn,dcOut;                                                          // The DC filter

void ASICSoundSetRate(int rate) {
    sampleRate = rate;
}

//
//      Note a write (or a reset) : if there is no room it is lost (no output is taking them).
//
static void _Event(uint8_t port,uint8_t data) {
    uint32_t in = eventsIn;
    if (in - __atomic_load_n(&eventsOut,__ATOMIC_ACQUIRE) >= EVENTS) return;
    events[in % EVENTS] = (EVENT){ machineTime,port,data };
    __atomic_store_n(&eventsIn,in + 1,__ATOMIC_RELEASE);
}

void ASICSoundReset(void) {
    _Event(EVENT_RESET,0);
}

void ASICSoundWrite(uint8_t port,uint8_t data) {
    _Event(port,data);
}

/**
 * @brief      Run the sound (the machine's side : only the time is counted).
 *
 * @param[in]  n     Pixel clocks
 */
void ASICSoundRun(int n) {
    __atomic_store_n(&machineTime,machineTime + n,__ATOMIC_RELEASE);
}

/**
 * @brief      Drop what is waiting (the menu) : the sound skips on to the machine.
 */
void ASICSoundClear(void) {
}

// *******************************************************************************************
//
//                      The output's side : making the waveform
//
// *******************************************************************************************

static void _Level(void) {
    if (!(control & 2)) { level = 0;return; }
    int a = channel[0].output,b = channel[1].output,c = channel[2].output;
    if (control & 1) { a ^= channel[1].output;b ^= channel[2].output; }
    level = a * weight[0] + b * weight[1] + c * weight[2];
}

//
//      Do a write (or a reset).
//
static void _Do(const EVENT *e) {
    if (e->port == EVENT_RESET) {
        memset(channel,0,sizeof(channel));
        control = 0;
    } else if (e->port == 0xFB) {
        control = e->data & 3;
    } else {
        CHANNEL *c = &channel[(e->port - 0xF8) & 3];
        uint8_t period = 63 - (e->data & 0x3F);
        if (period == 0 && c->period != 0) c->output ^= 1;                          // Stopped : one last change.
        c->period = period;
    }
    _Level();
}

//
//      Do the writes up to a time.
//
static void _DoEvents(uint32_t upTo) {
    uint32_t out = eventsOut;
    while (out != __atomic_load_n(&eventsIn,__ATOMIC_ACQUIRE) && (int32_t)(events[out % EVENTS].time - upTo) <= 0) {
        _Do(&events[out % EVENTS]);
        out++;
    }
    __atomic_store_n(&eventsOut,out,__ATOMIC_RELEASE);
}

//
//      A tick, if the machine is far enough ahead : the writes up to it, then the channels
//      count. False if it isn't (the sound waits).
//
static bool _Tick(void) {
    uint32_t now = __atomic_load_n(&machineTime,__ATOMIC_ACQUIRE);
    if (!started || (int32_t)(now - soundTime) > TOO_FAR) {                         // Too far behind : skip on.
        started = true;
        soundTime = now - LAG;
        _DoEvents(soundTime);
    }
    if ((int32_t)(now - LAG - soundTime) < 0) return false;                         // Caught up : wait.
    _DoEvents(soundTime);
    for (int i = 0;i < 3;i++) {
        CHANNEL *c = &channel[i];
        if (c->period != 0 && ++c->counter >= c->period) { c->counter = 0;c->output ^= 1; }
    }
    _Level();
    soundTime += PIXELS_PER_TICK;
    return true;
}

/**
 * @brief      The sound source : each sample the average of the ticks it covers (a tick is
 *             sampleRate units, a sample TICK_RATE), the DC taken out. (Called by the sound
 *             output, on its own thread or core.)
 */
void ASICSoundRender(int16_t *stereo,int frames) {
    for (int i = 0;i < frames;i++) {
        int32_t sum = 0;                                                            // (Under 2 ticks : fits.)
        int part = 0;
        while (part < TICK_RATE) {
            if (tickLeft == 0) {
                if (!_Tick()) { sum += level * (TICK_RATE - part);break; }          // (Waiting : the level held.)
                tickLeft = sampleRate;
            }
            int t = TICK_RATE - part;
            if (t > tickLeft) t = tickLeft;
            sum += level * t;part += t;tickLeft -= t;
        }
        int sample = sum / TICK_RATE;
        dcOut = sample - dcIn + (dcOut * 1015) / 1024;                              // About 50Hz (/ : to 0)
        dcIn = sample;
        int v = dcOut;
        if (v > 32767) v = 32767;
        if (v < -32768) v = -32768;
        stereo[i * 2] = stereo[i * 2 + 1] = v;
    }
}
