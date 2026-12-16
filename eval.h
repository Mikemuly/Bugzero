#ifndef BUGZERO_EVAL_H
#define BUGZERO_EVAL_H

#include <stdbool.h>
#include <stdint.h>

typedef enum EvalUnaryOp {
    EVAL_UNARY_NEGATE,
    EVAL_UNARY_NOT
} EvalUnaryOp;

typedef enum EvalBinaryOp {
    EVAL_BINARY_ADD,
    EVAL_BINARY_SUBTRACT,
    EVAL_BINARY_MULTIPLY,
    EVAL_BINARY_DIVIDE,
    EVAL_BINARY_REMAINDER,
    EVAL_BINARY_EQUAL,
    EVAL_BINARY_NOT_EQUAL,
    EVAL_BINARY_LESS,
    EVAL_BINARY_LESS_EQUAL,
    EVAL_BINARY_GREATER,
    EVAL_BINARY_GREATER_EQUAL
} EvalBinaryOp;

typedef enum EvalStatus {
    EVAL_OK,
    EVAL_DIVIDE_BY_ZERO,
    EVAL_REMAINDER_BY_ZERO,
    EVAL_OVERFLOW,
    EVAL_NEGATE_OVERFLOW
} EvalStatus;

EvalStatus evaluate_unary(EvalUnaryOp op, int64_t operand, int64_t *result);
EvalStatus evaluate_binary(EvalBinaryOp op, int64_t left, int64_t right,
                           int64_t *result);
const char *eval_status_message(EvalStatus status);

#endif
