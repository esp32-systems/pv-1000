# Changes

Newest first.

## 26th December 2026 : since version 1.0

- **The board's green LED flashes while something loads.**
- **The menu doesn't flash** as the selection moves : only the rows that changed are drawn.
- **In a list of files, a letter goes to the first name that starts with it**, and again to the next.

## 25th December 2026 : version 1.0

- **Version 1.0 is released.**

## 25th December 2026 : the reference design

It now follows `common/reference.md`. No game's picture or sound changed (`../validation.md`).

- **Layout** : `source/pv1000` is the application, `source/components` the library, and `disks/` has cartridges. The cartridges that aren't free to publish are no longer committed.
- **The shared parts** (common, display, USB, HID, keyboard, sound, storage, ROMs, network, the build and the runtime) are the X16's.
- **The Z80** and its debugger are the Aquarius+'s, which reads its code through pointers.
- **Keys** : Print Screen is the menu (F12 still is too), and Scroll Lock the debugger, which was F10. Ctrl-F12 is turbo, and Ctrl-Escape resets.
- **The menu** is the same as the other systems', and the speed is kept in `pv1000.cfg`.
- **Speed** : 1 to 16 times. A frame that is late is run but not drawn.
- **Options** : `-load`, `-dump` and `-wav` (in the help now). `-screenshot` is a PPM file, not a BMP, and `-control` can have a port.
- **`control.py`** : `key` and `menu` are new, and `shot` saves a PNG.

# The record, as it was made

## 20th December 2026

### Done

- **`documents/technical.md`**: a full technical specification, built from these sources:
  - the NESdev Obscure wiki (nine pages, measured from real hardware)
  - MAME's current driver and software list (read for facts, no code taken)
  - Takeda's ePV-1000 (read for facts, no code taken)
  - yughias's documentation, world3, Wikipedia and z88dk

  Where the sources disagree, the specification says which source it follows; the conflicts are listed in its section 13.
- **`documents/plan.md`**: the plan for the emulator. It runs on SDL3 on the PC and on the ESP32-P4-PC board, built on the enterprise-plus framework and Z80 (`/aux/claude/old/enterprise-plus`).
- **ROMs**: all 13 images in `roms/` match the CRC32s in MAME's software list. Three are 16 KB (Dig Dug, Pachinko UFO, Excite Mahjong); the rest are 8 KB.

### Findings

- Every commercial game uses `IM 1`, so all interrupts go to $0038.
- Six early games (Pooyan, Super Cobra, Tutankham, Amidar, Warp & Warp and Turpin) never write $FC or $FF with `OUT (n),A`. They set up the ASIC with `LD C,$F8 … OUT (C),r` loops.
- **Sound frequency**: the sources only appear to disagree. The real frequency is 8739 Hz ÷ (63 − P). yughias's formula gives the half-period, and world3 uses the wrong clock.
- **$FF register**: bit 4 = all tiles from ROM, bit 3 = display off. One reading of the NESdev text has these two bits the other way round; this follows MAME's code.
- **Open questions**:
  - the power-on values of the ASIC registers
  - whether the mute covers 2 or 3 channels
  - whether 8 KB cartridges are mirrored
  - an off-by-one between MAME and NESdev in the IRQ line numbers (195 or 196)

### Next

- Phase 1 of `plan.md`: bring the enterprise-plus framework across and get an empty machine building on both the PC and the board.
- The reference video of all the games (supplied): https://www.youtube.com/watch?v=jKfXYZzy3ac

## 20th December 2026 (later)

### Phases completed

Phases 2 (Z80 and memory), 3 (the frame loop) and 4 (video) are done and checked. Their bodies in `plan.md` are now in italics.

Checking: all 13 games show their title screens correctly. Pooyan, Super Cobra, Warp & Warp and Naughty Boy also play, with Start pressed by the `-start` test option.

### Built differently from the plan

- Both the PC and the board are paced by the clock, not by SDL's audio.
- 24 of the 26 border lines above the picture are shown, and 24 of the 26 below.
- The speeds are 1×, 2×, 4×, 8× or flat out.

