#pragma once

#include <memory>
#include <vector>
#include "token.hpp"

namespace lira {

struct ExprVisitor;
struct StmtVisitor;

// Base expression
struct Expr {
    virtual ~Expr() = default;
    virtual void accept(ExprVisitor& v) const = 0;
};

using ExprPtr = std::unique_ptr<Expr>;

// Base statement
struct Stmt {
    virtual ~Stmt() = default;
    virtual void accept(StmtVisitor& v) const = 0;
};

using StmtPtr = std::unique_ptr<Stmt>;

// ===== Expressions =====

// Literal: numbers, strings, true/false, null
struct LiteralExpr : Expr {
    Token value;

    explicit LiteralExpr(Token v) : value(std::move(v)) {}
    void accept(ExprVisitor& v) const override;
};

// Variable reference
struct VariableExpr : Expr {
    Token name;

    explicit VariableExpr(Token n) : name(std::move(n)) {}
    void accept(ExprVisitor& v) const override;
};

// Unary: !expr, -expr
struct UnaryExpr : Expr {
    Token op;
    ExprPtr right;

    UnaryExpr(Token op, ExprPtr right)
        : op(std::move(op)), right(std::move(right)) {}
    void accept(ExprVisitor& v) const override;
};

// Binary: expr op expr ( +, -, *, /, <, ==, etc.)
struct BinaryExpr : Expr {
    ExprPtr left;
    Token op;
    ExprPtr right;

    BinaryExpr(ExprPtr left, Token op, ExprPtr right)
        : left(std::move(left)), op(std::move(op)), right(std::move(right)) {}
    void accept(ExprVisitor& v) const override;
};

// Logical: expr && expr, expr || expr
struct LogicalExpr : Expr {
    ExprPtr left;
    Token op;
    ExprPtr right;

    LogicalExpr(ExprPtr left, Token op, ExprPtr right)
        : left(std::move(left)), op(std::move(op)), right(std::move(right)) {}
    void accept(ExprVisitor& v) const override;
};

// Grouping: (expr)
struct GroupingExpr : Expr {
    ExprPtr expression;

    explicit GroupingExpr(ExprPtr expr)
        : expression(std::move(expr)) {}
    void accept(ExprVisitor& v) const override;
};

// Call: callee(args...)
struct CallExpr : Expr {
    ExprPtr callee;
    Token paren; // closing paren for error reporting
    std::vector<ExprPtr> arguments;

    CallExpr(ExprPtr callee, Token paren, std::vector<ExprPtr> args)
        : callee(std::move(callee)),
          paren(std::move(paren)),
          arguments(std::move(args)) {}
    void accept(ExprVisitor& v) const override;
};

// Array literal: [e1, e2, ...]
struct ArrayExpr : Expr {
    Token bracket;
    std::vector<ExprPtr> elements;

    ArrayExpr(Token bracket, std::vector<ExprPtr> elems)
        : bracket(std::move(bracket)), elements(std::move(elems)) {}
    void accept(ExprVisitor& v) const override;
};

// Index expression: object[index]
struct IndexExpr : Expr {
    ExprPtr object;
    ExprPtr index;
    Token bracket;

    IndexExpr(ExprPtr obj, ExprPtr idx, Token bracket)
        : object(std::move(obj)), index(std::move(idx)), bracket(std::move(bracket)) {}
    void accept(ExprVisitor& v) const override;
};

// Record literal: { key: value, ... }
struct RecordExpr : Expr {
    Token brace;
    std::vector<std::pair<Token, ExprPtr>> fields;

    RecordExpr(Token brace, std::vector<std::pair<Token, ExprPtr>> fields)
        : brace(std::move(brace)), fields(std::move(fields)) {}
    void accept(ExprVisitor& v) const override;
};

// Field access: object.field
struct FieldExpr : Expr {
    ExprPtr object;
    Token name;

    FieldExpr(ExprPtr obj, Token name)
        : object(std::move(obj)), name(std::move(name)) {}
    void accept(ExprVisitor& v) const override;
};

// Block expression: { stmt* tail? }
// Evaluates its statements in a new scope, then yields the value of its
// trailing expression (tail). If there is no trailing expression, yields nil.
struct BlockExpr : Expr {
    std::vector<StmtPtr> statements;
    ExprPtr tail;        // nullable → block yields nil

