// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   TRS-80 Models 4, III and I emulator
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Options, on the PC :
//
//          -load <file>        A disk, a tape or a /CMD program (from the PC, not the storage), and start it
//          -0 -1 -2 -3 <path>  A disk on the storage, in that drive
//          -tape <path>        A tape on the storage
//          -model <name>       4, 3 or 1
//          -basic <name>       The Model I's : level2, later or level1
//          -memory <k>         128 or 64, or 48, 32 or 16 for the III and I
//          -lower              The Model I has small letters
//          -graphics           The Model 4 has its graphics board
//          -real               Disks and tapes take as long as they did
//          -ask                The ROM's questions aren't answered for you
//          -turbo              The Z80 as fast as it will go
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save the RAM when it closes
//          -text <file>        Save the characters on the screen when it closes
//          -samples <file>     Save the sound : 16 bits, two channels, 48000Hz
//          -debug              Start stopped, in the debugger (Scroll Lock)
//          -type <text>        Type this once it has started. \n is ENTER
//

#include "trs80.h"
#include "trs80_module.h"
#include "control_module.h"
#include "network_module.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif
#include <string.h>
#include <strings.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define REPORT_FRAMES   (500)
#define MOST_LOADED     (4 * 1024 * 1024)

static ROMFILE roms[TRS_FILES + 1] = {                                              // In trs80_module.h's order. Only those of the model that is chosen
    { "trs80m4.rom",0x3800,true },{ "8041364.u104",0x2000,true },{ "8040332.u105",0x1000,true },{ "8040316c.u106",0x800,true }, // have to be there.
    { "8044316a.u36",0x800,true },
    { "rom-a.z1",0x1000,true },{ "rom-b.z2",0x1000,true },{ "rom-c.z3",0x1000,true },
    { "rom-a_alt.z1",0x1000,true },{ "rom-b_alt.z2",0x1000,true },{ "rom-c_alt.z3",0x1000,true },
    { "level1.rom",0x1000,true },{ "mcm6670p.z29",0x400,true },{ NULL }
};

static int speed = -1;
static bool isModelAsked = false;                                                   // With -model
static FILE *samples = NULL;                                                        // -samples
static uint32_t framesWanted = 0;
static const char *pictureFile = NULL,*dumpFile = NULL,*textFile = NULL;
static const char *typeText = NULL,*loadFile = NULL;

static int _Find(const char *value,const char *names) {                             // Which of these (one after another) it is
    int n = 0;
    for (;*names != '\0';names += strlen(names) + 1,n++) if (strcasecmp(value,names) == 0) return n;
    LOG("There is no %s",value);
    return -1;
}

static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        if (strcmp(option,"-turbo") == 0) TRSSetTurbo(true);
        if (strcmp(option,"-lower") == 0) TRSSetLowerCase(true);
        if (strcmp(option,"-graphics") == 0) TRSSetGraphics(true);
        if (strcmp(option,"-real") == 0) TRSSetFastLoad(false);
        if (strcmp(option,"-ask") == 0) INPSetAnswers(false);
        if (value == NULL) continue;
        if (strcmp(option,"-model") == 0) { TRSSetModel(_Find(value,"4\0""3\0""1\0"));isModelAsked = true; }
        if (strcmp(option,"-basic") == 0) TRSSetBasic(_Find(value,"level2\0later\0level1\0"));
        if (strcmp(option,"-memory") == 0) TRSSetMemory(atoi(value));
        if (strcmp(option,"-speed") == 0) speed = atoi(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-text") == 0) textFile = value;
        if (strcmp(option,"-type") == 0) typeText = value;
        if (strcmp(option,"-load") == 0) loadFile = value;
        if (strcmp(option,"-tape") == 0 && !TAPInsert(value)) LOG("%s can't be used as a tape",value);
        if (option[0] == '-' && option[1] >= '0' && option[1] <= '3' && option[2] == '\0' && !DSKInsert(option[1] - '0',value)) LOG("%s can't be used as a disk",value);
        if (strcmp(option,"-samples") == 0) samples = fopen(value,"wb");
    }
}

/**
 * @brief      -load : a disk, a tape or a program, from the PC.
 */
