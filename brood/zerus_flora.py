"""Jungle scenery, crops and atlas packing. Bake with Pillow and NumPy."""

from pathlib import Path
from math import sin, cos, pi, sqrt, hypot
from random import Random
from PIL import Image, ImageDraw, ImageChops
from zerus_trees import greens, bark, bloom, palette, wind, pose

CELL = (96, 88)
stone = palette("232723 373f37 4f574f 63574b 736757 877b6b 9f9383 b3a797 c7bfaf dbd3c7")
grain = palette("48240c 673810 935218 b57d20 d59932 ecc155 f7dd79 ffecb1")
rust = palette("4b230c 733110 963b17 b75018 d47923 e39636 f8c460 fce9a0")


class Patch:
    def __init__(self, seed):
        self.r = Random(seed)
        self.im = Image.new("RGBA", CELL)
        self.pen = ImageDraw.Draw(self.im)

    def dot(self, x, y, color):
        self.pen.point((30 + round(x), 68 - round(y)), color)

    def line(self, x, y, a, b, color):
        self.pen.line(
            (30 + round(x), 68 - round(y), 30 + round(a), 68 - round(b)), color
        )

    def leaf(self, x, y, dx, h, w, arch, p):
        # Broken highlights down one side of a curved midrib.
        n = 2 * int(abs(dx) + h + arch) + 2
        for i in range(n):
            t = i / n
            a = x + t * dx
            b = y + t * h + 4 * arch * t * (1 - t)
            radius = w * sin(pi * t)
            for j in range(-round(radius), round(radius) + 1):
                tone = int(t * 3) + self.r.randint(0, 2) + (2 if j <= 0 else 0)
                self.dot(a + j, b, p[tone])
            if i % 4 == 0:
                self.dot(a, b, p[5 + int(t * 3)])

    def fan(self, x, y, w, h, p, flowers=False):
        for j in (-4, 4, -3, 3, 2, -2, 0, 1, -1):
            self.leaf(
                x,
                y,
                j * w / 4,
                h * (1 - abs(j) * 0.22) * self.r.uniform(0.78, 1.12),
                w * 0.15,
                h * 0.32,
                p,
            )
        if flowers:
            for j in [-1, 0, 1]:
                a = x + j * 3
                b = y + h * (1.1 - 0.22 * abs(j))
                self.line(x, y, a, b, p[4])
                for i in range(5):
                    self.dot(a + (-1) ** i, b + i, flowers[2 + i])
                    self.dot(a, b + i, flowers[4 + i // 2])
                self.dot(a - 1, b + 4, flowers[7])

    def shrub(self, x, y, w, h, p):
        # Build small clumps of lit leaves with gaps between the outer sprays.
        for _ in range(int(w * h * 1.8)):
            u, v = self.r.uniform(-1, 1), self.r.uniform(-1, 1)
            if u * u + v * v > 1:
                continue
            a = x + w * u
            b = y + h * (v + 1) * 0.52
            light = 3 + round(1.7 * v - 1.6 * u) + self.r.randint(-1, 1)
            self.dot(a, b, p[max(0, light)])
            self.dot(a - 1, b + 1, p[max(1, min(9, light + 2))])
            if self.r.randrange(3) == 0:
                self.dot(a, b + 1, p[max(1, min(9, light + 3))])

    def limb(self, x, y, u, v, width):
        n = 2 * int(hypot(u - x, v - y)) + 1
        for i in range(n + 1):
            t = i / n
            a = x + (u - x) * t + sin(pi * t) * 1.2
            b = y + (v - y) * t
            w = round(width * (1 - 0.8 * t))
            for j in range(-w, w + 1):
                tone = round(2.8 - 2 * j / max(1, w)) + self.r.randint(-1, 1)
                if abs(u - x) > abs(v - y):
                    self.dot(a, b - j, bark[max(0, tone)])
                else:
                    self.dot(a + j, b, bark[max(0, tone)])

    def boulder(self, x, y, w, h):
        lean = self.r.uniform(-0.3, 0.3)
        for j in range(h):
            v = j / h
            radius = (1 - abs(v - 0.43) ** 1.35) * w
            for i in range(-round(radius), round(radius) + 1):
                u = i / w
                lit = 2.9 + v * 3.9 - u * 3.2 - abs(u + 0.34) * 2.1
                if v > 0.65 + 0.32 * u:
                    lit += 1.1
                if v < 0.4 - u * 0.35:
                    lit -= 0.8
                if h > 8 and abs(u + 0.38 - v * 0.4) < 0.10 and v < 0.59:
                    lit -= 1.6
                lit += self.r.uniform(-0.65, 0.65)
                if u > lean + v * 0.32:
                    lit -= 1.4
                if j < 2:
                    lit -= 1.7
                self.dot(x + i + lean * j, y + j, stone[max(0, min(9, round(lit)))])


def field(kind, stage):
    # Fix every stalk's position and lean for both growth and harvest.
    patch = Patch(871 + kind)
    crop = rust if kind else grain
    plants = []
    for i in range(133):
        a = i * 2.39996
        d = sqrt((i + 0.5) / 133)
        plants.append(
            (
                round(20 * d * cos(a)),
                round(9 * d * sin(a)),
                patch.r.choice([-2, -1, 0, 1]),
                patch.r.randrange(4),
            )
        )
    for x, y, lean, j in sorted(plants, key=lambda pt: -pt[1]):
        patch.line(x - 1, y, x + 1, y, bark[1 + j % 2])
        if stage == 4:
            patch.line(x, y, x + lean // 2, y + 2, grain[j + 1])
            patch.dot(x - 1, y + 2, grain[4 if j else 5])
            continue
        height = (3, 6, 9, 12)[stage] + j
        u = x + lean
        v = y + height
        p = greens[1] if stage < 3 else crop
        patch.line(x, y, u, v, p[2 + j % 3])
        for side in (-1, 1):
            z = y + height * (0.35 + 0.19 * side)
            patch.line(x, z, x + side * 2, z + 2, p[4 + j % 2])
            patch.dot(x + side * 3, z + 2, p[6 + j % 2])
        if stage >= 2:
            head = crop if stage == 3 else greens[1]
            for l in range(4):
                patch.dot(u, v + l, head[j + 2])
                patch.dot(u - 1, v + l + 1, head[4 + (l + j) % 3])
            patch.dot(u - 1, v + 4, head[7 if j == 0 else 6])
    return patch.im


def object_sprite(i):
    if 532 <= i < 542:
        return field(*divmod(i - 532, 5))
    s = Patch(1389 * i)
    r = s.r.randint
    if i == 531:
        for x in [-9, -5, 4, 8]:
            s.limb(0, 4, x, r(-2, 1), 2)
        s.limb(0, 0, -1, 6, 5)
        for y in range(-2, 3):
            w = 5 - abs(y)
            s.line(-w - 1, 6 + y, w - 1, 6 + y, bark[4 if abs(y) == 2 else 6])
        s.line(-2, 6, 1, 6, bark[4])
        s.fan(5, 0, 4, 4, greens[1])
    elif i in (20, 22, 506):
        h = {20: 28, 22: 39, 506: 26}[i]
        s.limb(0, 0, 3, h, 4)
        for j in range(6):
            y = (0.2 + j * 0.125) * h
            x = (-1) ** j * r(7, 13)
            s.limb(2, y, x, y + 6, 2)
            s.limb(x, y + 6, x - 2, y + 11, 1)
            if j in (1, 4):
                s.shrub(x, y + 5, 4, 4, greens[1])
                for a in range(2):
                    s.line(x + a, y + 5, x + a, y - r(1, 6), greens[2][3 + a])
        s.fan(1, 0, 8, 7, greens[1])
    elif i == 505:
        s.limb(-13, 0, 14, 9, 3)
        s.limb(3, 6, 0, 14, 1)
        s.shrub(-3, 4, 6, 3, greens[1])
        s.fan(-10, 0, 5, 5, greens[2])
    elif i == 511:
        # Blocking outcrop. Keep its silhouette separate from mineable deposits.
        for x, y, w, h in [
            (-6, 3, 10, 19),
            (5, 3, 9, 14),
            (-12, 0, 7, 10),
            (0, -1, 6, 9),
            (11, 0, 6, 7),
        ]:
            s.boulder(x, y, w, h)
        s.shrub(-6, 20, 6, 3, greens[1])
        s.fan(8, 0, 8, 9, greens[0])
    elif i in (502, 503, 504, 550, 553, 554, 555):
        w = {502: 3, 503: 4, 504: 7, 550: 4, 553: 8, 554: 5, 555: 4}[i]
        s.boulder(0, 0, w, w + 2)
        for j in range(7 if i >= 554 else 3):
            s.boulder(r(-w - 5, w + 5), r(-2, 1), r(1, 3), r(2, 5))
        if w > 4:
            s.shrub(-w, 1, 4, 3, greens[1])
    elif i in (510, 542, 543, 544, 2400):
        w = {510: 16, 542: 14, 543: 10, 544: 6, 2400: 17}[i]
        h = 23 if i == 2400 else w
        for direction in [-1, 1, 0]:
            s.shrub(
                direction * w * 0.48,
                0,
                w * 0.58,
                h * (1 - abs(direction) * 0.36),
                greens[direction + 1],
            )
        if i in (510, 2400):
            s.fan(-w // 3, 0, 6, 7, greens[1], bloom)
    elif i in (514, 515, 545, 546):
        # Reeds and flowering sedges for the water's edge.
        for j in range(23):
            x = r(-9, 9)
            y = r(-2, 1)
            u = x + r(-4, 4)
            v = y + r(6, 12) + (5 if i in (514, 545) else 0)
            s.line(x, y, u, v, greens[1][r(1, 4)])
            s.line(x - 1, y + 1, u - 1, v, greens[1][r(4, 7)])
            if j % 5 == 1:
                s.line(u, v, u, v + 3, bark[3])
                s.dot(u - 1, v + 2, grain[5])
    elif i in (507, 508, 512, 513):
        # Broad agave rosettes with upright red and yellow flower spikes.
        h = {507: 15, 508: 12, 512: 27, 513: 21}[i]
        s.fan(0, 0, h * 0.53, h * 0.8, greens[2], grain if i % 2 else bloom)
        s.fan(-6, -1, 6, 8, greens[1])
    elif i in (500, 501, 509, 552, 556, 557, 558, 559):
        for j in range(3 if i != 500 else 1):
            s.fan(
                r(-6, 6),
                r(-2, 1),
                r(3, 6),
                r(4, 8),
                greens[j % 3],
                bloom if i % 2 else grain,
            )
    else:
        for j in range(3):
            s.fan(r(-7, 7), r(-2, 1), 6, r(4, 9), greens[j])
    return s.im


def shrub_poses():
    shrub = object_sprite(2400)
    yield from wind(shrub)
    for size in (0.35, 0.58, 0.8):
        yield pose(shrub, scale=size)
    for angle in (0.25, 0.62, 1.05, pi / 2):
        yield pose(shrub, angle=angle)


def quarry_stages():
    """A, C, F, G, I, J. Each artwork row runs full to depleted, the inverse of Granite.state."""
    with Image.open(Path(__file__).with_name("zerus_quarries.png")) as sheet:
        assert sheet.size == (6 * CELL[0], 6 * CELL[1]) and sheet.mode == "RGBA"
        for row in range(6):
            previous = None
            for state in range(6):
                x, y = (5 - state) * CELL[0], row * CELL[1]
                sprite = sheet.crop((x, y, x + CELL[0], y + CELL[1]))
                if previous is not None:
                    # Each pick removes stone without moving or repainting the remainder.
                    retained = Image.composite(
                        sprite, previous, previous.getchannel("A")
                    )
                    assert not ImageChops.difference(retained, previous).getbbox(
                        alpha_only=False
                    )
                    assert (
                        sprite.getchannel("A").histogram()[255]
                        > previous.getchannel("A").histogram()[255]
                    )
                yield sprite
                previous = sprite


def bake():
    from zerus_trees import DESIGNS, poses

    atlas = Image.new("RGBA", (40 * 96, 61 * 88))

    def put(n, cell):
        x, y, u, v = cell.getbbox()
        assert 0 < x < u < 96 and 0 < y < v < 88, (n, cell.getbbox())
        atlas.paste(cell, (n % 40 * 96, n // 40 * 88))

    forms = set()
    for variant in range(6):
        for index, design in enumerate(DESIGNS):
            row = variant * len(DESIGNS) + index
            # Legacy object and quarry cells occupy slots 135 through 194.
            base = row * 15 + (60 if row >= 9 else 0)
            frames = list(poses(design, variant))
            assert len({im.crop((0, 59, 96, 88)).tobytes() for im in frames[:8]}) == 1
            assert len({im.tobytes() for im in frames}) == 15, (design, variant)
            forms.add(frames[0].tobytes())
            tops = [frames[f].getbbox()[1] for f in (8, 9, 10, 0)]
            assert tops == sorted(tops, reverse=True)
            for f, im in enumerate(frames):
                put(base + f, im)

    assert len(forms) == 156
    # Slot five is a decorative shrub, never a source of timber.
    for f, sprite in enumerate(shrub_poses()):
        put(2400 + f, sprite)
    quarries = list(quarry_stages())
    for index, cell in enumerate(quarries[12:], 2415):
        put(index, cell)
    ids = [i for i in range(500, 560) if i not in (528, 529, 530, 547, 548, 549)] + [
        20,
        22,
    ]
    for n, i in enumerate(ids, 135):
        put(n, quarries[i - 516] if 516 <= i < 528 else object_sprite(i))
    atlas.save(
        Path(__file__).resolve().parents[1] / "data/RTTR/assets/base/zerus_grow.bmp"
    )


if __name__ == "__main__":
    bake()
