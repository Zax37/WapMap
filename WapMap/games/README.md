# Game scripts

Everything specific to a game lives in `games/<id>/game.lua` next to the editor (`res/copy/games` here). A game
is supported when its directory exists, and removing the directory removes the support. `game.h` is the editor's side of
this interface; it doesn't depend on the rest of WapMap, so scripts can be tested without it (`tests/games`).

Claw has a complete set of windows and drawing, Gruntz and Get Medieval a few windows to start from. Lomax shows how to support a
game with maps in the common format (`docs/MAP-FORMAT.md`) and graphics next to them.

## Adding a game

`levelPrefix`, `packages` and `folders` are enough to open maps; `res/copy/games/getmedieval` shows a small game with a few
windows. The file returns a table:

| Field | Meaning |
| --- | --- |
| `api` | Version of this interface, `1`. Required. |
| `name` | Name shown to the user, also the name of its path in `settings.cfg`. |
| `wwdGame` | A number that identifies the game while the editor is running. Given automatically when missing. |
| `offered` | `false` hides the game from the options and from new maps. |
| `levelPrefix` | A map whose tiles path starts with this and a number belongs to the game; the number is the level. |
| `extension` | Extension of the game's maps, `wwd` by default. Recognizes them when no other game uses it. |
| `levels` | Number of levels. |
| `levelName` | Name of a level in the window of a new map; `%d` is its number. |
| `newMap` | `{ file, tilesPath, extraPlanes }`. `file` is a map in the game's directory to start from, without it the map is empty. `tilesPath` is written to its header, made of `levelPrefix` and the folder with tiles by default. `extraPlanes` lets the user leave out planes other than the main one. `%d` is the level in both paths. |
| `archive`, `executable` | Files in the game's directory. |
| `packages` | List of `{ source, mount, describesAssets, otherLevels }`: directories of the archive to load and the prefix of their image sets. `%d` is the level. `describesAssets` lets the custom directory of a map describe what's in the package; it only works for the one mounted as `LEVEL`. `otherLevels` lets `*.map.json` maps use files of any level: the package is loaded for each level chosen in the Assets menu, and `%d` in `mount` becomes its number (`LEVEL5_...`). Such a game's maps can also be saved from WWD to `*.map.json` and back. |
| `mapBundles` | A table when the game reads the own files of a `*.map.json` from asset bundles (JSON, PNG and WAV) in the folder with the map's name, see `shared/assetBundle.h`. `withoutImages` lists the bundles whose pictures it doesn't use. |
| `folders` | `{ images, sounds, anims, tiles, logics }`: names of the folders in the archive. `IMAGES`, `SOUNDS`, `ANIS`, `TILES` and `LOGICS` by default. |
| `defaultDirection` | Part of image set names that the names of animations leave out. |
| `transparent` | `{ index = n }` (palette index) or `{ color = 0xRRGGBB }`. |
| `teamColors` | `{ folder, from }` for images in the colors of a team. `folder` is the place of palettes in the archive (of what is in `PALETTES`, for converted games) and `from` lists the basic ones. With `from = { "TOOL" }` the team `RED` turns the colors of `TOOL.PAL` into those at the same places of `REDTOOL.PAL`. |
| `startMarker` | `{ imageSet, frame, z }` drawn where the player starts. |
| `logics` | All logics of the game: suggested in object properties, which warn about any other. Every game has its own list. |
| `types` | Kinds of objects, below. |
| `toolbar`, `toolbarItems` | Buttons for adding objects, below. |
| `items` | List of `{ id, imageSet, hint, unusableHint }`: what containers and enemies can hold, what an item does, and why it does nothing in some objects. |
| `editors` | "Easy edit" windows, below. |
| `movedArea` | `function(obj)`: what happens to the area in `minX` to `maxY` when the object is moved. `"always"` moves it too, `"ask"` asks the user, nothing moves it only with copies. With `"attackRect"` as the second result it's about that rectangle. |
| `treasures` | List of `{ imageSet, label, value }` counted in map statistics. `imageSet` is a part of the name. |
| `brushPrefix`, `brushConstant` | What names of the game's files in `brush` begin with, and the name of the game in them. |
| `oldBrushes` | Names of files, without `.lua`, that older versions had in `brush`. An update doesn't remove them, so they are skipped. |
| `installKeys` | List of `{ key, prefix, subkey, value }`: where in `HKEY_LOCAL_MACHINE` the installation directory is written. With `prefix` the first subkey of `key` that begins with it is searched. |
| `launch` | Parameters for testing a map, below. |
| `startLogic` | Logic of the object where the player starts, for games that don't use the place from the map's header. The menu has no item for that place then. |
| `startPlace` | `{ room, x, y }`: where the player starts when no object with `startLogic` is in the map. |
| `mapFields` | What the map properties window shows, everything by default: `name`, `author`, `date`, `rezPath`, `tilesPath`, `palettePath`, `exePath`, `compression`, `useZ`. What is left out stays in maps as it was. Windows of `*.map.json` never show what this format has no place for. |
| `planeFields` | The same for plane properties: `planes` (adding, deleting and choosing the main one), `name`, `tileSet`, `size`, `tileSize`, `movement`, `z`, `noDraw`, `wrap`, `autoTileSize`. An empty list turns the window off. |
| `isEnd` | `function(obj)`: whether the player finishes there, for objects with the trait `levelEnd`. All of them by default. |
| `icons` | Paths of the game's `*.ico` files, as seen from the map. The first one that is there is shown on the tab of the map in place of `icon.png`. |
| `scene` | `function(map)`: what the game shows behind a room, below. |
| `isStart` | `function(obj)`, for games where the logic alone doesn't tell that the player starts there. Needs `startLogic` too. |
| `properties`, `collisions`, `assets`, `roomName`, `objectName`, `roomLayers`, `roomLinks` | For maps in the common format, below. |

