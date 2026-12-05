cmake_minimum_required(VERSION 3.20)
project(lira LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(LIRA_SANITIZE "Build with AddressSanitizer + UndefinedBehaviorSanitizer" OFF)
option(LIRA_BUILD_TESTS "Build the test suite" ON)

if(LIRA_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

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

target_include_directories(lira_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(lira_lib PRIVATE -Wall -Wextra)

# Main executable
add_executable(lira main.cpp)
target_link_libraries(lira PRIVATE lira_lib)

if(LIRA_BUILD_TESTS)
    enable_testing()

    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    add_subdirectory(tests)

    # Each example declares its expected output in a "// Expected output: X" line.
    file(GLOB LIRA_EXAMPLES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/examples/*.li)
    foreach(example ${LIRA_EXAMPLES})
        get_filename_component(name ${example} NAME_WE)
        file(STRINGS ${example} expected_line REGEX "^// Expected output: ")
        string(REGEX REPLACE "^// Expected output: ([^ ]+).*" "\\1" expected "${expected_line}")
        add_test(NAME example_${name} COMMAND lira run ${example})
        set_tests_properties(example_${name} PROPERTIES PASS_REGULAR_EXPRESSION "^${expected}\n$")
    endforeach()
endif()
