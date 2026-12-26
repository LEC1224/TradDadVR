"""Bake the daylight hemisphere for M_Daylight with Python 3 and NumPy.

Cloud shapes, scattering and extinction are integrated offline. The runtime
material uses the inverse equal-area projection and a single filtered read.
"""
from pathlib import Path
import struct

import numpy as np


SIZE = 1024
SUN = np.array([-.53, -.65, .75], dtype=np.float32)
SUN /= np.linalg.norm(SUN)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def sample(field, u, v, cubic=False):
    """Bilinear lookup on a repeating, square lattice."""
    size = len(field)
    x, y = u * size, v * size
    i, j = np.floor(x).astype(np.int32), np.floor(y).astype(np.int32)
    a, b = x - i.astype(np.float32), y - j.astype(np.float32)
    if cubic:
        a, b = a*a*(3-2*a), b*b*(3-2*b)
    i %= size
    j %= size
    k, m = (i + 1) % size, (j + 1) % size
    return ((1-a)*field[j, i] + a*field[j, k])*(1-b) + ((1-a)*field[m, i] + a*field[m, k])*b


class Volume:
    """Periodic XY, interpolated in Z. Only keep two slices of an octave."""
    def __init__(self, rng, cells):
        self.rng = rng
        self.cells = cells
        self.index = -1
        self.next = self.plane()

    def plane(self):
        n = self.cells
        lattice = self.rng.standard_normal((n,n), dtype=np.float32)
        t = np.arange(SIZE, dtype=np.float32) * (n/SIZE)
        i = t.astype(np.int32)
        j = (i+1) % n
        a = smooth(0, 1, t-i.astype(np.float32))
        rows = (1-a)*lattice[:,i] + a*lattice[:,j]
        return (1-a[:,None])*rows[i] + a[:,None]*rows[j]

    def at(self, depth):
        z = self.cells * depth
        while self.index < int(z):
            self.first, self.next = self.next, self.plane()
            self.index += 1
        w = smooth(0, 1, z-self.index)
        return (1-w)*self.first + w*self.next


def advect(light, step):
    # Bilinear shear between successive horizontal slices along the sun ray.
    for axis, delta in enumerate(step[::-1]):
        k = int(np.floor(delta))
        a = delta - k
        light = (1-a)*np.roll(light,-k,axis) + a*np.roll(light,-k-1,axis)
    return light


def sky():
    rng = np.random.default_rng(591)
    v, u = (np.indices((SIZE, SIZE), dtype=np.float32) + .5) / SIZE

    def noise(n, a=u, b=v):
        return sample(rng.standard_normal((n, n), dtype=np.float32), a, b, True)

    # Inverse of uv = .5 + .48 * view.xy / sqrt(1 + view.z).
    x, y = (u - .5) / .48, (v - .5) / .48
    z = np.maximum(0, 1 - x*x - y*y)
    x, y = x*np.sqrt(1+z), y*np.sqrt(1+z)
    sun = np.clip(x*SUN[0] + y*SUN[1] + z*SUN[2], 0, 1)
    warm = np.array([1., .915, .77], dtype=np.float32)
    # Thin, wind-sheared ice above the broken low cloud.
    dx, dy = x/(z+.17), y/(z+.17)
    sx, sy = .15*dx + .03*dy, .11*dy - .034*dx
    sy += .018*noise(7, sx, sy) + .008*noise(23, sx, sy)
    silk = noise(9, sx, sy) + .41*noise(26, sx, sy*5) + .27*noise(54, sx, sy*6)
    ice = .19*smooth(.25, 2.4, silk)*smooth(.04, .4, z)

    # Integrate the cloud layer from the top down. Distances are in
    # cloud-base heights. Each slice receives the light transmitted by
    # higher slices, both vertical skylight and warm directional sunlight.
    span, height, layers = 7.3, .46, 96
    step = height/layers
    ray_x, ray_y = x/((z+.014)*span), y/((z+.014)*span)
    sun_step = SUN[:2]/SUN[2] * (SIZE*step/span)
    cover = .73*noise(6) + .42*noise(12)
    bottom = .026*noise(16) + .014*noise(50)
    octaves = [Volume(rng,n) for n in (19,39,81,163,327,655)]
    direct, diffuse = np.ones_like(z), np.ones_like(z)
    trans, light = np.ones_like(z), np.zeros_like(z)
    for k in range(layers):
        h = height - (k+.5)*step
        turbulence = sum((.59**i)*field.at(k*step/span) for i,field in enumerate(octaves))
        shape = cover + .64*turbulence - .37 - 2.64*(h/height)**1.56
        density = smooth(-.14, .65, shape) * smooth(-.014, .062, h-bottom)
        optical = density*(19*step)
        direct = advect(direct, sun_step)*np.exp(-optical/SUN[2])
        diffuse *= np.exp(-optical*.82)
        # March through this layer from the viewpoint below. Keep the two
        # integrals separate so clear sky can still be shaded analytically.
        px, py = ray_x*(1+h), ray_y*(1+h)
        transmit = np.exp(-sample(optical, px, py)/(z+.075))
        shade = sample(.71*direct+.29*diffuse, px, py)
        light = light*transmit + shade*(1-transmit)
        trans *= transmit
    mist = smooth(.023, .26, z)*(1-smooth(.97, .999, sun))
    cloud = np.array([.312, .406, .526], dtype=np.float32)
    amount = mist*(1-trans)
    radiance = cloud*amount[..., None] + warm*(light*mist*(.91+.51*sun**7))[..., None]
    back = (1-amount)*ice
    radiance += back[..., None]
    return np.dstack((radiance/1.45, 1-amount-back))


if __name__ == "__main__":
    data = np.uint8(np.rint(255*np.clip(sky(), 0, 1)))
    target = Path(__file__).resolve().parents[1] / "Saved" / "T_Daylight.tga"
    target.parent.mkdir(exist_ok=True)
    target.write_bytes(struct.pack("<2xB9xHHBB", 2, SIZE, SIZE, 32, 0x28) + data[:, :, [2,1,0,3]].tobytes())
