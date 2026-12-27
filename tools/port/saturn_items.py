#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Adapted from renanbianchi/sotn-ultimate (AGPL-3.0), modified 2026-12-27: how the
# numbers of the Saturn are translated, by votes, is after gen_saturn_items.py.
"""What only the Saturn has to hold and to wear, out of its disc, for the port.

    python3 tools/port/saturn_items.py disks assets out

disks has saturn/ and us/, assets is what `make extract_assets` leaves. Writes
in out, that is never committed:
  items.h         records for the tables of equipment, in the order of
                  src/pc/exclusivos/exclusivos.h, and what they look like
  w_060_data.h    sprites, hitboxes and moves of each weapon, and so on to 063
  f_060.bin       its pictures, 256x128, as the PS1 has them in WEAPON0.BIN
Only the standard library, since the build runs it.

The Saturn shows 320 dots where the PS1 shows 256, so the pictures lose one
column in five. Which one depends on where the piece is, as if the whole sprite
was made smaller at once.
"""

import collections
import json
import struct
import sys
from pathlib import Path

FIELDS = (
    "attack defense element itemCategory weaponId palette unk11 playerAnim "
    "unk13 unk14 lockDuration chainLimit unk17 specialMove isConsumable "
    "enemyInvincibilityFrames unk1B comboSub comboMain mpUsage stunFrames "
    "hitType hitEffect icon iconPalette criticalRate"
).split()
EQUIP = "hhH14BII7H"
WORN = "hh4B7H"
PS1_HANDS, PS1_RECORDS = 169, 217
GAME, ZERO, ARMS = 0x06066000, 0x06004080, 0x060D6000

# number on the disc, name, what the menu says of it. See also
# Exclusivos_GetFullName, for the two that are longer than the menu
HANDS = (
    (70, "Smelly rice", "Long past its date"),
    (71, "Delicious meal", "The best of the table"),
    (169, "Pencil board", "Takes you to the library"),
    (172, "Alucard spear", "A spear of dark memories"),
    (173, "Woodland shld", "The forest lives in it"),
    (174, "Astral dagger", "It finds its own way"),
    (175, "Dbl blade axe", "One edge for each side"),
)
SPECIALS = (224, 225, 226, 227)
PORT_SPECIALS = 224  # where they go there, see exclusivos.h
BODY = (
    (52, "Rainbow mantle", "Its color never rests"),
    (53, "Glaring cloth", "A light that cuts the dark"),
    (76, "Lyrics card", "The words of a nocturne"),
)
SHOES = (275, 281)  # icon and palette of the relic
NEW_ICON = 0x200  # number of the first of the icons in items.h
FOOD_BANK = 0x06047414  # one that every stage brings
FOOD = ((41, 16), (42, 17))  # picture and palette of the two new ones
FOOD_COLOR = 22  # the palette of the weapon 21 that nothing has
STAGE = 0x060DC000

# Alucard's moves have other numbers on the Saturn, and so do a few things that
# the records name. The items that both consoles have say which is which.
TRANSLATED = ("weaponId", "unk13", "playerAnim")
NEW_MOVE = {224: 247}  # the longer swing of the spear, see d_E294.c

# frames: a weapon of the PS1 with the same poses, that says which of them go
# in front of Alucard. moves: where its table is, and how many. light: palettes
# that add to what is behind. pictures: that the code draws by itself.
WEAPONS = {
    60: {"frames": "w_051_1", "moves": (0x060D6A50, 3), "light": (1, 2)},
    61: {"frames": "w_008_1", "pictures": (3, 10, 11, 12, 13, 14, 15)},
    62: {"frames": "w_032_1", "moves": (0x060D6A80, 2), "pictures": (3,)},
    63: {"frames": "w_051_1", "moves": (0x060D6580, 1), "light": (1,)},
}
PALETTES, HALF = 24, 128  # N_WEAPON_PAL; the page is two halves of 128x128


