// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      asic_video.c
//      Purpose :   The uPD65010's video : tiles and the border, a scanline at a time, and
//                  the enhancements' 32 columns, Tile Mask and sprites.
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
//      The enhancements (documents/enhancements.md), from port $00, the control register :
//
//          bit 3   all 32 columns are shown (256 pixels, 1024 on the display), not 28.
//          bit 5   the Tile Mask : a table (port $01 x 256) laid out as the tile map, a byte
//                  a tile. Its bits 1, 2 and 3 let the tile's red, green and blue through ;
//                  a clear bit takes that colour out of the tile.
//          bit 4   sprites : 32, in a table (port $02 x 256) of 4 bytes each : X, Y, the
//                  tile, and control (bits 0-1 size 1x 2x 4x 8x, bit 2 vertical flip, bit 3
//                  horizontal flip). The tile's 8 unused bytes are the sprite's mask : a
//                  pixel is drawn where its mask bit is 1. Sprites are in front of the tiles,
//                  the lower numbered on top. X and Y are the sprite's centre : its left is
//                  at X - 4 x size from the left of column 0, its top at Y - 4 x size from
//                  line 0. They are clipped to columns 0-31 and to the 192 lines of tiles.
//
//      When a line ends its number and the registers ($FE, $FF, $00-$02) are passed on, and
//      it is drawn from memory as it is when that happens. On the board that is on the other
//      core (core 1, a task), as the PV-1000 runs on (into the next frame, if need be : the
//      lines are drawn in order). Anything else drawing straight to the screen (the menu,
//      the debugger, SHOT) gets it from DSPGetFrameBuffer(), which first waits for the lines
//      to be done (ASICVideoWait()). The runtime draws the line straight away.
//
//      A line is not drawn again if it has not changed : it is known by a hash of what it is
//      made of : the pattern bytes (after the Tile Mask), the sprites' bytes on the line and
//      the width ; or, for a border line, its colour and the width. If it has changed, only
//      the runs of pixels that differ from what it showed are sent to the display.
//
//      On the display (1280 x 720) each pixel is 4 across and 3 down : 896 x 720 (1024 x 720
//      with 32 columns), near enough the real pixels' shape (48:35).
//

#include "asic_local.h"
#include "display_module.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

#define ALL_COLUMNS     (32)                                                        // The tile map's width
#define ALL_WIDTH       (ALL_COLUMNS * 8)                                           // 256 pixels
#define PICTURE_WIDTH   (224)                                                       // Normally shown : 28 columns
#define COLUMNS         (PICTURE_WIDTH / 8)                                         // 28
#define FIRST_COLUMN    (2)                                                         // Normally, columns 2-29
#define BORDER_SHOWN    (24)                                                        // Lines of border shown, each side
#define PICTURE_LINES   (ASIC_ACTIVE_LINES + 2 * BORDER_SHOWN)                      // 240
#define SCALE_X         (4)
#define SCALE_Y         (3)
#define OUT_X_WIDE      ((DSP_WIDTH - ALL_WIDTH * SCALE_X) / 2)                     // 128 : where column 0 starts
#define OUT_Y           ((DSP_HEIGHT - PICTURE_LINES * SCALE_Y) / 2)

#define SPRITES         (32)                                                        // In the sprite table

#define RENDER_CORE     (1)
#define RENDER_PRIORITY (4)                                                         // Below the USB (5) and sound (10)
#define RING_SIZE       (256)                                                       // Lines waiting (a frame shows 240)

//
//      What a line needs to be drawn : its number, and the registers when it ended. On the
//      board these go through the ring to core 1.
//
typedef struct {
    uint16_t    line;                                                               // 0 : the first line of tiles
    uint8_t     tileMap;                                                            // $FE
    uint8_t     display;                                                            // $FF
    uint8_t     control;                                                            // $00 : the enhancements
    uint8_t     tileMask;                                                           // $01 : the Tile Mask table
    uint8_t     sprites;                                                            // $02 : the sprite table
    uint8_t     spare;                                                              // (8 bytes in all)
} LINEREQUEST;

