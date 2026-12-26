"""Bake a repeating 1.9 m forest floor for the approach with Python and NumPy.

R stores diffuse value and baked crevice shading, GB horizontal relief,
A the mix of mineral grains, humus, fallen birch leaves and pine litter.
"""
from pathlib import Path
import math
import struct

import numpy as np


SIZE = 1024
rng = np.random.default_rng(95461)
y, x = np.indices((SIZE, SIZE), dtype=np.float32)


def noise(n):
    field = rng.standard_normal((n, n), dtype=np.float32)
    u, v = x*(n/SIZE), y*(n/SIZE)
    i, j = u.astype(np.int32), v.astype(np.int32)
    a, b = u-i, v-j
    a, b = a*a*(3-2*a), b*b*(3-2*b)
    k, m = (i+1) % n, (j+1) % n
    return (((1-a)*field[j,i] + a*field[j,k])*(1-b) + ((1-a)*field[m,i] + a*field[m,k])*b).astype(np.float32)


def scatter(count, size, kind):
    """Stamp rotated objects, wrapping even the smallest details at tile edges."""
    for _ in range(count):
        cx, cy = rng.integers(0, SIZE, 2)
        if kind != "gravel" and litter[cy,cx] < rng.uniform(-1.5, 1.1):
            continue
        angle = rng.uniform(-math.pi, math.pi)
        r = rng.uniform(*size)
        span = int(r)+3
        j, i = np.mgrid[-span:span+1, -span:span+1]
        a, b = math.cos(angle)/r, math.sin(angle)/r
        u, v = a*i+b*j, a*j-b*i
        ix, iy = (cx+i) % SIZE, (cy+j) % SIZE
        if kind == "gravel":
            # An angular, chipped stone, with a different cut on either side.
            v *= rng.uniform(1, 2.4)
            d = np.maximum(np.hypot(u,v)*.83, np.maximum(abs(u+.31*v), abs(.83*v-.15*u)))
            d += .11*grit[iy,ix]
            profile = np.minimum(.66-u*.25+v*.17, np.maximum(0, 1-d)**.65)
            rise = profile*r*rng.uniform(.31, .75)
            light = rng.uniform(.26,.86) + .09*grit[iy,ix]
            hue = rng.uniform(.04,.31)
        elif kind == "leaf":
            v += .17*(1-u*u)
            d = np.maximum(abs(u), abs(v)*1.62 + abs(u+.18)**1.35*.77)
            d += .037*np.cos(41*u - abs(v)*25)
            spine = np.maximum(0, 1-abs(v)*r)
            vein = np.maximum(0, np.cos(26*u - abs(v)*19))**6
            rise = .69 + abs(v)*1.1 + .26*spine + .16*vein
            light = rng.uniform(.39,.71) + .13*spine + .07*vein + .085*u
            hue = rng.uniform(.78,1.)
        else:
            v += rng.uniform(-.135,.135)*(1-u*u)
            d = np.maximum(abs(u), abs(v)*r/rng.uniform(.5,1.1) + u*u*.38)
            rise = .41 + .38*(1-d)
            light = rng.uniform(.31,.77) + .14*u
            hue = rng.uniform(.59,.9)
        alpha = np.clip((1-d)*(r if kind != "needle" else 2.4), 0, 1)
        for channel, target in ((height, height[iy,ix]+rise), (value, light), (organic, hue)):
            channel[iy,ix] += alpha*(target-channel[iy,ix])


if __name__ == "__main__":
    litter = noise(6) + .58*noise(13) + .31*noise(31)
    grit = noise(355) + .48*noise(713)
    loam = .48*noise(28) + .72*noise(67) + .49*noise(138)
    height = 1.4*loam + .42*grit + .97*noise(13)
    value = .46 + .036*litter + .056*loam + .064*grit
    organic = np.clip(.48+.09*litter, .2, .65)
    scatter(5700, (1.3, 4.2), "gravel")
    scatter(430, (4., 10.), "gravel")
    scatter(53, (9., 18.), "gravel")
    scatter(102, (7., 17.), "leaf")
    scatter(2450, (6., 19.), "needle")

    # Short contact shadows under the litter. All derivatives wrap.
    occlusion = np.zeros_like(height)
    for axis in (0,1):
        for d in (-4,-1,1,4):
            occlusion += np.maximum(0, np.roll(height,d,axis)-height) / abs(d)
    value += .04 - np.minimum(.25, occlusion*.029)

    def slope(axis):
        return .5 + .087*(np.roll(height,1,axis)-np.roll(height,-1,axis))

    bgra = np.stack((slope(0), slope(1), value, organic), axis=-1)
    target = Path(__file__).resolve().parents[1] / "Saved" / "T_ForestFloor.tga"
    target.parent.mkdir(exist_ok=True)
    target.write_bytes(struct.pack("<2xB9xHHBB", 2, SIZE, SIZE, 32, 0x28)
                       + np.uint8(np.rint(255*np.clip(bgra,0,1))).tobytes())
