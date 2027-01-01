#!/usr/bin/env python3
"""Writes tables of tiles for the brushes of Lomax.

    lomax.py <directory with <WORLD>.map.json> <output directory> [world...] [--pictures <directory>]

The ground of each world is made of pieces that follow each other: flat ones, slopes and both ends. WORLDS below tells where to
find each of them by the tiles on its floor, and the script takes the tiles that most of such places have. Trees, stones and other
things are found by their tiles; what they stand on in the maps tells where else they can stand. Of all the ways to draw a thing, or
the place where two pieces of ground meet, it takes the one whose tiles are beside each other in the maps too. Unusual tiles of the
maps can stay beside others when their edges look like the ones of the usual tiles. To compare them it reads the pictures
<WORLD>-tiles-<number>.png and <WORLD>-palettes.png, which needs Pillow. Only numbers of tiles are written, never pictures.

With --check it shows how much of the rooms is explained by these pieces.
"""
import argparse
import functools
import json
import math
import os
from collections import Counter, defaultdict

from PIL import Image

EMPTY = -1
AVOIDED = 20  # the cost of what new ground shouldn't have
FLOOR = 192  # collisions from this one on are floors
SIZE = 16  # pixels of a tile
ALIKE = 0.15  # edges of tiles that look the same: the most that three pixels beside each other differ, 4 is white instead of nothing


def numbers(text):
    """Numbers from a text such as "1-3 7"."""
    result = []
    for part in text.split():
        first, _, last = part.partition("-")
        result += range(int(first), int(last or first) + 1)
    return result


def shifted(text, columns):
    """Rows with so many empty columns on the left."""
    return "\n".join(". " * columns + row for row in text.strip().split("\n"))


def parse(row):
    """Tiles of a floor from left to right: "269 270 ^1 230 231" goes up by a row, "v2" down by two, "*" is any tile, "." none."""
    result, y = [], 0
    for part in row.split():
        if part[0] in "^v":
            y += int(part[1:]) * (1 if part[0] == "v" else -1)
        else:
            result.append((None if part == "*" else EMPTY if part == "." else int(part), y))
    return result


class Piece:
    """Columns of tiles, counted from the floor on the left of them."""

    def __init__(self, name, before, after, columns, **more):
        self.name, self.columns, self.width = name.replace(" ", "-"), columns, len(columns)
        self.before, self.after = before.split() if before else [], after
        self.floor = more.get("floor") or [0] * self.width
        self.rise, self.cost, self.kind = more.get("rise", 0), more.get("cost"), more.get("kind", "g")
        self.again, self.like, self.apart = more.get("again", 0), more.get("like", "").split(), more.get("apart", False)
        self.link, self.kept = more.get("link", False), more.get("kept", False)
        self.level, self.chosen = more.get("level", False), more.get("chosen", False)
        self.bottom = max((max(column) for column in columns if column), default=0)
        # The first row in each column that ends where there is other ground, and what is there instead when it's in the air.
        soft = more.get("soft")
        self.soft = soft if isinstance(soft, list) else \
            [1000 if soft is None else soft + (row or 0 if self.rise else 0) for row in self.floor]
        self.tips = more.get("tips") or [None] * self.width
        self.feet = more.get("feet") or [None] * self.width  # what the floor of other ground looks like below each column
        self.beside = more.get("beside") or {}  # {column: (1 or -1, {row: tile})}, earth in the next column on that side
        self.joints = {}  # {what comes before it: [(-1 or 0 for the column on the left or on the right, row, tile)]}
        self.meets = {}  # see World.meet() and World.joint(): {what comes before it: the same as in joints}

    def ids(self):
        names = [self.name] if self.width == 1 else ["%s/%d" % (self.name, i + 1) for i in range(self.width)]
        return [self.like[i] if i < len(self.like) and self.like[i] != "." else name for i, name in enumerate(names)]


