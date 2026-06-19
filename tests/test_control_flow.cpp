#include <gtest/gtest.h>
#include "lexer.hpp"
#include "parser.hpp"
#include "compiler.hpp"
#include "vm.hpp"

using namespace lira;

static Value run(const std::string& src) {
    Lexer lex(src);
    auto tokens = lex.scan_all();
    Parser parser(tokens);
    auto ast = parser.parse();
    Compiler comp;
    auto fns = comp.compile(ast);
    VM vm(std::move(fns));
    return vm.run();
}

static double run_num(const std::string& src) {
    Value v = run(src);
    auto* d = std::get_if<double>(&v);
    if (!d) throw std::runtime_error("Expected double result.");
    return *d;
}

static bool run_bool(const std::string& src) {
    Value v = run(src);
    auto* b = std::get_if<bool>(&v);
    if (!b) throw std::runtime_error("Expected bool result.");
    return *b;
}

// ===== if / else =====

TEST(ControlFlowTest, IfTaken) {
    EXPECT_EQ(run_num("let x = 0; if (true) { x = 1; } x;"), 1.0);
}

TEST(ControlFlowTest, IfSkipped) {
    EXPECT_EQ(run_num("let x = 0; if (false) { x = 1; } x;"), 0.0);
}

TEST(ControlFlowTest, IfElseThenBranch) {
    EXPECT_EQ(run_num("let x = 0; if (true) { x = 1; } else { x = 2; } x;"), 1.0);
}

TEST(ControlFlowTest, IfElseElseBranch) {
    EXPECT_EQ(run_num("let x = 0; if (false) { x = 1; } else { x = 2; } x;"), 2.0);
}

TEST(ControlFlowTest, ElseIf) {
    double res = run_num(R"(
        let x = 2;
        let result = 0;
        if (x == 1) {
            result = 10;
        } else if (x == 2) {
            result = 20;
        } else {
            result = 30;
        }
        result;
    )");
    EXPECT_EQ(res, 20.0);
}

TEST(ControlFlowTest, NestedIf) {
    double res = run_num(R"(
        let a = 1;
        let b = 2;
        let result = 0;
        if (a == 1) {
            if (b == 2) { result = 42; } else { result = 1; }
        } else {
            result = 2;
        }
        result;
    )");
    EXPECT_EQ(res, 42.0);
}

// ===== while =====

TEST(ControlFlowTest, WhileSkipped) {
    EXPECT_EQ(run_num("let i = 5; while (i < 3) { i = i + 1; } i;"), 5.0);
}

TEST(ControlFlowTest, WhileCount) {
    EXPECT_EQ(run_num("let i = 0; while (i < 3) { i = i + 1; } i;"), 3.0);
}

TEST(ControlFlowTest, WhileAccumulate) {
    // 1 + 2 + 3 + 4 + 5 = 15
    double res = run_num(R"(
        let sum = 0;
        let i = 1;
        while (i < 6) {
            sum = sum + i;
            i = i + 1;
        }
        sum;
    )");
    EXPECT_EQ(res, 15.0);
}

TEST(ControlFlowTest, WhileInsideFunction) {
    double res = run_num(R"(
        fn factorial(n) {
            let result = 1;
            let i = 1;
            while (i < n + 1) {
                result = result * i;
                i = i + 1;
            }
            return result;
        }
        factorial(5);
    )");
    EXPECT_EQ(res, 120.0);
}

// ===== assignment (required for while to be useful) =====

TEST(ControlFlowTest, Assignment) {
    EXPECT_EQ(run_num("let x = 1; x = 42; x;"), 42.0);
}

TEST(ControlFlowTest, AssignmentUpvalue) {
    double res = run_num(R"(
        let x = 0;
        let set = fn() { x = 99; };
        set();
        x;
    )");
    EXPECT_EQ(res, 99.0);
}

// ===== logical && / || =====

TEST(ControlFlowTest, AndBothTrue) {
    EXPECT_TRUE(run_bool("true && true;"));
}

TEST(ControlFlowTest, AndShortCircuitsOnFalse) {
    // false && anything → false; right side must not run
    EXPECT_EQ(run_num("let x = 0; if (false && true) { x = 1; } x;"), 0.0);
}

TEST(ControlFlowTest, AndRightSideEvaluated) {
    EXPECT_EQ(run_num("let x = 0; if (true && true) { x = 1; } x;"), 1.0);
}

TEST(ControlFlowTest, OrShortCircuitsOnTrue) {
    // true || anything → true; right side must not run
    EXPECT_EQ(run_num("let x = 0; if (true || false) { x = 1; } x;"), 1.0);
}

TEST(ControlFlowTest, OrFallsThrough) {
    // false || true → true
    EXPECT_EQ(run_num("let x = 0; if (false || true) { x = 1; } x;"), 1.0);
}

TEST(ControlFlowTest, OrBothFalse) {
    EXPECT_EQ(run_num("let x = 0; if (false || false) { x = 1; } x;"), 0.0);
}

TEST(ControlFlowTest, CompoundCondition) {
    double res = run_num(R"(
        let x = 5;
        let result = 0;
        if (x > 3 && x < 10) { result = 1; }
        result;
    )");
    EXPECT_EQ(res, 1.0);
}

TEST(ControlFlowTest, WhileWithLogical) {
    // loop while i < 5 AND i != 3 → stops at i == 3
    double res = run_num(R"(
        let i = 0;
        while (i < 5 && i != 3) { i = i + 1; }
        i;
    )");
    EXPECT_EQ(res, 3.0);
}
