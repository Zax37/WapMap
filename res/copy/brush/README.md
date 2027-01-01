# Brushes

A brush places tiles that fit what's already on the map. There are two places for them:

* `games/<id>/brushes/level<N>.lua` has all brushes of one level of a game. They come with the editor. In a game without numbers of
  levels the file has the name of a set of tiles in lower case, such as `village-tiles-1.lua` in Lomax.
* `brush/*.lua` is for your own scripts, one brush in a file. The name has to begin with the letter of the game: `c` for
  Claw, `g` for Gruntz, `m` for Get Medieval. Files that came with WapMap 0.6.0, such as `c1wall.lua`, are skipped: an update
  doesn't remove them. If you've changed one, give it another name.

"Reload brushes" in the brush window reads both again, so there's no need to restart the editor.

## Painting

* **Shape**: a point follows the mouse, a line and a rectangle are drawn from where the button was pressed to where it's
  released. Shift makes a square, or a straight line. The slider sets the size of the brush, the same for all brushes; a
  rectangle doesn't need it.
* **Where to paint**: "Only on empty" leaves everything that's already on the map, except for edges of rocks and walls, which
  follow the shape. "Only on tiles" doesn't paint in the air. Things of many tiles, like a door, are painted whole or not at
  all.
* **Things of many tiles**, like a house, a hill or a skull, never dig into a rock. When there's no room for one under the mouse,
  it goes to the nearest place that has some, up to three tiles away. A rock or a wall painted across a ladder or a column cuts it:
  it ends there and goes on behind.
* **The eraser** has a button of its own. What is left gets new edges. A thing that can't be without the erased part, like a
  door or spikes, goes as a whole. A click takes what stands in front first: spikes leave the floor, a ladder leaves the wall
  behind it, and a rock leaves the inside of the cave or the water that is around it. Only when there's nothing in front, the
  background itself goes, and a cave under the ground is filled with rock. A rectangle makes everything inside of it empty.
  Spikes, a lake of lava and a sea go as a whole, but a stroke that began on something else leaves the sea. In a sea without a
  bottom, as at the ends of some original maps, only the tiles under the mouse go.
* **The right mouse button** removes what the chosen brush paints and leaves the rest. A door goes as a whole.
* When something can't be built or erased in a place without leaving a hole, the brush does nothing there.
* **The select button** selects a whole construction: a ladder, a platform, a house, a rock with everything on it, or a straight
  edge of a big rock. It can be dragged to another place or stretched by its sides, and Delete removes it. Click the same place
  again to select what else is there: an edge, a part, or what is behind. Objects that belong to it, such as a torch in a window,
  go with it, and so do enemies, crates and treasures that stand on it or hang over it. When it's removed, only those that belong
  to it go away. When there's no room, or something else would have to go, nothing changes.

## Brushes of a level

Everything a brush builds is finished: a rock has edges on all sides, a ladder has both ends, a palm stands in bushes. That's
because a level file doesn't say what was drawn on the original map, but how things are built. The same shape always gets the
same tiles, no matter in what order it was painted.

```lua
return include("brushes") {
    terrain = {
        floors = { s = { walls = true } },
        tiles = {
            ["...r"] = { 620 }, ["..rr"] = { { "<..", 621 }, 622 }, ["..r."] = { 623 },
            -- and so on
        },
    },
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 630, fill = "r" },
        { name = "Spikes", name_PL = "Kolce", icon = 686, pit = "s" },
        { name = "Ladder", name_PL = "Drabina", icon = 311, line = { 310, 311, 312 } },
        { name = "Hill", name_PL = "Pagórek", icon = 9, ground = "r", stamp = { { 8, 9 } } },
    },
}
```

### Terrain

Rocks, walls, caves and water are kept as corners of tiles. Every corner lies inside of one material, which has a letter, or in
the air, which is `.`. Four letters say what a tile shows: top left, top right, bottom left, bottom right. So `..rr` is the top
edge of a rock. `lib/terrain.lua` does all of it.

`tiles` lists tiles for each four letters. Plain numbers are variants to choose from. `{ condition, tiles... }` comes before
them and counts when the condition is true; the first such entry wins. A condition looks at the corners next to the tile:

