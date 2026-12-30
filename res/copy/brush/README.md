# Brushes

A brush places tiles that fit what's already on the map. There are two places for them:

* `games/<id>/brushes/level<N>.lua` has all brushes of one level of a game. They come with the editor.
* `brush/*.lua` is for your own scripts, one brush in a file. The name has to begin with the letter of the game: `c` for
  Claw, `g` for Gruntz, `m` for Get Medieval.

"Reload brushes" in the brush window reads both again, so there's no need to restart the editor.

## Painting

* **Shape**: a point follows the mouse, a line and a rectangle are drawn from where the button was pressed to where it's
  released. Shift makes a square, or a straight line. The slider sets the size of the brush, the same
  for all brushes; a rectangle doesn't need it.
* **Where to paint**: "Only on empty" leaves everything that's already on the map, except for edges of rocks and walls, which
  follow the shape. "Only on tiles" doesn't paint in the air. Things of many tiles, like a door, are painted whole or not at
  all.
* **The right mouse button** removes what the chosen brush paints and leaves the rest. A door goes as a whole.

## Brushes of a level

`level<N>shapes.lua` is for what fills an area: rock, walls, caves, in other words brushes with `sizes`. It lists what the
original map has inside and around every shape. The editor looks only at where the inside of a material is, so the same
shape gets the same edges no matter in what order it was painted, and "Remove" leaves neat edges around a hole. Such a
material may grow by one tile to every side, for its edges.

For all the other brushes `level<N>tiles.lua` knows which tiles lie next to each other in the original map, and how often. A brush only says which
tiles it paints. Edges, corners and variants around them are chosen so that neighbours look like in the original.

```lua
return include("brushes") {
    tiles = include("level10tiles"),
    groups = { rock = { { 1, 30 }, 51 } },
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 51, paint = 51, use = { "rock" }, sizes = true },
    },
}
```

Lists of tiles hold numbers, ranges `{ from, to }` and names from `groups`. An empty tile is `wmEMPTY`.

| Field | Meaning |
| --- | --- |
| `name`, `name_PL` | Name in the brush window, in English and in Polish. |
| `icon` | The tile shown next to the name. |
| `paint` | The tile under the cursor, or a list to choose from. |
| `shape` | Instead of `paint`, for more tiles at once: rows from top to bottom, each a list of what `paint` would hold. The cursor is on the first tile. |
| `use` | Tiles that may be placed around, or put in place of what's there. |
| `reach` | How far from the painted tiles the map may change: a number, or `{ left, up, right, down }`. 2 by default. |
| `sizes` | `true` lets the user paint from 1 x 1 to 10 x 10 tiles at once. |
| `stamp` | Instead of all the above, places a fixed picture: rows of tiles, or a name from `stamps` of the tiles file. -9 leaves what's on the map. The cursor is in the middle of the bottom row, or of the top one with `hangs = true`. |

Two more fields matter for materials:

| Field | Meaning |
| --- | --- |
| `inside` of a brush | Tiles from the inside, if it's not enough to take those of the same kind as `paint` from the first list of `use`. Edges can't be among them. |
| `edges` of a level | Tiles for shapes that the original has unfinished: `{ shape, tile }`, the first match counts. A shape has nine digits, for a tile and its neighbours, row by row: 0 for nothing, 1 for the first material of the level and so on. `.` and `[01]` work like in patterns of Lua. |

`objects` of a level keeps objects in step with tiles, such as the surface of tar in level 2: `logic`, `x` and `y` from the
corner of the tile, `z`, and `imageSets` by tile.

What a brush has painted stays when the next tile is painted with it. A tile that was painted, solid, climbable or deadly isn't erased to make a better match, only the "Remove" brush does that.
When a shape never appears in the original there may be no matching corner; place it by hand.

