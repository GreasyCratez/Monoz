#!/usr/bin/env python3
"""Monoz's MPC touch-screen skin: an olive field-radio panel between mahogany end cheeks, and the board behind it.

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview

Writes skins/ (TUI.json, Q-Links.json, PNGs; the SDK copies it into the plugin folder) and offline renders of
every page (the MPC's own bars drawn grey, Q-Link frames drawn in on the "(frames)" copies).

The look
  * Playing pages: one olive powder-coated panel, cream print, sections in printed frames, cream pointer knobs,
    chrome bat switches with a red lamp, red LED windows for every live value.
  * GUTS: the same instrument with the panel off: a green board with the filter sockets, the colour stage, the
    oscillator and envelope models, cream trim pots and jumpers. A lit path shows how the two filters are wired.

The layout
  * Four blocks a page. A block is one Q-Link bank: a column of four controls read top to bottom (the MPC's four
    Q-Links are a column), with the block's switches and lists beside it as touch controls.
  * Seven pages on five function keys: SYNTH, TONE | ENV, MOD | GUTS | SEQ | FX.

The maker's logo is the Greasy.wtf mark (tools/gc_mark.py), never the name set in a font.
"""
import json
import math
import os
import random
import shutil
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = os.path.join(HERE, "fonts")
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402

W, H = 1280, 628
SS = 3

# ---- colours ----------------------------------------------------------------------------------------
PANEL_TOP, PANEL_BOT = (0x3b, 0x41, 0x30), (0x2c, 0x31, 0x24)      # olive drab powder coat
WOOD = (0x7a, 0x33, 0x1d)                                           # mahogany cheeks
CHEEK = 12
FRAME = (0xd8, 0xd2, 0xb8)
TEXT = (0xf3, 0xee, 0xdc)                                           # cream print
MUTED = (0xb9, 0xb8, 0x9f)
WELL = (0x0a, 0x05, 0x04)
VALUE = (0xff, 0x52, 0x36)                                          # red LED
LAMP = (0xff, 0x3a, 0x26)
CREAM = (0xea, 0xe1, 0xc6)                                          # knobs
INK = (0x1b, 0x1c, 0x17)
PLATE_TOP, PLATE_BOT = (0xe6, 0xdf, 0xc8), (0xbf, 0xb7, 0x9c)       # enamelled nameplate
PCB_TOP, PCB_BOT = (0x2f, 0x5a, 0x40), (0x24, 0x48, 0x33)           # the board
TRACE = (0x45, 0x7a, 0x58)
SILK = (0xee, 0xf2, 0xe6)
PAD = (0xc9, 0xb0, 0x62)
BG = PANEL_BOT

# ---- geometry ---------------------------------------------------------------------------------------
BLOCK_X0, BLOCK_W, BLOCK_GAP = 22, 302, 9
BLOCK_Y, BLOCK_H = 66, 554
KCOL_X, CELL_W, CELL_H, CELL_PITCH = 6, 142, 125, 129
CELL_Y0 = 34
SIDE_X, SIDE_W = 152, 146
KNOB = 76
KNOB_FRAMES = 101
VAL_Y, VAL_H = 97, 27
LABEL_Y = 86
SW_W, SW_H = 64, 72
RB_W, RB_H = 48, 48

# ---- pages ------------------------------------------------------------------------------------------
# cell kinds: k knob, l list (drag or double-tap), t toggle, r radio (one small key per choice)
def k(n, label=None): return ("k", n, label or n)
def l(n, label=None): return ("l", n, label or n)
def t(n, label=None): return ("t", n, label or n)
def r(n, label, keys): return ("r", n, label, keys)

BUS = ["OFF", "DIR", "WHL"]

PAGES = [
    # key, sub, tab, style, blocks: (title, [bank of up to four], [side], [second side])
    (0, 0, "SYNTH", "panel", [
        ("OSCILLATOR A", [l("A Octave", "Octave"), k("A Tune", "Tune"), k("A Fine", "Fine"), k("A PW", "Pulse Width")],
         [t("A Saw", "Saw"), t("A Pulse", "Pulse"), t("A Sync", "Sync")]),
        ("OSCILLATOR B", [l("B Octave", "Octave"), k("B Tune", "Tune"), k("B Fine", "Fine"), k("B PW", "Pulse Width")],
         [t("B Saw", "Saw"), t("B Tri", "Triangle"), t("B Pulse", "Pulse"), t("B Lo Freq", "Lo Freq"), t("B Kbd", "Keyboard")]),
        ("MIXER", [k("Osc A"), k("Osc B"), k("Sub A"), k("Sub B")], [k("Noise"), k("Feedback")]),
        ("FILTER 1", [k("Cutoff"), k("Reso", "Resonance"), k("Env Amt", "Envelope"), k("Key Amt", "Keyboard")],
         [k("Audio Mod"), k("Env Vel", "Velocity"), l("Filter 1", "Circuit")]),
    ]),
    (0, 1, "TONE", "panel", [
        ("FILTER 2", [k("Cutoff 2", "Cutoff"), k("Reso 2", "Resonance"), k("Env Amt 2", "Envelope"), k("Key Amt 2", "Keyboard")],
         [l("Filter 2", "Circuit"), r("Routing", "Routing", ["F1", "1>2", "2>1", "PAR"]), k("Balance")]),
        ("COLOR", [l("Color", "Stage"), l("Color Pos", "Position"), k("Color Amt", "Amount"), k("Color Tone", "Tone")], []),
        ("UNSTABLE", [k("Starve"), k("Slop"), k("Punch"), k("Drive")], [t("Overload"), t("Scream")]),
        ("PLAY", [k("Glide"), k("Bend Range", "Bend"), k("Press Cut", "Pressure"), k("Amp Vel", "Velocity")],
         [t("Glide Auto", "Auto Glide"), t("Retrig", "Retrigger"), t("Repeat"), t("Drone")]),
    ]),
    (1, 0, "ENV", "panel", [
        ("FILTER ENVELOPE", [k("F Attack", "Attack"), k("F Decay", "Decay"), k("F Sustain", "Sustain"), k("F Release", "Release")],
         [l("F Env Model", "Model")]),
        ("AMP ENVELOPE", [k("A Attack", "Attack"), k("A Decay", "Decay"), k("A Sustain", "Sustain"), k("A Release", "Release")],
         [l("A Env Model", "Model")]),
        ("MOD ENVELOPE", [k("M Delay", "Delay"), k("M Attack", "Attack"), k("M Decay", "Decay"), k("M Amount", "Amount")],
         [l("M Dest", "Goes To"), t("M Repeat", "Repeat")]),
        ("LFO 2", [k("LFO2 Rate", "Rate"), k("LFO2 Amt", "Amount"), l("LFO2 Shape", "Shape"), l("LFO2 Dest", "Goes To")], []),
    ]),
    (1, 1, "MOD", "panel", [
        ("SOURCES", [k("Mod F.Env", "Filter Env"), k("Mod Osc B", "Osc B"), k("Mod LFO", "LFO"), k("LFO Rate", "LFO Rate")],
         [t("F.Env Wheel", "Env > Wheel"), t("Osc B Wheel", "B > Wheel"), t("LFO Wheel", "LFO > Wheel")]),
        ("LFO SHAPE", [], [t("LFO Saw", "Saw"), t("LFO Tri", "Triangle"), t("LFO Square", "Square")],
         [t("LFO Sync", "Clock Sync"), t("LFO Key", "Key Reset"), t("LFO Invert", "Invert")]),
        ("DESTINATIONS", [], [r("To A Freq", "Osc A Freq", BUS), r("To A PW", "Osc A Pulse Width", BUS), r("To B Freq", "Osc B Freq", BUS),
                              r("To B PW", "Osc B Pulse Width", BUS), r("To Filter", "Filter Cutoff", BUS)]),
        ("KEYS", [], [r("Priority", "Note Priority", ["LOW", "HIGH", "LAST"]), t("Hold")]),
    ]),
    (2, 0, "GUTS", "pcb", None),
    (3, 0, "SEQ", "panel", [
        ("STEPS 1-4", [k("Step 1", "1"), k("Step 2", "2"), k("Step 3", "3"), k("Step 4", "4")], [t("Seq", "Sequencer"), t("Hold")]),
        ("STEPS 5-8", [k("Step 5", "5"), k("Step 6", "6"), k("Step 7", "7"), k("Step 8", "8")], [k("Seq Length", "Length"), l("Clock")]),
        ("STEPS 9-12", [k("Step 9", "9"), k("Step 10", "10"), k("Step 11", "11"), k("Step 12", "12")], [k("Gate"), l("Arp", "Arpeggio")]),
        ("STEPS 13-16", [k("Step 13", "13"), k("Step 14", "14"), k("Step 15", "15"), k("Step 16", "16")], [k("Arp Octaves", "Arp Range")]),
    ]),
    (4, 0, "FX", "panel", [
        ("DELAY", [k("Dly Time", "Time"), k("Dly Regen", "Regen"), k("Dly Mod", "Wobble"), k("Dly Mix", "Mix")],
         [t("Dly Sync", "Clock Sync"), k("Dly Tone", "Tone")]),
        ("REVERB", [k("Rev Decay", "Decay"), k("Rev Tone", "Tone"), k("Rev Mix", "Mix"), k("Width")], []),
        ("OUTPUT", [k("Low"), k("High"), k("Drive"), k("Level")], []),
        None,
    ]),
]

