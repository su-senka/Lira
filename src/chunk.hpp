#pragma once
#include <vector>
#include "value.hpp"

namespace lira {

    class Chunk {
    public:
        std::vector<uint8_t> code;       // bytecode instructions
        std::vector<Value> constants;    // constant pool
        std::vector<int> lines;          // line info for debugging

        void write(uint8_t byte, int line);
        int add_constant(const Value& value);

        [[nodiscard]] uint8_t get_code(size_t index) const { return code[index]; }
        [[nodiscard]] const Value& get_constant(size_t index) const { return constants[index]; }
    };

} // namespace lira
