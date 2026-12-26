// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ay8910.c
//      Purpose :   AY-3-8910 Programmable Sound Generator
//      Date :      12th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Written from the AY-3-8910/8912 data manual (General Instrument).
//
//      Registers : 0-5     Tone periods A, B, C (12 bits : low byte, then 4 bits)
//                  6       Noise period (5 bits)
//                  7       Mixer : bits 0-2 tone off (A, B, C), 3-5 noise off ; bits 6, 7
//                          ports A, B are outputs
//                  8-10    Amplitude A, B, C : bits 0-3 the level, bit 4 use the envelope
//                  11-12   Envelope period (16 bits)
//                  13      Envelope shape : CONTINUE (3), ATTACK (2), ALTERNATE (1), HOLD (0) ;
//                          writing it starts the envelope again
//                  14-15   I/O ports A and B (see ace_machine.c)
//
//      The chip's clock is divided by 8 for the tone counters (each flips its square wave
//      after 'period' of these, so a tone is clock / (16 x period)), by 16 for the noise (a
//      17 bit shift register) and by 16 for the envelope's steps (so a cycle of 16 steps is
//      256 x period clocks). It is run on in steps of clock / 8, and the three channels are joined into one.
//
//      AYRun() is called by ace_sound.c, for each sample. (This is nabu's, but for that.)
//

#include "ay8910_module.h"
#include <string.h>

static uint8_t regs[16];
static uint8_t selected;
static int toneCount[3],toneOutput[3];
static int noiseCount,noiseShift,noiseOutput;
static int envelopeCount,envelopeStep,envelopeLevel;
static bool envelopeHolding;
static int subStep;                                                                 // Clock / 8 steps : the noise and
                                                                                    // envelope move every other one.

//
//      The 16 levels (they are logarithmic, about 3dB apart), out of 10000.
//
static const int16_t levels[16] = {
    0,137,205,291,423,618,847,1369,1691,2647,3527,4499,5704,6873,8482,10000
};

#define MAX_LEVEL       (10000)
#define OUTPUT_SCALE    (32000 / 3)                                                 // Three channels at the top level

void AYReset(void) {
    memset(regs,0,sizeof(regs));
    selected = 0;
    memset(toneCount,0,sizeof(toneCount));memset(toneOutput,0,sizeof(toneOutput));
    noiseCount = 0;noiseShift = 1;noiseOutput = 0;
    envelopeCount = 0;envelopeStep = 0;envelopeLevel = 0;envelopeHolding = false;
    subStep = 0;
}

void AYSelect(uint8_t reg) { selected = reg & 0x0F; }
uint8_t AYSelected(void) { return selected; }
uint8_t AYGetRegister(int reg) { return regs[reg & 15]; }

/**
 * @brief      The envelope's level for its step and shape (0-15).
 */
static void _EnvelopeLevel(void) {
    uint8_t shape = regs[13];
    bool attack = (shape & 0x04) != 0;
    if (envelopeHolding) return;
    envelopeLevel = attack ? envelopeStep : 15 - envelopeStep;
}

/**
 * @brief      The envelope's next step : at the end of a cycle, what the shape says.
 */
static void _EnvelopeNext(void) {
    if (envelopeHolding) return;
    if (++envelopeStep < 16) { _EnvelopeLevel();return; }
    uint8_t shape = regs[13];
    if ((shape & 0x08) == 0) {                                                      // Not CONTINUE : 0 and stay there.
        envelopeLevel = 0;envelopeHolding = true;return;
    }
    if (shape & 0x01) {                                                             // HOLD : stay at the end
        envelopeLevel = ((shape & 0x04) != 0) ^ ((shape & 0x02) != 0) ? 15 : 0;    // (the other end if ALTERNATE).
        envelopeHolding = true;return;
    }
    envelopeStep = 0;
    if (shape & 0x02) regs[13] ^= 0x04;                                             // ALTERNATE : the other direction.
    _EnvelopeLevel();
}

void AYWrite(uint8_t data) {
    static const uint8_t masks[16] = { 0xFF,0x0F,0xFF,0x0F,0xFF,0x0F,0x1F,0xFF,0x1F,0x1F,0x1F,0xFF,0xFF,0x0F,0xFF,0xFF };
    regs[selected] = data & masks[selected];
    if (selected == 13) {                                                           // Start the envelope again.
        envelopeStep = 0;envelopeCount = 0;envelopeHolding = false;
        _EnvelopeLevel();
    }
}

uint8_t AYRead(void) {
    return regs[selected];
}

/**
 * @brief      One step (clock / 8) : the tone counters, and every other step the noise
 *             and the envelope. Returns the output, the three channels added.
 */
static inline int _Step(void) {
    for (int c = 0;c < 3;c++) {
        int period = regs[c * 2] | (regs[c * 2 + 1] << 8);
        if (period == 0) period = 1;
        if (++toneCount[c] >= period) { toneCount[c] = 0;toneOutput[c] ^= 1; }
    }
    if ((subStep ^= 1) == 0) {
        int period = regs[6] == 0 ? 1 : regs[6];
        if (++noiseCount >= period) {                                               // 17 bit shift register : bit 0 out,
            noiseCount = 0;                                                         // bits 0 and 3 fed back.
            int bit = (noiseShift ^ (noiseShift >> 3)) & 1;
            noiseShift = (noiseShift >> 1) | (bit << 16);
            noiseOutput = noiseShift & 1;
        }
        int ePeriod = regs[11] | (regs[12] << 8);
        if (ePeriod == 0) ePeriod = 1;
        if (++envelopeCount >= ePeriod) { envelopeCount = 0;_EnvelopeNext(); }
    }
    int total = 0;
    uint8_t mixer = regs[7];
    for (int c = 0;c < 3;c++) {
        int on = (toneOutput[c] | ((mixer >> c) & 1)) & (noiseOutput | ((mixer >> (c + 3)) & 1));
        if (on) {
            uint8_t amplitude = regs[8 + c];
            total += levels[(amplitude & 0x10) ? envelopeLevel : (amplitude & 0x0F)];
        }
    }
    return total;
}

/**
 * @brief      Run it on, for some of the Z80's T-states : a step is 16 of them, as its clock is half of the Z80's.
 *
 * @return     Its average level in them
 */
float AYRun(uint32_t cycles) {
    static uint32_t left = 0;                                                       // Of this step
    static int level = 0;
    float sum = 0.0f;
    const uint32_t all = cycles;
    while (cycles > 0) {
        if (left == 0) { left = 16;level = _Step(); }
        const uint32_t n = (left < cycles) ? left : cycles;
        sum += (float)level * n;
        left -= n;cycles -= n;
    }
    return (all == 0) ? 0.0f : sum * ((float)OUTPUT_SCALE / MAX_LEVEL) / all;
}