### Findings

- **Start-up values**: every game sets $FB, $FC, $FE and $FF itself with `OUT (C)` loops. Resetting them all to 0, with $FE at $B8, is safe.
- **Mute**: Super Cobra, Warp & Warp and Naughty Boy write $FB=$00 at start-up and $FB=$02 when play begins. That fits a mute that silences all three channels.

### Phases 1 and 6 completed

- **Phase 1 (framework)**: the PC version builds with no warnings. The board version builds too (616 KB, 14.7% of flash). It has not been run on a board.
- **Phase 6 (sound)**: a test harness measured the output. All frequencies are within 0.1% of 8739 Hz ÷ (63 − P), apart from P = 0 at 0.8%. Square 1 is −6 dB and square 2 is −3 dB against square 3. XOR mode and the mute behave as specified. The sound has not yet been listened to.

### Phase 7 completed

Phase 7 (menu, debugger, command line) was checked by sending keys to the emulator under a virtual X display. Its body is now in italics in `plan.md`.

The user moved the cartridge soak test out of phase 7. The plan's phases are now: 8 control.py (next), 9 the cartridge test, 10 testing, 11 documents.

- **Menu**: opening the menu, choosing a cartridge from `roms/`, "no cartridge" (now a black screen, with the Z80 stopped), Reset, and all the speeds work.
- **Debugger**: F10 opens it, with the machine lines (`FC03 FEB8 FF04` / `LN000 FD01 IRQ0`). F5 resumes.
- **Command line**: `-cart`, `-speed`, `-frames`, `-screenshot`, `-portlog` and `-start` all work.

Two bugs were found and fixed:

- **Return reached the game.** Choosing a menu item with Return also pressed the game's Start. The menu reported itself closed while Return was still held, so a frame ran and the joystick read latched it. Now the menu stays "open" until its keys are released, and the joysticks are read at the start of each frame. enterprise-plus's menu has the same fault.
- **Flat-out screenshots were blank.** A `-frames`/`-screenshot` run at `-speed max` could capture a frame that hadn't been drawn. The last frame is now always drawn.

### Phase 8 completed

Phase 8 (control.py) was tested against the PC runtime (`-control`, TCP port 6565). Every command worked:

- `ls`, `put` (several files at once), `rm`
- `cart`, `cart ?`, `pause`, `run`, `status`
- `ports`, `joy`: holding Start started Pooyan
- `regs`, `peek`, `poke`, `shot`, `resume`

The board was flashed with the new firmware (623,696 bytes, verified). control.py lists its SD card over the USB-C port. The runtime's `-control` option, which enterprise-plus had dropped, is back.

### The board's SD card

The 13 PV-1000 ROMs were uploaded to the root of the board's SD card with control.py. At the user's request, everything else on the card was deleted: the CreatiVision folder and files, and the Intellivision files.

### First run on the board

Pooyan was loaded on the board through control.py, and a held Start began a game. The screenshot taken over the link shows the play field correctly, and the ASIC registers read back as expected ($FB=02, $FC=03, $FE=B8). The user reports that the board seems to be working properly.

### Phase 5 completed

Phase 5 (interrupts and joysticks) is done:

- The two interrupts and the $FC/$FD acknowledge rules work in every game.
- The keyboard joystick (arrow keys, Return for Start) was checked under a virtual X display.
- The user confirmed that the gamepad works on the board.

### Inufuto's homebrew ROMs

The 22 PV-1000 ROMs from Inufuto's site (http://inufuto.web.fc2.com/8bit/) were downloaded to `roms/inufoto`. All 23 of the site's games except Impetus have a PV-1000 version. The files are 10–16 KB, not power-of-two sizes. Every one reaches its title screen in the emulator.

### Board speed (free running)

`control.py bench` runs the board flat out and measures it. It uses the new `STATS` and `SPEED` control commands, and FreeRTOS run-time statistics, which are now turned on in sdkconfig.defaults. Results over 10 seconds:

