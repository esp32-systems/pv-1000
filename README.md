# pv-1000

### Casio PV-1000 emulation on the ESP32-P4-PC board

This is an emulator for the Casio PV-1000, Casio's 1983 games console: its Z80, and the NEC µPD65010 chip that does its video, sound, interrupts and joysticks. It runs on the Olimex ESP32-P4-PC (HDMI, USB keyboard, USB gamepads, SD card) and, with the same code, on a PC. All 13 commercial games and Inufuto's 22 homebrew games run. `documents/limits.md` says how close it is to the real machine.

It is a basic emulation of the hardware, not cycle-exact: the Z80 runs a scanline's worth of cycles, then the µPD65010 draws the line, makes its sound and raises its interrupts. The time the video chip takes from the Z80 is counted on every line, so games run at the right speed. The Z80 passes the ZEXDOC and ZEXALL instruction exercisers.

| | |
| :-: | --- |
| **Cartridges** | 8K, 16K and 32K ROMs (`.bin`, `.rom`), and the odd-sized homebrew ones. None are built in: they are loaded from the SD card, or from the PC. |
| **The menu (Print Screen)** | Choose a cartridge, reset, and the speed (1×, 2×, 4×, 8× or as fast as it will go). The game stops while the menu is open. |
| **The debugger (Scroll Lock)** | The Z80's registers, its code disassembled, memory, and the µPD65010's registers, line and interrupt. Step, step over, run to a breakpoint, reset. |
| **Joysticks** | Joystick 1 is the arrow keys, Z and X (the buttons), Return (Start) and Space (Select), or USB gamepad 1. Joystick 2 is gamepad 2. |
| **control.py** | Controls the emulator from the PC, on the board over its USB-C port or on the PC over TCP: copy files to the SD card, change the cartridge, hold buttons, read the registers and memory, take screenshots, measure the speed. |
| **The command line** | On the PC, the cartridge, the speed, and options for testing: run a number of frames, take a screenshot, press Start, log the chip's ports. |

### Two cores on the board

On the board the Z80 and the machine run on core 0, and the drawing and the sound are worked out on core 1. A real-speed game uses about 9% of core 0 and 15% of core 1. Flat out, the board runs about 10 times faster than a real PV-1000.

### PC based emulator

The emulator is one set of library code. On a PC it runs in an SDL3 window, with the same menu and debugger. The SD card is a directory: the current directory, or `-storage <dir>` (`make run` uses `disks/`). `build/pv1000 --help` lists the options.

## Documents

| In `documents/` | |
| --- | --- |
| `install.md` | Putting a ready made version on the board, or on Windows |
| `usage.md` | How to build it and use it, the options, the joysticks, and `control.py` |
| `roms.md` | It needs none. About cartridges |
| `limits.md` | What isn't emulated, or isn't exactly |
| `enhancements.md` | What it has that a real one doesn't |
| `validation.md` | Programs that were tried |
| `mirror.md` | Which ports and memory every game uses |
| `todo.md` | What is left to do |
| `components/` | A page for each part |
| `development/` | For working on it. Start with `aistatus.md` |

It is under the MIT licence (`LICENSE`), with some parts by others (`NOTICE`).
