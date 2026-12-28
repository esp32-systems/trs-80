// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trs80_module.h
//      Purpose :   The TRS-80 Models 4, III and I : a Z80, its memory, disks, tape and picture
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "z80_module.h"
#include "wd1793_module.h"
#include "roms_module.h"

//
//      Time is counted in units : a T-state of the Model 4's Z80 at 4MHz, or half of one at 2MHz. The Model I has units of its own,
//      which are half of one of its T-states. All of them have 264 lines, and 60 frames a second.
//
#define TRS_CLOCK       (4055040)                                                   // Units a second : the III and 4
#define TRS_CLOCK_1     (3548160)                                                   // and the I
#define TRS_LINE        (256)                                                       // Units in a line
#define TRS_LINE_1      (224)
#define TRS_LINES       (264)
#define TRS_FRAME_US    (16667)
#define TRS_DRIVES      (4)
#define TRS_MAX_SPEED   (16)
#define TRS_BANK        (0x8000)
#define TRS_RAM         (4 * TRS_BANK)

typedef enum { MODEL_4,MODEL_3,MODEL_1,TRS_MODELS } TRSMODEL;
typedef enum { BASIC_LEVEL2,BASIC_LATER,BASIC_LEVEL1,TRS_BASICS } TRSBASIC;         // The Model I's

enum {                                                                              // The files, in the order that TRSSetROMs() has them
    FILE_4,FILE_3A,FILE_3B,FILE_3C,FILE_LETTERS,                                    // The Models 4 and III, and their characters
    FILE_1A,FILE_1B,FILE_1C,FILE_1A_LATER,FILE_1B_LATER,FILE_1C_LATER,FILE_LEVEL1,FILE_LETTERS_1,TRS_FILES
};

typedef struct {
    int model,basic,memory;                                                         // What it is now. K
    uint8_t *ram;                                                                   // Four banks of 32K. The first two are the usual 64K
    uint8_t rom[0x3800];
    uint8_t video[0x800];
    const uint8_t *letters;                                                         // The character generator
    uint8_t option,modem,start[2];                                                  // Ports $84 and $EC, and where the picture starts
    uint8_t irqMask,irqLatch,nmiMask;                                               // Bits as port $E0 has them, but high if it is so
    bool isWide,isLatched;                                                          // Half the columns ; the 500 baud input
    FDC fdc;
} TRSSTATE;

extern TRSSTATE trs;

enum { OPTION_MODE = 3,OPTION_80 = 4,OPTION_INVERSE = 8,OPTION_SOURCE = 16,OPTION_PAGING = 32,OPTION_LOW = 64,OPTION_PAGE = 128 }; // Port $84
enum { MODEM_MOTOR = 2,MODEM_WIDE = 4,MODEM_OTHER = 8,MODEM_FAST = 64 };            // Port $EC
enum { IRQ_RISE = 1,IRQ_FALL = 2,IRQ_CLOCK = 4,IRQ_SENT = 16,IRQ_RECEIVED = 32 };

typedef struct {
    uint64_t cycles,busy;                                                           // T-states, and microseconds
    uint32_t frames,drawn;
    int outOfStep;                                                                  // With the display, microseconds. -1 : not kept
} TRSSTATISTICS;