//
//      One sprite's part of a line : where it is, how it is drawn, and the four bytes of its
//      tile for this line (the mask, red, green and blue).
//
typedef struct {
    int         x;                                                                  // Pixel, 0 the left of column 0
    uint8_t     size;                                                               // 1, 2, 4 or 8 : pixels for each
    bool        flipX;                                                              // Mirrored left to right
    uint8_t     mask,red,green,blue;                                                // The tile's row
} SPRITEROW;

//
//      What each row of the picture shows now : the hash of what it was made of, and its
//      256 pixels (a colour, 0-7, each), so that only what changes need be sent.
//
#define GROUP           (16)                                                        // Pixels first compared together
#define GROUPS          (ALL_WIDTH / GROUP)                                         // 16 groups a line
#define PIXEL_BYTES     (SCALE_X * DSP_BYTES_PER_PIXEL)                             // 12 bytes on the display a pixel
#define PIXEL_BYTE(x)   (OUT_X_WIDE * DSP_BYTES_PER_PIXEL + (x) * PIXEL_BYTES)      // Where pixel x is (a row's byte)
#define RUN_GAP         (8)                                                         // Runs closer than this are joined
#define MAX_RUNS        (16)                                                        // Runs sent a line, at most

static uint32_t lineHash[PICTURE_LINES];                                            // The hash of what it is made of
static bool lineValid[PICTURE_LINES];                                               // false : draw all of it, whatever
static uint8_t linePixels[PICTURE_LINES][ALL_WIDTH];                                // Its pixels, as shown
static bool skipDrawing;
static uint32_t spread[256];                                                        // Bit 7-i of a byte -> bit 4i
static uint32_t colourWords[8][3];                                                  // A colour, 4 pixels (12 bytes)

static const uint8_t colourBytes[8][3] = {                                          // Blue, green, red ; colour
    { 0,0,0 },{ 0,0,255 },{ 0,255,0 },{ 0,255,255 },                                // is R + 2G + 4B.
    { 255,0,0 },{ 255,0,255 },{ 255,255,0 },{ 255,255,255 }
};

//
//      FNV-1a : mix a byte into a hash.
//
#define HASH_START      (2166136261u)
#define HASH(h,b)       (h) = ((h) ^ (uint8_t)(b)) * 16777619u

//
//      The row of the picture a line is, or -1 if it isn't shown.
//
static int _Row(int n) {
    if (n < ASIC_ACTIVE_LINES + BORDER_SHOWN) return n + BORDER_SHOWN;
    if (n >= ASIC_LINES - BORDER_SHOWN) return n - (ASIC_LINES - BORDER_SHOWN);
    return -1;
}

//
//      The memory the line being drawn reads : the pages for its control register (normal,
//      or 32K of RAM), set as each line starts ; NULL if none were given, when the bus
//      function is called instead.
//
static const uint8_t *const *pages;

/**
 * @brief      Read memory, as the ASIC sees it, for the line being drawn.
 *
 * @param[in]  a     The address
 *
 * @return     The byte there.
 */
static inline uint8_t _Read(uint16_t a) {
    if (pages != NULL) return pages[a >> ASIC_PAGE_SHIFT][a & ((1 << ASIC_PAGE_SHIFT) - 1)];
    return asicBus(a);
}

/**
 * @brief      Find the sprites on a line of tiles, and read their tiles' rows for it.
 *
 * @param[in]  n          The line, 0-191
 * @param[in]  r          The registers
 * @param      found      Filled in, in the order they are to be drawn : sprite 31 first,
 *                        so that sprite 0 is drawn last, on top
 * @param      hash       The line's hash, which the sprites' bytes are mixed into
 *
 * @return     How many are on the line.
 */
