"""Shore, meadow and water plants for the lake level as FBX files (run with Blender 5.x).

    blender --background --factory-startup --python Tools/GenerateShorePlants.py

Real size in metres, origin at the ground (the bed under shallow water), colours in vertex colours and
the vertex alpha = height fraction, which M_GrassBlades uses for the wind sway (Tools/ImportShorePlants.py
imports them with it). Every blade, leaf and stem is a two-sided strip; normals point up, so a clump is
lit softly like grass. QUIETLAKE_SHORE=Reed_A,Grass_A makes only those.
  Reed_A, Reed_B - common reed (Phragmites): a clump of 2-3 m culms with alternate arching leaves and
                   nodding purple-brown panicles; a few last year's straw-coloured culms stand among them.
  Bulrush        - reedmace (Typha latifolia): grey-green twisted strap leaves to 2 m and stems with
                   a dark brown cattail and a thin spike above it.
  Sedge_A, Sedge_B - tussock sedge (Carex) for wet banks: dense arching blades, a few dark spikes.
  Grass_A        - a tuft of meadow grass, knee-low, with a few loose seed heads.
  Grass_B        - tall unmown grass to the thigh with spiky seed heads (timothy) and panicles.
  Grass_Low      - short sparse dark grass for the forest floor and under the edge.
  Lawn_A/B       - low overlapping meadow grass for the village.
  Flowers_A      - grass with chamomile and buttercups.
  Flowers_B      - grass with bellflowers, red clover and cornflowers.
Floating on the water (origin at the water surface, M_Plant, normals as modelled):
  LilyPads       - a patch of round water-lily leaves with the notch, some reddish, one curling.
  LilyWhite      - leaves with an open white water lily.
  LilyNuphar     - oval leaves of the yellow water lily (Nuphar) with yellow cups on stalks above them.
Output: Tools/GeneratedPlants/SM_<Plant>.fbx
"""
import math
import os
import random
import bmesh
import bpy
from mathutils import Vector

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'GeneratedPlants')


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def jitter(colour, rnd, amount):
    k = rnd.uniform(-amount, amount)
    return tuple(max(0.0, c + k) for c in colour)


class Builder:
    """A bmesh with a vertex-colour layer; alpha is the height of a vertex over the plant's top."""

    def __init__(self, top):
        self.bm = bmesh.new()
        self.col = self.bm.loops.layers.color.new('Col')
        self.top = top

    def strip(self, points, widths, sides, colours):
        """A strip along points; at each one half-width widths[i] towards +-sides[i] and colour colours[i]."""
        prev = None
        for p, w, s, c in zip(points, widths, sides, colours):
            row = (self.bm.verts.new(p - s * w), self.bm.verts.new(p + s * w), p, c)
            if prev:
                f = self.bm.faces.new([prev[0], prev[1], row[1], row[0]])
                for loop, (pt, cc) in zip(f.loops, ((prev[2], prev[3]), (prev[2], prev[3]), (row[2], row[3]), (row[2], row[3]))):
                    loop[self.col] = (*cc, min(1.0, max(0.0, pt.z / self.top)))
            prev = row

    def face(self, points, colour):
        """A flat polygon (a petal, a leaf of a lily) of one colour."""
        f = self.bm.faces.new([self.bm.verts.new(p) for p in points])
        for loop in f.loops:
            loop[self.col] = (*colour, min(1.0, max(0.0, loop.vert.co.z / self.top)))

    def tube(self, base, axis, length, radius, colour, sides=8):
        """A closed little cylinder (a cattail, a spikelet)."""
        axis = axis.normalized()
        u = axis.orthogonal().normalized()
        v = axis.cross(u)
        rings = []
        for z in (0.0, length):
            centre = base + axis * z
            rings.append([self.bm.verts.new(centre + (u * math.cos(2 * math.pi * k / sides) + v * math.sin(2 * math.pi * k / sides)) * radius)
                          for k in range(sides)])
        faces = [[rings[0][k], rings[0][(k + 1) % sides], rings[1][(k + 1) % sides], rings[1][k]] for k in range(sides)]
        faces += [list(reversed(rings[0])), rings[1]]
        for vs in faces:
            f = self.bm.faces.new(vs)
            for loop in f.loops:
                loop[self.col] = (*colour, min(1.0, max(0.0, loop.vert.co.z / self.top)))


def horizontal(yaw):
    return Vector((math.cos(yaw), math.sin(yaw), 0.0))


