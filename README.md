![WapMap](logo.png)

# WapMap

WapMap is a WAP32 file editor, originally developed by kijanek6 in 2010–2013. It is primarily known as a Claw level editor and also supports Gruntz and Get Medieval maps to some extent. It can also edit maps of any game in the [common format](docs/MAP-FORMAT.md) (`*.map.json`), and has graphics and object windows for The Adventures of Lomax, Gex and The Adventures of MicroMan.

After something close to another decade, I've managed to deliver only a couple new releases, but now,
with LLMs becoming more and more capable and cheap, I'm hoping to finally bring this project into the 21st century.

The renderer and platform layer use SDL3 and OpenGL 3 through the in-tree HGE compatibility facade; building WapMap no longer requires the HGE library or the DirectX SDK. The ImGui-enabled build also provides migrated editor windows, application menus, toolbar, status strip, context menus and dockable/detachable map documents. The guichan UI remains available when ImGui is disabled. See HGE_MIGRATION_PLAN.md for the state of the migration.

## Building on Windows

The default build target is x86. An optional x64 target is also available when all dependencies are built for x64. Install Visual Studio 2026 (v145 toolset) with the C++ desktop workload and CMake 3.22 or newer.

### Dependencies

SDL3, Dear ImGui (docking branch) and zlib are downloaded and built together with WapMap, so the first build needs Git and an internet connection. Their exact versions are pinned in `cmake/Dependencies.cmake`.

These two have to be prepared as sibling directories:

- curl, built as a static x86 library with Schannel, in `../curl`. WapMap expects its `include` directory and `build/lib/{Debug,Release}` outputs.
- Lua, built for x86, in `../lua`. WapMap expects its headers there and `Debug`/`Release` library outputs.

For x64, use x64 builds of curl and Lua. CMake keeps Lua headers (`LUA_DIR`) separate from its library output (`LUA_LIBRARY_DIR`), and curl's source/header root (`CURL_DIR`) separate from its build output (`CURL_BUILD_DIR`). The Visual Studio project defaults to the sibling folders `curl-x64-install` and `lua-x64`; override its `CurlRoot` or `LuaRoot` properties if needed.

### CMake

```powershell
cmake -S . -B build\x86 -A Win32 -DWAPMAP_ENABLE_IMGUI=ON
cmake --build build\x86 --config Release --parallel
```

`WAPMAP_ENABLE_IMGUI` is `OFF` by default, which builds the guichan interface.

For an x64 build, use a separate build directory and point CMake to the x64 dependency outputs:

```powershell
cmake -S . -B build\x64 -A x64 -DWAPMAP_ENABLE_IMGUI=ON `
  -DLUA_LIBRARY_DIR=D:\Projects\lua-x64 `
  -DCURL_BUILD_DIR=D:\Projects\curl-x64-build
cmake --build build\x64 --config Release --parallel
```

### Visual Studio

Open `WapMap\WapMap.sln`. The project always enables ImGui. Before the first build of each configuration it runs CMake (which must be on `PATH`) to download and build the libraries in `build\deps`; set the `DepsRoot` property to keep them elsewhere.

The `x64` configurations write their outputs to `bin\x64` and `obj\x64`.

### Tests

```powershell
cmake -S tests\migration -B build\tests -A Win32
cmake --build build\tests --config Release --parallel
ctest --test-dir build\tests -C Release --output-on-failure
```

## Building on Linux

The editor needs Git, Ninja, CMake 3.22 or newer, a C++20 compiler and a few development packages. On Ubuntu:

```
sudo apt install build-essential cmake ninja-build git liblua5.4-dev libcurl4-openssl-dev libgl-dev libx11-dev \
  libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev libasound2-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DWAPMAP_ENABLE_IMGUI=ON
cmake --build build
bin/x64/RelWithDebInfo/WapMap
```

Settings are kept in `~/.config/wapmap`. The games are started with Wine. The automatic updates and the shell extension
work only on Windows.

## AI agents

WapMap comes with an MCP server, `wapmap-mcp`, which lets AI agents open, edit, draw and save maps. See
[docs/MCP.md](docs/MCP.md).

## Other systems

The code reading and writing the game's files (`shared/`) builds and is tested on Linux, macOS and Windows; it needs just
CMake, a C++20 compiler and zlib:

```
cmake -S . -B build -DWAPMAP_BUILD_APP=OFF
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