static int _FindSprites(int n,const LINEREQUEST *r,SPRITEROW *found,uint32_t *hash) {
    uint16_t table = (r->sprites & 0xFC) << 8;                                      // XXXXXX00 x 256
    uint16_t romPatterns = (r->display & 0xE0) << 8;                                // The tiles' rules : ROM ...
    uint16_t ramPatterns = ((r->tileMap & 0xF0) << 8) | 0x0C00;                     // ... or the pattern RAM
    bool allFromROM = (r->display & ALL_FROM_ROM) != 0;
    int count = 0;
    for (int s = SPRITES - 1;s >= 0;s--) {                                          // 31 first : 0 ends on top
        uint16_t entry = table + s * 4;
        uint8_t control = _Read(entry + 3);
        int size = 1 << (control & 3);                                              // 1x 2x 4x 8x
        int top = _Read(entry + 1) - 4 * size;                                    // Y is its centre : its top
        int dy = n - top;                                                           // Its row of pixels on this line
        if (dy < 0 || dy >= 8 * size) continue;                                     // Not on this line.
        int row = dy / size;                                                        // The tile's row (0-7)
        if (control & 4) row = 7 - row;                                             // Vertical flip
        uint8_t tile = _Read(entry + 2);
        uint16_t a = (tile < 0xE0 || allFromROM) ? romPatterns + tile * 32 : ramPatterns + (tile & 0x1F) * 32;
        SPRITEROW *f = &found[count++];
        f->x = _Read(entry) - 4 * size;                                           // X is its centre : its left
        f->size = size;
        f->flipX = (control & 8) != 0;
        f->mask = _Read(a + row);                                                 // The 8 unused bytes : the mask
        f->red = _Read(a + 8 + row);
        f->green = _Read(a + 16 + row);
        f->blue = _Read(a + 24 + row);
        HASH(*hash,s);HASH(*hash,f->x);HASH(*hash,control);                         // Anything that changes how it
        HASH(*hash,f->mask);HASH(*hash,f->red);HASH(*hash,f->green);HASH(*hash,f->blue);   // looks changes the hash.
    }
    return count;
}

/**
 * @brief      Draw sprites over a line of pixels.
 *
 * @param      pixels  The line : a colour (0-7) for each of the 256 pixels
 * @param[in]  found   The sprites on the line, in the order to draw them
 * @param[in]  count   How many
 * @param[in]  low     The first pixel shown (0, or 16 with 28 columns)
 * @param[in]  high    Just past the last pixel shown (256, or 240 with 28 columns)
 */
static void _DrawSprites(uint8_t *pixels,const SPRITEROW *found,int count,int low,int high) {
    for (int i = 0;i < count;i++) {
        const SPRITEROW *f = &found[i];
        int x = f->x;                                                               // Where the tile's pixel 0 goes
        for (int column = 0;column < 8;column++,x += f->size) {                     // The tile's 8 pixels, in turn
            int c = f->flipX ? 7 - column : column;                                 // Horizontal flip : from the right
            uint8_t bit = 0x80 >> c;
            if (!(f->mask & bit)) continue;                                         // Mask 0 : transparent
            uint8_t colour = ((f->red & bit) ? 1 : 0) | ((f->green & bit) ? 2 : 0) | ((f->blue & bit) ? 4 : 0);
            int from = x < low ? low : x;                                           // Its 1, 2, 4 or 8 pixels,
            int to = x + f->size > high ? high : x + f->size;                       // clipped to the columns shown
            for (int p = from;p < to;p++) pixels[p] = colour;
        }
    }
}

/**
 * @brief      Draw a line.
 *
 *             It is drawn in three steps, each only if needed :
 *
 *             1. What the line is made of is read and hashed : the tiles' pattern bytes
 *                (after the Tile Mask), the sprites on it, and the width. If the hash is the
 *                same as last time, the line is the same, and nothing more is done.
 *             2. The line is made as 256 colours (0-7), one a pixel : the tiles, then the
 *                sprites over them. With 28 columns, the 16 pixels each side are black.
 *             3. That is compared with what the line showed before, and only the runs of
 *                pixels that differ are turned into display pixels and sent to the display.
 *                So a sprite that moves a few pixels sends a few pixels, not the whole line.
 *
 * @param[in]  r     The line, and the registers when it ended
 */
