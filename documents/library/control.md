# Control

`source/library/control`

Control of the PV-1000 from the PC, by `source/scripts/control.py`. It comes from the C65 emulator's control library, with the PV-1000's commands in place of the C65's.

## Usage

```c
CTLUpdate();                        // Do any commands that have come : between frames
bool stop = CTLIsPaused();          // Don't run a frame now (PAUSE, or a RUN finished)
CTLFrameDone();                     // A frame has been run (for RUN)
```

## The link

- **On the board**: the USB-C port that the log uses. The log is turned off while control.py is talking (from HELLO to BYE, or 10 seconds without a command).
- **On the PC**: TCP port 6565, opened when the emulator is started with `-control`.

## Commands

A command is a line of text: a word, then its arguments, separated by spaces. Every number, name and block of data is in hex (names and data as two digits a byte), so nothing needs quoting. The reply is a line: `OK`, perhaps followed by the answer, or `ERR` and a message.

| Command | |
| --- | --- |
| `HELLO`, `BYE` | Start and end : the log is turned off, and on again |
| `STATUS` | Paused or not, the frames still to run, and the frame count |
| `DIR`, `READ`, `WRITE`, `CREATE`, `DELETE`, `RENAME`, `MKDIR` | Files on the storage (the SD card). READ and WRITE move up to 4096 bytes |
| `CART [file]`, `GETCART` | Put a cartridge in (none : take it out) and reset ; which one is in |
| `REGS`, `SETREG <reg> <value>` | The Z80's registers |
| `PEEK <address> <n>`, `POKE <address> <data>` | Memory, as the Z80 sees it. Only the RAM can be changed |
| `PORTS` | The registers $F8–$FF as last written, the interrupt, the line and the frame |
| `JOY <player> <buttons> <frames>` | Hold joystick 0 or 1's buttons (0 frames : until changed). Up 1, down 2, left 4, right 8, button 1 10, button 2 20, select 40, start 80 |
| `RUN <frames>` | Run that many frames, then pause |
| `RESET`, `PAUSE`, `RESUME` | |
| `SHOT <file>` | The display, as a 1280 × 720 PPM file on the storage |
| `SPEED <n>` | 1, 2, 4 or 8 times, 0 flat out |
| `STATS` | Totals for measuring speed : the CPU's clock, time, T-states, frames, time busy, and each core's idle time |
| `PROFILE` | The main loop's time, in CPU cycles, divided into the Z80, the video, the sound, the frame, control, the menu, updating and waiting |
| `TASKS` | FreeRTOS's tasks and the time each has had (board only) |

control.py turns these into the commands in `gettingstarted.md`. Its `bench` and `cores` commands use `SPEED`, `STATS`, `PROFILE` and `TASKS` to measure the board.

## Files

| File | |
| --- | --- |
| `include/control_module.h` | The interface |
| `src/control.c` | The link and the commands |
| `source/scripts/control.py` | The program on the PC |
