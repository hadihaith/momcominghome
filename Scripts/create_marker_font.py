"""Draws Content/Slate/Fonts/FridgeMarker-Regular.ttf, the felt-tip handwriting under the fridge Polaroids.

Every letter is a few strokes of a round pen, given below as points a curve runs through. Small letters are the capitals drawn
smaller and a touch differently. The strokes are ours, so the font needs no licence. Plain Python, no editor: python create_marker_font.py
"""

import math
import random
import struct
import time
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "Content" / "Slate" / "Fonts" / "FridgeMarker-Regular.ttf"
EM = 1000
CAP = 700.0
PEN = 46.0
SMALL = 0.80

# Width, then strokes of (x, y) on a grid where a capital is 10 high. A stroke that starts with "-" has corners instead of curves.
GLYPHS = {
    "A": (7.4, ["-", (0.2, 0), (3.5, 10.1), (6.9, -0.1)], ["-", (1.5, 3.6), (5.9, 3.9)]),
    "B": (6.6, ["-", (0.8, 10), (0.6, 0)], [(0.6, 9.8), (3.6, 10), (5.2, 8), (3.8, 5.6), (0.9, 5.3)], [(0.9, 5.3), (4.4, 5.3), (6.1, 2.8), (4.2, 0.2), (0.5, 0.1)]),
    "C": (6.8, [(6.2, 8.5), (4.2, 10.1), (1.5, 8.3), (0.5, 4.6), (2, 0.8), (4.5, -0.1), (6.4, 1.7)]),
    "D": (7.0, ["-", (0.8, 10), (0.7, 0)], [(0.3, 9.9), (3.6, 9.6), (6.2, 7), (6.2, 3.4), (3.8, 0.5), (0.4, 0)]),
    "E": (5.9, ["-", (5.4, 9.9), (0.8, 9.8), (0.7, 0.1), (5.6, 0.2)], ["-", (0.8, 5.2), (4.6, 5.4)]),
    "F": (5.7, ["-", (5.5, 10), (0.8, 9.7), (0.7, -0.1)], ["-", (0.8, 5.1), (4.5, 5.4)]),
    "G": (7.3, [(6.2, 8.6), (4, 10.1), (1.3, 8.2), (0.5, 4.5), (2, 0.7), (4.6, 0), (6.5, 1.8), (6.7, 4.4)], ["-", (3.9, 4.4), (7, 4.5)]),
    "H": (7.0, ["-", (0.8, 10), (0.6, 0)], ["-", (6.3, 10.1), (6.2, -0.1)], ["-", (0.7, 5), (6.2, 5.3)]),
    "I": (2.2, ["-", (1.2, 10), (1, 0)]),
    "J": (5.6, [(4.8, 10), (4.9, 5), (4.4, 1.2), (2.4, -0.1), (0.4, 1.9)]),
    "K": (6.6, ["-", (0.8, 10), (0.7, 0)], ["-", (5.9, 9.9), (0.9, 4.6), (6.3, -0.1)]),
    "L": (5.5, ["-", (0.9, 10), (0.7, 0.2), (5.3, 0.1)]),
    "M": (8.6, ["-", (0.4, 0), (1.4, 10), (4.3, 3.2), (7, 10.1), (8, -0.1)]),
    "N": (7.0, ["-", (0.6, -0.1), (0.9, 10), (6, 0.2), (6.3, 10.1)]),
    "O": (7.6, [(4, 10.1), (1.3, 8.4), (0.5, 4.6), (2, 0.8), (4.3, 0), (6.6, 2), (7, 5.8), (5.7, 9.2), (3.6, 10)]),
    "P": (6.2, ["-", (0.9, 9.8), (0.7, -0.1)], [(0.3, 9.6), (3.8, 10.1), (5.8, 7.8), (4.4, 5), (0.9, 4.5)]),
    "Q": (7.7, [(4, 10.1), (1.3, 8.4), (0.5, 4.6), (2, 0.8), (4.3, 0), (6.6, 2), (7, 5.8), (5.7, 9.2), (3.6, 10)], ["-", (4.4, 2.8), (7.3, -0.9)]),
    "R": (6.7, ["-", (0.9, 9.8), (0.7, -0.1)], [(0.3, 9.6), (3.9, 10.1), (5.7, 7.8), (4.2, 5.3), (0.9, 4.9)], ["-", (2.6, 4.9), (6.4, -0.1)]),
    "S": (6.1, [(5.5, 8.6), (3.4, 10.1), (1, 8.8), (1.1, 6.6), (3.4, 5.2), (5.3, 3.6), (5, 1.1), (2.6, -0.1), (0.4, 1.6)]),
    "T": (6.5, ["-", (0.2, 9.7), (6.4, 10)], ["-", (3.4, 9.8), (3.1, -0.1)]),
    "U": (7.0, [(0.7, 10), (0.6, 4), (1.5, 0.8), (3.7, -0.1), (5.8, 1.4), (6.3, 5), (6.3, 10.1)]),
    "V": (6.7, ["-", (0.3, 10), (3.3, 0), (6.5, 10.1)]),
    "W": (9.4, ["-", (0.3, 10), (2.3, 0), (4.6, 7), (6.8, 0), (9.2, 10.1)]),
    "X": (6.5, ["-", (0.5, 10), (6.2, -0.1)], ["-", (6, 10.1), (0.3, 0)]),
    "Y": (6.5, ["-", (0.3, 10), (3.3, 5)], ["-", (6.3, 10.1), (2.2, -0.1)]),
    "Z": (6.4, ["-", (0.5, 9.8), (6, 10), (0.4, 0.2), (6.2, 0.1)]),
    "0": (6.6, [(3.5, 10.1), (1.1, 8.2), (0.6, 4.4), (1.9, 0.6), (3.7, 0), (5.7, 2.3), (5.9, 6.2), (4.9, 9.3), (3.1, 10)]),
    "1": (3.6, ["-", (0.4, 8), (2.4, 10.1), (2.2, -0.1)]),
    "2": (6.2, [(0.7, 8), (2.8, 10.1), (5.2, 8.6), (4.6, 5.6), (2.4, 2.6), (0.4, 0.2)], ["-", (0.4, 0.2), (5.8, 0.2)]),
    "3": (6.0, [(0.6, 9), (3.1, 10.1), (5, 8), (3.9, 5.9), (2.2, 5.3)], [(2.2, 5.3), (4.6, 4.9), (5.4, 2.4), (3.3, 0), (0.3, 1.2)]),
    "4": (6.4, ["-", (4, 10), (0.4, 3.2), (6.1, 3.4)], ["-", (4.4, 6), (4.2, -0.1)]),
    "5": (6.0, ["-", (5.3, 10), (1.2, 9.8), (0.9, 5.6)], [(0.9, 5.6), (3.4, 6.2), (5.4, 4.2), (4.4, 0.8), (2, -0.1), (0.3, 1.3)]),
    "6": (6.2, [(4.9, 9.9), (2, 7.6), (0.6, 3.6), (2, 0.2), (4.6, 0.6), (5.5, 3.1), (3.8, 5.3), (1.1, 4)]),
    "7": (5.9, ["-", (0.4, 9.8), (5.6, 10), (2, -0.1)]),
    "8": (6.2, [(3.4, 5.4), (1.1, 7.4), (3, 10.1), (5.1, 8), (3, 5.3), (0.6, 2.6), (3, 0), (5.6, 2.3), (3.2, 5.4)]),
    "9": (6.0, [(5, 6.6), (2.6, 5), (0.7, 7), (2.4, 10.1), (4.9, 9), (5.2, 5.6), (3.8, -0.1)]),
    "!": (2.4, ["-", (1.4, 10.2), (1.1, 3.4)], ["-", (1, 0.3), (1.05, 0.1)]),
    "?": (5.4, [(0.5, 8.3), (2.6, 10.1), (4.8, 8.4), (3.9, 6), (2.3, 4.6), (2.2, 3.3)], ["-", (2.1, 0.3), (2.15, 0.1)]),
    ".": (2.2, ["-", (1, 0.3), (1.05, 0.1)]),
    ",": (2.2, ["-", (1.2, 0.6), (0.5, -1.7)]),
    ":": (2.2, ["-", (1.1, 5.6), (1.15, 5.4)], ["-", (1, 0.8), (1.05, 0.6)]),
    "'": (1.9, ["-", (1.1, 10.2), (0.9, 7.6)]),
    '"': (3.4, ["-", (1, 10.2), (0.8, 7.6)], ["-", (2.7, 10.3), (2.5, 7.7)]),
    "-": (4.6, ["-", (0.6, 4.4), (4.1, 4.6)]),
    "+": (5.6, ["-", (0.5, 4.8), (5.2, 5)], ["-", (2.9, 7.4), (2.8, 2.4)]),
    "/": (4.6, ["-", (4.2, 10.6), (0.4, -0.9)]),
    "&": (7.4, [(6.9, 0), (3.9, 3.8), (1.6, 7.2), (2.6, 9.9), (4.4, 8.6), (3.4, 6), (0.9, 3.4), (1.6, 0.4), (4, 0), (6.6, 3.9)]),
    "(": (3.4, [(3, 11), (1, 7.6), (0.9, 2.8), (2.8, -1)]),
    ")": (3.4, [(0.5, 11), (2.5, 7.6), (2.6, 2.8), (0.6, -1)]),
}
SAME = {"\u2019": "'", "\u2018": "'", "\u2013": "-", "\u2014": "-", "\u201c": '"', "\u201d": '"'}


