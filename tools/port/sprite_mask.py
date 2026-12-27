#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Tell which points of a painted Alucard belong to his cape.

    /usr/bin/python3 tools/port/sprite_mask.py art/sprites/alucard

Reads sprites.json and, next to every painting that it names, writes
NAME.cape.png: red is how much of the point is the lining of the cape and green
how much is its outside. spriteart.c gives those the colors that the game has
at that moment.

The lining is the only pure red of the paintings. The outside is black like the
clothes. The original sprite knows better (colors 8 and 9 of the palette), but
only by the pixel, and sometimes it has plain black there. So the program first
learns, from every painting where its sprite is clear, what is around the black
cloth of a cape (which trim, gold, hair, lining or nothing, how far and on what
side) and what is around the clothes. Then each painting is decided by what was
learned from the others, by its own sprite and by the paintings that come
before and after it.

Does nothing when every painting has a mask that is newer, unless --force is
given. When folders have the paintings of different drawings, give them all at
once: the more there is to learn from, the better.

    ... sprite_mask.py art/sprites/alucard --sheet folder

also writes there reverse.png, blood.png and green.png, every painting with
cloaks whose colors show a wrong point the most, to look at them.
Needs OpenCV and numpy.
"""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import cv2
import numpy as np

from sprite_sheet import BIN_DIR, read_bank

LINING, OUTSIDE = (6, 7), (8, 9)
GRAY, DARK = (11, 12), (1, 2, 3, 4, 5)  # clothes, and black with the gold
TRIM = (13, 14, 15)  # also the hair
GOLD, EMPTY = (2, 3, 4, 5), (0, 10)
CELL = 8  # points of the working picture per game pixel
SEED, FAINT = 8, 9  # how strong an edge of the painting is, see outline()
LINK = 60  # how much two pieces that touch hold together
SPRITE = 0.94  # how sure the sprite can be
TOGETHER = 0.5  # how much another painting counts
ROUNDS, LOOKS = 4, 2  # to agree, and to learn
SHINE = 16  # game pixels of the largest light spot on the cape
NEIGHBORS = {-2: 0.5, -1: 1.0, 1: 1.0, 2: 0.5}  # drawings and their weight

# How the program learns, see teach() and look_around().
FOLDS, LESSONS, PER_PIECE = 5, 200000, 6
DIRECTIONS = [(y, x) for y in (-1, 0, 1) for x in (-1, 0, 1) if y or x]
MATERIALS = 5
TURNS = [(1, 0, 0, 1)] * 6 + [(-1, 0, 0, 1)] * 3
TURNS += [(-1, 0, 0, -1), (0, 1, -1, 0), (0, -1, 1, 0)]

# Colors 6 to 9 of the palette with each of these cloaks.
CLOAKS = {
    "reverse": (0xA4A8, 0xAD0A, 0xCC21, 0xFC42),
    "blood": (0x842C, 0x8C6F, 0x8018, 0x98DD),
    "green": (0x08E1, 0x1A04, 0x0421, 0x1CE7),
}


def smooth(value, low, high):
    t = np.clip((value - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def blur(image, sigma):
    return cv2.GaussianBlur(image, (0, 0), sigma)


def spread(guess, trust, guide, inside, gap_size):
    """Let a guess flow over the painting without crossing its edges."""
    levels = []
    while True:
        levels.append((guess, trust, guide, inside))
        if min(guess.shape) < 48:
            break
        size = (guess.shape[1] // 2, guess.shape[0] // 2)
        guess, trust, guide, inside = (
            cv2.resize(x, size, interpolation=cv2.INTER_AREA)
            for x in (guess, trust, guide, inside)
        )
    result = levels[-1][0]
    for guess, trust, guide, inside in reversed(levels):
        height, width = guess.shape
        result = cv2.resize(result, (width, height))
        padded = np.pad(guide, ((1, 1), (1, 1), (0, 0)), mode="edge")
        alpha = np.pad(inside, 1)
        weights = []
        for y, x in ((0, 1), (2, 1), (1, 0), (1, 2)):
            window = np.s_[y : y + height, x : x + width]
            gap = np.abs(padded[window] - guide).sum(axis=2)
            weights.append(
                np.exp(-gap / gap_size) * alpha[window] * inside + 1e-6
            )
        total = trust + sum(weights)
        for _ in range(200):
            p = np.pad(result, 1, mode="edge")
            flow = (
                weights[0] * p[:-2, 1:-1]
                + weights[1] * p[2:, 1:-1]
                + weights[2] * p[1:-1, :-2]
                + weights[3] * p[1:-1, 2:]
            )
            result = (trust * guess + flow) / total
    return result


def place(sprite, anchor, scale, size):
    """Where each group of colors of the original is, over the painting."""
    w, h, colors = sprite
    colors = np.frombuffer(colors, np.uint8).reshape(h, w)
    colors = np.kron(colors, np.ones((CELL, CELL), np.uint8))
    x, y = (round(a / s * CELL) for a, s in zip(anchor, scale))
    index = np.zeros((size[1], size[0]), np.uint8)
    top, left = max(y, 0), max(x, 0)
    part = colors[top - y :, left - x :][: size[1] - top, : size[0] - left]
    index[top : top + part.shape[0], left : left + part.shape[1]] = part
    parts = [
        np.isin(index, x).astype(np.float32)
        for x in (LINING, OUTSIDE, GRAY, DARK, TRIM, GOLD)
    ]
    # The black line around him is around the cape too.
    empty = np.isin(index, EMPTY).astype(np.uint8)
    parts[3][cv2.dilate(empty, np.ones((2 * CELL + 1, 2 * CELL + 1))) > 0] = 0
    return parts, 1 - empty


def fit(parts, solid, small, cover, lining):
    """Move what the sprite says to where the painting has the same things.
    The painter was free by a pixel or two, enough for the color of the cape
    to fall on the sleeve that is on the other side of the trim."""

    def draw(lining, gold, light, cover):
        shades = (40 + 60 * lining + 90 * gold + 190 * light) * cover
        return np.clip(blur(shades, 0.7 * CELL), 0, 255).astype(np.uint8)

    low = small.min(axis=2)
    gold = warmth(small) * (1 - lining) * (1 - smooth(low, 60, 110))
    here = draw(lining, gold, smooth(low, 60, 100), cover)
    there = draw(parts[0], parts[5], parts[4], solid.astype(np.float32))
    search = cv2.DISOpticalFlow_create(cv2.DISOPTICAL_FLOW_PRESET_MEDIUM)
    search.setFinestScale(3)
    search.setPatchSize(12)
    flow = search.calc(here, there, None)
    x, y = (blur(flow[:, :, i], CELL) for i in (0, 1))
    less = np.minimum(1, 3 * CELL / np.maximum(np.hypot(x, y), 1e-3))
    rows, columns = np.mgrid[: flow.shape[0], : flow.shape[1]]
    x = (columns + x * less).astype(np.float32)
    y = (rows + y * less).astype(np.float32)
    return [cv2.remap(p, x, y, cv2.INTER_LINEAR) for p in parts]


def follow(parts, before, after):
    """Move what is known of an instant along with the painting."""
    grays = [
        np.clip(np.sqrt(x.mean(axis=2) * c) * 16, 0, 255).astype(np.uint8)
        for x, c in (after, before)
    ]
    flow = cv2.DISOpticalFlow_create(cv2.DISOPTICAL_FLOW_PRESET_MEDIUM).calc(
        *grays, None
    )
    y, x = np.mgrid[: flow.shape[0], : flow.shape[1]].astype(np.float32)
    return [
        cv2.remap(
            p.astype(np.float32),
            x + flow[:, :, 0],
            y + flow[:, :, 1],
            cv2.INTER_LINEAR,
        )
        for p in parts
    ]


def reduce_picture(picture, scale):
    """The painting at CELL points per game pixel: BGR and coverage."""
    height, width = picture.shape[:2]
    size = (round(width / scale[0] * CELL), round(height / scale[1] * CELL))
    alpha = picture[:, :, 3:].astype(np.float32) / 255
    small = cv2.resize(
        picture[:, :, :3] * alpha, size, interpolation=cv2.INTER_AREA
    )
    cover = cv2.resize(alpha, size, interpolation=cv2.INTER_AREA)
    return small / np.maximum(cover, 1 / 255)[:, :, None], cover


def warmth(small):
    """Where the painting has gold or leather."""
    return smooth(small[:, :, 2] - small[:, :, 0], 6, 18)


def find_lining(small, cover, on_lining=None):
    """The only pure red of the painting, wherever it is."""
    b, g, r = (small[:, :, i] for i in range(3))
    high = small.max(axis=2)

    # Almost nothing is between the red of the lining and the brown of the
    # leather. In the middle of the lining, though, a colored light on the
    # cloth has to stay in, and so does the cloth that turns from one side to
    # the other between two drawings.
    red = (r - np.maximum(g, b)) / np.maximum(r, 1)
    bright = smooth(r, 8, 30) * cover
    around = blur(smooth(red, 0.52, 0.64) * bright, 0.8 * CELL)
    if on_lining is not None:
        yellow = smooth((g - b) / np.maximum(r, 1), 0.08, 0.2)
        there = blur(on_lining, 0.8 * CELL) * (1 - yellow)
        around = np.maximum(around, there)
    red = smooth(red + smooth(around, 0.4, 0.8) * 0.25, 0.52, 0.64)
    # The gold has red points too, but few together, with gold around and far
    # from where the sprite has some lining.
    count, spots, stats, _ = cv2.connectedComponentsWithStats(
        (red * bright > 0.5).astype(np.uint8)
    )
    ring = cv2.dilate(spots.astype(np.float32), np.ones((5, 5))).astype(int)
    ring[spots > 0] = 0
    gold = np.bincount(ring.ravel(), warmth(small).ravel(), count)
    gold /= np.maximum(np.bincount(ring.ravel(), None, count), 1)
    area = stats[:, cv2.CC_STAT_AREA]
    keep = (area >= 4 * CELL**2) | ((area >= CELL**2 // 2) & (gold < 0.6))
    keep[0] = False
    keep = cv2.dilate(keep[spots].astype(np.float32), np.ones((5, 5)))
    if on_lining is not None:
        near = smooth(blur(on_lining, 2 * CELL), 0.02, 0.1)
        keep = np.maximum(keep, near)
    # In the deepest folds there is no color left: the neighbors decide.
    known = smooth(high, 14, 40) * 0.5 + 0.02
    return spread(red * keep * bright, known, small, cover, 9)


def outline(small, cover, lining):
    """Number the pieces of black cloth that the painting outlines."""
    free = (1 - warmth(small)) * (1 - lining)
    free = free * (1 - smooth(small.min(axis=2), 84, 110))
    cloth = (free > 0.5) & (cover > 0.5)
    # The edges between black and black show once the shadows are lifted.
    lifted = np.sqrt(np.clip(small, 0, 255) / 255) * 255
    lifted = cv2.bilateralFilter(lifted.astype(np.uint8), 7, 30, 3)
    lifted = lifted.astype(np.float32)
    edge = np.hypot(
        cv2.Sobel(lifted, cv2.CV_32F, 1, 0),
        cv2.Sobel(lifted, cv2.CV_32F, 0, 1),
    )
    edge = edge.max(axis=2) / 4

    # A piece grows from where it is flat up to the edges around it.
    # It is never large, so that a gap in an edge does not join two things.
    seeds = (cloth & (blur(edge, 0.8) < SEED)).astype(np.uint8)
    seeds[:: 2 * CELL] = 0
    seeds[:, :: 2 * CELL] = 0
    count, marks = cv2.connectedComponents(seeds, connectivity=4)
    marks[~cloth] = count
    marks = marks.astype(np.int32)
    height = np.clip(edge * 3, 0, 255).astype(np.uint8)
    cv2.watershed(cv2.cvtColor(height, cv2.COLOR_GRAY2BGR), marks)
    pieces = np.where((marks == count) | (marks < 0), 0, marks)
    for _ in range(3):  # the lines that the growth leaves between them
        grown = cv2.dilate(pieces.astype(np.float32), np.ones((3, 3)))
        pieces = np.where((pieces == 0) & cloth, grown.astype(np.int32), pieces)
    # What is too narrow to have had a seed is a piece of its own.
    rest = ((pieces == 0) & cloth).astype(np.uint8)
    more, narrow = cv2.connectedComponents(rest, connectivity=4)
    pieces = np.where(narrow > 0, narrow + count, pieces)
    count += more

    # How easily what is known of a piece goes on to the next one.
    keys, links = [], []
    for dy, dx in ((0, 1), (1, 0)):
        h, w = pieces.shape[0] - dy, pieces.shape[1] - dx
        a, b = pieces[:h, :w], pieces[dy:, dx:]
        border = (a != b) & (a > 0) & (b > 0)
        keys.append(
            np.minimum(a, b)[border].astype(np.int64) * count
            + np.maximum(a, b)[border]
        )
        strength = np.maximum(edge[:h, :w], edge[dy:, dx:])[border]
        links.append(np.exp(-((strength / FAINT) ** 2)) * LINK)
    keys, where = np.unique(np.concatenate(keys), return_inverse=True)
    links = np.bincount(where, np.concatenate(links), len(keys))
    return pieces, (keys // count, keys % count, links)


def settle(pieces, links, guess, trust):
    """Decide the pieces together: each keeps to what is known of it, and to
    the ones that no clear line separates from it."""
    count = pieces.max() + 1
    known = np.bincount(pieces.ravel(), trust.ravel(), count) + 1e-3
    value = np.bincount(pieces.ravel(), (trust * guess).ravel(), count) + 5e-4
    a, b, weight = links
    system = np.diag(known)
    np.add.at(system, (a, a), weight)
    np.add.at(system, (b, b), weight)
    np.add.at(system, (a, b), -weight)
    np.add.at(system, (b, a), -weight)
    result = np.linalg.solve(system, value)
    result[0] = 0
    return result[pieces].astype(np.float32)


def ask_sprite(groups, low):
    """How much each point is cape by the original under it: value, trust."""
    _, outside, gray, dark, _, gold = groups
    black = (low < 55).astype(np.float32)
    silver = smooth(low, 60, 90)

    def near(part):
        return blur(part, 0.6 * CELL) + blur(part, 1.5 * CELL) * 0.15

    # Grays and black say clothes only where the painting is black: under a
    # silver trim they are the trim. Black is in the folds of the cape too, so
    # it says less, but gray and gold are never far from the clothes, and the
    # cape has none. What they say does not go over a trim.
    cape = near(outside)
    clothes = near(gray * black) + near(dark * black) * 0.3
    around = gold * 0.4 + gray * black * 1.6
    for _ in range(6):
        around = blur(around, 0.6 * CELL) * (1 - silver)
    clothes += around
    total = cape + clothes
    return cape / np.maximum(total, 1e-3), np.clip(total, 0, 1)


def look_around(small, cover, lining):
    """What is around each point of the painting, one plane per measure."""
    size = (cover.shape[1] // 2, cover.shape[0] // 2)
    unit = CELL / 2
    low = small.min(axis=2)
    red = small[:, :, 2] - small[:, :, 0]
    materials = [
        lining,
        warmth(small) * (1 - lining) * (1 - smooth(low, 60, 110)),  # gold
        smooth(low, 60, 90) * (1 - smooth(red, 8, 24)),  # silver
        smooth(low, 60, 110) * smooth(red, 8, 24),  # hair, skin
        1 - cover,
    ]
    materials = [
        cv2.resize(m.astype(np.float32), size, interpolation=cv2.INTER_AREA)
        for m in materials
    ]
    reach = int(40 * unit)
    planes, ways = [], []
    for part in materials:
        planes += [blur(part, s * unit) * 255 for s in (1, 3, 8)]
        ways.append(
            [
                distance(part > 0.5, dy, dx, reach) * 255 / reach
                for dy, dx in DIRECTIONS
            ]
        )
        planes += ways[-1]
    # what comes first that way
    planes += list(np.argmin(np.array(ways), axis=0) * 50.0)

    lifted = np.sqrt(np.clip(small, 0, 255) / 255) * 255 * cover[:, :, None]
    lifted = cv2.resize(lifted, size, interpolation=cv2.INTER_AREA)
    light = lifted.mean(axis=2)
    planes += [blur(light, s * unit) for s in (0.25, 1)]
    planes.append(blur(lifted[:, :, 0] - light, 0.7 * unit) * 8 + 128)
    # Folds are long and smooth, leather and small things are not.
    for s in (0.25, 0.5, 1):
        detail = np.abs(light - blur(light, s * unit))
        planes.append(blur(detail, (s + 0.5) * unit) * 8)
    dx, dy = (cv2.Sobel(light, cv2.CV_32F, *d) for d in ((1, 0), (0, 1)))
    xx, yy, xy = (blur(d, unit) for d in (dx * dx, dy * dy, dx * dy))
    planes.append(np.hypot(xx - yy, 2 * xy) / (xx + yy + 1) * 255)
    # A glove is a small black thing on its own.
    cloth = (sum(materials) < 0.5).astype(np.uint8)
    cloth = cv2.erode(cloth, np.ones((3, 3)))
    _, marks, stats, _ = cv2.connectedComponentsWithStats(cloth)
    area = np.log2(stats[:, cv2.CC_STAT_AREA].astype(np.float32) + 1) * 14
    area[0] = 0
    planes.append(cv2.dilate(area[marks].astype(np.float32), np.ones((3, 3))))
    for axis in (0, 1):  # where it is, from the left and from the top
        where = np.flatnonzero(cover.max(axis=axis) > 0.5)
        line = (np.arange(size[axis]) * 2 - where[0]) * 255
        line = line / max(where[-1] - where[0], 1)
        line = line if axis == 0 else line[:, None]
        planes.append(np.broadcast_to(line, size[::-1]))
    return np.clip(np.stack(planes, axis=2), 0, 255).astype(np.uint8)


def turn(around, xx, xy, yx, yy):
    """What look_around() finds in a painting that was turned or mirrored,
    given by where its x and its y were before."""
    ways = [
        DIRECTIONS.index((yx * x + yy * y, xx * x + xy * y))
        for y, x in DIRECTIONS
    ]
    order = []
    for _ in range(MATERIALS):
        first = len(order)
        order += [first + i for i in range(3)]
        order += [first + 3 + i for i in ways]
    order += [len(order) + i for i in ways]
    result = around[:, order + list(range(len(order), around.shape[1]))]
    for plane, (x, y) in ((-2, (xx, yx)), (-1, (xy, yy))):
        old = around[:, -2 if x else -1]
        result[:, plane] = old if x + y > 0 else 255 - old
    return result


def distance(there, dy, dx, reach):
    """How far the nearest point of a part is, going straight one way."""
    step = np.hypot(dy, dx)
    result = np.where(there, 0, reach).astype(np.float32)
    lines = result if dy else result.T
    slide = dx if dy else 0
    forward = dy if dy else dx
    order = range(len(lines))
    for i in order if forward < 0 else reversed(order):
        before = i + forward
        if 0 <= before < len(lines):
            row = lines[before]
            if slide:
                row = np.roll(row, -slide)
                row[-1 if slide > 0 else 0] = reach
            lines[i] = np.minimum(lines[i], row + step)
    return np.minimum(result, reach)


def study(job):
    """Everything that one drawing alone can tell about its paintings."""
    folder, sprite, entry, number = job
    paintings = {}
    groups = before = None
    # A painting held for more than one instant is followed every time, but
    # what counts is what was found first.
    for name in entry["frames"]:
        source = folder / name
        picture = cv2.imread(str(source), cv2.IMREAD_UNCHANGED)
        if picture is None or picture.ndim != 3 or picture.shape[2] != 4:
            raise ValueError(f"{source}: not an RGBA picture")
        small, cover = reduce_picture(picture, entry["scale"])
        # The sprite is right for the first instant; the others move away from
        # it and take the shapes of the one before.
        if groups and cover.shape == before[1].shape:
            groups = follow(groups, before, (small, cover))
        else:
            size = cover.shape[::-1]
            groups = place(sprite, entry["anchor"], entry["scale"], size)
            groups = fit(*groups, small, cover, find_lining(small, cover))
        before = small, cover
        if name in paintings:
            continue
        lining = find_lining(small, cover, groups[0])
        pieces, links = outline(small, cover, lining)
        low = small.min(axis=2)
        share, sure = ask_sprite(groups, low)
        # where the outside can be: not on gold, light cloth or silver trim
        warm = warmth(small)
        free = (1 - warm) * (1 - lining) * (1 - smooth(low, 84, 110))
        trim = cv2.morphologyEx(
            smooth(blur(low, 1.5), 60, 78)
            * smooth(blur(groups[4], CELL), 0.04, 0.12),
            cv2.MORPH_CLOSE,
            cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5)),
        )
        lifted = np.sqrt(np.clip(small.mean(axis=2), 0, 255) / 255) * 255
        around = look_around(small, cover, lining)
        half = pieces[::2, ::2][: around.shape[0], : around.shape[1]] > 0
        paintings[name] = dict(
            source=source,
            drawing=number,
            first=not paintings,
            t=entry["frames"].index(name) / len(entry["frames"]),
            gray=(lifted * cover).astype(np.uint8),
            cover=cover.astype(np.float32),
            warm=warm.astype(np.float32),
            lining=lining.astype(np.float32),
            free=(free * (1 - trim)).astype(np.float32),
            pieces=pieces,
            links=links,
            share=share.astype(np.float32),
            sure=sure.astype(np.float32),
            half=half,
            around=around[half],
        )
    return list(paintings.values())


def teach(paintings, known):
    """The exams for learn(): in each, some paintings teach about others. The
    drawings next to a painting do teach about it, but not its own."""

    lessons = []
    for painting, (value, trust) in zip(paintings, known):
        half = painting["half"]
        value, trust, pieces = (
            x[::2, ::2][: half.shape[0], : half.shape[1]][half]
            for x in (value, trust, painting["pieces"])
        )
        sure = (trust > 0.3) & ((value > 0.9) | (value < 0.1))
        sure = np.flatnonzero(sure)
        # A narrow piece teaches as much as one in the middle of the cape.
        sure = sure[np.argsort(pieces[sure], kind="stable")]
        _, starts, sizes = np.unique(
            pieces[sure], return_index=True, return_counts=True
        )
        rank = np.arange(len(sure)) - np.repeat(starts, sizes)
        sure = sure[rank % (np.repeat(sizes, sizes) // PER_PIECE + 1) == 0]
        lessons.append((painting["around"][sure], value[sure] > 0.5))
    # He sometimes looks the other way, or falls: half of the lessons are as
    # painted, a quarter are mirrored and the others are turned.
    count = len(TURNS)
    step = count * sum(len(x[1]) for x in lessons) // LESSONS + 1
    turned = []
    for x, y in lessons:
        parts = [np.s_[i * step // count :: step] for i in range(count)]
        turned.append(
            (
                np.concatenate([turn(x[p], *t) for p, t in zip(parts, TURNS)]),
                np.concatenate([y[p] for p in parts]),
            )
        )
    folds = [p["drawing"] % FOLDS for p in paintings]
    return [
        (
            seed,
            [x for x, fold in zip(turned, folds) if fold != seed],
            [p["around"] for p, fold in zip(paintings, folds) if fold == seed],
        )
        for seed in range(FOLDS)
    ]


def learn(exam):
    """Learn from some paintings what surrounds the cape, and look for it in
    the others."""
    seed, lessons, others = exam
    samples, answers = (np.concatenate(x) for x in zip(*lessons))
    cv2.setRNGSeed(seed + 1)
    forest = cv2.ml.RTrees_create()
    forest.setMaxDepth(18)
    forest.setMinSampleCount(10)
    forest.setActiveVarCount(16)
    forest.setTermCriteria((cv2.TERM_CRITERIA_MAX_ITER, 60, 0))
    forest.train(
        samples.astype(np.float32), cv2.ml.ROW_SAMPLE, answers.astype(np.int32)
    )
    result = []
    for around in others:
        votes = forest.getVotes(around.astype(np.float32), 0)
        cape = list(votes[0]).index(1)
        result.append(votes[1:, cape] / votes[1:].sum(axis=1))
    return result


def weigh(seen, value, trust, most):
    """Put together what the surroundings and the sprite say of each point."""
    seen = np.clip(seen, 0.04, 0.96)
    # Black can be anything, but the colors of the cape are only on the cape,
    # and a narrow piece of it is only a few pixels.
    says = 0.5 + (value - 0.5) * np.minimum(trust * (1 + 2 * value), 1) * most
    both = seen * says
    # Where the sprite says something, the other paintings say less.
    sure = 1 + 5 * np.abs(says - 0.5)
    return both / (both + (1 - seen) * (1 - says)), sure


def motion(pair):
    """Where each point of painting a is in b, and how much to believe it, for
    every other point."""
    a, b = pair
    height = max(a["gray"].shape[0], b["gray"].shape[0]) + 16 * CELL
    width = max(a["gray"].shape[1], b["gray"].shape[1]) + 16 * CELL

    def pad(x):
        canvas = np.zeros((height, width), x.dtype)
        canvas[: x.shape[0], : x.shape[1]] = x
        return canvas

    # Two drawings have their own canvases: the silhouettes go together first.
    here, there = pad(a["gray"]), pad(b["gray"])
    (sx, sy), _ = cv2.phaseCorrelate(pad(a["cover"]), pad(b["cover"]))
    y, x = np.mgrid[:height, :width].astype(np.float32)
    x_moved, y_moved = x + np.float32(sx), y + np.float32(sy)
    moved = cv2.remap(there, x_moved, y_moved, cv2.INTER_LINEAR)
    search = cv2.DISOpticalFlow_create(cv2.DISOPTICAL_FLOW_PRESET_MEDIUM)
    flow = search.calc(here, moved, None)
    back = search.calc(moved, here, None)
    # Black looks like any other black: the way back has to lead here too.
    returned = cv2.remap(
        back, x + flow[..., 0], y + flow[..., 1], cv2.INTER_LINEAR
    )
    astray = np.hypot(*np.moveaxis(flow + returned, 2, 0))
    x_moved, y_moved = x_moved + flow[..., 0], y_moved + flow[..., 1]
    found = cv2.remap(there, x_moved, y_moved, cv2.INTER_LINEAR)
    error = blur(np.abs(found.astype(np.float32) - here), 6)
    trust = np.exp(-((error / 30) ** 2) - (blur(astray, 3) / CELL) ** 2)
    trust *= cv2.remap(pad(b["cover"]), x_moved, y_moved, cv2.INTER_LINEAR)
    h, w = a["gray"].shape
    return [
        x[:h:2, :w:2].astype(np.float32) for x in (x_moved, y_moved, trust)
    ]


def carry(field, move):
    return cv2.remap(field, move[0], move[1], cv2.INTER_LINEAR)


def thumbnail(painting):
    size = painting["cover"].shape[1] // 4, painting["cover"].shape[0] // 4
    small = cv2.resize(painting["gray"], size, interpolation=cv2.INTER_AREA)
    canvas = np.zeros((128, 192), np.float32)
    part = small[:128, :192]
    canvas[: part.shape[0], : part.shape[1]] = part
    return canvas


def most_alike(painting, others):
    """The number of the thumbnail that this painting looks most like."""
    here = thumbnail(painting)
    y, x = np.mgrid[:128, :192].astype(np.float32)
    errors = []
    for there in others:
        (sx, sy), _ = cv2.phaseCorrelate(here, there)
        moved = cv2.remap(
            there, x + np.float32(sx), y + np.float32(sy), cv2.INTER_LINEAR
        )
        errors.append(np.abs(moved - here).mean())
    return int(np.argmin(errors))


def pair_up(paintings):
    """Which paintings have a say on which, and how much."""
    keys = {p["drawing"]: i for i, p in enumerate(paintings) if p["first"]}
    thumbnails = {d: thumbnail(paintings[i]) for d, i in keys.items()}
    pairs = {}
    for i, painting in enumerate(paintings):
        drawing = painting["drawing"]
        if painting["first"]:
            for step, weight in NEIGHBORS.items():
                if drawing + step in keys:
                    pairs[i, keys[drawing + step]] = weight
            continue
        # The ones in between are mixtures, and go on from one to the next.
        # The drawing that the last of them comes to is not always the one
        # with the next number.
        pairs[i, i - 1] = pairs[i - 1, i] = 1.0
        pairs[i, keys[drawing]] = 1.0 - painting["t"]
        last = i + 1 == len(paintings) or paintings[i + 1]["first"]
        others = [d for d in keys if d != drawing]
        if last and others:
            found = most_alike(painting, [thumbnails[d] for d in others])
            target = keys[others[found]]
            for j in range(keys[drawing] + 1, i + 1):
                pairs[j, target] = paintings[j]["t"]
            pairs[target, i] = 1.0
    return pairs


def agree(paintings, known, pairs, moves):
    """Let the paintings next to each other settle what is cape."""
    others = [[] for _ in paintings]
    for ((i, j), weight), move in zip(pairs.items(), moves):
        others[i].append((j, weight, move))
    result = [
        settle(p["pieces"], p["links"], *k) for p, k in zip(paintings, known)
    ]
    cloth = [(p["pieces"] > 0).astype(np.float32) for p in paintings]
    for _ in range(ROUNDS):
        new = []
        for painting, (own, sure), list_ in zip(paintings, known, others):
            value, total = own * sure, sure
            said = heard = 0
            for j, weight, move in list_:
                # Only its cloth has a say, not what is next to it: a narrow
                # piece may be there by a hair.
                weight = weight * TOGETHER * move[2]
                said = said + weight * carry(result[j], move)
                heard = heard + weight * carry(cloth[j], move)
            if list_:
                size = own.shape[::-1]
                value = value + cv2.resize(said, size)
                total = total + cv2.resize(heard, size)
            new.append(
                settle(
                    painting["pieces"], painting["links"], value / total, total
                )
            )
        result = new
    return result


def finish(job):
    """Write the mask of one painting."""
    source, lining, warm, free, outside = job
    cloth = blur((outside > 0).astype(np.float32), 2)
    outside = blur(outside, 2) > 0.5 * cloth + 1e-3
    outside &= cv2.dilate(cloth, np.ones((3, 3))) > 0.7
    side = outside & (free > 0.5)
    # What shines in the middle of the cape is not a trim.
    marks, stats = cv2.connectedComponentsWithStats((~side).astype(np.uint8))[
        1:3
    ]
    small = stats[:, cv2.CC_STAT_AREA] < SHINE * CELL**2
    shine = small[marks] & ~side & (warm < 0.5)
    free = np.maximum(free, blur(shine.astype(np.float32), 1))
    outside = blur((outside | shine).astype(np.float32), 1) * free
    height, width = cv2.imread(str(source), cv2.IMREAD_UNCHANGED).shape[:2]
    mask = np.zeros((height, width, 3), np.uint8)
    for channel, part in ((2, lining), (1, outside)):
        part = cv2.resize(part, (width, height))
        mask[:, :, channel] = np.clip(part * 255 + 0.5, 0, 255)
    cv2.imwrite(str(source.with_suffix(".cape.png")), mask)


def make_masks(jobs):
    with ProcessPoolExecutor() as pool:
        paintings = sum(pool.map(study, jobs), [])
        pairs = pair_up(paintings)
        seen_in_pair = [
            tuple({k: paintings[n][k] for k in ("gray", "cover")} for n in p)
            for p in pairs
        ]
        moves = list(pool.map(motion, seen_in_pair, chunksize=8))
        # What the first look settles teaches better than the sprites do.
        known = [(p["share"], p["sure"] * p["first"]) for p in paintings]
        for _ in range(LOOKS):
            exams = teach(paintings, known)
            grades = [iter(x) for x in pool.map(learn, exams)]
            votes = []
            for p in paintings:
                seen = np.zeros(p["half"].shape, np.float32)
                seen[p["half"]] = next(grades[p["drawing"] % FOLDS])
                seen = cv2.resize(
                    seen, p["gray"].shape[::-1], interpolation=cv2.INTER_NEAREST
                )
                most = SPRITE if p["first"] else SPRITE * 0.8
                votes.append(weigh(seen, p["share"], p["sure"], most))
            result = agree(paintings, votes, pairs, moves)
            known = [(r, np.ones_like(r)) for r in result]
        jobs = [
            (p["source"], p["lining"], p["warm"], p["free"], r)
            for p, r in zip(paintings, result)
        ]
        return len(list(pool.map(finish, jobs)))


def recolor(painting, mask, colors):
    """The painting with a cloak, as spriteart.frag.glsl does it. All BGR."""

    def mix(a, b, t):
        return a + (b - a) * t

    tones = [
        np.array([(c >> s & 31) * 255 // 31 for s in (10, 5, 0)]) / 255
        for c in colors
    ]
    luma = np.array([0.114, 0.587, 0.299])
    p, lining, outside = painting, mask[:, :, 2:], mask[:, :, 1:2]
    red = p[:, :, 2:]
    light = (p * luma).sum(axis=2, keepdims=True)

    t = smooth(red, 0.25, 0.62)
    was = mix(np.array([8, 8, 156]), np.array([8, 8, 214]), t) / 255
    now = mix(tones[0], tones[1], t)
    rest = p - red / was[:, :, 2:] * was
    far = np.minimum(np.linalg.norm(now - was, axis=2, keepdims=True) * 3, 1)
    gray = (rest * luma).sum(axis=2, keepdims=True)
    result = p + lining * (
        red / was[:, :, 2:] * (now - was) + far * (gray - rest)
    )

    t = smooth(light, 0.06, 0.3)
    was = mix(np.array(8), np.array(58), t) / 255
    now = mix(tones[2], tones[3], t)
    shade = 0.35 + 0.65 * smooth(light, 0, 0.12)
    return np.clip(result + outside * shade * (now - was), 0, 1)


def make_sheets(sources, target, columns=12, cell=300):
    target.mkdir(parents=True, exist_ok=True)
    for cloak, colors in CLOAKS.items():
        cells = []
        for source in sources:
            picture = cv2.imread(str(source), cv2.IMREAD_UNCHANGED)
            mask = cv2.imread(str(source.with_suffix(".cape.png")))
            picture = picture.astype(np.float64) / 255
            alpha = picture[:, :, 3:]
            color = recolor(picture[:, :, :3], mask / 255, colors)
            color = color * alpha + 0.45 * (1 - alpha)
            x, y, w, h = cv2.boundingRect((alpha > 0.5).astype(np.uint8))
            ratio = cell / max(w, h)
            color = cv2.resize(
                color[y : y + h, x : x + w],
                None,
                fx=ratio,
                fy=ratio,
                interpolation=cv2.INTER_AREA,
            )
            frame = np.full((cell, cell, 3), 0.45)
            h, w = color.shape[:2]
            frame[cell - h :, (cell - w) // 2 :][:, :w] = color
            number, instant = source.stem, ""
            if "-" in number:
                number, instant = number.split("-", 1)
            label = source.name
            if number.isdigit():
                label = f"{int(number):02X} {instant}"
            cv2.putText(
                frame, label, (4, 16), cv2.FONT_HERSHEY_PLAIN, 1, (0, 1, 1)
            )
            cells.append(frame)
        cells += [np.full((cell, cell, 3), 0.2)] * (-len(cells) % columns)
        rows = [
            np.hstack(cells[i : i + columns])
            for i in range(0, len(cells), columns)
        ]
        sheet = (np.vstack(rows) * 255 + 0.5).astype(np.uint8)
        cv2.imwrite(str(target / f"{cloak}.png"), sheet)


def is_done(source):
    """Whether it has a mask of its own size that is not older than it."""
    target = source.with_suffix(".cape.png")
    if not target.exists() or target.stat().st_mtime < source.stat().st_mtime:
        return False
    sizes = []
    for path in (source, target):
        with path.open("rb") as file:
            sizes.append(file.read(24)[16:])
    return sizes[0] == sizes[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "folders", type=Path, nargs="+", help="where each sprites.json is"
    )
    parser.add_argument("--arc", type=Path, default=BIN_DIR / "ARC_F.BIN")
    parser.add_argument("--force", action="store_true", help="redo them all")
    parser.add_argument("--sheet", type=Path, help="folder for the sheets")
    args = parser.parse_args()
    try:
        sprites = read_bank(args.arc)
        entries = {}
        for folder in args.folders:
            table = json.loads((folder / "sprites.json").read_text())
            for key, entry in table["sprites"].items():
                if int(key) in entries:
                    raise ValueError(f"{folder}: drawing {key} is repeated")
                entries[int(key)] = folder, entry
        jobs = []
        seen = set()
        # A painting that serves many drawings takes the shape of the first.
        for number, (folder, entry) in sorted(entries.items()):
            frames = [f for f in entry["frames"] if (folder, f) not in seen]
            seen.update((folder, f) for f in frames)
            if frames and not entry.get("psx"):
                entry = dict(entry, frames=frames)
                jobs.append((folder, sprites[number], entry, number))
        sources = [
            folder / f
            for folder, _, entry, _ in jobs
            for f in dict.fromkeys(entry["frames"])
        ]
        count = 0
        if args.force or not all(is_done(source) for source in sources):
            count = make_masks(jobs)
        if args.sheet:
            make_sheets(sources, args.sheet)
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")
    print(f"{count} masks written")


if __name__ == "__main__":
    main()
