# WapMap for AI agents (MCP server)

`wapmap-mcp` lets AI agents open, look at, edit, check and save maps. It speaks the
[Model Context Protocol](https://modelcontextprotocol.io) over the standard input and output, has no window, and uses
the same code and game scripts as the editor. It doesn't use the network.

## Connecting

The program is built next to the editor and finds everything it needs there: the game scripts, brushes, and the
directories of the games from the editor's settings. In Claude Code:

```
claude mcp add wapmap -- "C:\WapMap\wapmap-mcp.exe"
```

Most other clients have a JSON file with servers:

```json
{
  "mcpServers": {
    "wapmap": {
      "command": "C:\\WapMap\\wapmap-mcp.exe",
      "args": ["--game", "claw=C:\\Games\\Claw"]
    }
  }
}
```

Options, all of them optional:

| Option | Meaning |
|---|---|
| `--game ID=DIRECTORY` | Directory of a game, instead of the one in the settings. Can be repeated. The ids are names of directories in `games`: `claw`, `gruntz`, `getmedieval`. |
| `--settings FILE` | Another `settings.cfg` of the editor. The number of backups and the language, which decides the code page of texts in maps, come from it too. |
| `--data DIRECTORY` | Where `games`, `lang` and `brush` are, when not next to the program. |

Without the files of a game its maps can still be edited, but pictures show colored boxes instead of tiles and images.

## Tools

Every tool that works on a map takes the path of its file, and opens it on its own.

| | |
|---|---|
| Maps | `list_maps`, `open_map`, `new_map`, `save_map`, `close_map`, `undo`, `redo`, `set_map_properties` |
| Looking | `render_map`, `list_assets`, `view_assets`, `validate_map` |
| Games | `list_games`, `describe_game` |
| Objects | `list_objects`, `get_object`, `add_objects`, `update_objects`, `move_objects`, `delete_objects` |
| Tiles | `get_tiles`, `find_tiles`, `set_tiles`, `fill_tiles`, `copy_tiles`, `get_tile_attributes`, `set_tile_attributes` |
| Brushes | `list_brushes`, `apply_brush` |
| Planes | `add_plane`, `set_plane`, `delete_plane`, `resize_plane` |

`render_map` returns a picture of the whole map or a part of it, optionally with a grid, numbers of tiles, tile
attributes, ids of objects and the areas and paths that the editor draws for selected objects.

Objects can be added and changed through the same forms as the easy editors ("an officer guarding this area"), or by
their raw fields.

## Safety

- Changes stay in memory until `save_map`. Each call is one step for `undo`, and a call that fails changes nothing.
- Saving works as in the editor: the new version is completely written first and then replaces the old one, which stays
  as `.bak`. As many backups are kept as the settings say.
- If another program has changed the file in the meantime, saving is refused unless the agent asks to overwrite it.
- Only maps are written. The server runs with the rights of the client that started it, and can open maps anywhere.
- Guides and favourite places that the editor keeps in the file are preserved.

The editor doesn't notice that an agent has saved a map: **open it again** in the window to see the changes.

## Building

The server is built together with the editor. To skip it, use `-DWAPMAP_BUILD_MCP=OFF`. The Visual Studio solution
builds only the editor, so use CMake for the server. It can also be built alone, with just CMake, a C++20 compiler, zlib
and Lua:

```
cmake -S mcp -B build/mcp
cmake --build build/mcp
ctest --test-dir build/mcp --output-on-failure
```

It then needs `--data res/copy`. On Windows point `LUA_INCLUDE_DIR` and `LUA_LIBRARIES` at Lua.

## Code

`mcp/server` is the protocol, both the current version (2026-07-28) and the older ones with a handshake. `mcp/document`
opens, changes and saves maps, `mcp/render` draws them, and `mcp/tools*.cpp` describe the tools. Nothing there is about a
particular game: kinds of objects, forms, drawing and tile attributes come from the scripts in `res/copy/games`, so a new
game works without changes in the server. Maps in the common `*.map.json` format open once `shared/jsonMap.h` is
in the repository.