def leaf(b, rnd, start, yaw, length, width, rise, droop, base_colour, tip_colour, segments=6, twist=0.0, shape='lance'):
    """A leaf from start, leaving at rise (degrees from vertical) and bending down by droop at its tip."""
    points, widths, sides, colours = [], [], [], []
    p = start.copy()
    step = length / segments
    for i in range(segments + 1):
        t = i / segments
        angle = math.radians(rise + droop * t ** 1.6)
        d = horizontal(yaw) * math.sin(angle) + Vector((0, 0, math.cos(angle)))
        points.append(p.copy())
        if shape == 'lance':       # narrow sheath, widest a fifth of the way, a long point
            w = width * min(1.0, 0.35 + t * 5.0) * (1.0 - t) ** 0.75
        else:                      # strap: even width, rounded at the tip
            w = width * (1.0 - t ** 6) + 0.0005
        widths.append(w + 0.0004)
        sides.append(horizontal(yaw + math.pi / 2 + twist * t))
        colours.append(mix(base_colour, tip_colour, t))
        p = p + d * step
    b.strip(points, widths, sides, colours)
    return p


def culm(b, base, height, lean_yaw, lean, radius, base_colour, top_colour, segments=8):
    """An upright stem: two crossed strips, curving a little towards lean_yaw. Returns its points."""
    pts = [base + horizontal(lean_yaw) * (lean * height * (i / segments) ** 2) + Vector((0, 0, height * i / segments))
           for i in range(segments + 1)]
    for side_yaw in (lean_yaw, lean_yaw + math.pi / 2):
        b.strip(pts, [radius * (1 - 0.55 * i / segments) for i in range(segments + 1)], [horizontal(side_yaw)] * len(pts),
                [mix(base_colour, top_colour, i / segments) for i in range(segments + 1)])
    return pts


def panicle(b, rnd, top, nod_yaw, size, colour, tip_colour, strands=14):
    """A loose nodding plume of strands hanging from the top of a culm."""
    for k in range(strands):
        start = top - Vector((0, 0, size * 0.55 * k / strands))
        yaw = nod_yaw + rnd.uniform(-1.1, 1.1)
        leaf(b, rnd, start, yaw, size * rnd.uniform(0.45, 0.9) * (1.0 - 0.35 * k / strands), rnd.uniform(0.004, 0.007),
             rnd.uniform(10, 35), rnd.uniform(70, 120), colour, tip_colour, segments=4, shape='strap')
    # the plume's axis, bent over the same way
    leaf(b, rnd, top - Vector((0, 0, size * 0.6)), nod_yaw, size * 0.85, 0.003, 5, 80, colour, tip_colour, segments=4, shape='strap')


def reed(seed, culms, radius, h_min, h_max, dead_share):
    rnd = random.Random(seed)
    b = Builder(h_max)
    wind_yaw = rnd.uniform(0, 2 * math.pi)       # the clump leans and nods mostly one way
    for _ in range(culms):
        a, r = rnd.uniform(0, 2 * math.pi), radius * math.sqrt(rnd.random())
        base = Vector((math.cos(a) * r, math.sin(a) * r, -0.05))
        dead = rnd.random() < dead_share
        h = rnd.uniform(h_min, h_max) * (0.85 if dead else 1.0)
        lean_yaw = wind_yaw + rnd.uniform(-0.8, 0.8)
        if dead:
            stem, stem_top = jitter((0.50, 0.43, 0.27), rnd, 0.04), jitter((0.62, 0.55, 0.38), rnd, 0.04)
        else:
            stem, stem_top = jitter((0.13, 0.20, 0.07), rnd, 0.02), jitter((0.30, 0.34, 0.14), rnd, 0.03)
        pts = culm(b, base, h, lean_yaw, rnd.uniform(0.02, 0.09), rnd.uniform(0.006, 0.009), stem, stem_top)
        leaves = rnd.randint(2, 4) if dead else rnd.randint(8, 12)
        yaw = rnd.uniform(0, 2 * math.pi)
        for k in range(leaves):
            t = 0.18 + 0.68 * k / max(1, leaves - 1)
            start = pts[0].lerp(pts[-1], t)
            yaw += math.pi + rnd.uniform(-0.5, 0.5)            # alternate sides
            if dead:
                leaf(b, rnd, start, yaw, rnd.uniform(0.15, 0.3), rnd.uniform(0.008, 0.014), rnd.uniform(50, 80), rnd.uniform(60, 110),
                     (0.52, 0.45, 0.30), (0.66, 0.58, 0.42), segments=4)
            else:
                leaf(b, rnd, start, yaw, rnd.uniform(0.25, 0.45) * (1.1 - 0.4 * t), rnd.uniform(0.014, 0.024), rnd.uniform(30, 55),
                     rnd.uniform(35, 85), jitter((0.12, 0.23, 0.07), rnd, 0.02), jitter((0.30, 0.40, 0.15), rnd, 0.03))
        if dead:
            panicle(b, rnd, pts[-1], lean_yaw, rnd.uniform(0.15, 0.25), (0.48, 0.42, 0.32), (0.66, 0.60, 0.50), strands=9)
        elif rnd.random() < 0.85:
            panicle(b, rnd, pts[-1], lean_yaw, rnd.uniform(0.2, 0.35), jitter((0.24, 0.14, 0.12), rnd, 0.03), (0.44, 0.34, 0.27))
    return b


