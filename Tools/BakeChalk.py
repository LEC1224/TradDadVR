"""Draw fingertip strokes for the route book's permanent IDs. Run before BuildChalk.py."""
from pathlib import Path
import re

import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[1]
routes = re.findall(r'\{TEXT\("([^"]+)"\), TEXT\("([^"]+)"\), TEXT\("[^"]+"\), L::\w+, \d+, (\d+)',
                    (root / "Source/TradDadVR/ClimbRoutes.cpp").read_text(encoding="utf-8"))
# Keep every original mark at the same texel density. The square atlas
# fits fifteen rows of four marks (see RouteChalk.cpp).
atlas = np.zeros((2048, 2048), np.uint8)
columns = atlas.shape[1] // 512
cell_height = 136

# Hand-drawn centre lines, in pairs of x/y digits. Baseline 8, x-height 3.
# Spaces lift the finger. A and B on the y axis are descenders.
paths = {
    'A': '08316088 2666', 'B': '1811 01306071634515 456475684818',
    'C': '7130111316285877', 'D': '1118 0130617375683818', 'E': '701111181878 1464',
    'F': '1811 1170 1564', 'H': '1018 7078 1574', 'I': '1050 3138 1858',
    'L': '101878', 'M': '0810468098', 'N': '18107770',
    'O': '402011141728587774716040', 'P': '1811 01406173644515',
    'R': '1811 01406173644515 3578', 'S': '71301113245667583818',
    'T': '0180 4148', 'U': '101638587670', 'V': '004880', 'W': '0018467880',
    'a': '6353331416284764 6368', 'b': '1018 15336466684718',
    'c': '63331416284867', 'd': '65331416284766 7068',
    'e': '15656453331416284867', 'é': '15656453331416284867 3150', 'f': '2814315061 0454',
    'g': '6453331416284765 636A4B2B0A', 'h': '1018 1633546668',
    'i': '1318 1010', 'j': '43492B1B0A 4040', 'k': '1018 631658', 'l': '201728',
    'm': '1318 15334448 46637488', 'n': '1318 1533546668',
    'o': '431416284867655333', 'p': '131B 15335466684717',
    'r': '1318 163454', 's': '533314253546473818',
    't': '21273857 0353', 'u': '13172847656368', 'v': '133863',
    'w': '1328284444686873', 'x': '1368 6318', 'y': '13284765 63684A2B0A', 'z': '13631868',
    'ä': '6353331416284764 6368 2020 5050', 'å': '6353331416284764 6368 3041322130',
    '0': '3011141738586764614030', '1': '033138', '2': '12113050616345171868',
    '3': '11406154345667583818', '4': '410676 5158', '5': '611114345466584818',
    '6': '6021141728586765441525', '7': '016028', '+': '1565 3337', '-': '1565', '.': '1818',
}


def letters(text):
    shapes, advance = [], 0
    for ch in text:
        if ch == ' ':
            advance += 4
            continue
        glyph = [np.array([(int(x), int(y, 12)) for x, y in zip(part[::2], part[1::2])], float)
                 for part in paths[ch].split()]
        left, right = np.min(np.vstack(glyph)[:, 0]), np.max(np.vstack(glyph)[:, 0])
        shapes.append(([p + (advance - left, 0) for p in glyph], advance))
        advance += right - left + 2.45
    return shapes, advance - 2.45


def paint(name, grade, index):
    rng = np.random.default_rng(550 + index)
    tile = np.zeros((cell_height, 512), float)
    slope = rng.uniform(-.018, .013)
    slant = rng.uniform(.03, .23)

    def stroke(points, radius):
        # Round turns and let the width and deposit taper along each stroke.
        for _ in range(2):
            mid = .77 * points[:-1] + .23 * points[1:]
            other = .23 * points[:-1] + .77 * points[1:]
            points = np.vstack([points[0], np.stack((mid, other), 1).reshape(-1, 2), points[-1]])
        pressure = rng.uniform(.86, 1.08)
        for j, (a, b) in enumerate(zip(points, points[1:])):
            width = radius * (.94 + .12 * np.sin(.8 * j)) * (1 - .18 * j / len(points))
            x0, y0 = np.maximum(0, np.floor(np.minimum(a, b) - 10).astype(int))
            x1, y1 = np.ceil(np.maximum(a, b) + 10).astype(int)
            y, x = np.mgrid[y0:min(cell_height, y1), x0:min(512, x1)]
            dx, dy = b - a
            t = np.clip(((x - a[0]) * dx + (y - a[1]) * dy) / max(.001, dx * dx + dy * dy), 0, 1)
            d = np.hypot(x - a[0] - dx*t, y - a[1] - dy*t) / width
            dab = (.85 * np.clip(1.7 - 1.34*d, 0, 1) + .17 * np.exp(-.6*d*d)) * pressure
            patch = tile[y0:y1, x0:x1]
            np.maximum(patch, dab, out=patch)

    for label, top, size in [(name, 20, 6.4), (grade, 82, 4.8)]:
        glyphs, length = letters(label)
        scale = min(size, 460 / length)
        start = 256 - scale * length / 2 + (rng.uniform(-23, 23) if label == grade else 0)
        for glyph, offset in glyphs:
            tilt, bounce = rng.uniform(-.08, .08), rng.uniform(-2.2, 2.2)
            for path in glyph:
                x, y = path.T
                u = start + scale * (x + (8-y) * (slant + tilt))
                v = top + scale * (y + tilt * (x-offset)) + bounce + slope * (u-256)
                xy = np.stack((u, v), 1) + rng.normal(0, .85, path.shape)
                stroke(xy, min(5.5, .82 * scale))
    # Clumps and bare grains interrupt even an otherwise heavy mark.
    dust = rng.normal(0, 1, tile.shape)
    smudge = sum(np.roll(dust, (i, j), (0, 1)) for i in range(-2, 3) for j in range(-2, 3)) / 5
    tile *= np.clip(.84 + .24*dust + .13*smudge, .02, 1.)
    row, col = index // columns * cell_height, index % columns * 512
    mark = np.clip(tile * 255, 0, 255).astype(np.uint8)
    # Leave the two-texel guard sampled by RouteChalk.cpp completely clear.
    assert not (mark[:2].any() or mark[-2:].any() or mark[:, :2].any() or mark[:, -2:].any()), name
    atlas[row:row+cell_height, col:col+512] = mark


assert sorted(int(r[2]) for r in routes) == list(range(37))
assert len(routes) <= columns * (atlas.shape[0] // cell_height)
for name, grade, number in routes:
    paint(name, grade, int(number))
target = root / 'Saved/T_RouteChalk.tga'
target.parent.mkdir(exist_ok=True)
Image.fromarray(atlas).convert('RGB').save(target)
