// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trs80_machine.c
//      Purpose :   Memory, ports and interrupts, and running a frame
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The Z80 is built in here, with its memory and ports.
//
//      Memory is in pages of 1K. One that isn't only memory has no pointer, and is read or written the slow way : the keyboard, the
//      page with the printer's address, and most of what the Model I has instead of ports.
//
//          Model 4         Bits 0 and 1 of port $84 choose what is over the RAM :
//              0           ROM 0000-37FF, keyboard 3800, picture 3C00-3FFF (a half of it, by bit 7). The Model III has only this
//              1           The same without the ROM
//              2           Keyboard F400, picture F800-FFFF
//              3           Nothing
//
//          Bits 4 to 6 put one of the second 64K's halves where either of the first's is.
//
//      A frame is run in slices, each until something happens : a row of the picture, a byte of the disk, an edge on the tape. A
//      port that brings something nearer stops the slice, and the next is as long as it should be.
//
//      Bit 6 of port $F4 makes the Z80 wait until the disk controller wants something (1024 microseconds at most). It is how the
//      Model III and 4 keep up with double density.
//

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "trs80_module.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define PAGE            (1024)
#define PAGES           (64)
#define KEYBOARD        (0x3800)
#define VIDEO           (0x3C00)
#define KEYBOARD_HIGH   (0xF400)
#define VIDEO_HIGH      (0xF800)
#define ROM_SIZE        (0x3800)
#define TURBO_MOST      (32)
#define WAIT_MOST       (1024)                                                      // Microseconds, for the disk controller
#define MOTOR_US        (3000000)                                                   // A drive's, after it was last chosen
#define POLL_UNITS      (128)                                                       // The Model I's controller is memory, which can't stop a slice.
#define TICK_US         (25000)                                                     // The Model I's clock
#define TOP_80          (12)                                                        // Lines above the picture
#define TOP_64          (36)
#define NMI_DISK        (0x80)
#define NMI_MOTOR       (0x40)

TRSSTATE trs;
static ROMFILE *files = NULL;
static int nextModel = MODEL_4,nextBasic = BASIC_LEVEL2,nextMemory = 0;
static bool hasLowerCase = false,hasGraphics = false;
static uint8_t *readPage[PAGES],*writePage[PAGES],*codePage[PAGES];                 // NULL : the slow way. Code has always a page
static uint8_t *nothing,*nowhere;                                                   // Reads as $FF ; writes are lost
static int64_t base = 0;                                                            // The time that the Z80 was started at
static int unit = 2,nextUnit = 2;                                                   // Units in a T-state
static int rate = 1,rest = 0;                                                       // The Z80's T-states in each, with turbo
static bool turbo = false;
static int turboRate = 1;
static bool isTurboHeld = false;                                                    // At the real speed for now
static bool isWaiting = false,isNMI = false,hasDiskIRQ = false,hasTickIRQ = false;
static int64_t waitEnd = 0,motorEnd = 0,nextTick = 0;

#define IS_MODEL_1      (trs.model == MODEL_1)

static inline int _UnitsInLine(void) { return IS_MODEL_1 ? TRS_LINE_1 : TRS_LINE; }
int TRSClock(void) { return IS_MODEL_1 ? TRS_CLOCK_1 : TRS_CLOCK; }
int64_t KEEPINRAM(TRSNow)(void) { return base + ((rate == 1) ? z80.elapsed * unit : z80.elapsed * unit / rate); }
static inline int64_t _Microseconds(int64_t t) { return t * 1000 / (TRSClock() / 1000); }
static inline int64_t _Units(int64_t us) { return us * (TRSClock() / 1000) / 1000 + 1; }

// *******************************************************************************************
//
//                                          Memory
//
// *******************************************************************************************

static void KEEPINRAM(_SetPages)(int from,int to,uint8_t *read,uint8_t *write) {    // Bytes. NULL to read is the slow way for both.
    for (int a = from;a < to;a += PAGE) {
        const int p = a / PAGE,at = a - from;
        codePage[p] = (read == NULL) ? nothing : (read == nothing) ? nothing : read + at;
        readPage[p] = (read == NULL) ? NULL : codePage[p];
        writePage[p] = (read == NULL) ? NULL : (write == nowhere) ? nowhere : write + at;
    }
}

