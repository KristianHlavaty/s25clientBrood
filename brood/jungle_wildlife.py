"""Jungle wildlife. Run with Pillow to bake the six directions and twelve poses.
Hand-pixelled profiles, receding and approaching views share the same palette.
The last four frames fold each creature to the ground in its final heading.
"""

from pathlib import Path
from math import sin, cos, pi
from PIL import Image, ImageDraw
from extra_wildlife import validate, swan_shadow

OUT = Path(__file__).resolve().parents[1] / "data/RTTR/assets/base"
SLOTS = (1, 2, 3, 6, 4, 5, 7, 0)
ART = [
    (
        "Sunlit tree frog",
        "283b27 315335 437343 619540 95b841 c5d64f eae682 fbf8ce",
        (
            """.....yy
..6567k5
.56546776
.44.3577
.3542235
654.346.67""",
            """....yy
...67k5
..56547
.454357
.354223
654.346""",
            """...yy
..65675
.5654k76
.443577
.354235
654.3.67""",
        ),
    ),
    (
        "Coconut crab",
        "4b2525 722c20 96381b c24820 dd6024 f8913b ffd387 fff1cb",
        (
            """65.....56
54.1.1.45
.4566654
.3445343
43.222.34
2.3...3.2""",
            """.....56
..1.145
.456665
654453
544322
.3.3.2""",
            """65..56
541.15
.456665
.3445343
43.222.3
2.3...3""",
        ),
    ),
    (
        "Black panther",
        "201b23 282432 3a3642 535060 777181 b0a198 ecdab5 fff9da",
        (
            """...........4.4
....5455545454
.3.54434334y346
3.44332322334542
3.342222223322
2.34.2....43.2
.244.2....43.2
..33.2....33.2
..34.23...34.23""",
            """.......4.4
......5454
....5434y34
...54433445
..54433233
..3433222
..343332
.344322
3.3422
3.32
2""",
            """2
3.54
.35454
..44343.4.4
..343445454
..3443344y346
...2334334542
.....22333""",
        ),
    ),
    (
        "Spectacled caiman",
        "283b27 315335 437343 619540 95b841 c5d64f eae682 fbf8ce",
        (
            """...........56.5
...5.65.5654k455566
.545454543334445452
343233232233777776""",
            """.........56.5
.......5654k56
......54333456
.....6543777
...565433
..45433
.54532
3432""",
            """.343
..4545
...45436
....54545
.....454365.5
......56554k45
.......34345456
.........7777542""",
        ),
    ),
    (
        "Okapi",
        "39221f 53312a 73432d 995833 be8147 d9a765 f5d6a0 fff6dc",
        (
            """..............5.5
............6.434.6
............7646655
.............557k77
............44565776
...........54434..331
..........544336
.....6555543433
...554443433333
..5443333322233
.3443322222233
3.773332223773
2.34377...3437
..77433...7733
.343.77...3477
.77..33...77.3
..6..77...66.7
..3..3....33.3
..22.22...22.22""",
            """.........5.5
.......6.434.6
.......7646655
........557k76
.......44565776
.......5434.331
......544336
.....554343
....5443433
...55443333
..544333233
..443322223
..7733322
.334377
2""",
            """..........5.5
........6.434.6
........7646655
.........557k77
........44565776
.......54434..331
...655544336
..554453433
.5443333433
.7733322233
.3432222233
277.3322773
......3437""",
        ),
    ),
    (
        "Secretarybird",
        "342832 453941 635358 846f66 a68e7a c6b094 e2d2b1 fcf0ce",
        (
            """.......2.2
........2365
.........76kry
.........65
.........65
....676765
...7654554
..65433346
.43322237
232..4.3
.....y.y
.....y.y
.....y.y
.....yy.yy""",
            """......2.2
.......2365
........76kry
........65
........65
....676765
...7654554
...543334
..432223
.232""",
            """.......2.2
........2365
........76kry
........65
........65
....676765
...7654554
..65433346
..3322237
.232""",
        ),
    ),
    (
        "Giant pangolin",
        "39221f 53312a 73432d 995833 be8147 d9a765 f5d6a0 fff6dc",
        (
            """......656565
....5654545455
...6543434343465
..5434323232334k5
.454343232233..456
3434332222234
23..34.2..34.2
....43.2..43.2
....46.23.46.23""",
            """........656
......5654565
.....6543434k5
....54343233456
...65434323
..45434323
..343332
.34332
23""",
            """23
.34365
..4545656
..65434345
...543432345
...45434343k5
....3433223456
.....22233""",
        ),
    ),
    (
        "Saltwater crocodile",
        "283b27 315335 437343 619540 95b841 c5d64f eae682 fbf8ce",
        (
            """...............65.5
....6.65.65.6554k45555555
...56545454544443334343442
..45434334333233777777776
.343232322222334
334.43.2....34.23
....345.23..345""",
            """............65.5
...........54k456
.........65444452
........54537776
......6543433
.....5454323
....4543323
...343323
..34332
.343
33""",
            """33
.343
..34343
...454365
....5454345
.....45434365
......343454365.5
.......2334544k455
........22333434542
...........7777776""",
        ),
    ),
]
# Shoulder/hip attachments in each drawing. Far feet use the second joint in each pair.
RIG = [
    ((), (), ()),
    ((), (), ()),
    (((3, 4), (5, 4), (11, 4), (13, 4)), ((3, 7), (6, 6), (6, 4), (8, 4)), ((3, 4), (5, 4), (7, 7), (9, 7))),
    ((), (), ()),
    (
        ((3, 11), (5, 11), (11, 11), (13, 11)),
        ((3, 12), (6, 12), (7, 10), (9, 10)),
        ((2, 10), (4, 10), (7, 12), (9, 12)),
    ),
    (((5, 8), (7, 8)), ((5, 8), (7, 8)), ((5, 8), (7, 8))),
    (((5, 5), (7, 5), (11, 5), (12, 5)), ((3, 6), (5, 6), (7, 4), (9, 4)), ((3, 5), (5, 5), (7, 7), (9, 7))),
    (
        ((5, 4), (7, 4), (13, 4), (15, 4)),
        ((4, 7), (6, 7), (8, 4), (10, 4)),
        ((5, 5), (7, 5), (10, 8), (12, 8)),
    ),
]
# Pixel height to the ground, independent of tail length.
HEIGHT = ((5, 5, 5), (5, 5, 5), (8, 10, 10), (3, 7, 9), (18, 19, 18), (13, 13, 13), (8, 10, 10), (6, 10, 11))
# Minimum x and maximum y of the nodding part of each head. In diagonal
# poses a fixed column cutoff also moves the chest and the front legs.
HEAD = {
    2: ((10, 4), (6, 3), (8, 6)),
    4: ((12, 5), (7, 5), (8, 5)),
    5: ((8, 4), (7, 4), (7, 4)),
    6: ((13, 5), (10, 3), (10, 6)),
}
# Only the free end of the tail moves. The hip and its markings stay planted.
TAIL_WIDTH = {2: (2, 2, 2), 4: (1, 1, 1), 5: (0, 0, 0), 6: (3, 3, 3)}
# Resting heads and folded legs are drawn separately so that the last
# collapse pose retains the ears, muzzle and distinctive neck markings.
REST = {
    7: (
        """...............65.5
....6.65.65.6554345555555
...56545454544443334343442
.345434334333733777777776
334454233222233454
..345..........345""",
        """............65.5
.........655434556
.......65434334452
.....545432337776
...45433234345
.343454332..345
33.345""",
        """33
.3434365
..345454365
...4543434365.5
...34345445434555
..34523334333434542
........3457777776""",
    ),
    2: (
        """..5455545454.4
.54434334.5454
344332322343346
233422223234542
.33433....333""",
        """......4.4
.....543346
....5434542
...4433233
..5443322
.3433322
334222
2.333""",
        """2.54
.35454
..44343
..343434.4.4
..34433445454
...3434343346
....223334542""",
    ),
    4: (
        """....655554344
..5544434333334.5.5
.544333332223344434.6
344332222223345546655
2.77333222377333453777
.347743..3477744556776
.77377....77377....331""",
        """...........5.5
.........6.434.6
......5544764655
.....544344557376
....554433344565776
...544333235434.331
..443322223336
..7733322773
.334377..3477
2..7733""",
        """...655
..554455
.544333336
.44333223
.773333223.5.5
.343233236.434.6
.772235447646655
..33225444557377
....2277344565776
.....34775434.331""",
    ),
    5: (
        """....67676....2.2
...7654554....2365
..654333466777763ry
.433222374555555
232..y.y
...yyy.yyy""",
        """..........2.2
...........2365
.......6767763ry
.....7654555
....654334y
...433223yyy
..2323.yy
.23""",
        """.........2.2
..........2365
.....67676763ry
...76545565
..65433346
.43322237yy
232..yyyy""",
    ),
}


