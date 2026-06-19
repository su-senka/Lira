#include <gtest/gtest.h>

#include "lexer.hpp"
#include "token.hpp"

using namespace lira;

static std::vector<Token> lex(const std::string& src) {
    lira::Lexer lexer(src);
    return lexer.scan_all();
}

static void expect_token(const Token& tok, TokenType type, std::string_view lexeme) {
    EXPECT_EQ(tok.type, type);
    EXPECT_EQ(tok.lexeme, lexeme);
}

TEST(LexerTest, Identifiers) {
    auto tokens = lex("alpha beta gamma");
    ASSERT_GE(tokens.size(), 4);

    expect_token(tokens[0], TokenType::IDENTIFIER, "alpha");
    expect_token(tokens[1], TokenType::IDENTIFIER, "beta");
    expect_token(tokens[2], TokenType::IDENTIFIER, "gamma");
    EXPECT_EQ(tokens[3].type, TokenType::EOF_TOKEN);
}

TEST(LexerTest, Keywords) {
    auto tokens = lex("let true false");
    ASSERT_GE(tokens.size(), 4);

    expect_token(tokens[0], TokenType::LET, "let");
    expect_token(tokens[1], TokenType::TRUE_, "true");
    expect_token(tokens[2], TokenType::FALSE_, "false");
    EXPECT_EQ(tokens[3].type, TokenType::EOF_TOKEN);
}

TEST(LexerTest, Numbers) {
    auto tokens = lex("123 0 98765");
    ASSERT_GE(tokens.size(), 4);

    expect_token(tokens[0], TokenType::NUMBER, "123");
    expect_token(tokens[1], TokenType::NUMBER, "0");
    expect_token(tokens[2], TokenType::NUMBER, "98765");
    EXPECT_EQ(tokens[3].type, TokenType::EOF_TOKEN);
}

TEST(LexerTest, Strings) {
    auto tokens = lex("\"hello\" \"world\"");
    ASSERT_GE(tokens.size(), 3);

    expect_token(tokens[0], TokenType::STRING, "hello");
    expect_token(tokens[1], TokenType::STRING, "world");
}

TEST(LexerTest, BasicOperators) {
    auto tokens = lex("+-*/=! < <= > >=");
    ASSERT_GE(tokens.size(), 11);

    expect_token(tokens[0], TokenType::PLUS, "+");
    expect_token(tokens[1], TokenType::MINUS, "-");
    expect_token(tokens[2], TokenType::STAR, "*");
    expect_token(tokens[3], TokenType::SLASH, "/");
    expect_token(tokens[4], TokenType::EQUAL, "=");
    expect_token(tokens[5], TokenType::BANG, "!");
    expect_token(tokens[6], TokenType::LESS, "<");
    expect_token(tokens[7], TokenType::LESS_EQUAL, "<=");
    expect_token(tokens[8], TokenType::GREATER, ">");
    expect_token(tokens[9], TokenType::GREATER_EQUAL, ">=");
}

TEST(LexerTest, EqualityAndLogicOperators) {
    auto tokens = lex("== != && ||");

    ASSERT_GE(tokens.size(), 5);
    expect_token(tokens[0], TokenType::EQUAL_EQUAL, "==");
    expect_token(tokens[1], TokenType::BANG_EQUAL, "!=");
    expect_token(tokens[2], TokenType::AND_AND, "&&");
    expect_token(tokens[3], TokenType::OR_OR, "||");
}

TEST(LexerTest, Punctuation) {
    auto tokens = lex("(),;{}");
    ASSERT_GE(tokens.size(), 7);

    expect_token(tokens[0], TokenType::LEFT_PAREN, "(");
    expect_token(tokens[1], TokenType::RIGHT_PAREN, ")");
    expect_token(tokens[2], TokenType::COMMA, ",");
    expect_token(tokens[3], TokenType::SEMICOLON, ";");
    expect_token(tokens[4], TokenType::LEFT_BRACE, "{");
    expect_token(tokens[5], TokenType::RIGHT_BRACE, "}");
}

TEST(LexerTest, FunctionKeywords) {
    auto tokens = lex("fn return");

    ASSERT_GE(tokens.size(), 3);

    expect_token(tokens[0], TokenType::FN, "fn");
    expect_token(tokens[1], TokenType::RETURN, "return");
    EXPECT_EQ(tokens[2].type, TokenType::EOF_TOKEN);
}

TEST(LexerTest, FunctionSyntax) {
    auto tokens = lex("fn add(x, y) { return x + y; }");

    ASSERT_GE(tokens.size(), 15);

    expect_token(tokens[0], TokenType::FN, "fn");
    expect_token(tokens[1], TokenType::IDENTIFIER, "add");
    expect_token(tokens[2], TokenType::LEFT_PAREN, "(");
    expect_token(tokens[3], TokenType::IDENTIFIER, "x");
    expect_token(tokens[4], TokenType::COMMA, ",");
    expect_token(tokens[5], TokenType::IDENTIFIER, "y");
    expect_token(tokens[6], TokenType::RIGHT_PAREN, ")");
    expect_token(tokens[7], TokenType::LEFT_BRACE, "{");
    expect_token(tokens[8], TokenType::RETURN, "return");
    expect_token(tokens[9], TokenType::IDENTIFIER, "x");
    expect_token(tokens[10], TokenType::PLUS, "+");
    expect_token(tokens[11], TokenType::IDENTIFIER, "y");
    expect_token(tokens[12], TokenType::SEMICOLON, ";");
    expect_token(tokens[13], TokenType::RIGHT_BRACE, "}");
}

TEST(LexerTest, Comments) {
    auto tokens = lex(R"(
        let x = 10; // comment
        // whole line
        let y = 20;
    )");

    // Just spot check
    EXPECT_EQ(tokens[0].type, TokenType::LET);
    EXPECT_EQ(tokens[1].lexeme, "x");
    EXPECT_EQ(tokens[5].type, TokenType::LET);
    EXPECT_EQ(tokens.back().type, TokenType::EOF_TOKEN);
}
