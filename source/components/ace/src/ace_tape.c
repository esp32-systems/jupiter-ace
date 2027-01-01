// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ace_tape.c
//      Purpose :   Tapes : .tap and .wav files, by the ROM's routines or as waves
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A .tap is blocks, each its size in 2 bytes, and then the bytes and their check (all of them XORed). What type a block is isn't
//      in the file : a header is 26 bytes, and what follows one isn't a header.
//
//          00      0 for FORTH's words, or 20 for bytes
//          01-0A   Its name
//          0B 0D   How many, and where from
//          0F      The newest word : where its name's length is
//
//      A .wav is made into blocks if it can be. If not, its waves are played as they are.
//
//      Nothing turns an Ace's recorder on and off, so here it turns while it is listened to : a loader reads the last row of keys over
//      and over, and what looks for keys reads the others too.
//

#include <string.h>
#include <stdlib.h>
#include <strings.h>
#include <ctype.h>
#include "common_module.h"
#include "storage_module.h"
#include "ace_module.h"
#include "z80_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

//
//      Where a new tape goes : on the board, in the computer's own directory.
//
#ifdef RUNTIME
#define HOME            ""
#else
#define HOME            "/software/jupiter-ace"
#endif

#define HEADER          (26)                                                        // With its check
#define MOST            (1024 * 1024)                                               // The biggest .tap
#define MOST_PULSES     (4 * 1024 * 1024)
#define QUIET_FRAMES    (50)                                                        // After it is written, before it is saved
#define LOADER_GAP      (1000)                                                      // T-states between a loader's reads, at the most
#define LOADER_READS    (60)                                                        // One after another : it is a loader
#define STILL_TURNS     (MCH_CLOCK / 25)                                            // and this long after the last

static uint8_t *tape = NULL;                                                        // The blocks
static int tapeSize = 0;
static uint16_t *pulses = NULL;                                                     // or, if there are none, how long each half wave is
static int pulseCount = 0,pulseAt = 0;
static char where[FS_MAXFILENAMESIZE+1] = "";
static bool isOnStorage = false,isChanged = false,isRecording = false;              // isRecording : it was a .wav
static int quiet = 0;
static int block = 0;                                                               // Where the next is
static bool isData = false;                                                         // and the last was a header
static int isFast = 1;

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return malloc(size);
    #else
    return heap_caps_malloc(size,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
}

static inline int _Word(const uint8_t *p) { return p[0] | (p[1] << 8); }

/**
 * @return     How big a block is, with its check, or 0 if there is none
 */
static int _SizeAt(int at) {
    if (tape == NULL || tapeSize - at < 3) return 0;
    const int size = _Word(tape + at);
    return (size > tapeSize - at - 2) ? tapeSize - at - 2 : size;
}

static inline bool _IsHeader(int at,bool afterHeader) { return _SizeAt(at) == HEADER && !afterHeader; }

static void _Next(void) {
    isData = _IsHeader(block,isData);
    block += _SizeAt(block) + 2;
    if (_SizeAt(block) == 0) { block = tapeSize;isData = false; }
}

// *******************************************************************************************
//
//                                    The ROM's routines
//
// *******************************************************************************************

/**
 * @brief      Read a block, or compare it. The ROM looks for a header, then what follows it. It is asked for one after another until it is
 *             the right one, so when they have all been read, stop.
 *
 * @return     TAPE_RIGHT, TAPE_NO_MORE, or 0 if there is something wrong with it
 */
uint8_t TAPTrapLoad(uint16_t at,int size,uint8_t type,bool loads) {
    static int looked = 0;                                                          // Headers, since anything was loaded
    const bool wantsHeader = type == 0;
    if (tape == NULL || tapeSize == 0) return TAPE_NO_MORE;
    for (int tries = 0;tries < 2 && _IsHeader(block,isData) != wantsHeader;tries++) { // Past what isn't
        if (_SizeAt(block) == 0) { if (!wantsHeader) return 0; block = 0;isData = false; } else _Next();
        if (_SizeAt(block) == 0) { block = 0;isData = false; }                      // From the start again
    }
    int headers = 0;
    bool after = false;
    for (int b = 0;_SizeAt(b) != 0;b += _SizeAt(b) + 2) { after = _IsHeader(b,after);if (after) headers++; }
    if (wantsHeader && ++looked > headers) { looked = 0;return TAPE_NO_MORE; }
    if (!wantsHeader) looked = 0;
    const uint8_t *data = tape + block + 2;
    const int most = _SizeAt(block);
    bool ok = _IsHeader(block,isData) == wantsHeader && most == size + 1;
    uint8_t check = 0;
    for (int i = 0;i < most;i++) check ^= data[i];
    for (int i = 0;i < size && i < most;i++) if (loads) MCHPoke(at + i,data[i]); else if (MCHPeek(at + i) != data[i]) ok = false;
    _Next();
    return (ok && check == 0) ? TAPE_RIGHT : 0;
}

