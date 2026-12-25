# Casio PV-1000 : Technical Specification

This document puts the published information about the Casio PV-1000 in one place. The sources often disagree, so this document says which one it follows and why. Each conflict is listed in section 13. Line numbers, pixel positions and register bits follow the NESdev "Obscure" wiki, which was worked out by measuring real hardware (lidnariq, 2023–2024), unless a section says otherwise. Section 14 lists the sources.

Tags used:

- **[MAME]**: taken from the current MAME driver (`src/mame/casio/pv1000.cpp`), read only for facts.
- **[CSCP]**: from Takeda Toshiya's Common Source Code Project (ePV-1000).
- **[D]**: worked out here, not stated by any source.

---

## 1. Overview

| | |
| --- | --- |
| CPU | NEC µPD780C-1 (a Z80 clone) at 3.579545 MHz |
| RAM | 2 KB static RAM, shared by the CPU and the video chip |
| ROM | None inside the console. All code and graphics come from the cartridge. |
| Video and sound | NEC µPD65010G031, a custom gate array |
| Display | 28 × 24 tiles of 8 × 8 pixels shown (224 × 192), from a 32 × 24 map. 8 fixed colours (RGB, 1 bit each). No sprites and no scrolling. |
| Sound | 3 square-wave channels with a 6-bit period, a ring-modulation (XOR) mode and a mute. Mono output. |
| Input | Two joysticks, each with an 8-way stick, two fire buttons, Start and Select |
| Cartridge | Up to 32 KB at $0000–$7FFF. Released games are 8 KB or 16 KB. |
| Software | 13 commercial games (section 11), and some homebrew. Inufuto has released about 20 games since 2022. |

The machine is very simple. The CPU stops during most of every visible line so that the video chip can fetch tiles, and there are no sprites. Games draw moving objects by changing the tile map and by rewriting the 32 tiles held in RAM (tiles $E0–$FF).

---

## 2. Clocks

All timing comes from one 17.897727 MHz crystal (5 × the NTSC colour subcarrier). MAME uses 17,897,725 Hz.

| Clock | Derivation | Frequency |
| --- | --- | --- |
| Master | crystal | 17.897727 MHz |
| ASIC internal (fASIC) | crystal ÷ 2 | 8.948864 MHz (the "9MHz" input on ASIC pin 12) |
| Pixel clock | crystal ÷ 4 | 4.474432 MHz |
| Z80 | crystal ÷ 5 | 3.579545 MHz (MAME: `17897725/5`) |
| Sound base | crystal ÷ 1024 | 17,478 Hz [MAME: stream rate = clock ÷ 1024] |
| Line rate | pixel ÷ 288 | 15,536.5 Hz (64.37 µs) |
| Frame rate | line ÷ 262 | 59.30 Hz |

Derived values, all [D]:

- One Z80 T-state lasts 1.25 pixels, so a line is **230.4 T-states**. A frame is 75,456 pixels, which is **60,364.8 T-states**.
- A whole-number approximation: alternate lines of 230 and 231 T-states. Five lines are exactly 1152 T-states.

Some emulators use other figures: yughias uses 228 T-states per line and 59.92 Hz; CSCP uses 60 Hz. Those figures are approximations. They do not match the hardware.

---

## 3. CPU

- The Z80 is an NEC µPD780C-1. All of its instructions, including the undocumented ones, behave as on a Zilog Z80.
- **Interrupts**: only the maskable /INT is used, and it is level-triggered (section 7). All 13 commercial ROMs run `IM 1` (ED 56), so every interrupt goes to **$0038** [D, from a byte scan of the ROMs]. No ROM uses IM 0 or IM 2. NMI is not connected (nothing documents a source for it).
- **Reset**: PC = $0000. The cartridge starts at $0000. Every commercial ROM begins with `00 00 00 00` (four NOPs) [D, byte scan].
- **Wait states**: none. The only thing that slows the CPU is /BUSREQ from the video chip (section 6.4).
- /BUSREQ and /BUSACK are wired between the ASIC and the Z80 (ASIC pins 13 and 14). While the ASIC has the bus, it drives the address bus and /MREQ itself.

