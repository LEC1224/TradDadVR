"""Bake original crop, track, lane and yard colours. Python 3 + NumPy.
Positions are metres across the valley, then metres away from the crag.
"""
from pathlib import Path
import struct
import numpy as np


ROOT = Path(__file__).resolve().parents[1]
SIZE = 2048
RNG = np.random.default_rng(1168)
# Across, depth, angle relative to the field, farm model.
FARMS = [(39, 139, -0.21, 0), (-169, 197, 0.32, 2), (179, 273, -0.14, 1),
         (-79, 366, 0.06, 1), (-323, 146, 0.38, 0), (304, 102, -0.48, 2)]
Y, X = (np.indices((SIZE, SIZE), dtype=np.float32) + .5) * .5
X -= 512
Y -= 256


def noise(period):
    dim = int(1024 / period)
    knots = RNG.standard_normal((dim + 1, dim + 1), dtype=np.float32)
    knots[:, -1] = knots[:, 0]
    knots[-1] = knots[0]
    i = np.arange(SIZE, dtype=np.float32) * dim / SIZE
    j = i.astype(np.int32)
    t = i - j.astype(np.float32)
    t = t*t*(3.-2.*t)
    a = knots[:, j] * (1 - t) + knots[:, j + 1] * t
    return a[j] * (1 - t[:, None]) + a[j + 1] * t[:, None]


def mask(distance, feather=.55):
    return np.clip(.5 - distance / feather, 0, 1)


def road(points, width):
    # Closest distance to each segment, evaluated only on its footprint.
    points = np.array(points, np.float32)
    for _ in range(3):
        a, b = points[:-1], points[1:]
        points = np.vstack((points[0], np.stack((.75*a+.25*b, .25*a+.75*b), 1).reshape(-1, 2), points[-1]))
    for (x, y), (a, b) in zip(points, points[1:]):
        area = np.s_[int(2*(256+min(y,b)-6)):int(2*(256+max(y,b)+6)),
                     int(2*(512+min(x,a)-6)):int(2*(512+max(x,a)+6))]
        dx, dy = X[area] - x, Y[area] - y
        u, v = a - x, b - y
        t = np.clip((dx*u+dy*v) / (u*u+v*v), 0, 1)
        dist = np.hypot(dx - t*u, dy - t*v)
        lanes[area] = np.minimum(lanes[area], dist - width * .5)


def blend(colour, weight):
    rgb[:] += (np.asarray(colour, np.float32) - rgb) * weight[..., None]


# Approximate the three farm layouts in BohusFarm.cpp at half-metre
# resolution. Centres, half extents, eaves and ridge rise are in metres.
ROOFS = (
    ((-5.1,-.15,7.2,4.05,4.95,2.82), (13,3.6,4.6,10.75,5.2,3.16), (-16.4,10.1,4.75,2.78,2.8,1.6)),
    ((6.7,.25,6.75,3.95,4.25,2.53), (-12,2.4,4.9,11.6,5.25,2.88)),
    ((-3.1,2,5.7,3.8,3.45,2.49), (10.4,3.6,2.75,4.25,2.7,1.69)),
)


def shade_yard(x, y, angle, model, p, q):
    # The same valley rotates 0.69 radians for Birch Slab. Project the
    # midday sun halfway between the two headings and soften the edges.
    row, col = 2*(y+256), 2*(x+512)
    area = np.s_[row-80:row+80, col-80:col+80]
    p, q = p[area], q[area]
    c, s = np.cos(angle+.345), np.sin(angle+.345)
    dx, dy = (.65*c-.53*s)/.75, (-.53*c-.65*s)/.75
    shade = np.zeros_like(p)
    for ox, oy, w, h, eave, rise in ROOFS[model]:
        for z in np.linspace(0, eave + rise, 15):
            gable = max(0, (z - eave)/rise)
            a, b = (w*(1-gable), h) if w < h else (w, h*(1-gable))
            edge = np.maximum(abs(p-ox-dx*z)-a, abs(q-oy-dy*z)-b)
            shade = np.maximum(shade, .46 * mask(edge, 1.65))
    for ox, oy in [(-23,-9), (22,11), (20,-8), (-6,13), (-21,-3)]:
        u, v = p-ox, q-oy
        edge = np.hypot(u-dx*5.8, v-dy*5.8) - 3.8 + .51 * rough[area]
        shade = np.maximum(shade, .41 * mask(edge, 2.8))
        shade = np.maximum(shade, .34 * mask(np.hypot(u,v)-1.9, 3.7))
    light[area] *= 1. - shade


# Broad strips have independent harrowing directions and paired wheel ruts.
# Ditches bend gently around the granite and run into the wooded margins.
u = X + .22 * Y + 5.3 * np.sin(.017 * Y) + 2.4 * np.sin(.025 * X)
v = Y - .16 * X + 4.7 * np.sin(.012 * X) + .3 * noise(21)
row = np.zeros_like(u, np.int32)
col = np.zeros_like(row)
bank = np.full_like(u, 999)
for a in (-355, -238, -113, -28, 91, 187, 304, 395):
    col += u > a
    bank = np.minimum(bank, abs(u - a))