static void _Append(const uint8_t *data,int size) {                                 // With its check
    if (tape == NULL) tape = _Allocate(MOST);
    if (tape == NULL || tapeSize + size + 2 > MOST) return;
    tape[tapeSize] = size;tape[tapeSize + 1] = size >> 8;
    memcpy(tape + tapeSize + 2,data,size);
    isData = _IsHeader(tapeSize,isData);
    tapeSize += size + 2;block = tapeSize;
}

void TAPTrapSave(uint16_t at,int size,uint8_t type) {
    if (tape == NULL || tapeSize + size + 3 > MOST) return;
    uint8_t *data = tape + tapeSize + 2,check = 0;
    for (int i = 0;i < size;i++) { data[i] = MCHPeek(at + i);check ^= data[i]; }
    data[size] = check;
    tape[tapeSize] = size + 1;tape[tapeSize + 1] = (size + 1) >> 8;
    tapeSize += size + 3;block = tapeSize;isData = false;
    isChanged = true;quiet = 0;
}

// *******************************************************************************************
//
//                                         The waves
//
// *******************************************************************************************

typedef enum { PART_GAP,PART_LEADER,PART_SYNC,PART_SYNC2,PART_BITS,PART_LAST,PART_END } PART;

static int part = PART_GAP,left = 0;                                                // Of the block ; and half waves that are left of this
static int bitAt = 0;                                                               // Halves of bits, 16 to a byte
static bool isStarted = false,level = false;
static int64_t changeAt = 0,stopAt = 0;                                             // When the wave next changes, and when it stops turning
static bool turning = false;

static int _NextPulse(void) {
    if (pulses != NULL) return (pulseAt < pulseCount) ? pulses[pulseAt++] : 0;
    if (_SizeAt(block) == 0) return 0;
    if (!isStarted) { isStarted = true;part = PART_GAP;left = 1; }
    while (left == 0) {
        part++;bitAt = 0;
        if (part > PART_LAST) { _Next();isStarted = false;return MCH_CLOCK / 1000; }
        left = (part == PART_LEADER) ? (_IsHeader(block,isData) ? 8192 : 1024) : (part == PART_BITS) ? (_SizeAt(block) + 1) * 16 : 1;
    }
    left--;
    switch(part) {
        case PART_GAP:      return MCH_CLOCK / 4;
        case PART_LEADER:   return 2011;
        case PART_SYNC:     return 600;
        case PART_SYNC2:    return 790;
        case PART_LAST:     return 903;
        default:            break;
    }
    const int n = bitAt / 16,bit = (bitAt >> 1) & 7;                                // The type, and then the bytes
    const uint8_t d = (n == 0) ? (_IsHeader(block,isData) ? 0x00 : 0xFF) : tape[block + 1 + n];
    const bool isFirst = !(bitAt++ & 1);
    return ((d << bit) & 0x80) ? (isFirst ? 1591 : 1585) : (isFirst ? 801 : 795);
}

bool KEEPINRAM(TAPRead)(int row,int64_t now) {
    static int reads = 0;
    static int64_t lastRead = 0;
    const bool isSoon = now - lastRead < LOADER_GAP;                                // (BEEP looks for BREAK, but only every 6582.)
    if (tape == NULL && pulses == NULL) return false;
    lastRead = now;
    if (row != 0x7F || z80.iff1 || !isSoon) { reads = 0;return level; }                        // (A loader turns interrupts off. A game that waits for a key doesn't.)
    if (++reads < LOADER_READS) return level;
    if (!turning) { turning = true;changeAt = now; }
    stopAt = now + STILL_TURNS;
    while (now >= changeAt) {
        const int length = _NextPulse();
        if (length == 0) { changeAt = now + MCH_CLOCK / 100;break; }                // It has ended.
        changeAt += length;level = !level;
    }
    return level;
}


