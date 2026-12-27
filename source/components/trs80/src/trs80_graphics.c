// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trs80_graphics.c
//      Purpose :   The Model 4's high resolution graphics board
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It is 640 x 240, a bit for each, and is shown instead of the characters. Its 32K isn't in the Z80's memory :
//
//          80      Written : across, in bytes (0-79)
//          81      Written : down
//          82      The byte there
//          83      Written : bit 0 shows it. Bits 2 and 3 make X and Y go down, not up. Bits 4 to 7 stop them moving, after X or Y
//                  is read (4 and 5) or written (6 and 7)
//
//      Its picture can't be moved ($8C-$8E do, on some other makers' boards).
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "trs80_module.h"

#define ACROSS          (128)                                                       // Bytes from one line to the next : only 80 are seen.
#define LINES           (256)
enum { SHOWN = 1,X_DOWN = 4,Y_DOWN = 8,X_READ = 16,Y_READ = 32,X_WRITE = 64,Y_WRITE = 128 };

static uint8_t *memory = NULL;
static uint8_t x = 0,y = 0,mode = 0;
static uint8_t versions[LINES / 10 + 1];                                            // Of ten lines : it goes up when one changes.

void GFXReset(void) { mode = 0; }
bool GFXIsShown(void) { return memory != NULL && (mode & SHOWN); }
const uint8_t *GFXLine(int line) { return memory + line * ACROSS; }
uint8_t GFXVersion(int row) { return versions[row]; }

static void _Move(bool stopsX,bool stopsY) {
    if (!stopsX) x += (mode & X_DOWN) ? -1 : 1;
    if (!stopsY) y += (mode & Y_DOWN) ? -1 : 1;
}

void GFXWrite(int port,uint8_t data) {
    if (memory == NULL && (memory = calloc(LINES,ACROSS)) == NULL) return;
    if (port == 0) x = data;
    if (port == 1) y = data;
    if (port == 3) mode = data;
    if (port != 2) return;
    memory[y * ACROSS + (x & (ACROSS - 1))] = data;
    versions[y / 10]++;
    _Move(mode & X_WRITE,mode & Y_WRITE);
}

uint8_t GFXRead(int port) {
    if (port != 2 || memory == NULL) return 0xFF;
    const uint8_t d = memory[y * ACROSS + (x & (ACROSS - 1))];
    _Move(mode & X_READ,mode & Y_READ);
    return d;
}
