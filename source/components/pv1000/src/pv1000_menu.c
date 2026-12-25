// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pv1000_menu.c
//      Purpose :   The menu (F12) : the cartridge, reset, speed.
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      F12 opens it over the display, and the machine stops (and is silent) while it is
//      open. The files are on the storage : the SD card, or in the runtime its storage
//      directory.
//
//          Up, Down, Page Up, Page Down    Move
//          Left, Right                     Change the speed
//          Return                          Do it, or choose a file
//          Backspace                       Back (from the files), or close
//          F12                             Close
//
//      Choosing a cartridge puts it in and resets the machine.
//

#include <stdio.h>
#include <strings.h>
#include <ctype.h>
#include "pv1000_local.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#include "display_module.h"
#include "sound_module.h"
#include "storage_module.h"

#define COLUMNS         (40)
#define ROWS            (20)
#define LIST_ROWS       (15)                                                        // Files shown, from row 2
#define SCALE           (3)
#define CELL_W          (6 * SCALE)
#define CELL_H          (9 * SCALE)
#define BOX_WIDTH       ((COLUMNS + 2) * CELL_W)
#define BOX_HEIGHT      ((ROWS + 2) * CELL_H)
#define BOX_X           ((DSP_WIDTH - BOX_WIDTH) / 2)
#define BOX_Y           ((DSP_HEIGHT - BOX_HEIGHT) / 2)
#define MAX_ENTRIES     (512)

#define COLOUR_BORDER   (0x2040A0)
#define COLOUR_PAPER    (0x000040)
#define COLOUR_INK      (0xFFFFFF)
#define COLOUR_TITLE    (0xFFFF40)
#define COLOUR_DIM      (0x80C0FF)

extern uint8_t debuggerFont[];                                                      // 5 x 7, $20-$7F

enum { ITEM_CART,ITEM_RESET,ITEM_SPEED,ITEM_COUNT };

typedef struct {
    char name[FS_MAXFILENAMESIZE+1];
    bool isDirectory;
} ENTRY;

static bool open = false,releasing = false,browsing = false;
static int item = 0;
static char directory[FS_MAXFILENAMESIZE+1] = "/";
static ENTRY *entries = NULL;
static int entryCount,selected,top,specialCount;
static bool wasDown[256];
static char text[ROWS][COLUMNS+1];
static uint32_t ink[ROWS];
static bool inverse[ROWS];
static bool boxDrawn = false;                                                       // The box is on the display
static char shownText[ROWS][COLUMNS+1];                                             // What each row on it shows
static uint32_t shownInk[ROWS];
static bool shownInverse[ROWS];

static const int speeds[] = { 1,2,4,8,0 };                                          // 0 : flat out
#define SPEED_COUNT     (5)

// *******************************************************************************************
//
//                                      Files
//
// *******************************************************************************************

static bool _Matches(const char *name) {
    const char *dot = strrchr(name,'.');
    if (dot == NULL || strlen(dot) > 4) return false;
    return strcasecmp(dot,".bin") == 0 || strcasecmp(dot,".rom") == 0;
}

static int _Compare(const void *a,const void *b) {
    const ENTRY *ea = a,*eb = b;
    if (ea->isDirectory != eb->isDirectory) return ea->isDirectory ? -1 : 1;
    return strcasecmp(ea->name,eb->name);
}

