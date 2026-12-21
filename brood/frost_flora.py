"""Bake the Winter tree and ground object sheet with Node, @napi-rs/canvas and Pillow."""
from io import BytesIO
from pathlib import Path
from subprocess import check_output
from PIL import Image

script = Path(__file__).with_name('frost_trees.cjs')
atlas = Image.open(BytesIO(check_output(['node', str(script)]))).convert('RGBA')
assert atlas.size == (2880, 2552)
forms = [set() for _ in range(9)]
for i in range(870):
    if 191 <= i < 195:
        continue
    x, y = i % 30 * 96, i // 30 * 88
    cell = atlas.crop((x, y, x + 96, y + 88))
    l, t, r, b = cell.getbbox()
    assert 0 < l < r < 96 and 0 < t < b < 88, (i, cell.getbbox())
    if (i < 135 or i >= 195) and i % 15 < 8:
        if i % 15 == 0:
            species = (i if i < 135 else i - 195) // 15 % 9
            forms[species].add(cell.tobytes())
        foot = cell.crop((26, 63, 34, 69)).tobytes()
        if i % 15 == 0:
            anchor = foot
            poses = set()
        assert foot == anchor
        poses.add(cell.tobytes())
        if i % 15 == 7:
            assert len(poses) == 8, (i,len(poses))
    if 151 <= i < 163:
        # Granite IDs 516-527. In ascending order, every larger deposit
        # must contain the smaller one's silhouette at its original anchor.
        alpha = cell.getchannel('A')
        footprint = {n for n, value in enumerate(alpha.tobytes()) if value > 100}
        if (i - 151) % 6:
            assert previous < footprint, ('Misaligned quarry stage', i)
            assert all(cell.getpixel((n % 96, n // 96)) == last.getpixel((n % 96, n // 96))
                       for n in previous), ('Quarry detail moved or changed colour', i)
        last = cell
        previous = footprint
assert all(len(group) == 6 for group in forms)
atlas.save(script.resolve().parents[1] / 'data/RTTR/assets/base/frost_grow.bmp')
