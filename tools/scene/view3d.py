# SPDX-License-Identifier: AGPL-3.0-or-later
"""First look at a room in 3D, built by itself out of what SOTN_SCENE saved.

  blender -b -P tools/scene/view3d.py -- <scene dir> <output prefix> [views]

Blocks with collision get a volume, the rest of the layers become planes at
their own depth, sprites become cards. All with the original art: it is a proof
that the data is enough, not a proposal of how it should look.

One unit is a tile of 16 pixels. X goes right, Y goes into the screen, Z up.
"""

import json
import math
import os
import sys

import bpy
import numpy as np

TILE = 16
PLAYER_ORDER = 148  # where Alucard is in the ordering table
HALF_DEPTH = 3.0  # the solid blocks go from -3 to 3
CAMERA = 17.0  # from the lens to the plane where the action is
VIEWS = ("frente", "lado", "alto")

path, out = sys.argv[sys.argv.index("--") + 1 :][:2]
views = sys.argv[sys.argv.index("--") + 3 :] or VIEWS
with open(os.path.join(path, "scene.json")) as f:
    scene = json.load(f)
room = scene["layers"][0]
roomH = room["h"]
camX, camY = scene["camera"]
clipW, clipH = scene["targets"][0]["clip"][2:]
# the middle of what the game was showing
middle = ((camX + clipW / 2) / TILE, roomH - (camY + clipH / 2) / TILE)


def load(name):
    image = bpy.data.images.load(os.path.join(path, "tex", name + ".png"))
    image.alpha_mode = "CHANNEL_PACKED"
    return image


def cached(f):
    known = {}
    return lambda *a: known[a] if a in known else known.setdefault(a, f(*a))


load = cached(load)


@cached
def pixels(name):
    image = load(name)
    p = np.empty(256 * 256 * 4, np.float32)
    image.pixels.foreach_get(p)
    return p.reshape(256, 256, 4)[::-1]


def layer_image(layer):
    """the whole layer in one picture"""
    w, h = layer["w"], layer["h"]
    picture = np.zeros((h * TILE, w * TILE, 4), np.float32)
    for i, tile in enumerate(layer["tiles"]):
        if not tile:
            continue
        t = layer["tileset"][str(tile)]
        x, y = i % w * TILE, i // w * TILE
        picture[y : y + TILE, x : x + TILE] = pixels(t["tex"])[
            t["v"] : t["v"] + TILE, t["u"] : t["u"] + TILE
        ]
    image = bpy.data.images.new(
        f"layer{layer['index']}", w * TILE, h * TILE, alpha=True
    )
    image.alpha_mode = "CHANNEL_PACKED"
    image.pixels.foreach_set(picture[::-1].ravel())
    image.pack()
    return image, picture