// *******************************************************************************************
//
//                                    What a program saves
//
// *******************************************************************************************

static int64_t wroteAt = 0;
static bool wrote = false,isListening = false;
static WAVES saves;

static void _SavedBlock(const uint8_t *data,int size) {                             // The type is first.
    if (tape == NULL) return;
    _Append(data + 1,size - 1);
    isChanged = true;quiet = 0;
}

bool TAPIsTurning(void) { return turning || WAVIsBlock(&saves); }

void KEEPINRAM(TAPWrite)(bool bit,int64_t now) {
    if (bit == wrote) return;
    wrote = bit;
    if (!isListening) { isListening = true;WAVStart(&saves,_SavedBlock); }
    const int64_t length = now - wroteAt;
    WAVEdge(&saves,length > 100000 ? 100000 : length);
    wroteAt = now;
}

// *******************************************************************************************
//
//                                         Recordings
//
// *******************************************************************************************

#define CHUNK           (8192)

static int32_t file = -1;                                                           // What is read, or
static const uint8_t *memory;                                                       // where it is
static int memorySize,memoryAt;

static int _Get(uint8_t *to,int size) {
    if (file >= 0) { const int32_t n = FSRead(file,to,size);return (n < 0) ? 0 : n; }
    if (size > memorySize - memoryAt) size = memorySize - memoryAt;
    memcpy(to,memory + memoryAt,size);
    memoryAt += size;
    return size;
}

//
//      It is listened to in two ways at once, as no one way hears all of the tapes that there are, and the one that hears more is kept.
//      One follows where the middle is slowly, for clean ones, and the other quickly, for those that sway.
//
#define WAYS            (2)

typedef struct {
    float follows,edge;                                                             // How quickly, at 44100Hz ; and how far past it is a change, of how loud it is
    float middle,last,since;
    bool isUp;
    WAVES waves;
    uint8_t *tape;                                                                  // What it has heard
    int size,blocks;
} WAY;

static WAY ways[WAYS] = { { .follows = 0.03f,.edge = 0.04f },{ .follows = 0.2f,.edge = 0.02f } };
static WAY *hearing;

static void _HeardBlock(const uint8_t *data,int size) {
    WAY *w = hearing;
    uint8_t check = 0;
    for (int i = 1;i < size;i++) check ^= data[i];
    if (check != 0 || (data[0] != 0x00 && data[0] != 0xFF) || w->size + size + 1 > MOST) return;
    w->tape[w->size] = size - 1;w->tape[w->size + 1] = (size - 1) >> 8;
    memcpy(w->tape + w->size + 2,data + 1,size - 1);
    w->size += size + 1;w->blocks++;
}

static void _Pulse(WAY *w,float length) {
    hearing = w;
    WAVEdge(&w->waves,length);
    if (w != ways || pulses == NULL || pulseCount >= MOST_PULSES) return;           // (The first's are kept, in case neither hears a block.)
    pulses[pulseCount++] = (length > 65535.0f) ? 65535 : (length < 1.0f) ? 1 : length;
}

/**
 * @brief      The next sample. A change is where it goes past the middle by a part of how loud it is.
 */
static void _Hear(WAY *w,float v,float follows,float time,float *loud) {
    w->middle += (v - w->middle) * follows;
    const float y = v - w->middle,size = (y < 0.0f) ? -y : y;
    *loud = (size > *loud) ? size : *loud * 0.9998f;
    const float edge = (*loud > 600.0f) ? *loud * w->edge : 72.0f,need = w->isUp ? -edge : edge;
    if (w->isUp ? y < need : y > need) {                                            // Where between the two samples it was
        const float part = (y == w->last) ? 0.0f : (y - need) / (y - w->last);
        const float back = ((part < 0.0f) ? 0.0f : (part > 1.0f) ? 1.0f : part) * time;
        _Pulse(w,w->since + time - back);
        w->since = back;w->isUp = !w->isUp;
    } else w->since += time;
    w->last = y;
}

