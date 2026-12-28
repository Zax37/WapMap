# Builds the downloaded libraries for WapMap.vcxproj, which runs this by itself
# when they are missing. The CMake build of WapMap does not need it.
cmake_minimum_required(VERSION 3.22)
project(WapMapDependencies LANGUAGES C CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../Dependencies.cmake")

foreach(library SDL3-static wapmap_zlib wapmap_imgui)
    set_target_properties(${library} PROPERTIES
        DEBUG_POSTFIX ""
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>"
        COMPILE_PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>")
endforeach()