//
//      The list : "(no cartridge)", "..", directories, then the files.
//
static void _ReadDirectory(void) {
    entryCount = 0;
    strcpy(entries[entryCount].name,"(no cartridge)");
    entries[entryCount++].isDirectory = false;
    specialCount = entryCount;
    if (strcmp(directory,"/") != 0) { strcpy(entries[entryCount].name,"..");entries[entryCount++].isDirectory = true; }
    int first = entryCount;
    int32_t h = FSOpenDirectory(directory);
    if (h >= 0) {
        FSOBJECTINFO info;
        int32_t e;
        while (entryCount < MAX_ENTRIES && ((e = FSReadDirectory(h,&info)) == 0 || e == FSERR_BADNAME)) {
            if (e != 0 || info.name[0] == '.') continue;
            if (!info.isDirectory && !_Matches(info.name)) continue;
            strcpy(entries[entryCount].name,info.name);
            entries[entryCount++].isDirectory = info.isDirectory;
        }
        FSCloseDirectory(h);
    }
    qsort(entries + first,entryCount - first,sizeof(ENTRY),_Compare);
    selected = top = 0;
}

static bool _FullName(char *buffer,const char *name) {
    if (strlen(directory) + strlen(name) + 1 > FS_MAXFILENAMESIZE) return false;
    strcpy(buffer,directory);
    if (buffer[strlen(buffer)-1] != '/') strcat(buffer,"/");
    strcat(buffer,name);
    return true;
}

// *******************************************************************************************
//
//                                          Drawing
//
// *******************************************************************************************

static void _Print(int row,const char *s,uint32_t colour) {
    memset(text[row],' ',COLUMNS);text[row][COLUMNS] = '\0';
    int n = strlen(s);
    if (n > COLUMNS) { s += n - COLUMNS;n = COLUMNS; }                              // (The end of a long name.)
    memcpy(text[row],s,n);
    ink[row] = colour;inverse[row] = false;
}

static void _DrawCharacter(uint8_t *fb,int col,int row,char c,uint32_t fg,uint32_t bg) {
    if (c < 0x20 || c > 0x7F) c = '?';
    const uint8_t *glyph = debuggerFont + (c - 0x20) * 5;
    int x0 = BOX_X + (col + 1) * CELL_W,y0 = BOX_Y + (row + 1) * CELL_H;
    for (int y = 0;y < CELL_H;y++) {
        uint8_t *p = fb + (y0 + y) * DSP_STRIDE + x0 * DSP_BYTES_PER_PIXEL;
        int line = y / SCALE - 1;                                                   // (A line's gap above.)
        for (int x = 0;x < CELL_W;x++) {
            int column = x / SCALE;
            bool on = line >= 0 && line < 7 && column < 5 && (glyph[column] & (1 << line));
            uint32_t c = on ? fg : bg;
            *p++ = c & 0xFF;*p++ = (c >> 8) & 0xFF;*p++ = c >> 16;
        }
    }
}

static const char *_Leaf(const char *name) {
    if (name == NULL) return NULL;
    const char *s = strrchr(name,'/');
    return s == NULL ? name : s + 1;
}

static void _DrawMain(void) {
    char line[COLUMNS * 3];
    _Print(0,"Casio PV-1000 : the menu",COLOUR_TITLE);
    _Print(1,"",COLOUR_INK);
    for (int i = 0;i < ITEM_COUNT;i++) {
        const char *s;
        switch (i) {
            case ITEM_CART: s = PVGetCartridge();snprintf(line,sizeof(line),"Cartridge  %s",s ? _Leaf(s) : "(none)");break;
            case ITEM_RESET: strcpy(line,"Reset");break;
            case ITEM_SPEED:
                if (PVGetSpeed() == 0) strcpy(line,"Speed     < as fast as it goes >");
                else snprintf(line,sizeof(line),"Speed     < %dx >",PVGetSpeed());
                break;
        }
        char full[COLUMNS * 3 + 4];
        snprintf(full,sizeof(full)," %s",line);
        full[COLUMNS] = '\0';
        _Print(2 + i,full,COLOUR_INK);
        inverse[2 + i] = (i == item);
    }
    for (int r = 2 + ITEM_COUNT;r < ROWS - 2;r++) _Print(r,"",COLOUR_INK);
    _Print(ROWS - 2,"Up/Down choose  Left/Right change",COLOUR_DIM);
    _Print(ROWS - 1,"RETURN do it  F12 or BACKSPACE close",COLOUR_DIM);
}

