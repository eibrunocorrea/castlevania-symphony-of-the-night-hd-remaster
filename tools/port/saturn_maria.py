#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""The kicks and the energy of the Maria of the Saturn, for the one of the PSP.

    python3 tools/port/saturn_maria.py disks src/maria/gen out

Writes out/maria_moves.h, that is never committed: the poses, with the colors of
the Maria that the port has, how long each lasts, and a page of 128x128 with the
energy. With a fourth argument, also a PNG of each to look at or to paint over.
Only the standard library, since the build runs it.

The Saturn shows 320 dots where the PS1 shows 256: one column in five goes.
"""

import re
import struct
import sys
import zlib
from pathlib import Path

BASE = 0x060A5000
IMAGES, PALETTE, POSES = 0x060C51A8, 0x060C398C, 0x060C4BB0
FIRST_POSE, FIRST_SHEET = 124, 116  # after the ones of the PSP

# name, where its list is, box of the player (see mar_80155964), what goes after
MOVES = (
    ("kick", 0x060C2FA4, 1, ()),
    ("kick_back", 0x060C2FC8, 1, (164, 165, 166)),
    ("kick_low", 0x060C3080, 2, ()),
    ("kick_low_back", 0x060C309C, 2, (180, 179, 130)),
    ("dive", 0x060C2F48, 5, ()),
    ("dive_down", 0x060C2F54, 5, ()),
)

# the energy: which of the sets of MAR_W.CHR, in the order of the file, its
# list of poses and the poses that are used
SETS = (1, 2, 3, 8, 4, 6, 5, 7, 9, 10, 11, 12)
POSES_IN = {1: 55, 2: 2, 3: 4, 4: 13, 5: 38, 6: 5, 7: 9, 8: 17, 9: 20, 10: 10,
            11: 14, 12: 19}
BANKS = 0x060C6D68
ENERGY = tuple(range(1, 13))  # 1 to 8 the ball of fire, 9 to 12 the other


def unpack(data):
    window, at, out, i, flags = bytearray(1024), 0x3DE, bytearray(), 0, 0
    while i < len(data):
        flags >>= 1
        if not flags & 0x100:
            flags = data[i] | 0xFF00
            i += 1
            if i >= len(data):
                break
        if flags & 1:
            out.append(data[i])
            window[at] = data[i]
            at = at + 1 & 1023
            i += 1
            continue
        if i + 1 >= len(data):
            break
        start = data[i] | (data[i + 1] & 0xE0) << 3
        for k in range((data[i + 1] & 0x1F) + 3):
            value = window[start + k & 1023]
            out.append(value)
            window[at] = value
            at = at + 1 & 1023
        i += 2
    return bytes(out)


def nibbles(data):
    return [v for b in data for v in (b >> 4, b & 15)]


def rgb(color):
    return [color >> i & 31 for i in (0, 5, 10)]


class Disc:
    def __init__(self, disks):
        self.program = (disks / "saturn/MARIA.PRG").read_bytes()
        self.pictures = (disks / "saturn/MARIA.CHR").read_bytes()
        self.energy = (disks / "saturn/MAR_W.CHR").read_bytes()
        self.sheets = self.get(">I", BASE + 0x40)[0]
        self.start = self.get(">I", self.sheets)[0]

    def get(self, form, address):
        return struct.unpack_from(form, self.program, address - BASE)

    def image(self, number):
        w, h = self.get(">BB", IMAGES + 4 * number)
        at, size = self.get(">II", self.sheets + 8 * number)
        data = unpack(self.pictures[at - self.start :][:size])
        return w * 2, h * 2, nibbles(data[: w * h * 2])

    def parts(self, pose):
        count = self.get(">H", pose)[0] >> 8 & 63
        return [self.get(">Hhhh", pose + 4 + 8 * i) for i in range(count)]

    def moves(self, address):
        out = []
        while True:
            time, pose = self.get(">HH", address)
            if time in (0, 0xFFFE, 0xFFFF):
                return out
            out.append((pose & 0x1FF, time))
            address += 4


def compose(parts, image):
    """{(x, y): (palette, number)}, from the place of the entity"""
    dots = {}
    for attributes, x, y, number in parts:
        w, h, data = image(number)
        for i, value in enumerate(data):
            if value:
                column, row = i % w, i // w
                if attributes & 0x10:
                    column = w - 1 - column
                if attributes & 0x20:
                    row = h - 1 - row
                at = x - w // 2 + column, y - h // 2 + row
                dots[at] = attributes >> 8, value
    return dots


def narrow(dots):
    """left, top and rows of (palette, number) or None"""
    left = min(x for x, _ in dots) * 4 // 5
    right = max(x for x, _ in dots) * 4 // 5 + 1
    top, bottom = min(y for _, y in dots), max(y for _, y in dots) + 1
    rows = [
        [dots.get(((x * 2 + 1) * 5 // 8, y)) for x in range(left, right + 1)]
        for y in range(top, bottom)
    ]
    while not any(r[-1] for r in rows):
        rows = [r[:-1] for r in rows]
    while not any(r[0] for r in rows):
        rows, left = [r[1:] for r in rows], left + 1
    return left, top, rows


def pack(rows):
    return [r[x] | r[x + 1] << 4 for r in rows for x in range(0, len(r), 2)]


def lines(values, form="0x{:02X}", count=16):
    text = [form.format(v) for v in values]
    return "".join(
        "    " + ", ".join(text[i : i + count]) + ",\n"
        for i in range(0, len(text), count)
    )


def write_png(path, rows, colors):
    raw = b"".join(
        b"\0" + b"".join(bytes(colors[v]) for v in row) for row in rows
    )
    png = b"\x89PNG\r\n\x1a\n"
    for kind, body in (
        (b"IHDR", struct.pack(">IIBBBBB", len(rows[0]), len(rows), 8, 6, 0, 0, 0)),
        (b"IDAT", zlib.compress(raw)),
        (b"IEND", b""),
    ):
        png += struct.pack(">I", len(body)) + kind + body
        png += struct.pack(">I", zlib.crc32(kind + body))
    path.write_bytes(png)


def rgba(colors):
    return [(0, 0, 0, 0)] + [
        tuple((v * 255 + 15) // 31 for v in rgb(c)) + (255,) for c in colors[1:]
    ]


def write_poses(disc, ours, look):
    theirs = disc.get(">16H", PALETTE + 2)
    # the clothes are the same: each color goes to the closest one
    same = [0] + [
        min(
            range(1, 16),
            key=lambda i: sum(
                (a - b) ** 2 for a, b in zip(rgb(theirs[n]), rgb(ours[i]))
            ),
        )
        for n in range(1, 16)
    ]
    text, numbers, sheets = "", {}, []
    for name, address, box, only in MOVES:
        steps = [s for s in disc.moves(address) if not only or s[0] in only]
        for pose, _ in steps:
            if pose in numbers:
                continue
            parts = disc.parts(disc.get(">I", POSES + 4 * pose)[0])
            left, top, rows = narrow(compose(parts, disc.image))
            width = (len(rows[0]) + 3) // 4 * 4
            dots = [
                [same[d[1]] if d else 0 for d in r + [None] * (width - len(r))]
                for r in rows
            ]
            i = len(numbers)
            numbers[pose] = FIRST_POSE + i
            text += f"static u8 s_Sheet_{i}[] = {{\n    {width}, {len(rows)}, 0, 0,\n"
            text += lines(pack(dots)) + "};\n"
            sheets.append(
                f"    {{(s16)0x{0x8000 | FIRST_SHEET + i:X}, {left}, "
                f"{top - (box < 5)}, 0}},\n"  # her feet are a dot lower
            )
            if look:
                path = look / f"pose-{FIRST_POSE + i}-saturn-{pose}.png"
                write_png(path, dots, rgba(ours))
        text += f"static AnimationFrame s_Move_{name}[] = {{\n"
        for pose, time in steps:
            text += f"    POSE({time}, {numbers[pose]}, {box}),\n"
        text += "    POSE_END};\n"
    text += f"static s16 s_Poses[{len(sheets)}][4] = {{\n{''.join(sheets)}}};\n"
    text += f"static u8* s_Sheets[{len(sheets)}] = {{\n"
    text += "".join(f"    s_Sheet_{i},\n" for i in range(len(sheets))) + "};\n"
    return text


def write_energy(disc, look):
    base, found = 0, None
    for number in SETS:
        images, palettes = disc.get(">II", BANKS + 12 * number)
        sizes = []
        while True:
            w, h, at = disc.get(">BBH", images + 4 * len(sizes))
            if not w and not h:
                break
            sizes.append((w * 2, h * 2, base + at * 8))
        if number == 1:
            found = sizes, palettes
        base += at * 8
    assert base == len(disc.energy), "MAR_W.CHR is not the one that is known"
    sizes, palettes = found
    poses = palettes - POSES_IN[1] * 4

    def image(number):
        w, h, at = sizes[number]
        return w, h, nibbles(disc.energy[at : at + w * h // 2])

    page = [[0] * 128 for _ in range(128)]
    x = y = tall = 0
    places, used = [], []
    for pose in ENERGY:
        dots = compose(disc.parts(disc.get(">I", poses + 4 * pose)[0]), image)
        left, top, rows = narrow(dots)
        palette = {d[0] for r in rows for d in r if d}
        assert len(palette) == 1, "a picture with two palettes"
        palette = palette.pop()
        if palette not in used:
            used.append(palette)
        if x + len(rows[0]) > 128:
            x, y, tall = 0, y + tall + 1, 0
        for j, row in enumerate(rows):
            for i, dot in enumerate(row):
                page[y + j][x + i] = dot[1] if dot else 0
        places.append(
            (x, y, len(rows[0]), len(rows), left, top, used.index(palette))
        )
        x, tall = x + len(rows[0]) + 1, max(tall, len(rows))
        assert x <= 129 and y + tall <= 128
    colors = [disc.get(">16H", palettes + 2 + 32 * p) for p in used]
    text = f"// x, y, w, h, left, top, palette\nstatic s8 s_Energy[][7] = {{\n"
    text += "".join("    {%d, %d, %d, %d, %d, %d, %d},\n" % p for p in places)
    text += f"}};\nstatic u16 s_EnergyColors[{len(used)}][16] = {{\n"
    for c in colors:
        c = [0] + [v & 0x7FFF | 0x8000 for v in c[1:]]
        text += "    {" + ", ".join(f"0x{v:04X}" for v in c) + "},\n"
    text += "};\nstatic u8 s_EnergyPage[] __attribute__((aligned(4))) = {\n"
    text += lines(pack(page)) + "};\n"
    if look:
        write_png(look / "energia.png", page, rgba(colors[0]))
    return text


def main():
    disks, gen, out = map(Path, sys.argv[1:4])
    look = Path(sys.argv[4]) if len(sys.argv) > 4 else None
    disc = Disc(disks)
    text = (gen / "maria_pal.h").read_text()
    ours = [int(v, 16) for v in re.findall(r"0x[0-9A-Fa-f]+", text)[:16]]
    out.mkdir(parents=True, exist_ok=True)
    (out / "maria_moves.h").write_text(
        "// made by tools/port/saturn_maria.py. Do not commit.\n"
        + write_poses(disc, ours, look)
        + write_energy(disc, look)
    )


if __name__ == "__main__":
    main()