class Tables:
    def __init__(self, disks):
        self.game = (disks / "saturn/GAME.PRG").read_bytes()
        self.dra = (disks / "us/DRA.BIN").read_bytes()

    def saturn(self, n):
        return dict(zip(FIELDS, struct.unpack_from(
            ">" + EQUIP, self.game, 0x0607C250 - GAME + n * 0x34 + 8)))

    def ps1(self, n):
        return dict(zip(FIELDS, struct.unpack_from(
            "<" + EQUIP, self.dra, 0x4B04 + n * 0x34 + 8)))

    def worn(self, n):
        return struct.unpack_from(
            ">" + WORN, self.game, 0x0607F0A0 - GAME + n * 0x20 + 8)

    def votes(self):
        votes = collections.defaultdict(collections.Counter)
        new = [n for n, *_ in HANDS]
        same = [n for n in range(176) if n not in new] + list(range(176, 224))
        assert len(same) == PS1_RECORDS
        for i, n in enumerate(same):
            a, b = self.saturn(n), self.ps1(i)
            for key in TRANSLATED:
                votes[key, a["itemCategory"], a[key]][b[key]] += 1
                votes[key, None, a[key]][b[key]] += 1
        return votes


def text(s):
    assert len(s) <= 14, s
    return f'_S("{s}")'


def translate(votes, record, key):
    value = record[key]
    if key == "weaponId" and value in WEAPONS:
        return value
    if key == "playerAnim" and value in NEW_MOVE:
        return NEW_MOVE[value]
    found = (votes.get((key, record["itemCategory"], value)) or
             votes.get((key, None, value)))
    if not found and key == "unk13":
        return value  # nearly all of these have the same number
    assert found, f"{key} {value} has nothing like it on the PS1"
    return found.most_common(1)[0][0]


def array(values, form="0x{:04X}"):
    return "{" + ", ".join(form.format(v) for v in values) + "}"


def write_items(disks, out):
    t = Tables(disks)
    votes = t.votes()
    looks = (disks / "saturn/ALUCARD.CHR").read_bytes()
    icons, lines = [], ["// Out of the disc of the Saturn. Do not commit.\n"]

    def icon(number, palette):
        icons.append((number, palette))
        return NEW_ICON + len(icons) - 1

    lines.append("#ifdef EXCLUSIVOS_HANDS\n")
    for n, name, says in HANDS + tuple((n, "", "") for n in SPECIALS):
        r = t.saturn(n)
        for key in TRANSLATED:
            r[key] = translate(votes, r, key)
        for key in ("unk17", "specialMove"):
            assert not r[key] or r[key] in SPECIALS
            if r[key]:
                r[key] += PORT_SPECIALS - SPECIALS[0]
        if name:
            r["icon"] = r["iconPalette"] = icon(r["icon"], r["iconPalette"])
        if n in (70, 71):  # the pictures of the food go after the others
            r["unk14"] = n - 70 + 42
        lines.append(f'{{{text(name)}, "{says}", '
                     f'{", ".join(str(r[k]) for k in FIELDS)}}},\n')
    lines.append("#endif\n#ifdef EXCLUSIVOS_BODY\n")
    for n, name, says in BODY:
        *r, picture, palette, kind = t.worn(n)
        i = icon(picture, palette)
        lines.append(f'{{{text(name)}, "{says}", {r[0]}, {r[1]}, '
                     f"{array(r[2:6], '{}')}, "
                     f"{', '.join(map(str, r[6:]))}, {i}, {i}, {kind}}},\n")
    icon(*SHOES)
    lines.append("#endif\n#ifdef EXCLUSIVOS_ICONS\n")
    lines.append(f"static const u8 g_NewIcons[{len(icons)}][128] = {{\n")
    for number, _ in icons:
        data = looks[0x20000 + number * 128:][:128]
        lines.append("    " + array((b >> 4 | (b & 15) << 4 for b in data),
                                    "{}") + ",\n")
    lines.append("};\n")
    lines.append(f"static const u16 g_NewIconColors[{len(icons)}][16] = {{\n")
    for _, palette in icons:
        colors = struct.unpack_from(">16H", looks, 0x2A000 + palette * 32)
        lines.append("    " + array(clean(colors, False)) + ",\n")
    lines.append("};\n#endif\n#ifdef EXCLUSIVOS_FOOD\n")
    write_food(disks, lines)
    lines.append("#endif\n")
    (out / "items.h").write_text("".join(lines))


