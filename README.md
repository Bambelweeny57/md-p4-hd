# md-p4-hd

**A Mega Drive emulator for the TV, on an ESP32-P4.** Work in progress: games run on the TV, with sound, switches and one pad; the second pad is not yet tried with real wires.

A Waveshare [ESP32-P4-Pico](https://docs.waveshare.com/ESP32-P4-Pico) makes a 1280 x 720 picture at the console's own 59.92 Hz (or 49.70 for European games). An Adafruit [LT8912B board](https://learn.adafruit.com/adafruit-lt8912b-dsi-to-dvi-converter) turns it into HDMI.

The emulator is our own, from the handheld [md-touch4](https://github.com/Bambelweeny57/md-touch4).

If the TV cuts the edges of the picture off, look for "Just Scan", "Screen Fit" or "Overscan: Off" in its own menu, or choose a smaller 16:9 under Settings, Picture. Loudness and Bass are there too.

No games are included. Build with ESP-IDF 6.1 or newer, for chip revision 3 of the ESP32-P4: `idf.py build flash`.

## Wiring

![What goes to which pin of the Pico's header](docs/wiring.png)

Wire it with the power off. The HDMI board's picture comes over the 22-way ribbon between the two DSI sockets; the rest goes to the Pico's header. Header pins are counted as on the diagram: 1 at the top left, next to the USB-C socket, 40 opposite.

**Pads get 3.3 V, never 5 V: 5 V on their lines would damage the ESP32-P4.** Go by the numbers moulded into the 9 pin plug; seen from the back they are mirrored.

### Pads (9 pin male plugs, as on the console)

| Plug pin | Line | Pad 1: header pin (GPIO) | Pad 2: header pin (GPIO) |
|---|---|---|---|
| 1 | Up | 1 (54) | 10 (6) |
| 2 | Down | 2 (19) | 11 (5) |
| 3 | Left | 4 (18) | 12 (4) |
| 4 | Right | 5 (17) | 14 (3) |
| 5 | Power | **36 (3V3)** | **36 (3V3)** |
| 6 | B / A | 6 (16) | 15 (2) |
| 7 | Select | 9 (14) | 9 (14), the same pin |
| 8 | GND | 3 | 8 |
| 9 | C / Start | 7 (15) | 31 (23) |

### Switches (each to GND, header pin 28)

| Switch | Header pin (GPIO) |
|---|---|
| Menu | 29 (26) |
| Reset | 27 (27) |
| Speaker quieter | 26 (32) |
| Speaker louder | 25 (33) |

### HDMI sound (to the LT8912B board's own header)

| HDMI board | Header pin (GPIO) |
|---|---|
| BCK | 35 (20) |
| LRC | 34 (21) |
| DIN | 32 (22) |
| GND | 38 |

### Trying it

With a PC on the Pico's "USB TO UART" socket, `tools/link.py pads 60` shows for a minute what is pressed (it needs pyserial, and the port in `PORT`).

## Licence

MIT, see [LICENSE](LICENSE). Mega Drive is a trademark of Sega, who have nothing to do with this project.