| Condition | Corners |
| --- | --- |
| `<ab`, `>ab` | to the left, to the right (the upper one and the lower one) |
| `^ab`, `_ab` | above, below (the left one and the right one) |
| `/ab`, `\|ab` | above on the left and on the right, below on the left and on the right |
| `=ab` | the upper corners of the tile itself, for letters of `floors` |
| `vab` | further down: the first two that aren't like the lower corners of the tile |

`*` stands for anything and `!` for anything but the main material. Conditions can be put together: `<..^..`. When a side of a
tile repeats in the original in many variants, list only the usual one; doors and holes are better as brushes of their own.

| Field of `terrain` | Meaning |
| --- | --- |
| `also` | Tiles by corners that are never chosen, but may be there, such as a window in a wall. `{ condition, tiles... }` keeps them only as long as the condition is true, like the end of a shadow that needs the edge of the rock beside it. |
| `like` | Which corners to use when there are no tiles for some. |
| `open` | Letters of what's in the background, so that rocks can stand in front of it. In the corners of `tiles` a `*` means the air or any of them. |
| `flat` | Letters of what has a flat top and goes as a whole, like a sea. Anything can be right above it. |
| `floors` | Letters for the top of the main material: grass, or spikes with `walls = true`, which lie between two walls. Where the tips are only a picture and the ground below them is what kills, `firm` says how many rows of it have to stay. `behind = true` is for spikes that go on behind the edge of the wall on their right. |
| `inside` | Those letters of `open` that can't be right next to the air, such as the inside of a cave. The eraser fills them with rock. |
| `flatBottom` | Letters of water that's in the background. It comes to an erased place from the side, nothing is dug out from under it, and a rock that is taken away leaves its banks and its bottom. |
| `whole` | Letters of what has to reach from rock to rock, such as a river. The eraser takes whole columns of it and leaves banks of rock at both sides. |
| `least` | What a shape can't have: `thin`, `steps`, `narrow`. |
| `costs`, `cost` | How bad it is to change one letter into another when something doesn't fit. |
| `complete` | A function for what a list can't tell, such as water that has to reach both walls of a cave. |
| `single` | `true` when tiles have one letter each instead of four corners, as in the palisades of level 2. |

### Kinds of brushes

| Field | What the brush paints |
| --- | --- |
| `fill` | A material, given by its letter. `digs`, `leaves` and `limit` say what it can replace, what is left when it's removed, and where it can be. |
| `pit` | Spikes at the bottom of a pit. They get walls on both sides. |
| `line` | A ladder, a post or a platform: `{ first, middle, last }`. `across = true` for a horizontal one, `spans = true` for a column from the floor to the ceiling, `on` for other tiles in front of a wall, `foot` for tiles of the floor under it, `shortest` for the least length. |
| `stamp` | A picture, as rows of tiles, or a list of pictures to choose from. -9 is a place that doesn't belong to it. `hangs = true` puts the cursor at its top, `ground` is the letter of the ground that it brings when there's none. With `exact = true` it's only placed where everything around it fits already, such as a door in the corner of a wall and a floor. |
| `place` | Whatever a function builds: `place(tools, map, x1, y1, x2, y2, removing, isArea)`. |

Every brush has a `name` and `name_PL` for the window, and `icon`, the tile next to the name. `sizes` shows the slider also for
those that don't fill anything. `decorations` lists beginnings of image sets of objects that belong to what it builds. When a
`place` returns `false`, nothing changes: that's for something that can't be there whole. The same happens when `letters` of a
brush are given and there's no new thing with any of them in the end. `settle(tools, map, picture, left, top)` of a brush with
`stamp` is called when something under a picture has changed; the wooden houses of level 5 use it to show their wall in place of
tips of spikes when the spikes are gone.

`objects` of a level keeps objects in step with tiles, such as the surface of tar in level 2: `logic`, `x` and `y` from the
corner of the tile, `z`, and `imageSets` by tile.

### Strokes

One stroke builds one thing. While the button is down, it's drawn anew after each move of the mouse, from what was there before the
stroke, so nothing is left on the way. `drag` of a brush tells how it grows. It can be missing when it's the usual one:

