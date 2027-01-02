// Our reading of a pad (main/pads.h) against the emulator's own model of one: every button, alone and in pairs, 3 and 6 buttons
#include "../../components/megadrive/md.c"
#include "../../main/pads.h"
#include <stdio.h>

static pad_t read_pad(int n)
{
    pad_t p;
    md.cpu.t += 20000;                  // it forgets
    md.io_ctrl[n] = 0x40;
    for (int step = 0; step < 8; step++) {
        pad_write(n, step & 1 ? 0 : 0x40);
        md.cpu.t += 50;
        p.in[step] = pad_read(n) & 0x3f;
    }
    pad_write(n, 0x40);
    pad_decode(&p);
    return p;
}

int main(void)
{
    int bad = 0, done = 0;
    for (int n = 0; n < 2; n++)
        for (int six = 0; six < 2; six++)
            for (int a = -1; a < 12; a++)
                for (int b = -1; b < 12; b++) {
                    const uint32_t down = (a < 0 ? 0 : 1 << a) | (b < 0 ? 0 : 1 << b);
                    md.six[n] = six;
                    md.pad[n] = down;
                    const pad_t p = read_pad(n);
                    done++;
                    if (!p.there || p.six != six || p.buttons != (down & (six ? 0xfff : 0xff))) {
                        if (bad++ < 5) printf("pad %d, six %d, down %03x: there %d, six %d, read %03x\n", n, six, down, p.there, p.six, p.buttons);
                    }
                }
    pad_t none = { .in = { 63, 63, 63, 63, 63, 63, 63, 63 } }, stick = { .in = { 46, 46, 46, 46, 46, 46, 46, 46 } };   // nothing; up + TL
    pad_decode(&none);
    pad_decode(&stick);
    bad += none.there || none.buttons || stick.there || stick.buttons != (PAD_UP | PAD_B);
    printf("%d of %d wrong\n", bad, done + 2);
    return bad != 0;
}
