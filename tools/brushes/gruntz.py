#!/usr/bin/env python3
"""Writes area<N>tiles.lua for the brushes of Gruntz.

    gruntz.py <directory with WORLDS/AREA<n> and TILES/AREA<n>> <output directory>

Which corners of a tile are under water, up a hill and so on is written by hand in corners.lua. This reads the original
maps and writes how often each tile of the terrain is used and which of them lie next to each other. Pictures of tiles say
which variants don't fit together, for example a slanted corner next to a square one. Needs Pillow and NumPy.
"""
import glob
import json
import os
import re
import sys
from collections import Counter, defaultdict

import numpy as np
from PIL import Image

from wwd import load


def terrain(tile):
    return tile == -2 or 1 <= tile <= 76 and tile not in (37, 38) or 99 <= tile <= 181


def corners():
    """{ "round": { "water": { "0011": [tiles] } } }"""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../res/copy/games/gruntz/brushes/corners.lua")
    text = open(path).read()
    return {shape: {surface: {pattern: [int(tile) for tile in tiles.split(",")]
                              for pattern, tiles in re.findall(r'\["(\d+)"\] = \{([^}]*)\}', patterns)}
                    for surface, patterns in re.findall(r"^        (\w+) = \{(.*?)^        \}", body, re.S | re.M)}
            for shape, body in re.findall(r"^    (\w+) = \{(.*?)^    \}", text, re.S | re.M)}


def pictures(path):
    sheet = Image.open(path + ".png").convert("RGBA")
    result = {}
    for frame in json.load(open(path + ".json"))["frames"]:
        f = frame["frame"]
        picture = Image.new("RGBA", (f["w"], f["h"]), (0, 0, 0, 255))
        picture.alpha_composite(sheet.crop((f["x"], f["y"], f["x"] + f["w"], f["y"] + f["h"])))
        result[int(frame["filename"])] = np.array(picture)[:, :, :3].astype(int)
    return result


def difference(a, b):
    """How much two borders differ, when lines may be off by one pixel."""
    each = np.abs(a[:, None] - b[None]).mean(2)
    far = np.abs(np.arange(len(a))[:, None] - np.arange(len(b))[None]) > 1
    each[far] = 1000
    return (each.min(0).mean() + each.min(1).mean()) / 2


def seams(sets, used, seenRight, seenBelow, tiles):
    """[tile][next] = 1-9 for variants that fit worse than other ones do in the same place, except for the usual ones"""
    tiles = {**tiles, -2: np.zeros_like(tiles[1])}
    right, below = defaultdict(dict), defaultdict(dict)
    for surface, patterns in sets.items():
        inside = {"hill": 1, "dirt": 9, "water": 157, "pit": -2}[surface]
        patterns = {"0000": [1], "1111": [inside], **patterns}
        for name, a in patterns.items():
            for nextName, b in patterns.items():
                for out, seen, i, k, borderA, borderB in (
                        (right, seenRight, (1, 3), (0, 2), np.s_[:, -1], np.s_[:, 0]),
                        (below, seenBelow, (2, 3), (0, 1), np.s_[-1], np.s_[0])):
                    if [name[n] for n in i] != [nextName[n] for n in k]:
                        continue
                    found = {(t, u): difference(tiles[t][borderA], tiles[u][borderB])
                             for t in a for u in b if used[t] and used[u] and t in tiles and u in tiles}
                    for (t, u), value in found.items():
                        cost = min(9, round((value - min(found.values())) / 4))
                        usual = seen[t][u] > 2 and seen[t][u] > min(used[t], used[u]) / 10
                        if cost and not usual:
                            out[t][u] = cost
    return right, below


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
        shape = "round" if area < 5 else "straight"
        seamsRight, seamsBelow = seams(corners()[shape], count, right, below,
                                       pictures("%s/TILES/AREA%d/ACTION" % (source, area)))
        with open("%s/area%dtiles.lua" % (out, area), "w", newline="\n") as f:
            f.write("-- Made from the original maps by tools/brushes/gruntz.py: how often tiles of the terrain are used, and\n"
                    "-- which of them lie next to each other. Seams are pairs that look wrong together, 9 is the worst.\n"
                    "-- -2 is an empty tile.\nreturn {\n    count = {\n")
            items = ["[%d] = %d," % item for item in sorted(count.items())]
            for i in range(0, len(items), 10):
                f.write("        " + " ".join(items[i:i + 10]) + "\n")
            f.write("    },\n")
            for name, pairs in (("right", right), ("below", below), ("seamsRight", seamsRight),
                                ("seamsBelow", seamsBelow)):
                f.write("    %s = {\n" % name)
                for tile, near in sorted(pairs.items()):
                    text = ", ".join("%d, %d" % item for item in sorted(near.items(), key=lambda i: (-i[1], i[0])))
                    f.write("        [%d] = { %s },\n" % (tile, text))
                f.write("    },\n")
            f.write("}\n")


main()
