// Waveshare ESP32-P4-Pico, with Adafruit's LT8912B board (DSI to HDMI) on its DSI socket
#pragma once

#define LDO_DSI         3           // 2.5 V for the MIPI PHY
#define LDO_SD          4           // the card's I/O

// I2C: the codec (ES8311 at 0x18), and through the DSI cable the LT8912B (0x48 to 0x4a)
#define PIN_I2C_SDA     7
#define PIN_I2C_SCL     8

// Sound: to the codec on the board, and the same signals to three pins of the header for the HDMI board
#define PIN_I2S_MCLK    13
#define PIN_I2S_BCLK    12
#define PIN_I2S_WS      10
#define PIN_I2S_DOUT    9
#define PIN_HDMI_BCK    20          // header pin 35
#define PIN_HDMI_LRC    21          // header pin 34; pin 33 next to it is GND
#define PIN_HDMI_DIN    22          // header pin 32

#define PIN_AMPLIFIER   53          // high = on

// microSD, SDMMC slot 0
#define PIN_SD_CLK      43
#define PIN_SD_CMD      44
#define PIN_SD_D0       39
#define PIN_SD_D1       40
#define PIN_SD_D2       41
#define PIN_SD_D3       42

// Pads: 9 pin plugs, 3.3 V on their pin 5 (never 5 V: these pins do not stand it). Up, down, left, right, TL (B, A), TR (C, Start):
// plug pins 1, 2, 3, 4, 6, 9. TH, plug pin 7, goes to both. In brackets the header's pins
#define PINS_PAD_1          { 54, 19, 18, 17, 16, 15 }      // (1, 2, 4, 5, 6, 7)
#define PINS_PAD_2          { 6, 5, 4, 3, 2, 23 }           // (10, 11, 12, 14, 15, 31)
#define PIN_PADS_TH         14                              // (9)
// Switches to GND
#define PIN_SWITCH_MENU     26                              // (29)
#define PIN_SWITCH_RESET    27                              // (27)
#define PIN_SWITCH_QUIETER  32                              // (26)
#define PIN_SWITCH_LOUDER   33                              // (25)
