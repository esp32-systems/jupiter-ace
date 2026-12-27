// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ace_machine.c
//      Purpose :   The Jupiter Ace's memory, ports and time
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//          0000    ROM, 8K
//          2000    The picture's characters, 768 bytes, and 256 more that the ROM uses. At 2400 again : there the Z80 waits for the picture.
//          2800    The characters' shapes, 1K. At 2C00 again, the same way. They can be written but not read.
//          3000    RAM, 1K. It is here four times, and 3C00 is where it is used.
//          4000    More RAM, if there is any
//
//      Any even port is the keyboard, the tape and the speaker. The rest is of things that were plugged in :
//
//          01          Boldfield's joystick
//          DD, DF      Lex van Sonderen's AY-3-8910 (ACE User 4), which is at any odd port without bit 5 : bit 1 is data. Its port B is a joystick
//          FD, FF      The same chip, as Essex Micro Electronics' sound box has it
//          2700        ETI's colour board. A byte with bit 7 is the colour of what is written from now on
//
//      The picture's 192 lines are first here. The interrupt is as they end, and lasts for 8 lines.
//

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "common_module.h"
#include "ace_module.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define PAGE            (0x400)
#define PAGES           (64)
#define TURBO_MOST      (32)
#define READY_FRAMES    (100)                                                       // FORTH has started by now.
#define PICTURE         (128)                                                       // T-states of a line that the picture is in
#define INTERRUPT_LINES (8)
#define PORT_LOAD       (0xF9)                                                      // Used by the changed ROM
#define PORT_SAVE       (0xFB)
#define AT_SAVE         (0x1820)                                                    // Its routines : HL is where, DE how many, C the type
#define AT_LOAD         (0x18A7)                                                    // and carry if it isn't only to be compared
#define PLAIN           (0x20)                                                      // Green on black, until a program says

static const uint8_t *romData = aceROM;
static uint8_t *ram,*rom,*own,*nothing,*nowhere;                                    // 64K, 8K, 3K (picture, shapes, RAM), 1K of FF, and where writes are lost
static uint8_t *picture,*shapes;
static uint8_t *colours;                                                            // The colour board's
static uint8_t colour = PLAIN;
static uint8_t *readPage[PAGES],*writePage[PAGES];                                  // NULL to write : _WriteOther() does it.
static const uint8_t *codePage[PAGES];
static int banks = 3,nextBanks = 3;
static bool hasColour = false,hasPSG = true,isPatched = false;
static uint8_t registers[16],chosen = 0;                                            // The PSG's

static int64_t lineStart = 0;                                                       // T-states, ever
static uint32_t base = 0;                                                           // The time that the Z80 was started at, in the line
static int lineNow = 0,rate = 1;                                                    // rate : the Z80's T-states in each, with turbo
static bool turbo = false;
static int turboRate = 1;
static uint32_t framesOn = 0;                                                       // Since it was reset

static inline int KEEPINRAM(_Time)(void) { return (int)base + ((rate == 1) ? z80.elapsed : z80.elapsed / rate); } // In the line
int64_t KEEPINRAM(MCHNow)(void) { return lineStart + _Time(); }
int64_t MCHClock(void) { return lineStart; }
int MCHLineNow(void) { return lineNow; }

// *******************************************************************************************
//
//                                          Memory
//
// *******************************************************************************************

static void _SetPage(int page,uint8_t *read,uint8_t *write) { readPage[page] = read;codePage[page] = read;writePage[page] = write; }

static void _Map(void) {
    for (int p = 0;p < PAGES;p++) {
        if (p < 8) _SetPage(p,rom + p * PAGE,nowhere);
        else if (p < 10) _SetPage(p,picture,hasColour ? NULL : picture);
        else if (p < 12) _SetPage(p,nothing,shapes);
        else if (p < 16) _SetPage(p,own + 2 * PAGE,own + 2 * PAGE);
        else if (p < 16 + banks * 16) _SetPage(p,ram + p * PAGE,ram + p * PAGE);
        else _SetPage(p,nothing,nowhere);
    }
}

