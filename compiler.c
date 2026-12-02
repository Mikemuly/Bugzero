#include "lang.h"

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

static OpCode binary_opcode(TokenKind kind)
{
    switch (kind) {
        case TOK_PLUS: return OP_ADD;
        case TOK_MINUS: return OP_SUBTRACT;
        case TOK_STAR: return OP_MULTIPLY;
        case TOK_SLASH: return OP_DIVIDE;
        case TOK_PERCENT: return OP_REMAINDER;
        case TOK_EQUAL_EQUAL: return OP_EQUAL;
        case TOK_BANG_EQUAL: return OP_NOT_EQUAL;
        case TOK_LESS: return OP_LESS;
        case TOK_LESS_EQUAL: return OP_LESS_EQUAL;
        case TOK_GREATER: return OP_GREATER;
        case TOK_GREATER_EQUAL: return OP_GREATER_EQUAL;
        default: return OP_HALT;
    }
}

static void parse_expression(int minimum_precedence);

static void parse_primary(void)
{
    if (compile_failed) return;
    const int line = lexer_token.line;
    switch (lexer_token.kind) {
        case TOK_INTEGER: {
            const int64_t value = lexer_token.integer;
            advance_token();
            emit_instruction(OP_PUSH, value, line);
            return;
        }
        case TOK_TRUE:
            advance_token();
            emit_instruction(OP_PUSH, 1, line);
            return;
        case TOK_FALSE:
            advance_token();
            emit_instruction(OP_PUSH, 0, line);
            return;
        case TOK_IDENTIFIER: {
            char name[BUGZERO_IDENTIFIER_MAX + 1];
            strcpy(name, lexer_token.text);
            advance_token();
            const int slot = find_symbol(name);
            if (slot < 0) {
                char message[128];
                snprintf(message, sizeof message, "variable '%s' is not declared", name);
                semantic_error(line, message);
                return;
            }
            emit_instruction(OP_LOAD, slot, line);
            return;
        }
        case TOK_LPAREN:
            advance_token();
            parse_expression(1);
            (void)expect_token(TOK_RPAREN, "')'");
            return;
        default:
            syntax_error("expected an integer, boolean, variable, or parenthesized expression");
            return;
    }
}

static void parse_unary(void)
{
    if (compile_failed) return;
    if (lexer_token.kind == TOK_MINUS || lexer_token.kind == TOK_BANG) {
        const TokenKind operator_kind = lexer_token.kind;
        const int line = lexer_token.line;
        advance_token();
        parse_unary();
        if (!compile_failed) {
            emit_instruction(operator_kind == TOK_MINUS ? OP_NEGATE : OP_NOT, 0, line);
        }
        return;
    }
    parse_primary();
}

static void parse_expression(int minimum_precedence)
{
    parse_unary();
    while (!compile_failed) {
        const TokenKind operator_kind = lexer_token.kind;
        const int operator_precedence = precedence(operator_kind);
        if (operator_precedence < minimum_precedence) break;
        const int line = lexer_token.line;
        advance_token();
        parse_expression(operator_precedence + 1);
        if (!compile_failed) emit_instruction(binary_opcode(operator_kind), 0, line);
    }
}

static void parse_statement(void);

static void parse_declaration(void)
{
    const int line = lexer_token.line;
    advance_token(); /* let */
    if (compile_failed) return;
    if (lexer_token.kind != TOK_IDENTIFIER) {
        syntax_error("expected an identifier after 'let'");
        return;
    }
    char name[BUGZERO_IDENTIFIER_MAX + 1];
    strcpy(name, lexer_token.text);
    if (find_symbol(name) >= 0) {
        char message[128];
        snprintf(message, sizeof message, "variable '%s' is already declared", name);
        semantic_error(lexer_token.line, message);
        return;
    }
    advance_token();
    if (!expect_token(TOK_ASSIGN, "'='")) return;
    parse_expression(1);
    if (!expect_token(TOK_SEMICOLON, "';'")) return;
    const int slot = add_symbol(name, line);
    if (slot >= 0) emit_instruction(OP_STORE, slot, line);
}

static void parse_assignment(void)
{
    const int line = lexer_token.line;
    char name[BUGZERO_IDENTIFIER_MAX + 1];
    strcpy(name, lexer_token.text);
    const int slot = find_symbol(name);
    if (slot < 0) {
        char message[128];
        snprintf(message, sizeof message, "variable '%s' is not declared", name);
        semantic_error(line, message);
        return;
    }
    advance_token();
    if (!expect_token(TOK_ASSIGN, "'='")) return;
    parse_expression(1);
    if (!expect_token(TOK_SEMICOLON, "';'")) return;
    emit_instruction(OP_STORE, slot, line);
}

static void parse_print(void)
{
    const int line = lexer_token.line;
    advance_token();
    parse_expression(1);
    if (!expect_token(TOK_SEMICOLON, "';'")) return;
    emit_instruction(OP_PRINT, 0, line);
}

