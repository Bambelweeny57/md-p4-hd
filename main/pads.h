// Two Mega Drive pads on 9 pin plugs, and four switches, wired to the 40 pin header (board.h)
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "md.h"

// Next to the PAD_ bits of md.h
#define BUTTON_MENU     0x1000
#define BUTTON_RESET    0x2000
#define BUTTON_QUIETER  0x4000
#define BUTTON_LOUDER   0x8000

typedef struct {
    bool there, six;            // a Mega Drive pad answers; it has six buttons
    uint32_t buttons;           // PAD_ bits
    uint8_t in[8];              // the lines as read, TH high and low in turn: up, down, left, right, TL, TR. 0: pressed
} pad_t;

// A pad puts A and Start on its lines while TH is low. One with six buttons counts how often TH falls: at the third time it
// pulls up, down, left and right low to show itself, and then, TH high, gives Z, Y, X and Mode there
static inline void pad_decode(pad_t *p)
{
    const uint8_t *in = p->in;
    p->there = !(in[1] & 0x0c);                                 // left and right at once: no thumb does that
    p->six = p->there && !(in[5] & 15) && (in[7] & 15) == 15;
    p->buttons = ~in[0] & 0x3f;                                 // also those of an older joystick
    if (p->there) p->buttons |= (~in[1] & 0x30) << 2;
    if (p->six) p->buttons |= (~in[6] & 15) << 8;
}

void pads_init(void);
void pads_read(pad_t pads[2]);          // takes some 50 us. Not again within 2 ms: a pad has to forget its count
uint32_t switches_read(void);           // BUTTON_ bits. To be called every few ms
const char *pads_wire(int pin, int ms); // as if this GPIO were pulled low. What is wrong, or NULL
