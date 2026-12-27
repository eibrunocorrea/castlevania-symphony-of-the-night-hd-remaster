#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""The scene of the fight against Maria, out of the disc of the European PSP.

    maria_fight.py <res/ps of the disc> <src/maria/gen> <src/st/cen/gen>

Writes maria_scenes.h, its four dialogues as the PS1 has them; maria_voices.xa
and .h, what is said in them; and maria_shouts.h, what she says as she fights.
"""
import array
import re
import subprocess
import sys

PSP, MARIA, OUT = sys.argv[1:]
RATE = 37800
SECTOR = 2352
SAMPLES = 18 * 8 * 28  # of a sector, one channel
PAUSE = 24  # sectors of silence, for the PS1 stops a bit after the end

# what is said, by the number that the american PS1 has for it: 2 more than the
# PSP. See at3FileNames in src/dra_psp/63C08.c
VOICES = {
    0x3BA: "190a", 0x3BB: "190b", 0x3BC: "190c", 0x3BD: "190d", 0x3BE: "190e",
    0x3BF: "190f", 0x3C0: "190g", 0x3C1: "190g1", 0x3C2: "201a", 0x3C3: "201b",
    0x3C6: "201d", 0x3C8: "201f", 0x3CB: "202c1", 0x3CE: "202e", 0x3D1: "220a",
    0x3D2: "220b",
}
SCENES = {"before": 0x509B0, "after": 0x50F78, "glasses": 0x51368, "help": 0x51620}
PORTRAITS = {0: 0x80181F40, 1: 0x80182CC0}  # Alucard, Maria
MUSIC = {0x333: 0x336}  # MU_BLOOD_RELATIONS
RESUME = 0x11  # what was playing: after the fight, that is still its music
STAGE_MUSIC = 0x325
# name and arguments of each command, see include/cutscene.h
COMMANDS = {
    0x00: ("END_CUTSCENE", 0), 0x01: ("LINE_BREAK", 0), 0x02: ("SET_SPEED", 1),
    0x03: ("SET_WAIT", 1), 0x05: ("SET_PORTRAIT", 2), 0x06: ("NEXT_DIALOG", 0),
    0x07: ("SET_POS", 2), 0x08: ("CLOSE_DIALOG", 0), 0x09: ("PLAY_SOUND", 2),
    0x0A: ("WAIT_FOR_SOUND", 0), 0x0B: ("SCRIPT_UNKNOWN_11", 0),
    0x10: ("WAIT_FOR_FLAG", 1), 0x11: ("SET_FLAG", 1), 0x13: ("LOAD_PORTRAIT", 5),
    0x14: ("SCRIPT_UNKNOWN_20", 2), 0x15: ("SCRIPT_UNKNOWN_21", 0),
}


COLUMNS = 21  # that fit in the box: the letters of the PSP are narrower


def wrap(text):
    """What somebody says, as [character or command], in lines for the PS1.

    The lines of the PSP stay when the ones that are too long do not make more
    than the four of the box.
    """
    lines = []
    for keep in (True, False):
        words, word = [], []
        for c in text + ["\n"]:
            if c in (" ", "\n"):
                if word:
                    words.append(word)
                if c == "\n" and keep:
                    words.append(None)
                word = []
            else:
                word.append(c)
        lines, line = [], []
        for word in words:
            size = sum(len(c) == 1 for c in line + (word or [])) + 1
            if line and (word is None or size > COLUMNS):
                lines.append(line)
                line = []
            if word:
                line += [" "] * bool(line) + word
        lines += [line] * bool(line)
        if len(lines) <= 4:
            break
    return [c for line in lines for c in line + ["\n"]][:-1]


def read_scene(d, at, name_of_scene):
    out, text = [], []

    def close():
        for c in wrap(text):
            out.append("LINE_BREAK()" if c == "\n" else c if len(c) > 1 else
                       "'%s'" % ("\\" + c if c in "'\\" else c))
        text.clear()

    while True:
        op = d[at]
        at += 1
        if 0x20 <= op < 0x7F:
            text.append(chr(op))
            continue
        name, count = COMMANDS[op]
        a = list(d[at:at + count])
        at += count
        if name in ("PLAY_SOUND", "SCRIPT_UNKNOWN_20"):
            sound = a[0] << 4 | a[1]
            if name == "PLAY_SOUND" and sound >= 0x300:
                sound += 2
                assert sound in VOICES, hex(sound)
            if sound == RESUME and name_of_scene == "glasses":
                sound = STAGE_MUSIC
            a = [hex(MUSIC.get(sound, sound))]
        elif name == "LOAD_PORTRAIT":
            who = a[0] << 12 | a[1] << 8 | a[2] << 4 | a[3]
            a = [hex(PORTRAITS[who]), a[4]]
        elif name == "SET_SPEED":
            a = [2]  # the PSP reads that number and keeps this one
        command = "%s(%s)" % (name, ",".join(map(str, a)))
        if name == "LINE_BREAK":
            text.append("\n")
            continue
        if text and name not in ("NEXT_DIALOG", "CLOSE_DIALOG"):
            text.append(command)  # a pause in the middle, or a voice
            continue
        close()
        out.append(command)
        if name == "END_CUTSCENE":
            return out


FILTERS = ((0, 0), (60, 0), (115, -52), (98, -55))


def encode_unit(samples, old, older):
    """28 samples as XA has them: the header, the nibbles and the last two."""
    best = None
    for number, (a, b) in enumerate(FILTERS):
        p, q, peak = old, older, 0
        for s in samples:
            peak = max(peak, abs(s - ((p * a + q * b + 32) >> 6)))
            p, q = s, p
        shift = 12
        while shift and peak > (7 << (12 - shift)):
            shift -= 1
        for s in (shift, min(shift + 1, 12)):
            p, q, error, nibbles = old, older, 0, []
            scale = 1 << (12 - s)
            for x in samples:
                guess = (p * a + q * b + 32) >> 6
                n = max(-8, min(7, (x - guess + scale // 2) // scale))
                y = max(-32768, min(32767, guess + n * scale))
                error += (x - y) ** 2
                nibbles.append(n & 15)
                p, q = y, p
            if best is None or error < best[0]:
                best = error, number << 4 | s, nibbles, p, q
    return best[1:]


def encode_xa(samples):
    out, old, older = bytearray(), 0, 0
    count = -(-len(samples) // SAMPLES) + PAUSE
    samples = list(samples) + [0] * (count * SAMPLES - len(samples))
    for n in range(count):
        sector = bytearray(SECTOR)
        sector[1:11] = b"\xff" * 10
        sector[15] = 2
        sector[16:24] = bytes((1, 0, 0x64, 0)) * 2  # file 1, channel 0, mono
        for group in range(18):
            base = 24 + group * 128
            for unit in range(8):
                first = (n * 18 * 8 + group * 8 + unit) * 28
                header, nibbles, old, older = encode_unit(
                    samples[first:first + 28], old, older)
                sector[base + 4 + unit] = header
                # the copies of the first and last four
                sector[base + (unit if unit < 4 else unit + 8)] = header
                for k, value in enumerate(nibbles):
                    sector[base + 16 + unit // 2 + k * 4] |= value << 4 * (unit & 1)
        out += sector
    return out


def decode_vag(d):
    out, old, older = array.array("h"), 0, 0
    filters = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))
    for at in range(0, len(d) - 15, 16):
        shift, number, flags = d[at] & 15, d[at] >> 4, d[at + 1]
        if number > 4 or flags == 7:
            break
        a, b = filters[number]
        for k in range(28):
            n = d[at + 2 + k // 2] >> 4 * (k & 1) & 15
            s = ((n - 16 if n > 7 else n) << 12 >> shift) + ((old * a + older * b + 32) >> 6)
            old, older = max(-32768, min(32767, s)), old
            out.append(old)
        if flags & 1:
            break
    return out


def read_header(path):
    return bytes(int(v, 16) for v in re.findall(r"0x([0-9a-f]{2})", open(path).read()))


d = open(PSP + "/PSPBIN/cen.bin", "rb").read()
with open(OUT + "/maria_scenes.h", "w") as f:
    f.write("// clang-format off\n")
    for name, at in SCENES.items():
        f.write("static u8 scene_%s[] = {\n%s,\n};\n" % (name, ",\n".join(read_scene(d, at, name))))

xa = bytearray()
with open(OUT + "/maria_voices.h", "w") as f:
    f.write("// sound, sector, frames of the game\n// clang-format off\n")
    for sound, name in VOICES.items():
        pcm = array.array("h", subprocess.run(
            ["ffmpeg", "-v", "fatal", "-i", "%s/snd_e/XA/%s.at3" % (PSP, name),
             "-ac", "1", "-ar", str(RATE), "-f", "s16le", "-"],
            check=True, stdout=subprocess.PIPE).stdout)
        f.write("{0x%X, %d, %d},\n" % (sound, len(xa) // SECTOR, len(pcm) * 60 // RATE))
        xa += encode_xa(pcm)
open(OUT + "/maria_voices.xa", "wb").write(xa)

# her bank, from tools/maria-sfx: what she says is in the programs 1 and 2
vh, vb = read_header(MARIA + "/voices_vh.h"), read_header(MARIA + "/voices_vb.h")
programs = vh[18] | vh[19] << 8
sizes = array.array("H", vh[32 + 128 * 16 + programs * 16 * 32:][:512])
used = [p for p in range(128) if vh[32 + p * 16]]
with open(OUT + "/maria_shouts.h", "w") as f:
    f.write("// clang-format off\n")
    names = []
    for k in range(16):
        tone = 32 + 128 * 16 + (used.index(1 + k // 8) * 16 + k % 8 * 2) * 32
        vag = vh[tone + 22] | vh[tone + 23] << 8
        first = sum(sizes[:vag]) * 8
        pcm = decode_vag(vb[first:first + sizes[vag] * 8])
        names.append("{shout_%d, LEN(shout_%d)}" % (k, k))
        f.write("static const s16 shout_%d[] = {%s};\n" % (k, ",".join(map(str, pcm))))
    f.write("#define SHOUTS %s\n" % ", ".join(names))
print("%d sectors of voices" % (len(xa) // SECTOR))
