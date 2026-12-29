// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, gamepads, and starting things
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Escape     Turn it off and on
//      Ctrl-F12        Turbo
//
//      When it is turned on, a TRS-80 with disk drives waits for a disk, unless BREAK is held. Then its ROM asks how fast tapes are
//      ("Cass ?") and how much memory BASIC can have. So with no disk in drive 0, BREAK is held, and the questions are
//      answered. They are seen by looking for them on the screen.
//
//      A tape is loaded by typing what a person would, and waiting for the motor to stop.
//

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "trs80.h"
#include "trs80_module.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

#define CTRL            (0x11)                                                      // Either
#define DISK_FRAMES     (720)                                                       // A DOS has started by now.
#define BREAK_FRAMES    ((trs.model == MODEL_1) ? 6 : 3)                            // It has looked for it by now, but not asked anything.
#define DEAD            (64)                                                        // A stick this near its middle is there
#define MOST_PROGRAM    (4 * 1024 * 1024)

enum { STARTING,ASKED_SPEED,ASKED_MEMORY,READY };                                   // Where the ROM has got to
enum { TAPE_NONE,TAPE_WAIT,TAPE_MOTOR,TAPE_LOADING };                               // and loading a tape

static volatile bool resetWanted = false,turboWanted = false;
static char *toType = NULL;
static uint8_t *program = NULL;                                                     // A /CMD file, to be started
static int programSize = 0;
static int stage = STARTING,frames = 0,tapeStage = TAPE_NONE;
static const char *afterTape = "";
static bool hasAnswers = true;

