// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pv1000_module.h
//      Purpose :   The Casio PV-1000 : the machine, its cartridge and its menu.
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "common_module.h"

#define PV_MAX_SPEED        (8)                                                     // Times real speed ; 0 is flat out

//
//      The machine (pv1000_machine.c)
//
bool PVInitialise(void);                                                            // Set up, and reset
void PVReset(void);                                                                 // The console's reset
void PVRunFrame(void);                                                              // One frame : 262 lines
uint32_t PVFrameMicroseconds(void);                                                 // How long a frame takes, at the speed
void PVSetSpeed(int times);                                                         // 1, 2, 4, 8 ; 0 flat out
int PVGetSpeed(void);
bool PVIsFlatOut(void);
void PVPressStart(bool on);                                                         // Hold player 1's Start (testing)
void PVDrawNextFrame(void);                                                         // Even flat out (a screenshot)
void PVSetPortLog(bool on);                                                         // Log writes to $FB-$FF (testing)
uint8_t PVReadMemory(uint16_t address);                                             // As the Z80 sees it
void PVWriteMemory(uint16_t address,uint8_t data);                                  // (Only the RAM can be written)
uint32_t PVGetFrameCount(void);                                                     // Frames run since it started
int PVGetLine(void);                                                                // The line being run (0 : the first of tiles)
void PVJoystickHold(int player,uint8_t buttons,int frames);                         // Hold buttons (control.py) ; 0 frames : until changed
int PVFastCycles(void);                                                             // The faster CPU's T-states a line
//
//      Where the main loop's time goes, in COMGetCycleCount() units (totals, for PROFILE).
//
enum { PROF_Z80,PROF_VIDEO,PROF_SOUND,PROF_FRAME,PROF_CONTROL,PROF_MENU,PROF_UPDATE,PROF_WAIT,PROF_COUNT };
extern uint64_t pvProfile[PROF_COUNT];
#define PROFILE_START()     uint32_t _profileTime = COMGetCycleCount()
#define PROFILE_NEXT(n)     { uint32_t _t = COMGetCycleCount();pvProfile[n] += _t - _profileTime;_profileTime = _t; }
extern uint64_t pvTStates,pvBusyMicroseconds;                                       // T-states run, time in PVRunFrame
extern uint64_t pvTimeCPU,pvTimeVideo;                                              // Microseconds in each (the log)

//
//      Media (pv1000_media.c) : file names are on the storage (the SD card) ; in the
//      runtime, a file on the PC is used if there is one of that name.
//
uint8_t *PVLoadFile(const char *name,uint32_t *size);                               // The whole file (malloc'd), or NULL
bool PVInsertCartridge(const char *name);                                           // NULL : none. Resets.
const char *PVGetCartridge(void);

//
//      The menu (F12)
//
bool PVMenuUpdate(void);                                                            // true while it is open

//
//      The cartridge test (ACCESS_TEST builds only : make accesstest).
//
enum { ACC_FETCH = 1,ACC_READ = 2,ACC_WRITE = 4,ACC_VIDEO = 8 };                    // pvAccess's bits
enum { ACC_IN = 1,ACC_OUT = 2 };                                                    // pvPortAccess's bits
#ifdef ACCESS_TEST
extern uint8_t pvAccess[0x10000],pvPortAccess[0x100];
extern uint16_t pvAccessPC[0x10000],pvPortPC[0x100];
void PVJoystickRandom(uint32_t seed);
#endif
