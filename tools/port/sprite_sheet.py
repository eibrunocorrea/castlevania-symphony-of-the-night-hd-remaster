#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Export the US ARC_F.BIN sprite bank as 6x replacement PNGs (Pillow)."""

import argparse
import json
import struct
from pathlib import Path

from PIL import Image


BIN_DIR = Path(__file__).resolve().parents[2] / "disks/us/BIN"
ARC_BASE = 0x8013C000
TABLE_OFFSET = 8 * 4
SPRITE_COUNT = 218
GAME_CLUT_OFFSET = 0x40000
STONE_CLUTS = {0xA6: 0x9E, 0xA7: 0x9F, 0xA8: 0x9E}  # after the normal one
SCALE = 6
TINT_GREEN = (4, 28, 12, 20)


def read_bank(path):
    arc = path.read_bytes()
    table = struct.Struct(f"<{SPRITE_COUNT}I")
    table_end = TABLE_OFFSET + table.size
    if len(arc) < table_end:
        raise ValueError(f"{path}: truncated ARC sprite table")

    body, bat = struct.unpack_from("<II", arc)
    bat_offset = bat - ARC_BASE
    if not (
        body == ARC_BASE + TABLE_OFFSET and table_end <= bat_offset < len(arc)
    ):
        raise ValueError(f"{path}: invalid US ARC header")

    offsets = [ptr - ARC_BASE for ptr in table.unpack_from(arc, TABLE_OFFSET)]
    bounds = offsets + [bat_offset]
    sprites = []
    for index, (start, end) in enumerate(zip(bounds, bounds[1:])):
        data_start = start + 4
        if start < table_end or not data_start <= end <= len(arc):
            raise ValueError(f"{path}: invalid offset for sprite {index}")
        width, height = struct.unpack_from("<BB", arc, start)
        data_end = data_start + width * height // 2
        if not width or width % 4 or not height or data_end > end:
            raise ValueError(f"{path}: invalid dimensions for sprite {index}")
        packed = arc[data_start:data_end]
        pixels = bytes(n for byte in packed for n in (byte & 15, byte >> 4))
        sprites.append((width, height, pixels))
    return sprites


def expand_color(channel):
    # Match color_5to8 in psyz/src/platform/sdl3_common.h.
    return (channel * 255 + 15) // 31


def read_palette(path, clut=0):
    # SIM_1 uploads the normal player CLUT at the start of this block.
    colors = struct.Struct("<16H")
    offset = GAME_CLUT_OFFSET + clut * colors.size
    with path.open("rb") as game:
        game.seek(offset)
        raw = game.read(colors.size)
    if len(raw) != colors.size:
        raise ValueError(f"{path}: missing player CLUT at offset {offset:#x}")

    palette = []
    for word in colors.unpack(raw):
        rgb = tuple(expand_color((word >> shift) & 31) for shift in (0, 5, 10))
        # psx=true reserves alpha 128 for STP, even for the black 0x8000.
        alpha = 0 if word == 0 else 128 if word & 0x8000 else 255
        palette.append(bytes((*rgb, alpha)))
    return palette


def tint_colors(index):
    # Separate consecutive IDs visually. The low nibble selects widely spaced
    # red and blue levels; the high nibble disambiguates IDs across the bank.
    low = (index * 13) & 15
    red = expand_color(3 + 8 * (low & 3) + ((index >> 4) & 3))
    blue = expand_color(3 + 8 * (low >> 2) + (index >> 6))
    return [(red, expand_color(green), blue) for green in TINT_GREEN]


def sprite_ids(value):
    selected = set()
    for item in value.split(","):
        low, separator, high = item.partition("-")
        try:
            first = int(low, 0)
            last = int(high, 0) if separator else first
        except ValueError:
            message = f"invalid sprite ID: {item}"
            raise argparse.ArgumentTypeError(message) from None
        if not 0 <= first <= last < SPRITE_COUNT:
            raise argparse.ArgumentTypeError(f"invalid sprite range: {item}")
        selected.update(range(first, last + 1))
    return sorted(selected)


def write_png(path, sprite, palette):
    width, height, indices = sprite
    pixels = b"".join(palette[index] for index in indices)
    image = Image.frombytes("RGBA", (width, height), pixels)
    image.resize(
        (width * SCALE, height * SCALE), Image.Resampling.NEAREST
    ).save(path)


def write_json(path, data):
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


def export(output, sprites, palette, stones, selected, tinted):
    output.mkdir(parents=True, exist_ok=True)
    if any(output.iterdir()):
        raise ValueError(f"{output}: output folder must be empty")

    manifest = {}
    colors = {}
    for index in selected:
        frames = []
        if tinted:
            colors[index] = tint_colors(index)
            for instant, rgb in enumerate(colors[index]):
                name = f"{index:03}-{instant}.png"
                color = bytes(rgb)
                tint = [
                    color + rgba[3:] if rgba[3] else rgba for rgba in palette
                ]
                write_png(output / name, sprites[index], tint)
                frames.append(name)
        else:
            name = f"{index:03}.png"
            write_png(
                output / name, sprites[index], stones.get(index, palette)
            )
            frames.append(name)
        manifest[index] = {
            "anchor": [0, 0],
            "scale": [SCALE, SCALE],
            "filter": "pixel",
            "psx": True,
            "frames": frames,
        }
    if tinted:
        write_json(output / "colors.json", {"version": 1, "colors": colors})
    write_json(output / "sprites.json", {"version": 1, "sprites": manifest})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="empty output folder")
    parser.add_argument("--arc", type=Path, default=BIN_DIR / "ARC_F.BIN")
    parser.add_argument(
        "--game", type=Path, help="F_GAME.BIN with the normal CLUT"
    )
    parser.add_argument(
        "--ids",
        type=sprite_ids,
        default=range(SPRITE_COUNT),
        help="comma-separated IDs or ranges, e.g. 18,0x28-0x37 (default: all)",
    )
    parser.add_argument(
        "--tinted", action="store_true", help="four color-coded instants per ID"
    )
    args = parser.parse_args()
    try:
        sprites = read_bank(args.arc)
        game = args.game or args.arc.with_name("F_GAME.BIN")
        palette = read_palette(game)
        stones = {i: read_palette(game, n) for i, n in STONE_CLUTS.items()}
        export(args.output, sprites, palette, stones, args.ids, args.tinted)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")
    print(f"Exported {len(args.ids)} sprites to {args.output / 'sprites.json'}")


if __name__ == "__main__":
    main()