static void _SetRAM(int from,int to,uint8_t *at) { _SetPages(from,to,at,at); }

/**
 * @brief      What the Z80 sees.
 */
static void KEEPINRAM(_Map)(void) {
    const int mode = (trs.model == MODEL_4) ? trs.option & OPTION_MODE : 0;
    for (int half = 0;half < 2;half++) {
        int bank = half;
        if (trs.model == MODEL_4 && (trs.option & OPTION_PAGING) && half == ((trs.option & OPTION_LOW) ? 0 : 1)) bank = (trs.option & OPTION_SOURCE) ? 3 : 2;
        const int most = trs.memory * 1024 - bank * TRS_BANK + (IS_MODEL_1 || trs.model == MODEL_3 ? 0x4000 : 0); // (Their RAM begins at 4000.)
        const int has = (most < 0) ? 0 : (most > TRS_BANK) ? TRS_BANK : most;
        _SetRAM(half * TRS_BANK,half * TRS_BANK + has,trs.ram + bank * TRS_BANK);
        _SetPages(half * TRS_BANK + has,(half + 1) * TRS_BANK,nothing,nowhere);
    }
    if (mode == 3) return;
    if (mode == 2) {
        _SetPages(KEYBOARD_HIGH,VIDEO_HIGH,NULL,NULL);
        _SetRAM(VIDEO_HIGH,0x10000,trs.video);
        return;
    }
    if (mode == 0) {
        _SetPages(0,ROM_SIZE,trs.rom,nowhere);
        readPage[ROM_SIZE / PAGE - 1] = writePage[ROM_SIZE / PAGE - 1] = NULL;      // The printer, and the Model I's disks
    }
    _SetPages(KEYBOARD,VIDEO,NULL,NULL);
    _SetRAM(VIDEO,VIDEO + 0x400,trs.video + ((trs.model == MODEL_4 && (trs.option & OPTION_PAGE)) ? 0x400 : 0));
    if (IS_MODEL_1 && !hasLowerCase) writePage[VIDEO / PAGE] = NULL;
}

static bool _HasROM(void) { return trs.model != MODEL_4 || (trs.option & OPTION_MODE) == 0; }

uint8_t TRSPeek(uint16_t address) {
    const uint8_t *p = readPage[address / PAGE];
    if (p != NULL) return p[address % PAGE];
    return (_HasROM() && address < ROM_SIZE) ? trs.rom[address] : KEYRead(address);
}

static uint8_t _DiskRead(int reg);
static void _DiskWrite(int reg,uint8_t data);
static void _ChooseDrive(int drives,int side,bool isDouble);

/**
 * @brief      The Model I's : 37E0 is what is interrupting and, written, the drive. 37E8 the printer. 37EC-37EF the disk controller.
 */
static uint8_t _ReadIO(uint16_t address) {
    const int a = address & 0xFF;
    if (a == 0xE8 || (a == 0xE9 && !IS_MODEL_1)) return PRNStatus();
    if (!IS_MODEL_1 || a < 0xE0) return IS_MODEL_1 ? 0xFF : trs.rom[address];
    if (a >= 0xEC && a <= 0xEF) return _DiskRead(a & 3);
    if (a > 0xE3) return 0xFF;
    const uint8_t d = (hasTickIRQ ? 0x80 : 0) | (hasDiskIRQ ? 0x40 : 0) | 0x3F;
    hasTickIRQ = false;Z80SetIRQ(hasDiskIRQ);
    return d;
}

static uint8_t KEEPINRAM(_ReadSlow)(uint16_t address) {
    if (_HasROM() && address < ROM_SIZE) return (address >= 0x37E0 && address < 0x37F0) ? _ReadIO(address) : trs.rom[address];
    return KEYRead(address);
}