---

## 4. Memory map

| Address | Size | Contents |
| --- | --- | --- |
| $0000–$7FFF | 32 KB | Cartridge ROM. Read only. |
| $8000–$BFFF | 16 KB | The 2 KB RAM, mirrored 8 times. The copy at $B800–$BFFF is the one software uses. |
| $C000–$FFFF | 16 KB | Not connected (open bus) |

The usual layout of the RAM, with $FE = $B8:

| Address | Size | Use |
| --- | --- | --- |
| $B800–$BAFF | 768 | Tile map, 32 columns × 24 rows, one byte per cell |
| $BB00–$BBFF | 256 | Work RAM and stack. In practice, games also use the unused bytes elsewhere. |
| $BC00–$BFFF | 1 KB | Pattern RAM ("PCG"): tiles $E0–$FF, 32 bytes each |

Notes:

- MAME and CSCP map RAM only at $B800–$BFFF. Neither emulates the mirrors. The NESdev Emulation page lists the missing mirrors as an open inaccuracy, but no known game needs them.
- A cartridge smaller than 32 KB probably appears more than once in $0000–$7FFF, because the ROM chip ignores the higher address lines. This has not been checked on hardware. An emulator should mirror the ROM, or fill the rest with $FF as CSCP does. Pattern ROM fetches use the same addresses (section 6.3).
- The ASIC reads the tile map and patterns from the CPU address space, through the same bus. Pattern data can therefore come from cartridge ROM or from RAM.

---

## 5. I/O ports

The Z80 reaches the ASIC through I/O ports **$F8–$FF**. MAME decodes only A7–A0 (`global_mask(0xff)`). The NESdev wiki calls the ports "fully decoded", which means each of $F8–$FF is separate. Nothing in the sources shows whether A15–A8 matter. Ports $00–$F7 are not connected.

| Port | Write | Read |
| --- | --- | --- |
| $F8 | Square 1 period | $FF (undriven) |
| $F9 | Square 2 period | $FF |
| $FA | Square 3 period | $FF |
| $FB | Sound control | $FF |
| $FC | Interrupt enable | Interrupt status, and the player 2 inputs |
| $FD | Joystick matrix select (GPO), and acknowledge of the prerender IRQ | Joystick matrix read (GPI), and acknowledge of the matrix IRQ |
| $FE | Tile map and pattern RAM base | $FF |
| $FF | Display control | $FF |

Undriven reads return $FF because of the pull-up resistors next to the Z80 [MAME]. On real hardware, bit 7 of the two readable ports is always 1.

### 5.1 $F8, $F9, $FA: square period (write)

```
7 6 5 4 3 2 1 0
- - P P P P P P      P = period value, 0-63
```

- The divider counts **63 − P**. P = 63 is silent.
- The output changes level each time the divider runs out. The sound frequency is therefore

  **f = (crystal ÷ 1024) ÷ (2 × (63 − P)) = 8739 Hz ÷ (63 − P)**

  This gives 8739 Hz when P = 62, 138.7 Hz when P = 0, and nothing when P = 63.
- Writing P = 63 while a channel is playing changes the output level once, then stops it at that level. For example, writing 62 and then 63 changes the output immediately. [NESdev, MAME]
- All three channels are clocked by one shared prescaler, so their edges line up.
- Volumes are set by the mixing resistors. Square 3 ($FA) is loudest; taking it as 0 dB, square 2 ($F9) is −3 dB and square 1 ($F8) is −6 dB. MAME uses the weights $1000, $1800 and $2000.

### 5.2 $FB: sound control (write)

```
7 6 5 4 3 2 1 0
- - - - - - E M
```

