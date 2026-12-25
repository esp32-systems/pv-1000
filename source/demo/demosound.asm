; *******************************************************************************************
; *******************************************************************************************
;
;       Name :      demosound.asm
;       Purpose :   A 16K cartridge that plays a tune, switching every 3 seconds between the
;                   PV-1000's own sound and the enhanced sound (volume, noise, envelopes).
;       Date :      20th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
; *******************************************************************************************
;
;       Assembled with zasm (make, in this directory) to roms/demo/demosound.bin. The tune
;       comes from maketune.py (tune.inc), the font from makepatterns.py (patterns.inc).
;
;       The tune is played the same way all the time : every step writes the squares'
;       periods ($F8-$FA) and the enhancement's registers ($10-$34). Only bit 6 of the
;       control register changes, every 3 seconds, and with it what is heard :
;
;           Standard    the melody and the bass as plain squares, all at full volume ; the
;                       drums are silent (the PV-1000 has no noise). A note repeated runs
;                       into the last, as there is no way to start it again.
;
;           Enhanced    the melody (channel 3) and the bass (channel 2) each start with an
;                       envelope that dies away (shape 0), so each note is plucked, and a
;                       repeated note is heard again ; the bass dies more slowly. Channel 1
;                       plays the drums as noise : a hi-hat (fast noise, short) and a snare
;                       (slower noise, longer), each with its own envelope.
;
;       The enhancements (documents/enhancements.md) used :
;
;           port $00, the control register : bit 6, the sound
;           ports $10-$14   channel 1 (the drums) : volume, noise period, envelope period
;                           (low, high) and shape
;           ports $20-$24   channel 2 (the bass) : the same
;           ports $30-$34   channel 3 (the melody) : the same
;
;       Memory (the PV-1000's own 2K at $B800-$BFFF) :
;
;           $0000-$1FFF     the code, the tune and the text
;           $2000-$3FFF     the tile patterns (ASIC $FF bits 7-5 = 1 : pattern bank $2000) :
;                           tiles $00-$3F are the characters $20-$5F
;           $B800-$BAFF     the tile map, 32 x 24 (ASIC $FE = $B8)
;           $BB00-$BB0F     the variables
;           $BFFF down      the stack
;

; *******************************************************************************************
;
;                                       Constants
;
; *******************************************************************************************

CONTROL         equ     $00                     ; The enhancements' control register
CTL_SOUND       equ     $40                     ; Its bit 6 : the enhanced sound

SQUARE1         equ     $F8                     ; The squares' periods : P, bits 0-5
SQUARE2         equ     $F9                     ; (8739Hz / (63 - P) ; 63 stops it)
SQUARE3         equ     $FA
SOUND           equ     $FB                     ; Bit 1 sound on, bit 0 XOR mode
IRQENABLE       equ     $FC                     ; The ASIC's interrupt enables
JOYSTICK        equ     $FD                     ; Joystick rows ; writing acknowledges the IRQ
TILEMAPPORT     equ     $FE                     ; Where the tile map is
DISPLAY         equ     $FF                     ; Pattern bank, display on/off, border colour

DRUMS           equ     $10                     ; The enhancement's blocks : channel 1, the drums
BASS            equ     $20                     ; channel 2, the bass
MELODY          equ     $30                     ; channel 3, the melody
VOLUME          equ     0                       ; Each block : + 0 the volume (bit 4 : envelope)
NOISE           equ     1                       ;              + 1 the noise period (0 : square)
ENVLOW          equ     2                       ;              + 2 the envelope period, low
ENVHIGH         equ     3                       ;              + 3                     , high
SHAPE           equ     4                       ;              + 4 the shape : starts it again

USE_ENVELOPE    equ     $10                     ; Volume bit 4 : the envelope gives the volume
DECAY           equ     $00                     ; Shape 0 : 15 down to 0, then 0

;
;       The envelopes : each steps 16 times, every period + 1 ticks of 17,478Hz. So a
;       period is 17478 x seconds / 16 - 1.
;
MELODYENV       equ     545                     ; 0.5 seconds
BASSENV         equ     1091                    ; 1 second
HATENV          equ     54                      ; 0.05 seconds
SNAREENV        equ     217                     ; 0.2 seconds
HATNOISE        equ     62                      ; The noise : shifted every 2 x (63 - P) ticks,
SNARENOISE      equ     57                      ; so the hi-hat high, the snare lower

HOLD            equ     $FF                     ; In the tune : the note goes on
REST            equ     63                      ; ... the square stopped

STEPFRAMES      equ     8                       ; Frames a step of the tune
MODEFRAMES      equ     178                     ; Frames between switches : 3 seconds (59.3 a second)

TILEMAP         equ     $B800                   ; The tile map
TITLEROW        equ     8                       ; Where the text goes
MODEROW         equ     14

STEPTIMER       equ     $BB00                   ; Frames to the next step
MODETIMER       equ     $BB01                   ; Frames to the next switch
MODE            equ     $BB02                   ; The control register : 0 or CTL_SOUND
TUNEPTR         equ     $BB03                   ; The next step of the tune (2 bytes)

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
;       once a frame. Writing $FD acknowledges it. The main loop waits for it with HALT, so
;       this need do nothing else.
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
        xor     a
        out     (CONTROL),a                     ; The enhancements off : the standard sound first
        ld      sp,$C000                        ; The stack : the first push goes to $BFFF
        im      1                               ; Interrupts go to $0038

        xor     a                               ; The ASIC :
        out     (IRQENABLE),a                   ;   no interrupts yet
        ld      a,TILEMAP/256
        out     (TILEMAPPORT),a                 ;   the tile map at $B800
        ld      a,$20
        out     (DISPLAY),a                     ;   patterns from $2000, display on, black border

;
;       Clear the tile map to spaces (tile 0), and show the title.
;
        ld      hl,TILEMAP                      ; Fill $B800-$BAFF with 0 :
        ld      de,TILEMAP+1                    ; the first byte is set, then LDIR
        ld      bc,32*24-1                      ; copies it along, one byte behind.
        ld      (hl),0
        ldir
        ld      hl,TitleText
        ld      de,TILEMAP+TITLEROW*32+7        ; (18 characters : centred)
        call    Print

;
;       The sound : the squares stopped, the sound on (no XOR). Then each channel of the
;       enhancement : its volume from its envelope ; the melody's and the bass's envelopes'
;       periods, which never change. (The drums' are set at each hit, as the hi-hat's and
;       the snare's differ.) Their noise periods stay 0 : squares.
;
        ld      a,REST
        out     (SQUARE1),a
        out     (SQUARE2),a
        out     (SQUARE3),a
        ld      a,$02                           ; $FB bit 1 : the sound on
        out     (SOUND),a

        ld      a,USE_ENVELOPE                  ; Each channel's volume : its envelope
        out     (DRUMS+VOLUME),a
        out     (BASS+VOLUME),a
        out     (MELODY+VOLUME),a
        ld      a,MELODYENV&$FF                 ; The melody's envelope : 0.5 seconds
        out     (MELODY+ENVLOW),a
        ld      a,MELODYENV>>8
        out     (MELODY+ENVHIGH),a
        ld      a,BASSENV&$FF                   ; The bass's : 1 second
        out     (BASS+ENVLOW),a
        ld      a,BASSENV>>8
        out     (BASS+ENVHIGH),a

;
;       The tune from the start, the first step and the first switch due.
;
        ld      hl,Tune
        ld      (TUNEPTR),hl
        ld      a,1                             ; A step at the first frame
        ld      (STEPTIMER),a
        ld      a,MODEFRAMES
        ld      (MODETIMER),a
        xor     a                               ; The standard sound first
        ld      (MODE),a
        call    ShowMode

        ld      a,$01                           ; $FC bit 0 : the prerender interrupt
        out     (IRQENABLE),a
        ei

; *******************************************************************************************
;
;       The main loop : once a frame, a step of the tune when it is due, and a switch
;       between the sounds when it is due.
;
; *******************************************************************************************

MainLoop:
        halt                                    ; Wait for the interrupt
        ld      hl,STEPTIMER                    ; A step due ?
        dec     (hl)
        call    z,PlayStep
        ld      hl,MODETIMER                    ; A switch due ?
        dec     (hl)
        call    z,SwitchMode
        jr      MainLoop

; *******************************************************************************************
;
;       Switch between the standard and the enhanced sound : bit 6 of the control register,
;       and the text that says which.
;
;       HL : MODETIMER.
;
; *******************************************************************************************

SwitchMode:
        ld      (hl),MODEFRAMES                 ; The next switch in 3 seconds
        ld      a,(MODE)                        ; The other sound
        xor     CTL_SOUND
        ld      (MODE),a
        out     (CONTROL),a                     ; (Only bit 6 : the rest stay off.)
        ; Falls through to ShowMode.

;
;       Show which sound is playing.
;
ShowMode:
        ld      hl,StandardText                 ; The standard sound ...
        ld      a,(MODE)
        or      a
        jr      z,ShowModeText
        ld      hl,EnhancedText                 ; ... or the enhanced
ShowModeText:
        ld      de,TILEMAP+MODEROW*32+9         ; (14 characters : centred)
        ; Falls through to Print.

; *******************************************************************************************
;
;       Print text to the tile map : each character is its tile + $20 (tiles $00-$3F are
;       the characters $20-$5F). The text ends with 0.
;
;       HL : the text.  DE : where in the tile map.
;
; *******************************************************************************************

Print:
        ld      a,(hl)                          ; The next character
        or      a                               ; 0 : the end
        ret     z
        sub     $20                             ; Its tile
        ld      (de),a
        inc     hl
        inc     de
        jr      Print

; *******************************************************************************************
;
;       A step of the tune : the melody, the bass and the drum (3 bytes ; tune.inc says
;       what they are). Every register is written whichever sound is on.
;
;       HL : STEPTIMER.
;
; *******************************************************************************************

PlayStep:
        ld      (hl),STEPFRAMES                 ; The next step in 8 frames
        ld      hl,(TUNEPTR)
;
;       The melody, on channel 3 : a new note starts its envelope again (heard only with
;       the enhanced sound).
;
        ld      a,(hl)
        inc     hl
        cp      HOLD                            ; Held : nothing to do
        jr      z,PlayBass
        out     (SQUARE3),a                     ; The note (or the rest)
        ld      a,DECAY                         ; The envelope from the top
        out     (MELODY+SHAPE),a
;
;       The bass, on channel 2 : the same.
;
PlayBass:
        ld      a,(hl)
        inc     hl
        cp      HOLD
        jr      z,PlayDrum
        out     (SQUARE2),a
        ld      a,DECAY
        out     (BASS+SHAPE),a
;
;       The drum, on channel 1 : noise, with its own envelope (silent with the standard
;       sound : its square is never played).
;
PlayDrum:
        ld      a,(hl)
        inc     hl
        or      a                               ; 0 : none
        jr      z,PlayNext
        cp      1                               ; 1 : the hi-hat
        jr      nz,PlaySnare
        ld      a,HATNOISE                      ; Fast noise ...
        out     (DRUMS+NOISE),a
        ld      a,HATENV&$FF                    ; ... short
        out     (DRUMS+ENVLOW),a
        ld      a,HATENV>>8
        out     (DRUMS+ENVHIGH),a
        jr      PlayHit
PlaySnare:                                      ; 2 : the snare
        ld      a,SNARENOISE                    ; Slower noise ...
        out     (DRUMS+NOISE),a
        ld      a,SNAREENV&$FF                  ; ... longer
        out     (DRUMS+ENVLOW),a
        ld      a,SNAREENV>>8
        out     (DRUMS+ENVHIGH),a
PlayHit:
        ld      a,DECAY                         ; The envelope from the top : the hit
        out     (DRUMS+SHAPE),a
;
;       On to the next step, back to the start at the end.
;
PlayNext:
        ld      de,TuneEnd                      ; At the end ?
        or      a                               ; (Carry clear, for SBC.)
        push    hl
        sbc     hl,de
        pop     hl
        jr      nz,PlaySave
        ld      hl,Tune                         ; Yes : from the start
PlaySave:
        ld      (TUNEPTR),hl
        ret

; *******************************************************************************************
;
;                                   The text
;
; *******************************************************************************************

TitleText:
        db      "PV-1000 SOUND DEMO",0
StandardText:
        db      "STANDARD SOUND",0
EnhancedText:
        db      "ENHANCED SOUND",0

; *******************************************************************************************
;
;                                   The tune
;
; *******************************************************************************************

#include "tune.inc"

; *******************************************************************************************
;
;                       The tile patterns (with the font), at $2000
;
; *******************************************************************************************

        org     $2000                           ; The patterns : pattern bank 1 ($FF bits 7-5)
#include "patterns.inc"