for b in (79, 134, 220, 312, 400, 521):
    edge = v - b - 24 * np.sin(2.4 * col + b)
    edge = np.where((col + 2*b) % 4 == 2, 1000., edge)
    row += edge > 0
    bank = np.minimum(bank, abs(edge))

palette = np.array([(68,102,55), (128,143,69), (113,131,69), (73,105,51),
                    (174,153,86), (83,120,58), (93,120,49), (174,149,91)], np.float32)
crop = (col * 5 + row * 3 + (row * col) % 3) % len(palette)
rgb = palette[crop]
furrow = np.where((row + col) % 3 == 2, u, v)
s = (furrow + 1.8 * noise(76)) % 15.
tracks = mask(abs(abs(s-7.5)-1.)-.32)
grain = RNG.standard_normal(u.shape, dtype=np.float32)
flecks = noise(3) * .052 + grain * .075
light = 1. + flecks + .094 * noise(60) + .047 * noise(10)
# Headlands turn around plot boundaries. Alternate cut and standing
# strips, leaving the narrow drill lines to fade naturally in the mips.
swath = np.where(bank < 9., bank, furrow + .33 * np.sin(.3*bank))
cut = np.choose(crop, (.012, .064, .052, .023, .039, .077, .042, .027))
rows = .027 * np.sin(furrow*1.35) + .042 * np.sin(furrow*.41) - .175 * tracks
rows += cut * np.tanh(2.4*np.sin(swath*.57))
rgb *= (1. + rows)[..., None]
verge = bank + .55 * noise(9) + .32 * noise(2) + .28 * grain
blend((128,123,73), mask(verge - 1.79))
blend((49,69,34), mask(verge - .88))
# Pasture and patches of scrub run out into the arable plots.
rough = noise(9) + .47 * noise(3) + .4 * grain
for a, b, w, h in ((-24, 96, 42, 17), (88, 186, 47, 21), (-272, 152, 31, 28),
                   (216, 86, 66, 39), (-158, 264, 52, 33), (274, 294, 58, 25)):
    r = np.hypot((X-a + .62*(Y-b))/w, (Y-b)/h)
    blend((87,102,47), mask(r - 1 + .18*rough, .48))
    blend((53,73,34), mask(r - .67 + .24*rough, .38))
    blend((136,128,104), mask(r - .34 - .23*rough, .21))
light *= 1. - .31 * mask(bank - 2.75 + noise(4), 3.2)
blend((59,89,37), mask(v - 54 + 10*noise(32), 36))

lanes = np.full_like(X, 1000)
road([(-457,38), (-310,99), (-253,130), (-192,164), (-138,178), (-64,152),
      (-24,121), (31,108), (77,99), (125,130), (167,226), (202,266), (274,232), (441,185)], 3.35)
road([(-68,154), (-54,193), (-75,254), (-54,326), (-91,349), (-212,352), (-309,322)], 2.8)
road([(144,172), (207,142), (249,112), (338,67), (435,8)], 2.65)
for x, y, a, model in FARMS:
    c, s = np.cos(a), np.sin(a)
    dx, dy = X - x, Y - y
    p, q = c*dx+s*dy, c*dy-s*dx
    lawn = np.maximum(abs(p)-26, abs(q)-16)
    blend((43,68,31), mask(lawn-.69+.27*rough, 2.3))
    blend((90,122,53), mask(lawn+.4+.23*rough, 1.1))
    entrances = {39:(48,105), -169:(-153,172), 179:(181,244), -79:(-73,344),
                 -323:(-301,104), 304:(292,92)}
    road([entrances[x], (x+s*14, y-c*14), (x+s*9, y-c*9)], 2.55)
    blend((176,163,129), mask(np.maximum(abs(p)-17, abs(q+8)-3)+.36*grain))
    shade_yard(x, y, a, model, p, q)

blend((119,118,73), mask(lanes-1.6+.26*grain, 1.5))
blend((164,156,135), mask(lanes+.11*grain, .73))
light += .044 * mask(abs(lanes+.7)-.32)
rgb *= light[..., None]

# A spare linear mask carries wind ripples for the coastal water material.
wind = .5 + .115 * noise(104) + .068 * noise(46) + .048 * noise(19) + .033 * noise(9) + .022 * noise(4) + .015 * grain
# Broad pools of warm light across the fields. Sample after wind so
# the shared alpha channel is unchanged on the coast.
patch = np.clip(.61 + .43*noise(92) + .18*noise(33) + .07*rough, 0, 1)
rgb *= np.array([.78,.82,.91], np.float32) + patch[...,None]*np.array([.34,.26,.09], np.float32)
bgra = np.concatenate((rgb[..., ::-1], (wind * 255)[..., None]), axis=2)
target = ROOT / "Saved" / "T_Valley.tga"
target.parent.mkdir(exist_ok=True)
with target.open("wb") as stream:
    stream.write(struct.pack("<2xB9xHHBB", 2, SIZE, SIZE, 32, 0x28))
    stream.write(np.clip(bgra, 0, 255).astype(np.uint8).tobytes())

with (ROOT / "Source/TradDadVR/BohusSites.inl").open("w") as out:
    out.write("// Generated by Tools/BakeValley.py with the matching lane and yard coordinates.\n")
    for x, y, a, model in FARMS:
        out.write(f"{{{x}, {y}, {a}f, {model}}},\n")