def smooth(points):
    """A curve through every point (Catmull-Rom)."""
    if len(points) < 3:
        return points
    ends = [tuple(2 * a - b for a, b in zip(points[0], points[1])), *points, tuple(2 * a - b for a, b in zip(points[-1], points[-2]))]
    out = [points[0]]
    for a, b, c, d in zip(ends, ends[1:], ends[2:], ends[3:]):
        for n in range(1, 9):
            t = n / 8.0
            out.append(tuple(0.5 * (2 * q + (r - p) * t + (2 * p - 5 * q + 4 * r - s) * t * t + (3 * q - p - 3 * r + s) * t ** 3)
                             for p, q, r, s in zip(a, b, c, d)))
    return out


def circle(x, y, radius):
    return [(x + radius * math.cos(-math.tau * n / 14), y + radius * math.sin(-math.tau * n / 14)) for n in range(14)]


def capsule(a, b, ra, rb):
    """One piece of a stroke: clockwise, as TrueType wants what is filled."""
    angle = math.atan2(b[1] - a[1], b[0] - a[0])
    round_end = lambda p, r, start: [(p[0] + r * math.cos(start - math.pi * n / 7), p[1] + r * math.sin(start - math.pi * n / 7)) for n in range(8)]
    return round_end(b, rb, angle + math.pi / 2) + round_end(a, ra, angle - math.pi / 2)


