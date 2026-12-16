#include "ast.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BUGZERO_CODE_MAX 65536
#define BUGZERO_VARIABLE_MAX 256
#define BUGZERO_STACK_MAX 4096

const char *source_path = "<input>";
extern FILE *yyin;
extern int yylineno;
int yylex(void);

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

static Instruction code[BUGZERO_CODE_MAX];
static size_t code_count = 0;
static Symbol symbols[BUGZERO_VARIABLE_MAX];
static size_t symbol_count = 0;
static int64_t vm_stack[BUGZERO_STACK_MAX];
static bool compile_failed = false;

static void report_error(int line, const char *kind, const char *message)
{
    fprintf(stderr, "%s:%d: %s: %s\n", source_path, line, kind, message);
}

static void syntax_error(const char *message)
{
    if (compile_failed) return;
    report_error(lexer_token.line, "syntax error", message);
    compile_failed = true;
}

static void semantic_error(int line, const char *message)
{
    if (compile_failed) return;
    report_error(line, "semantic error", message);
    compile_failed = true;
}

static void advance_token(void)
{
    if (compile_failed) return;
    (void)yylex();
    if (lexer_failed || lexer_token.kind == TOK_ERROR) {
        compile_failed = true;
    }
}

static const char *token_name(TokenKind kind)
{
    switch (kind) {
        case TOK_EOF: return "EOF";
        case TOK_ERROR: return "ERROR";
        case TOK_LET: return "LET";
        case TOK_PRINT: return "PRINT";
        case TOK_IF: return "IF";
        case TOK_ELSE: return "ELSE";
        case TOK_WHILE: return "WHILE";
        case TOK_TRUE: return "TRUE";
        case TOK_FALSE: return "FALSE";
        case TOK_IDENTIFIER: return "IDENTIFIER";
        case TOK_INTEGER: return "INTEGER";
        case TOK_LPAREN: return "LEFT_PAREN";
        case TOK_RPAREN: return "RIGHT_PAREN";
        case TOK_LBRACE: return "LEFT_BRACE";
        case TOK_RBRACE: return "RIGHT_BRACE";
        case TOK_SEMICOLON: return "SEMICOLON";
        case TOK_ASSIGN: return "ASSIGN";
        case TOK_PLUS: return "PLUS";
        case TOK_MINUS: return "MINUS";
        case TOK_STAR: return "STAR";
        case TOK_SLASH: return "SLASH";
        case TOK_PERCENT: return "PERCENT";
        case TOK_BANG: return "BANG";
        case TOK_EQUAL_EQUAL: return "EQUAL_EQUAL";
        case TOK_BANG_EQUAL: return "BANG_EQUAL";
        case TOK_LESS: return "LESS";
        case TOK_LESS_EQUAL: return "LESS_EQUAL";
        case TOK_GREATER: return "GREATER";
        case TOK_GREATER_EQUAL: return "GREATER_EQUAL";
        default: return "UNKNOWN";
    }
}

static bool expect_token(TokenKind kind, const char *description)
{
    if (compile_failed) return false;
    if (lexer_token.kind != kind) {
        char message[160];
        snprintf(message, sizeof message, "expected %s, found %s",
                 description, token_name(lexer_token.kind));
        syntax_error(message);
        return false;
    }
    advance_token();
    return !compile_failed;
}

static int emit_instruction(OpCode op, int64_t operand, int line)
{
    if (compile_failed) return -1;
    if (code_count >= BUGZERO_CODE_MAX) {
        semantic_error(line, "program is too large (maximum 65,536 instructions)");
        return -1;
    }
    code[code_count].op = op;
    code[code_count].operand = operand;
    code[code_count].line = line;
    return (int)code_count++;
}

static void patch_jump(int instruction, size_t destination)
{
    if (instruction >= 0 && (size_t)instruction < code_count) {
        code[instruction].operand = (int64_t)destination;
    }
}

static int find_symbol(const char *name)
{
    for (size_t i = 0; i < symbol_count; ++i) {
        if (strcmp(symbols[i].name, name) == 0) return (int)i;
    }
    return -1;
}

static int add_symbol(const char *name, int line)
{
    if (symbol_count >= BUGZERO_VARIABLE_MAX) {
        semantic_error(line, "program declares more than 256 variables");
        return -1;
    }
    const int slot = (int)symbol_count;
    strcpy(symbols[symbol_count].name, name);
    symbols[symbol_count].slot = slot;
    ++symbol_count;
    return slot;
}