| Bit | Name | Meaning |
| --- | --- | --- |
| 1 | E | 1 = sound on. 0 = all three outputs are held low (mute). The dividers keep running while muted. |
| 0 | M | 1 = XOR (ring modulation) mode, 0 = normal |

In XOR mode, square 3 still drives its own pin unchanged. The other two pins carry:

- pin for square 1 = square 1 XOR square 2
- pin for square 2 = square 2 XOR square 3

MAME applies the mute to squares 1 and 2 only, and leaves square 3 audible. The NESdev wiki says the mute applies to all three channels. MAME 0.254 added the mute and the XOR mode, so this difference may be an error in MAME.

Each output then passes through a first-order RC high-pass filter. These have little effect in normal mode but change the sound in XOR mode.

| Channel | R | C | Corner frequency |
| --- | --- | --- | --- |
| Square 1 | 68 kΩ | 47 nF | ≈ 50 Hz |
| Square 2 | 47 kΩ | 47 nF | ≈ 72 Hz |
| Square 3 | 33 kΩ | 47 nF | ≈ 103 Hz |
| Cartridge audio (pin B17) | 3.3 kΩ | 47 nF | ≈ 1026 Hz |

A 0.5 Vpp square wave on the cartridge audio pin is about as loud as square 3.

### 5.3 $FC: interrupt enable (write)

```
7 6 5 4 3 2 1 0
- - - - - - M P
```

| Bit | Meaning |
| --- | --- |
| 1 (M) | Enable the matrix-scan IRQ (16 per frame) |
| 0 (P) | Enable the prerender IRQ (1 per frame) |

- Clearing an enable bit also acknowledges that interrupt. MAME does `active &= enabled`, then releases /INT if nothing is active.
- Bits 4–2 (mask $1C) have no effect. Commercial games write 0, 1 or 3.

### 5.4 $FC: interrupt status (read)

```
7 6 5 4 3 2 1 0
1 0 0 0 J J M P
```

| Bit | Meaning |
| --- | --- |
| 7 | Always 1 |
| 6–4 | Always 0 |
| 3–2 | The player 2 matrix inputs, the same as bits 3–2 of $FD. Reading $FC does not acknowledge anything. |
| 1 (M) | A matrix-scan IRQ is pending |
| 0 (P) | A prerender IRQ is pending |

MAME returns `0x80 | (joystick & 0x0C) | (irq_active & 3)`.

### 5.5 $FD: joystick matrix select (write)

```
7 6 5 4 3 2 1 0
- x x x R R R R      R = row select (GPO 3-0), x = internal only
```

- Bits 3–0 drive the four row lines of both controller ports. A 1 selects a row. Software writes one bit at a time ($01, $02, $04 or $08), or $00.
- **Any write to $FD acknowledges the prerender IRQ.**

### 5.6 $FD: joystick matrix read (read)

```
7 6 5 4 3 2 1 0
1 0 0 0 C C C C      C = column inputs (GPI 3-0); 1 = pressed
```

- The read returns the buttons in the selected rows, ORed together. The button table is in section 8.
- **Reading $FD acknowledges the matrix-scan IRQ.**

### 5.7 $FE: tile map and pattern RAM base (write)

```
7 6 5 4 3 2 1 0
H H H H L L - -
```

- Tile map base = `(value & $FC) << 8`. Bits 7–2 become A15–A10.
- Pattern RAM base = `((value & $F0) << 8) | $0C00`. Bits 7–4 become A15–A12, and A11–A10 are forced to 1.
- Every game writes **$B8**, which puts the tile map at $B800 and the pattern RAM at $BC00.
- MAME ignores this register and fixes both at $B8xx. CSCP takes the tile map from `value << 8` and the pattern RAM from 1 KB above that. Both give the same result for $B8.

### 5.8 $FF: display control (write)

```
7 6 5 4 3 2 1 0
A A A F D B G R
```