| | Pooyan | Dig Dug |
|---|---|---|
| Chip clock | 360 MHz | 360 MHz |
| Frames a second | 285.4 (4.81× real) | 283.8 (4.79× real) |
| Z80 T-states run a second | 6.36 MHz (1.32 MHz at real speed) | 6.32 MHz |
| Z80 clock equivalent | 17.2 MHz (4.81 × 3.58 MHz) | 17.1 MHz |
| Core 0 (main loop) | 100% (99.6% of it in the emulation) | 100% |
| Core 1 (sound and USB tasks) | 1.5% | 1.5% |

At real speed the Z80 runs only 1.32 million T-states a second, not 3.58 million, because the video's /BUSREQ takes most of every active line. The board can run about 4.8 times faster than a real PV-1000, so the emulation uses about 21% of core 0 at real speed. Core 1 is almost idle.

### How core 0 is divided

`control.py cores [seconds] [speed]` reports how the cores' time is divided:
- FreeRTOS's tasks, through the new `TASKS` command.
- The main loop's parts, timed with the CPU's cycle counter, through `PROFILE`.

The main task never yields, so FreeRTOS does not count its time. Its share is core 0's time less the other core-0 tasks. Measured with Pooyan:

| Core 0 (all of it the main task) | Free running (4.63×) | Real speed |
|---|---|---|
| Z80 | 40.7% | 8.5% |
| Drawing the lines | 38.9% | 24.0% |
| Sound and interrupts | 13.1% | 2.9% |
| Joysticks, frame work | 0.1% | 0.0% |
| control.py, menu, COMUpdate, rest of loop | 0.4% | 62.8% (spinning, waiting for the next frame) |
| Not accounted for | 6.8% | 1.8% |

- **Real speed:** the emulation takes about 35% of core 0. Drawing costs the most, because every frame is drawn; flat out draws only one frame every 20 ms. The earlier estimate of 21% was wrong because it left this out.
- **Not accounted for:** most likely interrupt handlers, which the cycle counter does not appear to see.
- **Core 1:** 98.3% idle. The sound task takes 1.4% and the USB task 0.3%. Core 0's other tasks (IDLE0, ipc0) get no time.
- **Cost of the timing:** about 4%. Free running fell from 4.81× to 4.63× real speed.

### Phase 9 completed

Phase 9, the cartridge test, was run on all 35 cartridges: the 13 commercial games and the 22 Inufuto ROMs.
- **The tools:** `make accesstest` builds `build/pv1000test`, which notes every access. `source/scripts/cartridge_test.py` runs the test and writes `documents/mirror.md`.
- **The run:** each cartridge ran flat out for 5 minutes of real time with random presses on both joysticks. That came to about 3 to 4.4 million frames each.
- **(i) Ports:** all 35 use only $F8–$FF.
- **(ii) ROM:** all pass except Dirty Chameleon. A stray pointer at $0E89 read all over memory under the random input.
- **(iii) RAM:** the rule was changed at the user's request from $8800–$8FFF to $B800–$BFFF, where every cartridge keeps its RAM. All pass except Amidar and Dirty Chameleon. Amidar reads and writes the tile map row above $B800, at $B7E9–$B7F2, which is the mirror at $BFE9–$BFF2.

### Line drawing moved to core 1 (done, 20th December 2026)

**The request:** move the line drawing to core 1, optimising it if necessary. No mid-line effects: a line is rendered from memory as it is when it is drawn.

**How it works now (`library/asic/src/asic_video.c`):**
- **Board, core 0:** `ASICVideoLine(n)` only puts a request (line, $FE, $FF) into a single-producer, single-consumer ring of 256 entries.
- **Board, core 1:** a FreeRTOS task, `render` (priority 4, below USB 5 and sound 10), calls `_Render()` for each request. It sleeps on `ulTaskNotifyTake` when the ring is empty. Core 0 wakes it with `xTaskNotifyGive` only if it is asleep.
- **PC runtime:** `_Render()` is called directly.
- **Waiting for core 1:**
  - `ASICVideoWait()` spins until the ring is empty. `PVRunFrame()` calls it at the end of every frame, which shows in the profile as `drawwait`.
  - The display has a new hook, `DSPSetBeforeDraw()`, which `DSPGetFrameBuffer()` calls first. The video code registers `ASICVideoWait` with it, so the menu, the debugger (even when stopped mid-frame) and `SHOT` never draw while core 1 has lines outstanding.
