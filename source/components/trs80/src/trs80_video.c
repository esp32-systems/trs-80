// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trs80_video.c
//      Purpose :   The picture
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The machine queues each row of characters, as the beam comes to it. A task on core 1 draws it, and the PC does it at once.
//      A row the same as it was in the last frame isn't drawn. (The queue is from sam-coupe's sam_video.c.)
//
//                      Dots            A character     Shown
//          80 x 24     640 x 240       8 x 10          2 x 3, so it is all of the display
//          64 x 16     512 x 192       8 x 12          2 x 3.75 : three lines of four are 4 of the display's, and the other is 3
//          Model I     384 x 192       6 x 12          2.5 x 3.75
//
//      So every part of a graphics character is the same size as the others. Those are codes 80 to BF : six blocks, a bit for each,
//      of four lines (or two, for the lowest in 80 x 24). The Model 4 has its letters a line lower, so that they look right in
//      reverse, which bit 7 is when port $84 says so. With half the columns, the odd ones aren't shown.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "display_module.h"
#include "trs80_module.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

#define ROWS            (24)
#define TWICE           (2 * DSP_BYTES_PER_PIXEL)                                   // Bytes for a dot
#define LEFT_64         ((DSP_WIDTH - 512 * 2) / 2 * DSP_BYTES_PER_PIXEL)
#define LEFT_1          ((DSP_WIDTH - 64 * 15) / 2 * DSP_BYTES_PER_PIXEL)
#define CELL_1          (15 * DSP_BYTES_PER_PIXEL)

static volatile bool redraw = true;                                                 // The next frame, all of it
static struct { uint32_t a,b; } seen[ROWS];                                         // What is on the display : checksums
static int shape = -1;                                                              // of this shape

#define TURN(x,n)       (((x) << (n)) | ((x) >> (32 - (n))))                        // A multiply only changes the bits above it

static uint32_t four[16][TWICE];                                                    // Four dots, as words : each is two pixels
static uint8_t six[64][CELL_1 + 1];                                                 // The Model I's six
static const uint8_t twice[16] = { 0x00,0x03,0x0C,0x0F,0x30,0x33,0x3C,0x3F,0xC0,0xC3,0xCC,0xCF,0xF0,0xF3,0xFC,0xFF };
static int colour = 0;

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
}

static const struct { const char *name;uint32_t rgb; } screens[VID_COLOURS] = { { "White",0xE8ECFF },{ "Green",0x33FF66 },{ "Amber",0xFFB000 } };
int VIDGetColour(void) { return colour; }
const char *VIDColourName(int n) { return screens[n].name; }

void VIDSetColour(int n) {
    colour = (n < 0 || n >= VID_COLOURS) ? 0 : n;
    const uint32_t rgb = screens[colour].rgb;
    const uint8_t ink[3] = { rgb,rgb >> 8,rgb >> 16 };
    for (int bits = 0;bits < 64;bits++) {
        uint8_t *p = (uint8_t *)four[bits & 15];
        for (int i = 0;i < 4 * TWICE;i++) p[i] = (bits & (8 >> (i / TWICE))) ? ink[i % 3] : 0;
        for (int i = 0;i < CELL_1;i++) six[bits][i] = (bits & (32 >> (i / 3 * 2 / 5))) ? ink[i % 3] : 0; // 3 pixels, then 2
    }
    redraw = true;
}

// *******************************************************************************************
//
//                                          A row
//
// *******************************************************************************************

/**
 * @return     The dots of a line of a character : 8, or 6 for the Model I
 */
static inline uint8_t _Dots(const TRSROW *r,uint8_t c,int line) {
    const bool isModel1 = r->shape == SHAPE_MODEL_1,isInverse = (r->option & OPTION_INVERSE) && (c & 0x80);
    if (r->option & OPTION_INVERSE) c &= 0x7F;
    if ((c & 0xC0) == 0x80) {
        const int pair = c >> (line / 4 * 2);
        if (isModel1) return ((pair & 1) ? 0x38 : 0) | ((pair & 2) ? 0x07 : 0);
        return ((pair & 1) ? 0xF0 : 0) | ((pair & 2) ? 0x0F : 0);
    }
    if (isModel1) {
        c &= 0x7F;
        if (c < 0x20) c |= 0x40;                                                    // Its generator has other things there.
        return (line < 8) ? (trs.letters[c * 8 + line] & 0x1F) << 1 : 0;
    }
    if (r->isOther && c >= 0xC0) c &= 0xBF;
    const int from = (trs.model == MODEL_4) ? line - 1 : line;
    const uint8_t dots = (from >= 0 && from < 8) ? trs.letters[c * 8 + from] : 0;
    return isInverse ? ~dots : dots;
}

static inline uint8_t *_Eight(uint8_t *to,uint8_t dots) {
    memcpy(to,four[dots >> 4],4 * TWICE);memcpy(to + 4 * TWICE,four[dots & 15],4 * TWICE);
    return to + 8 * TWICE;
}

