# Installing the Casio PV-1000 emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows PC. There is one thing to install, the emulator itself. The PV-1000 has no ROM of its own, so all it needs is a cartridge to play.

## Installing it on the board

The download for the board contains a file called `pv1000-board.bin`. You copy this to the board over USB with a program called esptool. There are three ways to do this. If you aren't sure, use the first.

### Using the ready-made esptool

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `pv1000-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 pv1000-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 pv1000-board.bin
   ```

It takes about ten seconds. When it has finished, the board restarts and runs the emulator.

### Using Python

1. Open a terminal and install esptool by typing:

   ```
   pip install esptool
   ```

   On recent versions of Ubuntu, pip will refuse to do this. Type `sudo apt install pipx`, and then `pipx install esptool`, instead.

2. Plug a USB cable into your PC and the board's USB-C socket.
3. Go to the folder that contains `pv1000-board.bin`, and type:

   ```
   esptool write-flash 0 pv1000-board.bin
   ```

### Using a web browser

Espressif, who make the board's processor, have a web page called esptool-js that does the same job, so there is nothing to install. It needs Chrome or Edge on a computer. Firefox and Safari don't work.

1. Plug a USB cable into your PC and the board's USB-C socket.
2. Go to https://espressif.github.io/esptool-js/
3. In the "Program" section, click "Connect". Choose the board from the list that appears, and click "Connect" again.
4. Change the flash address to `0x0`. This is important, as the page suggests a different one.
5. Choose the file `pv1000-board.bin`, and click "Program".
6. When it says that it has finished, unplug the board and plug it in again.

### Adding your cartridges

Put the board's SD card in your PC, and copy your cartridges on to it, in any folders you like. Then put the card back in the board. Press Print Screen for the menu, choose "Cartridge", and pick one.

### Updating

To install a newer version, copy its `pv1000-board.bin` to the board in the same way. This doesn't change the SD card, so you keep your cartridges and settings.

### If it doesn't work

**esptool can't find the board.** Check that the cable is in the USB-C socket, and that it isn't a cable that only charges. If it still fails, tell esptool which port to use. On Windows, Device Manager shows this under "Ports":

```
esptool.exe --port COM3 write-flash 0 pv1000-board.bin
```

**Linux says "Permission denied".** Type the command below, then log out and log in again:

```
sudo usermod -aG dialout $USER
```

**The port is busy.** Close any other program that is using the board, such as a serial terminal.

## Installing it on Windows

There is nothing to install: the emulator runs from its own folder.

1. Unpack the Windows download into a folder, such as `C:\pv1000`. Keep `pv1000.exe` and `SDL3.dll` together, as the program needs both.
2. Copy your cartridges into the same folder.
3. Double-click `pv1000.exe`. Press Print Screen for the menu, choose "Cartridge", and pick one.

Windows may warn you that it doesn't recognise the program, because it isn't signed. Click "More info", then "Run anyway".

`usage.md` describes the menu, the keys and the other options.