@cached
def material(image, blend, glow, name=""):
    """blend: None, or a mode of the PS1. glow: how much light it has itself"""
    m = bpy.data.materials.new(name or image.name)
    m.use_nodes = True
    nodes, link = m.node_tree.nodes, m.node_tree.links.new
    nodes.clear()
    result = nodes.new("ShaderNodeOutputMaterial")
    tint = nodes.new("ShaderNodeVertexColor")
    tint.layer_name = "tint"
    if image:
        tex = nodes.new("ShaderNodeTexImage")
        tex.image = image
        tex.interpolation = "Closest"
        tex.extension = "EXTEND"
        mix = nodes.new("ShaderNodeVectorMath")
        mix.operation = "MULTIPLY"
        link(tex.outputs["Color"], mix.inputs[0])
        link(tint.outputs["Color"], mix.inputs[1])
        color, alpha = mix.outputs[0], tex.outputs["Alpha"]
    else:
        color, alpha = tint.outputs["Color"], None
    clear = nodes.new("ShaderNodeBsdfTransparent")
    light = nodes.new("ShaderNodeEmission")
    link(color, light.inputs["Color"])
    if blend in (1, 3):
        light.inputs["Strength"].default_value = 0.25 if blend == 3 else 1
        solid = nodes.new("ShaderNodeAddShader")
        link(light.outputs[0], solid.inputs[0])
        link(clear.outputs[0], solid.inputs[1])
    else:
        light.inputs["Strength"].default_value = glow
        diffuse = nodes.new("ShaderNodeBsdfDiffuse")
        link(color, diffuse.inputs["Color"])
        solid = nodes.new("ShaderNodeAddShader")
        link(light.outputs[0], solid.inputs[0])
        link(diffuse.outputs[0], solid.inputs[1])
    cover = nodes.new("ShaderNodeMixShader")
    cover.inputs[0].default_value = 1
    if alpha:
        cut = nodes.new("ShaderNodeMath")
        cut.operation = "GREATER_THAN"
        cut.inputs[1].default_value = 0.5
        link(alpha, cut.inputs[0])
        if blend in (0, 2):
            half = nodes.new("ShaderNodeMath")
            half.operation = "MULTIPLY"
            half.inputs[1].default_value = 0.5
            link(cut.outputs[0], half.inputs[0])
            cut = half
        link(cut.outputs[0], cover.inputs[0])
    elif blend in (0, 2):
        cover.inputs[0].default_value = 0.5
    link(clear.outputs[0], cover.inputs[1])
    link(solid.outputs[0], cover.inputs[2])
    link(cover.outputs[0], result.inputs["Surface"])
    return m


class Mesh:
    def __init__(self, name):
        self.name = name
        self.verts, self.faces, self.uvs, self.tints, self.mats = (
            [],
            [],
            [],
            [],
            [],
        )
        self.slots = []

    def add(self, corners, uvs, mat, tint=(1, 1, 1)):
        n = len(self.verts)
        self.verts += corners
        self.faces.append(range(n, n + len(corners)))
        self.uvs += uvs
        tints = tint if isinstance(tint, list) else [tint] * len(corners)
        self.tints += [(*t, 1) for t in tints]
        if mat not in self.slots:
            self.slots.append(mat)
        self.mats.append(self.slots.index(mat))

    def build(self):
        if not self.faces:
            return None
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.verts, [], [list(f) for f in self.faces])
        uv = mesh.uv_layers.new(name="uv")
        uv.data.foreach_set("uv", np.array(self.uvs, np.float32).ravel())
        tint = mesh.color_attributes.new("tint", "FLOAT_COLOR", "CORNER")
        tint.data.foreach_set("color", np.array(self.tints, np.float32).ravel())
        for m in self.slots:
            mesh.materials.append(m)
        mesh.polygons.foreach_set("material_index", self.mats)
        mesh.update()
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        return obj


def solid_profile(index):
    """for every pixel column of a tile, first and last solid row, or None"""
    slope = scene["collision"]["slopes"].get(str(index))
    if slope is None:
        solid = scene["collision"]["types"][index] & 1
        return [(0, TILE)] * TILE if solid else None
    columns = []
    for x in range(TILE):
        rows = [y for y in range(TILE) if slope[y] & 0x8000 >> x]
        columns.append((rows[0], rows[-1] + 1) if rows else None)
    return columns if any(columns) else None


