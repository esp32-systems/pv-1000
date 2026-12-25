# Limits of the emulation

The aim is a basic emulation that runs the PV-1000's games, not cycle accuracy. All 13 commercial games and Inufuto's 22 homebrew games run, but software that depends on exact timing may not behave as on the real machine.

## The machine

- **Cartridges**: up to 32K, at $0000–$7FFF. A smaller ROM is padded to 8K, 16K or 32K with $FF, and repeated through the 32K. The real console's ROM mirroring is not documented. No game reads past its own ROM, apart from Dirty Chameleon under random input (`mirror.md`).
- **RAM**: 2K, repeated 8 times through $8000–$BFFF. Every game keeps its RAM at $B800–$BFFF. $C000–$FFFF reads $FF.
- **I/O**: ports $F8–$FF are the µPD65010, decoded on the low 8 bits of the address. The other ports read $FF and ignore writes.
- **Reset**: the µPD65010's registers are reset to 0, and $FE to $B8. The real power-on values are not known, but every game sets the registers itself (`development/changes.md`).
- **NTSC only**: 262 lines, 59.30 frames a second, as on the Japanese console.

## The Z80

- Every instruction, including the undocumented ones, and the undocumented flags. It passes ZEXDOC and ZEXALL.
- It runs a scanline's worth of cycles, then the µPD65010 catches up. An interrupt is seen at the end of the line it happens in.
- **The bus**: on the 192 lines of tiles, the µPD65010 takes the bus with /BUSREQ, and the Z80 only gets 32 of the line's 230 T-states. This is counted per line, not per cycle. A line is alternately 230 and 231 T-states, 230.4 on average.
- Interrupt modes 0 and 1 both go to $0038. Every game uses IM 1.

## The video

- **A scanline at a time**: each line is drawn when it ends, from memory and registers as they are then. A change in the middle of a line shows from the next one. No game is known to change things mid-line.
- **The picture**: 28 of the 32 tile columns (224 pixels) and the 192 lines of tiles. 24 of the 26 lines of border above the picture are shown, and 24 of the 26 below, so 240 lines in all.
- **On the display**: each pixel is 4 across and 3 down, 896 × 720 in the middle of the 1280 × 720 screen. That is close to the real pixels' shape (48:35).
- **Colours**: the 8 colours are pure RGB (each of red, green and blue on or off). A real television blurs the console's fine stripes, for example Dig Dug's earth, into solid colours. Here the stripes stay sharp.
- **The border colour** could not be checked against the reference video, because the video cuts it off. The picture's colours and layouts match the video in all 13 games.

## Sound

- Three square waves, counted at the crystal ÷ 1024 (17,478 Hz). The output is 8739 Hz ÷ (63 − P). The mix is square 1 at −6 dB, square 2 at −3 dB and square 3 at 0 dB, with XOR mode and the mute.
- **The mute** silences all three channels, as NESdev says (MAME silences only two). The way the games use it fits this.
- **Averaged**: each output sample is the average of the 17,478 Hz ticks it covers, then the DC is taken out, as the real output's capacitors do. There are no other filters.
- **A frame and a half behind**: the sound is worked out about 1.5 frames (25 ms) after the machine has run, on core 1 on the board and in SDL's audio thread on the PC.
- **Flat out**: running faster than real speed, the sound skips on to keep up, so it is broken up.
- The pitch and levels have been measured with a test harness. Nobody has yet listened to the board's sound to check it.

## Joysticks

- The keyboard and gamepads are read once a frame, as the frame starts. A game that scans the joysticks several times in a frame sees the same buttons each time.
- A button registers as soon as its row is selected. On a real console it takes a few microseconds.
- Two opposite directions can be pressed at once from the keyboard, which a real joystick can't do.
- There is no setting to swap button 1 and button 2, which a real controller has a switch for.

## Not emulated

- Anything plugged into the cartridge port other than a ROM cartridge.
- The real timing within a line: when the Z80's memory accesses happen, and the exact cycle the interrupt line goes up.
