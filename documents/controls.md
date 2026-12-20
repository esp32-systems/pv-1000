# Controls

The PV-1000 has two joysticks. Each joystick has an 8-way stick, two fire buttons (Button 1 and Button 2), Start and Select. The emulator drives them from the keyboard and from up to two USB gamepads. On the PC, any gamepad that SDL recognises works.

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

## Emulator keys

| Key | Does |
| --- | --- |
| F12 | Opens and closes the menu. The game is paused while the menu is open. |
| F10 | Opens the Z80 debugger. |

Keys in the menu:

| Key | Does |
| --- | --- |
| Up and Down, Page Up and Page Down | Move through the menu |
| Left and Right | Change the speed |
| Return | Choose |
| Backspace | Go back from the file list, or close the menu |

While the menu is open, the keys go to the menu, not to the game. When the menu closes, the game sees no keys until Return, Backspace and F12 have all been released.

## How the mapping works

The console reads its joysticks as a 4 × 4 grid. The game writes a 1 to one of the four row bits of port $FD, then reads $FD back. Each of the four column bits reads 1 if that button is held down.

| Row written to $FD | Bit 0 | Bit 1 | Bit 2 | Bit 3 |
| --- | --- | --- | --- | --- |
| $01 | P1 Select | P1 Start | P2 Select | P2 Start |
| $02 | P1 Down | P1 Right | P2 Down | P2 Right |
| $04 | P1 Left | P1 Up | P2 Left | P2 Up |
| $08 | P1 Button 1 | P1 Button 2 | P2 Button 1 | P2 Button 2 |

Notes:

- **When it is read:** the keyboard and gamepads are read once per frame, at the end of the frame. A game that scans the grid several times in a frame gets the same answer each time.
- **No delay:** on a real console a button takes a few microseconds to register after its row is selected. Here the response is instant. MAME does the same, and the games tested so far work with it.
- **Opposite directions:** two opposite directions can be held at once, for example Left and Right on the keyboard. A real joystick can't do that, and games may behave oddly if it happens.
- **Swapped buttons:** each real controller has a switch that swaps Button 1 and Button 2. If a game's buttons feel the wrong way round, use the other key or gamepad button. There is no swap setting.
- **Code:** all of this is in `source/library/pv1000/src/pv1000_joystick.c`.

## Testing option

`-start <n>` holds player 1's Start for 10 frames, from frame `n`. Use it with `-frames` and `-screenshot` to get a game started without a keyboard, for example:

```
build/pv1000 -cart roms/Pooyan.bin -start 120 -frames 1200 -screenshot pooyan.bmp
```
