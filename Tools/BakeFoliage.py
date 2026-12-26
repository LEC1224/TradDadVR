"""Bake the foliage shader's botanical coverage masks. Run with Pillow before BuildFoliage.py."""
from math import cos, sin, pi
from pathlib import Path
from random import Random

from PIL import Image, ImageDraw

rng = Random(231)
rand = rng.uniform
atlas = Image.new("RGBA", (1024, 1024), (113, 122, 102, 0))


def tint(light):
    return tuple(min(255, int(v * light)) for v in (137, 130, 102)) + (255,)


def shoot(start, angle, length, order, light, birch):
    x, y = start
    end = (x + length * cos(angle), y + length * sin(angle))
    if order:
        draw.line((start, end), tint(light * .49), max(1, round(length * .036)))
        for i in range(6):
            along = rand(.15, .31) + i * .13
            p = (x + (end[0] - x) * along, y + (end[1] - y) * along)
            branch_angle = angle + (-1) ** i * rand(.32, 1.14) * (1.25 - .45 * along)
            shoot(p, branch_angle, length * rand(.41, .68), order - 1, light * rand(.79, 1.26), birch)
        return
    draw.line((start, end), tint(light * .65), 2)
    for i in range(14 if birch else 24):
        t = rand(.04, 1.04)
        a = angle + rand(-1.27, 1.27)
        cx, cy = x + (end[0] - x) * t, y + (end[1] - y) * t
        size = rand(6, 14) if birch else rand(8, 21)
        dx, dy = cos(a) * size, sin(a) * size
        color = tint(light * rand(.43, 1.65))
        if birch:
            draw.polygon([(cx, cy), (cx + .33*dx - .37*dy, cy + .33*dy + .37*dx),
                          (cx + dx, cy + dy), (cx + .41*dx + .29*dy, cy + .41*dy - .29*dx)], color)
        else:
            draw.line(((cx, cy), (cx + dx, cy + dy)), color, rng.choice((1, 2, 2, 3)))


