// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ace_module.h
//      Purpose :   The Jupiter Ace, interface
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#ifndef RUNTIME
#include "sdkconfig.h"
#endif
#include <stdint.h>
#include <stdbool.h>
#include "z80_module.h"

#define MCH_SHOWN       (192)                                                       // Lines of picture
#define MCH_COLUMNS     (32)
#define MCH_MAX_SPEED   (16)
#define MCH_CLOCK       (3250000)                                                   // T-states a second
#define MCH_LINE        (208)                                                       // In a line
#define MCH_LINES       (312)                                                       // In a frame
#define MCH_FRAME_US    ((int)((int64_t)MCH_LINE * MCH_LINES * 1000000 / MCH_CLOCK))
#define ROM_SIZE        (0x2000)

//
//      A line to be drawn : what the characters have there, and their colours.
//
typedef struct {
    uint8_t line;
    uint8_t pixels[MCH_COLUMNS];                                                    // Bit 7 is on the left.
    uint8_t colours[MCH_COLUMNS];                                                   // Bits 4-6 ink, 0-2 paper : green, red, blue
} MCHLINE;

typedef struct {
    uint64_t cycles,busy;                                                           // T-states, and microseconds
    uint32_t frames,drawn;
    int outOfStep;                                                                  // With the display, microseconds. -1 : not kept
} MCHSTATISTICS;

//      ace_rom.c
extern const uint8_t aceROM[];
//      ace_machine.c
bool MCHInitialise(void);                                                           // false if there isn't enough memory
void MCHSetROM(const uint8_t *data);                                                // Before MCHReset()
void MCHSetRAM(int banks);                                                          // Of 16K, 0-3, besides its own 3K : from the next reset
int MCHGetRAM(void);
void MCHSetColour(int on);                                                          // ETI's colour board, at once
int MCHGetColour(void);
void MCHSetPSG(int on);                                                             // The AY-3-8910
int MCHGetPSG(void);
void MCHReset(void);                                                                // Turn it off, and on
void MCHSetTurbo(bool on);                                                          // The Z80 has all the time there is
bool MCHGetTurbo(void);
void MCHAdjustTurbo(int taken,int most);                                            // After a frame, microseconds
void MCHRunFrame(bool draw);
int64_t MCHClock(void);                                                             // T-states since the start
int64_t MCHNow(void);                                                               // and in the middle of an instruction
int MCHLineNow(void);
uint8_t MCHPeek(uint16_t address);                                                  // As the Z80 sees it, but the characters can be read
void MCHPoke(uint16_t address,uint8_t data);
void MCHPatchROM(bool isFast);                                                      // Loading and saving by the ROM is done at once
bool MCHIsReady(void);                                                              // FORTH wants a key
//      ace_snapshot.c
bool SNPIsSnapshot(const char *name);
bool SNPLoad(const uint8_t *data,int size);                                         // A .ace : false if it isn't one
//      ace_run.c
bool MCHUpdate(void);                                                               // Run a frame, if it is time for one
void MCHSetSpeed(int times);                                                        // 0 is flat out
int MCHGetSpeed(void);
void MCHPause(bool on);
bool MCHIsPaused(void);
void MCHRunFrames(uint32_t frames);                                                 // Then pause
uint32_t MCHFramesLeft(void);
void MCHDrawNextFrame(void);
MCHSTATISTICS *MCHGetStatistics(void);
//      ace_video.c
bool VIDInitialise(void);
bool VIDReady(void);                                                                // The last frame has all been drawn
void VIDFlush(void);                                                                // Wait until it has
void VIDRedraw(void);                                                               // All of the next
void VIDLine(const MCHLINE *l);
//      ace_sound.c
enum { SOUND_LEVEL,SOUND_RESET,SOUND_PSG };                                         // The speaker is in or out ; the PSG's reset ; and from here its registers
bool AUDInitialise(int sampleRate);
void AUDWrite(int what,uint32_t data,int64_t now);
void AUDAdvance(int64_t now);
void AUDFill(int16_t *stereo,int frames);
//      ace_tape.c
bool TAPInsert(const char *name);                                                   // On the storage, or "" for none
bool TAPInsertData(const char *name,const uint8_t *data,int size);                  // Or one that has been read
bool TAPNew(char *name,int size);                                                   // Make an empty one, and put it in
const char *TAPWhere(void);
int TAPPosition(void);                                                              // Percent
void TAPRewind(void);
void TAPSetFast(int on);                                                            // Load at once, and run flat out while it turns
int TAPGetFast(void);
bool TAPIsTurning(void);                                                            // It has no motor : it turns while it is listened to
bool TAPRead(int row,int64_t now);                                                  // What is heard, as this row of keys is read
void TAPWrite(bool level,int64_t now);                                              // The port's bit 3
enum { TAPE_RIGHT = 1,TAPE_NO_MORE = 2 };
uint8_t TAPTrapLoad(uint16_t at,int size,uint8_t type,bool loads);                  // The ROM's routines, done at once. Above, or 0 if it was wrong
void TAPTrapSave(uint16_t at,int size,uint8_t type);
void TAPReset(void);
void TAPUpdate(void);                                                               // Each frame : saves it, when it is quiet
void TAPSave(void);
bool TAPCommand(char *text,int size);                                               // What to type to load and run it
//      ace_wave.c
typedef struct {
    uint8_t *bytes;
    int bits,leaders,state;
    uint32_t half;                                                                  // The first of a bit's two
    void (*done)(const uint8_t *data,int size);                                     // What to do with a block : its type, its bytes, and the check
} WAVES;
bool WAVStart(WAVES *w,void (*block)(const uint8_t *data,int size));
void WAVEdge(WAVES *w,uint32_t length);                                             // T-states since the last change
void WAVEnd(WAVES *w);
void WAVFree(WAVES *w);
bool WAVIsBlock(const WAVES *w);                                                    // It is in the middle of one
//      ace_keyboard.c
enum { JOY_LEFT = 1,JOY_RIGHT = 2,JOY_UP = 4,JOY_DOWN = 8,JOY_BUTTON = 16,JOY_BUTTON2 = 32 };
#define KEY_LAYOUTS     (6)
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
void KEYSetJoystick(int n,uint8_t bits);                                            // From a gamepad : JOY_xxx
uint8_t KEYJoystick(void);                                                          // Both, if it is a joystick that is plugged in
void KEYHoldJoystick(int n,uint8_t bits);                                           // From control.py
void KEYSetPad(int layout);                                                         // Which keys it is
int KEYGetPad(void);
const char *KEYPadName(int layout);
uint8_t KEYRead(uint8_t rows);                                                      // The five keys of the rows whose bits are 0, 0 for down
