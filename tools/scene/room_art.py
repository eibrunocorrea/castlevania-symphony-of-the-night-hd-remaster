#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Takes a whole room out of what SOTN_SCENE saved (see src/pc/scene.c).

  room_art.py <scene dir> <output dir> [--scale 4]
  room_art.py <scene dir> <output dir> --painting new.png 224 455 [--drop 5]

The second one puts a single picture, as high as the room, from the column 224 to
455 columns after it, instead of the walls and the blocks: the original tiles
stay around it. --drop is how many pixels lower those who walk there are drawn.

Writes, in the output directory:
  room.json, fundo.png, parede.png, chao.png, frente.png
        a folder of new art (see src/pc/roomart.c) made of the original one,
        with every pixel repeated: the place to start from. Only the pictures
        that the room needs:
          fundo   backgrounds that move at another pace than the room
          parede  what has no collision, behind Alucard
          chao    blocks that can be stepped on or bumped into
          frente  what has no collision and covers Alucard
  original/*.png
        the same pictures as they were, at 1x
  original/tudo.png
        all of them together, as in the game from end to end
  original/colisao.png
        white is solid, with the slopes. Yellow hurts, blue is water
  original/guia.png
        tudo.png with the outline of the collision on top, and a frame around
        what covers Alucard

Save the scene when the room is lit as the art should be: from there on the
game makes it brighter or darker by itself.
"""

import argparse
import json
import os

import numpy as np
from PIL import Image

TILE = 16
PLAYER_ORDER = 148
EFFECT_SOLID, EFFECT_WATER, EFFECT_HURT = 1, 8, 32


def expand(five_bits):
    """as the port shows the colors of the PS1"""
    return np.floor(five_bits.astype(int) * 255 / 31 + 0.5).astype(np.uint8)


class Room:
    def __init__(self, path):
        self.path = path
        with open(os.path.join(path, "scene.json")) as f:
            self.data = json.load(f)
        self.pages = {}

    def page(self, name):
        """RGBA picture of a page, and the colors of its palette"""
        if name not in self.pages:
            image = Image.open(os.path.join(self.path, "tex", name + ".png"))
            rgba = np.array(image.convert("RGBA"))
            rgba[..., :3] = expand(rgba[..., :3] >> 3)
            rgba[..., 3] = np.where(rgba[..., 3] > 0, 255, 0)
            rgba[rgba[..., 3] == 0] = 0
            palette = np.array(image.getpalette() or [0] * 48)
            self.pages[name] = rgba, palette[:48].reshape(-1, 3) >> 3
        return self.pages[name]

    def picture(self, layer, keep):
        """the tiles that keep(index) wants, and how deep they are"""
        w, h = layer["w"], layer["h"]
        out = np.zeros((h * TILE, w * TILE, 4), np.uint8)
        order = 0
        for i, tile in enumerate(layer["tiles"]):
            if not tile or not keep(i):
                continue
            t = layer["tileset"][str(tile)]
            x, y = i % w * TILE, i // w * TILE
            out[y : y + TILE, x : x + TILE] = self.page(t["tex"])[0][
                t["v"] : t["v"] + TILE, t["u"] : t["u"] + TILE
            ]
            order = max(order, t["order"])
        return out, order

    def light(self, layer):
        """sum of the 16 colors of each palette, as roomart.c does"""
        out = {}
        for t in layer["tileset"].values():
            colors = self.page(t["tex"])[1]
            out[str(t["pal"])] = [int(c) for c in colors.sum(0)]
        return out

    def collision(self):
        """for every pixel: is it solid, and the type of its tile"""
        c = self.data["collision"]
        w, h = c["w"], c["h"]
        types = np.array(c["types"]).reshape(h, w)
        solid = ((types & 0x80) == 0) & ((types & EFFECT_SOLID) != 0)
        solid = solid.repeat(TILE, 0).repeat(TILE, 1)
        for i, rows in c["slopes"].items():
            x, y = int(i) % w * TILE, int(i) // w * TILE
            bits = [[row >> (15 - k) & 1 for k in range(TILE)] for row in rows]
            solid[y : y + TILE, x : x + TILE] = np.array(bits, bool)
        return solid, types.repeat(TILE, 0).repeat(TILE, 1)


def over(below, above):
    return np.where(above[..., 3:] > 0, above, below)


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter
    )
    parser.add_argument("scene")
    parser.add_argument("output")
    parser.add_argument("--scale", type=int, default=4)
    parser.add_argument("--painting", nargs=3, metavar=("PNG", "X", "W"))
    parser.add_argument("--drop", type=int, default=0)
    args = parser.parse_args()
    room = Room(args.scene)
    data = room.data
    original = os.path.join(args.output, "original")
    os.makedirs(original, exist_ok=True)
    main_layer = data["layers"][0]
    size = [main_layer["w"] * TILE, main_layer["h"] * TILE]

    slopes = data["collision"]["slopes"]
    types = data["collision"]["types"]

    def is_solid(i):
        return str(i) in slopes or bool(types[i] & EFFECT_SOLID)

    covers = main_layer["order"] > PLAYER_ORDER
    pieces, layers = [], {}
    everything = np.zeros((size[1], size[0], 4), np.uint8)
    everything[..., 3] = 255
    front = np.zeros(everything.shape[:2], bool)
    names = {}

    def add(name, layer, picture, order):
        nonlocal everything, front
        if not picture[..., 3].any():
            return
        names[name] = names.get(name, 0) + 1
        file = name + (str(names[name]) if names[name] > 1 else "") + ".png"
        Image.fromarray(picture).save(os.path.join(original, file))
        big = picture.repeat(args.scale, 0).repeat(args.scale, 1)
        Image.fromarray(big).save(os.path.join(args.output, file))
        repeats = layer["wrap"]
        pieces.append(
            {
                "file": file,
                "layer": layer["index"],
                "x": 0,
                "y": 0,
                "scale": args.scale,
                "order": order,
                "filter": "pixel",
                "wrap": repeats,
            }
        )
        # one that stands still is seen from any place of the room
        h, w = everything.shape[:2]
        rows, columns = np.arange(h), np.arange(w)
        if name == "fundo":
            rows, columns = rows % picture.shape[0], columns % picture.shape[1]
        whole = np.zeros((h, w, 4), np.uint8)
        fits = (rows < picture.shape[0])[:, None] & (columns < picture.shape[1])
        whole[fits] = picture[
            rows.clip(max=picture.shape[0] - 1)[:, None],
            columns.clip(max=picture.shape[1] - 1),
        ][fits]
        everything = over(everything, whole)
        if name == "frente":
            front = whole[..., 3] > 0

    for layer in data["layers"][1:]:
        if layer["blend"]:
            print(f"layer {layer['index']} is semi transparent: left as it is")
            continue
        with_room = layer["parallax"] == [1, 1]
        picture, order = room.picture(layer, lambda i: True)
        add("parede" if with_room else "fundo", layer, picture, order)
    # first the walls: the blocks go over them at the same depth
    deepest = 0
    for name, keep in (
        ("frente" if covers else "parede", lambda i: not is_solid(i)),
        ("chao", is_solid),
    ):
        picture, order = room.picture(main_layer, keep)
        deepest = max(deepest, order)
        add(name, main_layer, picture, order)
    for piece in pieces:
        if piece["layer"] == 0:
            piece["order"] = deepest
    actors = {}
    if args.painting:
        for piece in pieces:
            os.remove(os.path.join(args.output, piece["file"]))
        file, x, w = (
            args.painting[0],
            int(args.painting[1]),
            int(args.painting[2]),
        )
        # whatever it is in spite of its name, the game wants a PNG
        name = os.path.splitext(os.path.basename(file))[0] + ".png"
        Image.open(file).save(os.path.join(args.output, name), "PNG")
        pieces = [
            {
                "file": name,
                "layer": 0,
                "x": x,
                "y": 0,
                "w": w,
                "h": size[1],
                "order": deepest,
                "light": "room",
            }
        ]
        actors = {"x": x, "w": w, "dy": args.drop, "shadow": 0.6}
    for layer in data["layers"]:
        if any(p["layer"] == layer["index"] for p in pieces):
            layers[str(layer["index"])] = {
                "w": layer["w"],
                "h": layer["h"],
                "tiles": layer["tiles"],
                "light": room.light(layer),
            }

    solid, kinds = room.collision()
    picture = np.zeros((*solid.shape, 3), np.uint8)
    picture[(kinds & 0x80 == 0) & (kinds & EFFECT_WATER != 0)] = (40, 90, 255)
    picture[solid] = 255
    picture[(kinds & 0x80 == 0) & (kinds & EFFECT_HURT != 0)] = (255, 220, 0)
    Image.fromarray(picture).save(os.path.join(original, "colisao.png"))
    Image.fromarray(everything).save(os.path.join(original, "tudo.png"))

    def outline(mask):
        edge = np.zeros(mask.shape, bool)
        edge[1:] |= mask[1:] != mask[:-1]
        edge[:, 1:] |= mask[:, 1:] != mask[:, :-1]
        return edge

    guide = everything[..., :3].copy()
    guide[outline(front)] = (0, 255, 255)
    guide[outline(solid)] = (255, 0, 255)
    Image.fromarray(guide).save(os.path.join(original, "guia.png"))

    with open(os.path.join(args.output, "room.json"), "w") as f:
        json.dump(
            {
                "version": 1,
                "stage": data["stageName"],
                "room": data["room"]["map"],
                "size": size,
                "actors": actors,
                "pieces": pieces,
                "layers": layers,
            },
            f,
            separators=(",", ":"),
        )
    print(f"{data['stageName']} {data['room']['map']}, {size[0]}x{size[1]}:")
    for p in pieces:
        print(f"  {p['file']:12} layer {p['layer']} order {p['order']}")


if __name__ == "__main__":
    main()
