#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""How much there is to redraw: rooms, blocks and animation frames, counted on
the assets extracted from the disc. Run it from the root of the repository.

  count.py [scene dir]...   with scenes, also says which bank is of which enemy
"""

import collections
import glob
import json
import os
import struct
import sys


def read_json(*path):
    with open(os.path.join(*path)) as f:
        return json.load(f)


def read(*path):
    with open(os.path.join(*path), "rb") as f:
        return f.read()


def frames_of(bank):
    """drawings with something in them, and pieces they are made of"""
    drawings = [f for f in bank or [] if f]
    unique = {json.dumps(f, sort_keys=True) for f in drawings}
    return len(unique), sum(len(json.loads(f)) for f in unique)


def overlay_banks(path):
    """sprite banks of a stage as they are on the disc: [set of frames]"""
    data = read(path)
    base = 0x80180000

    def word(at):
        inside = 0 <= at - base <= len(data) - 4 and at % 4 == 0
        return struct.unpack_from("<I", data, at - base)[0] if inside else 1

    def parts(at):
        """the bytes of a frame, or None if it does not look like one"""
        at -= base
        if not 0 <= at < len(data) - 2 or at % 2:
            return None
        n = struct.unpack_from("<H", data, at)[0]
        if n & 0x8000:
            return data[at : at + 8]
        return data[at : at + 2 + n * 22] if 0 < n <= 64 else None

    starts = []
    table = word(base + 0x14)
    while word(table) == 0 or parts(word(word(table) + 4)):
        starts.append(word(table))
        table += 4
        if len(starts) == 256:
            break
    # a bank goes on until the next one
    banks = []
    for start in starts:
        frames = set()
        at = start + 4
        while start and at not in starts and word(at) != 1:
            frame = parts(word(at)) if word(at) else b""
            if frame is None:
                break
            frames.add(frame)
            at += 4
        banks.append(frames - {b""})
    return banks


def count_stage(path):
    layers = read_json(path, "layers.json")
    c = collections.Counter(rooms=len(read_json(path, "rooms.json")))
    blocks, seen = set(), set()
    for entry in layers:
        for which in ("fg", "bg"):
            layer = (entry or {}).get(which)
            if not layer:
                continue
            c[which + "_layers"] += 1
            if which == "bg":
                c["scroll_%d" % layer["scrollMode"]] += 1
            if layer["data"] in seen:
                continue
            seen.add(layer["data"])
            tiledef = read_json(path, layer["tiledef"])
            index, page, clut, col = (
                read(path, tiledef[k])
                for k in ("tiles", "pages", "cluts", "collisions")
            )
            data = read(path, layer["data"])
            tiles = struct.unpack("<%dH" % (len(data) // 2), data)
            c[which + "_tiles"] += sum(t != 0 for t in tiles)
            for t in set(tiles) - {0}:
                if t < min(len(index), len(page), len(clut)):
                    blocks.add((page[t], index[t], clut[t]))
    c["blocks"] = len(blocks)
    c["blocks_any_palette"] = len({b[:2] for b in blocks})
    return c


def main():
    total = collections.Counter()
    rows, banks, everything = [], {}, set()
    for path in sorted(glob.glob("assets/st/*") + glob.glob("assets/boss/*")):
        if not os.path.exists(os.path.join(path, "layers.json")):
            continue
        c = count_stage(path)
        kind, name = path.split("/")[1:]
        if name.startswith("te"):
            continue  # test rooms, never seen in the game
        banks[name] = overlay_banks(
            f"disks/us/{kind.upper()}/{name.upper()}/{name.upper()}.BIN"
        )
        for bank in {frozenset(b) for b in banks[name] if b}:
            everything |= bank
            c["banks"] += 1
            c["frames"] += len(bank)
            c["pieces"] += sum(f[0] for f in bank if not f[1] & 0x80)
        total += c
        rows.append((path[7:], c))
    keys = (
        "rooms",
        "fg_layers",
        "bg_layers",
        "fg_tiles",
        "bg_tiles",
        "blocks",
        "blocks_any_palette",
        "banks",
        "frames",
        "pieces",
    )
    print(" " * 12 + " ".join(f"{k[:9]:>9}" for k in keys))
    for name, c in rows + [("TOTAL", total)]:
        print(f"{name:12}" + " ".join(f"{c[k]:9}" for k in keys))
    print("frames that are not repeated in another stage:", len(everything))
    print(
        "background scroll:", {k: v for k, v in total.items() if "scroll" in k}
    )

    weapons = [
        frames_of(read_json(p)) for p in glob.glob("assets/weapon/*.json")
    ]
    print(
        "weapons:", len(weapons), "banks,", sum(w[0] for w in weapons), "frames"
    )
    arc = read("disks/us/BIN/ARC_F.BIN")
    base = 0x8013C000
    for name, start in ("Alucard", 0x20), (
        "bat",
        struct.unpack_from("<I", arc, 4)[0] - base,
    ):
        sheet = []
        while True:
            p = struct.unpack_from("<I", arc, start + 4 * len(sheet))[0] - base
            if not 0 <= p < len(arc) or len(sheet) == 256:
                break
            sheet.append((p, arc[p] * arc[p + 1]))
        drawn = {s for s in sheet if s[1] > 16}
        print(
            f"{name}: {len(sheet)} entries, {len(drawn)} drawings, "
            f"{sum(s[1] for s in drawn)} pixels"
        )

    enemies = collections.defaultdict(set)
    for path in sys.argv[1:]:
        scene = read_json(path, "scene.json")
        for e in scene["entities"]:
            if e["role"] == "enemy" and e["animSet"] & 0x8000:
                enemies[e["enemyName"]].add(
                    (scene["stageName"].lower(), e["animSet"] & 0x7FFF)
                )
    sizes = collections.Counter()
    for name, where in enemies.items():
        sizes[name] = max(
            len(banks[stage][bank]) if bank < len(banks.get(stage, ())) else 0
            for stage, bank in where
        )
    print(len(sizes), "enemies seen, by frames in their bank:")
    print("  " + ", ".join(f"{name} {n}" for name, n in sizes.most_common()))


if __name__ == "__main__":
    main()
