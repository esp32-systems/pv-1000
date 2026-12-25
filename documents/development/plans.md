# Plan : PV-1000 emulator, SDL3 and ESP32-P4-PC

An emulator of the Casio PV-1000, built from one set of library code that runs in two places, as enterprise-plus does:

- **On the PC**: in an SDL3 window, with a command line, a menu and a debugger.
- **On the board**: on the Olimex ESP32-P4-PC, with HDMI output, a USB keyboard, USB gamepads and an SD card.

The hardware is described in `documents/hardware.md`. Progress is recorded in `documents/aistatus.md`.

## Ground rules

- **No code is copied from MAME or from Takeda's Common Source Code Project (ePV-1000).** Both are used only as sources of facts: port bits, timing, and the joystick matrix. Every fact used is listed in `documents/sources.md`.
- Code may be reused from projects under `/aux/claude`:
  - `old/enterprise-plus` provides the Z80, its debugger, the build system, the SDL3 runtime, and the board's display, USB, HID, sound and storage libraries.
  - `c65-emulator` is the project enterprise-plus was built from, and can be used in the same way.
- The aim is a basic emulation that runs all 13 commercial games and the Inufuto homebrew, not cycle accuracy. Timing is per scanline, with the /BUSREQ stall counted per line. That is enough for game speed to be right.
- Files follow the enterprise-plus style: the same header block, `@brief` comments, and one module per chip.

## Layout

The layout is enterprise-plus with the machine-specific parts replaced:

```
Makefile                      top level : build, clean, emulators (from enterprise-plus)
source/environment/           build system for the board (ESP-IDF) and the PC (SDL3), reused
source/runtime/               SDL3 runtime : window, sound, files, command line, reused
source/components/
    common display usb hid keyboard sound storage   reused unchanged (keyboard only for the menu and debugger)
    z80/                      reused : the Z80 core, z80gen.py output, the debugger
    asic/                     NEW : the uPD65010 : video, sound, interrupts, I/O ports
    pv1000/                   NEW : machine, memory, cartridges, joysticks, menu, frame loop
    include/pv1000.h          single include, as enterprise.h
source/pv1000/           main.c, help.txt, Makefile, CMakeLists.txt
source/scripts/               bin2c.py and z80gen.py, reused
roms/                         the 13 cartridge images (not built in)
documents/                    hardware.md, plan.md, aistatus.md, gettingstarted.md, limits.md, sources.md, library/*.md
```

The Enterprise-only modules are not brought across: Nick, Dave, the disk, tape and .com loaders, and EXOS.

## Phases

When a phase is finished, its body is put in *italics* straight away. The heading stays as it is.

### 1. Framework

- *Copy the enterprise-plus framework into `/aux/claude/pv-1000` and rename it.*
- *Remove the Enterprise machine and the ROMs.*
- *Check that an empty machine builds and opens a window on the PC, and builds for the board.*

### 2. Z80 and memory

- *Reuse `library/z80` as it is. It passes ZEXDOC and ZEXALL. Its `IM 0/1 → $0038` behaviour is right for this machine.*
- *Memory:*
  - *Cartridge ROM at $0000–$7FFF, mirrored if the image is 8 KB or 16 KB.*
  - *2 KB RAM at $B800–$BFFF, also mirrored across $8000–$BFFF.*
  - *$FF everywhere else.*
- *`Z80_IN` and `Z80_OUT` decode ports $F8–$FF to the ASIC and return $FF for all other ports.*
- *Cartridge loading takes `.bin` and `.rom` files of 8 KB, 16 KB or 32 KB.*

### 3. The frame loop

- *Each frame is 262 lines of 230 or 231 T-states, alternating, which averages 230.4 T-states.*
- *On lines 0–191, when the display is on, the CPU only gets 32 T-states. The other 198 are taken by /BUSREQ.*
- *The IRQ is raised at the end of lines 195, 199 … 255.*
- *The frame runs at 59.30 Hz. The PC paces itself on SDL's audio. The board paces on its timer, as enterprise-plus does.*
- *A speed setting gives 1×, 2×, 4× or flat out.*

### 4. Video

- *The renderer draws each active line at the end of that line, using the current registers, so changes made mid-frame show up as they would on real hardware.*
- *Each line is 28 tiles (columns 2–29). For each tile, the code works out whether the pattern comes from ROM or RAM, decodes the three planes, and looks up the 8-colour palette.*
- *26 lines of border are drawn above the picture and 26 below. The display-off bit is honoured.*
- *On the board, the 224 × 240 picture (two border lines cropped at the top and two at the bottom) is scaled 4× across and 3× down, to 896 × 720 on the 1280 × 720 HDMI display. That is close to the 48:35 pixel aspect ratio. The PC window uses the same scaling.*

### 5. Interrupts and joysticks

- *$FC and $FD implement the enable, status and acknowledge rules in hardware.md sections 5.3–5.6.*
- *The 4 × 4 matrix is active high.*
- *Joystick 1 is mapped to the arrow keys plus Z and X for the two buttons, Enter for Start and Space for Select. Gamepads 1 and 2 are mapped to joysticks 1 and 2.*