- **Optimisations:**
  - The "unchanged line" hash covers the 84 pattern bytes (or the border colour), so an unchanged line is skipped before any pixel work.
  - Pixels are expanded through tables: `spread[256]` gives a nibble per pixel, and `colourWords[8][3]` holds 4 pixels as three 32-bit words.
- **Verified:**
  - On the PC, all 22 Inufuto title screens are byte-for-byte the same as before.
  - The board's screenshot (Pooyan) is correct.

**Results on the board with Pooyan, before and after:**

| | Before | After |
|---|---|---|
| Free running (`bench`) | 4.63–4.81× real speed | **7.85×** (465 frames a second, a 28 MHz Z80 equivalent) |
| Real speed: core 0 in the emulation | ≈35% (drawing 24%) | **≈13.6%** (Z80 8.7, queueing 0.7, sound 2.8, waiting at frame end 1.4) |
| Real speed: core 1 | 1.7% | 14.4% (render 12.8%) |

The drawing costs about half what it did, 12.8% of core 1 against 24% of core 0, because of the hash and the tables.

### Sound moved to core 1; no end-of-frame wait (done, 20th December 2026)

**Sound (`library/asic/src/asic_sound.c`):**
- **The machine's side (core 0):** `ASICSoundWrite()` and `ASICSoundReset()` only note an event (time in pixel clocks, port, data) in a single-producer, single-consumer ring of 1024 entries. `ASICSoundRun()` only adds to `machineTime`.
- **The output's side:** `ASICSoundRender()` makes the waveform when the output asks for samples. On the board that is the sound task, core 1; in the runtime, SDL's audio thread. It runs the channels a tick at a time, doing each event when its time comes, and keeps 1.5 frames (`LAG`) behind the machine. If the machine is more than 6 frames ahead (`TOO_FAR`, as when free running), the sound skips on. If the machine stops (paused, the menu), the sound holds its level, and the DC filter takes that to silence.
- **Other changes:**
  - The 64-bit sums and division are gone: the sum always fits in 32 bits.
  - Fixed a DC filter bug that was there before: `>> 10` rounded negative numbers down, so a small negative value (-113 in the test) never decayed. It is now `/ 1024`.
- **Tests (scratchpad harness, alternating 300 lines of machine with the samples they make):**
  - Frequencies are within 0.2% of 8739/(63−P) for P = 0 to 62, and mute is silent.
  - XOR mode and the −6/−3 dB levels are right.
  - **Test design:** a test that runs many frames before asking for samples gets skipped sound. This is by design.

**No end-of-frame wait:** `PVRunFrame()` no longer calls `ASICVideoWait()`. Core 1 draws lines in order, so the next frame can start while it finishes the last. The `DSPSetBeforeDraw` hook still makes the menu, the debugger and `SHOT` wait. The `drawwait` profile entry is gone.

**Results on the board with Pooyan:**

| | Before (drawing on core 1 only) | Now |
|---|---|---|
| `bench` free running | 7.85× | **9.94×** (590 frames a second, a 35.6 MHz Z80 equivalent) |
| Core 0 at real speed | Z80 8.7%, queueing lines 0.7%, sound 2.8%, wait 1.4% | Z80 8.7%, queueing lines 0.4%, sound and interrupts 0.2%: **9.3% in all** |
| Core 1 at real speed | render 12.8%, sound 1.4% | render 12.2%, sound 2.6% |
| Core 0 free running | Z80 59% | Z80 81% |

- **Not accounted for:** about 14% of core 0 when free running (6.8% before). Most likely interrupt handlers; not checked.
- **Still to check:** that the board's sound sounds right by ear.

### Phase 12 completed: the reference video

