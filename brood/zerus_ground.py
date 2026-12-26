"""Bake fourteen seamless Jungle terrain tiles for Greenland."""

from random import Random
import numpy as np
from PIL import Image
from char_ground import OUT, N

Y, X = np.indices((N, N))


def bake():
    rng = np.random.default_rng(970)

    def noise(nx, ny):
        v = rng.normal(size=(ny, nx))
        x = X * nx / N
        y = Y * ny / N
        i = x.astype(int)
        j = y.astype(int)
        a = x - i
        b = y - j
        q = v[j, i] * (1 - a) + v[j, (i + 1) % nx] * a
        return q * (1 - b) + (v[(j + 1) % ny, i] * (1 - a) + v[(j + 1) % ny, (i + 1) % nx] * a) * b

    def rgb(h):
        return np.array([int(h[n : n + 2], 16) for n in (0, 2, 4)])

    def palette(s):
        return np.array([rgb(h) for h in s.split()])

    def ramp(s, v):
        return palette(s)[np.clip(np.rint(v).astype(int), 0, len(s.split()) - 1)]

    def save(name, pixels):
        Image.fromarray(pixels.clip(0, 255).astype("uint8")).save(OUT / ("ze_" + name + ".bmp"))

    turf = "1e3916 24481a 2b571b 366320 437326 568022 708f2b 889f38 a4b84b"
    field = noise(19, 31) * 0.62 + noise(37, 71) * 0.4
    clump = noise(71, 122)
    dashes = noise(153, 393)
    fine = noise(512, 512)
    grain = dashes * 0.82 + fine * 0.45 + clump * 0.34
    blade = grain + field * 1.12
    base = ramp(turf, 4 + blade)
    r = Random(311)

    def marks(img, p, count, leaf=False):
        tones = palette(p)
        for n in range(count):
            x = r.randrange(N)
            y = r.randrange(N)
            for j in range(r.randint(1, 4)):
                a = (x + r.randrange(-6, 7)) % N
                b = (y + r.randrange(-3, 4)) % N
                t = r.randint(0, 2)
                for i in range(r.randint(2, 5)):
                    img[b, (a + i) % N] = tones[1 + t]
                img[b - 1, a] = tones[4 + t]
                if leaf:
                    img[b - 1, a - 1] = tones[5 + t]
                    img[b - 2, a - 2] = tones[5 + t]
                    img[b - 1, (a + 2) % N] = tones[5]
                    img[b - 2, (a + 3) % N] = tones[6 + t]

    marks(base, turf, 920)
    marks(base, turf, 810, True)
    dirt = noise(54, 87) * 0.7 + noise(132, 252) * 0.54 + fine * 0.31 + field * 0.48
    sand = "90683f a77e4f b49061 c6a172 d4b384 e2c194 edd0a6"
    beach = ramp(sand, 3 + grain * 0.85 + field * 0.39)
    soil = ramp("6b492d 835d39 966e42 ad8250 c0935e d5a775 e2b787", 3 + grain * 0.86)
    mask = dirt > 1.65
    base[mask] = soil[mask]
    for i in range(580):
        x, y = (r.randrange(N), r.randrange(N))
        base[y, x] = [114, 82, 30]
        base[y, x - 1] = [142, 114, 39]
        base[y - 1, x - 2] = [176, 140, 51]
    save("moss", base)
    save("sand", beach)
    sav = base.copy()
    mask = dirt > 0.6
    sav[mask] = soil[mask]
    save("fern", sav)
    dry = soil.copy()
    mask = dirt < -0.36
    dry[mask] = base[mask]
    save("steppe", dry)
    wet = ramp("123b20 214d1a 3a5b1a 486c18 577914 6a891d 799628", 3 + blade)
    swamp = noise(21, 46) * 0.65 + clump * 0.56 + dashes * 0.5 + fine * 0.26
    pools = ramp("0b3d42 114b4d 185954 216760 2c796d 428677 629888", 3 + grain)
    wet[swamp > 0.49] = pools[swamp > 0.49]
    save("peat", wet)

    # Wrap the nearest-facet search around both edges of the rock tile.
    nx, ny = (48, 82)
    jx = rng.random((ny, nx))
    jy = rng.random((ny, nx))
    t = rng.normal(size=(ny, nx))
    u = X * nx / N + 0.09 * clump
    v = Y * ny / N + 0.09 * dashes
    a = np.floor(u).astype(int)
    b = np.floor(v).astype(int)
    nearest = np.full(X.shape, 10.0)
    value = nearest.copy()
    for i in [-1, 0, 1]:
        for j in [-1, 0, 1]:
            yy, xx = ((b + j) % ny, (a + i) % nx)
            dx = u - (a + i) - jx[yy, xx]
            dy = v - (b + j) - jy[yy, xx]
            d = np.abs(dx + 0.28 * dy) + np.abs(dy - 0.12 * dx)
            value = np.where(d < nearest, t[yy, xx] * 0.66 - 1.6 * dx - 1.82 * dy, value)
            nearest = np.minimum(d, nearest)
    rock = "313831 454e40 5a5f4e 6f705a 85806a 9b957c b3ac91 c9c3aa dbd7be"
    stone = ramp(rock, 3.8 + value * 0.95 + fine * 0.49 + field * 0.36)
    lichen = field * 0.67 + clump * 0.57 + fine * 0.27
    lichen_mask = lichen > 0.75
    stone[lichen_mask] = base[lichen_mask]
    save("crag", stone)
    plateau = stone.copy()
    plateau[dirt > 0.31] = base[dirt > 0.31]
    save("plateau", plateau)
    high = base.copy()
    high[dirt > 0.68] = stone[dirt > 0.68]
    save("high", high)
    save(
        "peak",
        ramp(
            "919c9a aab4b7 c4cac9 d3d9d7 e0e4df eceddf f7f7ed fbfdfa",
            4 + value * 0.75 + field * 0.68 + grain * 0.4,
        ),
    )

    # Keep the existing E relief, light direction and lichen patches continuous.
    # Classic meadow 2 is the bright clearing, meadow 3 the shaded grass.
    sunlit = "283d13 324e14 3e6017 4d6e1d 5d7e21 728c23 8d9f2d 9fb53b b4c956"
    shade = "17371c 1a4520 205322 285e25 356a2a 447928 5f8c31 809d3d 9db553"
    clear = ramp(sunlit, 4 + blade + noise(110, 272) * 0.41)
    shadow = ramp(shade, 4 + blade + noise(41, 58) * 0.56)
    marks(clear, sunlit, 1500)
    marks(clear, sunlit, 420, True)
    marks(shadow, shade, 640)
    marks(shadow, shade, 1170, True)
    clear[dirt > 1.27] = soil[dirt > 1.27]
    shadow[dirt > 1.77] = soil[dirt > 1.77]
    save("sunlit", clear)
    save("shade", shadow)

    # Break up the mining slopes with thin strata, smaller chips and broad
    # tilted slabs. Integral spatial frequencies keep the tiles periodic.
    bends = noise(9, 17) * 2.7 + noise(26, 18) * 1.1
    strata = np.sin((Y * 58 - X * 17) * (2 * np.pi / N) + bends + field + clump * 0.36)
    chips = noise(132, 189) - np.roll(fine, 1, axis=0) * 0.42
    slabs = np.sin((Y * 26 + X * 33) * (2 * np.pi / N) + bends + field * 1.6 + clump * 0.26)

    # All slopes share the E palette and lichen pattern. Small changes in
    # relief distinguish the rock without drawing colored bands across ridges.
    def slope(name, relief, bias):
        tile = ramp(rock, 3.8 + value * 0.90 + fine * 0.47 + field * 0.36 + relief + bias)
        tile[lichen_mask] = base[lichen_mask]
        save(name, tile)

    slope("crag2", strata * 0.44, 0.15)
    slope("crag3", chips * 0.49, -0.02)
    slope("crag4", slabs * 0.49, -0.16)


if __name__ == "__main__":
    bake()
