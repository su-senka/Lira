#pragma once

#include <variant>
#include <string>
#include <memory>
#include <vector>
#include <functional>
#include <span>
#include <sstream>
#include <unordered_map>

namespace lira {

// ---- Forward declarations (break mutual recursion) ----
struct FunctionObject;
struct NativeCallable;
struct ObjArray;
struct ObjRecord;

// NativeFn: shared_ptr of an incomplete type — size is always 2 pointers.
using NativeFn   = std::shared_ptr<NativeCallable>;
using ArrayPtr   = std::shared_ptr<ObjArray>;
using RecordPtr  = std::shared_ptr<ObjRecord>;

// Upvalue::closed must have the same alternative set as Value so that
// upvalue_set_closed() can assign a Value directly.
struct Upvalue {
    std::size_t index = 0;
    bool isClosed = false;
    std::variant<double, bool, std::string,
                 std::shared_ptr<FunctionObject>,
                 NativeFn,
                 ArrayPtr,
                 RecordPtr,
                 std::monostate> closed;
};

struct FunctionObject {
    int functionIndex = 0;
    int arity = 0;
    std::vector<std::shared_ptr<Upvalue>> upvalues;
};

// Value is defined after all forward-declared pointer types so the variant
// alternatives are complete (shared_ptr<T> has known size for any T).
using Value = std::variant<
    double,
    bool,
    std::string,
    std::shared_ptr<FunctionObject>,
    NativeFn,
    ArrayPtr,
    RecordPtr,
    std::monostate  // nil
>;

// Collection types defined after Value so their element types are complete.
struct ObjArray {
    std::vector<Value> data;
};

struct ObjRecord {
    std::unordered_map<std::string, Value> data;
};

// NativeCallable defined after Value so its body signature can use Value.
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

inline std::string value_to_string(const Value& v);

namespace detail {
inline std::string array_to_string(const ArrayPtr& arr) {
    if (!arr) return "[]";
    std::string s = "[";
    for (std::size_t i = 0; i < arr->data.size(); ++i) {
        if (i > 0) s += ", ";
        s += value_to_string(arr->data[i]);
    }
    return s + "]";
}
inline std::string record_to_string(const RecordPtr& rec) {
    if (!rec) return "{}";
    std::string s = "{";
    bool first = true;
    for (const auto& [k, v] : rec->data) {
        if (!first) s += ", ";
        s += k + ": " + value_to_string(v);
        first = false;
    }
    return s + "}";
}
} // namespace detail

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
        } else if constexpr (std::is_same_v<T, ArrayPtr>) {
            return detail::array_to_string(x);
        } else if constexpr (std::is_same_v<T, RecordPtr>) {
            return detail::record_to_string(x);
        } else {
            return "nil";
        }
    }, v);
}

} // namespace lira