static void KEEPINRAM(_WriteSlow)(uint16_t address,uint8_t data) {
    if (address / PAGE == VIDEO / PAGE) {                                           // A Model I without bit 6. A gate makes it, from the others.
        trs.video[address % PAGE] = (data & 0xBF) | ((data & 0xA0) ? 0 : 0x40);
        return;
    }
    if (address >= ROM_SIZE || !_HasROM()) return;
    const int a = address - 0x3700;
    if (a == 0xE8 || (a == 0xE9 && !IS_MODEL_1)) PRNWrite(data);
    if (!IS_MODEL_1 || a < 0xE0) return;
    if (a < 0xE4) _ChooseDrive((data == 8) ? 8 : data & 7,((data & 8) && (data & 7)) ? 1 : 0,false); // Bit 3 is the fourth drive, or the side
    if (a >= 0xEC && a <= 0xEF) _DiskWrite(a & 3,data);
}

void TRSPoke(uint16_t address,uint8_t data) {
    uint8_t *p = writePage[address / PAGE];
    if (p != NULL && p != nowhere) p[address % PAGE] = data;
    if (address / PAGE == VIDEO / PAGE && p == NULL && _HasROM()) _WriteSlow(address,data);
}

// *******************************************************************************************
//
//                                        Interrupts
//
// *******************************************************************************************

/**
 * @return     BASIC's own interrupt routine (EI, RET) is there still. It never reads 37E0, so the Model I's clock would interrupt for
 *             ever, and stop a program that needs no DOS but has interrupts on, such as Trek14.
 */
static bool KEEPINRAM(_IsBasicsOwn)(void) { return trs.ram[0x4012] == 0xFB && trs.ram[0x4013] == 0xC9; }

static void KEEPINRAM(_CheckIRQ)(void) {
    if (IS_MODEL_1) Z80SetIRQ(hasDiskIRQ || (hasTickIRQ && !_IsBasicsOwn())); else Z80SetIRQ((trs.irqLatch & trs.irqMask) != 0);
}

void KEEPINRAM(TRSSetIRQ)(uint8_t which,bool on) {
    if (on) trs.irqLatch |= which; else trs.irqLatch &= ~which;
    if (!IS_MODEL_1) _CheckIRQ();
}

/**
 * @brief      The disk controller has done something, or the motor has stopped.
 */
static void KEEPINRAM(_CheckDisk)(void) {
    if (IS_MODEL_1) {
        if (trs.fdc.interrupt != hasDiskIRQ) { hasDiskIRQ = trs.fdc.interrupt;_CheckIRQ(); }
        return;
    }
    const bool is = ((trs.nmiMask & NMI_DISK) && trs.fdc.interrupt) || ((trs.nmiMask & NMI_MOTOR) && trs.fdc.isStopped);
    if (is && !isNMI) Z80NMI();
    isNMI = is;
}

static void KEEPINRAM(_RunDisk)(int64_t now) {
    trs.fdc.isStopped = now >= motorEnd;
    FDCRun(&trs.fdc,_Microseconds(now));
    _CheckDisk();
}

static uint8_t KEEPINRAM(_DiskRead)(int reg) {
    const int64_t now = TRSNow();
    _RunDisk(now);                                                                  // (Before the status is read, as that ends the interrupt.)
    const uint8_t d = FDCRead(&trs.fdc,reg,_Microseconds(now));
    _CheckDisk();
    return d;
}

static void KEEPINRAM(_DiskWrite)(int reg,uint8_t data) {
    const int64_t now = TRSNow();
    _RunDisk(now);
    FDCWrite(&trs.fdc,reg,data,_Microseconds(now));
    _CheckDisk();
    z80.stop = true;                                                                // Its next byte may be before this slice's end.
}

/**
 * @param[in]  drives  A bit for each. The first is the one
 */
static void KEEPINRAM(_ChooseDrive)(int drives,int side,bool isDouble) {
    const int64_t now = TRSNow();
    _RunDisk(now);
    for (int i = 0;i < TRS_DRIVES;i++) if (drives & (1 << i)) { trs.fdc.drive = i;break; }
    trs.fdc.side = side;trs.fdc.isSingle = !isDouble;
    motorEnd = now + _Units(MOTOR_US);
    _RunDisk(now);
}

// *******************************************************************************************
//
//                                         The ports
//
// *******************************************************************************************

