#pragma once

#include <vector>
#include <memory>
#include <cstdint>
#include "ast.hpp"
#include "chunk.hpp"
#include "opcode.hpp"
#include "value.hpp"

namespace lira {

// Description of a single upvalue in a function.
struct UpvalueDesc {
    uint8_t index;          // index of the captured variable
    bool isLocal;           // true: from enclosing function's locals; false: from enclosing function's upvalues
    bool isMutable = false; // mutability of the original binding, carried through the capture chain
};

// A compiled function/block prototype.
struct Function {
    Chunk chunk;
    int arity = 0;
    std::vector<UpvalueDesc> upvalues; // metadata for closures
};

// The compiler lowers AST -> a set of function prototypes.
// functions[0] is the "main" script function.
class Compiler {
public:
    Compiler() = default;

    // Compile a whole program (sequence of statements).
    // Returns a vector of functions; functions[0] is the top-level.
    std::vector<Function> compile(const std::vector<StmtPtr>& statements);

private:
    struct Local {
        Token name;
        int depth;        // scope depth
        bool isCaptured;  // whether this local is captured by any inner function
        bool isMutable;   // 'var' binding (true) vs 'let' binding (false)
        int slot;         // absolute stack slot relative to the frame base
    };

    struct FunctionContext {
        Chunk chunk;
        int arity = 0;

        std::vector<Local> locals;
        std::vector<UpvalueDesc> upvalues;

        int scopeDepth = 0;
        int enclosing = -1; // index into functions_ of enclosing function, or -1 for top-level

        // Number of values currently live on the operand stack above the frame
        // base (locals + pending temporaries). Used to assign correct slots to
        // locals declared mid-expression (e.g. inside a block expression).
        int stack_height = 0;
    };

    // Tracks the enclosing loop for break/continue.
    struct LoopContext {
        int loop_start;                  // bytecode position of the condition check
        bool has_update;                 // true for 'for' loops
        int body_height;                 // stack_height when the body starts
        std::size_t body_locals;         // locals.size() when the body starts
        std::vector<int> break_jumps;    // forward-jump indices to patch at loop exit
        std::vector<int> continue_jumps; // forward-jump indices to patch at update step
    };

    std::vector<FunctionContext> functions_;
    int current_ = 0; // index into functions_

    std::vector<LoopContext> loop_stack_;

    FunctionContext& current_func() { return functions_[current_]; }
    const FunctionContext& current_func() const { return functions_[current_]; }

    // Emission helpers
    void emit(OpCode op, int line);
    void emit_u8(uint8_t value, int line);
    void emit_u16(int value, int line);          // big-endian, throws if > 0xFFFF
    int  make_constant(const Value& v);          // add to pool, checked against the u16 limit
    int  emit_constant(const Value& v, int line);

    // Emits CLOSE_UPVALUES for locals[from..] if any of them were captured by
    // a closure. Must run before those slots are popped or overwritten.
    void close_captured_locals(std::size_t from, int line);
    // Unwinds the stack to the loop body's entry state (break/continue).
    void unwind_to_loop_body(const LoopContext& ctx, int line);

    // Jump helpers — all jumps use a 16-bit big-endian offset operand.
    // emit_jump writes the opcode + two placeholder bytes and returns the
    // index of the first placeholder so patch_jump can fill it in later.
    int  emit_jump(OpCode op, int line);
    void patch_jump(int placeholder_index);
    // emit_loop writes a backward jump to loop_start (the bytecode index of
    // the first instruction of the loop condition).
    void emit_loop(int loop_start, int line);

    // High-level compilation
    void compile_stmt(const Stmt* stmt);
    void compile_expr(const Expr* expr);

    // Statements
    void compile_fn_decl(const FnDeclStmt* stmt);
    void compile_let(const LetStmt* stmt);
    void compile_return(const ReturnStmt* stmt);
    void compile_while(const WhileStmt* stmt);
    void compile_for(const ForStmt* stmt);
    void compile_break(const BreakStmt* stmt);
    void compile_continue(const ContinueStmt* stmt);
    void compile_expr_stmt(const ExprStmt* stmt);

    // Expressions
    void compile_literal(const LiteralExpr* expr);
    void compile_variable(const VariableExpr* expr);
    void compile_unary(const UnaryExpr* expr);
    void compile_binary(const BinaryExpr* expr);
    void compile_logical(const LogicalExpr* expr);
    void compile_grouping(const GroupingExpr* expr);
    void compile_call(const CallExpr* expr);
    void compile_fn_expr(const FnExpr* expr);
    void compile_block_expr(const BlockExpr* expr);
    void compile_if_expr(const IfExpr* expr);
    // Compiles a block expression purely for its side effects, leaving nothing
    // on the stack (used for loop bodies).
    void compile_block_as_statement(const BlockExpr* expr);
    // Loop bodies are always block expressions; compiles one for effect.
    void compile_loop_body(const Expr* body);
    void compile_array_expr(const ArrayExpr* expr);
    void compile_index_expr(const IndexExpr* expr);
    void compile_record_expr(const RecordExpr* expr);
    void compile_field_expr(const FieldExpr* expr);

    // Function compilation helper
    int compile_function(const std::vector<Token>& params,
                        const std::vector<StmtPtr>& body,
                        int line);

    // Locals / upvalues
    // Returns the index into FunctionContext::locals (NOT the stack slot), or -1.
    int resolve_local(int funcIndex, const Token& name) const;
    int resolve_upvalue(int funcIndex, const Token& name);
    int add_upvalue(FunctionContext& fn, uint8_t index, bool isLocal, bool isMutable);
    void add_local(const Token& name, bool isMutable, int slot);
};

} // namespace lira
