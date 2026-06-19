#include <gtest/gtest.h>
#include "lexer.hpp"
#include "parser.hpp"
#include "ast.hpp"

using namespace lira;

static std::vector<StmtPtr> parse_source(const std::string& src) {
    Lexer lex(src);
    auto tokens = lex.scan_all();
    Parser parser(tokens);
    return parser.parse();
}

TEST(ParserTest, LiteralExpressions) {
    auto ast = parse_source("42; \"hi\"; true; false;");
    ASSERT_EQ(ast.size(), 4);

    {
        auto* expr = dynamic_cast<ExprStmt*>(ast[0].get());
        ASSERT_NE(expr, nullptr);
        auto* lit = dynamic_cast<LiteralExpr*>(expr->expression.get());
        ASSERT_NE(lit, nullptr);
        EXPECT_EQ(lit->value.lexeme, "42");
    }
    {
        auto* expr = dynamic_cast<ExprStmt*>(ast[1].get());
        auto* lit = dynamic_cast<LiteralExpr*>(expr->expression.get());
        ASSERT_NE(lit, nullptr);
        EXPECT_EQ(lit->value.lexeme, "hi");
    }
    {
        auto* expr = dynamic_cast<ExprStmt*>(ast[2].get());
        auto* lit = dynamic_cast<LiteralExpr*>(expr->expression.get());
        ASSERT_NE(lit, nullptr);
        EXPECT_EQ(lit->value.lexeme, "true");
    }
    {
        auto* expr = dynamic_cast<ExprStmt*>(ast[3].get());
        auto* lit = dynamic_cast<LiteralExpr*>(expr->expression.get());
        ASSERT_NE(lit, nullptr);
        EXPECT_EQ(lit->value.lexeme, "false");
    }
}

TEST(ParserTest, VariableExpression) {
    auto ast = parse_source("x;");
    ASSERT_EQ(ast.size(), 1);

    auto* stmt = dynamic_cast<ExprStmt*>(ast[0].get());
    ASSERT_NE(stmt, nullptr);

    auto* var = dynamic_cast<VariableExpr*>(stmt->expression.get());
    ASSERT_NE(var, nullptr);
    EXPECT_EQ(var->name.lexeme, "x");
}

TEST(ParserTest, UnaryOperators) {
    auto ast = parse_source("!x; -y;");
    ASSERT_EQ(ast.size(), 2);

    {
        auto* stmt = dynamic_cast<ExprStmt*>(ast[0].get());
        auto* un = dynamic_cast<UnaryExpr*>(stmt->expression.get());
        ASSERT_NE(un, nullptr);
        EXPECT_EQ(un->op.type, TokenType::BANG);

        auto* var = dynamic_cast<VariableExpr*>(un->right.get());
        ASSERT_NE(var, nullptr);
        EXPECT_EQ(var->name.lexeme, "x");
    }

    {
        auto* stmt = dynamic_cast<ExprStmt*>(ast[1].get());
        auto* un = dynamic_cast<UnaryExpr*>(stmt->expression.get());
        ASSERT_NE(un, nullptr);
        EXPECT_EQ(un->op.type, TokenType::MINUS);

        auto* var = dynamic_cast<VariableExpr*>(un->right.get());
        ASSERT_NE(var, nullptr);
        EXPECT_EQ(var->name.lexeme, "y");
    }
}

TEST(ParserTest, BinaryOperatorPrecedence) {
    // 1 + 2 * 3;
    auto ast = parse_source("1 + 2 * 3;");
    ASSERT_EQ(ast.size(), 1);

    auto* stmt = dynamic_cast<ExprStmt*>(ast[0].get());
    auto* plus = dynamic_cast<BinaryExpr*>(stmt->expression.get());
    ASSERT_NE(plus, nullptr);
    EXPECT_EQ(plus->op.type, TokenType::PLUS);

    // left = 1
    auto* left_lit = dynamic_cast<LiteralExpr*>(plus->left.get());
    ASSERT_NE(left_lit, nullptr);
    EXPECT_EQ(left_lit->value.lexeme, "1");

    // right = 2 * 3
    auto* mult = dynamic_cast<BinaryExpr*>(plus->right.get());
    ASSERT_NE(mult, nullptr);
    EXPECT_EQ(mult->op.type, TokenType::STAR);

    auto* two = dynamic_cast<LiteralExpr*>(mult->left.get());
    ASSERT_NE(two, nullptr);
    EXPECT_EQ(two->value.lexeme, "2");

    auto* three = dynamic_cast<LiteralExpr*>(mult->right.get());
    ASSERT_NE(three, nullptr);
    EXPECT_EQ(three->value.lexeme, "3");
}

