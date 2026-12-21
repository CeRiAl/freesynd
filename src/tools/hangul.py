"""Convert Galmuri11 and Galmuri14 BDF fonts to FreeSynd's packed Hangul bitmap.
Source: https://github.com/quiple/galmuri/tree/main/dist (2.404, SIL OFL 1.1).

Usage: python3 src/tools/hangul.py Galmuri11.bdf Galmuri14.bdf data/lang/hangul.bin
"""
import sys
from pathlib import Path


def convert(source, size):
    glyphs = {}
    for block in source.split("STARTCHAR ")[1:]:
        lines = block.splitlines()
        code = int(lines[1].split()[1])
        if not 0xAC00 <= code <= 0xD7A3:
            continue
        width, height, x, y = map(int, lines[4].split()[1:])
        assert x in (0, 1) and height + y == size and 9 <= width <= size
        rows = bytes.fromhex("".join(lines[6:6 + height]))
        assert len(rows) == 2 * height
        glyphs[code] = rows.ljust(size * 2, b"\0")
    return b"".join(glyphs[c] for c in range(0xAC00, 0xD7A4))


if __name__ == "__main__":
    Path(sys.argv[3]).write_bytes(b"".join(
        convert(Path(path).read_text(encoding="utf8"), size)
        for path, size in zip(sys.argv[1:3], (11, 14))))
