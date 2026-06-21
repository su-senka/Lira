#pragma once
#include <cstdint>

namespace lira {

    enum class OpCode : uint8_t {
        CONSTANT,
        POP,

        ADD,
        SUB,
        MUL,
        DIV,
        MOD,
        NEGATE,
        NOT,

        EQUAL,
        NOT_EQUAL,
        GREATER,
        GREATER_EQUAL,
        LESS,
        LESS_EQUAL,

        LOAD_LOCAL,
        SET_LOCAL,

        LOAD_UPVALUE,   // Load from closure upvalue
        SET_UPVALUE,    // Set closure upvalue

        CALL,

        MAKE_CLOSURE,   // Create closure from function

        JUMP,           // Unconditional forward jump; operand: 16-bit offset
        JUMP_IF_FALSE,  // Peek top of stack; if falsy, jump forward; operand: 16-bit offset
        LOOP,           // Unconditional backward jump; operand: 16-bit offset

        LOAD_GLOBAL,    // operand: 1-byte constant index of the name string
        SET_GLOBAL,     // operand: 1-byte constant index of the name string

        RETURN
    };


} // namespace lira
