#!/usr/bin/env python3
"""Generates the Aquarium sprite sheets in ../fish/: fish (tetras in three
colours, a clownfish, a goldfish, a pufferfish, and the pufferfish blown up),
other sea life (a prawn, a seahorse, a starfish, a lobster, a hermit crab) and
a shark. Each is side-on, facing right, in two frames (a tail beat, legs
stepping, spines twitching), and is drawn at double size on screen.
The build converts the PNGs with cyd_add_sprite(); edit the art here, or the
PNGs directly.

In the art '.' is clear and other characters are colours. A colour may be a
pair (frame 0, frame 1), either of which may be None (clear), so a tail can
sweep up then down. Art may also be two lists of rows, one per frame.

Usage: make_fish.py [output_dir]
"""

import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "..", "tools"))
from png2rgb565 import encode_png  # noqa: E402

CLEAR = (0, 0, 0, 0)
EYE = (16, 18, 26)


def padded(rows, width):
    for r in rows:
        if len(r) > width:
            raise ValueError("row longer than %d: %r" % (width, r))
    return [r + "." * (width - len(r)) for r in rows]


def tail(rgb):
    """Tail colours: 'T' shows in frame 0, 't' in frame 1."""
    return {"T": (rgb, None), "t": (None, rgb)}


def tetra(tail_rgb, side, stripe, belly):
    # A small, slim fish: a pale side, a bright stripe and a coloured belly.
    def make():
        return padded([
            "T....SSS",
            "TT.SBBBBS",
            "..SRRRRRKS",
            "tt.SSSSSS",
            "t",
        ], 10), dict(tail(tail_rgb), S=side, B=stripe, R=belly, K=EYE)
    return make


# Three colours of tetra, each schooling on its own: blue and red, lemon, ember.
neon = tetra((190, 206, 216), (214, 226, 232), (60, 200, 255), (232, 62, 60))
lemon = tetra((226, 200, 60), (238, 216, 80), (255, 248, 170), (250, 190, 30))
ember = tetra((232, 104, 44), (244, 120, 50), (255, 176, 100), (220, 60, 30))


def clownfish():
    return padded([
        "......OOO",
        "TT..OOWOOOO",
        "TTTOWWOOWOOOO",
        "TTOOWWOOWWOOKO",
        "ttOOWWOOWWOOOO",
        "tttOWWOOWOOOO",
        "tt..OOWOOOO",
        "......OOO",
    ], 14), dict(tail((232, 104, 28)), O=(250, 126, 36), W=(246, 246, 240), K=EYE)


def goldfish():
    return padded([
        "......FFF",
        "T...GGGGGGG",
        "TT.GGGGGGGGGG",
        "TTGGGGGGGGGGKG",
        "ttGGYYYYYYYGGG",
        "tt.GYYYYYYYGG",
        "t...GGGGGGG",
        "......FFF",
    ], 14), dict(tail((255, 186, 80)), G=(250, 158, 40), Y=(255, 206, 110),
                 F=(255, 196, 90), K=EYE)


def puffer():
    return padded([
        "....PPPPP",
        "..PPpPPpPPP",
        "T.PPPPPPPPPP",
        "TTPpPPpPPPKPP",
        "TTPPPPPPPPPPP",
        "ttPWWWWWWWWPP",
        "t.PWWWWWWWWP",
        "..PPWWWWWPP",
        "....PPPPP",
    ], 13), dict(tail((176, 160, 86)), P=(196, 178, 96), p=(96, 80, 48),
                 W=(236, 232, 206), K=EYE)


def prawn():
    # A curled, segmented body, a tail fan behind, legs that step, and long
    # antennae sweeping forward.
    return padded([
        "........AAAA",
        "......PPPPA",
        "..PPPPPPPPK",
        "FPPpPpPpPP",
        "FF.LlL.lL",
    ], 12), {
        "P": (242, 150, 138), "p": (200, 100, 96), "K": EYE, "A": (236, 186, 176),
        "F": (222, 120, 110), "L": ((222, 140, 130), None), "l": (None, (222, 140, 130)),
    }


