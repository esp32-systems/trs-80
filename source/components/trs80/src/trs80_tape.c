// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trs80_tape.c
//      Purpose :   The tape : .cas files, played and recorded
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A .cas file is the bytes that are on the tape, with their leaders. They are turned into the edges that the ROM times, so its
//      own code reads them, and any program's.
//
//          500 baud        A pulse each 2ms, and another in the middle of those that are 1. The leader is zeros, then $A5. A pulse
//                          sets a latch, that writing port $FF clears. Level I has 250 baud, with everything twice as far apart
//          1500 baud       A wave for each bit : a long one is 0, and a short one 1. The leader is $55s, then $7F, and each byte
//                          after that has a 0 before it, which is in the file too. An edge up or down interrupts
//
//      One file can have both, one after the other. It is seen by the leader, which has to begin a byte.
//
//      Recording is always at the end of the tape, so nothing is ever lost. The times between what port $FF is given say what the
//      bits are. It is saved when the motor stops.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "trs80_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

//
//      Where a new tape goes : on the board, in the computer's own directory.
//
#ifdef RUNTIME
#define HOME            ""
#else
#define HOME            "/software/trs-80"
#endif

#define MOST            (1024 * 1024)                                               // Bytes
#define NEVER           (INT64_MAX / 2)
#define LEADER          (100)                                                       // Bytes that make one. (The ROM writes 255.)
#define PAUSES          (8)
#define T(n)            ((n) * 2)                                                   // Units in T-states at 2MHz
#define LONG_HIGH       T(771)                                                      // A 0 at 1500 baud, as the ROM writes it
#define LONG_LOW        T(765)
#define SHORT_HIGH      T(378)
#define SHORT_LOW       T(381)
#define FAST_BELOW      T(1900)                                                     // Pulses nearer than this are 1500 baud
#define IS_LONG         T(1150)                                                     // Between a 1's wave and a 0's

static uint8_t *tape = NULL;                                                        // What is on it
static int size = 0,room = 0;
static int at = 0;                                                                  // The bit that is next
static bool isFast = false,isMotor = false;
static int afterLeader = 0;                                                         // Bytes since it, at 500 baud
static bool isHigh = false,isSecond = false;                                        // The input, and which half of the bit is next
static int64_t next = NEVER;
static char where[FS_MAXFILENAMESIZE+1] = "";

const char *TAPWhere(void) { return where; }
int64_t KEEPINRAM(TAPNext)(void) { return next; }
bool KEEPINRAM(TAPLevel)(void) { return isHigh; }
bool TAPGetMotor(void) { return isMotor; }
int TAPPercent(void) { return (size == 0) ? 0 : at / 8 * 100 / size; }

// *******************************************************************************************
//
//                                          Playing
//
// *******************************************************************************************

static int _Count(int from,uint8_t d) { int n = 0;while (from + n < size && tape[from + n] == d) n++;return n; }

/**
 * @brief      Is the next byte the start of a leader ? If so it says how fast to go. ($55 can be a bit out, as $AA.)
 */
static void _CheckLeader(void) {
    const int p = at / 8;
    if (isFast) { const int n = _Count(p,0);if (n >= LEADER && p + n < size && tape[p + n] == 0xA5) isFast = false; }
    else if (tape[p] == 0x55 || tape[p] == 0xAA) { if (_Count(p,tape[p]) >= LEADER) isFast = true; }
}

static int64_t _Half(void) {                                                        // Of a bit, slow : 1ms, or 2 for Level I
    return (TRSClock() / 1000) << ((trs.model == MODEL_1 && trs.basic == BASIC_LEVEL1) ? 1 : 0);
}

/**
 * @brief      The first Level II ROM needs a while to use what comes straight after the leader. Real tapes have that time in them, as
 *             the ROM that writes them is as slow. 1ms more for each of those bytes is nothing to any other.
 */