### 6. Sound

- *Three dividers run at crystal ÷ 1024 (17,478 Hz). Each reloads from 63 − P.*
- *P = 63 stops the channel; changing P to 63 while the channel is playing changes its level once.*
- *The mix gives square 1 −6 dB, square 2 −3 dB and square 3 0 dB, with the XOR mode and the mute.*
- *First-order high-pass filters remove the DC offset.*
- *The output is resampled to 48 kHz, using the sound library from enterprise-plus.*

### 7. Menu, debugger, command line

- ***F12** opens the menu: choose a cartridge (from `roms/` on the PC, or the SD card on the board), reset, and the speed.*

- ***F10** opens the debugger, which is the Z80 debugger already in enterprise-plus. Its two machine lines show the ASIC registers, the line number and the IRQ state.*

- *Command-line options: `-cart`, `-speed`, `-screenshot`, `-frames`. The last two are for testing (next phase).*

### 8. control.py

- *control.py, as in the C65 emulator (`/aux/claude/c65-emulator`: `source/scripts/control.py`, `source/components/control`, `documents/scripts/control.md`), adapted to the PV-1000.*
- *It talks over the serial link: on the board, the USB-C port the log uses; on the PC, TCP port 6565, opened with `-control`.*
- *Commands are text lines, and every reply starts with OK or ERR.*
- *It keeps the C65's file commands for the SD card: `ls`, `get`, `put`, `rm`, `mv`, `mkdir`.*
- *New PV-1000 commands:*
  - *`cart <file>`: put a cartridge in, then reset*
  - *`reset`, `pause`, `resume`*
  - *`regs` (and setting them), `peek`, `poke`*
  - *`ports`: the ASIC registers, the IRQ state and the line*
  - *`joy <buttons> [frames]`: hold joystick 1 or 2 buttons*
  - *`run <frames>`*
  - *`shot [local]`: the display, as a 1280 × 720 PPM file*
- *Drop the C65's disk and typing commands.*

### 9. Cartridge test

- *for all the cartridges, run them headless, random controller presses, for 5 minutes real time each, checking that (i) they only access ports $F8-$FF (ii) they do not use mirroring ROM, so if it is 8k, only 0000-1FFF and 16k 0000-7FFF and (iii) check they do not use mirroring RAM, all RAM reads/writes are to B800-BFFF. (iv) they do not access memory outside the unmirrored ROM or RAM. Record results at mirror.md* 

### 10. Testing

- ***Z80**: it already passes ZEXALL, so rerun it once in the new build.*
- ***Every game**: run each of the 13 for N frames with `-frames N -screenshot`, and check the screenshots.*
- ***Port log**: a debug option logs every OUT to $F8–$FF. This answers the open questions in hardware.md sections 11.2 and 11.3: what games write at start-up, and whether $FE is always $B8.*
- **Play**: play each game, checking speed, sound pitch and input.
- ***Dig Dug**: check that $FF bit 4, pattern bank 1 and display-off work (MAME lists Dig Dug as not supported).*
- ***Homebrew**: Inufuto's games, if the user supplies the ROMs.*

### 11. Documents

*Written as the work goes, in the enterprise-plus style:*

- *`README.md`*
- *`documents/gettingstarted.md`*
- *`documents/limits.md`*
- *`documents/sources.md`*
- *`documents/components/{z80,asic,pv1000,control}.md`*

### 12. Reference video

- *Compare each game against the reference video of all the games (https://www.youtube.com/watch?v=jKfXYZzy3ac) for its colours, layout and border.*

## Risks and open questions

- **The reset values of $FC, $FE and $FF** are not known. Start with 0 for each register and $B8 for $FE, then confirm with the port log.
- **Mute**: the sources disagree on whether it covers all three channels (NESdev) or only the first two (MAME). Follow NESdev, and listen to Dig Dug and Pachinko UFO.
- **ROM mirroring of 8 KB cartridges** is not documented. Mirror the ROM, which does no harm if a game never reads those addresses.
- **Raster effects within a single line** are not supported, because the renderer works a line at a time. None are known in the commercial games.
- **Board performance**: a 3.58 MHz Z80 with a tile renderer is light work for the ESP32-P4. The 896 × 720 scaling should use the display library's existing fast paths.

## Following the reference design (25th December 2026)

The owner asked for each system to be brought up to `common/reference.md`.

- [x] The layout, the build, and the shared parts
- [x] The Z80 compared with the other systems' : the Aquarius+'s is used
- [x] Print Screen, Scroll Lock, Ctrl-F12 and Ctrl-Escape
- [x] The menu, settings and options
- [x] `control.py`
- [x] The documents, `NOTICE`, and GitHub's build
- [x] Every cartridge compared, before and after, on the PC
- [x] Built for the board
- [ ] Tried on the board, and its speed compared

### Put off till later

- **How should the cartridges come out of the history ?** Nothing has been rewritten. A new repository, starting from this commit, would be the simplest. Meanwhile it has no remote, and mustn't be pushed.
- **Should `DSPRowOutputSpans()` go in the C128's `display` ?** It is only here for now.
