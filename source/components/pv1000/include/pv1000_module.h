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

#define PV_MAX_SPEED        (16)                                                    // Times real speed ; 0 is flat out

//
//      The machine (pv1000_machine.c)
//
bool PVInitialise(void);                                                            // Set up, and reset
void PVReset(void);                                                                 // The console's reset
void PVRunFrame(bool draw);                                                         // One frame : 262 lines
void PVPressStart(bool on);                                                         // Hold player 1's Start (testing)
void PVSetPortLog(bool on);                                                         // Log writes to $FB-$FF (testing)
uint8_t PVReadMemory(uint16_t address);                                             // As the Z80 sees it
void PVWriteMemory(uint16_t address,uint8_t data);                                  // (Only the RAM can be written)
uint32_t PVGetFrameCount(void);                                                     // Frames run since it started
int PVGetLine(void);                                                                // The line being run (0 : the first of tiles)
void PVJoystickWait(void);                                                          // Ignore the keys down now, until they go up
void PVJoystickHold(int player,uint8_t buttons,int frames);                         // Hold buttons (control.py) ; 0 frames : until changed
int PVFastCycles(void);                                                             // The faster CPU's T-states a line
//
//      Running it at the right speed (pv1000_run.c)
//
bool PVUpdate(void);                                                                // Run a frame if it is time : true if it did
void PVSetSpeed(int times);                                                         // 1-16 ; 0 flat out
int PVGetSpeed(void);
uint32_t PVFrameMicroseconds(void);                                                 // How long a frame takes, at the speed
void PVPause(bool on);
bool PVIsPaused(void);
void PVRunFrames(uint32_t frames);                                                  // Run them, then pause
uint32_t PVFramesLeft(void);
uint32_t PVGetFramesDrawn(void);                                                    // Ever
void PVDrawNextFrame(void);                                                         // Whatever the speed (a screenshot)
const char *PVBuildCommit(void);
//
//      Where the main loop's time goes, in PVCycleCount() units (totals, for PROFILE).
//
uint32_t PVCycleCount(void);                                                        // (pv1000_profile.c)
uint32_t PVCycleRate(void);                                                         // A second
//
enum { PROF_Z80,PROF_VIDEO,PROF_SOUND,PROF_FRAME,PROF_CONTROL,PROF_MENU,PROF_UPDATE,PROF_WAIT,PROF_COUNT };
extern uint64_t pvProfile[PROF_COUNT];
#define PROFILE_START()     uint32_t _profileTime = PVCycleCount()
#define PROFILE_NEXT(n)     { uint32_t _t = PVCycleCount();pvProfile[n] += _t - _profileTime;_profileTime = _t; }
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
//      The cartridge test (ACCESS_TEST builds only : make accesstest).
//
enum { ACC_FETCH = 1,ACC_READ = 2,ACC_WRITE = 4,ACC_VIDEO = 8 };                    // pvAccess's bits
enum { ACC_IN = 1,ACC_OUT = 2 };                                                    // pvPortAccess's bits
#ifdef ACCESS_TEST
extern uint8_t pvAccess[0x10000],pvPortAccess[0x100];
extern uint16_t pvAccessPC[0x10000],pvPortPC[0x100];
void PVJoystickRandom(uint32_t seed);
#endif
