cmake_minimum_required(VERSION 3.22)
project(WapMapMigrationRegression LANGUAGES C CXX)
set(ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
include("${ROOT}/cmake/Dependencies.cmake")
enable_testing()

function(add_regression name)
    add_executable(${name} ${ARGN})
    target_compile_features(${name} PRIVATE cxx_std_20)
    target_compile_definitions(${name} PRIVATE NOMINMAX)
    target_include_directories(${name} PRIVATE
        ${ROOT}/WapMap/hgecompat/include ${ROOT}/WapMap/hgecompat/src ${ROOT}/incl)
    target_compile_options(${name} PRIVATE /UNDEBUG /MP)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_regression(migration_regression
    regression.cpp
    ${ROOT}/shared/cPID.cpp
    ${ROOT}/WapMap/windows/mapShotImageWriter.cpp
    ${ROOT}/WapMap/hgecompat/src/graphics.cpp
    ${ROOT}/shared/guichan/hge/hgeinput.cpp
    ${ROOT}/shared/guichan/key.cpp
    ${ROOT}/shared/guichan/keyinput.cpp
    ${ROOT}/shared/guichan/mouseinput.cpp
    ${ROOT}/shared/guichan/exception.cpp)
target_link_libraries(migration_regression PRIVATE SDL3::SDL3-static opengl32 wapmap_zlib)

add_regression(bitmap_font_regression
    fontSkin.cpp
    ${ROOT}/WapMap/hgecompat/src/graphics.cpp
    ${ROOT}/WapMap/hgecompat/src/helpers/hgefont.cpp
    ${ROOT}/WapMap/hgecompat/src/helpers/hgesprite.cpp
    ${ROOT}/WapMap/hgecompat/src/helpers/hgerect.cpp)
target_compile_definitions(bitmap_font_regression PRIVATE WAPMAP_ENABLE_IMGUI)
target_link_libraries(bitmap_font_regression PRIVATE wapmap_imgui)

add_regression(audio_regression audio.cpp ${ROOT}/WapMap/hgecompat/src/audio.cpp)
target_link_libraries(audio_regression PRIVATE SDL3::SDL3-static)

add_regression(asset_loading_regression assetLoading.cpp)
