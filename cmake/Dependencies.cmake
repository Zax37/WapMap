# Third-party libraries that are downloaded and built together with WapMap.
# Everything is pinned to an exact commit, so all builds use the same sources.
include_guard(GLOBAL)
include(FetchContent)

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG 829a65d769d935c4852f8159e964312c0957260a) # SDL 3.4.18
FetchContent_MakeAvailable(SDL3)

# The remaining projects are compiled by the targets below. SOURCE_SUBDIR points
# at a directory without a CMakeLists.txt to skip their own build scripts.
FetchContent_Declare(zlib
    GIT_REPOSITORY https://github.com/madler/zlib.git
    GIT_TAG 51b7f2abdade71cd9bb0e7a373ef2610ec6f9daf # zlib 1.3.1
    SOURCE_SUBDIR doc)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG 778992face67ecefaa5c2932db4b2101545ea4df # 1.93.0 WIP, docking branch
    SOURCE_SUBDIR docs)
FetchContent_MakeAvailable(zlib imgui)

set(zlib_sources adler32 compress crc32 deflate gzclose gzlib gzread gzwrite
    infback inffast inflate inftrees trees uncompr zutil)
list(TRANSFORM zlib_sources PREPEND "${zlib_SOURCE_DIR}/")
list(TRANSFORM zlib_sources APPEND ".c")
add_library(wapmap_zlib STATIC ${zlib_sources})
set_target_properties(wapmap_zlib PROPERTIES OUTPUT_NAME zlib)
target_include_directories(wapmap_zlib PUBLIC "${zlib_SOURCE_DIR}")
target_compile_definitions(wapmap_zlib PRIVATE _CRT_SECURE_NO_DEPRECATE _CRT_NONSTDC_NO_DEPRECATE)
if (NOT WIN32)
    # zlib's own configuration would find it; without it lseek, read and close aren't declared, an error since GCC 14
    target_compile_definitions(wapmap_zlib PRIVATE HAVE_UNISTD_H)
endif ()

add_library(wapmap_imgui STATIC
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_demo.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp")
set_target_properties(wapmap_imgui PROPERTIES OUTPUT_NAME imgui)
target_compile_features(wapmap_imgui PUBLIC cxx_std_20)
target_include_directories(wapmap_imgui PUBLIC
    "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")
if(WIN32)
    set(wapmap_opengl opengl32)
else()
    find_package(OpenGL REQUIRED)
    set(wapmap_opengl OpenGL::GL)
endif()
target_link_libraries(wapmap_imgui PUBLIC SDL3::SDL3-static ${wapmap_opengl})
