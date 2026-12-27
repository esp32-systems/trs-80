// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trs80_program.c
//      Purpose :   Loading a /CMD program without a disk or a DOS
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The file is records, each a byte that says what it is and one for its length :
//
//          01      An address, and what goes there. Lengths of 0 to 2 are 256 to 258, as the address is counted
//          02      Where it starts. Nothing is after it
//          Others  Its name, and so on, which don't matter
//
//      A program that uses a DOS can't work like this, as there is none in memory.
//

#include <stdlib.h>
#include "common_module.h"
#include "storage_module.h"
#include "trs80_module.h"

#define MOST            (256 * 1024)
#define STACK           (0x4288)                                                    // BASIC's own, when it starts

bool PRGLoadData(const uint8_t *data,int size) {
    for (int pass = 0;pass < 2;pass++) {                                            // The first only looks at it.
        int at = 0;
        bool isDone = false,isAny = false;
        while (at + 4 <= size && !isDone) {
            const int type = data[at];
            int length = data[at + 1];
            if (type > 0x1F) return false;
            const uint16_t address = data[at + 2] | (data[at + 3] << 8);
            if (type == 2) {
                if (!isAny) return false;
                isDone = true;
                if (pass == 1) { z80.pc = address;z80.sp.w = STACK;z80.halted = false; }
                continue;
            }
            if (type == 1 && length < 3) length += 256;
            if (at + 2 + length > size) return false;
            if (type == 1) {
                isAny = true;
                if (pass == 1) for (int i = 2;i < length;i++) TRSPoke(address + i - 2,data[at + 2 + i]);
            }
            at += 2 + length;
        }
        if (!isDone) return false;
    }
    return true;
}

bool PRGLoad(const char *name) {
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    uint8_t *data = (size > 0 && size <= MOST) ? malloc(size) : NULL;
    const bool ok = data != NULL && FSRead(h,data,size) == size && PRGLoadData(data,size);
    FSClose(h);free(data);
    return ok;
}
