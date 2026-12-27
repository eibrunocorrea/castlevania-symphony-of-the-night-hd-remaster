#!/usr/bin/env bash
# Puts the new art in the files that play.sh downloads, to attach to a release.
#
#   scripts/make-art-pack.sh <art folder> <output folder>
#
# Writes sotn-hd-art.zip, with a single folder art/ in it, and
# sotn-hd-art.zip.sha256. GitHub takes files of up to 2 GB, so what does not fit
# goes in sotn-hd-art-2.zip and so on: each one unpacks over the others, and the
# .sha256 has a line for each. play.sh looks for that file in the newest release
# and gets what it names.
#
# Left out: the light of the blades, which play.sh makes out of the disc of each
# player, and what only shows with the disc of the Saturn, which play.sh does not
# ask for. Refused: any file that is not a picture or its description, text or
# anything else hidden in a picture, and paths of this computer.
set -euo pipefail
[ $# = 2 ] || { sed -n '2,15p' "$0"; exit 1; }
here=$(cd "$(dirname "$0")/.." && pwd)
art=$(cd "$1" && pwd)
output=$(mkdir -p "$2" && cd "$2" && pwd)
for file in "$output"/sotn-hd-art*; do
    [ ! -e "$file" ] || { echo "$file already exists" >&2; exit 1; }
done
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT

cp -R "$art" "$work/art"
for folder in "$work"/art/sprites/{sword-light,arc-light,arc-light-2} \
    "$work"/art/*_sat-* "$work"/art/sprites/{sat1,rsat1}[56]-* \
    "$work"/art/sprites/{alucard-spear,astral-dagger,double-blade-axe} \
    "$work"/art/sprites/{woodland-shield,familiar-yousei,familiar-nose-demon}; do
    [ ! -d "$folder" ] || rm -r "$folder"
done
for folder in "$work"/art/sprites/*/; do # the game does not read it without one
    [ -e "$folder/sprites.json" ] || rm -r "$folder"
done
find "$work" -name .DS_Store -delete
cp "$here/VERSION" "$here/DISCLAIMER.md" "$here/CREDITS.md" "$work/art/"

python3 - "$work/art" <<'PY'
import re, struct, sys
from pathlib import Path

root = Path(sys.argv[1])
PICTURE = {b"IHDR", b"PLTE", b"tRNS", b"IDAT", b"IEND", b"sRGB", b"gAMA", b"pHYs"}
TEXTS = {"sprites.json", "effects.json", "room.json"}
OURS = {"VERSION", "DISCLAIMER.md", "CREDITS.md"}
wrong = []
for path in sorted(p for p in root.rglob("*") if not p.is_dir()):
    name, data = path.relative_to(root), path.read_bytes()
    if path.is_symlink():
        wrong.append(f"{name}: a link")
    elif path.suffix == ".png":
        at, kind = 8, b""
        while kind != b"IEND" and at + 8 <= len(data):
            size, kind = struct.unpack(">I4s", data[at : at + 8])
            at += 12 + size
            if kind not in PICTURE:
                wrong.append(f"{name}: has {kind.decode('latin1')} in it")
        if data[:8] != b"\x89PNG\r\n\x1a\n" or kind != b"IEND" or at != len(data):
            wrong.append(f"{name}: is not a whole picture, or has something after it")
    elif path.name in TEXTS:
        if re.search(rb"/Users/|/home/|/private/|[A-Z]:\\\\|@[a-z0-9-]+\.", data):
            wrong.append(f"{name}: has a path or an address")
    elif str(name) not in OURS:
        wrong.append(f"{name}: is not art")
if wrong:
    sys.exit("\n".join(wrong))
PY

# with the date of the last commit, the same art always gives the same file
day=$(TZ=UTC git -C "$here" log -1 --date=format-local:%Y%m%d%H%M --format=%cd)
find "$work/art" -exec env TZ=UTC touch -t "$day" {} +
(cd "$work" && find art -type f | LC_ALL=C sort >all.txt)
python3 - "$work" <<'PY'
import os, sys

os.chdir(sys.argv[1])
part, size = 1, 0
for name in open("all.txt").read().splitlines():
    size += os.path.getsize(name) + 300  # and what the zip says of it
    if size > 1_900_000_000:
        part, size = part + 1, os.path.getsize(name)
    with open(f"part-{part}.txt", "a") as names:
        names.write(name + "\n")
PY
for names in "$work"/part-*.txt; do
    part=${names##*part-} part=${part%.txt}
    [ "$part" = 1 ] && zip=sotn-hd-art.zip || zip=sotn-hd-art-$part.zip
    (cd "$work" && TZ=UTC zip -qX "$output/$zip" -@ <"$names")
    (cd "$output" && shasum -a 256 "$zip" >>sotn-hd-art.zip.sha256)
done
cat "$output/sotn-hd-art.zip.sha256"
du -h "$output"/sotn-hd-art*.zip
