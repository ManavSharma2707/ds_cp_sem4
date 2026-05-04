cmake_minimum_required(VERSION 3.14)
project(ZomatoSearch VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Compiler warnings
if (MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -O2)
endif()

include_directories(include)

set(SOURCES
    main.cpp
    src/CSVParser.cpp
    src/Trie.cpp
    src/KDTree.cpp
    src/BPlusTree.cpp
    src/SegmentTree.cpp
    src/DSU.cpp
    src/SearchEngine.cpp
    src/Utils.cpp
)

add_executable(ZomatoSearch ${SOURCES})