TEST(ParserTest, Grouping) {
    auto ast = parse_source("(1 + 2) * 3;");
    ASSERT_EQ(ast.size(), 1);

    auto* stmt = dynamic_cast<ExprStmt*>(ast[0].get());
    auto* mult = dynamic_cast<BinaryExpr*>(stmt->expression.get());
    ASSERT_NE(mult, nullptr);

    EXPECT_EQ(mult->op.type, TokenType::STAR);

    auto* group = dynamic_cast<GroupingExpr*>(mult->left.get());
    ASSERT_NE(group, nullptr);

    auto* plus = dynamic_cast<BinaryExpr*>(group->expression.get());
    ASSERT_NE(plus, nullptr);
    EXPECT_EQ(plus->op.type, TokenType::PLUS);
}

TEST(ParserTest, FunctionCalls) {
    auto ast = parse_source("f(1, 2);");
    ASSERT_EQ(ast.size(), 1);

    auto* stmt = dynamic_cast<ExprStmt*>(ast[0].get());
    auto* call = dynamic_cast<CallExpr*>(stmt->expression.get());
    ASSERT_NE(call, nullptr);

    auto* callee = dynamic_cast<VariableExpr*>(call->callee.get());
    ASSERT_NE(callee, nullptr);
    EXPECT_EQ(callee->name.lexeme, "f");

    ASSERT_EQ(call->arguments.size(), 2);
    auto* arg1 = dynamic_cast<LiteralExpr*>(call->arguments[0].get());
    ASSERT_NE(arg1, nullptr);
    EXPECT_EQ(arg1->value.lexeme, "1");

    auto* arg2 = dynamic_cast<LiteralExpr*>(call->arguments[1].get());
    ASSERT_NE(arg2, nullptr);
    EXPECT_EQ(arg2->value.lexeme, "2");
}

TEST(ParserTest, LetDeclarations) {
    auto ast = parse_source("let x = 10;");
    ASSERT_EQ(ast.size(), 1);

    auto* let = dynamic_cast<LetStmt*>(ast[0].get());
    ASSERT_NE(let, nullptr);

    EXPECT_EQ(let->name.lexeme, "x");

    auto* lit = dynamic_cast<LiteralExpr*>(let->initializer.get());
    ASSERT_NE(lit, nullptr);
    EXPECT_EQ(lit->value.lexeme, "10");
}

TEST(ParserTest, FunctionExpressionNoParams) {
    auto ast = parse_source("fn() { return 42; };");
    ASSERT_EQ(ast.size(), 1);

    auto* stmt = dynamic_cast<ExprStmt*>(ast[0].get());
    auto* fn = dynamic_cast<FnExpr*>(stmt->expression.get());
    ASSERT_NE(fn, nullptr);

    EXPECT_TRUE(fn->params.empty());
    ASSERT_EQ(fn->body.size(), 1);

    auto* retStmt = dynamic_cast<ReturnStmt*>(fn->body[0].get());
    ASSERT_NE(retStmt, nullptr);

    auto* lit = dynamic_cast<LiteralExpr*>(retStmt->value.get());
    ASSERT_NE(lit, nullptr);
    EXPECT_EQ(lit->value.lexeme, "42");
}

TEST(ParserTest, FunctionExpressionWithParams) {
    auto ast = parse_source("fn(a, b) { return a + b; };");
    ASSERT_EQ(ast.size(), 1);

    auto* stmt = dynamic_cast<ExprStmt*>(ast[0].get());
    auto* fn = dynamic_cast<FnExpr*>(stmt->expression.get());
    ASSERT_NE(fn, nullptr);

    ASSERT_EQ(fn->params.size(), 2);
    EXPECT_EQ(fn->params[0].lexeme, "a");
    EXPECT_EQ(fn->params[1].lexeme, "b");

    ASSERT_EQ(fn->body.size(), 1);
    auto* retStmt = dynamic_cast<ReturnStmt*>(fn->body[0].get());
    ASSERT_NE(retStmt, nullptr);

    auto* plus = dynamic_cast<BinaryExpr*>(retStmt->value.get());
    ASSERT_NE(plus, nullptr);
    EXPECT_EQ(plus->op.type, TokenType::PLUS);
}