static uint8_t KEEPINRAM(_ReadTape)(void) {
    TAPRun(TRSNow());
    if (IS_MODEL_1) return (trs.isLatched ? 0x80 : 0) | (trs.isWide ? 0 : 0x40) | 0x3F;
    TRSSetIRQ(IRQ_RISE | IRQ_FALL,false);
    return (trs.isLatched ? 0x80 : 0) | (trs.modem & 0x7E) | (TAPLevel() ? 1 : 0);
}

static void KEEPINRAM(_WriteTape)(uint8_t data) {
    const int64_t now = TRSNow();
    TAPRun(now);
    trs.isLatched = false;
    TAPWrite(data & 3,now);
    if (!TAPGetMotor()) AUDWrite(SOUND_TAPE,data & 3,now);
    if (IS_MODEL_1) { trs.isWide = (data & 8) != 0;TAPSetMotor((data & 4) != 0,now);z80.stop = true; }
}

static uint8_t KEEPINRAM(_In)(uint16_t port) {
    const uint8_t p = port;
    if (p == 0) return KEYReadJoystick();
    if (p >= 0xE8 && p <= 0xEB) return SERRead(p & 3);
    if (p == 0xFF) return _ReadTape();
    if (IS_MODEL_1) return 0xFF;
    if (p >= 0xFC) return _ReadTape();
    if (p >= 0xF8) return PRNStatus();
    if (p >= 0xF4) return 0xFF;
    if (p >= 0xF0) return _DiskRead(p & 3);
    if (p >= 0xEC) { TRSSetIRQ(IRQ_CLOCK,false);return 0xFF; }
    if (p >= 0xE4) { _RunDisk(TRSNow());return 0x3F | (trs.fdc.interrupt ? 0 : 0x80) | (trs.fdc.isStopped ? 0 : 0x40); }
    if (p >= 0xE0) return ~(trs.irqLatch & trs.irqMask);
    if (p >= 0x80 && p < 0x90 && trs.model == MODEL_4 && hasGraphics) return GFXRead(p & 15);
    return 0xFF;
}

static void KEEPINRAM(_Out)(uint16_t port,uint8_t data) {
    const uint8_t p = port;
    if (p >= 0xE8 && p <= 0xEB) { SERWrite(p & 3,data);return; }
    if (IS_MODEL_1) { if (p == 0xFF) _WriteTape(data);return; }
    if (p >= 0xFC) _WriteTape(data);
    else if (p >= 0xF8) PRNWrite(data);
    else if (p >= 0xF4) {
        _ChooseDrive(data & 15,(data >> 4) & 1,(data & 0x80) != 0);
        if (data & 0x40) { isWaiting = true;waitEnd = TRSNow() + _Units(WAIT_MOST);z80.stop = true; }
    }
    else if (p >= 0xF0) _DiskWrite(p & 3,data);
    else if (p >= 0xEC) {
        trs.modem = data;
        trs.isWide = (data & MODEM_WIDE) != 0;
        nextUnit = (trs.model == MODEL_4 && (data & MODEM_FAST)) ? 1 : 2;
        TAPSetMotor((data & MODEM_MOTOR) != 0,TRSNow());
        z80.stop = true;
    }
    else if (p >= 0xE4) { trs.nmiMask = data;_RunDisk(TRSNow()); }
    else if (p >= 0xE0) { trs.irqMask = data;_CheckIRQ(); }
    else if (trs.model != MODEL_4 || p < 0x80) return;
    else if (p >= 0x90 && p < 0x94) AUDWrite(SOUND_BEEPER,data & 1,TRSNow());
    else if (p >= 0x84 && p < 0x88) { trs.option = data;_Map(); }
    else if (p >= 0x88 && p < 0x8C) {                                               // The 68045's other registers were made as they have to be.
        static uint8_t chosen = 0;
        if (!(p & 1)) chosen = data & 31;
        else if (chosen == 12 || chosen == 13) trs.start[chosen - 12] = data;
    }
    else if (p < 0x90 && hasGraphics) GFXWrite(p & 15,data);
}

// *******************************************************************************************
//
//                                          The Z80
//
// *******************************************************************************************

