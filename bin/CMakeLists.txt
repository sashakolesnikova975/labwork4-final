add_executable(hamarc main.cpp)

target_link_libraries(hamarc PRIVATE argparse)
target_link_libraries(hamarc PRIVATE archive)
target_link_libraries(hamarc PRIVATE hamming)
target_include_directories(hamarc PUBLIC ${PROJECT_SOURCE_DIR})