/**
 * @brief      How long the Z80 waits for the picture. This is called before anything is used.
 */
static inline __attribute__((always_inline)) uint32_t _Wait(uint32_t time,uint16_t a) {
    if ((a & 0xF400) != 0x2400 || lineNow >= MCH_SHOWN || rate != 1) return 0;
    const int t = base + time;
    return (t < PICTURE) ? PICTURE - t : 0;
}

/**
 * @brief      The picture's memory, with the colour board.
 */
static void KEEPINRAM(_WriteOther)(uint16_t a,uint8_t data) {
    const int at = a & (PAGE - 1);
    picture[at] = data;
    colours[at] = colour;
    if (at == 0x300 && (data & 0x80)) colour = ((data & 7) << 4) | ((data >> 4) & 7);
}

uint8_t MCHPeek(uint16_t a) { return ((a & 0xF800) == 0x2800) ? shapes[a & (PAGE - 1)] : readPage[a >> 10][a & (PAGE - 1)]; }
void MCHPoke(uint16_t a,uint8_t data) { if (writePage[a >> 10] != NULL) writePage[a >> 10][a & (PAGE - 1)] = data; else _WriteOther(a,data); }

// *******************************************************************************************
//
//                                          The ports
//
// *******************************************************************************************

/**
 * @brief      The ROM's two tape routines, changed : LD A,0 ; RLA ; OUT (F9),A ; IN A,(F9) ; RRA ; RET C ; RRA ; JP C,1AB6 ; RET, and
 *             OUT (FB),A ; RET. 1AB6 is its tape error. It fills all that there is before 18B5, which other code uses.
 */
void MCHPatchROM(bool isFast) {
    static const uint8_t load[] = { 0x3E,0x00,0x17,0xD3,PORT_LOAD,0xDB,PORT_LOAD,0x1F,0xD8,0x1F,0xDA,0xB6,0x1A,0xC9 },
                         save[] = { 0xD3,PORT_SAVE,0xC9 };
    static const uint8_t loadWas[] = { 0xF3,0xFD,0xE5,0xE5,0xFD,0xE1 },saveWas[] = { 0xFD,0xE5,0xE5,0xFD,0xE1 };
    if (rom == NULL) return;
    memcpy(rom,romData,ROM_SIZE);
    isPatched = isFast && memcmp(rom + AT_LOAD,loadWas,sizeof(loadWas)) == 0 && memcmp(rom + AT_SAVE,saveWas,sizeof(saveWas)) == 0;
    if (!isPatched) return;                                                         // (Another ROM, or there is no tape)
    memcpy(rom + AT_LOAD,load,sizeof(load));
    memcpy(rom + AT_SAVE,save,sizeof(save));
}

static uint8_t loaded = 0;                                                          // Bit 0 : the last block was right. Bit 1 : there are no more

static void _WritePSG(uint8_t data) {
    static const uint8_t masks[16] = { 0xFF,0x0F,0xFF,0x0F,0xFF,0x0F,0x1F,0xFF,0x1F,0x1F,0x1F,0xFF,0xFF,0x0F,0xFF,0xFF };
    registers[chosen] = data & masks[chosen];
    AUDWrite(SOUND_PSG + chosen,registers[chosen],MCHNow());
}

/**
 * @brief      Its port B has a joystick : up, down, left, right, fire, from bit 0, and 1 if pressed.
 */
static uint8_t _ReadPSG(void) {
    if (chosen < 14 || (registers[7] & (chosen == 14 ? 0x40 : 0x80))) return registers[chosen];
    if (chosen == 14) return 0xFF;
    const uint8_t bits = KEYJoystick();
    return ((bits & JOY_UP) ? 1 : 0) | ((bits & JOY_DOWN) ? 2 : 0) | ((bits & JOY_LEFT) ? 4 : 0) | ((bits & JOY_RIGHT) ? 8 : 0) | ((bits & JOY_BUTTON) ? 16 : 0);
}

