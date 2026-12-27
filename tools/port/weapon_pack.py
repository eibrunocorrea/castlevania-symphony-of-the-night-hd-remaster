#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Make the art of the weapons, version 2 of sprites.json, out of paintings.

    /usr/bin/python3 tools/port/weapon_pack.py paintings art/sprites

Reads paintings/sprites.json, which has for each weapon the pictures of its
poses and where they go, and the pictures with their NAME.map.png, and makes
art/sprites/alucard-shield and so on. See spriteart.c for what those are.

What a blade leaves in the air is not painted. Here it is made out of the
sprites of the disk: a straight streak, thin at both ends and with a soft edge,
in the colors that the sprite has along it.

Needs the files that `make extract_assets` leaves in assets, Pillow, OpenCV and
numpy.
"""

import argparse
import json
import shutil
from pathlib import Path

import cv2
import numpy as np
from PIL import Image

from enemy_sheet import CHARACTERS, OUTSIDE, read_character
from sprite_sheet import expand_color

SCALE = 16  # points of the painting per game pixel
MARGIN = 2  # game pixels around what is made here
SOFT = 0.45  # game pixels that an edge takes
BLUR = 1.5  # game pixels, of the colors along a streak
TAPER = 0.3  # of the length of a streak, at each end

# In the paintings, and here. swept: what the blade of the painting goes over
# in that drawing of it, a number of the map, which has to go under it.
WEAPONS = {
    "escudo-alucard": {"name": "alucard-shield"},
    "leather-shield": {"name": "leather-shield"},
    "short-sword": {"name": "short-sword"},
    "red-rust": {"name": "red-rust", "swept": {"20.png": 15}},
    "basilard": {"name": "basilard"},
}


def expand(color):
    return [expand_color(color >> i & 31) for i in (0, 5, 10)]


def soften(distance):
    """How much of a point is inside, by how far from the edge it is."""
    return np.clip(distance / SOFT + 0.5, 0, 1)


def finish(alpha, numbers, colors):
    """Picture and map, given how much and which color each point has."""
    picture = np.zeros((*alpha.shape, 4), np.uint8)
    for number in np.unique(numbers):
        picture[numbers == number, :3] = expand(
            colors[number >> 4][number & 15]
        )
    picture[..., 3] = np.round(alpha * 255)
    picture[picture[..., 3] == 0] = 0
    return picture, np.where(picture[..., 3], numbers, OUTSIDE).astype(
        np.uint8
    )


def grid(box):
    """Centers of the points of a picture that covers it, in game pixels."""
    left, top, right, bottom = box
    x = left + (np.arange((right - left) * SCALE) + 0.5) / SCALE
    y = top + (np.arange((bottom - top) * SCALE) + 0.5) / SCALE
    return np.meshgrid(x, y)


def make_streak(points, box, colors):
    places = np.array(list(points)) + 0.5
    numbers = np.array(list(points.values()))
    middle = places.mean(0)
    way = np.linalg.svd(places - middle, full_matrices=False)[2][0]
    way = way if way[0] > 0 else -way
    along = (places - middle) @ way
    # half a pixel more at each end, as much as the line is seen along it
    first, last = (f(along) for f in (np.min, np.max))
    first -= abs(way).max() / 2
    last += abs(way).max() / 2
    x, y = (axis - middle[i] for i, axis in enumerate(grid(box)))
    at = (x * way[0] + y * way[1] - first) / (last - first)
    away = abs(y * way[0] - x * way[1])
    thin = np.sin(np.clip(np.minimum(at, 1 - at) / TAPER, 0, 1) * np.pi / 2)
    # as much light as the sprite has
    steps = np.linspace(0, 1, 1001)
    full = np.sin(
        np.minimum(np.minimum(steps, 1 - steps) / TAPER, 1) * np.pi / 2
    )
    width = len(points) / (last - first) / full.mean()
    alpha = soften(thin * width / 2 - away)
    # where the streak is thinner than its edge there is less of it
    alpha *= np.clip(thin * width / SOFT, 0, 1)
    # its colors, without the steps of the sprite
    tones = np.array([expand(colors[n >> 4][n & 15]) for n in numbers], float)
    near = np.linspace(first, last, 1001)[:, None] - along
    weights = np.exp(-((near / BLUR) ** 2) / 2)
    tones = np.average(
        np.broadcast_to(tones, (*weights.shape, 3)),
        1,
        np.broadcast_to(weights[..., None], (*weights.shape, 3)),
    )
    number = numbers[weights.argmax(-1)]
    at = np.clip(np.round(at * 1000), 0, 1000).astype(int)
    picture, numbers = finish(alpha, number[at], colors)
    picture[..., :3] = np.round(tones[at]) * (picture[..., 3:] > 0)
    return picture, numbers


def add_swept(picture, numbers, points, anchor, swept, colors):
    """What is between the two blades, with their edges over it."""
    left, top = (-value // SCALE for value in anchor)
    height, width = (size // SCALE for size in numbers.shape)
    mask = np.zeros((height, width), np.float32)
    inside = np.zeros((height, width), np.float32)
    for (x, y), value in points.items():
        mask[y - top, x - left] = 1
        inside[y - top, x - left] = value == swept
    big = [
        cv2.GaussianBlur(
            a.repeat(SCALE, 0).repeat(SCALE, 1), (0, 0), SCALE * 0.9
        )
        for a in (mask, inside)
    ]
    near = (
        cv2.dilate(inside, np.ones((3, 3))).repeat(SCALE, 0).repeat(SCALE, 1)
    )
    alpha = np.clip((big[0] - 0.5) / 0.3 + 0.5, 0, 1) * near
    under, _ = finish(alpha, np.full(numbers.shape, swept), colors)
    a = picture[..., 3:] / 255
    b = under[..., 3:] / 255 * (1 - a)
    both = np.maximum(a + b, 1e-6)
    out = (picture[..., :3] * a + under[..., :3] * b) / both
    picture = np.concatenate([out, (a + b) * 255], -1)
    numbers = np.where(
        a[..., 0] >= 0.5, numbers, np.where(a + b > 0, swept, OUTSIDE)[..., 0]
    )
    return np.round(picture).astype(np.uint8), numbers.astype(np.uint8)


def pack(source, output, painted, weapon):
    name = weapon["name"]
    shapes, colors = read_character(name)
    sprites, streaks = {}, []
    output = output / name
    if output.exists():
        raise ValueError(f"{output}: already there")
    unknown = set(painted) - set(shapes)
    if unknown:
        raise ValueError(f"{name}: no poses {sorted(unknown)} in the disk")
    output.mkdir(parents=True)
    for pose, (points, box, _) in shapes.items():
        if not points:
            continue
        if pose in painted:
            entry = painted[pose]
            for picture in entry["frames"]:
                pair = [picture, picture.replace(".png", ".map.png")]
                swept = weapon.get("swept", {}).get(picture)
                if (output / picture).exists():
                    continue
                if swept is None:
                    for file in pair:
                        shutil.copyfile(source / file, output / file)
                    continue
                images = add_swept(
                    *(np.asarray(Image.open(source / file)) for file in pair),
                    points, entry["anchor"], swept, colors,
                )  # fmt: skip
                for file, image in zip(pair, images):
                    Image.fromarray(image).save(output / file)
            sprites[pose] = entry
            continue
        left, top = box[:2]
        same = {(x - left, y - top): v for (x, y), v in points.items()}
        file = next((f for f, before in streaks if before == same), None)
        if not file:
            file = f"streak{len(streaks)}.png"
            streaks.append((file, same))
            around = (
                -MARGIN,
                -MARGIN,
                box[2] - left + MARGIN,
                box[3] - top + MARGIN,
            )
            images = make_streak(same, around, colors)
            for end, image in zip((".png", ".map.png"), images):
                Image.fromarray(image).save(output / file.replace(".png", end))
        sprites[pose] = {
            "anchor": [(MARGIN - left) * SCALE, (MARGIN - top) * SCALE],
            "scale": [SCALE, SCALE],
            "filter": "linear",
            "frames": [file],
        }
    character = CHARACTERS[name]
    data = {
        "version": 2,
        "banks": character["banks"],
        "palette": character["palette"],
        "palettes": character["palettes"],
        "colors": colors,
        "ramps": [],
        "required": list(sprites),
        "sprites": sprites,
    }
    text = json.dumps(data, indent=1) + "\n"
    (output / "sprites.json").write_text(text, encoding="utf-8")
    print(f"{output}: {len(sprites)} poses, {len(streaks)} streaks")


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter
    )
    parser.add_argument("paintings", type=Path)
    parser.add_argument("output", type=Path, help="gets a folder for each")
    args = parser.parse_args()
    try:
        text = (args.paintings / "sprites.json").read_text(encoding="utf-8")
        for name, art in json.loads(text).items():
            pack(args.paintings, args.output, art["sprites"], WEAPONS[name])
    except (OSError, ValueError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")


if __name__ == "__main__":
    main()
