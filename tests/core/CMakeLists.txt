add_executable(core_tests main.cpp)
target_link_libraries(core_tests PRIVATE wapcore)
target_compile_definitions(core_tests PRIVATE WAPMAP_DATA_SFS="${PROJECT_SOURCE_DIR}/res/copy/data.sfs"
    WAPMAP_LANG_DIR="${PROJECT_SOURCE_DIR}/res/copy/lang")
add_test(NAME core_tests COMMAND core_tests)

add_executable(history_tests history.cpp)
target_link_libraries(history_tests PRIVATE wapcore)
add_test(NAME history_tests COMMAND history_tests)