/**
 * @brief      Read a .wav, and make blocks of it.
 */
static bool _ReadWave(void) {
    uint8_t *data = _Allocate(CHUNK);
    if (data == NULL || _Get(data,12) != 12 || memcmp(data,"RIFF",4) != 0 || memcmp(data + 8,"WAVE",4) != 0) { free(data);return false; }
    int channels = 1,rate = 44100,bytes = 1;
    while (true) {
        if (_Get(data,8) != 8) { free(data);return false; }
        uint32_t size = data[4] | (data[5] << 8) | (data[6] << 16) | ((uint32_t)data[7] << 24);
        if (memcmp(data,"data",4) == 0) break;
        const bool isFormat = memcmp(data,"fmt ",4) == 0;
        for (size += size & 1;size > 0;) {
            const int n = _Get(data,size > CHUNK ? CHUNK : size);
            if (n <= 0) { free(data);return false; }
            if (isFormat && n >= 16) { channels = _Word(data + 2);rate = _Word(data + 4) | (_Word(data + 6) << 16);bytes = _Word(data + 14) / 8; }
            size -= n;
        }
    }
    if (channels < 1 || channels > 2 || bytes < 1 || bytes > 2 || rate < 8000 || rate > 192000) { free(data);return false; }
    pulses = _Allocate(MOST_PULSES * sizeof(uint16_t));
    pulseCount = 0;tapeSize = 0;
    float loud[WAYS] = { 0.0f },follows[WAYS];
    bool ok = true;
    for (int n = 0;n < WAYS;n++) {
        WAY *w = &ways[n];
        w->middle = w->last = w->since = 0.0f;w->isUp = false;w->size = w->blocks = 0;
        w->tape = (n == 0) ? tape : _Allocate(MOST);
        follows[n] = w->follows * 44100.0f / rate;
        if (follows[n] > 0.9f) follows[n] = 0.9f;
        ok = ok && w->tape != NULL && WAVStart(&w->waves,_HeardBlock);
    }
    const int step = channels * bytes;
    const float time = (float)MCH_CLOCK / rate;
    int n;
    while (ok && (n = _Get(data,CHUNK / step * step)) >= step) for (int i = 0;i + step <= n;i += step) {
        const float v = (bytes == 1) ? (data[i] - 128) * 256.0f : (int16_t)_Word(data + i);
        for (int k = 0;k < WAYS;k++) _Hear(&ways[k],v,follows[k],time,&loud[k]);
    }
    WAY *best = ways;
    for (int k = 0;k < WAYS;k++) {
        hearing = &ways[k];
        WAVEnd(&ways[k].waves);WAVFree(&ways[k].waves);
        if (ways[k].blocks > best->blocks) best = &ways[k];
    }
    if (ok) { if (best != ways) memcpy(tape,best->tape,best->size); tapeSize = best->size; }
    for (int k = 1;k < WAYS;k++) { free(ways[k].tape);ways[k].tape = NULL; }
    free(data);
    if (best->blocks > 0) { free(pulses);pulses = NULL;pulseCount = 0; }
    LOG("%d blocks were heard",best->blocks);
    return ok && (best->blocks > 0 || pulses != NULL);
}

// *******************************************************************************************
//
//                                      Putting one in
//
// *******************************************************************************************

const char *TAPWhere(void) { return where; }
int TAPPosition(void) { return (pulses != NULL) ? (int)((int64_t)pulseAt * 100 / (pulseCount + 1)) : (tapeSize == 0) ? 0 : (int)((int64_t)block * 100 / tapeSize); }
void TAPRewind(void) { block = pulseAt = 0;isData = isStarted = false;left = 0; }
void TAPReset(void) { turning = isStarted = isListening = false;left = 0; }
void TAPSetFast(int on) { isFast = on;MCHPatchROM(isFast && tape != NULL && pulses == NULL); }
int TAPGetFast(void) { return isFast; }

static void _Empty(void) {
    TAPSave();
    free(tape);tape = NULL;tapeSize = 0;
    free(pulses);pulses = NULL;pulseCount = 0;
    where[0] = '\0';
    isOnStorage = isChanged = isRecording = false;
    TAPReset();TAPRewind();
}

