// Regression tests for scope exit, break/continue unwinding and operand limits.
#include <gtest/gtest.h>
#include <string>
#include "lexer.hpp"
#include "parser.hpp"
#include "compiler.hpp"
#include "vm.hpp"

using namespace lira;

static std::vector<Function> compile_src(const std::string& src) {
    Lexer lex(src);
    auto tokens = lex.scan_all();
    Parser parser(tokens);
    auto ast = parser.parse();
    Compiler comp;
    return comp.compile(ast);
}

static Value run(const std::string& src) {
    VM vm(compile_src(src));
    return vm.run();
}

static double run_num(const std::string& src) {
    Value v = run(src);
    auto* d = std::get_if<double>(&v);
    if (!d) throw std::runtime_error("Expected number, got " + value_to_string(v));
    return *d;
}

// ===== Closures capturing block / loop locals =====

TEST(Regression, ClosureOutlivesBlockStatement) {
    EXPECT_EQ(run_num(R"(
        var f = nil;
        { let x = 42; f = fn() { return x; }; }
        let clobber = 0;
        f();
    )"), 42.0);
}

TEST(Regression, ClosureReturnedFromBlockExpression) {
    // The block's result overwrites x's slot, so x must be closed first.
    EXPECT_EQ(run_num(R"(
        let f = { let x = 7; fn() { return x; } };
        let clobber = 0;
        f();
    )"), 7.0);
}

TEST(Regression, ClosureCapturesPerIterationBodyLocal) {
    EXPECT_EQ(run_num(R"(
        var fs = [];
        for (var i = 0; i < 3; i = i + 1) {
            let j = i;
            push(fs, fn() { return j; });
        }
        let clobber = 0;
        fs[0]() * 100 + fs[1]() * 10 + fs[2]();
    )"), 12.0);
}

TEST(Regression, ClosureCapturesForLoopVariable) {
    // The loop variable is shared by all iterations; closures see its last value.
    EXPECT_EQ(run_num(R"(
        var fs = [];
        for (var i = 0; i < 3; i = i + 1) { push(fs, fn() { return i; }); }
        let clobber = 0;
        fs[0]() + fs[1]() + fs[2]();
    )"), 9.0);
}

TEST(Regression, ClosureCapturesWhileBodyLocal) {
    EXPECT_EQ(run_num(R"(
        var fs = [];
        var i = 0;
        while (i < 3) { let k = i * 2; push(fs, fn() { return k; }); i = i + 1; }
        let clobber = 0;
        fs[0]() + fs[1]() + fs[2]();
    )"), 6.0);
}

// ===== break / continue unwind body locals =====

TEST(Regression, BreakPopsBodyLocals) {
    EXPECT_EQ(run_num(R"(
        while (true) { let a = 1; let b = 2; break; }
        let after = 5;
        after;
    )"), 5.0);
}

TEST(Regression, BreakPopsForBodyLocals) {
    EXPECT_EQ(run_num(R"(
        var last = 0;
        for (var i = 0; i < 10; i = i + 1) { let sq = i * i; if (sq > 10) { break; } last = sq; }
        let after = 100;
        after + last;
    )"), 109.0);
}

TEST(Regression, ContinuePopsWhileBodyLocals) {
    EXPECT_EQ(run_num(R"(
        var i = 0;
        var sum = 0;
        while (i < 5) { let t = i; i = i + 1; if (t == 2) { continue; } sum = sum + t; }
        sum;
    )"), 8.0);
}

TEST(Regression, ContinuePopsForBodyLocals) {
    EXPECT_EQ(run_num(R"(
        var sum = 0;
        for (var i = 0; i < 5; i = i + 1) { let t = i; if (t == 2) { continue; } sum = sum + t; }
        sum;
    )"), 8.0);
}

TEST(Regression, BreakClosesCapturedLocal) {
    EXPECT_EQ(run_num(R"(
        var f = nil;
        while (true) { let a = 3; f = fn() { return a; }; break; }
        let clobber = 0;
        f();
    )"), 3.0);
}

TEST(Regression, BreakInsideClosureIsNotTheOuterLoop) {
    EXPECT_THROW(run("while (true) { let f = fn() { break; }; break; }"), std::runtime_error);
}

// ===== locals declared mid-expression =====

TEST(Regression, VarInsideMidExpressionBlockIsMutable) {
    EXPECT_EQ(run_num("var r = 0; let z = 1 + { var a = 1; a = 5; a }; z;"), 6.0);
}

TEST(Regression, LetInsideMidExpressionBlockIsImmutable) {
    EXPECT_THROW(run("let k = 0; let z = 1 + { let a = 1; a = 5; a };"), std::runtime_error);
}

TEST(Regression, BlockInsideRecordValue) {
    EXPECT_EQ(run_num("let r = {a: { let t = 41; t + 1 }, b: 0}; r.a;"), 42.0);
}

// ===== operand limits =====

TEST(Regression, MoreThan256Constants) {
    std::string src = "let xs = [";
    for (int i = 0; i < 300; ++i) src += (i ? ", " : "") + std::to_string(i) + ".5";
    src += "]; xs[299];";
    EXPECT_EQ(run_num(src), 299.5);
}

TEST(Regression, ArrayLiteralWithMoreThan255Elements) {
    std::string src = "let xs = [";
    for (int i = 0; i < 300; ++i) src += i ? ", 0" : "0";
    src += "]; len(xs);";
    EXPECT_EQ(run_num(src), 300.0);
}

TEST(Regression, MoreThan256Functions) {
    std::string src = "let fs = [";
    for (int i = 0; i < 300; ++i)
        src += (i ? ", " : "") + std::string("fn() { return ") + std::to_string(i) + "; }";
    src += "]; fs[299]();";
    EXPECT_EQ(run_num(src), 299.0);
}

TEST(Regression, ConstantsAreDeduplicated) {
    auto fns = compile_src("let a = 1; let b = 1; let r = {x: 1}; r.x; r.x;");
    // 1.0 and "x" only.
    EXPECT_EQ(fns[0].chunk.constants.size(), 2u);
}

TEST(Regression, TooManyLocalsIsCompileError) {
    std::string src;
    for (int i = 0; i < 300; ++i) src += "let v" + std::to_string(i) + " = 0; ";
    EXPECT_THROW(compile_src(src), std::runtime_error);
}
