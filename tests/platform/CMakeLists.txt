cmake_minimum_required(VERSION 3.22)
project(WapMapPlatformTests LANGUAGES C CXX)
set(ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
include("${ROOT}/cmake/Dependencies.cmake")
enable_testing()

add_executable(platform_tests main.cpp "${ROOT}/WapMap/platform/platform.cpp")
target_compile_features(platform_tests PRIVATE cxx_std_20)
target_compile_definitions(platform_tests PRIVATE NOMINMAX)
# hge.h from this directory stands in for the real one
target_include_directories(platform_tests PRIVATE "${CMAKE_CURRENT_LIST_DIR}")
target_link_libraries(platform_tests PRIVATE SDL3::SDL3-static)
add_test(NAME platform_tests COMMAND platform_tests)