/**
 * @brief      Some files have blocks without their check, or with a wrong one, which other emulators don't look at. Make them right.
 */
static bool _MendBlocks(void) {
    const uint8_t *header = NULL;
    for (int at = 0;at < tapeSize;) {
        const int size = _SizeAt(at);
        if (size < 1) { tapeSize = at;break; }
        uint8_t *data = tape + at + 2;
        const int wants = (header != NULL) ? _Word(header + 0x0B) : HEADER - 1;
        const bool isShort = (size == wants) && !(header == NULL && size == HEADER);
        if (isShort && tapeSize < MOST) {
            memmove(data + size + 1,data + size,tapeSize - at - 2 - size);
            tapeSize++;
        }
        const int all = isShort ? size + 1 : size;
        uint8_t check = 0;
        for (int i = 0;i < all - 1;i++) check ^= data[i];
        data[all - 1] = check;
        tape[at] = all;tape[at + 1] = all >> 8;
        header = (all == HEADER && header == NULL) ? data : NULL;
        at += all + 2;
    }
    return tapeSize > 0;
}

/**
 * @brief      It has been read, or not. Settle the rest.
 */
static bool _Inserted(const char *name,bool ok) {
    if (!ok) _Empty(); else snprintf(where,sizeof(where),"%s",name);
    TAPReset();TAPRewind();
    MCHPatchROM(ok && isFast && pulses == NULL);
    return ok;
}

static bool _IsWave(const char *name) { const char *type = strrchr(name,'.');return type != NULL && strcasecmp(type,".wav") == 0; }

bool TAPInsertData(const char *name,const uint8_t *data,int size) {
    _Empty();
    tape = _Allocate(MOST);
    if (tape == NULL) return false;
    if (_IsWave(name)) { file = -1;memory = data;memorySize = size;memoryAt = 0;isRecording = true;return _Inserted(name,_ReadWave()); }
    if (size > MOST) return _Inserted(name,false);
    memcpy(tape,data,size);
    tapeSize = size;
    return _Inserted(name,size == 0 || _MendBlocks());
}

bool TAPInsert(const char *name) {
    char path[FS_MAXFILENAMESIZE+1];
    snprintf(path,sizeof(path),"%s",name);                                          // (It may be where the last one was.)
    _Empty();
    if (path[0] == '\0') { MCHPatchROM(false);return true; }
    const int32_t h = FSOpenMode(path,FSMODE_READ);
    if (h < 0) { MCHPatchROM(false);return false; }
    tape = _Allocate(MOST);
    bool ok = tape != NULL;
    if (ok && _IsWave(path)) { file = h;isRecording = true;ok = _ReadWave();file = -1; }
    else if (ok) { tapeSize = FSRead(h,tape,MOST);if (tapeSize < 0) tapeSize = 0;ok = tapeSize == 0 || _MendBlocks(); }
    FSClose(h);
    ok = _Inserted(path,ok);
    isOnStorage = ok;
    return ok;
}

/**
 * @brief      An empty one, for SAVE.
 */
bool TAPNew(char *name,int size) {
    for (int n = 1;n < 1000;n++) {
        snprintf(name,size,HOME "/tape%d.tap",n);
        const int32_t h = FSOpenMode(name,FSMODE_READ);
        if (h >= 0) { FSClose(h);continue; }
        return FSCreate(name) >= 0 && TAPInsert(name);
    }
    return false;
}

void TAPSave(void) {
    if (!isChanged || !isOnStorage || isRecording || tape == NULL) return;          // (A recording is never changed.)
    isChanged = false;
    const int32_t h = FSOpenMode(where,FSMODE_WRITE | FSMODE_CREATE);
    if (h < 0) { LOG("Can't write %s",where);return; }
    if (FSWrite(h,tape,tapeSize) != tapeSize) LOG("Can't write all of %s",where);
    FSClose(h);
}

void TAPUpdate(void) {
    if (turning && MCHClock() > stopAt) turning = false;
    if (isListening && MCHClock() - wroteAt > MCH_CLOCK / 10) { WAVEnd(&saves);isListening = false; } // It has finished saving.
    if (isChanged && ++quiet >= QUIET_FRAMES) TAPSave();
}

// *******************************************************************************************
//
//                                    What starts its program
//
// *******************************************************************************************

