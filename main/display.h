// The TV's picture: 1280 x 720, over DSI. Pictures are enlarged by the PPA into one of three frame buffers, and shown from
// the next refresh on.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "driver/i2c_master.h"
#include "esp_err.h"

#define VIEW_W 1280
#define VIEW_H 720

typedef struct { uint32_t frames; uint32_t min_us, max_us; int64_t last_us; } display_stats_t;

esp_err_t display_init(void);
esp_err_t display_connect(i2c_master_bus_handle_t bus);  // the HDMI board, once the picture runs
// Enlarge w x h pixels of a picture (RGB565, lines of stride pixels) to out_w x out_h at x, y of the
// view, into the back buffer. picture: aligned to 128 bytes
esp_err_t display_picture(const uint16_t *picture, int stride, int w, int h, int x, int y, int out_w, int out_h);
// Is what was drawn last in the back buffer laid out the same? If not, it is made black: the borders need no drawing each time
void display_layout(uint32_t layout);
// Show the back buffer. Waits until the refresh before has taken the last one: this keeps the time
void display_flip(void);
void display_set_pal(bool pal);             // refresh at 49.70 Hz instead of 59.92
void display_read(uint16_t *view);          // what is on show: VIEW_W x VIEW_H
void display_get_stats(display_stats_t *s);
double display_nominal_hz(void);