The reference video (supplied as a file in `/aux/claude`) was compared with emulator screenshots taken during play of all 13 games.
- **Colours and layout:** all 13 match. This includes Dig Dug's striped earth layers, Tutankham's walls, Turpin's red and white double lines, and the frames of Pachinko UFO and Warp & Warp.
- **Stripes:** the video's television blurs the fine stripes into solid colours. Here they stay sharp.
- **Not checked:** the border. The video crops every game to its picture.

### Phase 10 completed (apart from play by ear)

- **Z80:** ZEXDOC and ZEXALL were run on this build's Z80 core, with a small CP/M harness in the scratchpad. All 67 tests of each pass. The core is enterprise-plus's apart from the debugger's screen.
- **Every game:** screenshots of all 13 during play (`-start 120`, frames 300 and 1500) are correct.
- **Port log** (each game for 3,600 frames, with Start pressed):
  - Every game writes $FE = $B8, and nothing else, so the open question in technical.md 11.3 is settled for these games.
  - Every game sets $FB, $FC and $FF itself at start-up.
  - Five games turn the display off ($FF bit 3) while they start up: Dirty Chameleon, Excite Mahjong, Fighting Bug, Pachinko UFO and Space Panic.
  - Space Panic is the only game that uses XOR mode ($FB = $03).
- **Dig Dug:**
  - It uses pattern bank 1 ($FF = $26) throughout.
  - For frames 18–130 it sets $FF bit 4 (all tiles from ROM) to show the CASIO / NAMCO logo screen, which is drawn correctly.
  - It never turns the display off.
- **Homebrew:** all 22 Inufuto games were run for 1,800 frames with random presses (`pv1000test -random`). They need the trigger (button 1), not Start. All 22 reach play and draw correctly.
- **Speed:** at real speed, 593 frames took 9.99 seconds (59.37 frames a second, against 59.30). On the PC, flat out runs about 11,500 frames a second.
- **Not done:** playing each game by hand and listening to the sound. That needs a person.

### Phase 11 completed: the documents

- `README.md` was rewritten: it was still enterprise-plus's.
- New documents:
  - `documents/gettingstarted.md`
  - `documents/limits.md`
  - `documents/sources.md`
  - `documents/library/z80.md`, `asic.md`, `pv1000.md` and `control.md`
- `controls.md` now says the joysticks are read as the frame starts, as the code does.

### Phase 9 run again

At the user's request, the cartridge test was run again on all 35 cartridges, 5 minutes each, with `build/pv1000test` rebuilt from the current source. `documents/mirror.md` was rewritten from the new run.
- **The same results:** all 35 use only ports $F8–$FF. All pass the ROM rule except Dirty Chameleon, and the RAM rule except Amidar and Dirty Chameleon, as before. Each ROM's highest address used is the same as before, apart from Super Cobra ($1F22, against $1F25).
- **The details differ, as random input would make them:** the reads above $C000 and the writes to ROM are at fewer addresses. svellas.rom made no writes to its ROM this time.
- **Frames:** 2.1 to 3.2 million a cartridge, against 2.9 to 4.4 million before. Why it ran slower was not checked; it does not change the results.

### Board speed, measured again

Measured with `control.py bench 10` (flat out) and `cores 10 1` (real speed), on the firmware already on the board. It was not reflashed.

| | Pooyan | Dig Dug |
|---|---|---|
| Flat out | 590.0 frames a second, **9.95×** real speed (a 35.6 MHz Z80 equivalent) | 506.9 frames a second, **8.55×** (30.6 MHz) |
| Core 1, flat out | 10.9% | 44.7% |

- **Pooyan at real speed:** 59.3 frames a second.
  - Core 0: the emulation takes 8.8% (Z80 8.2%, passing lines on 0.4%, sound and interrupts 0.2%). The rest of core 0 is the main loop waiting for the next frame.
  - Core 1: 13.0% (render 10.1%, sound 2.6%, USB 0.3%); 87% idle.
- **Dig Dug** is slower flat out, and core 1 is four times as busy drawing it. Why was not looked into: most likely more of its lines change, so fewer are skipped.