| `drag` | What is built while the button is down | Usual for |
| --- | --- | --- |
| `"paint"` | Everything that the mouse has passed is filled, as one shape. | `fill` |
| `"column"` | It goes up or down from where the button went down to the mouse. | `line` |
| `"row"` | It goes to the left or right from there to the mouse. | `line` with `across` |
| `"area"` | It's as big as the rectangle from there to the mouse, such as a house. | `place`, `pit` |
| `"move"` | It has a size of its own and goes with the mouse, such as a window. | `stamp`, `line` with `spans`, brushes with `step` |

`place` gets the whole rectangle each time. Its `isArea` is true in a stroke when `drag` is `"area"` and the mouse has moved, and when a
rectangle is filled; rows and columns are made like after a click. These rules hold for all brushes, and a `place` has to follow
them too:

* A stroke that begins at a thing of the same kind, or next to it, goes on with it: a ladder gets longer, a bridge wider. So does one
  that goes over such a thing, which can get longer at both ends. Only houses and ships stay as they are, and a new one is built beside
  them when there's room. In a stroke `map.press` is `{ x, y }`, where the button went down.
* The same stroke again changes nothing. When just what it asks for is there already, `place` returns `true` without changing
  anything. When it returns `false`, because there's no room, the editor looks whether its thing is there: by `letters` or `find` of the
  brush, by `structures` of `things`, or by `own`, which is a list of letters, or a function `own(tools, map, x, y)` that tells whether a
  tile belongs to such a thing.
* When nothing is possible where the button went down, it begins in the first place of the mouse where it is. When nothing is possible
  under the mouse, it stays as it was before.
* It doesn't matter how fast the mouse goes. The editor passes all places on its way.

`least = { columns, rows }` is for what can't be drawn smaller: until the mouse is that far in one of the two directions, it's like after
a click. When it's far enough in only one of them, `place` gives the thing its usual size in the other. `falls` is how many rows below
the mouse it can fall on the ground, 12 when it's missing, and `tools.fall(map, x, y, far)` returns the last free row above it.
`step = { columns, rows }` tells how far apart things with a size of their own stand when the brush draws a line.

### Constructions

What can't be told by corners has rules in the level file. There are three ways, from the simplest to the most capable:

* `things` gives letters to tiles that aren't terrain. `draw[letter]` returns the tile for a place by what's around it, or
  nothing when it can't be there without something else. `corners` gives the terrain that tiles of a letter show; several,
  separated by spaces, are possible. `complete` puts there what is missing, and `prepare` changes what original maps draw in
  another way, before anything around it is changed; its last argument is `true` when something is moved. `needs` says what has
  to lie on the ground under a letter, such as grass under a trunk, `lines` which letters are lines that a rock can cut, and
  `walls` which ones a picture is never put into. Trees of level 3 are made so.
* `lib/grid.lua` reads the whole neighbourhood as letters and has a rule for each of them that says what it has to stand on
  and how it ends. Towers and tar pits of level 2 are made so, and platforms and trees of level 4.
* `lib/scene.lua` reads tiles as objects, such as a ship with its deck and masts. A brush changes the objects, and all of them are
  drawn anew. When there's no room, nothing changes. Level 8 is made so.

### Selecting

`lib/structures.lua` finds what the select button takes. It knows rocks, lines, stamps and pits of every level. A rock that ends on
all sides is taken as a whole, together with what stands on it or hangs from it (`lib/islands.lua`), or by a straight edge, which
also takes along what is on it. Very big ones only have edges. For everything else a level file says what belongs together:

