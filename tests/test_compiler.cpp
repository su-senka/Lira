#include <gtest/gtest.h>
#include "lexer.hpp"
#include "parser.hpp"
#include "compiler.hpp"
#include "opcode.hpp"
#include "chunk.hpp"
#include "value.hpp"

using namespace lira;

static std::vector<Function> compile_source(const std::string& src) {
    Lexer lex(src);
    auto tokens = lex.scan_all();
    Parser parser(tokens);
    auto ast = parser.parse();

    Compiler comp;
    return comp.compile(ast);
}

TEST(CompilerTest, CompileNumberLiteral) {
    auto fns = compile_source("42;");

    ASSERT_EQ(fns.size(), 1); // Only main function
    const Function& main = fns[0];

    ASSERT_EQ(main.chunk.constants.size(), 1);
    ASSERT_TRUE(std::holds_alternative<double>(main.chunk.constants[0]));
    EXPECT_EQ(std::get<double>(main.chunk.constants[0]), 42.0);

    // CONSTANT <0>  POP  RETURN
    ASSERT_GE(main.chunk.code.size(), 3);
    EXPECT_EQ(main.chunk.code[0], static_cast<uint8_t>(OpCode::CONSTANT));
    EXPECT_EQ(main.chunk.code[1], 0); // constant index
}

TEST(CompilerTest, LetDeclaration) {
    auto fns = compile_source("let x = 10;");

    ASSERT_EQ(fns.size(), 1);
    const Function& main = fns[0];

    // EXPECT: CONSTANT <0>, then RETURN
    ASSERT_GE(main.chunk.code.size(), 2);
    EXPECT_EQ(main.chunk.code[0], static_cast<uint8_t>(OpCode::CONSTANT));
}

TEST(CompilerTest, SimpleBinaryExpression) {
    auto fns = compile_source("1 + 2;");
    const Function& main = fns[0];

    ASSERT_GE(main.chunk.code.size(), 5);

    // EXPECT ADD somewhere after two CONSTANTs
    bool foundAdd = false;
    for (size_t i = 0; i < main.chunk.code.size(); i++) {
        if (main.chunk.code[i] == static_cast<uint8_t>(OpCode::ADD)) {
            foundAdd = true;
            break;
        }
    }

    EXPECT_TRUE(foundAdd);
}

TEST(CompilerTest, VariableLoadAndAssign) {
    auto fns = compile_source("let x = 10; x;");
    const Function& main = fns[0];

    // main.locals: one local: x
    // bytecode: CONSTANT, LOAD_LOCAL 0, POP, RETURN
    auto& code = main.chunk.code;

    bool foundLoadLocal = false;
    for (size_t i = 0; i < code.size(); i++) {
        if (code[i] == static_cast<uint8_t>(OpCode::LOAD_LOCAL)) {
            foundLoadLocal = true;
            break;
        }
    }

    EXPECT_TRUE(foundLoadLocal);
}

TEST(CompilerTest, FunctionCall) {
    auto fns = compile_source("let x = 1; x();");

    const Function& main = fns[0];
    auto& code = main.chunk.code;

    // Expect CALL with 0 args
    bool foundCall = false;
    for (size_t i = 0; i + 1 < code.size(); i++) {
        if (code[i] == static_cast<uint8_t>(OpCode::CALL)) {
            EXPECT_EQ(code[i + 1], 0); // argc = 0
            foundCall = true;
            break;
        }
    }

    EXPECT_TRUE(foundCall);
}

TEST(CompilerTest, FunctionExpressionProducesNewFunction) {
    auto fns = compile_source("let b = fn(x) { return x + 1; };");

    // Expect 2 functions: main + function
    ASSERT_EQ(fns.size(), 2);

    const Function& main = fns[0];
    const Function& func = fns[1];

    // Function arity must be 1
    EXPECT_EQ(func.arity, 1);

    // Function must contain ADD because its body is (x + 1)
    bool foundAdd = false;
    for (auto byte : func.chunk.code) {
        if (byte == static_cast<uint8_t>(OpCode::ADD)) {
            foundAdd = true;
            break;
        }
    }

    EXPECT_TRUE(foundAdd);

    // main must emit MAKE_CLOSURE <1>
    auto& code = main.chunk.code;
    bool foundMakeClosure = false;
    for (size_t i = 0; i + 2 < code.size(); i++) {
        if (code[i] == static_cast<uint8_t>(OpCode::MAKE_CLOSURE)) {
            EXPECT_EQ(code[i + 1], 0); // function index, u16 big-endian
            EXPECT_EQ(code[i + 2], 1);
            foundMakeClosure = true;
            break;
        }
    }

    EXPECT_TRUE(foundMakeClosure);
}

TEST(CompilerTest, FunctionCallWithArgument) {
    auto fns = compile_source(
        "let b = fn(x) { return x + 1; }; "
        "b(41);"
    );

    // main + function
    ASSERT_EQ(fns.size(), 2);

    const Function& main = fns[0];

    // Find CALL <1> (one argument)
    bool foundCall1 = false;
    for (size_t i = 0; i + 1 < main.chunk.code.size(); i++) {
        if (main.chunk.code[i] == static_cast<uint8_t>(OpCode::CALL)) {
            EXPECT_EQ(main.chunk.code[i + 1], 1); // argc
            foundCall1 = true;
            break;
        }
    }

    EXPECT_TRUE(foundCall1);
}

TEST(CompilerTest, NestedFunctionCreatesMultipleFunctions) {
    auto fns = compile_source(
        "let f = fn(x) { return fn(y) { return y + 1; }; };"
    );

    ASSERT_EQ(fns.size(), 3);

    const Function& outer = fns[1];
    const Function& inner = fns[2];

    EXPECT_EQ(outer.arity, 1);
    EXPECT_EQ(inner.arity, 1);

    // inner function: y + 1
    bool foundAddInner = false;
    for (auto byte : inner.chunk.code) {
        if (byte == static_cast<uint8_t>(OpCode::ADD)) {
            foundAddInner = true;
            break;
        }
    }

    EXPECT_TRUE(foundAddInner);
}