def bulrush(seed):
    rnd = random.Random(seed)
    b = Builder(2.3)
    for _ in range(rnd.randint(4, 5)):                 # shoots, each a fan of strap leaves
        a, r = rnd.uniform(0, 2 * math.pi), 0.3 * math.sqrt(rnd.random())
        base = Vector((math.cos(a) * r, math.sin(a) * r, -0.05))
        fan = rnd.uniform(0, 2 * math.pi)
        for k in range(rnd.randint(6, 9)):
            yaw = fan + (k % 2) * math.pi + rnd.uniform(-0.35, 0.35)
            leaf(b, rnd, base + Vector((0, 0, 0.02 * k)), yaw, rnd.uniform(1.3, 2.1), rnd.uniform(0.007, 0.011), rnd.uniform(2, 10),
                 rnd.uniform(15, 60), jitter((0.14, 0.24, 0.10), rnd, 0.02), jitter((0.36, 0.44, 0.24), rnd, 0.03),
                 segments=8, twist=rnd.uniform(-1.2, 1.2), shape='strap')
    for _ in range(rnd.randint(3, 4)):                 # flowering stems with a cattail
        a, r = rnd.uniform(0, 2 * math.pi), 0.22 * math.sqrt(rnd.random())
        base = Vector((math.cos(a) * r, math.sin(a) * r, -0.05))
        h = rnd.uniform(1.6, 2.1)
        pts = culm(b, base, h, rnd.uniform(0, 2 * math.pi), rnd.uniform(0.0, 0.03), 0.006, (0.16, 0.24, 0.10), (0.30, 0.34, 0.16))
        axis = pts[-1] - pts[-2]
        cat_len = rnd.uniform(0.14, 0.2)
        b.tube(pts[-1] - axis.normalized() * (cat_len + 0.12), axis, cat_len, rnd.uniform(0.012, 0.016), jitter((0.17, 0.10, 0.06), rnd, 0.015))
        b.tube(pts[-1] - axis.normalized() * 0.11, axis, 0.13, 0.0035, (0.32, 0.27, 0.16), sides=5)
    return b


def sedge(seed, blades, radius, h_min, h_max, spikes):
    rnd = random.Random(seed)
    b = Builder(h_max)
    for _ in range(blades):
        a, r = rnd.uniform(0, 2 * math.pi), radius * math.sqrt(rnd.random())
        base = Vector((math.cos(a) * r, math.sin(a) * r, -0.02))
        yaw = a + rnd.uniform(-0.6, 0.6)               # blades lean out of the tussock
        tip = mix((0.30, 0.38, 0.15), (0.46, 0.42, 0.20), rnd.random() ** 3)   # some tips yellowing
        leaf(b, rnd, base, yaw, rnd.uniform(h_min, h_max), rnd.uniform(0.003, 0.0045), rnd.uniform(5, 25), rnd.uniform(40, 110),
             jitter((0.07, 0.14, 0.06), rnd, 0.015), jitter(tip, rnd, 0.02), segments=6, shape='strap')
    for _ in range(spikes):
        a, r = rnd.uniform(0, 2 * math.pi), radius * 0.6 * math.sqrt(rnd.random())
        base = Vector((math.cos(a) * r, math.sin(a) * r, -0.02))
        h = rnd.uniform(h_max * 0.7, h_max * 1.05)
        pts = culm(b, base, h, rnd.uniform(0, 2 * math.pi), rnd.uniform(0.05, 0.15), 0.0025, (0.12, 0.18, 0.07), (0.25, 0.28, 0.12), segments=5)
        axis = pts[-1] - pts[-2]
        for k in range(3):
            b.tube(pts[-1] - axis.normalized() * (0.045 * k + 0.04), axis + horizontal(rnd.uniform(0, 6.3)) * 0.02, 0.035, 0.004,
                   jitter((0.12, 0.09, 0.06), rnd, 0.02), sides=5)
    return b


def stem(b, rnd, base, height, lean, colour, top_colour):
    """A thin flower stem; returns its top."""
    yaw = rnd.uniform(0, 2 * math.pi)
    pts = culm(b, base, height, yaw, lean, 0.0015, colour, top_colour, segments=4)
    return pts[-1]


def rosette(b, top, petals, length, width, colour, lift=0.15, phase=0.0):
    """Petals round a centre, opening slightly upwards."""
    for k in range(petals):
        a = phase + 2 * math.pi * k / petals
        d = Vector((math.cos(a), math.sin(a), lift)).normalized()
        side = Vector((-math.sin(a), math.cos(a), 0)) * width
        b.face([top, top + d * length * 0.35 + side, top + d * length, top + d * length * 0.35 - side], colour)


