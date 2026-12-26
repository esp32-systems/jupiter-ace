// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ace_wave.c
//      Purpose :   Turn a tape's waves into blocks
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      This is used for what a program saves with its own routine, and for recordings (.wav). A block is, in T-states between changes :
//
//          2011        Many, at least 1024
//          600, 790    The end of those
//          798 1588    Twice for each bit, 0 or 1, the top one first : the type, the bytes, and all of those (not the type) XORed
//

#include <stdlib.h>
#include "common_module.h"
#include "ace_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define MOST            (0x10000 + 2)
#define LEADERS         (200)                                                       // Enough to be sure of it
#define TOO_LONG        (2600)                                                      // For half of a bit
#define PAIR_1          (2390)                                                      // Between the two bits' : 1596 and 3176
#define PAIR_LONG       (3600)                                                      // The next block's leader is 4022.

enum { IN_LEADER,IN_SYNC,IN_BITS };

bool WAVStart(WAVES *w,void (*block)(const uint8_t *data,int size)) {
    if (w->bytes == NULL)
        #ifdef RUNTIME
        w->bytes = malloc(MOST);
        #else
        w->bytes = heap_caps_malloc(MOST,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
        #endif
    w->done = block;w->state = IN_LEADER;w->leaders = 0;
    return w->bytes != NULL;
}

void WAVEnd(WAVES *w) {
    if (w->bytes == NULL) return;
    if (w->state == IN_BITS && w->bits / 8 >= 2) w->done(w->bytes,w->bits / 8);     // (Part of a byte is noise, after the end.)
    w->state = IN_LEADER;w->leaders = 0;
}

bool WAVIsBlock(const WAVES *w) { return w->bytes != NULL && (w->state != IN_LEADER || w->leaders >= LEADERS); }
void WAVFree(WAVES *w) { free(w->bytes);w->bytes = NULL; }

void WAVEdge(WAVES *w,uint32_t length) {
    if (w->bytes == NULL) return;
    switch(w->state) {
        case IN_LEADER:
            if (length > 1500 && length < TOO_LONG) { w->leaders++;return; }
            if (w->leaders >= LEADERS && length < 1100) w->state = IN_SYNC;
            w->leaders = 0;
            return;
        case IN_SYNC:
            w->state = (length < 1300) ? IN_BITS : IN_LEADER;
            w->bits = 0;w->half = 0;
            return;
        case IN_BITS:
            if (length > TOO_LONG) { WAVEnd(w);return; }
            if (w->half == 0) { w->half = length;return; }
            if (w->half + length > PAIR_LONG || w->bits / 8 >= MOST) { WAVEnd(w);return; }
            w->bytes[w->bits / 8] = (w->bytes[w->bits / 8] << 1) | (w->half + length > PAIR_1 ? 1 : 0);
            w->bits++;w->half = 0;
            return;
    }
}
