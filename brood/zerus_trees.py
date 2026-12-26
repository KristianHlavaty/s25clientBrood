"""Zerus tree poses. Design IDs retain the original catalogue order and seeds."""

from PIL import Image, ImageDraw
import numpy as np
import math, random
from math import sin, cos, pi


def palette(s):
    return ["#" + a for a in s.split()]


greens = list(
    map(
        palette,
        [
            "0a1907 0b2808 093709 0d4b0d 115e0d 1e7710 378a14 59a328 84b530 b3ca54",
            "101f0b 142609 1e3c08 2b5008 426509 577c0d 729714 96ab1c b5c834 d9db58",
            "04190e 072813 093819 094720 085b20 0d7023 22872f 45a039 79af46 9acd54",
            "171806 282904 343e06 415109 5a6711 777d13 928c1a b3a120 d3b235 e8d659",
        ],
    )
)
bark = palette("1d110a 331a0b 48250c 5e3210 774519 94602f ac7c43 d6aa64")
bloom = palette("561310 7c1711 9d2413 c42b12 df4c18 e96824 fac23f ffe57b")
DESIGNS = {
    0: "Kapok",
    1: "River palm",
    2: "Rain tree",
    3: "Traveller’s palm",
    4: "Veil fig",
    5: "Twin coconut",
    6: "Banyan",
    7: "Sago palm",
    8: "Flame tree",
    9: "Tiered almond",
    10: "Red mangrove",
    11: "Double fan",
    12: "Fern kapok",
    13: "Bamboo stand",
    14: "Orchid fig",
    15: "Leaning palm",
    17: "Cluster palm",
    18: "Emergent laurel",
    19: "Strangler fig",
    22: "Crown orchid",
    23: "Cacao",
    24: "Fishtail palm",
    26: "Island pine",
    27: "Dwarf palmetto",
    28: "Coral blossom",
    29: "Curtain fig",
}