static void _DrawBrowse(void) {
    char line[FS_MAXFILENAMESIZE + 8];
    _Print(0,"Choose a cartridge",COLOUR_TITLE);
    _Print(1,directory,COLOUR_DIM);
    if (selected < top) top = selected;
    if (selected >= top + LIST_ROWS) top = selected - LIST_ROWS + 1;
    for (int i = 0;i < LIST_ROWS;i++) {
        int n = top + i;
        if (n < entryCount) {
            snprintf(line,sizeof(line)," %s%s",entries[n].name,entries[n].isDirectory ? "/" : "");
            line[COLUMNS] = '\0';
            _Print(2 + i,line,COLOUR_INK);
            inverse[2 + i] = (n == selected);
        } else {
            _Print(2 + i,"",COLOUR_INK);
        }
    }
    _Print(ROWS - 3,"",COLOUR_INK);
    _Print(ROWS - 2,"RETURN choose  BACKSPACE back",COLOUR_DIM);
    _Print(ROWS - 1,"F12 close",COLOUR_DIM);
}

//
//      Only the rows that have changed are drawn, each character cell overwritten where it
//      is, so nothing blank is ever on the display (the display reads it all the time).
//
static void _Draw(void) {
    if (browsing) _DrawBrowse(); else _DrawMain();
    uint8_t *fb = DSPGetFrameBuffer();
    if (fb == NULL) return;
    if (!boxDrawn) {                                                                // Opened : the box, and every row.
        DSPFillRect(BOX_X,BOX_Y,BOX_WIDTH,BOX_HEIGHT,COLOUR_BORDER);
        DSPFlush(BOX_Y,BOX_HEIGHT);
        for (int row = 0;row < ROWS;row++) shownText[row][0] = '\0';
        boxDrawn = true;
    }
    for (int row = 0;row < ROWS;row++) {
        if (strcmp(shownText[row],text[row]) == 0 && shownInk[row] == ink[row] && shownInverse[row] == inverse[row]) continue;
        uint32_t fg = ink[row],bg = COLOUR_PAPER;
        if (inverse[row]) { fg = COLOUR_PAPER;bg = COLOUR_INK; }
        for (int col = 0;col < COLUMNS;col++) _DrawCharacter(fb,col,row,text[row][col],fg,bg);
        DSPFlush(BOX_Y + (row + 1) * CELL_H,CELL_H);
        strcpy(shownText[row],text[row]);shownInk[row] = ink[row];shownInverse[row] = inverse[row];
    }
}

// *******************************************************************************************
//
//                                      Keys and choosing
//
// *******************************************************************************************

static bool _Pressed(uint8_t key) {
    bool down = KBDIsUSBKeyDown(key);
    bool pressed = down && !wasDown[key];
    wasDown[key] = down;
    return pressed;
}

static void _Close(void) {
    open = false;releasing = true;browsing = false;boxDrawn = false;
    ASICSoundClear();
    SNDMute(false);
    ASICRedrawAll();
    uint8_t *fb = DSPGetFrameBuffer();                                              // The menu off the display
    if (fb != NULL) { DSPFillRect(BOX_X,BOX_Y,BOX_WIDTH,BOX_HEIGHT,0);DSPFlush(BOX_Y,BOX_HEIGHT); }
}

static void _StartBrowse(void) {
    browsing = true;
    const char *current = PVGetCartridge();
    if (current != NULL && current[0] == '/') {                                     // From where the current one is
        strncpy(directory,current,FS_MAXFILENAMESIZE);directory[FS_MAXFILENAMESIZE] = '\0';
        char *slash = strrchr(directory,'/');
        if (slash == directory) slash[1] = '\0'; else *slash = '\0';
    }
    _ReadDirectory();
    int32_t h = FSOpenDirectory(directory);                                         // (Gone : the top.)
    if (h < 0) { strcpy(directory,"/");_ReadDirectory(); } else FSCloseDirectory(h);
}