def build_room():
    image, picture = layer_image(room)
    w, h = room["w"], room["h"]
    block = material(image, None, 0.25)
    shown = picture[..., 3] > 0.5
    solid, flat = Mesh("solid"), Mesh("room")
    profiles = [solid_profile(i) for i in range(w * h)]
    full = [p == [(0, TILE)] * TILE for p in profiles]
    # what has no collision hangs on the wall behind, or stands in front when
    # the game draws the whole layer over the player
    front = room["order"] > PLAYER_ORDER
    depth = -HALF_DEPTH - 0.02 if front else HALF_DEPTH

    def uv(px, py):
        return px / (w * TILE), 1 - py / (h * TILE)

    for i, profile in enumerate(profiles):
        tx, ty = i % w, i // w
        x0, y0 = tx * TILE, ty * TILE
        visible = shown[y0 : y0 + TILE, x0 : x0 + TILE].any()
        if not visible:
            continue
        corners = ((0, TILE), (TILE, TILE), (TILE, 0), (0, 0))
        at = lambda px, py, y: (px / TILE, y, h - py / TILE)
        face = [(x0 + a, y0 + b) for a, b in corners]
        if not profile:
            flat.add(
                [at(*p, depth) for p in face], [uv(*p) for p in face], block
            )
            continue
        solid.add(
            [at(*p, -HALF_DEPTH) for p in face], [uv(*p) for p in face], block
        )

        # tops and bottoms, joining columns that go on in a straight line
        def neighbour(dx, dy):
            nx, ny = tx + dx, ty + dy
            return 0 <= nx < w and 0 <= ny < h and full[ny * w + nx]

        first = next(c for c in range(TILE) if profile[c])
        last = next(c for c in reversed(range(TILE)) if profile[c])
        for side, covered in ((0, neighbour(0, -1)), (1, neighbour(0, 1))):
            a, b = profile[first][side], profile[last][side]
            edge = 0 if side == 0 else TILE
            if covered and a == b == edge:
                continue
            # the picture of the tile gets lied down
            solid.add(
                [
                    at(x0 + first, y0 + a, -HALF_DEPTH),
                    at(x0 + last + 1, y0 + b, -HALF_DEPTH),
                    at(x0 + last + 1, y0 + b, HALF_DEPTH),
                    at(x0 + first, y0 + a, HALF_DEPTH),
                ],
                [
                    uv(x0 + c, y0 + d)
                    for c, d in (
                        (first, 0.5),
                        (last + 1, 0.5),
                        (last + 1, 15.5),
                        (first, 15.5),
                    )
                ],
                block,
                (0.8, 0.8, 0.8),
            )
        for column, dx in ((first, -1), (last, 1)):
            if neighbour(dx, 0):
                continue
            px = x0 + column + (dx > 0)
            a, b = profile[column]
            solid.add(
                [
                    at(px, y0 + b, -HALF_DEPTH),
                    at(px, y0 + b, HALF_DEPTH),
                    at(px, y0 + a, HALF_DEPTH),
                    at(px, y0 + a, -HALF_DEPTH),
                ],
                [
                    uv(x0 + c, y0 + d)
                    for c, d in ((0, 15.5), (16, 15.5), (16, 0.5), (0, 0.5))
                ],
                block,
                (0.6, 0.6, 0.6),
            )
    solid.build()
    flat.build()


def build_background(layer):
    """planes that look, from the front, as big as they were"""
    image, _ = layer_image(layer)
    factor = max(layer["parallax"][0], 0.2)
    depth = CAMERA * (1 / factor - 1) + HALF_DEPTH + 0.5
    scale = (CAMERA + depth) / CAMERA
    mesh = Mesh(f"background{layer['index']}")
    w, h = layer["w"], layer["h"]
    # where the picture is when it stands still, or repeats
    copies = range(-3, 4) if layer["wrap"] or w * TILE <= 256 else (0,)
    mat = material(image, None, 0.6)
    scrollX, scrollY = layer["scroll"]
    for copy in copies:
        x0 = copy * w * TILE - scrollX - clipW / 2
        y0 = -scrollY - clipH / 2
        x = [middle[0] + v / TILE * scale for v in (x0, x0 + w * TILE)]
        z = [middle[1] - v / TILE * scale for v in (y0 + h * TILE, y0)]
        mesh.add(
            [
                (x[0], depth, z[0]),
                (x[1], depth, z[0]),
                (x[1], depth, z[1]),
                (x[0], depth, z[1]),
            ],
            [(0, 0), (1, 0), (1, 1), (0, 1)],
            mat,
        )
    mesh.build()


