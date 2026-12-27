#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Take some files or folders out of an .iso file (ISO 9660).

    scripts/read-iso.py disc.iso <output folder> <path in the disc>...
"""

import struct
import sys
from pathlib import Path

SECTOR = 2048


def entries(disc, sector, size):
    """What a folder has: name, sector, size and whether it is a folder."""
    disc.seek(sector * SECTOR)
    data = disc.read(size)
    at = 0
    while at < len(data):
        length = data[at]
        if not length:  # the rest of this sector is empty
            at = (at // SECTOR + 1) * SECTOR
            continue
        place, count = (struct.unpack_from("<I", data, at + n)[0] for n in (2, 10))
        name = data[at + 33 : at + 33 + data[at + 32]]
        if name not in (b"\0", b"\1"):
            name = name.decode("latin1").split(";")[0]
            if "/" in name or name == "..":
                sys.exit(f"strange name in the disc: {name!r}")
            yield name, place, count, bool(data[at + 25] & 2)
        at += length


def take(disc, sector, size, wanted, path, output):
    for name, place, count, is_folder in entries(disc, sector, size):
        here = path + (name,)
        if not any(here[: len(w)] == w[: len(here)] for w in wanted):
            continue
        if is_folder:
            take(disc, place, count, wanted, here, output)
            continue
        target = output.joinpath(*here)
        target.parent.mkdir(parents=True, exist_ok=True)
        disc.seek(place * SECTOR)
        target.write_bytes(disc.read(count))


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as disc:
        disc.seek(16 * SECTOR)
        volume = disc.read(SECTOR)
        if volume[1:6] != b"CD001":
            sys.exit("this is not an .iso file, or it is compressed")
        sector, size = (struct.unpack_from("<I", volume, 156 + n)[0] for n in (2, 10))
        wanted = [tuple(p.strip("/").split("/")) for p in sys.argv[3:]]
        take(disc, sector, size, wanted, (), Path(sys.argv[2]))


main()
