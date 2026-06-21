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

        MAKE_ARRAY,     // operand: 1-byte element count; pops N values → pushes array
        INDEX_GET,      // pops index + object → pushes object[index]
        INDEX_SET,      // pops index + object; peeks value → sets object[index] = value

        MAKE_RECORD,    // operand: 1-byte field count N; pops 2N (name,value pairs) → pushes record
        FIELD_GET,      // operand: 1-byte name const idx; pops object → pushes field value
        FIELD_SET,      // operand: 1-byte name const idx; pops object; peeks value → sets field

        RETURN
    };


} // namespace lira
