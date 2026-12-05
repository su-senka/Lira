#include "parser.hpp"
#include <stdexcept>
#include <iostream> // optional, for debugging

namespace lira {

Parser::Parser(const std::vector<Token>& tokens)
    : tokens(tokens) {}

std::vector<StmtPtr> Parser::parse() {
    std::vector<StmtPtr> statements;
    while (!is_at_end()) {
        try {
            statements.push_back(declaration());
        } catch (const ParseError&) {
            synchronize();
        }
    }
    return statements;
}

// ===== Core helpers =====

const Token& Parser::peek() const {
    return tokens[current];
}

const Token& Parser::previous() const {
    return tokens[current - 1];
}

bool Parser::is_at_end() const {
    return peek().type == TokenType::EOF_TOKEN;
}

const Token& Parser::advance() {
    if (!is_at_end()) current++;
    return previous();
}

bool Parser::check(TokenType type) const {
    if (is_at_end()) return false;
    return peek().type == type;
}

bool Parser::match(std::initializer_list<TokenType> types) {
    for (auto type : types) {
        if (check(type)) {
            advance();
            return true;
        }
    }
    return false;
}

const Token& Parser::consume(TokenType type, const char* message) {
    if (check(type)) return advance();
    throw error(peek(), message);
}

Parser::ParseError Parser::error(const Token& token, const char* message) {
    had_error_ = true;
    // TODO: hook up to a proper error reporter
    std::cerr << "[line " << token.line << "] Error at '"
              << token.lexeme << "': " << message << "\n";
    return ParseError{};
}

void Parser::synchronize() {
    advance();

    while (!is_at_end()) {
        if (previous().type == TokenType::SEMICOLON) return;

        switch (peek().type) {
            case TokenType::FN:
            case TokenType::LET:
            case TokenType::VAR:
            case TokenType::RETURN:
            case TokenType::IF:
            case TokenType::WHILE:
            case TokenType::FOR:
            case TokenType::BREAK:
            case TokenType::CONTINUE:
                return;
            default:
                break;
        }

        advance();
    }
}

// ===== Declarations & statements =====

StmtPtr Parser::declaration() {
    try {
        if (match({TokenType::FN})) {
            // Check if this is a named function declaration or anonymous expression
            if (check(TokenType::IDENTIFIER)) {
                return fn_declaration();
            } else {
                // Anonymous function in statement position - parse as expression statement
                ExprPtr fnExpr = fn_expr();
                consume(TokenType::SEMICOLON, "Expected ';' after function expression.");
                return std::make_unique<ExprStmt>(std::move(fnExpr));
            }
        }
        if (match({TokenType::LET})) return let_declaration(/*is_mutable*/false);
        if (match({TokenType::VAR})) return let_declaration(/*is_mutable*/true);
        return statement();
    } catch (const ParseError&) {
        synchronize();
        throw;
    }
}

StmtPtr Parser::let_declaration(bool is_mutable) {
    const char* what = is_mutable ? "Expected identifier after 'var'."
                                  : "Expected identifier after 'let'.";
    Token name = consume(TokenType::IDENTIFIER, what);
    consume(TokenType::EQUAL, "Expected '=' after variable name.");
    ExprPtr initializer = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after variable declaration.");
    return std::make_unique<LetStmt>(std::move(name), std::move(initializer), is_mutable);
}

StmtPtr Parser::fn_declaration() {
    Token name = consume(TokenType::IDENTIFIER, "Expected function name after 'fn'.");

    consume(TokenType::LEFT_PAREN, "Expected '(' after function name.");
    std::vector<Token> params = parameters();
    consume(TokenType::RIGHT_PAREN, "Expected ')' after parameters.");

    consume(TokenType::LEFT_BRACE, "Expected '{' before function body.");
    std::vector<StmtPtr> body;

    while (!check(TokenType::RIGHT_BRACE) && !is_at_end()) {
        body.push_back(declaration());
    }

    consume(TokenType::RIGHT_BRACE, "Expected '}' after function body.");

    return std::make_unique<FnDeclStmt>(std::move(name), std::move(params), std::move(body));
}

StmtPtr Parser::statement() {
    if (match({TokenType::WHILE}))      return while_statement();
    if (match({TokenType::FOR}))        return for_statement();
    if (match({TokenType::BREAK}))      return break_statement();
    if (match({TokenType::CONTINUE}))   return continue_statement();
    if (match({TokenType::RETURN}))     return return_statement();

    // 'if' and '{' are expressions. In statement position they are wrapped in
    // an expression statement, and (Rust-style) the trailing ';' is optional.
    if (check(TokenType::IF) || (check(TokenType::LEFT_BRACE) && !record_literal_ahead())) {
        ExprPtr e = expression();
        match({TokenType::SEMICOLON}); // optional
        return std::make_unique<ExprStmt>(std::move(e));
    }

    return expression_statement();
}

StmtPtr Parser::for_statement() {
    Token for_tok = previous();
    consume(TokenType::LEFT_PAREN, "Expected '(' after 'for'.");

    // init: require a 'var' declaration — the loop's update step mutates it,
    // and the binding is scoped to the loop.
    if (!match({TokenType::VAR}))
        throw error(peek(), "Expected 'var' in 'for' initializer (the loop variable is reassigned).");
    StmtPtr init = let_declaration(/*is_mutable*/true);

    ExprPtr condition = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after 'for' condition.");

    ExprPtr update = expression();
    consume(TokenType::RIGHT_PAREN, "Expected ')' after 'for' clauses.");

    consume(TokenType::LEFT_BRACE, "Expected '{' before 'for' body.");
    ExprPtr body = block_expr();

    return std::make_unique<ForStmt>(std::move(for_tok), std::move(init),
                                     std::move(condition), std::move(update),
                                     std::move(body));
}

StmtPtr Parser::break_statement() {
    Token kw = previous();
    consume(TokenType::SEMICOLON, "Expected ';' after 'break'.");
    return std::make_unique<BreakStmt>(std::move(kw));
}

StmtPtr Parser::continue_statement() {
    Token kw = previous();
    consume(TokenType::SEMICOLON, "Expected ';' after 'continue'.");
    return std::make_unique<ContinueStmt>(std::move(kw));
}

// if_expr is entered with the 'if' token already consumed (previous()).
ExprPtr Parser::if_expr() {
    Token if_token = previous();
    consume(TokenType::LEFT_PAREN, "Expected '(' after 'if'.");
    ExprPtr condition = expression();
    consume(TokenType::RIGHT_PAREN, "Expected ')' after if condition.");

    consume(TokenType::LEFT_BRACE, "Expected '{' after if condition.");
    ExprPtr then_branch = block_expr();

    ExprPtr else_branch = nullptr;
    if (match({TokenType::ELSE})) {
        if (match({TokenType::IF})) {
            else_branch = if_expr();           // else if ...
        } else {
            consume(TokenType::LEFT_BRACE, "Expected '{' after 'else'.");
            else_branch = block_expr();
        }
    }

    return std::make_unique<IfExpr>(
        std::move(if_token), std::move(condition),
        std::move(then_branch), std::move(else_branch));
}

StmtPtr Parser::while_statement() {
    Token while_token = previous();
    consume(TokenType::LEFT_PAREN, "Expected '(' after 'while'.");
    ExprPtr condition = expression();
    consume(TokenType::RIGHT_PAREN, "Expected ')' after while condition.");

    consume(TokenType::LEFT_BRACE, "Expected '{' before 'while' body.");
    ExprPtr body = block_expr();

    return std::make_unique<WhileStmt>(
        std::move(while_token), std::move(condition), std::move(body));
}

StmtPtr Parser::expression_statement() {
    ExprPtr expr = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after expression.");
    return std::make_unique<ExprStmt>(std::move(expr));
}

StmtPtr Parser::return_statement() {
    Token keyword = previous();

    ExprPtr value = nullptr;
    if (!check(TokenType::SEMICOLON)) {
        value = expression();
    }

    consume(TokenType::SEMICOLON, "Expected ';' after return statement.");
    return std::make_unique<ReturnStmt>(std::move(keyword), std::move(value));
}

// Two-token lookahead with the cursor sitting on '{': distinguishes a record
// literal ("{}" or "{ ident : ...") from a block expression.
bool Parser::record_literal_ahead() const {
    // tokens[current] is '{'
    size_t i = current + 1;
    if (i >= tokens.size()) return false;
    if (tokens[i].type == TokenType::RIGHT_BRACE) return true;          // {}  → empty record
    if (tokens[i].type == TokenType::IDENTIFIER &&
        i + 1 < tokens.size() &&
        tokens[i + 1].type == TokenType::COLON) return true;           // { ident : ... → record
    return false;
}

// block_expr is entered with the opening '{' already consumed.
ExprPtr Parser::block_expr() {
    std::vector<StmtPtr> statements;
    ExprPtr tail = nullptr;

    while (!check(TokenType::RIGHT_BRACE) && !is_at_end()) {
        // Declarations and non-expression statements consume their own terminator.
        // An anonymous `fn(...)` is an expression and may be the block's tail.
        bool named_fn = check(TokenType::FN) && current + 1 < tokens.size() &&
                        tokens[current + 1].type == TokenType::IDENTIFIER;
        if (check(TokenType::LET) || check(TokenType::VAR) || named_fn ||
            check(TokenType::RETURN) || check(TokenType::WHILE) || check(TokenType::FOR) ||
            check(TokenType::BREAK) || check(TokenType::CONTINUE)) {
            statements.push_back(declaration());
            continue;
        }

        // Otherwise an expression: it is either the block's tail value (no ';',
        // directly before '}'), a block-like statement (if/block, ';' optional),
        // or an ordinary expression statement (';' required).
        ExprPtr e = expression();
        if (check(TokenType::RIGHT_BRACE)) {
            tail = std::move(e);
            break;
        }

        bool block_like = dynamic_cast<IfExpr*>(e.get()) || dynamic_cast<BlockExpr*>(e.get());
        if (match({TokenType::SEMICOLON})) {
            statements.push_back(std::make_unique<ExprStmt>(std::move(e)));
        } else if (block_like) {
            statements.push_back(std::make_unique<ExprStmt>(std::move(e)));
        } else {
            consume(TokenType::SEMICOLON, "Expected ';' after expression.");
        }
    }

    consume(TokenType::RIGHT_BRACE, "Expected '}' after block.");
    return std::make_unique<BlockExpr>(std::move(statements), std::move(tail));
}

// ===== Expressions =====

ExprPtr Parser::expression() {
    return assignment();
}

ExprPtr Parser::assignment() {
    ExprPtr expr = logic_or();

    if (match({TokenType::EQUAL})) {
        Token equals = previous();
        ExprPtr value = assignment();

        if (dynamic_cast<VariableExpr*>(expr.get()) ||
            dynamic_cast<IndexExpr*>(expr.get()) ||
            dynamic_cast<FieldExpr*>(expr.get())) {
            return std::make_unique<BinaryExpr>(std::move(expr), std::move(equals), std::move(value));
        }

        throw error(equals, "Invalid assignment target.");
    }

    return expr;
}

ExprPtr Parser::logic_or() {
    ExprPtr expr = logic_and();

    while (match({TokenType::OR_OR})) {
        Token op = previous();
        ExprPtr right = logic_and();
        expr = std::make_unique<LogicalExpr>(std::move(expr), std::move(op), std::move(right));
    }

    return expr;
}

ExprPtr Parser::logic_and() {
    ExprPtr expr = equality();

    while (match({TokenType::AND_AND})) {
        Token op = previous();
        ExprPtr right = equality();
        expr = std::make_unique<LogicalExpr>(std::move(expr), std::move(op), std::move(right));
    }

    return expr;
}

ExprPtr Parser::equality() {
    ExprPtr expr = comparison();

    while (match({TokenType::EQUAL_EQUAL, TokenType::BANG_EQUAL})) {
        Token op = previous();
        ExprPtr right = comparison();
        expr = std::make_unique<BinaryExpr>(std::move(expr), std::move(op), std::move(right));
    }

    return expr;
}

ExprPtr Parser::comparison() {
    ExprPtr expr = term();

    while (match({TokenType::GREATER, TokenType::GREATER_EQUAL,
                  TokenType::LESS, TokenType::LESS_EQUAL})) {
        Token op = previous();
        ExprPtr right = term();
        expr = std::make_unique<BinaryExpr>(std::move(expr), std::move(op), std::move(right));
    }

    return expr;
}

ExprPtr Parser::term() {
    ExprPtr expr = factor();

    while (match({TokenType::PLUS, TokenType::MINUS})) {
        Token op = previous();
        ExprPtr right = factor();
        expr = std::make_unique<BinaryExpr>(std::move(expr), std::move(op), std::move(right));
    }

    return expr;
}

ExprPtr Parser::factor() {
    ExprPtr expr = unary();

    while (match({TokenType::STAR, TokenType::SLASH, TokenType::PERCENT})) {
        Token op = previous();
        ExprPtr right = unary();
        expr = std::make_unique<BinaryExpr>(std::move(expr), std::move(op), std::move(right));
    }

    return expr;
}

ExprPtr Parser::unary() {
    if (match({TokenType::BANG, TokenType::MINUS})) {
        Token op = previous();
        ExprPtr right = unary();
        return std::make_unique<UnaryExpr>(std::move(op), std::move(right));
    }

    return call();
}

ExprPtr Parser::call() {
    ExprPtr expr = primary();

    while (true) {
        if (match({TokenType::LEFT_PAREN})) {
            Token paren = previous();
            auto args = argument_list();
            expr = std::make_unique<CallExpr>(std::move(expr), std::move(paren), std::move(args));
        } else if (match({TokenType::LEFT_BRACKET})) {
            Token bracket = previous();
            ExprPtr index = expression();
            consume(TokenType::RIGHT_BRACKET, "Expected ']' after index.");
            expr = std::make_unique<IndexExpr>(std::move(expr), std::move(index), std::move(bracket));
        } else if (match({TokenType::DOT})) {
            Token name = consume(TokenType::IDENTIFIER, "Expected field name after '.'.");
            expr = std::make_unique<FieldExpr>(std::move(expr), std::move(name));
        } else {
            break;
        }
    }

    return expr;
}

std::vector<ExprPtr> Parser::argument_list() {
    std::vector<ExprPtr> args;

    if (!check(TokenType::RIGHT_PAREN)) {
        do {
            args.push_back(expression());
        } while (match({TokenType::COMMA}));
    }

    consume(TokenType::RIGHT_PAREN, "Expected ')' after arguments.");
    return args;
}

ExprPtr Parser::primary() {
    if (match({TokenType::NUMBER, TokenType::STRING,
               TokenType::TRUE_, TokenType::FALSE_, TokenType::NIL})) {
        return std::make_unique<LiteralExpr>(previous());
    }

    if (match({TokenType::IDENTIFIER})) {
        return std::make_unique<VariableExpr>(previous());
    }

    if (match({TokenType::LEFT_PAREN})) {
        ExprPtr expr = expression();
        consume(TokenType::RIGHT_PAREN, "Expected ')' after expression.");
        return std::make_unique<GroupingExpr>(std::move(expr));
    }

    if (match({TokenType::LEFT_BRACKET})) {
        Token bracket = previous();
        std::vector<ExprPtr> elements;
        if (!check(TokenType::RIGHT_BRACKET)) {
            do {
                elements.push_back(expression());
            } while (match({TokenType::COMMA}));
        }
        consume(TokenType::RIGHT_BRACKET, "Expected ']' after array elements.");
        return std::make_unique<ArrayExpr>(std::move(bracket), std::move(elements));
    }

    if (check(TokenType::LEFT_BRACE)) {
        if (record_literal_ahead()) {
            Token brace = advance(); // consume '{'
            std::vector<std::pair<Token, ExprPtr>> fields;
            if (!check(TokenType::RIGHT_BRACE)) {
                do {
                    Token key = consume(TokenType::IDENTIFIER, "Expected field name.");
                    consume(TokenType::COLON, "Expected ':' after field name.");
                    ExprPtr val = expression();
                    fields.push_back({std::move(key), std::move(val)});
                } while (match({TokenType::COMMA}));
            }
            consume(TokenType::RIGHT_BRACE, "Expected '}' after record fields.");
            return std::make_unique<RecordExpr>(std::move(brace), std::move(fields));
        }
        advance(); // consume '{'
        return block_expr();
    }

    if (match({TokenType::IF})) {
        return if_expr();
    }

    if (match({TokenType::FN})) {
        return fn_expr();
    }

    throw error(peek(), "Expected expression.");
}

// fn(params) { body }
ExprPtr Parser::fn_expr() {
    Token fn_token = previous();

    consume(TokenType::LEFT_PAREN, "Expected '(' after 'fn'.");
    std::vector<Token> params = parameters();
    consume(TokenType::RIGHT_PAREN, "Expected ')' after parameters.");

    consume(TokenType::LEFT_BRACE, "Expected '{' before function body.");
    std::vector<StmtPtr> body;

    while (!check(TokenType::RIGHT_BRACE) && !is_at_end()) {
        body.push_back(declaration());
    }

    Token right_brace = consume(TokenType::RIGHT_BRACE, "Expected '}' after function body.");

    return std::make_unique<FnExpr>(
        std::move(fn_token),
        std::move(params),
        std::move(body),
        std::move(right_brace)
    );
}

std::vector<Token> Parser::parameters() {
    std::vector<Token> params;

    if (check(TokenType::RIGHT_PAREN)) {
        return params;
    }

    // First parameter
    Token name = consume(TokenType::IDENTIFIER, "Expected parameter name.");
    params.push_back(std::move(name));

    // Additional parameters
    while (match({TokenType::COMMA})) {
        Token param = consume(TokenType::IDENTIFIER, "Expected parameter name after ','.");
        params.push_back(std::move(param));
    }

    return params;
}

} // namespace lira