static void KEEPINRAM(_Do)(const TRSROW *r) {
    static const uint8_t pattern[4] = { 4,4,4,3 };
    const bool is10 = r->shape == SHAPE_80 || r->shape == SHAPE_GRAPHICS;
    const int columns = is10 ? 80 : 64,lines = is10 ? 10 : 12,step = r->isWide ? 2 : 1;
    const int left = is10 ? 0 : (r->shape == SHAPE_64) ? LEFT_64 : LEFT_1;
    int y = r->row * (is10 ? 30 : 45);
    for (int line = 0;line < lines;line++) {
        uint8_t *buffer = DSPRowBuffer(),*to = buffer + left;
        const uint8_t *dots = (r->shape == SHAPE_GRAPHICS) ? GFXLine(r->row * 10 + line) : NULL;
        for (int x = 0;x < columns;x += step) {
            const uint8_t d = (dots != NULL) ? dots[x] : _Dots(r,r->text[x],line);
            if (r->shape == SHAPE_MODEL_1) {
                if (r->isWide) {
                    const int wide = (twice[d >> 4] << 8) | twice[d & 15];
                    memcpy(to,six[wide >> 6],CELL_1);to += CELL_1;
                    memcpy(to,six[wide & 63],CELL_1);
                } else memcpy(to,six[d],CELL_1);
                to += CELL_1;
            } else if (r->isWide) { to = _Eight(to,twice[d >> 4]);to = _Eight(to,twice[d & 15]); }
            else to = _Eight(to,d);
        }
        const int height = is10 ? 3 : pattern[line & 3];
        DSPRowOutput(buffer,left,to - buffer - left,y,height);
        y += height;
    }
}

/**
 * @brief      Is it to be drawn ? Not if it is what is there already, which a checksum says.
 */
static bool KEEPINRAM(_IsWanted)(const TRSROW *r) {
    static bool all = false;
    if (r->row == 0) { all = redraw;redraw = false; }
    uint32_t a = 0,b = 1;
    const uint32_t *p = (const uint32_t *)r;
    for (unsigned i = 0;i < sizeof(TRSROW) / 4;i++,p++) { a = TURN(a ^ *p,13) * 0x9E3779B1u;b = TURN(b ^ *p,17) * 0x85EBCA6Bu; }
    if (!all && seen[r->row].a == a && seen[r->row].b == b) return false;
    seen[r->row].a = a;seen[r->row].b = b;
    return true;
}

// *******************************************************************************************
//
//                                          The queue
//
// *******************************************************************************************

/**
 * @brief      If the picture has become narrower, clear what was beside it.
 */
static void _Clear(const TRSROW *r) {
    if (r->row != 0) return;
    const int now = (r->shape == SHAPE_GRAPHICS) ? SHAPE_80 : r->shape;
    if (now == shape) return;
    shape = now;redraw = true;
    VIDFlush();
    DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0);DSPFlush(0,DSP_HEIGHT);
}

#ifdef RUNTIME

static bool _QueueInitialise(void) { return true; }
void VIDRow(const TRSROW *r) { _Clear(r);if (_IsWanted(r)) _Do(r); }
bool VIDReady(void) { return true; }
void VIDFlush(void) { }
void VIDFrame(void) { }

#else

#define JOBS            (64)                                                        // More than a frame, and a power of 2
#define MOST_LEFT       (8)                                                         // Of the last frame, for another to be drawn
#define WAKE_AT         (2)                                                         // Waking the task costs more than queueing.
#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

static TRSROW *jobs;
static uint32_t added = 0,taken = 0;                                                // Ever
static bool sleeping = false;
static TaskHandle_t task = NULL;

#define GET(v)      __atomic_load_n(&(v),__ATOMIC_SEQ_CST)
#define SET(v,n)    __atomic_store_n(&(v),n,__ATOMIC_SEQ_CST)

static void KEEPINRAM(_Task)(void *arg) {
    while (true) {
        while (taken != GET(added)) { _Do(&jobs[taken % JOBS]);SET(taken,taken + 1); }
        SET(sleeping,true);                                                         // None : sleep, unless one came just now
        if (taken == GET(added)) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        SET(sleeping,false);
    }
}

static void KEEPINRAM(_Wake)(void) { if (GET(sleeping)) xTaskNotifyGive(task); }

void KEEPINRAM(VIDRow)(const TRSROW *r) {
    _Clear(r);
    if (!_IsWanted(r)) return;
    if (added - GET(taken) >= JOBS) { _Wake();while (added - GET(taken) >= JOBS) { } }
    TRSROW *to = &jobs[added % JOBS];
    *to = *r;
    SET(added,added + 1);
    if (added - GET(taken) >= WAKE_AT) _Wake();
}

bool KEEPINRAM(VIDReady)(void) { return added - GET(taken) < MOST_LEFT; }

void KEEPINRAM(VIDFrame)(void) { if (GET(taken) != added) _Wake(); }

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (GET(taken) != added) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    jobs = _Allocate(JOBS * sizeof(TRSROW));
    if (jobs == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

bool VIDInitialise(void) {
    VIDSetColour(0);
    return _QueueInitialise();
}


void VIDRedraw(void) { redraw = true; }
