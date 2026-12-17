#ifndef BUGZERO_VM_H
#define BUGZERO_VM_H

#include "lang.h"

#include <stdint.h>

#define BUGZERO_CODE_MAX 65536
#define BUGZERO_VARIABLE_MAX 256
#define BUGZERO_STACK_MAX 4096

typedef enum OpCode {
    OP_PUSH,
    OP_LOAD,
    OP_STORE,
    OP_ADD,
    OP_SUBTRACT,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_REMAINDER,
    OP_NEGATE,
    OP_NOT,
    OP_EQUAL,
    OP_NOT_EQUAL,
    OP_LESS,
    OP_LESS_EQUAL,
    OP_GREATER,
    OP_GREATER_EQUAL,
    OP_JUMP,
    OP_JUMP_IF_FALSE,
    OP_PRINT,
    OP_HALT
} OpCode;

typedef struct Instruction {
    OpCode op;
    int64_t operand;
    int line;
} Instruction;

typedef struct Symbol {
    char name[BUGZERO_IDENTIFIER_MAX + 1];
    int slot;
} Symbol;

#endif