def frame(a, view, step):
    name, palette, poses = ART[a]
    rows = poses[view].splitlines()
    width = max(map(len, rows))
    floor = HEIGHT[a][view]
    ox, oy = 32 - width // 2, 48 - floor
    image = Image.new("RGBA", (64, 64))
    pen = ImageDraw.Draw(image)
    colors = dict(zip("12345678", palette.split()))
    colors.update(k="251c23", y="ffbe34", r="ee4824")
    ink = {k: tuple(bytes.fromhex(c)) + (255,) for k, c in colors.items()}
    direction = (0, -1, 1)[view]
    fall = (0,) * 8 + (0.16, 0.42, 0.76, 1)
    f = fall[step]
    phase = step * pi / 4 if not f else 0
    hips = RIG[a][view]
    if a != 3:
        radius = width * 0.4
        depth = 1 + int(view != 0) + int(width >= 14)
        pen.ellipse((32 - radius, 48 - depth, 32 + radius, 48 + depth), fill=(33, 29, 25, 84))
    # Keep the outline and internal markings together, even across a single pixel neck.
    painted = {}
    eyes = {}

    def bridge(p, q, key):
        dx, dy = q[0] - p[0], q[1] - p[1]
        n = max(abs(dx), abs(dy))
        for j in range(1, n):
            pos = (p[0] + round(j * dx / n), p[1] + round(j * dy / n))
            if image.getpixel(pos)[3] != 255:
                image.putpixel(pos, ink[key])

    for y, row in enumerate(rows):
        for x, key in enumerate(row):
            if key == ".":
                continue
            if not view and hips and y > hips[0][1]:
                if not (
                    (a == 2 and x <= 1)
                    or (a == 4 and x == 0)
                    or (a == 5 and x <= 2)
                    or (a in (6, 7) and x < 3)
                ):
                    continue
            u, v = ox + x, oy + y
            eye = (a == 1 and key == "1") or key == "k" or (key == "y" and a == 2)
            if f:
                # Let the legs buckle, tip the neck forward and close the eye.
                neck = max(0, (6 - y) / 6) if a in (4, 5) else 0
                fold = (0.35, 0.35, 0.45, 0.28, 0.48, 0.52, 0.36, 0.25)[a]
                v += round(f * ((floor - y) * fold + neck * 1.6))
                u += round(f * (neck * 3 + max(0, floor - y) * 0.15))
                if a == 3:
                    v += round(f * 2)
                if eye:
                    key = "3"
            elif a == 0:
                jump = (0, 1, 3, 4, 4, 3, 1, 0)[step]
                v -= jump
                if y >= 4:
                    u += (-1 if x < 4 else 1) * (0, 1, 1, 1, 1, 0, 0, 0)[step]
                    v += (0, 0, 1, 1, 0, 0, 0, 1)[step]
                if step == 7 and y < 3:
                    v += 1
            elif a == 1:
                # Alternate the two pincers independently of the scuttling legs.
                side = -1 if x < width // 2 else 1
                if (x <= 1 and ((view != 1 and y <= 1) or (view == 1 and y in (3, 4)))) or (
                    x >= width - 2 and y <= 1
                ):
                    v += round(side * sin(phase))
                    u += side * int(cos(phase) > 0.6 or (sin(phase) > 0.9 and side < 0))
                if y >= 4:
                    u += round(sin(phase + pi * (x // 2 % 2)))
                    v -= int(y >= 5 and side * cos(phase) > 0.4)
            elif a == 3 or a == 7:
                # Bend the free tail below the hip line. Sliding whole columns
                # keeps every scale present, including on diagonal headings.
                root = (8, 6, 7)[view] if a == 3 else (5, 4, 5)[view]
                if x < root:
                    t = 1 - x / root
                    v += round(2.1 * t * sin(phase - 1.65 * t))
            else:
                head_x, head_y = HEAD[a][view]
                if x >= head_x and y <= head_y:
                    v += (0, 1, 1, 0, 0, 0, 0, 0)[step]
                tail = TAIL_WIDTH[a][view]
                if x < tail:
                    v += round((1 - x / tail) * sin(phase + 0.75) * (1.55 if a == 2 else 1))
            painted[x, y] = (u, v)
            image.putpixel((u, v), ink[key])
            if eye and not f:
                eyes[u, v] = ink[key]
            for prev in ((x - 1, y), (x, y - 1), (x - 1, y - 1), (x + 1, y - 1)):
                if prev in painted:
                    bridge(painted[prev], (u, v), "3" if eye else key)
    for j, (x, y) in enumerate(hips):
        px, py = painted[x, y]
        near = j % 2 == 0
        gait = phase + (0, pi, pi, 0)[j]
        stride = (0, 0, 2, 0, 2.7, 2.7, 1.55, 1.9)[a] * (0.8 if view else 1)
        travel = sin(gait) * stride * (1 - f)
        tx = ox + x + round(travel + f * (-2 if j < 2 and a != 5 else 2))
        foot = 48 - int(not near)
        if view and a != 5:
            foot += round((x - width / 2) * direction * 0.42)
        ty = round(
            foot + (direction * travel * 0.42 - max(0, cos(gait)) * stride * 0.54) * (1 - f) + (48 - foot) * f
        )
        knee = (
            round((px + tx) / 2) + (1 if j < 2 and a != 5 else -1) * int(cos(gait) > 0.45 or f > 0.4),
            round((py + ty) / 2),
        )
        color = "4" if near else "2"
        if a == 5:
            color = "y"
        if a == 4:
            color = "7" if near else "6"
        pen.line([(px, py), knee, (tx, ty)], ink[color])
        if a == 4:
            pen.point(knee, ink["3"])
            pen.point((px, py + 1), ink["4"])
        if near and a != 5:
            pen.line([(px - 1, py), (knee[0] - 1, knee[1])], ink["3"])
        pen.line((tx, ty, tx + 1, ty), ink["2" if a == 4 else color])
    if step == 11 and a in REST:
        image.paste((0, 0, 0, 0), (0, 0, 64, 64))
        pen.ellipse((32 - radius, 48 - depth, 32 + radius, 48 + depth), fill=(33, 29, 25, 84))
        rest = REST[a][view].splitlines()
        for y, row in enumerate(rest):
            for x, key in enumerate(row):
                if key != ".":
                    image.putpixel((ox + x, 49 - len(rest) + y), ink[key])
    for pt, color in eyes.items():
        image.putpixel(pt, color)
    if a == 1:
        assert list(image.getdata()).count(ink["1"]) == 2 * int(not f), (view, step)
    else:
        pupil = ink["y" if a == 2 else "k"]
        assert list(image.getdata()).count(pupil) == int(not f), (name, view, step, eyes)
    return image


def bake(a):
    sheet = Image.new("RGBA", (768, 384))
    # Measure the topline at the rear joint relative to the fixed ground
    # anchor. A diagonal drawing may show depth, but not a raised rump.
    back_heights = []
    for view, (east, west) in enumerate(((3, 0), (2, 1), (4, 5))):
        seen = {}
        moving_areas = []
        for i in range(12):
            im = frame(a, view, i)
            try:
                validate(im)
            except AssertionError as ex:
                raise AssertionError((ART[a][0], view, i, ex)) from ex
            if i < 8 and a in (3, 7):
                moving_areas.append(im.getchannel("A").histogram()[255])
            if i < 8 and a in HEAD:
                width = max(map(len, ART[a][2][view].splitlines()))
                hip_x = 32 - width // 2 + RIG[a][view][0][0]
                back_heights.append(48 - next(y for y in range(64) if im.getpixel((hip_x, y))[3] == 255))
            if i < 8 and a == 5:
                # The secretarybird carries its tail below the wing in every
                # heading. Check the full rear contour, including the tip.
                rear = [48 - next(y for y in range(64) if im.getpixel((x, y))[3] == 255)
                        for x in range(32 - width // 2, hip_x + 1)
                        if any(im.getpixel((x, y))[3] == 255 for y in range(64))]
                assert rear[0] == 4 and rear[-1] == 8 and rear == sorted(rear), (view, i, rear)
            mirror = im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            if a == 3:
                swan_shadow(im)
                swan_shadow(mirror)
            key = im.tobytes()
            assert key not in seen, (a, view, i)
            seen[key] = i
            sheet.paste(im, (64 * i, 64 * east))
            sheet.paste(mirror, (64 * i, 64 * west))
        # Small changes from overlapping feet are expected, but the hips must
        # not pinch when the tail swings across a diagonal view.
        if moving_areas:
            assert max(moving_areas) - min(moving_areas) <= 4, (a, view, moving_areas)
    if back_heights:
        assert max(back_heights) - min(back_heights) <= 3, (a, back_heights)
    sheet.save(OUT / f"bro_jngfaun{SLOTS[a]}.bmp")


if __name__ == "__main__":
    for i in range(8):
        bake(i)
