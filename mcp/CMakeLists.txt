# The MCP server: WapMap without a window, for AI agents. See docs/MCP.md.
#
# It's built together with the editor, or alone: cmake -S mcp -B build/mcp. Then it needs zlib and Lua (5.1 or newer).
# On Windows point LUA_INCLUDE_DIR and LUA_LIBRARIES at the same Lua the editor is built with.
cmake_minimum_required(VERSION 3.22)
project(WapMapMcp LANGUAGES C CXX)
set(ROOT "${CMAKE_CURRENT_LIST_DIR}/..")

if (NOT TARGET wapcore)
    add_subdirectory("${ROOT}/shared" "${CMAKE_CURRENT_BINARY_DIR}/shared")
endif ()
if (NOT LUA_LIBRARIES)
    find_package(Lua 5.1 REQUIRED)
endif ()

add_executable(wapmap-mcp
    assets.cpp
    brushes.cpp
    canvas.cpp
    document.cpp
    main.cpp
    objects.cpp
    render.cpp
    server.cpp
    toolsMap.cpp
    toolsObjects.cpp
    toolsTiles.cpp
    toolsView.cpp
    "${ROOT}/WapMap/games/game.cpp"
    "${ROOT}/WapMap/games/wwdObject.cpp"
)
target_compile_features(wapmap-mcp PRIVATE cxx_std_20)
target_include_directories(wapmap-mcp PRIVATE "${ROOT}/incl" ${LUA_INCLUDE_DIR})
target_link_libraries(wapmap-mcp PRIVATE wapcore ${LUA_LIBRARIES})
if (WIN32)
    target_compile_definitions(wapmap-mcp PRIVATE NOMINMAX)
    target_sources(wapmap-mcp PRIVATE wapmap-mcp.rc)
endif ()
if (MSVC)
    target_compile_options(wapmap-mcp PRIVATE /bigobj /utf-8)
    target_link_options(wapmap-mcp PRIVATE /MANIFEST:NO) # it is in wapmap-mcp.rc
endif ()

enable_testing()
find_package(Python3 COMPONENTS Interpreter)
if (Python3_FOUND)
    add_test(NAME mcp COMMAND Python3::Interpreter "${CMAKE_CURRENT_LIST_DIR}/tests/test.py" $<TARGET_FILE:wapmap-mcp> "${ROOT}/res/copy")
endif ()
