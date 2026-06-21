#include "vm.hpp"
#include <iostream>
#include <cassert>
#include <cmath>

namespace lira {

void VM::define_native(const std::string& name,
                       std::function<Value(std::span<Value>)> fn) {
    auto nc = std::make_shared<NativeCallable>();
    nc->name = name;
    nc->body = std::move(fn);
    globals_[name] = NativeFn{nc};
}

VM::VM(std::vector<Function> functions)
    : functions_(std::move(functions)) {

    define_native("print", [](std::span<Value> args) -> Value {
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (i > 0) std::cout << ' ';
            std::cout << value_to_string(args[i]);
        }
        std::cout << '\n';
        return std::monostate{};
    });

    define_native("type_of", [](std::span<Value> args) -> Value {
        if (args.size() != 1)
            throw std::runtime_error("type_of expects 1 argument.");
        return std::visit([](const auto& v) -> Value {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, double>)                           return std::string("number");
            else if constexpr (std::is_same_v<T, bool>)                        return std::string("bool");
            else if constexpr (std::is_same_v<T, std::string>)                 return std::string("string");
            else if constexpr (std::is_same_v<T, std::shared_ptr<FunctionObject>>) return std::string("function");
            else if constexpr (std::is_same_v<T, NativeFn>)                    return std::string("function");
            else                                                                return std::string("nil");
        }, args[0]);
    });

    define_native("to_string", [](std::span<Value> args) -> Value {
        if (args.size() != 1)
            throw std::runtime_error("to_string expects 1 argument.");
        return value_to_string(args[0]);
    });

    define_native("assert", [](std::span<Value> args) -> Value {
        if (args.empty())
            throw std::runtime_error("assert expects at least 1 argument.");
        bool falsy = std::holds_alternative<std::monostate>(args[0]) ||
                     (std::holds_alternative<bool>(args[0]) && !std::get<bool>(args[0]));
        if (falsy) {
            std::string msg = "Assertion failed.";
            if (args.size() >= 2) {
                if (auto s = std::get_if<std::string>(&args[1])) msg = *s;
            }
            throw std::runtime_error(msg);
        }
        return std::monostate{};
    });
}

void VM::push(Value v) {
    stack_.push_back(std::move(v));
}

Value VM::pop() {
    if (stack_.empty()) {
        throw std::runtime_error("VM stack underflow.");
    }
    Value v = std::move(stack_.back());
    stack_.pop_back();
    return v;
}

Value& VM::peek(std::size_t distance) {
    if (distance >= stack_.size()) {
        throw std::runtime_error("VM stack peek out of range.");
    }
    return stack_[stack_.size() - 1 - distance];
}

bool VM::is_truthy(const Value& v) {
    if (std::holds_alternative<std::monostate>(v)) return false;
    if (auto b = std::get_if<bool>(&v)) return *b;
    return true;
}

// ----- Upvalue management -----

std::shared_ptr<Upvalue> VM::capture_upvalue(std::size_t stackIndex) {
    // Reuse an existing open upvalue if present.
    for (auto& uv : openUpvalues_) {
        if (!uv->isClosed && uv->index == stackIndex) {
            return uv;
        }
    }

    auto up = std::make_shared<Upvalue>();
    up->index = stackIndex;
    up->isClosed = false;
    openUpvalues_.push_back(up);
    return up;
}

void VM::close_upvalues(std::size_t fromIndex) {
    // Close any open upvalues that refer to stack slots >= fromIndex.
    for (auto it = openUpvalues_.begin(); it != openUpvalues_.end();) {
        auto& uv = *it;
        if (!uv->isClosed && uv->index >= fromIndex) {
            if (uv->index >= stack_.size()) {
                throw std::runtime_error("Upvalue stack index out of range when closing.");
            }
            upvalue_set_closed(*uv, stack_[uv->index]);
            uv->isClosed = true;
            it = openUpvalues_.erase(it);
        } else {
            ++it;
        }
    }
}

// ----- Call handling -----

void VM::call_function(std::shared_ptr<FunctionObject> func, uint8_t argCount) {
    if (!func) {
        throw std::runtime_error("Attempted to call null function.");
    }

    if (func->arity != static_cast<int>(argCount)) {
        throw std::runtime_error("Arity mismatch when calling function.");
    }

    // Stack layout: [..., callee, arg0, arg1, ... argN-1 ]
    std::size_t top = stack_.size();
    if (top < static_cast<std::size_t>(argCount) + 1) {
        throw std::runtime_error("Stack underflow in CALL.");
    }

    std::size_t calleeIndex = top - argCount - 1;

    // Shift arguments down over the callee so that:
    // new base = calleeIndex, stack[base + i] = arg i
    for (std::size_t i = 0; i < argCount; ++i) {
        stack_[calleeIndex + i] = std::move(stack_[calleeIndex + 1 + i]);
    }

    // Remove the now-duplicate last slot (former argN-1).
    stack_.pop_back();

    CallFrame frame;
    frame.closure = func;
    frame.ip = 0;
    frame.base = calleeIndex;

    frames_.push_back(frame);

    // Integrity checks
    CallFrame& added = frames_.back();
    assert(added.closure == func && "Closure pointer changed unexpectedly after frame push.");
}

