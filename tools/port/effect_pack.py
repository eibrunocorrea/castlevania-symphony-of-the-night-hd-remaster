#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Prepare the paintings of the effects for src/pc/effectart.c (Pillow).

stamp <folder>: write in its effects.json what the US disk has in each piece,
so that the game can tell when a stage has something else there, and the
palettes that a painting with its own colors can take the place of, if it does
not say them. Only for the pages that are always in memory, from 18 on: the
others are of a stage, and their pieces stay as they are, with a warning. So do
the ones with another hash, as some are of what a character brings there: take
the hash away to have it written again. What Maria brings is known too: a cell
with "maria":"wpn_cat" is of src/maria/gen/wpn_cat_gfx.h, and only there while
the game has it. The four of her summons go to the same place.
lab <folder> <new folder>: the same pieces as the disk has them, each in one
palette, to compare with the original point by point. effects.json only says
that they are for that palette.
portraits <folder>: put in its effects.json the faces of the dialogs that it
has, retrato-<name>.png, for all of the stages. With --lab they are made
first, as the disk has them, in a new folder.
"""

import argparse
import json
import re
import struct
import sys
from pathlib import Path

from PIL import Image

from enemy_sheet import ROOT, unpack

GAME = Path(__file__).resolve().parents[2] / "disks/us/BIN/F_GAME.BIN"
FIRST_PAGE = 0x18
PAGE_SIZE = 0x8000  # four quarters of 128 by 128, one after the other
CLUTS = 0x40000  # from palette 0x100 on
OWN_PALETTES = {0x1A: [0x199], 0x1E: [0x190]}  # of the sparks, of the candle
LAB_SCALE = 6
# Where Maria puts each of her pictures, 128 by 128: page, left and top. See
# src/maria/ovl_load.c, and enum MarPalette for the palettes.
MARIA = {
    "wpn_dragon": (0x19, 0, 0),
    "wpn_cardinal": (0x19, 128, 0),
    "wpn_owl": (0x19, 0, 128),
    "wpn_doll": (0x19, 128, 128),
    "hud_en": (0x1B, 0, 0),
    "wpn_turtle": (0x1B, 128, 0),
    "wpn_cat": (0x1B, 0, 128),
    "crash_turtle": (0x1C, 0, 0),
    "crash_dragon": (0x1C, 0, 0),
    "crash_cardinal": (0x1C, 0, 0),
    "crash_cat": (0x1C, 0, 0),
    "items": (0x1E, 128, 128),
}
MARIA_PALETTES = {
    0x115: "wpn_owl",
    0x116: "wpn_turtle",
    0x117: "wpn_turtle2",
    0x118: "wpn_cat",
    0x119: "wpn_cat2",
    0x11A: "wpn_cardinal",
    0x11B: "wpn_dragon",
    0x11C: "wpn_dragon2",
    0x11D: "wpn_doll",
}
PORTRAIT = (48, 72)
PORTRAITS = {  # file, picture and palette of 256 colors
    "richter": ("ST/ST0/ST0.BIN", 0xF130, 0x1A830),
    "dracula": ("ST/ST0/ST0.BIN", 0xFEB0, 0x1AA30),
    "alucard": ("ST/DAI/DAI.BIN", 0x12C64, 0x1740C),
    "maria": ("ST/DAI/DAI.BIN", 0x139E4, 0x1760C),
    "lisa": ("ST/DRE/DRE.BIN", 0x8D8C, 0xB148),
    "succubus": ("ST/DRE/DRE.BIN", 0x9B0C, 0xB348),
    "bibliotecario": ("ST/LIB/LIB.BIN", 0xB208, 0x15BB0),
    "morte": ("ST/NO3/NO3.BIN", 0x12908, 0x18318),
    "barqueiro": ("ST/NO4/NO4.BIN", 0xC300, 0xE154),
    "shaft": ("ST/RCEN/RCEN.BIN", 0xF9F0, 0x11B8C),
    "richter-possuido": ("BOSS/BO2/BO2.BIN", 0x12B94, 0x14114),
}


def read_game(cell):
    """The pages and the palettes from 18 on, with what Maria puts there."""
    game = bytearray(GAME.read_bytes())
    if not (name := cell.get("maria")):
        return game
    page, left, top = MARIA[name]
    picture = unpack(f"src/maria/gen/{name}_gfx.h".replace("en_gfx", "en"))
    at = (page - FIRST_PAGE) * PAGE_SIZE + left * 64 + top * 128
    data = bytes(a | b << 4 for a, b in zip(picture[::2], picture[1::2]))
    game[at : at + len(data)] = data
    # the panel has the palettes of Richter
    colors = GAME.with_name("F_GAME2.BIN").read_bytes()
    game[CLUTS : CLUTS + 0x13 * 32] = colors[CLUTS : CLUTS + 0x13 * 32]
    palettes = dict(MARIA_PALETTES)
    if name.startswith("crash"):
        palettes[0x11E] = name
    for clut, file in palettes.items():
        text = (ROOT / f"src/maria/gen/{file}_pal.h").read_text()
        # as LoadPatchedPalette
        colors = [int(word, 0) for word in re.findall(r"0x\w+", text)[:16]]
        colors = [color and color | 0x8000 for color in colors]
        struct.pack_into("<16H", game, CLUTS + (clut - 0x100) * 32, *colors)
    return game


def is_in_game(cell):
    if cell["page"] >= FIRST_PAGE:
        return True
    print(
        f"{cell['solid']}: page {cell['page']:02x} is of a stage, not in"
        f" {GAME.name}: left as it is",
        file=sys.stderr,
    )
    if not cell.get("hash"):
        raise SystemExit(f"{cell['solid']}: needs a hash, from the VRAM")
    return False


def read_piece(game, page, uv):
    left, top, width, height = uv
    pixels = bytearray()
    for y in range(top, top + height):
        for x in range(left, left + width):
            at = (page - FIRST_PAGE) * PAGE_SIZE
            at += (x >> 7) * 0x2000 + (y >> 7) * 0x4000
            at += (y & 127) * 64 + (x & 127) // 2
            pixels.append(game[at] >> (x & 1) * 4 & 15)
    return bytes(pixels)


def get_hash(pixels):
    value = 2166136261
    for pixel in pixels:
        value = (value ^ pixel) * 16777619 & 0xFFFFFFFF
    return value


def write_manifest(folder, cells, portraits=()):
    lists = [("cells", cells)] + [("portraits", portraits)] * bool(portraits)
    text = '{"version":1'
    for name, items in lists:
        lines = (json.dumps(i, separators=(",", ":")) for i in items)
        text += f',"{name}":[\n' + ",\n".join(lines) + "\n]"
    text += "}\n"
    (folder / "effects.json").write_text(text, encoding="utf-8")


def stamp(folder):
    manifest = json.loads((folder / "effects.json").read_text())
    cells = manifest["cells"]
    done = [cell for cell in cells if is_in_game(cell)]
    for cell in done:
        piece = read_piece(read_game(cell), cell["page"], cell["uv"])
        value = get_hash(piece)
        if cell.setdefault("hash", value) != value:
            print(
                f"{cell['solid']}: has another hash: left as it is",
                file=sys.stderr,
            )
        if not cell["tones"] and not cell.get("palettes"):
            cell["palettes"] = OWN_PALETTES[cell["page"]]
    write_manifest(folder, cells, manifest.get("portraits", ()))
    return len(done)


def read_palette(game, clut):
    return struct.unpack_from("<16H", game, CLUTS + (clut - 0x100) * 32)


def expand(palette):
    colors = []
    for word in palette:
        rgb = [((word >> shift & 31) * 255 + 15) // 31 for shift in (0, 5, 10)]
        # as spriteart.c wants it: 128 is the STP bit
        alpha = 0 if not word else 128 if word & 0x8000 else 255
        colors.append(bytes((*rgb, alpha)))
    return colors


def make_lab(folder, output, args):
    output.mkdir(parents=True)
    cells = json.loads((folder / "effects.json").read_text())["cells"]
    cells = [cell for cell in cells if is_in_game(cell)]
    for number, cell in enumerate(cells):
        page, uv = cell["page"], cell["uv"]
        width, height = uv[2:]
        margin = args.margin
        own = cell.get("palettes") or OWN_PALETTES.get(page)
        clut = args.palette if cell["tones"] else own[0]
        game = read_game(cell)
        pixels = read_piece(game, page, uv)
        colors = expand(
            args.colors
            if args.colors and cell["tones"]
            else read_palette(game, clut)
        )
        if args.tinted:  # each one in a color of its own
            tint = bytes((number * 97 % 200 + 55, number * 53 % 200 + 55, 40))
            colors = [tint + c[3:] if c[3] else c for c in colors]
        size = (width + margin * 2, height + margin * 2)
        image = Image.new("RGBA", size)
        data = b"".join(colors[p] for p in pixels)
        image.paste(
            Image.frombytes("RGBA", (width, height), data), (margin, margin)
        )
        image = image.resize(
            (size[0] * LAB_SCALE, size[1] * LAB_SCALE),
            Image.Resampling.NEAREST,
        )
        name = f"{number:02}.png"
        image.save(output / name)
        cell.update(
            hash=get_hash(pixels),
            palettes=[clut],
            psx=True,
            solid=name,
            light=None,
            anchor=[(margin + args.shift) * LAB_SCALE, margin * LAB_SCALE],
            scale=[LAB_SCALE, LAB_SCALE],
        )
    write_manifest(output, cells)
    return len(cells)


def read_portrait(name):
    file, picture, palette = PORTRAITS[name]
    data = (GAME.parents[1] / file).read_bytes()
    size = PORTRAIT[0] * PORTRAIT[1]
    return (
        data[picture : picture + size],
        struct.unpack_from("<256H", data, palette),
    )


def make_lab_portraits(folder):
    folder.mkdir(parents=True)
    for name in PORTRAITS:
        pixels, palette = read_portrait(name)
        colors = expand(palette)
        image = Image.frombytes(
            "RGBA", PORTRAIT, b"".join(colors[p] for p in pixels)
        )
        image.resize(
            (PORTRAIT[0] * LAB_SCALE, PORTRAIT[1] * LAB_SCALE),
            Image.Resampling.NEAREST,
        ).save(folder / f"retrato-{name}.png")


def add_portraits(folder, lab):
    if lab:
        make_lab_portraits(folder)
    file = folder / "effects.json"
    cells = json.loads(file.read_text())["cells"] if file.exists() else []
    portraits = []
    for name in PORTRAITS:
        picture = f"retrato-{name}.png"
        if not (folder / picture).exists():
            continue
        with Image.open(folder / picture) as image:
            width, height = image.size
        if width * PORTRAIT[1] != height * PORTRAIT[0]:
            raise SystemExit(f"{picture}: {width}x{height} is not 48 by 72")
        portraits.append(
            {"hash": get_hash(read_portrait(name)[0]), "solid": picture}
        )
        if lab:
            portraits[-1]["psx"] = True
    write_manifest(folder, cells, portraits)
    return len(portraits)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    one = commands.add_parser("stamp")
    one.add_argument("folder", type=Path)
    one = commands.add_parser("lab")
    one.add_argument("folder", type=Path)
    one.add_argument("output", type=Path)
    one.add_argument(
        "--palette",
        type=lambda text: int(text, 16),
        default=0x170,
        help="of the gray ones, in hex",
    )
    one.add_argument(
        "--colors",
        type=lambda text: [int(word, 16) for word in text.split(",")],
        help="16 of them in hex: the game changes some palettes",
    )
    one.add_argument("--margin", type=int, default=0)
    one.add_argument("--shift", type=int, default=0, help="anchor off by it")
    one.add_argument("--tinted", action="store_true")
    one = commands.add_parser("portraits")
    one.add_argument("folder", type=Path)
    one.add_argument("--lab", action="store_true")
    args = parser.parse_args()

    if args.command == "stamp":
        count = stamp(args.folder)
    elif args.command == "portraits":
        count = add_portraits(args.folder, args.lab)
    else:
        count = make_lab(args.folder, args.output, args)
    print(f"{count} pieces")


if __name__ == "__main__":
    main()