| Field | What it's for |
| --- | --- |
| `varied` of the level | Pictures that come in many sizes, such as houses. They can have any size that can be put together from the pictures of their brushes and from more examples. All fields are at the top of `lib/varied.lua`. |
| `things.structures` | What is built of letters, such as a tower, bushes with palms, or falling lava: which letters belong to it, what can be dragged, and how to draw it somewhere else. All fields are at the top of `lib/parts.lua`. |
| `find` of a brush | What has a shape of its own, such as the water of level 7, whose surface goes up and down: `find(tools, map, x, y)` returns its area and functions that draw and remove it. They are described above `findPainted` in `lib/structures.lua`. |
| `adapt`, `resize`, `refit`, `cut` of a brush with a `stamp` | A picture that is different in another place, such as a mast that reaches down to the deck: `adapt(tools, map, picture, left, top)` returns the picture for this place. `resize(tools, map, picture, left, top, newLeft, newTop, newRight, newBottom)` returns one of another size and its place, false when that's not possible, or nothing for the usual way. `refit` paints it anew where the old one doesn't fit, with the fields of `place`. `cut(tools, map, x, y)` is asked when one of its tiles is painted over or erased: it takes away only a part, such as one yard of a mast, and returns `true` when the rest can stay. Without it the picture goes whole. |
| `things.find` | A function that finds everything in a level that is made in its own way, like the ships of level 8. |

`lib/selecting.lua` moves and stretches what was found; games with other rules use it too, with a function that finds their things.
A change is only done when all of the thing is there afterwards, everything around is finished, and nothing else has gone away.
Otherwise the map stays as it was.

Objects go along when they stand on a tile of the thing, up to three tiles above it, or higher when they hang in a row or an arc with
such ones. `wmCanStandOn(tile)` says whether anything can stand on a tile, by its properties in the map. Objects whose logic is in
`pictures` of the game's `scenery.lua`, such as a torch on the wall behind a platform, only go along when they stand right on it.
Those in `platforms`, such as crumbling pegs, hang in the air on their own, so they stay together with everything over them.
`decorations` always go along, and are the only ones that are removed together with the thing. A thing made in its own way can say
which tiles are its ground with a function `bears(x, y)`, when `has(x, y)` isn't enough.

When a platform goes up or down, ladders that stand on it or hang from it get longer or shorter.

### Tests

`tests/brushes/claw.lua` in the source code uses all brushes of Claw at random, erases, moves and stretches what they have
built, and after each step checks that everything on the map is finished. Run it after every change, with a few more seeds for
the level that has changed:

```
lua tests/brushes/claw.lua res/copy
lua tests/brushes/claw.lua res/copy 8 5 300
```

The numbers are the level, the seed and the number of steps. `gruntz.lua`, `getmedieval.lua`, `lomax.lua` and `microman.lua`
next to it do the same for the other games.

## Other games

A level file may also return the brushes themselves, for games whose tiles follow other rules: a list of tables with
`name`, `name_PL`, `icon`, `layer`, `placed(plane, x, y, x2, y2, removing)` and optionally `settings()`. With `x2` and `y2`
the brush fills an area, otherwise they are nil. `removing` is true for the right button. `eraser = true` makes it the eraser,
and its functions `pick(plane, x, y, level)` and `reshape(plane, x, y, x1, y1, x2, y2, level)` are for selecting, see
`lib/selecting.lua`; `level` tells which of the things in this place is meant, 0 is the one in front.
`picture = { width =, tiles... }` shows rows of tiles in place of the icon, which helps when a single tile is too small to tell
what it is; -1 is an empty place. Gruntz, Get Medieval, Lomax and MicroMan do so.

### Gruntz

`ground.lua` keeps the ground as corners of tiles: each one is ground, second ground, water or a pit, and is low or up a hill.
`corners.lua` says which corners each tile has, and `area<N>tiles.lua` (made by `tools/brushes/gruntz.py`) which variants lie next
to each other in the original maps and which don't fit together, such as slanted and square corners. `things.lua` makes brushes of
it and finishes what stands on the ground. All areas have the same brushes.

* Where two kinds of edges would meet on one tile, the one that was painted stays and the other steps back, by a few tiles at
  most. Where there's no room for that, only as much is painted as fits.
* "Hill" raises the ground. "Ground" lowers it again where it touches a slope, so start from the outside of a hill. Water, pits and
  the second ground stay as high as what's around.
* "Narrow" changes a single corner: edges on both sides with nothing between them.
* A ramp has at least three tiles, with both ends. A click puts one on the nearest straight slope, and dragging along the slope
  makes it longer.
* Bridges are painted over water or a pit. Where one comes straight to a shore, it ends with stones there. "Lowered at first" is
  for bridges that a switch lifts or that come and go by themselves.
