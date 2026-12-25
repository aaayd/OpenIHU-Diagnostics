#!/usr/bin/env python3
"""Draws the icons of the screens from Google's Material Icons font (Apache 2.0), and the app's own icon.

  python tools/make-icons.py <MaterialIcons-Regular.ttf> <MaterialIcons-Regular.codepoints>

The unit's Qt cannot tint pictures, so each icon exists in light (-l) and dark (-d) ink; those that stand for a state also
in the state's colour for the dark (-sl) and the light theme (-sd). Needs Pillow. The results are in the repository."""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAMES = """dashboard fact_check show_chart developer_board history tablet_android usb settings check_circle warning error report info help_outline sync link link_off lock
star star_border search close arrow_back play_arrow pause stop fiber_manual_record flag delete edit refresh chevron_right fullscreen battery_charging_full thermostat opacity
filter_alt science speed note_add compare_arrows add remove expand_more backspace arrow_upward visibility bookmark zoom_in zoom_out trending_up hub""".split()
STATES = dict(check_circle=("#3fc258", "#0a7d1a"), warning=("#fbb315", "#8a5a00"), error=("#ff8a7a", "#b3261e"), report=("#ff8a7a", "#b3261e"), info=("#9fd0e0", "#00687a"), help_outline=("#a9b0b4", "#5c6468"),
              fiber_manual_record=("#ff8a7a", "#b3261e"), star=("#fbb315", "#8a5a00"), sync=("#9fd0e0", "#00687a"), lock=("#fbb315", "#8a5a00"), science=("#1b1400", "#1b1400"))


def draw(font, code, ink, size=64):
    big = Image.new("RGBA", (size * 4, size * 4), ink + "00")
    ImageDraw.Draw(big).text((0, 0), chr(code), font=font, fill=ink + "ff")
    return big.resize((size, size), Image.LANCZOS)


def app_icon(size, back=True):
    k = 8
    im = Image.new("RGBA", (size * k, size * k), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    s = size * k
    if back:
        d.rounded_rectangle((0, 0, s - 1, s - 1), s * 0.22, fill="#0f3a44")
    pts = [(0.14, 0.54), (0.32, 0.54), (0.41, 0.28), (0.54, 0.75), (0.63, 0.46), (0.69, 0.54), (0.86, 0.54)]      # a trace: rest, a deflection, rest
    w = int(s * 0.075)
    p = [(x * s, y * s) for x, y in pts]
    d.line(p, fill="#a9e4f0", width=w, joint="curve")
    for x, y in (p[0], p[-1]):
        d.ellipse((x - w / 2, y - w / 2, x + w / 2, y + w / 2), fill="#a9e4f0")
    return im.resize((size, size), Image.LANCZOS)


def main():
    points = dict(l.split() for l in open(sys.argv[2], encoding="utf-8"))
    font = ImageFont.truetype(sys.argv[1], 256)
    out = os.path.join(HERE, "qml", "icons")
    os.makedirs(out, exist_ok=True)
    for f in os.listdir(out):
        os.remove(os.path.join(out, f))
    for n in NAMES:
        c = int(points[n], 16)
        draw(font, c, "#e6e9ea").save(os.path.join(out, n + "-l.png"), optimize=True)
        draw(font, c, "#1a1c1d").save(os.path.join(out, n + "-d.png"), optimize=True)
        if n in STATES:
            draw(font, c, STATES[n][0]).save(os.path.join(out, n + "-sl.png"), optimize=True)
            draw(font, c, STATES[n][1]).save(os.path.join(out, n + "-sd.png"), optimize=True)
    a = os.path.join(HERE, "assets")
    for name, size, back in (("app_pane.png", 84, True), ("icon.png", 84, True), ("mini.png", 80, True), ("tile_icon.png", 176, True)):
        app_icon(size, back).save(os.path.join(a, name), optimize=True)


main()
