# ASIC

`source/components/asic`

The NEC µPD65010G031, the PV-1000's one custom chip: the video, the sound, the two interrupts, and the joystick ports. Its hardware is described in `../development/hardware.md` sections 5 to 8.

## Usage

```c
ASICInitialise(bus,joystick,sampleRate);    // bus : reads memory as the chip sees it ; joystick : rows -> columns
ASICReset();
uint8_t d = ASICRead(port);                 // $F8-$FF (reading $FD acknowledges)
uint8_t d = ASICPeek(port);                 // The same, with no side effects (the debugger)
ASICWrite(port,data);                       // $F8-$FF
bool on = ASICIRQ();                        // The Z80's INT line

int pixels = ASICCPUPixels(line);           // Pixel clocks the Z80 gets in this line
ASICVideoLine(line);                        // Draw the line
ASICEndLine(line);                          // Its sound, and its interrupts
```

The machine (`pv1000.md`) runs each of the 262 lines like this: the Z80 runs for `ASICCPUPixels()`, then `ASICVideoLine()` and `ASICEndLine()`. A line is 288 pixel clocks; line 0 is the first line of tiles.

## Ports

| Port | Write | Read |
| --- | --- | --- |
| $F8–$FA | The square waves' periods (P, bits 0–5) | $FF |
| $FB | Sound: bit 1 on, bit 0 XOR mode | $FF |
| $FC | Interrupt enables: bit 1 matrix, bit 0 prerender | Bit 7 set, player 2's inputs, the two interrupt causes |
| $FD | The joystick rows (bits 0–3); acknowledges the prerender interrupt | The columns of the rows chosen; acknowledges the matrix interrupt |
| $FE | Where the tile map is (bits 7–2) and the pattern RAM is (bits 7–4) | $FF |
| $FF | Bits 7–5 the pattern ROM, bit 4 all tiles from ROM, bit 3 display off, bits 2–0 the border colour | $FF |

## Interrupts

Two interrupts share INT. The matrix interrupt comes at the end of lines 195, 199 … 255. The prerender interrupt comes at the end of line 255. Each holds INT until it is acknowledged, or until its enable bit is cleared.

## Video (`asic_video.c`)

- The picture is 28 tile columns (2–29) of a 32 × 24 tile map, 224 × 192 pixels. Each tile is 32 bytes: 8 unused, then 8 each of red, green and blue, one byte a row.
- Tiles $E0–$FF come from the pattern RAM, the others from the cartridge's pattern ROM. If $FF bit 4 is set, all of them come from ROM.
- Above and below the tiles is the border colour. 24 of the 26 border lines above and 24 of the 26 below are shown.
- On the 1280 × 720 display, each pixel is 4 across and 3 down: 896 × 720, in the middle.
- A line is drawn when it ends, from memory as it is then. A line that hasn't changed (by a hash of the pattern bytes it uses, or its border colour) is not drawn again. Each pixel is expanded through tables.
- **On the board**, `ASICVideoLine()` puts the line and the registers $FE and $FF in a ring of 256 requests, and a task on core 1 draws them. The PV-1000 runs on without waiting, into the next frame if need be. `ASICVideoWait()` waits until core 1 has caught up. The display library calls it before anything else draws (the menu, the debugger, a screenshot).
- **On the PC**, the line is drawn straight away.
- `ASICSkipDrawing()` stops drawing (flat out, only one frame in 20 ms is drawn). `ASICRedrawAll()` draws every line again.

## Sound (`asic_sound.c`)

```c
ASICSoundWrite(port,data);                  // $F8-$FB
ASICSoundRun(pixels);                       // Time passes
ASICSoundRender(stereo,frames);             // The sound output's source
ASICSoundClear();                           // Drop what is waiting
```

- The three channels count ticks of the crystal ÷ 1024 (17,478 Hz). Each counts to 63 − P, then changes its output, so it plays 8739 Hz ÷ (63 − P). P = 63 stops a channel.
- In XOR mode the first two outputs are 1 XOR 2 and 2 XOR 3. The mute ($FB bit 1 clear) silences all three.
- The mix is square 1 at −6 dB, square 2 at −3 dB, square 3 at 0 dB. Each sample is the average of the ticks it covers, and the DC is taken out.
- **Two sides**: the machine only notes each write, with its time, in a ring of 1024. The waveform is made when the output asks for samples: on core 1 on the board, in SDL's audio thread on the PC. That keeps 1.5 frames behind the machine. If the machine gets more than 6 frames ahead (flat out), the sound skips on. If it stops (paused, the menu), the sound holds its level, and the DC filter takes it to silence.

## Files

| File | |
| --- | --- |
| `include/asic_module.h` | The interface |
| `include/asic_local.h` | Shared between the files |
| `src/asic.c` | The ports, the interrupts and the time the Z80 gets |
| `src/asic_video.c` | The tiles and the border, and the drawing task on core 1 |
| `src/asic_sound.c` | The three square waves, XOR mode and the mute |