* A bridge that moves, a switched arrow and a giant rock only work in the game with an object on them (`TileTrigger` or
  `GiantRock`), so the brush adds it and the eraser takes it away. A new part of a bridge does the same as the one next to it.
* The eraser takes things on the ground first, then bridges and ramps, then water, pits, hills and the second ground. The right
  button on "Hill" lowers slopes, like "Ground".
* Rocks and other things, giant rocks, ramps, bridges, and whole ponds, pits, hills and pieces of the second ground up to 40 tiles
  can be selected. A ramp goes to the nearest slope, a bridge from shore to shore reaches the new shores. Ponds and the like go
  with all that lies on them, and can be stretched when they are rectangles. They can't be moved when other objects stand there,
  because those may be linked with places on the map.
* "Only on empty" means only on plain ground, "Only on tiles" everything else. Bridges and ramps ignore it, because they only fit
  over water and on a slope.
* Areas 4, 5 and 8 have empty tiles in pits, with the plane behind them visible. In the others fill a new map with ground first.

### Get Medieval

All dungeons share `dungeon.lua`. In the original maps a tile follows from its neighbours, and `dungeontiles.lua` (made by
`tools/brushes/getmedieval.py`) says which. "Floor" makes walls around itself where the map is empty; "Wall" removes floor, doors
and tables. Brushes don't add objects.

* A door hangs between two pieces of wall and has floor on both sides. A click in a passage makes one from side to side, a click in
  the wall between two rooms opens it, and dragging along the wall makes the door longer. When there's no place for one under the
  mouse, the nearest one within three tiles counts.
* Tables have both ends and grow when the mouse is dragged. An area gets a table in every second row, so that knights can pass.
* The eraser takes tables and whole doors first, then leaves a wall in place of floor. The right button takes away only what the
  chosen brush paints.
* Doors and tables can be selected, moved to any place where they fit, and stretched. A door in a passage always fills it. A door
  that is moved keeps its length, and only turns when it's dropped right on a wall that goes the other way.
* "Where to paint" doesn't matter for doors and tables: doors belong in walls and tables on the floor.

### Lomax

Ground of Lomax doesn't follow corners. It's made of pieces that come one after another: a beginning, columns that repeat, slopes
and an end. `lib/pieces.lua` looks for the best way through them near what was painted. So ground always has both ends, earth
below it reaches other ground or ends in the air, and slopes lead from one height to another. `lib/chains.lua` makes brushes
from that.

* One stroke is enough for an island. It follows the mouse up and down with slopes, which need a few columns, and joins ground
  that is near.
* What a stroke does to old ground depends on where it begins. On the floor of ground, up to 2 rows above it or up to 6 below it, it
  changes this ground as a whole, as if the mouse was on its floor: it makes it longer, or moves it up or down where the mouse goes.
  A click there changes nothing. In the air or on clouds it only adds ground: the floor of all that is there stays where it is, also
  when the new ground joins it. Deep in the earth nothing happens until the mouse leaves that ground.
* An area is filled with ground. Ground that its upper edge is in goes on at its own height through the rest of the area, and ground
  with only its floor in the area is raised to the upper edge. An area with ground in all columns of this edge changes nothing.
* Nothing changes far away: ends of ground stay when they are more than 6 columns from the mouse, or 18 when it can't be done
  otherwise. Only things on which the mouse was, or right where the ground has to change, can go, and they stay when they can. Under
  others the ground stays as it is, and when that's not possible, nothing changes.
* As long as the button is down, the ground is painted anew after each move of the mouse, from what was there before the stroke. So
  its shape doesn't depend on how fast the mouse is, and where nothing fits yet, going on makes room for it.
* Trees, stones, chests and other things change the ground under them and fit only in some places of it. A click puts them in a
  place that fits next to the mouse. When there's none, the ground changes a bit to make room, and where there's no ground they
  bring their own.
* In the village ground grows out of clouds, which go from one side of the room to the other. Painting above them raises them.
* In the haunted world earth goes down to the ground below when all of it is flat there, or to the edge of the map. Where neither
  works, the ground hangs in the air.