static void parse_block(void)
{
    if (!expect_token(TOK_LBRACE, "'{'")) return;
    while (!compile_failed && lexer_token.kind != TOK_RBRACE && lexer_token.kind != TOK_EOF) {
        parse_statement();
    }
    if (!compile_failed && lexer_token.kind == TOK_EOF) {
        syntax_error("expected '}' before end of file");
        return;
    }
    (void)expect_token(TOK_RBRACE, "'}'");
}

static void parse_if(void)
{
    advance_token(); /* if */
    if (!expect_token(TOK_LPAREN, "'('") ) return;
    parse_expression(1);
    if (!expect_token(TOK_RPAREN, "')'")) return;
    const int false_jump = emit_instruction(OP_JUMP_IF_FALSE, -1, lexer_token.line);
    parse_statement();
    if (compile_failed) return;
    if (lexer_token.kind == TOK_ELSE) {
        const int end_jump = emit_instruction(OP_JUMP, -1, lexer_token.line);
        patch_jump(false_jump, code_count);
        advance_token();
        parse_statement();
        patch_jump(end_jump, code_count);
    } else {
        patch_jump(false_jump, code_count);
    }
}

static void parse_while(void)
{
    advance_token(); /* while */
    if (!expect_token(TOK_LPAREN, "'('") ) return;
    const size_t loop_start = code_count;
    parse_expression(1);
    if (!expect_token(TOK_RPAREN, "')'")) return;
    const int exit_jump = emit_instruction(OP_JUMP_IF_FALSE, -1, lexer_token.line);
    parse_statement();
    if (compile_failed) return;
    emit_instruction(OP_JUMP, (int64_t)loop_start, lexer_token.line);
    patch_jump(exit_jump, code_count);
}

static void parse_statement(void)
{
    if (compile_failed) return;
    switch (lexer_token.kind) {
        case TOK_LET: parse_declaration(); return;
        case TOK_PRINT: parse_print(); return;
        case TOK_IF: parse_if(); return;
        case TOK_WHILE: parse_while(); return;
        case TOK_LBRACE: parse_block(); return;
        case TOK_IDENTIFIER: parse_assignment(); return;
        default:
            syntax_error("expected a declaration, assignment, print, if, while, or block statement");
            return;
    }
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
        bool arithmetic_ok = true;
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
                if (!vm_pop(stack, &stack_size, &right, instruction)) return EXIT_FAILURE;
                if (right == INT64_MIN) {
                    runtime_error(instruction, "integer overflow in unary negation");
                    return EXIT_FAILURE;
                }
                if (!vm_push(stack, &stack_size, -right, instruction)) return EXIT_FAILURE;
                ++pc;
                break;
            case OP_NOT:
                if (!vm_pop(stack, &stack_size, &right, instruction)) return EXIT_FAILURE;
                if (!vm_push(stack, &stack_size, right == 0 ? 1 : 0, instruction)) return EXIT_FAILURE;
                ++pc;
                break;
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
                switch (instruction->op) {
                    case OP_ADD: arithmetic_ok = checked_add(left, right, &result); break;
                    case OP_SUBTRACT: arithmetic_ok = checked_subtract(left, right, &result); break;
                    case OP_MULTIPLY: arithmetic_ok = checked_multiply(left, right, &result); break;
                    case OP_DIVIDE:
                        if (right == 0) {
                            runtime_error(instruction, "division by zero");
                            return EXIT_FAILURE;
                        }
                        if (left == INT64_MIN && right == -1) arithmetic_ok = false;
                        else result = left / right;
                        break;
                    case OP_REMAINDER:
                        if (right == 0) {
                            runtime_error(instruction, "remainder by zero");
                            return EXIT_FAILURE;
                        }
                        result = (left == INT64_MIN && right == -1) ? 0 : left % right;
                        break;
                    case OP_EQUAL: result = left == right; break;
                    case OP_NOT_EQUAL: result = left != right; break;
                    case OP_LESS: result = left < right; break;
                    case OP_LESS_EQUAL: result = left <= right; break;
                    case OP_GREATER: result = left > right; break;
                    case OP_GREATER_EQUAL: result = left >= right; break;
                    default: break;
                }
                if (!arithmetic_ok) {
                    runtime_error(instruction, "signed 64-bit integer overflow");
                    return EXIT_FAILURE;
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

static bool compile_source(void)
{
    advance_token();
    while (!compile_failed && lexer_token.kind != TOK_EOF) parse_statement();
    if (lexer_failed) compile_failed = true;
    if (!compile_failed) emit_instruction(OP_HALT, 0, yylineno);
    return !compile_failed;
}

int main(int argc, char **argv)
{
    bool tokens_only = false;
    bool dump_code = false;
    const char *input_path = NULL;

    if (argc == 3 && strcmp(argv[1], "--tokens") == 0) {
        tokens_only = true;
        input_path = argv[2];
    } else if (argc == 3 && strcmp(argv[1], "--dump-bytecode") == 0) {
        dump_code = true;
        input_path = argv[2];
    } else if (argc == 2) {
        input_path = argv[1];
    } else {
        fprintf(stderr, "usage: bugzero [--tokens | --dump-bytecode] <source.bg>\n");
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
    } else if (dump_code) {
        disassemble();
        status = EXIT_SUCCESS;
    } else {
        status = execute();
    }

    fclose(yyin);
    return status;
}