static int precedence(TokenKind kind)
{
    switch (kind) {
        case TOK_EQUAL_EQUAL:
        case TOK_BANG_EQUAL: return 1;
        case TOK_LESS:
        case TOK_LESS_EQUAL:
        case TOK_GREATER:
        case TOK_GREATER_EQUAL: return 2;
        case TOK_PLUS:
        case TOK_MINUS: return 3;
        case TOK_STAR:
        case TOK_SLASH:
        case TOK_PERCENT: return 4;
        default: return 0;
    }
}

static BinaryOp binary_operator(TokenKind kind)
{
    switch (kind) {
        case TOK_PLUS: return BINARY_ADD;
        case TOK_MINUS: return BINARY_SUBTRACT;
        case TOK_STAR: return BINARY_MULTIPLY;
        case TOK_SLASH: return BINARY_DIVIDE;
        case TOK_PERCENT: return BINARY_REMAINDER;
        case TOK_EQUAL_EQUAL: return BINARY_EQUAL;
        case TOK_BANG_EQUAL: return BINARY_NOT_EQUAL;
        case TOK_LESS: return BINARY_LESS;
        case TOK_LESS_EQUAL: return BINARY_LESS_EQUAL;
        case TOK_GREATER: return BINARY_GREATER;
        case TOK_GREATER_EQUAL: return BINARY_GREATER_EQUAL;
        default: return BINARY_ADD;
    }
}

static OpCode binary_opcode(BinaryOp op)
{
    switch (op) {
        case BINARY_ADD: return OP_ADD;
        case BINARY_SUBTRACT: return OP_SUBTRACT;
        case BINARY_MULTIPLY: return OP_MULTIPLY;
        case BINARY_DIVIDE: return OP_DIVIDE;
        case BINARY_REMAINDER: return OP_REMAINDER;
        case BINARY_EQUAL: return OP_EQUAL;
        case BINARY_NOT_EQUAL: return OP_NOT_EQUAL;
        case BINARY_LESS: return OP_LESS;
        case BINARY_LESS_EQUAL: return OP_LESS_EQUAL;
        case BINARY_GREATER: return OP_GREATER;
        case BINARY_GREATER_EQUAL: return OP_GREATER_EQUAL;
    }
    return OP_HALT;
}

static Expr *parse_expression(int minimum_precedence);

static Expr *parse_primary(void)
{
    if (compile_failed) return NULL;
    const int line = lexer_token.line;
    switch (lexer_token.kind) {
        case TOK_INTEGER: {
            const int64_t value = lexer_token.integer;
            advance_token();
            return ast_integer(value, line);
        }
        case TOK_TRUE:
            advance_token();
            return ast_boolean(true, line);
        case TOK_FALSE:
            advance_token();
            return ast_boolean(false, line);
        case TOK_IDENTIFIER: {
            char name[BUGZERO_IDENTIFIER_MAX + 1];
            strcpy(name, lexer_token.text);
            advance_token();
            return ast_identifier(name, line);
        }
        case TOK_LPAREN: {
            advance_token();
            Expr *inner = parse_expression(1);
            if (compile_failed) {
                ast_free_expr(inner);
                return NULL;
            }
            if (!expect_token(TOK_RPAREN, "')'")) {
                ast_free_expr(inner);
                return NULL;
            }
            return inner;
        }
        default:
            syntax_error("expected an integer, boolean, variable, or parenthesized expression");
            return NULL;
    }
}

static Expr *parse_unary(void)
{
    if (compile_failed) return NULL;
    if (lexer_token.kind == TOK_MINUS || lexer_token.kind == TOK_BANG) {
        const TokenKind operator_kind = lexer_token.kind;
        const int line = lexer_token.line;
        advance_token();
        Expr *operand = parse_unary();
        if (compile_failed) {
            ast_free_expr(operand);
            return NULL;
        }
        return ast_unary(operator_kind == TOK_MINUS ? UNARY_NEGATE : UNARY_NOT,
                         operand, line);
    }
    return parse_primary();
}

static Expr *parse_expression(int minimum_precedence)
{
    Expr *left = parse_unary();
    while (!compile_failed) {
        const TokenKind operator_kind = lexer_token.kind;
        const int operator_precedence = precedence(operator_kind);
        if (operator_precedence < minimum_precedence) break;
        const int line = lexer_token.line;
        advance_token();
        Expr *right = parse_expression(operator_precedence + 1);
        if (compile_failed) {
            ast_free_expr(left);
            ast_free_expr(right);
            return NULL;
        }
        left = ast_binary(binary_operator(operator_kind), left, right, line);
    }
    if (compile_failed) {
        ast_free_expr(left);
        return NULL;
    }
    return left;
}

