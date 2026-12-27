#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Letters and panel of the box of the dialogs, for src/pc/dialogart.c.

dialog_pack.py pack <folder of the effects> --font letters.ttf
    makes the PNG of the letters and of the panel and adds them to "dialog" in
    the effects.json of the folder, which already has the frame. The text that
    scrolls after the prologue gets the same letters, in "scrollText"
    (src/pc/screenart.c)
dialog_pack.py measure <folder of the effects>
    measures every line of the US disc in those letters: the widest one, what
    would not fit in the box, and the letters that are missing

The screen of the game has 256 by 240 points in a 4:3 picture, so a point is
wider than it is high: 7.5 by 6 on a screen of 1440 lines, the one that these
measures are for.
"""
import argparse
import json
import re
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[2]
SCREEN = (7.5, 6)  # points of a screen of 1440 lines, per point of the game
SHARP = 1.5  # and how many times more the letters have
PAD = 16
LINE_START = 64  # where a line starts on the screen
BOX_END = 248
FONTS = {
    # height, weight, color, shadow, space between letters, base line
    "text": (56, 500, (238, 234, 224), 4, 0, 7.5),
    "name": (52, 600, (232, 200, 130), 3, 2, 8),
}
# the text that scrolls: that screen has 512 points, and light stone behind it
SCROLL = (92, 500, (238, 234, 224), 7, 1, 12)
SCROLL_SCREEN = (3.75, 6)
CURLY = {"'": "\u2019", "`": "\u2018"}


def write_font(folder, kind, path, look, screen=SCREEN, dark_by=1.9):
    size, weight, color, blur, between, base = look
    font = ImageFont.truetype(str(path), round(size * SHARP))
    font.set_variation_by_axes([weight])
    letters, x, y, row = [], 0, 0, 0
    pad = max(PAD, round(blur * SHARP * 2.5))
    sheet = Image.new("L", (1024 if size < 80 else 2048, 2048))
    for code in range(0x21, 0x7F):
        c = CURLY.get(chr(code), chr(code))
        left, top, right, bottom = font.getbbox(c, anchor="ls")
        w, h = right - left + pad * 2, bottom - top + pad * 2
        if x + w > sheet.width:
            x, y, row = 0, y + row, 0
        ImageDraw.Draw(sheet).text(
            (x + pad - left, y + pad - top), c, fill=255, font=font, anchor="ls")
        advance = (font.getlength(c) / SHARP + between) / screen[0]
        letters.append(
            [code, x, y, w, h, left - pad, pad - top, round(advance, 3)])
        x, row = x + w, max(row, h)
    sheet = sheet.crop((0, 0, sheet.width, y + row))
    letter = Image.new("RGBA", sheet.size, color + (0,))
    letter.putalpha(sheet)
    # each letter with its own, that does not go into the next one
    dark = Image.new("L", sheet.size)
    for _, x, y, w, h, *_ in letters:
        one = Image.new("L", (w, h))
        one.paste(sheet.crop((x, y, x + w, y + h)), (3, 4))
        one = one.filter(ImageFilter.GaussianBlur(blur * SHARP))
        dark.paste(one.point(lambda v: min(255, int(v * dark_by))), (x, y))
    shadow = Image.new("RGBA", sheet.size, (0, 0, 0, 0))
    shadow.putalpha(dark)
    letter.save(folder / f"dialog-{kind}.png")
    shadow.save(folder / f"dialog-{kind}-shadow.png")
    return {
        "picture": f"dialog-{kind}.png",
        "shadow": f"dialog-{kind}-shadow.png",
        "scale": [screen[0] * SHARP, screen[1] * SHARP],
        "base": base,
        "space": round((font.getlength(" ") / SHARP + between) / screen[0], 3),
        "letters": letters,
    }


def write_panel(folder):
    """Make the room behind the text darker, over the blue of the game."""
    t = np.linspace(0, 1, 144)[:, None]
    keep = 2 * (0.34 - 0.10 * t)  # of what the game left, which is already half
    game = np.array((0, 0, 63.5)) * (1 - t)
    want = np.array((10, 14, 62)) * (0.92 - 0.55 * t)
    alpha = 1 - keep
    color = np.clip((want - game * keep) / alpha, 0, 255)
    row = np.hstack([color, alpha * 255]).round().astype(np.uint8)
    Image.fromarray(np.repeat(row[:, None], 8, 1), "RGBA").save(
        folder / "dialog-panel.png")
    return {"panel": "dialog-panel.png"}


def pack(args):
    folder = Path(args.folder)
    manifest = folder / "effects.json"
    root = json.loads(manifest.read_text())
    if "frame" not in root.get("dialog", {}):
        raise SystemExit(f"{manifest}: \"dialog\" has no frame")
    for kind, look in FONTS.items():
        root["dialog"][kind] = write_font(folder, kind, args.font, look)
    root["scrollText"] = write_font(
        folder, "scroll", args.font, SCROLL, SCROLL_SCREEN, 2.6)
    root["dialog"].update(write_panel(folder))
    manifest.write_text(json.dumps(root))
    print(f"{manifest}: the box of the dialogs is ready")


def read_lines():
    """Every line of speech: the file it is in, and the text."""
    token = re.compile(r"'(\\.|[^\\])'|([A-Z_0-9]+)\(")
    for path in sorted(ROOT.glob("src/*/*/gen/cutscene_*.h")):
        if not re.search(r"cutscene_(data|script)", path.name):
            continue
        line = ""
        for letter, command in token.findall(path.read_text()):
            if letter:
                line += letter[-1]
            elif command in ("LINE_BREAK", "NEXT_DIALOG", "SET_PORTRAIT",
                             "CLOSE_DIALOG", "END_CUTSCENE", "HIDE_DIALOG",
                             "SCRIPT_UNKNOWN_15"):
                if line.strip():
                    yield path, line.rstrip()
                line = ""


def measure(args):
    manifest = Path(args.folder) / "effects.json"
    text = json.loads(manifest.read_text())["dialog"]["text"]
    width = {chr(l[0]): l[7] for l in text["letters"]}
    width[" "] = text["space"]
    lines, files, missing = [], set(), set()
    for path, line in read_lines():
        missing |= {c for c in line if c not in width}
        size = sum(width.get(c, 0) for c in line)
        lines.append((LINE_START + size, len(line), path, line))
        files.add(path)
    lines.sort(key=lambda l: -l[0])
    print(f"{len(lines)} lines in {len(files)} files; the box ends at "
          f"point {BOX_END}")
    print("missing letters:", " ".join(sorted(missing)) or "none")
    print("do not fit:", sum(l[0] > BOX_END for l in lines))
    for end, count, path, line in lines[:8]:
        print(f"  ends at {end:.0f} ({count} letters, in 1997 it ended at "
              f"{LINE_START + 8 + count * 8}): {path.parts[-3]}: {line}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    commands = parser.add_subparsers(required=True)
    one = commands.add_parser("pack")
    one.add_argument("folder")
    one.add_argument("--font", required=True)
    one.set_defaults(run=pack)
    one = commands.add_parser("measure")
    one.add_argument("folder")
    one.set_defaults(run=measure)
    args = parser.parse_args()
    args.run(args)
