#pragma once
#include <string>
#include <string_view>

namespace lira {

enum class TokenType {
    // Single-character tokens
    LEFT_PAREN, RIGHT_PAREN,
    LEFT_BRACE, RIGHT_BRACE,
    LEFT_BRACKET, RIGHT_BRACKET,
    COMMA, SEMICOLON, COLON, DOT,

    // Operators
    PLUS, MINUS, STAR, SLASH, PERCENT,
    BANG, EQUAL,
    BANG_EQUAL, EQUAL_EQUAL,
    GREATER, GREATER_EQUAL,
    LESS, LESS_EQUAL,
    AND_AND, OR_OR,

    // Literals
    IDENTIFIER,
    NUMBER,
    STRING,
    TRUE_,
    FALSE_,
    NIL,

    // Keywords
    LET,
    VAR,
    FN,
    RETURN,
    IF,
    ELSE,
    WHILE,
    FOR,
    BREAK,
    CONTINUE,

    // End
    EOF_TOKEN
};

struct Token {
    TokenType type;
    std::string lexeme;
    int line;
    int column;

    Token(const TokenType t, std::string lex, const int ln, const int col)
        : type(t), lexeme(std::move(lex)), line(ln), column(col) {}
};

inline std::string_view token_type_to_string(const TokenType type) {
    switch (type) {
        case TokenType::LEFT_PAREN: return "LEFT_PAREN";
        case TokenType::RIGHT_PAREN: return "RIGHT_PAREN";
        case TokenType::LEFT_BRACE: return "LEFT_BRACE";
        case TokenType::RIGHT_BRACE: return "RIGHT_BRACE";
        case TokenType::LEFT_BRACKET:  return "LEFT_BRACKET";
        case TokenType::RIGHT_BRACKET: return "RIGHT_BRACKET";
        case TokenType::COMMA: return "COMMA";
        case TokenType::SEMICOLON: return "SEMICOLON";
        case TokenType::COLON: return "COLON";
        case TokenType::DOT:   return "DOT";
        case TokenType::PLUS: return "PLUS";
        case TokenType::MINUS: return "MINUS";
        case TokenType::STAR: return "STAR";
        case TokenType::SLASH: return "SLASH";
        case TokenType::PERCENT: return "PERCENT";
        case TokenType::BANG: return "BANG";
        case TokenType::EQUAL: return "EQUAL";
        case TokenType::BANG_EQUAL: return "BANG_EQUAL";
        case TokenType::EQUAL_EQUAL: return "EQUAL_EQUAL";
        case TokenType::GREATER: return "GREATER";
        case TokenType::GREATER_EQUAL: return "GREATER_EQUAL";
        case TokenType::LESS: return "LESS";
        case TokenType::LESS_EQUAL: return "LESS_EQUAL";
        case TokenType::AND_AND: return "AND_AND";
        case TokenType::OR_OR: return "OR_OR";
        case TokenType::IDENTIFIER: return "IDENTIFIER";
        case TokenType::NUMBER: return "NUMBER";
        case TokenType::STRING: return "STRING";
        case TokenType::TRUE_: return "TRUE";
        case TokenType::FALSE_: return "FALSE";
        case TokenType::NIL: return "NIL";
        case TokenType::LET: return "LET";
        case TokenType::VAR: return "VAR";
        case TokenType::FN: return "FN";
        case TokenType::RETURN: return "RETURN";
        case TokenType::IF:     return "IF";
        case TokenType::ELSE:   return "ELSE";
        case TokenType::WHILE:    return "WHILE";
        case TokenType::FOR:      return "FOR";
        case TokenType::BREAK:    return "BREAK";
        case TokenType::CONTINUE: return "CONTINUE";
        case TokenType::EOF_TOKEN: return "EOF";
    }
    return "UNKNOWN";
}

} // namespace lira