static Stmt *parse_statement(void);

static Stmt *parse_declaration(void)
{
    const int line = lexer_token.line;
    advance_token(); /* let */
    if (compile_failed) return NULL;
    if (lexer_token.kind != TOK_IDENTIFIER) {
        syntax_error("expected an identifier after 'let'");
        return NULL;
    }
    char name[BUGZERO_IDENTIFIER_MAX + 1];
    strcpy(name, lexer_token.text);
    const int name_line = lexer_token.line;
    advance_token();
    if (!expect_token(TOK_ASSIGN, "'='")) return NULL;
    Expr *initializer = parse_expression(1);
    if (compile_failed) {
        ast_free_expr(initializer);
        return NULL;
    }
    if (!expect_token(TOK_SEMICOLON, "';'")) {
        ast_free_expr(initializer);
        return NULL;
    }
    return ast_let(name, name_line, initializer, line);
}

static Stmt *parse_assignment(void)
{
    const int line = lexer_token.line;
    char name[BUGZERO_IDENTIFIER_MAX + 1];
    strcpy(name, lexer_token.text);
    advance_token();
    if (!expect_token(TOK_ASSIGN, "'='")) return NULL;
    Expr *value = parse_expression(1);
    if (compile_failed) {
        ast_free_expr(value);
        return NULL;
    }
    if (!expect_token(TOK_SEMICOLON, "';'")) {
        ast_free_expr(value);
        return NULL;
    }
    return ast_assign(name, value, line);
}

static Stmt *parse_print(void)
{
    const int line = lexer_token.line;
    advance_token();
    Expr *value = parse_expression(1);
    if (compile_failed) {
        ast_free_expr(value);
        return NULL;
    }
    if (!expect_token(TOK_SEMICOLON, "';'")) {
        ast_free_expr(value);
        return NULL;
    }
    return ast_print(value, line);
}

static Stmt *parse_block(void)
{
    const int line = lexer_token.line;
    if (!expect_token(TOK_LBRACE, "'{'")) return NULL;
    Stmt *first = NULL;
    Stmt **tail = &first;
    while (!compile_failed && lexer_token.kind != TOK_RBRACE && lexer_token.kind != TOK_EOF) {
        Stmt *stmt = parse_statement();
        if (stmt != NULL) {
            *tail = stmt;
            tail = &stmt->next;
        }
    }
    if (!compile_failed && lexer_token.kind == TOK_EOF) {
        syntax_error("expected '}' before end of file");
        ast_free_stmt(first);
        return NULL;
    }
    if (!expect_token(TOK_RBRACE, "'}'")) {
        ast_free_stmt(first);
        return NULL;
    }
    return ast_block(first, line);
}

static Stmt *parse_if(void)
{
    const int line = lexer_token.line;
    advance_token(); /* if */
    if (!expect_token(TOK_LPAREN, "'('")) return NULL;
    Expr *condition = parse_expression(1);
    if (compile_failed) {
        ast_free_expr(condition);
        return NULL;
    }
    if (!expect_token(TOK_RPAREN, "')'")) {
        ast_free_expr(condition);
        return NULL;
    }
    Stmt *then_branch = parse_statement();
    if (compile_failed || then_branch == NULL) {
        ast_free_expr(condition);
        ast_free_stmt(then_branch);
        return NULL;
    }
    Stmt *else_branch = NULL;
    if (lexer_token.kind == TOK_ELSE) {
        advance_token();
        else_branch = parse_statement();
        if (compile_failed || else_branch == NULL) {
            ast_free_expr(condition);
            ast_free_stmt(then_branch);
            ast_free_stmt(else_branch);
            return NULL;
        }
    }
    return ast_if(condition, then_branch, else_branch, line);
}

static Stmt *parse_while(void)
{
    const int line = lexer_token.line;
    advance_token(); /* while */
    if (!expect_token(TOK_LPAREN, "'('")) return NULL;
    Expr *condition = parse_expression(1);
    if (compile_failed) {
        ast_free_expr(condition);
        return NULL;
    }
    if (!expect_token(TOK_RPAREN, "')'")) {
        ast_free_expr(condition);
        return NULL;
    }
    Stmt *body = parse_statement();
    if (compile_failed || body == NULL) {
        ast_free_expr(condition);
        ast_free_stmt(body);
        return NULL;
    }
    return ast_while(condition, body, line);
}

