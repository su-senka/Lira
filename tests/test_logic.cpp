#include <gtest/gtest.h>
#include "lexer.hpp"
#include "parser.hpp"
#include "compiler.hpp"
#include "vm.hpp"

using namespace lira;

class LogicTest : public ::testing::Test {
protected:
    Value run_source(const std::string& source) {
        Lexer lex(source);
        auto tokens = lex.scan_all();
        Parser parser(tokens);
        auto ast = parser.parse();
        Compiler compiler;
        auto functions = compiler.compile(ast);
        VM vm(std::move(functions));
        return vm.run();
    }
};

TEST_F(LogicTest, ShortCircuitAnd) {
    // false && (1/0) should be false, not an error (if we had error for div by zero)
    // Here we can check if a side effect occurs.
    std::string source = 
        "let x = 0; "
        "fn side_effect() { x = 1; return true; } "
        "let res = false && side_effect(); "
        "x;";
    
    Value result = run_source(source);
    ASSERT_TRUE(std::holds_alternative<double>(result));
    EXPECT_EQ(std::get<double>(result), 0.0);
}

TEST_F(LogicTest, ShortCircuitOr) {
    std::string source = 
        "let x = 0; "
        "fn side_effect() { x = 1; return true; } "
        "let res = true || side_effect(); "
        "x;";
    
    Value result = run_source(source);
    ASSERT_TRUE(std::holds_alternative<double>(result));
    EXPECT_EQ(std::get<double>(result), 0.0);
}

TEST_F(LogicTest, LogicalAndTrue) {
    std::string source = "true && true;";
    Value result = run_source(source);
    ASSERT_TRUE(std::holds_alternative<bool>(result));
    EXPECT_TRUE(std::get<bool>(result));
}

TEST_F(LogicTest, LogicalAndFalse) {
    std::string source = "true && false;";
    Value result = run_source(source);
    ASSERT_TRUE(std::holds_alternative<bool>(result));
    EXPECT_FALSE(std::get<bool>(result));
}

TEST_F(LogicTest, LogicalOrTrue) {
    std::string source = "false || true;";
    Value result = run_source(source);
    ASSERT_TRUE(std::holds_alternative<bool>(result));
    EXPECT_TRUE(std::get<bool>(result));
}

TEST_F(LogicTest, LogicalOrFalse) {
    std::string source = "false || false;";
    Value result = run_source(source);
    ASSERT_TRUE(std::holds_alternative<bool>(result));
    EXPECT_FALSE(std::get<bool>(result));
}