    BlockExpr(std::vector<StmtPtr> statements, ExprPtr tail)
        : statements(std::move(statements)), tail(std::move(tail)) {}
    void accept(ExprVisitor& v) const override;
};

// If expression: if (cond) then_branch [else else_branch]
// Branches are expressions (usually block expressions). When the condition is
// false and there is no else branch, the value is nil.
struct IfExpr : Expr {
    Token if_token;
    ExprPtr condition;
    ExprPtr then_branch;
    ExprPtr else_branch; // nullable → nil when condition is false

    IfExpr(Token if_token, ExprPtr cond, ExprPtr then_br, ExprPtr else_br)
        : if_token(std::move(if_token)),
          condition(std::move(cond)),
          then_branch(std::move(then_br)),
          else_branch(std::move(else_br)) {}
    void accept(ExprVisitor& v) const override;
};

// Function expression: fn(params) { body }
struct FnExpr : Expr {
    Token fn_token;           // FN keyword
    std::vector<Token> params;
    std::vector<StmtPtr> body;
    Token right_brace;        // for error reporting

    FnExpr(Token fn_token,
           std::vector<Token> params,
           std::vector<StmtPtr> body,
           Token right_brace)
        : fn_token(std::move(fn_token)),
          params(std::move(params)),
          body(std::move(body)),
          right_brace(std::move(right_brace)) {}
    void accept(ExprVisitor& v) const override;
};

// ===== Statements =====

// fn name(params) { body }
struct FnDeclStmt : Stmt {
    Token name;
    std::vector<Token> params;
    std::vector<StmtPtr> body;

    FnDeclStmt(Token name, std::vector<Token> params, std::vector<StmtPtr> body)
        : name(std::move(name)),
          params(std::move(params)),
          body(std::move(body)) {}
    void accept(StmtVisitor& v) const override;
};

// return expr?;
struct ReturnStmt : Stmt {
    Token keyword;
    ExprPtr value; // nullable

    ReturnStmt(Token keyword, ExprPtr value)
        : keyword(std::move(keyword)), value(std::move(value)) {}
    void accept(StmtVisitor& v) const override;
};

// let name = initializer;  (is_mutable distinguishes 'let' from 'var')
struct LetStmt : Stmt {
    Token name;
    ExprPtr initializer;
    bool is_mutable;

    LetStmt(Token name, ExprPtr init, bool is_mutable = false)
        : name(std::move(name)), initializer(std::move(init)), is_mutable(is_mutable) {}
    void accept(StmtVisitor& v) const override;
};

// while (condition) body   (body is a block expression, executed for effect)
struct WhileStmt : Stmt {
    Token while_token;
    ExprPtr condition;
    ExprPtr body;

    WhileStmt(Token while_token, ExprPtr cond, ExprPtr body)
        : while_token(std::move(while_token)),
          condition(std::move(cond)),
          body(std::move(body)) {}
    void accept(StmtVisitor& v) const override;
};

// for (init; condition; update) body   (body is a block expression)
struct ForStmt : Stmt {
    Token for_token;
    StmtPtr init;       // always a LetStmt (scoped to the loop)
    ExprPtr condition;
    ExprPtr update;
    ExprPtr body;

    ForStmt(Token ft, StmtPtr init, ExprPtr cond, ExprPtr upd, ExprPtr body)
        : for_token(std::move(ft)), init(std::move(init)),
          condition(std::move(cond)), update(std::move(upd)), body(std::move(body)) {}
    void accept(StmtVisitor& v) const override;
};

// break;
struct BreakStmt : Stmt {
    Token keyword;
    explicit BreakStmt(Token kw) : keyword(std::move(kw)) {}
    void accept(StmtVisitor& v) const override;
};

// continue;
struct ContinueStmt : Stmt {
    Token keyword;
    explicit ContinueStmt(Token kw) : keyword(std::move(kw)) {}
    void accept(StmtVisitor& v) const override;
};

// expression;
struct ExprStmt : Stmt {
    ExprPtr expression;

