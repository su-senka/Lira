#pragma once

#include <memory>
#include <vector>
#include <initializer_list>
#include "token.hpp"
#include "ast.hpp"

namespace lira {

    class Parser {
    public:
        explicit Parser(const std::vector<Token>& tokens);

        // Parse an entire program: stmt* EOF
        std::vector<StmtPtr> parse();

        bool had_error() const { return had_error_; }

    private:
        const std::vector<Token>& tokens;
        size_t current = 0;
        bool had_error_ = false;

        // Core helpers
        const Token& peek() const;
        const Token& previous() const;
        bool is_at_end() const;
        const Token& advance();
        bool check(TokenType type) const;
        bool match(std::initializer_list<TokenType> types);
        const Token& consume(TokenType type, const char* message);

        // Error handling
        struct ParseError {};
        ParseError error(const Token& token, const char* message);
        void synchronize();

        // Grammar: program → declaration* EOF
        StmtPtr declaration();
        StmtPtr let_declaration(bool is_mutable);
        StmtPtr fn_declaration();
        StmtPtr statement();
        StmtPtr expression_statement();
        StmtPtr return_statement();
        StmtPtr while_statement();
        StmtPtr for_statement();
        StmtPtr break_statement();
        StmtPtr continue_statement();

        // Expressions
        ExprPtr expression();       // → assignment
        ExprPtr assignment();       // → IDENT "=" assignment | logic_or
        ExprPtr logic_or();         // → logic_and ( "||" logic_and )*
        ExprPtr logic_and();        // → equality ( "&&" equality )*
        ExprPtr equality();         // → comparison ( ( "==" | "!=" ) comparison )*
        ExprPtr comparison();       // → term ( ( ">" | ">=" | "<" | "<=" ) term )*
        ExprPtr term();             // → factor ( ( "+" | "-" ) factor )*
        ExprPtr factor();           // → unary ( ( "*" | "/" ) unary )*
        ExprPtr unary();            // → ( "!" | "-" ) unary | call
        ExprPtr call();             // → primary ( "(" arguments? ")" )*
        ExprPtr primary();          // → literals | IDENT | "(" expr ")" | fn_expr | if_expr | block_expr

        ExprPtr if_expr();          // → "if" "(" expr ")" block_expr ( "else" ( if_expr | block_expr ) )?
        ExprPtr block_expr();       // → "{" stmt* tail-expr? "}"
        ExprPtr fn_expr();          // → "fn" "(" parameters? ")" "{" body "}"
        std::vector<Token> parameters();

        std::vector<ExprPtr> argument_list();

        // Two-token lookahead: is the upcoming "{ ... }" a record literal
        // ("{}" or "{ ident : ...") rather than a block expression?
        bool record_literal_ahead() const;
    };

} // namespace lira
