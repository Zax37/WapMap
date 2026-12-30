# The part of shared/ that doesn't depend on the editor, HGE or Windows: game file formats and file helpers.
# The editor brings its own zlib.
if (TARGET wapmap_zlib)
    set(wapcore_zlib wapmap_zlib)
else ()
    find_package(ZLIB REQUIRED)
    set(wapcore_zlib ZLIB::ZLIB)
endif ()

add_library(wapcore STATIC
    assetBundles.cpp
    assetBundle.cpp
    cANI.cpp
    cHistory.cpp
    commonFunc.cpp
    cPID.cpp
    cREZ.cpp
    cSFS.cpp
    cWMD.cpp
    cWWD.cpp
    fileUtils.cpp
    imageFile.cpp
    jsonMap.cpp
    levelSets.cpp
    mapFile.cpp
    iconFile.cpp
    sheetFile.cpp
    zipFile.cpp
)
target_compile_features(wapcore PUBLIC cxx_std_20)
target_include_directories(wapcore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/../incl")
target_link_libraries(wapcore PUBLIC ${wapcore_zlib})
if (WIN32)
    target_compile_definitions(wapcore PUBLIC NOMINMAX)
endif ()