def disc(b, centre, radius, colour, n=6, up=0.002):
    b.face([centre + Vector((math.cos(2 * math.pi * k / n) * radius, math.sin(2 * math.pi * k / n) * radius, up)) for k in range(n)], colour)


def chamomile(b, rnd, top):
    rosette(b, top, 14, 0.013, 0.0028, (0.93, 0.93, 0.88), lift=0.05, phase=rnd.uniform(0, 1))
    disc(b, top, 0.0055, (0.92, 0.70, 0.08))


def buttercup(b, rnd, top):
    rosette(b, top, 5, 0.009, 0.0045, (0.95, 0.78, 0.05), lift=0.6, phase=rnd.uniform(0, 1))
    disc(b, top, 0.002, (0.85, 0.65, 0.05), n=5)


def bellflower(b, rnd, top):
    """A violet bell hanging from a bent tip."""
    hang = top + Vector((0.01, 0, -0.004))
    for k in range(5):
        a = 2 * math.pi * k / 5
        d = Vector((math.cos(a) * 0.45, math.sin(a) * 0.45, -1.0)).normalized()
        side = Vector((-math.sin(a), math.cos(a), 0)) * 0.005
        b.face([hang, hang + d * 0.007 + side, hang + d * 0.02, hang + d * 0.007 - side], (0.42, 0.30, 0.78))


def clover(b, rnd, top):
    """A round pink head of little upturned florets."""
    for k in range(10):
        a, z = rnd.uniform(0, 2 * math.pi), rnd.uniform(-0.6, 1.0)
        d = Vector((math.cos(a), math.sin(a), z)).normalized()
        side = Vector((-math.sin(a), math.cos(a), 0)) * 0.002
        c = top + d * 0.004
        b.face([c - side, c + side, c + d * 0.008 + side, c + d * 0.008 - side], (0.80, 0.36, 0.52))


def cornflower(b, rnd, top):
    rosette(b, top, 9, 0.011, 0.003, (0.22, 0.38, 0.88), lift=0.35, phase=rnd.uniform(0, 1))
    disc(b, top, 0.003, (0.25, 0.20, 0.45), n=5)


def grass(seed, blades, radius, h_min, h_max, colour, tip, heads=0, spikes=0, flowers=()):
    """A tuft of grass blades, with loose seed heads, spiky heads and flowers on stems."""
    rnd = random.Random(seed)
    b = Builder(max(h_max * 1.2, 0.3))
    for _ in range(blades):
        a, r = rnd.uniform(0, 2 * math.pi), radius * math.sqrt(rnd.random())
        base = Vector((math.cos(a) * r, math.sin(a) * r, -0.01))
        leaf(b, rnd, base, a + rnd.uniform(-0.8, 0.8), rnd.uniform(h_min, h_max), rnd.uniform(0.0022, 0.0035), rnd.uniform(3, 20),
             rnd.uniform(20, 70), jitter(colour, rnd, 0.02), jitter(tip, rnd, 0.03), segments=4, shape='strap')
    for _ in range(heads):                 # loose panicles on thin stems
        a, r = rnd.uniform(0, 2 * math.pi), radius * 0.7 * math.sqrt(rnd.random())
        top = stem(b, rnd, Vector((math.cos(a) * r, math.sin(a) * r, 0)), rnd.uniform(h_max * 0.9, h_max * 1.15), 0.1, (0.25, 0.30, 0.10), (0.42, 0.40, 0.22))
        for k in range(6):
            leaf(b, rnd, top - Vector((0, 0, 0.012 * k)), rnd.uniform(0, 6.3), 0.03, 0.0012, 30, 70, (0.42, 0.38, 0.24), (0.50, 0.44, 0.30), segments=2, shape='strap')
    for _ in range(spikes):                # timothy: a dense cylindrical spike
        a, r = rnd.uniform(0, 2 * math.pi), radius * 0.7 * math.sqrt(rnd.random())
        top = stem(b, rnd, Vector((math.cos(a) * r, math.sin(a) * r, 0)), rnd.uniform(h_max * 0.95, h_max * 1.2), 0.08, (0.25, 0.32, 0.10), (0.40, 0.42, 0.20))
        b.tube(top - Vector((0, 0, 0.06)), Vector((0, 0, 1)), 0.065, 0.0035, (0.45, 0.45, 0.30), sides=5)
    for kind, count, h in flowers:
        for _ in range(count):
            a, r = rnd.uniform(0, 2 * math.pi), radius * 0.8 * math.sqrt(rnd.random())
            top = stem(b, rnd, Vector((math.cos(a) * r, math.sin(a) * r, 0)), rnd.uniform(h * 0.75, h * 1.1), 0.1, (0.18, 0.30, 0.08), (0.24, 0.36, 0.10))
            kind(b, rnd, top)
    return b


