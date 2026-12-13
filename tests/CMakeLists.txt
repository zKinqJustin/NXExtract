cmake_minimum_required(VERSION 3.16)
project(NXExtractTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

add_executable(nxextract_tests
    test_main.cpp
    ../source/storage/PathUtils.cpp
    ../source/storage/MetadataWriter.cpp
    ../source/titles/TitleInfo.cpp
    ../source/dump/DumpJob.cpp
)

target_include_directories(nxextract_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(nxextract_tests PRIVATE -Wall -Wextra -Werror)
endif()

add_test(NAME nxextract_unit_tests COMMAND nxextract_tests)