static bool _Load(void) {
    FILE *f = fopen(loadFile,"rb");
    uint8_t *data = (f == NULL) ? NULL : malloc(MOST_LOADED);
    const int size = (data == NULL) ? 0 : (int)fread(data,1,MOST_LOADED,f);
    if (f != NULL) fclose(f);
    const char *name = strrchr(loadFile,'/');
    char where[FS_MAXFILENAMESIZE+1];
    snprintf(where,sizeof(where),"/%s",(name == NULL) ? loadFile : name + 1);
    const bool ok = size != 0 && INPStart(where,data,size);
    free(data);
    if (!ok) LOG("%s can't be loaded",loadFile);
    return ok;
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    VIDRedraw();TRSRunFrame(true);
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    fwrite(trs.ram,1,TRS_RAM,f);
    return fclose(f) == 0;
}

/**
 * @brief      -text : a line for each row. What isn't a letter, a digit or the like is a dot.
 */
static bool _SaveText(void) {
    FILE *f = fopen(textFile,"wb");
    if (f == NULL) { LOG("Can't write %s",textFile);return false; }
    const int columns = (trs.model == MODEL_4 && (trs.option & OPTION_80)) ? 80 : 64,rows = (columns == 80) ? 24 : 16;
    for (int i = 0;i < rows * columns;i++) {
        const uint8_t c = trs.video[i];
        fputc((c >= 0x20 && c < 0x7F) ? c : (c < 0x20) ? c + 0x40 : '.',f);         // (The Model I has its capitals there.)
        if (i % columns == columns - 1) fputc('\n',f);
    }
    return fclose(f) == 0;
}

/**
 * @brief      Only the ROMs of the model that is chosen have to be there. Without them use another, unless this one was asked for.
 *             If there are none, wait for them.
 */
static bool _CheckROMs(void) {
    if (TRSMissingROM()[0] == '\0') return true;
    const int was = TRSGetModel();
    for (int i = 0;i < TRS_MODELS && !isModelAsked;i++) { TRSSetModel(i);if (TRSMissingROM()[0] == '\0') return true; }
    TRSSetModel(was);
    for (int i = 0;i < TRS_FILES;i++) {
        const char *missing = TRSMissingROM();
        for (int n = 0;n < TRS_FILES;n++) if (missing[0] != '\0' && strcmp(roms[n].name,missing) == 0) {
            static uint8_t none;
            roms[n].isOptional = false;roms[n].data = &none;                        // (So that it finds the next)
        }
    }
    for (int n = 0;n < TRS_FILES;n++) if (!roms[n].isOptional) roms[n].data = NULL;
    CTLSetWaiting(true);
    if (!ROMLoad("trs-80",roms,CTLUpdate)) return false;
    CTLSetWaiting(false);
    return true;
}

/**
 * @brief      -samples : a frame's.
 */
static void _SaveSamples(void) {
    static int16_t buffer[2 * 1000];
    static uint32_t part = 0;
    part += (uint32_t)SNDGetSampleFrequency() * (TRS_FRAME_US / 8);
    const int count = part / 125000;
    part %= 125000;
    AUDFill(buffer,count);
    fwrite(buffer,4,count,samples);
}

int MAINPROGRAM(void) {
    STGInitialise();
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    if (!TRSInitialise()) { LOG("Not enough memory");return 1; }
    if (!ROMLoad("trs-80",roms,CTLUpdate)) return 1;
    TRSSetROMs(roms);
    const bool hasSound = AUDInitialise(SNDGetSampleFrequency());
    INPInitialise();
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);
    #endif
    SETSetVolume(SETGetVolume());
    SETLoad();
    _Options();
    if (hasSound && samples == NULL) SNDSetSource(AUDFill);
    if (!_CheckROMs()) return 1;
    INPRestart();
    if (loadFile != NULL && !_Load()) return 1;
    if (typeText != NULL) INPTypeWhenReady(typeText);
    if (speed >= 0) TRSSetSpeed(speed);
    LOG("TRS-80 started");
    TRSSTATISTICS *s = TRSGetStatistics(),last = *s;
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        bool enough = false;
        CTLUpdate();
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (TRSUpdate()) {
            INPFrame();
            if (samples != NULL) _SaveSamples();
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (s->frames % REPORT_FRAMES == 0 && framesWanted == 0) {
                LOG("%d%% busy, %d of %d drawn, %dus out of step",
                    (int)((s->busy - last.busy) * 100 / ((uint64_t)REPORT_FRAMES * TRS_FRAME_US)),
                    (int)(s->drawn - last.drawn),REPORT_FRAMES,s->outOfStep);
                last = *s;
            }
            if (enough || !TRSIsFlatOut() || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        if (enough) break;
        COMUpdate();
    }
    TAPSetMotor(false,TRSNow());DSKSave();PRNSave();
    if (samples != NULL) fclose(samples);
    if (pictureFile != NULL && !_SavePicture()) return 1;
    if (textFile != NULL && !_SaveText()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