def lily_pad(b, rnd, centre, radius, colour, rim, notch=0.35, oval=1.0, curl=0.0, n=20):
    """A floating leaf: a disc with a notch to its centre; an edge may curl up."""
    yaw = rnd.uniform(0, 2 * math.pi)
    half = notch * 0.5
    pts = []
    for k in range(n + 1):
        a = yaw + half + (2 * math.pi - notch) * k / n
        r = radius * (1 + 0.04 * math.sin(a * 3))
        p = centre + Vector((math.cos(a) * r * oval, math.sin(a) * r, 0))
        lift = curl * max(0.0, math.cos(a - yaw - math.pi)) ** 2
        pts.append(p + Vector((0, 0, lift)))
    c = centre + Vector((0, 0, 0.002))
    for k in range(n):                       # a fan of triangles: the rim darker or redder
        f = b.bm.faces.new([b.bm.verts.new(c), b.bm.verts.new(pts[k]), b.bm.verts.new(pts[k + 1])])
        for loop, col in zip(f.loops, (colour, rim, rim)):
            loop[b.col] = (*col, 1.0)


def lilies(seed, pads, spread, flowers=0, yellow=False):
    rnd = random.Random(seed)
    b = Builder(0.3)
    placed = []
    for _ in range(pads * 6):
        if len(placed) >= pads:
            break
        a, r = rnd.uniform(0, 2 * math.pi), spread * math.sqrt(rnd.random())
        centre = Vector((math.cos(a) * r, math.sin(a) * r, 0.0))
        radius = rnd.uniform(0.09, 0.15) * (1.15 if yellow else 1.0)
        if any((centre - c).length < (radius + rr) * 0.8 for c, rr in placed):
            continue
        placed.append((centre, radius))
        young = rnd.random() < 0.08            # a few young leaves still bronze
        colour = (0.20, 0.17, 0.08) if young and not yellow else jitter((0.10, 0.24, 0.06), rnd, 0.02)
        rim = (0.24, 0.15, 0.08) if young and not yellow else jitter((0.16, 0.30, 0.08), rnd, 0.03)
        lily_pad(b, rnd, centre, radius, colour, rim, notch=0.18 if yellow else 0.35, oval=1.25 if yellow else 1.0,
                 curl=0.025 if rnd.random() < 0.15 else 0.0)
    for k in range(flowers):
        centre, radius = placed[rnd.randrange(len(placed))]
        top = centre + Vector((rnd.uniform(-0.05, 0.05), rnd.uniform(-0.05, 0.05), 0.0))
        if yellow:                             # a yellow cup on a stalk 6-10 cm above the water
            top = top + Vector((0, 0, rnd.uniform(0.06, 0.1)))
            b.tube(top - Vector((0, 0, 0.08)), Vector((0, 0, 1)), 0.08, 0.003, (0.20, 0.30, 0.08), sides=5)
            rosette(b, top, 5, 0.022, 0.011, (0.95, 0.76, 0.06), lift=2.2)
            disc(b, top + Vector((0, 0, 0.008)), 0.006, (0.85, 0.55, 0.05), n=6)
        else:                                  # an open white water lily lying on the water
            top = top + Vector((0, 0, 0.012))
            rosette(b, top - Vector((0, 0, 0.006)), 8, 0.045, 0.012, (0.92, 0.90, 0.86), lift=0.25)
            rosette(b, top, 10, 0.035, 0.009, (0.96, 0.95, 0.92), lift=0.7, phase=0.3)
            disc(b, top + Vector((0, 0, 0.006)), 0.008, (0.95, 0.75, 0.10), n=8)
    return b


def lawn(seed, tint):
    """Short blades distributed across a broad patch, without a tall centre tuft."""
    rnd = random.Random(seed)
    b = Builder(0.16)
    # Two times as many blades per clump, paired with 1.5 times as many PCG points.
    for _ in range(160):
        angle = rnd.uniform(0, 2 * math.pi)
        radius = 0.32 * math.sqrt(rnd.random())
        root = Vector((math.cos(angle) * radius, math.sin(angle) * radius, -0.012))
        colour = jitter((0.105, 0.206 * tint, 0.024), rnd, 0.012)
        tip = jitter((0.238, 0.398 * tint, 0.056), rnd, 0.024)
        leaf(b, rnd, root, rnd.uniform(0, 2 * math.pi), rnd.uniform(0.096, 0.172),
             rnd.uniform(0.0021, 0.0035), rnd.uniform(2, 12), rnd.uniform(13, 35),
             colour, tip, segments=2, shape='strap')
    return b


