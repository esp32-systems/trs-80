// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.h
//      Purpose :   Keys for the emulator itself, gamepads, and starting things
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

void INPInitialise(void);
void INPUpdate(void);                                                               // All the time,
void INPFrame(void);                                                                // and after each frame
void INPRestart(void);                                                              // Turn it off and on
void INPTypeWhenReady(const char *text);                                            // \\n in it is ENTER
bool INPStart(const char *name,const uint8_t *data,int size);                       // Restart, and start this : a disk, a tape or a program
bool INPStartFile(const char *name);                                                // The same, on the storage
void INPStartTape(void);                                                            // Restart, and load the tape that is in
void INPSetAnswers(bool on);                                                        // To the ROM's questions
bool INPGetAnswers(void);