| Bits | Name | Meaning |
| --- | --- | --- |
| 7–5 | AAA | Pattern ROM base, A15–A13. Base = AAA × $2000, so 0 means $0000 and 1 means $2000. |
| 4 | F | 1 = take all 256 tiles from pattern ROM, including $E0–$FF. 0 = tiles $E0–$FF come from pattern RAM. MAME's comment on this bit reads "Dig Dug relies on this". |
| 3 | D | 1 = display off. The whole picture is the border colour, no tiles are fetched, and /BUSREQ is not asserted, so the CPU runs at full speed. |
| 2–0 | BGR | Border colour, using the palette in section 6.5 |

- Turning the display back on part-way through a line gives 8–16 pixels of garbage. MAME handles this by asserting /BUSREQ straight away if the beam is inside the fetch window.
- In MAME, Dig Dug (16 KB) uses AAA = 1, so its patterns are at $2000. CSCP only supports AAA = 0 or 1 (bit 5).

---

## 6. Video

### 6.1 Frame structure

There are 262 lines per frame and 288 pixel clocks per line. The pixel aspect ratio is 48:35, so pixels are a little wider than tall. Line 0 is the first active line. MAME's line number = (line + 26) mod 262.

| Lines | Count | Content |
| --- | --- | --- |
| 0–191 | 192 | Active: tiles inside a border-coloured frame |
| 192–217 | 26 | Bottom border |
| 218–220 | 3 | Blanking |
| 221–223 | 3 | Vertical sync |
| 224–235 | 12 | Blanking |
| 236–261 | 26 | Top border |

Each displayed line (pixel 0 is the start of hsync):

| Pixels | Count | Segment |
| --- | --- | --- |
| 0–21 | 22 | Horizontal sync |
| 22–35 | 14 | Colour burst |
| 36–51 | 16 | Back porch |
| 52–275 | 224 | Active: 28 tile columns |
| 276–287 | 12 | Front porch |

The visible picture is about 224 × 244: 192 tile lines plus 26 border lines above and below. Nothing in the sources shows a border colour to the left or right of the 224 active pixels. MAME's visible window is 224 × 244, and it crops further to 206 × 212 by default.

### 6.2 Tile map

- 32 × 24 bytes at the tile map base: `cell = base + row × 32 + column`.
- **Columns 2–29 are shown.** Columns 0, 1, 30 and 31 are never displayed (MAME draws `x = 2..29`, and so does CSCP). The bytes actually read run from base+$002 to base+$2FD.
- Each byte is a tile number from 0 to 255.

### 6.3 Patterns

Each tile takes 32 bytes and has three bit planes:

| Offset | Content |
| --- | --- |
| +0 to +7 | Not used. The ASIC never fetches these bytes. |
| +8 to +15 | Red plane, rows 0–7 |
| +16 to +23 | Green plane, rows 0–7 |
| +24 to +31 | Blue plane, rows 0–7 |

- Bit 7 of each byte is the leftmost pixel.
- The colour of a pixel is `R | G<<1 | B<<2`, which is a palette index.

Where tile *n* is fetched from:

```
if (n < $E0 || F)   address = AAA*$2000 + n*32           ; pattern ROM (cartridge)
else                address = PCGbase + (n & $1F)*32     ; pattern RAM, $BC00 normally
```

- A pattern ROM page is 8 KB (256 × 32 bytes), with useful data at +$0008 to +$1FFF.
- With F = 0, tiles $E0–$FF of the ROM page are never read. Code can be stored there, at $1C00–$1FFF of the page.
- The pattern RAM is 1 KB: 32 tiles. Games make their moving objects by drawing into these tiles.

### 6.4 Fetch timing and /BUSREQ

