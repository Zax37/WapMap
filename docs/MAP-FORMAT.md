# Maps

One format of maps for all games: JSON in UTF-8, in files named `*.map.json`. The headers in `shared/engine` read
and write it (`map/MapJson.h`) and exchange it with WWD (`map/MapWWD.h`). They need only `json.hpp` and zlib, and the
games read their maps with the same files, so change them in both places. `shared/mapFile.h` is the editor's way to them.

- **A key is written only when it says something.** A missing one has the value given below.
- **Objects keep only the properties that mean something to them**, under names the game chooses.
- **Unknown keys are kept** when a program saves a map it doesn't fully understand.
- A row of tiles, an object and a tile's description take one line each, so changes are easy to compare.

```json
{
  "format": "map",
  "version": 2,
  "game": "my-game",
  "name": "La Roca",
  "start": {"x": 384, "y": 4736},
  "resources": {"tiles": "\\LEVEL1\\TILES", "palette": "\\LEVEL1\\PALETTES\\MAIN.PAL"},
  "tiles": {
    "12": {"collision": 1},
    "74": {"collision": {"rectangle": [0, 0, 63, 20], "inside": 2}},
    "301": {"frames": [301, 302, 303], "frameTime": 100}
  },
  "layers": [
    {
      "type": "tiles",
      "name": "Background",
      "wrapX": true,
      "wrapY": true,
      "parallax": [0.5, 0.5],
      "tileSize": [64, 64],
      "tileSets": ["BACK"],
      "tiles": [
        [1, 2, 3, 4],
        [5, 6, 7, 8]
      ]
    },
    {
      "type": "tiles",
      "name": "Action",
      "main": true,
      "z": 1000,
      "tileSize": [64, 64],
      "tileSets": ["ACTION"],
      "tiles": [
        [-1, -1, 12, 12, 74],
        [301, 12, 12, 12, 12]
      ],
      "objects": [
        {"id": 7, "type": "Officer", "x": 640, "y": 4700, "z": 4000, "image": "LEVEL_OFFICER", "properties": {"minX": 500, "maxX": 900}},
        {"id": 8, "type": "BehindCandy", "x": 720, "y": 4610, "image": "LEVEL_TORCH", "rotation": 15}
      ]
    }
  ]
}
```

## Map

| Key | Meaning |
| --- | --- |
| `format` | `map`, or a name that ends with `-map`. Required. |
| `version` | `2`. Required. A program refuses maps of a newer version. |
| `game` | Id of the game, as an editor knows it. |
| `name`, `author`, `date` | Texts. |
| `start` | Where the player begins: `x`, `y` and, when the map has rooms, `room` with the name of one. |
| `resources` | Where the pictures, palette and sounds are, in the game's own terms. |
| `tiles` | What tile numbers mean, by number; see below. |
| `layers` | From the farthest to the nearest. |
| `rooms` | Instead of `layers`, for games that move between screens. |
| `properties` | What the game needs to know about the whole map. |
| `editor` | Guides, favourite places and such. Games skip it. |
| `wwd` | What only a WWD holds, so that it comes back unchanged. |

A room has `name`, `position` (`[x, y]` among the others, when they lie on a common plan), `layers` and
`properties`, such as the names of the rooms on its sides.

## Layer

| Key | Without it | Meaning |
| --- | --- | --- |
| `type` | `tiles` | `tiles`, `picture` or `objects`. |
| `name` | | |
| `main` | `false` | The layer where the game happens and which the camera follows. At most one. A single layer is main anyway. |
| `hidden` | `false` | Not drawn. |
| `wrapX`, `wrapY` | `false` | Repeats without end. |
| `z` | `0` | Its place among objects of other layers, for games that need it. |
| `parallax` | `1` | `[x, y]` or one number: how far it moves when the camera moves by 1. |
| `offset` | `[0, 0]` | Where its left top corner lies. |
| `scale` | `1` | `[x, y]` or one number. |
| `opacity` | `1` | |
| `tileSize` | | `[width, height]`, any. Required with tiles. |
| `tileSets` | | Names of the sets of tile pictures. |
| `tiles` | | Rows of numbers, all of one length. Required with tiles. |
| `fill` | `0` | Colour of tile `-2`: an index in the palette or `"#RRGGBB"`. |
| `image` | | The picture of a `picture` layer. |
| `objects` | | Any layer can have them. |
| `properties` | | |

