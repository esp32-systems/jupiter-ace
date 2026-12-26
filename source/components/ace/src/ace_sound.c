// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ace_sound.c
//      Purpose :   The speaker, and the AY-3-8910
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The machine puts what happens in a queue, with the time of each, and the sound's own task does it that much later. (The queue
//      is from mz-700's mz_sound.c.)
//

#include <stdlib.h>
#include "common_module.h"
#include "ace_module.h"
#include "ay8910_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define EVENTS          (8192)                                                      // A power of 2
#define BEHIND_MS       (36)                                                        // More than a frame and a block
#define MOST_MS         (120)                                                       // Any more, and miss some out
#define LEVEL           (7000.0f)
#define PSG_LEVEL       (0.9f)
#define PSG_DIVIDE      (2)                                                         // Its clock is half of the Z80's. (It was a resistor and a capacitor.)

typedef struct { uint32_t time;uint8_t what,data; } EVENT;

static EVENT *events;
static uint32_t in = 0,out = 0;
static uint32_t machineTime = 0;                                                    // How far the machine has got
static uint32_t playTime = 0;                                                       // How far the sound has
static float playPart = 0.0f;                                                       // and part of a T-state
static int rate = 48000;
static float level = 0.0f;

#define GET(v)          __atomic_load_n(&(v),__ATOMIC_ACQUIRE)
#define SET(v,n)        __atomic_store_n(&(v),n,__ATOMIC_RELEASE)

bool AUDInitialise(int sampleRate) {
    #ifdef RUNTIME
    events = malloc(sizeof(EVENT) * EVENTS);
    #else
    events = heap_caps_malloc(sizeof(EVENT) * EVENTS,MALLOC_CAP_SPIRAM);
    #endif
    rate = sampleRate;
    AYReset();
    return events != NULL;
}

void KEEPINRAM(AUDWrite)(int what,uint32_t data,int64_t now) {
    static uint32_t speaker = 2;
    if (what == SOUND_LEVEL) { if (data == speaker) return; speaker = data; }       // (Each look at the keys moves it to where it is.)
    if (events == NULL || in - GET(out) >= EVENTS) return;                          // (Full : it is running flat out.)
    events[in % EVENTS] = (EVENT){ (uint32_t)now,what,data };
    SET(in,in + 1);
}

void KEEPINRAM(AUDAdvance)(int64_t now) { SET(machineTime,(uint32_t)now); }

static void _Do(const EVENT *e) {
    if (e->what == SOUND_LEVEL) level = e->data ? LEVEL : 0.0f;
    else if (e->what == SOUND_RESET) AYReset();
    else { AYSelect(e->what - SOUND_PSG);AYWrite(e->data); }
}

static float KEEPINRAM(_Run)(uint32_t cycles) { return (level + AYRun(cycles) * PSG_LEVEL) * cycles; }

static float KEEPINRAM(_Sample)(uint32_t until) {
    float sum = 0.0f;
    const uint32_t from = playTime;
    while (out != GET(in)) {
        const EVENT *e = &events[out % EVENTS];
        if ((int32_t)(e->time - until) > 0) break;
        if ((int32_t)(e->time - playTime) > 0) { sum += _Run(e->time - playTime);playTime = e->time; }
        _Do(e);
        SET(out,out + 1);
    }
    if (until != playTime) sum += _Run(until - playTime);
    playTime = until;
    return (until == from) ? 0.0f : sum / (until - from);
}

void AUDFill(int16_t *stereo,int frames) {
    static float average = 0.0f,steady = 0.0f;
    const uint32_t now = GET(machineTime);
    const float usual = (float)MCH_CLOCK * BEHIND_MS / 1000;
    int32_t behind = (int32_t)(now - playTime);
    if (behind > MCH_CLOCK / 1000 * MOST_MS || behind < 0 || average == 0.0f) {     // Faster than real, or restarted
        playTime = now - (uint32_t)usual;
        while (out != GET(in) && (int32_t)(events[out % EVENTS].time - playTime) <= 0) { _Do(&events[out % EVENTS]);SET(out,out + 1); }
        behind = usual;average = usual;
    }
    average += ((float)behind - average) * 0.02f;
    float change = (average - usual) * (0.015f / (usual / 2));
    change = (change > 0.015f) ? 0.015f : (change < -0.015f) ? -0.015f : change;
    const float step = (float)MCH_CLOCK / rate * (1.0f + change);
    for (;frames > 0;frames--) {
        playPart += step;
        const uint32_t cycles = playPart;
        playPart -= cycles;
        const bool isRunning = (int32_t)(now - playTime) > (int32_t)cycles;         // (Stopped : the same goes on.)
        const float y = isRunning ? _Sample(playTime + cycles) : _Run(cycles) / cycles;
        steady += (y - steady) * 0.002f;                                            // Nothing below about 15Hz
        const float s = y - steady;
        const int16_t v = (s > 32000.0f) ? 32000 : (s < -32000.0f) ? -32000 : s;
        *stereo++ = v;*stereo++ = v;
    }
}
