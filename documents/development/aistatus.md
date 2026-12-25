# AI status

**Version 1.0 is released**, and its own files were tried on Linux, Windows (Wine) and the board, where it keeps to full speed (25th December 2026).

Read this first. It is for whoever picks the project up.

## What it is

An emulator of the Casio PV-1000, a games console of 1983, for the Olimex ESP32-P4-PC and for the PC with SDL3. It works : all 13 commercial games and 22 homebrew ones run. It also has enhancements of its own (`../enhancements.md`), some still only designed.

It follows the reference design, `/aux/systems/common/reference.md`, and `/aux/systems/commodore-128`, which it describes.

## Where things are

| | |
| --- | --- |
| `source/pv1000` | The application : options, keys, menu, settings |
| `source/components/pv1000` | The machine : `_machine` (memory, ports, a frame), `_run` (frames at the right speed), `_joystick`, `_media` (cartridges), `_profile` |
| `source/components/asic` | The µPD65010 : video, sound, interrupts |
| `source/components/z80` | The Aquarius+'s |
| The other components | The X16's, but for one function in `display` (`sources.md`) |
| `source/demo` | The enhancements' demos, and their test |

## Working rules

- **The board is shared.** Use it only when the owner says so for that time. `make compile` is always all right.
- Build for the PC and the board, and run `tests.md`, before each commit.
- **Commit at the end of each stage, and push it.** It is https://github.com/esp32-systems/pv-1000. GitHub builds each push, and makes the releases : `github.md`, which says what to check first.
- Change a document in the same commit as what it describes. Take things out of `todo.md` when they are done.

## Known traps

- The board draws on core 1. `DSPGetFrameBuffer()` waits for it (`DSPSetWait`), so the drawing itself mustn't call that.
- Code is read through `codePages[]`, which `_SetControl()` sets. Anything new that changes what is at an address must change them as well.
- `z80.pc` is only right between instructions, and in a port's read or write.
- The access test draws as the clock allows, so the `ACC_VIDEO` bits differ from run to run. The others don't.
- The mute (`$FB` bit 1) silences all three channels, as NESdev says and the games need, though MAME has two.
