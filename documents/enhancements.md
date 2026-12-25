# Enhancements

Extras that the real PV-1000 doesn't have, switched on by software through a control register. All of them are off after a reset, so every existing game runs as it does now.

## 1. Loading a cartridge

The ROM's addresses are not masked. When a cartridge is loaded, it is copied into the 32K ROM space ($0000–$7FFF) once, twice or 4 times, and that space is write-protected. This happens whether or not the enhancements are used. While the ROM is read-only it works the same as masking the address lines.

## 2. Control register (port $00)

Port $00 is the control register. It is $00 after a reset. Unused bits are zero. This port is write only.

| Bit | Does |
| :-: | --- |
| 0 | 32K of RAM at $8000–$FFFF (2.1) |
| 1 | $0000–$7FFF can be written (2.2) |
| 2 | The CPU runs faster (2.3) |
| 3 | All 32 tile columns are shown (2.4) |
| 4 | Sprites (section 4) |
| 5 | Tile Mask Enabled (section 3) |
| 6 | Sound (section 5) |
| 7 | Unused (0) |

### 2.1 32K of RAM

Turns off the address masking in $8000–$FFFF, so the machine has 32K of RAM there. When on, all RAM writes from 8000-BFFF are mapped to $B800-$BFFF, those above $C000 are ignored.

### 2.2 Writable ROM space

Makes $0000–$7FFF read/write. The whole machine is then RAM, and any tiles in ROM can be written as well.

Reset must put the cartridge back to its default state.

### 2.3 A faster CPU

Runs the CPU flat out: about 30 MHz, but an effective 10 MHz, because the CPU stops while the video is drawn. For the PC port, this is capped at 30Mhz. It is also not stalled when the video is being generated.

### 2.4 All 32 tile columns

Shows all 32 tiles across, instead of columns 2–29.

## 3. Tile Mask

Port $01. Write only. It is $00 after a reset.

The value written is XXXXXX00: the address (value × 256) of a 768 byte table which masks the colours read on the screen tiles. The table has the same layout as the tile map: one byte for each tile on the screen. 

When a bit is clear, the rendering of that colour for the corresponding tile on the screen is disabled.

It only has an effect if the Tile Mask bit (bit 5 of the control register) is set.

| Bit | Colour |
| :-: | --- |
| 0 | Not used |
| 1 | Red |
| 2 | Green |
| 3 | Blue |
| 4–7 | Ignored |

So suppose you have a white font, and you put a tile at (3,2). If the value in the Tile Mask table is %00001100, it will display in cyan, because the red data is ANDed out.

## 4. Sprites

Port $02. Write only. It is $00 after a reset. It has no effect unless sprites are turned on (bit 4 of the control register).

The value written is XXXXXX00, as in section 3: the address (value × 256) of the sprite table.

There are 32 sprites, 4 bytes each:

| Byte | |
| :-: | --- |
| 0 | X position (0–255) |
| 1 | Y position (0–255) |
| 2 | Tile number, as on the display |
| 3 | Control |

- **X:** the centre of the sprite, measured from the left side of column 0. Its left side is at X − 4 × size, so a 1× sprite aligned with the left side of column 0 has X = 4. This is the same whether or not all 32 columns are shown (2.4). The sprite is clipped only to the 32 tile columns (0–31).
- **Y:** the same, from the top of the display: the centre of the sprite, its top at Y − 4 × size. The sprite is clipped at the bottom of the display.

| Control bits | |
| :-: | --- |
| 0–1 | Size, magnified: 1×, 2×, 4×, 8× |
| 2 | Vertical flip |
| 3 | Horizontal flip |
| 4–7 | Unused, zero |

Sprites are drawn using the 8 unused bytes in the tile's pattern, which are a mask for the sprite. A pixel of the sprite is displayed where its mask bit is 1.

Sprites are drawn in front of the tiles. Where sprites overlap, the lower-numbered sprite is on top.

A sprite's pattern follows the same rules as the tiles': tiles $E0–$FF come from the pattern RAM, unless $FF bit 4 says all come from the pattern ROM (if not write enabled)

## 5. Sound

A volume, a noise period and an envelope for each of the three channels, in the style of the AY-3-8910. It has no effect unless bit 6 of the control register is set; with it clear, the sound is the PV-1000's own. The default values return the sound to a square wave. 

Each channel has a block of ports: $10 for channel 1, $20 for channel 2, $30 for channel 3. Write only. All are $00 after a reset.

| Port | Bits | |
| :-: | :-: | --- |
| Base + 0 | 0–4 | The volume |
| Base + 1 | 0–5 | The noise's period, P |
| Base + 2 | 0–7 | The envelope's period, low byte |
| Base + 3 | 0–7 | The envelope's period, high byte |
| Base + 4 | 0–3 | The envelope's shape. Writing it starts the envelope again |

If a channel's noise period is 0 (the default), the channel is its square wave, as normal. If it is not 0, the channel plays noise instead.

### 5.1 Volume

Bits 0–3 are the volume, from 0 (silent) to 15 (full), in steps of about 3 dB, as on the AY. Full volume is each channel's normal level (−6 dB, −3 dB and 0 dB). If bit 4 is set, the channel's envelope gives its volume instead.

The squares' periods, XOR mode and the mute ($FB) work as before. XOR mode is applied before the volume, and the mute silences the noise as well.

### 5.2 Noise

Each channel has its own 17-bit shift register, as on the AY (the new bit is bit 0 XOR bit 3). With P from 1 to 62, it is shifted at 8739 Hz ÷ (63 − P), the rate at which the squares change level, and its output is bit 0. P = 63 stops it.

### 5.3 Envelope

Each channel has its own envelope. It steps through 16 levels (15 down to 0, or 0 up to 15), one step every period + 1 ticks of 17,478 Hz (the squares' tick). Period 0 is the fastest: a step a tick, 16 steps in about 0.9 ms. Period $FFFF is the slowest: about 60 seconds for the 16 steps.

The shape's bits are the AY's:

| Bit | | |
| :-: | --- | --- |
| 3 | Continue | 0: after the first cycle, the level drops to 0 and stays there |
| 2 | Attack | 1: the first cycle goes up (0 to 15); 0: down (15 to 0) |
| 1 | Alternate | 1: each cycle goes the other way from the last |
| 0 | Hold | 1: after the first cycle, the level stays where it ended (with Alternate, where the next cycle would have started) |

## 6. The keyboard

Todo

## 7. Files

Todo

8. ## Scrolling

   Todo