static void _Render(const LINEREQUEST *r) {
    int n = r->line;
    int row = _Row(n);
    bool wide = (r->control & ASIC_CTL_WIDE) != 0;                                  // 32 columns, or 28
    int columns = wide ? ALL_COLUMNS : COLUMNS;
    int first = wide ? 0 : FIRST_COLUMN;                                            // The first column shown
    bool tiles = n < ASIC_ACTIVE_LINES && !(r->display & DISPLAY_OFF);              // A line of tiles, or border
    bool sprites = tiles && (r->control & ASIC_CTL_SPRITES);
    uint8_t patterns[ALL_COLUMNS * 3];                                              // Red, green, blue each column
    SPRITEROW found[SPRITES];
    int spriteCount = 0;
    uint32_t hash = HASH_START;
    HASH(hash,wide);                                                                // The width changes everything.
    pages = (r->control & ASIC_CTL_RAM32) ? asicPagesRAM32 : asicPagesNormal;       // The memory this line sees
    //
    //      1.  Read what the line is made of, and hash it.
    //
    if (tiles) {
        uint16_t map = ((r->tileMap & 0xFC) << 8) + (n >> 3) * 32 + first;           // The row of the tile map
        uint16_t maskTable = ((r->tileMask & 0xFC) << 8) + (n >> 3) * 32 + first;    // The same row of the Tile Mask
        bool masking = (r->control & ASIC_CTL_TILEMASK) != 0;
        uint16_t romPatterns = ((r->display & 0xE0) << 8) + 8 + (n & 7);            // This row of a tile, in ROM
        uint16_t ramPatterns = (((r->tileMap & 0xF0) << 8) | 0x0C00) + 8 + (n & 7); // ... or in the pattern RAM
        bool allFromROM = (r->display & ALL_FROM_ROM) != 0;
        uint8_t *p = patterns;
        for (int column = 0;column < columns;column++) {
            uint8_t tile = _Read(map + column);
            uint16_t a = (tile < 0xE0 || allFromROM) ? romPatterns + tile * 32 : ramPatterns + (tile & 0x1F) * 32;
            p[0] = _Read(a);p[1] = _Read(a + 8);p[2] = _Read(a + 16);         // Red, green, blue
            if (masking) {                                                          // The Tile Mask : a clear bit
                uint8_t m = _Read(maskTable + column);                            // takes the colour out.
                if (!(m & 0x02)) p[0] = 0;
                if (!(m & 0x04)) p[1] = 0;
                if (!(m & 0x08)) p[2] = 0;
            }
            HASH(hash,p[0]);HASH(hash,p[1]);HASH(hash,p[2]);                       // (After the mask : what shows.)
            p += 3;
        }
        if (sprites) spriteCount = _FindSprites(n,r,found,&hash);
    } else {
        HASH(hash,0x10 | (r->display & 7));                                         // A border line : its colour
        HASH(hash,0xFF);                                                            // (never a tile line's hash.)
    }
    if (lineValid[row] && lineHash[row] == hash) return;                            // The same as last time.
    //
    //      2.  Make the line's 256 pixels : black, then the columns shown.
    //
    uint8_t pixels[ALL_WIDTH];
    memset(pixels,0,sizeof(pixels));
    uint8_t *px = pixels + first * 8;
    if (tiles) {                                                                    // Tiles : each column's 8 pixels,
        const uint8_t *p = patterns;                                                // its three colours' bits put
        for (int column = 0;column < columns;column++,p += 3,px += 8) {             // together, a nibble each.
            uint32_t c = spread[p[0]] | (spread[p[1]] << 1) | (spread[p[2]] << 2);
            for (int i = 0;i < 8;i++,c >>= 4) px[i] = c & 7;
        }
        if (spriteCount != 0) _DrawSprites(pixels,found,spriteCount,first * 8,(first + columns) * 8);
    } else {                                                                        // Border : one colour.
        memset(px,r->display & 7,columns * 8);
    }
    //
    //      3.  Find the runs of pixels that differ from what the line showed (all of it, if
    //          it must be drawn again). Runs less than RUN_GAP pixels apart are joined, as
    //          each run sent has a cost of its own. Then keep the new pixels.
    //
    uint8_t *shown = linePixels[row];
    uint16_t spans[2 * MAX_RUNS];                                                   // (First byte, bytes) pairs
    int runStart[MAX_RUNS],runEnd[MAX_RUNS];                                        // Pixels : first, just past last
    int runs = 0;
    if (!lineValid[row]) {                                                          // Draw it all again
        runStart[0] = 0;runEnd[0] = ALL_WIDTH;runs = 1;
    } else {
        for (int g = 0;g < GROUPS;g++) {                                            // (16 at a time first : most
            if (memcmp(shown + g * GROUP,pixels + g * GROUP,GROUP) == 0) continue;  // of a line is the same.)
            for (int x = g * GROUP;x < (g + 1) * GROUP;x++) {
                if (shown[x] == pixels[x]) continue;
                if (runs > 0 && x - runEnd[runs - 1] < RUN_GAP) {                   // Near the last run : join it
                    runEnd[runs - 1] = x + 1;
                } else if (runs < MAX_RUNS) {                                       // A new run
                    runStart[runs] = x;runEnd[runs] = x + 1;runs++;
                } else {                                                            // (Too many : the last one
                    runEnd[runs - 1] = x + 1;                                       // takes in the rest.)
                }
            }
        }
    }
    memcpy(shown,pixels,ALL_WIDTH);
    lineValid[row] = true;lineHash[row] = hash;
    //
    //      Turn the runs into display pixels (each pixel 4 across : three 32 bit words,
    //      from colourWords) in a row, and send just those.
    //
    uint8_t *out = DSPRowBuffer();
    for (int i = 0;i < runs;i++) {
        uint32_t *w = (uint32_t *)(out + PIXEL_BYTE(runStart[i]));                  // (Word aligned : 12 bytes a pixel.)
        for (int x = runStart[i];x < runEnd[i];x++) {
            const uint32_t *cw = colourWords[pixels[x]];
            *w++ = cw[0];*w++ = cw[1];*w++ = cw[2];
        }
        spans[2 * i] = PIXEL_BYTE(runStart[i]);
        spans[2 * i + 1] = (runEnd[i] - runStart[i]) * PIXEL_BYTES;
    }
    DSPRowOutputSpans(out,spans,runs,OUT_Y + row * SCALE_Y,SCALE_Y);
}

