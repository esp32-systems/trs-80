// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trs80_sound.c
//      Purpose :   The beeper, and the tape output that is used as one
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      What the Z80 writes is queued with its time. Core 1 makes the samples, a little behind. (From sam-coupe's sam_sound.c.)
//
//      There are two things to hear : the Model 4's port $90, which is one bit, and what goes to the tape, which has three levels.
//      Many programs for all of the models play through that, to an amplifier. It isn't heard while the tape's motor is on.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "trs80_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define EVENTS          (8192)                                                      // A power of 2
#define PLAY_BEHIND     (TRS_CLOCK / 1000 * 36)                                     // Units. More than a frame and a block
#define PLAY_MOST       (TRS_CLOCK / 1000 * 120)                                    // Any more, and miss some out
#define BEEPER_LEVEL    (5000.0f)
#define TAPE_LEVEL      (4000.0f)

typedef struct { uint32_t time;uint8_t what,data; } EVENT;

static EVENT *events;
static uint32_t in = 0,out = 0;
static uint32_t machineTime = 0;                                                    // How far the machine has got
static uint32_t playTime = 0,playPart = 0;                                          // How far the sound has, and 65536ths
static int rate;                                                                    // Samples a second

static float beeper = 0.0f,tape = 0.0f,steady = 0.0f;

#define GET(v)          __atomic_load_n(&(v),__ATOMIC_ACQUIRE)
#define SET(v,n)        __atomic_store_n(&(v),n,__ATOMIC_RELEASE)

bool AUDInitialise(int sampleRate) {
    #ifdef RUNTIME
    events = malloc(sizeof(EVENT) * EVENTS);
    #else
    events = heap_caps_malloc(sizeof(EVENT) * EVENTS,MALLOC_CAP_SPIRAM);
    #endif
    rate = sampleRate;
    return events != NULL;
}

void KEEPINRAM(AUDWrite)(int what,uint8_t data,int64_t now) {
    if (events == NULL || in - GET(out) >= EVENTS) return;                          // (Full : it is running flat out.)
    events[in % EVENTS] = (EVENT){ (uint32_t)now,what,data };
    SET(in,in + 1);
}

void KEEPINRAM(AUDAdvance)(int64_t now) { SET(machineTime,(uint32_t)now); }
void AUDReset(int64_t now) { AUDWrite(SOUND_BEEPER,0,now);AUDWrite(SOUND_TAPE,0,now); }

static void KEEPINRAM(_Do)(const EVENT *e) {
    static const float levels[4] = { 0.0f,TAPE_LEVEL,-TAPE_LEVEL,0.0f };
    if (e->what == SOUND_BEEPER) beeper = e->data ? BEEPER_LEVEL : 0.0f; else tape = levels[e->data & 3];
}


/**
 * @brief      Do what was written until a time.
 *
 * @return     How high it is, on average
 */
static float KEEPINRAM(_Run)(uint32_t until) {
    const uint32_t length = until - playTime;
    float sum = 0.0f;
    while (out != GET(in)) {
        const EVENT *e = &events[out % EVENTS];
        if ((int32_t)(e->time - until) > 0) break;
        if ((int32_t)(e->time - playTime) > 0) { sum += (beeper + tape) * (e->time - playTime);playTime = e->time; }
        _Do(e);
        SET(out,out + 1);
    }
    sum += (beeper + tape) * (until - playTime);
    playTime = until;
    return (length == 0) ? beeper + tape : sum / length;
}

static int16_t KEEPINRAM(_Limit)(float y) {
    steady += (y - steady) * 0.0005f;                                               // Nothing below about 4Hz
    const float x = y - steady;
    return (x > 32767.0f) ? 32767 : (x < -32768.0f) ? -32768 : (int16_t)x;
}

static void KEEPINRAM(_Make)(int16_t *stereo,int frames,uint32_t step,uint32_t now) {
    for (;frames > 0;frames--) {
        playPart += step;
        const uint32_t cycles = playPart >> 16;
        playPart &= 0xFFFF;
        const bool isRunning = (int32_t)(now - playTime) > (int32_t)cycles;         // (Stopped : the same goes on.)
        const float level = isRunning ? _Run(playTime + cycles) : beeper + tape;
        stereo[0] = stereo[1] = _Limit(level);stereo += 2;
    }
}

void AUDFill(int16_t *stereo,int frames) {
    static float average = PLAY_BEHIND;
    const float perSample = 65536.0f * TRSClock() / rate;                           // (The Model I's clock is another.)
    const uint32_t now = GET(machineTime);
    int32_t behind = (int32_t)(now - playTime);
    if (behind > PLAY_MOST || behind < 0) {                                         // Faster than real, or restarted
        _Run(now - PLAY_BEHIND);
        behind = PLAY_BEHIND;average = PLAY_BEHIND;
    }
    average += ((float)behind - average) * 0.02f;
    float change = (average - PLAY_BEHIND) * (0.015f / (PLAY_BEHIND / 2));
    change = (change > 0.015f) ? 0.015f : (change < -0.015f) ? -0.015f : change;
    _Make(stereo,frames,(uint32_t)(perSample * (1.0f + change)),now);
}