static Stmt *parse_statement(void)
{
    if (compile_failed) return NULL;
    switch (lexer_token.kind) {
        case TOK_LET: return parse_declaration();
        case TOK_PRINT: return parse_print();
        case TOK_IF: return parse_if();
        case TOK_WHILE: return parse_while();
        case TOK_LBRACE: return parse_block();
        case TOK_IDENTIFIER: return parse_assignment();
        default:
            syntax_error("expected a declaration, assignment, print, if, while, or block statement");
            return NULL;
    }
}

static Stmt *parse_program(void)
{
    Stmt *first = NULL;
    Stmt **tail = &first;
    advance_token();
    while (!compile_failed && lexer_token.kind != TOK_EOF) {
        Stmt *stmt = parse_statement();
        if (stmt != NULL) {
            *tail = stmt;
            tail = &stmt->next;
        }
    }
    if (lexer_failed) compile_failed = true;
    if (compile_failed) {
        ast_free_stmt(first);
        return NULL;
    }
    return first;
}

static bool analyze_expr(Expr *expr)
{
    if (expr == NULL || compile_failed) return false;
    switch (expr->kind) {
        case EXPR_INTEGER:
        case EXPR_BOOLEAN:
            return true;
        case EXPR_IDENTIFIER: {
            const int slot = find_symbol(expr->name);
            if (slot < 0) {
                char message[128];
                snprintf(message, sizeof message,
                         "variable '%s' is not declared", expr->name);
                semantic_error(expr->line, message);
                return false;
            }
            expr->slot = slot;
            return true;
        }
        case EXPR_UNARY:
            return analyze_expr(expr->left);
        case EXPR_BINARY:
            if (!analyze_expr(expr->left)) return false;
            return analyze_expr(expr->right);
    }
    return false;
}

static bool analyze_stmt(Stmt *stmt);

static bool analyze_stmt_list(Stmt *stmt)
{
    for (; stmt != NULL; stmt = stmt->next) {
        if (!analyze_stmt(stmt)) return false;
    }
    return true;
}

static bool analyze_stmt(Stmt *stmt)
{
    if (stmt == NULL || compile_failed) return false;
    switch (stmt->kind) {
        case STMT_LET: {
            if (find_symbol(stmt->name) >= 0) {
                char message[128];
                snprintf(message, sizeof message,
                         "variable '%s' is already declared", stmt->name);
                semantic_error(stmt->name_line, message);
                return false;
            }
            if (!analyze_expr(stmt->expr)) return false;
            const int slot = add_symbol(stmt->name, stmt->line);
            if (slot < 0) return false;
            stmt->slot = slot;
            return true;
        }
        case STMT_ASSIGN: {
            const int slot = find_symbol(stmt->name);
            if (slot < 0) {
                char message[128];
                snprintf(message, sizeof message,
                         "variable '%s' is not declared", stmt->name);
                semantic_error(stmt->line, message);
                return false;
            }
            if (!analyze_expr(stmt->expr)) return false;
            stmt->slot = slot;
            return true;
        }
        case STMT_PRINT:
            return analyze_expr(stmt->expr);
        case STMT_IF:
            if (!analyze_expr(stmt->expr)) return false;
            if (!analyze_stmt(stmt->then_branch)) return false;
            return stmt->else_branch == NULL
                   ? true
                   : analyze_stmt(stmt->else_branch);
        case STMT_WHILE:
            if (!analyze_expr(stmt->expr)) return false;
            return analyze_stmt(stmt->body);
        case STMT_BLOCK:
            return analyze_stmt_list(stmt->first);
    }
    return false;
}

static bool analyze_program(Stmt *program)
{
    symbol_count = 0;
    return analyze_stmt_list(program);
}

static bool generate_expr(const Expr *expr)
{
    if (expr == NULL || compile_failed) return false;
    switch (expr->kind) {
        case EXPR_INTEGER:
            emit_instruction(OP_PUSH, expr->value, expr->line);
            break;
        case EXPR_BOOLEAN:
            emit_instruction(OP_PUSH, expr->value ? 1 : 0, expr->line);
            break;
        case EXPR_IDENTIFIER:
            emit_instruction(OP_LOAD, expr->slot, expr->line);
            break;
        case EXPR_UNARY:
            if (!generate_expr(expr->left)) return false;
            emit_instruction(expr->unary_op == UNARY_NEGATE ? OP_NEGATE : OP_NOT,
                             0, expr->line);
            break;
        case EXPR_BINARY:
            if (!generate_expr(expr->left)) return false;
            if (!generate_expr(expr->right)) return false;
            emit_instruction(binary_opcode(expr->binary_op), 0, expr->line);
            break;
    }
    return !compile_failed;
}

