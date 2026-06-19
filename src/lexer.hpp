#pragma once
#include <string_view>
#include <vector>
#include "token.hpp"

namespace lira {

    class Lexer {
    public:
        explicit Lexer(std::string_view src);

        std::vector<Token> scan_all();

    private:
        // Core scanning
        Token scan_token();

        // Helpers
        [[nodiscard]] bool is_at_end() const;
        char advance();
        [[nodiscard]] char peek() const;
        [[nodiscard]] char peek_next() const;
        bool match(char expected);

        void skip_whitespace_and_comments();

        Token make_token(TokenType type);
        Token make_token(TokenType type, std::string lexeme);

        // Scanners
        Token scan_number();
        Token scan_identifier();
        Token scan_string();

        // Keyword resolution
        [[nodiscard]] TokenType identifier_type(std::string_view text) const;

    private:
        std::string_view source;
        size_t start = 0;
        size_t current = 0;
        int line = 1;
        int column = 1;
    };

} // namespace lira