A tile is its number in the first set, plus 65536 for every further one, also in the map's `tiles`; `-1` is empty, `-2` filled with
one colour.

## Tile

| Key | Meaning |
| --- | --- |
| `collision` | A number for the whole tile; the game says what each does. Or an object: `rectangle` (`[left, top, right, bottom]`, the last pixels belong to it) with `inside` and `outside`, or `mask`, rows with a number from 0 to 255 for each pixel. What isn't given is 0. |
| `size` | `[width, height]` of the shape, when it isn't the tile size of the main layer. |
| `picture` | Number of its picture in the sets, when it isn't the tile's own; `-1` for none. |
| `flipX`, `flipY` | The picture is turned over. |
| `frames`, `frameTime` | Pictures shown one after another and how long each stays, in milliseconds. |
| `front` | The picture is drawn over the layer's objects. |
| `over` | More pictures over the first one, from the lowest: a list of objects with `picture`, `flipX`, `flipY`, `front`, `frames` and `frameTime`. |
| `properties` | |

## Object

| Key | Without it | Meaning |
| --- | --- | --- |
| `id` | `0` | A number to refer to it by. |
| `type` | | What it is: the logic in WAP's games. |
| `name` | | |
| `x`, `y` | `0` | Its place in the layer; fractions are allowed. |
| `z` | `0` | Higher ones are drawn over lower ones. |
| `image`, `animation` | | |
| `rotation` | `0` | Degrees, clockwise, around `x`, `y`. |
| `scale` | `1` | `[x, y]` or one number. |
| `opacity` | `1` | |
| `flipX`, `flipY`, `hidden` | `false` | |
| `properties` | | Anything JSON can say. |
| `wwd` | | `afterName`: bytes an editor of WWDs hid behind the object's name. |

An editor learns from the description of the game which properties a type has.

## Editor

What WapMap keeps in the `<wm_meta>` block at the end of a WWD (see `WapMap/io/cWWDx.h`) goes here:

| Key | Meaning |
| --- | --- |
| `program` | Which one saved the map: `name`, `version` and `build`. |
| `version`, `build`, `description` | Of the map, as its author gave them. |
| `guides` | A list of `{"x": 640}` for vertical ones and `{"y": 480}` for horizontal ones. |
| `places` | Favourite places: `name`, `x`, `y`. |

## WWD

`MapFile::Read()` reads a WWD and this format, `MapFile::ToWwd()` and `MapFile::ToJson()` give the bytes of either.
A WWD turned into a map and back stays the same: header, planes, tiles, objects and tile attributes.
What a map has no other place for, such as bytes that editors left in unused fields, is in `wwd` of the map and its layers.
A tile below `-2` is the only thing that is dropped, and `Read()` reports it.

Fields of a WWD's object that are 0 or empty aren't written. The others become properties named like in
WapMap's scripts: `score`, `points`, `powerup`, `damage`, `smarts`, `health`, `i`, `minX`, `minY`, `maxX`,
`maxY`, `speedX`, `speedY`, `tweakX`, `tweakY`, `counter`, `speed`, `width`, `height`, `direction`,
`faceDir`, `timeDelay`, `frameDelay`, `moveResX`, `moveResY`, `user1` to `user8`, `addFlags`,
`dynamicFlags`, `drawFlags` (without mirroring, inverting and hiding, which are `flipX`, `flipY` and
`hidden`), `userFlags`, `typeFlags`, `hitTypeFlags`, and the rectangles `moveRect`, `hitRect`, `attackRect`,
`clipRect`, `userRect1`, `userRect2` as `[left, top, right, bottom]`.

`WWDOptions::names` gives a type its own names: with `{"Warp": {"targetX": "speedX"}}` a map says
`"targetX": 300`, and the WWD gets it in `speedX`.

`ToWwd()` writes what a WWD can hold and returns a list of what it can't, with the layer and the object, for
the editor to show before saving: rotation, scale and opacity, properties a WWD has no place for, fractions,
animated tiles and tiles with other pictures than their own, tiles of further sets that behave otherwise than the first set's ones with their numbers, picture layers, more than one room, texts outside the code page (Windows-1252 unless
the caller names another code page). Objects of a layer without tiles move to the main one. It fails only
when no WWD can be made: without a main layer of tiles, or with tiles whose sides aren't powers of two.
