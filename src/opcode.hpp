#pragma once
#include <cstdint>

namespace lira {

    // Operand widths: "u8" = 1 byte, "u16" = 2 bytes big-endian.
    enum class OpCode : uint8_t {
        CONSTANT,       // u16 constant index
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
        CLOSE_UPVALUES, // u8 slot; closes open upvalues pointing at slots >= base + slot

        CALL,

        MAKE_CLOSURE,   // u16 function index; create closure from function

        JUMP,           // Unconditional forward jump; operand: 16-bit offset
        JUMP_IF_FALSE,  // Peek top of stack; if falsy, jump forward; operand: 16-bit offset
        LOOP,           // Unconditional backward jump; operand: 16-bit offset

        LOAD_GLOBAL,    // u16 constant index of the name string
        SET_GLOBAL,     // u16 constant index of the name string

        MAKE_ARRAY,     // u16 element count; pops N values → pushes array
        INDEX_GET,      // pops index + object → pushes object[index]
        INDEX_SET,      // pops index + object; peeks value → sets object[index] = value

        MAKE_RECORD,    // u16 field count N; pops 2N (name,value pairs) → pushes record
        FIELD_GET,      // u16 name const idx; pops object → pushes field value
        FIELD_SET,      // u16 name const idx; pops object; peeks value → sets field

        RETURN
    };


} // namespace lira
