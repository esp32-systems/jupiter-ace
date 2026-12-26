// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ace_keyboard.c
//      Purpose :   The keyboards, gamepads, and typing by itself
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      There are 8 rows of 5 keys, which are low when they are down, and it looks at any of them at once.
//
//      A key of the PC's gives the character that is on it, wherever the Ace has that. The rest are by name :
//
//          Ctrl SYMBOL SHIFT       Escape BREAK        Backspace DELETE        Home DELETE LINE
//          Tab GRAPHICS            Insert INVERSE VIDEO                        Caps Lock CAPS LOCK
//

#include <string.h>
#include "common_module.h"
#include "ace_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"

#define SHIFT           (0x40)                                                      // With SHIFT,
#define SYMBOL          (0x80)                                                      // or SYMBOL SHIFT
#define K(row,bit)      ((row) * 8 + (bit))
#define QUIET           (10)                                                        // Frames

//
//      What each key has on it, and with SYMBOL SHIFT : a row for each of A8 to A15, and in each from bit 0. A space is nothing, and 1 is the space bar.
//
static const char plain[8][6] = { "  zxc","asdfg","qwert","12345","09876","poiuy","\nlkjh","\1mnbv" };
static const char symbols[8][6] = { "  :`?","~|\\{}","   <>","!@#$%","_)('&","\";\x7F]["," =+-^"," .,*/" };

static const struct { uint8_t key,code; } nameMap[] = {
    { KEY_LEFTCTRL,K(0,1) },{ KEY_RIGHTCTRL,K(0,1) },{ KEY_ESC,K(7,0)|SHIFT },
    { KEY_LEFT,K(3,4)|SHIFT },{ KEY_UP,K(4,4)|SHIFT },{ KEY_DOWN,K(4,3)|SHIFT },{ KEY_RIGHT,K(4,2)|SHIFT },
    { KEY_BACKSPACE,K(4,0)|SHIFT },{ KEY_DELETE,K(4,0)|SHIFT },{ KEY_HOME,K(3,0)|SHIFT },{ KEY_CAPSLOCK,K(3,1)|SHIFT },
    { KEY_INSERT,K(3,3)|SHIFT },{ KEY_TAB,K(4,1)|SHIFT }
};

static uint8_t rows[8];                                                             // What is down
static uint8_t pads[2],held[2];
static bool isShift,isSymbol;

/**
 * @return     The key for a character, with SHIFT or SYMBOL if it needs that, or -1
 */
static int _Find(char c) {
    int shift = 0;
    if (c == ' ') c = '\x01';
    if (c >= 'A' && c <= 'Z') { c += 32;shift = SHIFT; }
    if (c == '\0') return -1;
    for (int i = 0;i < 64;i++) if ((i & 7) < 5 && plain[i >> 3][i & 7] == c) return i | shift;
    for (int i = 0;i < 64;i++) if ((i & 7) < 5 && symbols[i >> 3][i & 7] == c) return i | SYMBOL;
    return -1;
}

static void _Press(int key) {
    if (key < 0) return;
    rows[(key & 0x3F) >> 3] |= 1 << (key & 7);
    if (key & SHIFT) isShift = true;
    if (key & SYMBOL) isSymbol = true;
}

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

#define DOWN_FRAMES     (4)
#define KEY_FRAMES      (8)
#define MOST_WAIT       (250)                                                       // After ENTER, for it to be done
#define STATIN          (0x3C28)                                                    // Bit 5 : ENTER was pressed. FORTH clears it when it wants another line

static char typing[2048];
static int typeAt = -1,typeFrame = 0;                                               // -1 : not typing

void KEYType(const char *text) {
    strncpy(typing,text,sizeof(typing) - 1);
    typeAt = typeFrame = 0;
}
bool KEYIsTyping(void) { return typeAt >= 0; }

static int _Typed(void) {
    if (typeAt < 0) return -1;
    const char c = typing[typeAt];
    if (c == '\0') { typeAt = -1;return -1; }
    const int code = (typeFrame < DOWN_FRAMES) ? _Find(c) : -1;
    if (++typeFrame >= KEY_FRAMES && (c != '\n' || !(MCHPeek(STATIN) & 0x20) || typeFrame >= MOST_WAIT)) { typeFrame = 0;typeAt++; }
    return code;
}

// *******************************************************************************************
//
//                              The gamepad, which is keys, or a joystick
//
// *******************************************************************************************