static bool generate_stmt(const Stmt *stmt);

static bool generate_stmt_list(const Stmt *stmt)
{
    for (; stmt != NULL; stmt = stmt->next) {
        if (!generate_stmt(stmt)) return false;
    }
    return true;
}

static bool generate_stmt(const Stmt *stmt)
{
    if (stmt == NULL || compile_failed) return false;
    switch (stmt->kind) {
        case STMT_LET:
            if (!generate_expr(stmt->expr)) return false;
            emit_instruction(OP_STORE, stmt->slot, stmt->line);
            return !compile_failed;
        case STMT_ASSIGN:
            if (!generate_expr(stmt->expr)) return false;
            emit_instruction(OP_STORE, stmt->slot, stmt->line);
            return !compile_failed;
        case STMT_PRINT:
            if (!generate_expr(stmt->expr)) return false;
            emit_instruction(OP_PRINT, 0, stmt->line);
            return !compile_failed;
        case STMT_IF: {
            if (!generate_expr(stmt->expr)) return false;
            const int false_jump = emit_instruction(OP_JUMP_IF_FALSE, -1, stmt->line);
            if (false_jump < 0) return false;
            if (!generate_stmt(stmt->then_branch)) return false;
            if (stmt->else_branch != NULL) {
                const int end_jump = emit_instruction(OP_JUMP, -1, stmt->line);
                if (end_jump < 0) return false;
                patch_jump(false_jump, code_count);
                if (!generate_stmt(stmt->else_branch)) return false;
                patch_jump(end_jump, code_count);
            } else {
                patch_jump(false_jump, code_count);
            }
            return true;
        }
        case STMT_WHILE: {
            const size_t loop_start = code_count;
            if (!generate_expr(stmt->expr)) return false;
            const int exit_jump = emit_instruction(OP_JUMP_IF_FALSE, -1, stmt->line);
            if (exit_jump < 0) return false;
            if (!generate_stmt(stmt->body)) return false;
            emit_instruction(OP_JUMP, (int64_t)loop_start, stmt->line);
            if (compile_failed) return false;
            patch_jump(exit_jump, code_count);
            return true;
        }
        case STMT_BLOCK:
            return generate_stmt_list(stmt->first);
    }
    return false;
}

static bool generate_code(const Stmt *program)
{
    return generate_stmt_list(program);
}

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

typedef enum EvalStatus {
    EVAL_OK,
    EVAL_DIVIDE_BY_ZERO,
    EVAL_REMAINDER_BY_ZERO,
    EVAL_OVERFLOW,
    EVAL_NEGATE_OVERFLOW
} EvalStatus;

static EvalStatus evaluate_binary(BinaryOp op, int64_t left, int64_t right,
                                  int64_t *result)
{
    switch (op) {
        case BINARY_ADD:
            return checked_add(left, right, result) ? EVAL_OK : EVAL_OVERFLOW;
        case BINARY_SUBTRACT:
            return checked_subtract(left, right, result) ? EVAL_OK : EVAL_OVERFLOW;
        case BINARY_MULTIPLY:
            return checked_multiply(left, right, result) ? EVAL_OK : EVAL_OVERFLOW;
        case BINARY_DIVIDE:
            if (right == 0) return EVAL_DIVIDE_BY_ZERO;
            if (left == INT64_MIN && right == -1) return EVAL_OVERFLOW;
            *result = left / right;
            return EVAL_OK;
        case BINARY_REMAINDER:
            if (right == 0) return EVAL_REMAINDER_BY_ZERO;
            *result = (left == INT64_MIN && right == -1) ? 0 : left % right;
            return EVAL_OK;
        case BINARY_EQUAL: *result = left == right; return EVAL_OK;
        case BINARY_NOT_EQUAL: *result = left != right; return EVAL_OK;
        case BINARY_LESS: *result = left < right; return EVAL_OK;
        case BINARY_LESS_EQUAL: *result = left <= right; return EVAL_OK;
        case BINARY_GREATER: *result = left > right; return EVAL_OK;
        case BINARY_GREATER_EQUAL: *result = left >= right; return EVAL_OK;
    }
    return EVAL_OVERFLOW;
}