- On each of the 192 active lines, when the display is on, the ASIC asserts **/BUSREQ from pixel 20 to pixel 267** (248 pixels), then releases it for 40 pixels.
- That leaves the CPU about **32 T-states per active line** [D: 40 × 0.8]. During vblank and the border lines the CPU runs freely, so it gets about 74% of the frame's T-states [D].
- With /BUSACK held, the ASIC repeats an 8-pixel group of 4 fetches, 2 pixels each: tile map byte, then the red, green and blue planes (the plane order is believed, not confirmed).
- The first tile map fetch is at pixel 28. The tile for column 2 is fetched at pixels 44–51 and drawn at 52–59.
- After /BUSREQ is released, the last 8 pixels are drawn from the final fetch.
- Changes to RAM therefore show at the next fetch, and mid-frame "raster" effects are possible. Neither MAME nor CSCP emulates them.
- The ASIC fetches each tile row again on every scanline. It has no line buffer [D, from the fetch pattern].

Accurate emulation needs /BUSREQ (MAME has it since 0.269). Without it, the CPU runs about 3.8 times faster during active lines, so game speed and timing loops are wrong. CSCP approximates it with 800 lost T-states on each of 51 of its 67 "lines" [CSCP].

### 6.5 Palette

The palette is fixed. Each channel is either fully on or fully off.

| Index | Colour | RGB |
| --- | --- | --- |
| 0 | Black | 000000 |
| 1 | Red | FF0000 |
| 2 | Green | 00FF00 |
| 3 | Yellow | FFFF00 |
| 4 | Blue | 0000FF |
| 5 | Magenta | FF00FF |
| 6 | Cyan | 00FFFF |
| 7 | White | FFFFFF |

The ASIC has separate R, G and B output pins (3–5), plus /CSync (pin 6) and /Colorburst (pin 7). These go to the RF encoder.

---

## 7. Interrupts

Two interrupt sources share the Z80's /INT line. /INT is held active while any enabled source is pending.

| Source | Enable / status bit | When | Acknowledged by |
| --- | --- | --- | --- |
| Matrix scan | bit 1 | 16 times a frame: lines 195, 199, 203 … 255 (every 4 lines), at pixel 276 | Reading $FD, or clearing the enable bit |
| Prerender | bit 0 | Once a frame: line 255, at pixel 276. This is the same moment as the last matrix IRQ. | Writing $FD, or clearing the enable bit |

- Both interrupts fire whether or not the display is on.
- MAME schedules them at its lines 222, 226 … 258, 0 … 20 at its hpos 256. Converted, that is NESdev lines 196 to 256, one line later than the wiki, at the same pixel 276. Some sources call this "the end of lines 195–255" and others "the start of lines 196–256". Either is fine for emulation.
- All 16 interrupts fall in the 70 lines when tiles are not being fetched. This is the part of the frame where games do their work.
- The usual game loop: at each matrix IRQ, write a row to $FD and read it back (scanning 4 rows over 4 IRQs), and update sound. At the prerender IRQ, update the tile map and the pattern RAM.

---

## 8. Controllers

### 8.1 Matrix

The joystick matrix has 4 rows and 4 columns. Writing to $FD selects the rows, and reading $FD returns the columns. 1 means selected or pressed. This document follows MAME, which matches CSCP and the NESdev wiki.

| Row written to $FD | Bit 0 | Bit 1 | Bit 2 | Bit 3 |
| --- | --- | --- | --- | --- |
| $01 | P1 Select | P1 Start | P2 Select | P2 Start |
| $02 | P1 Down | P1 Right | P2 Down | P2 Right |
| $04 | P1 Left | P1 Up | P2 Left | P2 Up |
| $08 | P1 Button 1 | P1 Button 2 | P2 Button 1 | P2 Button 2 |

- Each player has a switch on the controller that swaps the two fire buttons.
- If several rows are selected, the result is the OR of those rows.

### 8.2 Electrical timing

- Each row line drives the buttons through a 10 kΩ resistor and a diode, into a 330 pF capacitor. A 56 kΩ resistor drains it.
- A press therefore shows up 0–41 T-states after its row is selected. A release takes 126–147 T-states to show.
- Games wait between selecting a row and reading it. Emulators usually make the response instant: MAME and CSCP both do, which the NESdev wiki lists as an inaccuracy. Instant response works for the commercial games.