    explicit ExprStmt(ExprPtr expr)
        : expression(std::move(expr)) {}
    void accept(StmtVisitor& v) const override;
};

// ===== Visitors =====

struct ExprVisitor {
    virtual ~ExprVisitor() = default;

    virtual void visit_literal_expr(const LiteralExpr&) = 0;
    virtual void visit_variable_expr(const VariableExpr&) = 0;
    virtual void visit_unary_expr(const UnaryExpr&) = 0;
    virtual void visit_binary_expr(const BinaryExpr&) = 0;
    virtual void visit_logical_expr(const LogicalExpr&) = 0;
    virtual void visit_grouping_expr(const GroupingExpr&) = 0;
    virtual void visit_call_expr(const CallExpr&) = 0;
    virtual void visit_fn_expr(const FnExpr&) = 0;
    virtual void visit_block_expr(const BlockExpr&) = 0;
    virtual void visit_if_expr(const IfExpr&) = 0;
    virtual void visit_array_expr(const ArrayExpr&) = 0;
    virtual void visit_index_expr(const IndexExpr&) = 0;
    virtual void visit_record_expr(const RecordExpr&) = 0;
    virtual void visit_field_expr(const FieldExpr&) = 0;
};

struct StmtVisitor {
    virtual ~StmtVisitor() = default;

    virtual void visit_fn_decl_stmt(const FnDeclStmt&) = 0;
    virtual void visit_return_stmt(const ReturnStmt&) = 0;
    virtual void visit_let_stmt(const LetStmt&) = 0;
    virtual void visit_while_stmt(const WhileStmt&) = 0;
    virtual void visit_for_stmt(const ForStmt&) = 0;
    virtual void visit_break_stmt(const BreakStmt&) = 0;
    virtual void visit_continue_stmt(const ContinueStmt&) = 0;
    virtual void visit_expr_stmt(const ExprStmt&) = 0;
};

// ===== Inline accept implementations =====

inline void LiteralExpr::accept(ExprVisitor& v) const { v.visit_literal_expr(*this); }
inline void VariableExpr::accept(ExprVisitor& v) const { v.visit_variable_expr(*this); }
inline void UnaryExpr::accept(ExprVisitor& v) const { v.visit_unary_expr(*this); }
inline void BinaryExpr::accept(ExprVisitor& v) const { v.visit_binary_expr(*this); }
inline void LogicalExpr::accept(ExprVisitor& v) const { v.visit_logical_expr(*this); }
inline void GroupingExpr::accept(ExprVisitor& v) const { v.visit_grouping_expr(*this); }
inline void CallExpr::accept(ExprVisitor& v) const { v.visit_call_expr(*this); }
inline void FnExpr::accept(ExprVisitor& v) const { v.visit_fn_expr(*this); }
inline void BlockExpr::accept(ExprVisitor& v) const { v.visit_block_expr(*this); }
inline void IfExpr::accept(ExprVisitor& v) const { v.visit_if_expr(*this); }
inline void ArrayExpr::accept(ExprVisitor& v) const { v.visit_array_expr(*this); }
inline void IndexExpr::accept(ExprVisitor& v) const { v.visit_index_expr(*this); }
inline void RecordExpr::accept(ExprVisitor& v) const { v.visit_record_expr(*this); }
inline void FieldExpr::accept(ExprVisitor& v) const { v.visit_field_expr(*this); }

inline void FnDeclStmt::accept(StmtVisitor& v) const { v.visit_fn_decl_stmt(*this); }
inline void ReturnStmt::accept(StmtVisitor& v) const { v.visit_return_stmt(*this); }
inline void LetStmt::accept(StmtVisitor& v) const { v.visit_let_stmt(*this); }
inline void WhileStmt::accept(StmtVisitor& v) const { v.visit_while_stmt(*this); }
inline void ForStmt::accept(StmtVisitor& v) const { v.visit_for_stmt(*this); }
inline void BreakStmt::accept(StmtVisitor& v) const { v.visit_break_stmt(*this); }
inline void ContinueStmt::accept(StmtVisitor& v) const { v.visit_continue_stmt(*this); }
inline void ExprStmt::accept(StmtVisitor& v) const { v.visit_expr_stmt(*this); }

} // namespace lira
