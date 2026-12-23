"""Regenerate the two Brood border entries, leaving every other LST record byte-identical."""
from pathlib import Path
from struct import pack, unpack_from
from itertools import groupby

# Rooted spine J. h/t/s use the game's player ramp, the collar and roots use PAL5.
SPINE = (
    "....h....",
    "...it....",
    "...hts...",
    "..ihttl..",
    "..httss..",
    "..tttsl..",
    "..ntssb..",
    "..bnbbp..",
    ".nbplpb..",
    "nb.plp.b.",
    "b..lp..pb",
)
FIXED = {"i": 54, "n": 53, "b": 51, "p": 104, "l": 9}
TEAM = {"h": 0, "t": 1, "s": 3}


def record(kind, width, nx, ny, rows):
    offsets, data = [], bytearray()
    for row in rows:
        offsets.append(len(rows) * 2 + len(data))
        data.extend(row)
    if kind == 7:
        data.append(255)
    body = pack(f"<{len(rows)}H", *offsets) + data
    return pack("<HHhhIHHHI", 1, kind, nx, ny, 0, width, len(rows), 1, len(body)) + body


def encode_line(row):
    assert len(row) == 9
    for symbol, pixels in groupby(row):
        count = len(list(pixels))
        if symbol == ".":
            yield count
        elif symbol in TEAM:
            yield 128 + count
            yield TEAM[symbol]
        else:
            yield 192 + count
            yield FIXED[symbol]


def replace_marker(archive):
    assert unpack_from("<HI", archive) == (20000, 1257)
    offset = 6
    for expected in (4, 7):
        assert unpack_from("<HH", archive, offset) == (1, expected)
        offset += 22 + unpack_from("<I", archive, offset + 18)[0]
    assert unpack_from("<HH", archive, offset) == (1, 4)
    marker = record(4, 9, 4, 10, [bytes(encode_line(row)) for row in SPINE])
    # Three rows at the feet. Alternate solid and transparent run lengths.
    shadow = record(7, 10, 2, 1, [(0, 5, 5, 0, 255), (8, 2, 255), (7, 3, 255)])
    return archive[:6] + marker + shadow + archive[offset:]


if __name__ == "__main__":
    folder = Path(__file__).resolve().parents[1] / "data/RTTR/assets/nations/Brood Swarm"
    for filename in ("bro_z.lst", "wbro_z.lst"):
        path = folder / filename
        original = path.read_bytes()
        updated = replace_marker(original)
        if updated != original:
            path.write_bytes(updated)