GUTS = [
    ("FILTER SOCKETS", [l("Filter 1", "Socket 1"), l("Filter 2", "Socket 2"), l("Routing", "Wiring")], [k("Balance", "Balance")]),
    ("COLOR STAGE", [l("Color", "Circuit"), l("Color Pos", "Position"), k("Color Amt", "Amount")], [k("Color Tone", "Tone")]),
    ("MODELS", [l("Osc A Model", "Osc A"), l("Osc B Model", "Osc B"), l("F Env Model", "Filter Env")],
     [l("A Env Model", "Amp Env"), l("Priority", "Note Priority")]),
    ("TRIM", [k("Slop"), k("Punch"), k("Starve")], [t("Overload"), t("Scream"), t("LFO Invert", "LFO Inv")]),
]
GUTS_Y = 180                # the top of the GUTS blocks (the wiring picture sits above)
ROUTE_R = (356, 72, 600, 68)
CPOS_R = (356, 142, 600, 30)

FKEY_LABELS = ["SYNTH", "ENV", "GUTS", "SEQ", "FX", ""]
FKEY_SUBS = ["SYNTH · TONE", "ENV · MOD", "", "", "", ""]
SUBS = {0: ["SYNTH", "TONE"], 1: ["ENV", "MOD"]}
BIPOLAR = {"A Tune", "A Fine", "B Tune", "B Fine", "Env Amt", "Env Amt 2", "M Amount", "LFO2 Amt", "Press Cut", "Low", "High"}

# Program-mode Q-Links, as four columns read top to bottom.
PROGRAM_COLUMNS = [
    ["Cutoff", "Reso", "Env Amt", "Feedback"],
    ["Cutoff 2", "Reso 2", "Color Amt", "Glide"],
    ["F Decay", "F Sustain", "A Decay", "A Release"],
    ["Osc A", "Osc B", "Sub A", "Level"],
]


# =====================================================================================================
# TUI JSON helpers
# =====================================================================================================
class Pairs(list):
    """An object written from (key, value) pairs, so a key can appear twice."""


def emit(obj, indent=0):
    pad, pad2 = " " * indent, " " * (indent + 1)
    if isinstance(obj, Pairs):
        items = list(obj)
    elif isinstance(obj, dict):
        items = list(obj.items())
    elif isinstance(obj, (list, tuple)):
        if not obj:
            return "[]"
        return "[\n" + ",\n".join(pad2 + emit(v, indent + 1) for v in obj) + "\n" + pad + "]"
    elif isinstance(obj, bool):
        return "true" if obj else "false"
    elif isinstance(obj, (int, float)):
        return repr(obj)
    else:
        return json.dumps(obj, ensure_ascii=False)
    if not items:
        return "{}"
    return "{\n" + ",\n".join(pad2 + json.dumps(kk) + ": " + emit(v, indent + 1) for kk, v in items) + "\n" + pad + "}"


def rect_str(rc):
    return " ".join("%g" % round(v, 1) for v in rc)


def hexc(rgb, a=255):
    return "%02x%02x%02x%02x" % ((a,) + tuple(rgb))


def bounds(rc, focus="No", invalid="Show", when="Always"):
    return {"version": 1, "acceptsHWFocus": focus, "showWhenDataModelInvalid": invalid,
            "whenVisible": when, "boundsType": "Absolute", "bounds": rect_str(rc)}


def entry(name, kind, data, rc, remap=(), **kw):
    return {"version": 2,
            "componentData": {"version": 1, "name": name, "type": kind, "data": data},
            "handle remapping": {"version": 1, "map": [{"key": a, "value": b} for a, b in remap]},
            "bounds": bounds(rc, **kw)}


def component(actions, children, colour="00000000"):
    side = {"version": 1, "colour": colour, "image": ""}
    return {"version": 2, "actions": actions,
            "backgroundData": {"version": 1, "focussed": dict(side), "unfocussed": dict(side)},
            "ignoreMousePresses": False, "disableCoarseDataWheel": False, "componentsData": children}


def action(on, handler, extra=""):
    return {"version": 1, "onAction": on, "handler": handler, "handleName": "Data", "additionalData": extra}


def touch_actions(overlay_name):
    acts = [action("Mouse Down", "Q-Link")]
    if overlay_name:
        acts.append(action("Double Click", "Show Overlay", overlay_name))
        acts.append(action("Enter Pressed", "Show Overlay", overlay_name))
    return acts


def overlay(kind, data_pairs):
    lost = {"version": 1, "onAction": "Focus Lost", "handler": "Focus Lost", "handleName": "Focus Lost", "additionalData": ""}
    data = Pairs([("version", data_pairs[0]), ("version", 1), ("actions", [lost])] + data_pairs[1:])
    comp = component([], [entry("overlay", kind, data, (0, 0, 1280, 800))], "e6120e15")
    comp["ignoreMousePresses"] = True
    return comp


def value_label(size, colour, just="horizontallyCentred verticallyCentred"):
    style = {"version": 1, "font": {"version": 1, "name": "Titillium Web", "style": "SemiBold", "height": float(size)},
             "colour": colour, "justification": just, "case": "Original"}
    return {"version": 1, "textStyle": style, "type": "Value", "handleName": "Data"}


def slug(text):
    return "".join(ch if ch.isalnum() else "_" for ch in text.lower()).strip("_") or "x"


# =====================================================================================================
# Drawing
# =====================================================================================================
_fonts = {}


def font(size, weight="SemiBold"):
    key = (int(size), weight)
    if key not in _fonts:
        _fonts[key] = ImageFont.truetype(os.path.join(FONTS, "TitilliumWeb-%s.ttf" % weight), int(size))
    return _fonts[key]


def text_w(s, f, track=0.0):
    if not track:
        return f.getlength(s)
    return sum(f.getlength(ch) for ch in s) + track * f.size * max(0, len(s) - 1)


def draw_text(d, xy, s, f, fill, track=0.0, anchor="l"):
    """Text with letter spacing (track = em). anchor l / c / r on x; y is the vertical centre."""
    x, y = xy
    w = text_w(s, f, track)
    if anchor == "c":
        x -= w / 2
    elif anchor == "r":
        x -= w
    if not track:
        d.text((x, y), s, font=f, fill=fill, anchor="lm")
        return w
    for ch in s:
        d.text((x, y), ch, font=f, fill=fill, anchor="lm")
        x += f.getlength(ch) + track * f.size
    return w


def fit_text(s, f, w):
    if f.getlength(s) <= w:
        return s
    while s and f.getlength(s + "…") > w:
        s = s[:-1]
    return s + "…"


def big(w, h, colour=(0, 0, 0, 0)):
    return Image.new("RGBA", (int(w * SS), int(h * SS)), colour)


def shrink(img, w, h):
    return img.resize((int(w), int(h)), Image.LANCZOS)


def shadow(im, shape_fn, blur, strength):
    sh = Image.new("L", im.size, 0)
    shape_fn(ImageDraw.Draw(sh), strength)
    sh = sh.filter(ImageFilter.GaussianBlur(blur * SS))
    im.alpha_composite(Image.merge("RGBA", (Image.new("L", im.size, 0),) * 3 + (sh,)))


LIGHT = math.radians(-122)


