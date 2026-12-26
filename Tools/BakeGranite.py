"""Bake the 65 cm tile of linear shader masks to Saved/T_Granite.tga.

Run with Python 3 and NumPy. R is mineral brightness, GB are signed surface
slopes biased by 0.5, and A is an independent multiscale weathering field.
"""

from pathlib import Path
import struct

import numpy as np


SIZE = 1024
RNG = np.random.default_rng(413379)
Y, X = (np.indices((SIZE, SIZE), dtype=np.float32) + 0.5) / SIZE


def noise(cells):
    """Periodic, smooth value noise with the same period as the mineral grid."""
    lattice = RNG.standard_normal((cells, cells), dtype=np.float32)
    x, y = X * cells, Y * cells
    i, j = x.astype(np.int32), y.astype(np.int32)
    u, v = x - i.astype(np.float32), y - j.astype(np.float32)
    u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v)
    a, b = (i + 1) % cells, (j + 1) % cells
    return ((1 - u) * lattice[j, i] + u * lattice[j, a]) * (1 - v) + (
        (1 - u) * lattice[b, i] + u * lattice[b, a]
    ) * v


def packed(field, contrast):
    return np.clip(0.5 + (field - field.mean()) * (contrast / field.std()), 0, 1)


def granite():
    # Break the boundaries on the scale of cleavage chips. Both crystal
    # populations share the same distortion so their edges interlock.
    def warp():
        return (1.3 * noise(78) + 0.57 * noise(211) + 0.26 * noise(563)) / SIZE

    x, y = X + warp(), Y + warp()
    value = np.zeros_like(X)
    relief = np.zeros_like(X)
    # Mica tends to cluster along mineral boundaries. Keep the flecks
    # inside individual grains and break up the even salt-and-pepper look.
    dark = .052 + .034 * noise(9) + .014 * noise(36)
    for cells in (193, 31):
        # Jittered sites, with orientation and mineral constant per grain.
        sites = RNG.random((5, cells, cells), dtype=np.float32)
        sites[2] *= np.pi
        cosine, sine = np.cos(sites[2]), np.sin(sites[2])
        px, py = x * cells, y * cells
        ix, iy = np.floor(px).astype(np.int32), np.floor(py).astype(np.int32)
        fx, fy = px - np.floor(px), py - np.floor(py)
        best = np.full_like(X, 10)
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                i, j = (ix + dx) % cells, (iy + dy) % cells
                u, v = fx - dx - sites[0, j, i], fy - dy - sites[1, j, i]
                c, s = cosine[j, i], sine[j, i]
                a, b = u * c + v * s, v * c - u * s
                kind, size = sites[3, j, i], sites[4, j, i]
                if cells == 193:
                    # Intergrown feldspar, smoky quartz and dark mica flakes.
                    d = a * a + b * b * (1 + size)
                    light = np.where(kind < dark, -0.59 + 2.6 * kind, kind * 0.51 - 0.26)
                    height = 0.4 * light + size * 0.22 - 0.16 * d
                else:
                    # Sparse 8-18 mm tabular feldspars with a twin plane.
                    d = (np.maximum(abs(a), abs(b) * 2) + abs(b) * 0.3) / (0.2 + size * 0.23)
                    light = 0.16 + 0.21 * size + 0.09 * np.sign(b)
                    height = 0.18 + 0.05 * np.sign(b) - 0.08 * d
                    d[(kind > 0.48) | (d > 1)] = 11
                take = d < best
                np.copyto(value, light, where=take)
                np.copyto(relief, height, where=take)
                np.minimum(best, d, out=best)

    grain = RNG.standard_normal(X.shape, dtype=np.float32)
    chips = noise(411)
    # Fractured quartz stringers with a darker edge cut across crystals.
    seam = np.abs(noise(6) + .32*noise(13) + .071*noise(49) + .034*noise(129) + .019*chips)
    quartz = np.clip(1 - seam*14, 0, 1)
    rim = np.clip(1 - abs(seam-.077)*38, 0, 1)
    value = value*(1-.63*quartz) + .26*quartz - .092*rim
    relief += .09*quartz - .086*rim + .042*grain + .097*chips + .14*noise(118)
    value += 0.068 * grain + 0.094 * chips + 0.041 * noise(35)
    slopes = [np.roll(relief, 1, axis) - np.roll(relief, -1, axis) for axis in (1, 0)]
    return packed(value, 0.14), packed(slopes[0], 0.07), packed(slopes[1], 0.07)


def weathering():
    patch = noise(5) + 0.75 * noise(11) + 0.52 * noise(27)
    detail = 0.41 * noise(56) + 0.29 * noise(124) + 0.22 * noise(253) + 0.16 * noise(527)
    border = np.maximum(0, 1 - abs(patch + detail - 0.94) * 3)
    return packed(patch + detail + 0.4 * border, 0.17)


if __name__ == "__main__":
    red, green, blue = granite()
    data = np.rint(255 * np.stack((blue, green, red, weathering()), axis=-1)).astype(np.uint8)
    target = Path(__file__).resolve().parents[1] / "Saved" / "T_Granite.tga"
    target.parent.mkdir(exist_ok=True)
    with target.open("wb") as stream:
        # Uncompressed true color, top-left origin, eight alpha bits.
        stream.write(struct.pack("<2xB9xHHBB", 2, SIZE, SIZE, 32, 0x28))
        stream.write(data.tobytes())
