# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   The PV-1000 emulator : the board (make compile / upload) or the PC
#                   (make emulator / run)
#       Date :      20th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

include ../../environment/system.make

APPNAME = pv1000
CPU_DEBUGGER = 1
#
#       make run : the cartridges in roms/ are the storage.
#
RUNARGS = -storage $(realpath $(ROOTDIR)../roms)

include $(BUILDENVDIR)board.make

#
#       make accesstest : the cartridge test's emulator (plan phase 9), build/pv1000test.
#       Every memory and port access is noted (-access <file>), and the joysticks are
#       pressed at random (-random <seed>). See scripts/cartridge_test.py.
#
accesstest:
	cmake $(CMAKEGENERATOR) -S $(call CMAKEPATH,$(ROOTDIR)runtime) -B $(call CMAKEPATH,$(CURDIR)/build/accesstest) -DROOTDIR=$(call CMAKEPATH,$(ROOTDIR)) -DAPPDIR=$(call CMAKEPATH,$(CURDIR)) -DBACKSLASH=$(BACKSLASH) -DCPU_DEBUGGER=OFF -DACCESS_TEST=ON
	$(MAKE) -C $(CURDIR)/build/accesstest -j10
	mkdir -p $(ROOTDIR)../build
	cp $(CURDIR)/build/accesstest/runtime$(EXESUFFIX) $(ROOTDIR)../build/pv1000test$(EXESUFFIX)

.PHONY: accesstest
