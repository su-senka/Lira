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
    auto fns = comp.compile(ast);   // throws on compile errors (e.g. immutability)
    VM vm(std::move(fns));
    return vm.run();
}

static double run_num(const std::string& src) {
    Value v = run(src);
    auto* d = std::get_if<double>(&v);
    if (!d) throw std::runtime_error("Expected number result.");
    return *d;
}

static std::string run_str(const std::string& src) {
    Value v = run(src);
    auto* s = std::get_if<std::string>(&v);
    if (!s) throw std::runtime_error("Expected string result.");
    return *s;
}

// ===== 4.0 — immutability (let vs var) =====

TEST(Immutability, LetReassignIsCompileError) {
    EXPECT_THROW(run("let x = 1; x = 2; x;"), std::exception);
}

TEST(Immutability, VarIsReassignable) {
    EXPECT_EQ(run_num("var x = 1; x = 2; x;"), 2.0);
}

TEST(Immutability, LetContentsAreMutable) {
    // Immutability is about the binding, not the contents.
    EXPECT_EQ(run_num("let xs = [1, 2, 3]; xs[0] = 9; xs[0];"), 9.0);
    EXPECT_EQ(run_num("let p = { a: 1 }; p.a = 7; p.a;"), 7.0);
}

TEST(Immutability, ParameterIsImmutable) {
    EXPECT_THROW(run("fn f(a) { a = 5; return a; } f(1);"), std::exception);
}

TEST(Immutability, ReassigningNativeIsError) {
    EXPECT_THROW(run("print = 5;"), std::exception);
}

TEST(Immutability, VarCaptureInClosureStaysMutable) {
    EXPECT_EQ(run_num(R"(
        var x = 0;
        let bump = fn() { x = x + 1; };
        bump(); bump();
        x;
    )"), 2.0);
}

// ===== 4.1 — everything is an expression =====

TEST(Expressions, IfExpressionYieldsValue) {
    EXPECT_EQ(run_str("let g = if (true) { \"yes\" } else { \"no\" }; g;"), "yes");
}

TEST(Expressions, IfElseChain) {
    EXPECT_EQ(run_str(R"(
        let s = 85;
        let grade = if (s >= 90) { "A" } else if (s >= 80) { "B" } else { "C" };
        grade;
    )"), "B");
}

TEST(Expressions, IfWithoutElseYieldsNil) {
    Value v = run("let x = if (false) { 1 }; x;");
    EXPECT_TRUE(std::holds_alternative<std::monostate>(v));
}

TEST(Expressions, BlockExpressionYieldsTrailingValue) {
    EXPECT_EQ(run_num("let y = { let a = 3; let b = 4; a * a + b * b }; y;"), 25.0);
}

TEST(Expressions, BlockWithTrailingSemicolonYieldsNil) {
    Value v = run("let y = { let a = 1; a; }; y;");
    EXPECT_TRUE(std::holds_alternative<std::monostate>(v));
}

// Regression: a block expression that declares locals while temporaries are
// already on the operand stack must compute its local slots correctly.
TEST(Expressions, BlockExpressionMidExpression) {
    EXPECT_EQ(run_num("2 * { let a = 10; a + 5 } + if (true) { 3 } else { 0 };"), 33.0);
}

TEST(Expressions, BlockAsFunctionArgument) {
    EXPECT_EQ(run_num("fn id(x) { return x; } id({ let a = 2; a + 3 });"), 5.0);
}

TEST(Expressions, BlockArgumentWithSiblings) {
    EXPECT_EQ(run_num(R"(
        fn add3(a, b, c) { return a + b + c; }
        add3(1, { let t = 10; t * 2 }, 3);
    )"), 24.0);
}

TEST(Expressions, IfExpressionAsReturnValue) {
    EXPECT_EQ(run_str(R"(
        fn classify(n) {
            return if (n < 0) { "neg" } else if (n == 0) { "zero" } else { "pos" };
        }
        classify(-4);
    )"), "neg");
}

TEST(Expressions, BlockExpressionInsideFunction) {
    EXPECT_EQ(run_num(R"(
        fn compute(n) {
            let r = {
                let doubled = n * 2;
                let plusone = doubled + 1;
                doubled + plusone
            };
            return r + 100;
        }
        compute(5);
    )"), 121.0);
}

TEST(Expressions, NestedBlockShadowing) {
    EXPECT_EQ(run_num(R"(
        let x = 1;
        let y = {
            let x = 10;
            { let x = 100; x } + x
        };
        y + x;
    )"), 111.0);
}

TEST(Expressions, IfBranchesWithLocals) {
    EXPECT_EQ(run_num(R"(
        let n = 6;
        let r = if (n % 2 == 0) { let half = n / 2; half + 1 } else { 0 };
        r;
    )"), 4.0);
}

TEST(Expressions, LoopWithBlockBodyStillWorks) {
    EXPECT_EQ(run_num(R"(
        var total = 0;
        for (var i = 1; i < 5; i = i + 1) {
            let sq = i * i;
            total = total + sq;
        }
        total;
    )"), 30.0);
}
