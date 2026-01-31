cmake_minimum_required(VERSION 3.16)
project(SimpleDB VERSION 1.0.0 LANGUAGES CXX)

# C++ Standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler flags
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -DDEBUG")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")

# Default to Release build if not specified
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Include directories
include_directories(${PROJECT_SOURCE_DIR}/include)

# Source files
set(SIMPLEDB_SOURCES
    src/simpledb.cpp
    src/btree.cpp
    src/storage.cpp
    src/wal.cpp
)

# Create the library
add_library(simpledb_lib STATIC ${SIMPLEDB_SOURCES})
target_include_directories(simpledb_lib PUBLIC ${PROJECT_SOURCE_DIR}/include)

# Main executable
add_executable(simpledb src/main.cpp)
target_link_libraries(simpledb simpledb_lib)

# Threading support
find_package(Threads REQUIRED)
target_link_libraries(simpledb Threads::Threads)
target_link_libraries(simpledb_lib Threads::Threads)

# Tests
enable_testing()
add_executable(test_simpledb tests/test_simpledb.cpp)
target_link_libraries(test_simpledb simpledb_lib Threads::Threads)
add_test(NAME SimpleDBTests COMMAND test_simpledb)

# Installation
install(TARGETS simpledb DESTINATION bin)
install(DIRECTORY include/ DESTINATION include)

# Print build info
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