Everything except `api` is optional. `toolbar` and `items` can also be functions that take the level number and return the
list. Mistakes, unknown fields included, are logged; a game whose `game.lua` fails isn't available.

`include("name")` runs `name.lua` from the same directory and returns its result. `inherit("claw")` returns the table of
another game, so that a similar one only changes what differs (see `claw2`). Scripts have Lua's basic, `string`, `table` and
`math` functions, but no access to files or the system. Write them so that they work in both Lua 5.1 and 5.4.

Captions are either `Section.Key` of the language files, plain text, or text with `{Section.Key}` inside.

Apart from scripts the directory can contain `icon.png` (16x16), `iconBig.png` (32x32) and `levels.png`, a row of 16x16 icons
of the levels.

### Launching

Without `launch` the game is started with no parameters. It has these fields:

| Field | Meaning |
| --- | --- |
| `version` | `{ major, minor }` of the first executable that understands the parameters. |
| `section` | Section of `settings.cfg` for the options. |
| `title`, `missing` | Shown over the options; `missing` when the version is too old. |
| `fromPosition` | `true` when the game can start in any place of the map. |
| `options` | List of `{ kind, id, key, label }`, where `kind` is `checkbox` or `resolution` and `key` is the name in `settings.cfg`. A resolution uses two names, with `Width` and `Height` added. |
| `arguments(map, options)` | Returns the list of parameters. `options` holds the checkboxes by `id`, and `width`, `height`, `x` and `y` when they are set. |

## Brushes

`brushes/level<N>.lua` in the game's directory has the brushes of a level, `brushes/<set of tiles>.lua` those of a set of tiles. `res/copy/brush/README.md` describes them.

### Maps in the common format

A `*.map.json` belongs to the game whose directory is named in its `game`. What the editor doesn't show is kept when it's saved.

`properties` tells which fields of an object show the properties that the game has under its own names. It's a list of:

