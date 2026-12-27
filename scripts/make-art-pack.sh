#!/usr/bin/env bash
# Puts the new art in the file that play.sh downloads, to attach to a release.
#
#   scripts/make-art-pack.sh <art folder> <output folder>
#
# Writes sotn-hd-art.zip, with a single folder art/ in it, and
# sotn-hd-art.zip.sha256. The names are always these: play.sh looks for them in
# the newest release.
#
# Left out: the light of the blades, which play.sh makes out of the disc of each
# player. Refused: any file that is not a picture or its description, text or
# anything else hidden in a picture, and paths of this computer.
set -euo pipefail
[ $# = 2 ] || { sed -n '2,14p' "$0"; exit 1; }
here=$(cd "$(dirname "$0")/.." && pwd)
art=$(cd "$1" && pwd)
output=$(mkdir -p "$2" && cd "$2" && pwd)
zip=$output/sotn-hd-art.zip
[ ! -e "$zip" ] || { echo "$zip already exists" >&2; exit 1; }
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT

cp -R "$art" "$work/art"
for light in sword-light arc-light arc-light-2; do
    [ ! -d "$work/art/sprites/$light" ] || rm -r "$work/art/sprites/$light"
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
(cd "$work" && find art -type f | LC_ALL=C sort | TZ=UTC zip -qX "$zip" -@)
[ "$(wc -c <"$zip")" -lt 2000000000 ] || echo "warning: GitHub takes files of up to 2 GB" >&2
(cd "$output" && shasum -a 256 sotn-hd-art.zip >sotn-hd-art.zip.sha256)
cat "$zip.sha256"
du -h "$zip"