def village_bloom(seed, species, count, height):
    """Irregular stands with tilted heads, lanceolate leaves and height-weighted wind."""
    rnd = random.Random(seed)
    b = Builder(height * 1.13)
    green, light = (.066, .159, .022), (.204, .309, .046)
    for i in range(count):
        yaw = rnd.uniform(0, math.tau)
        root = horizontal(yaw) * (.32 * math.sqrt(rnd.random())) + Vector((0, 0, -.025))
        h = height * rnd.uniform(.68, 1.14)
        stalk = culm(b, root, h, yaw, rnd.uniform(.04, .31), .0021, green, light, segments=5)
        for j in range(1, 4):
            leaf(b, rnd, stalk[j], yaw+j*2.39, rnd.uniform(.045,.12), .009 if species!='Blue' else .005,
                 38, 52, green, light, segments=3, twist=.7)
        top = stalk[-1]
        tilt = horizontal(rnd.uniform(0, math.tau))
        axis = (Vector((0, 0, 1)) + tilt*rnd.uniform(.12,.89)).normalized()
        u = axis.orthogonal().normalized()
        v = axis.cross(u)
        def radial(a):
            return u * math.cos(a) + v * math.sin(a)

        if species in ('Clover','WhiteClover'):
            for a in range(14):
                t = a * 2.4
                d = radial(t)
                side = radial(t+math.pi/2) * .0048
                p = top+d*.012*(1-a/22)+axis*(a*.0016)
                c = mix((.49,.045,.147),(.98,.41,.59),a/15)
                if species=='WhiteClover':
                    c = mix((.36,.40,.17),(.97,.94,.82),min(1.,a/9))
                b.face([top,p-side,p+d*.004+axis*.01,p+side],c)
            for j in (1,2):
                for k in range(3):
                    d = radial(k*math.tau/3 + yaw)
                    side = axis.cross(d)*.011
                    p = stalk[j]
                    b.face([p,p+d*.018+side,p+d*.035+axis*.008,p+d*.018-side],light)
            continue
        petals, radius, width, lift, colour, centre = {
            'Daisy': (17,.031,.0044,.001,(.98,.963,.86),(.98,.55,.012)),
            'Blue': (11,.024,.0057,.012,(.095,.19,.93),(.043,.026,.22)),
            'Gold': (5,.016,.008,.006,(.99,.68,.014),(.84,.34,.005)),
        }[species]
        size = rnd.uniform(.77,1.14)
        for j in range(petals):
            a = j*math.tau/petals+yaw
            d = radial(a)*radius*size*rnd.uniform(.89,1.11)
            s = radial(a+math.pi/2)*width*size
            tip = top+d+axis*(lift+rnd.uniform(-.005,.005))
            c = jitter(colour,rnd,.025)
            b.face([top,top+d*.64-s,tip-s*.61,tip+axis*.001+d*.05,tip+s*.61,top+d*.64+s],c)
            if species=='Blue':
                for sign in (-1,1):
                    b.face([top+d*.68,tip+s*(sign*.42),tip+d*.25+s*sign],c)
        b.tube(top,axis,.005,radius*.29*size,centre,10)
    return b



def bank_herb(seed, species):
    rnd = random.Random(seed)
    b = Builder(.7)
    up = Vector((0,0,1))
    shade, sun = (.034,.083,.016), (.18,.31,.055)
    if species == 'Fern':
        for i in range(11):
            a = i*2.4
            d, side = horizontal(a), horizontal(a+math.pi/2)
            length = rnd.uniform(.44,.91)
            pts = [length*(d*.81*t+up*(1.4*t-.98*t*t-.032)) for t in (j/16 for j in range(17))]
            b.strip(pts,[.003]*17,[side]*17,[mix(shade,sun,j/16) for j in range(17)])
            for j in range(3,16):
                p, t = pts[j], j/16
                for sign in (-1,1):
                    edge = side*sign
                    axis = (edge+d*.37+up*rnd.uniform(-.3,.27))*length*.17*(1-t**2)
                    for k in range(6):
                        q = p+axis*(k/6)
                        w = d*length*(1-k/7)*.024
                        b.face([q-w,q+axis*.26,q+w,q-axis*.02-up*.005],mix(shade,sun,t*.6+k*.065))
        return b
    for i in range(7 if species != 'Dock' else 2):
        root = horizontal(i*2.4)*rnd.uniform(.04,.29)-up*.02
        a = rnd.uniform(0,math.tau)
        h = rnd.uniform(.46,.81)
        if species=='Dock':
            for j in range(9):
                leaf(b,rnd,root,a+j*2.4,rnd.uniform(.39,.67),.083,32,91,shade,sun,twist=.8,shape='strap')
            continue
        if species=='Dandelion':
            h *= .42
            for j in range(7):
                leaf(b,rnd,root,a+j*2.4,.16,.016,49,46,shade,sun,segments=4)
        pts = culm(b,root,h,a,.23,.003,shade,sun,6)
        if species=='Dandelion':
            for j in range(3):
                rosette(b,pts[-1]+up*j*.002,19,.023-j*.004,.0034,(.99,.55+j*.12,.014),.18+j*.25,a+j)
        else:
            for j in range(1,6):
                for sign in (0,1):
                    leaf(b,rnd,pts[j],a+j*1.58+sign*math.pi,.155-j*.014,
                         .034-j*.003 if species=='Nettle' else .009,49,58,shade,sun,segments=5)
            if species=='Yarrow':
                for j in range(14):
                    d = horizontal(j*2.4)
                    q = pts[-1] + d*rnd.uniform(.01,.044)+up*rnd.uniform(.014,.031)
                    b.face([pts[-1],q,q+d*.002+up*.002],sun)
                    disc(b,q,.009,(.94,.88,.74),n=6)
    return b