static uint8_t _Joystick(void) {
    const uint8_t bits = KEYJoystick();
    return ((bits & JOY_UP) ? 1 : 0) | ((bits & JOY_DOWN) ? 2 : 0) | ((bits & JOY_RIGHT) ? 4 : 0) | ((bits & JOY_LEFT) ? 8 : 0) | ((bits & JOY_BUTTON) ? 32 : 0);
}

static uint8_t KEEPINRAM(_In)(uint16_t port) {
    const uint8_t low = port;
    if (!(low & 1)) {
        const int64_t now = MCHNow();
        AUDWrite(SOUND_LEVEL,0,now);                                                // Reading it pulls the speaker in.
        return KEYRead(port >> 8) | 0xC0 | (TAPRead(port >> 8,now) ? 0x20 : 0);
    }
    if (low == 0x01) return _Joystick();
    if (low == PORT_LOAD && isPatched) return loaded;
    if (hasPSG && ((low & 0x22) == 0 || low == 0xFF)) return _ReadPSG();
    return 0xFF;
}

static void KEEPINRAM(_Out)(uint16_t port,uint8_t data) {
    const uint8_t low = port;
    if (!(low & 1)) {
        const int64_t now = MCHNow();
        AUDWrite(SOUND_LEVEL,1,now);                                                // and writing it, whatever is written, pushes it out.
        TAPWrite((data & 8) != 0,now);
        return;
    }
    if (isPatched && low == PORT_LOAD) { loaded = TAPTrapLoad(z80.hl.w,z80.de.w,z80.bc.b.l,data & 1);return; }
    if (isPatched && low == PORT_SAVE) { TAPTrapSave(z80.hl.w,z80.de.w,z80.bc.b.l);return; }
    if (!hasPSG || low == 0x01) return;
    if ((low & 0x22) == 0 || low == 0xFD) chosen = data & 15; else if ((low & 0x22) == 2 || low == 0xFF) _WritePSG(data);
}

// *******************************************************************************************
//
//                                          The Z80
//
// *******************************************************************************************

static inline __attribute__((always_inline)) uint8_t _Read(uint16_t a) { return readPage[a >> 10][a & (PAGE - 1)]; }
static inline __attribute__((always_inline)) void _Write(uint16_t a,uint8_t d) {
    uint8_t *p = writePage[a >> 10];
    if (__builtin_expect(p != NULL,1)) p[a & (PAGE - 1)] = d; else _WriteOther(a,d);
}

#define Z80_READ(a)         _Read(a)
#define Z80_FETCH(a)        (codePage[(uint16_t)(a) >> 10][(a) & (PAGE - 1)])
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
#define Z80_CONTEND(time,a) _Wait(time,a)
#define Z80_CONTEND_PORT(time,p) (0)
#include "z80_execute.h"

#ifdef CPU_DEBUGGER
int Z80Execute(int cycles) { return DBGExecute(cycles); }

static void _DebugInfo(int line,char *buffer) {
    if (line == 0) sprintf(buffer,"RAM\t%dK",3 + banks * 16);
    if (line == 1) sprintf(buffer,"LN\t%d",lineNow);
}
#endif

// *******************************************************************************************
//
//                                    Reset, and a frame
//
// *******************************************************************************************

