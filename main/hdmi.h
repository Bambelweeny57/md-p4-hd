// The LT8912B on Adafruit's board: takes the DSI picture, and sends it to the TV as HDMI
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "driver/i2c_master.h"
#include "esp_err.h"

typedef struct { int width, h_front, h_sync, h_back, height, v_front, v_sync, v_back, vic; } hdmi_timing_t;

// Says in the log what is on the bus, and what the TV tells of itself. The DSI picture should be running
esp_err_t hdmi_init(i2c_master_bus_handle_t bus, const hdmi_timing_t *t);
void hdmi_set_timing(const hdmi_timing_t *t);       // when it changes between 60 and 50 Hz
esp_err_t hdmi_sound(bool on);                      // I2S, 48 kHz in slots of 32 bits
void hdmi_poll(void);                               // about once a second: is a TV there?
// For trying things from the PC. bank 0 to 2: 0x48 (main), 0x49 (DSI), 0x4a (packets and sound)
esp_err_t hdmi_read(int bank, uint8_t reg, uint8_t *v);
esp_err_t hdmi_write(int bank, uint8_t reg, uint8_t v);
