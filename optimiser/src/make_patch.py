#!/usr/bin/env python3
"""Writes module/patch.txt from the phone's own System UI. Only the maintainer needs it.

Usage: python3 make_patch.py DIR OUT
DIR holds classes2.dex and classes3.dex from SystemUI.apk of A366EXXUCDZIF.
"""
import hashlib
import struct
import sys
import zlib

if len(sys.argv) != 3:
    sys.exit(__doc__)
SOURCE, TARGET = sys.argv[1:]


def uleb(b, o):
    r = s = 0
    while True:
        x = b[o]
        o += 1
        r |= (x & 127) << s
        s += 7
        if x < 128:
            return r, o


class Dex:
    def __init__(self, path):
        with open(path, "rb") as f:
            self.b = bytearray(f.read())
        h = struct.unpack_from("<20I", self.b, 32)
        self.strings, self.types, self.methods, self.class_count, self.classes = h[7], h[9], h[15], h[16], h[17]

    def string(self, i):
        o = struct.unpack_from("<I", self.b, self.strings + 4 * i)[0]
        _, o = uleb(self.b, o)
        return self.b[o:self.b.index(0, o)].decode("utf8", "replace")

    def type(self, i):
        return self.string(struct.unpack_from("<I", self.b, self.types + 4 * i)[0])

    def code(self, cls, name, registers):
        """Offset of the instructions of a method, told apart by its register count."""
        for c in range(self.class_count):
            f = struct.unpack_from("<8I", self.b, self.classes + 32 * c)
            if self.type(f[0]) != cls:
                continue
            o = f[6]
            counts = []
            for _ in range(4):
                v, o = uleb(self.b, o)
                counts.append(v)
            for _ in range(2 * (counts[0] + counts[1])):
                _, o = uleb(self.b, o)
            for count in counts[2:]:
                method = 0
                for _ in range(count):
                    d, o = uleb(self.b, o)
                    method += d
                    _, o = uleb(self.b, o)
                    code, o = uleb(self.b, o)
                    found = self.string(struct.unpack_from("<HHI", self.b, self.methods + 8 * method)[2])
                    if found == name and code and struct.unpack_from("<H", self.b, code)[0] == registers:
                        return code + 16
        sys.exit("missing " + cls + name)


def units(*w):
    return struct.pack("<%dH" % len(w), *w)


def callers(at, reg, text_at):
    """Debug.getCallers() + move-result becomes const-string of a text the method already uses."""
    def edit(get):
        s, i = get(text_at, 2), get(at, 4)
        assert s[0] == 0x1A and i[0] == 0x71 and i[6] == 0x0C and i[7] == reg
        return at, bytes([0x1A, reg]) + s[2:] + units(0, 0)
    return edit


def always_presenting(get):
    """Drops the if-eqz that makes the tiles inactive while the panel is closed."""
    assert get(0x17, 2)[0] == 0x38
    return 0x17, units(0, 0)


def no_callers(get):
    '''The whole method becomes: return " ".'''
    s = get(0xF, 2)
    assert s[:2] == bytes([0x1A, 0]) and get(0x15, 1) == units(0x0111)
    return 0, s + units(0x0011) + units(*[0] * (0x15 - 3))


# class, method, register count, edit
EDITS = {
    "classes2.dex": [
        ("log/QuickPanelLoggerHelper$PanelStateLogger;", "log", 6, callers(0x23, 3, 0x21)),
    ],
    "classes3.dex": [
        ("samsung/quicksetting/ui/panel/QuickSettingSceneViewModel$isPresenting$1;", "invokeSuspend", 6, always_presenting),
        ("qs/animator/QSAnimView;", "nowWithDebugCallers", 3, no_callers),
        ("shade/SecPanelSplitHelper;", "slide$1", 12, callers(8, 1, 6)),
        ("qs/SecQSPanel;", "setVisibility", 5, callers(0x1A, 1, 0x18)),
    ],
}

out = []
for name, edits in EDITS.items():
    dex = Dex(SOURCE + "/" + name)
    before = hashlib.sha256(dex.b).hexdigest()
    rows = []
    for cls, method, registers, edit in edits:
        base = dex.code("Lcom/android/systemui/" + cls, method, registers)
        at, new = edit(lambda a, n: bytes(dex.b[base + 2 * a:base + 2 * (a + n)]))
        o = base + 2 * at
        rows.append((o, bytes(dex.b[o:o + len(new)]), new))
        dex.b[o:o + len(new)] = new
    old = bytes(dex.b[8:32])
    dex.b[12:32] = hashlib.sha1(dex.b[32:]).digest()
    dex.b[8:12] = struct.pack("<I", zlib.adler32(bytes(dex.b[12:])) & 0xFFFFFFFF)
    rows.append((8, old, bytes(dex.b[8:32])))
    out.append(f"dex {name} {before} {hashlib.sha256(dex.b).hexdigest()}")
    out.extend(f"{o} {a.hex()} {b.hex()}" for o, a, b in rows)
with open(TARGET, "w") as f:
    f.write("\n".join(out) + "\n")
