#include "chunk.hpp"

namespace lira {

    void Chunk::write(uint8_t byte, int line) {
        code.push_back(byte);
        lines.push_back(line);
    }

    int Chunk::add_constant(const Value& value) {
        constants.push_back(value);
        return static_cast<int>(constants.size() - 1);
    }

} // namespace lira