void INPSetAnswers(bool on) { hasAnswers = on; }
bool INPGetAnswers(void) { return hasAnswers; }

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (!isDown || MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    DBGKeyPressed(code);
    #endif
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
    if (code == KEY_F12 && (modifiers & CTRL)) turboWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

// *******************************************************************************************
//
//                                         Starting it
//
// *******************************************************************************************

void INPTypeWhenReady(const char *text) {
    free(toType);
    toType = strdup(text);
    char *to = toType;
    for (const char *p = text;*p != '\0' && toType != NULL;p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    if (toType != NULL) *to = '\0';
}

/**
 * @param[in]  isTape  Load the tape that is in. Then any disk is passed over, as it is when BREAK is held.
 */
static void _Restart(bool isTape) {
    free(toType);toType = NULL;
    free(program);program = NULL;
    stage = STARTING;frames = 0;tapeStage = isTape ? TAPE_WAIT : TAPE_NONE;
    TRSReset();
    KEYIgnoreDown();
    const bool isAnswered = isTape || (hasAnswers && DSKWhere(0)[0] == '\0');
    KEYHoldBreak(isAnswered && !(trs.model == MODEL_1 && trs.basic == BASIC_LEVEL1));
    TRSHoldTurbo(isAnswered);                                                       // BREAK is held for a number of frames.
}

void INPRestart(void) { _Restart(false); }
void INPStartTape(void) { TAPRewind();_Restart(true); }

static bool _IsType(const char *name,const char *type) {                            // It ends with .xxx or /xxx
    const int length = strlen(name);
    return length > 4 && (name[length - 4] == '.' || name[length - 4] == '/') && strcasecmp(name + length - 3,type) == 0;
}

bool INPStart(const char *name,const uint8_t *data,int size) {
    if (_IsType(name,"cas")) { if (!TAPInsertData(name,data,size)) return false;INPStartTape();return true; }
    if (_IsType(name,"cmd")) {
        DSKInsert(0,"");                                                            // (Or it would be started)
        INPRestart();
        program = malloc(size);programSize = size;
        if (program != NULL) memcpy(program,data,size);
        return program != NULL;
    }
    if (!DSKInsertData(0,name,data,size)) return false;
    INPRestart();
    return true;
}

bool INPStartFile(const char *name) {
    const int32_t h = FSOpenMode((char *)name,FSMODE_READ);
    const int32_t size = (h < 0) ? 0 : FSSize(h);
    uint8_t *data = (size > 0 && size <= MOST_PROGRAM) ? malloc(size) : NULL;
    const bool ok = data != NULL && FSRead(h,data,size) == size && INPStart(name,data,size);
    if (h >= 0) FSClose(h);
    free(data);
    return ok;
}

/**
 * @brief      Is this on the screen ? Capitals and small letters are the same (and the Model I's are lower still).
 */
static bool _IsShown(const char *text) {
    const int length = strlen(text);
    for (int i = 0;i + length <= 0x400;i++) {
        int n = 0;
        while (n < length && ((trs.video[i + n] ^ text[n]) & ((text[n] >= '@') ? 0x1F : 0x3F)) == 0) n++;
        if (n == length) return true;
    }
    return false;
}

/**
 * @brief      What the tape has first says how it is loaded.
 */
static void _LoadTape(void) {
    static char text[32];
    char name[8];
    const int kind = TAPLook(name);
    if (kind == 0x55) { snprintf(text,sizeof(text),"SYSTEM\n%s\n",name);afterTape = "/\n"; } else { strcpy(text,"CLOAD\n");afterTape = "RUN\n"; }
    KEYType(text);
    tapeStage = TAPE_MOTOR;
}

static void _Tape(void) {
    static int quiet = 0;
    if (tapeStage == TAPE_MOTOR && TAPGetMotor()) { tapeStage = TAPE_LOADING;quiet = 0; }
    if (tapeStage != TAPE_LOADING) return;
    quiet = TAPGetMotor() ? 0 : quiet + 1;
    if (quiet == 30) { KEYType(afterTape);tapeStage = TAPE_NONE; }
}

void INPFrame(void) {
    static int wait = 0;
    const bool isTape = tapeStage == TAPE_WAIT,isAnswering = hasAnswers || isTape;
    frames++;
    if (stage == READY) {
        _Tape();
        if (wait > 0 && --wait > 0) return;
        if (toType != NULL && !KEYIsTyping() && tapeStage == TAPE_NONE) { KEYType(toType);free(toType);toType = NULL; }
        return;
    }
    if (frames == BREAK_FRAMES) KEYHoldBreak(false);
    if (KEYIsTyping() || frames % 6 != 0) return;
    if (stage == STARTING && _IsShown("CASS")) {
        KEYHoldBreak(false);
        if (isAnswering) KEYType((TAPWhere()[0] != '\0' && !TAPIsFast()) ? "L" : "\n"); // (It is one key.)
        stage = ASKED_SPEED;
    } else if (stage < ASKED_MEMORY && (_IsShown("MEMORY SIZE") || _IsShown("MEM SIZE"))) {
        KEYHoldBreak(false);
        if (isAnswering) KEYType("\n");
        stage = ASKED_MEMORY;
    } else if (_IsShown("READY") || (!isTape && DSKWhere(0)[0] != '\0' && frames > DISK_FRAMES)) {
        KEYHoldBreak(false);
        stage = READY;wait = 10;
        TRSHoldTurbo(false);
        if (program != NULL) { if (!PRGLoadData(program,programSize)) LOG("It isn't a program");free(program);program = NULL; }
        if (tapeStage == TAPE_WAIT) _LoadTape();
    }
}

void INPUpdate(void) {
    const HIDGAMEPAD *p = HIDReadGamepad(0);
    uint8_t bits = 0;
    if (p != NULL && p->connected) {
        const int x = (p->dx != 0) ? p->dx * 128 : p->lx,y = (p->dy != 0) ? p->dy * 128 : p->ly;
        bits = ((x < -DEAD) ? JOY_LEFT : 0) | ((x > DEAD) ? JOY_RIGHT : 0) | ((y < -DEAD) ? JOY_UP : 0) | ((y > DEAD) ? JOY_DOWN : 0) |
               ((p->a || p->b || p->x || p->y) ? JOY_BUTTON : 0);
    }
    KEYSetJoystick(bits);
    if (turboWanted) { turboWanted = false;TRSSetTurbo(!TRSGetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
