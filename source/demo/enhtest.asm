; *******************************************************************************************
; *******************************************************************************************
;
;       Name :      enhtest.asm
;       Purpose :   A test cartridge for the enhancements' control register (port $00) :
;                   every bit, checked headlessly (source/demo/enhtest.py).
;       Date :      20th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
; *******************************************************************************************
;
;       Part 1 tests the memory and speed bits (0, 1 and 2), and leaves its results at
;       RESULTS ($BF00). That address is in the 2K that is always there, with the 32K bit on
;       or off, so enhtest.py can read it with control.py's peek. RESULTS+$1F is set to $AA
;       when part 1 is done.
;
;       Part 2 sets up a screen for the video bits (3, 4 and 5), for a screenshot :
;
;           bit 3   all 32 columns : '<' in columns 0 and 1, '>' in columns 30 and 31, on
;                   every row, which only show in 32 columns.
;           bit 5   the Tile Mask : rows of 'TILE MASK' in colours 1 to 7.
;           bit 4   sprites : the letter 'F' at 1x, 2x, 4x and 8x, and with each flip, and
;                   two balls overlapping (sprite 0 must be on top of sprite 1).
;
;       Part 3 tests the sound bit (6), for a recording (pv1000 -wav). Channel 3 plays a
;       sequence of sounds, each 60 frames (about a second), the screen left as part 2 set
;       it. The sound is off until it starts, so enhtest.py finds its start by the first
;       sound :
;
;           0   a square, P = 33 (291Hz), bit 6 off : the PV-1000's own
;           1   bit 6 on, the volume 15 : the same as 0
;           2   the volume 9 : 6 steps of 3dB down, so 1/8 of 0
;           3   the volume 15, the noise period 62 : noise
;           4   the noise period 0 (the square again), the volume from the envelope : shape
;               0 (15 down to 0, then 0), period 545 (0.5 seconds)
;           5   bit 6 off again : the same as 0 (the volume and the envelope are not used)
;           6   the sound off ($FB = 0) : silent
;
;       The results, a byte each (the value expected) :
;
;           +$00  $B800 after $11 written to $8000, 32K off ($11 : the 2K is mirrored)
;           +$01  $C000, 32K off ($FF : nothing there)
;           +$02  $B800 after $22 written to $8000, 32K on ($11 : no longer mirrored)
;           +$03  $8000, 32K on ($22)
;           +$04  $C000 after $33 written to it, 32K on ($33)
;           +$05  $FFFF after $44 written to it, 32K on ($44)
;           +$06  $8000, 32K off again ($11 : the mirror of $B800 again)
;           +$07  $C000, 32K off again ($FF)
;           +$08  $3F00 as the cartridge has it (ROMBYTE)
;           +$09  $3F00 after $5A written to it, ROM write off (ROMBYTE : not written)
;           +$0A  $3F00 after $5A written to it, ROM write on ($5A)
;           +$0B  $7F00 (the cartridge's second copy), ROM write on (ROMBYTE : the copies
;                 are separate)
;           +$0C  $3F00 after $A5 written to it, ROM write off again ($5A : not written)
;           +$0D  +$0E  loops counted in one frame, normal speed (low, high)
;           +$0F  +$10  loops counted in one frame, faster CPU (low, high)
;           +$1F  $AA : part 1 is done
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
JOYSTICK        equ     $FD                     ; Writing acknowledges the prerender IRQ
TILEMAPPORT     equ     $FE                     ; Where the tile map is
DISPLAY         equ     $FF                     ; Pattern bank, display on/off, border colour

CTL_RAM32       equ     $01                     ; The control register's bits
CTL_ROMWRITE    equ     $02
CTL_FAST        equ     $04
CTL_WIDE        equ     $08
CTL_SPRITES     equ     $10
CTL_TILEMASK    equ     $20
CTL_SOUND       equ     $40
PART2CONTROL    equ     CTL_RAM32+CTL_WIDE+CTL_SPRITES+CTL_TILEMASK

SQUARE3         equ     $FA                     ; Channel 3's square : P
CHANNEL3        equ     $30                     ; Channel 3's enhancement : + 0 the volume,
                                                ; + 1 the noise period, + 2 + 3 the envelope's
                                                ; period, + 4 its shape

