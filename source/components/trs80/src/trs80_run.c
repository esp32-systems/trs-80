// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trs80_run.c
//      Purpose :   Running it in real time, or faster.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdlib.h>
#include "storage_module.h"
#include "common_module.h"
#include "sound_module.h"
#include "display_module.h"
#include "trs80_module.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

#define TURBO_PERCENT   (95)                                                        // Of a frame, for turbo. The rest is USB and so on
#define SEEN_US         (16000)                                                     // Faster than real : drawn this often,
#define LATE_US         (40000)                                                     // and when late, this often

static int wanted = 1;
static bool isFastLoad = true;
static bool paused = false,drawNext = false;
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static uint64_t startTime = 0;                                                      // The next is due at the start,
static int64_t startClock = 0;                                                      // and as long after as the machine's clock is after this
static TRSSTATISTICS statistics;

/**
 * @brief      Keep in step with the display, if its frames are as long as the machine's (or nearly) : each is begun a
 *             little before the display gets to it. Drawing is quicker than that is shown, and later than the one
 *             before, so a picture is never seen half drawn.
 */
#define BEFORE_US       (1800)                                                      // Before the display's sync
#define NEARLY_US       (100)                                                       // How different they can be
#define NUDGE_US        (100)                                                       // The most a frame is moved

static void _KeepInStep(uint64_t due,uint32_t frameTime) {
    uint64_t sync;
    uint32_t period;
    statistics.outOfStep = -1;
    if (wanted != 1 || !DSPGetSync(&sync,&period) || abs((int)period - (int)frameTime) > NEARLY_US) return;
    int late = (int)((int64_t)(due - sync) % (int)period) + BEFORE_US;              // How long after the ideal time
    late %= (int)period;
    if (late > (int)period / 2) late -= period;
    if (late < -(int)period / 2) late += period;
    statistics.outOfStep = abs(late);
    int move = -late / 8;
    if (move > NUDGE_US) move = NUDGE_US;
    if (move < -NUDGE_US) move = -NUDGE_US;
    if (move == 0) move = -late;
    startTime += move;
}

static void _StartAgain(void) { startTime = COMClockMicroseconds();startClock = TRSNow(); }

void TRSSetSpeed(int times) {
    wanted = (times < 0) ? 0 : (times > TRS_MAX_SPEED) ? TRS_MAX_SPEED : times;
    _StartAgain();
}
int TRSGetSpeed(void) { return wanted; }
void TRSSetFastLoad(bool on) { isFastLoad = on; }
bool TRSGetFastLoad(void) { return isFastLoad; }
static bool _IsLoading(void) { return DSKIsBusy() || TAPIsMoving(); }
bool TRSIsFlatOut(void) { return wanted == 0 || (isFastLoad && _IsLoading()); }

void TRSPause(bool on) { paused = on;framesLeft = 0;_StartAgain(); }
bool TRSIsPaused(void) { return paused; }
void TRSRunFrames(uint32_t frames) { TRSPause(true);framesLeft = frames; }
uint32_t TRSFramesLeft(void) { return framesLeft; }
void TRSDrawNextFrame(void) { drawNext = true;VIDRedraw(); }
TRSSTATISTICS *KEEPINRAM(TRSGetStatistics)(void) { return &statistics; }

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 */
bool TRSUpdate(void) {
    static uint64_t lastDrawn = 0;
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    const uint32_t frameTime = TRS_FRAME_US;
    bool draw = true;
    const int speed = TRSIsFlatOut() ? 0 : wanted;
    static int was = 1;
    static int clock = 0;                                                           // (Another model has another.)
    if (speed != was || clock != TRSClock()) { was = speed;clock = TRSClock();_StartAgain(); }
    if (speed != 0) {
        uint64_t due = startTime + (TRSNow() - startClock) * 1000000 / TRSClock() / speed;
        if (now < due) return false;
        if (now - due > frameTime * 10) { _StartAgain();due = now; }                // Far too late : start again from here.
        _KeepInStep(due,frameTime);
        draw = now - due < frameTime || now - lastDrawn >= LATE_US;
    }
    if (speed != 1) draw = now - lastDrawn >= SEEN_US;
    if (!VIDReady()) draw = false;                                                  // The machine never waits for the picture.
    if (drawNext) { drawNext = false;draw = true; }
    #ifdef CPU_DEBUGGER
    static bool wasShowing = false;                                                 // Don't draw over its screen.
    const bool isShowing = DBGIsShowing();
    if (isShowing) draw = false; else if (wasShowing) VIDRedraw();
    wasShowing = isShowing;
    #endif
    if (draw) { lastDrawn = now;statistics.drawn++; }
    TRSRunFrame(draw);
    if (_IsLoading()) STGLoading();                                                  // Flash the LED
    VIDFrame();
    statistics.frames++;
    const int taken = COMClockMicroseconds() - now;
    statistics.busy += taken;
    if (speed != 0) TRSAdjustTurbo(taken,(int)frameTime / speed * TURBO_PERCENT / 100);
    if (framesLeft != 0) framesLeft--;
    return true;
}