static EvalStatus evaluate_unary(UnaryOp op, int64_t operand, int64_t *result)
{
    switch (op) {
        case UNARY_NEGATE:
            if (operand == INT64_MIN) return EVAL_NEGATE_OVERFLOW;
            *result = -operand;
            return EVAL_OK;
        case UNARY_NOT:
            *result = operand == 0 ? 1 : 0;
            return EVAL_OK;
    }
    return EVAL_OVERFLOW;
}

static const char *eval_status_message(EvalStatus status)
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

static BinaryOp opcode_binary_operator(OpCode op)
{
    switch (op) {
        case OP_ADD: return BINARY_ADD;
        case OP_SUBTRACT: return BINARY_SUBTRACT;
        case OP_MULTIPLY: return BINARY_MULTIPLY;
        case OP_DIVIDE: return BINARY_DIVIDE;
        case OP_REMAINDER: return BINARY_REMAINDER;
        case OP_EQUAL: return BINARY_EQUAL;
        case OP_NOT_EQUAL: return BINARY_NOT_EQUAL;
        case OP_LESS: return BINARY_LESS;
        case OP_LESS_EQUAL: return BINARY_LESS_EQUAL;
        case OP_GREATER: return BINARY_GREATER;
        case OP_GREATER_EQUAL: return BINARY_GREATER_EQUAL;
        default: return BINARY_ADD;
    }
}

static bool literal_value(const Expr *expr, int64_t *value)
{
    if (expr->kind == EXPR_INTEGER || expr->kind == EXPR_BOOLEAN) {
        *value = expr->value;
        return true;
    }
    return false;
}

static bool boolean_result(BinaryOp op)
{
    switch (op) {
        case BINARY_EQUAL:
        case BINARY_NOT_EQUAL:
        case BINARY_LESS:
        case BINARY_LESS_EQUAL:
        case BINARY_GREATER:
        case BINARY_GREATER_EQUAL:
            return true;
        default:
            return false;
    }
}

static Expr *optimize_expr(Expr *expr)
{
    if (expr == NULL) return NULL;
    if (expr->kind == EXPR_UNARY) {
        expr->left = optimize_expr(expr->left);
        int64_t operand = 0;
        int64_t result = 0;
        if (expr->left != NULL
            && literal_value(expr->left, &operand)
            && evaluate_unary(expr->unary_op, operand, &result) == EVAL_OK) {
            Expr *folded = expr->unary_op == UNARY_NOT
                         ? ast_boolean(result != 0, expr->line)
                         : ast_integer(result, expr->line);
            ast_free_expr(expr);
            return folded;
        }
    } else if (expr->kind == EXPR_BINARY) {
        expr->left = optimize_expr(expr->left);
        expr->right = optimize_expr(expr->right);
        int64_t left = 0;
        int64_t right = 0;
        int64_t result = 0;
        if (expr->left != NULL
            && expr->right != NULL
            && literal_value(expr->left, &left)
            && literal_value(expr->right, &right)
            && evaluate_binary(expr->binary_op, left, right, &result) == EVAL_OK) {
            Expr *folded = boolean_result(expr->binary_op)
                         ? ast_boolean(result != 0, expr->line)
                         : ast_integer(result, expr->line);
            ast_free_expr(expr);
            return folded;
        }
    }
    return expr;
}

static void optimize_stmt(Stmt *stmt);

static void optimize_stmt_list(Stmt *stmt)
{
    for (; stmt != NULL; stmt = stmt->next) optimize_stmt(stmt);
}

static void optimize_stmt(Stmt *stmt)
{
    if (stmt == NULL) return;
    switch (stmt->kind) {
        case STMT_LET:
        case STMT_ASSIGN:
        case STMT_PRINT:
            stmt->expr = optimize_expr(stmt->expr);
            break;
        case STMT_IF:
            stmt->expr = optimize_expr(stmt->expr);
            optimize_stmt(stmt->then_branch);
            optimize_stmt(stmt->else_branch);
            break;
        case STMT_WHILE:
            stmt->expr = optimize_expr(stmt->expr);
            optimize_stmt(stmt->body);
            break;
        case STMT_BLOCK:
            optimize_stmt_list(stmt->first);
            break;
    }
}

static void optimize_program(Stmt *program)
{
    optimize_stmt_list(program);
}