def write_food(disks, lines):
    """What is eaten: on the right side of the page of the weapon 21, that is
    empty, one next to the other."""
    parts = [(STAGE, (disks / "saturn/STAGE_15.PRG").read_bytes()),
             (ZERO, (disks / "saturn/0.BIN").read_bytes()),
             (GAME, (disks / "saturn/GAME.PRG").read_bytes())]
    looks = (disks / "saturn/STAGE_15.CHR").read_bytes()

    def get(form, address):
        for base, data in parts:
            if base <= address < base + len(data):
                return struct.unpack_from(form, data, address - base)
        return None

    seen, at, bank = {}, 0, get(">I", STAGE + 4)[0]
    while True:
        one = get(">I", bank)[0]
        images = get(">I", one) if get(">I", one) else None
        if not images:
            sys.exit("the food is not where it should be")
        if images[0] not in seen:
            seen[images[0]] = []
            while True:
                w, h = get(">BB", images[0] + 4 * len(seen[images[0]]))
                if not w or not h:
                    break
                seen[images[0]].append((w * 2, h * 2, at))
                at += (w * h * 2 + 31) // 32 * 32
        if one == FOOD_BANK:
            break
        bank += 4
    palettes, x = get(">I", one + 4)[0], 0
    rows, poses, colors = [bytearray(64) for _ in range(32)], [], []
    for i, (image, palette) in enumerate(FOOD):
        w, h, start = seen[images[0]][image]
        data = looks[start:start + w * h // 2]
        dots = [v for b in data for v in (b >> 4, b & 15)]
        small = round(w * 0.8)
        for r in range(h):
            for c in range(small):
                rows[r][x + c] = dots[r * w + int((c + 0.5) * 1.25)]
        poses.append([1, 0, -small // 2, -h // 2, small, h, FOOD_COLOR + i, 1,
                      x, 0, x + small, h, 0])
        colors.append(clean(get(">16H", palettes + 2 + 32 * palette), False))
        x += (small + 3) // 4 * 4
    lines.append(f"static s16 g_NewFood[2][13] = {{\n")
    lines += [f"    {array(p, '{}')},\n" for p in poses]
    lines.append("};\nstatic u16 g_NewFoodColors[2][16] = {\n")
    lines += [f"    {array(c)},\n" for c in colors]
    lines.append("};\nstatic const u8 g_NewFoodDots[32][32] = {\n")
    lines += ["    " + array((r[c] | r[c + 1] << 4 for c in range(0, 64, 2)),
                             "{}") + ",\n" for r in rows]
    lines.append("};\n")


def clean(colors, light):
    """The first is nothing, black is not, and only light has the STP bit."""
    return [0] + [(c & 0x7FFF | 0x8000 if c & 0x7FFF else 0) if light
                  else c & 0x7FFF or 0x8000 for c in colors[1:]]


class Weapon:
    def __init__(self, disks, number):
        self.program = (disks / "saturn/WEAPON0.PRG").read_bytes()[
            number * 0x3000:][:0x3000]
        self.pictures = (disks / "saturn/WEAPON0.CHR").read_bytes()[
            number * 0x4000:][:0x4000]
        self.bank = self.get(">I", self.get(">I", ARMS + 0x40)[0])[0]
        images, self.palettes = self.get(">II", self.bank)
        self.images, at = [], 0
        while True:
            w, h = self.get(">BB", images + 4 * len(self.images))
            if not w or not h:
                break
            self.images.append((w * 2, h * 2, at))
            at += (w * h * 2 + 31) // 32 * 32
        # the list of poses ends where the bank starts
        first = self.bank
        while self.is_pose(first - 4):
            first -= 4
        self.poses = [self.pose(first + 4 * i)
                      for i in range((self.bank - first) // 4)]

    def get(self, form, address):
        return struct.unpack_from(form, self.program, address - ARMS)

    def has(self, address):
        return ARMS <= address < ARMS + 0x3000

    def is_pose(self, address):
        if not self.has(address):
            return False
        pose = self.get(">I", address)[0]
        if not self.has(pose):
            return False
        count = self.get(">H", pose)[0]
        return not count & 255 and count >> 8 <= 32

    def pose(self, address):
        pose = self.get(">I", address)[0]
        return [self.get(">Hhhh", pose + 4 + 8 * i)
                for i in range(self.get(">H", pose)[0] >> 8)]

    def colors(self, light):
        count = self.get(">H", self.palettes)[0] & 255
        assert count <= PALETTES
        return [clean(self.get(">16H", self.palettes + 2 + 32 * i), i in light)
                for i in range(count)]

    def dots(self, image):
        w, h, at = self.images[image]
        data = self.pictures[at:at + w * h // 2]
        both = [v for b in data for v in (b >> 4, b & 15)]
        return [both[y * w:(y + 1) * w] for y in range(h)]


class Page:
    """Where the pictures of a weapon go. A quarter of the columns can be the
    same one with other columns gone. With a margin none is at a side of the
    page, see write_weapon."""

    def __init__(self, margin):
        self.margin = margin
        self.dots = [bytearray(HALF * 2) for _ in range(HALF)]
        self.places = {}

    def fit(self, wanted):
        shelves = []  # half, top, height, right
        for key, rows in sorted(
                wanted.items(), key=lambda k: (-len(k[1]), -len(k[1][0]))):
            w, h = len(rows[0]), len(rows)
            w4 = (w + 3) // 4 * 4  # as the page is read
            for s in shelves:
                if s[2] >= h and s[3] + w4 <= HALF - self.margin * 4 * s[0]:
                    break
            else:
                for half in range(2):
                    top = max([s[1] + s[2] for s in shelves if s[0] == half],
                              default=self.margin)
                    if top + h <= HALF - self.margin:
                        break
                else:
                    return False
                s = [half, top, h, self.margin * 4 * (1 - half)]
                shelves.append(s)
            self.places[key] = (s[0], s[3], s[1], w, h)
            for y, row in enumerate(rows):
                x = s[0] * HALF + s[3]
                self.dots[s[1] + y][x:x + w] = bytes(row)
            s[3] += w4
        return True

    def data(self):
        return bytes(r[x] | r[x + 1] << 4
                     for r in self.dots for x in range(0, HALF * 2, 2))


def narrow(weapon, image, left, turned):
    """The rows of a picture that starts at that dot of the Saturn, and where
    it starts on the PS1."""
    rows = weapon.dots(image)
    w = len(rows[0])
    start, end = (round(v * 0.8) for v in (left, left + w))
    from_ = [min(max(int((x + 0.5) * 1.25 - left), 0), w - 1)
             for x in range(start, end)]
    if turned:  # it is stored as it is, and the game turns it
        from_ = [w - 1 - x for x in from_[::-1]]
    return start, [[row[x] for x in from_] for row in rows]


def write_weapon(disks, assets, out, number):
    config = WEAPONS[number]
    weapon = Weapon(disks, number)
    light = config.get("light", ())
    name = f"w_{number:03}"
    like = json.loads((assets / "weapon" /
                       f"{config['frames']}.animset.json").read_text())
    front = {i for i, pose in enumerate(like)
             if pose and any(p["flags"] & 0x100 for p in pose)}

    for exact, margin in ((True, 1), (True, 0), (False, 1), (False, 0)):
        wanted, poses = {}, []
        for pose in weapon.poses:
            pieces = []
            for flags, x, y, image in pose:
                w, h, _ = weapon.images[image]
                left, turned = x - w // 2, bool(flags & 0x10)
                start, rows = narrow(weapon, image, left, turned)
                if not exact:  # one way only, a dot off at most
                    rows = narrow(weapon, image, 0, False)[1]
                key = (image, tuple(map(tuple, rows)))
                wanted[key] = rows
                pieces.append((key, start, y - h // 2, flags))
            poses.append(pieces)
        alone = {}
        for image in config.get("pictures", ()):
            rows = narrow(weapon, image, 0, False)[1]
            alone[image] = (image, tuple(map(tuple, rows)))
            wanted[alone[image]] = rows
        page = Page(margin)
        if page.fit(wanted):
            break
    else:
        sys.exit(f"{name}: the pictures do not fit")
    (out / f"f_{number:03}.bin").write_bytes(page.data())

    lines = ["// Out of the disc of the Saturn. Do not commit.\n"]
    for i, pieces in enumerate(poses):
        if not pieces:
            continue
        values = [len(pieces)]
        for key, x, y, flags in pieces:
            half, u, v, w, h = page.places[key]
            # The end of the page is 256, that is 0 in the 8 bits of the game,
            # and what is turned starts a dot before 0. As it does with its
            # own, a column or a row less is drawn at these sides. The right
            # hand has the page 128 below.
            edge = (4 if half and u + w == HALF else 0) | (
                8 if v + h == HALF else 0) | (
                0x10 if not half and u == 0 else 0) | (0x20 if v == 0 else 0)
            values += [
                edge |
                (0x100 if i in front else 0) |
                (2 if flags & 0x10 else 0) | (1 if flags & 0x20 else 0),
                x, y, w, h, flags >> 8, half, u, v, u + w, v + h]
        lines.append(f"static s16 {name}_1_{i}[] = {array(values + [0], '{}')}"
                     ";\n")
    lines.append(f"static s16* {name}_1[] = {{\n")
    lines += [f"    {f'{name}_1_{i}' if p else 'NULL'},\n"
              for i, p in enumerate(poses)]
    lines.append("};\n")
    colors = weapon.colors(light)
    lines.append(f"static u16 {name}_cluts[N_WEAPON_PAL][COLORS_PER_PAL] = {{\n")
    lines += [f"    {array(c)},\n"
              for c in colors + [[0] * 16] * (PALETTES - len(colors))]
    lines.append(f"}};\nstatic u16* g_WeaponCluts[] = {{{name}_cluts}};\n")
    for image, key in alone.items():
        half, u, v, w, h = page.places[key]
        for letter, value in zip("UVWH", (half * HALF + u, v, w, h)):
            lines.append(f"#define {name.upper()}_IMG{image}_{letter} "
                         f"{value}\n")
    if "moves" in config:
        write_moves(weapon, name, Tables(disks).votes(), config, lines)
    (out / f"{name}_data.h").write_text("".join(lines))
    print(f"{name}: {len(poses)} poses, {len(wanted)} pictures"
          f"{'' if exact else ', one for all places'}, {len(colors)} palettes")


def write_moves(weapon, name, votes, config, lines):
    address, count = config["moves"]
    moves = [weapon.get(">IIHHBBh", address + 16 * i) for i in range(count)]
    ends = {m[1] for m in moves} | {address}
    lists, boxes = {}, {}
    for frames, props, *_ in moves:
        if frames in lists:
            continue
        lists[frames], at = [], frames
        while at not in ends and weapon.has(weapon.get(">I", at)[0]):
            one, value = weapon.get(">I", at)[0], None
            values = []
            while value != 0xFFFF:
                value = weapon.get(">H", one + 2 * len(values))[0]
                values.append(value)
            lists[frames].append(values)
            at += 4
    for frames, props, *_ in moves:
        last = max(v >> 9 & 127 for l in lists[frames] for v in l[:-1])
        boxes[props] = max(boxes.get(props, 0), last + 1)
    for i, group in enumerate(lists.values()):
        for j, values in enumerate(group):
            lines.append(f"static u16 {name}_frames_{i}_{j}[] = "
                         f"{array(values)};\n")
        lines.append(f"static u16* {name}_frames_{i}[] = {{" + ", ".join(
            f"{name}_frames_{i}_{j}" for j in range(len(group))) + "};\n")
    for i, (props, n) in enumerate(boxes.items()):
        lines.append(f"static s8 {name}_hitboxes_{i}[][4] = {{\n")
        for j in range(n):
            x, y, w, h = weapon.get(">4b", props + 4 * j)
            lines.append(f"    {{{int(x * 4 / 5)}, {y}, {int(w * 4 / 5)}, "
                         f"{h}}},\n")
        lines.append("};\n")
    lines.append(f"static WeaponAnimation {name}_anims_0[] = {{\n")
    for frames, props, palette, sound, start, when, _ in moves:
        found = votes.get(("playerAnim", None, start))
        start = NEW_MOVE.get(start) or found.most_common(1)[0][0]
        lines.append(f"    {{{name}_frames_{list(lists).index(frames)}, "
                     f"{name}_hitboxes_{list(boxes).index(props)}, {palette}, "
                     f"0x{sound:03X}, 0x{start:02X}, {when}}},\n")
    lines.append("};\n")


def main():
    disks, assets, out = map(Path, sys.argv[1:4])
    out.mkdir(parents=True, exist_ok=True)
    write_items(disks, out)
    for number in WEAPONS:
        write_weapon(disks, assets, out, number)


if __name__ == "__main__":
    main()
