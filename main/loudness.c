// A low shelf filter for the bass, then a gain, then a limiter: when a peak would pass the top, everything is turned
// down at once and comes back slowly. So nothing is ever cut off, and quiet games gain the most.
#include "loudness.h"
#include <math.h>

#define RATE        48000.0f
#define SHELF_HZ    180.0f          // a TV's speakers give little below 100 Hz: lift what they can play too
#define TOP         31000.0f
#define RELEASE     (1 / (0.3f * RATE))

static const float gain_db[3] = { 0, 6, 10 }, bass_db[3] = { 0, 5, 9 };

void loudness_run(int16_t *samples, int n, int louder, int bass)
{
    static int set = -1;
    static float gain, b0, b1, b2, a1, a2, held, z[2][2];
    if (!louder && !bass) { set = -1; return; }
    if (set != louder * 3 + bass) {
        if (set < 0) { held = 0; z[0][0] = z[0][1] = z[1][0] = z[1][1] = 0; }
        set = louder * 3 + bass;
        gain = powf(10, gain_db[louder] / 20);
        const float a = powf(10, bass_db[bass] / 40), w = 2 * (float)M_PI * SHELF_HZ / RATE, c = cosf(w);
        const float q = sinf(w) * sqrtf(a) * sqrtf(2), a0 = (a + 1) + (a - 1) * c + q;
        b0 = a * ((a + 1) - (a - 1) * c + q) / a0;
        b1 = 2 * a * ((a - 1) - (a + 1) * c) / a0;
        b2 = a * ((a + 1) - (a - 1) * c - q) / a0;
        a1 = -2 * ((a - 1) + (a + 1) * c) / a0;
        a2 = ((a + 1) + (a - 1) * c - q) / a0;
    }
    for (int i = 0; i < n; i++, samples += 2) {
        float v[2];
        for (int k = 0; k < 2; k++) {
            const float x = samples[k] * gain, y = b0 * x + z[k][0];
            z[k][0] = b1 * x - a1 * y + z[k][1];
            z[k][1] = b2 * x - a2 * y;
            v[k] = y;
        }
        const float l = fabsf(v[0]), r = fabsf(v[1]), peak = l > r ? l : r;
        held = peak > held ? peak : held + (peak - held) * RELEASE;
        const float down = held > TOP ? TOP / held : 1;         // the same for both sides: nothing moves across
        samples[0] = v[0] * down;
        samples[1] = v[1] * down;
    }
}