def seahorse():
    # Upright, snout forward, a curled tail and a fluttering back fin.
    return padded([
        "..HHH",
        ".HHHHSS",
        ".HKHH",
        "..HHH",
        "F.HHHH",
        "fHHHHH",
        "F.HHHH",
        "..HHHH",
        "...HHH",
        "....HH",
        "....H",
        "...HH",
        "..H.H",
        "...H",
    ], 8), {
        "H": (242, 182, 60), "S": (226, 160, 50), "K": EYE,
        "F": ((255, 228, 150), None), "f": (None, (255, 228, 150)),
    }


def starfish():
    art = padded([
        ".....S",
        ".....S",
        "....SSS",
        "SSSSSdSSSSS",
        ".SSdSSSdSS",
        "..SSSdSSS",
        "..SSS.SSS",
        ".SSd...dSS",
        ".SS.....SS",
        "S.........S",
    ], 11)
    return art, {"S": (238, 112, 72), "d": (196, 72, 50)}


def puffed():
    # The pufferfish blown up: a round, spotted ball bristling with spines,
    # a pale belly, a small tail and fins. The spines twitch between frames.
    w = h = 17
    cx, cy, r = 8.5, 8.5, 5.6
    frames = []
    for frame in range(2):
        rows = [["."] * w for _ in range(h)]
        for y in range(h):
            for x in range(w):
                d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
                if d <= r:
                    rows[y][x] = "W" if y + 0.5 > cy + 1.5 else (
                        "p" if (x * 3 + y * 5) % 11 == 0 else "P")
        for k in range(12):  # spines around the edge
            a = k * math.pi / 6 + (0.13 if frame else 0)
            for t in (r + 0.8, r + 1.8, r + 2.6):
                x = int(cx + math.cos(a) * t)
                y = int(cy + math.sin(a) * t)
                if 0 <= x < w and 0 <= y < h and rows[y][x] == ".":
                    rows[y][x] = "S"
        rows[6][12] = "K"
        rows[7][1] = rows[8][0] = rows[9][1] = "T"  # tail
        frames.append(["".join(r) for r in rows])
    return frames, {"P": (204, 186, 100), "p": (96, 80, 48), "W": (238, 234, 210),
                    "S": (120, 104, 60), "K": EYE, "T": (176, 160, 86)}


def lobster():
    return padded([
        "..................AAAAAA",
        "..........LLLL..CCC",
        "FLLlLlLLLLLLLLLLCCCC",
        "FLLlLlLLLLLLLLKLLLLLC",
        "FLLlLlLLLLLLLLLLCCCC",
        "..........LLLL..CCC",
        "...g.G.g.G.g",
    ], 24), {
        "L": (204, 62, 40), "l": (150, 40, 30), "C": (226, 84, 52), "A": (232, 152, 122),
        "F": (186, 56, 40), "K": EYE,
        "G": ((180, 60, 40), None), "g": (None, (180, 60, 40)),
    }


def hermit():
    # A crab in a spiral shell, legs stepping.
    return padded([
        "...SSSSS",
        "..SSsssSS",
        ".SSsSSSsSS",
        ".SSsSsSsSS",
        ".SSsSSsSSCCK",
        "..SSssSSCCCCC",
        "...SSSSRRRRRC",
        "......G.g.G.g",
    ], 14), {
        "S": (224, 204, 164), "s": (164, 132, 100), "C": (232, 122, 70),
        "R": (200, 92, 52), "K": EYE,
        "G": ((200, 100, 60), None), "g": (None, (200, 100, 60)),
    }