def knob_strip(bipolar):
    """A cream pointer knob seen from above: a knurled skirt, a smooth domed top, a black index line. The lamp
    stays put while the knob turns. Printed scale: 11 ticks over 270 degrees."""
    s = KNOB
    n = s * SS
    c = (n - 1) / 2.0
    base = big(s, s)
    d = ImageDraw.Draw(base)
    for i in range(11):
        ang = math.radians(135 + 27 * i)
        major = i in (0, 10) or (bipolar and i == 5)
        r0, r1 = (0.43 if major else 0.455) * n, 0.497 * n
        d.line((c + r0 * math.cos(ang), c + r0 * math.sin(ang), c + r1 * math.cos(ang), c + r1 * math.sin(ang)),
               fill=TEXT if major else MUTED, width=int((2.0 if major else 1.3) * SS))
    R = 0.385 * n
    shadow(base, lambda dd, st: dd.ellipse((c - R + 2 * SS, c - R + 4.5 * SS, c + R + 2 * SS, c + R + 4.5 * SS), fill=st), 3.0, 200)
    base_a = np.asarray(base).astype(np.float32) / 255.0
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    dx, dy = xx - c, yy - c
    rr = np.hypot(dx, dy)
    th = np.arctan2(dy, dx)
    L = np.cos(th - LIGHT)
    up = np.clip(L, 0, 1)
    rn = rr / R
    alpha = np.clip((R - rr) / 1.5 + 0.5, 0, 1)
    skirt = rn > 0.80
    edge = (rn > 0.74) & ~skirt
    # the dome: brightest towards the lamp, a soft hot spot, darker at its foot
    hx, hy = math.cos(LIGHT) * 0.33 * R, math.sin(LIGHT) * 0.33 * R
    spot = np.exp(-((dx - hx) ** 2 + (dy - hy) ** 2) / (2 * (0.26 * R) ** 2))
    v_dome = 0.80 + 0.13 * L * np.clip(rn / 0.74, 0, 1) + 0.16 * spot
    v_edge = 0.62 + 0.20 * L
    frames = Image.new("RGBA", (s, s * KNOB_FRAMES), (0, 0, 0, 0))
    cream = np.asarray(CREAM, np.float32) / 255.0
    for i in range(KNOB_FRAMES):
        rot = math.radians(135 + 270 * i / (KNOB_FRAMES - 1))
        fl = np.cos(40 * (th - rot))
        v_skirt = 0.70 + 0.14 * L + (0.05 + 0.07 * up) * fl - 0.10 * np.clip((rn - 0.92) / 0.08, 0, 1)
        v = np.where(skirt, v_skirt, np.where(edge, v_edge, v_dome))
        rgb = v[..., None] * cream[None, None, :]
        rgb[..., 2] *= 0.985 + 0.03 * up
        u = dx * math.cos(rot) + dy * math.sin(rot)
        wdt = np.abs(-dx * math.sin(rot) + dy * math.cos(rot))
        line = (wdt < 0.06 * R) & (u > 0.22 * R) & (u < 0.985 * R)
        rgb[line] = np.asarray(INK, np.float32) / 255.0
        rgb = np.clip(rgb, 0, 1)
        out = base_a.copy()
        out[..., :3] = out[..., :3] * (1 - alpha[..., None]) + rgb * alpha[..., None]
        out[..., 3] = out[..., 3] * (1 - alpha) + alpha
        frames.paste(shrink(Image.fromarray((out * 255 + 0.5).astype(np.uint8), "RGBA"), s, s), (0, i * s))
    return frames


def trim_strip():
    """A board trim pot from above: a cream square body, a brass rotor with a screwdriver slot."""
    s = KNOB
    frames = Image.new("RGBA", (s, s * KNOB_FRAMES), (0, 0, 0, 0))
    c = s * SS / 2
    half = 27 * SS
    base = big(s, s)
    shadow(base, lambda dd, st: dd.rounded_rectangle((c - half + 2 * SS, c - half + 4 * SS, c + half + 2 * SS, c + half + 4 * SS), radius=5 * SS, fill=st), 2.6, 190)
    d = ImageDraw.Draw(base)
    for px in (-1, 0, 1):          # three solder pads under the body
        d.ellipse((c + px * 20 * SS - 5 * SS, c + half - 1 * SS, c + px * 20 * SS + 5 * SS, c + half + 9 * SS), fill=PAD)
    d.rounded_rectangle((c - half, c - half, c + half, c + half), radius=5 * SS, fill=(0xdd, 0xd3, 0xb3), outline=(0x6f, 0x68, 0x50), width=SS)
    d.line((c - half + 4 * SS, c - half + 2.2 * SS, c + half - 4 * SS, c - half + 2.2 * SS), fill=(0xf8, 0xf2, 0xdc), width=SS)
    d.rounded_rectangle((c - half + 3 * SS, c + half * 0.45, c + half - 3 * SS, c + half - 2 * SS), radius=3 * SS, fill=(0xc9, 0xbf, 0x9f))
    R = 19 * SS
    for i in range(11):
        ang = math.radians(135 + 27 * i)
        d.ellipse((c + (R + 4.5 * SS) * math.cos(ang) - SS, c + (R + 4.5 * SS) * math.sin(ang) - SS,
                   c + (R + 4.5 * SS) * math.cos(ang) + SS, c + (R + 4.5 * SS) * math.sin(ang) + SS), fill=(0x55, 0x50, 0x40))
    for i in range(KNOB_FRAMES):
        im = base.copy()
        d = ImageDraw.Draw(im)
        rot = math.radians(135 + 270 * i / (KNOB_FRAMES - 1))
        d.ellipse((c - R, c - R, c + R, c + R), fill=(0xb8, 0x93, 0x3e), outline=(0x5c, 0x45, 0x14), width=SS)
        d.ellipse((c - R * 0.86, c - R * 0.86, c + R * 0.86, c + R * 0.86), fill=(0xd9, 0xb6, 0x58))
        d.arc((c - R * 0.86, c - R * 0.86, c + R * 0.86, c + R * 0.86), 200, 300, fill=(0xf6, 0xe2, 0x9c), width=int(1.6 * SS))
        ux, uy = math.cos(rot), math.sin(rot)
        d.line((c - ux * R * 0.78, c - uy * R * 0.78, c + ux * R * 0.78, c + uy * R * 0.78), fill=(0x3a, 0x2a, 0x08), width=int(4.2 * SS))
        d.polygon((c + ux * R * 0.98, c + uy * R * 0.98, c + ux * R * 0.62 - uy * 5 * SS, c + uy * R * 0.62 + ux * 5 * SS,
                   c + ux * R * 0.62 + uy * 5 * SS, c + uy * R * 0.62 - ux * 5 * SS), fill=(0xf4, 0x3a, 0x28))
        frames.paste(shrink(im, s, s), (0, i * s))
    return frames


