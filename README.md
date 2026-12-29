# md-p4-hd

**A Mega Drive emulator for the TV, on an ESP32-P4.** Work in progress: it runs, but the HDMI board is still to be connected.

A Waveshare [ESP32-P4-Pico](https://docs.waveshare.com/ESP32-P4-Pico) makes a 1280 x 720 picture at the console's own 59.92 Hz (or 49.70 for European games). An Adafruit [LT8912B board](https://learn.adafruit.com/adafruit-lt8912b-dsi-to-dvi-converter) is to turn it into HDMI, with sound.

The emulator is our own, from the handheld [md-touch4](https://github.com/Bambelweeny57/md-touch4).

No games are included. Build with ESP-IDF 6.1 or newer, for chip revision 3 of the ESP32-P4: `idf.py build flash`.

## Licence

MIT, see [LICENSE](LICENSE). Mega Drive is a trademark of Sega, who have nothing to do with this project.
