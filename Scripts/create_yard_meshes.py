"""Models the things no asset pack had for the backyard, garage and basement: the minivan, hedges, the tree and so on. Also the roofs,
and the neighbourhood that the windows look out at.

Every mesh is original geometry made by the functions below. The script writes OBJ files to Saved/HouseGenerator/YardMeshes
and imports them to /Game/House/Yard. Each material slot is named after a finish in build_yard_and_basement.py, which
assigns the real materials. The meshes have no collision: the level uses separate simple colliders.

    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_yard_meshes.py
    python Scripts/create_yard_meshes.py --obj-only
"""

import math
from pathlib import Path
import random
import sys

FOLDER = "/Game/House/Yard"
OUT = Path(__file__).resolve().parents[1] / "Saved" / "HouseGenerator"
SMOOTH_COS = math.cos(math.radians(42.0))
# The parts of the neighbourhood's models. They share one material, M_HouseSuburb, which tells them apart by their UVs.
SUBURB = ("siding", "trim", "shingle", "brick", "glow", "door", "glass", "bark", "leaf", "hedge", "fence", "lamp", "hill", "garage", "iron")


# ---------------------------------------------------------------------------
# A tiny modeller. X forward, Y right, Z up, in centimetres, like the level.
# ---------------------------------------------------------------------------

def add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def mul(a, s):
    return (a[0] * s, a[1] * s, a[2] * s)


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(a):
    length = math.sqrt(dot(a, a))
    return mul(a, 1.0 / length) if length > 1e-9 else (0.0, 0.0, 1.0)


def across(axis):
    """Two directions at right angles to `axis` and to each other."""
    u = unit(cross(axis, (0.0, 0.0, 1.0) if abs(axis[2]) < 0.9 else (1.0, 0.0, 0.0)))
    return u, cross(axis, u)


class Model:
    """Triangles by material slot. Winding is counter-clockwise seen from outside."""

    def __init__(self):
        self.slots = {}
        # Slots that are not a material of their own: slot -> (material, UV of a point).
        self.looks = {}

    def faces(self, slot, triangles, smooth=True):
        """Adds one part; edges inside the part softer than 42 degrees are shaded smooth."""
        flat = [(t, unit(cross(sub(t[1], t[0]), sub(t[2], t[0])))) for t in triangles]
        flat = [(t, n) for t, n in flat if math.dist(t[0], t[1]) > 1e-4 and math.dist(t[1], t[2]) > 1e-4 and math.dist(t[2], t[0]) > 1e-4]
        around = {}
        if smooth:
            for t, n in flat:
                for p in t:
                    around.setdefault(tuple(round(v, 2) for v in p), []).append(n)
        out = self.slots.setdefault(slot, [])
        for t, n in flat:
            corners = []
            for p in t:
                normal = n
                if smooth:
                    near = [m for m in around[tuple(round(v, 2) for v in p)] if dot(m, n) > SMOOTH_COS]
                    normal = unit((sum(m[0] for m in near), sum(m[1] for m in near), sum(m[2] for m in near)))
                corners.append((p, normal))
            out.append(corners)

    def quad(self, slot, a, b, c, d):
        self.faces(slot, [(a, b, c), (a, c, d)], smooth=False)

    def grid(self, slot, rows, closed_u=True, closed_v=False, smooth=True):
        """A skin over rows of points."""
        triangles = []
        height, width = len(rows), len(rows[0])
        for i in range(height if closed_v else height - 1):
            for j in range(width if closed_u else width - 1):
                a, b = rows[i][j], rows[i][(j + 1) % width]
                d, c = rows[(i + 1) % height][j], rows[(i + 1) % height][(j + 1) % width]
                triangles += [(a, b, c), (a, c, d)]
        self.faces(slot, triangles, smooth)

    def box(self, slot, center, size, yaw=0.0, pitch=0.0, bevel=0.0):
        """A box, optionally with rounded vertical edges."""
        hx, hy, hz = (s / 2 for s in size)
        if bevel > 0:
            b = min(bevel, hx * 0.98, hy * 0.98)
            plan = [(sx * (hx - b) + b * math.cos(math.radians(a)), sy * (hy - b) + b * math.sin(math.radians(a)))
                    for sx, sy, start in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)) for a in (start, start + 30, start + 60, start + 90)]
        else:
            plan = [(hx, -hy), (hx, hy), (-hx, hy), (-hx, -hy)]
        cy, sy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        cp, sp = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))

        def place(x, y, z):
            x, z = x * cp - z * sp, x * sp + z * cp
            return (center[0] + x * cy - y * sy, center[1] + x * sy + y * cy, center[2] + z)

        low, high = [place(x, y, -hz) for x, y in plan], [place(x, y, hz) for x, y in plan]
        self.grid(slot, [low, high], smooth=bevel > 0)
        self.fan(slot, high)
        self.fan(slot, low[::-1])

    def fan(self, slot, ring):
        self.faces(slot, [(ring[0], ring[i], ring[i + 1]) for i in range(1, len(ring) - 1)], smooth=False)

    def tube(self, slot, points, radius, sides=8, caps=True):
        """A round bar through points; radius may be a list."""
        radii = radius if isinstance(radius, (list, tuple)) else [radius] * len(points)
        rows = []
        for i, point in enumerate(points):
            axis = unit(sub(points[min(i + 1, len(points) - 1)], points[max(i - 1, 0)]))
            u, v = across(axis)
            rows.append([add(point, add(mul(u, radii[i] * math.cos(2 * math.pi * j / sides)), mul(v, radii[i] * math.sin(2 * math.pi * j / sides))))
                         for j in range(sides)])
        self.grid(slot, rows)
        if caps:
            self.fan(slot, rows[-1])
            self.fan(slot, rows[0][::-1])

    def ring(self, slot, center, axis, radius, thick, sides=24, round_=8, squash=1.0):
        """A torus."""
        axis = unit(axis)
        u, v = across(axis)
        rows = []
        for i in range(sides):
            a = 2 * math.pi * i / sides
            out = add(mul(u, math.cos(a)), mul(v, math.sin(a)))
            rows.append([add(center, add(mul(out, radius + thick * math.cos(b)), mul(axis, thick * squash * math.sin(b))))
                         for b in (2 * math.pi * j / round_ for j in range(round_))])
        self.grid(slot, [row[::-1] for row in rows], closed_v=True)

    def ball(self, slot, center, radii, sides=12, rows=7, lump=None):
        """An ellipsoid; `lump(direction)` scales it."""
        skin = []
        for i in range(rows + 1):
            lat = -math.pi / 2 + math.pi * i / rows
            row = []
            for j in range(sides):
                a = 2 * math.pi * j / sides
                d = (math.cos(lat) * math.cos(a), math.cos(lat) * math.sin(a), math.sin(lat))
                k = lump(d) if lump else 1.0
                row.append((center[0] + d[0] * radii[0] * k, center[1] + d[1] * radii[1] * k, center[2] + d[2] * radii[2] * k))
            skin.append(row)
        self.grid(slot, skin)

    def plate(self, slot, outline, along, start, end):
        """A flat board: a convex outline of (across, up), given thickness from start to end along "x" or "y"."""
        across_ = 1 - "xy".index(along)
        area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(outline, outline[1:] + outline[:1]))
        # Counter-clockwise seen from the start side.
        ring = list(outline) if (area > 0) == (along == "y") else list(outline)[::-1]
        near, far = [[(p[0], at, p[1]) if across_ == 0 else (at, p[0], p[1]) for p in ring] for at in (start, end)]
        self.fan(slot, near)
        self.fan(slot, far[::-1])
        self.grid(slot, [far, near], smooth=False)

    def leaves(self, slot, rng, count, surface, size):
        """Leaf shapes lying on a surface; each is shaded like the rounded mass below it."""
        out = self.slots.setdefault(slot, [])
        for _ in range(count):
            point, normal = surface(rng)
            tilt = unit(add(normal, (rng.uniform(-0.7, 0.7), rng.uniform(-0.7, 0.7), rng.uniform(-0.35, 0.8))))
            u, v = across(tilt)
            turn = rng.uniform(0, 2 * math.pi)
            along = add(mul(u, math.cos(turn)), mul(v, math.sin(turn)))
            side = cross(tilt, along)
            length = size * rng.uniform(0.7, 1.3)
            base, tip = sub(point, mul(along, length * 0.5)), add(point, mul(along, length * 0.5))
            middle = add(point, mul(tilt, length * 0.10))
            left, right = add(middle, mul(side, length * 0.30)), sub(middle, mul(side, length * 0.30))
            shade = unit(add(mul(normal, 0.8), mul(tilt, 0.5)))
            out.append([(base, shade), (right, shade), (tip, shade)])
            out.append([(base, shade), (tip, shade), (left, shade)])

    def slab(self, slot, outline, half, bevel=10.0, width=None, center=0.0):
        """A side-on outline (x, z), counter-clockwise seen from -Y, given width along Y with rounded edges.

        width(z) narrows it with height."""
        width = width or (lambda z: 1.0)
        rows = []
        for depth, inset in ((1.0, 1.0), (0.45, 0.30), (0.0, 0.0)):
            ring = shrink(outline, bevel * inset)
            rows.append([(x, center + (half - bevel * (1.0 - depth)) * width(z), z) for x, z in ring])
        right = rows
        left = [[(x, 2 * center - y, z) for x, y, z in row] for row in rows]
        skin = left + right[::-1]
        self.grid(slot, [row[::-1] for row in skin])
        flat = shrink(outline, bevel)
        for a, b, c in triangulate(flat):
            pts = [(flat[i][0], flat[i][1]) for i in (a, b, c)]
            self.faces(slot, [tuple((x, center - half * width(z), z) for x, z in pts)], smooth=False)
            self.faces(slot, [tuple((x, center + half * width(z), z) for x, z in pts[::-1])], smooth=False)

    def write(self, path):
        path.parent.mkdir(parents=True, exist_ok=True)
        lines, index = ["# Made by Scripts/create_yard_meshes.py", f"mtllib {path.stem}.mtl"], 1
        materials = {}
        for slot, triangles in self.slots.items():
            name, uv = self.looks.get(slot, (slot, lambda p: ((p[0] + 0.31 * p[2]) / 100, (p[1] + 0.73 * p[2]) / 100)))
            materials.setdefault(name, []).append((uv, triangles))
        for name, parts in materials.items():
            lines.append(f"usemtl {name}")
            for uv, triangle in ((uv, triangle) for uv, triangles in parts for triangle in triangles):
                for (x, y, z), (nx, ny, nz) in triangle:
                    # OBJ is right-handed, so the importer flips Y.
                    lines.append(f"v {x:.3f} {-y:.3f} {z:.3f}")
                    lines.append(f"vn {nx:.4f} {-ny:.4f} {nz:.4f}")
                    lines.append("vt {:.4f} {:.4f}".format(*uv((x, y, z))))
                # Flipping one axis mirrors the mesh, so the corners are listed the other way round.
                lines.append("f " + " ".join(f"{i}/{i}/{i}" for i in (index, index + 2, index + 1)))
                index += 3
        path.write_text("\n".join(lines) + "\n")
        path.with_suffix(".mtl").write_text("\n".join(f"newmtl {name}\nKd 0.6 0.6 0.6" for name in materials) + "\n")
        return sum(len(t) for t in self.slots.values())


