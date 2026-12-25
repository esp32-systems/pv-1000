// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pv1000_joystick.c
//      Purpose :   The two joysticks : the keyboard and USB gamepads.
//      Date :      20th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The joysticks are a 4 x 4 matrix. A row is selected by writing a 1 to its bit of
//      $FD ; reading $FD then gives a 1 for each button down in it :
//
//          row   bit 0         bit 1         bit 2         bit 3
//          $01   P1 Select     P1 Start      P2 Select     P2 Start
//          $02   P1 Down       P1 Right      P2 Down       P2 Right
//          $04   P1 Left       P1 Up         P2 Left       P2 Up
//          $08   P1 Button 1   P1 Button 2   P2 Button 1   P2 Button 2
//
//      Joystick 1 is the cursor keys, Z (button 1), X (button 2), Return (Start) and
//      Space (Select), and gamepad 1. Joystick 2 is gamepad 2. A gamepad's bottom button
//      is button 1, the right one button 2, the top one Start and the left one Select.
//      The response is instant (on the real machine it takes a few T-states).
//

#include "pv1000_local.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#include "hid_module.h"

enum { J_UP = 0x01,J_DOWN = 0x02,J_LEFT = 0x04,J_RIGHT = 0x08,J_B1 = 0x10,J_B2 = 0x20,J_SELECT = 0x40,J_START = 0x80 };

static uint8_t joystick[2];                                                         // What is down, J_ bits
static bool pressStart = false;                                                     // Start held (testing)

void PVPressStart(bool on) { pressStart = on; }

static uint8_t held[2];                                                             // Held by control.py, J_ bits
static int heldFrames[2];                                                           // Frames left ; 0 until changed

/**
 * @brief      Hold buttons down (control.py's JOY).
 *
 * @param[in]  player   0 or 1
 * @param[in]  buttons  J_ bits : up 1, down 2, left 4, right 8, button 1 $10, button 2 $20,
 *                      select $40, start $80
 * @param[in]  frames   For this many frames ; 0 until changed
 */
void PVJoystickHold(int player,uint8_t buttons,int frames) {
    if (player < 0 || player > 1) return;
    held[player] = buttons;
    heldFrames[player] = frames;
}

#ifdef ACCESS_TEST
//
//      The cartridge test : random presses on both joysticks. Each lasts 1 to 32 frames ;
//      a button is down a quarter of the time, Start and Select an eighth.
//
static uint32_t randomSeed = 0;
static int randomFrames[2];

void PVJoystickRandom(uint32_t seed) { randomSeed = seed | 1; }

static uint32_t _Random(void) {                                                     // xorshift32
    randomSeed ^= randomSeed << 13;randomSeed ^= randomSeed >> 17;randomSeed ^= randomSeed << 5;
    return randomSeed;
}

static void _RandomPresses(void) {
    if (randomSeed == 0) return;
    for (int p = 0;p < 2;p++) {
        if (--randomFrames[p] > 0) continue;
        randomFrames[p] = 1 + (_Random() & 31);
        uint8_t j = 0;
        for (int b = 0;b < 8;b++) {
            uint32_t chance = (b >= 6) ? 8 : 4;
            if (_Random() % chance == 0) j |= 1 << b;
        }
        held[p] = j;heldFrames[p] = randomFrames[p];
    }
}
#endif

static bool waitForUp = false;
void PVJoystickWait(void) { waitForUp = true; }

/**
 * @brief      Read the keyboard and gamepads : once a frame, as it starts. The key that closed the
 *             menu isn't seen until it has gone up.
 */
void PVJoystickUpdate(void) {
    uint8_t j = 0;
    if (KBDIsUSBKeyDown(KEY_UP)) j |= J_UP;
    if (KBDIsUSBKeyDown(KEY_DOWN)) j |= J_DOWN;
    if (KBDIsUSBKeyDown(KEY_LEFT)) j |= J_LEFT;
    if (KBDIsUSBKeyDown(KEY_RIGHT)) j |= J_RIGHT;
    if (KBDIsUSBKeyDown(KEY_Z)) j |= J_B1;
    if (KBDIsUSBKeyDown(KEY_X)) j |= J_B2;
    if (KBDIsUSBKeyDown(KEY_ENTER)) j |= J_START;
    if (KBDIsUSBKeyDown(KEY_SPACE)) j |= J_SELECT;
    if (j == 0) waitForUp = false;
    if (waitForUp) j = 0;
    if (pressStart) j |= J_START;
    joystick[0] = j;joystick[1] = 0;
    #ifdef ACCESS_TEST
    _RandomPresses();
    #endif
    for (int p = 0;p < 2;p++) {                                                     // control.py's
        joystick[p] |= held[p];
        if (heldFrames[p] > 0 && --heldFrames[p] == 0) held[p] = 0;
    }
    for (int p = 0;p < 2;p++) {
        HIDGAMEPAD *pad = HIDReadGamepad(p);
        if (pad == NULL || !pad->connected) continue;
        j = 0;
        if (pad->dy < 0) j |= J_UP;
        if (pad->dy > 0) j |= J_DOWN;
        if (pad->dx < 0) j |= J_LEFT;
        if (pad->dx > 0) j |= J_RIGHT;
        if (pad->b) j |= J_B1;
        if (pad->a) j |= J_B2;
        if (pad->x) j |= J_START;
        if (pad->y) j |= J_SELECT;
        joystick[p] |= j;
    }
}

/**
 * @brief      The columns, for the rows selected (more than one : ORed).
 *
 * @param[in]  rows  $FD bits 0-3
 *
 * @return     Bits 0-3, 1 for down.
 */
uint8_t PVJoystickColumns(uint8_t rows) {
    static const uint8_t buttons[4][2] = {                                          // Each row's two, for bits 0, 1
        { J_SELECT,J_START },{ J_DOWN,J_RIGHT },{ J_LEFT,J_UP },{ J_B1,J_B2 }
    };
    uint8_t n = 0;
    for (int r = 0;r < 4;r++) {
        if (!(rows & (1 << r))) continue;
        for (int p = 0;p < 2;p++) {
            if (joystick[p] & buttons[r][0]) n |= 1 << (p * 2);
            if (joystick[p] & buttons[r][1]) n |= 2 << (p * 2);
        }
    }
    return n;
}
