#!/usr/bin/env python3
"""Generates the Space ship sprite sheets in ../ships/: original designs in
classic sci-fi archetypes (an interceptor, a shuttle, a hauler, a wedge-shaped
capital ship, a flying saucer, an organic alien ship, a cube ship), each
side-on (the cube in three-quarter view), facing right, with two frames
(engine flicker, blinking lights). The build converts
the PNGs with cyd_add_sprite(); edit the art here, or the PNGs directly.

Usage: make_ships.py [output_dir]
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "..", "tools"))
from png2rgb565 import encode_png  # noqa: E402

CLEAR = (0, 0, 0, 0)

# Characters whose colour changes between the two frames: (frame 0, frame 1).
# None is transparent.
ENGINE_BLUE = ((130, 210, 255), (70, 120, 200))
ENGINE_ORANGE = ((255, 180, 70), (170, 95, 35))
FLAME_WHITE = ((255, 245, 210), None)


def dart():
    art = [
        "...DD.........",
        "FE.DHHD.......",
        "FEHHHHHAAWW...",
        "FEHHHHHHHHHHHG",
        "FEHHHHHAAD....",
        "FE.DHHD.......",
        "...DD.........",
    ]
    colours = {
        "H": (195, 205, 220), "D": (110, 120, 142), "A": (225, 60, 50),
        "W": (120, 225, 255), "G": (150, 150, 162),
        "E": ENGINE_BLUE, "F": FLAME_WHITE,
    }
    return art, colours


def shuttle():
    art = [
        "....DHHHHHHD....",
        "FEDHHHHHHHHHWWD.",
        "FEDHHAAAAAAHHHHH",
        "FEDHHHHHHHHHHHD.",
        "....DDDHHD......",
        "...DDDDDD.......",
    ]
    colours = {
        "H": (232, 226, 210), "D": (140, 135, 125), "A": (240, 170, 40),
        "W": (120, 225, 255), "E": ENGINE_ORANGE, "F": ((255, 230, 150), None),
    }
    return art, colours


def hauler():
    spine = 22  # cargo spine length between the engines and the cab
    art = [
        "." * 10 + "AA.BB.AA.BB" + "." * 9,
        "." * 10 + "AA.BB.AA.BB" + "." * 9,
        "FEE" + "D" * spine + "HHHH.",
        "FEED" + "H" * (spine - 1) + "HWWHH",
        "FEED" + "H" * (spine - 1) + "HHHHH",
        "FEE" + "D" * spine + "HHHH.",
        "." * 10 + "BB.AA.BB.AA" + "." * 9,
        "." * 10 + "BB.AA.BB.AA" + "." * 9,
    ]
    colours = {
        "H": (155, 145, 125), "D": (92, 87, 77), "A": (200, 82, 60),
        "B": (62, 140, 192), "W": (255, 230, 140),
        "E": ENGINE_ORANGE, "F": ((255, 220, 140), None),
    }
    return art, colours


def wedge():
    # A long wedge, wide at the back and pointed at the front, with a bridge
    # tower on top at the back, a row of lit windows and three engines.
    w, h = 48, 16
    cy = 9.5      # centre line
    back = 6.0    # half-height at the back
    rows = [["."] * w for _ in range(h)]
    for x in range(w):
        half = back * (1.0 - x / w) + 0.5
        for y in range(h):
            d = y - cy
            if abs(d) > half:
                continue
            edge = abs(d) > half - 1.0
            rows[y][x] = "A" if edge else ("H" if d < 0 else "D")
    for x in range(10, 38, 4):  # windows along the centre line
        rows[9][x] = "W"
    for x in range(6, 14):  # bridge tower
        for y in range(0, 4):
            rows[y][x] = "G" if y > 0 else "A"
    rows[1][8] = rows[1][10] = rows[1][12] = "W"
    for y in (5, 9, 13):  # engines
        rows[y][0] = "F"
        rows[y][1] = rows[y][2] = "E"
    return ["".join(r) for r in rows], {
        "H": (172, 177, 188), "D": (102, 107, 120), "A": (68, 70, 82),
        "G": (130, 134, 146), "W": (255, 250, 200),
        "E": ENGINE_BLUE, "F": ((210, 235, 255), None),
    }


def saucer():
    art = [
        ".......WWWWWW.......",
        "......WWWWWWWW......",
        "....HHHHHHHHHHHH....",
        "..HHHHHHHHHHHHHHHH..",
        "LHlHLHlHLHlHLHlHLHlH",
        "..DDDDDDDDDDDDDDDD..",
        "....DDDDDDDDDDDD....",
        "......E..EE..E......",
    ]
    colours = {
        "H": (200, 205, 216), "D": (120, 125, 140), "W": (150, 255, 205),
        "L": ((255, 232, 80), (110, 92, 30)), "l": ((110, 92, 30), (255, 232, 80)),
        "E": ((140, 255, 170), (60, 140, 80)),
    }
    return art, colours


def seedship():
    art = [
        "......DD..............",
        ".....DHHD......DD.....",
        "FE..DHHHHDDDDDDHHD....",
        "FEDHHHHHHHHHHHHHHHHDD.",
        "FEHHHAHHHAHHHAHHHHHWWD",
        "FEDHHHHHHHHHHHHHHHHDD.",
        "FE..DHHHHDDDDDDHHD....",
        ".....DHHD......DD.....",
        "......DD..............",
    ]
    colours = {
        "H": (150, 92, 172), "D": (90, 50, 112), "A": (225, 125, 245),
        "W": (120, 255, 175), "E": ((240, 120, 255), (140, 60, 160)),
        "F": ((255, 205, 255), None),
    }
    return art, colours


def cube():
    # A cube in three-quarter view: the front face, the top and the right
    # side, each in its own shade, with panel seams and amber lights that
    # blink in turn. An original design: dark plating, no glowing lattice.
    size, depth = 18, 8
    w = h = size + depth
    rows = [["."] * w for _ in range(h)]

    def put(x, y, ch):
        if 0 <= x < w and 0 <= y < h:
            rows[y][x] = ch

    def surface(u, v, face):
        # Seams every 4 pixels; some panels lit, alternating between frames.
        if u % 4 == 0 or v % 4 == 0:
            return "S"
        cell = (u // 4) * 7 + (v // 4) * 13 + face * 5
        if (u % 4, v % 4) == (2, 2) and cell % 5 == 0:
            return "L" if cell % 2 else "l"
        return face_char[face]

    face_char = {0: "F", 1: "T", 2: "R"}
    for v in range(size):  # front
        for u in range(size):
            put(u, depth + v, surface(u, v, 0))
    for k in range(1, depth + 1):  # top: each row shifted right by its height
        for u in range(size):
            put(u + k, depth - k, surface(u, k, 1))
    for k in range(1, depth + 1):  # right side
        for v in range(size):
            put(size - 1 + k, depth - k + v, surface(k, v, 2))
    for u in range(size):  # lit top edge of the front face
        put(u, depth, "E")
    return ["".join(r) for r in rows], {
        "F": (70, 74, 82), "T": (98, 102, 112), "R": (48, 51, 58),
        "S": (30, 32, 37), "E": (130, 134, 144),
        "L": ((255, 175, 60), (110, 70, 25)), "l": ((110, 70, 25), (255, 175, 60)),
    }


def padded(rows, width):
    """Pads rows on the right to width; a longer row is a mistake."""
    for r in rows:
        if len(r) > width:
            raise ValueError("row longer than %d: %r" % (width, r))
    return [r + "." * (width - len(r)) for r in rows]


def explorer():
    # A long, sleek exploration ship: a tapered white spine with a blue
    # stripe, swept fins top and bottom carrying glowing strips, engines at
    # the back and a window band at the nose. An original design.
    art = padded([
        "....DDDDDDDDD",
        "...DGGGGGGGGGD",
        "..........DHHHHHHHHHHHHHHHHHHHHHD",
        "EEFHHHHHHHHHHHHHHHHHHHHHHHHHHHHHHHHWWH",
        "EEFHHHHAAAAAAAAAAAAAAAAAAAAAAAAAAHHHHHHH",
        "EEFHHHHHHHHHHHHHHHHHHHHHHHHHHHHHHHHWWH",
        "..........DHHHHHHHHHHHHHHHHHHHHHD",
        "...DGGGGGGGGGD",
        "....DDDDDDDDD",
    ], 40)
    colours = {
        "H": (232, 236, 242), "D": (138, 146, 160), "A": (70, 120, 220),
        "W": (150, 225, 255), "G": ((120, 200, 255), (70, 130, 220)),
        "E": ENGINE_BLUE, "F": ((220, 240, 255), None),
    }
    return art, colours


def tramp():
    # A scrappy little freighter: boxy patched plating with rust trim, a
    # cargo hatch, a cockpit at the front, landing struts, and a big round
    # engine glowing orange at the back. An original design.
    art = padded([
        "........RRRRRRRR",
        "......RRPPQPPPPPRR",
        "..GGRRPPPPPPQQPPPPRRWW",
        ".OGGRPPQQPPPPPPPPPPPRWWW",
        "OOGGRPPPPPPCCCCPPPPPRRRRRR",
        "OOGGRPPPPPPCCCCPPPQQPPPPPPRR",
        ".OGGRPPPPPPPPPPPPPQQPPPPPRR",
        "..GGRRPPPPPPPPPPPPPPPRRRR",
        "......RRPPPPPPPPRR",
        ".....SS......SS",
    ], 28)
    colours = {
        "P": (150, 148, 140), "Q": (118, 112, 104), "R": (150, 82, 52),
        "C": (96, 92, 84), "W": (255, 214, 120), "G": (90, 92, 98),
        "S": (70, 70, 74), "O": ((255, 176, 70), (200, 110, 40)),
    }
    return art, colours


SHIPS = {
    "dart": dart, "shuttle": shuttle, "hauler": hauler,
    "wedge": wedge, "saucer": saucer, "seedship": seedship, "cube": cube,
    "explorer": explorer, "tramp": tramp,
}


def colour_at(value, frame):
    """A colour is (r, g, b), or a pair of them (or None, transparent) for the
    two frames."""
    if not isinstance(value[0], int):
        value = value[frame]
    if value is None:
        return CLEAR
    return (value[0], value[1], value[2], 255)


def sheet(art, colours):
    width = len(art[0])
    if any(len(row) != width for row in art):
        raise ValueError("rows differ in width: %s" % [len(r) for r in art])
    pixels = []
    for row in art:
        line = []
        for frame in range(2):
            for ch in row:
                line.append(CLEAR if ch == "." else colour_at(colours[ch], frame))
        pixels.extend(line)
    return width * 2, len(art), pixels


def main(argv):
    out_dir = argv[1] if len(argv) > 1 else os.path.join(HERE, "..", "ships")
    os.makedirs(out_dir, exist_ok=True)
    for name, make in SHIPS.items():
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