def lamp(d, cx, cy, rad, on):
    if on:
        for kk, a in ((2.4, 60), (1.7, 110)):
            d.ellipse((cx - rad * kk, cy - rad * kk, cx + rad * kk, cy + rad * kk), fill=LAMP + (a,))
    d.ellipse((cx - rad * 1.35, cy - rad * 1.35, cx + rad * 1.35, cy + rad * 1.35), fill=(0x8a, 0x8c, 0x86, 255), outline=(0x10, 0x10, 0x0e, 255), width=max(1, SS // 2))
    d.ellipse((cx - rad, cy - rad, cx + rad, cy + rad), fill=(LAMP if on else (0x4a, 0x14, 0x0e)) + (255,))
    d.ellipse((cx - rad * 0.55, cy - rad * 0.6, cx - rad * 0.05, cy - rad * 0.1), fill=((0xff, 0xc8, 0xb8) if on else (0x70, 0x30, 0x26)) + (255,))


def toggle_image(on):
    """A chrome bat switch with a red lamp above it: lever up and lamp lit = on."""
    im = big(SW_W, SW_H)
    cx, cy = SW_W * SS / 2, 46 * SS
    d = ImageDraw.Draw(im, "RGBA")
    lamp(d, cx, 9 * SS, 4.6 * SS, on)
    nut = 15 * SS
    shadow(im, lambda dd, st: dd.ellipse((cx - nut + SS, cy - nut + 3 * SS, cx + nut + SS, cy + nut + 3 * SS), fill=st), 2.2, 170)
    d = ImageDraw.Draw(im, "RGBA")
    pts = [(cx + nut * math.cos(math.radians(30 + 60 * i)), cy + nut * math.sin(math.radians(30 + 60 * i))) for i in range(6)]
    d.polygon(pts, fill=(0x9a, 0x9d, 0x9a, 255), outline=(0x2a, 0x2b, 0x28, 255))
    d.ellipse((cx - 10 * SS, cy - 10 * SS, cx + 10 * SS, cy + 10 * SS), fill=(0xc9, 0xcc, 0xc8, 255), outline=(0x55, 0x57, 0x53, 255), width=SS)
    d.ellipse((cx - 6.5 * SS, cy - 6.5 * SS, cx + 6.5 * SS, cy + 6.5 * SS), fill=(0x1c, 0x1d, 0x1a, 255))
    sgn = -1 if on else 1
    tip = (cx, cy + sgn * 20 * SS)
    # the lever: thin at the bush, fat at the tip
    shadow(im, lambda dd, st: dd.line((cx + 2 * SS, cy + 3 * SS, tip[0] + 3 * SS, tip[1] + 4 * SS), fill=st, width=int(9 * SS)), 2.0, 130)
    d = ImageDraw.Draw(im, "RGBA")
    for wdt, col in ((10.5, (0x5a, 0x5c, 0x58)), (8.5, (0xcf, 0xd2, 0xce)), (3.5, (0xfb, 0xfc, 0xfa))):
        off = -1.6 * SS if wdt < 5 else 0
        d.line((cx + off, cy, tip[0] + off, tip[1]), fill=col + (255,), width=int(wdt * SS * 0.8))
        rad = wdt * SS * (0.62 if wdt > 5 else 0.3)
        d.ellipse((tip[0] + off - rad, tip[1] - rad, tip[0] + off + rad, tip[1] + rad), fill=col + (255,))
    return shrink(im, SW_W, SW_H)


def jumper_image(on):
    """Three header pins and a jumper cap: cap over the upper pair = on (a lamp beside it says so)."""
    im = big(SW_W, SW_H)
    d = ImageDraw.Draw(im, "RGBA")
    cx = SW_W * SS / 2
    ys = [22 * SS, 40 * SS, 58 * SS]
    d.rounded_rectangle((cx - 10 * SS, ys[0] - 10 * SS, cx + 10 * SS, ys[2] + 10 * SS), radius=3 * SS, fill=(0x16, 0x17, 0x15, 255))
    for y in ys:
        d.rectangle((cx - 3.2 * SS, y - 3.2 * SS, cx + 3.2 * SS, y + 3.2 * SS), fill=(0xd9, 0xc0, 0x6a, 255))
    y0, y1 = (ys[0], ys[1]) if on else (ys[1], ys[2])
    shadow(im, lambda dd, st: dd.rounded_rectangle((cx - 11 * SS, y0 - 6 * SS, cx + 14 * SS, y1 + 10 * SS), radius=3 * SS, fill=st), 1.8, 150)
    d = ImageDraw.Draw(im, "RGBA")
    d.rounded_rectangle((cx - 12 * SS, y0 - 9 * SS, cx + 12 * SS, y1 + 9 * SS), radius=3 * SS, fill=(0x2a, 0x6c, 0xd8, 255), outline=(0x10, 0x30, 0x70, 255), width=SS)
    d.line((cx - 9 * SS, y0 - 6.5 * SS, cx + 9 * SS, y0 - 6.5 * SS), fill=(0x8c, 0xb8, 0xff, 255), width=SS)
    d.rectangle((cx - 6 * SS, (y0 + y1) / 2 - 1.2 * SS, cx + 6 * SS, (y0 + y1) / 2 + 1.2 * SS), fill=(0x16, 0x40, 0x90, 255))
    lamp(d, cx + 24 * SS, 9 * SS, 4.2 * SS, on)
    return shrink(im, SW_W, SW_H)


def key_image(w, h, label, on):
    """A small panel key with a lamp and a legend, for radio groups."""
    im = big(w, h)
    d = ImageDraw.Draw(im, "RGBA")
    x0, y0, x1, y1 = 2 * SS, 2 * SS, (w - 2) * SS, (h - 4) * SS
    d.rounded_rectangle((x0, y0 + 2.5 * SS, x1, y1 + 2.5 * SS), radius=5 * SS, fill=(0x0c, 0x0d, 0x0a, 255))
    d.rounded_rectangle((x0, y0, x1, y1), radius=5 * SS, fill=((0x3c, 0x3d, 0x38) if on else (0x24, 0x25, 0x21)) + (255,),
                        outline=(0x08, 0x08, 0x06, 255), width=int(1.4 * SS))
    d.line((x0 + 6 * SS, y0 + 2.4 * SS, x1 - 6 * SS, y0 + 2.4 * SS), fill=((0x80, 0x81, 0x7a) if on else (0x4c, 0x4d, 0x47)) + (255,), width=SS)
    lamp(d, (x0 + x1) / 2, y0 + 11 * SS, 3.2 * SS, on)
    f = font((17 if w >= 64 else 13) * SS, "Bold")
    draw_text(d, ((x0 + x1) / 2, y0 + 30 * SS), label, f, (TEXT if on else MUTED) + (255,), track=0.04, anchor="c")
    return shrink(im, w, h)


# =====================================================================================================
# Skin model
# =====================================================================================================
class Skin:
    def __init__(self, params):
        self.params = params["params"]
        self.index = {p["name"]: p["index"] for p in self.params}
        if len(self.index) != len(self.params):
            raise SystemExit("two parameters share a name")
        self.defs, self.images = {}, {}

    def p(self, name):
        if name not in self.index:
            raise SystemExit("no parameter named '%s' (see build/params.json)" % name)
        return self.params[self.index[name]]

    def image(self, file, make):
        if file not in self.images:
            self.images[file] = make()
        return file

    def define(self, name, build):
        if name not in self.defs:
            self.defs[name] = build()
        return name

    def definitions(self):
        defs = [{"key": kk, "value": v} for kk, v in self.defs.items()]
        for key, polarity in (("knob overlay", "Unipolar"), ("knob overlay bipolar", "Bipolar")):
            defs.append({"key": key, "value": overlay("KnobOverlay", [
                2, ("overlayType", "Knob With Header"), ("scaleType", "Linear"), ("polarityType", polarity),
                ("showMinusSign", True), ("handleName", "Data")])})
        return defs


class Page:
    def __init__(self, skin, key, sub, tab, style):
        self.skin, self.key, self.sub, self.tab, self.style = skin, key, sub, tab, style
        self.entries, self.banks, self.bank_rects, self.art, self.mock = [], [], [], [], []
        self.pcb = style == "pcb"
        self.ink = SILK if self.pcb else TEXT

    def bake(self, fn):
        self.art.append(fn)

    def window(self, d, rc):
        """A display window let into the panel: black glass with a light lower lip."""
        x, y, w, h = rc
        d.rounded_rectangle((x * SS, (y + 1.2) * SS, (x + w) * SS, (y + h + 1.2) * SS), radius=4 * SS, fill=(0x70, 0x74, 0x62) if not self.pcb else (0x5c, 0x86, 0x68))
        d.rounded_rectangle((x * SS, y * SS, (x + w) * SS, (y + h) * SS), radius=4 * SS, fill=WELL, outline=(0x02, 0x02, 0x02), width=int(1.4 * SS))
        d.line(((x + 4) * SS, (y + 2.2) * SS, (x + w - 4) * SS, (y + 2.2) * SS), fill=(0x2a, 0x10, 0x0c), width=SS)

    def label(self, x, y, w, text, size=17):
        def fn(d):
            f = font(size * SS, "Bold")
            draw_text(d, ((x + w / 2) * SS, y * SS), fit_text(text.upper(), f, (w - 2) * SS), f, self.ink, track=0.03, anchor="c")
        self.bake(fn)

    def focus(self, w, h):
        return entry("focus", "Focus", {"version": 1, "backgroundColour": hexc(VALUE, 0x12), "outlineColour": hexc(VALUE),
                                        "backgroundInset": 2.0, "outlineThickness": 2.0}, (0, 0, w, h), when="WhenFocussed")

    # ---- controls ---------------------------------------------------------------------------------
    def knob(self, x, y, name, label):
        sk = self.skin
        w, h = CELL_W, CELL_H
        bip = name in BIPOLAR
        if self.pcb:
            strip = sk.image("trim.png", trim_strip)
        else:
            strip = sk.image("knob_%s.png" % ("bi" if bip else "uni"), lambda: knob_strip(bip))
        kr = ((w - KNOB) / 2, 0, KNOB, KNOB)
        vr = (10, VAL_Y, w - 20, VAL_H)
        ov = "knob overlay bipolar" if bip else "knob overlay"

        def build():
            knob = {"version": 2, "knobType": "FilmStrip", "filmStrip": strip, "numFrames": KNOB_FRAMES, "invert": False, "handleName": "Data"}
            return component(touch_actions(ov), [self.focus(w, h), entry("knob", "Knob", knob, kr),
                                                 entry("value", "Label", value_label(22.0, hexc(VALUE)), vr)])
        defname = sk.define("knob_%s_%s" % ("trim" if self.pcb else "cream", "bi" if bip else "uni"), build)
        self.label(x, y + LABEL_Y, w, label)
        self.bake(lambda d: self.window(d, (x + 10, y + VAL_Y, w - 20, VAL_H)))
        self.entries.append(entry(name, defname, {"version": 1, "handleName": "Data"}, (x, y, w, h),
                                  [("Data", "Parameter %d" % sk.index[name])], focus="Yes", invalid="Hide"))

        def mock(img, vals):
            fr = int(round(vals[name] * (KNOB_FRAMES - 1)))
            img.alpha_composite(sk.images[strip].crop((0, fr * KNOB, KNOB, (fr + 1) * KNOB)), (int(x + kr[0]), int(y)))
            f = font(22)
            draw_text(ImageDraw.Draw(img), (x + w / 2, y + VAL_Y + VAL_H / 2 - 2), fit_text(vals["@" + name], f, w - 26), f, VALUE, anchor="c")
        self.mock.append(mock)
        return (x, y, w, h)

    def list(self, x, y, name, label):
        """A list: its LED window shows the choice; drag it or turn its Q-Link to step, double-tap for the big editor."""
        sk = self.skin
        w, h = CELL_W, CELL_H
        mr = (4, 40, w - 8, 56)
        blank = sk.image("blank_%dx%d.png" % (mr[2], mr[3]), lambda: Image.new("RGBA", (mr[2], mr[3] * 2), (0, 0, 0, 0)))
        tr = (10, 40, w - 10 - 4 - 20, 56)

        def build():
            knob = {"version": 2, "knobType": "FilmStrip", "filmStrip": blank, "numFrames": 2, "invert": False, "handleName": "Data"}
            return component(touch_actions("knob overlay"), [self.focus(w, h), entry("drag", "Knob", knob, mr),
                                                             entry("value", "Label", value_label(22.0, hexc(VALUE), "left verticallyCentred"), tr)])
        defname = sk.define("list_%dx%d" % (w, h), build)
        self.label(x, y + 22, w, label)

        def box(d):
            self.window(d, (x + mr[0], y + mr[1], mr[2], mr[3]))
            cx, cy = (x + w - 4 - 11) * SS, (y + mr[1] + mr[3] / 2) * SS
            for sgn in (-1, 1):
                d.polygon((cx - 5 * SS, cy + sgn * 5 * SS, cx + 5 * SS, cy + sgn * 5 * SS, cx, cy + sgn * 11 * SS), fill=(0xb0, 0x3a, 0x28))
        self.bake(box)
        self.entries.append(entry(name, defname, {"version": 1, "handleName": "Data"}, (x, y, w, h),
                                  [("Data", "Parameter %d" % sk.index[name])], focus="Yes", invalid="Hide"))

        def mock(img, vals):
            f = font(22)
            draw_text(ImageDraw.Draw(img), (x + tr[0], y + mr[1] + mr[3] / 2 - 2), fit_text(vals["@" + name], f, tr[2]), f, VALUE)
        self.mock.append(mock)
        return (x, y, w, h)

    def toggle(self, x, y, w, name, label):
        sk = self.skin
        h = 96
        kind = "jumper" if self.pcb else "toggle"
        make = jumper_image if self.pcb else toggle_image
        on = sk.image("%s_on.png" % kind, lambda: make(True))
        off = sk.image("%s_off.png" % kind, lambda: make(False))
        br = ((w - SW_W) / 2, 22, SW_W, SW_H)

        def build():
            b = {"version": 2, "onImage": on, "offImage": off, "buttonId": 1, "numButtonsInGroup": 1, "handleName": "Data", "gestureBehaviour": "Instant"}
            return component(touch_actions(None), [self.focus(w, h), entry("button", "Button", b, br)])
        defname = sk.define("%s_%d" % (kind, w), build)
        self.label(x, y + 12, w, label)
        self.entries.append(entry(name, defname, {"version": 1, "handleName": "Data"}, (x, y, w, h),
                                  [("Data", "Parameter %d" % sk.index[name])], focus="Yes", invalid="Hide"))
        self.mock.append(lambda img, vals: img.alpha_composite(sk.images[on if vals[name] >= 0.5 else off], (int(x + br[0]), int(y + br[1]))))
        return (x, y, w, h)

    def radio(self, x, y, w, name, label, keys):
        sk = self.skin
        n = len(keys)
        cols = 2 if n == 4 else n
        bw = 70 if n == 4 else (88 if w >= 280 else RB_W)
        rows = (n + cols - 1) // cols
        h = 26 + rows * (RB_H + 2)
        gx = x + (w - cols * bw - (cols - 1) * 1) / 2
        self.label(x, y + 12, w, label)
        for m, cap in enumerate(keys):
            on = sk.image("key_%s_%d_on.png" % (slug(cap), bw), lambda cap=cap: key_image(bw, RB_H, cap, True))
            off = sk.image("key_%s_%d_off.png" % (slug(cap), bw), lambda cap=cap: key_image(bw, RB_H, cap, False))
            bx, by = gx + (m % cols) * (bw + 1), y + 24 + (m // cols) * (RB_H + 2)
            b = {"version": 2, "onImage": on, "offImage": off, "buttonId": m, "numButtonsInGroup": n, "handleName": "Data", "gestureBehaviour": "Instant"}
            defname = sk.define("radio_%s_%d_%d_%d" % (slug(cap), bw, m, n),
                                lambda b=b: component([], [entry("button", "Button", b, (0, 0, bw, RB_H))]))
            self.entries.append(entry("%s %d" % (name, m), defname, {"version": 1, "handleName": "Data"}, (bx, by, bw, RB_H),
                                      [("Data", "Parameter %d" % sk.index[name])], focus="No", invalid="Hide"))

            def mock(img, vals, m=m, on=on, off=off, bx=bx, by=by):
                cur = int(round(vals[name] * (n - 1)))
                img.alpha_composite(sk.images[on if cur == m else off], (int(bx), int(by)))
            self.mock.append(mock)
        return (x, y, w, h)

    def cell(self, c, x, y):
        if c[0] == "k":
            return self.knob(x, y, c[1], c[2])
        if c[0] == "l":
            return self.list(x, y, c[1], c[2])
        return self.toggle(x, y, CELL_W, c[1], c[2])

    def side_item(self, c, x, y, sw=SIDE_W):
        if c[0] == "k":
            return self.knob(x + (sw - CELL_W) / 2, y, c[1], c[2])
        if c[0] == "l":
            return self.list(x + (sw - CELL_W) / 2, y, c[1], c[2])
        if c[0] == "t":
            return self.toggle(x, y, sw, c[1], c[2])
        return self.radio(x, y, sw, c[1], c[2], c[3])


# =====================================================================================================
# Page builders
# =====================================================================================================
def block_x(b):
    return BLOCK_X0 + b * (BLOCK_W + BLOCK_GAP)


def frame_art(pg, b, title, y0, h):
    def fn(d):
        x = block_x(b)
        if pg.pcb:
            # silk-screen corner marks and a boxed legend
            f = font(15 * SS, "Bold")
            tw = text_w(title, f, 0.14)
            d.rectangle(((x + 8) * SS, (y0 + 6) * SS, (x + 8) * SS + tw + 14 * SS, (y0 + 28) * SS), outline=SILK, width=int(1.3 * SS))
            draw_text(d, ((x + 15) * SS, (y0 + 16.5) * SS), title, f, SILK, track=0.14)
            for (cx, cy, sx, sy) in ((x + 2, y0 + h - 2, 1, -1), (x + BLOCK_W - 2, y0 + h - 2, -1, -1), (x + BLOCK_W - 2, y0 + 2, -1, 1)):
                d.line((cx * SS, cy * SS, (cx + 14 * sx) * SS, cy * SS), fill=SILK, width=int(1.3 * SS))
                d.line((cx * SS, cy * SS, cx * SS, (cy + 14 * sy) * SS), fill=SILK, width=int(1.3 * SS))
            return
        rc = ((x + 1) * SS, (y0 + 9) * SS, (x + BLOCK_W - 1) * SS, (y0 + h - 1) * SS)
        d.rounded_rectangle((rc[0] + SS, rc[1] + SS, rc[2] + SS, rc[3] + SS), radius=9 * SS, outline=(0x16, 0x19, 0x11), width=int(1.4 * SS))
        d.rounded_rectangle(rc, radius=9 * SS, outline=FRAME, width=int(1.3 * SS))
        f = font(16 * SS, "Bold")
        tw = text_w(title, f, 0.16)
        cx = (x + BLOCK_W / 2) * SS
        d.rectangle((cx - tw / 2 - 9 * SS, (y0 + 2) * SS, cx + tw / 2 + 9 * SS, (y0 + 18) * SS), fill=tuple(int(a + (b2 - a) * (y0 / H)) for a, b2 in zip(PANEL_TOP, PANEL_BOT)))
        draw_text(d, (cx, (y0 + 9) * SS), title, f, TEXT, track=0.16, anchor="c")
    pg.bake(fn)


def lay_block(pg, b, block, y0, h):
    title, bank, side = block[0], block[1], block[2]
    side2 = block[3] if len(block) > 3 else None
    x = block_x(b)
    frame_art(pg, b, title, y0, h)
    names, rects = [], []
    for i, c in enumerate(bank):
        rects.append(pg.cell(c, x + KCOL_X, y0 + CELL_Y0 + i * CELL_PITCH))
        names.append(c[1])
    if names:
        pg.banks.append(names)
        x0, y00 = rects[0][0], rects[0][1]
        pg.bank_rects.append((x0 - 2, y00 - 2, CELL_W + 4, rects[-1][1] + rects[-1][3] - y00 + 4))
    else:
        pg.banks.append([])
        pg.bank_rects.append(None)
    cols = [side, side2] if side2 is not None else [side]
    for ci, items in enumerate(cols):
        sx, sw = x + SIDE_X, SIDE_W
        if not names:
            sw = SIDE_W if len(cols) > 1 else BLOCK_W - 8
            sx = x + 4 + ci * (SIDE_W + 2)
        yy = y0 + CELL_Y0
        avail = h - CELL_Y0 - 8
        heights = []
        for c in items:
            heights.append(CELL_H if c[0] in ("k", "l") else (96 if c[0] == "t" else 26 + ((len(c[3]) + (1 if len(c[3]) == 4 else len(c[3]) - 1)) // (2 if len(c[3]) == 4 else len(c[3]))) * (RB_H + 2)))
        gap = min(22, (avail - sum(heights)) / max(1, len(items))) if items else 0
        for c, hh in zip(items, heights):
            pg.side_item(c, sx, yy, sw)
            yy += hh + max(4, gap)


def header_art(pg):
    def fn(d):
        ink = SILK if pg.pcb else TEXT
        # nameplate: cream enamel with black lettering and the maker's mark
        px, py, pw, ph = 24, 9, 300, 46
        d.rounded_rectangle(((px + 1) * SS, (py + 2.5) * SS, (px + pw + 1) * SS, (py + ph + 2.5) * SS), radius=4 * SS, fill=(0x12, 0x14, 0x0e))
        grad = Image.new("RGB", (1, ph))
        for yy in range(ph):
            grad.putpixel((0, yy), tuple(int(a + (b - a) * yy / (ph - 1)) for a, b in zip(PLATE_TOP, PLATE_BOT)))
        mask = Image.new("L", (pw * SS, ph * SS), 0)
        ImageDraw.Draw(mask).rounded_rectangle((0, 0, pw * SS - 1, ph * SS - 1), radius=4 * SS, fill=255)
        d.canvas.paste(grad.resize((pw * SS, ph * SS), Image.BICUBIC), (px * SS, py * SS), mask)
        d.rounded_rectangle((px * SS, py * SS, (px + pw) * SS, (py + ph) * SS), radius=4 * SS, outline=(0x5e, 0x58, 0x44), width=SS)
        for rx in (px + 10, px + pw - 10):
            d.ellipse(((rx - 3) * SS, (py + ph / 2 - 3) * SS, (rx + 3) * SS, (py + ph / 2 + 3) * SS), fill=(0x8e, 0x88, 0x70), outline=(0x4a, 0x45, 0x34), width=max(1, SS // 2))
        tw = draw_text(d, ((px + 24) * SS, (py + ph / 2 - 2) * SS), "MONOZ", font(31 * SS, "Bold"), INK, track=0.2) / SS
        mw = 108
        gc_mark.stamp(d.canvas, int((px + 24 + tw + 18) * SS), int((py + (ph - mw / gc_mark.ASPECT) / 2) * SS), mw * SS, INK)
        # page name and its sub-pages
        x = px + pw + 26
        subs = SUBS.get(pg.key, [pg.tab])
        for s in subs:
            on = s == pg.tab
            f = font((24 if on else 18) * SS, "Bold")
            wdt = draw_text(d, (x * SS, (py + ph / 2 - 1) * SS), s, f, ink if on else MUTED, track=0.12) / SS
            if on:
                d.line((x * SS, (py + ph - 3) * SS, (x + wdt) * SS, (py + ph - 3) * SS), fill=VALUE, width=int(2.4 * SS))
            x += wdt + 26
        hint = ""
        if len(subs) > 1:
            hint = "F%d again: %s" % (pg.key + 1, subs[(subs.index(pg.tab) + 1) % len(subs)])
        elif pg.pcb:
            hint = "PANEL OFF  ·  swap the circuits, the path lights up"
        if hint:
            draw_text(d, (1250 * SS, (py + ph / 2) * SS), hint, font(15 * SS), MUTED if not pg.pcb else SILK, anchor="r")
    pg.bake(fn)


def grid_page(skin, key, sub, tab, style, blocks):
    pg = Page(skin, key, sub, tab, style)
    header_art(pg)
    for b, block in enumerate(blocks):
        if block is None:
            pg.banks.append([])
            pg.bank_rects.append(None)
            if tab == "FX":
                pg.bake(lambda d, b=b: fx_plate(d, b))
            continue
        lay_block(pg, b, block, BLOCK_Y, BLOCK_H)
    return pg


def fx_plate(d, b):
    """The spare bay of the FX page: the mark, large, and the signal path in print."""
    x = block_x(b)
    cx = (x + BLOCK_W / 2)
    mw = 210
    gc_mark.stamp(d.canvas, int((cx - mw / 2) * SS), 190 * SS, mw * SS, TEXT)
    f = font(15 * SS, "Bold")
    for i, s in enumerate(["OSC A · OSC B · SUBS", "MIXER + FEEDBACK", "COLOR · FILTER 1 · FILTER 2", "AMP", "DELAY · REVERB"]):
        y = (330 + i * 46) * SS
        draw_text(d, (cx * SS, y), s, f, MUTED, track=0.12, anchor="c")
        if i < 4:
            d.line((cx * SS, y + 13 * SS, cx * SS, y + 27 * SS), fill=MUTED, width=int(1.4 * SS))
            d.polygon((cx * SS - 5 * SS, y + 25 * SS, cx * SS + 5 * SS, y + 25 * SS, cx * SS, y + 33 * SS), fill=MUTED)


# ---- GUTS -------------------------------------------------------------------------------------------
def dip(d, x, y, w, h, text, lit=True):
    """A DIP chip seen from above (screen px; d works at SS scale)."""
    n = max(3, int(w // 12))
    for i in range(n):
        px = x + 6 + i * (w - 12) / (n - 1)
        for py in (y - 4, y + h):
            d.rectangle(((px - 2.5) * SS, py * SS, (px + 2.5) * SS, (py + 4) * SS), fill=(0xc8, 0xc9, 0xc4))
    d.rounded_rectangle((x * SS, y * SS, (x + w) * SS, (y + h) * SS), radius=2 * SS, fill=(0x17, 0x18, 0x16), outline=(0x05, 0x05, 0x05), width=SS)
    d.line(((x + 2) * SS, (y + 1.5) * SS, (x + w - 2) * SS, (y + 1.5) * SS), fill=(0x3c, 0x3d, 0x3a), width=SS)
    d.pieslice(((x - 4) * SS, (y + h / 2 - 4) * SS, (x + 4) * SS, (y + h / 2 + 4) * SS), -90, 90, fill=(0x05, 0x05, 0x05))
    draw_text(d, ((x + w / 2 + 2) * SS, (y + h / 2 - 1) * SS), text, font(13 * SS, "Bold"), (0xc9, 0xcb, 0xc4) if lit else (0x60, 0x62, 0x5c), track=0.06, anchor="c")


def route_strip():
    """Four frames: how the two filter sockets are wired between the mixer and the amp."""
    w, h = ROUTE_R[2], ROUTE_R[3]
    out = Image.new("RGBA", (w, h * 4), (0, 0, 0, 0))
    hot, cold = (0xff, 0xd2, 0x5a), (0x3c, 0x6c, 0x4e)
    for fr in range(4):
        im = big(w, h)
        d = ImageDraw.Draw(im)
        ym = h / 2

        def wire(pts, col=hot):
            d.line([(px * SS, py * SS) for px, py in pts], fill=col, width=int(3 * SS), joint="curve")
            for px, py in (pts[0], pts[-1]):
                d.ellipse(((px - 4) * SS, (py - 4) * SS, (px + 4) * SS, (py + 4) * SS), fill=PAD)
        draw_text(d, (4 * SS, ym * SS), "MIXER", font(15 * SS, "Bold"), SILK, track=0.1)
        draw_text(d, ((w - 4) * SS, ym * SS), "AMP", font(15 * SS, "Bold"), SILK, track=0.1, anchor="r")
        cw, ch = 120, 26
        if fr == 3:
            a, b2 = (240, 4), (240, h - ch - 4)
            wire([(78, ym), (190, ym), (190, a[1] + ch / 2), (a[0] - 6, a[1] + ch / 2)])
            wire([(190, ym), (190, b2[1] + ch / 2), (b2[0] - 6, b2[1] + ch / 2)])
            wire([(a[0] + cw + 6, a[1] + ch / 2), (410, a[1] + ch / 2), (410, ym), (w - 62, ym)])
            wire([(b2[0] + cw + 6, b2[1] + ch / 2), (410, b2[1] + ch / 2), (410, ym)])
            dip(d, a[0], a[1], cw, ch, "SOCKET 1")
            dip(d, b2[0], b2[1], cw, ch, "SOCKET 2")
        else:
            first, second = ("SOCKET 1", "SOCKET 2") if fr != 2 else ("SOCKET 2", "SOCKET 1")
            xa, xb, yc = 150, 330, ym - ch / 2
            wire([(78, ym), (xa - 6, ym)])
            if fr == 0:
                wire([(xa + cw + 6, ym), (xa + cw + 30, ym), (xa + cw + 30, 8), (xb + cw + 30, 8), (xb + cw + 30, ym), (w - 62, ym)])
                wire([(xb - 6, ym), (xb - 20, ym)], cold)
                wire([(xb + cw + 6, ym), (xb + cw + 18, ym)], cold)
            else:
                wire([(xa + cw + 6, ym), (xb - 6, ym)])
                wire([(xb + cw + 6, ym), (w - 62, ym)])
            dip(d, xa, yc, cw, ch, first)
            dip(d, xb, yc, cw, ch, second, lit=fr != 0)
        out.paste(shrink(im, w, h), (0, fr * h))
    return out


def cpos_strip():
    """Three frames: where the colour stage sits (before, between, after the filters)."""
    w, h = CPOS_R[2], CPOS_R[3]
    out = Image.new("RGBA", (w, h * 3), (0, 0, 0, 0))
    for fr in range(3):
        im = big(w, h)
        d = ImageDraw.Draw(im, "RGBA")
        draw_text(d, (4 * SS, h / 2 * SS), "COLOR", font(15 * SS, "Bold"), SILK + (255,), track=0.1)
        for i, (cx, cap) in enumerate(((150, "PRE"), (300, "MID"), (450, "POST"))):
            lamp(d, cx * SS, h / 2 * SS, 4.4 * SS, i == fr)
            draw_text(d, ((cx + 14) * SS, h / 2 * SS), cap, font(15 * SS, "Bold"), (SILK if i == fr else (0x8f, 0xb4, 0x9a)) + (255,), track=0.1)
        out.paste(shrink(im, w, h), (0, fr * h))
    return out


def guts_page(skin, key, sub, tab):
    pg = Page(skin, key, sub, tab, "pcb")
    header_art(pg)
    for b, block in enumerate(GUTS):
        lay_block(pg, b, block, GUTS_Y, H - GUTS_Y - 8)
    # the wiring picture: two film strips that follow Routing and Color Pos
    route = skin.image("guts_route.png", route_strip)
    cpos = skin.image("guts_color.png", cpos_strip)
    for name, file, rc, n, par in (("route", route, ROUTE_R, 4, "Routing"), ("cpos", cpos, CPOS_R, 3, "Color Pos")):
        pg.entries.insert(0, entry(name, "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": file,
                                                    "numFrames": n, "handleName": "Data"}, rc,
                                   [("Data", "Parameter %d" % skin.index[par])], invalid="Show"))

        def mock(img, vals, file=file, rc=rc, n=n, par=par):
            fr = int(round(vals[par] * (n - 1)))
            img.alpha_composite(skin.images[file].crop((0, fr * rc[3], rc[2], (fr + 1) * rc[3])), (rc[0], rc[1]))
        pg.mock.append(mock)

    def board(d):
        # a silk-screen box round the wiring picture, and the board's legend
        x, y, w, h = ROUTE_R[0] - 14, ROUTE_R[1] - 6, ROUTE_R[2] + 28, ROUTE_R[3] + CPOS_R[3] + 14
        d.rectangle((x * SS, y * SS, (x + w) * SS, (y + h) * SS), outline=SILK, width=int(1.3 * SS))
        draw_text(d, (30 * SS, 92 * SS), "MONOZ MAIN BOARD", font(17 * SS, "Bold"), SILK, track=0.14)
        draw_text(d, (30 * SS, 116 * SS), "REV A  ·  HAND-WIRED IN THE CRATES", font(13 * SS, "Bold"), (0xb9, 0xd2, 0xc0), track=0.1)
        draw_text(d, (30 * SS, 142 * SS), "Sockets take any filter circuit.", font(15 * SS), SILK)
        draw_text(d, (30 * SS, 162 * SS), "Turn a display to swap the part.", font(15 * SS), SILK)
        gc_mark.stamp(d.canvas, 1010 * SS, 84 * SS, 150 * SS, SILK)
        draw_text(d, (1085 * SS, 160 * SS), "BEWARE OF THE GREASE", font(12 * SS, "Bold"), (0xb9, 0xd2, 0xc0), track=0.14, anchor="c")
    pg.bake(board)
    return pg


def build_pages(skin):
    pages = []
    for key, sub, tab, style, blocks in PAGES:
        pages.append(guts_page(skin, key, sub, tab) if blocks is None else grid_page(skin, key, sub, tab, style, blocks))
    return pages


# =====================================================================================================
# Backgrounds
# =====================================================================================================
def cheeks(img, rnd):
    yy = np.arange(H, dtype=np.float32)[:, None]
    for side in (0, 1):
        xx = np.arange(CHEEK, dtype=np.float32)[None, :]
        wander = 2.2 * np.sin(yy / 95.0 + 1.7 * side) + 1.1 * np.sin(yy / 31.0 + 0.6)
        grain = 0.5 + 0.5 * np.sin((xx + wander) * 1.9 + 4.0 * side)
        streak = np.clip(np.sin(yy / 53.0 + xx * 0.7 + 2.0 * side) - 0.82, 0, 1) * 2.2
        v = 0.80 + 0.22 * grain - 0.35 * streak + rnd.normal(0, 0.025, (H, CHEEK))
        edge = xx if side == 0 else CHEEK - 1 - xx
        v *= 0.62 + 0.38 * np.clip(np.minimum(edge + 1.5, CHEEK - edge + 0.5) / 4.0, 0, 1)
        x0 = 0 if side == 0 else W - CHEEK
        img[:, x0:x0 + CHEEK] = np.clip(v[..., None] * np.asarray(WOOD, np.float32), 0, 255)
        j = CHEEK if side == 0 else W - CHEEK - 1
        img[:, j] *= 0.25
        for kk in range(1, 6):
            img[:, (CHEEK + kk) if side == 0 else (W - CHEEK - 1 - kk)] *= 1.0 - (0.42 if side == 0 else 0.2) * (1 - kk / 6.0)


_base = {}


def base_image(style, keepouts=()):
    if style in _base:
        return _base[style].copy()
    rnd = np.random.default_rng(23)
    tt = np.linspace(0, 1, H, dtype=np.float32)[:, None, None]
    top, bot = (PCB_TOP, PCB_BOT) if style == "pcb" else (PANEL_TOP, PANEL_BOT)
    img = np.asarray(top, np.float32) * (1 - tt) + np.asarray(bot, np.float32) * tt
    img = np.repeat(img, W, axis=1)
    if style == "pcb":
        img += rnd.normal(0, 1.2, (H, W, 1)).astype(np.float32)
        # the glass weave of the board, very faint
        yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
        img += (1.6 * np.sin(xx * 1.9) * np.sin(yy * 1.9))[..., None]
    else:
        img += rnd.normal(0, 2.2, (H, W, 1)).astype(np.float32)
        img += (rnd.random((H, W, 1)) > 0.9968) * 14.0
    cheeks(img, rnd)
    im = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").resize((W * SS, H * SS), Image.NEAREST).convert("RGBA")
    if style == "pcb":
        d = ImageDraw.Draw(im)
        rr = random.Random(5)
        # copper traces under the mask: runs with 45 degree corners between vias, kept clear of the controls
        def clear(x, y):
            return not any(kx - 6 <= x <= kx + kw + 6 and ky - 6 <= y <= ky + kh + 6 for kx, ky, kw, kh in keepouts)
        for _ in range(170):
            x, y = rr.uniform(24, W - 24), rr.uniform(64, H - 10)
            if not clear(x, y):
                continue
            pts = [(x, y)]
            horiz = rr.random() < 0.5
            for _seg in range(rr.randint(2, 4)):
                ln = rr.uniform(18, 90) * rr.choice((-1, 1))
                nx, ny = (x + ln, y) if horiz else (x, y + ln)
                nx, ny = min(max(nx, 24), W - 24), min(max(ny, 64), H - 10)
                if not clear(nx, ny) or not clear((x + nx) / 2, (y + ny) / 2):
                    break
                pts.append((nx, ny))
                x, y = nx, ny
                horiz = not horiz
            if len(pts) < 2:
                continue
            d.line([(px * SS, py * SS) for px, py in pts], fill=TRACE, width=int(2.2 * SS), joint="curve")
            for px, py in (pts[0], pts[-1]):
                d.ellipse(((px - 3.4) * SS, (py - 3.4) * SS, (px + 3.4) * SS, (py + 3.4) * SS), fill=PAD)
                d.ellipse(((px - 1.3) * SS, (py - 1.3) * SS, (px + 1.3) * SS, (py + 1.3) * SS), fill=(0x1c, 0x30, 0x22))
        # a few parts: resistors and capacitors where there is room
        for _ in range(60):
            x, y = rr.uniform(30, W - 60), rr.uniform(70, H - 20)
            if not (clear(x - 4, y - 8) and clear(x + 34, y + 8) and clear(x + 15, y)):
                continue
            if rr.random() < 0.7:
                d.line(((x - 4) * SS, y * SS, (x + 34) * SS, y * SS), fill=(0xb9, 0xba, 0xb4), width=int(1.2 * SS))
                d.rounded_rectangle((x * SS, (y - 4.5) * SS, (x + 30) * SS, (y + 4.5) * SS), radius=4 * SS, fill=(0xcf, 0xb8, 0x8a), outline=(0x6b, 0x58, 0x30), width=max(1, SS // 2))
                for i, col in enumerate(rr.sample([(0x8a, 0x3a, 0x1a), (0x1a, 0x1a, 0x1a), (0xc8, 0x2a, 0x1a), (0xd8, 0x9a, 0x18), (0x2a, 0x4a, 0xb0)], 3)):
                    d.rectangle(((x + 6 + i * 6) * SS, (y - 4.5) * SS, (x + 8.5 + i * 6) * SS, (y + 4.5) * SS), fill=col)
            else:
                d.ellipse(((x) * SS, (y - 8) * SS, (x + 16) * SS, (y + 8) * SS), fill=(0x1d, 0x2f, 0x56), outline=(0x0a, 0x12, 0x24), width=SS)
                d.ellipse(((x + 3) * SS, (y - 5) * SS, (x + 13) * SS, (y + 5) * SS), fill=(0xb9, 0xbc, 0xc2))
                d.line(((x + 8) * SS, (y - 4) * SS, (x + 8) * SS, (y + 4) * SS), fill=(0x5a, 0x5d, 0x64), width=SS)
        # mounting holes
        for hx, hy in ((36, 606), (W - 36, 606), (W - 36, 76)):
            d.ellipse(((hx - 9) * SS, (hy - 9) * SS, (hx + 9) * SS, (hy + 9) * SS), fill=PAD)
            d.ellipse(((hx - 5) * SS, (hy - 5) * SS, (hx + 5) * SS, (hy + 5) * SS), fill=(0x0c, 0x0e, 0x0a))
    _base[style] = im
    return im.copy()


def page_keepouts(pg):
    keep = [(16, 4, 1248, 58), (ROUTE_R[0] - 16, ROUTE_R[1] - 8, ROUTE_R[2] + 32, 116), (20, 76, 330, 100), (990, 76, 200, 100)]
    for e in pg.entries:
        x, y, w, h = [float(v) for v in e["bounds"]["bounds"].split()]
        keep.append((x, y - 4, w, h + 4))
    for b in range(4):
        keep.append((block_x(b) + 4, GUTS_Y + 2, 200, 30))
    return keep


def render_background(pg):
    im = base_image(pg.style, page_keepouts(pg) if pg.pcb else ())
    d = ImageDraw.Draw(im)
    d.canvas = im
    for fn in pg.art:
        fn(d)
    return shrink(im, W, H).convert("RGB")


def qlink_columns(skin, banks):
    """Bank c = one column of the Q-Links, top to bottom: 13+c, 9+c, 5+c, 1+c."""
    out = {q: -1 for q in range(1, 17)}
    for c in range(4):
        names = banks[c] if c < len(banks) else []
        for i, name in enumerate(names[:4]):
            out[13 - 4 * i + c] = skin.index[name]
    return {"Q-Link %d" % q: out[q] for q in range(1, 17)}


def mpc_bars(img, pg, frames):
    """The MPC's own header and F-key bar, grey, for the preview only; optionally the Q-Link frames."""
    full = Image.new("RGB", (W, 800), (0x2b, 0x2b, 0x2b))
    full.paste(img.convert("RGB"), (0, 52))
    d = ImageDraw.Draw(full)
    d.text((20, 26), "TRACK 1 · Monoz", font=font(14), fill=(0xa8, 0xa8, 0xa8), anchor="lm")
    d.text((1260, 26), "MPC header (drawn by the MPC)", font=font(14), fill=(0xa8, 0xa8, 0xa8), anchor="rm")
    kw = (W - 32 - 5 * 8) / 6
    for i in range(6):
        x = 16 + i * (kw + 8)
        on = i == pg.key
        d.rounded_rectangle((x, 694, x + kw, 786), 8, fill=(0x45, 0x45, 0x45) if on else (0x33, 0x33, 0x33),
                            outline=VALUE if on else (0x4a, 0x4a, 0x4a), width=2)
        d.text((x + kw / 2, 712), "F%d" % (i + 1), font=font(12), fill=(0xa8, 0xa8, 0xa8), anchor="mm")
        d.text((x + kw / 2, 738), FKEY_LABELS[i], font=font(18, "Bold"), fill=(0xec, 0xec, 0xec), anchor="mm")
        d.text((x + kw / 2, 764), FKEY_SUBS[i], font=font(12), fill=(0xb8, 0xb8, 0xb8), anchor="mm")
    if frames:
        for i, rc in enumerate(rc for rc in pg.bank_rects if rc):
            x, y, w, h = rc
            d.rounded_rectangle((x, y + 52, x + w, y + h + 52), 6, outline=(0xff, 0xff, 0xff) if i == 0 else (0x9a, 0x9a, 0x9a), width=2)
    return full


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    params_json, out = sys.argv[1], sys.argv[2]
    preview = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None
    with open(params_json, encoding="utf-8") as fh:
        skin = Skin(json.load(fh))
    pages = build_pages(skin)

    tabs, backgrounds = [], {}
    for pg in pages:
        bg_file = "bg_%s.png" % slug(pg.tab)
        backgrounds[bg_file] = render_background(pg)
        bg = entry("background", "Image", {"version": 2, "imageType": "Regular", "colour": "0", "image": bg_file}, (0, 0, W, H))
        tabs.append({"version": 1, "tabName": pg.tab, "fnKeyIndex": pg.key, "fnKeySubIndex": pg.sub,
                     "componentDefinition": component([], [bg] + pg.entries, hexc(BG)),
                     "qlinkBoundsData": [rect_str(rc) for rc in pg.bank_rects if rc]})

    replacements = []
    for p in skin.params:
        if p["kind"] == "bool":
            replacements.append({"key": "Parameter %d" % p["index"], "value": ["Off", "On"]})
        elif p["kind"] == "choice":
            replacements.append({"key": "Parameter %d" % p["index"], "value": list(p["choices"])})

    tui = {"pageData": {"version": 1,
                        "componentDefinitions": {"version": 2, "importFiles": [], "localComponentDefinitions": skin.definitions()},
                        "replacementStrings": replacements,
                        "info": {"version": 1, "type": "CompleteDescription"},
                        "tabs": tabs}}
    program = qlink_columns(skin, PROGRAM_COLUMNS)
    maps = []
    for pg in pages:
        banks = [b for b in pg.banks if b]          # banks are the columns that hold controls, left to right
        maps.append({"Tab": pg.key + 1, "SubTab": pg.sub + 1, "Bank Direction": "Column", "Q-Links": qlink_columns(skin, banks)})
    qlinks = {"version": 4, "info": {"version": 1, "type": "CompleteDescription"},
              "Screen Mode Q-Links": {"version": 4, "map": maps},
              "Program Mode Q-Links": program}

    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(out)
    with open(os.path.join(out, "TUI.json"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write(emit(tui) + "\n")
    with open(os.path.join(out, "Q-Links.json"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write(emit(qlinks) + "\n")
    for f, im in list(backgrounds.items()) + list(skin.images.items()):
        im.save(os.path.join(out, f), optimize=True)

    if preview:
        os.makedirs(preview, exist_ok=True)
        for f in os.listdir(preview):
            if f.endswith(".png"):
                os.remove(os.path.join(preview, f))
        vals = {}
        for p in skin.params:
            vals[p["name"]] = p["default"]
            vals["@" + p["name"]] = p.get("display", "")
        for i, pg in enumerate(pages):
            img = backgrounds["bg_%s.png" % slug(pg.tab)].convert("RGBA")
            for fn in pg.mock:
                fn(img, vals)
            mpc_bars(img, pg, False).save(os.path.join(preview, "%d %s.png" % (i + 1, pg.tab)), optimize=True)
            mpc_bars(img, pg, True).save(os.path.join(preview, "%d %s (frames).png" % (i + 1, pg.tab)), optimize=True)
    controls = sum(len(tb["componentDefinition"]["componentsData"]) - 1 for tb in tabs)
    print("skin: %d pages, %d controls, %d images -> %s" % (len(tabs), controls, len(backgrounds) + len(skin.images), out))


if __name__ == "__main__":
    main()
