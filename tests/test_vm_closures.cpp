#include "gtest/gtest.h"
#include "lexer.hpp"
#include "parser.hpp"
#include "compiler.hpp"
#include "vm.hpp"

using namespace lira;

static double run_program_number(const std::string& source) {
    Lexer lex(source);
    auto tokens = lex.scan_all();
    Parser parser(tokens);
    auto ast = parser.parse();
    Compiler comp;
    auto fns = comp.compile(ast);
    VM vm(std::move(fns));
    Value result = vm.run();
    auto d = std::get_if<double>(&result);
    if (!d) throw std::runtime_error("Expected numeric result.");
    return *d;
}

TEST(VMClosuresTest, SimpleNonCapturingFunction) {
    double res = run_program_number(R"(
        let inc = fn(x) { return x + 1; };
        inc(41);
    )");
    EXPECT_DOUBLE_EQ(res, 42.0);
}

TEST(VMClosuresTest, SimpleClosureCapture) {
    double res = run_program_number(R"(
        let f = fn(x) {
            return fn(y) { return x + y; };
        };

        let g = f(10);
        g(32);
    )");
    EXPECT_DOUBLE_EQ(res, 42.0);
}

TEST(VMClosuresTest, MultipleClosuresIndependent) {
    double res = run_program_number(R"(
        let makeAdder = fn(x) {
            return fn(y) { return x + y; };
        };

        let add10 = makeAdder(10);
        let add5  = makeAdder(5);

        add10(30) + add5(2);
    )");
    EXPECT_DOUBLE_EQ(res, 47.0); // 40 + 7
}

TEST(VMClosuresTest, ClosureAfterOuterReturns) {
    double res = run_program_number(R"(
        let make = fn(x) {
            return fn(y) { return x * y; };
        };

        let times7 = make(7);
        times7(6);
    )");
    EXPECT_DOUBLE_EQ(res, 42.0);
}

TEST(VMClosuresTest, NamedFunctionDeclaration) {
    double res = run_program_number(R"(
        fn add(x, y) {
            return x + y;
        }

        add(20, 22);
    )");
    EXPECT_DOUBLE_EQ(res, 42.0);
}

TEST(VMClosuresTest, NestedFunctionDeclarations) {
    double res = run_program_number(R"(
        fn outer(x) {
            fn inner(y) {
                return x + y;
            }
            return inner(10);
        }

        outer(32);
    )");
    EXPECT_DOUBLE_EQ(res, 42.0);
}

