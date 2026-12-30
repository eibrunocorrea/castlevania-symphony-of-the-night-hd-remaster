#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Export any sprite bank of the US disk for spriteart.c, as it is (Pillow).

The playable Maria comes from the PSP: see maria-assets.sh. Her moves of the
Saturn, when they are wanted, come from saturn_maria.py, with src/maria/gen as
the last folder.

    /usr/bin/python3 tools/port/enemy_sheet.py folder [zombie warg ...]

Makes folder/NAME/sprites.json, version 2, with one picture per pose, its
pieces already put together, and next to each a NAME.map.png that says the
palette and the color of every point. With "psx" on, spriteart.c takes the
colors from the palette of the moment, so the game has to look the same, point
by point, with SOTN_SPRITES_ROOT=folder and without it.

    --margin 2   leaves that many empty points around every picture
    --tinted     paints every pose with a color of its own, whatever the
                 palette, to see that the new pictures are really in use
    --shift 1    moves every picture that many points, to see that the
                 comparison notices it

Needs the files that `make extract_assets` leaves in assets.
"""

import argparse
import functools
import json
import re
import struct
from pathlib import Path

from PIL import Image

from sprite_sheet import ARC_BASE, BIN_DIR, GAME_CLUT_OFFSET, expand_color

ROOT = Path(__file__).resolve().parents[2]
OVERLAY_BASE = 0x80180000
DRA_BASE = 0x800A0000
DRA_BANKS = 0x800A3B70  # D_800A3B70
PIECE = struct.Struct("<11h")
FIRST_PIECE = 200  # none of the banks with pieces has that many poses
OUTSIDE = 255  # of the map
BEHIND, MIRROR_Y, MIRROR_X = 0x100, 1, 2  # flags of a piece


def numbers(first, last):
    return tuple(range(first, last + 1))


# banks: overlay and number of the bank, as in the EInit of the enemy.
# graphics: what the room loads, an index of graphics_banks.json, and unk5A.
# palette: the one of the EInit. palettes: all the ones that it takes, as they
# are in entity->palette. poses: the ones that the game shows in the entrance.
# same: banks that have the same drawings, which this does not look at.
# textures: poses that the code also takes straight from the VRAM, or one of
# the pieces of a pose, with its number.
# pieces: a pose that falls apart as it dies: each piece of the sprite goes its
# own way, straight from the VRAM. They are poses from FIRST_PIECE on, and the
# painting of the first one of the pose 35 is final-35-0.png. With True it falls
# apart in the pose that it has: each piece of the VRAM is then cut out of the
# painting of the pose that shows most of it, unless there is a peca-00.png.
# Banks can have different graphics: these are by bank, and one that is not
# there only has to have the same pieces. A bank with a whole sprite in each pose
# needs none. shown: the poses of a bank that does not have the sprites of the
# rest. others: poses with palettes of their own.
MARIA_MOVES, FIRST_MOVE = "src/maria/gen/maria_moves.h", 124
RICHTER = (0x8120, 0x8220, 0x8230, 0x8210)
CHARACTERS = {
    "blade-master": {
        "banks": ("are:3",),
        "graphics": (3, 0x48),
        "palette": 0x201,
        "palettes": (0x201,),
        "poses": numbers(1, 57),
    },
    # 32 to 40 are what is left of it, the halberd in three
    "bone-halberd": {
        "banks": ("dai:7",),
        "graphics": (3, 0x48),
        "palette": 0x22A,
        "palettes": (0x22A,),
        "poses": numbers(1, 40),
    },
    # 5 to 12 are its pieces
    "winged-guard": {
        "banks": ("dai:8",),
        "graphics": (3, 0x4B),
        "palette": 0x22B,
        "palettes": (0x22B,),
        "poses": numbers(1, 12),
    },
    # it dies in the pieces of the pose it was in, cut from the texture
    "corner-guard": {
        "banks": ("dai:4",),
        "graphics": (2, 0x48),
        "palette": 0x215,
        "palettes": (0x215,),
        "poses": numbers(1, 26),
        "pieces": True,
    },
    # 22 and 23 are the ball with spikes, whose core is cut from the texture;
    # the fire it breathes (dai:6) too. The next palette is that of the lit one
    "bone-pillar": {
        "banks": ("dai:5",),
        "graphics": (2, 0x49),
        "palette": 0x216,
        "palettes": (0x216, 0x217),
        "poses": numbers(1, 25),
        "textures": (23,),
    },
    # what the pillar breathes, in a quad of any shape
    "bone-pillar-fire": {
        "banks": ("dai:6",),
        "graphics": (2, 0x4C),
        "palette": 0x221,
        "palettes": (0x221,),
        "poses": numbers(1, 11),
        "cut": True,
        "textures": numbers(1, 11),
    },
    # 1 to 19 the priest, 20 to 35 the lady, 36 the curtain, 37 to 42 the blades.
    # The second palette is that of the bad ones. Its light adds up
    "confessional": {
        "banks": ("dai:2",),
        "graphics": (1, 0x48),
        "palette": 0xC9,
        "palettes": (0xC9, 0xCE),
        "poses": numbers(1, 42),
        "textures": (36,),
    },
    # only 1 to 3 come out: the one that commands, and the two swords
    "spectral-sword": {
        "banks": ("dai:13",),
        "graphics": (7, 0x51),
        "palette": 0x235,
        "palettes": (0x235, 0x236, 0x241),
        "poses": numbers(1, 8),
    },
    # the one of the Olrox's Quarters: 1 commands, 2 to 16 are its weapons
    "spectral-sword-2": {
        "banks": ("no2:4",),
        "graphics": (3, 0x50),
        "palette": 0x241,
        "palettes": (0x241, 0x242, 0x243),
        "poses": numbers(1, 16),
    },
    # the sword. The spirit is cut from the texture
    "hunting-girl": {
        "banks": ("dai:12", "are:10"),
        "graphics": {"dai:12": (6, 0x54), "are:10": (6, 0x54)},
        "palette": 0x232,
        "palettes": (0x232, 0x231, 0x21D, 0x21C),
        "poses": (1, 2),
    },
    # 18 to 30 are the pieces, the spear in two
    "valhalla-knight": {
        "banks": ("no2:5", "are:7", "rnz1:8"),
        "graphics": {
            "no2:5": (6, 0x4C),
            "are:7": (7, 0x4C),
            "rnz1:8": (3, 0x4C),
        },
        "palette": 0x207,
        "palettes": (0x207, 0x210, 0x232),
        "poses": numbers(1, 30),
    },
    # 35 to 42 are its pieces. The stars of 9 to 19 are of the next palette
    "blade-soldier": {
        "banks": ("are:4",),
        "graphics": (3, 0x4B),
        "palette": 0x203,
        "palettes": (0x203,),
        "poses": numbers(1, 42),
    },
    # the roof of the chapel. 1 to 8 the black one, 9 and 10 its feathers, which
    # nobody drops, 11 to 16 the blue one
    "crow": {
        "banks": ("dai:10",),
        "graphics": (4, 0x4F),
        "palette": 0x22F,
        "palettes": (0x22F,),
        "poses": numbers(1, 16),
    },
    # the Outer Wall. The skeleton (no1:5) is the one of nz0
    # falls: 3 and 4. The yellow one hurts by stone
    "medusa-head": {
        "banks": ("no1:15", "nz1:12", "rno0:13", "rno2:13", "rnz1:7"),
        "graphics": {
            "no1:15": (2, 0x56),
            "nz1:12": (7, 0x56),
            "rno0:13": (6, 0x5F),
            "rno2:13": (3, 0x5F),
            "rnz1:7": (7, 0x49),
        },
        "palette": 0x22B,
        "palettes": (0x22B, 0x22C, 0x238, 0x239, 0x250, 0x251, 0x215, 0x216),
        "poses": numbers(1, 4),
    },
    # 46 to 61 are the spear he throws
    "spear-guard": {
        "banks": ("no1:12", "no4:2"),
        "graphics": {
            "no1:12": (2, 0x53),
            "no4:2": (1, 0x48),
        },
        "palette": 0x222,
        "palettes": (0x222, 0x201),
        "poses": numbers(1, 64),
    },
    # 22 is the arrow, 25 to 29 what is left of him
    "bone-archer": {
        "banks": ("no1:7", "no4:8"),
        "graphics": {
            "no1:7": (2, 0x4B),
            "no4:8": (8, 0x4E),
        },
        "palette": 0x215,
        "palettes": (0x215, 0x21A),
        "poses": numbers(1, 40),
    },
    # one sword in all; it breaks from 25 to 31. 32 to 35 are what is left of
    # him, 36 to 39 the dust under his feet
    "sword-lord": {
        "banks": ("no1:10", "nz1:6"),
        "graphics": {
            "no1:10": (2, 0x50),
            "nz1:6": (10, 0x50),
        },
        "palette": 0x21A,
        "palettes": (0x21A, 0x20F),
        "poses": numbers(1, 39),
    },
    # 28 to 30 are the flash; the shot itself is a line
    "bone-musket": {
        "banks": ("no1:9", "are:5"),
        "graphics": {
            "no1:9": (2, 0x4C),
            "are:5": (4, 0x4C),
        },
        "palette": 0x216,
        # three of them, each in its own violet
        "palettes": (*numbers(0x216, 0x218), *numbers(0x205, 0x207)),
        "poses": numbers(1, 30),
    },
    # 26 and 27 to 35, his death; 40 to 46, the barrel
    "skeleton-ape": {
        "banks": ("no1:14", "no4:10"),
        "graphics": {
            "no1:14": (2, 0x4F),
            "no4:10": (3, 0x4C),
        },
        "palette": 0x225,
        "palettes": (0x225, 0x21D),
        "poses": numbers(1, 46),
    },
    # 31 is the flame of its wave, 32 and 33 the trails of the sword, whose red
    # fades by palette
    "armor-lord": {
        "banks": ("no1:11", "are:9"),
        "graphics": {
            "no1:11": (3, 0x52),
            "are:9": (4, 0x52),
        },
        "palette": 0x21C,
        "palettes": (0x21C, 0x216),
        # and the flame that it leaves, one of the pieces of 35
        "textures": (31, (35, 0)),
        "poses": numbers(1, 35),
    },
    # beast, tufts, feet, tail and the woman at the end of it
    "diplocephalus": {
        "banks": ("no0:9",),
        "graphics": (3, 0x4B),
        "palette": 0x20E,
        "palettes": (0x20E,),
        "poses": numbers(1, 52),
    },
    # 12 to 43, a ball of pollen and its crumbs, are used by no one
    "stone-rose": {
        "banks": ("no0:12",),
        "graphics": (3, 0x4A),
        "palette": 0x22E,
        "palettes": (0x22E,),
        "poses": (*numbers(1, 11), 44),
    },
    # pieces laid over one another; thighs, greaves, forearm, upper arm and
    # the chain are cut from the texture (e_plate_lord.h). 25 to 27 are guides
    "plate-lord": {
        "banks": ("no0:5", "are:14"),
        "graphics": {
            "no0:5": (1, 0x4C),
            "are:14": (8, 0x4C),
        },
        "palette": 0x22B,
        # the far greave, 15, is cut from the texture two palettes before
        "palettes": (0x22B, 0x229, 0x226, 0x224),
        "poses": numbers(1, 24),
        "textures": (5, 11, 12, 14, 15, 20, 23),
    },
    # a winged demon with the horns of a ram; its fire and its wave
    "ctulhu": {
        "banks": ("no0:14", "rno2:4", "rnz0:4"),
        "graphics": {
            "no0:14": (1, 0x50),
            "rno2:4": (2, 0x48),
            "rnz0:4": (2, 0x48),
        },
        "palette": 0x238,
        # its wave blinks
        "palettes": (0x238, 0x239, 0x203, 0x204, 0x209, 0x20A),
        "poses": numbers(1, 44),
        "textures": (43, 44),
    },
    "marionette": {
        "banks": ("no0:8", "bo0:4"),
        "graphics": {
            "no0:8": (2, 0x48),
            "bo0:4": (3, 0x48),
        },
        "palette": 0x201,
        "palettes": (0x201, 0x205),
        "poses": numbers(1, 49),
        "pieces": True,
    },
    "ouija-table": {
        "banks": ("no0:2", "te2:13"),
        "graphics": {
            "no0:2": (6, 0x4B),
            "te2:13": (4, 0x4B),
        },
        "palette": 0x241,
        "palettes": (0x241, 0x233),
        "poses": numbers(1, 15),
    },
    "ghost": {
        "banks": ("no0:6",),
        "graphics": (1, 0x4A),
        "palette": 0x200,
        "palettes": (0x200,),
        "poses": numbers(1, 8),
    },
    # 52 to 66 of this bank are the spittle bone of nz0:7, that is not here
    "skelerang": {
        "banks": ("no0:4", "dai:11", "no2:1", "bo0:1"),
        "graphics": {
            "no0:4": (1, 0x48),
            "dai:11": (6, 0x48),
            "no2:1": (1, 0x48),
            "bo0:1": (1, 0x48),
        },
        "palette": 0x228,
        "palettes": (0x228, 0x200),
        "poses": numbers(1, 51),
    },
    # 1 to 15 are the flea armor of other stages
    "flea-man": {
        "banks": ("no0:15", "lib:13", "nz1:8", "te2:5"),
        "graphics": {
            "no0:15": (5, 0x53),
            "lib:13": (6, 0x49),
            "nz1:8": (11, 0x48),
            "te2:5": (2, 0x48),
        },
        "palette": 0x204,
        "palettes": (0x204, 0x274, 0x223, 0x209),
        "poses": numbers(16, 20),
    },
    # the Marble Gallery, with the skeleton and the axe knight of before
    "slinger": {
        "banks": ("no0:10",),
        "graphics": (2, 0x49),
        "palette": 0x203,
        "palettes": (0x203,),
        "poses": numbers(1, 22),
    },
    # the furniture of the Alchemy Laboratory: 14 to 17 are the brazier, that
    # adds its light, and 18 is its glow, that the game takes as a texture
    "globe-table": {
        "banks": ("nz0:8",),
        "graphics": (2, 0x4B),
        "palette": 0x219,
        "palettes": (0x219, 0x21A),  # the glow goes from one to the other
        "poses": numbers(1, 18),
        "textures": (18,),
    },
    "life-tank": {
        "banks": ("nz0:9",),
        "graphics": (15, 0x4F),
        "palette": 0x211,
        "palettes": (0x211,),
        "poses": numbers(1, 20),
    },
    # 5 to 9 are the glow, that adds its light
    "relic-table": {
        "banks": ("nz0:10",),
        "graphics": (8, 0x53),
        "palette": 0x215,
        "palettes": (0x215,),
        "poses": numbers(1, 18),
    },
    # a palette for each weapon
    "weapon-bell": {
        "banks": ("nz0:12",),
        "graphics": (7, 0x4C),
        "palette": 0x21D,
        "palettes": numbers(0x21D, 0x225),
        "poses": numbers(1, 11),
    },
    # the boss of the nightmare: her, her copies, petals, balls and wing spikes,
    # and the false Lisa. Two packs can not share a bank, so all of it is here.
    # The stage needs a graphics_banks.json.
    "succubus": {
        "banks": ("dre:1",),
        "graphics": (1, 0x48),
        "palette": 0x200,
        "palettes": (0x200,),
        "poses": (*numbers(2, 66), *numbers(73, 88)),
    },
    # the false Lisa of the nightmare. The rest of the bank stays as it is
    "lisa-chained": {
        "banks": ("dre:1",),
        "graphics": (1, 0x48),
        "palette": 0x200,
        "palettes": (0x200,),
        "poses": (*numbers(82, 84), 87, 88),
    },
    "spittle-bone": {
        "banks": ("nz0:7", "te2:3"),
        "graphics": {
            "nz0:7": (17, 0x50),
            "te2:3": (1, 0x4C),
        },
        "palette": 0x20D,
        "palettes": (0x20D, 0x205),
        "poses": numbers(52, 66),
    },
    "skeleton": {
        "banks": ("nz0:6", "no0:24", "lib:9", "no1:5", "rcat:11"),
        "graphics": {
            "nz0:6": (10, 0x4E),
            "no0:24": (6, 0x50),
            "lib:9": (7, 0x4B),
            "no1:5": (2, 0x4D),
            "rcat:11": (1, 0x5E),
        },
        "palette": 0x20C,
        "palettes": (0x20C, 0x207, 0x26B, 0x212, 0x260),
        "poses": numbers(1, 21),
    },
    "blood-skeleton": {
        "banks": ("nz0:2", "cat:13", "rcat:10"),
        "graphics": {
            "nz0:2": (18, 0x4C),
            "cat:13": (7, 0x4C),
            "rcat:10": (1, 0x5D),
        },
        "palette": 0x200,
        "palettes": (0x200, 0x262, 0x250, 0x251, 0x252, 0x253),
        "poses": numbers(1, 20),
    },
    # the player, the boss, and the ones after the fight and of the ending
    "richter": {
        "banks": ("ric:16", "bo6:1", "top:2", "sel:2"),
        "shown": {"top:2": (17, 18), "sel:2": (7, 38)},
        "palette": 0x8120,
        # the aura of the crash only changes the last color. The last two are
        # of the prologue, as he gets the power of the four guardians.
        "palettes": (*RICHTER, *numbers(0x812B, 0x812F),
                     *numbers(0x822B, 0x822F), 0x814E, 0x813D),
        "poses": (
            *numbers(1, 28), *numbers(32, 56), 65, 66, *numbers(125, 138),
            140, 141, *numbers(144, 152), 155, 156, 162, *numbers(164, 188),
            200, 201, *numbers(206, 210),
        ),
        # the shock: every pose always with the same one, see D_80154574
        "others": {
            numbers(183, 186): {
                "palette": 0x812F,
                "palettes": (0x812F, 0x822F),
            },
            (187, 188): {"palette": 0x812E, "palettes": (0x812E, 0x822E)},
        },
    },
    # his arm as the whip goes around, the links and the tip, and the bottle
    "richter-whip": {
        "banks": ("ric:18", "bo6:3"),
        "graphics": {"ric:18": (0, 0x46), "bo6:3": (0, 0x24)},
        "palette": 0x8120,
        "palettes": RICHTER[:2],
        "poses": (*numbers(1, 27), 30, 31, 35),
        "others": {
            (30, 31): {
                "palette": 0x8138,
                # the light goes from 0x8140 on as the whip goes around
                "palettes": (*numbers(0x8138, 0x813C),
                             *numbers(0x8140, 0x8148),
                             *numbers(0x8238, 0x823C),
                             *numbers(0x8240, 0x8248)),
            },
            (35,): {"palette": 0x812F, "palettes": (0x812F, 0x822F)},
        },
    },
    "richter-cross": {
        "banks": ("ric:17", "bo6:4"),
        "graphics": {"ric:17": (0, 0x66)},
        "palette": 0x81B0,
        "palettes": (0x81B0, 0x81B1),
        "poses": numbers(1, 12),
    },
    # in front of Dracula
    "richter-talk": {
        "banks": ("st0:5",),
        "graphics": (1, 0x46),
        "palette": 0x120,
        "palettes": (0x120,),
        "poses": numbers(1, 13),
    },
    # Dracula in the prologue: the fight with his fire and meteors, and from 71
    # on the talk, seated, standing up, and what is left of his glass
    "dracula": {
        "banks": ("st0:1",),
        "graphics": (1, 0x48),
        "palette": 0x200,
        "palettes": (0x200,),
        "poses": (*numbers(1, 16), *numbers(19, 61), *numbers(71, 92)),
    },
    "dracula-demon": {
        "banks": ("st0:2",),
        "graphics": (1, 0x50),
        "palette": 0x202,
        # one frame each, then the white of his silhouette
        "palettes": (0x202, 0x204, 0x815F),
        # 9, 21 to 23, 25 to 34, 37 to 42 and 49 are of a step that never comes
        "poses": (*numbers(1, 8), *numbers(10, 20), 24, 35, 36,
                  *numbers(43, 48), *numbers(50, 54), *numbers(62, 90)),
    },
    # Maria in the scenes: running and standing, then talking
    "maria-a": {
        "banks": ("mar:2", "cen:1", "top:4", "dai:15", "sel:3"),
        "graphics": {"mar:2": (1, 0x48), "cen:1": (1, 0x48),
                     "top:4": (2, 0x46)},
        "palette": 0x210,
        "palettes": (0x210, 0x208, 0x251, 0x258),
        "poses": numbers(1, 42),
    },
    "maria-b": {
        "banks": ("top:5", "bo5:4", "sel:4"),
        "graphics": {"top:5": (2, 0x48)},
        "palette": 0x220,
        "colors": "bo5",
        "palettes": (0x208, 0x220, 0x258),
        "poses": numbers(1, 60),
    },
    "maria-nz0": {
        "banks": ("nz0:15",),
        "graphics": (1, 0x48),
        "palette": 0x237,
        "palettes": (0x237,),
        "poses": numbers(1, 61),
    },
    # at the end of the prologue, with the souls of her animals
    "maria-child": {
        "banks": ("ric:19",),
        "graphics": (0, 0x66),
        "palette": 0x8149,
        "palettes": (0x8149,),
        "poses": numbers(1, 28),
        "others": {
            (25 + i,): {"palette": 0x149 + i, "palettes": (0x149 + i,)}
            for i in range(4)
        },
    },
    # the one that can be played, from the PSP, and her animals
    "maria": {
        "banks": ("maria:16",),
        "palette": 0x8114,
        "palettes": (0x8114, 0x812E, 0x812F),  # the last two are the shock
        "poses": (
            *numbers(1, 6), *numbers(8, 10), *numbers(12, 29),
            *numbers(31, 107), 109, 110, *numbers(112, 123),
            *(numbers(124, 144) if (ROOT / MARIA_MOVES).exists() else ()),
        ),
        # her bones, only for their ramps
        "others": {
            (99,): {"palette": 0x8114, "palettes": (0x8114, 0x812E, 0x812F)},
        },
    },
    **{
        f"maria-{animal}": {
            "banks": (f"maria:{bank}",),
            "graphics": (0, unk5a),
            "palette": palettes[0],
            "palettes": palettes,
            "poses": (),
            "others": others,
        }
        for animal, bank, unk5a, palettes, others in (
            ("owl", 17, 0x66, (0x8115,), {}),
            ("turtle", 18, 0x6D, (0x8116, 0x8117), {}),
            ("cat", 19, 0x6E, (0x8118,), {
                # the tiger that she calls
                (6, 7, 8): {"palette": 0x8119, "palettes": (0x8119,)},
            }),
            ("cardinal", 20, 0x65, (0x811A,), {}),
            ("dragon", 21, 0x64, (0x811B,), {
                # the head of the serpent, and what follows it
                (1, 2, 3, 4): {"palette": 0x811C, "palettes": (0x811C,)},
            }),
            ("doll", 22, 0x67, (0x811D,), {}),
        )
    },
    "bone-scimitar": {
        "banks": ("no3:2", "np3:2", "nz0:3", "are:13", "te1:2"),
        "graphics": {
            "no3:2": (3, 0x48),
            "np3:2": (3, 0x48),
            "nz0:3": (18, 0x4D),
            "are:13": (6, 0x4D),
            "te1:2": (1, 0x49),
        },
        "palette": 0x2C5,
        "palettes": (0x2C5, 0x2C6, 0x2C7, 0x204, 0x225, 0x201),
        "poses": numbers(1, 22),
    },
    # green and without a shield here
    "axe-knight": {
        "banks": ("nz0:4", "no0:7"),
        "graphics": {
            "nz0:4": (17, 0x48),
            "no0:7": (7, 0x48),
        },
        "palette": 0x207,
        "palettes": (0x207, 0x23F),
        # 1 to 23 are 24 to 46 with a shield, that the blue one has until he has
        # less than 8 hit points. The green one only has 1, until he lands
        "poses": numbers(1, 47),
        "pieces": 35,
        "others": {
            # what he throws
            (47,): {"palette": 0x205, "palettes": (0x205, 0x23D)},
        },
    },
    # the same drawings in blue, painted in its own colors
    "axe-knight-blue": {
        "banks": ("no1:3", "are:8", "top:7"),
        "graphics": {
            "no1:3": (2, 0x48),
            "are:8": (7, 0x50),
            "top:7": (2, 0x50),
        },
        "palette": 0x200,
        "palettes": (0x200, 0x213, 0x240),
        "poses": numbers(1, 47),
        "pieces": 35,
    },
    "merman2": {
        "banks": ("no3:3", "np3:3"),
        "graphics": (2, 0x48),
        "palette": 0x28C,
        # as it dies, a primitive goes from 0x292 on, two by two
        "palettes": (
            *numbers(0x28C, 0x28D),
            *numbers(0x292, 0x29F),
            *numbers(0x2A2, 0x2AD),
        ),
        "poses": numbers(1, 28),
        "textures": (17, 13),
    },
    "merman": {
        "banks": ("no3:4", "np3:4"),
        "graphics": (2, 0x4A),
        "palette": 0x2B2,
        "palettes": (*numbers(0x2B2, 0x2C4), 0x82BB),
        "poses": (*numbers(1, 7), *numbers(11, 36)),
    },
    "bat": {
        "banks": ("no3:5", "np3:5", "dai:9", "no4:6", "rcat:9", "rchi:9"),
        "same": ("servant0:20",),  # and so is the familiar, from 0x140 on
        "graphics": {
            "no3:5": (2, 0x4C),
            "np3:5": (2, 0x4C),
            "dai:9": (3, 0x4A),
            "no4:6": (4, 0x4F),
            "rcat:9": (1, 0x5F),
            "rchi:9": (1, 0x5F),
        },
        "palette": 0x2C8,
        "palettes": (0x2C8, 0x140, 0x22C, 0x216, 0x240),
        "poses": numbers(21, 32),
    },
    "warg": {
        "banks": ("no3:6",),
        "graphics": (6, 0x48),
        "palette": 0x2D0,
        "palettes": (0x2D0, 0x15F),  # it dies in white, every other time
        "poses": (
            *numbers(1, 19),
            *numbers(26, 29),
            *numbers(40, 48),
            *numbers(102, 108),
        ),
    },
    "zombie": {
        "banks": ("no3:7", "np3:7"),
        "graphics": (6, 0x4D),
        "palette": 0x2D3,
        "palettes": numbers(0x2D3, 0x2D5),
        "poses": numbers(1, 10),
    },
    "death": {
        "banks": ("no3:8",),
        "graphics": (1, 0x44),
        "palette": 0x2D6,
        # two primitives show 57 as he comes, one of them in white
        "palettes": (0x2D6, 0x15F),
        "poses": (*numbers(1, 30), *numbers(34, 53), *numbers(55, 58)),
        "textures": (57,),
    },
    "owl-knight": {
        "banks": ("np3:8", "no2:8", "are:6", "bo0:8"),
        "graphics": {
            "np3:8": (4, 0x49),
            "no2:8": (6, 0x49),
            "are:6": (8, 0x49),
            "bo0:8": (6, 0x49),
        },
        "palette": 0x2CB,
        "palettes": (0x2CB, 0x21C, 0x209),
        "poses": (
            *numbers(1, 13),
            *numbers(16, 32),
            *numbers(34, 42),
            *numbers(47, 61),
        ),
        "textures": (42,),
    },
    "bloody-zombie": {
        "banks": ("np3:9", "nz0:5", "no2:9", "bo0:9"),
        "graphics": {
            "np3:9": (6, 0x4A),
            "nz0:5": (19, 0x4A),
            "no2:9": (2, 0x4A),
            "bo0:9": (2, 0x48),
        },
        "palette": 0x2D6,
        "palettes": (0x2D6, 0x209, 0x223),
        "poses": numbers(1, 32),
        "pieces": 32,  # drops of blood
    },
    "slogra": {
        "banks": ("np3:10", "nz0:13", "rchi:3"),
        "graphics": {
            "np3:10": (1, 0x48),
            "nz0:13": (16, 0x48),
            "rchi:3": (1, 0x48),
        },
        "palette": 0x2D9,
        "palettes": (0x2D9, 0x227, 0x200),
        "poses": numbers(1, 43),
    },
    "gaibon": {
        "banks": ("np3:11", "nz0:14", "rchi:4"),
        "graphics": {
            "np3:11": (1, 0x4C),
            "nz0:14": (16, 0x4C),
            "rchi:4": (1, 0x4C),
        },
        "palette": 0x2E2,
        "palettes": (
            *numbers(0x2E2, 0x2E8),
            *numbers(0x22A, 0x230),
            *numbers(0x203, 0x209),
        ),
        "poses": numbers(1, 40),
    },
    "blade-gurkha-hammer": {
        "banks": ("np3:12", "no2:6", "rno0:9"),
        "graphics": {
            "np3:12": (7, 0x4C),
            "no2:6": (7, 0x4C),
            "rno0:9": (1, 0x57),
        },
        "palette": 0x2EA,
        "palettes": (0x2EA, 0x2ED, 0x2F0, 0x238, 0x23B, 0x23E, 0x21D, 0x220, 0x223),
        "poses": numbers(1, 20),
    },
    "alucard-bat": {
        "banks": ("dra:13",),
        "same": ("bo4:2", "rbo5:2"),  # the Doppelganger, 1 to 6
        "graphics": (0, 0),
        "palette": 0x8100,
        "palettes": (0x8100, 0x8200, 0x8202),
        "poses": numbers(1, 16),
    },
    "alucard-wolf": {
        "banks": ("dra:15",),
        "graphics": (0, 0x7E),
        "palette": 0x104,
        "palettes": (0x104,),
        "poses": (),
    },
    # Weapons: their palettes count from the first one of the hand. The colors
    # of the ones that share their drawings are not the same.
    "sword-light": {
        "banks": tuple(
            f"weapon{program}:1"
            for program in (0, 43, 48, 49, 50, 53, 54, 55, 56, 57)
        ),
        "graphics": (0, 0x64),
        "palette": 0,
        "palettes": (0,),
        "poses": (),
        "recolored": True,
    },
    "alucard-axe-armor": {
        "banks": ("weapon45:1",),
        "graphics": (0, 0x64),
        "palette": 0,
        "palettes": (0,),
        "poses": numbers(1, 11),
    },
    **{
        name: {
            "banks": tuple(f"weapon{program}:1" for program in programs),
            "graphics": (0, 0x64),
            "palette": 0,
            "palettes": (0,),
            "poses": (),
        }
        for name, programs in {
            "alucard-shield": (52, 58),
            "leather-shield": (8,),
            "short-sword": (37,),
            "red-rust": (35,),
            "basilard": (31,),
        }.items()
    },
}


def read_word(data, base, address):
    offset = address - base
    if address % 4 or not 0 <= offset <= len(data) - 4:
        return None
    return struct.unpack_from("<I", data, offset)[0]


def read_pieces(data, base, address):
    """The pieces of a pose, or None if that is not a pose."""
    offset = address - base
    if address % 2 or not 0 <= offset <= len(data) - 2:
        return None
    count = struct.unpack_from("<H", data, offset)[0]
    if count > 64 or offset + 2 + count * PIECE.size > len(data):
        return None
    return [
        PIECE.unpack_from(data, offset + 2 + i * PIECE.size)
        for i in range(count)
    ]


def read_game(name):
    """A file of the player: its pictures and, after them, its palettes."""
    game = (BIN_DIR / name).read_bytes()
    count = (len(game) - GAME_CLUT_OFFSET) // 2
    colors = struct.unpack_from(f"<{count}H", game, GAME_CLUT_OFFSET)
    return game, dict(enumerate(colors, 0x100 * 16))


def read_sprite(sprite, x, y, data):
    """Points and box of a pose that is a whole sprite."""
    width, height, left, top = struct.unpack_from("<2B2b", data)
    points = {}
    for i, byte in enumerate(data[4:][: width * height // 2]):
        for j, color in enumerate((byte & 15, byte >> 4)):
            if color:
                at = divmod(i * 2 + j, width)
                points[x + left + at[1], y + top + at[0]] = color
    left, top = x + left, y + top
    return points, (left, top, left + width, top + height)


def read_scenery(pictures):
    """The first 256 palettes, that a stage has for its tiles: they lie at the
    end of eight of its pictures, see StoreImage in LoadStageTileset."""
    colors = {}
    for i in (i for i in range(16) if i & 2):
        left = (i >> 2) * 64 + (i & 1) * 32
        for row in range(16):
            values = struct.unpack_from(
                "<32H", pictures, i * 0x2000 + (112 + row) * 64
            )
            colors.update(enumerate(values, row * 256 + left))
    return colors


class Stage:
    """The banks, the palettes and the pictures of an overlay."""

    def __init__(self, name):
        self.name = name
        kind = "ST"
        if not (ROOT / f"disks/us/{kind}/{name.upper()}").exists():
            kind = "BOSS"
        self.data = (
            ROOT / f"disks/us/{kind}/{name.upper()}/{name.upper()}.BIN"
        ).read_bytes()
        self.assets = ROOT / "assets" / kind.lower() / name
        self.palettes = read_game("F_GAME2.BIN")[1]
        scenery = ROOT / f"disks/us/{kind}/{name.upper()}/F_{name.upper()}.BIN"
        if scenery.exists():
            self.palettes.update(read_scenery(scenery.read_bytes()))
        at = self.word(self.word(OVERLAY_BASE + 0x18)) + 4
        while self.word(at) not in (0xFFFFFFFF, None):
            first, count, source = (self.word(at + i) for i in (0, 4, 8))
            colors = struct.unpack_from(
                f"<{count}H", self.data, source - OVERLAY_BASE
            )
            self.palettes.update(enumerate(colors, first))
            at += 12

    def word(self, address):
        return read_word(self.data, OVERLAY_BASE, address)

    def bank(self, number):
        table = self.word(OVERLAY_BASE + 0x14)
        starts = []
        while len(starts) < 64:
            at = self.word(table + len(starts) * 4)
            if at is None or (
                at
                and self.pose(self.word(at + 4)) is None
                and not self.sprites(len(starts))
            ):
                break
            starts.append(at)
        poses = {}
        at = starts[number] + 4
        while at not in starts:
            pieces = self.word(at)
            if pieces is None or (pieces and self.pose(pieces) is None):
                break
            poses[len(poses) + 1] = self.pose(pieces) if pieces else []
            at += 4
        return poses

    def sprites(self, number):
        """The poses of a bank that has a whole sprite in each, if it is one."""
        poses = {}
        at = self.word(self.word(OVERLAY_BASE + 0x14) + number * 4) + 4
        table = self.word(OVERLAY_BASE + (0x2C if number == 1 else 0x30))
        while address := self.word(at + len(poses) * 4):
            frame = self.data[address - OVERLAY_BASE :][:6]
            if len(frame) < 6 or not frame[1] & 0x80:
                break
            sprite, x, y = struct.unpack("<H2h", frame)
            start = self.word(table + (sprite & 0x7FFF) * 4)
            poses[len(poses) + 1] = (
                read_sprite(sprite, x, y, self.data[start - OVERLAY_BASE :])
                if start
                else None
            )
        return {pose: shape for pose, shape in poses.items() if shape}

    def pose(self, address):
        if address is None:
            return None
        return read_pieces(self.data, OVERLAY_BASE, address)

    def pictures(self, number):
        """Where every picture of a group goes: column, row, size, pixels."""
        path = self.assets / "graphics_banks.json"
        if not path.exists():
            path = self.assets / "us/graphics_banks.json"
        if path.exists():
            banks = json.loads(path.read_text())
            entries = banks["banks"][banks["indices"][number]]["entries"]
        else:
            entries = self.read_header()[number]
        found = []
        for entry in entries:
            if "name" in entry:
                image = Image.open(self.assets / f"{entry['name']}.png")
                if image.mode != "P":
                    raise ValueError(f"{entry['name']}: not a palette image")
                found.append(
                    (entry["y"], entry["x"], image.size, image.tobytes())
                )
        return found

    def read_header(self):
        """The same as graphics_banks.json, from what the game includes."""
        folder = ROOT / "src" / self.assets.parent.name / self.name / "gen"
        for name in ("gfx_banks.h", "graphics_banks.h"):
            for path in (folder / "us" / name, folder / name):
                if path.exists():
                    text = path.read_text()
                    break
            else:
                continue
            break
        else:
            raise FileNotFoundError(2, "no graphics", str(folder))
        groups = {
            name: [
                {"x": int(x, 16), "y": int(y, 16), "name": picture}
                for x, y, picture in re.findall(
                    r"GFX_ENTRY\((\w+), (\w+), 128, 128,\s*(\w+)\)", body
                )
            ]
            for name, body in re.findall(
                r"u_long\* (\w+)\[\] = \{(.*?)\};", text, re.S
            )
        }
        groups["NULL"] = []
        names = re.search(r"u_long\*\* \w+\[\] = \{(.*?)\};", text, re.S)[1]
        return [groups[name] for name in re.findall(r"\w+", names)]

    def texture(self, number):
        pictures = self.pictures(number)

        def read(page, u, v):
            column = (page & 15) * 64 + u // 4
            row = (256 if page & 16 else 0) + v
            for left, top, (width, height), pixels in pictures:
                x, y = (column - left) * 4 + (u & 3), row - top
                if 0 <= x < width and 0 <= y < height:
                    return pixels[y * width + x]
            return None

        return read


class Player:
    """The shapes of Alucard that are made of pieces."""

    def __init__(self):
        self.data = (ROOT / "disks/us/DRA.BIN").read_bytes()
        self.game, self.palettes = read_game("F_GAME.BIN")

    def word(self, address):
        return read_word(self.data, DRA_BASE, address)

    def bank(self, number):
        table = self.word(DRA_BANKS + number * 4)
        poses = {}
        while self.word(table + (len(poses) + 1) * 4):
            address = self.word(table + (len(poses) + 1) * 4)
            pieces = read_pieces(self.data, DRA_BASE, address)
            if pieces is None:
                break
            poses[len(poses) + 1] = pieces
        return poses

    def texture(self, _):
        def read(page, u, v):
            # blocks of 128 by 128 points, from the page at x 768 on
            block = (page & 15) - 12
            if block < 0:
                return None
            block = (block + (page >> 4 & 1) * 4) * 4 + v // 128 * 2 + u // 128
            byte = self.game[block * 8192 + v % 128 * 64 + u % 128 // 2]
            return byte >> 4 if u & 1 else byte & 15

        return read

    def sprites(self, number):
        """Position and sprite of every pose of a bank with one per pose."""
        arc = (BIN_DIR / "ARC_F.BIN").read_bytes()
        table = struct.unpack_from("<I", arc, 4)[0] - ARC_BASE
        bank = self.word(DRA_BANKS + number * 4)
        poses = {}
        while address := self.word(bank + (len(poses) + 1) * 4):
            if not DRA_BASE <= address < DRA_BASE + len(self.data):
                break
            sprite, x, y, palette = struct.unpack_from(
                "<H3h", self.data, address - DRA_BASE
            )
            if not sprite & 0x8000:
                break
            start = (
                struct.unpack_from("<I", arc, table + (sprite & 0x7FFF) * 4)[0]
                - ARC_BASE
            )
            points, box = read_sprite(sprite, x, y, arc[start:])
            poses[len(poses) + 1] = (
                {at: palette * 16 + color for at, color in points.items()},
                box,
            )
        return poses


def read_header(path):
    """The arrays of a header that `make extract_assets` made."""
    text = (ROOT / path).read_text()
    return {
        name: [value.strip() for value in values.split(",") if value.strip()]
        for name, values in re.findall(r"(\w+)\[\d*\] = \{([^}]*)\}", text)
    }


def number_of(text):
    """A number of 16 bits with sign, like 0x1A | 0x8000."""
    value = 0
    for part in text.split("|"):
        value |= int(part, 0)
    return (value & 0x7FFF) - (value & 0x8000)


def unpack(path):
    """A compressed picture, as DecompressData does it."""
    data = [int(v, 0) for v in re.findall(r"0x\w+", (ROOT / path).read_text())]
    nibbles = (n for byte in data[8:] for n in (byte >> 4, byte & 15))
    out = []
    while True:
        op = next(nibbles)
        take = nibbles.__next__
        if 7 <= op < 15:  # one of the eight pairs at the start
            op, low = data[op - 7] >> 4, data[op - 7] & 15
            take = iter((low,)).__next__
        if op == 0:
            out += [0] * (take() * 16 + take() + 0x13)
        elif op in (1, 2):
            out += [take()] * op
        elif op in (3, 4):
            out += [take() for _ in range(op - 1)]
        elif op == 5:
            color = take()
            out += [color] * (take() + 3)
        elif op == 6:
            out += [0] * (take() + 3)
        else:
            return bytes(out)


class Body:
    """What Richter and Maria bring in the banks from 16 on."""

    ANIMALS = "owl turtle cat cardinal dragon doll".split()
    # of the pictures of the animals: column and row in the VRAM
    PLACES = ((0x240, 0x180), (0x2E0, 0x100), (0x2C0, 0x180), (0x260, 0x100),
              (0x240, 0x100), (0x260, 0x180))

    def __init__(self, name):
        self.name = name
        self.folder = f"src/{name}/gen"
        self.game, self.palettes = read_game("F_GAME2.BIN")
        self.pictures, self.moves = {}, {}
        if name == "ric":
            self.banks = [f"spritebank{i}" for i in range(4)]
            self.sheet = "richter"
            return
        self.banks = ["maria_spr", *(f"wpn_{i}_spr" for i in self.ANIMALS)]
        self.sheet = "maria"
        names = (
            "maria wpn_owl wpn_turtle wpn_turtle2 wpn_cat wpn_cat2 "
            "wpn_cardinal wpn_dragon wpn_dragon2 wpn_doll"
        )
        for i, file in enumerate(names.split(), 0x114):
            text = (ROOT / self.folder / f"{file}_pal.h").read_text()
            for j, color in enumerate(re.findall(r"0x\w+", text)[:16]):
                color = int(color, 0)  # see LoadPatchedPalette
                self.palettes[i * 16 + j] = color and color | 0x8000
        for animal, place in zip(self.ANIMALS, self.PLACES):
            self.pictures[place] = unpack(f"{self.folder}/wpn_{animal}_gfx.h")
        if (ROOT / MARIA_MOVES).exists():
            sheets = read_header(MARIA_MOVES)
            places = re.findall(
                r"\{\(s16\)0x\w+, (-?\d+), (-?\d+), 0\}",
                (ROOT / MARIA_MOVES).read_text(),
            )
            for i, place in enumerate(places):
                sheet = bytes(int(v, 0) for v in sheets[f"s_Sheet_{i}"])
                self.moves[FIRST_MOVE + i] = *map(int, place), sheet

    def frames(self, number):
        name = self.banks[number - 16]
        arrays = read_header(f"{self.folder}/{name}.h")
        for pose, frame in enumerate(arrays[name]):
            if frame in arrays:
                yield pose, [number_of(value) for value in arrays[frame]]

    def bank(self, number):
        poses = {}
        for pose, (count, *values) in self.frames(number):
            if count >= 0:
                poses[pose] = [
                    tuple(values[i * 11 : i * 11 + 11]) for i in range(count)
                ]
        if self.sheet == "maria" and number == 19:
            # MARIA_Load moves these when she comes in
            for pose, i in ((6, 6), (7, 3), (8, 3)):
                flags, x, *rest = poses[pose][i]
                poses[pose][i] = (flags, x - 1, *rest)
        return poses

    def drawings(self, number):
        """Number of the sprite of every pose, and where the point is. The
        paintings of her moves have the number of the pose."""
        drawings = {
            pose: (values[0] & 0x7FFF, *values[1:3])
            for pose, values in self.frames(number)
            if values[0] < 0
        }
        if number == 16:
            for pose, (x, y, _) in self.moves.items():
                drawings[pose] = pose, x, y
        return drawings

    def sprites(self, number):
        drawings = self.drawings(number)
        if not drawings:
            return {}
        arrays = read_header(f"{self.folder}/{self.sheet}.h")
        names = arrays[f"{self.sheet}_sprites"]
        return {
            pose: read_sprite(
                sprite,
                x,
                y,
                self.moves[pose][2]
                if pose in self.moves
                else bytes(int(v, 0) for v in arrays[names[sprite]]),
            )
            for pose, (sprite, x, y) in drawings.items()
        }

    def texture(self, _):
        def read(page, u, v):
            for (left, top), pixels in self.pictures.items():
                x = (page & 15) * 256 + u - left * 4
                y = (page >> 4 & 1) * 256 + v - top
                if 0 <= x < 128 and 0 <= y < 128:
                    return pixels[y * 128 + x]
            block = page - 0x18
            if not 0 <= block < 8:
                return None
            block = block * 4 + v // 128 * 2 + u // 128
            byte = self.game[block * 8192 + v % 128 * 64 + u % 128 // 2]
            return byte >> 4 if u & 1 else byte & 15

        return read


class Weapon:
    """The banks, the palettes and the pictures of a weapon program."""

    BLOCK = 0x7000  # of each in the file, first the picture and then the code
    PIECE = "flags x y width height clut tileset left top right bottom".split()

    def __init__(self, program):
        self.program = program
        self.name = f"weapon{program}"
        code = (ROOT / f"src/weapon/w_{program:03d}.c").read_text()
        name = re.search(
            r"g_WeaponCluts\[\] = \{\s*(?:\(u16\*\))?(\w+)", code
        )[1]
        colors = re.search(rf"u16 {name}\[[^=]*= \{{(.*?)\}};", code, re.S)[1]
        self.palettes = {
            i: int(color, 16)
            for i, color in enumerate(re.findall(r"0x[0-9A-F]+", colors))
        }

    def bank(self, number):
        path = ROOT / f"assets/weapon/w_{self.program:03d}_{number}"
        poses = json.loads(path.with_suffix(".animset.json").read_text())
        return {
            i: [tuple(piece[key] for key in self.PIECE) for piece in pose]
            for i, pose in enumerate(poses)
            if pose
        }

    def texture(self, _):
        start = self.program * self.BLOCK
        pixels = (BIN_DIR / "WEAPON0.BIN").read_bytes()[start:]

        def read(page, u, v):
            if page != 0x19 or v >= 128:
                return None
            byte = pixels[v * 128 + u // 2]
            return byte >> 4 if u & 1 else byte & 15

        return read


def shrink(piece):
    """Position and size of a piece, as RenderEntities takes the edges off."""
    flags, x, y, width, height = piece[:5]
    if flags & 4:
        width -= 1
        x += bool(flags & MIRROR_X)
    if flags & 8:
        height -= 1
        y += bool(flags & MIRROR_Y)
    if flags & 0x10:
        width -= 1
        x += not flags & MIRROR_X
    if flags & 0x20:
        height -= 1
        y += not flags & MIRROR_Y
    return x, y, width, height


def join(pieces, texture, unk5a):
    """Palette and color of every point of a pose, and the box around it."""
    points, boxes = {}, []
    for piece in reversed(pieces):  # the first one ends up on top
        flags, palette, page = piece[0], piece[5], piece[6] + unk5a
        x, y, width, height = shrink(piece)
        left, top, right, bottom = (value & 255 for value in piece[7:])
        left += (page & 1) * 128 + bool(flags & 0x10)
        right += (page & 1) * 128 - bool(flags & 4)
        top += (page >> 1 & 1) * 128 + bool(flags & 0x20)
        bottom += (page >> 1 & 1) * 128 - bool(flags & 8)
        boxes.append((x, y, x + width, y + height))
        for j in range(height):
            for i in range(width):
                u = right - 1 - i if flags & MIRROR_X else left + i
                v = bottom - 1 - j if flags & MIRROR_Y else top + j
                color = texture(page >> 2, u & 255, v & 255)
                if color is None:
                    raise ValueError(f"no picture at {page >> 2:x} {u} {v}")
                if color:
                    points[x + i, y + j] = palette * 16 + color
    if not boxes:
        return points, None
    return points, tuple(
        f(box[i] for box in boxes) for i, f in enumerate((min, min, max, max))
    )


@functools.lru_cache(None)
def open_source(name):
    if name.startswith("weapon"):
        return Weapon(int(name.removeprefix("weapon")))
    if name in ("ric", "maria"):
        return Body(name)
    return Player() if name == "dra" else Stage(name)


def palette_of(source, palette, offsets):
    """The colors of a palette and of the ones that come so many after it."""
    palette &= 0x7FFF
    return {
        offset: [
            source.palettes.get((palette + offset) * 16 + i, 0)
            for i in range(16)
        ]
        for offset in sorted(offsets)
    }


def own_palettes(character, pose):
    """What "others" says of a pose, or nothing."""
    number = int(pose.rstrip("+"))
    for poses, own in character.get("others", {}).items():
        if number in poses:
            return own
    return None


def open_poses(character, bank):
    overlay, index = bank.split(":")
    poses = open_source(overlay).bank(int(index))
    if "cut" not in character:
        return poses
    # a primitive takes the first piece of each, and nothing says where to
    return {
        pose: [(0, 0, 0, u2 - u, v2 - v, 0, page, u, v, u2, v2)]
        for pose, ((*_, page, u, v, u2, v2), *_) in poses.items()
    }


def read_shapes(character, bank):
    """{pose: (points, box, mirrored)}, or None if it has no pictures."""
    overlay, index = bank.split(":")
    source = open_source(overlay)
    if hasattr(source, "sprites") and (whole := source.sprites(int(index))):
        return {str(pose): (*shape, False) for pose, shape in whole.items()}
    graphics = character["graphics"]
    if isinstance(graphics, dict):
        if bank not in graphics:
            return None
        graphics = graphics[bank]
    number, unk5a = graphics
    texture = source.texture(number)
    shapes = {}
    for pose, pieces in open_poses(character, bank).items():
        for suffix, layer in (("", 0), ("+", BEHIND)):
            part = [p for p in pieces if p[0] & BEHIND == layer]
            if not part:
                continue
            points, box = join(part, texture, unk5a)
            own = own_palettes(character, str(pose)) or character
            if own["palette"] & 0x8000:  # the same one for all the pieces
                points = {at: value & 15 for at, value in points.items()}
            shapes[f"{pose}{suffix}"] = (
                points,
                box,
                len(part) == 1 and bool(part[0][0] & MIRROR_X),
            )
    for texture_of in read_textures_of(character, bank):
        number = int(texture_of["sprite"])
        if number >= FIRST_PIECE:
            left, top, width, height = texture_of["uv"]
            x, y = texture_of["at"]
            points = {}
            for j in range(height):
                for i in range(width):
                    color = texture(texture_of["page"], left + i, top + j)
                    if color:
                        points[x + i, y + j] = texture_of["row"] * 16 + color
            box = (x, y, x + width, y + height)
            shapes[str(number)] = points, box, False
    return shapes


def read_rectangles(bank):
    """The pieces of a bank without what depends on where its pictures are."""
    overlay, index = bank.split(":")
    return {
        pose: [(*piece[:6], *piece[7:]) for piece in pieces]
        for pose, pieces in open_source(overlay).bank(int(index)).items()
        if pieces
    }


def read_character(name):
    """{pose: (points, box, mirrored)} and the palettes that it uses."""
    character = CHARACTERS[name]
    banks = character["banks"]
    first = open_source(character.get("colors", banks[0].split(":")[0]))
    shapes = read_shapes(character, banks[0])
    offsets = {
        value >> 4
        for pose, (points, *_) in shapes.items()
        if not own_palettes(character, pose)
        for value in points.values()
    }
    colors = palette_of(first, character["palette"], offsets)
    for bank in banks[1:]:
        others = read_shapes(character, bank)
        source = open_source(bank.split(":")[0])
        if others is None:
            same = read_rectangles(bank) == read_rectangles(banks[0])
        elif shown := character.get("shown", {}).get(bank):
            same = all(shapes[str(i)] == others[str(i)] for i in shown)
        else:
            # nobody paints the ones that nobody uses
            same = all(shapes.get(str(i)) == others.get(str(i))
                       for i in character["poses"])
        if "recolored" not in character and source.name != "sel":
            # the ones that the file does not have come from somewhere else
            same &= any(
                all(
                    was == now or not any(now)
                    for was, now in zip(
                        colors.values(),
                        palette_of(source, palette, offsets).values(),
                    )
                )
                for palette in character["palettes"]
            )
        if not same:
            raise ValueError(f"{name}: {bank} is not like the others")
    return shapes, colors


def read_own(name):
    """{pose: palette, palettes and colors} of the poses that have their own."""
    character = CHARACTERS[name]
    source = open_source(character["banks"][0].split(":")[0])
    shapes = read_shapes(character, character["banks"][0])
    found = {}
    for pose, (points, *_) in shapes.items():
        if own := own_palettes(character, pose):
            offsets = {value >> 4 for value in points.values()}
            found[pose] = {
                **own,
                "colors": palette_of(source, own["palette"], offsets),
            }
    return found


def read_drawings(name):
    """{pose: number of its sprite, and where its point is}"""
    overlay, index = CHARACTERS[name]["banks"][0].split(":")
    return open_source(overlay).drawings(int(index))


def find_pieces(poses):
    """Every piece of the VRAM that is in some pose: its page and its box."""
    return sorted({piece[6:11] for pose in poses.values() for piece in pose})


def read_textures_of(character, bank):
    """Where in the VRAM are the poses that a primitive takes from there."""
    if "textures" not in character and "pieces" not in character:
        return []
    graphics = character["graphics"]
    if isinstance(graphics, dict):
        graphics = graphics[bank]
    unk5a = graphics[1]
    poses = open_poses(character, bank)
    textures = []
    for pose in character.get("textures", ()):
        if isinstance(pose, tuple):
            pose, i = pose
            piece = poses[pose][i]
        else:
            (piece,) = poses[pose]
        flags, x, y, width, height, row, page, u, v, *_ = piece
        page += unk5a
        width -= bool(flags & 4)  # the edges that nobody shows
        height -= bool(flags & 8)
        textures.append(
            {
                "sprite": str(pose),
                "page": page >> 2,
                "uv": [
                    (page & 1) * 128 + u,
                    (page >> 1 & 1) * 128 + v,
                    width,
                    height,
                ],
                "at": [x, y],
                "row": row,
            }
        )
    whole = character.get("pieces")
    if whole is True:
        # the place of the entity is not known, so "at" is of the piece
        for i, (page, left, top, right, below) in enumerate(find_pieces(poses)):
            page += unk5a
            textures.append(
                {
                    "sprite": str(FIRST_PIECE + i),
                    "page": page >> 2,
                    "uv": [
                        (page & 1) * 127 + left,
                        (page >> 1 & 1) * 127 + top,
                        right - left,
                        below - top,
                    ],
                    "at": [0, 0],
                    "row": 0,
                }
            )
        return textures
    for i, piece in enumerate(poses.get(whole, ())):
        _, x, y, width, height, row, page, u, v, *_ = piece
        # the game counts only 127 to the other half of the page, so all of it
        # is one point further there
        right, below = page + unk5a & 1, page + unk5a >> 1 & 1
        textures.append(
            {
                "sprite": str(FIRST_PIECE + i),
                "page": page + unk5a >> 2,
                "uv": [right * 127 + u, below * 127 + v, width, height],
                "at": [x - right, y - below],
                "row": row,
            }
        )
    return textures


def read_textures(name):
    character = CHARACTERS[name]
    found = []
    for bank in character["banks"]:  # in some it is on another page
        for texture in read_textures_of(character, bank):
            if texture not in found:
                found.append(texture)
    return found


def rgba(color):
    # alpha 128 is the STP bit, even for the black 0x8000
    alpha = 0 if color == 0 else 128 if color & 0x8000 else 255
    return (*(expand_color(color >> i & 31) for i in (0, 5, 10)), alpha)


def tint(pose):
    number = int(pose.rstrip("+")) + 128 * pose.endswith("+")
    return tuple(expand_color(4 + (number * k + 9) % 27) for k in (7, 11, 16))


def draw(shape, colors, margin, tinted):
    """Picture, map, anchor of a pose: points of the game, one by one."""
    points, (left, top, right, bottom), mirrored = shape
    size = (right - left + 2 * margin, bottom - top + 2 * margin)
    picture = Image.new("RGBA", size)
    colormap = Image.new("L", size, OUTSIDE)
    for (x, y), value in points.items():
        at = (x - left + margin, y - top + margin)
        colormap.putpixel(at, value)
        color = colors[value >> 4][value & 15]
        if tinted:
            picture.putpixel(at, (*tinted, 255) if color else (0, 0, 0, 0))
        else:
            picture.putpixel(at, rgba(color))
    anchor = [margin - left, margin - top]
    if mirrored:
        # The disk keeps it facing the other way. When it turns, the game
        # rounds every point as it was before the mirror.
        picture = picture.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        colormap = colormap.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        anchor[0] = right - 1 + margin
    return picture, colormap, anchor


def export(folder, name, args):
    character = CHARACTERS[name]
    shapes, colors = read_character(name)
    owns = read_own(name)
    folder = folder / name
    folder.mkdir(parents=True, exist_ok=True)
    if any(folder.iterdir()):
        raise ValueError(f"{folder}: must be empty")
    sprites = {}
    for pose, shape in shapes.items():
        if not shape[0]:
            continue
        own = owns.get(pose, {})
        picture, colormap, anchor = draw(
            shape,
            own.get("colors", colors),
            args.margin,
            tint(pose) if args.tinted else None,
        )
        number = pose.replace("+", "-over")
        picture.save(folder / f"{number}.png")
        if not args.tinted:
            colormap.save(folder / f"{number}.map.png")
        sprites[pose] = {
            "anchor": [anchor[0] - args.shift, anchor[1]],
            "scale": [1, 1],
            "psx": True,
            "frames": [f"{number}.png"],
            **({"mirror": True} if shape[2] else {}),
            **own,
        }
    data = {
        "version": 2,
        "banks": character["banks"],
        "palette": character["palette"],
        "palettes": character["palettes"],
        "colors": colors,
        "required": list(sprites),
        "sprites": sprites,
        "textures": read_textures(name),
    }
    text = json.dumps(data, indent=1) + "\n"
    (folder / "sprites.json").write_text(text, encoding="utf-8")
    print(f"{name}: {len(sprites)} poses, palettes {sorted(colors)}")


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter
    )
    parser.add_argument("output", type=Path)
    parser.add_argument("names", nargs="*", metavar="name",
                        help=", ".join(CHARACTERS))
    parser.add_argument("--margin", type=int, default=0)
    parser.add_argument("--shift", type=int, default=0)
    parser.add_argument("--tinted", action="store_true")
    args = parser.parse_args()
    unknown = set(args.names) - set(CHARACTERS)
    if unknown:
        parser.error(f"unknown: {', '.join(sorted(unknown))}")
    try:
        for name in args.names or CHARACTERS:
            try:
                export(args.output, name, args)
            except FileNotFoundError as error:
                if args.names:
                    raise
                print(f"{name}: skipped, there is no {error.filename}")
    except (OSError, ValueError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")


if __name__ == "__main__":
    main()
