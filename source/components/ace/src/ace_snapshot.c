// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ace_snapshot.c
//      Purpose :   A .ace file : what is in memory, and the Z80's registers
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      These are how the first emulators kept programs. It is memory from 2000, packed : ED n b is b, n times, and ED 00 is
//      the end. Where the picture's copy would be, at 2000, are instead :
//
//          2080            The end of memory
//          2100-2143       Four bytes for each of AF BC DE HL IX IY SP PC AF' BC' DE' HL' IM IFF1 IFF2 I R
//

#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include "common_module.h"
#include "ace_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define FIRST           (0x2000)
#define ESCAPE          (0xED)

bool SNPIsSnapshot(const char *name) {
    const char *type = strrchr(name,'.');
    return type != NULL && strcasecmp(type,".ace") == 0;
}

/**
 * @return     The address after the last byte, or 0 if it isn't one
 */
static int _Unpack(const uint8_t *data,int size,uint8_t *to) {
    int a = FIRST;
    for (int i = 0;i < size;) {
        const uint8_t d = data[i++];
        if (d != ESCAPE) { if (a >= 0x10000) return 0; to[a++] = d;continue; }
        if (i >= size) return 0;
        const int n = data[i++];
        if (n == 0) return a;
        if (i >= size || a + n > 0x10000) return 0;
        memset(to + a,data[i++],n);
        a += n;
    }
    return 0;                                                                       // (It has no end.)
}

bool SNPLoad(const uint8_t *data,int size) {
    #ifdef RUNTIME
    uint8_t *to = calloc(1,0x10000);
    #else
    uint8_t *to = heap_caps_calloc(1,0x10000,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
    if (to == NULL) return false;
    const int end = _Unpack(data,size,to);
    if (end < 0x4000) { free(to);return false; }
    const int was = MCHGetRAM(),wants = (end - 0x4000 + 0x3FFF) / 0x4000;
    MCHSetRAM(wants > 3 ? 3 : wants);                                               // As much as it was made with
    MCHReset();
    MCHSetRAM(was);
    for (int a = 0x2400;a < 0x2800;a++) if (a != 0x2700) MCHPoke(a,to[a]);
    for (int a = 0x2C00;a < 0x3000;a++) MCHPoke(a,to[a]);
    for (int a = 0x3C00;a < end;a++) MCHPoke(a,to[a]);
    #define WORD(n) (to[0x2100 + (n) * 4] | (to[0x2101 + (n) * 4] << 8))
    z80.af.w = WORD(0);z80.bc.w = WORD(1);z80.de.w = WORD(2);z80.hl.w = WORD(3);z80.ix.w = WORD(4);z80.iy.w = WORD(5);
    z80.sp.w = WORD(6);z80.pc = WORD(7);z80.af_.w = WORD(8);z80.bc_.w = WORD(9);z80.de_.w = WORD(10);z80.hl_.w = WORD(11);
    z80.im = WORD(12) & 3;z80.iff1 = WORD(13) != 0;z80.iff2 = WORD(14) != 0;z80.i = WORD(15);z80.r = WORD(16) & 0x7F;z80.r7 = WORD(16) & 0x80;
    z80.halted = false;
    free(to);
    return true;
}
