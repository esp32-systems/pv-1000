// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      asic_sound.c
//      Purpose :   The uPD65010's sound : three square waves, XOR mode and mute ; and the
//                  enhancement's volume, noise and envelope for each.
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
//      The enhancement (documents/enhancements.md section 5 : bit 6 of the control
//      register, and ports $10-$14, $20-$24, $30-$34 for channels 1-3). Its registers are
//      written, and its noise and envelopes run, whether it is on or not ; it changes only
//      how the level is worked out (_Level) :
//
//      -   Noise. A channel whose noise period P is not 0 plays its noise in place of its
//          square. The noise is a 17 bit shift register (the new bit is bit 0 XOR bit 3, put
//          in at the top), its output bit 0. It is shifted at 8739Hz / (63 - P) : every
//          2 x (63 - P) ticks. P = 63 stops it.
//      -   Volume. 0-15, in steps of 3dB (15 is the channel's normal level, 0 silent) ; or,
//          if bit 4 is set, the channel's envelope's level.
//      -   Envelope. A level 0-15, stepped every period + 1 ticks, shaped as the AY's
//          (continue, attack, alternate, hold). Writing the shape starts it again.
//
//      XOR mode is done on the outputs (square or noise) before the volume ; the mute ($FB
//      bit 1) silences everything.
//

#include "asic_local.h"

#define PIXELS_PER_TICK (256)
#define TICK_RATE       (ASIC_CRYSTAL / 1024)                                       // 17,478 a second
#define FRAME_PIXELS    (ASIC_LINES * ASIC_LINE_PIXELS)                             // 75,456
#define LAG             (FRAME_PIXELS + FRAME_PIXELS / 2)                           // How far behind the sound runs
#define TOO_FAR         (FRAME_PIXELS * 6)                                          // Further : skip on
#define EVENTS          (1024)                                                      // Writes waiting
#define EVENT_RESET     (0xFF)                                                      // (Not a sound port : a reset.)
#define NOISE_START     (1)                                                         // The shift register after a reset

typedef struct {
    uint8_t period;                                                                 // 63 - P : 0 stopped
    uint8_t counter;
    uint8_t output;                                                                 // 0 or 1
    //
    //      The enhancement's.
    //
    uint8_t volume;                                                                 // Base + 0 : bits 0-4
    uint8_t noisePeriod;                                                            // Base + 1 : P (0 : the square)
    uint8_t noiseCounter;                                                           // Ticks, to 2 x (63 - P)
    uint32_t noise;                                                                 // The 17 bit shift register
    uint16_t envelopePeriod;                                                        // Base + 2, + 3
    uint8_t shape;                                                                  // Base + 4 : bits 0-3
    uint32_t envelopeCounter;                                                       // Ticks, to the period + 1
    uint8_t step;                                                                   // In the cycle : 0-15
    bool attack;                                                                    // This cycle goes up
    bool holding;                                                                   // Finished : the level stays
    uint8_t envelope;                                                               // The level : 0-15
} CHANNEL;

typedef struct {
    uint32_t time;                                                                  // Pixel clocks (wrapping)
    uint8_t port,data;
} EVENT;

static const int weight[3] = { 6000,8485,12000 };                                  // -6dB, -3dB, 0dB
//
//      The volumes, 0-15 : 3dB steps, 15 full (1024), 0 silent. 1024 / sqrt(2)^(15 - v).
//
static const int volumeLevel[16] = { 0,8,11,16,23,32,45,64,91,128,181,256,362,512,724,1024 };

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
static uint8_t control;                                                             // $FB : bits 0-1
static bool enhanced;                                                               // Bit 6 of the control register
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

//
//      Work out the level : each channel's output (1 or 0), after XOR mode, at its weight ;
//      with the enhancement, a channel's noise in place of its square, and its volume.
//
static void _Level(void) {
    if (!(control & 2)) { level = 0;return; }                                       // The mute
    int out[3];
    for (int i = 0;i < 3;i++) {                                                     // Each channel's square, or
        const CHANNEL *c = &channel[i];                                             // (enhanced) its noise
        out[i] = (enhanced && c->noisePeriod != 0) ? (c->noise & 1) : c->output;
    }
    if (control & 1) {                                                              // XOR mode : 1 is 1 ^ 2, 2 is
        out[0] ^= out[1];out[1] ^= out[2];                                          // 2 ^ 3 (the outputs before)
    }
    level = 0;
    for (int i = 0;i < 3;i++) {
        if (!out[i]) continue;
        if (!enhanced) {                                                            // The PV-1000's own
            level += weight[i];
        } else {                                                                    // The volume : its own, or
            const CHANNEL *c = &channel[i];                                         // the envelope's (bit 4)
            int v = (c->volume & 0x10) ? c->envelope : (c->volume & 0x0F);
            level += weight[i] * volumeLevel[v] / 1024;
        }
    }
}

