#include "chunk.hpp"
#include <bit>
#include <cstdint>

namespace lira {

    void Chunk::write(uint8_t byte, int line) {
        code.push_back(byte);
        lines.push_back(line);
    }

    // Two constants can share a pool slot if they are the same immutable
    // scalar. Doubles are compared bitwise so -0.0 and 0.0 stay distinct.
    static bool same_constant(const Value& a, const Value& b) {
        if (a.index() != b.index()) return false;
        if (auto x = std::get_if<double>(&a))
            return std::bit_cast<std::uint64_t>(*x) ==
                   std::bit_cast<std::uint64_t>(std::get<double>(b));
        if (auto x = std::get_if<bool>(&a))        return *x == std::get<bool>(b);
        if (auto x = std::get_if<std::string>(&a)) return *x == std::get<std::string>(b);
        if (std::holds_alternative<std::monostate>(a)) return true;
        return false; // heap objects are never deduplicated
    }

    int Chunk::add_constant(const Value& value) {
        for (std::size_t i = 0; i < constants.size(); ++i) {
            if (same_constant(constants[i], value)) return static_cast<int>(i);
        }
        constants.push_back(value);
        return static_cast<int>(constants.size() - 1);
    }

} // namespace lira