def draw(strokes, scale, rng):
    contours = []
    for stroke in strokes:
        corners = stroke[0] == "-"
        points = [(x * CAP / 10.0 + rng.uniform(-7, 7), y * CAP / 10.0 + rng.uniform(-7, 7)) for x, y in stroke[1 if corners else 0:]]
        points = [(x * scale, y * scale) for x, y in (points if corners else smooth(points))]
        # A felt tip presses harder where it lands and lifts off thinner. It stays as wide in the small letters.
        pen = PEN * (0.62 + 0.38 * scale)
        if math.dist(points[0], points[-1]) < 20 and len(points) == 2:
            contours.append(circle(*points[0], pen * 1.12))
            continue
        width = lambda n: pen * (1.06 - 0.16 * n / (len(points) - 1))
        contours += [capsule(a, b, width(n), width(n + 1)) for n, (a, b) in enumerate(zip(points, points[1:])) if math.dist(a, b) > 1.0]
    return contours


def glyph_bytes(contours):
    if not contours:
        return b"", (0, 0, 0, 0)
    rounded = [[(round(x), round(y)) for x, y in c] for c in contours]
    xs, ys = [x for c in rounded for x, _ in c], [y for c in rounded for _, y in c]
    box = (min(xs), min(ys), max(xs), max(ys))
    data = struct.pack(">hhhhh", len(rounded), *box)
    end = -1
    for c in rounded:
        end += len(c)
        data += struct.pack(">H", end)
    # On-curve points; the overlap flag on the first one says that strokes cross.
    data += struct.pack(">H", 0) + bytes([0x41]) + bytes([0x01]) * end
    for axis in (0, 1):
        last = 0
        for c in rounded:
            for p in c:
                data += struct.pack(">h", p[axis] - last)
                last = p[axis]
    return data + b"\0" * (-len(data) % 4), box


def checksum(data):
    data += b"\0" * (-len(data) % 4)
    return sum(struct.unpack(f">{len(data) // 4}I", data)) & 0xFFFFFFFF


