# Writes games/claw/brushes/level<N>shapes.lua: which edges the original maps have around every shape of rock, wall or cave.
#
#   shapes.py <maps> <res/copy>
#
# maps   path of the original maps with %d for the level, e.g. "CLAW/Assets/LEVEL%d/WORLDS/WORLD.WWD"
#
# Needs lua, because materials are described in level<N>.lua. brush/lib/material.lua describes the keys.
import subprocess
import sys
from collections import Counter, defaultdict

from wwd import load

LUA = """
local root, level = arg[1], arg[2]
wmEMPTY, wmFILLED, wmOUTOFBOUND, wmDropDown = -2, -1, -3, 3
local loaded, described = {}, nil
function include(name)
    if name == "brushes" then return function(description) described = description end end
    if name:match("shapes$") then return {} end
    if loaded[name] == nil then
        local path = root .. "/games/claw/brushes/" .. name .. ".lua"
        local file = io.open(path)
        if file then file:close() else path = root .. "/brush/lib/" .. name .. ".lua" end
        loaded[name] = dofile(path)
    end
    return loaded[name]
end
include("level" .. level)
local materials = include("material").describe(described)
for tile, class in pairs(materials.class) do print("class", tile, class) end
for tile in pairs(materials.edges) do print("edge", tile, 0) end
"""


def main():
    maps, root = sys.argv[1:]
    for level in range(1, 15):
        out = subprocess.run(["lua5.4", "-", root, str(level)], input=LUA, capture_output=True, text=True)
        if out.returncode:
            sys.exit(out.stderr)
        classes, edges = {}, {-2}
        for line in out.stdout.splitlines():
            name, tile, value = line.split("\t")
            if name == "class":
                classes[int(tile)] = value
            else:
                edges.add(int(tile))
        if not classes:
            continue
        rows = next(p for p in load(maps % level)[0] if p.main).t
        table, finished = defaultdict(Counter), defaultdict(Counter)
        for y in range(1, len(rows) - 1):
            for x in range(1, len(rows[0]) - 1):
                tile = rows[y][x]
                if tile not in edges:
                    continue
                key = "".join(classes.get(rows[y + j][x + i], "0") for j in (-1, 0, 1) for i in (-1, 0, 1))
                if key != "0" * 9 or tile != -2:
                    table[key][tile] += 1
                    if key[4] != "0" and all(rows[y + j][x + i] != -2 for j in (-1, 0, 1) for i in (-1, 0, 1)):
                        finished[key][tile] += 1
        # Shading inside belongs to edges. Where the author left them out, it's missing too.
        for key, tiles in finished.items():
            if sum(tiles.values()) >= 4:
                table[key] = tiles
        # The same shapes of one material, no matter what is around it.
        alone = defaultdict(Counter)
        for key, tiles in table.items():
            for material in set(key) - {"0"}:
                if key[4] == "0":
                    alone["".join(c if c == material else "0" for c in key)].update(tiles)
        with open("%s/games/claw/brushes/level%dshapes.lua" % (root, level), "w", newline="\n") as f:
            f.write("-- Made from the original map by tools/brushes/shapes.py: what was drawn inside and around every shape, and\n"
                    "-- how often. brush/lib/material.lua describes the keys.\nreturn {\n")
            # Shapes seen only a few times on their own, but well known next to a different material.
            for key, tiles in alone.items():
                known = {t: n for t, n in tiles.items() if t != -2}
                own = sum(n for t, n in table[key].items() if t != -2)
                if own < 4 and sum(table[key].values()) < 40 and known:
                    table[key] = Counter(known)
            for key, tiles in sorted(table.items()):
                # Authors left out edges that nobody sees, so nothing is right only where edges are almost never drawn.
                if key[4] == "0" and tiles[-2]:
                    drawn = sum(tiles.values()) - tiles[-2]
                    same = [alone[k] for k in {"".join(c if c == m else "0" for c in key) for m in set(key) - {"0"}}]
                    same = [t for t in same if sum(t.values()) - t[-2] >= 0.25 * t[-2]]
                    if drawn >= 0.25 * tiles[-2] or same:
                        del tiles[-2]
                    if not tiles:
                        for t in same:
                            tiles.update({k: n for k, n in t.items() if k != -2})
                if not tiles:
                    continue
                most = tiles.most_common(1)[0][1]
                items = sorted(((n, t) for t, n in tiles.items() if n >= most * 0.04), key=lambda i: (-i[0], i[1]))[:12]
                f.write('    ["%s"] = { %s },\n' % (key, ", ".join("%d, %d" % (t, n) for n, t in items)))
            f.write("}\n")
        print(level, len(table), "shapes", len(set(classes.values())), "materials")


main()