// ----- Main execution loop -----

bool VM::step() {
    if (frames_.empty()) return false;

    CallFrame& frame = frames_.back();

    if (!frame.closure) {
        throw std::runtime_error("Internal error: frame with null closure.");
    }

    int fnIndex = frame.closure->functionIndex;

    if (fnIndex < 0 || static_cast<std::size_t>(fnIndex) >= functions_.size()) {
        throw std::runtime_error("Internal error: closure functionIndex out of range.");
    }

    Function& fn = functions_[fnIndex];
    Chunk& chunk = fn.chunk;

    if (frame.ip >= chunk.code.size()) {
        // Implicit return
        close_upvalues(frame.base);
        frames_.pop_back();
        if (frames_.empty()) return false;
        return true;
    }

    uint8_t opByte = chunk.code[frame.ip++];
    OpCode op = static_cast<OpCode>(opByte);

    switch (op) {
        case OpCode::CONSTANT: {
            if (frame.ip >= chunk.code.size()) {
                throw std::runtime_error("CONSTANT missing operand.");
            }
            uint8_t index = chunk.code[frame.ip++];
            if (index >= chunk.constants.size()) {
                throw std::runtime_error("Constant index out of range.");
            }
            push(chunk.constants[index]);
            break;
        }

        case OpCode::POP: {
            (void)pop();
            break;
        }

        case OpCode::ADD: {
            Value rb = pop();
            Value lb = pop();
            Value result = std::visit([](const auto& a, const auto& b) -> Value {
                using A = std::decay_t<decltype(a)>;
                using B = std::decay_t<decltype(b)>;
                if constexpr (std::is_same_v<A, double> && std::is_same_v<B, double>)
                    return a + b;
                else if constexpr (std::is_same_v<A, std::string> && std::is_same_v<B, std::string>)
                    return a + b;
                else
                    throw std::runtime_error("Operands to '+' must be two numbers or two strings.");
            }, lb, rb);
            push(std::move(result));
            break;
        }

        case OpCode::SUB:
        case OpCode::MUL:
        case OpCode::DIV:
        case OpCode::MOD: {
            Value rb = pop();
            Value lb = pop();
            if (!std::holds_alternative<double>(lb) ||
                !std::holds_alternative<double>(rb)) {
                throw std::runtime_error("Arithmetic on non-number.");
            }
            double b = std::get<double>(rb);
            double a = std::get<double>(lb);
            double result = 0.0;
            switch (op) {
                case OpCode::SUB: result = a - b; break;
                case OpCode::MUL: result = a * b; break;
                case OpCode::DIV: result = a / b; break;
                case OpCode::MOD: result = std::fmod(a, b); break;
                default: break;
            }
            push(result);
            break;
        }

        case OpCode::NEGATE: {
            Value v = pop();
            if (!std::holds_alternative<double>(v)) {
                throw std::runtime_error("Negate on non-number.");
            }
            push(-std::get<double>(v));
            break;
        }

        case OpCode::NOT: {
            Value v = pop();
            push(!is_truthy(v));
            break;
        }

        case OpCode::EQUAL:
        case OpCode::NOT_EQUAL: {
            Value rb = pop();
            Value lb = pop();
            // Values of different types are never equal. Functions are never equal.
            // nil == nil is true. All other same-type comparisons use value equality.
            bool equal = std::visit([](const auto& a, const auto& b) -> bool {
                using A = std::decay_t<decltype(a)>;
                using B = std::decay_t<decltype(b)>;
                if constexpr (!std::is_same_v<A, B>)
                    return false;
                else if constexpr (std::is_same_v<A, std::shared_ptr<FunctionObject>>)
                    return false;
                else if constexpr (std::is_same_v<A, NativeFn>)
                    return false;
                else
                    return a == b;
            }, lb, rb);
            push(op == OpCode::EQUAL ? equal : !equal);
            break;
        }

        case OpCode::GREATER:
        case OpCode::GREATER_EQUAL:
        case OpCode::LESS:
        case OpCode::LESS_EQUAL: {
            Value rb = pop();
            Value lb = pop();
            if (!std::holds_alternative<double>(lb) ||
                !std::holds_alternative<double>(rb)) {
                throw std::runtime_error("Order comparison requires numbers.");
            }
            double b = std::get<double>(rb);
            double a = std::get<double>(lb);
            bool result = false;
            switch (op) {
                case OpCode::GREATER:        result = (a > b);  break;
                case OpCode::GREATER_EQUAL:  result = (a >= b); break;
                case OpCode::LESS:           result = (a < b);  break;
                case OpCode::LESS_EQUAL:     result = (a <= b); break;
                default: break;
            }
            push(result);
            break;
        }

        case OpCode::LOAD_LOCAL: {
            if (frame.ip >= chunk.code.size()) {
                throw std::runtime_error("LOAD_LOCAL missing operand.");
            }
            uint8_t slot = chunk.code[frame.ip++];
            std::size_t index = frame.base + slot;
            if (index >= stack_.size()) {
                throw std::runtime_error("LOAD_LOCAL out of range.");
            }
            push(stack_[index]);
            break;
        }

        case OpCode::SET_LOCAL: {
            if (frame.ip >= chunk.code.size()) {
                throw std::runtime_error("SET_LOCAL missing operand.");
            }
            uint8_t slot = chunk.code[frame.ip++];
            std::size_t index = frame.base + slot;
            if (index >= stack_.size()) {
                throw std::runtime_error("SET_LOCAL out of range.");
            }
            stack_[index] = peek(0);
            break;
        }

        case OpCode::LOAD_UPVALUE: {
            if (frame.ip >= chunk.code.size()) {
                throw std::runtime_error("LOAD_UPVALUE missing operand.");
            }
            uint8_t slot = chunk.code[frame.ip++];
            if (slot >= frame.closure->upvalues.size()) {
                throw std::runtime_error("LOAD_UPVALUE index out of range.");
            }
            auto& uv = frame.closure->upvalues[slot];
            if (uv->isClosed) {
                push(uv->closed);
            } else {
                if (uv->index >= stack_.size()) {
                    throw std::runtime_error("LOAD_UPVALUE stack index out of range.");
                }
                push(stack_[uv->index]);
            }
            break;
        }

        case OpCode::SET_UPVALUE: {
            if (frame.ip >= chunk.code.size()) {
                throw std::runtime_error("SET_UPVALUE missing operand.");
            }
            uint8_t slot = chunk.code[frame.ip++];
            if (slot >= frame.closure->upvalues.size()) {
                throw std::runtime_error("SET_UPVALUE index out of range.");
            }
            auto& uv = frame.closure->upvalues[slot];
            Value value = peek(0);
            if (uv->isClosed) {
                upvalue_set_closed(*uv, value);
            } else {
                if (uv->index >= stack_.size()) {
                    throw std::runtime_error("SET_UPVALUE stack index out of range.");
                }
                stack_[uv->index] = value;
            }
            break;
        }

        case OpCode::LOAD_GLOBAL: {
            if (frame.ip >= chunk.code.size())
                throw std::runtime_error("LOAD_GLOBAL missing operand.");
            uint8_t nameIdx = chunk.code[frame.ip++];
            if (nameIdx >= chunk.constants.size())
                throw std::runtime_error("LOAD_GLOBAL constant index out of range.");
            const auto* name = std::get_if<std::string>(&chunk.constants[nameIdx]);
            if (!name)
                throw std::runtime_error("LOAD_GLOBAL: constant is not a string.");
            auto it = globals_.find(*name);
            if (it == globals_.end())
                throw std::runtime_error("Undefined variable '" + *name + "'.");
            push(it->second);
            break;
        }

        case OpCode::SET_GLOBAL: {
            if (frame.ip >= chunk.code.size())
                throw std::runtime_error("SET_GLOBAL missing operand.");
            uint8_t nameIdx = chunk.code[frame.ip++];
            if (nameIdx >= chunk.constants.size())
                throw std::runtime_error("SET_GLOBAL constant index out of range.");
            const auto* name = std::get_if<std::string>(&chunk.constants[nameIdx]);
            if (!name)
                throw std::runtime_error("SET_GLOBAL: constant is not a string.");
            auto it = globals_.find(*name);
            if (it == globals_.end())
                throw std::runtime_error("Undefined variable '" + *name + "'.");
            it->second = peek(0);  // assignment is an expression; leave value on stack
            break;
        }

        case OpCode::CALL: {
            if (frame.ip >= chunk.code.size())
                throw std::runtime_error("CALL missing operand.");
            uint8_t argCount = chunk.code[frame.ip++];

            std::size_t top = stack_.size();
            if (top < static_cast<std::size_t>(argCount) + 1)
                throw std::runtime_error("Stack underflow in CALL.");
            std::size_t calleeIndex = top - argCount - 1;
            Value& calleeVal = stack_[calleeIndex];

            if (auto ptr = std::get_if<std::shared_ptr<FunctionObject>>(&calleeVal)) {
                if (!ptr || !(*ptr))
                    throw std::runtime_error("Attempted to CALL null function.");
                call_function(*ptr, argCount);
            } else if (auto nfn = std::get_if<NativeFn>(&calleeVal)) {
                if (!nfn || !(*nfn))
                    throw std::runtime_error("Null native function.");
                // Args sit just above the callee on the stack; pass as a span.
                // The native function must not trigger stack reallocation.
                std::span<Value> args(stack_.data() + calleeIndex + 1, argCount);
                Value result = (*nfn)->body(args);
                while (stack_.size() > calleeIndex) stack_.pop_back();
                push(std::move(result));
            } else {
                throw std::runtime_error("Attempted to CALL non-function.");
            }
            break;
        }

        case OpCode::JUMP: {
            if (frame.ip + 1 >= chunk.code.size()) {
                throw std::runtime_error("JUMP missing operand.");
            }
            uint16_t offset = (uint16_t(chunk.code[frame.ip]) << 8)
                            |  uint16_t(chunk.code[frame.ip + 1]);
            frame.ip += 2 + offset;
            break;
        }

        case OpCode::JUMP_IF_FALSE: {
            if (frame.ip + 1 >= chunk.code.size()) {
                throw std::runtime_error("JUMP_IF_FALSE missing operand.");
            }
            uint16_t offset = (uint16_t(chunk.code[frame.ip]) << 8)
                            |  uint16_t(chunk.code[frame.ip + 1]);
            frame.ip += 2;
            if (!is_truthy(peek(0))) {
                frame.ip += offset;
            }
            break;
        }

        case OpCode::LOOP: {
            if (frame.ip + 1 >= chunk.code.size()) {
                throw std::runtime_error("LOOP missing operand.");
            }
            uint16_t offset = (uint16_t(chunk.code[frame.ip]) << 8)
                            |  uint16_t(chunk.code[frame.ip + 1]);
            frame.ip += 2;
            frame.ip -= offset;
            break;
        }

        case OpCode::MAKE_CLOSURE: {
            if (frame.ip >= chunk.code.size()) {
                throw std::runtime_error("MAKE_CLOSURE missing operand.");
            }
            uint8_t fnIndex = chunk.code[frame.ip++];
            if (fnIndex >= functions_.size()) {
                throw std::runtime_error("MAKE_CLOSURE function index out of range.");
            }

            Function& f = functions_[fnIndex];

            auto closure = std::make_shared<FunctionObject>();
            closure->functionIndex = fnIndex;
            closure->arity = f.arity;

            // Capture upvalues according to metadata.
            for (const auto& uvDesc : f.upvalues) {
                std::shared_ptr<Upvalue> up;
                if (uvDesc.isLocal) {
                    std::size_t localIndex = frame.base + uvDesc.index;
                    up = capture_upvalue(localIndex);
                } else {
                    // Capture from enclosing closure's upvalues.
                    auto& enclosingClosure = frame.closure;
                    if (uvDesc.index >= enclosingClosure->upvalues.size()) {
                        throw std::runtime_error("Upvalue index out of range in enclosing closure.");
                    }
                    up = enclosingClosure->upvalues[uvDesc.index];
                }
                closure->upvalues.push_back(std::move(up));
            }

            push(closure);
            break;
        }

        case OpCode::RETURN: {
            // Return value is top of stack (or nil if none).
            Value result = std::monostate{};
            if (!stack_.empty() && stack_.size() > frames_.back().base) {
                result = pop();
            }

            // Close any upvalues that refer to this frame's stack slots.
            close_upvalues(frame.base);

            std::size_t base = frame.base;
            frames_.pop_back();

            // Pop stack down to base.
            while (stack_.size() > base) {
                stack_.pop_back();
            }

            if (frames_.empty()) {
                // Final return value remains on stack.
                push(std::move(result));
                return false;
            } else {
                // Push result for caller.
                push(std::move(result));
            }
            break;
        }
    }

    return true;
}

Value VM::run() {
    if (functions_.empty()) {
        return std::monostate{};
    }

    // Create initial closure for main function (index 0, no upvalues).
    auto mainClosure = std::make_shared<FunctionObject>();
    mainClosure->functionIndex = 0;
    mainClosure->arity = functions_[0].arity;

    CallFrame main;
    main.closure = mainClosure;
    main.ip = 0;
    main.base = 0;

    frames_.push_back(main);

    while (step()) {
        // loop
    }

    if (stack_.empty()) {
        return std::monostate{};
    }
    return stack_.back();
}

} // namespace lira