| Field | Meaning |
| --- | --- |
| `name` | Name in the map. |
| `field` | Where a number is shown, for example `smarts`. |
| `fields` | The same for a list of numbers, in place of `field`. Numbers that don't fit are kept. |
| `reference` | `true` when it's the `id` of another object. It's removed together with that object. |
| `flagProperty`, `flag` | A property with a bit that is set when there is a reference. |
| `types` | Logics that have this property, all by default. The same field can show other properties of other logics. |
| `optional` | `true` when new objects don't have to say it when it's 0. |
| `numbers` | For a list of `{ number, value }` pairs: the number whose value each of `fields` shows. Other pairs are kept. |
| `text` | `true` for a text, shown in the field `name`. |
| `mirror`, `invert` | Bits of the number that turn the object over; the editor shows them in its own way. |
| `layer`, `layers` | The lowest bit and the number of values of a part of the number that is shown as `z`. |
| `axis` | `"x"` or `"y"` when it's a place in the room, `"direction"` when the direction of the object tells which one. |
| `special` | `{ inFile, inEditor }`: a number that isn't a place, and what the editor shows for it. |

Other properties go by the names from Objects below.

The fields only matter to scripts and drawing. The object properties window of such maps shows everything that the object has in the
file, under its own names, and suggests what objects of the same type have in the map and what `properties` lists for this type.

`collisions` is the list of kinds of ground of the game, in place of clear, solid, ground, climb and death. `label`, `group` and `hint`
are texts like in the windows, so also `"{Section.Key} 2"`. Each kind is a table with:

| Field | Meaning |
| --- | --- |
| `value` | Its number in the map. |
| `label` | What it's called on the list in the tile properties. The number is only in the tooltip. |
| `hint` | What it does in the game, for the tooltip. |
| `color` | `0xAARRGGBB`. The legend on the map has one line for each color. |
| `group` | What that line says, `label` by default. Give it to all kinds of the same color. |
| `left`, `right` | How high the ground reaches at both edges of the tile, in hundredths of it. |
| `hangs` | `true` when these are counted from the top, for ceilings. |
| `parts` | In place of the heights: a list of `{ x1, y1, x2, y2 }`, the parts to color, in hundredths of the tile. |
| `offered` | `false` when the list shows it only for a tile that already has it, for example the second number of the same thing. |

`assets(map)` lists the graphics of a map, for games that don't have an archive. `map` holds `name`, `resources` (as in the
file), `room`, `tileSets` (names of the sheets of tiles) and `readJson(name)`, which reads a file from the directory of the map and
returns `nil` when there's none. The function returns a table with:

- `tileSets`: a part (below) for the name of each sheet, or `{ tiles = { [number] = list of parts } }` when tiles aren't in rows;
- `images`: for the name of each image set, a table of images by their ids. An image is a list of parts drawn one over another.
  The editor puts `GAME_` before these names, and before those that objects have in the file;
- `logics`: what the objects of this map can be, in place of `logics` of the game.

