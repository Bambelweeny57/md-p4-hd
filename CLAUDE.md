# md-p4-hd - working notes for Claude

A **Mega Drive emulator for the TV**: **Waveshare ESP32-P4-Pico**, HDMI through **Adafruit's LT8912B board** (product 6539, DSI to HDMI).
Started 2026-12-29 from `../md-touch4` (the handheld), whose CLAUDE.md explains the emulator, its timing and the tests. `../md-tang-hd` is the FPGA one.
General preferences, machines and workflow (branch + compare link, commit only when asked, tell before flashing): `~/.claude/CLAUDE.md`.

The user's rule: **write it all ourselves**; others' code (Adafruit's LT8912B library, Espressif's driver) only for reference. Games are never committed.
The user's Pico is on **COM22** (console 2,000,000 baud); they said yes to flashing it freely (2026-12-29), still say so when it happens.
`components/` is a copy of md-touch4's: a fix in one belongs in the other too.

## Board (measured 2026-12-29, and from Waveshare's schematic)
- ESP32-P4 **rev 3.2**, 32 MB PSRAM at 250 MHz, 32 MB flash. Codec ES8311 + speaker connector, microSD: same pins as the handheld (`main/board.h`).
- DSI socket: 22 pins, Raspberry Pi 5 layout. It is numbered from the other end than Adafruit's (Pico n = Adafruit 23 - n); the signals agree.
  The cable carries 3.3 V, GND, I2C (GPIO7/8) and 2 lanes. Adafruit's RST and HPD are not connected on the Pico: perhaps a wire for RST.
  The user has 22-way 0.5 mm 100 mm cables with contacts on opposite faces. **Meter check before power**: 3.3 V to 3.3 V, GND to GND, no short.
- 4 pin USB connector P1 (MX1.25): VCC_5V, D-, D+, GND, the high speed OTG port: enough for a USB-A socket and the user's DualShock 4 (054C:09CC).
- Header, free GPIOs: 2-6, 14-19, 23, 26, 27, 32, 33, 54. 46-48 look to be on the SD card's supply. 7 and 8 are I2C. 20-22 are our HDMI sound.

## How it works
- 1280 x 720, CTA-861 timing. The pixel clock is the **audio PLL**, set to 74.154 MHz: 59.9227 Hz (50 Hz games: 73.807 MHz, 49.7015 Hz), so vsync
  keeps the time as on the handheld. The PLL can only be changed while it has one holder: `display.c` gives its own hold up. So I2S must not use it.
- The PPA enlarges the picture 3 times (960 x 672 or 720) in about 7 ms. Borders are only made black when the layout changes (`display_layout`).
- Frame buffers RGB565, sent as RGB888, lanes at 1000 Mbit/s (890 needed).
- Sound: one I2S port with 48 kHz, 16 bits in 32-bit slots, goes to the codec and to header pins 35 BCK, 34 LRC, 32 DIN (GPIO20, 21, 22).
- The menu is the handheld's 800 x 480 one, shown 1.5 times its size, worked with buttons. For now only the PC presses them.

## Results (2026-12-29, no HDMI board yet)
- Virtua Fighter 2, Contra, OutRun, Turbo OutRun, Vectorman, Thunder Force 3, Sonic 2 (50 Hz): no late frames, no sound gaps.
- A frame takes 9 to 15 ms of core 1's 16.7: up to 15.2 on average in Turbo OutRun, one frame of 17.9 in Vectorman. Little is left: measure after changes.
- The sound gaps (Vectorman, 9 in 10 minutes) were not a lack of time: `sound_play` lost part of a sample every frame, so the queue ran dry every
  74 s at 60 Hz and every 12 s at 50 Hz, in any game. Fixed 2026-12-29 (in md-touch4 too, not yet flashed there): Vectorman 5 minutes, frames up to
  16.9 ms, no gaps. The log's "least queued" shows it: it should stay level (1400 to 2300 seen), below 480 is a gap.
- Sound heard from the Pico's speaker by the user (2026-12-29); rather quiet at volume 7 of 10.
- SD card (2026-12-29, the handheld's own: it shares the `.srm` saves): mounts at 40 MHz, lists, games load (2 MB in 0.3 s) and match the PC's, settings are written.
- Seen once: "underrun" from the DSI driver, as Vectorman loaded and 50 went to 60 Hz; not in 15 more loads, 8 with a change of clock. Look on the TV.
- Not tried: anything on a TV.

## Tools
- `tools/idf.ps1 build`, `tools/idf.ps1 -p COM22 -b 2000000 flash`; `tools/link.py` (run games, press buttons, `tv FILE` for a screenshot), `tools/log.py`, `tools/profile.py`.
- Games for trying: `../md-touch4/games` (the user's own, never copied into git).

## To do
- [ ] LT8912B: set it up over I2C (0x48, 0x49, 0x4a), read the TV's EDID, sound on. Does the TV take 59.92 and 49.70 Hz?
- [ ] Pads: USB (DualShock 4), or two 9 pin ports on the header (7 wires each)
- [ ] A menu drawn for 1280 x 720: more games at once, sharp letters, perhaps pictures
- [ ] The user's other P4 board, when it comes: needs chip revision 3 and a DSI socket
