// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      asic_video.c
//      Purpose :   The uPD65010's video : tiles and the border, a scanline at a time.
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The picture is 224 pixels across : columns 2-29 of a 32 x 24 tile map. Lines 0-191
//      are tiles ; above and below them is the border colour ($FF bits 0-2). Of the 26
//      lines of border above and below, 24 are shown, so 240 lines in all.
//
//      Each tile is 32 bytes : 8 unused, then 8 each of red, green and blue, a byte a row,
//      bit 7 on the left. Tiles $E0-$FF come from the pattern RAM ($FE), unless $FF bit 4
//      says all come from the pattern ROM ($FF bits 5-7 x $2000).
//
//      When a line ends its number and the registers ($FE, $FF) are passed on, and it is
//      drawn from memory as it is when that happens. On the board that is on the other core
//      (core 1, a task), as the PV-1000 runs on (into the next frame, if need be : the lines
//      are drawn in order). Anything else drawing straight to the screen (the menu, the
//      debugger, SHOT) gets it from DSPGetFrameBuffer(), which first waits for the lines to
//      be done (ASICVideoWait()). The runtime draws the line straight away.
//
//      A line is not drawn again if it has not changed : it is known by a hash of the
//      pattern bytes it is made of (or its border colour).
//
//      On the display (1280 x 720) each pixel is 4 across and 3 down : 896 x 720, near
//      enough the real pixels' shape (48:35).
//

#include "asic_local.h"
#include "display_module.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

#define PICTURE_WIDTH   (224)
#define COLUMNS         (PICTURE_WIDTH / 8)                                         // 28
#define FIRST_COLUMN    (2)
#define BORDER_SHOWN    (24)                                                        // Lines of border shown, each side
#define PICTURE_LINES   (ASIC_ACTIVE_LINES + 2 * BORDER_SHOWN)                      // 240
#define SCALE_X         (4)
#define SCALE_Y         (3)
#define OUT_WIDTH       (PICTURE_WIDTH * SCALE_X)
#define OUT_X           ((DSP_WIDTH - OUT_WIDTH) / 2)
#define OUT_Y           ((DSP_HEIGHT - PICTURE_LINES * SCALE_Y) / 2)

#define RENDER_CORE     (1)
#define RENDER_PRIORITY (4)                                                         // Below the USB (5) and sound (10)
#define RING_SIZE       (256)                                                       // Lines waiting (a frame shows 240)

static uint32_t lineHash[PICTURE_LINES];                                            // What each row shows now
static bool lineValid[PICTURE_LINES];
static bool skipDrawing;
static uint32_t spread[256];                                                        // Bit 7-i of a byte -> bit 4i
static uint32_t colourWords[8][3];                                                  // A colour, 4 pixels (12 bytes)

static const uint8_t colourBytes[8][3] = {                                          // Blue, green, red ; colour
    { 0,0,0 },{ 0,0,255 },{ 0,255,0 },{ 0,255,255 },                                // is R + 2G + 4B.
    { 255,0,0 },{ 255,0,255 },{ 255,255,0 },{ 255,255,255 }
};

//
//      The row of the picture a line is, or -1 if it isn't shown.
//
static int _Row(int n) {
    if (n < ASIC_ACTIVE_LINES + BORDER_SHOWN) return n + BORDER_SHOWN;
    if (n >= ASIC_LINES - BORDER_SHOWN) return n - (ASIC_LINES - BORDER_SHOWN);
    return -1;
}

//
//      Draw a line : n the line, tileMap and display the registers $FE and $FF.
//
static void _Render(int n,uint8_t tileMap,uint8_t display) {
    int row = _Row(n);
    uint8_t patterns[COLUMNS * 3];                                                  // Red, green, blue each column
    bool tiles = n < ASIC_ACTIVE_LINES && !(display & DISPLAY_OFF);
    uint32_t hash = 2166136261u;                                                    // (FNV-1a)
    if (tiles) {
        uint16_t map = ((tileMap & 0xFC) << 8) + (n >> 3) * 32 + FIRST_COLUMN;
        uint16_t romPatterns = ((display & 0xE0) << 8) + 8 + (n & 7);
        uint16_t ramPatterns = (((tileMap & 0xF0) << 8) | 0x0C00) + 8 + (n & 7);
        bool allFromROM = (display & ALL_FROM_ROM) != 0;
        uint8_t *p = patterns;
        for (int column = 0;column < COLUMNS;column++) {
            uint8_t tile = asicBus(map + column);
            uint16_t a = (tile < 0xE0 || allFromROM) ? romPatterns + tile * 32 : ramPatterns + (tile & 0x1F) * 32;
            p[0] = asicBus(a);p[1] = asicBus(a + 8);p[2] = asicBus(a + 16);
            hash = (((hash ^ p[0]) * 16777619u ^ p[1]) * 16777619u ^ p[2]) * 16777619u;
            p += 3;
        }
    } else {
        hash = (hash ^ (0x100 | (display & 7))) * 16777619u;                        // (Never a tile line's.)
    }
    if (lineValid[row] && lineHash[row] == hash) return;                            // Unchanged.
    lineValid[row] = true;lineHash[row] = hash;
    uint8_t *out = DSPRowBuffer();
    uint32_t *w = (uint32_t *)(out + OUT_X * DSP_BYTES_PER_PIXEL);                  // (576 : word aligned.)
    if (tiles) {
        const uint8_t *p = patterns;
        for (int column = 0;column < COLUMNS;column++,p += 3) {
            uint32_t c = spread[p[0]] | (spread[p[1]] << 1) | (spread[p[2]] << 2);  // 8 colours, a nibble each
            for (int i = 0;i < 8;i++,c >>= 4) {
                const uint32_t *cw = colourWords[c & 7];
                *w++ = cw[0];*w++ = cw[1];*w++ = cw[2];
            }
        }
    } else {
        const uint32_t *cw = colourWords[display & 7];
        for (int i = 0;i < PICTURE_WIDTH;i++) { *w++ = cw[0];*w++ = cw[1];*w++ = cw[2]; }
    }
    DSPRowOutput(out,OUT_X * DSP_BYTES_PER_PIXEL,OUT_WIDTH * DSP_BYTES_PER_PIXEL,OUT_Y + row * SCALE_Y,SCALE_Y);
}

