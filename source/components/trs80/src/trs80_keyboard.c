// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trs80_keyboard.c
//      Purpose :   The keyboard and the joystick, and typing by itself
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      There are 8 rows of 8 keys. The low byte of the address chooses rows by which bits are high, and a key that is down is 1.
//
//      The keys that are pressed on the PC give the characters that they have. So some change SHIFT.
//
//          Esc BREAK       Home CLEAR      Backspace LEFT      Tab RIGHT       Ctrl CTRL       Caps Lock CAPS      F1-F3
//
//      Only the Model 4 has CTRL, CAPS and F1-F3. For the others Ctrl is SHIFT and DOWN, which their ROMs take as that, and Caps
//      Lock is SHIFT and 0, which does the same.
//

#include <string.h>
#include "common_module.h"
#include "trs80_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"

#define S               (0x80)                                                      // With SHIFT
#define SAME            (0xFFF)                                                     // Shifted, it is the same key with SHIFT
#define K(row,bit)      ((row) * 8 + (bit))
#define LETTER(c)       K(((c) - '@') >> 3,((c) - '@') & 7)
#define DIGIT(n)        K(4 + ((n) >> 3),(n) & 7)
#define K_ENTER         K(6,0)
#define K_CLEAR         K(6,1)
#define K_BREAK         K(6,2)
#define K_DOWN          K(6,4)
#define K_SHIFT         K(7,0)
#define K_RIGHT_SHIFT   K(7,1)
#define K_CTRL          K(7,2)
#define K_CAPS          K(7,3)

static const struct { uint8_t key;uint16_t code,shifted; } keyMap[] = {
    { KEY_ENTER,K_ENTER,SAME },{ KEY_KPENTER,K_ENTER,SAME },{ KEY_SPACE,K(6,7),SAME },{ KEY_ESC,K_BREAK,SAME },{ KEY_HOME,K_CLEAR,SAME },
    { KEY_UP,K(6,3),SAME },{ KEY_DOWN,K_DOWN,SAME },{ KEY_LEFT,K(6,5),SAME },{ KEY_RIGHT,K(6,6),SAME },
    { KEY_BACKSPACE,K(6,5),SAME },{ KEY_DELETE,K(6,5),SAME },{ KEY_TAB,K(6,6),SAME },
    { KEY_MINUS,K(5,5),SAME },{ KEY_EQUAL,K(5,5)|S,K(5,3)|S },{ KEY_COMMA,K(5,4),SAME },{ KEY_DOT,K(5,6),SAME },{ KEY_SLASH,K(5,7),SAME },
    { KEY_SEMICOLON,K(5,3),K(5,2) },{ KEY_APOSTROPHE,DIGIT(7)|S,DIGIT(2)|S },{ KEY_LEFTBRACE,LETTER('@'),SAME },
    { KEY_RIGHTBRACE,K(5,2),SAME },{ KEY_HASHTILDE,DIGIT(3)|S,SAME },{ KEY_BACKSLASH,K_CLEAR,SAME },{ KEY_GRAVE,LETTER('@')|S,SAME },
    { KEY_KPASTERISK,K(5,2)|S,SAME },{ KEY_KPPLUS,K(5,3)|S,SAME },{ KEY_KPMINUS,K(5,5),SAME },{ KEY_KPSLASH,K(5,7),SAME },{ KEY_KPDOT,K(5,6),SAME }
};

static uint8_t rows[8];                                                             // What is down
static uint8_t pad = 0,held = 0;
static bool isBreakHeld = false;

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

#define DOWN_FRAMES     (4)
#define KEY_FRAMES      (8)                                                         // (LDOS loses some if they are faster.)
#define LINE_FRAMES     (15)                                                        // After ENTER, for BASIC to do it

static char typing[4096];
static int typeAt = -1,typeFrame = 0;                                               // -1 : not typing

void KEYType(const char *text) {
    snprintf(typing,sizeof(typing),"%s",text);
    typeAt = typeFrame = 0;
}
bool KEYIsTyping(void) { return typeAt >= 0; }
void KEYHoldBreak(bool on) { isBreakHeld = on; }

/**
 * @brief      The key for a character. On the Model I SHIFT makes small letters, and on the others capitals.
 */