TILEMAP         equ     $B800                   ; The tile map
TILEMAPEND      equ     TILEMAP+32*24           ; Just past its end
TILEMASK        equ     $C000                   ; The Tile Mask table (32K on)
SPRITES         equ     $C400                   ; The sprite table (32K on)
RESULTS         equ     $BF00                   ; Part 1's results (always there)
FRAMES          equ     $BF80                   ; Counted by the interrupt

ROMTEST         equ     $3F00                   ; A byte of the cartridge, to write to
ROMBYTE         equ     $C3                     ; What is there (see the end of this file)

TILE_LT         equ     '<'-$20                 ; Tiles : a character - $20
TILE_GT         equ     '>'-$20
TILE_F          equ     'F'-$20
TILE_BALL       equ     $40                     ; The first ball

#target rom
#code ROM,0,$4000                               ; A 16K cartridge

        jp      Start

; *******************************************************************************************
;
;       The interrupt : the prerender interrupt, once a frame. It counts the frames at
;       FRAMES, which part 1 uses to time its loops.
;
; *******************************************************************************************

        org     $0038
Interrupt:
        push    af
        push    hl
        out     (JOYSTICK),a                    ; Acknowledge it
        ld      hl,FRAMES                       ; One more frame
        inc     (hl)
        pop     hl
        pop     af
        ei
        reti

; *******************************************************************************************
;
;                                       Setting up
;
; *******************************************************************************************

Start:
        di
        ld      sp,$C000                        ; The stack : below $C000, in the 2K's mirror
        im      1                               ; ($BFxx down, so always there.)
        xor     a
        out     (CONTROL),a                     ; Every enhancement off (as after a reset)
        out     (SOUND),a                       ; Sound off
        out     (IRQENABLE),a                   ; No interrupts yet
        ld      a,TILEMAP/256
        out     (TILEMAPPORT),a                 ; The tile map at $B800
        ld      a,$20
        out     (DISPLAY),a                     ; Patterns from $2000, display on, black border
        ld      hl,RESULTS                      ; Clear the results and the frame count
        ld      de,RESULTS+1                    ; ($BF00-$BFFF)
        ld      bc,$FF
        ld      (hl),0
        ldir

; *******************************************************************************************
;
;       Part 1 : bit 0, 32K of RAM.
;
; *******************************************************************************************

        ld      ix,RESULTS                      ; IX : the results
;
;       Off : the 2K is seen 8 times in $8000-$BFFF, and $C000 up is nothing.
;
        ld      a,$11
        ld      ($8000),a                       ; Written at $8000 ...
        ld      a,($B800)                       ; ... seen at $B800
        ld      (ix+$00),a
        ld      a,($C000)                       ; Nothing : $FF
        ld      (ix+$01),a
;
;       On : 32K, every address its own.
;
        ld      a,CTL_RAM32
        out     (CONTROL),a
        ld      a,$22
        ld      ($8000),a                       ; $8000 is now separate from $B800
        ld      a,($B800)
        ld      (ix+$02),a
        ld      a,($8000)
        ld      (ix+$03),a
        ld      a,$33                           ; $C000 and $FFFF are RAM now
        ld      ($C000),a
        ld      a,($C000)
        ld      (ix+$04),a
        ld      a,$44
        ld      ($FFFF),a
        ld      a,($FFFF)
        ld      (ix+$05),a
;
;       Off again : back to the mirrors.
;
        xor     a
        out     (CONTROL),a
        ld      a,($8000)                       ; The mirror of $B800 again
        ld      (ix+$06),a
        ld      a,($C000)                       ; Nothing again
        ld      (ix+$07),a

; *******************************************************************************************
;
;       Part 1 : bit 1, the cartridge's space made writable.
;
; *******************************************************************************************

        ld      a,(ROMTEST)                     ; As the cartridge has it
        ld      (ix+$08),a
        ld      a,$5A                           ; Off : writing does nothing
        ld      (ROMTEST),a
        ld      a,(ROMTEST)
        ld      (ix+$09),a
        ld      a,CTL_ROMWRITE                  ; On : it can be written
        out     (CONTROL),a
        ld      a,$5A
        ld      (ROMTEST),a
        ld      a,(ROMTEST)
        ld      (ix+$0A),a
        ld      a,(ROMTEST+$4000)               ; The 16K cartridge's second copy, at $4000 on :
        ld      (ix+$0B),a                      ; not changed (the copies are separate)
        xor     a                               ; Off again : read only, but what was written
        out     (CONTROL),a                     ; stays (until a reset)
        ld      a,$A5
        ld      (ROMTEST),a
        ld      a,(ROMTEST)
        ld      (ix+$0C),a

