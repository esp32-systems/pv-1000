# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   The enhancements' demo and test cartridges (documents/enhancements.md)
#       Date :      20th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       make        build roms/demo/tilemask.bin, demosound.bin and enhtest.bin (needs zasm
#                   and Python 3)
#       make run    build the Tile Mask demo, and run it in the PC emulator
#       make sound  build the sound demo, and run it in the PC emulator
#       make clean  remove what make built
#
# *******************************************************************************************

ROOT    = ../..
FONT    = $(ROOT)/source/library/z80/debugger/debugger_font.c
OUTDIR  = $(ROOT)/roms/demo
CART    = $(OUTDIR)/tilemask.bin
TEST    = $(OUTDIR)/enhtest.bin
SOUND   = $(OUTDIR)/demosound.bin

all: $(CART) $(TEST) $(SOUND)

#
#       The patterns and the balls' starting places, made from the debugger's font.
#
patterns.inc: makepatterns.py $(FONT)
	python3 makepatterns.py $(FONT) patterns.inc

#
#       The cartridge : zasm writes demo.rom (16K) and demo.lst, the listing.
#
$(CART): demo.asm patterns.inc
	zasm -uw demo.asm demo.lst demo.rom
	mkdir -p $(OUTDIR)
	cp demo.rom $(CART)

#
#       The test cartridge, for every bit of the control register (enhtest.py runs it).
#
$(TEST): enhtest.asm patterns.inc
	zasm -uw enhtest.asm enhtest.lst enhtest.rom
	mkdir -p $(OUTDIR)
	cp enhtest.rom $(TEST)

#
#       The sound demo : a tune, switching between the standard and the enhanced sound.
#
tune.inc: maketune.py
	python3 maketune.py tune.inc

$(SOUND): demosound.asm tune.inc patterns.inc
	zasm -uw demosound.asm demosound.lst demosound.rom
	mkdir -p $(OUTDIR)
	cp demosound.rom $(SOUND)

run: $(CART)
	$(ROOT)/build/pv1000 -cart $(CART)

sound: $(SOUND)
	$(ROOT)/build/pv1000 -cart $(SOUND)

clean:
	rm -f patterns.inc demo.rom demo.lst $(CART) enhtest.rom enhtest.lst $(TEST)
	rm -f tune.inc demosound.rom demosound.lst $(SOUND)

.PHONY: all run sound clean