def main():
    rng = random.Random(7)
    glyphs = [(500, []), (300, [])]
    codes = {0x20: 1, 0xA0: 1}
    for letter, (width, *strokes) in GLYPHS.items():
        for char, scale in ((letter, 1.0),) + (((letter.lower(), SMALL),) if letter.isalpha() else ()):
            codes[ord(char)] = len(glyphs)
            glyphs.append((round((width * CAP / 10.0 + 62) * scale), draw(strokes, scale, rng)))
    codes.update({ord(new): codes[ord(old)] for new, old in SAME.items()})

    glyf, loca, hmtx, boxes, most_points, most_contours = b"", [0], b"", [], 0, 0
    for advance, contours in glyphs:
        shifted = [[(x + 34, y) for x, y in c] for c in contours]
        data, box = glyph_bytes(shifted)
        glyf += data
        loca.append(len(glyf))
        hmtx += struct.pack(">Hh", advance, box[0])
        boxes.append(box)
        most_points = max(most_points, sum(map(len, contours)))
        most_contours = max(most_contours, len(contours))
    x0, y0, x1, y1 = (f(b[i] for b in boxes) for i, f in enumerate((min, min, max, max)))
    advances = [a for a, _ in glyphs]

    runs = []
    for code in sorted(codes):
        if runs and code == runs[-1][1] + 1 and codes[code] - code == runs[-1][2]:
            runs[-1][1] = code
        else:
            runs.append([code, code, codes[code] - code])
    runs.append([0xFFFF, 0xFFFF, 1])
    n = len(runs)
    search = 2 ** int(math.log2(n)) * 2
    column = lambda values: struct.pack(f">{n}H", *(v & 0xFFFF for v in values))
    sub = struct.pack(">HHHHHHH", 4, 16 + 8 * n, 0, n * 2, search, int(math.log2(search // 2)), n * 2 - search)
    sub += column([r[1] for r in runs]) + b"\0\0" + column([r[0] for r in runs]) + column([r[2] for r in runs]) + column([0] * n)
    cmap = struct.pack(">HHHHIHHI", 0, 2, 0, 3, 20, 3, 1, 20) + sub

    names = {0: "Drawn for Mom's Coming Home by Scripts/create_marker_font.py", 1: "Fridge Marker", 2: "Regular", 3: "FridgeMarker 1.0", 4: "Fridge Marker", 5: "Version 1.0", 6: "FridgeMarker-Regular"}
    text, records = b"", b""
    for key, value in names.items():
        raw = value.encode("utf-16-be")
        records += struct.pack(">HHHHHH", 3, 1, 0x409, key, len(raw), len(text))
        text += raw
    now = int(time.mktime((2026, 12, 23, 12, 0, 0, 0, 0, 0))) + 2082844800
    ascent, descent = 860, -200
    tables = {
        b"OS/2": struct.pack(">HhHHHhhhhhhhhhhh10sIIII4sHHHhhhHHIIhhHHH", 4, sum(advances) // len(advances), 400, 5, 0, 650, 600, 0, 75, 650, 600, 0, 350, 50, 300, 0,
                             bytes(10), 1, 0, 0, 0, b"HOME", 0x40, 0x20, 0x201D, ascent, descent, 0, ascent, -descent, 1, 0, round(CAP * SMALL), round(CAP), 0, 0x20, 1),
        b"cmap": cmap,
        b"glyf": glyf,
        b"head": struct.pack(">IIIIHHqqhhhhHHhhh", 0x00010000, 0x00010000, 0, 0x5F0F3CF5, 0x000B, EM, now, now, x0, y0, x1, y1, 0, 8, 2, 1, 0),
        b"hhea": struct.pack(">IhhhHhhhhhhhhhhhH", 0x00010000, ascent, descent, 0, max(advances), min(b[0] for b in boxes), 0, x1, 1, 0, 0, 0, 0, 0, 0, 0, len(glyphs)),
        b"hmtx": hmtx,
        b"loca": struct.pack(f">{len(loca)}I", *loca),
        b"maxp": struct.pack(">IHHHHHHHHHHHHHH", 0x00010000, len(glyphs), most_points, most_contours, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0),
        b"name": struct.pack(">HHH", 0, len(names), 6 + 12 * len(names)) + records + text,
        b"post": struct.pack(">IIhhIIIII", 0x00030000, 0, -100, 50, 0, 0, 0, 0, 0),
    }
    count = len(tables)
    power = 2 ** int(math.log2(count)) * 16
    font = struct.pack(">IHHHH", 0x00010000, count, power, int(math.log2(power // 16)), count * 16 - power)
    at, body = 12 + 16 * count, b""
    for tag in sorted(tables):
        data = tables[tag]
        font += tag + struct.pack(">III", checksum(data), at + len(body), len(data))
        if tag == b"head":
            head_at = at + len(body)
        body += data + b"\0" * (-len(data) % 4)
    font += body
    font = font[:head_at + 8] + struct.pack(">I", (0xB1B0AFBA - checksum(font)) & 0xFFFFFFFF) + font[head_at + 12:]
    OUT.write_bytes(font)
    print(f"{OUT.name}: {len(glyphs)} glyphs, {len(font) // 1024} KB")


if __name__ == "__main__":
    main()