HERBS = {
    'BankFern': lambda: bank_herb(716,'Fern'),
    'Dock': lambda: bank_herb(711,'Dock'),
    'Nettle': lambda: bank_herb(712,'Nettle'),
    'Dandelion': lambda: bank_herb(713,'Dandelion'),
    'Yarrow': lambda: bank_herb(714,'Yarrow'),
    'WhiteClover': lambda: village_bloom(715,'WhiteClover',15,.22),
}


VILLAGE_MEADOW = {
    'VillageDaisy': lambda: village_bloom(106,'Daisy',10,.57),
    'VillageCornflower': lambda: village_bloom(107,'Blue',11,.65),
    'VillageButtercup': lambda: village_bloom(108,'Gold',15,.42),
    'VillageClover': lambda: village_bloom(109,'Clover',12,.31),
    'VillageFescue': lambda: grass(111,119,.39,.24,.56,(.047,.096,.013),(.28,.35,.073),heads=6),
    'VillageTimothy': lambda: grass(112,97,.34,.44,.85,(.078,.109,.023),(.445,.41,.138),heads=4,spikes=11),
}


PLANTS = {
    'Reed_A': lambda: reed(21, 26, 0.45, 1.9, 2.7, 0.15),
    'Reed_B': lambda: reed(22, 34, 0.6, 2.2, 3.0, 0.2),
    'Bulrush': lambda: bulrush(23),
    'Sedge_A': lambda: sedge(24, 110, 0.16, 0.45, 0.85, 6),
    'Sedge_B': lambda: sedge(25, 70, 0.12, 0.3, 0.6, 3),
    'Grass_A': lambda: grass(31, 90, 0.25, 0.25, 0.5, (0.12, 0.21, 0.05), (0.42, 0.50, 0.18), heads=5),
    'Grass_B': lambda: grass(32, 110, 0.3, 0.45, 0.85, (0.11, 0.20, 0.05), (0.46, 0.50, 0.20), heads=6, spikes=7),
    'Grass_Low': lambda: grass(33, 45, 0.22, 0.1, 0.25, (0.07, 0.14, 0.04), (0.25, 0.32, 0.10)),
    'Lawn_A': lambda: lawn(136, 1.0),
    'Lawn_B': lambda: lawn(217, 1.15),
    'Flowers_A': lambda: grass(34, 50, 0.25, 0.2, 0.4, (0.12, 0.21, 0.05), (0.40, 0.48, 0.17), flowers=((chamomile, 8, 0.38), (buttercup, 6, 0.42))),
    'Flowers_B': lambda: grass(35, 50, 0.25, 0.2, 0.42, (0.12, 0.21, 0.05), (0.40, 0.48, 0.17),
                               flowers=((bellflower, 5, 0.45), (clover, 6, 0.22), (cornflower, 4, 0.5))),
    'LilyPads': lambda: lilies(41, 9, 0.55),
    'LilyWhite': lambda: lilies(42, 8, 0.5, flowers=2),
    'LilyNuphar': lambda: lilies(43, 7, 0.55, flowers=3, yellow=True),
}
FLOATING = ('LilyPads', 'LilyWhite', 'LilyNuphar')


# Pier meadow. Larger, curved leaves keep their silhouette from the far end of the pier.
def pier_tussock(iris):
    r = random.Random(3217 if iris else 3821)
    b = Builder(1.52 if iris else 1.01)
    for j in range(14 if iris else 22):
        angle = j * 2.39996
        root = horizontal(angle)*r.uniform(.05, .32 if iris else .46) - Vector((0, 0, .036))
        height = r.uniform(.84, 1.52) if iris else r.uniform(.45, .91)
        tip = mix((.32,.44,.075), (.57,.44,.12), r.random()) if iris else mix((.15,.253,.033), (.48,.38,.081), r.random()**2)
        for k in range(8):
            yaw = angle + k * (3.22 if iris else 2.4) + r.uniform(-.45, .45)
            leaf(b, r, root, yaw, height*r.uniform(.55, 1.1), r.uniform(.018, .032) if iris else r.uniform(.005, .011),
                 r.uniform(1, 18), r.uniform(15, 64) if iris else r.uniform(41, 115),
                 (.025, .054, .011), jitter(tip, r, .024), segments=5, twist=r.uniform(-.7, .7))
        if j % (4 if iris else 8) == 1:
            top = culm(b, root, height*1.15, angle, .16, .004, (.06,.11,.02), tip, 5)[-1]
            panicle(b, r, top, angle, .15, (.25,.2,.06), (.65,.49,.25), strands=5)
    return b