for tile in range(4):
    field = Image.new("RGBA", (640, 640), (127, 131, 117, 0))
    draw = ImageDraw.Draw(field)
    birch = tile % 2 == 1
    if tile < 2:
        for i in range(11):
            a = 2*pi*i/11 + rand(-.27, .27)
            shoot((320 + rand(-22, 22), 320 + rand(-15, 15)), a, rand(74, 140), 2,
                  rand(.65, 1.17) - .18*sin(a), birch)
    else:
        for i in range(16):
            step = i / 16
            p = (320 + 12*sin(step*7), 509 - 395*step)
            a = rand(-.53, .04) - step*.51
            if i % 2:
                a = pi - a
            shoot(p, a, rand(94, 139) * (1.03 - step**4*.61), 2, rand(.57, 1.13) + step*.26, birch)
    # Centre and pad each crown for independent mip levels.
    box = field.getbbox()
    width = 512 if tile < 2 else 256
    sprig = field.crop(box).resize((width-36, 476 if tile < 2 else 350), Image.Resampling.LANCZOS)
    atlas.paste(sprig, ((tile % 2)*width + 18, (tile // 2)*512 + 18))

# A copse rather than a single crown per quad in the distance. Stagger
# successive ranks of firs and leave sky between the highest leaders.
stand = Image.new("RGBA", (476, 350), (116, 121, 104, 0))
draw = ImageDraw.Draw(stand)
trees = Random(485)
for row in range(3):
    for i in range(9):
        x = i * 46 + trees.uniform(40, 67)
        height = (trees.uniform(208, 344) - row * 63) * (1.-.56*(abs(i-4)/4)**2)
        lean = trees.uniform(-17, 17)
        bright = trees.uniform(.65, 1.31)
        draw.line((x, 350, x+lean, 350-height), tint(.57), 3)
        for j in range(53):
            t = (j+1) / 54
            y = 350 - height*t
            u = x + lean*t
            for sign in (-1, 1):
                reach = sign * trees.uniform(22, 38) * (1.-t**2)**.78
                slope = trees.uniform(-.16, .64)
                b = bright * (.45 + t*.78) * trees.uniform(.64, 1.25)
                for k in range(10):
                    f = trees.uniform(.08, 1.)
                    p, q = u+reach*f, y+slope*abs(reach)*f
                    draw.line((p-4*sign, q-3, p+4*sign, q+6), tint(b * trees.uniform(.61, 1.42)), 5)
atlas.paste(stand, (530, 530))

# A strip running lengthwise up the trunk. Overlap weathered scales,
# long splits and the small scars left by dead twigs.
draw = ImageDraw.Draw(atlas)
draw.rectangle((0, 900, 1024, 1024), (85, 82, 77, 255))
for i in range(3100):
    x, y = rand(-77, 1024), rand(908, 1024)
    w, h = rand(12, 72), rand(2, 8)
    val = int(rand(46, 187))
    draw.polygon([(x, y), (x+w*.43, y-h), (x+w, y-.7*h), (x+.8*w, y+.1*h),
                  (x+.28*w, y+.45*h)], (val, int(val*.95), int(val*.89), 255))
    draw.line(((x, y), (x+w*.43, y-h), (x+w, y-.7*h)), tint(rand(.22, 1.7)), 1)
for i in range(460):
    x, y = rand(0, 1024), rand(919, 1024)
    draw.line(((x, y), (x+rand(-2, 2), y-rand(2, 14))), tint(rand(.09, .69)), rng.choice((1, 1, 2)))
for y in range(906, 1024):
    for x in range(1024):
        val = int(atlas.getpixel((x, y))[0] * rand(.63, 1.42))
        atlas.putpixel((x, y), (val, val, val, 255))

# Share the bottom strip with the tree trunks. The fern runs from
# root to tip along U, with a central rib and alternating leaflets.
# Use a separate seed so changes here never regenerate the canopy.
herbs = Random(213)
atlas.paste((104, 126, 87, 0), (566, 906, 1024, 1024))
frond = Image.new("RGBA", (320, 100), (114, 131, 80, 0))
draw = ImageDraw.Draw(frond)
draw.line((0, 50, 315, 50), (149, 153, 71, 255), 3)
for sign in (-1, 1):
    for i in range(25):
        t = i / 25
        x = 56 + 244*t + (sign+1)*2 + herbs.uniform(-1, 1)
        reach = (1 - t**3) * herbs.uniform(34, 46)
        lean = herbs.uniform(13, 23)
        light = herbs.uniform(.76, 1.16)
        draw.line((x, 50, x + lean, 50 + sign*reach), tint(light), 2)
        for j in range(8):
            f = (j+1) / 9
            a, b = x + lean*f, 50 + sign*reach*f
            length = min(7, reach*.23)*(1-.67*f**3)
            for side in (-1, 1):
                u, v = a + side*length, b + (7 - 3*side)*sign
                draw.polygon(((a-1, b), (a+2, b), (u+2,v-sign*3), (u,v)),
                             tint(light*herbs.uniform(.72, 1.2)))
atlas.paste(frond, (692, 914))

# Tufts include a few dry seed heads mixed with the individual blades.
grass = Image.new("RGBA", (80, 100), (130, 131, 99, 0))
draw = ImageDraw.Draw(grass)
for i in range(22):
    root, tip = herbs.uniform(21, 59), herbs.uniform(2, 78)
    h = herbs.uniform(18, 68) if i > 3 else herbs.uniform(8, 24)
    mid = .48*(tip-root) + root + herbs.uniform(-8, 8)
    draw.polygon(((root-2,100),(root+2,100),(mid+1,60),(tip,h),(mid-1,60)), tint(herbs.uniform(.66,1.22)))
    if i < 4:
        draw.line((tip,h+1,tip-1,h-7), (202, 180, 119, 255), 3)
atlas.paste(grass, (588, 914))

# Smaller branches and ground stems sample a single opaque texel.
ImageDraw.Draw(atlas).rectangle((0, 0, 15, 15), (128, 128, 128, 255))
atlas.save(Path(__file__).resolve().parents[1] / "Saved" / "T_Boughs.tga")
