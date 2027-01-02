// loudness_run IN.raw OUT.raw LOUDER BASS: 48 kHz, stereo, 16 bits, a frame (801 pairs) at a time as on the board
#include <stdio.h>
#include <stdlib.h>
#include "../../main/loudness.h"

int main(int argc, char **argv)
{
    if (argc < 5) return 1;
    FILE *in = fopen(argv[1], "rb"), *out = fopen(argv[2], "wb");
    if (!in || !out) return 1;
    int16_t s[2 * 801];
    for (size_t n; (n = fread(s, 4, 801, in)) > 0;) {
        loudness_run(s, n, atoi(argv[3]), atoi(argv[4]));
        fwrite(s, 4, n, out);
    }
    return fclose(in) | fclose(out);
}
