# Using the PV-1000 emulator

This emulates the Casio PV-1000, a games console Casio sold in Japan from 1983. It has a Z80, 2K of RAM, and one NEC µPD65010 chip for the video, sound, interrupts and joysticks. The games came on cartridges.

There are two ways to run it, and they behave the same:

- **The board**: the Olimex ESP32-P4-PC, with an HDMI monitor, a USB keyboard and an SD card. USB gamepads (the joysticks) are optional.
- **The PC**: the same emulator in an SDL3 window, on Linux (or Windows).

## What you need

- The source, and the tools to build it: CMake, a C compiler and SDL3 for the PC; ESP-IDF for the board. The makefiles are in `source/environment`.
- Python 3, for `source/scripts/control.py` (and pyserial, to use it with the board).
- The cartridges. Nothing is built in, and none are here but three demos, in `disks/demo`. `install.md` has how to install a ready made version.

## Running it on the PC

In `source/pv1000`:

```
make run
```

This builds it and opens a window, with no cartridge in. Press Print Screen for the menu, and choose a cartridge. `make run` uses `disks/` as the storage (the board's SD card), so the menu lists the games there.

Options go after `ARGS=`, in quotes: `make run ARGS="-cart Pooyan.bin -speed 2"`. The built program is `build/pv1000` (at the top level).

| Option | Does |
| --- | --- |
| `-cart <file>` | Put a cartridge in (an 8K, 16K or 32K ROM, `.bin` or `.rom`) |
| `-load <file>` | The same |
| `-speed <n>` | 1 (real speed, the default) to 16 times ; 0 or `max` for as fast as it will go |
| `-storage <dir>` | The directory used as the SD card: the current directory if not given |
| `-debug` | Start in the debugger, stopped |
| `-control [port]` | Listen for control.py on TCP port 6565, or another |
| `-headless` | No window or sound (for testing) |
| `-frames <n>` | Stop after n frames (59.3 a second) |
| `-screenshot <file>` | Save the display, as a PPM file, when it closes |
| `-dump <file>` | Save the 64K that the Z80 sees, when it closes |
| `-wav <file>` | Record the sound, and don't play it |
| `-start <n>` | Hold player 1's Start for 10 frames, from frame n (for testing) |
| `-portlog` | Log the writes to the chip's ports $FB, $FC, $FE and $FF, and count the notes played |
| `--help` | List the options |

A file named on the command line is looked for on the PC first (relative to the current directory, or a full path). If it isn't there, it is looked for in the storage directory. For example:

```
build/pv1000 -cart disks/Pooyan.bin
build/pv1000 -storage disks -cart "Dig Dug.bin"
build/pv1000 -cart disks/inufoto/cavit.rom -speed 2
build/pv1000 -headless -speed max -cart disks/Pooyan.bin -start 120 -frames 1200 -screenshot pooyan.png
```

`make emulator` builds it without running it, and `make emulators` at the top level builds every application.

## Running it on the board

1. Put a FAT-formatted SD card in the board, holding the cartridges, in any directories.
2. Connect the board's USB-C port to the PC, and in `source/pv1000`:

    ```
    make upload
    ```

   This builds it, writes it to the board and restarts the board. `make serial` then shows its log. `make compile` only builds it.

3. Press Print Screen and choose a cartridge.

control.py can also copy cartridges to the SD card while it is in the board (see below).

## Playing

Most games show "1 PLAYER PUSH START": press **Return** (Start). For two players, press **Space** (Select), then Return. The Inufuto games say "PUSH TRIGGER BUTTON": press **Z** (button 1).

| PV-1000 | Keyboard | Gamepad 1 |
| --- | --- | --- |
| Stick | Arrow keys | D-pad |
| Button 1 | Z | Bottom button |
| Button 2 | X | Right button |
| Start | Return | Top button |
| Select | Space | Left button |

Joystick 2 is gamepad 2. "The joysticks", below, has the details.

## Keys

| Key | Does |
| --- | --- |
| Print Screen, or F12 | The menu |
| Scroll Lock | The debugger : stop, and run again |
| Ctrl-F12 | Turbo : as fast as it will go, and back |
| Ctrl-Escape | Reset |

## The menu

Print Screen opens it over the display, and the PV-1000 stops until it is closed. Up and Down choose, Left and Right change, Return does it, and Print Screen or Escape closes it.

| Item | |
| --- | --- |
| Reset | The console's reset. The cartridge stays in |
| Cartridge | Choose one (`.bin` or `.rom`) from the SD card (on the PC, the storage directory), or none. The PV-1000 is reset. Page Up and Page Down move through a long list |
| Speed | Normal, 2, 4 or 8 times, or Turbo. It is kept, in `pv1000.cfg` (on the SD card, in `/pv1000`) |

With no cartridge in, the screen is black and the Z80 is stopped.

## The debugger

Scroll Lock stops the Z80 and shows the debugger: the registers (with the alternate set, I, R and the interrupt mode), the code around PC, and memory. Two lines show the µPD65010: its registers $FC, $FE and $FF, then the line being run (`LN`, 0 is the first line of tiles), the joystick rows written to $FD, and whether the interrupt is on.

| Key | |
| --- | --- |
| F5, Scroll Lock | Run (until Scroll Lock or a breakpoint) |
| F7 | Step one instruction |
| F8 | Step over (CALL, RST, DJNZ and the repeating block instructions) |
| F9 | Set a breakpoint at the code address |
| F2 | Code address back to PC |
| F1 | Reset |
| 0–9, A–F | Type a code address; with Shift or Ctrl, the memory address |
| Tab (held) | Show the PV-1000's display |

`-debug` starts the PC version in the debugger.

## control.py

`source/scripts/control.py` controls the emulator from the PC. On the board it uses the USB-C port that the log uses (`/dev/ttyACM0` by default, `--port` for another). On the PC, start the emulator with `-control` and give control.py `-r`.

```
python3 source/scripts/control.py put disks/Pooyan.bin       copy a game to the board's SD card
python3 source/scripts/control.py cart Pooyan.bin           put a cartridge in, and reset
python3 source/scripts/control.py joy 1 start 10            hold Start for 10 frames
python3 source/scripts/control.py shot pooyan.png           save the display
python3 source/scripts/control.py -r ports                  the chip's registers, on the PC
```

| Command | Does |
| --- | --- |
| `ls`, `get`, `put`, `rm`, `mv`, `mkdir` | Files on the SD card (the storage) |
| `cart [file]` | Put a cartridge in and reset; with no file, take it out; `cart ?` shows which is in |
| `reset`, `pause`, `resume` | Reset, stop and start the PV-1000 |
| `run <frames>`, `status` | Run that many frames, then pause; paused or not, and the frame count |
| `joy <player> <buttons> [frames]` | Hold buttons, joined with `+`: `up down left right b1 b2 select start` (`none` lets go) |
| `ports` | The chip's registers $F8–$FF, the interrupt, the line and the frame |
| `regs [reg=value …]`, `peek`, `poke` | The Z80's registers and memory (only the RAM can be poked) |
| `shot [local]` | The display, as a PNG file (or a .ppm), 1280 × 720 |
| `key <keys>`, `menu` | Press keys, joined with `+` (`ctrl+f12`) ; what the menu shows |
| `speed [n]` | Show or set the speed: 1 to 16, 0 for flat out |
| `bench [seconds]`, `cores [seconds] [speed]` | The board's speed flat out, and how its two cores' time is spent |

`control.py -h` lists them all. Numbers are hex (`$` or `0x` may go first; `#` for decimal).

# The joysticks

Each has an 8-way stick, two buttons, Start and Select. They come from the keyboard, and up to two USB gamepads (on the PC, any that SDL knows).

## Joystick 1

Joystick 1 can be played from the keyboard, from gamepad 1, or from both at once.

| PV-1000 | Keyboard | Gamepad 1 |
| --- | --- | --- |
| Up | Up arrow | D-pad up |
| Down | Down arrow | D-pad down |
| Left | Left arrow | D-pad left |
| Right | Right arrow | D-pad right |
| Button 1 | Z | Bottom button (B on a SNES pad, A on an Xbox pad, Cross on a PlayStation pad) |
| Button 2 | X | Right button (A on a SNES pad, B on an Xbox pad, Circle on a PlayStation pad) |
| Start | Return | Top button (X on a SNES pad, Y on an Xbox pad, Triangle on a PlayStation pad) |
| Select | Space | Left button (Y on a SNES pad, X on an Xbox pad, Square on a PlayStation pad) |

## Joystick 2

Joystick 2 can only be played from gamepad 2. Its buttons are mapped in the same way as gamepad 1's. No keyboard keys are mapped to joystick 2.

## Starting a game

Most games show "1 PLAYER PUSH START" and "2 PLAYERS PUSH SELECT AND PUSH START":

- For a one-player game, press **Return** (or the top button on the gamepad).
- For a two-player game, press **Space**, then **Return**.

## How the mapping works

The console reads its joysticks as a 4 × 4 grid. The game writes a 1 to one of the four row bits of port $FD, then reads $FD back. Each of the four column bits reads 1 if that button is held down.

| Row written to $FD | Bit 0 | Bit 1 | Bit 2 | Bit 3 |
| --- | --- | --- | --- | --- |
| $01 | P1 Select | P1 Start | P2 Select | P2 Start |
| $02 | P1 Down | P1 Right | P2 Down | P2 Right |
| $04 | P1 Left | P1 Up | P2 Left | P2 Up |
| $08 | P1 Button 1 | P1 Button 2 | P2 Button 1 | P2 Button 2 |

Notes:

- **When it is read:** the keyboard and gamepads are read once per frame, as the frame starts. A game that scans the grid several times in a frame gets the same answer each time.
- **No delay:** on a real console a button takes a few microseconds to register after its row is selected. Here the response is instant. MAME does the same, and the games tested so far work with it.
- **Opposite directions:** two opposite directions can be held at once, for example Left and Right on the keyboard. A real joystick can't do that, and games may behave oddly if it happens.
- **Swapped buttons:** each real controller has a switch that swaps Button 1 and Button 2. If a game's buttons feel the wrong way round, use the other key or gamepad button. There is no swap setting.
- **Code:** all of this is in `source/components/pv1000/src/pv1000_joystick.c`.

## Testing option

`-start <n>` holds player 1's Start for 10 frames, from frame `n`. Use it with `-frames` and `-screenshot` to get a game started without a keyboard, for example:

```
build/pv1000 -cart disks/Pooyan.bin -start 120 -frames 1200 -screenshot pooyan.ppm
```
