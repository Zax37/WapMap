# Brushes

A brush places tiles that fit what's already on the map. There are two places for them:

* `games/<id>/brushes/level<N>.lua` has all brushes of one level of a game. They come with the editor.
* `brush/*.lua` is for your own scripts, one brush in a file. The name has to begin with the letter of the game: `c` for
  Claw, `g` for Gruntz, `m` for Get Medieval.

"Reload brushes" in the tile picker reads both again, so there's no need to restart the editor.

## Brushes of a level

`level<N>tiles.lua` knows which tiles lie next to each other in the original map, and how often. A brush only says which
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
| `name`, `name_PL` | Name in the tile picker, in English and in Polish. |
| `icon` | The tile shown next to the name. |
| `paint` | The tile under the cursor, or a list to choose from. |
| `shape` | Instead of `paint`, for more tiles at once: rows from top to bottom, each a list of what `paint` would hold. The cursor is on the first tile. |
| `use` | Tiles that may be placed around, or put in place of what's there. |
| `reach` | How far from the painted tiles the map may change: a number, or `{ left, up, right, down }`. 2 by default. |
| `sizes` | `true` lets the user paint from 1 x 1 to 5 x 5 tiles at once. |
| `stamp` | Instead of all the above, places a fixed picture: rows of tiles, or a name from `stamps` of the tiles file. -9 leaves what's on the map. The cursor is in the middle of the bottom row, or of the top one with `hangs = true`. |

`objects` of a level keeps objects in step with tiles, such as the surface of tar in level 2: `logic`, `x` and `y` from the
corner of the tile, `z`, and `imageSets` by tile.

A tile that was painted, solid, climbable or deadly isn't erased to make a better match, only the "Remove" brush does that.
When a shape never appears in the original there may be no matching corner; place it by hand.

Tile files are made by `tools/claw-brushes/gen.py` in the source code. For another game write `level<N>tiles.lua` with the
same fields: `kinds` (`solid`, `edge`, `back`, `fringe`, `climb`, `death`), `right` and `below` (`[tile] = { neighbour,
count, ... }`).

## Your own scripts

The script sets `gameID` (`wmCLAW`, `wmGRUNTZ`, `wmGETMEDIEVAL`), `levelID`, `layerName` (such as `"ACTION"`), `brushName`,
optionally `brushName_PL`, and `brushIcon`. The editor calls `cbBrushPlaced(plane, x, y)`, also to show a preview.

`wmGetTile(plane, x, y)` returns a tile, `wmEMPTY`, `wmFILLED` or `wmOUTOFBOUND`, and `wmPlaceTile(plane, x, y, tile)`
changes it. With `enableSettings = 1` the editor calls `cbInitSettings()`, which can add settings with `wmAddSetting(type,
label)` and read them later with `wmGetSettingValue(setting)`. `include("name")` returns the result of `name.lua` from
`brush` or `brush/lib`.

Save the files in UTF-8.