#ifndef RUNTIME
// *******************************************************************************************
//
//      The board : lines drawn on core 1. A ring of requests (the line, $FE, $FF), one
//      writer (the PV-1000, core 0) and one reader (the task) ; the task sleeps when it
//      is empty, and is woken when a line is put in.
//
// *******************************************************************************************

static uint32_t ring[RING_SIZE];
static volatile uint32_t ringIn = 0,ringOut = 0;                                    // Counts ; in - out waiting
static volatile bool renderSleeping = false;
static TaskHandle_t renderTask = NULL;

static void _RenderTask(void *parameter) {
    while (true) {
        while (__atomic_load_n(&ringOut,__ATOMIC_ACQUIRE) != __atomic_load_n(&ringIn,__ATOMIC_ACQUIRE)) {
            uint32_t r = ring[ringOut % RING_SIZE];
            _Render(r & 0xFFFF,(r >> 16) & 0xFF,r >> 24);
            __atomic_store_n(&ringOut,ringOut + 1,__ATOMIC_RELEASE);
        }
        __atomic_store_n(&renderSleeping,true,__ATOMIC_SEQ_CST);
        if (__atomic_load_n(&ringOut,__ATOMIC_SEQ_CST) != __atomic_load_n(&ringIn,__ATOMIC_SEQ_CST)) {
            __atomic_store_n(&renderSleeping,false,__ATOMIC_SEQ_CST);               // (One came in meanwhile.)
            continue;
        }
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    }
}

static void _Queue(int n,uint8_t tileMap,uint8_t display) {
    while (ringIn - __atomic_load_n(&ringOut,__ATOMIC_ACQUIRE) >= RING_SIZE) {}     // Full (it shouldn't be).
    ring[ringIn % RING_SIZE] = n | (tileMap << 16) | ((uint32_t)display << 24);
    __atomic_store_n(&ringIn,ringIn + 1,__ATOMIC_SEQ_CST);
    if (__atomic_load_n(&renderSleeping,__ATOMIC_SEQ_CST)) {
        __atomic_store_n(&renderSleeping,false,__ATOMIC_SEQ_CST);
        xTaskNotifyGive(renderTask);
    }
}
#endif

/**
 * @brief      Wait until every line passed on has been drawn (the end of a frame).
 */
void ASICVideoWait(void) {
    #ifndef RUNTIME
    while (__atomic_load_n(&ringOut,__ATOMIC_ACQUIRE) != __atomic_load_n(&ringIn,__ATOMIC_ACQUIRE)) {}
    #endif
}

/**
 * @brief      Set up : the tables, and on the board the task that draws.
 */
void ASICVideoReset(void) {
    for (int b = 0;b < 256;b++) {
        spread[b] = 0;
        for (int i = 0;i < 8;i++) if (b & (0x80 >> i)) spread[b] |= 1u << (4 * i);
    }
    for (int c = 0;c < 8;c++) {
        uint8_t bytes[12];
        for (int i = 0;i < 12;i++) bytes[i] = colourBytes[c][i % 3];
        memcpy(colourWords[c],bytes,12);
    }
    #ifndef RUNTIME
    if (renderTask == NULL) {
        xTaskCreatePinnedToCore(_RenderTask,"render",4096,NULL,RENDER_PRIORITY,&renderTask,RENDER_CORE);
        DSPSetBeforeDraw(ASICVideoWait);                                            // The menu, the debugger, SHOT.
    }
    #endif
    ASICVideoWait();
    ASICRedrawAll();
}

void ASICSkipDrawing(bool skip) {
    skipDrawing = skip;
}

void ASICRedrawAll(void) {
    ASICVideoWait();
    memset(lineValid,0,sizeof(lineValid));
}

/**
 * @brief      A line has ended : draw it, if it is one shown (on the board, on core 1).
 *
 * @param[in]  n     The line, 0 the first of tiles
 */
void ASICVideoLine(int n) {
    if (skipDrawing || _Row(n) < 0) return;
    #ifdef RUNTIME
    _Render(n,asicRegister[REG_TILEMAP],asicRegister[REG_DISPLAY]);
    #else
    _Queue(n,asicRegister[REG_TILEMAP],asicRegister[REG_DISPLAY]);
    #endif
}
