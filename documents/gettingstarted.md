# Getting Started

This emulates the Casio PV-1000, a games console Casio sold in Japan from 1983. It has a Z80, 2K of RAM, and one NEC µPD65010 chip for the video, sound, interrupts and joysticks. The games came on cartridges.

There are two ways to run it, and they behave the same:

- **The board**: the Olimex ESP32-P4-PC, with an HDMI monitor, a USB keyboard and an SD card. USB gamepads (the joysticks) are optional.
- **The PC**: the same emulator in an SDL3 window, on Linux (or Windows).

## What you need

- The source, and the tools to build it: CMake, a C compiler and SDL3 for the PC; ESP-IDF for the board. The makefiles are in `source/environment`.
- Python 3, for `source/scripts/control.py` (and pyserial, to use it with the board).
- The cartridges. Nothing is built in. `roms/` holds the 13 commercial games and, in `roms/inufoto`, Inufuto's 22 homebrew games.

## Running it on the PC

In `source/apps/pv1000`:

```
make run
```

This builds it and opens a window, with no cartridge in. Press F12 for the menu, and choose a cartridge. `make run` uses `roms/` as the storage (the board's SD card), so the menu lists the games there.

Options go after `ARGS=`, in quotes: `make run ARGS="-cart Pooyan.bin -speed 2"`. The built program is `build/pv1000` (at the top level).

| Option | Does |
| --- | --- |
| `-cart <file>` | Put a cartridge in (an 8K, 16K or 32K ROM, `.bin` or `.rom`) |
| `-speed <n>` | 1 (real speed, the default), 2, 4 or 8 times, or `max` for as fast as it will go |
| `-storage <dir>` | The directory used as the SD card: the current directory if not given |
| `-debug` | Start in the debugger, stopped |
| `-control` | Listen for control.py on TCP port 6565 |
| `-headless` | No window or sound (for testing) |
| `-frames <n>` | Stop after n frames (59.3 a second) |
| `-screenshot <file>` | With `-frames`: save the display as a `.bmp` before stopping |
| `-start <n>` | Hold player 1's Start for 10 frames, from frame n (for testing) |
| `-portlog` | Log the writes to the chip's ports $FB, $FC, $FE and $FF, and count the notes played |
| `--help` | List the options |

A file named on the command line is looked for on the PC first (relative to the current directory, or a full path). If it isn't there, it is looked for in the storage directory. For example:

```
build/pv1000 -cart roms/Pooyan.bin
build/pv1000 -storage roms -cart "Dig Dug.bin"
build/pv1000 -cart roms/inufoto/cavit.rom -speed 2
build/pv1000 -headless -speed max -cart roms/Pooyan.bin -start 120 -frames 1200 -screenshot pooyan.bmp
```

`make emulator` builds it without running it, and `make emulators` at the top level builds every application. **Escape** closes the window.

## Running it on the board

1. Put a FAT-formatted SD card in the board, holding the cartridges, in any directories.
2. Connect the board's USB-C port to the PC, and in `source/apps/pv1000`:

    ```
    make upload
    ```

   This builds it, writes it to the board and restarts the board. `make serial` then shows its log. `make compile` only builds it.

3. Press F12 and choose a cartridge.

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

Joystick 2 is gamepad 2. `controls.md` has the details.

## The menu (F12)

F12 opens the menu over the display, and the PV-1000 stops until it is closed.

| Key | |
| --- | --- |
| Up, Down | Choose |
| Left, Right | Change the speed |
| Return | Do it, or open the file list |
| Backspace | Back from a file list, or close |
| Page Up, Page Down | Move through a long file list |
| F12 | Close |

| Item | |
| --- | --- |
| Cartridge | Choose a cartridge (`.bin` or `.rom`) from the SD card (on the PC, the storage directory), or none. The PV-1000 is reset |
| Reset | The console's reset. The cartridge stays in |
| Speed | 1×, 2×, 4×, 8×, or "as fast as it goes". This takes effect at once |

With no cartridge in, the screen is black and the Z80 is stopped.

## The debugger (F10)

F10 stops the Z80 and shows the debugger: the registers (with the alternate set, I, R and the interrupt mode), the code around PC, and memory. Two lines show the µPD65010: its registers $FC, $FE and $FF, then the line being run (`LN`, 0 is the first line of tiles), the joystick rows written to $FD, and whether the interrupt is on.

| Key | |
| --- | --- |
| F5 | Run (until F10 or a breakpoint) |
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
python3 source/scripts/control.py put roms/Pooyan.bin       copy a game to the board's SD card
python3 source/scripts/control.py cart Pooyan.bin           put a cartridge in, and reset
python3 source/scripts/control.py joy 1 start 10            hold Start for 10 frames
python3 source/scripts/control.py shot pooyan.ppm           save the display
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
| `shot [local]` | The display, as a 1280 × 720 PPM file |
| `speed [n]` | Show or set the speed: 1, 2, 4 or 8, 0 for flat out |
| `bench [seconds]`, `cores [seconds] [speed]` | The board's speed flat out, and how its two cores' time is spent |

`control.py -h` lists them all. Numbers are hex (`$` or `0x` may go first; `#` for decimal).