static int _Code(char c) {
    static const char over[] = " !\"#$%&'()*+<=>?";                                 // Over 0 to 9 : ; , - . /
    static const char plain[] = "0123456789:;,-./";
    const char *p = (c == '\0') ? NULL : strchr(plain,c);
    if (p != NULL) return DIGIT(p - plain);
    if (c >= 'a' && c <= 'z') return LETTER(c - 32) | ((trs.model == MODEL_1) ? S : 0);
    if (c >= 'A' && c <= 'Z') return LETTER(c) | ((trs.model == MODEL_1) ? 0 : S);
    if (c == '\n') return K_ENTER;
    if (c == ' ') return K(6,7);
    if (c == '@') return LETTER('@');
    if (c == '^' || c == '[') return K(6,3);                                        // The up arrow
    p = (c == '\0') ? NULL : strchr(over,c);
    return (p != NULL) ? DIGIT(p - over) | S : -1;
}

/**
 * @return     The key that is being typed, or -1
 */
static int _Typed(void) {
    if (typeAt < 0) return -1;
    const char c = typing[typeAt];
    if (c == '\0') { typeAt = -1;return -1; }
    const int code = (typeFrame < DOWN_FRAMES) ? _Code(c) : -1;
    if (++typeFrame >= ((c == '\n') ? LINE_FRAMES : KEY_FRAMES)) { typeFrame = 0;typeAt++; }
    return code;
}

// *******************************************************************************************
//
//                                      What is pressed
//
// *******************************************************************************************

static void _Press(int key) { rows[(key & 0x7F) >> 3] |= 1 << (key & 7); }

void KEYSetJoystick(uint8_t bits) { pad = bits; }
void KEYHoldJoystick(uint8_t bits) { held = bits; }
uint8_t KEYReadJoystick(void) { return ~(pad | held); }

#define KEYS            (256)

static bool isOld[KEYS];                                                            // Down since before a restart

/**
 * @brief      What is down now isn't for the TRS-80, until it is let go. It may be what chose "Restart" in the menu.
 */
void KEYIgnoreDown(void) { for (int i = 0;i < KEYS;i++) isOld[i] = KBDIsUSBKeyDown(i); }
static bool _IsDown(int key) { return !isOld[key] && KBDIsUSBKeyDown(key); }

void KEYUpdate(void) {
    const bool isLeft = _IsDown(KEY_LEFTSHIFT),isRight = _IsDown(KEY_RIGHTSHIFT),wasShift = isLeft || isRight;
    bool isShift = wasShift;
    memset(rows,0,sizeof(rows));
    for (int i = 0;i < KEYS;i++) if (!KBDIsUSBKeyDown(i)) isOld[i] = false;
    for (int i = 0;i < 26;i++) if (_IsDown(KEY_A + i)) _Press(LETTER('A' + i));
    for (int i = 0;i < 10;i++) if (_IsDown(KEY_1 + i) || _IsDown(KEY_KP1 + i)) _Press(DIGIT((i + 1) % 10));
    for (unsigned i = 0;i < sizeof(keyMap) / sizeof(keyMap[0]);i++) if (_IsDown(keyMap[i].key)) {
        if (wasShift && keyMap[i].shifted == SAME) { _Press(keyMap[i].code);continue; }
        const int code = wasShift ? keyMap[i].shifted : keyMap[i].code;
        _Press(code);
        isShift = (code & S) != 0;
    }
    if (trs.model == MODEL_4) {
        if (_IsDown(KEY_LEFTCTRL) || _IsDown(KEY_RIGHTCTRL)) _Press(K_CTRL);
        if (_IsDown(KEY_CAPSLOCK)) _Press(K_CAPS);
        for (int i = 0;i < 3;i++) if (_IsDown(KEY_F1 + i)) _Press(K(7,4 + i));
    } else {
        if (_IsDown(KEY_LEFTCTRL) || _IsDown(KEY_RIGHTCTRL)) { _Press(K_DOWN);isShift = true; }
        if (_IsDown(KEY_CAPSLOCK)) { _Press(DIGIT(0));isShift = true; }
    }
    const int typed = _Typed();
    if (typed >= 0) { _Press(typed);isShift |= (typed & S) != 0; }
    if (isBreakHeld) _Press(K_BREAK);
    if (isShift) _Press((isRight && !isLeft && trs.model != MODEL_1) ? K_RIGHT_SHIFT : K_SHIFT);
}

uint8_t KEEPINRAM(KEYRead)(uint8_t chosen) {
    uint8_t d = 0;
    for (int i = 0;i < 8;i++) if (chosen & (1 << i)) d |= rows[i];
    return d;
}
