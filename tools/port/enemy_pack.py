#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Make the art of an enemy, version 2 of sprites.json, out of its paintings.

    /usr/bin/python3 tools/port/enemy_pack.py zombie paintings art/sprites

Reads paintings/novo/final-01.png and so on, one per pose, all of the same
size and with the point of the entity at the same place, and makes
art/sprites/zombie: every picture without the empty space around it, its
NAME.map.png and sprites.json. See spriteart.c for what they are. A painting
that is another one turned around is not stored twice, and one of a pose that is
another one moved can be missing.

The map says what color of the palette every point stands for. The painting
rarely has the edges of the sprite, so it is the color of the painting that
decides, not the grid. When there is a regiao-01.png next to it, that one tells
the material of each point (see "regions" below) and only how light it is
decides among its colors.

    --rehearse   first makes such a folder, which can not be there, out of the
                 sprites of the disk, every point as big as in the paintings.
                 The game has to look as it does without them.
    --only 1 2   those files, when the others are not painted yet
    --cut        takes the paintings that reach the edge of their canvas, which
                 can be missing something

Needs the files that `make extract_assets` leaves in assets, Pillow, OpenCV and
numpy.
"""

import argparse
import json
from pathlib import Path

import cv2
import numpy as np
from PIL import Image

from enemy_sheet import (
    CHARACTERS,
    FIRST_PIECE,
    MIRROR_X,
    MIRROR_Y,
    OUTSIDE,
    find_pieces,
    join,
    numbers,
    open_source,
    read_character,
    read_drawings,
    read_own,
    read_textures,
    shrink,
)
from sprite_sheet import expand_color

SCALE = 16  # points of the painting per game pixel
PIECE_MARGIN = 3  # around a piece that is cut out, in points of the game
REACH = 2  # game pixels that a painting can go beyond a piece of the sprite
FAR = 5  # game pixels, for "guided"
GUIDE = 6000  # what one of them costs there, as the square of a color
HUELESS = 0.35  # up to this part of its lightest channel, a color is a grey
LUMA = np.array([0.299, 0.587, 0.114])  # as the shader

# point: of the entity in the paintings, in game pixels, and size of them.
# ramps: numbers of the map that are the same material, in any order.
# regions: what regiao-NN.png has where each of those is. 0 is nothing.
# palette: the one that it was painted for, if it is not the one of the EInit.
# poses: the painted ones, if some are not. The game draws the others as ever.
# prefix: of the number in the names of the files.
# others: poses with another point and size, and with ramps of their own when
# their palette is another one.
# borrowed: for the ones without a file of their own, the one of another
# character in the same folder: its name, if it is mirrored, how far the sprite
# is from that one, and the numbers.
# guided: a point takes more easily a color that the sprite has close by.
# silver: number of the color of everything painted without a hue, and the
#   middle tone of that in the paintings, for one that is flat in the disk
# over: files with what goes in front of others, like the handle of the whip,
# and a .json that says where the whip comes out of each.
# rope: files with the whip and with what is at the end of it, as they look and
# not in points of the game, and the size, the point and the end of the rope in
# each. steel: the ramps of both. The file of "rings" says where it comes out
# of the handle in every arm, and "ways" which way, also for "over".
# drawings: the files have the number of the sprite, and not the one of the
# pose, and so do the others.
MARIA = {
    "point": (27, 30),
    "size": (60, 62),
    # hair and skin, dress, gold, grey
    "ramps": (numbers(1, 4), (5, 6, 7), (8, 9), numbers(10, 15)),
}
SHOCK = ((1, 11, 8, 12, 9, 13, 14, 15), (6, 5, 4), (7,), (10,), (2, 3))
DRACULA_FIRE = (*numbers(1, 7)[::-1], *numbers(9, 15))
# armour; copper and leather; steel and mail; copper and enamel of the shield
AXE_KNIGHT = (
    (*numbers(1, 6), 15),
    numbers(7, 14),
    (17, 18, 19, *numbers(28, 31)),
    numbers(23, 27),
    (20, 21, 22),
)
PAINTINGS = {
    # bone and steel; green plates; leather and gold; dust; stars
    "blade-master": {
        "point": (51, 43),
        "size": (93, 74),
        "ramps": (
            (*numbers(1, 5), 15),
            (6, 7, 8),
            numbers(10, 14),
            (23, 24, 25),
            numbers(27, 31),
        ),
    },
    # bone, helmet and wood, brass. The long ones, with the arm stretched
    "bone-halberd": {
        "point": (47, 44),
        "size": (78, 68),
        "ramps": (numbers(1, 7), (11, 8, 9, 10), (13, 12), (14,)),
        "others": {
            (16, 17, 18, 19, 20, 21): {
                "point": (78, 34),
                "size": (112, 58),
                "ramps": (numbers(1, 7), (11, 8, 9, 10), (13, 12), (14,)),
            },
        },
    },
    # bone, wood, shield and wing, eye
    "winged-guard": {
        "point": (35, 27),
        "size": (70, 58),
        "ramps": ((11, 10, 9, 8, 6, 5, 4, 3, 1), (7,), (13, 12, 14, 2), (15,)),
    },
    # copper, blue, steel
    "corner-guard": {
        "point": (46, 37),
        "size": (82, 82),
        "ramps": (numbers(1, 4), numbers(5, 7), numbers(8, 15)),
    },
    # bone, fire and mouth, violet; iron of the ball
    "bone-pillar": {
        "point": (27, 33),
        "size": (48, 64),
        "ramps": (
            (15, 1, 2, 3, 4, 5, 6),
            (7,),
            (14, 13, 12, 10, 9, 8),
            (11,),
            (40, 39, 38, 33, 37, 44, 45, 46, 47, 35, 34),
        ),
    },
    "bone-pillar-fire": {
        "point": (4, 4),
        "size": (48, 48),
        "ramps": (numbers(1, 15),),
    },
    # priest: skin and gold, habit; lady: hair, lace, dress; curtain; blades
    "confessional": {
        "point": (19, 32),
        "size": (62, 99),
        "ramps": (
            (6, 7, 3, 8, 4, 9, 5),
            (1, 11, 12, 13, 14, 15),
            (10,),
            (18, 19),
            (17, 22, 23, 25, 24, 26),
            (27, 28, 29, 30, 31),
            (57, 58, 59, 60, 61, 62, 63),
            (50, 51, 52, 53),
            (33, 43, 44, 45, 46, 47),
            (39, 40, 37, 41, 42, 36, 38),
            (65, 75, 76, 77, 78, 79),
            (73, 69, 71, 72, 74, 68, 70),
        ),
    },
    # 1: leather and gold, blade, red, green. 2: horn, green, steel. 3: gold,
    # blade, gem. The shield: gold, red, steel. The spears
    "spectral-sword": {
        "point": (19, 40),
        "size": (40, 82),
        "ramps": (
            numbers(1, 6),
            (7, 12, 13, 14, 15),
            (8,),
            (11, 10, 9),
            (53, 52, 51),
            (55, 54),
            (56, 57, 58, 59, 60, 61, 62, 63),
            numbers(66, 70),
            (65, 71, 76, 77, 78, 79),
            (74, 72, 73),
            (113, 114, 115, 116, 117, 118),
            (119, 120, 121),
            (122, 123, 124, 125, 126, 127),
            numbers(129, 132),
            (136, 138, 139, 140, 141, 142, 143),
        ),
    },
    # steel, wood and leather, bronze, amethyst; then the sword that commands
    "spectral-sword-2": {
        "point": (26, 46),
        "size": (62, 88),
        "ramps": (
            (1, 2, 3, 4, 15, 5, 6),
            (9, 10, 7, 8, 11, 12),
            (13, 14),
            numbers(17, 22),
            (23, 28, 29, 30, 31),
            (24,),
            (27, 26, 25),
        ),
    },
    # gold and leather, gem, blade
    "hunting-girl": {
        "point": (9, 11),
        "size": (20, 60),
        "ramps": (
            (5, 1, 6, 2, 7, 3, 4),
            (8,),
            (15, 9, 10, 11, 12, 13, 14),
            (21, 17, 22, 18, 23, 19, 20),
            (24,),
            (31, 25, 26, 27, 28, 29, 30),
        ),
    },
    # horse, blood, violet, iron; copper, blue, steel; the horse as it leaps
    "valhalla-knight": {
        "point": (53, 51),
        "size": (114, 95),
        "ramps": (
            numbers(1, 6),
            (7, 14),
            (8, 15),
            numbers(9, 13),
            numbers(17, 20),
            numbers(21, 23),
            numbers(24, 31),
            numbers(33, 38),
            (40,),
            numbers(41, 45),
        ),
    },
    # bone and steel, green, gold, eye; stars
    "blade-soldier": {
        "point": (48, 37),
        "size": (64, 60),
        "ramps": (
            (15, 1, 2, 7, 3, 4, 5, 6),
            (8, 9, 10),
            (11, 12, 13),
            (14,),
            numbers(27, 31),
        ),
    },
    # horn, black plumage; blue plumage, eye, yellow
    "crow": {
        "point": (19, 25),
        "size": (36, 46),
        "ramps": (numbers(1, 5), numbers(6, 10), numbers(18, 25), (27,), numbers(28, 31)),
    },
    # skin, eye, snakes
    "medusa-head": {
        "point": (12, 19),
        "size": (34, 32),
        "ramps": (numbers(1, 6), (7,), numbers(8, 11)),
    },
    # silk, lacquer, fire, steel. The spear grows up and down
    "spear-guard": {
        "point": (60, 64),
        "size": (120, 126),
        "ramps": ((1, 2), numbers(3, 7), (8, 9, 10), numbers(11, 15)),
        "others": {
            (36, 37, 38): {
                "point": (18, 24),
                "size": (40, 136),
                "ramps": ((1, 2), numbers(3, 7), numbers(11, 15)),
            },
            (42, 43, 44, 45): {
                "point": (16, 124),
                "size": (34, 152),
                "ramps": ((1, 2), numbers(3, 7), numbers(11, 15)),
            },
        },
    },
    # bone, feathers, leather, horn of the bow
    "bone-archer": {
        "point": (38, 38),
        "size": (60, 62),
        "ramps": (numbers(1, 6), (7, 8), (9, 10, 11), (12, 13, 14)),
    },
    # bone and bronze, green stock, braid, velvet, flash
    "bone-musket": {
        "point": (48, 36),
        "size": (70, 56),
        "ramps": (numbers(1, 6), numbers(7, 9), (10, 15), numbers(11, 14), (50, 52, 53, 54, 63)),
    },
    # bone; barrel; embers of its death; the barrel about to burst
    "skeleton-ape": {
        "point": (33, 43),
        "size": (72, 76),
        "ramps": (
            numbers(1, 6),
            numbers(7, 15),
            numbers(18, 22),
            (23, 24),
            numbers(25, 30),
            numbers(33, 38),
            numbers(39, 47),
        ),
    },
    # plume and fire, violet steel, gold and velvet, blade, hilt. To the left;
    # standing; to the right; flame and trails
    "armor-lord": {
        "point": (90, 30),
        "size": (126, 76),
        "ramps": (
            (*numbers(1, 2), *numbers(41, 47)),
            numbers(3, 8),
            numbers(9, 15),
            numbers(49, 56),
            numbers(57, 63),
        ),
        "others": {
            (1, 2, 3, 4, 5, 6, 7, 8, 9, 18, 19, 30, 34, 35): {
                "point": (42, 62),
                "size": (86, 106),
                "ramps": (
                    (*numbers(1, 2), *numbers(41, 47)),
                    numbers(3, 8),
                    numbers(9, 15),
                    numbers(49, 56),
                    numbers(57, 63),
                ),
            },
            (16, 17, 28, 29): {
                "point": (34, 34),
                "size": (122, 78),
                "ramps": (
                    (*numbers(1, 2), *numbers(41, 47)),
                    numbers(3, 8),
                    numbers(9, 15),
                    numbers(49, 56),
                    numbers(57, 63),
                ),
            },
            (31,): {
                "point": (12, 28),
                "size": (24, 56),
                "ramps": (numbers(74, 79),),
            },
            (32,): {
                "point": (37, 17),
                "size": (89, 41),
                "ramps": (numbers(81, 95),),
            },
            (33,): {
                "point": (43, 40),
                "size": (67, 67),
                "ramps": (numbers(81, 95),),
            },
        },
    },
    # plume and embers, gold, armour; ivory and dust; steel. To the left; up;
    # to the right; the pieces
    "sword-lord": {
        "point": (87, 44),
        "size": (122, 78),
        "ramps": ((1, 2, 13), numbers(3, 7), numbers(8, 12), numbers(18, 23), numbers(24, 29)),
        "others": {
            (9, 10, 14, 15, 25, 26, 27, 28, 30, 31): {
                "point": (56, 98),
                "size": (100, 132),
                "ramps": ((1, 2, 13), numbers(3, 7), numbers(8, 12), numbers(18, 23), numbers(24, 29)),
            },
            (11, 12, 13, 16, 17, 18, 19, 20, 21, 22): {
                "point": (28, 64),
                "size": (116, 98),
                "ramps": ((1, 2, 13), numbers(3, 7), numbers(8, 12), numbers(18, 23), numbers(24, 29)),
            },
            (29, *numbers(32, 39)): {
                "point": (28, 64),
                "size": (64, 98),
                "ramps": ((1, 2, 13), numbers(3, 7), numbers(8, 12), numbers(18, 23), numbers(24, 29)),
            },
        },
    },
    # hair, silver, skin, red, gold and white; tail; mouth and teeth; hide and
    # belly; near feet; far feet; tufts, lit and dark
    "diplocephalus": {
        "point": (37, 40),
        "size": (80, 62),
        "ramps": (
            (1, 2),
            (3, 4, 5, 15),
            numbers(6, 10),
            (13,),
            (14,),
            numbers(17, 21),
            (22, 23, *numbers(25, 30)),
            numbers(33, 39),
            (40, 41, 47),
            numbers(42, 46),
            (*numbers(49, 55), 57, 63),
            (58, 59, 60),
            (*numbers(65, 73), 78, 79),
            numbers(74, 77),
            (*numbers(81, 86), 88),
            numbers(90, 93),
            numbers(97, 104),
            numbers(113, 120),
        ),
    },
    # roots; canopy of the seed; vines; stone; leaves; red of the bud; then
    # the flower, whose red walks through five palettes
    "stone-rose": {
        "point": (38, 34),
        "size": (82, 76),
        "ramps": (
            numbers(1, 5),
            (6, 7, 8),
            numbers(9, 13),
            (*numbers(17, 21), 26, 27, 28),
            numbers(22, 25),
            (29, 30, 31),
            *((*numbers(k + 1, k + 5), k + 14) for k in range(32, 112, 16)),
            *(numbers(k + 7, k + 9) for k in range(32, 112, 16)),
            *(numbers(k + 10, k + 13) for k in range(32, 112, 16)),
            *((k + 15,) for k in range(32, 112, 16)),
        ),
    },
    # copper; eye; belt of embers; iron ball; steel; far leg
    "plate-lord": {
        "point": (19, 20),
        "size": (42, 46),
        "ramps": (
            numbers(1, 9),
            (10,),
            numbers(11, 15),
            numbers(17, 23),
            numbers(24, 31),
            numbers(33, 41),
        ),
    },
    # skin and shadow; fur and horns; eye; fire; ember; wave
    "ctulhu": {
        "point": (81, 74),
        "size": (146, 124),
        "ramps": (
            (1, *numbers(10, 15)),
            numbers(2, 7),
            (9,),
            numbers(19, 31),
            numbers(33, 41),
            numbers(49, 63),
        ),
    },
    # wood, hair
    "marionette": {
        "point": (41, 31),
        "size": (78, 66),
        "ramps": (numbers(1, 5), numbers(6, 9)),
    },
    # cherry wood; rose; glass; green; grey chair; cushion
    "ouija-table": {
        "point": (17, 18),
        "size": (34, 38),
        "ramps": (
            numbers(1, 9),
            (21, 22, 23),
            (17, 24, 25, 29, 30, 31),
            (26, 27, 28),
            numbers(33, 38),
            (41, 42, 44),
        ),
    },
    # bone, fire
    "ghost": {
        "point": (13, 15),
        "size": (30, 28),
        "ramps": (numbers(1, 7), numbers(11, 15)),
    },
    # wood, green, brass, bone
    "skelerang": {
        "point": (28, 65),
        "size": (68, 93),
        "ramps": (numbers(1, 4), (5, 6), (7,), numbers(8, 15)),
    },
    # black, skin and fur, green, blue, pewter
    "flea-man": {
        "point": (11, 15),
        "size": (24, 31),
        "ramps": (
            (1,),
            (2, 3, 4, 5),
            (6, 7, 8, 9, 10),
            (11, 12, 13),
            (14, 15),
        ),
    },
    # bone and its violet shade, green enamel, gold, the eye
    "slinger": {
        "point": (24, 32),
        "size": (46, 58),
        "ramps": (
            (*numbers(1, 6), 15),
            (7,),
            (8, 9, 10),
            (11, 12, 13),
            (14,),
        ),
    },
    # wood, glass, the acid, the red leg; fire, bronze; the glow
    "globe-table": {
        "point": (26, 26),
        "size": (54, 54),
        "ramps": (
            (*numbers(1, 5), 7, 8),
            (6, 15),
            (14,),
            (10, 11, 12),
            (*numbers(17, 23), 31),
            numbers(27, 30),
            numbers(33, 42),
        ),
    },
    # wood, the acid, glass; the warm bowl; fire; olive wood, blue, brass
    "life-tank": {
        "point": (17, 33),
        "size": (63, 69),
        "ramps": (
            numbers(1, 4),
            (5, 6, 7),
            (*numbers(8, 10), *numbers(12, 15)),
            (11,),
            numbers(33, 47),
            (49, *numbers(52, 57)),
            (50, 51, 58, 59),
            numbers(60, 63),
        ),
    },
    # wood, magenta, green, enamel, silver; orb and flame; leather, blue; glow
    "relic-table": {
        "point": (35, 37),
        "size": (72, 86),
        "ramps": (
            (*numbers(1, 4), 9),
            (5,),
            (6, 7),
            (8, 10, 11, 12, 13),
            (14, 15),
            numbers(17, 31),
            numbers(33, 36),
            (37, 42, 43, 44),
            numbers(49, 63),
        ),
    },
    # bronze, glass
    "weapon-bell": {
        "point": (27, 107),
        "size": (54, 126),
        "ramps": (numbers(1, 6), numbers(7, 15)),
        "regions": (85, 170),
    },
    "succubus": {
        "point": (80, 84),
        "size": (160, 160),
        # wings and spikes: grey, red; body: skin, grey, hair; petals; balls;
        # the false Lisa: skin and dress, grey, hair
        "ramps": (
            numbers(1, 11), numbers(12, 15),
            numbers(17, 23), numbers(24, 27), numbers(28, 31),
            numbers(33, 36),
            numbers(49, 52),
            numbers(65, 71), numbers(72, 75), numbers(76, 79),
        ),
    },
    # skin and dress, iron and cloth, hair
    "lisa-chained": {
        "point": (24, 38),
        "size": (48, 76),
        "ramps": (numbers(65, 71), numbers(72, 75), numbers(76, 79)),
    },
    # ochre, grey bone, the brown legs that fly, the spit
    "spittle-bone": {
        "point": (16, 38),
        "size": (36, 48),
        "ramps": (
            numbers(17, 23),
            numbers(25, 31),
            numbers(33, 36),
            numbers(41, 47),
        ),
    },
    # bone, verdigris, the eye
    "skeleton": {
        "point": (24, 32),
        "size": (46, 58),
        "ramps": ((*numbers(1, 6), 15), (7,), (13,)),
    },
    "blood-skeleton": {
        "point": (22, 30),
        "size": (46, 60),
        "ramps": (numbers(1, 11),),
    },
    "richter": {
        "drawings": True,
        "over": "chicote/cabo",
        "ways": ("chicote/direcao", "cabo"),
        "point": (30, 43),
        "size": (66, 71),
        # white and shadows, blue, skin and hair, boots, aura
        "ramps": (numbers(1, 5), (6, 7, 14), numbers(8, 12), (13,), (15,)),
        # the ones that reach the edges of that
        "others": {
            (26, 65, 112, *numbers(122, 124), 126, 127, *numbers(132, 137),
             141, 142, 174): {
                "point": (45, 52),
                "size": (90, 86),
            },
            # the shock: blue and white, gold, grey, green and magenta
            (171, 172): {
                "point": (45, 52),
                "size": (90, 86),
                "ramps": SHOCK,
            },
            (169, 170): {
                "point": (30, 43),
                "size": (66, 71),
                "ramps": SHOCK,
            },
        },
    },
    "richter-whip": {
        "poses": (*numbers(1, 27), 35),
        "rope": (
            ("corpo", (64, 5), (0, 2.5), None),
            ("estrela", (17, 17), (8.5, 8.5), (-4.9, 0)),
        ),
        "steel": (numbers(9, 15),),
        "rings": "braco",
        "ways": ("direcao", "braco"),
        "point": (9, 25),
        "size": (40, 56),
        "ramps": (numbers(1, 5), (6, 7, 14), numbers(8, 12), (13,), (15,)),
        "others": {
            # glass, flame and stopper
            (35,): {
                "point": (8, 8),
                "size": (17, 17),
                "ramps": ((1, 8, *numbers(11, 15)), (5, 6)),
            },
        },
    },
    "richter-cross": {
        "point": (16, 16),
        "size": (33, 33),
        # enamel, then the frame, white in one palette and light blue in the
        # other. The greys of the palette are not in the sprites: they blink
        # with yellow.
        "ramps": ((2, *numbers(9, 14)), (15,)),
        "silver": (15, 0x52B5),
    },
    "richter-talk": {
        "point": (22, 28),
        "size": (46, 62),
        "ramps": (numbers(1, 5), (6, 7, 14), numbers(8, 12), (13,), (15,)),
    },
    "dracula": {
        "point": (36, 14),
        "size": (84, 92),
        # black clothes and gold, red cape, hair and glass, skin, stones; then
        # the black of the meteors, fire and blue lightning
        "ramps": (
            (8, 7, 6, 5, 4),
            (9, 10, 11),
            (13, 14, 1),
            (3, 2, 15),
            (12,),
            (40,),
            tuple(32 + i for i in DRACULA_FIRE),
            numbers(57, 63),
        ),
        "others": {
            numbers(31, 35): {"point": (4, 4), "size": (48, 56)},
            (*numbers(19, 30), *numbers(36, 61)): {
                "point": (26, 28),
                "size": (52, 52),
            },
            # seated, standing up and the glass
            numbers(71, 92): {"point": (30, 56), "size": (60, 72)},
        },
    },
    "dracula-demon": {
        "point": (68, 62),
        "size": (140, 168),
        # his fire, the cursed rain (flame, then band); wine and black, green,
        # membrane, gold
        "ramps": (
            DRACULA_FIRE,
            (*numbers(49, 53), 56, 57, 58),
            (54, 55, *numbers(59, 63)),
            (40, 39, 38, 34, 33),
            (37, 36, 35),
            (41, 42, 43),
            (44, 45, 46, 47),
        ),
        "others": {
            numbers(62, 71): {"point": (52, 20), "size": (60, 40)},
            numbers(72, 79): {"point": (16, 24), "size": (40, 40)},
            numbers(80, 89): {"point": (12, 52), "size": (24, 72)},
        },
    },
    "maria-a": {**MARIA, "prefix": "a"},
    "maria-b": {
        **MARIA,
        "prefix": "b",
        # she listens looking to the other side
        "borrowed": (
            ("maria-a", True, (-7, 0), {
                13: 5, 14: 6, 15: 7, 16: 8, 17: 9, 18: 10, 19: 11, 20: 12,
                21: 13, 22: 14, 23: 16, 24: 17, 25: 18, 26: 19, 27: 20, 28: 21,
                29: 21, 32: 24, 33: 25, 34: 26, 35: 27, 36: 10, 37: 8, 38: 7,
                40: 5,
            }),
        ),
        "ramps": (
            *MARIA["ramps"],
            (17, 22, 23, 24),
            (18, 19, *numbers(27, 31)),
            (20, 21),
            (25, 26),
            numbers(33, 39),
            (40,),
            numbers(41, 47),
        ),
    },
    "maria-nz0": {
        **MARIA,
        "prefix": "n",
        # most of it is as in the other scenes, only in another place
        "borrowed": (
            ("maria-a", False, (9, 0), {
                13: 4, 14: 5, 15: 6, 16: 7, 17: 8, 18: 9, 19: 10, 20: 11,
                21: 12, 22: 13, 23: 14, 24: 16, 25: 17, 26: 18, 27: 19, 28: 20,
                29: 21, 31: 26, 32: 27, 33: 23,
            }),
            ("maria-a", False, (11, 0), {38: 8}),
            ("maria-a", False, (14, 0), {39: 7}),
            ("maria-a", False, (17, 0), {40: 6}),
            ("maria-a", False, (20, 0), {41: 5}),
            ("maria-a", False, (22, 0), {42: 3}),
            ("maria-b", False, (-1, 0), {
                1: 47, 2: 48, 3: 49, 4: 50, 5: 51, 6: 52, 7: 53, 8: 54, 9: 55,
                10: 44, 11: 45, 12: 46,
            }),
            ("maria-b", False, (12, 0), {
                50: 49, 51: 50, 52: 51, 53: 52, 54: 53, 55: 54, 56: 55, 57: 44,
                58: 45, 59: 46, 60: 47, 61: 48,
            }),
        ),
    },
    "maria-child": {
        "point": (24, 40),
        "size": (56, 68),
        # brown, sleeves, bow, hair and skin, dress
        "ramps": (
            (1, 7),
            numbers(2, 5),
            (6,),
            (8, 9, 10, 14, 15),
            (11, 12, 13),
        ),
        "others": {
            # the dragon; then the tiger, the bird and the turtle, that take
            # the colors of Richter
            (25,): {
                "point": (24, 40),
                "size": (56, 68),
                "ramps": (numbers(17, 23), numbers(24, 27), numbers(28, 31)),
            },
            **{
                (pose,): {
                    "point": (24, 40),
                    "size": (56, 68),
                    "ramps": tuple(
                        tuple(row * 16 + color for color in ramp)
                        for ramp in (
                            numbers(1, 5), (6, 7, 14), numbers(8, 12), (13,),
                            (15,),
                        )
                    ),
                }
                for pose, row in ((26, 4), (27, 3), (28, 2))
            },
        },
    },
    "maria": {
        "drawings": True,
        "prefix": "j",
        "point": (32, 50),
        "size": (72, 82),
        # she runs and jumps as in the scenes
        "borrowed": (
            ("maria-a", False, (2, -1), {7: 29}),
            ("maria-a", False, (1, -1), {8: 30}),
            ("maria-a", False, (-2, -1), {9: 31}),
            ("maria-a", False, (-1, 0), {
                10: 33, 12: 34, 14: 35, 16: 36, 18: 37, 20: 38, 22: 39, 24: 32,
            }),
            ("maria-a", False, (-1, -1), {36: 40, 37: 41, 38: 42}),
        ),
        # dark, skin, dress, hair, grey: as the shock changes each of them. The
        # painted hair is closer to the colors of the skin than to its own.
        "ramps": (
            (1,), (2, 3, 4), (5, 6, 7), (8, 9, 11), (10, *numbers(12, 15)),
        ),
        "guided": True,
        # the bones: without the dark grey, that the shock makes green
        "others": {
            (94,): {
                "point": (32, 50),
                "size": (72, 82),
                "ramps": ((1,), numbers(12, 15)),
            },
            # what she has from the Saturn: her hair goes up when she dives
            numbers(124, 144): {"point": (36, 62), "size": (72, 92)},
        },
    },
    # what she calls, all in one folder. Nothing changes their colors.
    "maria-owl": {
        "prefix": "c",
        "poses": numbers(1, 10),
        "point": (16, 20),
        "size": (32, 40),
        "ramps": (numbers(1, 15),),
    },
    "maria-cat": {
        "prefix": "g",
        "poses": (*numbers(1, 8), *numbers(10, 16)),
        "point": (30, 32),
        "size": (52, 38),
        "ramps": (numbers(1, 15),),
        "others": {
            (6, 7, 8): {"point": (88, 76), "size": (96, 82)},
            numbers(10, 16): {"point": (4, 64), "size": (90, 72)},
        },
    },
    "maria-turtle": {
        "prefix": "t",
        "poses": numbers(1, 6),
        "point": (38, 38),
        "size": (76, 66),
        "ramps": (numbers(1, 15),),
        "others": {
            (1,): {"point": (4, 58), "size": (44, 68)},
            (2,): {"point": (70, 70), "size": (140, 140)},
        },
    },
    "maria-cardinal": {
        "prefix": "p",
        "poses": numbers(3, 14),
        "point": (72, 80),
        "size": (146, 96),
        "ramps": (numbers(1, 15),),
        "others": {numbers(3, 8): {"point": (72, 104), "size": (80, 118)}},
    },
    "maria-dragon": {
        "prefix": "d",
        "poses": (1, *numbers(5, 11)),
        "point": (48, 38),
        "size": (88, 90),
        "ramps": (numbers(1, 15),),
        "others": {(1,): {"point": (20, 32), "size": (72, 54)}},
    },
    "maria-doll": {
        "prefix": "b",
        "poses": numbers(1, 9),
        "point": (26, 58),
        "size": (76, 64),
        "ramps": (numbers(1, 15),),
    },
    "zombie": {
        "point": (26, 30),
        "size": (48, 56),
        "ramps": ((3, 4, 5, 6), (10, 11, 12, 13), (1, 2, 8, 9)),
        "regions": (85, 170, 255),
    },
    # armour and plume, then the axe
    "axe-knight": {
        "point": (34, 48),
        "size": (70, 84),
        "ramps": AXE_KNIGHT,
        # without them, the green next to the steel is steel in the blue one
        "regions": (50, 100, 150, 200, 250),
        "others": {
            # the shield: steel and copper, enamel
            (*numbers(1, 15), *numbers(20, 23)): {
                "point": (34, 48),
                "size": (70, 84),
                "ramps": AXE_KNIGHT,
            },
            (16, 17, 18, 19): {
                "point": (44, 50),
                "size": (82, 86),
                "ramps": AXE_KNIGHT,
            },
            # the last blow, of the blue one alone
            (39, 40, 41, 42): {
                "point": (44, 50),
                "size": (82, 86),
                "ramps": AXE_KNIGHT,
            },
            (47,): {
                "point": (34, 48),
                "size": (70, 84),
                "ramps": (numbers(17, 31),),
            },
        },
    },
    "axe-knight-blue": {
        "point": (34, 48),
        "size": (70, 84),
        "ramps": AXE_KNIGHT,
        # without them, the green next to the steel is steel in the blue one
        "regions": (50, 100, 150, 200, 250),
        "others": {
            # the shield: steel and copper, enamel
            (*numbers(1, 15), *numbers(20, 23)): {
                "point": (34, 48),
                "size": (70, 84),
                "ramps": AXE_KNIGHT,
            },
            (16, 17, 18, 19): {
                "point": (44, 50),
                "size": (82, 86),
                "ramps": AXE_KNIGHT,
            },
            # the last blow, of the blue one alone
            (39, 40, 41, 42): {
                "point": (44, 50),
                "size": (82, 86),
                "ramps": AXE_KNIGHT,
            },
            (47,): {
                "point": (34, 48),
                "size": (70, 84),
                "ramps": (numbers(17, 31),),
            },
        },
    },
    "warg": {
        "point": (64, 52),
        "size": (129, 96),
        "ramps": ((10, 1, 2, 3, 4, 5, 6, 7, 8, 9), (11, 12, 13), (14, 15)),
        "regions": (85, 170, 255),
    },
    "bat": {
        "point": (12, 26),
        "size": (25, 52),
        "ramps": (numbers(33, 39), numbers(41, 44), (45, 46), (47,)),
    },
    "bone-scimitar": {
        "point": (43, 43),
        "size": (68, 68),
        "others": {numbers(16, 22): {"point": (12, 14), "size": (24, 28)}},
        "palette": 0x2C6,
        "ramps": ((*numbers(1, 7), 15), (8, 9, 10), (11, 12, 13), (14,)),
        "regions": (60, 120, 180, 240),
    },
    "merman": {
        "prefix": "m",
        "point": (26, 24),
        "size": (52, 54),
        "poses": (*numbers(1, 7), *numbers(11, 25)),
        "ramps": (numbers(1, 6), numbers(9, 12), (13, 14), (7, 8)),
        "regions": (60, 120, 180, 255),
    },
    "merman2": {
        "prefix": "v",
        "point": (22, 26),
        "size": (44, 74),
        "poses": numbers(1, 18),
        # the last one is the skeleton, which has a palette of its own
        "ramps": (
            numbers(1, 7),
            (13, 14, 15),
            (8, 9, 10),
            (12,),
            (11,),
            (65, 66, *numbers(70, 79)),
        ),
        "regions": (60, 120, 180, 200, 255, 40),
    },
    "bloody-zombie": {
        "point": (42, 37),
        "size": (80, 68),
        "ramps": (
            (1, 2, 3, 4),
            (5, 6, 7),
            numbers(8, 13),
            (14,),
            (15,),
            (17, 18, 19, 20),
            (22, 23, 24, 25),
            (26, 27, 28, 29, 30),
            (39, 40, 41),
            (46,),
        ),
    },
    # Blade, Gurkha and Hammer, painted with the colors of the first one
    "blade-gurkha-hammer": {
        "point": (15, 24),
        "size": (32, 46),
        "others": {
            # the hammer; the sword and the kukri
            (18,): {"point": (18, 73), "size": (37, 93)},
            (19, 20): {"point": (10, 37), "size": (24, 63)},
        },
        # plates, gold and grey steel; then plates and gold of the far side;
        # then steel and gold of the weapons
        "ramps": (
            numbers(1, 8),
            numbers(12, 15),
            (9, 10, 11),
            numbers(17, 24),
            numbers(28, 31),
            numbers(33, 41),
            numbers(44, 47),
        ),
        "regions": (40, 80, 120, 160, 200, 230, 255),
    },
    "owl-knight": {
        "point": (60, 40),
        "size": (90, 74),
        "others": {numbers(1, 13): {"point": (21, 38), "size": (47, 66)}},
        "ramps": (
            # the owl: feathers, feet, eye
            (*numbers(1, 7), 15),
            numbers(8, 13),
            (14,),
            # the knight: blue steel and black cloth, red and gold trim
            (*numbers(17, 22), 31),
            (23, 24, 25, 26),
            # the sword and the hilt: steel, gold
            numbers(33, 40),
            numbers(41, 47),
            # the scabbard: brown tip, gold
            numbers(49, 56),
            numbers(57, 63),
            # the trail of the blade, pose 40 only
            numbers(65, 79),
        ),
    },
    "slogra": {
        "point": (82, 36),
        "size": (132, 94),
        "others": {
            # the spear alone, that turns in the air
            (35,): {"point": (40, 22), "size": (78, 46)},
            # the fire of the spear
            numbers(38, 43): {"point": (12, 17), "size": (30, 34)},
        },
        "ramps": (
            # hide and bone, beak, mouth, eye, claws
            numbers(1, 5),
            numbers(6, 9),
            (10, 11, 12),
            (13,),
            (14, 15),
            # the arm painted with the spear; its gold, blue shaft and steel
            numbers(17, 21),
            (23, 24, 25),
            (26, 27, 28),
            (29, 30, 31),
            # the fire
            numbers(33, 38),
        ),
    },
    "gaibon": {
        "point": (54, 60),
        "size": (108, 104),
        # skin, eye, membrane, mouth, horns and claws; then his bones, pose 31
        "ramps": (
            numbers(1, 5),
            (6,),
            (7, 8, 9),
            (10, 11, 12),
            (13, 14, 15),
            numbers(113, 127),
        ),
        "regions": (40, 80, 120, 160, 200, 255),
    },
    "death": {
        "point": (41, 56),
        "size": (87, 100),
        # 51 is in the animation of the arrival, but it is empty in the disk
        "poses": (*numbers(1, 30), *numbers(34, 50), 52, 53, *numbers(55, 58)),
        "others": {
            # the trail of light, then the scythe before he appears
            numbers(45, 50): {"point": (57, 14), "size": (115, 42)},
            (52, 53, 58): {"point": (66, 22), "size": (82, 66)},
        },
        "ramps": (
            # blue robe and its black inside, bone and trim, eyes
            (1, 2, 3, 4, 5, 9),
            (8, 12, 6, 13, 7, 14, 15),
            (10, 11),
            # the scythe: back of the blade, pole and edge, spike
            (23, 17, 18),
            (31, 19, 20, 30, 28, 21, 26, 22),
            (25, 27),
            # the trail
            (*numbers(33, 39), 47),
        ),
    },
    "alucard-axe-armor": {
        "point": (20, 48),
        "size": (72, 76),
        # blue steel, bare steel, plume and leather
        "ramps": (numbers(17, 22), (28, 29, 30, 31), numbers(24, 27)),
    },
}


def expand(color):
    return [expand_color(color >> i & 31) for i in (0, 5, 10)]


def name_of(folder, kind, pose, prefix=""):
    """The number may have leading zeros or not."""
    for digits in (2, 3, 1):
        path = folder / f"{kind}-{prefix}{pose:0{digits}d}.png"
        if path.exists():
            return path
    return None


def canvas_of(painting, number):
    """Point of the entity, size and ramps of the painting of a file."""
    ramps = painting["ramps"]
    for poses, canvas in painting.get("others", {}).items():
        if number in poses:
            painting = canvas
    return painting["point"], painting["size"], painting.get("ramps", ramps)


def find_painting(name, folder, number):
    """Its file, if it is mirrored, and its point and size, or nothing."""
    painting = PAINTINGS[name]
    file = name_of(folder, "final", number, painting.get("prefix", ""))
    if file:
        return file, False, *canvas_of(painting, number)[:2]
    for other, mirrored, (x, y), numbers in painting.get("borrowed", ()):
        if number in numbers:
            prefix = PAINTINGS[other].get("prefix", "")
            file = name_of(folder, "final", numbers[number], prefix)
            (left, top), size, _ = canvas_of(PAINTINGS[other], numbers[number])
            if mirrored:
                left = size[0] - 1 - left
            return file and (file, mirrored, (left - x, top - y), size)
    return None


def find_files(name, shapes, poses, exists):
    """The number of the file of every pose, and how far its point is from the
    one of the pose that the file is for."""
    if "drawings" in PAINTINGS[name]:
        found, first = {}, {}
        for pose, (number, x, y) in read_drawings(name).items():
            if pose in poses:
                left, top = first.setdefault(number, (x, y))
                found[pose] = number, (left - x, top - y)
        return found
    found = {pose: (pose, (0, 0)) for pose in poses}
    moved = {}
    for pose in poses:
        points, (left, top, *_), _ = shapes[str(pose)]
        key = frozenset(
            ((x - left, y - top), color) for (x, y), color in points.items()
        )
        moved.setdefault(key, []).append((pose, left, top))
    for same in moved.values():
        painted = [one for one in same if exists(one[0])]
        for pose, x, y in same if painted else ():
            if not exists(pose):
                number, left, top = painted[0]
                found[pose] = number, (left - x, top - y)
    return found


def read_colors(name):
    """The colors of the disk for the palette of the paintings."""
    painting = PAINTINGS[name]
    character = CHARACTERS[name]
    shapes, colors = read_character(name)
    poses = painting.get("poses", character["poses"])
    own = read_own(name)
    used = {
        value >> 4
        for pose in poses
        if str(pose) not in own
        for value in shapes[str(pose)][0].values()
    }
    colors = {offset: colors[offset] for offset in sorted(used)}
    if "palette" not in painting:
        return shapes, colors
    source = open_source(character["banks"][0].split(":")[0])
    return shapes, {
        offset: [
            source.palettes.get((painting["palette"] + offset) * 16 + i, 0)
            for i in range(16)
        ]
        for offset in colors
    }


def rehearse(name, folder):
    """The sprites of the disk as if they had been painted."""
    painting = PAINTINGS[name]
    shapes, base = read_colors(name)
    own = read_own(name)
    poses = painting.get("poses", CHARACTERS[name]["poses"])
    files = find_files(name, shapes, poses, lambda pose: True)
    for pose in poses:
        if files[pose][1] != (0, 0):
            continue
        points = shapes[str(pose)][0]
        colors = own.get(str(pose), {}).get("colors", base)
        number = files[pose][0]
        (left, top), (width, height), ramps = canvas_of(painting, number)
        picture = np.zeros((height, width, 4), np.uint8)
        region = np.zeros((height, width), np.uint8)
        for (x, y), value in points.items():
            color = colors[value >> 4][value & 15]
            picture[y + top, x + left] = (*expand(color), 255)
            for ramp, material in zip(ramps, painting.get("regions", ())):
                if value in ramp:
                    region[y + top, x + left] = material
        images = {"final": picture}
        if "regions" in painting:
            images["regiao"] = region
        for kind, image in images.items():
            image = image.repeat(SCALE, 0).repeat(SCALE, 1)
            file = f"{kind}-{painting.get('prefix', '')}{number:02d}.png"
            Image.fromarray(image).save(folder / file)


def find_near(points, point, size):
    """Where the sprite has, close by, a piece with each of the palettes."""
    near = {}
    for (x, y), value in points.items():
        at = near.setdefault(value >> 4, np.zeros(size[::-1], np.uint8))
        if 0 <= y + point[1] < size[1] and 0 <= x + point[0] < size[0]:
            at[y + point[1], x + point[0]] = 1
    kernel = np.ones((2 * REACH + 1, 2 * REACH + 1), np.uint8)
    return {
        offset: cv2.dilate(at, kernel).repeat(SCALE, 0).repeat(SCALE, 1) > 0
        for offset, at in near.items()
    }


def find_ramps(points, point, size, ramps):
    """How far every point of the painting is from the closest one of the
    sprite with a color of each ramp, for "guided". Without the numbers that
    the sprite does not have."""
    used = {value & 15 for value in points.values()}
    ramps = [[n for n in ramp if n in used] for ramp in ramps]
    far = []
    for ramp in ramps:
        at = np.ones(size[::-1], np.uint8)
        for (x, y), value in points.items():
            x, y = x + point[0], y + point[1]
            if value & 15 in ramp and 0 <= y < size[1] and 0 <= x < size[0]:
                at[y, x] = 0
        far.append(
            np.full(at.shape, FAR, np.float32)
            if at.all()
            else np.minimum(cv2.distanceTransform(at, cv2.DIST_L2, 3), FAR)
        )
    return ramps, [
        cv2.resize(
            row, None, fx=SCALE, fy=SCALE, interpolation=cv2.INTER_LINEAR
        )
        for row in far
    ]


def find_best(name):
    """For each piece of find_pieces, where it is most in sight: how much of it
    is, the pose, what goes with it there, and its box in texture order."""
    character = CHARACTERS[name]
    bank, graphics = character["banks"][0], character["graphics"]
    overlay, index = bank.split(":")
    source = open_source(overlay)
    number, unk5a = (
        graphics[bank] if isinstance(graphics, dict) else graphics
    )
    texture, poses = source.texture(number), source.bank(int(index))
    best = {}
    for pose in character["poses"]:
        alone = [set(join([p], texture, unk5a)[0]) for p in poses[pose]]
        seen, hidden = [], set()
        for points in alone:  # the first one is on top
            seen.append(points - hidden)
            hidden |= points
        for i, piece in enumerate(poses[pose]):
            part = len(seen[i]) / max(len(alone[i]), 1)
            if part > best.get(piece[6:11], (0,))[0]:
                best[piece[6:11]] = part, pose, seen, i, piece
    return [best[piece] for piece in find_pieces(poses)]


def cut_piece(picture, point, seen, i, piece):
    """The piece as the VRAM has it, out of the painting of a pose, with a
    margin around: all that is closer to it than to the others."""
    far = []
    for points in seen:
        at = np.ones([n // SCALE for n in picture.shape[:2]], np.uint8)
        for x, y in points:
            at[y + point[1], x + point[0]] = 0
        out = cv2.distanceTransform(at, cv2.DIST_L2, 5)
        out = out if points else np.full(at.shape, 1e6, np.float32)
        far.append(cv2.resize(out, None, fx=SCALE, fy=SCALE))
    mine = (np.argmin(far, 0) == i) & (far[i] < PIECE_MARGIN)
    x, y, width, height = shrink(piece)
    flags, left, top, right, below = piece[0], *piece[7:11]
    # from the corner of the piece in the VRAM, without the edges it hides
    from_x = x - bool(flags & 0x10) if not flags & MIRROR_X else (
        x + width + bool(flags & 0x10) - (right - left)
    )
    from_y = y - bool(flags & 0x20) if not flags & MIRROR_Y else (
        y + height + bool(flags & 0x20) - (below - top)
    )
    size = right - left + 2 * PIECE_MARGIN, below - top + 2 * PIECE_MARGIN
    result = np.zeros((size[1] * SCALE, size[0] * SCALE, 4), np.uint8)
    start = [
        (n + p - PIECE_MARGIN) * SCALE
        for n, p in zip((from_x, from_y), point)
    ]
    masked = picture * mine[..., None]
    lows = [max(-n, 0) for n in start]
    ends = [
        min(n * SCALE, whole - s)
        for n, whole, s in zip(size, masked.shape[1::-1], start)
    ]
    result[lows[1] : ends[1], lows[0] : ends[0]] = masked[
        start[1] + lows[1] : start[1] + ends[1],
        start[0] + lows[0] : start[0] + ends[0],
    ]
    if flags & MIRROR_X:
        result = result[:, ::-1]
    if flags & MIRROR_Y:
        result = result[::-1]
    return result


def make_map(
    picture, region, ramps, regions, palette, near, silver=None, far=None
):
    """Number of the color of the palettes that every point stands for."""
    # The game takes one point of the map for many of the painting, so each
    # has to know how light its surroundings are.
    premultiplied = picture.astype(np.float32)
    premultiplied[..., :3] *= premultiplied[..., 3:] / 255
    around = cv2.blur(premultiplied, (SCALE // 4 + 1, SCALE // 4 + 1))
    color = around[..., :3] / np.maximum(around[..., 3:], 1) * 255
    light = (color * LUMA).sum(-1)
    best = np.full(light.shape, np.inf)
    numbers = np.full(light.shape, OUTSIDE, np.uint8)
    for i, (ramp, value) in enumerate(
        zip(ramps, regions or (None,) * len(ramps))
    ):
        for number in ramp:
            if number >> 4 not in near:
                continue
            tone = palette[number]
            if region is None:
                distance = ((color - tone) ** 2).sum(-1)
            else:
                distance = np.where(
                    region == value, abs(light - (tone * LUMA).sum()), np.inf
                )
            if far:
                distance = distance + far[i] * GUIDE
            if len(near) > 1:  # far from its pieces only if nothing else is
                distance = distance + np.where(near[number >> 4], 0, 1e6)
            closer = distance < best
            best[closer] = distance[closer]
            numbers[closer] = number
    if silver:
        lightest = color.max(-1)
        numbers[lightest - color.min(-1) < lightest * HUELESS] = silver[0]
    numbers[picture[..., 3] == 0] = OUTSIDE
    return numbers


def find_box(alpha):
    """What has something in it, in game pixels, with one more around."""
    height, width = (size // SCALE for size in alpha.shape)
    used = alpha.reshape(height, SCALE, width, SCALE).max((1, 3)) > 0
    rows, columns = (np.flatnonzero(used.any(i)) for i in (1, 0))
    return (
        max(int(columns[0]) - 1, 0),
        max(int(rows[0]) - 1, 0),
        min(int(columns[-1]) + 2, width),
        min(int(rows[-1]) + 2, height),
    )


def number_colors(colors):
    return {
        offset * 16 + i: np.array(expand(color), np.float32)
        for offset, row in colors.items()
        for i, color in enumerate(row)
    }


def sort_ramps(ramps, palette):
    return [
        sorted(ramp, key=lambda number: (palette[number] * LUMA).sum())
        for ramp in ramps
    ]


def open_painting(file, size):
    image = Image.open(file)
    if image.size != size or image.mode != "RGBA":
        raise ValueError(f"{file}: must be RGBA, {size}")
    return np.asarray(image)


def is_cut(image):
    """Does it have something in the edge of its canvas?"""
    alpha = np.asarray(image.convert("RGBA"))[..., 3]
    return any(edge.any() for edge in (*alpha[[0, -1]], *alpha[:, [0, -1]].T))


def read_notes(folder, name):
    """What a .json says of every file, or nothing."""
    path = folder / f"{name}.json"
    return json.loads(path.read_text()) if path.exists() else {}


def save(output, name, picture, numbers, box, point, own):
    """Its two files, only what is in the box, and what sprites.json says."""
    left, top, right, bottom = box
    cut = np.s_[top * SCALE : bottom * SCALE, left * SCALE : right * SCALE]
    Image.fromarray(picture[cut]).save(output / f"{name}.png")
    Image.fromarray(numbers[cut]).save(output / f"{name}.map.png")
    return {
        "anchor": [(point[0] - left) * SCALE, (point[1] - top) * SCALE],
        "scale": [SCALE, SCALE],
        "filter": "linear",
        "frames": [f"{name}.png"],
        **own,
    }


def pack(name, source, output, only, cut):
    painting = PAINTINGS[name]
    character = CHARACTERS[name]
    poses = painting.get("poses", character["poses"])
    prefix = painting.get("prefix", "")
    shapes, colors = read_colors(name)
    if silver := painting.get("silver"):
        colors[silver[0] >> 4][silver[0] & 15] = silver[1]
    base = number_colors(colors)
    owns = read_own(name)
    sprites, done = {}, []
    files = find_files(
        name,
        shapes,
        poses,
        lambda pose: find_painting(name, source, pose),
    )
    if unknown := set(only or ()) - {number for number, _ in files.values()}:
        raise ValueError(f"{name} has no {sorted(unknown)}")
    if only:
        files = {pose: f for pose, f in files.items() if f[0] in only}
    wanted = sorted({number for number, _ in files.values()})
    found = {n: find_painting(name, source, n) for n in wanted}
    missing = [n for n in wanted if not found[n]]
    if missing:
        raise ValueError(f"no painting of {missing} in {source}")
    if output.exists():
        raise ValueError(f"{output}: already there")
    over = {
        n: source.parent / f"{painting.get('over')}-{n:03d}.png"
        for n in wanted
    }
    paintings = [file for file, *_ in found.values()]
    paintings += [file for file in over.values() if file.exists()]
    edges = [file.name for file in paintings if is_cut(Image.open(file))]
    if edges and not cut:
        raise ValueError(f"{edges} reach the edge of the canvas, see --cut")
    output.mkdir(parents=True)
    rings = read_notes(source.parent, painting.get("over"))
    arms = read_notes(source.parent, painting.get("rings"))
    file, kind = painting.get("ways", (None, None))
    ways = read_notes(source.parent, file).get(kind, {})
    for pose, (number, (x, y)) in files.items():
        file, mirrored, point, size = found[number]
        ramps = canvas_of(painting, number)[2]
        point = (point[0] + x, point[1] + y)
        size = tuple(length * SCALE for length in size)
        own, palette = {}, base
        if str(pose) in owns:
            own = dict(owns[str(pose)])
            palette = number_colors(own["colors"])
            own["ramps"] = sort_ramps(ramps, palette)
        picture = open_painting(file, size)
        if mirrored:
            picture = picture[:, ::-1]
        if over[number].exists():
            front = open_painting(over[number], size)
            numbers = make_map(front, None, ramps, None, palette, [0])
            box = find_box(front[..., 3])
            sprites[f"{pose}+"] = save(
                output, f"{pose:03d}-over", front, numbers, box, point, own
            )
            if ring := rings.get(str(number)):
                sprites[f"{pose}+"]["ring"] = ring
                sprites[f"{pose}+"]["way"] = ways[str(number)]
        # the same painting, as it is or turned around the point of the entity
        entry = None
        for other, was, there, before in done:
            if own != was:
                continue  # its map can be another one
            if np.array_equal(picture, before):
                left, top = sprites[other]["anchor"]
                left += (point[0] - there[0]) * SCALE
                top += (point[1] - there[1]) * SCALE
                entry = {**sprites[other], "anchor": [left, top]}
            elif (
                np.array_equal(picture, before[:, ::-1])
                and point == there
                and (point[0] * 2 + 1) * SCALE == size[0]
            ):
                entry = {**sprites[other], "mirror": True}
        ring = {}
        if at := arms.get(str(number)):
            ring = {"ring": [at[0] - x, at[1] - y], "way": ways[str(number)]}
        if entry:
            sprites[str(pose)] = entry | ring
            continue
        region = name_of(source, "regiao", number, prefix)
        guide, small = None, [n // SCALE for n in size]
        if painting.get("guided"):
            ramps, guide = find_ramps(
                shapes[str(pose)][0], point, small, ramps
            )
        numbers = make_map(
            picture,
            np.asarray(Image.open(region)) if region else None,
            ramps,
            painting.get("regions"),
            palette,
            find_near(shapes[str(pose)][0], point, small),
            silver,
            guide,
        )
        box = find_box(picture[..., 3])
        sprites[str(pose)] = save(
            output, f"{pose:03d}", picture, numbers, box, point, own | ring
        )
        done.append((str(pose), own, point, picture))
    best = find_best(name) if character.get("pieces") is True else []
    for piece in read_textures(name) if len(files) == len(poses) else ():
        i = int(piece["sprite"]) - FIRST_PIECE
        number = character.get("pieces")
        if number is True:
            _, pose, *rest = best[i]
            file, (x, y) = files[pose]
            file, mirrored, point, size = found[file]
            picture = open_painting(file, tuple(n * SCALE for n in size))
            picture = cut_piece(
                picture[:, ::-1] if mirrored else picture,
                (point[0] + x, point[1] + y),
                *rest,
            )
            # or painted alone, where something always covers it
            alone = source / f"peca-{i:02d}.png"
            if alone.exists():
                picture = open_painting(alone, picture.shape[1::-1])
            numbers = make_map(
                picture, None, painting["ramps"], None, base, [piece["row"]]
            )
            sprites[piece["sprite"]] = save(
                output,
                f"piece-{i}",
                picture,
                numbers,
                find_box(picture[..., 3]),
                (PIECE_MARGIN, PIECE_MARGIN),
                {},
            )
            continue
        if i < 0 or number not in found:
            continue
        point, size, ramps = canvas_of(painting, number)
        file = found[number][0]
        picture = open_painting(
            file.with_stem(f"{file.stem}-{i}"),
            tuple(length * SCALE for length in size),
        )
        near = [piece["row"]]
        numbers = make_map(picture, None, ramps, None, base, near)
        sprites[piece["sprite"]] = save(
            output,
            f"{number:03d}-{i}",
            picture,
            numbers,
            find_box(picture[..., 3]),
            point,
            {},
        )
    rope = []
    for kind, size, point, ring in painting.get("rope", ()):
        own = {**owns["30"]}
        palette = number_colors(own["colors"])
        own["ramps"] = sort_ramps(painting["steel"], palette)
        picture = open_painting(
            source.parent / f"{kind}.png", tuple(n * SCALE for n in size)
        )
        numbers = make_map(picture, None, own["ramps"], None, palette, [0])
        rope.append(
            save(output, kind, picture, numbers, (0, 0, *size), point, own)
        )
        if ring:
            rope[-1]["ring"] = ring
    data = {
        "version": 2,
        "banks": (*character["banks"], *character.get("same", ())),
        "palette": painting.get("palette", character["palette"]),
        "palettes": character["palettes"],
        "colors": colors,
        "ramps": sort_ramps(painting["ramps"], base),
        "required": list(sprites),
        "sprites": sprites,
    }
    textures = [t for t in read_textures(name) if t["sprite"] in sprites]
    if textures:
        data["textures"] = textures
    if rope:
        data["rope"] = rope
    text = json.dumps(data, indent=1) + "\n"
    (output / "sprites.json").write_text(text, encoding="utf-8")
    print(f"{output}: {len(sprites)} poses, {len(done)} pictures")


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter
    )
    parser.add_argument("name", choices=PAINTINGS)
    parser.add_argument("paintings", type=Path)
    parser.add_argument("output", type=Path, help="gets a folder NAME in it")
    parser.add_argument("--rehearse", action="store_true")
    parser.add_argument("--only", type=int, nargs="+")
    parser.add_argument("--cut", action="store_true")
    args = parser.parse_args()
    source = args.paintings / "novo"
    try:
        if args.rehearse:
            source.mkdir(parents=True)  # never over real paintings
            rehearse(args.name, source)
        pack(args.name, source, args.output / args.name, args.only, args.cut)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")


if __name__ == "__main__":
    main()