; *******************************************************************************************
;
;       Part 1 : bit 2, the faster CPU. A loop is counted for one whole frame, at normal
;       speed then faster : the frames are counted by the interrupt.
;
; *******************************************************************************************

        ld      a,$01                           ; The prerender interrupt on
        out     (IRQENABLE),a
        ei
        call    CountFrame                      ; Normal speed
        ld      (ix+$0D),e
        ld      (ix+$0E),d
        ld      a,CTL_FAST                      ; Faster
        out     (CONTROL),a
        call    CountFrame
        ld      (ix+$0F),e
        ld      (ix+$10),d
        xor     a                               ; Back to normal
        out     (CONTROL),a
        ld      (ix+$1F),$AA                    ; Part 1 done
        jr      Part2

;
;       Count round a loop from one frame's start to the next. Returns DE : the count.
;
CountFrame:
        ld      hl,FRAMES
        ld      a,(hl)                          ; Wait for the next frame to start ...
CountWait:
        cp      (hl)
        jr      z,CountWait
        ld      a,(hl)                          ; ... then count until the one after
        ld      de,0
CountLoop:
        inc     de                              ; One more time round
        cp      (hl)                            ; The frame changed ?
        jr      z,CountLoop
        ret

; *******************************************************************************************
;
;       Part 2 : the video bits, for a screenshot.
;
; *******************************************************************************************

Part2:
        di
        ld      a,PART2CONTROL
        out     (CONTROL),a                     ; 32K (for the tables), 32 columns, sprites, mask
        ld      a,TILEMASK/256
        out     (TILEMASKPORT),a
        ld      a,SPRITES/256
        out     (SPRITEPORT),a
;
;       The tile map : spaces, with '<' in columns 0-1 and '>' in columns 30-31 on every row.
;       The Tile Mask : white (all three colours) everywhere to start with.
;
        ld      hl,TILEMAP                      ; Spaces
        ld      de,TILEMAP+1
        ld      bc,32*24-1
        ld      (hl),0
        ldir
        ld      hl,TILEMASK                     ; White : bits 1, 2, 3
        ld      de,TILEMASK+1
        ld      bc,32*24-1
        ld      (hl),$0E
        ldir
        ld      hl,TILEMAP                      ; The edges, on each of the 24 rows,
        ld      de,32                           ; a row apart
Edges:
        ld      (hl),TILE_LT                    ; Columns 0 and 1
        inc     hl
        ld      (hl),TILE_LT
        push    hl
        ld      bc,29                           ; Columns 30 and 31
        add     hl,bc
        ld      (hl),TILE_GT
        inc     hl
        ld      (hl),TILE_GT
        pop     hl
        dec     hl                              ; Back to column 0, then the next row
        add     hl,de
        ld      a,h                             ; (BC is used for the add, so the rows are
                                                ; counted by the address : up to the end.)
        cp      TILEMAPEND>>8                   ; (The high byte ...
        jr      nz,Edges
        ld      a,l
        cp      TILEMAPEND&$FF                  ; ... then the low.)
        jr      nz,Edges
;
;       The Tile Mask : 'TILE MASK' on rows 2 to 8, in colours 1 to 7 (the mask : the
;       colour x 2), at column 4.
;
        ld      c,1                             ; The colour
        ld      hl,TILEMAP+2*32+4               ; Row 2, column 4
MaskRow:
        push    hl
        ld      de,Message
MaskCharacter:
        ld      a,(de)
        or      a
        jr      z,MaskRowDone
        sub     $20                             ; The tile
        ld      (hl),a
        ld      a,h                             ; The mask : $0800 on ($B8xx -> $C0xx)
        add     a,$08
        ld      h,a
        ld      a,c
        add     a,a
        ld      (hl),a
        ld      a,h
        sub     $08
        ld      h,a
        inc     hl
        inc     de
        jr      MaskCharacter
MaskRowDone:
        pop     hl
        ld      de,32                           ; The next row
        add     hl,de
        inc     c
        ld      a,c
        cp      8
        jr      nz,MaskRow