def shark():
    # A torpedo body tapering to a pointed snout, a crescent tail, a dorsal
    # fin sloping back from its leading edge, a pectoral fin, gill slits and
    # a pale belly. The tail sweeps between the frames.
    w, h = 48, 16
    frames = []
    for frame in range(2):
        rows = [["."] * w for _ in range(h)]
        cy = 9.0
        for x in range(8, w):
            t = math.sin(math.pi * (x - 6) / 44.0) ** 0.7 * 5.2
            top = int(round(cy - t))
            bottom = int(round(cy + t * 0.85))
            for y in range(top, bottom + 1):
                if 0 <= y < h:
                    rows[y][x] = "W" if y > cy + 1 else "G"
        # Crescent tail: a long upper lobe and a short lower one.
        lift = 0 if frame == 0 else 2
        for k in range(9):
            ux = 8 - k
            uy = int(round(cy - 1 - k * (8 - lift) / 8.0))
            for y in range(uy, int(cy) + 1):
                if 0 <= y < h and k < 9 - (int(cy) - y) // 2:
                    rows[y][ux] = "G"
        for k in range(5):
            lx = 8 - k
            ly = int(round(cy + 1 + k * (5 + lift) / 5.0))
            for y in range(int(cy), ly + 1):
                if 0 <= y < h:
                    rows[y][lx] = "G"
        # Dorsal fin: base from x 23 to 31; the leading edge rises back from
        # the front of the base to the tip, the trailing edge drops nearly
        # straight down.
        for y in range(0, 5):
            front = 31 - int((4 - y) * 1.6)  # leading edge: slopes back as it rises
            back = 24 + (4 - y) // 3          # trailing edge: steep
            for x in range(back, front + 1):
                rows[y][x] = "D"
        # Pectoral fin, under the front of the body, pointing back.
        for k in range(5):
            for x in range(31 - k * 2, 35 - k):
                if 0 <= 12 + k < h:
                    rows[min(h - 1, 12 + k)][x] = "D"
        for gx in (37, 39, 41):  # gill slits
            for y in (8, 9, 10):
                rows[y][gx] = "D"
        rows[8][44] = "K"
        frames.append(["".join(r) for r in rows])
    return frames, {"G": (112, 126, 140), "D": (80, 92, 106), "W": (214, 218, 222), "K": EYE}


SPRITES = {
    "tetra": neon, "lemon": lemon, "ember": ember, "clownfish": clownfish,
    "goldfish": goldfish, "puffer": puffer, "puffed": puffed, "prawn": prawn, "seahorse": seahorse, "starfish": starfish,
    "lobster": lobster, "hermit": hermit, "shark": shark,
}


def colour_at(value, frame):
    if not isinstance(value[0], int):
        value = value[frame]
    return CLEAR if value is None else (value[0], value[1], value[2], 255)


def sheet(art, colours):
    frames = art if isinstance(art[0], list) else [art, art]
    width = len(frames[0][0])
    height = len(frames[0])
    for f in frames:
        if len(f) != height or any(len(r) != width for r in f):
            raise ValueError("frames differ in size")
    pixels = []
    for y in range(height):
        for frame in range(2):
            for ch in frames[frame][y]:
                pixels.append(CLEAR if ch == "." else colour_at(colours[ch], frame))
    return width * 2, height, pixels


def main(argv):
    out_dir = argv[1] if len(argv) > 1 else os.path.join(HERE, "..", "fish")
    os.makedirs(out_dir, exist_ok=True)
    for name, make in SPRITES.items():
        art, colours = make()
        w, h, pixels = sheet(art, colours)
        distinct = {p[:3] for p in pixels if p[3]}
        if len(distinct) > 12:
            raise ValueError("%s: %d colours, at most 12" % (name, len(distinct)))
        with open(os.path.join(out_dir, name + ".png"), "wb") as f:
            f.write(encode_png(w, h, pixels))
        print("%s: %dx%d, 2 frames, %d colours" % (name, w // 2, h, len(distinct)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