def shrink(outline, by):
    """Moves every edge of a counter-clockwise outline inwards."""
    out = []
    for i, p in enumerate(outline):
        a, c = outline[i - 1], outline[(i + 1) % len(outline)]
        n1 = normal2(a, p)
        n2 = normal2(p, c)
        bend = max(0.35, 1.0 + n1[0] * n2[0] + n1[1] * n2[1])
        out.append((p[0] - by * (n1[0] + n2[0]) / bend, p[1] - by * (n1[1] + n2[1]) / bend))
    return out


def normal2(a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    length = math.hypot(dx, dy) or 1.0
    return dy / length, -dx / length


def triangulate(outline):
    """Ear clipping for a simple counter-clockwise outline."""
    def area(a, b, c):
        return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])

    left = list(range(len(outline)))
    out = []
    while len(left) > 3:
        for k in range(len(left)):
            i, j, m = left[k - 1], left[k], left[(k + 1) % len(left)]
            a, b, c = outline[i], outline[j], outline[m]
            if area(a, b, c) <= 1e-6:
                continue
            if any(area(a, b, outline[n]) >= 0 and area(b, c, outline[n]) >= 0 and area(c, a, outline[n]) >= 0
                   for n in left if n not in (i, j, m)):
                continue
            out.append((i, j, m))
            left.pop(k)
            break
        else:
            break
    if len(left) == 3:
        out.append(tuple(left))
    return out


def arc(cx, cz, radius, start, end, steps):
    return [(cx + radius * math.cos(math.radians(start + (end - start) * i / steps)), cz + radius * math.sin(math.radians(start + (end - start) * i / steps)))
            for i in range(steps + 1)]


def bumpy(rng, strength, waves=5):
    """A smooth, repeatable bulge pattern over directions."""
    terms = [(tuple(rng.uniform(-3.4, 3.4) for _ in range(3)), rng.uniform(0, 6.28)) for _ in range(waves)]
    return lambda d: 1.0 + strength * sum(math.sin(dot(d, k) * 1.7 + p) for k, p in terms) / waves


# ---------------------------------------------------------------------------
# Garden
# ---------------------------------------------------------------------------

def hedge(rng, size, count, leaf, boxiness):
    """A clipped hedge or a round bush: a dark core wearing a coat of leaves. It stands on z = 0."""
    m = Model()
    half = tuple(s / 2 for s in size)
    bumps = bumpy(rng, 0.13)

    def shape(d):
        # A rounded box: the larger boxiness is, the squarer the hedge.
        k = (abs(d[0]) ** boxiness + abs(d[1]) ** boxiness + abs(d[2]) ** boxiness) ** (-1.0 / boxiness)
        return k * bumps(d)

    center = (0.0, 0.0, half[2] * 0.96)
    m.ball("hedge_core", center, mul(half, 0.90), 18, 10, shape)

    def surface(r):
        while True:
            d = unit((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, 1)))
            k = shape(d) * r.uniform(0.90, 1.0)
            p = (center[0] + d[0] * half[0] * k, center[1] + d[1] * half[1] * k, center[2] + d[2] * half[2] * k)
            if p[2] > 4.0:
                return p, unit((d[0] / half[0], d[1] / half[1], d[2] / half[2]))

    m.leaves("hedge", rng, count, surface, leaf)
    return m


def tree(rng):
    """A big old garden tree, about 12 metres of it, bare trunk to 560."""
    m = Model()
    m.tube("bark", [(0, 0, -20), (4, 2, 60), (-4, 6, 300), (6, -4, 560), (10, 4, 800)], [78, 52, 42, 38, 24], 12)
    clumps = [((10, 0, 930), (330, 320, 230))]
    for angle, reach, height, radius in ((20, 270, 800, 210), (95, 250, 860, 220), (165, 290, 790, 215), (235, 260, 850, 225), (305, 280, 800, 210)):
        a = math.radians(angle)
        tip = (reach * math.cos(a), reach * math.sin(a), height)
        m.tube("bark", [(0, 0, 540), (tip[0] * 0.5, tip[1] * 0.5, 690), tip], [26, 18, 9], 7)
        clumps.append((tip, (radius, radius, radius * 0.72)))
    clumps.append(((-30, 30, 1080), (230, 230, 170)))
    for center, radii in clumps:
        bumps = bumpy(rng, 0.16)
        m.ball("tree_core", center, mul(radii, 0.84), 18, 10, bumps)

        def surface(r, center=center, radii=radii, bumps=bumps):
            d = unit((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, 1)))
            k = bumps(d) * r.uniform(0.86, 1.02)
            p = (center[0] + d[0] * radii[0] * k, center[1] + d[1] * radii[1] * k, center[2] + d[2] * radii[2] * k)
            return p, unit((d[0] / radii[0], d[1] / radii[1], d[2] / radii[2]))

        m.leaves("tree", rng, int(620 * (radii[0] / 220) ** 2), surface, 40)
    return m