//
//      Start a channel's envelope again (its shape written) : the first step of the first
//      cycle, up or down as the attack bit says.
//
static void _EnvelopeStart(CHANNEL *c) {
    c->envelopeCounter = 0;
    c->step = 0;
    c->attack = (c->shape & 4) != 0;
    c->holding = false;
    c->envelope = c->attack ? 0 : 15;
}

//
//      A tick of a channel's envelope : every period + 1 ticks it steps. After 16 steps a
//      cycle ends, and the shape says what next : without continue (bit 3), 0 for good ;
//      with hold (bit 0), the level stays (where it ended, or with alternate (bit 1) at the
//      other end) ; otherwise another cycle, the other way if alternate.
//
static void _EnvelopeTick(CHANNEL *c) {
    if (c->holding) return;
    if (++c->envelopeCounter <= c->envelopePeriod) return;                          // Not yet : period + 1 ticks
    c->envelopeCounter = 0;
    if (++c->step < 16) {                                                           // The next step of the cycle
        c->envelope = c->attack ? c->step : 15 - c->step;
        return;
    }
    if (!(c->shape & 8)) {                                                          // No continue : 0, and stay
        c->holding = true;c->envelope = 0;
    } else if (c->shape & 1) {                                                      // Hold : stay, at the end ...
        c->holding = true;
        c->envelope = c->attack ? 15 : 0;
        if (c->shape & 2) c->envelope ^= 15;                                        // ... or the other end
    } else {                                                                        // Another cycle, the other
        if (c->shape & 2) c->attack = !c->attack;                                   // way if alternate
        c->step = 0;
        c->envelope = c->attack ? 0 : 15;
    }
}

//
//      A tick of a channel's noise : every 2 x (63 - P) ticks it shifts (P 1-62 ; 0 is no
//      noise, 63 stopped).
//
static void _NoiseTick(CHANNEL *c) {
    if (c->noisePeriod == 0 || c->noisePeriod >= 63) return;
    if (++c->noiseCounter < 2 * (63 - c->noisePeriod)) return;
    c->noiseCounter = 0;
    uint32_t bit = (c->noise ^ (c->noise >> 3)) & 1;                                // Bit 0 XOR bit 3 ...
    c->noise = (c->noise >> 1) | (bit << 16);                                       // ... in at the top
}

//
//      Do a write (or a reset).
//
static void _Do(const EVENT *e) {
    if (e->port == EVENT_RESET) {                                                   // All off, all registers $00
        memset(channel,0,sizeof(channel));
        for (int i = 0;i < 3;i++) {
            channel[i].noise = NOISE_START;
            _EnvelopeStart(&channel[i]);
        }
        control = 0;
        enhanced = false;
    } else if (e->port == 0x00) {                                                   // The control register : bit 6
        enhanced = (e->data & ASIC_CTL_SOUND) != 0;
    } else if (e->port >= 0x10 && e->port < 0x40) {                                // The enhancement's : $10-$14,
        CHANNEL *c = &channel[(e->port >> 4) - 1];                                  // $20-$24, $30-$34
        switch (e->port & 0x0F) {
            case 0: c->volume = e->data & 0x1F;break;                               // Volume, envelope bit
            case 1: c->noisePeriod = e->data & 0x3F;break;                          // Noise : P
            case 2: c->envelopePeriod = (c->envelopePeriod & 0xFF00) | e->data;break;
            case 3: c->envelopePeriod = (c->envelopePeriod & 0x00FF) | (e->data << 8);break;
            case 4: c->shape = e->data & 0x0F;_EnvelopeStart(c);break;              // Shape : starts again
        }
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
        _NoiseTick(c);                                                              // (Run, on or off.)
        _EnvelopeTick(c);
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