Tile files are made by `tools/brushes/claw.py` in the source code, and shapes by `tools/brushes/shapes.py`; make them again
after a change of materials in a level file. For another game write `level<N>tiles.lua` with the
same fields: `kinds` (`solid`, `edge`, `back`, `fringe`, `climb`, `death`), `right` and `below` (`[tile] = { neighbour,
count, ... }`).

A level file may also return the brushes themselves, for games whose tiles follow other rules: a list of tables with
`name`, `name_PL`, `icon`, `layer`, `placed(plane, x, y, x2, y2, removing)` and optionally `settings()`. With `x2` and `y2`
the brush fills an area, otherwise they are nil. `removing` is true for the right button. Gruntz and Get Medieval do so.

### Gruntz

`terrain.lua` keeps the ground as corners of tiles: each one is ground, second ground, water or a pit, and is low or up a
hill. `corners.lua` says which corners each tile has, and `area<N>tiles.lua` (made by `tools/brushes/gruntz.py`) which
variants lie next to each other in the original maps and which don't fit together, such as slanted and square corners. All areas have the same brushes.

* Where two kinds of edges would meet on one tile, the one that was painted stays and the other steps back, at most by
  three tiles. In a very crowded place an edge may be left open.
* "Hill" raises the ground. "Ground" lowers it again where it touches a slope, so start from the outside of a hill. Water, pits and the second ground stay as high as what's around.
* "Narrow" changes a single corner: edges on both sides with nothing between them.
* "Ramp up a hill" works in the middle of three straight tiles of a slope.
* Bridges are painted over water or a pit. On a shore they make the end of a bridge.
* Areas 4, 5 and 8 have empty tiles in pits, with the plane behind them visible. In the others fill a new map with ground
  first.

* "Only on empty" means only on plain ground, "Only on tiles" everything else. Bridges and ramps ignore it, because they only
  fit over water and on a slope.
* The right button on "Hill" lowers slopes, like "Ground". It does nothing with "Ground".

### Get Medieval

The right button leaves a wall in place of floor and doors, and floor in place of walls and tables. For "Only on empty" doors
belong in walls and tables on the floor.

All dungeons share `dungeon.lua`. In the original maps a tile follows from its neighbours, and `dungeontiles.lua` (made by
`tools/brushes/getmedieval.py`) says which. "Floor" makes walls around itself where the map is empty; "Wall" removes
floor, doors and tables. Brushes don't add objects.

## Your own scripts

The script sets `gameID` (`wmCLAW`, `wmGRUNTZ`, `wmGETMEDIEVAL`), `levelID`, `layerName` (such as `"ACTION"`), `brushName`,
optionally `brushName_PL`, and `brushIcon`. The editor calls `cbBrushPlaced(plane, x, y)`, also to show a preview.

`wmGetTile(plane, x, y)` returns a tile, `wmEMPTY`, `wmFILLED` or `wmOUTOFBOUND`, and `wmPlaceTile(plane, x, y, tile)`
changes it. `brushStepX` and `brushStepY` say how far the mouse has to be dragged before the brush is used again, for
brushes that place a whole house. The editor repeats the brush to fill an area and checks the tile under the cursor when it may
not paint everywhere. A script that does it better sets `brushTools = true`: then `cbBrushPlaced(plane, x, y, x2, y2, removing)`
gets the corners of an area, `removing` is true for the right button, `wmGetPaintOn()` returns 0 for everywhere, 1 for only on
empty and 2 for only on tiles, and `wmGetTileBefore(plane, x, y)` returns the tile from before the current stroke. With `enableSettings = 1` the editor calls `cbInitSettings()`, which can add settings with `wmAddSetting(type,
label)` and read them later with `wmGetSettingValue(setting)`. The type is `wmCheckbox`, `wmDropDown`, `wmInput` or `wmSlider`,
which takes the lowest and the highest number after the label and shows up at the top of the window. `include("name")` returns the result of `name.lua` from
`brush` or `brush/lib`.

Save the files in UTF-8.
