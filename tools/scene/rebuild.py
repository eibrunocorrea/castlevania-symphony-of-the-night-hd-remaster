#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Draws the picture of a frame again, out of nothing but what SOTN_SCENE saved
(see src/pc/scene.c), and tells how much of it matches what the game drew.

  rebuild.py <scene dir>...     writes rebuilt.png and compare.png in each one

It is the proof that the portrait has everything a renderer needs. It is slow
and simple on purpose: it doubles as the reference of what the fields mean.
"""

import json
import os
import sys

import numpy as np
from PIL import Image

DITHER = np.array(
    [[-4, 0, -3, 1], [2, -2, 3, -1], [-3, 1, -4, 0], [3, -1, 2, -2]], float
)
# how to split a quad in triangles
TRIANGLES = {"quad": ((0, 1, 2), (1, 3, 2)), "tri": ((0, 1, 2),)}


class Scene:
    def __init__(self, path):
        self.path = path
        with open(os.path.join(path, "scene.json")) as f:
            self.data = json.load(f)
        vram = np.array(Image.open(os.path.join(path, "vram.png")))
        # what gets drawn, 5 bits per channel, plus bit 15 on its own
        words = vram[:, 0::2].astype(int) | vram[:, 1::2].astype(int) << 8
        self.rgb = np.stack([words >> s & 31 for s in (0, 5, 10)], -1)
        self.stp = words >> 15
        self.drawn = np.zeros(words.shape, bool)  # by this very frame
        self.pages = {}
        self.offscreen = 0

    def texels(self, name, u, v):
        """color, is it opaque or not, is bit 15 on"""
        tpage, clut = (int(x, 16) for x in name.split("-"))
        left, top = (tpage & 15) * 64, (tpage & 16) * 16
        depth = tpage >> 7 & 3
        width = 64 << min(depth, 2)
        if self.drawn[top : top + 256, left : left + width].any():
            return self.live_texels(left, top, depth, clut, u, v)
        if name not in self.pages:
            image = Image.open(os.path.join(self.path, "tex", name + ".png"))
            self.pages[name] = np.array(image.convert("RGBA"))
        texel = self.pages[name][v, u]
        return (
            texel[..., :3].astype(int) >> 3,
            texel[..., 3] > 0,
            texel[..., 3] == 254,
        )

    def live_texels(self, left, top, depth, clut, u, v):
        """the texture was painted a moment ago, by figures of this frame"""
        self.offscreen += 1
        words = (self.rgb << (0, 5, 10)).sum(-1) | self.stp << 15
        if depth >= 2:
            c = words[top + v, (left + u) & 1023]
        else:
            per, bits = (4, 4) if depth == 0 else (2, 8)
            c = words[top + v, (left + u // per) & 1023]
            c = c >> u % per * bits & (1 << bits) - 1
            c = words[clut >> 6 & 511, ((clut & 63) * 16 + c) & 1023]
        return (
            np.stack([c >> s & 31 for s in (0, 5, 10)], -1),
            c != 0,
            c >> 15 > 0,
        )

    def paint(self, fig, x, y, rgb, uv):
        """x, y: VRAM pixels. rgb: 0 to 255, uv: texels, both per pixel"""
        if not len(x):
            return
        if uv is None:
            color, visible = rgb, np.ones(len(x), bool)
            blend = np.full(len(x), "blend" in fig)
        else:
            u, v = np.clip(np.floor(uv + 1 / 512), 0, 255).astype(int).T
            if "window" in fig:
                w = fig["window"]
                u, v = u & w[0] | w[2], v & w[1] | w[3]
            texel, visible, bit15 = self.texels(fig["tex"], u, v)
            tint = np.floor(rgb + 0.5) if fig["shaded"] else 128
            color = np.minimum(texel * tint / 16, 255)
            blend = bit15 & ("blend" in fig)
        if fig.get("dither"):
            color = color + DITHER[y & 3, x & 3][:, None]
        color = np.clip(np.floor(color / 8), 0, 31)
        under = self.rgb[y, x]
        if "blend" in fig:
            mixed = (
                lambda: (under + color) / 2,
                lambda: under + color,
                lambda: under - color,
                lambda: under + color / 4,
            )[fig["blend"]]()
            mixed = np.clip(np.floor(mixed + 0.5), 0, 31)
            color = np.where(blend[:, None], mixed, color)
        x, y = x[visible], y[visible]
        self.rgb[y, x] = color[visible]
        # adding and subtracting leave bit 15 as it was
        keep = blend[visible] & (fig.get("blend", 0) > 0)
        self.stp[y, x] = np.where(keep, self.stp[y, x], 1)
        self.drawn[y, x] = True

    def inside(self, target, x0, y0, x1, y1):
        """pixels of the rectangle that are not clipped"""
        cx, cy, cw, ch = target["clip"]
        x = np.arange(max(x0, cx), min(x1, cx + cw))
        y = np.arange(max(y0, cy), min(y1, cy + ch))
        x, y = np.meshgrid(x, y)
        return x.ravel(), y.ravel()

    def draw(self, fig):
        target = self.data["targets"][fig.get("target", 0)]
        shape = fig["shape"]
        xy = np.array(fig["xy"])
        rgb = np.array(fig["rgb"], float)
        if shape == "fill":
            (x0, y0), (x1, y1) = xy[0], xy[3]
            self.rgb[y0:y1, x0:x1] = rgb[0] // 8
            self.stp[y0:y1, x0:x1] = 0
            self.drawn[y0:y1, x0:x1] = True
            return
        xy = xy + target["offset"]
        uv = np.array(fig["uv"], float) if "tex" in fig else None
        if shape == "rect":
            x, y = self.inside(target, *xy[0], *xy[3])
            if uv is not None:
                uv = np.stack([x, y], -1) - xy[0] + uv[0]
            self.paint(fig, x, y, np.repeat(rgb[:1], len(x), 0), uv)
            return
        if shape == "line":
            # one pixel thick, along the longest side
            dx, dy = xy[1] - xy[0]
            wide = abs(dx) >= abs(dy)
            along = (
                (1 if dx >= 0 else -1, 0) if wide else (0, 1 if dy >= 0 else -1)
            )
            thick = (0, 1) if wide else (1, 0)
            end = xy[1] + along
            xy = np.array([xy[0], end, end + thick, xy[0] + thick])
            for tri in ([0, 1, 2], [0, 2, 3]):
                self.triangle(
                    fig, target, xy, rgb[[0, 1, 1, 0]], None, tri, 0.5
                )
            return
        for tri in TRIANGLES[shape]:
            self.triangle(fig, target, xy, rgb, uv, list(tri))

    def triangle(self, fig, target, xy, rgb, uv, tri, center=0):
        a, b, c = xy[tri]
        area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if not area:
            return
        if area < 0:
            tri = [tri[0], tri[2], tri[1]]
            a, b, c = xy[tri]
            area = -area
        low, high = xy[tri].min(0), xy[tri].max(0)
        x, y = self.inside(target, *low, *(high + 1))
        ok = np.ones(len(x), bool)
        weights = []
        for p, q in ((b, c), (c, a), (a, b)):
            dx, dy = q - p
            w = dx * (y + center - p[1]) - dy * (x + center - p[0])
            # pixels right on the edge belong to the shape below or to its right
            ok &= (w > 0) | (w == 0) & ((dy < 0) | (dy == 0) & (dx > 0))
            weights.append(w)
        weights = np.stack(weights, -1)[ok] / area
        self.paint(
            fig,
            x[ok],
            y[ok],
            weights @ rgb[tri],
            None if uv is None else weights @ uv[tri],
        )

    def rebuild(self):
        x, y, w, h = self.data["targets"][0]["clip"]
        area = np.s_[y : y + h, x : x + w]
        self.rgb[area] = np.array(self.data["background"]) // 8
        self.stp[area] = 0
        for fig in self.data["figures"]:
            self.draw(fig)
        return self.rgb[area]


def wrong_blocks(data):
    """a 3D renderer takes the blocks from the layers, which have the whole room
    and not just the screen: do they say the same as what got drawn?"""
    width, height = 256, 224
    count = 0
    for layer in data["layers"]:
        drawn = {
            (*f["xy"][0], f["tex"], *f["uv"][0])
            for f in data["figures"]
            if f["owner"] == "layer" and f["of"] == layer["index"]
        }
        if not drawn:
            continue  # hidden for this frame
        expected = set()
        w, h = layer["w"], layer["h"]
        repeat = 16 if layer["wrap"] else 0
        for y in range(-(layer["scroll"][1] % 16), height, 16):
            for x in range(-(layer["scroll"][0] % 16), width, 16):
                tx, ty = (
                    (a + b) // 16 for a, b in zip((x, y), layer["scroll"])
                )
                if repeat:
                    tx, ty = tx % repeat, ty % repeat
                if 0 <= tx < w and 0 <= ty < h:
                    tile = layer["tiles"][ty * w + tx]
                    if tile:
                        t = layer["tileset"][str(tile)]
                        at = [a + b for a, b in zip((x, y), data["shake"])]
                        expected.add((*at, t["tex"], t["u"], t["v"]))
        on_screen = lambda s: {b for b in s if b[0] < width and b[1] < height}
        count += len(on_screen(drawn) ^ on_screen(expected))
    return count


def to_image(rgb5):
    rgb5 = rgb5.astype(np.uint8)
    return rgb5 << 3 | rgb5 >> 2


def main():
    totals = []
    for path in sys.argv[1:]:
        scene = Scene(path)
        mine = scene.rebuild()
        photo = np.array(Image.open(os.path.join(path, "photo.png"))) >> 3
        far = np.abs(mine.astype(int) - photo).max(-1)
        exact, near = (far == 0).mean() * 100, (far <= 1).mean() * 100
        Image.fromarray(to_image(mine)).save(os.path.join(path, "rebuilt.png"))
        red = np.zeros_like(mine, np.uint8)
        red[far == 1] = (60, 60, 60)
        red[far > 1] = (255, 0, 0)
        side = np.concatenate([to_image(photo), to_image(mine), red], 1)
        Image.fromarray(side).save(os.path.join(path, "compare.png"))
        totals.append((exact, near))
        figs = scene.data["figures"]
        unowned = sum(f["owner"] == "none" for f in figs)
        print(
            f"{os.path.basename(os.path.normpath(path)):40} exact {exact:6.2f}%  "
            f"within a level {near:6.2f}%  {len(figs)} figures, "
            f"{unowned} with no owner, {scene.data['unknown']} unknown, "
            f"{scene.offscreen} from offscreen, "
            f"{wrong_blocks(scene.data)} wrong blocks"
        )
    if len(totals) > 1:
        exact, near = np.mean(totals, 0)
        print(
            f"{'average of ' + str(len(totals)):40} exact {exact:6.2f}%  "
            f"within a level {near:6.2f}%"
        )


if __name__ == "__main__":
    main()
