# Sources

The emulator was written from the documents and information below. No code was copied from another emulator. MAME and Takeda Toshiya's ePV-1000 were used only as sources of facts: port bits, timing, and the joystick matrix. `hardware.md` gathers what was found, says which source each fact comes from, and lists where the sources disagree (its section 13).

## The PV-1000

| Source | Used for |
| --- | --- |
| NESdev Obscure wiki : https://obscure.nesdev.org/wiki/Casio_PV-1000 and its pages on the ASIC registers, video, rendering, the controller and its pinout, the cartridge connector, the ASIC pinout and emulation | The main source, measured from real hardware : the clocks, the frame and line timing, /BUSREQ, the ports, the interrupts, the tiles and patterns, the sound and the joystick matrix |
| MAME : `src/mame/casio/pv1000.cpp` and `hash/pv1000.xml` | Information only. Which way round $FF's bits 3 and 4 are, the reset state, and the games' names, sizes and CRC32s |
| Takeda Toshiya's Common Source Code Project, `src/vm/pv1000/` (ePV-1000) | Information only. Checking the joystick matrix and the visible width |
| yughias's CASIO PV-1000 documentation : https://yughias.github.io/pages/pv-1000/documentation/docs.html | The sound's divider (whose formula gives the half period) |
| notes.world3.net, Wikipedia, the z88dk wiki and the AtariAge forum | The machine's history, and the claims that `hardware.md` section 13 sets aside |
| The reference video, "Casio PV-1000 (1983) Library : Trying all 13 Games" : https://www.youtube.com/watch?v=jKfXYZzy3ac | Checking every game's colours and layout against a real console |

## The framework

| Source | Used for |
| --- | --- |
| commander-x16, `2750120` (the owner's) | common, display, usb, hid, keyboard, sound, storage, roms, network, the build and the runtime. **One addition** : `DSPRowOutputSpans()`, in `display` and the runtime's `render.c`, which was here before. It copies only the changed parts of a line, by the CPU |
| aquarius-plus, `9bd64d0` (the owner's) | The Z80, its debugger and `z80gen.py` ; the menu, settings and much of `control` and `control.py` |
| enterprise-plus, c65-emulator (the owner's) | What this was first made from |
| "Decoding Z80 Opcodes", by Cristian Dinu : http://www.z80.info/decoding.htm | The x/y/z/p/q opcode structure that `source/scripts/z80gen.py` uses to generate the Z80 |
| "The Undocumented Z80 Documented", by Sean Young | The undocumented instructions and flags (bits 3 and 5, MEMPTR, block instructions) |
| ZEXDOC and ZEXALL, by Frank Cringle (the Z80 instruction exercisers) | Testing the Z80 : every ZEXDOC and ZEXALL test passes |

## Software used for testing

| Software | |
| --- | --- |
| The 13 commercial games (Casio, 1983–84), kept in `disks/`, not committed | All match the CRC32s in MAME's software list (`hardware.md` section 11.1) |
| Inufuto's 22 PV-1000 games : http://inufuto.web.fc2.com/8bit/ , kept in `disks/inufoto`, not committed | Homebrew, 10–16K each |

## The licence, and what may be published

- **MIT** (`LICENSE`), with the parts by others in `NOTICE`. Nothing here is from xemu, or any other emulator.
- **The commercial games, and Inufuto's, were committed until 25th December 2026** (in `roms/`), and are still in older commits. The commercial ones are copyright, and no licence was found for Inufuto's. This repository must not be pushed anywhere until they are out of its history.