def build_figures():
    """sprites and loose primitives, as cards that stand where they are"""
    roles = {e["slot"]: e for e in scene["entities"]}
    shake = scene["shake"]
    cards = {}
    for n, fig in enumerate(scene["figures"]):
        if fig["owner"] == "layer" or "fixed" in fig or "target" in fig:
            continue
        if fig["shape"] in ("fill", "line"):
            continue
        entity = roles.get(fig["of"]) if fig["owner"] == "entity" else None
        # further than the player: a little; way further: it is the scenery
        order = fig["order"]
        if order < 96:
            depth = HALF_DEPTH + 0.4
        elif order > 160:
            depth = -HALF_DEPTH - 0.1
        else:
            depth = (PLAYER_ORDER - order) * 0.02
        depth -= n * 0.0005
        xy = [
            (
                (x - shake[0] + camX) / TILE,
                depth,
                roomH - (y - shake[1] + camY) / TILE,
            )
            for x, y in fig["xy"]
        ]
        image = load(fig["tex"]) if "tex" in fig else None
        level = 128 if image else 255
        tints = [tuple(min(c / level, 2) for c in rgb) for rgb in fig["rgb"]]
        if image and not fig["shaded"]:
            tints = [(1, 1, 1)] * len(xy)
        uvs = [
            (u / 256, 1 - v / 256) for u, v in fig.get("uv", [(0, 0)] * len(xy))
        ]
        around = (0, 1, 2) if len(xy) == 3 else (2, 3, 1, 0)
        glow = 0.5 if entity and entity["role"] in ("player", "enemy") else 0.7
        mat = material(image, fig.get("blend"), glow, "" if image else "plain")
        name = f"{entity['role']} {entity['name']}" if entity else "loose"
        cards.setdefault(name, Mesh(name)).add(
            [xy[i] for i in around],
            [uvs[i] for i in around],
            mat,
            [tints[i] for i in around],
        )
    for mesh in cards.values():
        mesh.build()


def look(camera, where, at):
    camera.location = where
    direction = bpy.context.scene.cursor.location.copy()
    direction[:] = [b - a for a, b in zip(where, at)]
    camera.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()


def main():
    s = bpy.context.scene
    for obj in list(s.collection.all_objects):
        bpy.data.objects.remove(obj)
    build_room()
    for layer in scene["layers"][1:]:
        build_background(layer)
    build_figures()

    x, z = middle
    lamp = bpy.data.lights.new("lamp", "AREA")
    lamp.energy, lamp.size, lamp.color = 900, 3, (1, 0.86, 0.68)
    lamp = bpy.data.objects.new("lamp", lamp)
    s.collection.objects.link(lamp)
    # in front of the room and under its ceiling, a bit to the left
    look(lamp, (x - 5, -6, z + 2), (x + 1, 2, z - 3))
    world = s.world or bpy.data.worlds.new("world")
    s.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0, 0, 0, 1)

    camera = bpy.data.cameras.new("camera")
    # as wide as the game at the distance where the action is
    camera.angle = 2 * math.atan(clipH / TILE / 2 * 16 / 9 / CAMERA)
    camera.clip_end = 500
    camera = bpy.data.objects.new("camera", camera)
    s.collection.objects.link(camera)
    s.camera = camera
    places = {
        "frente": ((x, -CAMERA, z), (x, 0, z)),
        "lado": ((x - 10, -13, z + 1), (x + 1, 0, z - 1)),
        "alto": ((x + 9, -13, z + 6), (x - 1, 1, z - 2.5)),
    }
    s.render.engine = "CYCLES"
    s.cycles.samples = int(os.environ.get("SAMPLES", 48))
    s.cycles.transparent_max_bounces = 64
    s.cycles.use_denoising = False
    s.view_settings.view_transform = "Standard"
    s.render.resolution_x, s.render.resolution_y = 1280, 720
    s.render.resolution_percentage = int(os.environ.get("PERCENT", 100))
    for view in views:
        look(camera, *places[view])
        s.render.filepath = f"{out}-{view}.png"
        bpy.ops.render.render(write_still=True)
        print("wrote", s.render.filepath)


main()
