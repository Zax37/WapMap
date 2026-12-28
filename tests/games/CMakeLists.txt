cmake_minimum_required(VERSION 3.22)
project(WapMapGameScripts LANGUAGES C CXX)
set(ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
enable_testing()

# On Windows point LUA_INCLUDE_DIR and LUA_LIBRARIES at the same Lua the editor is built with.
find_package(Lua 5.1 REQUIRED)

add_executable(game_scripts main.cpp ${ROOT}/WapMap/games/game.cpp)
target_compile_features(game_scripts PRIVATE cxx_std_20)
target_include_directories(game_scripts PRIVATE ${ROOT}/WapMap/games ${LUA_INCLUDE_DIR})
target_link_libraries(game_scripts PRIVATE ${LUA_LIBRARIES})
add_test(NAME game_scripts COMMAND game_scripts ${ROOT}/res/copy/games ${CMAKE_CURRENT_LIST_DIR}/legacy.txt)