static int64_t _Pause(void) {
    const uint8_t d = tape[at / 8 - 1];
    afterLeader = (d == 0 && at >= 16 && tape[at / 8 - 2] == 0) ? 0 : afterLeader + 1;
    return (afterLeader >= 1 && afterLeader <= PAUSES) ? _Half() : 0;
}

/**
 * @brief      The next half of a bit.
 */
static void KEEPINRAM(_Step)(void) {
    if (at >= size * 8) { next = NEVER;isHigh = false;return; }
    if (!isSecond && (at & 7) == 0) _CheckLeader();
    const bool bit = (tape[at / 8] >> (7 - (at & 7))) & 1;
    if (isFast) {
        isHigh = !isSecond;
        TRSSetIRQ(isHigh ? IRQ_RISE : IRQ_FALL,true);
        next += isHigh ? (bit ? SHORT_HIGH : LONG_HIGH) : (bit ? SHORT_LOW : LONG_LOW);
    } else {
        if (!isSecond || bit) trs.isLatched = true;
        next += _Half();
    }
    if (isSecond) at++;
    if (isSecond && !isFast && (at & 7) == 0) next += _Pause();
    isSecond = !isSecond;
}

void KEEPINRAM(TAPRun)(int64_t now) { while (now >= next) _Step(); }

bool TAPIsFast(void) { if (at >= size * 8) return false;_CheckLeader();return isFast; }

/**
 * @brief      What is first on it ?
 *
 * @param      name  Its name, if it is a machine code one : seven bytes
 *
 * @return     $D3 for a BASIC program, $55 for machine code, or something else. -1 if there isn't a leader
 */
int TAPLook(char *name) {
    int p = 0;
    name[0] = '\0';
    if (size == 0 || _Count(0,tape[0]) < 8) return -1;
    p = _Count(0,tape[0]) + 1;                                                      // After the byte that ends it
    const bool isSlow = tape[0] == 0;
    int kind = -1;
    for (int i = 0;i < 7;i++) {
        const int bit = p * 8 + (isSlow ? i * 8 : i * 9 + 1),b = bit / 8;           // (There is a 0 before each)
        if (b + 1 >= size) return -1;
        const int d = (((tape[b] << 8) | tape[b + 1]) >> (8 - (bit & 7))) & 0xFF;
        if (i == 0) kind = d; else if (kind == 0x55) { name[i - 1] = (d > ' ' && d < 0x7F) ? d : '\0';name[i] = '\0'; }
    }
    return kind;
}

void TAPRewind(void) {
    at = 0;isSecond = isHigh = isFast = false;
    next = (isMotor && size != 0) ? TRSNow() + _Half() : NEVER;
}

// *******************************************************************************************
//
//                                         Recording
//
// *******************************************************************************************

static int recorded = 0;                                                            // Bits, since the motor started
static uint8_t building = 0;
static int64_t lastPulse = -1,lastWrite = 0;                                        // The last rising edge
static int was = 0;
static bool isRecordingFast = false,isAfterClock = false,isStarted = false;