def flowers(rng):
    """A loose patch of daisies and tulips."""
    m = Model()
    for _ in range(16):
        x, y = rng.uniform(-75, 75), rng.uniform(-40, 40)
        height = rng.uniform(26, 48)
        tip = (x + rng.uniform(-7, 7), y + rng.uniform(-7, 7), height)
        m.tube("hedge", [(x, y, 0), tip], [1.3, 0.9], 4, caps=False)
        if rng.random() < 0.5:
            m.ball(rng.choice(("red", "yellow")), add(tip, (0, 0, 4)), (5.5, 5.5, 8), 6, 4)
        else:
            m.ball("yellow", add(tip, (0, 0, 1.5)), (3.4, 3.4, 2.4), 6, 3)
            for petal in range(7):
                a = 2 * math.pi * petal / 7
                m.ball("white", add(tip, (7.5 * math.cos(a), 7.5 * math.sin(a), 0)), (4.6, 4.6, 1.3), 5, 3)
        for _ in range(2):
            a = rng.uniform(0, 6.28)
            m.box("hedge", (x + 6 * math.cos(a), y + 6 * math.sin(a), 8), (17, 5, 1), yaw=math.degrees(a), pitch=38)
    return m


def doghouse():
    """Faces +X. The doorway is a black arch: this is where a kid squeezes in."""
    m = Model()
    for side in (-1, 1):
        for plank in range(6):
            m.box("red", (0, side * 88, 15 + plank * 24), (200, 7, 23), bevel=2)
    wall = [(-88, 3), (88, 3), (88, 146), (0, 224), (-88, 146)]
    hole = [(-46, 3)] + arc(0, 82, 46, 180, 0, 10) + [(46, 3)]
    # The front is the gable with the arch cut out of it, drawn as one outline that goes round both.
    front = [wall[0], hole[0]] + hole[1:] + [wall[1], wall[2], wall[3], wall[4]]
    for x, outline, facing in ((100, front, 1), (-100, wall, -1)):
        ring = [(x, y, z) for y, z in outline]
        for a, b, c in triangulate(outline):
            t = (ring[a], ring[b], ring[c])
            m.faces("red", [t if facing > 0 else t[::-1]], smooth=False)
    m.quad("ink", (88, -60, 2), (88, 60, 2), (88, 60, 140), (88, -60, 140))
    rim = arc(0, 82, 51, 180, 0, 14)
    m.tube("white", [(101, -51, 3)] + [(101, y, z) for y, z in rim] + [(101, 51, 3)], 5.5, 6)
    for side in (-1, 1):
        low, high = (side * 118, 120), (0, 232)
        length = math.hypot(118, 112)
        out = (0, side * 112 / length, 118 / length)
        a, b = (0, low[0], low[1]), (0, high[0], high[1])
        for i in range(5):
            p = [a[k] + (b[k] - a[k]) * (i + 0.5) / 5 for k in range(3)]
            m.slots.setdefault("shingle", [])
            roll(m, "shingle", add(tuple(p), mul(out, 3.0 + 1.2 * (i % 2))), side * 43.5, (236, length / 5 + 5, 8))
    m.box("cream", (106, 0, 174), (4, 74, 24), bevel=1)
    for x, y in ((104, -20), (104, 20)):
        m.ball("cream", (x + 2, y, 163), (3, 8, 8), 8, 5)
        m.ball("cream", (x + 2, y * 1.25, 185), (3, 8, 8), 8, 5)
    return m


def roll(m, slot, center, degrees, size):
    """A box tipped about the X axis."""
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    hx, hy, hz = (v / 2 for v in size)
    p = lambda x, y, z: (center[0] + x, center[1] + y * c + z * s, center[2] - y * s + z * c)
    low = [p(hx, -hy, -hz), p(hx, hy, -hz), p(-hx, hy, -hz), p(-hx, -hy, -hz)]
    high = [p(hx, -hy, hz), p(hx, hy, hz), p(-hx, hy, hz), p(-hx, -hy, hz)]
    m.grid(slot, [low, high], smooth=False)
    m.fan(slot, high)
    m.fan(slot, low[::-1])


def pool():
    """Three fat inflatable rings round a printed floor. The water is a separate actor."""
    m = Model()
    for slot, z, radius in (("pool_blue", 13, 258), ("yellow", 30, 255), ("pink", 46, 252)):
        m.ring(slot, (0, 0, z), (0, 0, 1), radius, 12.5, 40, 8)
    m.tube("pool_blue", [(0, 0, 1), (0, 0, 4)], 252, 40)
    for n in range(7):
        a = 2 * math.pi * n / 7
        m.ball(("pink", "yellow", "white")[n % 3], (150 * math.cos(a), 150 * math.sin(a), 4.5), (26, 26, 1), 5, 3)
    return m


def duck():
    """A rubber duck. Faces +X."""
    m = Model()
    m.ball("yellow", (0, 0, 14), (24, 18, 14), 14, 8)
    m.ball("yellow", (-21, 0, 22), (9, 9, 8), 8, 5)
    m.ball("yellow", (13, 0, 36), (13, 12, 12), 12, 8)
    m.ball("orange", (27, 0, 33), (7, 7, 3), 8, 5)
    for side in (-1, 1):
        m.ball("ink", (23, side * 6, 40), (2.4, 2.4, 3), 6, 4)
        m.ball("yellow", (-3, side * 17, 18), (12, 4, 7), 8, 5)
    return m


def grill():
    """A kettle barbecue on three legs, lid ajar, with two sausages that nobody is watching."""
    m = Model()
    for a in (30, 150, 270):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        m.tube("steel", [(40 * c, 40 * s, 104), (66 * c, 66 * s, 0)], 4, 8)
    m.ball("steel", (0, 0, 38), (42, 42, 3), 16, 4)
    bowl = [[(70 * math.cos(b) * math.cos(a), 70 * math.cos(b) * math.sin(a), 142 + 56 * math.sin(b)) for a in (2 * math.pi * j / 24 for j in range(24))]
            for b in (-math.pi / 2 + math.pi / 2 * i / 6 for i in range(7))]
    m.grid("red", bowl)
    m.ring("steel", (0, 0, 143), (0, 0, 1), 70, 4, 24, 6)
    m.tube("ink", [(0, 0, 139), (0, 0, 141)], 68, 24)
    for x in range(-60, 61, 12):
        reach = math.sqrt(68 ** 2 - x * x)
        m.tube("steel", [(x, -reach, 143), (x, reach, 143)], 1.3, 5)
    for x, y, turn in ((-22, 10, 20), (4, -16, -12), (20, 22, 35)):
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        m.tube("sausage", [(x - 19 * c, y - 19 * s, 149), (x - 13 * c, y - 13 * s, 149), (x + 13 * c, y + 13 * s, 149), (x + 19 * c, y + 19 * s, 149)], [3, 5.5, 5.5, 3], 8)
    # The lid hangs open at the back.
    lid = []
    for i in range(7):
        b = math.pi / 2 * i / 6
        lid.append([(70 * math.cos(b) * math.cos(a), 70 * math.cos(b) * math.sin(a), 52 * math.sin(b)) for a in (2 * math.pi * j / 24 for j in range(24))])
    tip = lambda p: (-78 + p[0] * 0.18 - p[2] * 0.98, p[1], 208 + p[0] * 0.98 + p[2] * 0.18)
    m.grid("red", [[tip(p) for p in row] for row in lid])
    m.fan("ink", [tip(p) for p in lid[0]][::-1])
    m.tube("wood", [(-140, -16, 218), (-140, 16, 218)], 4, 8)
    m.box("wood", (0, 104, 139), (62, 56, 5), bevel=3)
    m.box("cream", (6, 104, 146), (34, 34, 7), bevel=8)
    return m