class World:
    def __init__(self, directory, name):
        with open(os.path.join(directory, name + ".map.json")) as file:
            data = json.load(file)
        self.name, self.pieces, self.things, self.rooms, self.only = name, [], [], {}, None
        self.report, self.owned, self.other, self.fill, self.feet, self.stands = [], set(), {}, set(), {}, {}
        self.parts, self.avoided = set(), set()  # see mixed() and avoid()
        self.closed, self.below, self.edges, self.plain, self.talls, self.crowns = {}, None, set(), None, [], []
        self.ropes = []
        tiles = {int(number): tile for number, tile in data.get("tiles", {}).items()}
        self.picture = {number: tile["picture"] for number, tile in tiles.items() if "picture" in tile}
        self.collision = {number: tile.get("collision", 0) for number, tile in tiles.items()}
        for i, room in enumerate(data["rooms"]):
            layer = room["layers"][0]
            if "tiles" in layer:
                self.rooms[i] = [[EMPTY if tile is None or tile < 0 else tile for tile in row] for row in layer["tiles"]]
                self.sets = layer["tileSets"]
        self.raws = defaultdict(set)
        for tile in tiles:
            self.raws[self.picture_of(tile)].add(tile)
        self.uses = Counter(tile for rows in self.rooms.values() for row in rows for tile in row)
        self.places = defaultdict(list)
        for room, rows in self.rooms.items():
            for y, row in enumerate(rows):
                for x, tile in enumerate(row):
                    if tile >= 0:
                        self.places[self.picture_of(tile)].append((room, x, y))

    def picture_of(self, tile):
        return self.picture.get(tile, tile)

    def raw(self, room, x, y):
        rows = self.rooms[room]
        return rows[y][x] if 0 <= y < len(rows) and 0 <= x < len(rows[y]) else None

    def at(self, room, x, y):
        return self.picture_of(self.raw(room, x, y))

    def identity(self, tile):
        """The number of a tile in the editor, which has one list for all tile sets of a map. -2 is a place that has to be empty."""
        stride = 32768 // len(self.sets)
        return (tile >> 16) * stride + (tile & 0xFFFF) if tile >= 0 else tile

    def usual(self, picture, raws):
        """The number for a picture: the picture itself if it's as good to walk on as the ones on the maps."""
        best = raws.most_common(1)[0][0]
        same = lambda a: {-8: 0}.get(a, a)
        mine, wanted = self.collision.get(picture, 0), self.collision.get(best, 0)
        return picture if same(mine) == same(wanted) or mine >= 192 and wanted >= 192 and mine ^ wanted == 8 and mine & 48 == 0 \
            else best

    def most_usual(self, tile):
        """The number that the maps have most often for the picture of a tile."""
        return self.usual(tile, Counter({raw: self.uses[raw] for raw in self.raws[tile] | {tile}}))

    def with_collision(self, picture, wanted):
        """The number of a tile with this picture and ground of the same shape. 192 and 200 are both flat."""
        shape = lambda tile: self.collision.get(tile, 0) & (0xF8 if self.collision.get(tile, 0) >= 192 else 0xFF)
        wanted = wanted & 0xF8 if wanted >= 192 else wanted
        alike = (192, 200) if wanted in (192, 200) else (wanted,)
        found = [tile for tile in sorted(self.raws[picture] | {picture}) if shape(tile) in alike]
        return max(found, key=lambda tile: (shape(tile) == wanted, self.uses[tile])) if found else None

    # What a world is made of

    def cut(self, row, top, bottom, at=0, rooms=None, name="", under=None, known=None, slant=False):
        """Columns that most of the places with such a floor have. `at` is the row of its first tile, counted from the floor on
        the left. `under` takes only places with empty tiles (False) or with tiles (True) in the next row below.
        `known` has rows of tiles that things often stand on, so that most of the places don't show what is there. With `slant` the
        rows from top to bottom are counted from the floor of each column."""
        known = {y: [tile for tile, _ in parse(text)] for y, text in (known or {}).items()}
        cells = parse(row)
        first = next(i for i, (tile, _) in enumerate(cells) if tile not in (None, EMPTY))
        rooms = rooms or self.only
        places = []
        for room, x, y in self.places[cells[first][0]]:
            x, y = x - first, y - cells[first][1]
            if (rooms is None or room in rooms) and \
                    all(tile is None or self.at(room, x + i, y + dy) == tile for i, (tile, dy) in enumerate(cells)):
                below = [self.at(room, x + i, y - at + bottom + 1 + dy * slant) for i, (_, dy) in enumerate(cells)]
                if under is None or all(tile is None or (tile != EMPTY) == under for tile in below):
                    places.append((room, x, y - at))
        if not places:
            raise SystemExit("%s: there is no %s" % (self.name, row))
        self.report.append("%s: %s, %d places" % (self.name, name, len(places)))
        columns = []
        for i, (floor, dy) in enumerate(cells):
            column = {}
            for y in range(top + dy * slant, bottom + 1 + dy * slant):
                pictures, raws = Counter(), defaultdict(Counter)
                for room, px, py in places:
                    raw = self.raw(room, px + i, py + y)
                    if raw is not None and self.picture_of(raw) not in self.owned:
                        pictures[self.picture_of(raw)] += 1
                        raws[self.picture_of(raw)][raw] += 1
                if not pictures:
                    if y in known and known[y][i] is not None:
                        column[y] = known[y][i]
                    continue
                tile = max(pictures, key=lambda one: (pictures[one], one == EMPTY))
                if y == at + dy and floor is not None:
                    tile = floor
                elif y in known and known[y][i] is not None:
                    tile = known[y][i]
                share = pictures[tile] / sum(pictures.values())
                if share < 0.6:
                    self.report.append("%s: %s, column %d, row %d: %s of %d places" % (self.name, name, i + 1, y, dict(
                        pictures.most_common(3)), len(places)))
                if tile != EMPTY:
                    column[y] = self.usual(tile, raws[tile]) if raws[tile] else tile
            columns.append(column)
        return columns

    def piece(self, name, before, after, row, top, bottom, at=0, rooms=None, under=None, known=None, slant=False, skip=0, **more):
        """Ground with this floor that comes after one of the states `before` and leaves the state `after`. Without one of them it
        is an end. The first columns, as many as `skip`, only tell which places to take."""
        columns = self.cut(row, top, bottom, at, rooms, name, under, known, slant)[skip:]
        more.setdefault("floor", [at + dy if tile != EMPTY else None for tile, dy in parse(row)][skip:])
        self.pieces.append(Piece(name, before, after, columns, **more))

    def named(self, name):
        return next(piece for piece in self.pieces if piece.name == name)

    def copy(self, piece, name, before, after, columns):
        """Ground of the same shape as another piece."""
        self.pieces.append(Piece(name, before, after, columns, floor=piece.floor, rise=piece.rise, kind=piece.kind))

    def flat(self, name, row, top, bottom, at=0, rooms=None, under=None, known=None, slant=False, walk=None, **more):
        """Ground that repeats. Each column is a piece of its own, so that anything else can begin after it. With `walk` there are
        bumps in its floor that only some places on the maps have: this is the number of the floor everywhere then."""
        columns = self.cut(row, top, bottom, at, rooms, name, under, known, slant)
        for column in columns if walk else []:
            for y, tile in column.items():
                column[y] = self.with_collision(self.picture_of(tile), walk if y == 0 else 0)
        for i, column in enumerate(columns):
            before = "%s%d" % (name, i) + (" %s%d" % (name, len(columns)) if i == 0 else "")
            self.pieces.append(Piece("%s%d" % (name, i), before, "%s%d" % (name, i + 1), [column], **more))

    def drawn(self, name, before, after, top, text, walk, level=0, flat=False, **more):
        """Ground given by all its rows, the first one is `top`. `walk` has collisions of its floor from left to right, "=" is flat and
        "." none, and `level` is the row where it begins. Rows from `soft` on, counted from the floor, are earth that ends where there
        is other ground, and the last `again` rows repeat down to it. `feet` has pictures of the floor below each of these columns, "."
        is the usual one. With `flat` each column is a piece of its own, and `like` is the name of ground that looks the same to
        things. With `beside` the first column (-1) or the last one (1) isn't a part of it: it's what comes in place of plain earth
        in the ground beside."""
        rows = [[tile for tile, _ in parse(line)] for line in text.strip().split("\n")]
        columns = [{top + y: row[i] for y, row in enumerate(rows) if i < len(row) and row[i] != EMPTY} for i in range(max(map(len, rows)))]
        side = more.pop("beside", 0)
        if side:
            tiles = columns.pop(0 if side < 0 else -1)
            self.fill |= set(tiles.values())
            more["beside"] = {0 if side < 0 else len(columns) - 1: (side, tiles)}
        self.built(name, before, after, columns, walk, level, flat, **more)

    def built(self, name, before, after, columns, walk, level=0, flat=False, **more):
        """Ground given by its columns, see drawn()."""
        floors, height = [], 2 * level + 2  # height is in halves of a tile
        for i, step in enumerate(walk.split()):
            if step[0] in "<>":  # a row higher or lower than the column before
                height += 2 if step[0] == ">" else -2
                step = step[1:]
            kind = 0 if step == "." else 192 if step == "=" else int(step)
            change = {0: 0, 16: 1, 32: 1, 48: 2}[kind & 48] * (-1 if kind & 8 else 1)
            row = min(height, height + change) // 2 if change else height // 2 - 1
            height += change
            for y, tile in columns[i].items():
                wanted = kind if y == row else 0
                columns[i][y] = self.with_collision(tile, wanted)
                if columns[i][y] is None:
                    raise SystemExit("%s: %s has no tile like %d with collision %d" % (self.name, name, tile, wanted))
            floors.append(None if step == "." else row if more.get("rise") else 0)  # grass that sinks a bit counts as flat
        floors += [None] * (len(columns) - len(floors))
        if "feet" in more:
            feet = [tile if tile != EMPTY else None for tile, _ in parse(more["feet"])]
            for tile in set(feet) - {None}:
                self.other.setdefault(tile, set()).update(self.picture_of(floor) for floor in self.feet)
                self.edges.add(tile)
            more["feet"] = [tile and self.with_collision(tile, 192) for tile in feet] + [None] * (len(columns) - len(feet))
        like = more.pop("like", "")
        if flat:
            for i, column in enumerate(columns):
                states = "%s%d" % (name, i) + (" %s%d" % (name, len(columns)) if i == 0 else "")
                self.pieces.append(Piece("%s%d" % (name, i), states, "%s%d" % (name, i + 1), [column],
                                         like=like and "%s%d" % (like, i), **more))
        else:
            self.pieces.append(Piece(name, before, after, columns, floor=more.pop("floor", floors), like=like, **more))
        for piece in self.pieces[-(len(columns) if flat else 1):]:
            for column, soft, tip in zip(piece.columns, piece.soft, piece.tips):
                self.fill |= {self.picture_of(tile) for y, tile in column.items() if y >= soft}
                self.fill |= {tile for tile in tip or [] if tile != EMPTY}

    def instead(self, usual, other):
        """Pictures of the ground that sometimes are there in place of the usual ones. They are recognized, but never drawn."""
        usual, other = numbers(usual), numbers(other)
        assert len(usual) == len(other)
        for one, two in zip(usual, other):
            self.other.setdefault(two, set()).add(one)

    def close(self, usual, other, below):
        """What the lowest tiles of the ground look like in rooms where everything below it is filled with a tile."""
        self.instead(usual, other)
        self.closed, self.below = dict(zip(numbers(usual), numbers(other))), below

    def earth(self, tiles):
        """Other pictures that can be in the earth below ground, such as stones."""
        self.fill |= set(numbers(tiles))

    def foot(self, usual, other):
        """The floor of ground where earth of other ground above goes down to it."""
        self.instead(usual, other)
        for one, two in zip(numbers(usual), numbers(other)):
            for tile in {one} | self.raws[one]:
                self.feet[tile] = self.with_collision(two, self.collision.get(tile, 0)) or two

    def find_stands(self):
        """Which floors earth with a tip can stand on, what they look like then, and the last tile above them if it isn't the usual one."""
        found = defaultdict(Counter)
        for room, chains in self.grounds.items():
            floors = {(x + i, y + piece.floor[i]): piece.columns[i].get(piece.floor[i]) for chain in chains for piece, x, y in chain
                      for i in range(piece.width) if piece.floor[i] is not None}
            for piece, x, y in (part for chain in chains for part in chain):
                for i, column in enumerate(piece.columns):
                    row = piece.soft[i]
                    while piece.tips[i] and column.get(row) is not None and self.at(room, x + i, y + row) in self.fill:
                        row += 1
                    floor, there = floors.get((x + i, y + row)), self.at(room, x + i, y + row)
                    if piece.tips[i] and row > piece.soft[i] and floor is not None and there is not None and there not in self.owned:
                        last, tiles = self.picture_of(column[row - 1]), tuple(self.raw(room, x + i, y + row - up) for up in range(2))
                        found[last, self.picture_of(floor)][tiles] += 1
        for (last, floor), both in sorted(found.items()):
            above = self.picture_of(both.most_common(1)[0][0][1])
            raws = Counter({foot: count for (foot, one), count in both.items() if self.picture_of(one) == above})
            foot = self.picture_of(raws.most_common(1)[0][0])
            self.stands.setdefault(last, {})[floor] = self.usual(foot, raws), None if above == last else above
            if foot not in self.where:
                self.other.setdefault(foot, set()).add(floor)

    def is_like(self, picture, usual):
        return picture == usual or usual in self.other.get(picture, ())

    def thing(self, name, tiles, **more):
        """Something that stands on the ground, by its tiles. These don't count when pieces that come later are made. `top` is a tile
        that has to be there, when some of the others are in other things too. `common` takes the shape that most of them have and not
        the biggest one, which can be two of them side by side. `without` are tiles that are beside it only where it's a part of something
        bigger. `odd` is how many neighbours that it doesn't have in the maps it can have on average, where these were looked at and
        nobody sees them."""
        self.things.append(dict(name=name, tiles=set(numbers(tiles)), **more))
        self.owned |= self.things[-1]["tiles"]

    def not_ground(self, tiles):
        """Tiles of what no brush can draw yet. They don't count when pieces are made."""
        self.owned |= set(numbers(tiles))

    def mixed(self, tiles):
        """Floors with a part of a thing on them, such as grass around a trunk. They aren't there just because two pieces meet."""
        self.parts |= set(numbers(tiles))

    def meet(self, before, after, tile):
        """The last floor of some pieces where others come after them, for those that the maps don't have together."""
        for name in after.split():
            self.named(name).meets.update(dict.fromkeys(before.split(), [(-1, 0, tile)]))

    def joint(self, before, after, *cells):
        """The same for more tiles: (-1 or 0 for the column on the left or on the right, row, tile). The maps have it only once, or
        beside other pieces that end in the same way."""
        for name in after.split():
            self.named(name).meets.update(dict.fromkeys(before.split(), cells))

    def avoid(self, before, after):
        """Pieces that don't fit after what ends like this, and that the maps only have there next to something else. New ground never has
        them as long as there is another way, but on a map they are still recognized."""
        self.avoided |= {(state, name) for state in before.split() for name in after.split()}

    # Reading ground from a map, to find out what things stand on and what isn't known yet

    def learn(self):
        self.where = defaultdict(list)
        for piece in self.pieces:
            for i, column in enumerate(piece.columns):
                for y, tile in column.items():
                    self.where[self.picture_of(tile)].append((piece, i, y))
        self.grounds = {room: self.read(room) for room in self.rooms}

    def learn_other(self):
        """Finds pictures that the ground has in some places instead of the usual ones, such as other grass or its shadow on
        something below."""
        found, floors, earth = defaultdict(Counter), set(), set()
        for room, chains in self.grounds.items():
            seen = set()
            for piece, x, y in (part for chain in chains for part in chain):
                for i, column in enumerate(piece.columns):
                    for dy, tile in column.items():
                        now, usual, place = self.at(room, x + i, y + dy), self.picture_of(tile), (x + i, y + dy)
                        if now is not None and now != EMPTY and place not in seen and not self.is_like(now, usual) \
                                and not (now in self.edges and dy >= piece.soft[i]) \
                                and now not in self.owned and now not in self.fill and now not in self.where:
                            seen.add(place)
                            found[now][usual] += 1
                            if self.collision.get(self.raw(room, x + i, y + dy), 0) >= FLOOR:
                                floors.add(now)
        count = 0
        for now, usual in sorted(found.items()):
            here = sum(usual.values())
            if here >= 2 and here * 2 >= len(self.places[now]):
                for one, times in usual.items():
                    if times * 4 >= here:
                        self.other.setdefault(now, set()).add(one)
                        if one in self.fill and now not in floors:
                            earth.add(now)
                count += 1
        self.fill |= earth
        self.report.append("%s: %d other pictures of the ground" % (self.name, count))
        return count > 0

    def learn_other_things(self):
        """The same for things, whose tiles can be mixed with what is beside them."""
        found = defaultdict(Counter)
        for thing in self.things:
            seen = set()
            for _, cells, _ in thing["on"]:
                usual = {place: self.picture_of(tile) for place, tile in cells.items()}
                for room, x, y in {(room, x - dx, y - dy) for (dx, dy), one in usual.items() for room, x, y in self.places[one]}:
                    now = {place: self.at(room, x + place[0], y + place[1]) for place in usual}
                    if sum(now[place] == usual[place] for place in usual) < 0.6 * len(usual):
                        continue
                    for (dx, dy), one in now.items():
                        if one is not None and one != EMPTY and one not in self.owned and one not in self.fill and one not in self.where \
                                and not self.is_like(one, usual[dx, dy]) and (room, x + dx, y + dy) not in seen:
                            seen.add((room, x + dx, y + dy))
                            found[one][usual[dx, dy]] += 1
        count = 0
        for now, usual in sorted(found.items()):
            if sum(usual.values()) * 2 >= len(self.places[now]):
                self.other.setdefault(now, set()).update(usual)
                count += 1
        self.report.append("%s: %d other pictures of things" % (self.name, count))

    def match(self, piece, room, x, y):
        good = count = 0
        for i, column in enumerate(piece.columns):
            top, soft = min(column, default=0), piece.soft[i]
            for dy, tile in column.items():
                now = self.at(room, x + i, y + dy)
                if now is not None:
                    is_good, weight = self.is_like(now, self.picture_of(tile)), 2 if dy < top + 4 else 1
                    if dy >= soft and (now not in self.fill and now != EMPTY or dy >= soft + 4):
                        break
                    good += is_good * weight
                    count += weight if is_good or now not in self.owned else 0
        return good, count

    def read(self, room):
        """All ground in a room: lists of (piece, x, y)."""
        rows, seen, chains, known = self.rooms[room], set(), [], set()
        for y in range(len(rows)):
            for x in range(len(rows[y])):
                tile = self.at(room, x, y)
                places = [place for one in {tile, *self.other.get(tile, ())} for place in self.where.get(one, ())]
                if (x, y) in seen or not places:
                    continue
                best = None
                for piece, i, dy in places:
                    good, count = self.match(piece, room, x - i, y - dy)
                    if good >= 3 and good >= 0.7 * count and (not best or (good / count, good) > best[0]):
                        best = (good / count, good), piece, x - i, y - dy
                if not best or best[1:] in known:
                    continue
                chain = [best[1:]]
                while chain[-1][0].after and chain[-1][1] + chain[-1][0].width < len(rows[0]):
                    piece, left, top = chain[-1]
                    found = self.follow(room, left + piece.width, top + piece.rise, piece.after, None)
                    if not found:
                        break
                    chain.append(found)
                while chain[0][0].before and chain[0][1] > 0:
                    found = self.follow(room, chain[0][1], chain[0][2], None, chain[0][0].before)
                    if not found:
                        break
                    chain.insert(0, found)
                chains.append(chain)
                for part in chain:
                    known.add(part)
                    self.mark(seen, room, *part)
        return chains

    def mark(self, seen, room, piece, x, y):
        for i, column in enumerate(piece.columns):
            for dy, tile in column.items():
                if self.is_like(self.at(room, x + i, y + dy), self.picture_of(tile)):
                    seen.add((x + i, y + dy))
            for dy in range(piece.soft[i], 200):
                if self.at(room, x + i, y + dy) not in self.fill or dy > max(column) and (not piece.again or max(column) < piece.bottom):
                    break
                seen.add((x + i, y + dy))

    def follow(self, room, x, y, state, states):
        best = None
        for piece in self.pieces:
            if state and state in piece.before or states and piece.after in states:
                left, top = (x, y) if state else (x - piece.width, y - piece.rise)
                good, count = self.match(piece, room, left, top)
                if good >= 0.6 * count and (count == 0 or good) and (not best or (good / max(count, 1), good) > best[0]):
                    best = (good / max(count, 1), good), piece, left, top
        return best and best[1:]

    def weigh(self):
        """What is rare in the maps after what comes before it costs more, so that new ground is like the one in them."""
        uses = defaultdict(Counter)
        for chain in (chain for chains in self.grounds.values() for chain in chains):
            for i, (piece, _, _) in enumerate(chain):
                if i or not piece.before:
                    uses[chain[i - 1][0].after if i else "the first " + piece.kind][piece] += 1
        for piece in self.pieces:
            states = piece.before or ["the first " + piece.kind]
            self.report.append("%s: %s, %s" % (self.name, piece.name, ", ".join(
                "%d of %d after %s" % (uses[state][piece], sum(uses[state].values()), state) for state in states)))
            if piece.cost is None:
                piece.cost = [round(math.log(max([1, *uses[state].values()]) / max(uses[state][piece], 0.5)), 1)
                              + (AVOIDED if (state, piece.name) in self.avoided else 0) for state in states]

    def join(self):
        """Ground can look different where two pieces of it meet, for example when the end of a platform comes in place of a stone and a
        half of this stone would stay. Such tiles are the ones that most of these places in the maps have."""
        self.lay_out()
        column = lambda piece, i, rise: {y - rise: tile for y, tile in piece.columns[i].items() if y < piece.soft[i]}
        look = lambda cells: {row: self.picture_of(tile) for row, tile in cells.items()}
        votes, before, after = defaultdict(Counter), defaultdict(Counter), defaultdict(Counter)
        beside = defaultdict(Counter)  # tiles near a joint that neither of its pieces has, such as the end of a root
        for room, chains in self.grounds.items():
            for chain in chains:
                for (one, _, _), (other, x, y) in zip(chain, chain[1:]):
                    before[other][one] += 1
                    after[one][other] += 1
                    left, right = look(column(one, -1, one.rise)), look(column(other, 0, 0))
                    for row in {*left, *right}:
                        now = self.at(room, x - 1, y + row), self.at(room, x, y + row)
                        if None not in now and not (self.owned | self.parts) & {*now}:
                            votes[left.get(row, EMPTY), right.get(row, EMPTY)][now] += 1
                            votes[one, other, row][now] += 1
                    rows = sorted({*left, *right}) or [0]
                    for row in range(rows[0] - 2, rows[-1] + 3):
                        for i, own in (-1, left), (0, right):
                            if row not in own and row < (one.soft[-1] - one.rise if i else other.soft[0]):
                                beside[(*left.items(), 0, *right.items()), i, row][self.at(room, x + i, y + row)] += 1
        count = 0
        for one in self.pieces:
            for other in self.pieces:
                if not one.after or one.after not in other.before:
                    continue
                left, right = column(one, -1, one.rise), column(other, 0, 0)
                rows = sorted({*left, *right})
                sides = [None, look(left), look(right), None]
                if one.width > 1:
                    sides[0] = look(column(one, -2, one.rise))
                elif before[one]:
                    near = before[one].most_common(1)[0][0]
                    sides[0] = look(column(near, -1, near.rise + one.rise))
                if other.width > 1:
                    sides[3] = look(column(other, 1, 0))
                elif after[other]:
                    near = after[other].most_common(1)[0][0]
                    sides[3] = look(column(near, 0, -other.rise))

                def odd(sides):
                    """How many neighbours never are beside each other in the maps."""
                    at = lambda i, row: sides[i].get(row, EMPTY)
                    across = [(at(i, row), at(i + 1, row), 1) for i in range(3) if sides[i] and sides[i + 1] for row in rows]
                    down = [(at(i, row), at(i, row + 1), 0) for i in (1, 2) for row in rows if row + 1 in rows]
                    return sum(not self.pairs[pair] for pair in across + down)

                cells, new = [], [sides[0], dict(sides[1]), dict(sides[2]), sides[3]]
                isSure = True
                for row in rows:
                    usual = sides[1].get(row, EMPTY), sides[2].get(row, EMPTY)
                    vote = votes[one, other, row] or votes[usual]
                    best = max(vote, key=vote.get, default=None)
                    if not best or best == usual or self.pairs[usual[0], usual[1], 1] and vote[best] < max(3, 4 * vote[usual]):
                        continue
                    isSure = isSure and vote[best] >= max(3, 4 * vote[usual])
                    for i, now, old in (1, best[0], left.get(row, EMPTY)), (2, best[1], right.get(row, EMPTY)):
                        floor = self.collision.get(old, 0)
                        tile = EMPTY if now == EMPTY and not floor else self.with_collision(now, floor)
                        isKnown = now not in self.where or self.is_like(now, self.picture_of(old))  # what it is has to be seen on a map
                        if now != self.picture_of(old) and old != EMPTY and tile is not None and isKnown:
                            cells.append((i - 2, row, tile))
                            new[i][row] = now
                more = []
                for row in range(rows[0] - 2, rows[-1] + 3) if rows else ():
                    for i in -1, 0:
                        vote = beside[(*look(left).items(), 0, *look(right).items()), i, row]
                        best = max(vote, key=vote.get, default=None)
                        if best is not None and best != EMPTY and vote[best] >= max(2, 0.9 * sum(vote.values())) \
                                and best not in self.where and best not in self.owned and best not in self.fill:
                            more.append((i, row, self.with_collision(best, 0)))
                if more:
                    other.joints[one.name] = more
                if cells and (odd(new) < odd(sides) or isSure and odd(new) == 0):
                    other.joints[one.name] = cells + more
                    count += 1
                    for i, row, tile in cells:
                        if tile != EMPTY and self.picture_of(tile) not in self.where:
                            self.other.setdefault(self.picture_of(tile), set()).add(sides[i + 2][row])
                    self.report.append("%s: %s > %s, %d strange neighbours and not %d: %s" % (
                        self.name, one.name, other.name, odd(new), odd(sides), " ".join("%d,%d:%d" % cell for cell in cells)))
        for other in self.pieces:
            for name, cells in other.meets.items():
                sides = dict(enumerate(other.columns))
                sides[-1] = column(self.named(name), -1, self.named(name).rise)
                other.joints[name] = []
                for i, row, picture in cells:
                    usual = sides[i].get(row)
                    other.joints[name].append((i, row, self.with_collision(picture, self.collision.get(usual, 0))))
                    if usual is not None and picture not in self.where:
                        self.other.setdefault(picture, set()).add(self.picture_of(usual))
                count += 1
        self.report.append("%s: %d pairs of pieces look different where they meet" % (self.name, count))

    # Things: which columns of the ground they stand on, and all their tiles there

    def made(self, name, on, top, text, left=0):
        """A thing on these columns of the ground, given by its rows, see drawn(). It begins `left` columns from the first of them."""
        rows = [[tile for tile, _ in parse(line)] for line in text.strip().split("\n")]
        cells = {(left + x, top + y): tile for y, row in enumerate(rows) for x, tile in enumerate(row) if tile != EMPTY}
        for (x, y), tile in cells.items():
            raws = Counter({raw: self.uses[raw] for raw in self.raws[tile] | {tile}})
            cells[x, y] = self.with_collision(tile, 192) if y == 0 else self.usual(tile, raws)
        thing = next((one for one in self.things if one["name"] == name), None)
        if not thing:
            thing = dict(name=name, tiles=set(), made=[], count=0)
            self.things.append(thing)
        thing["tiles"] |= set(cells.values())
        thing["made"].append((tuple(on.split()), cells, 0))
        self.owned |= thing["tiles"]

    def tall(self, name, again, top, feet=(), joins=(), left=0, merge=(), ground="", lean=0, most=None, free=False, kin=None, twigs=()):
        """A thing of any height, such as a vine, by its rows, see lib/tall.lua: the ones that repeat, its end in the air, and for each
        kind of ground those at its foot and those that reach the ground above, with the first of them counted from the floor and how
        bad that place is. Their first column is `left` from the first one of the ground, and for each "." before this one they are a
        column further to the right than the others, for each "<" further to the left. `merge` has (tile of the ground, tile of the
        thing, both of them), `ground` tiles that the ground has without it too, True for all of them. `lean` is how many columns
        further to the right is what comes above rows that repeat, and `most` how often they can do so. With `free` it can stand below
        the edge of the map. Those with the same `kin` look alike. `twigs` are branches on its sides: (which of the rows that repeat is
        beside their first one, first column, tiles), where "12=34" is 12 instead of the thing's own 34, and "12=34/56=78" one of both."""
        def read(text, first=None):
            rows = [[tile for tile, _ in parse(line)] for line in text.strip().split("\n") if line]
            for y, row in enumerate(rows):
                self.owned |= set() if ground is True else set(row) - {EMPTY} - set(numbers(ground))
                for x, tile in enumerate(row):
                    if tile != EMPTY:
                        row[x] = first is not None and y + first == 0 and self.with_collision(tile, 192) or self.most_usual(tile)
            return rows
        def places(first, text):
            for y, row in enumerate(text.split("\n")):
                for x, word in enumerate(row.split()):
                    if word != ".":
                        yield first + x, y, *(self.most_usual(int(tile)) for tile in word.replace("/", "=").split("="))
        self.owned |= {both for _, _, both in merge}
        self.talls.append(dict(
            name=name, left=left, lean=lean, most=most, free=free, kin=kin, again=read(again), top=read(top), merge=merge,
            twigs=[(row, list(places(first, text))) for row, first, text in twigs],
            feet=[(on, first, read(text, first), *cost) for on, first, text, *cost in feet],
            joins=[(on, first, read(text), *cost) for on, first, text, *cost in joins]))

    def rope(self, name, rise, columns, left, right):
        """A rope between two poles, see lib/ropes.lua. `columns` repeat, each time `rise` rows further down: (row of the first tile,
        what it looks like, other looks...), with the tiles of a look from top to bottom. Both sides have the poles that it can be tied
        to: (column, row, text, ...), where the text has the tiles of a knot, "12=34" is 12 instead of the pole's own 34, and its first
        tile is counted from the knot. After it comes the place where the first of the columns would begin, and how many columns the pole
        has if it isn't one. Or it's (None, None, tiles, ...) for thin poles that look the same with a rope, when one of them is there."""
        def number(tile):
            return self.most_usual(int(tile))
        def ends(places):
            result = []
            for first, top, text, at, *width in places:
                if first is None:
                    result.append((at, 1, None, [number(tile) for tile in text.split()]))
                    continue
                cells = [(first + i, top + y, *map(number, word.split("="))) for y, row in enumerate(text.split("\n"))
                         for i, word in enumerate(row.split()) if word != "."]
                result.append((at, *(width or (1,)), cells, None))
            return result
        self.ropes.append((name, rise, [(row, [[number(tile) for tile in look.split()] for look in looks]) for row, *looks in columns],
                           ends(left), ends(right)))
        self.owned |= {self.picture_of(tile) for _, looks in self.ropes[-1][2] for look in looks for tile in look}
        self.owned |= {self.picture_of(cell[2]) for side in self.ropes[-1][3:] for _, _, cells, _ in side for cell in cells or []}

    def crown(self, name, whole):
        """What can be seen of a thing that stands below the edge of the map, such as the crown of a tree: all that the thing with this
        name has above its floor, or what is in a place on a map, given as (room, x, y, width, height)."""
        self.crowns.append((name, whole))
        if not isinstance(whole, str):
            room, left, top, width, height = whole
            self.owned |= {self.at(room, x, y) for x in range(left, left + width) for y in range(top, top + height)} - {EMPTY}

    def find_things(self):
        self.lay_out()
        for thing in self.things:
            thing["on"] = thing["made"] if "made" in thing else self.find_thing(thing)
        for name, whole in self.crowns:
            if isinstance(whole, str):
                thing = next(one for one in self.things if one["name"] == whole)
                cells = {(x, y): tile for (x, y), tile in thing["on"][0][1].items() if y < 0}
                left, top = min(x for x, _ in cells), min(y for _, y in cells)
                rows = [[cells.get((x, y), EMPTY) for x in range(left, max(x for x, _ in cells) + 1)] for y in range(top, 0)]
            else:
                room, left, top, width, height = whole
                rows = [[self.raw(room, x, y) for x in range(left, left + width)] for y in range(top, top + height)]
            self.talls.append(dict(
                name=name, left=0, lean=0, most=None, free=True, kin=None, again=[], top=rows, merge=(), feet=[], joins=[], twigs=[]))

    def lay_out(self):
        """All ground in the maps as columns: their floor, what they look like to things, tiles and where they come from. And which
        pictures are beside each other in the maps."""
        self.lines, self.starts = [], defaultdict(list)
        for room, chains in self.grounds.items():
            for chain in chains:
                columns = {}
                for piece, x, y in chain:
                    for i, look in enumerate(piece.ids()):
                        floor = None if piece.floor[i] is None else y + piece.floor[i]
                        columns[x + i] = floor, look, {y + dy: tile for dy, tile in piece.columns[i].items()}, (piece.name, i)
                for x in columns:
                    self.starts[columns[x][1]].append((len(self.lines), x))
                self.lines.append((room, columns, not chain[0][0].before, not chain[-1][0].after))
        self.pairs = Counter()
        for room, rows in self.rooms.items():
            for y in range(len(rows)):
                for x in range(len(rows[y])):
                    here = self.at(room, x, y)
                    self.pairs[here, self.at(room, x + 1, y), 1] += 1
                    self.pairs[here, self.at(room, x, y + 1), 0] += 1

    def strange(self, on, cells):
        """How many tiles of a thing have neighbours that they never have in the maps, on average on all ground where it can stand."""
        first, last = min(x for x, _ in cells) - 1, max(x for x, _ in cells) + 1
        own, seen, count = {place: self.picture_of(tile) for place, tile in cells.items()}, set(), 0
        for number, x0 in self.starts[on[0]]:
            _, columns, begins, ends = self.lines[number]
            if any(x0 + i not in columns or columns[x0 + i][1] != look or columns[x0 + i][0] is None for i, look in enumerate(on)):
                continue
            around = tuple(columns[x][3] if x in columns else None for x in range(x0 + first, x0 + last + 1))
            if around in seen:
                continue
            seen.add(around)
            y0, left, right = columns[x0][0], min(columns), max(columns)
            for (dx, dy), picture in own.items():
                for x, y, before, across in (dx + 1, dy, 0, 1), (dx - 1, dy, 1, 1), (dx, dy + 1, 0, 0), (dx, dy - 1, 1, 0):
                    if (x, y) in own and before:
                        continue
                    other = own.get((x, y))
                    if other is None:
                        if x0 + x < left and not begins or x0 + x > right and not ends:
                            continue  # the ground isn't known there
                        other = self.picture_of(columns[x0 + x][2].get(y0 + y, EMPTY)) if x0 + x in columns else EMPTY
                    count += not self.pairs[(other, picture, across) if before else (picture, other, across)]
        return count / len(seen) if seen else 0

    def find_thing(self, thing):
        shapes = Counter()
        for room, rows in self.rooms.items():
            left = {(x, y) for y, row in enumerate(rows) for x, tile in enumerate(row) if self.picture_of(tile) in thing["tiles"]}
            while left:
                part = [left.pop()]
                for x, y in part:
                    for near in [(x + dx, y + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1)]:
                        if near in left:
                            left.remove(near)
                            part.append(near)
                x0, y0 = min(x for x, _ in part), min(y for _, y in part)
                shapes[frozenset((x - x0, y - y0, self.at(room, x, y)) for x, y in part)] += 1
        if "top" in thing:
            shapes = {shape: count for shape, count in shapes.items() if any(tile == thing["top"] for _, _, tile in shape)}
        longest = 0 if thing.get("common") else 0.8 * max(map(len, shapes))
        shape = max(shapes, key=lambda shape: (shapes[shape] * (len(shape) > longest), len(shape)))
        # All places of one of its tiles are tried: the one that the maps have most often, because it's the least likely to be hidden.
        x0, y0, anchor = min(shape, key=lambda cell: (
            cell[2] != thing.get("top"), sum(tile == cell[2] for _, _, tile in shape), -len(self.places[cell[2]]), cell))
        found, without = defaultdict(list), set(numbers(thing.get("without", "")))
        thing["count"] = 0
        for room, x, y in self.places[anchor]:
            cells = [(x - x0 + dx, y - y0 + dy, tile) for dx, dy, tile in shape]
            there = [cell for cell in cells if self.at(room, *cell[:2]) is not None]
            good = [cell for cell in there if self.at(room, *cell[:2]) == cell[2]]
            around = [(cx + dx, cy + dy) for cx, cy, _ in cells for dx in (-1, 0, 1) for dy in (-1, 0, 1)] if without else []
            if len(good) < 0.8 * len(there) or len(there) < len(cells) or any(self.at(room, *place) in without for place in around):
                continue
            thing["count"] += 1
            for line in self.lines:
                places = line[0] == room and self.stand(line, good, cells, self.owned - thing["tiles"])
                if places:
                    for on, *place in places:
                        found[on].append(place)
                    break
        # The same thing can be drawn in a few ways, because other things next to it change the ground too, and some of its tiles can
        # be hidden: the best one has only neighbours that it has in the maps.
        result = {}
        for on, places in found.items():
            ways = defaultdict(list)
            for way, cells, collisions in places:
                ways[way].append((cells, collisions))
            best = None
            for many in ways.values():
                for some in [many] + [[one] for one in many[:9]]:
                    cells = self.vote(some)
                    if cells and any(y < 0 for _, y in cells):
                        rank = self.strange(on, cells), -len(some), len(cells)
                        if not best or rank < best[0]:
                            best = rank, cells, len(many)
            if best:
                result[on] = best
        if not result:
            return []
        least = min(rank[0] for rank, _, _ in result.values())
        good = {on: best for on, best in result.items() if best[0][0] <= max(least, thing.get("odd", 0.3))}
        for on in sorted(good, key=len, reverse=True):  # where fewer columns are enough, more of them aren't needed
            cells = good[on][1]
            for one, (_, others, _) in good.items():
                same = lambda i, dy: sum(cells.get((x + i, y + dy)) == tile for (x, y), tile in others.items())
                if any(one != on and on[i:i + len(one)] == one and 2 * same(i, dy) > len(others) for i in range(len(on)) for dy in range(-3, 4)):
                    del good[on]
                    break
        self.report.append("%s: %s, %d of %d kinds of ground, %.1f strange neighbours" % (
            self.name, thing["name"], len(good), len(result), max(best[0][0] for best in good.values())))
        return [(on, cells, count) for on, (_, cells, count) in sorted(good.items(), key=lambda item: (-item[1][2], item[0]))]

    def vote(self, many):
        """Tiles that most of these places have."""
        votes, floor, cells = defaultdict(lambda: defaultdict(Counter)), {}, {}
        for one, collisions in many:
            floor.update(collisions)
            for place, raw in one.items():
                votes[place][self.picture_of(raw)][raw] += 1
        for place, vote in votes.items():
            if sum(sum(raws.values()) for raws in vote.values()) * 2 >= len(many):
                picture = max(vote, key=lambda one: sum(vote[one].values()))
                tile = self.with_collision(picture, floor[place]) if place in floor else None
                cells[place] = self.usual(picture, vote[picture]) if tile is None else tile
        return cells

    def stand(self, line, good, whole, others):
        """The columns of the ground that a thing touches, its tiles counted from the floor in the first of them, and collisions of the
        ground there. All ways to see it: with what is hidden or without, with more or less of what is different in the ground, with
        a column more on both sides or without."""
        room, columns, _, _ = line
        result = []
        for hidden in (False, True):
            tiles = {(x, y): self.raw(room, x, y) for x, y, _ in good}
            for x, y, tile in whole if hidden else ():
                tiles.setdefault((x, y), self.usual(tile, Counter({raw: self.uses[raw] for raw in self.raws[tile] | {tile}})))
            on = [x for x, y in tiles if x in columns and columns[x][0] is not None]
            feet = [x for x, y in tiles if x in on and -1 <= y - columns[x][0] + 1 <= 3]
            if not feet or not any(x in on and y < columns[x][0] for x, y in tiles):
                continue
            for much in range(3):
                own, left, right = dict(tiles), min(feet), max(feet)
                for _ in range(1 if much < 2 else 2):
                    for x, y in [(x + dx, y + dy) for x, y in own for dx in (-1, 0, 1) for dy in (-1, 0, 1)]:
                        if (x, y) in own or x not in columns or columns[x][0] is None or not -1 <= y - columns[x][0] <= 3:
                            continue
                        now, usual = self.at(room, x, y), self.picture_of(columns[x][2].get(y, EMPTY))
                        if now is None or now == EMPTY or now == usual or now in others:
                            continue
                        if much or not self.is_like(now, usual) and now not in self.where and now not in self.other:
                            own[x, y] = self.raw(room, x, y)
                            left, right = min(left, x), max(right, x)
                for more in (0, 0), (1, 0), (0, 1), (1, 1):
                    first, last = left - more[0], right + more[1]
                    if any(x not in columns or columns[x][0] is None for x in range(first, last + 1)):
                        continue
                    bottom = columns[first][0]
                    result.append((tuple(columns[x][1] for x in range(first, last + 1)), (hidden, much),
                                   {(x - first, y - bottom): raw for (x, y), raw in own.items() if raw not in (None, EMPTY)},
                                   {(x - first, y - bottom): self.collision.get(columns[x][2][y], 0) for x, y in own
                                    if x in columns and y in columns[x][2]}))
        return result

    # Writing

    def find_edges(self, directory):
        """Finds what the outermost pixels of a tile look like on its left, right, lower and upper side."""
        palettes, sheets = Image.open(os.path.join(directory, self.name + "-palettes.png")).convert("RGB"), []
        for name in self.sets:
            sheet, row = Image.open(os.path.join(directory, name + ".png")), int(name.rsplit("-", 1)[1])
            colors = [(0, 0, 0, 0)] + [(*palettes.getpixel((i, row)), 255) for i in range(1, palettes.width)]
            sheets.append((sheet.load(), sheet.width // SIZE, colors))

        @functools.lru_cache(None)
        def edge(tile, side):
            if tile == EMPTY:
                return [(0, 0, 0, 0)] * SIZE
            (pixels, across, colors), number, last = sheets[tile >> 16], tile & 0xFFFF, SIZE - 1
            places = [[(0, i), (last, i), (i, last), (i, 0)][side] for i in range(SIZE)]
            return [colors[pixels[number % across * SIZE + x, number // across * SIZE + y]] for x, y in places]
        self.edge = edge

    def differ(self, tile, other, side):
        """How much the edges of two tiles on the same side differ where they differ most."""
        pixels = [sum(abs(a - b) for a, b in zip(*two)) / 255 for two in zip(self.edge(tile, side), self.edge(other, side))]
        return max(sum(pixels[i:i + 3]) / 3 for i in range(SIZE - 2))

    def is_open(self, tile, side):
        return sum(pixel[3] > 0 for pixel in self.edge(tile, side)) <= 1

    def find_open(self, tiles):
        """On which sides tiles have nothing at their edge, as texts "the sum of 1 for the left, 2 for the right, 4 for the lower and 8 for
        the upper side: tiles and ranges of them"."""
        sides, texts = defaultdict(list), []
        for tile in tiles:
            if tile >= 0:
                sides[sum(1 << side for side in range(4) if self.is_open(tile, side))].append(self.identity(tile))
        for number, all in sorted(sides.items()):
            line, ranges = "", []
            for tile in sorted(set(all)):
                if ranges and tile == ranges[-1][1] + 1:
                    ranges[-1][1] = tile
                else:
                    ranges.append([tile, tile])
            for first, last in ranges:
                one = "%d" % first if first == last else "%d-%d" % (first, last)
                if len(line) + len(one) > 120:
                    texts.append(line)
                    line = ""
                line = line + " " + one if line else "%d: %s" % (number, one)
            texts.append(line)
        return texts

    def find_beside(self, made, usual):
        """Other pictures than the usual ones fit beside what they have beside them in the maps, as long as it's something that brushes
        make, and when their edge looks like the one of the usual picture, beside everything that this can have there. For each of them it
        returns texts for its left, right, lower and upper side with "12" for a tile that can be there, "." for none and "=12" for a
        usual one that looks the same."""
        instead = defaultdict(set, {tile: set(usual) for tile, usual in self.other.items()})
        instead.update((tile, set()) for tile in self.fill - usual if tile not in instead)
        like = defaultdict(list)  # the earth of columns that look the same above it: rows from the top, and how many of them repeat

        def top(piece, i):
            column = piece.columns[i]
            return tuple(column.get(dy) for dy in range(min(column), min(piece.soft[i], max(column) + 1)))
        for piece in self.pieces:
            for i, column in enumerate(piece.columns):
                if column:
                    rows = [column.get(dy) for dy in range(min(column), max(column) + 1)]
                    like[top(piece, i)].append((rows, piece.again if max(column) == piece.bottom else 0))
        for room, chains in self.grounds.items():
            for piece, x, y in (part for chain in chains for part in chain):
                for i, column in enumerate(piece.columns):
                    for dy in range(min(column), min(column) + 200) if column else ():
                        now = self.at(room, x + i, y + dy)
                        if now is None and dy > 0 or dy >= piece.soft[i] and now not in self.fill and now != EMPTY:
                            break
                        for rows, again in like[top(piece, i)]:
                            row = dy - min(column)
                            row = len(rows) - again + (row - len(rows)) % again if again and row >= len(rows) else row
                            one = self.picture_of(rows[row]) if row < len(rows) and rows[row] is not None else None
                            if one not in (None, now) and now not in (None, EMPTY) and now not in self.owned:
                                instead[now].add(one)
        beside = {tile: [set(), set(), set(), set()] for tile in instead}
        for one, two, across in self.pairs:
            for tile, other, side in (one, two, 1 if across else 2), (two, one, 0 if across else 3):
                if tile in beside and other in made:
                    beside[tile][side].add(other)
                if tile in beside and other is not None and self.is_open(other, side ^ 1):
                    beside[tile][side].add(EMPTY)
        result, number = {}, lambda tile: "." if tile == EMPTY else str(self.identity(tile))
        for tile, sides in beside.items():
            texts = []
            for side, others in enumerate(sides):
                same = {one for one in instead[tile] if self.differ(tile, one, side) <= ALIKE}
                others = others if instead[tile] - same else ()  # otherwise it doesn't matter
                texts.append(" ".join(["=" + number(one) for one in sorted(same)] + [number(one) for one in sorted(others)]))
            if any(texts):
                result[tile] = texts
        return result

    def shape(self, tile):
        """How high the floor of a tile is at its left and its right edge, in halves of a tile from its top, "." without a floor, or None
        for a wall."""
        collision = self.collision.get(tile, 0)
        if collision < 192:
            return "." if collision in (0, -8) else None
        left, right = ((2, 2), (1, 2), (0, 1), (0, 2))[collision >> 4 & 3]
        return "%d %d" % ((right, left) if collision & 8 else (left, right))

    def find_floors(self, pictures):
        """All tiles with these pictures by the shape of their floors, when a picture has one. What the maps have more often comes first."""
        floors = defaultdict(list)
        for picture in sorted(pictures - {EMPTY}):
            tiles = sorted(self.raws[picture] | {picture}, key=lambda tile: (-self.uses[tile], tile))
            shapes = [self.shape(tile) for tile in tiles]
            for tile, shape in zip(tiles, shapes):
                if shape and set(shapes) - {".", None}:
                    floors[shape].append(tile)
        return dict(sorted(floors.items()))

    def find_ledges(self, floors):
        """All other tiles in the maps that one can stand on, such as towers and yards of ships, by the shape of their floors."""
        ledges, known = defaultdict(list), {tile for tiles in floors.values() for tile in tiles}
        for tile in sorted(self.uses):
            shape = self.shape(tile)
            if shape not in (".", None) and tile not in known:
                ledges[shape].append(tile)
        return dict(sorted(ledges.items()))

    def check_floors(self, steps=""):
        """The floor of ground without anything on it has to go on from column to column, except in these pieces."""
        def floors(piece, i, rise=0):
            row, column, found = piece.floor[i], piece.columns[i], []
            for y in range(row - 1, row + 2) if row is not None else ():
                shape = self.shape(column.get(y, EMPTY))
                if shape not in (".", None) and (shape == "2 2" or self.shape(column.get(y - 1, EMPTY)) in (".", None)):
                    found.append([2 * (y - rise) + int(height) for height in shape.split()])
            return found
        pairs = [(piece, i - 1, piece, i, 0) for piece in self.pieces for i in range(1, len(piece.columns))]
        pairs += [(piece, -1, after, 0, piece.rise) for piece in self.pieces for after in self.pieces if piece.after in after.before]
        for piece, i, after, j, rise in pairs:
            left, right = floors(piece, i, rise), floors(after, j)
            if left and right and not {one[1] for one in left} & {one[0] for one in right} and piece.name not in steps.split():
                raise SystemExit("%s: the floor doesn't go on from column %d of %s to column %d of %s" % (
                    self.name, i % len(piece.columns) + 1, piece.name, j + 1, after.name))

    def write(self, path):
        lines = ["-- Made from maps of the game by tools/brushes/lomax.py: numbers of tiles that make ground, slopes and things.",
                 "-- lib/chains.lua describes the fields.", "return {"]
        used = {self.picture_of(tile) for piece in self.pieces for column in piece.columns for tile in column.values()}
        used |= {self.picture_of(tile) for thing in self.things for _, cells, _ in thing["on"] for tile in cells.values()}
        for tall in self.talls:
            for rows in [tall["again"], tall["top"]] + [rows for _, _, rows, *_ in tall["feet"] + tall["joins"]]:
                used |= {self.picture_of(tile) for row in rows for tile in row if tile != EMPTY}
        used |= {self.picture_of(tile) for tile in self.feet.values()}
        for floors in self.stands.values():
            used |= {self.picture_of(tile) for tiles in floors.values() for tile in tiles if tile is not None}
        usual = {self.picture_of(tile) for piece in self.pieces for column in piece.columns for tile in column.values()}
        beside = self.find_beside(used | {EMPTY} | {
            self.picture_of(tile) for piece in self.pieces for cells in piece.joints.values() for _, _, tile in cells}, usual)
        used |= self.fill | set(self.other)
        floors = self.find_floors(used)
        tied = {self.picture_of(tile) for _, _, columns, *_ in self.ropes for _, looks in columns for look in looks for tile in look}
        tied |= {self.picture_of(tile) for _, _, _, *sides in self.ropes for side in sides for _, _, cells, posts in side
                 for tile in posts or [cell[2] for cell in cells]}
        tied |= {self.picture_of(tile) for tall in self.talls for _, cells in tall["twigs"] for cell in cells for tile in cell[2:]}
        same = ["[%d] = %d" % (self.identity(tile), self.identity(picture)) for tile, picture in sorted(self.picture.items())
                if picture in used | tied]
        lines += ["    same = {"] + wrap(same, 8) + ["    },"]
        for name, shapes in ("floors", floors), ("ledges", self.find_ledges(floors)):
            lines += ["    %s = {" % name] + [line for shape, tiles in shapes.items() for line in (
                ['        ["%s"] = {' % shape] + wrap([str(self.identity(tile)) for tile in tiles], 12) + ["        },"])] + ["    },"]
        firm = {self.picture_of(tile) for piece in self.pieces for column, soft in zip(piece.columns, piece.soft)
                for y, tile in column.items() if y < soft}
        firm |= {self.picture_of(tile) for thing in self.things for _, cells, _ in thing["on"] for tile in cells.values()}
        self.other = {tile: usual for tile, usual in self.other.items() if tile not in self.fill or usual & firm}
        if self.other:
            other = ["[%d] = { %s }" % (self.identity(tile), ", ".join(str(self.identity(one)) for one in sorted(usual)))
                     for tile, usual in sorted(self.other.items())]
            lines += ["    other = {"] + wrap(other, 8) + ["    },"]
        if self.closed:
            closed = ["[%d] = %d" % (self.identity(usual), self.identity(tile)) for usual, tile in sorted(self.closed.items())]
            lines += ["    below = %d, closed = {" % self.identity(self.below)] + wrap(closed, 8) + ["    },"]
        if self.plain:
            lines.append("    plain = %d," % self.identity(self.plain))
        if self.fill:
            fill = sorted(self.fill - usual)
            lines += ["    fill = {"] + wrap([str(self.identity(tile)) for tile in fill], 8) + ["    },"]
        if beside:
            lines += ["    beside = {"] + wrap(["[%d] = { %s }" % (self.identity(tile), ", ".join('"%s"' % side for side in beside[tile]))
                                            for tile in sorted(beside)], 8) + ["    },"]
            lines += ["    open = {"] + ['        "%s",' % text for text in self.find_open(used | set(beside))] + ["    },"]
        if self.feet:
            feet = ["[%d] = %d" % (self.identity(tile), self.identity(foot)) for tile, foot in sorted(self.feet.items())]
            lines += ["    feet = {"] + wrap(feet, 8) + ["    },"]
        if self.stands:
            def name(tile, last):
                return "%d" % self.identity(tile) if last is None else "{ %d, %d }" % (self.identity(tile), self.identity(last))
            stands = ["[%d] = { %s }" % (self.identity(last), ", ".join(
                "[%d] = %s" % (self.identity(floor), name(*tiles)) for floor, tiles in sorted(floors.items())))
                for last, floors in sorted(self.stands.items())]
            lines += ["    stands = {"] + wrap(stands, 8) + ["    },"]
        lines.append("    pieces = {")
        for piece in self.pieces:
            head = ['name = "%s"' % piece.name]
            if piece.before:
                head.append('from = "%s"' % " ".join(piece.before))
            if piece.after:
                head.append('to = "%s"' % piece.after)
            if piece.kind != "g":
                head.append('kind = "%s"' % piece.kind)
            if piece.rise:
                head.append("rise = %d" % piece.rise)
            if any(row != 0 for row in piece.floor):
                head.append("floor = { %s }" % ", ".join("false" if row is None else str(row) for row in piece.floor))
            costs = piece.cost if isinstance(piece.cost, list) else [piece.cost or 0]
            if len(set(costs)) > 1:
                head.append("cost = { %s }" % ", ".join("%g" % cost for cost in costs))
            elif costs[0]:
                head.append("cost = %g" % costs[0])
            if piece.like:
                head.append('like = "%s"' % " ".join(piece.like))
            if piece.again:
                head.append("again = %d" % piece.again)
            if piece.apart:
                head.append("apart = true")
            if piece.kept:
                head.append("kept = true")
            if piece.link:
                head.append("link = true")
            if piece.level:
                head.append("level = true")
            if piece.chosen:
                head.append("chosen = true")
            if piece.joints:
                head += ["%s[%s] = { %s }%s" % ("joints = { " if name == [*piece.joints][0] else "", json.dumps(name), ", ".join(
                    "{ %d, %d, %d }" % (x, row, tile if tile == EMPTY else self.identity(tile)) for x, row, tile in cells),
                    " }" if name == [*piece.joints][-1] else "") for name, cells in piece.joints.items()]
            lines += self.table(head, piece.columns, 8, piece)
        lines += ["    },", "    things = {"]
        for thing in self.things:
            if not thing["on"]:
                continue
            lines.append('        ["%s"] = {' % thing["name"])
            for on, cells, _ in thing["on"]:
                left, right = min(x for x, _ in cells), max(x for x, _ in cells)
                columns = [{y: tile for (cx, y), tile in cells.items() if cx == x} for x in range(left, right + 1)]
                lines += self.table(['on = "%s"' % " ".join(on)] + (["x = %d" % left] if left else []), columns, 12)
            lines.append("        },")
        lines.append("    },")
        if self.talls:
            lines.append("    tall = {")
            for tall in self.talls:
                same = lambda tile: str(tile if tile == EMPTY else self.identity(tile))
                rows = lambda rows: ["{ %s }" % ", ".join(map(same, row)) for row in rows]
                lines.append('        ["%s"] = {' % tall["name"])
                fields = ["%s = %d," % (key, tall[one]) for key, one in (("x", "left"), ("lean", "lean"), ("most", "most")) if tall[one]]
                fields += ["free = true,"] if tall["free"] else []
                fields += ['kin = "%s",' % tall["kin"]] if tall["kin"] else []
                if fields:
                    lines.append("            " + " ".join(fields))
                if tall["merge"]:
                    lines.append("            merge = { %s }," % ", ".join(
                        "[%d] = { [%d] = %d }" % tuple(map(self.identity, tiles)) for tiles in tall["merge"]))
                for part in "again", "top":
                    lines += ["            %s = {" % part] + wrap(rows(tall[part]), 16) + ["            },"] if tall[part] else []
                for part in "feet", "joins":
                    lines += ["            %s = {" % part] if tall[part] else []
                    for on, first, tiles, *cost in tall[part]:
                        aside = on.count(". ") - on.count("< ")
                        fields = ['on = "%s"' % on.lstrip("<. "), "y = %d" % first] + ["cost = %g" % one for one in cost]
                        fields += ["x = %d" % aside] if aside else []
                        lines += ["                {"] + wrap(fields + rows(tiles), 20) + ["                },"]
                    lines += ["            },"] if tall[part] else []
                lines += ["            twigs = {"] if tall["twigs"] else []
                for row, cells in tall["twigs"]:
                    lines += ["                {"] + wrap(["from = %d" % row] + ["{ %d, %d, %s }" % (
                        x, y, ", ".join(map(same, tiles))) for x, y, *tiles in cells], 20) + ["                },"]
                lines += ["            },"] if tall["twigs"] else []
                lines.append("        },")
            lines.append("    },")
        if self.ropes:
            lines.append("    ropes = {")
            numbers = lambda *list: "{ %s }" % ", ".join(str(self.identity(one)) for one in list)
            for name, rise, columns, *sides in self.ropes:
                lines.append('        ["%s"] = {' % name)
                lines.append("            rise = %d," % rise)
                lines += ["            columns = {"] + wrap(
                    ["{ %d, %s }" % (row, ", ".join(numbers(*look) for look in looks)) for row, looks in columns], 16) + ["            },"]
                for side, ends in zip(("left", "right"), sides):
                    lines.append("            %s = {" % side)
                    for at, width, cells, posts in ends:
                        fields = ["at = { %d, %d }" % at] + (["width = %d" % width] if width > 1 else [])
                        fields += ["posts = " + numbers(*posts)] if posts else ["{ %d, %d, %s }" % (
                            x, y, ", ".join(str(self.identity(tile)) for tile in tiles)) for x, y, *tiles in cells]
                        one = "{ %s }," % ", ".join(fields)
                        lines += [" " * 16 + one] if len(one) <= 112 else [" " * 16 + "{"] + wrap(fields, 20) + [" " * 16 + "},"]
                    lines.append("            },")
                lines.append("        },")
            lines.append("    },")
        lines += ["}", ""]
        with open(path, "w", encoding="utf-8", newline="\n") as file:
            file.write("\n".join(lines))

    def table(self, head, columns, indent, piece=None):
        """A piece or a thing: its fields, then its columns. Each begins with the row of its first tile, -1 is a hole. `down` has rows
        from `soft` on."""
        texts = []
        for i, column in enumerate(columns):
            rows = sorted(column)
            last = piece.soft[i] if piece else 1000
            tiles = [str(self.identity(column[y])) if y in column else "-1" for y in range(rows[0], rows[-1] + 1)] if rows else []
            if rows and rows[-1] >= last:
                tiles[last - rows[0]:] = ["down = { %s }" % ", ".join(tiles[last - rows[0]:])]
                if piece.tips[i]:
                    tiles.append("tip = { %s }" % ", ".join(str(self.identity(tile)) for tile in piece.tips[i]))
                if piece.feet[i]:
                    tiles.append("foot = %d" % self.identity(piece.feet[i]))
                if i in piece.beside:
                    side, other = piece.beside[i]
                    tiles.append("beside = { %s }" % ", ".join([str(side)] + [
                        str(self.identity(other[y])) if y in other else "-1" for y in range(last, rows[-1] + 1)]))
            texts.append("{ %s }" % ", ".join([str(rows[0]) if rows else "0"] + tiles))
        one = "{ %s }," % ", ".join(head + texts)
        if len(one) + indent <= 128:
            return [" " * indent + one]
        return [" " * indent + "{"] + wrap(head, indent + 4) + wrap(texts, indent + 4) + [" " * indent + "},"]


def wrap(items, indent, width=128):
    lines, line = [], ""
    for item in items:
        if line and indent + len(line) + len(item) + 2 > width:
            lines.append(" " * indent + line)
            line = ""
        if indent + len(item) + 1 > width and ", " in item:  # a deep column
            first, *others = wrap(item.split(", "), indent + 4, width)
            lines += [first[4:]] + others
            continue
        line += (" " if line else "") + item + ","
    return lines + ([" " * indent + line] if line else [])


def village(world):
    world.only = range(2, 13)  # clouds of the first room have darkness below
    world.close("557-566 567-569 570 571 572-574 575-578", "450-459 467-469 471 472 473-475 478-481", 470)
    world.thing("tower", "0-5 11-14 22-27 35-40 52-59 78-87 108-117 135-142 164-171 186-193 219-227 260-268")
    world.thing("tall tree", "6-10 15-21 28-34 45-51 69-77 99-107 129-134 158-163 183-185 215-218 253-257")
    world.thing("other tree", "483-549 552-556")
    world.thing("palm", "41-44 60-65 88-93 118-122 146-150 175-177 210-212 246 247 287 288")
    world.thing("small palm", "66-68 94-98 123-128 151-157 178-182 213 214 248-250 289 290")
    world.thing("bush", "143-145 172-174 206-208", odd=1)
    world.thing("small bush", "243-245 284-286")
    world.flat("g", "196 197 198 199 200 201 202 203 204 205", 0, 9)
    world.flat("c", "315 316 317 318 319 . 320 321 322 323", 4, 9, at=4, kind="c")
    world.piece("left", "c0 c10", "g2", "251 252", 0, 9)
    world.piece("left late", "c3", "g5", "333 334", 0, 9)
    world.piece("right", "g9", "c10", "209", 0, 9)
    world.piece("wide trunk", "g3", "t9", "366 367 368 369 370 371", 0, 9, at=1, rooms=[1], floor=[0] * 6,
                known={0: "199 200 201 202 203 204"})
    world.piece("wide right", "t9", "c10", "372", 0, 9, at=1, rooms=[1], floor=[0])
    world.named("g9").before.append("t9")
    world.piece("up", "g0 g10", "g0", "269 270 ^1 230 231", -2, 9, rise=-2)
    world.piece("down", "g0 g10", "g0", "292 293 v1 329 330", 0, 11, at=1, rise=2)
    world.piece("cloud up", "c0 c10", "c0", "348 349 350 351", 2, 9, at=3, rise=-2, floor=[0, 0, -1, -1], kind="c")
    world.piece("cloud down", "c0 c10", "c0", "362 363 364 365", 4, 11, at=5, rise=2, floor=[1, 1, 2, 2], kind="c")
    # In a few places the ground ends over the next cloud, right after it went up, or begins with a way down.
    left, up, down, cloud_up, cloud_down = (world.named(name) for name in ("left", "up", "down", "cloud-up", "cloud-down"))
    over = lambda tiles, column: {**dict(enumerate(numbers(tiles))), **column}
    world.drawn("right over", "g9", "w0", 0, "678 \n 241 \n 282 \n 309 \n 347 \n 361 \n 400 \n 432 \n 566", "=")
    world.copy(up, "up last", "g0 g10", "v0", up.columns)
    world.copy(cloud_up, "cloud up over", "w0", "c0", [over("679 681 682", cloud_up.columns[0])] + cloud_up.columns[1:])
    world.copy(cloud_down, "cloud down over", "w0", "c0", [over("679 681 682", cloud_down.columns[0])] + cloud_down.columns[1:])
    world.copy(cloud_up, "cloud up after", "v0", "c0", [over("873 874 875", cloud_up.columns[0])] + cloud_up.columns[1:])
    # The floor of this one goes down a column later than elsewhere, so it ends in the first column of the ground below.
    first = {y: 876 if y == 4 else (left if y < 4 else down).columns[0][y] for y in down.columns[0]}
    columns = [first] + down.columns[1:] + [{y + 2: tile for y, tile in world.named("g0").columns[0].items()}]
    for x, y, collision in (1, 1, 225), (2, 1, 209), (2, 2, 0), (3, 2, 225), (4, 2, 209):
        columns[x] = {**columns[x], y: world.with_collision(world.picture_of(columns[x][y]), collision)}
    world.pieces.append(Piece("left down", "c0 c10", "g1", columns, floor=down.floor + [2], rise=2, like=". . . . g0"))
    # In the last two rooms clouds have ends.
    world.piece("cloud start", "", "c0", "1005 1006 1007 1008 351", 4, 9, at=5, rooms=[12], floor=[0] * 5, kind="c", cost=8)
    world.piece("cloud end", "c0 c10", None, "1016 1017 1018 1019 1020", 4, 9, at=5, rooms=[12], floor=[0] * 5, kind="c", cost=8)


def ed(world):
    world.thing("horns", "61 81 82 99 100 109-112 116-119 122-132")
    world.thing("horn", "109 110 116 117 122 123 126 130", without="111 118 124 127 131")
    world.thing("right horn", "62 83 101 113 114 120 121")
    world.thing("left horn", "157-162")
    world.instead("35-39 27 53-55 19-21 4 4 6 7", "143-146 141 142 149-151 137-139 148 133 134 135")
    world.instead("28 26 69 34 32 79 40 19 97 152", "164 163 169 168 167 147 153 136 155 64")
    world.flat("e", "19 20 21 22 23 24", -2, 5)
    world.piece("left", "", "e0", "25 26 ^1 12", -1, 4, at=1)
    world.piece("right", "e4", None, "58 59 v1 79 80", -2, 4)
    world.piece("small", "", None, "25 26 ^1 156 60 v1 80", -1, 4, at=1)
    world.piece("up", "e0 e6", "e0", "48 49 ^1 34 27", -4, 4, rise=-2)
    world.piece("up right", "e0 e6", None, "48 49 ^1 34 ^1 140 60 v1 80", -3, 4)
    world.piece("down", "e0 e6", "e0", "28 29 v1 46 47", -1, 6, at=1, rise=2)
    world.piece("down right", "e0 e6", None, "28 29 v1 46 185 60 v1 80", -1, 6, at=1)


def bonus(world):
    world.thing("big chest", "76-91 95-97")
    world.thing("small chest", "63-65 68-71 73 94 145", top=64)
    # A pile, whose tip can be in the coins above.
    foot, join = ". 2 3 4 \n 5 6 7 8 9 \n 14 15", "38 39 40 41 \n 52 53 54 55 \n . 60 61 62"
    world.tall("cone", "", ". 0 1", [("b0 b1 b2 b3", -2, foot), ("b0 b1 b2 right/1", -2, foot + " . 72 73")],
               [("b0 b1 b2 b3", 2, join), ("b0 b1 b2 right/1", 2, join)], merge=[(23, 73, 73)], ground="9 72 73")
    world.instead("22 23", "72 73")
    world.flat("b", "20 21 16 17 18 19", -1, 3, known={-1: ". . 66 67 9 ."}, walk=192)
    world.piece("left", "", "b0", "24 ^1 12 13", -1, 3, at=1)
    world.piece("right", "b3", None, "22 23 v1 34", -1, 3)


def medieval(world):
    world.only = [0, 1, 2, 5, 6, 7, 8, 9, 10]
    world.thing("tree", "135 136 145-150 160-166 177-186 195-205 217-227 235-243 249-257 263-270 278-280 289-291 301-303 309-312 316-319")
    world.thing("big stone", "121-124 131-134 141-144 156-159 171-174")
    world.thing("small stone", "119 120 129 130 137 138")
    world.made("bare stones", "m0 m1 m2 m3 m0 m1 m2 m3", 0, """
328 329 330 331 332 333 367 368
337 338 339 340 341 392 376
349 350 351 352 353 383 384
""")
    world.made("bare stones", "m0 m1 m2 m3", 0, """
328 329 367 368
337 338 376
. . 384
""")
    world.made("bare stones", "right/1 right/2 right/3", 0, """
328 329 367
337 1604 376
353 383
""")
    middle = ". 13 14 15 16 17 \n 20 21 22 23 24 25 \n"
    foot, join = middle + "0 36 37 38 39 5 \n .", "\n . 109 110 111 112 \n . 115 116 117 118 \n . 125 126 127 128 10"
    world.instead("31 66 69 395 94 94 756 53", "58 86 395 69 98 566 53 756")
    world.tall("vine", middle + "0 1 2 3 4 5 \n . 6 7 8 9 10", ". . 11 12 \n . . 18 19 \n . . 33 34 35 \n . . 49 50 51 52", [
        ("m0 m1 m2 m3", -3, foot + " 55 56 57 58"),
        ("left/2 left/3 m2 m3", -3, foot + " 385 56 57 58"),
        ("right/1 right/2 right/3 right/4", -3, foot + " 55 56 57 558"),
        ("small/2 small/3 small/4 small/5", -3, foot + " 385 56 57 558"),
        ("m2 m3 m0 m1", -3, foot + " 55 56 57 58", 1.5),
        ("m2 m3 right/1 right/2", -3, foot + " 55 56 57 58", 1.5),
        ("m3 m0 m1 m2", -3, foot + " 55 56 57 58", 1.5),
        ("m3 right/1 right/2 right/3", -3, foot + " 55 56 57 58", 1.5),
    ], [
        ("m0 m1 m2 m3", 2, ". 83 84 85 86 \n . 98 99 100 101" + join),
        ("left/2 left/3 m2 m3", 2, ". 81 84 85 86 \n . 566 99 100 101" + join),
        ("right/1 right/2 right/3 right/4", 2, ". 83 84 85 546 \n . 98 99 100 101" + join),
        ("small/2 small/3 small/4 small/5", 2, ". 81 84 85 546 \n . 98 99 100 101" + join),
    ], left=-1, merge=[(155, 0, 550)], ground="81", free=True)
    world.tall("trunk", ". 844 845 846 \n . 887 855 888", ". 822 823 \n . 829 830 831 \n . 836 837 838", [
        ("m0 m1 m2 m3", -1, ". 896 845 907 \n 903 904 905 906"),
        ("left/2 left/3 m2 m3", -1, ". 896 845 907 \n 908 904 905 906"),
        ("right/1 right/2 right/3 right/4", -1, ". 896 845 907 \n 903 904 905 1544"),
        ("small/2 small/3 small/4 small/5", -1, ". 896 845 907 \n 908 904 905 909"),
    ], free=True, twigs=[
        (1, 3, ". 847 848 \n 856=888/1543=838 857 858 859 \n 869=846/897=907 870 871 872"),
        (2, 3, ". 874 875 \n 889=846 890 891 892 \n . 901 902"),
        (1, -1, "842 843 \n 852 853 854=887"),
        (1, -2, ". 868 \n 884 885 886 \n 898 899 900"),
    ])
    world.thing("berry tree", "988-1010 1016-1019 1026 1038 1039 1053 1054 1068 1069", common=True)
    world.instead("107 108 82 82 97", "812 813 66 1588 78")
    world.instead("10 95 128 600 887", "52 76 614 1509 854")  # they only differ in a few pixels
    world.flat("m", "28 29 30 54", 0, 5)
    world.piece("left", "", "m2", ". 53 29", 0, 4)
    world.piece("right", "m0 m4", None, "28 29 30 31 32", 0, 5)
    world.piece("small", "", None, ". 756 29 30 31 32", 0, 4)
    world.piece("up", "m0 m2 m3 m4", "m0", "59 60 ^1 42 43", -2, 5, rise=-2)
    world.piece("down", "m0 m2 m3 m4", "m0", "152 153 v1 169 170", 0, 7, at=1, rise=2)
    world.piece("left up", "", "m0", "671 59 60 ^1 42 43", -2, 5, rise=-2)
    world.piece("left down", "", "m0", "782 783 153 v1 169 170", 0, 7, at=1, rise=2)
    world.piece("down right", "m0 m2 m3 m4", None, "152 153 v1 169 170 31 32", 0, 7, at=1)
    world.piece("down right short", "m0 m2 m3 m4", None, "152 153 v1 169 170 32", 0, 7, at=1)
    world.piece("left up low", "", "m0", "782 1487 60 ^1 42 43", -2, 5, rise=-2)
    world.tall("other vine", ". 1333 1334 1335 1336 \n 1343 1344 1345 1346 1347 \n 1358 1359 1360 1361 1362 \n 1372 1373 1374 1375 1376",
        ". 1307 1308 \n . . 1311 1312 \n . 1316 1317 1318 \n . 1324 1325 1326 1327", [(on, -3, """
         . 1333 1334 1335 1336
         1343 1344 1345 1346 1347
         1570 1571 1572 1573 1574
         1575 1576 1577 1578 1579""") for on in ("left/2 left/3 m2 m3 right/1", "left/2 left/3 m2 m3 m0")], free=True)
    # Pillars of rocks under the ground, with its shadow on them. It's always the same picture, but how it lies on the tiles differs: the
    # first one repeats, the second one has a foot for other ground that is as far below as it needs, the third one is for a way up.
    begins = ("m1", "left/3"), ("m0 m1", "left/2 left/3")
    ways = "down/{0}", "down-right/{0}", "down-right-short/{0}"  # these begin alike
    joins = [(". %s m2 m3 m0 m1 m2 m3" % first, 3, """
334 96 335 394 334 96
344 345 346 1592 1593 1594
355 356 357 358 1595 1596
361 362 363 364 365 366""") for first in begins[0]]
    joins += [(". %s m2 m3 %s" % (first, " ".join(way.format(i) for i in (1, 2, 3))), 3, """
334 96 335 336
344 345 346 347 348
355 356 357 358 359 360
361 362 363 364 365 366""") for first in begins[0] for way in ways]
    world.tall("pillar", """
. 369 370 371 372 373 374
. . 378 379 380 381 382
. 386 387 388 389 390 391
. 396 397 398 364 399 366""", "", [], joins + [("down/2 down/3 down/4 down/1 down/2 down/3 down/4", 3, """
. 698 699
1449 1450 703 336
. 344 1456 1457 348 698
. 355 1462 1463 1464 1465 1466
. 361 362 363 364 365 366""")], ground=True, kin="pillar")
    short = """
564 334 96 97
575 576 577 578
419 420 421 587 423"""
    joins = [("< < down/2 down/3 down/4 m0 m1 m2 m3 m0 m1 m2 m3", 3, """
. 698 699
1547 1548 703 394 334 96 335 394 334 96
. 1191 1549 711 712 400 401 711 712 1550
. . 1403 1551 1552 1553 1554 1555 1286 1556
. . . 1557 409 410 688 1558 1476
. . . . 419 420 421 587 423"""),
        ("up/1 up/2 up/3 up/4 steep-up/1 steep-up/2 steep-up/3", 0, """
. . . . 403 404
. . . 393 654 655 656
. 404 405 406 672 672 673
. 679 415 680 681 682 683
. 677 687 410 688 689
. . 419 420 421 587 423""")]
    joins += [("< up/4 m0 m1 m2 m3 " + " ".join(way.format(i) for i in (1, 2, 3)), 2, """
393 394 334 96 335 336
668 669 670 400 401 402 348
675 676 677 409 410 411 412
. . . 419 420 421 422 423""") for way in ways]
    joins += [("%s m0 m1 m2 m3 right/1" % first, 2, """
698 699
1459 1460 394 334 96 335 1461
. 677 1467 410 577 1468 1469
. . 419 420 421 587 423""") for first in ("down/3 down/4", "down-end/5 down-end/6")]
    joins += [(". %s m2 m3 %s" % (first, " ".join(way.format(i) for i in (1, 2, 3))), 3, """
334 96 335 336
344 400 401 402 348
355 409 410 411 412
. 419 420 421 422 423""") for first in begins[0] for way in ways]
    for first in begins[1]:
        joins += [(". . %s m2 m3 %s" % (first, way.format(1)), 3, short.replace("97", "97 565").replace("423", "588")) for way in ways]
        joins += [(". . %s m2 m3 up/1" % first, 3, short.replace("97", "690 691"))]
        joins += [(". . %s m2 m3 %s" % (first, last), 3, short) for last in ("m0", "right/1")]
    world.tall("pillar with a foot", "", "", [(on, -5, """
. 429 430 431 432 433 434
. 607 608 609 610 611 612 613
. 618 619 620 621 622 623 624 625
. 630 631 632 633 634 635 636 637 638
642 643 644 645 646 647 648 649 650 651 652
657 658 659 660 661 662 663 664 665 666 667""") for on in (
        "m0 m1 m2 m3 m0 m1 m2 m3 m0 m1 m2", "m0 m1 m2 m3 m0 m1 m2 m3 right/1 right/2 right/3")], joins, ground=True, kin="pillar")
    world.tall("pillar on a way up", "", "", [], [
        (". m3 up/1 up/2 up/3 up/4 m0 m1", 1, """
. . . . 393 394 334
. 403 404 405 406 407 408
335 413 414 415 416 417 418
424 425 426 427 428
435 436 437 438 439 440
959 960 961 962 963 964
981 982 983 984 985 986 987"""),
        ("down/3 down/4 m0 m1 m2 m3 up/1", 2, """
698 699 . . . . 403
1597 1598 1599 334 96 335 1600
1403 1601 425 426 1602 1603 1476
. 435 436 437 438 439 440
. 959 960 961 962 963 964
. 981 982 983 984 985 986 987"""),
    ], ground=True, kin="pillar")
    # The same a few pixels aside, only at the lower edge of the map.
    world.tall("vine 3", ". 1328 1329 1330 1331 1332 \n 1337 1338 1339 1340 1341 \n 1348 1349 1350 1351 1352 1353 \n . 1363 1364 1365 1366 1367",
               ". . 1303 1304 \n . . 1305 1306 \n . . 1309 1310 \n . . 1313 1314 1315 \n . 1319 1320 1321 1322 1323", free=True)
    world.tall("trunk 2", "839 840 841 \n 849 850 851", ". 810 \n . 815 816 \n 824 825 826 \n 832 833 834", free=True, twigs=[
        (1, 2, ". 861 862 863 \n 876=851 877 878 879 \n . . 893 894"),
        (1, -2, "864 865 866=839 \n 880 881 882=849"),
    ])
    world.tall("trunk 3", "1284 1200 1201 \n 1378 1229 1230", ". 1131 \n 1148 1149 1150 \n 1173 1174 1175", free=True, twigs=[
        (1, 2, ". . 1342 \n 1400=1230/1354=1175 1355 1356 1357 \n 1368=1201 1369 1370 1371"),
        (1, -2, "1197 1198 1199=1284 \n 1226 1227 1228=1378"),
    ])
    world.crown("berry crown", "berry tree")
    world.crown("berry crown 2", (3, 232, 17, 8, 6))
    # Lower ground whose ends are behind the ends of higher ground, only in rooms 7 and 10.
    world.drawn("left behind", "", "m1", 0, ". 1523 \n 1531 44 \n 1536 63 \n 1539 75 \n . 206", ". 200", like=". m0", cost=0, kept=True)
    world.drawn("right behind", "m1", None, 0, "1524 \n 1532 1533 \n 1537 1538 \n 1540 1541 \n 1542", "=", like="m1", cost=0, kept=True)
    world.drawn("left in front", "", "m2", 0, ". 53 29 \n 68 69 45 \n . 81 64 \n . . 95 \n . . 207", ". 200 200", like=". left/2 left/3",
                cost=0, kept=True)
    # Long slopes: one steep part up, any number of them down.
    world.piece("steep up", "m0 m4", "u0", "59 60 ^1 42 602 ^1 595 ^1 553", -5, 5, rise=-4)
    world.piece("left steep up", "", "u0", "671 59 60 ^1 42 602 ^1 595 ^1 553", -5, 5, rise=-4)
    world.piece("steeper up", "u0", "u1", "568 ^1 560 ^1 553", -4, 5, rise=-3)
    world.piece("up end", "u1", "m0", "549 ^1 545 60 ^1 42 43", -3, 5, rise=-3)
    world.piece("steep down", "m0 m2 m4", "d0", "152 153 v1 169 212 v1 232", 0, 8, at=1, rise=3)
    world.piece("steeper down", "d0", "d1", "232 v1 247 v1 261 v1 276", -2, 7, rise=3, skip=1)
    world.piece("steeper down again", "d1", "d1", "276 v1 247 v1 261 v1 276", -2, 7, rise=3, skip=1)
    world.piece("down end", "d1", "m0", "247 v1 298 v1 308 153 v1 169 170", -2, 9, at=1, rise=4)
    world.piece("down end steep", "d1", "d0", "247 v1 298 v1 308 153 v1 169 212 v1 232", -2, 10, at=1, rise=5)
    # A root that would be cut off where the slope begins.
    world.joint("m2", "up", (0, 2, 403), (1, 2, 404), (0, 3, 97), (1, 3, 1470), (0, 4, 108))
    world.joint("left", "down down-right down-right-short", (0, 3, 674), (0, 4, 684))
    world.joint("left", "steep-down", (0, 3, 860), (0, 4, 873))
    world.avoid("m2", "up")
    # White rocks, dark below down to the bottom.
    world.drawn("w", None, None, 0, """
1071 1035 1036 1067
1085 1049 1050 1084
1060 1061 1062 1100
1114 1115 1112 1113
1129 1130 1127 1128
1146 1147 1144 1145
672 1208 1207 672
672 672 672 672
672 672 672 672
""", "= = = =", flat=True, kind="w", soft=7, again=2)
    world.drawn("rock left", "", "w2", 0, """
. . . 1034 1035
. 1046 1047 1048 1049
1057 1058 1059 1060 1061
. 1074 1075 1076 1077
. 1089 1090 1091 1092
. 1101 1102 1103 1104
. . 1116 1117 1118
. . 1132 1133 672
. . 1116 1151 672
""", ". . . = =", kind="w", soft=7, again=2, like=". . . . w1")
    world.drawn("rock right", "w2", None, 0, """
1036 1037
1050 1051 1052
1062 1063 1064 1065
1078 1079 1080 1081
1093 1094 1095 1096
1105 1106 1107 1108
1119 1120
672 1134
1152 1153
""", "= =", kind="w", soft=7, again=2, like="w2 w3")
    world.made("berry tree 2", "rock-left/4 w1 w2", -7, """
. 993
. 999 1000 . 988 989
1008 1009 1010 . 990 991 992
1017 1018 1019 994 995 996 997 998
. . 1026 1003 1004 1005 1006 1007
. 1038 1039 1016
. 1053 1054
. 1122 1069 1070
""", left=-1)
    world.made("berry tree 3", "rock-left/4 w1 w2", -7, """
1001 1002
1011 1012 1013 1014 1015
1020 1021 1022 1023 1024 1025
1027 1028 1029 1030 1031 1032 1033
. 1040 1041 1042 1043 1044 1045
. 1055 1056
. 1072 1073
1086 1087 1088
""")
    # Where two of them grew together.
    world.drawn("rock joint", "w2", "w2", 0, """
1036 1067 1071 1035
1050 1084 1085 1049
1062 1100 1060 1061
1078 1138 1076 1077
1093 1094 1091 1092
1105 1106 1103 1104
1119 1243 1117 1118
672 1298 672 672
672 672 672 672
""", "= = = =", kind="w", soft=7, again=2, like="w2 w3 w0 w1", cost=0, kept=True)
    world.instead("1119 1243 1117 1298 1243 1117", "1214 1215 1216 1258 1244 1245")


def haunted(world):
    world.thing("tree", "0-12 22-31 51-62 95-106 141-153 199-211 268-279 327-337 382-391 437-442 485-487 544-547 624-627 754")
    world.thing("small tree", "506-508 571-576 659-665 746-753 829-833 897-899 955-957 1015-1017 1061 1062")
    world.thing("old tree", "63-65 107-110 157-159 217-219 283")
    world.thing("cross", "215 216 281 282 341 342", odd=1)
    world.thing("post", "299 359 360 413", odd=1)
    world.thing("small cross", "40 41 78")
    world.thing("stone", "171-173 238 239")
    world.thing("leaning tree", "1604-1606 1620-1625 1636-1642 1650-1657 1669-1673 1689-1691 1707-1709 1721-1723 1732-1734")
    world.thing("tree leaning left", "13-16 32-38 66-73 111-117 166-170 229-232 295-298 356-358 409-412")
    world.thing("tree leaning over an edge", "13-16 32-38 66-73 111-117 154-156 166-170 213 214 229-232 295-298 356-358 408-412", top=411)
    world.thing("bent tree", "444-446 490-492 556-558 646 647 732 879 938")
    world.thing("wooden cross", "21 45-47 85-87", odd=0.5)
    world.thing("skull", "174 175 241 242 300")
    world.thing("skull uphill", "834 835 900 901 958")
    world.thing("branch", "154-156 212-214 280")
    world.thing("branch uphill", "616-618 708-710 797")
    world.earth("713 720-724 801-810 880-883 939-941 991-994 1022 1083 1126-1133 1163 1164 1173-1183 1202-1204 1216-1224 1226 "
                "1233-1235 1245-1247 1257-1262 1269 1273 1279-1281 1285 1292-1296 1305-1307 1319-1321 1323 1331 1332 1339 1340 "
                "1345-1348 1352 1358 1427 1440 1456 1457 1467 1473 1475 1480 1526 1527 1540 1543 1544 1555 1556 1563 "
                "370-372 425 520 521 598-600 604 692 696 697 726 784 785 859-862 968 986 995 1020 1023 1043 1084 1109 1112 1134-1139 "
                "1168 1169 1199 1201 1205 1208 1209 1227 1228 1231 1232 1242 1248 1249 1263 1264 1271 1277 1278 1282 1291 1299 1300 "
                "1304 1330 1337 1338 1341 1342 1349 1350 1356 1357 1363 1390 1395 1409 1431 1432 1474 1481-1484 1517-1521 1525 1528 "
                "1529 1533 1536 1537 1539 1541 1548-1553 1557 1560-1562 1564 1565 1746-1748 1754 1755 1762 1763 1766 1767 1802-1805 "
                "1816-1818 1831-1833 1894 1909 1910 1920 1921 1924-1938 1940 1943-1953 2792 2823-2825 2834 2835 2843 2844 2847 2851 "
                "2854 2857 2862 2863 2867 2881 2883 2885 2886 2889 2890 2905 2906 2908-2916 2920 2921 2923-2925 3039-3042 3047 3048 "
                "3052 3062 3074-3078 3092 3094 3111-3117 3119 3125 3126 3129-3131 3134 3137-3139 3147 3148 3153 3159 3160 3167 "
                "3182-3195 1068 1108 1149 1150 1170 1206 1210 1243 1244 1250 1251 1283 1424-1426 1437-1439 1453-1455 1462 1465 1466 1472 "
                "1477-1479 1510 1516 1542 1554 1559 1916 1918 1919 1922 1923 2804 2818 2820 2822 2830 2831 2840 2845 2850 2855 2856 2860 "
                "2868 2869")
    world.plain = 603
    world.foot("902 903 236 79 80 81 240 343 415 416 871 872", "1500 1376 1377 1378 1501 1502 1503 1493 1494 1504 1498 1499")
    world.instead("234 235 120 121", "902 903 393 394")
    world.instead("309", "2810")  # differs in two pixels
    grass = """
902 903 236 79 80 81 240 343 415 416 871 872
393 394 122 123 124 125 126 127 128 129 130 131
179 180 181 182 183 184 185 186 187 188 189 190
489 248 249 250 251 252 253 254 255 256 257 258
"""
    dip = "= = 224 208 216 232 = = = = = ="
    # Ground with earth and stones below it, down to the bottom, and the same grass in the air.
    world.drawn("g", None, None, 0, grass + """549 306 550 551 552 467 468 553 554 555 315 316
630 631 632 633 634 635 636 637 638 639 640 641
715 716 717 718 1041 603 603 722 603 603 725 1165
603 801 802 603 603 603 603 603 603 603 603 603
603 603 603 603 603 603 603 603 603 603 603 603
""", dip, flat=True, soft=4, again=1, like="a")
    world.drawn("a", None, None, 0, grass + """305 306 307 308 309 310 311 312 313 314 687 1267
362 363 364 365 366 367 . . 368 369 777 1297
. 420 421 422
""", dip, flat=True, kind="a")
    world.drawn("left", "", "g5", 0, """
. . 74 233 234 235 236 79 80
. . 118 119 120 121 122 123 124
. 176 177 178 179 180 181 182 183
243 244 245 246 247 1034 249 250 251
301 302 303 304 1075 1076 550 551 552
. . 361 . 1119 1120 632 633 634
. . . . . 1160 1161 1162 1041
. . . . . . 469 470 471
. . . . . . 523 524 525
. . . . . . 423 424 602
. . . . . . 693 694 695
. . . . . . 781 782 783
. . . . . . 859 860 861
""", ". . . 216 232 = 224 208 216", 1, soft=4, again=3, feet=". . . . . . 1445 1491 1492",
                like=". . airleft/3 airleft/4 airleft/5 airleft/6 a2 a3 a4")
    world.drawn("right", "g9", None, 0, """
. 416 417 418 419
. 129 462 463 464 465 601
. 188 189 514 515 516 517 518
. 256 257 1117 592 593 594 595
. 555 315 1157 689 690 691
. 639 969 1198 779 780
1238 1239 1240 1241
. 1313 1314 1315
1344 1325 1326 1327
1332 1333 1334 1335
. 1359 1360 1361
1344 1308 1309 1310
1332 1333 1334 1335
. 1359 1360 1361
""", "= = 224 208", beside=-1, soft=4, again=3, feet="1379 1380 1381",
                like="a9 airright/1 airright/2 airright/3 airright/4 airright/5")
    world.drawn("late", "g2", None, 0, """
236 79 80 418 419
122 123 124 463 464 465 601
181 182 183 514 515 516 517 518
249 250 251 1413 592 593 594 595
550 551 552 1423 689 690 691
632 633 1720 1198 779 780
717 1400 1240 1241
802 1313 1314 1315
1344 1325 1326 1327
1332 1333 1334 1335
603 1359 1360 1361
1344 1308 1309 1310
1332 1333 1334 1335
603 1359 1360 1361
""", "224 232 = 224 208", soft=4, again=3, feet=". 1379 1380 1381",
                like="a2 a3 a4 airlate/4 airlate/5 airlate/6 airlate/7")
    world.drawn("up", "g0 g7 g12", "g0", -3, """
. . . . 619 620
. . 1487 1488 711 712
795 796 1511 798 799 800
873 874 875 876 877 878
931 932 933 934 935 936
980 981 982 983 984 985
1035 1036 1037 1038 1039 1040
1077 1078 1079 1080 1081 603
1121 1122 1123 1124 1125 603
1166 1167 603 603 603 603
603 603 603 603 603 603
""", "216 232 216 232 216 232", rise=-3, soft=4, again=1)
    world.drawn("down", "g0 g7 g12", "g0", 0, """
88 89
132 133 134 135
191 192 193 194 195 196
259 260 261 262 263 338
317 318 319 320 321 392
522 373 374 375 376 443
1116 426 427 428 429 488
603 472 473 474 475 548
603 526 527 528 529 629
603 603 603 603 713 714
603 603 603 603 603 603
""", "224 208 224 208 224 208", rise=3, soft=4, again=1)
    world.drawn("pillar", "", None, 0, """
. . 74 233 234 235 236 79 80 418 419
. . 118 119 120 121 122 123 124 463 464 465 601
. 176 177 178 179 180 181 182 183 514 515 516 517 518
243 244 245 246 247 1034 249 250 251 1413 592 593 594 595
301 302 303 304 1075 1076 550 551 552 1423 689 690 691
. . 361 . 1119 1120 632 633 634 1198 779 780
. . . . . 1160 1161 1162 1452 1241
. . . . . . 469 470 1314 1315
. . . . . . 523 524 1422 1327
. . . . . . 423 424 1240 1241
. . . . . . 693 694 1314 1315
. . . . . . 781 782 1309 1327
. . . . . . 859 1489 1334 1335
. . . . . . 693 694 1360 1361
. . . . . . 781 782 1309 1310
. . . . . . 859 1489 1334 1335
""", ". . . 216 232 = 224 232 = 224 208", 1, soft=4, again=3, feet=". . . . . . 1445 1491 1380 1381",
                like=". . airleft/3 airleft/4 airleft/5 airleft/6 a2 a3 a4 airlate/4 airlate/5")
    world.drawn("airleft", "", "a2", 0, """
. . 74 233 234 235
. . 118 119 120 121
. 176 177 178 179 180
243 244 245 246 247 248
301 302 303 304 305 306
. . 361 . 362 363
. . . . . 420
""", ". . . 216 232 =", 1, kind="a")
    world.drawn("airright", "a10", None, 0, """
417 418 419
462 463 464 465 601
189 514 515 516 517 518
257 591 592 593 594 595
687 688 689 690 691
777 778 779 780
""", "= 224 208", kind="a")
    world.drawn("airlate", "a2", None, 0, """
236 79 80 418 419
122 123 124 463 464 465 601
181 182 183 514 515 516 517 518
249 250 251 1413 592 593 594 595
307 308 309 1423 689 690 691
364 365 366 2891 779 780
421 422
""", "224 232 = 224 208", kind="a", like="a2 a3 a4")
    world.drawn("earth", "a10", "g1", 0, """
871 872 902
130 131 393
189 190 179
257 258 489
1522 316 549 .
1530 1021 1531 .
1065 1066 1538 .
1213 1214 1215 .
1254 1255 1256 1257
1288 1289 1290 1921
1316 1317 1318 .
1146 1147 1148 1257
""", "= = =", beside=1, soft=4, again=3, feet="1445 1491 1492", like="a10 a11 a0")
    world.drawn("earth down", "a10", "g0", 0, """
871 872 88 89
130 131 132 133 134 135
189 190 191 192 193 194 195 196
257 258 259 260 261 262 263 338
1522 316 317 318 319 320 321 392
1530 1021 522 373 374 375 376 443
1065 1066 2814 426 427 428 429 488
1213 1214 1215 472 473 474 475 548
1254 1255 1256 2839 527 528 529 629
1288 1289 1290 1921 603 603 713 714
1316 1317 1318 603 603 603 603 603
1146 1147 1148 1257 603 603 603 603
1288 1289 1290 1921 603 603 603 603
""", "= = 224 208 224 208 224 208", rise=3, soft=[4, 4, 5, 5, 6, 6, 7, 7], again=3, feet="1445 1491 1492",
                like="a10 a11 down/1 down/2 down/3 down/4 down/5 down/6")
    world.drawn("earth up", "a10", "g0", -3, """
. . . . . . 619 620
. . . . 1487 1488 711 712
. . 795 796 1511 798 799 800
871 872 873 874 875 876 877 878
130 131 931 932 933 934 935 936
189 190 980 981 982 983 984 985
257 258 1035 1036 1037 1038 1039 1040
1522 316 1077 1078 1079 1080 1081 603
1530 1021 1121 1122 1123 1124 1125 603
1065 1066 3138 1167 603 603 603 603
1213 1214 1215 603 603 603 603 603
1254 1255 1256 1257 603 603 603 603
1288 1289 1290 1921 603 603 603 603
1316 1317 1318 603 603 603 603 603
1146 1147 1148 1257 603 603 603 603
""", "= = 216 232 216 232 216 232", rise=-3, soft=[4, 4, 4, 4, 3, 3, 2, 2], again=3, feet="1445 1491 1492",
                like="a10 a11 up/1 up/2 up/3 up/4 up/5 up/6")
    world.drawn("air", "g0 g12", "a4", 0, """
. 902 903 236 79
. 393 394 122 123
. 179 180 181 182
. 489 248 249 250
. 549 306 550 1384
. 630 631 1388 1389
. 1756 1397 1398
. 1406 1407 1408
1417 1418 1419 1420
1933 1468 1469 1470
1935 1441 1442 1443
1417 1458 1459 1460
1933 1468 1469 1470
""", "= = 224 208", beside=-1, soft=[4, 4, 4, 1000], again=3, feet="1379 1380 1381", like="a0 a1 a2 a3")
    # A steep slope with gargoyles and a gap below it, always between the same two hills. It's as deep as in most rooms, the walls of the
    # gap further down are from room 1. The left one repeats after 9 rows there and the right one after 3.
    slope = "132 * v1 193 * v1 263 264 v1 323 v1 379 v1 433 v1 480 v1 535 v1 611 v1 704 v1 792 v1 132 * v1 193 * v1 263 338"
    world.piece("gargoyles", "g0 g7 g12", "g0", slope, -1, 24, at=1, rise=14, cost=0, kept=True, again=9,
                soft=[5, 5, 6, 6, 7, 7, 10, 10, 10, 11, 11, 13, 13, 14, 16, 16, 17, 17, 18, 18],
                like="down/1 down/2 down/3 down/4 down/5 " + ". " * 9 + "down/1 down/2 down/3 down/4 down/5 down/6")
    columns, walls = world.pieces[-1].columns, world.cut(slope, 19, 24, 1, rooms=[1], name="gargoyles far down")
    for y in range(6, 34):
        columns[0][y] = 603 if y > 6 else 1116
        for i, column in enumerate(columns[1:], 1):
            tile = walls[i].get(y) if 7 <= i <= 13 and 19 <= y <= 24 else column.get(y if y < 25 else y - (9 if i < 10 else 3))
            column.pop(y, None)
            if tile:
                column[y] = tile
    # The same after ground in the air: then the earth begins with a wall there, as below other slopes.
    slope, wall = world.pieces[-1], world.named("earth-down")
    left = [{y: tile for y in range(34) if (tile := column.get(y if y < 13 else 10 + (y - 10) % 3))} for column in wall.columns[:4]]
    world.pieces.append(Piece("earth gargoyles", "a10", "g0", left + columns[2:], floor=wall.floor[:2] + slope.floor, rise=slope.rise,
                              cost=0, kept=True, again=9, soft=wall.soft[:4] + slope.soft[2:], feet=wall.feet[:4] + [None] * 18,
                              like=" ".join(wall.like[:2] + slope.like)))


    ships(world)
    stakes(world)
    ropes(world)


def ships(world):
    """Ghost ships of HAUNTED: a rib in every sixth column, and the rail behind the deck goes a row above it. Most of them are broken
    in the middle, so on the left there's a stern or splinters, and on the right a bow or splinters."""
    world.drawn("s", None, None, -1, """
2204 2210 2211 2236 2237 2219
2262 2263 2264 2294 2295 2273
2350 2353 2354 2332 2355 2356
2403 2385 2405 2406 2407 2408
2455 2438 2457 2458 2459 2460
2505 2491 2492 2507 2508 2480
2522 2528 2539 2525 2526 2527
2566 2567 2577 2563 2564 2565
2595 2596 2597 2598 2599 2600
2613 2614 2615
""", "= = = = = =", flat=True, kind="ship")
    world.drawn("splinters", "", "b", -1, """
. . . 2216 2217
. . 2269 2270 2271
. 2326 2327 2328 2329
. 2381 2382 2383 2384
. 2434 2435 2436 2437
. 2487 2488 2489 2490
. 2535 2536 2537 2538
. 2574 2575 2576 2566
2604 2605 2606 2600 2595
. . . . 2613
""", ". . . = =", kind="ship")
    # The first rib after them has another rail, also when there's no other one.
    world.drawn("first rib", "b", "s2", -1, "2218 | 2272 | 2353 | 2385 | 2438 | 2491 | 2528 | 2567 | 2596 | 2614".replace(" | ", "\n"), "=",
                kind="ship", like="s1")
    end = """
{} 2211 2212 2213 2214 2215
{} 2264 2265 2266 2267 2268
2352 2322 2323 2324 2325
2404 2377 2378 2379 2380
2456 2430 2431 2432 2433
2506 2482 2483 2484 2485 2486
2528 2529 2530 2531 2532 2533 2534
2567 2568 2569 2570 2571 2572 2573
2596 2597 2598 2601 2602 2603
2614 2615
"""
    world.drawn("broken", "s1", None, -1, end.format(2210, 2263), "= = = 224", kind="ship")
    world.drawn("broken rib", "b", None, -1, end.format(2218, 2272), "= = = 224", kind="ship", like="broken/1 broken/2 broken/3 broken/4 broken/5")
    world.piece("stern", "", "s0", "* * * 2197 2198 2199 2200 2201 v1 2254 2255", -5, 8, at=-1, kind="ship", level=True, chosen=True,
                floor=[None] * 3 + [-1] * 5 + [0] * 2)
    world.piece("bow", "s6", None, "* ^1 2221 2222 2223 2224 2225 2226 * * * * * * * * * * *", -11, 7, kind="ship", level=True, chosen=True,
                floor=[0] + [-1] * 6 + [-3, -3, -4, -4, -5, -5, -6, -6, -7, -7, None])
    # What hangs on its side, and rails that are broken between two ribs.
    world.made("cloth", "s1 s2 s3 s4 s5", 1, """
2351 2331 . 2333 2334
. 2386 2387 2388 2389
. 2439 2440 2441 2442
. . 2493 2494 2495
""")
    moss = """
{} 2316 2317 2318 2319 2320
{} 2371 2372 2373 2374 2375
{} 2424 2425 2426 2427 2428
{} 2476 2477 2478 2479
. 2523 2524
{} 2561 2562
"""
    world.made("moss", "s0 s1 s2 s3 s4 s5", 1, moss.format(2315, 2370, 2423, 2475, 2560))
    world.made("moss", "splinters/5 s1 s2 s3 s4 s5", 1, moss.format(*"....."))
    world.made("gap", "s2 s3 s4 s5 s0", 1, """
2678 2679 2680 2681 2682
2693 2694 2695 2696 2697
""")
    world.made("gap behind", "s2 s3 s4 s5 s0", -1, """
2234 -2 -2 -2 2235
2289 2290 2291 2292 2293
""")
    world.instead("2210 2211 2236 2237 2219 2263 2264 2294 2295 2273 2262", "2205 2206 2651 2652 2209 2257 2258 2666 2667 2261 2256")
    # Masts lean to the right or to the left by a column every four rows, and there are two kinds of each. Some have a yard with a sail,
    # and it's lower on some of them. Without a ship they go on behind the lower edge of the map.
    world.instead("2066-2068 2090-2092 2111 2112 2041", "2057-2059 2081-2083 2105 2106 2128")
    world.instead("2346 2347 2401 2402 2616 2617", "2546 2547 2583 2584 2503 2504")
    body = """
. 2111 2112
. 2040 2041
2066 2067 2068
2090 2091 2092
"""
    feet = [("s3 s4 s5", -1, "2207 2208\n2259 2260"), ("broken/2 broken/3 broken/4", -1, "2207 2208\n2259 2260")]
    world.tall("mast", body, """
. . 2618
. 2619 2620
. 2621 2622
. 2623 2624
2625 2626 2627
2090 2091 2092
""", feet, lean=1, free=True)
    tip = """
. . . . . . . . 1954
. . . . . . . 1955 1956
. . . . . . . 1957 1958
. . . . . . . 1959 1960
. . . . . . . 1961 1962
. . . . . . 1963 1964 1965
"""
    yard = """
. 1966 . . . . 1969 1970 1971
1978 1979 1980 1981 . . 1982 1983
. 1984 1991 1992 1993 1994 1995 1996
. 1997 2003 2004 2005 2006 2007 2008 2009
. . 2016 2017 2018 2019 2020 2021 2022 2023
. . . 2028 2029 2030 2031 2032 2033 2034 2035 2036
. . . . . 2040 2041 2042 2043 2044 2045 2046 2047 2048
. . . . 2066 2067 2068 . 2060 2061 2062 2063 2064 2065
. . . . 2090 2091 2092 . 2084 2085 2086 2087 2088 2089
. . . . 2111 2112 . . 2107 2108 2109 2110
. . . . 2040 2041 . . 2129 2130
. . . 2066 2067 2068
. . . 2090 2091 2092
"""
    lower = """
. . . . . . . 1969 1970 1971
. . . . . . . 2055 2056
. . . . . . 2076 2077 2078
. . . . . . 2099 2100 2101
"""
    feet = [(on, first, shifted(text, 3)) for on, first, text in feet]
    world.tall("mast with a sail", shifted(body, 3), tip + yard, feet, left=-3, lean=1, free=True)
    world.tall("mast with a low sail", shifted(body, 3), shifted(tip, 1) + "\n" + lower + yard, feet, left=-3, lean=1, free=True)
    body = """
. 2357 2358 2359
. 2409 2410 2411
. 2461 2462
. 2298 2299
"""
    feet = [("s3 s4 s5", -1, "2649 2358 2650\n2663 2664 2665"), ("broken/2 broken/3 broken/4", -1, "2740 2358 2741\n2744 2664 2745"),
            ("s4 s5 s0", -1, "2926 2358 2927\n2928 2664 2929")]
    world.tall("thin mast", body, """
. . 2122
. . 2142
. 2162 2163
. 2189 2190
. 2240 2241
. 2298 2299
""", feet, lean=1, free=True)
    world.tall("thin mast 3", body, """
. . 2930
. . 2140
. . 2160
. 2186 2187
. 2232 2233
. 2938 2939
""", feet, lean=1, free=True)
    world.tall("thin mast 2", """
2345 2346 2347
2400 2401 2402
2452 2453 2454
2616 2617
""", """
. 2121
. 2140
. 2160
2186 2187
2232 2233
2284 2285
""", lean=1, free=True)
    body = """
2038 2039
2053 2054
2073 2074 2075
2025 2026 2027
"""
    feet = [("s3 s4 s5", -1, ". 2238 2239\n. 2296 2297"), ("broken/1 broken/2 broken/3", -1, ". 2238 2239\n. 2296 2297")]
    world.tall("mast leaning left", body, """
1968
1976 1977
1988 1989
2001 2002
2012 2013 2014
2025 2026 2027
""", feet, lean=-1, free=True)
    tip = """
2931
2932 2933
2934 2935
2936 2937
2940 2941
2943 2944 2945
2946 2947 2948
"""
    world.tall("mast leaning left 2", """
2949 2950
2951 2952 2953
2954 2955 2956
2946 2947 2948
""", tip, lean=-1, free=True)
    world.tall("mast with a sail leaning left", shifted(body, 8), shifted(tip, 5) + """ . . . . 2961
. . . . . . 2962 2963 . . 2964 2965 2966 2967
. . . . . . 2968 2969 2970 2971 2972 2973 2974
. . . . . 2975 2976 2977 2978 2979 2980 2981 2982
. . . . 2983 2984 2985 2986 2987 2988 2989 2990
. . 2991 2992 2993 2994 2995 2996 2997 2998 2999
3000 3001 3002 3003 3004 3005 3006 2053 2054
3007 3008 3009 3010 3011 3012 . 2073 2074 2075
3013 3014 3015 3016 3017 3018 . 2025 2026 2027
. . 3019 3020 3021 3022 . . 2038 2039
. . . . 3023 3024 . . 2053 2054
. . . . . . . . 2073 2074 2075
. . . . . . . . 2025 2026 2027
""", [(on, first, shifted(text, 8)) for on, first, text in feet], left=-8, lean=-1, free=True)
    world.tall("thin mast leaning left", """
2463 2464 2465
2509 2510 2511
. 2548 2549
. 2412 2413
""", """
. 2164
. 2191
. 2242 2243
. 2300 2301
. 2360 2361
. 2412 2413
""", [("s3 s4 s5", -1, ". 2742 2464 2743\n. 2746 2747 2748"), ("s2 s3 s4", -1, ". 2957 2464 2958\n. 2959 2747 2960")], left=-1, lean=-1,
               free=True)
    world.tall("thin mast leaning left 2", """
2720 2721 2722
2727 2728 2729
2730 2731 2732
. 2733 2734
""", """
. 2648
. 2662
. 2677
. 2691 2692
. 2705 2706
. 2714 2715
""", lean=-1, free=True)
    # What is left of a thick one, with or without an iron ring.
    base = "2192 2193 2194 2195\n{} 2245 2246 2247\n2302 2303 2304 2305"
    world.tall("stump", ". 2123 2124\n. 2143 2144", ". 2079 2080\n. 2102 2103", [
        ("s3 s4 s5 s0", -3, ". 2165 2166\n" + base.format(2244)), ("s3 s4 s5 bow/1", -3, ". 2165 2166\n" + base.format(2244)),
        ("s2 s3 s4 s5", -3, ". 2165 2166\n" + base.format(2653)),
    ], most=1)
    world.tall("short stump", "", ". 2079 2080\n. 2102 2103", [(on, -2, base.format(first).replace("2193 2194", "2640 2124")) for on, first in (
        ("s3 s4 s5 s0", 2244), ("s3 s4 s5 bow/1", 2244), ("s2 s3 s4 s5", 2653))])


def stakes(world):
    """Stakes that hold ropes in HAUNTED. Most of them go on behind the lower edge of the map."""
    world.tall("stake", "1772\n1775", "1801\n1808\n1775", [(on, -1, "1779\n1783") for on in ("a2", "a9")], free=True)
    world.tall("wide stake", "1692 1693\n1710 1711", "2852 2853\n1710 1711", free=True)
    world.tall("low stake", "1787\n1793", "1798\n1793", free=True)
    world.tall("stake on two", "1579 1580\n1574 1575", "1566 1567\n3108 3109", [
        ("a3 a4", -2, "1579 1580\n1574 1593\n1607 1608"), ("a5 a6", -2, "1579 1580\n1574 1593\n3140 3141")], free=True)
    # Some are mirrored above the place where a rope is tied to them.
    world.instead("1801 1808 1775 1772 1775", "2735 2736 2737 2942 1834")
    world.instead("1798 1793 1787", "2141 2161 2188")
    world.instead("2852 2853 1710 1711 1692 1693", "1594 1595 1610 1611 1626 1627")


def ropes(world):
    """Ropes between the stakes of HAUNTED, on which one can slide. Those that go up or down do so by a row in two columns. Each knot
    fits only some rows of a stake, but a low stake is a stake half a row higher."""
    start = -1, 0, "1851 1852=1772\n. 1874=1775"
    end = 0, 0, "1855=1772 1856\n1875=1775"
    world.rope("flat", 0, [(0, "1854", "1853")], [(*start, (0, 0))], [(*end, (0, 0))])
    masts = None, None, "1975 1987 2000 2011 2015"
    world.rope("down", 1, [(-1, "1782 1788", "2010 2024", "2286 1788"), (0, "1789", "1990")], [
        (-1, -1, "1777 1778=1798\n1780 1781=1793", (1, 1)), (*masts, (1, 1)), (*masts, (0, 0)),
    ], [
        (*end, (0, 1)), (0, 0, "1889=1787 1890\n. 1907", (0, 1)), (0, 0, "2287=1787 2288\n2348=1793 2349", (-1, 1)),
    ])
    world.rope("up", -1, [(0, "1768 1771", "1773 1776"), (0, "1769", "1774")], [
        (*start, (0, 0)), (-1, 0, "1777 1815=1787\n1780 1830=1793", (1, 0)),
    ], [(0, -1, "2738=1772 1856\n1770=1775", (0, -1))])
    world.rope("down between wide stakes", 1, [
        (-1, "1578 1581", "1573 1576", "1578 1585"), (0, "1577", "1572", "1609", "1658"),
    ], [(0, -1, "1568=3108 1569=3109\n1570=1579 1571=1580", (1, 0), 2)], [
        (0, 0, "1659=1692 1660=1693\n1674=1710 1675=1711", (0, 1), 2),
    ])


def west(world):
    world.thing("tree", "8 9 12-18 20-30 33-45 48-59 65-69 80-82 91-93 103-105 117 247")
    world.thing("small tree", "155 156 165-167 169-172 175-178 183 184 191 192 200 201 275-283", odd=1)
    world.thing("dry tree", "0-7 10 11 19 31 32 46 47 60-62 72-74", odd=1)
    # The same trees a few pixels aside, mostly at the lower edge of the map.
    world.thing("tree 2", "432-434 445-450 480-491 523-535 576-586 630-634 655-657 852 853 858 956 957 967")
    world.thing("small tree 2", "477-479 519-522 570-575 624-629 653 654 900 901", odd=1)
    world.crown("crown", "tree")
    world.crown("crown 2", "tree 2")
    world.crown("crown 3", (3, 351, 30, 13, 8))
    world.crown("crown 4", (1, 258, 42, 13, 8))
    world.crown("small crown", "small tree")
    world.crown("small crown 2", "small tree 2")
    world.crown("small crown 3", (1, 200, 45, 7, 5))
    world.crown("small crown 4", (3, 260, 34, 7, 4))
    world.thing("cactus", "252 253 257-259 263-265 268-270")
    world.thing("small cactus", "63 64 147 78 79 157", odd=1)
    world.thing("cactus between rocks", "667 668 671 672")
    world.thing("skull", "148 149 158 159 248")
    world.thing("shelter", "676 677 680 681 686-688 692-694 700-704 713-716", odd=0.7)
    world.thing("tent", "669 670 673-675 678 679 683-685 689-691 695-699 705-711 720-726")
    world.thing("totem", "717 718 727-742 746-749 752-754 757-760 764 765 773-776", odd=0.4)
    world.instead("119 124 231 106 119 242 114 126 295 126", "163 173 413 405 236 321 381 382 1179 1179")
    world.instead("71 76 89 77 336 336", "418 908 913 964 909 972")
    world.instead("76 77 665 131 135 364", "981 284 1023 84 71 406")
    world.instead("120 132 164", "185 193 1180")  # they only differ in a few pixels
    world.mixed("118 890 891 903 904 921 971 1010 1309 1323 1353")
    world.earth("243 266 271 298 321 327-329 381 383-385 388-392 394-399 417 425 426 429 439 440 462-465 504 505 553-556 603-611 622 623 638 639 "
                "644-647 652 659 660 750 751 755 756 761-763 767-771 784 787-789 792 797-802 807-809 816-824 826-832 840-851 854-857 "
                "859-870 876 884 887 889 895 897 918 919 924-927 929-932 934-936 939-941 943-945 948 968 985-987 989 991-1004 1008 1009 "
                "1017 1033-1076 1104 1117 1122 1130 1133 1134 1139 1141 1144-1146 1148 1149 1152-1154 1157-1162 1164-1171 1173-1177 "
                "1180 1192-1206 382 825 883 938 905 906 1100-1103 1115 1116 1118-1121 1129 1131 1132 1135 1140 1142 1143 1150 1151 "
                "1156 1185")
    # Rocks of eight columns, each from the floor down. Short ones end in the air. Deep ones get dark below and go on to the bottom of
    # the map; when that is too far they end in a tip, which is behind the "/". Roots go from one rock to another.
    short = ["70 83 94 106 119 132", "71 84 95 107 120 133", "136 85 96 108 121", "137 86 97 109", "138 87 98 110 122",
             "75 88 99 111 123", "76 89 100 112 124 134", "77 90 146 154 164"]
    deep = ["70 83 94 106 119 193 . . . . . . 803 394 / 119 193",
            "71 84 95 107 185 194 249 254 260 781 394 789 243 243 / 185 194 249 254 260 132",
            "136 85 96 179 186 195 250 255 261 243 243 243 243 804 / 186 195 250 255 261 266 271",
            "137 86 97 180 187 196 251 256 262 782 785 243 243 805 / 187 196 251 256 262 267 272",
            "138 87 98 181 188 197 232 237 780 783 786 243 804 828 / 188 197 232 237 240 243 245",
            "75 88 99 182 189 198 233 238 241 243 243 790 805 829 / 189 198 233 238 241 244 246",
            "76 89 100 112 190 199 234 239 242 784 787 243 243 243 / 190 199 234 239 242",
            "77 90 146 154 164 . . . . . . 791 806 440 / 164"]

    def rock(name, before, after, columns, walk, kinds="sd", like="", **more):
        """Part of a rock of both kinds, "*" in its states is the kind. Each column is (the column of the rock or all its tiles, the row
        where it begins, tiles that are different in it from the top on; those before "|" are above it). Things stand on both kinds,
        and on parts that are `like` this one."""
        for kind in kinds:
            made, soft, tips = [], [], []
            for side, top, changes in columns:
                text = side if isinstance(side, str) else (deep if kind == "d" else short)[side]
                tiles, tip = ([tile for tile, _ in parse(part)] for part in (text + " / ").split(" / ")[:2])
                above, _, changes = changes.rpartition("|")
                above = [tile for tile, _ in parse(above)]
                for i, (tile, _) in enumerate(parse(changes)):
                    tiles[i] = tile
                    if tip and i >= 4:
                        tip[i - 4] = tile
                made.append({top - len(above) + y: tile for y, tile in enumerate(above + tiles) if tile != EMPTY})
                soft.append(top + 4 if tip or more.get("again") else 1000)
                tips.append(tip or None)
            own = ("deep-" if kind == "d" else "") + name
            same = [name] if len(made) == 1 else ["%s/%d" % (name, i + 1) for i in range(len(made))]
            world.built(own, before.replace("*", kind), after and after.replace("*", kind), made, walk, kind=kind, soft=soft, tips=tips,
                        like=like or (" ".join(same) if own != name else ""), link="rise" in more, **more)

    rock("left", "", "*2", [(0, 0, ""), (1, 0, "")], "= =")
    rock("first", "*2", "*3", [(2, 0, "")], "=")
    rock("middle", "*3", "*6", [(3, 0, ""), (4, 0, ""), (5, 0, "")], "= = =")
    rock("right", "*6", None, [(6, 0, ""), (7, 0, "")], "= =")
    # Shorter rocks.
    rock("small", "*2 t*", "*6", [("412 665 96 108 121", 0, "")], "=", "s")
    rock("small", "*2 t*", "*6", [("412 665 96 179 766 907 911 917 261 243 243 243 243 243 / 766 907 911 917 947 949", 0, "")], "=", "d")
    rock("small-first", "*2 t*", "*6", [(2, 0, "")], "=", "s", like="first")
    rock("small-first", "*2 t*", "*6", [("136 85 96 179 766 907 911 917 261 243 243 243 243 243 / 766 907 911 917 947 949", 0, "")], "=", "d",
         like="first")
    rock("left-six", "", "*6", [(0, 0, "70 83 94 878 . ."), ("71 877 97 109", 0, ""), ("136 87 98 110 122", 0, ""), (5, 0, "")], "= = = =", "s",
         like=". . middle/2 middle/3")
    # Rocks side by side.
    rock("right-beside", "*6", "beside-*", [(6, 0, ""), (7, 0, "77 90 101 113 125")], "= =", like="right/1 right/2")
    rock("left-beside", "beside-s beside-d", "*2", [(0, 0, "70 83 102 114 126 132"), (1, 0, "")], "= =", "s", like="left/1 left/2")
    rock("left-beside", "beside-s beside-d", "*2", [(0, 0, "70 83 102 114 126 132"), (1, 0, "")], "= =", "d", like="left/1 left/2",
         apart=True)
    rock("beside", "d6", "d2", [("76 89 100 112 190 301 314 318 243 243 243 243 243 243 / 190 199 234 239 242", 0, ""),
                                ("77 90 101 113 294 302 315 319 243 243 243 243 243 243 / 294 296 299", 0, ""),
                                ("70 83 102 114 295 313 316 243 243 243 243 243 243 243 / 295 297 300", 0, ""),
                                ("71 84 95 107 185 194 317 320 326 243 243 243 243 243 / 185 194 249 254 260 132", 0, "")], "= = = =", "d",
         like="right/1 right/2 left/1 left/2")
    # The same where the second one is a row lower or higher. That's only in three places of the maps, so brushes don't make it.
    rock("beside-down", "d6", "d2", [("76 89 100 112 190 301 314 318 243 243 243 243 243 243 243", 0, ""),
                                     ("77 90 101 989 991 992 995 1002 243 243 243 243 243 243 243", 0, ""),
                                     ("70 83 102 114 295 313 316 243 243 243 243 243 243 243", 1, ""),
                                     ("71 84 95 107 185 194 317 320 326 243 243 243 243 243", 1, "")],
         "= = >= =", "d", like="right/1 right/2 left/1 left/2", rise=1, again=1, cost=0, kept=True)
    rock("beside-up", "d6", "d2", [("76 89 100 112 190 301 314 318 243 243 243 243 243 243", 0, ""),
                                   ("77 90 101 113 294 302 315 319 243 243 243 243 243 243", 0, ""),
                                   ("70 83 102 114 295 439 462 426 553 603 644 243 243 243 243", -1, ""),
                                   ("71 84 95 107 185 194 249 254 260 604 645 243 243 243 243", -1, "")],
         "= = <= =", "d", like="right/1 right/2 left/1 left/2", rise=-1, again=1, cost=0, kept=True)
    # Roots up and down, each in two halves.
    rock("right-up", "*6", "up", [(6, 0, "139 150 160"), (7, 0, "140 151 161 168 174"), ("141 152 162", 0, ""), ("127 142 153", -1, "")],
         "= = 216 232", rise=-1)
    rock("left-up", "up", "*2", [("128 143", 0, ""), ("115 129 144", -1, ""), (0, -1, "116 130 145"), (1, -1, "135 131")],
         "216 232 = =", rise=-1, apart=True)
    rock("right-down", "*6", "down", [(6, 0, "208"), (7, 0, "209 211 215"), ("210 212 216", 0, ""), ("213 217 222", 1, "")],
         "= = 224 208", rise=1)
    rock("left-down", "down", "*2", [("214 218 223", 0, ""), ("219 224 227 230 235", 1, ""), (0, 1, "220 225 228 231"), (1, 1, "221 226 229")],
         "224 208 = =", rise=1, apart=True)
    rock("right-steep", "*6", "steep", [(6, 0, ""), (7, 0, "336 339 345 352"), ("337 340 346 353 359", 0, ""),
                                        ("338 341 347 354 360 367 373 377", 0, "")], "= = 240 240", rise=2)
    steep = [("342 348 355 361 368 374 378", -1, ""), ("343 349 356 362 369 375 379", -1, ""), (0, 2, "344 350 357 | 363 370 376")]
    rock("left-steep", "steep", "*3", steep + [(1, 2, "351 358 | 406 371"), (2, 2, "407")], "240 240 = = =", rise=2, apart=True)
    rock("left-steep-small", "steep", "*6", steep + [(1, 2, "351 358 | 406 371"), ("412 665 96 108 121", 2, "")],
         "240 240 = = =", "s", rise=2)
    rock("left-steep-small", "steep", "*6", steep + [(1, 2, "351 358 | 406 371"), (
        "412 665 96 179 766 907 911 917 261 243 243 243 243 243 / 766 907 911 917 947 949", 2, "")], "240 240 = = =", "d", rise=2, apart=True)
    # Rocks of three and four columns.
    rock("tiny-left", "", "t*", [(0, 0, ""), (1, 0, "71 287")], "= =", like="left/1 left/2")
    rock("tiny-left-beside", "beside-s beside-d", "ts", [(0, 0, "70 83 102 114 126 132"), (1, 0, "71 287")], "= =", "s", like="left/1 left/2")
    rock("tiny-left-up", "up", "ts", [("128 143", 0, ""), ("115 129 144", -1, ""), (0, -1, "116 130 145"), (1, -1, "135 285")],
         "216 232 = =", "s", rise=-1)
    rock("tiny-left-steep", "steep", "ts", steep + [(1, 2, "351 358 | 364 371")], "240 240 = =", "s", rise=2)
    rock("tiny-right", "ts four", None, [(7, 0, "284")], "=", "s")
    rock("tiny-right-beside", "ts", "beside-s", [(7, 0, "284 90 101 113 125")], "=", "s", like="tiny-right")
    rock("tiny-right-down", "ts", "down", [(7, 0, "209 211 215"), ("210 212 216", 0, ""), ("213 217 222", 1, "")], "= 224 208", "s",
         rise=1)
    rock("tiny-right-steep", "ts four", "steep", [(7, 0, "336 339 345 352"), ("337 340 346 353 359", 0, ""),
                                                  ("338 341 347 354 360 367 373 377", 0, "")], "= 240 240", "s", rise=2)
    rock("four-right", "s2 four", None, [(6, 0, ""), (7, 0, "")], "= =", "s", like="right/1 right/2")
    rock("four-right-steep", "s2 four", "steep", [(6, 0, "908 913"), (7, 0, "909 339 345 352"), ("337 340 346 353 359", 0, ""),
                                                  ("338 341 347 354 360 367 373 377", 0, "")], "= = 240 240", "s", rise=2)
    rock("four-left-steep", "steep", "four", steep[:2] + [(0, 2, "344 350 357 | 363 370 376 405"), (1, 2, "351 358 | 406 371")],
         "240 240 = =", "s", rise=2)
    world.meet("small-first", "right-beside right-up right-down right-steep", 966)
    world.meet("deep-small-first", "deep-right deep-right-beside deep-beside deep-right-up deep-right-down deep-right-steep", 966)


WORLDS = {"VILLAGE": village, "ED": ed, "BONUS": bonus, "MEDIEVAL": medieval, "HAUNTED": haunted, "WEST": west}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("maps")
    parser.add_argument("output")
    parser.add_argument("worlds", nargs="*", default=list(WORLDS))
    parser.add_argument("--pictures", help="where <WORLD>-palettes.png and <WORLD>-tiles-<number>.png are, when not beside the maps")
    parser.add_argument("--check", action="store_true")
    options = parser.parse_args()
    for name in options.worlds:
        world = World(options.maps, name)
        WORLDS[name](world)
        world.learn()
        while world.learn_other():
            world.learn()
        world.weigh()
        world.join()
        world.find_stands()
        world.find_things()
        world.learn_other_things()
        world.find_edges(options.pictures or options.maps)
        world.check_floors({"HAUNTED": "stern bow", "WEST": "deep-beside-down deep-beside-up"}.get(name, ""))
        world.write(os.path.join(options.output, name.lower() + "tiles.lua"))
        if options.check:
            print("\n".join(world.report))
            for thing in world.things:
                print(name, thing["name"], thing["count"], [(" ".join(on), len(cells), count) for on, cells, count in thing["on"]])
            count = missing = 0
            for room, rows in world.rooms.items():
                seen = set()
                for chain in world.grounds[room]:
                    for part in chain:
                        world.mark(seen, room, *part)
                for y, row in enumerate(rows):
                    for x, tile in enumerate(row):
                        if tile != EMPTY:
                            count += 1
                            missing += (x, y) not in seen and world.picture_of(tile) not in world.owned
            print("%s: %d of %d tiles are something else" % (name, missing, count))


if __name__ == "__main__":
    main()
