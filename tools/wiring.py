#!/usr/bin/env python3
"""Draw docs/wiring.png: what goes to which pin of the Pico's header (as in main/board.h). Needs Pillow"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

FONT = "C:/Windows/Fonts/segoeuib.ttf"
P1, P2, TH, SW, SND, V, G = "#2f7de1", "#1f9d55", "#8e44ad", "#d9822b", "#c2417c", "#d32f2f", "#222222"
NO = "#9aa0a6"
LEFT = [("54", "Pad 1  plug 1  Up", P1), ("19", "Pad 1  plug 2  Down", P1), ("GND", "GND of pad 1", G), ("18", "Pad 1  plug 3  Left", P1),
        ("17", "Pad 1  plug 4  Right", P1), ("16", "Pad 1  plug 6  B / A", P1), ("15", "Pad 1  plug 9  C / Start", P1), ("GND", "GND of pad 2", G),
        ("14", "BOTH pads  plug 7  Select", TH), ("6", "Pad 2  plug 1  Up", P2), ("5", "Pad 2  plug 2  Down", P2), ("4", "Pad 2  plug 3  Left", P2),
        ("GND", "", G), ("3", "Pad 2  plug 4  Right", P2), ("2", "Pad 2  plug 6  B / A", P2), ("SCL 8", "leave free", NO), ("SDA 7", "leave free", NO),
        ("GND", "", G), ("24", "leave free", NO), ("25", "leave free", NO)]
RIGHT = [("VBUS", "5 V: NOT for the pads!", NO), ("VSYS", "leave free", NO), ("GND", "GND of the HDMI board", G), ("EN", "leave free", NO),
         ("3V3", "BOTH pads  plug 5  Power", V), ("20", "HDMI board  BCK", SND), ("21", "HDMI board  LRC", SND), ("GND", "", G),
         ("22", "HDMI board  DIN", SND), ("23", "Pad 2  plug 9  C / Start", P2), ("RUN", "leave free", NO), ("26", "Switch 1  Menu", SW),
         ("GND", "GND of the switches", G), ("27", "Switch 2  Reset", SW), ("32", "Switch 3  Quieter", SW), ("33", "Switch 4  Louder", SW),
         ("46", "leave free", NO), ("GND", "", G), ("47", "leave free", NO), ("48", "leave free", NO)]

W, H, Y0, STEP = 1500, 1290, 150, 40
img = Image.new("RGB", (W, H), "white")
d = ImageDraw.Draw(img)


def font(n):
    return ImageFont.truetype(FONT, n)


def text(x, y, s, size=22, fill="#222222", anchor="lm"):
    d.text((x, y), s, font=font(size), fill=fill, anchor=anchor)


text(W / 2, 40, "ESP32-P4-Pico: pads, switches and HDMI sound", 34, anchor="mm")
text(W / 2, 84, "Seen from above, with the chips and the USB-C socket at the top. Wire it with the power off.", 22, "#555555", "mm")
d.rounded_rectangle((590, 112, 910, Y0 + 20 * STEP + 16), 18, fill="#15181c")
d.rounded_rectangle((690, 100, 810, 142), 8, fill="#b8bcc2")
text(750, 121, "USB-C", 18, anchor="mm")
text(750, 340, "DISPLAY", 20, "white", "mm")
text(750, 372, "(ribbon)", 18, "#c8ccd2", "mm")
for side, pins in ((0, LEFT), (1, RIGHT)):
    for i, (name, use, colour) in enumerate(pins):
        y = Y0 + 20 + i * STEP
        number = 40 - i if side else i + 1
        x = 888 if side else 612
        d.ellipse((x - 9, y - 9, x + 9, y + 9), fill="#e0b84c")
        text(x + (-18 if side else 18), y, name, 20, "white", "rm" if side else "lm")
        text(925 if side else 575, y, str(number), 20, "#555555", "lm" if side else "rm")
        if use:
            box = (965, y - 17, 1440, y + 17) if side else (60, y - 17, 535, y + 17)
            d.rounded_rectangle(box, 8, fill=colour if colour != NO else "#eceef0")
            text(box[0] + 14, y, use, 21, "white" if colour != NO else "#777777")
y = 1010
text(60, y, "The pad's plug, as on the console (male, its pins towards you)", 22)
d.polygon([(90, y + 40), (430, y + 40), (400, y + 170), (120, y + 170)], outline="#222222", width=4)
for i in range(5):
    x = 130 + i * 65
    d.ellipse((x - 20, y + 57, x + 20, y + 97), fill=V if i == 4 else "#444444")
    text(x, y + 77, str(i + 1), 22, "white", "mm")
for i in range(4):
    x = 162 + i * 65
    d.ellipse((x - 20, y + 115, x + 20, y + 155), fill=G if i == 2 else TH if i == 1 else "#444444")
    text(x, y + 135, str(i + 6), 22, "white", "mm")
for i, s in enumerate(("1 Up   2 Down   3 Left   4 Right", "5 Power 3.3 V   6 B / A   7 Select", "8 GND   9 C / Start")):
    text(470, y + 62 + i * 38, s, 22)
text(920, y, "Take care", 22, V)
for i, s in enumerate(("Pads get 3.3 V from header pin 36, never 5 V:", "5 V on a pad's lines would damage the P4.",
                       "Go by the numbers moulded into the plug: a female", "or the back of a male has them mirrored.",
                       "Switches: one side to its pin, the other to GND.")):
    text(920, y + 38 + i * 34, s, 20, "#333333")
text(60, 1240, "HDMI board: use the pins by their names on the board. Its GND already comes over the ribbon; one more short wire helps the sound signals.", 20, "#555555")
out = Path(__file__).resolve().parents[1] / "docs" / "wiring.png"
out.parent.mkdir(exist_ok=True)
img.save(out)
print(out)