# ---------------------------------------------------------------------------
# Garage
# ---------------------------------------------------------------------------

def minivan():
    """The family wagon, nose towards +X: 900 long, 360 wide, bonnet at 112 and roof at 268."""
    m = Model()
    arch = 66
    lower = [(-446, 34)] + [(-290 - arch, 34)] + arc(-290, 46, arch, 180, 0, 10) + [(-290 + arch, 34), (290 - arch, 34)] + \
        arc(290, 46, arch, 180, 0, 10) + [(290 + arch, 34), (440, 34), (450, 60), (444, 88), (424, 101), (330, 109), (200, 122), (-440, 126), (-450, 96)]
    m.slab("van_paint", lower, 178, bevel=16)
    cabin = [(236, 112), (128, 236), (104, 252), (60, 262), (-396, 262), (-424, 250), (-446, 112)]
    lean = lambda z: 1.0 - 0.15 * max(0.0, z - 118) / 145.0
    m.slab("van_paint", cabin, 170, bevel=10, width=lean)

    def pane(points):
        """Side glass, on both sides, just proud of the door."""
        for side in (-1, 1):
            ring = [(x, side * (170.8 * lean(z)), z) for x, z in points]
            m.fan("glass_dark", ring if side < 0 else ring[::-1])

    pane([(206, 134), (138, 212), (122, 232), (66, 236), (66, 134)])
    pane([(54, 134), (54, 236), (-150, 236), (-150, 134)][::-1])
    pane([(-162, 134), (-162, 236), (-394, 236), (-424, 134)][::-1])
    for z0, z1, x0, x1, inset in ((128, 238, 227, 130.5, 14), (134, 238, -446, -432, 18)):
        y0, y1 = 170 * lean(z0) - inset, 170 * lean(z1) - inset
        ring = [(x0, -y0, z0), (x0, y0, z0), (x1, y1, z1), (x1, -y1, z1)]
        if x0 < 0:
            ring = [(x0 - 3, y0, z0), (x0 - 3, -y0, z0), (x1 - 3, -y1, z1), (x1 - 3, y1, z1)]
        m.fan("glass_dark", ring)
    for x in (-290, 290):
        for side in (-1, 1):
            m.tube("tyre", [(x, side * 138, 52), (x, side * 174, 52)], 52, 22)
            m.tube("steel", [(x, side * 172, 52), (x, side * 177, 52)], 33, 12)
            m.tube("ink", [(x, side * 176, 52), (x, side * 178, 52)], 10, 10)
    m.box("van_trim", (446, 0, 48), (24, 330, 24), bevel=10)
    m.box("van_trim", (-448, 0, 50), (24, 330, 26), bevel=10)
    m.box("ink", (445, 0, 79), (8, 150, 17), bevel=3)
    for z in (74, 79, 84):
        m.box("steel", (449.5, 0, z), (2, 146, 1.6))
    m.box("white", (459, 0, 49), (2, 66, 18))
    m.box("white", (-461, 0, 52), (2, 66, 18))
    for side in (-1, 1):
        m.ball("lamp", (438, side * 128, 82), (11, 27, 12), 12, 7)
        m.box("tail", (-448, side * 152, 106), (8, 22, 34), bevel=3)
        m.ball("van_paint", (196, side * 184, 140), (10, 15, 12), 10, 6)
        m.box("van_stripe", (-6, side * 178.6, 84), (500, 2, 15))
        for x in (60, -156):
            m.box("ink", (x, side * 178.4, 92), (2, 1.4, 62))
        for x in (34, -130):
            m.box("steel", (x, side * 180, 112), (24, 5, 5), bevel=2)
        m.tube("ink", [(70, side * 118, 270), (-370, side * 118, 270)], 4, 8)
        for x in (60, -150, -360):
            m.tube("ink", [(x, side * 118, 258), (x, side * 118, 270)], 4, 6)
    # A surfboard nobody has used since the baby came.
    m.slab("surf", [(-330, 273), (40, 273), (64, 281), (40, 280), (-330, 280)], 42, bevel=3, center=-30)
    return m


def bicycle(frame, wheel, seat):
    """Leans on nothing: the level tips it. `wheel` is the wheel radius."""
    m = Model()
    base = wheel * 3.1
    front, back = (base / 2, 0, wheel), (-base / 2, 0, wheel)
    for hub in (front, back):
        m.ring("tyre", hub, (0, 1, 0), wheel - 3.5, 3.5, 24, 6)
        m.ring("steel", hub, (0, 1, 0), wheel - 8.5, 1.8, 24, 5)
        m.tube("steel", [add(hub, (0, -6, 0)), add(hub, (0, 6, 0))], 3.2, 8)
        for spoke in range(8):
            a = math.pi * spoke / 4
            m.tube("steel", [hub, add(hub, ((wheel - 9) * math.cos(a), 0, (wheel - 9) * math.sin(a)))], 0.7, 4, caps=False)
    crank = (-base * 0.08, 0, wheel * 0.86)
    saddle = (-base * 0.20, 0, wheel * 2.35)
    head = (base * 0.34, 0, wheel * 2.25)
    for a, b, r in ((crank, saddle, 2.8), (crank, (head[0], 0, head[2] - 9), 3.2), (add(saddle, (2, 0, -13)), head, 3.2), (head, front, 2.8)):
        m.tube(frame, [a, b], r, 8)
    for side in (-1, 1):
        m.tube(frame, [add(back, (0, side * 5, 0)), add(saddle, (0, side * 2, -16))], 1.8, 6)
        m.tube(frame, [add(back, (0, side * 5, 0)), add(crank, (0, side * 3, 0))], 1.8, 6)
        m.tube("ink", [add(crank, (side * 13, side * 5, side * 8)), add(crank, (side * 13, side * 17, side * 8))], 2.8, 6)
    m.ball(seat, add(saddle, (-3, 0, 5)), (17, 9, 5), 10, 6)
    bar = add(head, (-3, 0, 14))
    m.tube("steel", [head, bar], 2.4, 8)
    m.tube("steel", [add(bar, (-13, -30, 4)), add(bar, (0, -13, 0)), add(bar, (0, 13, 0)), add(bar, (-13, 30, 4))], 2.1, 8)
    for side in (-1, 1):
        m.tube("ink", [add(bar, (-13, side * 30, 4)), add(bar, (-24, side * 33, 4))], 3.4, 8)
    m.tube("steel", [add(crank, (0, -3, 0)), add(crank, (0, 3, 0))], wheel * 0.28, 16)
    return m


def garage_shelf(rng):
    """Steel shelving full of paint and boxes that were going to be sorted out in spring. Faces -Y."""
    m = Model()
    for x in (-118, 118):
        for y in (-32, 32):
            m.box("steel", (x, y, 160), (6, 6, 320))
    for z in (20, 115, 210, 305):
        m.box("steel", (0, 0, z), (242, 70, 4))
        x = -106
        while z < 300 and x < 62:
            kind = rng.random()
            if kind < 0.42:
                r, h = rng.uniform(13, 18), rng.uniform(26, 38)
                for stack in range(rng.choice((1, 1, 2))):
                    floor = z + 2 + stack * (h + 2)
                    m.tube("steel", [(x + r, -8, floor), (x + r, -8, floor + h)], r, 14)
                    m.tube(rng.choice(("red", "pool_blue", "yellow", "cream")), [(x + r, -8, floor + 4), (x + r, -8, floor + h - 5)], r + 0.6, 14, caps=False)
                x += 2 * r + 6
            else:
                w, h = rng.uniform(34, 62), rng.uniform(28, 64)
                m.box(rng.choice(("cardboard", "cardboard", "green", "cream")), (x + w / 2, rng.uniform(-6, 2), z + 2 + h / 2), (w, 50, h), yaw=rng.uniform(-4, 4))
                x += w + 8
    m.box("cooler", (-40, 0, 330), (96, 52, 46), bevel=6)
    m.box("white", (-40, 0, 356), (100, 56, 9), bevel=7)
    return m


