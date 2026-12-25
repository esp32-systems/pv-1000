; *******************************************************************************************
; *******************************************************************************************
;
;       Name :      demo.asm
;       Purpose :   A 16K cartridge that shows the enhancements' Tile Mask and sprites :
;                   the same white tiles shown in 7 colours, and 32 balls bouncing over them
;                   (18 at 1x, 8 at 2x, 4 at 4x and 2 at 8x).
;       Date :      20th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
; *******************************************************************************************
;
;       Assembled with zasm (make, in this directory) to roms/demo/tilemask.bin. The tile
;       patterns and the balls' starting places come from makepatterns.py (patterns.inc).
;
;       The enhancements (documents/enhancements.md) used :
;
;           port $00, the control register :
;               bit 0   32K of RAM at $8000-$FFFF, so the tables can go at $C000 and up
;               bit 4   sprites
;               bit 5   the Tile Mask
;           port $01    the Tile Mask table's address / 256 : $C0, so $C000
;           port $02    the sprite table's address / 256 : $C4, so $C400
;
;       Memory :
;
;           $0000-$1FFF     the code
;           $2000-$3FFF     the tile patterns (ASIC $FF bits 7-5 = 1 : pattern bank $2000)
;           $B800-$BAFF     the tile map, 32 x 24 (ASIC $FE = $B8)
;           $C000-$C2FF     the Tile Mask table : the same layout as the tile map, so the
;                           mask byte for a tile is at its tile map address + $0800
;           $C400-$C47F     the sprite table : 32 x 4 bytes, X, Y, tile, control
;           $C500-$C5BF     the balls' speeds and limits : 32 x 6 bytes : X and Y speeds
;                           (signed), then X's least and most + 1, then Y's (X and Y
;                           are the ball's centre, so a bigger ball must turn sooner)
;           $FFFF down      the stack
;

; *******************************************************************************************
;
;                                       Constants
;
; *******************************************************************************************

CONTROL         equ     $00                     ; The enhancements' control register
TILEMASKPORT    equ     $01                     ; The Tile Mask table's address / 256
SPRITEPORT      equ     $02                     ; The sprite table's address / 256
SOUND           equ     $FB                     ; The ASIC's sound control
IRQENABLE       equ     $FC                     ; The ASIC's interrupt enables
JOYSTICK        equ     $FD                     ; Joystick rows ; writing acknowledges the IRQ
TILEMAPPORT     equ     $FE                     ; Where the tile map is
DISPLAY         equ     $FF                     ; Pattern bank, display on/off, border colour

CTL_RAM32       equ     $01                     ; Control bits used here
CTL_SPRITES     equ     $10
CTL_TILEMASK    equ     $20

TILEMAP         equ     $B800                   ; The tile map
TILEMASK        equ     $C000                   ; The Tile Mask table (TILEMAP + $0800)
SPRITES         equ     $C400                   ; The sprite table
SPEEDS          equ     $C500                   ; The balls' speeds

BALLS           equ     32                      ; How many sprites are used
SPEEDBYTES      equ     6                       ; A ball's speeds and limits : X speed, Y speed,
                                                ; X least, X most + 1, Y least, Y most + 1.
                                                ; (They depend on its size, so each has its own.)

TEXTROW         equ     2                       ; The first row of text
TEXTCOLUMN      equ     7                       ; Its column : centred in columns 2-29
ROWGAP          equ     3                       ; Rows from one line of text to the next

; *******************************************************************************************
;
;                       The start (the Z80 starts at $0000 after a reset)
;
; *******************************************************************************************

#target rom
#code ROM,0,$4000                               ; A 16K cartridge

        jp      Start                           ; Over the interrupt handler, to the start

; *******************************************************************************************
;
;       The interrupt (IM 1 : RST $38). Only the ASIC's prerender interrupt is turned on,
;       once a frame, after the last line of tiles. Writing $FD acknowledges it. The main
;       loop waits for it with HALT, so this need do nothing else.
;
; *******************************************************************************************

        org     $0038
Interrupt:
        push    af                              ; (A is changed by nothing but the OUT.)
        out     (JOYSTICK),a                    ; Writing $FD : the prerender IRQ is acknowledged
        pop     af
        ei                                      ; Interrupts back on, for the next frame
        reti

; *******************************************************************************************
;
;                                   Setting up
;
; *******************************************************************************************

Start:
        di                                      ; No interrupts while setting up
        ld      a,CTL_RAM32+CTL_SPRITES+CTL_TILEMASK
        out     (CONTROL),a                     ; The enhancements on : 32K, sprites, Tile Mask
        ld      sp,$0000                        ; The stack : the first push goes to $FFFF
        im      1                               ; Interrupts go to $0038

        xor     a                               ; The ASIC :
        out     (SOUND),a                       ;   sound off
        out     (IRQENABLE),a                   ;   no interrupts yet
        ld      a,TILEMAP/256
        out     (TILEMAPPORT),a                 ;   the tile map at $B800
        ld      a,$20
        out     (DISPLAY),a                     ;   patterns from $2000, display on, black border
        ld      a,TILEMASK/256
        out     (TILEMASKPORT),a                ; The Tile Mask table at $C000
        ld      a,SPRITES/256
        out     (SPRITEPORT),a                  ; The sprite table at $C400

;
;       Clear the tile map to spaces (tile 0), and the Tile Mask to 0 (nothing shown : the
;       spaces are blank anyway).
;
        ld      hl,TILEMAP                      ; Fill $B800-$BAFF with 0 :
        ld      de,TILEMAP+1                    ; the first byte is set, then LDIR
        ld      bc,32*24-1                      ; copies it along, one byte behind.
        ld      (hl),0
        ldir
        ld      hl,TILEMASK                     ; The same for $C000-$C2FF
        ld      de,TILEMASK+1
        ld      bc,32*24-1
        ld      (hl),0
        ldir

;
;       The text : the same message on 7 rows, in colours 1 to 7. The tiles are the same
;       white font every time ; only the Tile Mask's byte for each tile differs. Its bits
;       1, 2 and 3 let red, green and blue through, so the mask is the colour x 2.
;
        ld      c,1                             ; C : the colour, 1 (red) to 7 (white)
        ld      hl,TILEMAP+TEXTROW*32+TEXTCOLUMN    ; HL : where the row's text starts
TextRow:
        push    hl                              ; (Kept : the start of the row.)
        ld      de,Message                      ; DE : the message
TextCharacter:
        ld      a,(de)                          ; The next character
        or      a                               ; $00 : the end of the message
        jr      z,TextRowDone
        sub     $20                             ; The tile : the character - $20
        ld      (hl),a                          ; ... into the tile map
        ld      a,h                             ; The Tile Mask byte is $0800 further
        add     a,$08                           ; on ($B8xx -> $C0xx) :
        ld      h,a
        ld      a,c                             ; the colour x 2 (bits 1-3 : red, green, blue)
        add     a,a
        ld      (hl),a
        ld      a,h                             ; Back to the tile map
        sub     $08
        ld      h,a
        inc     hl                              ; The next column
        inc     de                              ; The next character
        jr      TextCharacter
TextRowDone:
        pop     hl                              ; The start of the row ...
        ld      de,ROWGAP*32                    ; ... three rows down
        add     hl,de
        inc     c                               ; The next colour
        ld      a,c
        cp      8                               ; Done all 7 ?
        jr      nz,TextRow

;
;       The balls : their starting places (the sprite table) and speeds, from patterns.inc.
;
        ld      hl,SpriteStart                  ; 32 sprites x 4 bytes
        ld      de,SPRITES
        ld      bc,BALLS*4
        ldir
        ld      hl,SpeedStart                   ; 32 balls : speeds and limits
        ld      de,SPEEDS
        ld      bc,BALLS*SPEEDBYTES
        ldir

;
;       Turn on the prerender interrupt (once a frame), and go.
;
        ld      a,$01                           ; $FC bit 0 : the prerender interrupt
        out     (IRQENABLE),a
        ei

; *******************************************************************************************
;
;       The main loop : wait for the frame's interrupt, then move the balls. They are moved
;       while the ASIC is not drawing (the interrupt comes after the last line of tiles),
;       so a ball is never seen half moved.
;
; *******************************************************************************************

MainLoop:
        halt                                    ; Wait for the interrupt
        call    MoveBalls
        jr      MainLoop

; *******************************************************************************************
;
;       Move every ball by its speed, bouncing it off the edges : if it goes past one, its
;       speed is turned round, and it is moved back by the new speed, so it ends inside.
;
;       IX : the ball's sprite (X at +0, Y at +1).
;       IY : its speeds (X at +0, Y at +1), and its limits : X's least (+2) and most + 1
;            (+3), Y's least (+4) and most + 1 (+5).
;
; *******************************************************************************************

MoveBalls:
        ld      ix,SPRITES                      ; The first ball's sprite
        ld      iy,SPEEDS                       ; and speeds
        ld      b,BALLS                         ; B : the balls left
MoveBall:
;
;       Across.
;
        ld      a,(ix+0)                        ; X + its speed
        add     a,(iy+0)
        ld      (ix+0),a
        cp      (iy+2)                          ; Past the left (for its size) ?
        jr      c,BounceX
        cp      (iy+3)                          ; Past the right (for its size) ?
        jr      c,MovedX
BounceX:
        ld      a,(iy+0)                        ; Turn the speed round
        neg
        ld      (iy+0),a
        add     a,(ix+0)                        ; and move back inside by it
        ld      (ix+0),a
MovedX:
;
;       Down.
;
        ld      a,(ix+1)                        ; Y + its speed
        add     a,(iy+1)
        ld      (ix+1),a
        cp      (iy+4)                          ; Past the top (for its size) ?
        jr      c,BounceY
        cp      (iy+5)                          ; Past the bottom (for its size) ?
        jr      c,MovedY
BounceY:
        ld      a,(iy+1)                        ; Turn the speed round
        neg
        ld      (iy+1),a
        add     a,(ix+1)                        ; and move back inside by it
        ld      (ix+1),a
MovedY:
;
;       The next ball.
;
        ld      de,4                            ; 4 bytes a sprite
        add     ix,de
        ld      de,SPEEDBYTES                   ; The next ball's speeds and limits
        add     iy,de
        djnz    MoveBall
        ret

; *******************************************************************************************
;
;                                       Data
;
; *******************************************************************************************

Message:
        db      "PV-1000 TILE MASK",0           ; 17 characters, so centred at column 7

        org     $2000                           ; The patterns : pattern bank 1 ($FF bits 7-5)

#include "patterns.inc"
