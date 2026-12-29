#!/usr/bin/env python3
"""Writes area<N>tiles.lua for the brushes of Gruntz.

    gruntz.py <directory with WORLDS/AREA<n>> <output directory>

Which corners of a tile are under water, up a hill and so on is written by hand in corners.lua. This reads the original
maps and writes how often each tile of the terrain is used and which of them lie next to each other.
"""
import glob
import re
import sys
from collections import Counter, defaultdict

from wwd import load


def terrain(tile):
    return tile == -2 or 1 <= tile <= 76 and tile not in (37, 38) or 99 <= tile <= 181


def main():
    source, out = sys.argv[1:]
    maps = defaultdict(list)
    for path in sorted(glob.glob(source + "/WORLDS/AREA*/*.WWD")):
        maps[int(re.search(r"AREA(\d)", path).group(1))].append(path)
    for area, paths in sorted(maps.items()):
        count, right, below = Counter(), defaultdict(Counter), defaultdict(Counter)
        for path in paths:
            rows = next(p for p in load(path)[0] if p.main).t
            for y, row in enumerate(rows):
                for x, tile in enumerate(row):
                    if not terrain(tile):
                        continue
                    count[tile] += 1
                    if x + 1 < len(row) and terrain(row[x + 1]):
                        right[tile][row[x + 1]] += 1
                    if y + 1 < len(rows) and terrain(rows[y + 1][x]):
                        below[tile][rows[y + 1][x]] += 1
        with open("%s/area%dtiles.lua" % (out, area), "w", newline="\n") as f:
            f.write("-- Made from the original maps by tools/brushes/gruntz.py: how often tiles of the terrain are used, and\n"
                    "-- which of them lie next to each other. -2 is an empty tile.\nreturn {\n    count = {\n")
            items = ["[%d] = %d," % item for item in sorted(count.items())]
            for i in range(0, len(items), 10):
                f.write("        " + " ".join(items[i:i + 10]) + "\n")
            f.write("    },\n")
            for name, pairs in ("right", right), ("below", below):
                f.write("    %s = {\n" % name)
                for tile, near in sorted(pairs.items()):
                    text = ", ".join("%d, %d" % item for item in sorted(near.items(), key=lambda i: (-i[1], i[0])))
                    f.write("        [%d] = { %s },\n" % (tile, text))
                f.write("    },\n")
            f.write("}\n")


main()