def workbench():
    """A bench with a pegboard of tools behind it. Faces -Y."""
    m = Model()
    m.box("wood", (0, 0, 118), (330, 92, 12), bevel=2)
    for x in (-152, 152):
        for y in (-36, 36):
            m.box("wood", (x, y, 56), (14, 14, 112))
    m.box("wood", (0, 2, 30), (300, 76, 7))
    for x, slot, w, h in ((-95, "red", 70, 46), (0, "cardboard", 84, 58), (92, "green", 60, 40)):
        m.box(slot, (x, 0, 34 + h / 2), (w, 54, h), bevel=2)
    m.box("peg", (0, 43, 232), (320, 5, 170))
    tool = lambda x, z: (x, 37, z)
    # Hammer, spanner, saw, screwdrivers and a very long spirit level.
    m.tube("wood", [tool(-128, 180), tool(-128, 248)], 4, 8)
    m.box("steel", (-128, 36, 254), (38, 12, 14), bevel=3)
    m.tube("steel", [tool(-92, 186), tool(-92, 246)], 4, 8)
    m.ring("steel", (-92, 37, 254), (0, 1, 0), 9, 3.4, 12, 6)
    m.slab("steel", [(-66, 190), (8, 212), (8, 232), (-66, 240)], 1.2, bevel=0.5, center=37)
    m.box("wood", (22, 37, 222), (32, 5, 34), bevel=6)
    for n, slot in enumerate(("red", "yellow", "pool_blue", "red")):
        m.tube(slot, [tool(58 + 18 * n, 236), tool(58 + 18 * n, 256)], 4.2, 8)
        m.tube("steel", [tool(58 + 18 * n, 204), tool(58 + 18 * n, 236)], 1.5, 6)
    m.box("yellow", (0, 37, 290), (190, 6, 13), bevel=1)
    m.box("glass_dark", (0, 33.6, 291), (16, 1, 7))
    m.tube("ink", [(128, -4, 124), (128, -4, 136)], 26, 16)
    m.box("steel", (128, -4, 148), (46, 24, 22), bevel=4)
    m.tube("steel", [(150, -4, 146), (178, -4, 146)], 4, 8)
    return m


# ---------------------------------------------------------------------------
# Basement
# ---------------------------------------------------------------------------

def furnace():
    """An old boiler with arms. Children are certain it moves at night. Faces +X."""
    m = Model()
    m.tube("boiler", [(0, 0, 14), (0, 0, 22), (0, 0, 252), (0, 0, 290), (0, 0, 306)], [80, 88, 88, 66, 24], 24)
    for z in (40, 140, 236):
        m.ring("ink", (0, 0, z), (0, 0, 1), 89, 4, 24, 6)
    for a in (45, 135, 225, 315):
        m.tube("ink", [(70 * math.cos(math.radians(a)), 70 * math.sin(math.radians(a)), 0), (66 * math.cos(math.radians(a)), 66 * math.sin(math.radians(a)), 22)], 9, 8)
    m.box("ink", (86, 0, 84), (16, 74, 58), bevel=4)
    for n in range(5):
        m.box("ember", (95, -24 + 12 * n, 84), (3, 6, 38))
    for side in (-1, 1):
        # Two round gauges, just where the eyes would be.
        m.tube("brass", [(78, side * 27, 186), (94, side * 27, 186)], 17, 16)
        m.tube("white", [(93, side * 27, 186), (95.5, side * 27, 186)], 13.5, 16)
        m.box("ink", (96.5, side * 27 + 2, 190), (1.5, 2.4, 13))
        m.tube("boiler", [(0, side * 70, 226), (0, side * 130, 262), (0, side * 190, 352), (0, side * 260, 440), (0, side * 260, 530)], 25, 12)
        m.ring("ink", (0, side * 190, 352), (0, 0.62, 0.78), 26, 4, 12, 6)
    m.tube("boiler", [(0, 0, 300), (0, 0, 530)], 24, 12)
    return m


def water_heater():
    m = Model()
    m.tube("cream", [(0, 0, 14), (0, 0, 20), (0, 0, 226), (0, 0, 240)], [50, 56, 56, 34], 20)
    m.tube("steel", [(0, 0, 0), (0, 0, 14)], 40, 12)
    m.box("ink", (54, 0, 58), (10, 34, 30), bevel=3)
    for side in (-1, 1):
        m.tube("brass", [(0, side * 22, 232), (0, side * 22, 400), (0, side * 60, 440), (0, side * 60, 530)], 5, 8)
    return m


def laundry(rng, spread, height, count):
    """A soft heap of clothes on z = 0."""
    m = Model()
    colors = ("cloth_blue", "cloth_pink", "cloth_white", "cloth_mint", "cloth_mustard")
    for n in range(count):
        a, out = rng.uniform(0, 6.28), math.sqrt(rng.random())
        lift = (1.0 - out) ** 0.8
        x, y = spread * out * math.cos(a), spread * out * math.sin(a)
        size = rng.uniform(0.28, 0.42) * spread
        m.ball(colors[n % len(colors)], (x, y, height * lift * 0.82 + 9), (size, size * rng.uniform(0.6, 0.95), rng.uniform(14, 24)), 12, 6, bumpy(rng, 0.42))
    return m


def laundry_basket(rng):
    """A big plastic basket, heaped. A kid fits under the socks."""
    m = Model()
    ring = lambda w, d, z: [(sx * (w - 26) + 26 * math.cos(math.radians(a)), sy * (d - 26) + 26 * math.sin(math.radians(a)), z)
                            for sx, sy, start in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)) for a in (start, start + 45, start + 90)]
    m.grid("basket", [ring(66, 92, 2), ring(80, 108, 104)])
    m.fan("basket", ring(66, 92, 2)[::-1])
    for z, w, d in ((34, 71.5, 97.5), (64, 75.5, 102), (102, 81.5, 109.5)):
        outer, rim = ring(w, d, z - 5), ring(w + 3, d + 3, z + 5)
        m.grid("basket_rim", [outer, rim])
        m.grid("basket_rim", [rim, ring(w - 4, d - 4, z + 5)])
    heap = laundry(rng, 74, 40, 16)
    for slot, triangles in heap.slots.items():
        m.slots.setdefault(slot, []).extend([[((p[0] * 0.82, p[1] * 1.15, p[2] + 84), n) for p, n in t] for t in triangles])
    return m


def clothes_line(rng):
    """Eight metres of washing along X, hanging from z = 0."""
    m = Model()
    sag = lambda x: -26.0 * (1.0 - (x / 400.0) ** 2)
    m.tube("white", [(x, 0, sag(x)) for x in range(-400, 401, 50)], 1.4, 5, caps=False)
    x = -340
    for n, (slot, kind) in enumerate((("cloth_blue", "shirt"), ("cloth_white", "sheet"), ("cloth_pink", "sock"), ("cloth_pink", "sock"),
                                      ("cloth_mustard", "shirt"), ("cloth_mint", "sheet"), ("cloth_white", "shirt"))):
        w, h = {"shirt": (74, 84), "sheet": (120, 104), "sock": (20, 48)}[kind]
        top = sag(x + w / 2) + 1
        rows = []
        for i in range(6):
            z = top - h * i / 5
            rows.append([(x + w * j / 8, 5.0 * math.sin(j * 1.3 + n) * i / 5, z) for j in range(9)])
        m.grid(slot, rows, closed_u=False)
        m.grid(slot, [[(px, py + 1.2, pz) for px, py, pz in row][::-1] for row in rows], closed_u=False)
        if kind == "shirt":
            for side, at in ((-1, x), (1, x + w)):
                for push in (0.0, 1.2):
                    ring = [(at, push, top), (at + side * 24, push, top - 30), (at + side * 10, push, top - 42), (at, push, top - 26)]
                    facing = (side > 0) == (push > 0)
                    m.fan(slot, ring if facing else ring[::-1])
        for peg in (x + 6, x + w - 6):
            m.box("wood", (peg, 0.6, top + 2), (4, 5, 13))
        x += w + {"sock": 14}.get(kind, 42)
    return m