def make(k, v=0):
    r = random.Random(300 + k * 121 + v * 1137)
    R = r.randint
    U = r.uniform
    im = Image.new("RGBA", (96, 88))
    d = ImageDraw.Draw(im)
    P = greens[
        [
            0,
            2,
            1,
            0,
            2,
            0,
            2,
            0,
            1,
            0,
            2,
            1,
            0,
            2,
            0,
            2,
            0,
            1,
            0,
            2,
            0,
            1,
            2,
            0,
            2,
            0,
            2,
            1,
            0,
            2,
        ][k]
    ]

    def dot(x, y, c):
        d.point((30 + round(x), 68 - round(y)), c)

    def line(x, y, a, b, c):
        d.line((30 + round(x), 68 - round(y), 30 + round(a), 68 - round(b)), c)

    def branch(path, w=3, ring=False):
        for j, (A, B) in enumerate(zip(path, path[1:])):
            x, y = A
            a, b = B
            n = max(1, int(math.hypot(a - x, b - y) * 1.45))
            for i in range(n + 1):
                f = i / n
                X = x + (a - x) * f
                Y = y + (b - y) * f
                width = max(1, round(w * (1 - 0.76 * (j + f) / (len(path) - 1))))
                for l in range(width):
                    q = (
                        round(1 + (width - l - 1) * 3 / max(1, width - 1))
                        + R(-2, 2)
                        + (1 if ring and round(Y + l * 0.38) % 4 == 0 else 0)
                    )
                    dot(round(X) + l - width // 2, Y, bark[max(0, min(q, 7))])

    def trunk(x, h, w=5, curve=0, palm=False):
        for l in (-1, 1, 0):
            branch([(l * R(2, 5), R(-1, 1)), (0, 4)], 2)
        branch(
            [(0, 0), (curve, round(h * 0.29)), (x * 0.5 + curve, h * 0.63), (x, h)],
            w,
            palm,
        )

    def crown(x, y, w, h, t=0, p=None, flowers=0):
        p = p or P
        # Small broken sprays, right side in shade.
        for u, b in sorted(
            [(U(-1, 1), U(-1, 1)) for _ in range(round(w * h * 0.88))],
            key=lambda q: q[1] - q[0] * 0.37,
        ):
            if u * u + b * b > 1:
                continue
            a = x + w * u
            c = y + h * b
            light = round(3.5 + t + 1.6 * b - 1.6 * u) + R(-2, 1)
            for _ in range(R(4, 9)):
                dx = R(-2, 2)
                dy = R(-2, 2)
                if abs(dx) + abs(dy) > 3:
                    continue
                ix = max(0, min(9, light + R(-2, 2) + dy // 2))
                dot(a + dx, c + dy, p[ix])
                if R(0, 4) == 0:
                    dot(a + dx - 1, c + dy + 1, p[min(9, ix + R(1, 4))])
            if flowers and R(1, 100) < flowers:
                for m in range(5):
                    dot(a + R(-1, 1), c + R(-1, 1), bloom[R(1, 7)])

    def vine(x, y, h):
        for i in range(h):
            a = x + round(sin(i * 0.23) * 0.9)
            dot(a, y - i, P[R(0, 2)])
            if R(0, 3) == 0:
                dot(a + R(-1, 1), y - i, P[R(3, 6)])

    def palm(x, y, w, h, fronds=9, thick=1):
        for i in range(fronds + 2):
            side = 1 if i % 2 else -1
            span = side * U(0.43, 1) * w
            end = U(-h * 1.12, h * 0.21) if i < fronds - 2 else h * 0.37
            curve = U(0.3, 0.72) * h
            for j in range(22):
                a = j / 21
                X = x + a * span
                Y = y + end * a + curve * 4 * a * (1 - a)
                q = R(2, 5) + (1 if side < 0 else 0)
                if j % 2 == 0 and j > 1:
                    length = R(3, 6) * thick * (0.5 + 0.6 * sin(pi * a))
                    line(X, Y, X + side * 1.6, Y - length, P[R(0, 3)])
                    if R(0, 3):
                        dot(X + side, Y - length * 0.5, P[q])
                dot(X, Y, P[q])
                if R(0, 3) == 0:
                    dot(X - 1, Y + 1, P[min(9, q + 2)])

    def fan(x, y, w, h):
        for j in range(-9, 10, 2):
            a = j * 0.15
            f = U(0.72, 1)
            X = x + sin(a) * w * f
            Y = y + cos(a) * h * f
            line(x, y, X, Y, P[R(1, 4)])
            for m in range(3, 11):
                t = m / 10
                line(
                    x + (X - x) * t - 1,
                    y + (Y - y) * t,
                    x + (X - x) * t + 1,
                    y + (Y - y) * t,
                    P[R(2, 7)],
                )
            dot(X, Y, P[8])

    def forks(h, branches, w=5, bend=0, fruit=0):
        trunk(bend, h, w, -1)
        for x, y, a, b in branches:
            branch([(0, h * 0.53), (x * 0.61, y * 0.77), (x, y)], 3)
        for x, y, a, b in branches:
            crown(x, y, a, b, 0, flowers=fruit)

    if k == 0:
        forks(
            33,
            [
                (11, 25, 9, 10),
                (-11, 23, 9, 9),
                (0, 32, 12, 10),
                (-8, 40, 9, 7),
                (7, 42, 10, 7),
                (0, 49, 7, 5),
            ],
            7,
        )
    elif k == 1:
        trunk(-2, 41, 4, 3, True)
        palm(-2, 41, 20, 13, 12)
    elif k == 2:
        trunk(1, 29, 6, -3)
        for x, y in [(-14, 28), (15, 30), (-4, 37), (6, 36)]:
            branch([(0, 15), (x * 0.35, 24), (x, y)])
            crown(x, y, 10, 5, 1)
    elif k == 3:
        trunk(1, 22, 6, 2, True)
        fan(1, 22, 22, 24)
        palm(1, 21, 16, 6, 5)
    elif k == 4:
        forks(43, [(6, 29, 7, 13), (-7, 30, 6, 14), (0, 44, 10, 12), (-2, 55, 7, 6)], 4)
        for x in [-10, -6, 6, 8]:
            vine(x, 33, R(16, 25))
    elif k == 5:
        for x, y in [(-10, 24), (7, 39)]:
            branch([(0, 0), (x * 0.5, 12), (x, y)], 4, True)
            palm(x, y, 13, 10)
    elif k == 6:
        forks(29, [(1, 35, 18, 8), (-12, 29, 10, 6), (13, 28, 10, 6)], 8)
        for x in [-14, -7, 11]:
            branch([(x, 0), (x * 0.7, 6), (x * 0.72, 19), (x * 0.48, 30)], 2)
            vine(x + 2, 29, 16)
        crown(-11, 21, 6, 6)
        crown(10, 20, 7, 5)
    elif k == 7:
        trunk(0, 20, 8, 1, True)
        palm(0, 20, 22, 14, 17, 1.4)
        palm(1, 27, 13, 10, 6)
    elif k == 8:
        forks(
            29,
            [(-10, 25, 7, 8), (10, 22, 10, 6), (2, 30, 10, 8), (-4, 35, 9, 5)],
            5,
            2,
            23,
        )
    elif k == 9:
        trunk(-3, 48, 5, 2)
        for x, y in [(10, 24), (-9, 33), (6, 41), (-3, 49)]:
            branch([(0, y - 13), (x, y - 3)])
            crown(x, y, 11, 5)
    elif k == 10:
        for x in [-11, -6, 0, 7, 12]:
            branch([(x, 0), (x * 0.6, 5), (0, 14)], 3)
        forks(26, [(-10, 21, 8, 6), (9, 20, 11, 8), (-2, 29, 10, 8)], 5)
    elif k == 11:
        trunk(-4, 33, 5, 1, True)
        fan(-4, 33, 16, 15)
        fan(7, 20, 13, 12)
        branch([(0, 4), (7, 20)], 3)
    elif k == 12:
        trunk(0, 44, 7, -1)
        for x in [-11, 9, 14, -7]:
            branch([(0, 18), (x, 34)], 3)
            palm(x, 34, 10, 8, 6)
        crown(0, 46, 13, 9, 1)
        crown(-9, 40, 10, 7)
        crown(8, 38, 10, 6)
    elif k == 13:
        for x, y in [(-8, 32), (10, 36), (1, 52), (-3, 43)]:
            branch([(x * 0.35, 0), (x * 0.6, y * 0.5), (x, y)], 2, True)
            for z in range(y - 14, y + 1, 7):
                crown(x, z, 6, 5)
    elif k == 14:
        forks(
            35,
            [(9, 23, 10, 9), (-9, 29, 10, 12), (4, 38, 12, 10), (-1, 46, 8, 6)],
            5,
            0,
            6,
        )
        for x in [-14, -11, -4, 9, 15]:
            vine(x, 30, R(15, 24))
    elif k == 15:
        trunk(9, 40, 6, -2, True)
        palm(9, 40, 19, 15, 13, 1.3)
        palm(-2, 13, 10, 6, 5)
    elif k == 17:
        trunk(0, 16, 6, 1, True)
        for x, y in [(-8, 17), (7, 18), (1, 24)]:
            branch([(0, 6), (x, y)], 3)
            palm(x, y, 14, 10, 9, 1.2)
    elif k == 18:
        forks(
            44,
            [
                (-8, 26, 8, 10),
                (7, 31, 9, 9),
                (0, 40, 11, 12),
                (5, 47, 7, 7),
                (-1, 56, 6, 5),
            ],
            6,
        )
        palm(-4, 19, 9, 6, 7)
    elif k == 19:
        trunk(-5, 35, 6, 2)
        branch([(0, 12), (9, 24), (13, 32)], 4)
        for x, y in [(12, 30), (-11, 34), (1, 40)]:
            crown(x, y, 11, 7)
            palm(x, y + 5, 10, 7, 5)
        for x in [-14, 7, 11]:
            vine(x, 32, 18)
    elif k == 22:
        trunk(1, 50, 5, -4)
        for x, y in [(-12, 33), (12, 39), (-7, 48), (4, 53)]:
            branch([(-2, 24), (x, y - 6), (x, y)], 3)
            crown(x, y, 10, 7, 1)
            vine(x + 1, y - 4, 9)
        palm(-4, 14, 9, 7, 6)
    elif k == 23:
        trunk(-4, 25, 5, 3)
        for x, y in [(15, 16), (7, 22), (-1, 25), (-12, 30)]:
            branch([(0, 9), (x * 0.55, y - 5), (x, y)], 3)
            crown(x, y, 9, 6, 0)
            for j in range(4):
                a = x + R(-6, 6)
                b = y - R(1, 5)
                line(a, b, a, b - 3, P[2])
                dot(a, b - 4, bloom[3])
                dot(a - 1, b - 4, bloom[6])
    elif k == 24:
        trunk(-1, 36, 5, 2, True)
        for a, h in [(-1, 36), (-8, 24), (9, 17)]:
            branch([(0, 9), (a, h)], 2)
            for j in range(-3, 4):
                x = a + 4 * j + R(-2, 2)
                y = h + R(10, 15) - abs(j) * 3
                line(a, h, x, y, P[4])
                line(a, h, x + 1, y, P[2])
                crown(x, y - 2, 3, 3)
                for n in range(6):
                    line(x, y, x + j * 0.6 + R(-2, 2), y - R(3, 10), P[R(2, 7)])
    elif k == 26:
        trunk(0, 42, 4, -2)
        for y in range(16, 49, 6):
            a = (50 - y) * 0.34 + 3
            for side in [-1, 1]:
                branch([(-1, y - 5), (a * side, y)], 2)
                crown(side * a * 0.75, y, round(a * 0.68), 4, y // 35)
        crown(0, 53, 4, 7, 1)
    elif k == 27:
        trunk(0, 20, 7)
        for x, y in [(-12, 20), (11, 18), (1, 30)]:
            branch([(0, 7), (x, y)], 4)
            fan(x, y, 12, 12)
            palm(x, y, 10, 6, 5)
    elif k == 28:
        trunk(-1, 29, 6, 1)
        for x, y in [(-13, 26), (12, 28), (0, 33), (-7, 40), (6, 42)]:
            branch([(0, 12), (x, y - 2)], 3)
            crown(x, y, 10, 7, 1, flowers=11)
            for i in range(3):
                a = x + R(-6, 6)
                b = y + R(-2, 5)
                for j in range(4):
                    dot(
                        a + R(-2, 2),
                        b + R(-1, 1),
                        ["#ee886a", "#fff2bc", "#d94837"][j % 3],
                    )
    else:
        trunk(4, 44, 7, -4)
        for x, y in [(-14, 28), (13, 36), (-10, 43), (5, 47)]:
            branch([(-2, 20), (x * 0.55, y - 4), (x, y)], 3)
            crown(x, y, 9, 7)
            for i in range(4):
                vine(x + R(-6, 6), y - 2, R(9, 24))
        crown(0, 51, 9, 5, 1)

    return im


def seal(im):
    # Preserve open root arches. Seal only isolated holes surrounded by bark.
    a = np.array(im)
    r, g, b, alpha = a.transpose(2, 0, 1)
    wood = (r > g) & (g > b) & (alpha > 0)
    holes = alpha == 0
    for axis in (0, 1):
        holes &= np.roll(wood, 1, axis) & np.roll(wood, -1, axis)
    a[holes] = np.roll(a, -1, 0)[holes]
    return Image.fromarray(a)


def pose(im, scale=1, angle=0, lean=0, height=1):
    # Inverse of a rotation towards the right with vertical foreshortening.
    # Pixel centres are half a pixel past the top left of each pixel.
    ox, oy = 30.5, 68.5
    c, s = cos(angle), sin(angle)
    depth = 1 - 0.42 * s
    a = (c - lean * s) / scale
    b = (s + lean * c) / (scale * depth)
    d = -s / (scale * height)
    e = c / (scale * depth * height)
    frame = im.transform(
        im.size,
        Image.Transform.AFFINE,
        (a, b, ox - a * ox - b * oy, d, e, oy - d * ox - e * oy),
    )
    if scale < 1 or angle:
        # Inverse sampling alone can skip an entire thin stem on a sapling.
        # Project its visible wood back into empty pixels without covering leaves.
        source = np.asarray(im)
        r, g, b, alpha = source.transpose(2, 0, 1)
        wood = (r > g) & (g > b) & (alpha > 0)
        # Include the junction where the stem meets the green crown.
        junction = wood.copy()
        for axis in (0, 1):
            junction |= np.roll(wood, 1, axis) | np.roll(wood, -1, axis)
        y, x = np.nonzero(junction & (alpha > 0))
        tx = np.rint(30 + scale * (c * (x - 30) - s * (y - 68))).astype(int)
        ty = np.rint(68 + scale * depth * (s * (x - 30) + c * (y - 68))).astype(int)
        target = np.array(frame)
        gap = target[ty, tx, 3] == 0
        target[ty[gap], tx[gap]] = source[y[gap], x[gap]]
        frame = Image.fromarray(target)
    return seal(frame)


def wind(im):
    # Move short sprays together. Protect bark and low roots on both sides
    # of a sample so no leaf can cut through a stationary stem.
    a = np.array(im)
    y, x = np.indices(a.shape[:2])
    fixed = ((a[:, :, 0] > a[:, :, 1]) & (a[:, :, 3] > 0)) | (y >= 59)
    delay = x * 0.24 + y * 0.13
    weight = np.clip((59 - y) / 13, 0, 1) * (0.78 + 0.36 * np.cos(x * 0.29 - y * 0.17))
    for f in range(8):
        phase = pi * f / 4
        dx = np.rint(weight * sin(phase) * np.cos(delay)).astype(int)
        dy = np.rint(weight * (1 - cos(phase)) * 0.49 * np.sin(delay)).astype(int)
        sy = np.clip(y + dy, 0, 87)
        sx = np.clip(x + dx, 0, 95)
        move = ~(fixed | fixed[sy, sx])
        frame = a.copy()
        frame[move] = a[sy[move], sx[move]]
        yield Image.fromarray(frame)


def anchor_sprays(im):
    """Bridge sampling gaps with a one-pixel twig, leaving the original paint intact."""
    pixels = np.array(im)
    pending = set(map(tuple, np.argwhere(pixels[:, :, 3]).tolist()))
    parts = []
    while pending:
        seed = min(pending)
        pending.remove(seed)
        stack = [seed]
        part = []
        while stack:
            y, x = stack.pop()
            part.append((y, x))
            for v in range(y - 1, y + 2):
                for u in range(x - 1, x + 2):
                    if (v, u) in pending:
                        pending.remove((v, u))
                        stack.append((v, u))
        parts.append(part)
    if len(parts) <= 1:
        return im

    # Start with the trunk and attach the closest loose spray first. This
    # lets a chain of tiny leaf clusters share one stem rather than drawing
    # a separate spoke from every isolated leaf to the crown.
    parts.sort(key=len)
    attached = np.array(parts.pop(), dtype=np.int32)
    while parts:
        loose = np.array([p for part in parts for p in part], dtype=np.int32)
        dy = attached[:, 0] - loose[:, 0, None]
        dx = attached[:, 1] - loose[:, 1, None]
        d2 = dy * dy + dx * dx
        i, j = np.unravel_index(d2.argmin(), d2.shape)
        start = attached[j]
        end = loose[i]
        delta = end - start
        length = max(abs(delta))
        twig = min((pixels[tuple(start)], pixels[tuple(end)]), key=lambda color: int(color[1]))
        for step in range(1, length):
            pos = tuple(start + np.rint(step * delta / length).astype(int))
            if pixels[pos][3] == 0:
                pixels[pos] = twig
        part = next(p for p in parts if tuple(end) in p)
        parts.remove(part)
        attached = np.vstack((attached, part))
    return Image.fromarray(pixels)


def poses(k, v):
    lean, height = [
        (0, 1),
        (0.055, 0.91),
        (-0.045, 1.02),
        (-0.075, 0.86),
        (0.032, 0.96),
        (-0.018, 0.94),
    ][v]
    tree = anchor_sprays(pose(make(k, v), lean=lean, height=height))
    for frame in wind(tree):
        yield anchor_sprays(frame)
    for scale in (0.35, 0.58, 0.80):
        yield anchor_sprays(pose(tree, scale))
    for angle in (0.25, 0.62, 1.05, pi / 2):
        yield anchor_sprays(pose(tree, angle=angle))
