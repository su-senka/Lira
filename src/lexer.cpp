#include "lexer.hpp"
#include <cctype>

namespace lira {

Lexer::Lexer(std::string_view src)
    : source(src) {}

std::vector<Token> Lexer::scan_all() {
    std::vector<Token> tokens;

    while (!is_at_end()) {
        skip_whitespace_and_comments();
        if (is_at_end()) break;

        start = current;
        Token tok = scan_token();
        tokens.push_back(std::move(tok));
    }

    tokens.emplace_back(TokenType::EOF_TOKEN, "", line, column);
    return tokens;
}

bool Lexer::is_at_end() const {
    return current >= source.size();
}

char Lexer::advance() {
    char c = source[current++];
    column++;
    return c;
}

char Lexer::peek() const {
    return is_at_end() ? '\0' : source[current];
}

char Lexer::peek_next() const {
    return (current + 1 >= source.size()) ? '\0' : source[current + 1];
}

bool Lexer::match(char expected) {
    if (is_at_end() || source[current] != expected) return false;
    current++;
    column++;
    return true;
}

Token Lexer::make_token(TokenType type) {
    return Token(type,
                 std::string(source.substr(start, current - start)),
                 line, column);
}

Token Lexer::make_token(TokenType type, std::string lexeme) {
    return Token(type, std::move(lexeme), line, column);
}

void Lexer::skip_whitespace_and_comments() {
    for (;;) {
        char c = peek();
        switch (c) {
            case ' ':
            case '\r':
            case '\t':
                advance();
                break;
            case '\n':
                advance();
                line++;
                column = 1;
                break;
            case '/':
                if (peek_next() == '/') {
                    while (peek() != '\n' && !is_at_end()) advance();
                } else {
                    return;
                }
                break;
            default:
                return;
        }
    }
}

Token Lexer::scan_number() {
    while (std::isdigit(peek())) advance();
    // Consume fractional part if present.
    if (peek() == '.' && std::isdigit(peek_next())) {
        advance(); // consume '.'
        while (std::isdigit(peek())) advance();
    }
    return make_token(TokenType::NUMBER);
}

Token Lexer::scan_identifier() {
    while (std::isalnum(peek()) || peek() == '_') advance();
    std::string_view text = source.substr(start, current - start);
    return make_token(identifier_type(text), std::string(text));
}

Token Lexer::scan_string() {
    while (peek() != '"' && !is_at_end()) {
        if (peek() == '\n') {
            line++;
            column = 1;
        }
        advance();
    }
    if (is_at_end()) {
        return make_token(TokenType::STRING); // unterminated but recoverable
    }
    advance(); // closing quote
    std::string_view value = source.substr(start + 1, (current - start - 2));
    return Token(TokenType::STRING, std::string(value), line, column);
}

TokenType Lexer::identifier_type(std::string_view text) const {
    if (text == "let")    return TokenType::LET;
    if (text == "var")    return TokenType::VAR;
    if (text == "fn")     return TokenType::FN;
    if (text == "return") return TokenType::RETURN;
    if (text == "if")     return TokenType::IF;
    if (text == "else")   return TokenType::ELSE;
    if (text == "while")  return TokenType::WHILE;
    if (text == "true")   return TokenType::TRUE_;
    if (text == "false")  return TokenType::FALSE_;
    if (text == "nil")      return TokenType::NIL;
    if (text == "for")      return TokenType::FOR;
    if (text == "break")    return TokenType::BREAK;
    if (text == "continue") return TokenType::CONTINUE;
    return TokenType::IDENTIFIER;
}

// Simplified scan_token without block literal support
Token Lexer::scan_token() {
    if (is_at_end()) {
        return Token(TokenType::EOF_TOKEN, "", line, column);
    }

    char c = advance();

    switch (c) {
        case '(': return make_token(TokenType::LEFT_PAREN);
        case ')': return make_token(TokenType::RIGHT_PAREN);
        case '{': return make_token(TokenType::LEFT_BRACE);
        case '}': return make_token(TokenType::RIGHT_BRACE);
        case '[': return make_token(TokenType::LEFT_BRACKET);
        case ']': return make_token(TokenType::RIGHT_BRACKET);
        case ',': return make_token(TokenType::COMMA);
        case ';': return make_token(TokenType::SEMICOLON);
        case ':': return make_token(TokenType::COLON);
        case '.': return make_token(TokenType::DOT);

        case '+': return make_token(TokenType::PLUS);
        case '-': return make_token(TokenType::MINUS);
        case '*': return make_token(TokenType::STAR);
        case '/': return make_token(TokenType::SLASH);
        case '%': return make_token(TokenType::PERCENT);

        case '!':
            return match('=') ? make_token(TokenType::BANG_EQUAL)
                              : make_token(TokenType::BANG);

        case '=':
            return match('=') ? make_token(TokenType::EQUAL_EQUAL)
                              : make_token(TokenType::EQUAL);

        case '<':
            return match('=') ? make_token(TokenType::LESS_EQUAL)
                              : make_token(TokenType::LESS);

        case '>':
            return match('=') ? make_token(TokenType::GREATER_EQUAL)
                              : make_token(TokenType::GREATER);

        case '&':
            if (match('&')) return make_token(TokenType::AND_AND);
            break;

        case '|':
            if (match('|')) return make_token(TokenType::OR_OR);
            break;

        case '"':
            return scan_string();
    }

    if (std::isdigit(c)) return scan_number();
    if (std::isalpha(c) || c == '_') return scan_identifier();

    // Unknown token
    return Token(TokenType::EOF_TOKEN, std::string(1, c), line, column);
}

} // namespace lira