static void _ChooseFile(void) {
    ENTRY *e = &entries[selected];
    char name[FS_MAXFILENAMESIZE+1];
    if (selected < specialCount) { PVInsertCartridge(NULL);_Close();return; }
    if (strcmp(e->name,"..") == 0) {
        char *slash = strrchr(directory,'/');
        if (slash == directory) slash[1] = '\0'; else *slash = '\0';
        _ReadDirectory();
    } else if (!_FullName(name,e->name)) {
        return;
    } else if (e->isDirectory) {
        strcpy(directory,name);
        _ReadDirectory();
    } else {
        PVInsertCartridge(name);
        _Close();
    }
}

static void _DoItem(void) {
    switch (item) {
        case ITEM_CART: _StartBrowse();break;
        case ITEM_RESET: PVReset();_Close();break;
        case ITEM_SPEED: _Close();break;
    }
}

static void _Change(int direction) {
    if (item != ITEM_SPEED) return;
    int n = 0;
    for (int i = 0;i < SPEED_COUNT;i++) if (speeds[i] == PVGetSpeed()) n = i;
    n += direction;
    if (n >= 0 && n < SPEED_COUNT) PVSetSpeed(speeds[n]);                            // (At once.)
}

/**
 * @brief      The menu : opened by F12. Call it each time round the main loop.
 *
 * @return     true if it is open, or its keys are still down : the machine should not
 *             run.
 */
bool PVMenuUpdate(void) {
    if (releasing) {                                                                // So the machine doesn't get them.
        releasing = KBDIsUSBKeyDown(KEY_ENTER) || KBDIsUSBKeyDown(KEY_BACKSPACE) || KBDIsUSBKeyDown(KEY_F12);
        if (releasing) return true;
    }
    if (!open) {
        if (!_Pressed(KEY_F12)) return false;
        if (entries == NULL) entries = malloc(sizeof(ENTRY) * MAX_ENTRIES);
        if (entries == NULL) return false;
        open = true;browsing = false;
        SNDMute(true);
        for (int i = 0;i < 256;i++) wasDown[i] = KBDIsUSBKeyDown(i);
        _Draw();
        return true;
    }
    bool redraw = false;
    if (browsing) {
        int was = selected;
        if (_Pressed(KEY_UP) && selected > 0) selected--;
        if (_Pressed(KEY_DOWN) && selected < entryCount - 1) selected++;
        if (_Pressed(KEY_PAGEUP)) selected = (selected > LIST_ROWS) ? selected - LIST_ROWS : 0;
        if (_Pressed(KEY_PAGEDOWN)) selected = (selected + LIST_ROWS < entryCount) ? selected + LIST_ROWS : entryCount - 1;
        if (_Pressed(KEY_ENTER) || _Pressed(KEY_KPENTER)) { _ChooseFile();redraw = true; }
        if (open && _Pressed(KEY_BACKSPACE)) { browsing = false;redraw = true; }
        redraw |= (selected != was);
    } else {
        int was = item;
        if (_Pressed(KEY_UP) && item > 0) item--;
        if (_Pressed(KEY_DOWN) && item < ITEM_COUNT - 1) item++;
        if (_Pressed(KEY_LEFT)) { _Change(-1);redraw = true; }
        if (_Pressed(KEY_RIGHT)) { _Change(1);redraw = true; }
        if (_Pressed(KEY_ENTER) || _Pressed(KEY_KPENTER)) { _DoItem();redraw = true; }
        if (open && _Pressed(KEY_BACKSPACE)) _Close();
        redraw |= (item != was);
    }
    if (open && _Pressed(KEY_F12)) _Close();
    if (open && redraw) _Draw();
    return open || releasing;                                                       // (Closed : not until they're up.)
}