* Ghost ships of the haunted world are ground as well. "Ship" makes one with a stern and a bow, "Shipwreck" one that is broken on both
  sides. They stay in the row where the stroke began, like floating ground and white rocks (`flat`), and never join other ground
  (`alone`). What the eraser leaves of a ship keeps the stern or the bow that is on its side, and gets a broken end on the other one.
  Masts lean to one side and end at the mouse. Away from ships a mast or a stake stands behind the lower edge of the map.
* When ground changes under a tree, the tree moves to the nearest place that fits, or goes when there's none.
* Vines, sharpened trunks and piles of old coins grow from the ground to the mouse (`lib/tall.lua`). Near the ground above they join
  it, where the pieces of both fit. A vine repeats every four rows, so moving the ground above by a row or two can help. With no
  ground below, a click right under other ground makes a vine that hangs from there down to the edge of the map. Anywhere else vines
  and trunks stand behind this edge then (`free`). When the ground around changes, they get longer or shorter.
* Pillars of rocks in the medieval world have no end in the air. A click under ground makes one that goes from there down to the edge
  of the map, or to the ground below when the distance fits: that's 11 rows from floor to floor, and only every fourth column. When
  the ground above is raised or moved, they get longer and go along. They can be dragged to any other place under ground.
* Trees "at the lower edge" stand on ground that would be below the map, so only their crowns are seen. They are things without
  ground: they go anywhere along the lower edge and as high as their trunk allows. Two of them can overlap, and when one goes, the
  other one is whole again.
* A click beside a trunk of the medieval world adds a branch there (`lib/twigs.lua`), on the side where the mouse is and as near to it
  as the trunk and its other branches allow. It goes with the mouse as long as the button is down, and away from trunks nothing
  changes. The eraser and the select button take only the branch when they are on it. It can be dragged along its trunk, to the other
  side or to another trunk. Branches go along with their trunk, and when it gets shorter, those that have no place any more go.
* Ropes of the haunted world are tied to two poles (`lib/ropes.lua`). A rope goes from where the button went down to the mouse: flat,
  or a row up or down every two columns, whatever is nearest. It takes poles that are there, which get higher when they have to, and
  where there are none it makes them. A click between two poles ties it to both. No pole on ground can hold the upper end of a rope
  that goes down to the right, only those behind the lower edge of the map and the thin ones on ships can. When there's no place for
  a rope near the mouse nothing changes.
* All other brushes see the map as if it had no ropes and its poles no knots. A rope goes along with a pole that is moved, when there's
  a place for its knots, and it goes with its pole. Ground takes a rope away when the mouse paints through it, and so does a thing
  that is put right on it. Everything else leaves ropes alone. They are selected and erased as a whole, only the rope, not its poles.
* Selecting takes a thing, or ground that has an end. All of an island can be moved with what stands on it, and its sides can be
  dragged. Ground that touches the edge of the map only goes up and down. Pieces of ground that hold together, because the same thing
  stands on them or because there's something unknown between them, move together. A tree goes to the nearest place that fits, a
  vine can be dragged by its upper end. What is dragged never removes anything else: when there's no room, it stays in the last
  good place.
* Objects go along with what they hold on to (`lib/riders.lua`): enemies, pots and spikes that stand on it, flowers that grow from it,
  swings that hang from it, bonuses a bit over it, and what slides down a rope. `scenery.lua` tells it for each kind of object, by the
  first letters of its type. Those that are in the air or in the water on their own, such as platforms, stay. When a mast or a vine is
  made higher, only what is at its upper end goes along. Dragging the end of ground leaves all objects where they are, and so does
  removing something.
* In the village an island between clouds can be moved, too, and the clouds fit themselves to it. Clouds alone can't be selected.
* The eraser takes out ground with what stands on it and gives new ends to what is left. When the ground above would partly stand on
  nothing then, more goes. In the village it leaves the clouds, until nothing else is left on them.
* Rare things that `<world>tiles.lua` doesn't have, such as single crosses or unusual pillars, belong to the ground that they stand
  on or hang from: they go and move with it, and can be selected and erased. Others, such as bushes that grow from below the map, are
  one thing as far as their tiles touch: they can be selected, moved to an empty place and erased as a whole. The ground behind them
  is whole again then. The brushes do nothing where they would have to change them.
