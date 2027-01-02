// Louder, and more bass, for a TV's small speakers. Changes the samples in place; with both at 0 they stay as they are
#pragma once
#include <stdint.h>

void loudness_run(int16_t *samples, int n, int louder, int bass);   // n pairs at 48 kHz; the settings, 0 to 2
