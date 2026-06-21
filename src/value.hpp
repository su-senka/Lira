#pragma once

#include <variant>
#include <string>
#include <memory>
#include <vector>
#include <functional>
#include <span>
#include <sstream>

namespace lira {

// ---- Forward declarations (break mutual recursion) ----
struct FunctionObject;
struct NativeCallable;

// NativeFn = shared_ptr to a callable object.
// shared_ptr<incomplete type> is allowed, so Value can be defined before NativeCallable.
using NativeFn = std::shared_ptr<NativeCallable>;

// Upvalue captures a stack slot; when its enclosing scope exits the value is
// copied to closed.  The variant type must match Value exactly so that
// upvalue_set_closed() can assign a Value directly.
struct Upvalue {
    std::size_t index = 0;
    bool isClosed = false;
    std::variant<double, bool, std::string,
                 std::shared_ptr<FunctionObject>,
                 NativeFn,
                 std::monostate> closed;
};

struct FunctionObject {
    int functionIndex = 0;
    int arity = 0;
    std::vector<std::shared_ptr<Upvalue>> upvalues;
};

using Value = std::variant<
    double,
    bool,
    std::string,
    std::shared_ptr<FunctionObject>,
    NativeFn,
    std::monostate  // nil
>;

// NativeCallable is defined after Value so its body signature can use Value.
struct NativeCallable {
    std::string name;
    std::function<Value(std::span<Value>)> body;
};

// ---- Helpers ----

inline void upvalue_set_closed(Upvalue& uv, const Value& v) {
    uv.closed = v;
}

inline bool is_nil(const Value& v) {
    return std::holds_alternative<std::monostate>(v);
}

inline std::string value_to_string(const Value& v) {
    return std::visit([](const auto& x) -> std::string {
        using T = std::decay_t<decltype(x)>;
        if constexpr (std::is_same_v<T, double>) {
            long long as_int = static_cast<long long>(x);
            if (x == static_cast<double>(as_int))
                return std::to_string(as_int);
            std::ostringstream oss;
            oss << x;
            return oss.str();
        } else if constexpr (std::is_same_v<T, bool>) {
            return x ? "true" : "false";
        } else if constexpr (std::is_same_v<T, std::string>) {
            return x;
        } else if constexpr (std::is_same_v<T, std::shared_ptr<FunctionObject>>) {
            return "<fn>";
        } else if constexpr (std::is_same_v<T, NativeFn>) {
            return x ? ("<native fn: " + x->name + ">") : "<native fn>";
        } else {
            return "nil";
        }
    }, v);
}

} // namespace lira