static inline uint8_t _Read(uint16_t a) { const uint8_t *p = readPage[a / PAGE];return (p != NULL) ? p[a % PAGE] : _ReadSlow(a); }
static inline void _Write(uint16_t a,uint8_t d) { uint8_t *p = writePage[a / PAGE];if (p != NULL) p[a % PAGE] = d; else _WriteSlow(a,d); }

#define Z80_READ(a)         _Read(a)
#define Z80_FETCH(a)        (codePage[(uint16_t)(a) / PAGE][(a) % PAGE])
#define Z80_M1(a)           Z80_FETCH(a)
#define Z80_WRITE(a,d)      _Write(a,d)
#define Z80_IN(p)           _In(p)
#define Z80_OUT(p,d)        _Out(p,d)
#define Z80_NEXTREG(r,d)    ((void)(d))                                             // (There is none.)
#define Z80_RETN()          { }
#define Z80_RETI()          { }
#define Z80_IM()            { }
#define Z80_ACKNOWLEDGE()   (0xFF)                                                  // Nothing drives the bus
#define Z80_TRAPS           (0)
#define Z80_PAGES(p)        (codePage[p] - (p) * PAGE)
#define Z80_PAGE_SHIFT      (10)
#include "z80_execute.h"

#ifdef CPU_DEBUGGER
int Z80Execute(int cycles) { return DBGExecute(cycles); }

static void _DebugInfo(int line,char *buffer) {
    if (line == 0) sprintf(buffer,"84\t%02X\tEC\t%02X",trs.option,trs.modem);
    if (line == 1) sprintf(buffer,"E0\t%02X\tE4\t%02X",trs.irqMask,trs.nmiMask);
}
static void _DebugReset(void) { TRSPressReset(); }
static uint8_t _DebugPage(int page,uint16_t offset) { return trs.ram[page * 0x4000 + offset]; }
#endif

// *******************************************************************************************
//
//                                 What it is, and turning it on
//
// *******************************************************************************************

static uint8_t *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
}

bool TRSInitialise(void) {
    trs.ram = _Allocate(TRS_RAM);
    nothing = _Allocate(PAGE);nowhere = _Allocate(PAGE);
    if (trs.ram == NULL || nothing == NULL || nowhere == NULL) return false;
    memset(nothing,0xFF,PAGE);
    #ifdef CPU_DEBUGGER
    DBGSetMachine(TRSPeek,_DebugInfo,_DebugReset);
    DBGSetPages(_DebugPage,TRS_RAM / 0x4000,0);
    #endif
    return VIDInitialise();
}

static const char *modelNames[TRS_MODELS] = { "4","III","I" };
static const char *basicNames[TRS_BASICS] = { "Level II","Level II, later","Level I" };
static const int8_t needs[TRS_MODELS - 1 + TRS_BASICS][6] = {                       // Its files. The first is at 0, and the others after it
    { FILE_4,-1 },{ FILE_3A,FILE_3B,FILE_3C,-1 },
    { FILE_1A,FILE_1B,FILE_1C,-1 },{ FILE_1A_LATER,FILE_1B_LATER,FILE_1C_LATER,-1 },{ FILE_LEVEL1,-1 }
};

static const int8_t *_Needs(int model,int basic) { return needs[(model == MODEL_1) ? MODEL_1 + basic : model]; }
static int _Letters(int model) { return (model == MODEL_1) ? FILE_LETTERS_1 : FILE_LETTERS; }

void TRSSetROMs(ROMFILE *f) { files = f; }
const char *TRSModelName(int model) { return modelNames[model]; }
const char *TRSBasicName(int basic) { return basicNames[basic]; }
int TRSGetModel(void) { return nextModel; }
int TRSGetBasic(void) { return nextBasic; }
void TRSSetModel(int model) { if (model >= 0 && model < TRS_MODELS) nextModel = model; }
void TRSSetBasic(int basic) { if (basic >= 0 && basic < TRS_BASICS) nextBasic = basic; }
void TRSSetLowerCase(bool on) { hasLowerCase = on;if (trs.ram != NULL && readPage[1] != NULL) _Map(); }
bool TRSGetLowerCase(void) { return hasLowerCase; }
void TRSSetGraphics(bool on) { hasGraphics = on;GFXReset(); }
bool TRSGetGraphics(void) { return hasGraphics; }

