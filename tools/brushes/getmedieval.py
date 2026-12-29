#!/usr/bin/env python3
"""Writes dungeontiles.lua for the brushes of Get Medieval.

    getmedieval.py <directory with WORLDS/DUNGEON<n>> <output file>

All dungeons share the numbers of tiles, and a tile depends only on what is around it. This reads the original maps and
writes which tile goes with which neighbours.
"""
import glob
import sys
from collections import Counter, defaultdict

from wwd import load

AROUND = [(x, y) for y in (-1, 0, 1) for x in (-1, 0, 1) if x or y]


def kind(tile):
    if tile < 1:
        return "E"
    if tile <= 70:
        return "W"
    if tile <= 73:
        return "H"  # a door in a wall that runs horizontally
    if tile <= 76:
        return "V"
    return "F" if tile <= 128 else "T"  # floor, table


def wall_key(near):
    """Keep in step with wallKey in dungeon.lua."""
    top_left, top, top_right, left, right, bottom_left, bottom, bottom_right = near

    def side(k, door):
        return k if k == door else "F" if k in "FTE" else "W"

    top, bottom, left, right = side(top, "V"), side(bottom, "V"), side(left, "H"), side(right, "H")

    def corner(k, a, b):
        return "." if a != "W" or b != "W" else "F" if k in "FTE" else "W"

    return "".join((corner(top_left, top, left), top, corner(top_right, top, right), left, right,
                    corner(bottom_left, bottom, left), bottom, corner(bottom_right, bottom, right)))


def floor_key(near, x, y):
    """Keep in step with floorKey in dungeon.lua."""
    left, bottom_left, bottom = ({"T": "F", "E": "W"}.get(k, k) for k in (near[3], near[5], near[6]))
    return left + bottom_left + bottom + str(x % 2) + str(y % 2)


def main():
    source, out = sys.argv[1:]
    walls, floors = defaultdict(Counter), defaultdict(Counter)
    for path in sorted(glob.glob(source + "/WORLDS/DUNGEON*/*.WWD")):
        plane = next(p for p in load(path)[0] if p.main)
        kinds = [[kind(t) for t in row] for row in plane.t]
        for y in range(1, plane.h - 1):
            for x in range(1, plane.w - 1):
                near = [kinds[y + j][x + i] for i, j in AROUND]
                tile = plane.t[y][x]
                if kinds[y][x] == "W":
                    walls[wall_key(near)][tile] += 1
                elif kinds[y][x] == "F":
                    floors[floor_key(near, x, y)][tile] += 1
    for name, table in ("walls", walls), ("floors", floors):
        total = sum(sum(c.values()) for c in table.values())
        print(name, len(table), "keys,", total - sum(max(c.values()) for c in table.values()), "of", total, "differ")
    with open(out, "w", newline="\n") as f:
        f.write("-- Made from the original maps by tools/brushes/getmedieval.py: which tile goes with which neighbours.\n"
                "-- dungeon.lua describes the keys.\nreturn {\n")
        for name, table, per_line in ("walls", walls, 6), ("floors", floors, 8):
            f.write("    %s = {\n" % name)
            items = ['["%s"] = %d,' % (k, c.most_common(1)[0][0]) for k, c in sorted(table.items())]
            for i in range(0, len(items), per_line):
                f.write("        " + " ".join(items[i:i + per_line]) + "\n")
            f.write("    },\n")
        f.write("}\n")


main()
