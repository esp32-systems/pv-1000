# Cartridge test : ports and mirroring

The results of plan phase 9, written by `source/scripts/cartridge_test.py`. Run the script again rather than editing them; only the *Notes* section at the end is written by hand, and it is kept.

## Method

- **Emulator:** `build/pv1000test` (`make accesstest`) notes every Z80 memory read, opcode fetch, write, `IN` and `OUT`, and every memory read the video makes.
- **Run:** each cartridge ran headless and flat out for 300 seconds of real time.
- **Presses:** both joysticks were pressed at random, each combination held for 1 to 32 frames. Every button was down a quarter of the time, and Start and Select an eighth. The seed comes from the name, so a run can be repeated.
- **The checks:**
  - (i) only ports $F8–$FF are used (the port's low byte);
  - (ii) the ROM's mirrors are not used: an 8K cartridge only $0000–$1FFF, a 16K one $0000–$7FFF (the rule as given). Any read past the ROM's own size is also listed;
  - (iii) the RAM's mirrors are not used: all RAM reads and writes are in $B800–$BFFF.

## Results

| Cartridge | Size | Frames | (i) ports | (ii) ROM | (iii) RAM | Ports used | ROM used | RAM used |
|---|---|---|---|---|---|---|---|---|
| Amidar.bin | 8K | 3,523,535 | yes | yes | **NO** | $F8-$FF | $0000-$1FF0 | $B7E9-$BFFF |
| Dig Dug.bin | 16K | 3,269,315 | yes | yes | yes | $F8-$FF | $0000-$3BFF | $B800-$BFFF |
| Dirty Chameleon.bin | 8K | 3,294,253 | yes | **NO** | **NO** | $F8-$FF | $0000-$7F7F | $8000-$BFD3 |
| Excite Mahjong.bin | 16K | 3,468,885 | yes | yes | yes | $F8-$FF | $0000-$3FFE | $B800-$BFFF |
| Fighting Bug.bin | 8K | 3,357,703 | yes | yes | yes | $F8-$FF | $0000-$1FFE | $B800-$BFFF |
| Naughty Boy.bin | 8K | 4,369,521 | yes | yes | yes | $F8-$FF | $0000-$1FE3 | $B800-$BFFF |
| Pachinko-UFO.bin | 16K | 3,445,890 | yes | yes | yes | $F8-$FF | $0000-$3DD4 | $B800-$BFFF |
| Pooyan.bin | 8K | 3,663,761 | yes | yes | yes | $F8-$FF | $0000-$1FAB | $B800-$BFFF |
| Space Panic.bin | 8K | 3,149,648 | yes | yes | yes | $F8-$FF | $0000-$1FCD | $B800-$BFFF |
| Super Cobra.bin | 8K | 3,205,790 | yes | yes | yes | $F8-$FF | $0000-$1F25 | $B800-$BFFF |
| Turpin.bin | 8K | 3,436,169 | yes | yes | yes | $F8-$FF | $0000-$1F8A | $B800-$BFFF |
| Tutankham.bin | 8K | 3,475,166 | yes | yes | yes | $F8-$FF | $0000-$1FE8 | $B800-$BFFF |
| Warp & Warp.bin | 8K | 3,381,168 | yes | yes | yes | $F8-$FF | $0000-$1FB7 | $B800-$BFFF |
| inufoto/aerial.rom | 12.4K | 3,188,453 | yes | yes | yes | $F8-$FF | $0000-$31A0 | $B800-$BFFF |
| inufoto/antiair.rom | 11.5K | 2,982,274 | yes | yes | yes | $F8-$FF | $0000-$2DE2 | $B800-$BFFF |
| inufoto/ascend.rom | 15.6K | 3,278,447 | yes | yes | yes | $F8-$FF | $0000-$3E52 | $B800-$BFFF |
| inufoto/awass.rom | 13.5K | 2,896,145 | yes | yes | yes | $F8-$FF | $0000-$35D4 | $B800-$BFFF |
| inufoto/battlot.rom | 12.9K | 2,876,381 | yes | yes | yes | $F8-$FF | $0000-$33B1 | $B800-$BFFF |
| inufoto/bootskell.rom | 13.2K | 2,920,315 | yes | yes | yes | $F8-$FF | $0000-$34C8 | $B800-$BFFF |
| inufoto/cacorm.rom | 11.2K | 2,984,918 | yes | yes | yes | $F8-$FF | $0000-$2CDC | $B800-$BFFF |
| inufoto/cavit.rom | 14.4K | 2,908,937 | yes | yes | yes | $F8-$FF | $0000-$39BC | $B800-$BFFF |
| inufoto/cracky.rom | 10.0K | 3,022,613 | yes | yes | yes | $F8-$FF | $0000-$280F | $B800-$BFFF |
| inufoto/guntus.rom | 14.2K | 2,891,948 | yes | yes | yes | $F8-$FF | $0000-$38AF | $B800-$BFFF |
| inufoto/hopman.rom | 11.3K | 2,823,902 | yes | yes | yes | $F8-$FF | $0000-$2D38 | $B800-$BFFF |
| inufoto/lift.rom | 10.9K | 3,087,425 | yes | yes | yes | $F8-$FF | $0000-$2BA3 | $B800-$BFFF |
| inufoto/mazy.rom | 10.2K | 2,977,173 | yes | yes | yes | $F8-$FF | $0000-$28C2 | $B800-$BFFF |
| inufoto/mazy2.rom | 12.5K | 2,947,000 | yes | yes | yes | $F8-$FF | $0000-$31DC | $B800-$BFFF |
| inufoto/mieyen.rom | 10.3K | 3,381,444 | yes | yes | yes | $F8-$FF | $0000-$294B | $B800-$BFFF |
| inufoto/neuras.rom | 11.8K | 4,306,304 | yes | yes | yes | $F8-$FF | $0000-$2F50 | $B800-$BFFF |
| inufoto/osotos.rom | 14.5K | 4,227,580 | yes | yes | yes | $F8-$FF | $0000-$39CD | $B800-$BFFF |
| inufoto/ruptus.rom | 15.4K | 4,111,713 | yes | yes | yes | $F8-$FF | $0000-$3D7D | $B800-$BFFF |
| inufoto/svellas.rom | 11.1K | 4,373,912 | yes | yes | yes | $F8-$FF | $0000-$2C4D | $B800-$BFFF |
| inufoto/sword.rom | 12.4K | 4,310,137 | yes | yes | yes | $F8-$FF | $0000-$31BE | $B800-$BFFF |
| inufoto/uchotos.rom | 10.3K | 4,283,594 | yes | yes | yes | $F8-$FF | $0000-$2935 | $B800-$BFFF |
| inufoto/yewdow.rom | 13.4K | 4,310,845 | yes | yes | yes | $F8-$FF | $0000-$3566 | $B800-$BFFF |

*ROM used* and *RAM used* give the lowest and highest addresses the Z80 touched.

The video reads its tile map from RAM too, at $FE's address (every cartridge sets $FE to $B8, so $B800–$BBFF); those reads are not counted in (iii).

## Details

### Amidar.bin

- RAM used outside $B800–$BFFF: $B7E9-$B7EA, $B7ED-$B7EE, $B7F1-$B7F2 (from PC $0761, $0EFD, $0F10)

### Dig Dug.bin

- Writes to the ROM: $0001-$0004 (from PC $11B9)

### Dirty Chameleon.bin

- ROM read outside $0000–$1FFF: $2000, $2070, $23CB, $2813, $2815, $3203, $3212, $3878, $3C3C, $3E3C, $3F00, $4281, $4830, $5012, $520C, $520E, $573F, $5A08, $6208, $678F, $7000, $7E3C, $7F7F (from PC $0E8C, $0E97)
- RAM used outside $B800–$BFFF: $8000, $8080, $80C0, $8213, $8303, $839F, $83C3, $8D28, $8FFF, $A4B5, $A4BE, $A5B7, $A5EB, $AAEB, $B114, $B2B8, $B4B8, $B4EB, $B527, $B5B6, $B5B9, $B6B5, $B7EB (from PC $0E8C)
- $C000–$FFFF (nothing there) used: $C0A3, $C0B4, $C0C1, $C100, $C1C3, $C1F9, $C383, $C3C1, $C3C3, $C3C7, $C503, $C7CB, $C967, $CB27, $CB3C, $CB3F, $CB6F, $CB7B-$CB7C, $CBC7, $CFC7, $D3E3, $E3C3, $E3D3, $E3F3, $EBA9, $EFC7, $F1E6, $F1FF, $F8F0, $F8F8, $FA12, $FEFE, $FF00, $FFE3, $FFFB, $FFFF (from PC $0E8C)

### Pachinko-UFO.bin

- $C000–$FFFF (nothing there) used: $C000 (from PC $020F)

### Warp & Warp.bin

- $C000–$FFFF (nothing there) used: $C000 (from PC $1173)

### inufoto/aerial.rom

- $C000–$FFFF (nothing there) used: $C000-$C002, $C004-$C00D, $C01B-$C01F, $C022-$C028, $C038-$C03C, $C03F-$C042, $C055-$C058, $C05F, $C072-$C075, $C090-$C092, $C0AE-$C0AF, $C0CB, $C0E8, $C105, $C122, $CACC-$CADA, $CADC (from PC $2FED)

### inufoto/battlot.rom

- $C000–$FFFF (nothing there) used: $D507-$D508, $D50A-$D50B, $D527-$D528, $D52A-$D52B, $DC8C-$DC8F, $DCAC-$DCAF, $DCCC-$DCCF, $DCEC-$DCEF (from PC $1B26, $1B79, $3342, $3361, $3375, $3389)

### inufoto/mazy.rom

- Writes to the ROM: $0202-$020A, $0222-$0230, $0242-$0250, $0268-$0270, $2802-$280A, $2822-$2830, $2842-$2850, $2868-$2870, $302F-$3037, $304F-$3057, $306F-$3077, $3302-$330A, $3322-$332A, $3342-$334A, $3635-$363D, $3655-$365D, $3675-$367D, $3837-$383F, $3857-$385F, $3877-$387F, $3F02-$3F0A, $3F22-$3F2A, $3F42-$3F4A, $403F-$4047, $405F-$4067, $407F-$4087, $4443-$444B, $4463-$446B, $4483-$448B, $5302-$530A, $5322-$532A, $5342-$534A, $5702-$570A, $5722-$572A, $5742-$574A (from PC $1E0C, $1E15, $1E16, $1E1A, $1E53, $1E54, $1E59, $1E5B ...)
- $C000–$FFFF (nothing there) used: $C004, $C009, $C00E, $C013, $C018, $C01D, $C022, $C027, $C02C, $C031, $C036, $C03B, $C040, $C045, $C04A, $C04F, $C054, $C059, $C05E, $C063, $C068, $C06D, $C072, $C077, $C07C, $C081, $C086, $C08B, $C090, $C095, $C09A, $C09F, $C0A4, $C0A9, $C0AE, $C0B3, $C0B8, $C0BD, $C0C2, $C0C7, $C0CC, $C0D1, $C0D6, $C0DB, $C0E0, $C0E5, $C0EA, $C0EF, $C0F4, $C0F9, $C0FE, $C103, $C108, $C10D, $C112, $C117, $C11C, $C121, $C126, $C12B, $C130, $C135, $C13A, $C13F, $C144, $C149, $C14E, $C153, $C158, $C15D, $C162, $C167, $C16C, $C171, $C176, $C17B, $C180, $C185, $C18A, $C18F, $C194, $C199, $C19E, $C1A3, $C1A8, $C1AD, $C1B2, $C1B7, $C1BC, $C1C1, $C1C6, $C1CB, $C1D0, $C1D5, $C1DA, $C1DF, $C1E4, $C1E9, $C1EE, $C1F3, $C1F8, $C1FD, $C202, $C207, $C20C, $C211, $C216, $C21B, $C220, $C225, $C22A, $C22F, $C234, $C239, $C23E, $C243, $C248, $C24D, $C252, $C257, $C25C, $C261, $C266, $C26B, $C270, $C275, $C27A, $C27F, $C284, $C289, $C28E, $C293, $C298, $C29D, $C2A2, $C2A7, $C2AC, $C2B1, $C2B6, $C2BB, $C2C0, $C2C5, $C2CA, $C2CF, $C2D4, $C2D9, $C2DE, $C2E3, $C2E8, $C2ED, $C2F2, $C2F7, $C2FC, $C301, $C306, $C30B, $C310, $C315, $C31A, $C31F, $C324, $C329, $C32E, $C333, $C338, $C33D, $C342, $C347, $C34C, $C351, $C356, $C35B, $C360, $C365, $C36A, $C36F, $C374, $C379, $C37E, $C383, $C388, $C38D, $C392, $C397, $C39C, $C3A1, $C3A6, $C3AB, $C3B0, $C3B5, $C3BA, $C3BF, $C3C4, $C3C9, $C3CE, $C3D3, $C3D8, $C3DD, $C3E2, $C3E7, $C3EC, $C3F1, $C3F6, $C3FB, $C400, $C405, $C40A, $C40F, $C414, $C419, $C41E, $C423, $C428, $C42D, $C432, $C437, $C43C, $C441, $C446, $C44B (from PC $25C1)

### inufoto/svellas.rom

- Writes to the ROM: $0000-$0003, $0020-$0023, $0040-$0043, $0060-$0063 (from PC $2AEB, $2B04, $2B06, $2B09, $2B26, $2B2B, $2B5A, $2B7F ...)

## Notes

These notes were written by hand after the run of 20th December 2026, with 300 seconds per cartridge.

- **(i) Ports:** every cartridge uses only $F8–$FF.
- **(ii) ROM:** every cartridge passes except Dirty Chameleon. No 8K cartridge reads a mirror of its ROM in normal running.
  - Dirty Chameleon's reads at $2000–$7F7F all come from one instruction, `LD A,(IY+0)` at $0E89. IY is a pointer taken from a table at IX. Under the random presses the pointer held rubbish, so the game read all over the address space: ROM, RAM and $C000–$FFFF. This looks like a fault in the game reached by input a player would not give, not a deliberate use of the mirror. It is not yet known whether the emulator caused it.
  - The Inufuto cartridges are 10–16K, not a power of two. None of them reads past its own size.
- **(iii) RAM:** every cartridge keeps its RAM in $B800–$BFFF, as MAME maps it, except two:
  - **Amidar** reads and writes $B7E9–$B7F2, at PCs $0760, $0EFC and $0F0F. That is the tile map's row above its first. It lands in the RAM's mirror at $BFE9–$BFF2, so Amidar does rely on the mirror.
  - **Dirty Chameleon:** the same stray pointer as in (ii).
- **Other findings:**
  - **Writes to ROM:** Dig Dug writes $0001–$0004, Mazy writes many addresses from $0202 to $574A, and Svellas writes the first bytes of rows from $0000. Nothing happens on the PV-1000, as the ROM can't be written.
  - **$C000–$FFFF:** Pachinko UFO and Warp & Warp read $C000 once. Aerial, Battlot and Mazy also read addresses in this range, where nothing is mapped (the emulator returns $FF).
