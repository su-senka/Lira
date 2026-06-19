#pragma once

#include <variant>
#include <string>
#include <memory>
#include <vector>
#include <iostream>

namespace lira {

    // Upvalue definition moved here (was forward-declared only). Ensures all TUs have a complete type
    // when shared_ptr<Upvalue> instances are destroyed, avoiding undefined behavior from deleting an
    // incomplete type.
    struct Upvalue {
        std::size_t index = 0;  // index into the VM stack when open
        bool isClosed = false;
        // When closed, we copy the captured value here.
        std::variant<double, bool, std::string, std::shared_ptr<struct FunctionObject>, std::monostate> closed; // will be reassigned to Value after Value typedef
    };

    struct FunctionObject {
        int functionIndex = 0;
        int arity = 0;
        std::vector<std::shared_ptr<Upvalue>> upvalues;
    };

    // Define Value now that FunctionObject is declared.
    using Value = std::variant<
        double,
        bool,
        std::string,
        std::shared_ptr<FunctionObject>,
        std::monostate // nil
    >;

    // Fix Upvalue::closed type to Value (need complete Value above). We used a temporary variant type prior.
    // We cannot reference Value before it's defined; adjust now.
    // Provide a helper function to patch existing Upvalue objects if any (none at compile time).
    inline void upvalue_set_closed(Upvalue& uv, const Value& v) {
        uv.closed = v;
    }

    inline bool is_nil(const Value& v) {
        return std::holds_alternative<std::monostate>(v);
    }


} // namespace lira