def bulb_string(rng):
    """Eight metres of party lights along X, hanging from z = 0."""
    m = Model()
    sag = lambda x: -62.0 * (1.0 - (x / 400.0) ** 2)
    m.tube("ink", [(x, 0, sag(x)) for x in range(-400, 401, 40)], 1.3, 5, caps=False)
    for n in range(13):
        x = -372 + 62 * n
        m.tube("ink", [(x, 0, sag(x)), (x, 0, sag(x) - 8)], 3.2, 6)
        m.ball("bulb", (x, 0, sag(x) - 15), (6.4, 6.4, 8.4), 8, 6)
    return m


# ---------------------------------------------------------------------------
# The neighbourhood
# ---------------------------------------------------------------------------

class SuburbModel(Model):
    """Paints with the names in SUBURB. "glow:0.4" is a glow whose window has the number 0.4, which decides whether anybody is at home."""

    def faces(self, slot, triangles, smooth=True):
        name, _, tone = slot.partition(":")
        at = (SUBURB.index(name) + 0.5, float(tone or 0.5))
        self.looks[slot] = ("Suburb", lambda point: at)
        super().faces(slot, triangles, smooth)

    def panel(self, slot, ring, way):
        """A flat face that shows itself towards `way`."""
        self.fan(slot, ring if dot(cross(sub(ring[1], ring[0]), sub(ring[2], ring[0])), way) > 0 else ring[::-1])

    def window(self, rng, across_, x, z, width, height, line, out):
        """A framed window at `x` along a wall that faces along "x" or "y"; `line` is the wall, `out` the way it faces."""
        place = (lambda u, d: (u, line + out * d)) if across_ == "x" else (lambda u, d: (line + out * d, u))

        def board(slot, u, up, wide, high, deep):
            cx, cy = place(u, deep / 2)
            self.box(slot, (cx, cy, up), (wide, deep, high) if across_ == "x" else (deep, wide, high))

        board("trim", x, z, width + 34, height + 34, 8)
        board(f"glow:{rng.uniform(0.02, 0.98):.3f}", x, z, width, height, 10)
        board("trim", x, z, 9, height, 14)
        board("trim", x, z, width, 9, 14)

    def gable_roof(self, along, line, half, low, rise, start, stop, eave=80.0, rake=70.0):
        """A roof with its ridge along "x" or "y" over the strip `line` +- `half`, and the walls under its two ends."""
        turn = (lambda u, v, z: (u, v, z)) if along == "x" else (lambda u, v, z: (v, u, z))
        reach, drop = half + eave, rise * eave / half
        for side in (-1, 1):
            for slot, lift, way in (("shingle", 0.0, 1), ("trim", -22.0, -1)):
                self.panel(slot, [turn(start - rake, line + side * reach, low - drop + lift), turn(stop + rake, line + side * reach, low - drop + lift),
                                  turn(stop + rake, line, low + rise + lift), turn(start - rake, line, low + rise + lift)], (0, 0, way))
            for at, out in ((start - rake, -1), (stop + rake, 1)):
                self.panel("trim", [turn(at, line + side * reach, low - drop - 26), turn(at, line, low + rise - 26), turn(at, line, low + rise + 4),
                                    turn(at, line + side * reach, low - drop + 4)], turn(out, 0, 0))
        for at, out in ((start, -1), (stop, 1)):
            self.panel("siding", [turn(at, line - half, low - 2), turn(at, line + half, low - 2), turn(at, line, low + rise - 24)], turn(out, 0, 0))


def neighbour_house(rng, wide, deep, tall, garage, cross):
    """A family home as wide as a street front, with lit windows on every side. It faces -Y. `garage` is the side its garage is on,
    `cross` turns the ridge of the main roof towards the street."""
    m = SuburbModel()
    m.box("siding", (0, 0, tall / 2), (2 * wide, 2 * deep, tall))
    m.gable_roof("y" if cross else "x", 0, wide if cross else deep, tall, 0.62 * (wide if cross else deep), -deep if cross else -wide, deep if cross else wide)
    if cross:
        m.window(rng, "x", 0, tall + 0.24 * wide, 170, 190, -deep, -1)
        m.window(rng, "x", 0, tall + 0.24 * wide, 170, 190, deep, 1)
    upper, lower = tall - 240, 330
    columns = [wide * f for f in ((-0.66, 0.0, 0.66) if cross else (-0.74, -0.26, 0.26, 0.74))]
    for x in columns:
        m.window(rng, "x", x, upper, 210, 270, -deep, -1)
        m.window(rng, "x", x, upper, 210, 270, deep, 1)
        m.window(rng, "x", x, lower, 250, 290, deep, 1)
    for x in columns[:-1] if garage > 0 else columns[1:]:
        if abs(x + garage * wide * 0.26) > 260:
            m.window(rng, "x", x, lower, 250, 290, -deep, -1)
    for y in (-0.5 * deep, 0.5 * deep):
        for side in (-1, 1):
            m.window(rng, "y", y, upper, 200, 270, side * wide, side)
        m.window(rng, "y", y, lower, 230, 290, -garage * wide, -garage)
    # The way in: a lit porch with two posts.
    door = -garage * wide * 0.26
    m.box("trim", (door, -deep - 6, 215), (240, 12, 440))
    m.box("door", (door, -deep - 9, 205), (190, 14, 410))
    m.box("glow:0.1", (door, -deep - 11, 330), (110, 14, 90))
    m.box("garage", (door, -deep - 110, 12), (440, 220, 36))
    m.box("trim", (door, -deep - 110, 486), (480, 240, 30))
    m.gable_roof("y", door, 230, 500, 120, -deep - 215, -deep - 2, 24, 12)
    for side in (-1, 1):
        m.box("trim", (door + side * 200, -deep - 200, 250), (26, 26, 460))
    m.box("lamp", (door, -deep - 60, 462), (34, 34, 22))
    # The garage, with a roof of its own.
    left, right = sorted((garage * wide, garage * (wide + 950)))
    middle = (left + right) / 2
    m.box("siding", (middle, 60, 260), (right - left, 2 * deep - 300, 520))
    m.gable_roof("y", middle, (right - left) / 2, 520, 280, 60 - deep + 150, 60 + deep - 150, 60)
    front = 60 - deep + 150
    m.box("trim", (middle, front - 5, 205), (700, 12, 420))
    for n in range(4):
        m.box("garage", (middle, front - 9, 56 + 98 * n), (640, 12, 92))
    m.window(rng, "x", middle, 330, 200, 180, 60 + deep - 150, 1)
    m.box("brick", (-garage * wide * 0.55, 0.3 * deep, tall + 0.5 * deep), (150, 120, deep * 0.9))
    return m


def suburb_tree(rng):
    """A garden tree for the far side of the street, about 13 metres of it."""
    m = SuburbModel()
    m.tube("bark", [(0, 0, -20), (6, 0, 330), (0, 8, 700)], [44, 30, 20], 7, caps=False)
    for center, radius in (((0, 0, 900), 330), ((230, 60, 760), 240), ((-190, 170, 790), 235), ((-70, -230, 770), 240), ((20, 30, 1130), 210)):
        m.ball("leaf", center, (radius, radius, radius * 0.8), 10, 6, bumpy(rng, 0.30))
    return m


