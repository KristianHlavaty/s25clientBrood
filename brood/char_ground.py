"""Generate fourteen periodic Wasteland materials. Requires numpy and Pillow."""
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parents[1] / 'data/RTTR/assets/base'
N = 512
rng = np.random.default_rng(12873)
y, x = np.indices((N, N), dtype=float)


def noise(n):
    z = rng.normal(size=(n, n))
    a, b = x * n / N, y * n / N
    i, j = a.astype(int), b.astype(int)
    u, v = a-i, b-j
    u, v = u*u*(3-2*u), v*v*(3-2*v)
    def row(k):
        return z[k%n, i]*(1-u) + z[k%n, (i+1)%n]*u
    return row(j)*(1-v)+row(j+1)*v


def cells(nx, ny, warp):
    a = (x + warp*(noise(12)*5+noise(43)*1.8+noise(106)*.55))*nx/N
    b = (y + warp*(noise(14)*4+noise(45)*1.5+noise(120)*.55))*ny/N
    u, v = np.floor(a).astype(int), np.floor(b).astype(int)
    points = rng.uniform(.14, .86, (3, ny, nx))
    near, far, value = 10., 10., 0.
    for i in range(-1, 2):
        for j in range(-1, 2):
            dx, dy, shade = points[:, (v+j)%ny, (u+i)%nx]
            d = np.hypot(a-u-i-dx, b-v-j-dy)
            value = np.where(d < near, shade, value)
            far, near = np.minimum(far, np.maximum(near, d)), np.minimum(near, d)
    return (far-near)*N/(nx+ny), value-.5


def relief(z):
    return sum(np.roll(z, 1, i)-np.roll(z, -1, i) for i in (0, 1))


def save(name, base, light, glow=0, vein=(1, .34, .05), spores=False):
    a = np.array(base) + light[..., None]*[1, .86, .88] + np.asarray(glow)[..., None]*vein
    im = Image.fromarray(np.clip(a, 0, 255).astype('uint8'))
    if spores:
        pen = ImageDraw.Draw(im)
        for cx, cy in rng.integers(7, N-7, (152, 2)):
            for dx, dy in rng.integers(-4, 5, (4, 2)):
                h, k = cx+dx, cy+dy
                pen.ellipse((h-1, k-1, h+1, k+1), (85, 49, 37))
                pen.point((h, k), (194, 104, 49))
                pen.point((h, k-1), (225, 175, 103))
    im.save(OUT / ('ch_'+name+'.bmp'))


if __name__ == '__main__':
    # Short flecks of grit and fossil shell in the earth. Keep the contrast
    # local so that the relief shading in the game still describes the hills.
    grain = noise(N)
    grit = grain*13 + np.roll(grain, 1, 1)*7 - np.roll(grain, 1, 0)*7
    cloud = noise(10)*4+noise(38)*4+noise(80)*4
    soil = grit+cloud+noise(200)*6
    patches = np.clip(.34+noise(12)*.28+noise(38)*.17, 0, 1)
    # Wind-scoured red earth broken by streaks of dark volcanic ash.
    mask = noise(10)*.46+noise(24)*.22+noise(63)*.12
    ash = np.clip(.17+mask,0,1)
    seam = np.exp(-np.abs(mask+.38)*26)*patches
    bark = soil*.72 - ash*33 + seam*13
    for name in ['coil', 'bloom']:
        save(name, [120, 47, 38], bark, patches*32, (1, .24, .04), name=='bloom')
    save('crust', [86, 38, 34], bark*.83, patches*27)
    save('ash', [146, 60, 36], soil*.8-ash*32, patches*20)
    ripples = np.cos((y+noise(11)*5+noise(32)*2)*np.pi/4)
    save('dune', [158, 78, 47], soil*.74+patches*ripples*9+relief(ripples)*2-ash*31)
    # Oblique basalt ridges cut by irregular, iron-red fracture lines.
    u = x + noise(14)*4+noise(59)*1.3
    v = y + noise(9)*5+noise(50)*2
    strata = np.sin((u*2-v)*np.pi/16 + noise(27)*1.8)
    d, block = cells(34, 72, 1.15)
    bevel = np.minimum(d, 1.6)
    fissure = np.abs(np.sin((u-v*2)*np.pi/64 + noise(17)*.72))
    fault = np.exp(-fissure*fissure/.035)*np.clip(.2+noise(14)*.45+noise(31)*.12,0,1)
    rock = grit*.59+cloud*.7+block*26+relief(bevel)*6+relief(strata)*14+strata*6
    save('ridge', [48, 36, 39], rock, fault*112+patches*34, (1,.23,.04))
    save('plate', [77, 41, 42], rock*.86, fault*110+patches*27)
    save('alp', [102, 48, 37], soil*.6+rock*.45, patches*26)

    # Keep the original three base materials bit-identical. Common grain,
    # shadow patches and major faults cross equal-priority tile boundaries.
    # Only vary the finer relief, mineral deposits and secondary fractures.
    dust = np.clip(.38 + noise(19)*.28 + noise(57)*.14, 0, 1)
    lines, flecks = cells(24, 43, .85)
    split = np.exp(-lines*1.6)
    lip = relief(np.minimum(lines, 1.4))
    # Crusted pasture with short, broken fissures.
    save('coil2', [119, 46, 38], bark + dust*(lip*11 - split*39 + flecks*17),
         patches*29 + dust*split*14, (1, .24, .04))
    # Fine amber nodules around clusters of exposed roots.
    pods = np.clip((noise(176)-.87)*2.1, 0, 1)*np.minimum(1, dust*2)
    save('coil3', [121, 47, 37], bark*.95 + pods*29 + relief(pods)*17,
         patches*29 + pods*36, (1, .35, .08))
    # Drier leeward flats have coarser folds and flecks of dark clinker.
    folds = np.cos((y + noise(14)*4 + noise(27)*1.5)*np.pi/8)
    save('dune2', [158, 77, 46], soil*.69 - ash*31 + folds*(3+dust*16)
         + relief(folds)*7 - pods*36)

    # Sheet basalt, sheared slabs and iron-rich cinder seams.
    shelf = np.sin((u+v*3)*np.pi/19 + noise(24)*.95)
    cut = np.clip(.45 + noise(12)*.27, 0, 1)
    save('ridge2', [47, 36, 41], rock*.8 + cut*(relief(shelf)*21 + shelf*12),
         fault*92 + patches*32, (1, .23, .04))
    save('ridge3', [49, 37, 39], rock*.75 + flecks*19 + lip*10 - split*16,
         fault*86 + patches*33 + split*dust*42, (1, .25, .06))
    hairline = np.exp(-np.abs(np.sin((u+v)*np.pi/32 + noise(22)*.42))*11)
    save('ridge4', [49, 35, 38], rock*.92 + relief(hairline)*6,
         fault*103 + patches*30 + hairline*cut*142 + pods*36, (1, .28, .06))
