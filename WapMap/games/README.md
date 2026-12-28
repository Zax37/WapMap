# Game scripts

Everything specific to a game is meant to live in `games/<id>/game.lua` next to the editor (`res/copy/games` here). A game
is supported when its directory exists, and removing the directory removes the support. `game.h` is the editor's side of
this interface; it doesn't depend on the rest of WapMap, so scripts can be tested without it (`tests/games`).

This is work in progress: parts of the editor still have Claw built in, including the "easy edit" windows listed in
`res/copy/games/claw/editors.lua`.

## Adding a game

`res/copy/games/gruntz/game.lua` is about the smallest useful script. The file returns a table:

| Field | Meaning |
| --- | --- |
| `api` | Version of this interface, `1`. Required. |
| `name` | Name shown to the user. |
| `wwdGame` | Number of the game in the WWD library, if it knows the game. |
| `levelPrefix` | A map whose tiles path starts with this and a number belongs to the game; the number is the level. |
| `extension` | Extension of the game's maps, `wwd` by default. |
| `levels` | Number of levels. |
| `archive`, `executable` | Files in the game's directory. |
| `packages` | List of `{ source, mount }`: directories of the archive to load and the prefix of their image sets. `%d` is the level. |
| `transparent` | `{ index = n }` (palette index) or `{ color = 0xRRGGBB }`. |
| `startMarker` | `{ imageSet, frame, z }` drawn where the player starts. |
| `logics` | Names suggested in object properties. |
| `types` | Kinds of objects, below. |
| `toolbar`, `toolbarItems` | Buttons for adding objects, below. |
| `items` | List of `{ id, imageSet }`: what containers and enemies can hold. |
| `editors` | "Easy edit" windows, below. |
| `launch` | `function(map, options)` returning the command line for testing a map. |

Everything except `api` is optional. `toolbar` and `items` can also be functions that take the level number and return the
list. Mistakes, unknown fields included, are logged; a game whose `game.lua` fails isn't available.

`include("name")` runs `name.lua` from the same directory and returns its result. `inherit("claw")` returns the table of
another game, so that a similar one only changes what differs (see `claw2`). Scripts have Lua's basic, `string`, `table` and
`math` functions, but no access to files or the system. Write them so that they work in both Lua 5.1 and 5.4.

Captions are either `Section.Key` of the language files or plain text.

## Objects

Functions get the object as `obj`, with fields named like in object properties: `logic`, `imageSet`, `anim`, `name`, `x`,
`y`, `z`, `i`, `score`, `points`, `powerup`, `damage`, `smarts`, `health`, `minX`, `minY`, `maxX`, `maxY`, `speedX`, `speedY`,
`tweakX`, `tweakY`, `counter`, `speed`, `width`, `height`, `direction`, `faceDir`, `timeDelay`, `frameDelay`, `moveResX`,
`moveResY`, `user1` to `user8`, the flags (`drawFlags`, `dynamicFlags`, `addFlags`, `userFlags`, `typeFlags`,
`hitTypeFlags`), and the rectangles `moveRect`, `hitRect`, `attackRect`, `clipRect`, `userRect1`, `userRect2`.

A rectangle is a table `{ x1, y1, x2, y2 }` with these names as keys. Reading one gives a copy: to change it, assign a whole
one. `obj` can only be used during the call, and only changed where noted.

`ctx` holds `level`, `x`, `y`, `planeWidth`, `planeHeight`, `bounds` (of the drawn object), `firstSound` and the functions
`hasImageSet(name)` and `hasSound(name)`.

## Types

The first entry that matches the object is used, so put special cases first.

| Field | Meaning |
| --- | --- |
| `id` | Name of the type. |
| `logics` or `logicContains` | Logics it applies to, or a part of their name. |
| `imageSets`, `exceptImageSets` | Narrow it down by image set. |
| `editor` | Name of its "easy edit" window. |
| `traits` | What the editor should treat it as; `claw/types.lua` lists them. |
| `sprite(obj)` | What to draw instead of the object's own image: `{ imageSet, frame, copies, stepX, stepY }`, all optional. |
| `contents(obj)` | Ids of the items inside. |
| `overlay(obj, ctx)` | List of things to draw on the map for the object. |

An overlay is made of `{ kind, x1, y1, x2, y2, color, text, values, fill, imageSet, frame }`, where `kind` is `area`,
`arrow`, `image` or `text`, and `color` is `0xAARRGGBB`. An edge of an area at 0 is unbounded. `values` are numbers shown
after the text.

## Toolbar

`toolbar` is a list of groups of names; `toolbarItems` describes them: `icon`, `menuIcon` (when it differs), `caption`,
`tooltip`, `levels` (all by default), `openEditor` and `create(obj, ctx)`, which fills in the new object. With
`openEditor = false` the object sticks to the cursor instead of opening its editor.

## Editors

An editor has a `title` and these functions, of which `layout` and `save` are required. All but `layout` can change `obj`; `v` holds
the values of the fields.

- `open(obj, v, ctx)` prepares the object and fills `v`.
- `layout(obj, v, ctx)` returns the list of fields. It's called again after every change; `false` and `nil` are skipped, so
  a field can be written as `v.animated and { ... }`.
- `changed(obj, v, ctx, field)` reacts to a change right away, so that it's visible on the map.
- `save(obj, v, ctx)` stores the values in the object.
- `next(obj, v, ctx)` prepares the values for another object placed after this one.

A field is a table with these keys, most of them optional:

| Key | Meaning |
| --- | --- |
| `kind` | One of the kinds below. |
| `id` | Name of its value in `v`. |
| `label` | Text next to it. |
| `enabled` | `false` greys it out. |
| `invalid` | `true` marks the value as wrong; the object can't be saved until it's corrected. |
| `min`, `max` | Range of a number, or `max` as the number of slots of `items`. |
| `options` | List of `{ value, label, icon, imageSet, index, hint }` to choose from. Without `index` the image is animated. |
| `forNext` | The field is only used by "add next". |
| `pickHeight` | A number that can be picked on the map as the height above the object. |
| `mirrored` | A vector that points right for a negative x. |
| `imageSet`, `frame` | What marks a point on the map. For `items`, drawn next to the first `count` slots. |
| `unusable` | Items that can be put in but do nothing. |

Kinds: `label`, `separator`, `checkbox`, `number`, `text`, `choice`, `imageChoice`, `point` (`{ x, y }`), `vector` (`{ x, y }`
from the object, an arrow on the map), `area` (`{ x1, y1, x2, y2 }`), `items` (list of ids, 0 for an empty slot), `sound`
(a name from the sound bank) and `button`.

The script says what the fields are, and the editor decides how they look and how to pick a point or an area on the map.

## Tests

    cmake -S tests/games -B build/games && cmake --build build/games && ctest --test-dir build/games --output-on-failure

`tests/games/legacy.txt` is what the code built into the editor returned for Claw's objects before scripts. Change it only
together with a deliberate change of behaviour.
