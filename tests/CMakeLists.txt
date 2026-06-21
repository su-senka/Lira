add_executable(lira_tests
        test_lexer.cpp
        test_parser.cpp
        test_compiler.cpp
        test_vm_closures.cpp
        test_control_flow.cpp
        test_expressions.cpp
)

target_link_libraries(lira_tests
        PRIVATE
        lira_lib
        gtest
        gtest_main
)

include(GoogleTest)
gtest_discover_tests(lira_tests)