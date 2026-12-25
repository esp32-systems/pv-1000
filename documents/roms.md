# ROMs

**The PV-1000 needs none.** The console has no ROM of its own : what is in the cartridge is all there is. So nothing goes in `/roms/pv1000` on the SD card, there is no `getroms.py`, and the emulator starts without any.

## Cartridges

They are files of up to 32K (`.bin` or `.rom`), anywhere on the SD card, or on the PC in the storage directory. The menu puts one in.

- **Demos** : `disks/demo` has three, written for this emulator and its enhancements. They are part of this project, under its licence.
- **Inufuto's games**, for this and many other machines, are at http://inufuto.web.fc2.com/8bit/ . They aren't in this repository, as no licence for copying them was found.
- **Casio's and others' games are copyright**, and can't be published. There is no place known that is allowed to give them away. If you have the cartridges, their ROMs can be read. `development/hardware.md`, section 11.1, has the CRC32 of each.