#ifndef RUNTIME
// *******************************************************************************************
//
//      The board : lines drawn on core 1. A ring of requests (the line and the registers),
//      one writer (the PV-1000, core 0) and one reader (the task) ; the task sleeps when it
//      is empty, and is woken when a line is put in.
//
// *******************************************************************************************

static LINEREQUEST ring[RING_SIZE];
static volatile uint32_t ringIn = 0,ringOut = 0;                                    // Counts ; in - out waiting
static volatile bool renderSleeping = false;
static TaskHandle_t renderTask = NULL;

static void _RenderTask(void *parameter) {
    while (true) {
        while (__atomic_load_n(&ringOut,__ATOMIC_ACQUIRE) != __atomic_load_n(&ringIn,__ATOMIC_ACQUIRE)) {
            _Render(&ring[ringOut % RING_SIZE]);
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

static void _Queue(const LINEREQUEST *r) {
    while (ringIn - __atomic_load_n(&ringOut,__ATOMIC_ACQUIRE) >= RING_SIZE) {}     // Full : wait for core 1.
    ring[ringIn % RING_SIZE] = *r;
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
        DSPSetWait(ASICVideoWait);                                                  // The menu, the debugger, SHOT.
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
    LINEREQUEST r = { .line = n,.tileMap = asicRegister[REG_TILEMAP],.display = asicRegister[REG_DISPLAY],
                      .control = asicEnhanced[ASIC_EXT_CONTROL],.tileMask = asicEnhanced[ASIC_EXT_TILEMASK],
                      .sprites = asicEnhanced[ASIC_EXT_SPRITES] };
    #ifdef RUNTIME
    _Render(&r);
    #else
    _Queue(&r);
    #endif
}
