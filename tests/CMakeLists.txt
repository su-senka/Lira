add_executable(lira_tests
        test_lexer.cpp
        test_parser.cpp
        test_compiler.cpp
        test_vm_closures.cpp
        test_control_flow.cpp
        test_expressions.cpp
        test_logic.cpp
        test_regressions.cpp
)

target_link_libraries(lira_tests
        PRIVATE
        lira_lib
        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(lira_tests)
