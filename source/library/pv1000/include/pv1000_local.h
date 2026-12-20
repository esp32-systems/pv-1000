// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pv1000_local.h
//      Purpose :   The PV-1000, shared between its files.
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdlib.h>
#include <string.h>
#include "pv1000_module.h"
#include "z80_module.h"
#include "asic_module.h"

#define FS_NAME_SIZE    (192)                                                       // Media file names kept
#define CART_SIZE       (0x8000)                                                    // $0000-$7FFF
#define RAM_SIZE        (0x0800)                                                    // 2K, mirrored over $8000-$BFFF

//
//      The cartridge area (pv1000_machine.c) : 32K, a smaller ROM repeated through it.
//
uint8_t *PVCartridgeArea(void);

//
//      Joysticks (pv1000_joystick.c)
//
void PVJoystickUpdate(void);                                                        // Each frame : keyboard and gamepads
uint8_t PVJoystickColumns(uint8_t rows);                                            // $FD : the rows (bits 0-3) selected
