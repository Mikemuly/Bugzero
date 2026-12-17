#include "ast.h"
#include "icg.h"
#include "ir.h"
#include "opt.h"

#include <stdio.h>
#include <string.h>

static int failures;

static void expect_invalid(const char *name, IRProgram *ir)
{
    if (ir_validate(ir)) {
        fprintf(stderr, "FAIL %s: malformed IR was accepted\n", name);
        ++failures;
    } else {
        printf("PASS %s\n", name);
    }
    if (ir_optimize(ir)) {
        fprintf(stderr, "FAIL %s: optimizer accepted malformed IR\n", name);
        ++failures;
    }
    ir_free(ir);
}

static IRInstr copy_temp(IROperand dst, IROperand src)
{
    IRInstr instr;
    memset(&instr, 0, sizeof instr);
    instr.kind = IR_COPY;
    instr.dst = dst;
    instr.src1 = src;
    instr.line = 1;
    return instr;
}

static void test_out_of_range_temp(void)
{
    IRProgram ir;
    ir_init(&ir, 0);
    IROperand invalid = ir_new_temp(&ir);
    invalid.temp_id = ir.next_temp;
    ir_emit(&ir, copy_temp(invalid, ir_const(1, false)));
    expect_invalid("out-of-range temporary", &ir);
}

static void test_use_before_definition(void)
{
    IRProgram ir;
    ir_init(&ir, 0);
    IROperand temp = ir_new_temp(&ir);
    ir_emit(&ir, copy_temp(ir_new_temp(&ir), temp));
    expect_invalid("temporary use before definition", &ir);
}

static void test_self_use(void)
{
    IRProgram ir;
    ir_init(&ir, 0);
    IROperand temp = ir_new_temp(&ir);
    ir_emit(&ir, copy_temp(temp, temp));
    expect_invalid("temporary self-use", &ir);
}

static void test_duplicate_definition(void)
{
    IRProgram ir;
    ir_init(&ir, 0);
    IROperand temp = ir_new_temp(&ir);
    ir_emit(&ir, copy_temp(temp, ir_const(1, false)));
    ir_emit(&ir, copy_temp(temp, ir_const(2, false)));
    expect_invalid("duplicate temporary definition", &ir);
}

static void test_generated_and_optimized_ir(void)
{
    Stmt *program = ast_print(ast_binary(BINARY_ADD,
                                        ast_integer(4, 1), ast_integer(2, 1), 1), 1);
    IRProgram ir;
    if (!icg_generate(program, 0, &ir)) {
        fprintf(stderr, "FAIL generated IR: ICG rejected valid AST\n");
        ++failures;
    } else if (!ir_validate(&ir)) {
        fprintf(stderr, "FAIL generated IR: validator rejected ICG output\n");
        ++failures;
        ir_free(&ir);
    } else if (!ir_optimize(&ir) || !ir_validate(&ir)) {
        fprintf(stderr, "FAIL optimized IR: optimizer output was invalid\n");
        ++failures;
        ir_free(&ir);
    } else {
        printf("PASS generated and optimized IR\n");
        ir_free(&ir);
    }
    ast_free_stmt(program);
}

int main(void)
{
    test_out_of_range_temp();
    test_use_before_definition();
    test_self_use();
    test_duplicate_definition();
    test_generated_and_optimized_ir();
    return failures == 0 ? 0 : 1;
}