TEST(ParserTest, FunctionDeclaration) {
    auto ast = parse_source("fn add(x, y) { return x + y; }");
    ASSERT_EQ(ast.size(), 1);

    auto* fnDecl = dynamic_cast<FnDeclStmt*>(ast[0].get());
    ASSERT_NE(fnDecl, nullptr);

    EXPECT_EQ(fnDecl->name.lexeme, "add");
    ASSERT_EQ(fnDecl->params.size(), 2);
    EXPECT_EQ(fnDecl->params[0].lexeme, "x");
    EXPECT_EQ(fnDecl->params[1].lexeme, "y");

    ASSERT_EQ(fnDecl->body.size(), 1);
    auto* retStmt = dynamic_cast<ReturnStmt*>(fnDecl->body[0].get());
    ASSERT_NE(retStmt, nullptr);
}

TEST(ParserTest, NestedFunctions) {
    auto ast = parse_source("fn(x) { return fn(y) { return y; }; };");
    ASSERT_EQ(ast.size(), 1);

    auto* stmt = dynamic_cast<ExprStmt*>(ast[0].get());
    auto* outer = dynamic_cast<FnExpr*>(stmt->expression.get());
    ASSERT_NE(outer, nullptr);

    ASSERT_EQ(outer->params.size(), 1);
    EXPECT_EQ(outer->params[0].lexeme, "x");

    ASSERT_EQ(outer->body.size(), 1);
    auto* retStmt = dynamic_cast<ReturnStmt*>(outer->body[0].get());
    ASSERT_NE(retStmt, nullptr);

    auto* inner = dynamic_cast<FnExpr*>(retStmt->value.get());
    ASSERT_NE(inner, nullptr);

    ASSERT_EQ(inner->params.size(), 1);
    EXPECT_EQ(inner->params[0].lexeme, "y");
}

TEST(ParserTest, ReturnStatement) {
    auto ast = parse_source("fn test() { return 10; }");
    ASSERT_EQ(ast.size(), 1);

    auto* fnDecl = dynamic_cast<FnDeclStmt*>(ast[0].get());
    ASSERT_NE(fnDecl, nullptr);

    ASSERT_EQ(fnDecl->body.size(), 1);
    auto* retStmt = dynamic_cast<ReturnStmt*>(fnDecl->body[0].get());
    ASSERT_NE(retStmt, nullptr);

    auto* lit = dynamic_cast<LiteralExpr*>(retStmt->value.get());
    ASSERT_NE(lit, nullptr);
    EXPECT_EQ(lit->value.lexeme, "10");
}

TEST(ParserTest, ReturnStatementNoValue) {
    auto ast = parse_source("fn test() { return; }");
    ASSERT_EQ(ast.size(), 1);

    auto* fnDecl = dynamic_cast<FnDeclStmt*>(ast[0].get());
    ASSERT_NE(fnDecl, nullptr);

    ASSERT_EQ(fnDecl->body.size(), 1);
    auto* retStmt = dynamic_cast<ReturnStmt*>(fnDecl->body[0].get());
    ASSERT_NE(retStmt, nullptr);

    EXPECT_EQ(retStmt->value, nullptr);
}

TEST(ParserTest, MultiStatementFunction) {
    auto ast = parse_source("fn test() { let x = 10; let y = 20; return x + y; }");
    ASSERT_EQ(ast.size(), 1);

    auto* fnDecl = dynamic_cast<FnDeclStmt*>(ast[0].get());
    ASSERT_NE(fnDecl, nullptr);

    ASSERT_EQ(fnDecl->body.size(), 3);

    auto* let1 = dynamic_cast<LetStmt*>(fnDecl->body[0].get());
    ASSERT_NE(let1, nullptr);
    EXPECT_EQ(let1->name.lexeme, "x");

    auto* let2 = dynamic_cast<LetStmt*>(fnDecl->body[1].get());
    ASSERT_NE(let2, nullptr);
    EXPECT_EQ(let2->name.lexeme, "y");

    auto* retStmt = dynamic_cast<ReturnStmt*>(fnDecl->body[2].get());
    ASSERT_NE(retStmt, nullptr);
}