def suburb_treeline(rng):
    """32 metres of wood for the horizon, with nothing behind it to see. It runs along X."""
    m = SuburbModel()
    x = -1650.0
    while x < 1650.0:
        radius = rng.uniform(270, 430)
        top = rng.uniform(950, 1650)
        if rng.random() < 0.28:
            m.tube("leaf", [(x, rng.uniform(-160, 160), 60), (x, 0, 0.45 * top), (x, 0, top * 1.12)], [radius * 0.62, radius * 0.42, 6], 7, caps=False)
        else:
            m.ball("leaf", (x, rng.uniform(-180, 180), top - radius), (radius, radius * 0.9, radius), 9, 6, bumpy(rng, 0.34))
            m.ball("leaf", (x + rng.uniform(-90, 90), 60, (top - radius) * 0.45), (radius * 1.1, radius * 0.8, top * 0.34), 8, 4, bumpy(rng, 0.2))
        x += radius * rng.uniform(0.85, 1.15)
    return m


def suburb_hill(rng):
    """A wooded ridge far away, 170 metres long. It runs along X."""
    m = SuburbModel()
    waves = [(rng.uniform(0.6, 3.6), rng.uniform(0, 6.28), rng.uniform(0.10, 0.30)) for _ in range(5)]
    rows = []
    for depth, height in ((-3400, 0.0), (-2300, 0.45), (-1100, 0.84), (0, 1.0), (1500, 0.6)):
        row = []
        for n in range(25):
            u = n / 24
            crest = 1500 + 1500 * sum(a * math.sin(f * u * 6.28 + p) for f, p, a in waves)
            row.append(((u - 0.5) * 17000, depth, height * crest * (0.35 + 0.65 * math.sin(math.pi * u)) - 40))
        rows.append(row)
    m.grid("hill", rows, closed_u=False)
    return m


def suburb_fence():
    """12 metres of privacy fence along X, the good side towards -Y."""
    m = SuburbModel()
    m.box("fence", (0, 0, 178), (1200, 6, 356))
    for z in (70, 300):
        m.box("fence", (0, 6, z), (1200, 8, 18))
    for n in range(4):
        m.box("fence", (-450 + 300 * n, 9, 190), (20, 20, 380))
    return m


def suburb_hedge(rng):
    """A clipped hedge, 6 metres along X."""
    m = SuburbModel()
    bumps = bumpy(rng, 0.10)
    m.ball("hedge", (0, 0, 88), (305, 82, 96), 22, 8, lambda d: (abs(d[0]) ** 7 + abs(d[1]) ** 7 + abs(d[2]) ** 7) ** (-1 / 7) * bumps(d))
    return m


def street_lamp():
    """9 metres of cast iron with the light on. Its arm reaches towards -Y."""
    m = SuburbModel()
    m.tube("iron", [(0, 0, -10), (0, 0, 46), (0, 0, 60)], [24, 22, 12], 8, caps=False)
    m.tube("iron", [(0, 0, 40), (0, 0, 780), (0, -26, 850), (0, -84, 890), (0, -170, 896)], [10, 7, 6.5, 6, 6], 8)
    m.tube("iron", [(0, -170, 872), (0, -170, 896), (0, -170, 914)], [40, 34, 6], 10)
    m.ball("lamp", (0, -170, 868), (31, 31, 24), 10, 5)
    return m


# The roofs of the house. Everything here is measured from the top of its walls, by the walls' outer faces.
ROOF_PITCH = 0.49
ROOF_SEAT, ROOF_DEEP = 48.0, 20.0       # The shingles over the wall, and what lies under them: clear of the ceiling below.
EAVE, RAKE = 95.0, 60.0
MAIN_HALF = (2045.0, 3005.0)
ANNEX_HALF = (650.0, 510.0)
# The annex on the west side, seen from the middle of the main roof.
ANNEX_FROM_MAIN = (-2695.0, 465.0)


def roof_height(half, out):
    """How high the shingles are, `out` from the ridge of a roof over a house of this half width."""
    return ROOF_SEAT + (half - out) * ROOF_PITCH


def gable(m, along, half, line, out, wall="siding"):
    """The wall under the end of a roof, with a board over the joint below. `out` is the way it faces along the ridge."""
    top = [(-half - 6, roof_height(half, half) - ROOF_DEEP), (0, roof_height(half, 0) - ROOF_DEEP), (half + 6, roof_height(half, half) - ROOF_DEEP)]
    m.plate(wall, [(half + 6, -30), *top[::-1], (-half - 6, -30)], along, *sorted((line - out * 14, line + out * 6)))
    m.plate("white", [(-half - 6, -16), (half + 6, -16), (half + 6, 14), (-half - 6, 14)], along, *sorted((line, line + out * 11)))


def rake(m, along, half, line, out):
    """The overhang past a gable: a board along each slope, and a lining under the shingles."""
    end = line + out * RAKE
    for side in (-1, 1):
        a, b = (side * (half + EAVE), roof_height(half, half + EAVE)), (0, roof_height(half, 0))
        for slot, low, high, start, stop in (("white", -34, 5, end - out * 2, end + out * 6), ("white", -ROOF_DEEP - 4, -ROOF_DEEP, line - out * 10, end)):
            m.plate(slot, [(a[0], a[1] + low), (b[0], b[1] + low), (b[0], b[1] + high), (a[0], a[1] + high)], along, *sorted((start, stop)))


def eave(m, along, half, side, start, end, corners=(0.0, 0.0)):
    """Soffit, fascia and gutter under the low edge of a slope. In an inner corner the last two stop short of the other roof's."""
    edge, low = half + EAVE, roof_height(half, half + EAVE)
    m.plate("white", [(side * a, z) for a, z in ((half - 4, low - 27), (edge - 2, low - 27), (edge - 2, low - 23), (half - 4, low - 23))], along, start, end)
    for slot, a, b, z0, z1 in (("white", edge - 6, edge, low - 27, low + 1), ("white", edge, edge + 13, low - 13, low - 1),
                               ("shingle", edge + 2, edge + 11, low - 3, low - 0.5)):
        m.plate(slot, [(side * a, z0), (side * b, z0), (side * b, z1), (side * a, z1)], along, start + corners[0], end - corners[1])


def main_roof():
    """The big roof over both storeys: the ridge runs from the street (-Y) to the back. Origin in the middle of the house."""
    m = Model()
    half, length = MAIN_HALF
    ridge, end = roof_height(half, 0), length + RAKE
    # The annex's own roof begins where this one stops on the west side.
    cut = (ANNEX_FROM_MAIN[1] - ANNEX_HALF[1] - 6, ANNEX_FROM_MAIN[1] + ANNEX_HALF[1] + 6)
    for side, runs in ((1, ((-end, end, half + EAVE),)), (-1, ((-end, cut[0], half + EAVE), (cut[0], cut[1], half), (cut[1], end, half + EAVE)))):
        for a, b, out in runs:
            low = roof_height(half, out)
            slope = [(side * out, a, low), (side * out, b, low), (0, b, ridge), (0, a, ridge)]
            m.fan("shingle", slope if side > 0 else slope[::-1])
            if out > half:
                eave(m, "y", half, side, a, b, (EAVE - 6 if a == cut[1] else 0.0, EAVE - 6 if b == cut[0] else 0.0))
    m.tube("shingle", [(0, -end - 6, ridge), (0, end + 6, ridge)], 9, 8)
    for out in (-1, 1):
        gable(m, "y", half, out * length, out)
        rake(m, "y", half, out * length, out)
    # An attic window over the street, a vent at the back, and a chimney over the living room.
    for y, out in ((-length - 6, -1), (length + 6, 1)):
        m.ring("white", (0, y + out * 5, 470), (0, 1, 0), 92, 13, 36, 8)
        m.tube("glass_dark", [(0, y, 470), (0, y + out * 5, 470)], 90, 36)
        m.box("white", (0, y + out * 6, 470), (8, 6, 180))
        m.box("white", (0, y + out * 6, 470), (180, 6, 8))
    x, y = -900.0, -1750.0
    top = ridge + 150
    m.box("brick", (x, y, (roof_height(half, 900 + 85) - 40 + top) / 2), (170, 240, top - roof_height(half, 900 + 85) + 40))
    m.box("patio", (x, y, top + 8), (198, 268, 16))
    for step in (-55, 55):
        m.tube("brick", [(x, y + step, top + 16), (x, y + step, top + 58)], [32, 27], 14)
        m.tube("ink", [(x, y + step, top + 57), (x, y + step, top + 58.5)], 21, 14)
    return m


