// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      asic_local.h
//      Purpose :   The ASIC, shared between its files.
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <string.h>
#include "asic_module.h"

extern ASICREADFUNCTION asicBus;                                                    // How the ASIC reads memory
extern uint8_t asicRegister[8];                                                     // $F8-$FF as last written

#define REG_TILEMAP     (6)                                                         // $FE
#define REG_DISPLAY     (7)                                                         // $FF

#define DISPLAY_OFF     (0x08)                                                      // $FF bits
#define ALL_FROM_ROM    (0x10)