static void runtime_error(const Instruction *instruction, const char *message)
{
    report_error(instruction->line, "runtime error", message);
}

static bool vm_push(int64_t stack[], size_t *stack_size, int64_t value,
                    const Instruction *instruction)
{
    if (*stack_size >= BUGZERO_STACK_MAX) {
        runtime_error(instruction, "evaluation stack limit (4,096 values) exceeded");
        return false;
    }
    stack[(*stack_size)++] = value;
    return true;
}

static bool vm_pop(int64_t stack[], size_t *stack_size, int64_t *value,
                   const Instruction *instruction)
{
    if (*stack_size == 0) {
        runtime_error(instruction, "compiler produced an invalid stack operation");
        return false;
    }
    *value = stack[--(*stack_size)];
    return true;
}

static const char *opcode_name(OpCode op)
{
    switch (op) {
        case OP_PUSH: return "PUSH";
        case OP_LOAD: return "LOAD";
        case OP_STORE: return "STORE";
        case OP_ADD: return "ADD";
        case OP_SUBTRACT: return "SUBTRACT";
        case OP_MULTIPLY: return "MULTIPLY";
        case OP_DIVIDE: return "DIVIDE";
        case OP_REMAINDER: return "REMAINDER";
        case OP_NEGATE: return "NEGATE";
        case OP_NOT: return "NOT";
        case OP_EQUAL: return "EQUAL";
        case OP_NOT_EQUAL: return "NOT_EQUAL";
        case OP_LESS: return "LESS";
        case OP_LESS_EQUAL: return "LESS_EQUAL";
        case OP_GREATER: return "GREATER";
        case OP_GREATER_EQUAL: return "GREATER_EQUAL";
        case OP_JUMP: return "JUMP";
        case OP_JUMP_IF_FALSE: return "JUMP_IF_FALSE";
        case OP_PRINT: return "PRINT";
        case OP_HALT: return "HALT";
        default: return "UNKNOWN";
    }
}

static void disassemble(void)
{
    for (size_t i = 0; i < code_count; ++i) {
        const Instruction *instruction = &code[i];
        printf("%04zu  %-16s", i, opcode_name(instruction->op));
        if (instruction->op == OP_PUSH) {
            printf("%" PRId64, instruction->operand);
        } else if (instruction->op == OP_LOAD || instruction->op == OP_STORE) {
            const size_t slot = (size_t)instruction->operand;
            if (slot < symbol_count) printf("%s (slot %zu)", symbols[slot].name, slot);
            else printf("%" PRId64, instruction->operand);
        } else if (instruction->op == OP_JUMP || instruction->op == OP_JUMP_IF_FALSE) {
            printf("%04" PRId64, instruction->operand);
        }
        putchar('\n');
    }
}