def annex_roof():
    """The roof of the stair hall. Its ridge runs east into the main roof. Origin in the middle of the annex."""
    m = Model()
    long, half = ANNEX_HALF
    ridge, west = roof_height(half, 0), -long - RAKE
    # Where the main roof is as high as this one, plus a little way under its shingles.
    meet = lambda height: long + (height - ROOF_SEAT) / ROOF_PITCH + 25.0
    low = roof_height(half, half + EAVE)
    for side in (-1, 1):
        slope = [(west, side * (half + EAVE), low), (meet(low), side * (half + EAVE), low), (meet(ridge), 0, ridge), (west, 0, ridge)]
        m.fan("shingle", slope if side < 0 else slope[::-1])
        eave(m, "x", half, side, west, long, (0.0, EAVE))
    m.tube("shingle", [(west - 6, 0, ridge), (meet(ridge), 0, ridge)], 9, 8)
    gable(m, "x", half, -long, -1)
    rake(m, "x", half, -long, -1)
    return m


def porch_roof():
    """The little roof over the front door, held up by two brackets on the wall. It faces -Y; the wall is at y = 0, the ground at z = 0."""
    m = Model()
    half, deep, low = 345.0, -290.0, 492.0
    slope = lambda out: low + 20 + (half + 22 - out) * ROOF_PITCH
    for side in (-1, 1):
        plane = [(side * (half + 22), deep - 24, slope(half + 22)), (side * (half + 22), 8, slope(half + 22)), (0, 8, slope(0)), (0, deep - 24, slope(0))]
        m.fan("shingle", plane if side > 0 else plane[::-1])
        a, b = (side * (half + 22), slope(half + 22)), (0, slope(0))
        for low_, high, start, stop in ((-24, 4, deep - 30, deep - 22), (-12, -8, deep - 24, 8)):
            m.plate("white", [(a[0], a[1] + low_), (b[0], b[1] + low_), (b[0], b[1] + high), (a[0], a[1] + high)], "y", start, stop)
        m.plate("white", [(side * (half + 18), slope(half + 22) - 22), (side * (half + 24), slope(half + 22) - 22), (side * (half + 24), slope(half + 22) + 1),
                          (side * (half + 18), slope(half + 22) + 1)], "y", deep - 24, 8)
        # The bracket: a post on the wall, an arm, and a brace between them.
        x = side * (half - 32)
        m.box("deck", (x, -8, 398), (18, 16, 192), bevel=1)
        m.box("deck", (x, deep / 2, low - 10), (18, -deep, 22), bevel=1)
        m.plate("deck", [(-8, 318), (-8, 344), (-192, 482), (-222, 482)], "x", x - 7, x + 7)
        m.box("deck", (x, -14, 300), (24, 26, 12), bevel=1)
    m.tube("shingle", [(0, deep - 28, slope(0)), (0, 8, slope(0))], 6, 8)
    # The boarded ceiling, a beam along the front, and the gable over it.
    boards = 15
    for n in range(boards):
        width = 2 * half / boards
        m.box("deck", (-half + width * (n + 0.5), deep / 2, low + 4), (width - 1.6, -deep, 6))
    m.box("white", (0, deep / 2, low + 10), (2 * half, -deep, 6))
    m.box("white", (0, deep + 8, low), (2 * half, 16, 34))
    m.plate("siding", [(-half, low + 16), (half, low + 16), (0, slope(0) - 12)], "y", deep, deep + 8)
    m.ball("white", (0, deep - 1, low + 62), (24, 4, 24), 20, 7)
    return m


def models():
    rng = random.Random
    return {
        "SM_Hedge": hedge(rng(11), (400, 170, 200), 1500, 25, 4.5),
        "SM_Bush": hedge(rng(12), (230, 230, 190), 950, 24, 2.6),
        "SM_Tree": tree(rng(13)),
        "SM_Flowers": flowers(rng(14)),
        "SM_Doghouse": doghouse(),
        "SM_KiddiePool": pool(),
        "SM_RubberDuck": duck(),
        "SM_Grill": grill(),
        "SM_Minivan": minivan(),
        "SM_BikeMom": bicycle("green", 58, "ink"),
        "SM_BikeKid": bicycle("red", 36, "pink"),
        "SM_GarageShelf": garage_shelf(rng(15)),
        "SM_Workbench": workbench(),
        "SM_Furnace": furnace(),
        "SM_WaterHeater": water_heater(),
        "SM_LaundryPile": laundry(rng(16), 135, 66, 34),
        "SM_LaundryBasket": laundry_basket(rng(17)),
        "SM_ClothesLine": clothes_line(rng(18)),
        "SM_BulbString": bulb_string(rng(19)),
        "SM_NeighbourHouseA": neighbour_house(rng(20), 1180, 760, 1160, 1, False),
        "SM_NeighbourHouseB": neighbour_house(rng(21), 900, 880, 1120, -1, True),
        "SM_NeighbourHouseC": neighbour_house(rng(22), 1300, 720, 1080, -1, False),
        "SM_SuburbTree": suburb_tree(rng(23)),
        "SM_Treeline": suburb_treeline(rng(24)),
        "SM_Hill": suburb_hill(rng(25)),
        "SM_SuburbFence": suburb_fence(),
        "SM_SuburbHedge": suburb_hedge(rng(26)),
        "SM_StreetLamp": street_lamp(),
        "SM_MainRoof": main_roof(),
        "SM_AnnexRoof": annex_roof(),
        "SM_PorchRoof": porch_roof(),
    }


def import_meshes(names, folder, source):
    import unreal as ue
    assets = ue.EditorAssetLibrary
    tasks = []
    for name in names:
        task = ue.AssetImportTask()
        for key, value in dict(filename=str(source / f"{name}.obj"), destination_path=folder, destination_name=name,
                               automated=True, replace_existing=True, save=False).items():
            task.set_editor_property(key, value)
        tasks.append(task)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for name in names:
        mesh = assets.load_asset(f"{folder}/{name}")
        if not isinstance(mesh, ue.StaticMesh):
            raise RuntimeError(f"{folder}/{name} did not import")
        box = mesh.get_bounding_box()
        slots = [str(s.material_slot_name) for s in mesh.static_materials]
        ue.log_warning(f"YARD MESH {name}: {box.min.x:.0f}..{box.max.x:.0f} {box.min.y:.0f}..{box.max.y:.0f} {box.min.z:.0f}..{box.max.z:.0f} {slots}")
        assets.save_loaded_asset(mesh, only_if_is_dirty=False)


def build_and_import(made, folder, staging):
    """Writes every model as an OBJ and brings it into the project. create_house_meshes.py uses this too."""
    source = OUT / staging
    for name, model in made.items():
        print(f"{name}: {model.write(source / f'{name}.obj')} triangles, {len(model.slots)} materials")
    if "--obj-only" not in sys.argv:
        import_meshes(list(made), folder, source)


if __name__ == "__main__":
    build_and_import(models(), FOLDER, "YardMeshes")