;
;       The sprites, from the table at the end : then every other sprite off screen (Y at
;       the bottom, past line 191).
;
        ld      hl,SpriteTable
        ld      de,SPRITES
        ld      bc,SpriteTableEnd-SpriteTable
        ldir
        ld      hl,SPRITES+SpriteTableEnd-SpriteTable   ; The rest : off the bottom
        ld      b,32-(SpriteTableEnd-SpriteTable)/4
HideSprites:
        ld      (hl),0                          ; X
        inc     hl
        ld      (hl),250                        ; Y : below the 192 lines
        inc     hl
        ld      (hl),0                          ; Tile
        inc     hl
        ld      (hl),0                          ; Control
        inc     hl
        djnz    HideSprites

; *******************************************************************************************
;
;       Part 3 : the sound bit, for a recording. Each step is 60 frames (Wait60).
;
; *******************************************************************************************

        ei                                      ; (Frames are counted again.)
        ld      a,$02                           ; 0 : the sound on ($FB bit 1) ...
        out     (SOUND),a
        ld      a,33                            ; ... a square on channel 3, P = 33 (291Hz)
        out     (SQUARE3),a
        call    Wait60

        ld      a,15                            ; 1 : the volume 15 ...
        out     (CHANNEL3+0),a
        ld      a,PART2CONTROL+CTL_SOUND        ; ... and bit 6 on
        out     (CONTROL),a
        call    Wait60

        ld      a,9                             ; 2 : the volume 9 (-18dB)
        out     (CHANNEL3+0),a
        call    Wait60

        ld      a,15                            ; 3 : the volume 15 ...
        out     (CHANNEL3+0),a
        ld      a,62                            ; ... and noise (period 62 : the fastest)
        out     (CHANNEL3+1),a
        call    Wait60

        xor     a                               ; 4 : the square again ...
        out     (CHANNEL3+1),a
        ld      a,$10                           ; ... its volume the envelope's ...
        out     (CHANNEL3+0),a
        ld      a,545&$FF                       ; ... which takes 0.5 seconds ...
        out     (CHANNEL3+2),a
        ld      a,545>>8
        out     (CHANNEL3+3),a
        xor     a                               ; ... to go from 15 to 0 (shape 0 : written,
        out     (CHANNEL3+4),a                  ; it starts)
        call    Wait60

        ld      a,PART2CONTROL                  ; 5 : bit 6 off : the square at full again
        out     (CONTROL),a
        call    Wait60

        xor     a                               ; 6 : the sound off
        out     (SOUND),a
Forever:
        jr      Forever                         ; Done

;
;       Wait for 60 frames to start (the interrupt counts them at FRAMES).
;
Wait60:
        ld      b,60
Wait60Frame:
        ld      hl,FRAMES
        ld      a,(hl)                          ; Wait for FRAMES to change
Wait60Wait:
        cp      (hl)
        jr      z,Wait60Wait
        djnz    Wait60Frame
        ret

Message:
        db      "TILE MASK",0

;
;       The sprites shown : X, Y (the centre), tile, control (bits 0-1 size, 2 vertical flip,
;       3 horizontal flip). Its left is X - 4 x size, its top Y - 4 x size : the pixel and
;       line it starts at are given. Sprite 0 overlaps sprite 1, and is on top.
;
SpriteTable:
        db      100,104,TILE_BALL+0,$00         ; 0 : a ball (pixel 96, line 100) ...
        db      108,112,TILE_BALL+1,$01         ; 1 : ... over a bigger one, 2x (100, 104)
        db      20,100,TILE_F,$00               ; 2 : 'F' 1x (16, 96)
        db      40,104,TILE_F,$01               ; 3 : 'F' 2x (32, 96)
        db      72,112,TILE_F,$02               ; 4 : 'F' 4x (56, 96)
        db      48,168,TILE_F,$03               ; 5 : 'F' 8x (16, 136)
        db      154,104,TILE_F,$05              ; 6 : 'F' 2x, flipped vertically (146, 96)
        db      184,104,TILE_F,$09              ; 7 : 'F' 2x, flipped horizontally (176, 96)
        db      214,104,TILE_F,$0D              ; 8 : 'F' 2x, flipped both ways (206, 96)
        db      4,174,TILE_F,$01                ; 9 : 'F' 2x, half off the left (-4, 166)
SpriteTableEnd:

        org     $2000                           ; The patterns : pattern bank 1

#include "patterns.inc"

        org     ROMTEST                         ; (After the patterns : zasm only goes forward.)
        db      ROMBYTE                         ; The byte part 1 writes to
