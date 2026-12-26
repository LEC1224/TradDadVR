"""Bake the approach shadows offline with NumPy and Pillow.

Run BakeFoliage.py and BakeForestFloor.py, then rebuild the editor.
From the project directory, export three sets of triangles under Saved:
    UnrealEditor-Cmd.exe <absolute path to TradDadVR.uproject> -game -NullRHI
        -NoHMD -DisablePlugins=OpenXR -NoSound -Unattended -ExportApproach
        -ExecCmds="Automation RunTests TradDadVR.Climbing.SloperSurface; Quit"
        -TestExit="Automation Test Queue Empty"
Run this script with Python, then BuildForestFloor.py in the Unreal Python commandlet.
Rebake when the sun direction or the static planting and scree change.
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

SAVED = Path(__file__).resolve().parents[1] / "Saved"
SIZE = 1024
RES = 2 * SIZE


def rasterize(faces, atlas):
    # Project parallel to the game mode sun, as in BuildForestFloor.
    # The receiver uses its actual height, so shadows follow sloping soil.
    xy = faces[:, :, :2] + faces[:, :, 2:3] * np.float32([.53/.75, .65/.75])
    xy = (xy + np.float32([2150, 1280])) * (RES / 2560.) - .5
    lo = np.maximum(0, np.ceil(xy.min(axis=1))).astype(np.int32)
    hi = np.minimum(RES-1, np.floor(xy.max(axis=1))).astype(np.int32)
    w, h = (hi - lo + 1).T
    a, b, c = xy.transpose(1, 0, 2)
    u, v = b - a, c - a
    det = u[:, 0]*v[:, 1] - u[:, 1]*v[:, 0]
    valid = np.flatnonzero((w > 0) & (h > 0) & (np.abs(det) > 1e-5))

    # Process bounding boxes in batches. Evaluate coverage at each sample
    # using the actual leaf cutout, including the holes between branches.
    image = np.zeros((RES, RES), np.uint8)
    end = np.cumsum((w[valid] * h[valid]), dtype=np.int64)
    start = 0
    while start < len(end):
        stop = np.searchsorted(end, end[start] + 350000)
        ids = valid[start:stop]
        counts = w[ids] * h[ids]
        tri = np.repeat(ids, counts)
        offset = np.arange(len(tri), dtype=np.int32) - np.repeat(end[start:stop] - counts, counts)
        offset += end[start] - counts[0]
        x = lo[tri, 0] + offset % w[tri]
        y = lo[tri, 1] + offset // w[tri]
        dx, dy = x - a[tri, 0], y - a[tri, 1]
        s = (dx*v[tri, 1] - dy*v[tri, 0]) / det[tri]
        t = (dy*u[tri, 0] - dx*u[tri, 1]) / det[tri]
        inside = (s >= 0.) & (t >= 0.) & (s+t <= 1.)
        if atlas is not None:
            weights = np.stack((1.-s-t, s, t), axis=1)
            uv = np.einsum("ij,ijk->ik", weights[inside], faces[tri[inside], :, 3:])
            col, row = np.clip(uv * SIZE, 0, SIZE-1).astype(np.int32).T
            inside[inside] = atlas[row, col] >= 87
        image[y[inside], x[inside]] = 255
        start = stop
    return Image.fromarray(image).resize((SIZE, SIZE), Image.Resampling.BOX)


def shadow(level, atlas):
    faces = np.fromfile(SAVED / f"Approach-{level}.bin", "<f4").reshape(-1, 3, 5)
    rock = faces[:, 0, 3] < 0
    high = faces[:, :, 2].mean(axis=1) > 225.
    # Avoid a hard edge at the limits of the bake. Trunks and leaves
    # soften with height. A pebble keeps a narrow contact shadow.
    mask = np.zeros((SIZE, SIZE), np.float32)
    for selected, coverage, radius, strength in ((rock, None, .67, .81),
                                                 (~rock & ~high, atlas, 1.17, .50),
                                                 (~rock & high, atlas, 2.55, .28)):
        layer = rasterize(faces[selected], coverage)
        layer = layer.filter(ImageFilter.GaussianBlur(radius))
        # The canopy should soften sunlight without hiding contact shadows.
        mask += (1. - mask / 255.) * np.asarray(layer) * strength
    edge = np.clip(np.minimum(np.arange(SIZE), np.arange(SIZE)[::-1]) / 48, 0, 1)
    return Image.fromarray(np.rint(mask * edge[:, None] * edge).astype(np.uint8))


if __name__ == "__main__":
    opacity = np.asarray(Image.open(SAVED / "T_Boughs.tga").getchannel("A"))
    # RGBA is three crags and one repeating soil variation field.
    planes = [shadow(i, opacity) for i in range(3)]
    planes.append(Image.open(SAVED / "T_ForestFloor.tga").getchannel("A"))
    Image.merge("RGBA", planes).save(SAVED / "T_Approach.tga")