//      trs80_machine.c
bool TRSInitialise(void);                                                           // false if there isn't enough memory
void TRSSetROMs(ROMFILE *files);
const char *TRSMissingROM(void);                                                    // The first that what is chosen needs, or ""
const char *TRSModelName(int model);
const char *TRSBasicName(int basic);
void TRSSetModel(int model);                                                        // From the next reset, as are the next four
int TRSGetModel(void);
void TRSSetBasic(int basic);
int TRSGetBasic(void);
void TRSSetMemory(int k);                                                           // 0 is all that it can have
int TRSGetMemory(void);
int TRSNextMemory(int direction);                                                   // The one after, or before, what it has
void TRSSetLowerCase(bool on);                                                      // The Model I's
bool TRSGetLowerCase(void);
void TRSSetGraphics(bool on);                                                       // The Model 4's graphics board
bool TRSGetGraphics(void);
void TRSReset(void);                                                                // Turn it off, and on
void TRSPressReset(void);                                                           // The button : memory is kept
void TRSSetTurbo(bool on);                                                          // The Z80 has all the time there is
void TRSHoldTurbo(bool on);                                                         // Not yet : while the ROM's questions are answered
bool TRSGetTurbo(void);
void TRSAdjustTurbo(int taken,int most);                                            // After a frame, microseconds
void TRSRunFrame(bool draw);
int64_t TRSNow(void);                                                               // Units since the start, even in the middle of a slice
int TRSClock(void);                                                                 // Units in a second
uint8_t TRSPeek(uint16_t address);                                                  // As the Z80 sees it, but nothing is changed by it
void TRSPoke(uint16_t address,uint8_t data);
void TRSSetIRQ(uint8_t which,bool on);                                              // The latches of port $E0
//      trs80_run.c
bool TRSUpdate(void);                                                               // Run a frame, if it is time for one
void TRSSetSpeed(int times);                                                        // 0 is flat out
int TRSGetSpeed(void);
bool TRSIsFlatOut(void);                                                            // It is, or it is loading fast
void TRSSetFastLoad(bool on);                                                       // Tapes and disks are as fast as they can be
bool TRSGetFastLoad(void);
void TRSPause(bool on);
bool TRSIsPaused(void);
void TRSRunFrames(uint32_t frames);                                                 // Then pause
uint32_t TRSFramesLeft(void);
void TRSDrawNextFrame(void);
TRSSTATISTICS *TRSGetStatistics(void);
//      trs80_video.c
enum { SHAPE_80,SHAPE_64,SHAPE_MODEL_1,SHAPE_GRAPHICS };
typedef struct {                                                                    // A row of characters
    uint8_t row,shape,option,isOther;                                               // option : OPTION_INVERSE. isOther : the other characters
    uint8_t isWide,version,spare[2];                                                // version : of the board's picture, so that a change is seen
    uint8_t text[80];
} __attribute__((aligned(4))) TRSROW;
bool VIDInitialise(void);
bool VIDReady(void);                                                                // The last frame has all been drawn
void VIDFlush(void);                                                                // Wait until it has
void VIDRedraw(void);                                                               // All of the next
void VIDRow(const TRSROW *r);
void VIDFrame(void);                                                                // One has ended
void VIDSetColour(int colour);                                                      // Of the screen
int VIDGetColour(void);
const char *VIDColourName(int colour);
#define VID_COLOURS     (3)
//      trs80_graphics.c
void GFXReset(void);
void GFXWrite(int port,uint8_t data);
uint8_t GFXRead(int port);
bool GFXIsShown(void);
const uint8_t *GFXLine(int y);                                                      // 80 bytes
uint8_t GFXVersion(int row);                                                        // Of ten lines
//      trs80_sound.c
enum { SOUND_BEEPER,SOUND_TAPE };                                                   // Tape : the two bits of port $FF
bool AUDInitialise(int sampleRate);
void AUDWrite(int what,uint8_t data,int64_t now);
void AUDAdvance(int64_t now);
void AUDFill(int16_t *stereo,int frames);
void AUDReset(int64_t now);
//      trs80_disk.c
bool DSKInsert(int drive,const char *name);                                         // On the storage, or "" for none
bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size);        // Or one that has been read
bool DSKCreate(const char *name);                                                   // Make an empty one's file
const char *DSKWhere(int drive);
bool DSKIsBusy(void);
void DSKReset(void);
void DSKSave(void);                                                                 // What was written
void DSKUpdate(void);                                                               // Each frame : saves it, when it is quiet
//      trs80_tape.c
bool TAPInsert(const char *name);                                                   // On the storage, or "" for none
bool TAPInsertData(const char *name,const uint8_t *data,int size);
bool TAPCreate(const char *name);
const char *TAPWhere(void);
void TAPRewind(void);
int TAPPercent(void);                                                               // How far through it is
bool TAPIsFast(void);                                                               // 1500 baud, from where it is
int TAPLook(char *name);                                                            // What is first : $D3 BASIC, $55 machine code
bool TAPIsMoving(void);                                                             // The motor is on, and there is something to do
void TAPSetMotor(bool on,int64_t now);
bool TAPGetMotor(void);
int64_t TAPNext(void);                                                              // When its input next changes
void TAPRun(int64_t now);
bool TAPLevel(void);                                                                // Its input
void TAPWrite(int level,int64_t now);                                               // Port $FF's two bits
//      trs80_keyboard.c
enum { JOY_UP = 1,JOY_DOWN = 2,JOY_LEFT = 4,JOY_RIGHT = 8,JOY_BUTTON = 16 };        // As the Alpha joystick has them
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
void KEYIgnoreDown(void);                                                           // Until they are let go
void KEYHoldBreak(bool on);
void KEYSetJoystick(uint8_t bits);                                                  // From a gamepad : JOY_xxx
void KEYHoldJoystick(uint8_t bits);                                                 // From control.py
uint8_t KEYReadJoystick(void);
uint8_t KEYRead(uint8_t rows);                                                      // The eight keys of each row that is chosen
//      trs80_serial.c
void SERReset(void);
void SERUpdate(void);                                                               // Often
uint8_t SERRead(int port);                                                          // 0-3 : $E8-$EB
void SERWrite(int port,uint8_t data);
void PRNWrite(uint8_t data);
uint8_t PRNStatus(void);
void PRNUpdate(void);                                                               // Each frame : saves it, when it is quiet
void PRNSave(void);
//      trs80_program.c
bool PRGLoad(const char *name);                                                     // A /CMD file on the storage : into memory, and start it
bool PRGLoadData(const uint8_t *data,int size);
