add_executable(core_tests main.cpp)
target_link_libraries(core_tests PRIVATE wapcore)
target_compile_definitions(core_tests PRIVATE WAPMAP_DATA_SFS="${PROJECT_SOURCE_DIR}/res/copy/data.sfs"
    WAPMAP_LANG_DIR="${PROJECT_SOURCE_DIR}/res/copy/lang")
add_test(NAME core_tests COMMAND core_tests)

add_executable(icon_file_tests iconFile.cpp)
target_link_libraries(icon_file_tests PRIVATE wapcore)
add_test(NAME icon_file_tests COMMAND icon_file_tests)

add_executable(image_look_tests imageLook.cpp)
target_link_libraries(image_look_tests PRIVATE wapcore)
add_test(NAME image_look_tests COMMAND image_look_tests)

add_executable(map_file_tests mapFile.cpp)
target_link_libraries(map_file_tests PRIVATE wapcore)
add_test(NAME map_file_tests COMMAND map_file_tests)

# Also takes names of WWD files and checks that they survive the common format.
add_executable(map_format_tests mapFormat.cpp)
target_link_libraries(map_format_tests PRIVATE wapcore)
add_test(NAME map_format_tests COMMAND map_format_tests)

# Also takes names of *.map.json files.
add_executable(json_map_tests jsonMap.cpp)
target_link_libraries(json_map_tests PRIVATE wapcore)
add_test(NAME json_map_tests COMMAND json_map_tests)

add_executable(level_sets_tests levelSets.cpp)
target_link_libraries(level_sets_tests PRIVATE wapcore)
add_test(NAME level_sets_tests COMMAND level_sets_tests)

add_executable(asset_bundles_tests assetBundles.cpp)
target_link_libraries(asset_bundles_tests PRIVATE wapcore)
add_test(NAME asset_bundles_tests COMMAND asset_bundles_tests)

add_executable(history_tests history.cpp)
target_link_libraries(history_tests PRIVATE wapcore)
add_test(NAME history_tests COMMAND history_tests)

# Also takes the folder of a map and its level, and lists what's there.
add_executable(asset_bundle_tests assetBundle.cpp)
target_link_libraries(asset_bundle_tests PRIVATE wapcore)
add_test(NAME asset_bundle_tests COMMAND asset_bundle_tests)

add_executable(location_history_tests locationHistory.cpp)
target_link_libraries(location_history_tests PRIVATE wapcore)
add_test(NAME location_history_tests COMMAND location_history_tests)

add_executable(last_two_tests lastTwo.cpp)
target_link_libraries(last_two_tests PRIVATE wapcore)
add_test(NAME last_two_tests COMMAND last_two_tests)

add_executable(zip_file_tests zipFile.cpp)
target_link_libraries(zip_file_tests PRIVATE wapcore)
add_test(NAME zip_file_tests COMMAND zip_file_tests)
