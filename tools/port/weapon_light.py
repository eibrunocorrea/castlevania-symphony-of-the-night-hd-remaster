#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Make the light of the blades, version 2 of sprites.json, out of the disk.

    /usr/bin/python3 tools/port/weapon_light.py art/sprites

A blade in motion is not painted: it is light, in the colors that the game has
at that moment. Here are the same shapes as in the disk without their steps,
as maps of the number of the color that every point takes. See "light" in
spriteart.c.

    sword-light   the six drawings that 36 swords have in common
    arc-light     the one of the Crissaegrim and the Vorpal blade
    arc-light-2   the same one where three other programs keep it

Needs the files that `make extract_assets` leaves in assets, Pillow, OpenCV and
numpy.
"""

import argparse
import json
from pathlib import Path

import cv2
import numpy as np
from PIL import Image

from enemy_sheet import OUTSIDE, open_source, read_character
from weapon_pack import MARGIN, make_streak

SCALE = 16  # points of the map per game pixel
WORK = 4  # the same while the shapes are made
LONG, SHORT = 2.0, 0.35  # game pixels, of what makes an edge smooth
SWORDS = (0, 43, 48, 49, 50, 53, 54, 55, 56, 57)
THREAD = (14, 15)  # the blade itself, inside of its light
ARC = 64  # game pixels
ARCS = {"arc-light": ((12, 46), 0), "arc-light-2": ((51, 53, 56), 128)}


def follow(mask, long=LONG):
    """The mask without steps, along whatever way it goes at each point."""
    big = mask.astype(np.float32).repeat(WORK, 0).repeat(WORK, 1)
    size = int(long * WORK * 2.5)
    y, x = np.mgrid[-size : size + 1, -size : size + 1] / WORK
    best = np.zeros_like(big)
    for angle in np.arange(24) * np.pi / 24:
        along = x * np.cos(angle) + y * np.sin(angle)
        across = y * np.cos(angle) - x * np.sin(angle)
        kernel = np.exp(-((along / long) ** 2) / 2 - (across / SHORT) ** 2 / 2)
        kernel = (kernel / kernel.sum()).astype(np.float32)
        best = np.maximum(
            best, cv2.filter2D(big, -1, kernel, borderType=cv2.BORDER_CONSTANT)
        )
    return cv2.GaussianBlur(best, (0, 0), WORK * 0.15)


def enlarge(field):
    ratio = SCALE // WORK
    size = (field.shape[1] * ratio, field.shape[0] * ratio)
    return cv2.resize(field, size, interpolation=cv2.INTER_CUBIC)


def take(field, count):
    """The strongest points of the field, as many as those of the sprite."""
    wanted = int(count * SCALE * SCALE)
    return field > np.partition(field.ravel(), -wanted)[-wanted]


def share(fields, counts, inside):
    """Which of the fields each point is of, with as much for each one."""
    fields = fields.copy()
    total = inside.sum() / sum(counts)
    for step in range(80):
        owner = np.where(inside, fields.argmax(0), -1)
        for i, count in enumerate(counts):
            has = (owner == i).sum() / total
            fields[i] += 0.12 * 0.96**step * np.clip(1 - has / count, -1, 1)
    return np.where(inside, fields.argmax(0), -1)


def make_regions(points, box):
    """The map of a drawing with light all around the blade."""
    left, top, right, bottom = box
    shape = (bottom - top, right - left)
    numbers = np.zeros(shape, np.uint8)
    for (x, y), value in points.items():
        numbers[y - top, x - left] = value & 15
    # the thread is a line of its own, over the rest
    thread = {p: v & 15 for p, v in points.items() if v & 15 in THREAD}
    rest = np.where(np.isin(numbers, THREAD), 0, numbers)
    result = np.full([side * SCALE for side in shape], OUTSIDE, np.uint8)
    if thread:
        line = make_streak(thread, box, {0: [0x7FFF] * 16})
        result = np.where(line[0][..., 3] > 127, line[1], OUTSIDE)
    kinds = [int(i) for i in np.unique(rest) if i]
    if kinds:
        lit = numbers > 0
        inside = take(enlarge(follow(lit)), lit.sum()) & (result == OUTSIDE)
        fields = np.array([enlarge(follow(rest == i)) for i in kinds])
        owner = share(fields, [(rest == i).sum() for i in kinds], inside)
        result = np.where(inside, np.append(kinds, OUTSIDE)[owner], result)
    return result.astype(np.uint8)


def smooth_sides(inside, width=3.5):
    """The same shape, with each side from tip to tip as a single curve."""
    contours, _ = cv2.findContours(
        inside.astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE
    )
    edge = max(contours, key=len)[:, 0].astype(float)
    tips = edge[:, 1].argmin(), edge[:, 1].argmax()
    first, second = sorted(tips)
    sides = []
    reach = int(width * SCALE * 3)
    kernel = np.exp(-((np.arange(-reach, reach + 1) / width / SCALE) ** 2) / 2)
    for side in (
        edge[first : second + 1],
        np.concatenate([edge[second:], edge[: first + 1]]),
    ):
        # turned around the tips, so that they stay where they are
        long = np.concatenate(
            [
                2 * side[0] - side[reach:0:-1],
                side,
                2 * side[-1] - side[-2 : -reach - 2 : -1],
            ]
        )
        sides += [
            np.convolve(long[:, i], kernel / kernel.sum(), "valid")
            for i in (0, 1)
        ]
    points = np.stack(
        [np.concatenate(sides[::2]), np.concatenate(sides[1::2])], -1
    )
    result = np.zeros(inside.shape, np.uint8)
    cv2.fillPoly(result, [np.round(points * 16).astype(int)], 1, shift=4)
    return result > 0


def make_ramp(numbers):
    """The map of the arc: 16 times a number that goes on between colors."""
    lit = numbers > 0
    field, count = enlarge(follow(lit, 4)), lit.sum()
    for _ in range(3):  # until it has as many points as the sprite
        inside = smooth_sides(take(field, count))
        count *= lit.sum() * SCALE * SCALE / inside.sum()
    weight, tone = (
        cv2.GaussianBlur(
            a.astype(np.float32).repeat(SCALE, 0).repeat(SCALE, 1),
            (0, 0),
            SCALE * 1.4,
        )
        for a in (lit, numbers)
    )
    tone = (tone / np.maximum(weight, 1e-4))[inside]
    # and each color as many as it has there
    colors, counts = np.unique(numbers[lit], return_counts=True)
    order = np.empty(tone.size)
    order[tone.argsort()] = (np.arange(tone.size) + 0.5) / tone.size
    tone = np.interp(
        order,
        np.append(0, counts.cumsum()) / counts.sum(),
        np.append(colors[0] - 0.5, colors + 0.5),
    )
    result = np.full(inside.shape, OUTSIDE, np.uint8)
    result[inside] = np.round(np.clip(tone, colors[0], colors[-1]) * 16)
    return result


def write(output, banks, sprites, **more):
    data = {
        "version": 2,
        "banks": [f"weapon{program}:1" for program in banks],
        "palette": 0,
        "palettes": [0],
        **more,
        "required": list(sprites),
        "sprites": sprites,
    }
    text = json.dumps(data, indent=1) + "\n"
    (output / "sprites.json").write_text(text, encoding="utf-8")
    print(f"{output}: {len(sprites)} poses")


def make_swords(output):
    shapes, _ = read_character("sword-light")
    done, sprites = [], {}
    for pose, (points, box, _) in shapes.items():
        left, top, right, bottom = box
        rows = {value >> 4 for value in points.values()}
        if len(rows) != 1:
            raise ValueError(f"pose {pose}: more than one palette")
        same = {(x - left, y - top): v & 15 for (x, y), v in points.items()}
        file = next((f for f, before in done if before == same), None)
        if not file:
            file = f"{len(done) + 1}.png"
            done.append((file, same))
            around = (
                -MARGIN,
                -MARGIN,
                right - left + MARGIN,
                bottom - top + MARGIN,
            )
            Image.fromarray(make_regions(same, around)).save(
                output / file.replace(".png", ".map.png")
            )
        sprites[pose] = {
            "anchor": [(MARGIN - left) * SCALE, (MARGIN - top) * SCALE],
            "scale": [SCALE, SCALE],
            "light": "regions",
            "row": rows.pop(),
            "frames": [file],
        }
    write(output, SWORDS, sprites)


def make_arc(output, programs, column):
    arcs = [
        np.array(
            [
                [read(0x19, column + x, y) for x in range(ARC)]
                for y in range(ARC)
            ]
        )
        for read in (open_source(f"weapon{p}").texture(0) for p in programs)
    ]
    if any((arc != arcs[0]).any() for arc in arcs):
        raise ValueError(f"{output.name}: the programs have other arcs")
    Image.fromarray(make_ramp(arcs[0])).save(output / "arc.map.png")
    entry = {
        "anchor": [0, 0],
        "scale": [SCALE, SCALE],
        "light": "ramp",
        "frames": ["arc.png"],
    }
    write(output, programs, {"0": entry}, primitive=[column, 0, ARC, ARC])


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter
    )
    parser.add_argument("output", type=Path, help="gets a folder for each")
    args = parser.parse_args()
    try:
        for name in ("sword-light", *ARCS):
            (args.output / name).mkdir(parents=True)  # never over another
        make_swords(args.output / "sword-light")
        for name, (programs, column) in ARCS.items():
            make_arc(args.output / name, programs, column)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")


if __name__ == "__main__":
    main()
