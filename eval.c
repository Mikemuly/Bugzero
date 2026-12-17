#include "eval.h"

#include <limits.h>

static bool checked_add(int64_t a, int64_t b, int64_t *result)
{
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) return false;
    *result = a + b;
    return true;
}

static bool checked_subtract(int64_t a, int64_t b, int64_t *result)
{
    if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b)) return false;
    *result = a - b;
    return true;
}

static bool checked_multiply(int64_t a, int64_t b, int64_t *result)
{
    if (a == 0 || b == 0) {
        *result = 0;
        return true;
    }
    if (a > 0) {
        if ((b > 0 && a > INT64_MAX / b) || (b < 0 && b < INT64_MIN / a)) return false;
    } else {
        if ((b > 0 && a < INT64_MIN / b) || (b < 0 && a < INT64_MAX / b)) return false;
    }
    *result = a * b;
    return true;
}

EvalStatus evaluate_binary(EvalBinaryOp op, int64_t left, int64_t right,
                           int64_t *result)
{
    switch (op) {
        case EVAL_BINARY_ADD:
            return checked_add(left, right, result) ? EVAL_OK : EVAL_OVERFLOW;
        case EVAL_BINARY_SUBTRACT:
            return checked_subtract(left, right, result) ? EVAL_OK : EVAL_OVERFLOW;
        case EVAL_BINARY_MULTIPLY:
            return checked_multiply(left, right, result) ? EVAL_OK : EVAL_OVERFLOW;
        case EVAL_BINARY_DIVIDE:
            if (right == 0) return EVAL_DIVIDE_BY_ZERO;
            if (left == INT64_MIN && right == -1) return EVAL_OVERFLOW;
            *result = left / right;
            return EVAL_OK;
        case EVAL_BINARY_REMAINDER:
            if (right == 0) return EVAL_REMAINDER_BY_ZERO;
            *result = (left == INT64_MIN && right == -1) ? 0 : left % right;
            return EVAL_OK;
        case EVAL_BINARY_EQUAL: *result = left == right; return EVAL_OK;
        case EVAL_BINARY_NOT_EQUAL: *result = left != right; return EVAL_OK;
        case EVAL_BINARY_LESS: *result = left < right; return EVAL_OK;
        case EVAL_BINARY_LESS_EQUAL: *result = left <= right; return EVAL_OK;
        case EVAL_BINARY_GREATER: *result = left > right; return EVAL_OK;
        case EVAL_BINARY_GREATER_EQUAL: *result = left >= right; return EVAL_OK;
    }
    return EVAL_OVERFLOW;
}

EvalStatus evaluate_unary(EvalUnaryOp op, int64_t operand, int64_t *result)
{
    switch (op) {
        case EVAL_UNARY_NEGATE:
            if (operand == INT64_MIN) return EVAL_NEGATE_OVERFLOW;
            *result = -operand;
            return EVAL_OK;
        case EVAL_UNARY_NOT:
            *result = operand == 0 ? 1 : 0;
            return EVAL_OK;
    }
    return EVAL_OVERFLOW;
}

const char *eval_status_message(EvalStatus status)
{
    switch (status) {
        case EVAL_DIVIDE_BY_ZERO: return "division by zero";
        case EVAL_REMAINDER_BY_ZERO: return "remainder by zero";
        case EVAL_OVERFLOW: return "signed 64-bit integer overflow";
        case EVAL_NEGATE_OVERFLOW: return "integer overflow in unary negation";
        case EVAL_OK: return "";
    }
    return "";
}