* Ground that is moved looks the same as before, with all its unusual tiles. An unusual tile becomes a usual one only where
  something next to it changed and it would look cut off (`beside` and `open` in `<world>tiles.lua`).
* One can walk over all ground in the game. Many pictures have several tiles there, with a flat floor, a slope or none, and the right
  one depends on what is beside it: in a hollow the floor is flat where a post stands. So after each change `lib/floors.lua` takes
  other tiles with the same pictures where the floor would stop (`floors` in `<world>tiles.lua`). Rocks that are only a picture in
  the maps of the game, without any floor, stay like that.

`<world>tiles.lua` has the pieces and what stands on them, only as numbers of tiles. `tools/brushes/lomax.py` makes these files
from the maps of the game and the pictures of its tiles. `lua tests/brushes/lomax.lua res/copy [set of tiles] [seed] [steps]`
checks them in the same way as the test for Claw.

### MicroMan

For `set10.lua` a place is nothing, a wall, a ladder or a small block. Ladders and small blocks fill the left or the right half of a
tile, and a ladder can have a wall in the other half. The tile of a place follows from what is around it, as in the original rooms.

* A wall has edges where it ends. At the edge of a room it goes on, because the next room begins there. When all rooms are shown as one
  map, nothing is painted between them.
* A click with the ladder brush puts a ladder on the nearest wall, up to three tiles away. It goes from the mouse down to the floor.
  Dragged up it gets higher, dragged down it ends at the mouse. An area gets one from its top to its bottom, next to its longest wall.
* Ladders go through floors, and a floor that is painted over a ladder leaves room for it, but only when the ladder comes out at both
  ends. A part of one that would end inside a wall becomes a wall. A ladder that has nothing left to lean on goes away.
* The eraser takes ladders and small blocks first, then walls. A rectangle makes everything inside of it empty.
* Ladders, small blocks, pieces of wall up to 150 tiles, platforms and pillars, also those that are joined with other walls at their
  ends, and straight edges can be selected. Ladders that lean only on what is dragged go along and stand on the floor again. So do
  objects that stand on it, lie a bit over it, or shoot out of it. Elevators and other things that are in the air on their own stay.
* "Where to paint" doesn't matter for ladders, they belong next to walls.

## Your own scripts

The script sets `gameID` (`wmCLAW`, `wmGRUNTZ`, `wmGETMEDIEVAL`), `levelID`, `layerName` (such as `"ACTION"`), `brushName`,
optionally `brushName_PL`, and `brushIcon`. The editor calls `cbBrushPlaced(plane, x, y)`, also to show a preview.

`wmGetTile(plane, x, y)` returns a tile, `wmEMPTY`, `wmFILLED` or `wmOUTOFBOUND` (also behind the edges of a plane that
repeats), and `wmPlaceTile(plane, x, y, tile)` changes it. `brushStepX` and `brushStepY` say how far the mouse has to be dragged
before the brush is used again, for brushes that place a whole house. The editor repeats the brush to fill an area and checks
the tile under the cursor when it may not paint everywhere. A script that does it better sets `brushTools = true`: then
`cbBrushPlaced(plane, x, y, x2, y2, removing)` gets the corners of an area, `removing` is true for the right button,
`wmGetPaintOn()` returns 0 for everywhere, 1 for only on empty and 2 for only on tiles, and `wmGetTileBefore(plane, x, y)`
returns the tile from before the current stroke. `wmGetStroke()` returns a number that stays the same as long as the button is
held, each preview has its own one too. When the mouse is fast, the brush is used in all places on its way at once.
`wmGetUsesLeft()` returns how many of these uses are still to come, so a slow script can only remember the place then, and do
its work in the last one. With `enableSettings = 1` the editor calls `cbInitSettings()`, which can add settings with
`wmAddSetting(type, label)` and read them later with `wmGetSettingValue(setting)`. The type is `wmCheckbox`, `wmDropDown`,
`wmInput` or `wmSlider`, which takes the lowest and the highest number after the label and shows up at the top of the window.
`include("name")` returns the result of `name.lua` from `brush/lib` or, when it isn't there, from the directory of the script.

Save the files in UTF-8.