### 8.3 Controller connector

The connector is an 8-pin mini-DIN, with the same wiring on both ports.

| Pin | Signal | Wire colour |
| --- | --- | --- |
| 1 | not connected | |
| 2 | GPI1 (input) | white |
| 3 | GPO53 (row output) | black |
| 4 | GPO54 (row output) | grey |
| 5 | GPO55 (row output) | blue |
| 6 | GPO52 (row output) | brown |
| 7 | GPI2 (input) | green |
| 8 | GND | |

Each port has two input lines, which is why P1 uses read bits 1–0 and P2 uses bits 3–2. Each pin is named after the ASIC pin it connects to (section 10).

---

## 9. Cartridge

### 9.1 Connector

The connector has 2 × 18 contacts on a 0.1 in (2.54 mm) pitch. The cartridge board is 1.6 mm thick. There is a key slot between positions 10 and 11.

| B side | Pin | A side |
| --- | --- | --- |
| +5V | 1 | GND |
| /INT (to the Z80) | 2 | Chassis GND |
| A14 | 3 | A15 |
| A12 | 4 | A13 |
| A10 | 5 | A11 |
| A8 | 6 | A9 |
| A6 | 7 | A7 |
| A4 | 8 | A5 |
| A2 | 9 | A3 |
| A0 | 10 | A1 |
| D6 | 11 | D7 |
| D4 | 12 | D5 |
| D2 | 13 | D3 |
| D0 | 14 | D1 |
| /M07 (ROM select, $0000–$7FFF) | 15 | /MREQ |
| /WR | 16 | /RD |
| Audio in | 17 | /IORQ |
| +5V | 18 | GND |

Other sources name B15 and A15 "~CS1" and "~CS2". /WR, /IORQ and /INT are on the connector, so a cartridge could add RAM or I/O, but no released cartridge does.

### 9.2 ROM images

- Each image is a plain ROM dump of 8 KB, 16 KB or 32 KB, loaded at $0000. MAME rejects any other size.
- No header, mapper or bank switching exists. Code and pattern data share the ROM.
- Images are usually named `.bin`. Inufuto's games use `.rom`.

---

## 10. The µPD65010G031 ASIC