static int execute(void)
{
    int64_t *stack = vm_stack;
    int64_t variables[BUGZERO_VARIABLE_MAX] = {0};
    bool initialized[BUGZERO_VARIABLE_MAX] = {false};
    size_t stack_size = 0;
    size_t pc = 0;

    while (pc < code_count) {
        const Instruction *instruction = &code[pc];
        int64_t left = 0;
        int64_t right = 0;
        int64_t result = 0;
        switch (instruction->op) {
            case OP_PUSH:
                if (!vm_push(stack, &stack_size, instruction->operand, instruction)) return EXIT_FAILURE;
                ++pc;
                break;
            case OP_LOAD: {
                const size_t slot = (size_t)instruction->operand;
                if (slot >= symbol_count || !initialized[slot]) {
                    char message[160];
                    snprintf(message, sizeof message, "variable '%s' is read before its declaration runs",
                             slot < symbol_count ? symbols[slot].name : "<invalid>");
                    runtime_error(instruction, message);
                    return EXIT_FAILURE;
                }
                if (!vm_push(stack, &stack_size, variables[slot], instruction)) return EXIT_FAILURE;
                ++pc;
                break;
            }
            case OP_STORE:
                if (!vm_pop(stack, &stack_size, &right, instruction)) return EXIT_FAILURE;
                variables[(size_t)instruction->operand] = right;
                initialized[(size_t)instruction->operand] = true;
                ++pc;
                break;
            case OP_NEGATE:
            case OP_NOT: {
                if (!vm_pop(stack, &stack_size, &right, instruction)) return EXIT_FAILURE;
                const UnaryOp op = instruction->op == OP_NEGATE
                                 ? UNARY_NEGATE : UNARY_NOT;
                const EvalStatus status = evaluate_unary(op, right, &result);
                if (status != EVAL_OK) {
                    runtime_error(instruction, eval_status_message(status));
                    return EXIT_FAILURE;
                }
                if (!vm_push(stack, &stack_size, result, instruction)) return EXIT_FAILURE;
                ++pc;
                break;
            }
            case OP_JUMP:
                pc = (size_t)instruction->operand;
                break;
            case OP_JUMP_IF_FALSE:
                if (!vm_pop(stack, &stack_size, &right, instruction)) return EXIT_FAILURE;
                pc = right == 0 ? (size_t)instruction->operand : pc + 1;
                break;
            case OP_PRINT:
                if (!vm_pop(stack, &stack_size, &right, instruction)) return EXIT_FAILURE;
                printf("%" PRId64 "\n", right);
                ++pc;
                break;
            case OP_ADD:
            case OP_SUBTRACT:
            case OP_MULTIPLY:
            case OP_DIVIDE:
            case OP_REMAINDER:
            case OP_EQUAL:
            case OP_NOT_EQUAL:
            case OP_LESS:
            case OP_LESS_EQUAL:
            case OP_GREATER:
            case OP_GREATER_EQUAL:
                if (!vm_pop(stack, &stack_size, &right, instruction)
                    || !vm_pop(stack, &stack_size, &left, instruction)) return EXIT_FAILURE;
                {
                    const EvalStatus status = evaluate_binary(
                        opcode_binary_operator(instruction->op), left, right, &result);
                    if (status != EVAL_OK) {
                        runtime_error(instruction, eval_status_message(status));
                        return EXIT_FAILURE;
                    }
                }
                if (!vm_push(stack, &stack_size, result, instruction)) return EXIT_FAILURE;
                ++pc;
                break;
            case OP_HALT:
                return EXIT_SUCCESS;
        }
    }
    return EXIT_SUCCESS;
}

static bool dump_tokens(void)
{
    for (;;) {
        (void)yylex();
        if (lexer_failed || lexer_token.kind == TOK_ERROR) return false;
        printf("%4d  %-16s", lexer_token.line, token_name(lexer_token.kind));
        if (lexer_token.kind == TOK_IDENTIFIER) printf("%s", lexer_token.text);
        else if (lexer_token.kind == TOK_INTEGER) printf("%" PRId64, lexer_token.integer);
        putchar('\n');
        if (lexer_token.kind == TOK_EOF) return true;
    }
}

static Stmt *compiled_program = NULL;

static bool compile_source(void)
{
    compiled_program = parse_program();
    if (!compile_failed && analyze_program(compiled_program)) {
        optimize_program(compiled_program);
        if (generate_code(compiled_program)
            && emit_instruction(OP_HALT, 0, yylineno) >= 0) {
            return true;
        }
    }
    ast_free_stmt(compiled_program);
    compiled_program = NULL;
    return false;
}

int main(int argc, char **argv)
{
    bool tokens_only = false;
    bool dump_ast = false;
    bool dump_code = false;
    const char *input_path = NULL;

    if (argc == 3 && strcmp(argv[1], "--tokens") == 0) {
        tokens_only = true;
        input_path = argv[2];
    } else if (argc == 3 && strcmp(argv[1], "--dump-ast") == 0) {
        dump_ast = true;
        input_path = argv[2];
    } else if (argc == 3 && strcmp(argv[1], "--dump-bytecode") == 0) {
        dump_code = true;
        input_path = argv[2];
    } else if (argc == 2) {
        input_path = argv[1];
    } else {
        fprintf(stderr,
                "usage: bugzero [--tokens | --dump-ast | --dump-bytecode] <source.bg>\n");
        return EXIT_FAILURE;
    }

    source_path = input_path;
    yyin = fopen(input_path, "r");
    if (yyin == NULL) {
        perror(input_path);
        return EXIT_FAILURE;
    }

    int status;
    if (tokens_only) {
        status = dump_tokens() ? EXIT_SUCCESS : EXIT_FAILURE;
    } else if (!compile_source()) {
        status = EXIT_FAILURE;
    } else if (dump_ast) {
        ast_dump_program(compiled_program);
        status = EXIT_SUCCESS;
    } else if (dump_code) {
        disassemble();
        status = EXIT_SUCCESS;
    } else {
        status = execute();
    }

    fclose(yyin);
    ast_free_stmt(compiled_program);
    compiled_program = NULL;
    return status;
}