def pier_bloom(spike):
    # Purple loosestrife near the reeds, ivory flower clusters on the higher bank.
    r = random.Random(921 if spike else 884)
    b = Builder(1.45)
    up = Vector((0, 0, 1))
    for i in range(7 if spike else 14):
        a = i*2.39996
        h = r.uniform(.87, 1.48)
        pts = culm(b, horizontal(a)*r.uniform(.03,.24), h, a, r.uniform(.06,.19 if spike else .43),
                   .0055, (.04,.068,.015), (.23,.19,.042), 12)
        for j in range(2, 10 if spike else 12):
            for sign in (0, 1):
                leaf(b, r, pts[j], a+j*1.6+sign*math.pi, .26-.012*j, .022 if spike else .055,
                     42, 77, (.036,.082,.011), (.23,.326,.045), segments=4, twist=.4)
        if spike:
            for k in range(36):
                yaw = k*2.4
                radius = r.uniform(.014,.029)*(1.-.42*k/36)
                base = pts[9].lerp(pts[-1], k/36)
                axis = (horizontal(yaw)+up*.48)*radius
                edge = horizontal(yaw+math.pi/2)*radius*.76
                petals = mix((.21,.028,.113),(.72,.294,.58),r.random())
                b.face([base,base+axis-edge,base+axis+up*radius,base+axis+edge],petals)
                b.face([base,base+axis+edge*.76,base+axis-up*radius*.7,base+axis-edge*.76],petals)
            b.tube(pts[-1]-up*.04,up,.062,.006,(.46,.076,.18),sides=5)
        else:
            for j in range(13):
                reach = r.uniform(.02,.095)
                centre = pts[-1] + horizontal(j*2.4)*reach + up*(.07-reach*.48)
                b.face([pts[-1],centre,centre+up*.006],(.246,.264,.04))
                colour = jitter((.89,.84,.64),r,.075)
                for k in range(5):
                    p = centre + horizontal(k*2.4)*r.uniform(.004,.041) + up*r.uniform(-.017,.017)
                    radius = r.uniform(.014,.024)
                    # Angled calyces stay readable at eye level and from the water.
                    ring = [p + horizontal(m*math.pi/2+k)*radius for m in range(4)]
                    for m in range(4):
                        b.face([ring[m-1],ring[m],p+up*radius*1.27],colour)
    return b


PIER_PLANTS = {
    'PierIris': lambda: pier_tussock(True),
    'PierTuft': lambda: pier_tussock(False),
    'PierLoosestrife': lambda: pier_bloom(True),
    'PierMeadowsweet': lambda: pier_bloom(False),
}


def main():
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    only = [n for n in os.environ.get('QUIETLAKE_SHORE', '').split(',') if n]
    import sys
    plants = VILLAGE_MEADOW if '--village-meadow' in sys.argv else PLANTS
    if '--bank-herbs' in sys.argv:
        plants = HERBS
    if '--pier-plants' in sys.argv:
        plants = PIER_PLANTS
    for name, build in plants.items():
        if only and name not in only:
            continue
        for o in list(bpy.context.scene.objects):
            bpy.data.objects.remove(o, do_unlink=True)
        b = build()
        mesh = bpy.data.meshes.new('SM_' + name)
        b.bm.to_mesh(mesh)
        b.bm.free()
        floating = name in FLOATING
        for p in mesh.polygons:
            p.use_smooth = not floating
        if not floating:
            mesh.normals_split_custom_set_from_vertices([(0.0, 0.0, 1.0)] * len(mesh.vertices))
        material = 'M_Plant' if floating else 'M_GrassBlades'
        mesh.materials.append(bpy.data.materials.get(material) or bpy.data.materials.new(material))
        obj = bpy.data.objects.new('SM_' + name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        path = os.path.join(OUT, 'SM_%s.fbx' % name)
        bpy.ops.export_scene.fbx(filepath=path, use_selection=True, apply_unit_scale=True, object_types={'MESH'},
                                 mesh_smooth_type='FACE' if floating else 'OFF', colors_type='LINEAR', axis_forward='-Y', axis_up='Z',
                                 bake_space_transform=True)
        size = obj.dimensions
        print('SHORE_PLANT %s %d verts %d faces %.2f x %.2f x %.2f m' % (name, len(mesh.vertices), len(mesh.polygons), size.x, size.y, size.z))


main()