#define LAYOUT_JOYSTICK (0)

static int layout = LAYOUT_JOYSTICK;
static const struct { const char *name;char keys[6]; } layouts[KEY_LAYOUTS] = {     // Left, right, up, down, then the two buttons
    { "Joystick",{ 0 } },                                                           // Not keys
    { "5 6 7 8, SPACE",{ '5','8','7','6',' ','\n' } },                             // The cursor keys, without SHIFT, which is what games look for
    { "Z X, M",{ 'z','x','q','a','m',' ' } },
    { "A D W S",{ 'a','d','w','s',' ','\n' } },
    { "Z X Q A",{ 'z','x','q','a',' ','\n' } },
    { "A L, SPACE",{ 'a','l','q','z',' ','\n' } }
};

void KEYSetPad(int n) { if (n >= 0 && n < KEY_LAYOUTS) layout = n; }
int KEYGetPad(void) { return layout; }
const char *KEYPadName(int n) { return layouts[n].name; }
void KEYSetJoystick(int n,uint8_t bits) { pads[n] = bits; }
void KEYHoldJoystick(int n,uint8_t bits) { held[n] = bits; }
uint8_t KEYJoystick(void) { return (layout == LAYOUT_JOYSTICK) ? pads[0] | pads[1] | held[0] | held[1] : 0; }

static void _Joysticks(void) {
    if (layout == LAYOUT_JOYSTICK) return;
    const uint8_t bits = pads[0] | pads[1] | held[0] | held[1];
    for (int i = 0;i < 6;i++) if (bits & (1 << i)) _Press(_Find(layouts[layout].keys[i]));
}

// *******************************************************************************************
//
//                                      What is pressed
//
// *******************************************************************************************

void KEYUpdate(void) {
    static const char unshifted[] = "1234567890\n    -=[]\\#;'`,./";                 // From KEY_1. Enter to Tab are by name, and the space bar
    static const char withShift[] = "!@#$%^&*()\n    _+{}|~:\"~<>?";
    const bool wasShift = KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
    const bool isControl = KBDIsUSBKeyDown(KEY_LEFTCTRL) || KBDIsUSBKeyDown(KEY_RIGHTCTRL);
    isShift = wasShift;isSymbol = false;
    memset(rows,0,sizeof(rows));
    for (int i = 0;i < 26;i++) if (KBDIsUSBKeyDown(KEY_A + i)) _Press(_Find('a' + i));
    if (KBDIsUSBKeyDown(KEY_SPACE)) _Press(_Find(' '));
    if (KBDIsUSBKeyDown(KEY_ENTER) || KBDIsUSBKeyDown(KEY_KPENTER)) _Press(_Find('\n'));
    for (int i = 0;i < (int)sizeof(unshifted) - 1;i++) {
        if ((i >= 10 && i < 15) || !KBDIsUSBKeyDown(KEY_1 + i)) continue;
        if (wasShift) isShift = false;                                              // The character's, not the key's
        _Press(_Find(wasShift && !isControl ? withShift[i] : unshifted[i]));
    }
    for (int i = 0;i < 10;i++) if (KBDIsUSBKeyDown(KEY_KP1 + i)) _Press(_Find((i == 9) ? '0' : '1' + i));
    for (unsigned i = 0;i < sizeof(nameMap) / sizeof(nameMap[0]);i++) if (KBDIsUSBKeyDown(nameMap[i].key)) _Press(nameMap[i].code);
    _Joysticks();
    static int quiet = 0;                                                           // It doesn't look while it uses a tape.
    quiet = TAPIsTurning() ? 0 : quiet + 1;
    _Press((quiet < QUIET && typeFrame == 0) ? -1 : _Typed());                      // (Not in the middle of a key.)
    static uint8_t wasDown = 0;                                                     // SHIFT goes down, or up, a frame before the key does,
    const uint8_t shifts = (isShift ? 1 : 0) | (isSymbol ? 2 : 0);                  // as the rows are read one after another.
    if (shifts != wasDown) memset(rows,0,sizeof(rows));
    wasDown = shifts;
    rows[0] |= shifts;
}

uint8_t KEEPINRAM(KEYRead)(uint8_t which) {
    uint8_t down = 0;
    for (int i = 0;i < 8;i++) if (!(which & (1 << i))) down |= rows[i];
    return ~down & 0x1F;
}
