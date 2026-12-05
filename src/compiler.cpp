#include "compiler.hpp"
#include <stdexcept>
#include <cstdlib> // strtod

namespace lira {

std::vector<Function> Compiler::compile(const std::vector<StmtPtr>& statements) {
    // Initialize with a single "main" function context.
    functions_.clear();
    FunctionContext mainCtx;
    mainCtx.arity = 0;
    mainCtx.scopeDepth = 0;
    mainCtx.enclosing = -1;
    functions_.push_back(std::move(mainCtx));
    current_ = 0;

    // Compile all top-level statements.
    for (const auto& stmt : statements) {
        compile_stmt(stmt.get());
    }

    // Ensure each function ends with RETURN.
    for (auto& fctx : functions_) {
        if (fctx.chunk.code.empty() ||
            static_cast<OpCode>(fctx.chunk.code.back()) != OpCode::RETURN) {
            fctx.chunk.write(static_cast<uint8_t>(OpCode::RETURN), 0);
        }
    }

    // Move FunctionContext into public Function type.
    std::vector<Function> out;
    out.reserve(functions_.size());
    for (auto& fctx : functions_) {
        Function fn;
        fn.chunk = std::move(fctx.chunk);
        fn.arity = fctx.arity;
        fn.upvalues = std::move(fctx.upvalues);
        out.push_back(std::move(fn));
    }
    return out;
}

// ===== Emission helpers =====

void Compiler::emit(OpCode op, int line) {
    current_func().chunk.write(static_cast<uint8_t>(op), line);
}

void Compiler::emit_u8(uint8_t byte, int line) {
    current_func().chunk.write(byte, line);
}

int Compiler::emit_jump(OpCode op, int line) {
    emit(op, line);
    emit_u8(0xFF, line); // high byte placeholder
    emit_u8(0xFF, line); // low byte placeholder
    return static_cast<int>(current_func().chunk.code.size()) - 2;
}

void Compiler::patch_jump(int idx) {
    int jump = static_cast<int>(current_func().chunk.code.size()) - idx - 2;
    if (jump < 0 || jump > 0xFFFF) {
        throw std::runtime_error("Jump distance out of 16-bit range.");
    }
    current_func().chunk.code[idx]     = (jump >> 8) & 0xFF;
    current_func().chunk.code[idx + 1] = jump & 0xFF;
}

void Compiler::emit_loop(int loop_start, int line) {
    emit(OpCode::LOOP, line);
    // +2 for the two operand bytes we're about to emit
    int offset = static_cast<int>(current_func().chunk.code.size()) - loop_start + 2;
    if (offset > 0xFFFF) throw std::runtime_error("Loop body too large.");
    emit_u8((offset >> 8) & 0xFF, line);
    emit_u8(offset & 0xFF, line);
}

void Compiler::emit_u16(int value, int line) {
    if (value < 0 || value > 0xFFFF)
        throw std::runtime_error("Operand out of 16-bit range.");
    emit_u8(static_cast<uint8_t>((value >> 8) & 0xFF), line);
    emit_u8(static_cast<uint8_t>(value & 0xFF), line);
}

int Compiler::make_constant(const Value& v) {
    int index = current_func().chunk.add_constant(v);
    if (index > 0xFFFF)
        throw std::runtime_error("Too many constants in one function (limit 65536).");
    return index;
}

int Compiler::emit_constant(const Value& v, int line) {
    int index = make_constant(v);
    emit(OpCode::CONSTANT, line);
    emit_u16(index, line);
    return index;
}

void Compiler::close_captured_locals(std::size_t from, int line) {
    const auto& locals = current_func().locals;
    for (std::size_t i = from; i < locals.size(); ++i) {
        if (locals[i].isCaptured) {
            // Slots grow with declaration order, so locals[from] is the lowest.
            emit(OpCode::CLOSE_UPVALUES, line);
            emit_u8(static_cast<uint8_t>(locals[from].slot), line);
            return;
        }
    }
}

void Compiler::unwind_to_loop_body(const LoopContext& ctx, int line) {
    // Only emits code; compile-time locals/stack_height are left alone because
    // whatever follows a break/continue in the same block is still compiled.
    close_captured_locals(ctx.body_locals, line);
    for (int i = current_func().stack_height; i > ctx.body_height; --i)
        emit(OpCode::POP, line);
}

// ===== Locals / Upvalues =====

int Compiler::resolve_local(int funcIndex, const Token& name) const {
    const auto& locals = functions_[funcIndex].locals;
    for (int i = static_cast<int>(locals.size()) - 1; i >= 0; --i) {
        if (locals[i].name.lexeme == name.lexeme) {
            return i;
        }
    }
    return -1;
}

int Compiler::add_upvalue(FunctionContext& fn, uint8_t index, bool isLocal, bool isMutable) {
    // If already have this upvalue, reuse its index.
    for (int i = 0; i < static_cast<int>(fn.upvalues.size()); ++i) {
        const auto& uv = fn.upvalues[i];
        if (uv.index == index && uv.isLocal == isLocal) {
            return i;
        }
    }

    if (fn.upvalues.size() >= 256)
        throw std::runtime_error("Too many captured variables in one function (limit 256).");
    fn.upvalues.push_back(UpvalueDesc{index, isLocal, isMutable});
    return static_cast<int>(fn.upvalues.size()) - 1;
}

int Compiler::resolve_upvalue(int funcIndex, const Token& name) {
    const int enclosing = functions_[funcIndex].enclosing;
    if (enclosing == -1) {
        return -1; // no enclosing function
    }

    // First, try to resolve as a local in the enclosing function.
    int localIndex = resolve_local(enclosing, name);
    if (localIndex != -1) {
        Local& local = functions_[enclosing].locals[localIndex];
        local.isCaptured = true;
        // The VM captures by stack slot, not by position in the locals list.
        return add_upvalue(functions_[funcIndex],
                           static_cast<uint8_t>(local.slot),
                           /*isLocal*/true, local.isMutable);
    }

    // Then, try to resolve as an upvalue in the enclosing function.
    int upIndex = resolve_upvalue(enclosing, name);
    if (upIndex != -1) {
        bool mut = functions_[enclosing].upvalues[upIndex].isMutable;
        return add_upvalue(functions_[funcIndex],
                           static_cast<uint8_t>(upIndex),
                           /*isLocal*/false, mut);
    }

    return -1; // not found
}

void Compiler::add_local(const Token& name, bool isMutable, int slot) {
    // Slots are addressed with a 1-byte operand (LOAD_LOCAL/SET_LOCAL/upvalues).
    if (slot > 0xFF)
        throw std::runtime_error("Too many local variables in one function (limit 256).");
    Local local{name, current_func().scopeDepth, false, isMutable, slot};
    current_func().locals.push_back(std::move(local));
}

// ===== Statement compilation =====

void Compiler::compile_stmt(const Stmt* stmt) {
    if (auto s = dynamic_cast<const FnDeclStmt*>(stmt)) {
        compile_fn_decl(s);
    } else if (auto s = dynamic_cast<const LetStmt*>(stmt)) {
        compile_let(s);
    } else if (auto s = dynamic_cast<const ReturnStmt*>(stmt)) {
        compile_return(s);
    } else if (auto s = dynamic_cast<const WhileStmt*>(stmt)) {
        compile_while(s);
    } else if (auto s = dynamic_cast<const ForStmt*>(stmt)) {
        compile_for(s);
    } else if (auto s = dynamic_cast<const BreakStmt*>(stmt)) {
        compile_break(s);
    } else if (auto s = dynamic_cast<const ContinueStmt*>(stmt)) {
        compile_continue(s);
    } else if (auto s = dynamic_cast<const ExprStmt*>(stmt)) {
        compile_expr_stmt(s);
    } else {
        throw std::runtime_error("Unknown statement type in compiler.");
    }
}

void Compiler::compile_let(const LetStmt* stmt) {
    // The initializer's value will occupy the next free stack slot.
    int slot = current_func().stack_height;
    compile_expr(stmt->initializer.get());

    // Allocate a local slot in the current function. 'let' bindings are
    // immutable; 'var' bindings may be reassigned.
    add_local(stmt->name, stmt->is_mutable, slot);
    // The value stays on the stack at [base + slot].
}

void Compiler::compile_expr_stmt(const ExprStmt* stmt) {
    compile_expr(stmt->expression.get());   // leaves value on top (stack_height += 1)
    if (current_func().scopeDepth > 0) {
        emit(OpCode::POP, 0);
        current_func().stack_height -= 1;
    } else {
        // At depth 0 the result stays on the stack so the VM can return the
        // program's last evaluated value.  Record it as an anonymous local so
        // that the slots of subsequent declarations stay correct.
        Token anon{TokenType::NIL, "", 0, 0};
        add_local(anon, /*isMutable*/false, current_func().stack_height - 1);
    }
}

void Compiler::compile_fn_decl(const FnDeclStmt* stmt) {
    // Declare the local BEFORE compiling the body so the body can capture
    // this name as an upvalue, enabling direct recursion. Function bindings
    // are immutable — you cannot reassign a declared function's name. The
    // closure value will land in the next free slot.
    int slot = current_func().stack_height;
    add_local(stmt->name, /*isMutable*/false, slot);

    int fnIndex = compile_function(stmt->params, stmt->body, stmt->name.line);

    // MAKE_CLOSURE pushes the closure value onto the stack, filling the slot
    // that add_local reserved above.
    emit(OpCode::MAKE_CLOSURE, stmt->name.line);
    emit_u16(fnIndex, stmt->name.line);
    current_func().stack_height += 1;
}

void Compiler::compile_return(const ReturnStmt* stmt) {
    int entry = current_func().stack_height;
    if (stmt->value) {
        compile_expr(stmt->value.get());
    } else {
        // return with no value pushes nil
        emit_constant(std::monostate{}, stmt->keyword.line);
        current_func().stack_height += 1;
    }
    emit(OpCode::RETURN, stmt->keyword.line);
    // The value is consumed by RETURN; restore height for any (dead) code after.
    current_func().stack_height = entry;
}

// A block expression evaluates its statements in a new scope and leaves the
// value of its trailing expression (or nil) on the stack — net stack effect +1.
void Compiler::compile_block_expr(const BlockExpr* expr) {
    current_func().scopeDepth++;
    size_t locals_before = current_func().locals.size();

    for (const auto& s : expr->statements) {
        compile_stmt(s.get());
    }

    // Produce the block's value on top of the stack.
    if (expr->tail) {
        compile_expr(expr->tail.get());
    } else {
        emit_constant(std::monostate{}, 0); // empty / statement-terminated block → nil
        current_func().stack_height += 1;
    }

    // Discard block-scoped locals while keeping the result on top. The locals
    // occupy k contiguous slots just below the result; copy the result down into
    // the first of them, then pop the k slots above it.
    int k = static_cast<int>(current_func().locals.size() - locals_before);
    if (k > 0) {
        // Close captured locals first: SET_LOCAL below overwrites the first slot.
        close_captured_locals(locals_before, 0);
        int first_slot = current_func().locals[locals_before].slot;
        emit(OpCode::SET_LOCAL, 0);
        emit_u8(static_cast<uint8_t>(first_slot), 0);
        for (int i = 0; i < k; ++i) emit(OpCode::POP, 0);
        for (int i = 0; i < k; ++i) current_func().locals.pop_back();
    }

    // Net effect is +1; compile_expr's dispatcher snaps stack_height afterwards.
    current_func().scopeDepth--;
}

// Compiles a block expression for its side effects only, leaving nothing on the
// stack (net effect 0). Used for loop bodies.
void Compiler::compile_block_as_statement(const BlockExpr* expr) {
    int entry_height = current_func().stack_height;
    current_func().scopeDepth++;
    size_t locals_before = current_func().locals.size();

    for (const auto& s : expr->statements) {
        compile_stmt(s.get());
    }
    if (expr->tail) {
        compile_expr(expr->tail.get());
        emit(OpCode::POP, 0); // discard the trailing value
    }

    close_captured_locals(locals_before, 0);
    int k = static_cast<int>(current_func().locals.size() - locals_before);
    for (int i = 0; i < k; ++i) {
        current_func().locals.pop_back();
        emit(OpCode::POP, 0);
    }

    // This helper bypasses the compile_expr dispatcher, so restore height here.
    current_func().stack_height = entry_height;
    current_func().scopeDepth--;
}

void Compiler::compile_loop_body(const Expr* body) {
    const auto* block = dynamic_cast<const BlockExpr*>(body);
    if (!block) throw std::runtime_error("Loop body must be a block.");
    compile_block_as_statement(block);
}

// An if expression leaves the value of the taken branch on the stack (or nil
// when the condition is false and there is no else branch) — net effect +1.
void Compiler::compile_if_expr(const IfExpr* expr) {
    int line = expr->if_token.line;
    int height = current_func().stack_height;    // height before the condition

    compile_expr(expr->condition.get());         // height + 1

    int then_jump = emit_jump(OpCode::JUMP_IF_FALSE, line);
    emit(OpCode::POP, line);                      // pop truthy condition
    current_func().stack_height = height;         // branch runs at the base height
    compile_expr(expr->then_branch.get());        // leaves the then-value (height + 1)

    int else_jump = emit_jump(OpCode::JUMP, line);

    patch_jump(then_jump);
    emit(OpCode::POP, line);                       // pop falsy condition
    current_func().stack_height = height;          // else branch also at base height
    if (expr->else_branch) {
        compile_expr(expr->else_branch.get());     // leaves the else-value
    } else {
        emit_constant(std::monostate{}, line);     // no else → nil
    }

    patch_jump(else_jump);
}

void Compiler::compile_while(const WhileStmt* stmt) {
    int line = stmt->while_token.line;
    int height = current_func().stack_height;  // loop is net 0

    int loop_start = static_cast<int>(current_func().chunk.code.size());

    compile_expr(stmt->condition.get());        // height + 1
    int exit_jump = emit_jump(OpCode::JUMP_IF_FALSE, line);
    emit(OpCode::POP, line);                     // pop condition (true path)
    current_func().stack_height = height;        // body runs at the base height

    loop_stack_.push_back({loop_start, /*has_update*/false, height,
                           current_func().locals.size(), {}, {}});
    compile_loop_body(stmt->body.get());
    LoopContext ctx = loop_stack_.back();
    loop_stack_.pop_back();

    emit_loop(loop_start, line);

    patch_jump(exit_jump);
    emit(OpCode::POP, line);                      // pop condition (exit path)
    current_func().stack_height = height;

    for (int idx : ctx.break_jumps) patch_jump(idx);
}

void Compiler::compile_for(const ForStmt* stmt) {
    int line = stmt->for_token.line;
    int outer_height = current_func().stack_height;

    // Open a scope for the init variable (a 'var' that lives across iterations).
    current_func().scopeDepth++;
    std::size_t locals_before = current_func().locals.size();
    compile_stmt(stmt->init.get());              // outer_height + 1 (the loop var)
    int body_height = current_func().stack_height;

    int loop_start = static_cast<int>(current_func().chunk.code.size());

    compile_expr(stmt->condition.get());         // body_height + 1
    int exit_jump = emit_jump(OpCode::JUMP_IF_FALSE, line);
    emit(OpCode::POP, line);                      // pop condition (true path)
    current_func().stack_height = body_height;

    loop_stack_.push_back({loop_start, /*has_update*/true, body_height,
                           current_func().locals.size(), {}, {}});
    compile_loop_body(stmt->body.get());
    LoopContext ctx = loop_stack_.back();
    loop_stack_.pop_back();

    // Patch continue jumps to the update step.
    for (int idx : ctx.continue_jumps) patch_jump(idx);

    compile_expr(stmt->update.get());            // body_height + 1
    emit(OpCode::POP, line);                      // discard update result
    current_func().stack_height = body_height;

    emit_loop(loop_start, line);

    patch_jump(exit_jump);
    emit(OpCode::POP, line);                      // pop condition (exit path)
    current_func().stack_height = body_height;

    for (int idx : ctx.break_jumps) patch_jump(idx);

    // Close scope: pop the init local. The loop variable is shared by every
    // iteration, so closures capturing it all see its final value.
    close_captured_locals(locals_before, line);
    while (!current_func().locals.empty() &&
           current_func().locals.back().depth >= current_func().scopeDepth) {
        current_func().locals.pop_back();
        emit(OpCode::POP, line);
    }
    current_func().stack_height = outer_height;
    current_func().scopeDepth--;
}

void Compiler::compile_break(const BreakStmt* stmt) {
    if (loop_stack_.empty())
        throw std::runtime_error("'break' outside of loop.");
    // Drop body locals and temporaries; the loop exit expects the stack as it
    // was when the body started.
    unwind_to_loop_body(loop_stack_.back(), stmt->keyword.line);
    int idx = emit_jump(OpCode::JUMP, stmt->keyword.line);
    loop_stack_.back().break_jumps.push_back(idx);
}

void Compiler::compile_continue(const ContinueStmt* stmt) {
    if (loop_stack_.empty())
        throw std::runtime_error("'continue' outside of loop.");
    LoopContext& ctx = loop_stack_.back();
    unwind_to_loop_body(ctx, stmt->keyword.line);
    if (ctx.has_update) {
        // Jump forward to the update step (patched by compile_for).
        int idx = emit_jump(OpCode::JUMP, stmt->keyword.line);
        ctx.continue_jumps.push_back(idx);
    } else {
        // Jump backward to the condition (while loop).
        emit_loop(ctx.loop_start, stmt->keyword.line);
    }
}

// ===== Expression compilation =====

void Compiler::compile_expr(const Expr* expr) {
    // Invariant: every expression has a net stack effect of +1. We enforce it
    // here by snapping stack_height to entry+1 afterwards, which keeps local
    // slot assignment correct regardless of any internal branching/pops.
    const int entry_height = current_func().stack_height;

    if (auto e = dynamic_cast<const LiteralExpr*>(expr)) {
        compile_literal(e);
    } else if (auto e = dynamic_cast<const VariableExpr*>(expr)) {
        compile_variable(e);
    } else if (auto e = dynamic_cast<const UnaryExpr*>(expr)) {
        compile_unary(e);
    } else if (auto e = dynamic_cast<const BinaryExpr*>(expr)) {
        compile_binary(e);
    } else if (auto e = dynamic_cast<const LogicalExpr*>(expr)) {
        compile_logical(e);
    } else if (auto e = dynamic_cast<const GroupingExpr*>(expr)) {
        compile_grouping(e);
    } else if (auto e = dynamic_cast<const CallExpr*>(expr)) {
        compile_call(e);
    } else if (auto e = dynamic_cast<const FnExpr*>(expr)) {
        compile_fn_expr(e);
    } else if (auto e = dynamic_cast<const BlockExpr*>(expr)) {
        compile_block_expr(e);
    } else if (auto e = dynamic_cast<const IfExpr*>(expr)) {
        compile_if_expr(e);
    } else if (auto e = dynamic_cast<const ArrayExpr*>(expr)) {
        compile_array_expr(e);
    } else if (auto e = dynamic_cast<const IndexExpr*>(expr)) {
        compile_index_expr(e);
    } else if (auto e = dynamic_cast<const RecordExpr*>(expr)) {
        compile_record_expr(e);
    } else if (auto e = dynamic_cast<const FieldExpr*>(expr)) {
        compile_field_expr(e);
    } else {
        throw std::runtime_error("Unknown expression type in compiler.");
    }

    current_func().stack_height = entry_height + 1;
}

void Compiler::compile_literal(const LiteralExpr* expr) {
    const Token& tok = expr->value;
    Value v;

    switch (tok.type) {
        case TokenType::NUMBER: {
            char* end = nullptr;
            double d = std::strtod(tok.lexeme.c_str(), &end);
            v = d;
            break;
        }
        case TokenType::STRING:
            v = tok.lexeme;
            break;
        case TokenType::TRUE_:
            v = true;
            break;
        case TokenType::FALSE_:
            v = false;
            break;
        case TokenType::NIL:
            v = std::monostate{};
            break;
        default:
            v = std::monostate{};
            break;
    }

    emit_constant(v, /*line*/0);
}

void Compiler::compile_variable(const VariableExpr* expr) {
    // Try local first.
    int local = resolve_local(current_, expr->name);
    if (local >= 0) {
        emit(OpCode::LOAD_LOCAL, /*line*/0);
        emit_u8(static_cast<uint8_t>(current_func().locals[local].slot), /*line*/0);
        return;
    }

    // Try upvalue.
    int upIndex = resolve_upvalue(current_, expr->name);
    if (upIndex >= 0) {
        emit(OpCode::LOAD_UPVALUE, /*line*/0);
        emit_u8(static_cast<uint8_t>(upIndex), /*line*/0);
        return;
    }

    // Fall through to global lookup at runtime.
    int nameIdx = make_constant(Value{std::string(expr->name.lexeme)});
    emit(OpCode::LOAD_GLOBAL, /*line*/0);
    emit_u16(nameIdx, /*line*/0);
}

void Compiler::compile_unary(const UnaryExpr* expr) {
    compile_expr(expr->right.get());

    switch (expr->op.type) {
        case TokenType::BANG:
            emit(OpCode::NOT, /*line*/0);
            break;
        case TokenType::MINUS:
            emit(OpCode::NEGATE, /*line*/0);
            break;
        default:
            throw std::runtime_error("Unsupported unary operator.");
    }
}

void Compiler::compile_binary(const BinaryExpr* expr) {
    if (expr->op.type == TokenType::EQUAL) {
        compile_expr(expr->right.get());  // value stays on stack as the expression result

        if (auto var = dynamic_cast<const VariableExpr*>(expr->left.get())) {
            int local = resolve_local(current_, var->name);
            if (local >= 0) {
                const Local& l = current_func().locals[local];
                if (!l.isMutable)
                    throw std::runtime_error(
                        "Cannot reassign immutable binding '" +
                        std::string(var->name.lexeme) + "'. Declare it with 'var' to allow reassignment.");
                emit(OpCode::SET_LOCAL, expr->op.line);
                emit_u8(static_cast<uint8_t>(l.slot), expr->op.line);
                return;
            }
            int up = resolve_upvalue(current_, var->name);
            if (up >= 0) {
                if (!current_func().upvalues[up].isMutable)
                    throw std::runtime_error(
                        "Cannot reassign immutable binding '" +
                        std::string(var->name.lexeme) + "'. Declare it with 'var' to allow reassignment.");
                emit(OpCode::SET_UPVALUE, expr->op.line);
                emit_u8(static_cast<uint8_t>(up), expr->op.line);
                return;
            }
            // No local/upvalue resolves: the only globals are immutable native
            // bindings, so any assignment here is to an undefined or immutable name.
            throw std::runtime_error(
                "Cannot assign to '" + std::string(var->name.lexeme) +
                "': undefined or immutable binding.");
        }

        if (auto idx = dynamic_cast<const IndexExpr*>(expr->left.get())) {
            // stack: [value], then push object + index for INDEX_SET
            compile_expr(idx->object.get());
            compile_expr(idx->index.get());
            emit(OpCode::INDEX_SET, expr->op.line);
            return;
        }

        if (auto fld = dynamic_cast<const FieldExpr*>(expr->left.get())) {
            // stack: [value], then push object for FIELD_SET
            compile_expr(fld->object.get());
            int nameIdx = make_constant(Value{std::string(fld->name.lexeme)});
            emit(OpCode::FIELD_SET, expr->op.line);
            emit_u16(nameIdx, expr->op.line);
            return;
        }

        throw std::runtime_error("Invalid assignment target.");
    }

    compile_expr(expr->left.get());
    compile_expr(expr->right.get());

    switch (expr->op.type) {
        case TokenType::PLUS:          emit(OpCode::ADD, /*line*/0); break;
        case TokenType::MINUS:         emit(OpCode::SUB, /*line*/0); break;
        case TokenType::STAR:          emit(OpCode::MUL, /*line*/0); break;
        case TokenType::SLASH:         emit(OpCode::DIV, /*line*/0); break;
        case TokenType::PERCENT:       emit(OpCode::MOD, /*line*/0); break;
        case TokenType::EQUAL_EQUAL:   emit(OpCode::EQUAL, /*line*/0); break;
        case TokenType::BANG_EQUAL:    emit(OpCode::NOT_EQUAL, /*line*/0); break;
        case TokenType::GREATER:       emit(OpCode::GREATER, /*line*/0); break;
        case TokenType::GREATER_EQUAL: emit(OpCode::GREATER_EQUAL, /*line*/0); break;
        case TokenType::LESS:          emit(OpCode::LESS, /*line*/0); break;
        case TokenType::LESS_EQUAL:    emit(OpCode::LESS_EQUAL, /*line*/0); break;
        default:
            throw std::runtime_error("Unsupported binary operator.");
    }
}

void Compiler::compile_logical(const LogicalExpr* expr) {
    int line = expr->op.line;
    int height = current_func().stack_height;
    compile_expr(expr->left.get());       // height + 1

    if (expr->op.type == TokenType::AND_AND) {
        // Short-circuit: if left is falsy it stays on the stack as the result.
        int end_jump = emit_jump(OpCode::JUMP_IF_FALSE, line);
        emit(OpCode::POP, line);          // discard truthy left; right becomes result
        current_func().stack_height = height;
        compile_expr(expr->right.get());
        patch_jump(end_jump);
    } else {
        // OR: if left is truthy it stays on the stack as the result.
        int else_jump = emit_jump(OpCode::JUMP_IF_FALSE, line); // left is false → try right
        int end_jump  = emit_jump(OpCode::JUMP, line);           // left is true  → skip right
        patch_jump(else_jump);
        emit(OpCode::POP, line);          // discard falsy left; right becomes result
        current_func().stack_height = height;
        compile_expr(expr->right.get());
        patch_jump(end_jump);
    }
}

void Compiler::compile_grouping(const GroupingExpr* expr) {
    compile_expr(expr->expression.get());
}

void Compiler::compile_call(const CallExpr* expr) {
    // callee
    compile_expr(expr->callee.get());
    // arguments
    for (const auto& arg : expr->arguments) {
        compile_expr(arg.get());
    }

    if (expr->arguments.size() > 255)
        throw std::runtime_error("Too many arguments in call (limit 255).");
    emit(OpCode::CALL, /*line*/0);
    emit_u8(static_cast<uint8_t>(expr->arguments.size()), /*line*/0);
}

// ===== Function compilation =====

void Compiler::compile_array_expr(const ArrayExpr* expr) {
    for (const auto& elem : expr->elements) {
        compile_expr(elem.get());
    }
    emit(OpCode::MAKE_ARRAY, expr->bracket.line);
    emit_u16(static_cast<int>(expr->elements.size()), expr->bracket.line);
}

void Compiler::compile_index_expr(const IndexExpr* expr) {
    compile_expr(expr->object.get());
    compile_expr(expr->index.get());
    emit(OpCode::INDEX_GET, expr->bracket.line);
}

void Compiler::compile_record_expr(const RecordExpr* expr) {
    for (const auto& [key, val] : expr->fields) {
        // Push key as a string constant, then the value. The key is a real
        // stack slot, so keep stack_height in sync for any locals in `val`.
        emit_constant(Value{std::string(key.lexeme)}, key.line);
        current_func().stack_height += 1;
        compile_expr(val.get());
    }
    emit(OpCode::MAKE_RECORD, expr->brace.line);
    emit_u16(static_cast<int>(expr->fields.size()), expr->brace.line);
}

void Compiler::compile_field_expr(const FieldExpr* expr) {
    compile_expr(expr->object.get());
    int nameIdx = make_constant(Value{std::string(expr->name.lexeme)});
    emit(OpCode::FIELD_GET, expr->name.line);
    emit_u16(nameIdx, expr->name.line);
}

// compile_fn_expr: called when encountering fn(params) { body }
// It compiles the function and then emits MAKE_CLOSURE <fnIndex>
void Compiler::compile_fn_expr(const FnExpr* expr) {
    int fnIndex = compile_function(expr->params, expr->body, expr->fn_token.line);

    // Emit a MAKE_CLOSURE instruction with the function index operand.
    emit(OpCode::MAKE_CLOSURE, expr->fn_token.line);
    emit_u16(fnIndex, expr->fn_token.line);
}

// compile_function: Creates a new function context, compiles the body,
// and returns the function index. Used by both FnExpr and FnDeclStmt.
int Compiler::compile_function(const std::vector<Token>& params,
                                const std::vector<StmtPtr>& body,
                                int line) {
    // Create new context for function.
    FunctionContext ctx;
    ctx.arity = static_cast<int>(params.size());
    ctx.scopeDepth = 0;
    ctx.enclosing = current_;

    // Add parameters as locals in order. Parameters are immutable bindings
    // (consistent with 'let'); rebind with 'var' inside the body to mutate.
    // They occupy slots 0..arity-1, so the stack starts at height = arity.
    for (int i = 0; i < static_cast<int>(params.size()); ++i) {
        ctx.locals.push_back(Local{params[i], 0, false, /*isMutable*/false, /*slot*/i});
    }
    ctx.stack_height = static_cast<int>(params.size());

    // Append to functions_ and switch current_ temporarily.
    functions_.push_back(std::move(ctx));
    int fnIndex = static_cast<int>(functions_.size()) - 1;

    int enclosing = current_;
    current_ = fnIndex;

    // Loops don't cross function boundaries: `break` inside a closure must not
    // see the loop the closure is defined in.
    std::vector<LoopContext> outer_loops = std::move(loop_stack_);
    loop_stack_.clear();

    // Compile function body (statements, not a single expression).
    for (const auto& stmt : body) {
        compile_stmt(stmt.get());
    }

    loop_stack_ = std::move(outer_loops);

    // Ensure function ends with RETURN (if not already present).
    // Note: explicit returns are now required, but we add a safety return.
    if (functions_[fnIndex].chunk.code.empty() ||
        static_cast<OpCode>(functions_[fnIndex].chunk.code.back()) != OpCode::RETURN) {
        // Implicit return nil at end of function
        emit_constant(std::monostate{}, line);
        emit(OpCode::RETURN, line);
    }

    // Restore enclosing context.
    current_ = enclosing;

    return fnIndex;
}

} // namespace lira
