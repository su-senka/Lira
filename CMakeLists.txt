cmake_minimum_required(VERSION 3.20)
project(lira)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

include(FetchContent)

FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/heads/main.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# Library with core code
add_library(lira_lib
        src/token.hpp
        src/lexer.hpp
        src/lexer.cpp
        src/ast.hpp
        src/parser.hpp
        src/parser.cpp
        src/opcode.hpp
        src/value.hpp
        src/chunk.hpp
        src/chunk.cpp
        src/compiler.hpp
        src/compiler.cpp
        src/vm.hpp
        src/vm.cpp
)

target_include_directories(lira_lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Main executable
add_executable(lira main.cpp)
target_link_libraries(lira PRIVATE lira_lib)

# Tests
add_subdirectory(tests)
