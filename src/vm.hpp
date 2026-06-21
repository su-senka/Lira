#pragma once

#include <vector>
#include <memory>
#include <stdexcept>
#include <unordered_map>
#include <functional>
#include "value.hpp"
#include "compiler.hpp"

namespace lira {

    // Upvalue now defined in value.hpp to ensure a single definition across translation units.

    struct CallFrame {
        std::shared_ptr<FunctionObject> closure; // which closure we are executing
        std::size_t ip = 0;                      // instruction pointer
        std::size_t base = 0;                    // base index in the stack for this frame
    };

    class VM {
    public:
        explicit VM(std::vector<Function> functions);

        // Execute starting at function 0 (main script).
        Value run();

    private:
        std::vector<Function> functions_;
        std::vector<Value> stack_;
        std::vector<CallFrame> frames_;
        std::vector<std::shared_ptr<Upvalue>> openUpvalues_;
        std::unordered_map<std::string, Value> globals_;

        void define_native(const std::string& name,
                           std::function<Value(std::span<Value>)> fn);

        // Stack helpers
        void push(Value v);
        Value pop();
        Value& peek(std::size_t distance = 0);

        // Execution helpers
        bool step(); // execute one instruction; returns false when done

        // Call helpers
        // Pass by value (not const&) to ensure we hold a reference independent of stack slot overwrites.
        void call_function(std::shared_ptr<FunctionObject> func, uint8_t argCount);

        // Closure helpers
        std::shared_ptr<Upvalue> capture_upvalue(std::size_t stackIndex);
        void close_upvalues(std::size_t fromIndex);

        static bool is_truthy(const Value& v);
    };

} // namespace lira