static uint8_t *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    uint8_t *p = heap_caps_calloc(1,size,MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    return (p != NULL) ? p : heap_caps_calloc(1,size,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
}

bool MCHInitialise(void) {
    ram = _Allocate(0x10000);rom = _Allocate(ROM_SIZE);own = _Allocate(3 * PAGE);
    colours = _Allocate(PAGE);nothing = _Allocate(2 * PAGE);                        // (After nothing is where writes are lost.)
    if (ram == NULL || rom == NULL || own == NULL || colours == NULL || nothing == NULL) return false;
    picture = own;shapes = own + PAGE;nowhere = nothing + PAGE;
    memset(nothing,0xFF,PAGE);
    _Map();
    #ifdef CPU_DEBUGGER
    DBGSetMachine(MCHPeek,_DebugInfo,MCHReset);
    #endif
    return VIDInitialise();
}

void MCHSetROM(const uint8_t *data) { romData = data; }
int MCHGetRAM(void) { return nextBanks; }
void MCHSetRAM(int n) { if (n >= 0 && n <= 3) nextBanks = n; }
int MCHGetPSG(void) { return hasPSG; }
int MCHGetColour(void) { return hasColour; }
bool MCHIsReady(void) { return framesOn >= READY_FRAMES; }

void MCHSetPSG(int on) {
    hasPSG = on;
    AUDWrite(SOUND_RESET,0,MCHNow());
    memset(registers,0,sizeof(registers));
}

void MCHSetColour(int on) {
    hasColour = on;colour = PLAIN;
    if (ram == NULL) return;
    memset(colours,PLAIN,PAGE);
    _Map();VIDRedraw();
}

void MCHReset(void) {
    banks = nextBanks;
    memset(ram,0,0x10000);memset(own,0,3 * PAGE);
    MCHSetColour(hasColour);MCHSetPSG(hasPSG);
    chosen = 0;framesOn = 0;
    TAPReset();
    MCHPatchROM(TAPGetFast() && TAPWhere()[0] != '\0');
    Z80Reset();
    Z80SetIRQ(false);
    VIDRedraw();
}

void MCHSetTurbo(bool on) { turbo = on;turboRate = 1; }
bool MCHGetTurbo(void) { return turbo; }

/**
 * @brief      After a frame : change turbo's speed for what is left of the time.
 *
 * @param[in]  taken  Microseconds that the frame took
 * @param[in]  most   What it can take
 */
void MCHAdjustTurbo(int taken,int most) {
    if (!turbo || taken <= 0) return;
    int better = turboRate * most / taken;
    if (better > turboRate + 1) better = turboRate + 1;                             // Slowly up, but straight down.
    turboRate = (better < 1) ? 1 : (better > TURBO_MOST) ? TURBO_MOST : better;
}

/**
 * @brief      What the picture has in this line. Bit 7 of a character swaps its colours.
 */
static void KEEPINRAM(_Draw)(void) {
    static MCHLINE job;
    const int first = (lineNow >> 3) * MCH_COLUMNS,y = lineNow & 7;
    job.line = lineNow;
    for (int x = 0;x < MCH_COLUMNS;x++) {
        const uint8_t c = picture[first + x];
        job.pixels[x] = shapes[((c & 0x7F) << 3) | y] ^ ((c & 0x80) ? 0xFF : 0);
    }
    if (hasColour) memcpy(job.colours,colours + first,MCH_COLUMNS); else memset(job.colours,0x70,MCH_COLUMNS);
    VIDLine(&job);
}

static void KEEPINRAM(_RunLine)(void) {
    if (lineNow == MCH_SHOWN) Z80SetIRQ(true);
    if (lineNow == MCH_SHOWN + INTERRUPT_LINES) Z80SetIRQ(false);
    while ((int)base < MCH_LINE) {
        const int ran = Z80Execute((MCH_LINE - (int)base) * rate);
        if (ran == 0) { base = MCH_LINE;break; }                                    // (The debugger has it stopped, and it is being closed.)
        base += (rate == 1) ? ran : (ran + rate - 1) / rate;
        z80.elapsed = 0;
    }
    base -= MCH_LINE;
    lineStart += MCH_LINE;
    AUDAdvance(lineStart);
}

void KEEPINRAM(MCHRunFrame)(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    const uint64_t before = z80.totalCycles;
    rate = turbo ? turboRate : 1;
    KEYUpdate();TAPUpdate();
    for (lineNow = 0;lineNow < MCH_LINES;lineNow++) {
        if (draw && lineNow < MCH_SHOWN) _Draw();
        _RunLine();
        #ifdef CPU_DEBUGGER
        if (!COMAppRunning()) break;
        #endif
    }
    lineNow = 0;framesOn++;
    MCHGetStatistics()->cycles += z80.totalCycles - before;
}