static bool _HasFile(int n) { return files[n].data != NULL || ROMTryAgain("trs-80",&files[n]); } // (It may have been sent since.)

const char *TRSMissingROM(void) {
    for (const int8_t *n = _Needs(nextModel,nextBasic);*n >= 0;n++) if (!_HasFile(*n)) return files[*n].name;
    return _HasFile(_Letters(nextModel)) ? "" : files[_Letters(nextModel)].name;
}

static const int memories[2][4] = { { 128,64,0 },{ 48,32,16,0 } };                  // The first is what it has if it isn't said
int TRSGetMemory(void) {
    const int *m = memories[nextModel != MODEL_4];
    for (int i = 0;m[i] != 0;i++) if (m[i] == nextMemory) return nextMemory;
    return m[0];
}
void TRSSetMemory(int k) { nextMemory = k; }
int TRSNextMemory(int direction) {
    const int *m = memories[nextModel != MODEL_4];
    int count = 0,at = 0;
    for (;m[count] != 0;count++) if (m[count] == TRSGetMemory()) at = count;
    return m[(at + direction + count) % count];
}

/**
 * @brief      What the button does, but for the Z80 : every latch is cleared.
 */
static void _ResetPorts(void) {
    trs.option = trs.modem = trs.start[0] = trs.start[1] = 0;
    trs.irqMask = trs.irqLatch = trs.nmiMask = 0;
    trs.isWide = trs.isLatched = isWaiting = isNMI = hasDiskIRQ = hasTickIRQ = false;
    nextUnit = 2;
    TAPSetMotor(false,TRSNow());
    AUDReset(TRSNow());
    SERReset();GFXReset();
    DSKReset();
    motorEnd = 0;trs.fdc.isStopped = true;
    _Map();
}

/**
 * @brief      The Model I's button is an NMI, and nothing else. Its ROM starts again if there are disks.
 */
void TRSPressReset(void) {
    if (IS_MODEL_1) { Z80NMI();return; }
    _ResetPorts();
    Z80Reset();Z80SetIRQ(false);
}

void TRSReset(void) {
    DSKSave();
    trs.model = nextModel;trs.basic = nextBasic;
    trs.memory = TRSGetMemory();
    unit = nextUnit = 2;
    memset(trs.rom,0xFF,sizeof(trs.rom));
    int at = 0;
    for (const int8_t *n = _Needs(trs.model,trs.basic);*n >= 0;n++) { memcpy(trs.rom + at,files[*n].data,files[*n].size);at += files[*n].size; }
    trs.letters = files[_Letters(trs.model)].data;
    memset(trs.ram,0,TRS_RAM);
    memset(trs.video,0x20,sizeof(trs.video));
    trs.fdc.is1771 = IS_MODEL_1;
    _ResetPorts();
    nextTick = base + _Units(TICK_US);
    Z80Reset();Z80SetIRQ(false);
    VIDRedraw();
}

void TRSSetTurbo(bool on) { turbo = on;turboRate = 1; }
void TRSHoldTurbo(bool on) { isTurboHeld = on;turboRate = 1; }
bool TRSGetTurbo(void) { return turbo; }

/**
 * @brief      After a frame : change turbo's speed for what is left of the time.
 *
 * @param[in]  taken  Microseconds that the frame took
 * @param[in]  most   What it can take
 */
void TRSAdjustTurbo(int taken,int most) {
    if (KEYIsTyping()) turboRate = 1;                                               // Or keys would repeat.
    if (!turbo || isTurboHeld || KEYIsTyping() || taken <= 0) return;
    int better = turboRate * most / taken;
    if (better > turboRate + 1) better = turboRate + 1;                             // Slowly up, but straight down.
    turboRate = (better < 1) ? 1 : (better > TURBO_MOST) ? TURBO_MOST : better;
}

// *******************************************************************************************
//
//                                          A frame
//
// *******************************************************************************************

/**
 * @brief      Everything but the Z80 that happens up to now.
 */