The ASIC is a 3 µm CMOS gate array (NEC's order 31) in a 64-pin QFP with a 1 mm pitch, 20 × 14 mm. It contains all of the console's logic: the video, sound, interrupts, I/O decoding and RAM chip select.

| Pin | Signal | Pin | Signal |
| --- | --- | --- | --- |
| 1 | VCC | 33–45 | A12 … A0 |
| 3, 4, 5 | Red, Green, Blue out | 46 | /RESET in |
| 6 | /CSync | 48 | /RAMCE (selects the 2 KB SRAM) |
| 7 | /Colorburst | 52–55 | GPO, written via $FD bits 3–0 (pin 55 is bit 0) |
| 8, 9, 10 | Square $FA, $F9, $F8 out | 58 | VCC |
| 12 | 9 MHz clock in | 60–63 | GPI, read via $FD bits 3–0 (pin 63 is bit 0) |
| 13 | /BUSRQ out | 26 | VCC |
| 14 | /BUSACK in | 27 | GND |
| 15–18 | /WR, /RD, /IORQ, /MREQ | 2, 47, 49, 50, 51, 56, 57, 64 | Unknown. Pins 50, 51, 56 and 57 may be the extra $FD bits 4 and 5. |
| 19 | /INT out | | |
| 20–25, 28–29 | D7 … D0 | | |
| 30–32 | A15, A14, A13 | | |

---

## 11. Software

### 11.1 Commercial games (Casio, 1983–84)

| No. | Title | Size | CRC32 | MAME status |
| --- | --- | --- | --- | --- |
| GPA-101 | Pooyan | 8 KB | bd6edc48 | working |
| GPA-102 | Super Cobra | 8 KB | cdffc2cd | working |
| GPA-103 | Tutankham | 8 KB | a0b606d8 | working |
| GPA-104 | Amidar | 8 KB | c82628cc | working |
| GPA-105 | Dig Dug | 16 KB | a94f02fa | not supported |
| GPA-106 | Warp & Warp | 8 KB | 2a0d4ad9 | working |
| GPA-107 | Turpin | 8 KB | a3aef98d | working |
| GPA-109 | Pachinko UFO | 16 KB | 9ee981ab | not supported |
| GPA-110 | Fighting Bug | 8 KB | 84986255 | not supported |
| GPA-111 | Space Panic | 8 KB | 23547111 | not supported |
| GPA-112 | Naughty Boy | 8 KB | 43a13e99 | not supported |
| GPA-114 | Dirty Chameleon | 8 KB | 8e7fb358 | not supported |
| GPA-115 | Excite Mahjong | 16 KB | 0d2f829c | working |

- GPA-108 and GPA-113 were never released. They are thought to be Galaga and Front Line, which came out for the PV-2000.
- All 13 images in `disks/` (not committed) match these CRCs.
- "Not supported" in MAME's software list usually means a fault in the emulation, not in the dump. The games that write to $FC, $FE and $FF and use XOR sound are the ones most affected.

### 11.2 Port usage in the commercial ROMs [D, byte scan for `OUT (n),A` and `IN A,(n)`]

- Every game uses `IM 1`. Every game reads $FC and reads and writes $FD.
- Seven games write $FC and/or $FF with `OUT (n),A`: Dig Dug, Dirty Chameleon, Excite Mahjong, Fighting Bug, Naughty Boy, Pachinko UFO and Space Panic.
- The other six (Pooyan, Super Cobra, Tutankham, Amidar, Warp & Warp and Turpin) never do. All of them, and most of the rest, load `LD C,$F8` and write ports with `OUT (C),r`, stepping C through the registers. Most likely they set up all eight ASIC registers that way at start-up. The emulator's port log confirms it: every game writes $FB, $FC, $FE and $FF at start-up (`development/changes.md`, phase 10).

### 11.3 Reset state (not fully documented)

MAME resets with every register at 0: $FD = 0, no IRQ pending, $FC enables = 0, and $FF = 0 (patterns at $0000, tiles $E0–$FF from RAM, display on, black border). It treats $FE as $B8. With both enables clear no interrupt fires, so every game must enable interrupts itself, which fits the `OUT (C)` loops in 11.2. The real power-on values of the registers are not documented. An emulator should reset them to 0, except $FE, which it should set to $B8. The port log shows that every commercial game writes $FE = $B8 and sets the other registers itself, so for these games the reset values make no difference.

---

## 12. Emulation checklist

1. Z80 at crystal ÷ 5, with IM 1 interrupts on a level-triggered /INT.
2. Memory: ROM at $0000–$7FFF (mirrored if smaller), 2 KB RAM at $B800–$BFFF (optionally mirrored across $8000–$BFFF), $FF everywhere else.
3. 262 lines × 230.4 T-states. On lines 0–191, when the display is on, the CPU is stopped for 198.4 T-states (pixels 20–267) of every line.
4. The two interrupt sources with their enable, status and acknowledge rules (sections 5.3–5.6 and 7).
5. The renderer: 28 × 24 tiles, ROM or RAM patterns, the border colour, and the display-off bit.
6. Sound: three dividers at crystal ÷ 1024, the 63 − P reload, P = 63 stopping the channel, the −6, −3 and 0 dB mix, XOR mode, mute, and optionally the high-pass filters.
7. Joystick matrix via $FD, active high.

---

## 13. Conflicts between sources

| Topic | Followed here | Other claims |
| --- | --- | --- |
| Frame rate | 59.30 Hz, 262 × 288 px (NESdev, MAME `set_raw`) | 59.92 Hz with 228 T-states per line (yughias); 60 Hz (CSCP) |
| Sound formula | 8739 Hz ÷ (63 − P) | "17.9 MHz ÷ 1024 ÷ (63 − P)" (yughias) is the half-period, not the frequency; world3 bases it on 3.579 MHz |
| Visible width | 224 px, columns 2–29 (NESdev, MAME, CSCP draw loop) | 240 px, 30 columns (world3, Wikipedia infobox); 256 px (old MAME and CSCP buffers) |
| $FF bits 4 and 3 | Bit 4 = all tiles from ROM, bit 3 = display off (MAME code) | One reading of the NESdev text swaps them; world3 has bits 3–0 as the border colour |
| $FF pattern base | Bits 7–5 = A15–A13 (NESdev, MAME) | Only bit 5, $0000 or $2000 (CSCP, world3) |
| $FE | Moves the tile map and pattern RAM (NESdev) | Fixed at $B800 (MAME, yughias); world3 claims any value other than $B8 blanks the screen |
| $FC read | Bit 7 = 1, IRQ cause bits, P2 inputs (NESdev, MAME) | Bit 7 = 0 (yughias); "data ready" flags (world3, CSCP) |
| Joystick reading | Software scans the matrix through $FD (NESdev, MAME, CSCP) | Automatic shift-register reading (world3) |
| Mute ($FB bit 1) | All three channels (NESdev) | Squares 1 and 2 only (MAME) |
| IRQ lines | 195 … 255 (NESdev) | 196 … 256 (MAME, after converting its line numbers) |
| RAM size | 2 KB (NESdev, Wikipedia, MAME) | 3 KB / "2 KB + 1 KB" (world3, z88dk), "4 KB" (1000BiT, confused with the PV-2000) |
| Release | October 1983 | "1993" (a typo on world3) |
| Cart pins B15/A15 | /M07 and /MREQ (NESdev) | ~CS1 and ~CS2 (world3) |

---

## 14. Sources

- NESdev Obscure wiki:
  - [Casio PV-1000](https://obscure.nesdev.org/wiki/Casio_PV-1000)
  - [ASIC registers](https://obscure.nesdev.org/wiki/Casio_PV-1000/ASIC_registers)
  - [Video](https://obscure.nesdev.org/wiki/Casio_PV-1000/Video)
  - [Rendering](https://obscure.nesdev.org/wiki/Casio_PV-1000/Rendering)
  - [Controller](https://obscure.nesdev.org/wiki/Casio_PV-1000/Controller)
  - [Controller port pinout](https://obscure.nesdev.org/wiki/Casio_PV-1000/Controller_port_pinout)
  - [Cartridge connector](https://obscure.nesdev.org/wiki/Casio_PV-1000/Cartridge_connector)
  - [ASIC pinout](https://obscure.nesdev.org/wiki/Casio_PV-1000/ASIC_pinout)
  - [Emulation](https://obscure.nesdev.org/wiki/Casio_PV-1000/Emulation)
- MAME: [`src/mame/casio/pv1000.cpp`](https://github.com/mamedev/mame/blob/master/src/mame/casio/pv1000.cpp) and [`hash/pv1000.xml`](https://github.com/mamedev/mame/blob/master/hash/pv1000.xml). Used for facts only.
- Takeda Toshiya, [Common Source Code Project](https://takeda-toshiya.my.coocan.jp/common/index.html), `src/vm/pv1000/` (ePV-1000, GPL v2 or later). Used for facts only.
- yughias, [CASIO PV-1000 Documentation](https://yughias.github.io/pages/pv-1000/documentation/docs.html)
- [notes.world3.net: Casio PV-1000](https://notes.world3.net/retro_computing/casio_pv-1000.html)
- [Wikipedia: PV-1000](https://en.wikipedia.org/wiki/PV-1000)
- [z88dk wiki: Platform Casio PV1000](https://github.com/z88dk/z88dk/wiki/Platform---Casio-PV1000)
- [AtariAge forum: Casio PV-1000](https://forums.atariage.com/topic/272501-casio-pv-1000/)
