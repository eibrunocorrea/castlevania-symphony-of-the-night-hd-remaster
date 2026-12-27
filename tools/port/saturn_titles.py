#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""The names of the two areas of the Saturn, in the lettering of the castle.

    python3 tools/port/saturn_titles.py assets out

The Saturn has its own signs, in Japanese and in English. These are only in
English and look like all the others: each letter is cut out of one of them.
assets is what `make extract_assets` leaves. Writes out/titles.h, that is never
committed, and with a third argument also a PNG of each one, to paint over.
Only the standard library, since the build runs it.

A sign is a picture of 128x128 with 16 shades: its left half is at 4,0 and the
right one at 8,64, both of 116x40.
"""

import struct
import sys
import zlib
from pathlib import Path

WIDTH, HEIGHT = 232, 40
CAVERNS, GALLERY = "no4/D_80185400", "no0/stage_title_no0"
CHAPEL, MINE = "dai/gfx_stage_name_en", "chi/bn_gfx_stage_name_en"
COLOSSEUM, LIBRARY = "are/gfx_stage_name_en", "lib/gfx_stage_name_en"
WALL = "no1/D_8019519C"

# where each letter goes, the sign that it is in and any dot of it, or none for
# the first one found from the left at that column
A, R, D = (GALLERY, 53), (GALLERY, 67), (MINE, 133)
E, N, S = (MINE, 122), (MINE, 106), (COLOSSEUM, 107)
TITLES = {
    "garden": [
        (3 + x - 4, (CAVERNS, x))
        for x in (4, 23, 37, 49, 59, 66, 80, 91, 101, 115, 129)
    ]
    + [(149, (GALLERY, 121)), (167, A), (181, R), (193, D), (205, E), (215, N)],
    "prison": [
        (37, (COLOSSEUM, 58)),
        (53, (WALL, 67)),
        (68, (WALL, 104)),
        (79, S),
        (90, E),
        (101, D),
        (121, (CHAPEL, 35)),
        (137, R),
        (148, (LIBRARY, 126)),
        (158, S),
        (169, (MINE, 94)),
        (180, N),
    ],
}


def read_png(path):
    """rows of the numbers of the colors"""
    data = path.read_bytes()
    at, packed, size = 8, b"", None
    while at < len(data):
        length, kind = struct.unpack_from(">I4s", data, at)
        body = data[at + 8 : at + 8 + length]
        if kind == b"IHDR":
            size = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            packed += body
        at += length + 12
    width, height, depth, color, _, _, interlaced = size
    if color not in (0, 3) or depth not in (4, 8) or interlaced:
        raise SystemExit(f"{path}: not a picture of 16 shades")
    raw, pitch = zlib.decompress(packed), (width * depth + 7) // 8
    before, rows = bytearray(pitch), []
    for y in range(height):
        kind = raw[y * (pitch + 1)]
        line = bytearray(raw[y * (pitch + 1) + 1 : (y + 1) * (pitch + 1)])
        for i in range(pitch):
            left = line[i - 1] if i else 0
            up, corner = before[i], before[i - 1] if i else 0
            if kind == 1:
                line[i] = line[i] + left & 255
            elif kind == 2:
                line[i] = line[i] + up & 255
            elif kind == 3:
                line[i] = line[i] + (left + up) // 2 & 255
            elif kind == 4:
                guess = left + up - corner
                near = min(
                    (left, up, corner),
                    key=lambda v: abs(guess - v),
                )
                line[i] = line[i] + near & 255
        before = line
        if depth == 8:
            rows.append(list(line))
        else:
            rows.append([v for b in line for v in (b >> 4, b & 15)][:width])
    return rows


def read_sign(path):
    p = read_png(path)
    return [p[y][4:120] + p[64 + y][8:124] for y in range(HEIGHT)]


def find_letters(sign):
    """the dots of each one, that touch, by the column where they start"""
    left = {(x, y) for y in range(HEIGHT) for x in range(WIDTH) if sign[y][x]}
    letters = {}
    while left:
        todo, letter = [left.pop()], {}
        while todo:
            x, y = todo.pop()
            letter[x, y] = sign[y][x]
            for q in [(x + i, y + j) for i in (-1, 0, 1) for j in (-1, 0, 1)]:
                if q in left:
                    left.remove(q)
                    todo.append(q)
        letters[min(x for x, _ in letter)] = letter
    return letters


def main():
    assets, out = Path(sys.argv[1]), Path(sys.argv[2])
    signs = {}
    text = "// made by tools/port/saturn_titles.py\n"
    for name, letters in TITLES.items():
        page = [[0] * 128 for _ in range(128)]
        for to, (source, start) in letters:
            if source not in signs:
                path = assets / "st" / (source + ".png")
                signs[source] = find_letters(read_sign(path))
            for (x, y), shade in signs[source][start].items():
                # no sign has a P: it is the R of the chapel without its leg
                if source == CHAPEL and y >= 18 and x - start > (
                    9 if y == 18 else 8
                ):
                    continue
                x += to - start
                if x < 116:
                    page[y][4 + x] = max(page[y][4 + x], shade)
                else:
                    page[64 + y][x - 108] = max(page[64 + y][x - 108], shade)
        packed = [
            row[x] | row[x + 1] << 4 for row in page for x in range(0, 128, 2)
        ]
        text += f"static u8 s_Title_{name}[] __attribute__((aligned(4))) = {{\n"
        for i in range(0, len(packed), 16):
            text += "    " + ", ".join(f"0x{b:02X}" for b in packed[i : i + 16])
            text += ",\n"
        text += "};\n"
        if len(sys.argv) > 3:
            raw = b"".join(b"\0" + bytes(row) for row in page)
            shades = b"".join(bytes([i * 17] * 3) for i in range(16))
            png = b"\x89PNG\r\n\x1a\n"
            for kind, body in (
                (b"IHDR", struct.pack(">IIBBBBB", 128, 128, 8, 3, 0, 0, 0)),
                (b"PLTE", shades),
                (b"IDAT", zlib.compress(raw)),
                (b"IEND", b""),
            ):
                png += struct.pack(">I", len(body)) + kind + body
                png += struct.pack(">I", zlib.crc32(kind + body))
            (Path(sys.argv[3]) / f"stage_title_{name}.png").write_bytes(png)
    out.mkdir(parents=True, exist_ok=True)
    (out / "titles.h").write_text(text)


if __name__ == "__main__":
    main()