static bool _IsSame(const char *a,const char *b) { return strcasecmp(a,b) == 0; }

/**
 * @brief      The word that starts it. FORTH has no way to say, but nearly all of them are called one of these, or by the file's own name :
 *             the newest that is. Two more things are usual : where there is a GR, which makes its characters, a G is what follows it if there
 *             is no RUN ; and if none of these is there, but the newest of all is one letter, it is that.
 *
 * @param[in]  at    Its header
 * @param      word  The word, or "" if none is known
 *
 * @return     true if it is only a set of characters, so another file follows
 */
static bool _StartWord(int at,char *word) {
    enum { OWN,RUN,START,GO,PLAY,GAME,G,GR,OTHER };
    static const char *likely[] = { "","RUN","START","GO","PLAY","GAME","G","GR",NULL };
    const uint8_t *h = tape + at + 2;
    const int next = at + 2 + _SizeAt(at),first = _Word(h + 0x0D),size = _SizeAt(next);
    const uint8_t *d = tape + next + 2;
    char own[12];
    int found = OTHER;
    char letter[2] = { 0,0 };
    bool has[OTHER] = { false };
    snprintf(own,sizeof(own),"%.10s",(const char *)h + 1);
    for (int i = strlen(own) - 1;i >= 0 && own[i] == ' ';i--) own[i] = '\0';
    word[0] = '\0';
    for (int p = _Word(h + 0x0F) - first,n = 0;n < 500 && p >= 5 && p < size;n++) { // From the newest word to the one before
        const int length = d[p] & 0x3F;
        if (length == 0 || p - 4 - length < 0) break;
        char name[64];
        for (int i = 0;i < length;i++) name[i] = d[p - 4 - length + i] & 0x7F;
        name[length] = '\0';
        if (n == 0 && length == 1 && isalpha((uint8_t)name[0])) letter[0] = name[0];
        for (int i = 0;likely[i] != NULL;i++) if (_IsSame(name,i == OWN ? own : likely[i])) {
            has[i] = true;
            if (found == OTHER && i != GR) { found = i;strcpy(word,name); }
        }
        const int before = _Word(d + p - 2) - first;
        if (before >= p) break;
        p = before;
    }
    if (found >= GO && found <= GAME && has[G] && has[GR] && !has[RUN]) strcpy(word,"G");
    if (found == G && has[RUN]) strcpy(word,"RUN");
    const bool isPictures = strncasecmp(own,"gr",2) == 0 || strncasecmp(own,"char",4) == 0;
    if (has[GR] && ((found == OTHER && letter[0] == '\0') || isPictures)) strcpy(word,"GR");
    else if (found == OTHER) strcpy(word,letter);
    return isPictures;
}

/**
 * @brief      What to type to load the tape's first program, and run it.
 *
 * @return     false if it is empty
 */
bool TAPCommand(char *text,int size) {
    int used = 0;
    bool after = false;
    text[0] = '\0';
    TAPRewind();
    for (int at = 0;_SizeAt(at) != 0;at += _SizeAt(at) + 2) {
        after = _IsHeader(at,after);
        if (!after) continue;
        char name[11],word[64] = "";
        snprintf(name,sizeof(name),"%.10s",(const char *)tape + at + 3);
        for (int i = strlen(name) - 1;i >= 0 && name[i] == ' ';i--) name[i] = '\0';
        const int from = _Word(tape + at + 2 + 0x0D);
        if (tape[at + 2] != 0) {                                                    // Bytes : where they were, and if they are in RAM they are a program
            if (from >= 0x3C00 && from < 0x4000) used += snprintf(text + used,size - used,"11272 "); else used += snprintf(text + used,size - used,"0 ");
            used += snprintf(text + used,size - used,"0 bload %s\n",name);         // (Saved from RAM where nothing can stay : characters, after 0 and its copy)
            if (from < 0x4000) continue;
            snprintf(text + used,size - used,"%d call\n",from);
            return true;
        }
        const bool more = _StartWord(at,word) && _SizeAt(at + 2 + _SizeAt(at)) != 0;
        used += snprintf(text + used,size - used,word[0] ? "load %s\n%s\n" : "load %s\n",name,word);
        if (!more || used > size - 100) return true;
    }
    return used > 0;
}