A part is a table with `file`, a PNG next to the map or one directory above it (`../name.png`), or in the directory of the script with `own = true`; `palette` and
`row`, another PNG with colors in rows (the file's own colors without it); `x`, `y`, `width`, `height` in the file (all of it by default);
`offsetX`, `offsetY` of its upper left corner from the object; `flipX` and `flipY`. Color 0 is transparent, or
what is more than half transparent in a PNG without a palette.

`roomName(room)` returns how a room is called in the menu. A room has `name`, `number` (from 0), `width` and `height` in tiles, and
`map` (the name of the map) and `logics`, a list of those that its objects have.

`objectName(obj, ctx, kind)` returns what an object is called on the map, in the search and on lists of linked objects, when its logic
isn't a name. With `kind` equal to `"kind"` it's asked about all objects of this logic, and `obj` has nothing else. Without the function,
or when it returns nothing, it's the logic.

`roomLayers(room)` is for games whose layers are separate rooms. It gets the same `room`, and returns a list of `{ room, label }`, the
number and the name of each room that is seen together with this one, and of this one too, the nearest first. The list of layers on
the toolbar shows them, and choosing one opens it at the same place, told by `scene` when it's among its layers. When a room
belongs to more than one such list, the editor keeps the one that it was opened from.

`scene(map)` tells how the game shows a room together with others. It's only a picture in the editor: nothing of it is saved. `map` is
the same as for `assets`, and `map.objects(number)` gives copies of the objects of a room. The function returns nothing, or a table with:

- `width` and `height` of the game's screen in pixels, and `top`, when the camera doesn't show the first rows;
- `loopX` and `loopY`, when whoever leaves the room at one side comes back at the other: the editor shows it repeated then;
- `centerX` and `centerY`, the place of the screen that rooms with a `scale` get closer to, the middle by default;
- `layers`, the rooms behind, the nearest one first. Each has `room` (its number), `scale`, and `paceX`, `paceY`, `x`, `y`: where the
  camera in it is, as a part of the way of the camera in the edited room and pixels added to it;
- `front`, the room that has the edited one right behind it, with `room` and `scale` (of the edited one when it's seen from there).
  Its objects that lead here and have `surfaces` are shown as the way back.

`roomLinks` is for games whose rooms make up one map: `{ left, right, up, down }` are the names of the properties of a room that
tell the names of the rooms next to it. The editor then opens all rooms at once, as one more room with an empty `name`, and
puts everything back in its room when saving. All rooms have to have the same size, and one layer. Ways to rooms that can't be
put next to each other are shown as arrows, and rooms that can't be reached from the first one are marked.

## Objects

Functions get the object as `obj`, with fields named like in object properties: `logic`, `imageSet`, `anim`, `name`, `x`,
`y`, `z`, `i`, `score`, `points`, `powerup`, `damage`, `smarts`, `health`, `minX`, `minY`, `maxX`, `maxY`, `speedX`, `speedY`,
`tweakX`, `tweakY`, `counter`, `speed`, `width`, `height`, `direction`, `faceDir`, `timeDelay`, `frameDelay`, `moveResX`,
`moveResY`, `user1` to `user8`, the flags (`drawFlags`, `dynamicFlags`, `addFlags`, `userFlags`, `typeFlags`,
`hitTypeFlags`), and the rectangles `moveRect`, `hitRect`, `attackRect`, `clipRect`, `userRect1`, `userRect2`.

A rectangle is a table `{ x1, y1, x2, y2 }` with these names as keys. Reading one gives a copy: to change it, assign a whole
one. `obj` can only be used during the call, and only changed where noted.

`ctx` holds:

- `room`, the one that is open, as in `roomName`;
- `level`, `planeWidth` and `planeHeight`; `x` and `y`, where a new object is placed;
- `bounds` of the drawn object, `hotX` and `hotY`: the hot spot of its image, from the center of the image;
- `isNew`, whether the object is just being made. Only then can `open` choose an image or a sound for it: any other object keeps what
  it has, also what the window doesn't know, until the user chooses something else. When nothing was changed in the window, saving
  leaves the object exactly as it was, whatever `open` and `save` do;
- `movedX` and `movedY`, how far the object has just been dragged;
- `editing`, whether the window of the object is open;
- `firstSound`, one of the loaded sounds for objects that must have some;
- `hasImageSet(name)`, `hasSound(name)`, `images(set)` (ids of the images), `imageWidth(set, id)`, `text("Section.Key")`;
- `object(id)`, another object of the map to read from, or `nil`;
- `objects(logic, fields)`, a list of the objects of the map with this logic, each a table with `id`, `x`, `y`, `logic`,
  `imageSet` and the listed fields, for example `{ "smarts", "moveRect" }`;
- `logics()`, a list of what objects of the map can be;
- `imageSets()`, a list of the names of all image sets loaded for the map, its own and those of other levels included. What a level
  offers can depend on them instead of the number of the level;
- `sameLook(set, set)`, whether two image sets look the same: they have the same ids, and their first images only differ by small
  changes of colors, as between the palettes of two levels. Lists can leave out such repetitions;
- `tile(x, y)`, what tile is at this place in pixels: `{ id, attribute }`, or `nil` when it isn't known, for example outside of the
  editor.

## Types

The first entry that matches the object is used, so put special cases first.

| Field | Meaning |
| --- | --- |
| `id` | Name of the type. |
| `logics` or `logicContains` | Logics it applies to, or a part of their name. |
| `anyLogic` | `true` in place of these makes it apply to all objects. |
| `imageSets`, `exceptImageSets` | Narrow it down by image set. |
| `editor` | Name of its "easy edit" window. |
| `traits` | What the editor should treat it as, below. |
| `sprite(obj, ctx)` | What to draw instead of the object's own image, below. |
| `contents(obj)` | Ids of the items inside. The table can also have `unusable` (ids that do nothing there), and `imageSet` drawn behind the first `count` items. |
| `overlay(obj, ctx)` | List of things to draw on the map for the object. |
| `handles(obj, ctx)` | List of points that change numbers of the object when they are dragged on the map, below. |
| `destination(obj, ctx)` | Where an object with the trait `warp` leads to: `{ room, x, y }`, or `{ room, logic }` for the first object with this logic there. Without `room` it's the same one. Nothing when it doesn't lead anywhere. |

Traits: `enemy`, `boss`, `treasure` (can drop items), `soundTrigger`, `checkpoint`, `levelEnd`, `warp` (leads to `speedX`,
`speedY` without `destination`), `container` (its contents can be randomized) and `noDescription` (its parameters aren't written on the map).

A sprite has these fields, all optional: `imageSet`, `frame`, `x` and `y` that move it, `copies` with `stepX` and `stepY` to
repeat it in a row, `behind` with a list of `{ imageSet, frame, x, y }` drawn before it, and `margin`, a rectangle that tells
how much further than the sprite the drawing reaches (`x1` and `y1` are negative then), and `alpha` from 0 to 255. For rooms drawn
behind another one it can have `marker = true` when only the editor shows it, `order` (higher ones are in front), and `onScreen`
with `paceX`, `paceY`, `everyX`, `everyY`: it has a place on the screen then, moved back by this part of the way of the camera and
repeated every this many pixels. `surfaces` are things between the edited room and the first one of the scene's `layers`, the
furthest one first. Each has `imageSet`, `frame` and either `x`, `y` and `depth`, or four `corners` with these fields: of the image
from its upper left one and clockwise, seen only from this side. The place is counted from the object, and the depth from 0 in the
edited room to 1 in the other one.

`front` is a list like `behind`, but drawn after the sprite, never turned over, and doesn't need a `margin`. It shows what the
game adds to the object or what is hidden in it, like the king on a fort in Gruntz. The sprite and the parts of both lists can have
`colors`, the name of a team from `teamColors`. A part whose image isn't loaded is left out. The place of the object doesn't
change, and nothing of this is saved in the map. A sprite is only given `hasImageSet` and the hot spot in `ctx`; other objects can
be shown by an overlay, which is drawn for the selected object.

An overlay is a list of tables with these fields:

| Field | Meaning |
| --- | --- |
| `kind` | `area`, `arrow`, `line`, `image` or `text`. |
| `x1`, `y1`, `x2`, `y2` | Place on the map; images and texts only use `x1`, `y1`. An edge of an area at 0 is unbounded. |
| `color` | `0xAARRGGBB`. |
| `text`, `values` | A text, and numbers shown after it. An area can have them too. |
| `fill` | `false` only draws the outline of an area. |
| `twoHeaded` | An arrow with both ends. |
| `imageSet`, `frame`, `angle` | An image; the object itself when there is no `imageSet`. The angle is in degrees, clockwise. |
| `centered`, `large`, `offsetX`, `offsetY` | Look of a text; the offsets are in pixels regardless of zoom. |
| `nextToImage` | A text to the right of the last image, whose center is at `x1`, `y1`. |

A handle is a small square on the map, for example at the end of a rope. It works on a selected object, also without its editor, and
one drag is one step to undo:

| Field | Meaning |
| --- | --- |
| `field` | The number of the object that it changes. |
| `x`, `y` | Its place when the number is 0. |
| `stepX`, `stepY` | How far it is to the place for the next number, also a fraction or negative. The handle only moves along this line. |
| `min`, `max` | The lowest and highest number, 0 and no limit by default. |
| `input` | The field of the object's editor that has this number, `field` by default. While the editor is open the handle changes it, and `changed` should copy it to the object. Without such a field the handle can't be dragged then. |

A handle that can be dragged in every direction has these instead of `field`, `input`, a step and limits:

| Field | Meaning |
| --- | --- |
| `id` | Its name, to find it again while it's dragged. |
| `x`, `y` | Its place. |
| `drag(obj, x, y, ctx)` | Changes the numbers for a new place. The object is always the one from before the drag. |
| `fields`, `inputs` | Lists of the numbers that `drag` changes, and of the same ones in the object's editor, in the same order. |
| `shown` | Numbers shown next to it while it's dragged. |

## Links

Many objects keep the ids of others: a trigger those of the switches that work it, a pot the one of what comes out of it. `links`
in `game.lua` lists such ways:

| Field | Meaning |
| --- | --- |
| `id`, `label` | Name for scripts and text for the user. |
| `fields` | Where the ids are: numbers of the object, or whole rectangles with four places each. |
| `from`, `to` | Ids of the types that keep the ids and of those that can be linked. Any when missing. |
| `reversed` | `true` when the arrow leads to the object that keeps the id. |
| `keepPlaces` | `true` when the places mean something. Otherwise the list ends with the first 0 and has no gaps. |
| `color` | Of the arrow, `0xAARRGGBB`. |

    links = {
        { id = "door", label = "EditObj_My.Door", from = { "lever" }, to = { "door" }, fields = { "smarts" } },
    },

This is enough for the editor to draw arrows for the selected object, whichever side of the link it is on, and to link objects by
clicking them (Link objects in the menu of an object, or L). The same way it follows copies of linked objects and removes links to
deleted ones. A field of the kind `links` (below) puts them in a window.

## Toolbar

Only what the game lists here can be added with a button or from the "new object" menu, besides an empty object. `toolbar` is a
list of groups of names; `toolbarItems` describes them:

| Field | Meaning |
| --- | --- |
| `imageSet`, `frame` | The icon when there is no drawing: an image from the graphics of the open map, the first one of the set by default. Bigger ones are made smaller. |
| `icon`, `menuIcon` | One of the editor's own icons, for items without a drawing or `imageSet` and until the graphics are loaded; a star by default. `menuIcon` is needed when the menu has another one. |
| `caption`, `tooltip` | Texts in the menu and over the button; the same by default. |
| `levels` | Levels that have it, all by default. |
| `available(ctx)` | Returns whether a level that isn't in `levels` can have it too, usually because the map has the graphics. `ctx` holds `level`, `hasImageSet`, `imageSets` and the like, but no place or object. |
| `create(obj, ctx)` | Fills in the new object. |
| `openEditor` | With `false` the object sticks to the cursor instead of opening its editor. |

The drawing is `toolbar/<name>.png` in the game's directory: the 32x32 icon of the button and, to the right of it, the 16x16 one
for the menu. It should be grey with a light shadow, like the icons of the editor. The ones that are there were made from
`tools/toolbar-icons` by `tools/make-toolbar-icons.py`. Most of the editor's own icons come from Claw, so other games should have
their own.

Users can add objects of a map to the toolbar and the menu ("Add to the map's toolbar" in the menu of an object). These are
copies of whole objects, saved in the map; scripts have nothing to do with them (`WapMap/ownObjects.h`).

## Editors

An editor has a `title`, a text or a function `title(obj, v, ctx)` when the same window serves more kinds of objects: the title says
what the object is, so don't repeat it in a label. It also has these functions, of which `layout` and `save` are required. All but `layout` can change `obj`; `v` holds
the values of the fields.

- `open(obj, v, ctx)` prepares the object and fills `v`.
- `layout(obj, v, ctx)` returns the list of fields. It's called again after every change; `false` and `nil` are skipped, so
  a field can be written as `v.animated and { ... }`.
- `changed(obj, v, ctx, field)` reacts to a change right away, so that it's visible on the map.
- `save(obj, v, ctx)` stores the values in the object. Maps of the games have values that a window doesn't expect: leave
  alone everything the user hasn't changed, and only mark a value as `invalid` when the object didn't have it already.
- `next(obj, v, ctx)` prepares the values for another object placed after this one.
- `moved(obj, v, ctx)` is called after the object was dragged by `ctx.movedX`, `ctx.movedY`.
- `others(obj, v, ctx)` returns more objects to put on the map, each as a table of what differs from the edited one. They
  show right away and stay when the window is saved.
- `overlay(obj, v, ctx)` returns what to draw on the map instead of the usual overlay.

`single = true` removes the "add next" button. The table returned by `layout` can have `confirm`, a question asked before
saving.

A field is a table with these keys, most of them optional:

| Key | Meaning |
| --- | --- |
| `kind` | One of the kinds below. |
| `id` | Name of its value in `v`. |
| `label` | Text next to it. |
| `hint` | Shown when the mouse is over it. |
| `enabled` | `false` greys it out. |
| `invalid` | `true` marks the value as wrong; the object can't be saved until it's corrected. |
| `min`, `max` | Range of a number, or `max` as the number of slots of `items`. |
| `options` | List of `{ value, label, icon, imageSet, index, hint, enabled, gap }` to choose from. Without `index` the image is animated. `gap` is an empty place in a grid. |
| `columns` | Of a grid of icons or images, as many as fit by default; or of `items`, 6 by default. |
| `upwards` | `items` with the first row at the bottom, like things that stand on each other. |
| `rows` | Of a list, or of a text with more than one line. |
| `sameRow` | Placed next to the field before it. |
| `saves` | A button that saves the object and closes the window. |
| `confirm` | A question asked before pressing a button. |
| `groups` | Tabs of `image`: `{ label, prefix, imageSets }`. A set belongs to the first one that lists it or its prefix, or has neither. |
| `separate` | Image sets in which every image of `image` is a separate choice. |
| `forNext` | The field is only used by "add next". |
| `pickHeight` | A number that can be picked on the map as the height above the object. |
| `pickTile` | A number that can be picked on the map as the number of a tile. |
| `link`, `incoming` | Which of `links` a field shows; with `incoming` those are the objects that keep the id of this one. |
| `mirrored` | A vector that points right for a negative x. |
| `imageSet`, `frame` | What marks a point on the map. For `items`, drawn next to the first `count` slots. |
| `unusable` | Items that can be put in but do nothing. |

Kinds: `label`, `separator`, `checkbox`, `number`, `text`, `choice`, `list` (a choice that shows a few rows at once),
`imageChoice`, `image` (any of the loaded ones; the value is the name of the set, with `:` and the id of the image for sets in
`separate`), `point` (`{ x, y }`), `handle` (a point dragged on the map, not in the window), `vector` (`{ x, y }` from the
object, an arrow on the map), `area` (`{ x1, y1, x2, y2 }`), `items` (list of ids, 0 for an empty slot), `sound`, `animation`
(names from their banks), `links` and `button`.

An option of `imageChoice` without `imageSet` is an empty place, for "nothing".

`links` is a list of linked objects with buttons to pick them on the map and to remove them. It reads and writes the fields of the
object by itself, so it needs no value in `v`: `{ kind = "links", link = "door" }`. Its `id` is the same as `link`, with `By` added
for incoming ones, and `label` is that of the link by default. Incoming links are stored in the other objects when the window is
saved.

The script says what the fields are, and the editor decides how they look and how to pick a point or an area on the map.

## Tests

    cmake -S tests/games -B build/games && cmake --build build/games && ctest --test-dir build/games --output-on-failure

`tests/games/legacy.txt` is what the code built into the editor returned for Claw's objects before scripts. Change it only
together with a deliberate change of behaviour.