static void _AddBit(int bit) {
    building = (building << 1) | bit;
    if ((++recorded & 7) != 0) return;
    if (size >= room) {
        const int more = (room == 0) ? 32768 : room * 2;
        #ifdef RUNTIME
        uint8_t *bigger = (more > MOST) ? NULL : realloc(tape,more);
        #else
        uint8_t *bigger = (more > MOST) ? NULL : heap_caps_realloc(tape,more,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        #endif
        if (bigger == NULL) return;                                                 // (The end of the tape)
        tape = bigger;room = more;
    }
    tape[size++] = building;
}

/**
 * @brief      The output has gone up : how long is it since it last did ?
 */
static void _Pulse(int64_t now) {
    const int64_t length = now - lastPulse,half = _Half();
    if (lastPulse >= 0 && length > half * 4 && isStarted) {                         // A gap : what comes after it begins a byte.
        if (isAfterClock && !isRecordingFast) _AddBit(0);
        while (recorded & 7) _AddBit(0);
    }
    if (lastPulse < 0 || length > half * 4) { lastPulse = now;isAfterClock = true;isStarted = false;return; } // The first
    lastPulse = now;
    if (!isStarted) { isStarted = true;isRecordingFast = trs.model != MODEL_1 && length < FAST_BELOW; }
    if (isRecordingFast && recorded == 0 && length < IS_LONG) _AddBit(0);           // The leader begins with one, whose edge was as the motor started.
    if (isRecordingFast) { _AddBit(length < IS_LONG ? 1 : 0);return; }
    if (length < half * 3 / 2) {                                                    // In the middle : it was a 1. If not, it is the next one's first.
        if (isAfterClock) { _AddBit(1);isAfterClock = false; } else isAfterClock = true;
    } else { if (isAfterClock) _AddBit(0);isAfterClock = true; }
}

/**
 * @brief      Port $FF's two bits. The tape has a wave that goes up for 1, and down for 2.
 */
void KEEPINRAM(TAPWrite)(int level,int64_t now) {
    if (isMotor && level != was) {
        if (level == 1) _Pulse(now);
        lastWrite = now;
    }
    was = level;
}

static bool _Save(void) {
    if (where[0] == '\0') {                                                         // There wasn't one : make it.
        FSOBJECTINFO info;
        for (int n = 1;n < 1000;n++) { snprintf(where,sizeof(where),HOME "/tape%d.cas",n);if (FSStatus(where,&info) != 0) break; }
    }
    const int32_t h = STGIsAvailable() ? FSOpenMode(where,FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = h >= 0 && FSWrite(h,tape,size) == size;
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    if (!ok) LOG("Can't write to %s",where);
    return ok;
}

/**
 * @brief      The motor has stopped. The last bit has nothing after it to say how long it was, and may not have filled a byte.
 */
static void _EndRecording(void) {
    if (lastPulse >= 0 && isStarted) {
        if (isRecordingFast) _AddBit((lastWrite - lastPulse) < IS_LONG / 2 ? 1 : 0); else if (isAfterClock) _AddBit(0);
        while (recorded & 7) _AddBit(0);
    }
    const bool isAny = recorded > 8;
    lastPulse = -1;recorded = 0;isAfterClock = isStarted = false;
    if (isAny && _Save()) { at = size * 8;next = NEVER; }
}

void TAPSetMotor(bool on,int64_t now) {
    if (on == isMotor) return;
    TAPRun(now);
    isMotor = on;
    if (!on) { _EndRecording();next = NEVER;isHigh = false;return; }
    lastPulse = -1;recorded = 0;
    if (isSecond) { isSecond = false;at++; }
    next = (at < size * 8) ? now + _Half() : NEVER;
}

/**
 * @brief      Is there something to hurry ? Not when it has come to its end, and nothing is being written.
 */
bool TAPIsMoving(void) { return isMotor && (next != NEVER || lastPulse >= 0); }

// *******************************************************************************************
//
//                                         The files
//
// *******************************************************************************************

bool TAPInsertData(const char *name,const uint8_t *data,int count) {
    if (count > MOST) return false;
    #ifdef RUNTIME
    uint8_t *new = malloc(count + 1);
    #else
    uint8_t *new = heap_caps_malloc(count + 1,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
    if (new == NULL) return false;
    if (count > 0) memcpy(new,data,count);
    free(tape);
    tape = new;size = count;room = count + 1;
    snprintf(where,sizeof(where),"%s",name);
    TAPRewind();
    return true;
}

bool TAPInsert(const char *name) {
    if (name[0] == '\0') return TAPInsertData("",NULL,0);
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t count = FSSize(h);
    uint8_t *data = (count >= 0 && count <= MOST) ? malloc(count + 1) : NULL;
    const bool ok = data != NULL && (count == 0 || FSRead(h,data,count) == count);
    FSClose(h);
    const bool isIn = ok && TAPInsertData(name,data,count);
    free(data);
    return isIn;
}

bool TAPCreate(const char *name) {
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    return h >= 0 && FSClose(h) >= 0;
}
