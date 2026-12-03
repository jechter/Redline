cmake_minimum_required(VERSION 3.16)
project(redline_asset_tools LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_library(redline_lzrw3a SHARED lzrw3a.cpp)
add_executable(asset_decoder_test ../../tests/asset_decoder_test.cpp lzrw3a.cpp)
# Keep test assertions enabled even in Release configurations.
target_compile_options(asset_decoder_test PRIVATE -UNDEBUG)
enable_testing()
add_test(NAME asset_decoder COMMAND asset_decoder_test)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME package_index COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/test_package_index.py)

add_test(NAME asset_formats COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/test_asset_formats.py)

add_test(NAME audio_formats COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/test_audio.py)
