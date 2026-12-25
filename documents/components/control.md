# Control

`source/components/control`

Control of the PV-1000 from the PC, by `source/scripts/control.py`. It comes from the C65 emulator's control library, with the PV-1000's commands in place of the C65's.

## Usage

```c
CTLUpdate();                        // Do any commands that have come : between frames
CTLSetMenu(&menu);                  // The application's menu, for MENU
```

## The link

- **On the board**: the USB-C port that the log uses. The log is turned off while control.py is talking (from HELLO to BYE, or 10 seconds without a command).
- **On the PC**: TCP port 6565, opened or another, when the emulator is started with `-control`.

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
| `LINE <y>` | A line of the display, as runs of a colour. `=` if it is the same as the one above |
| `KEYS <modifiers> [codes]` | Hold these USB keys, until the next `KEYS` |
| `MENU` | If the menu is open, the row chosen and its text |
| `SOUND` | The last 10ms played |
| `SPEED <n>` | 1 to 16 times, 0 flat out |
| `STATS` | Totals for measuring speed : time, T-states, time busy, frames, frames drawn, and the memory free |
| `PROFILE` | The main loop's time, in CPU cycles, divided into the Z80, the video, the sound, the frame, control, the menu and updating |
| `TASKS` | FreeRTOS's tasks and the time each has had since the last `TASKS` (board only) |

control.py turns these into the commands in `../usage.md`. Its `bench` and `cores` commands use `SPEED`, `STATS`, `PROFILE` and `TASKS` to measure the board.

## Files

| File | |
| --- | --- |
| `include/control_module.h` | The interface |
| `src/control.c` | The link and the commands |
| `source/scripts/control.py` | The program on the PC |