static void KEEPINRAM(_Events)(void) {
    if (FDCNext(&trs.fdc) <= _Microseconds(base) || (base >= motorEnd) != trs.fdc.isStopped) _RunDisk(base);
    TAPRun(base);
    if (isWaiting && (trs.fdc.request || trs.fdc.interrupt || base >= waitEnd)) isWaiting = false;
    if (IS_MODEL_1 && base >= nextTick) { nextTick += _Units(TICK_US);hasTickIRQ = true;_CheckIRQ(); }
}

static int64_t KEEPINRAM(_NextEvent)(int64_t until) {
    int64_t next = TAPNext();
    if (next < until) until = next;
    if (FDCIsBusy(&trs.fdc)) {
        next = FDCNext(&trs.fdc);
        if (next < _Microseconds(until)) until = _Units(next);
    }
    if (motorEnd > base && motorEnd < until) until = motorEnd;
    if (isWaiting && waitEnd < until) until = waitEnd;
    if (IS_MODEL_1 && base < motorEnd && until > base + POLL_UNITS) until = base + POLL_UNITS;
    if (IS_MODEL_1 && nextTick < until) until = nextTick;
    return (until <= base) ? base + 1 : until;
}

/**
 * @brief      Run the Z80 until a time. It can go a little past.
 */
static void KEEPINRAM(_RunTo)(int64_t until) {
    while (base < until) {
        const int64_t next = _NextEvent(until);
        rate = (turbo && !isTurboHeld && !KEYIsTyping() && !TAPGetMotor()) ? turboRate : 1;                           // (Tapes are timed by counting instructions.)
        if (isWaiting) base = next;
        else {
            const int ran = Z80Execute(((int)(next - base) * rate + unit - 1) / unit) * unit + rest;
            base += ran / rate;rest = ran % rate;
            z80.elapsed = 0;
        }
        unit = nextUnit;
        _Events();
        #ifdef CPU_DEBUGGER
        if (!COMAppRunning()) return;
        #endif
    }
}

/**
 * @brief      A row of the picture, as it is now.
 */
static void KEEPINRAM(_SendRow)(int row,int columns) {
    TRSROW r = { .row = row };
    const int start = (trs.model == MODEL_4) ? (trs.start[0] << 8) | trs.start[1] : 0;
    const bool is80 = columns == 80;
    if (GFXIsShown() && trs.model == MODEL_4 && hasGraphics) { r.shape = SHAPE_GRAPHICS;r.version = GFXVersion(row); }
    else {
        r.shape = IS_MODEL_1 ? SHAPE_MODEL_1 : is80 ? SHAPE_80 : SHAPE_64;
        r.option = (trs.model == MODEL_4) ? trs.option & OPTION_INVERSE : 0;
        r.isOther = (trs.modem & MODEM_OTHER) != 0;
        r.isWide = trs.isWide;
        for (int i = 0;i < columns;i++) r.text[i] = trs.video[(start + row * columns + i) & (sizeof(trs.video) - 1)];
    }
    VIDRow(&r);
}

void KEEPINRAM(TRSRunFrame)(bool draw) {
    static bool isOdd = false;
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    const uint64_t before = z80.totalCycles;
    const int64_t start = base;
    static int64_t frame = 0;
    if (frame <= base - _UnitsInLine() * TRS_LINES || frame > base) frame = start;   // When this one began
    KEYUpdate();DSKUpdate();PRNUpdate();
    isOdd = !isOdd;
    if (!IS_MODEL_1 && (isOdd || unit == 1)) TRSSetIRQ(IRQ_CLOCK,true);             // 60 a second at 4MHz, or 30
    const bool isGraphic = trs.model == MODEL_4 && hasGraphics && GFXIsShown();
    const bool is80 = trs.model == MODEL_4 && ((trs.option & OPTION_80) || isGraphic);
    const int rows = is80 ? 24 : 16,height = is80 ? 10 : 12,top = is80 ? TOP_80 : TOP_64;
    for (int row = 0;row < rows;row++) {
        _RunTo(frame + (top + row * height) * _UnitsInLine());
        if (draw) _SendRow(row,is80 ? 80 : 64);
        SERUpdate();
    }
    frame += TRS_LINES * _UnitsInLine();
    _RunTo(frame);
    AUDAdvance(base);
    TRSGetStatistics()->cycles += z80.totalCycles - before;
}
