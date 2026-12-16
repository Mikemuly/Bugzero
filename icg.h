#ifndef BUGZERO_ICG_H
#define BUGZERO_ICG_H

#include "ast.h"
#include "ir.h"

#include <stdbool.h>
#include <stddef.h>

bool icg_generate(const Stmt *program, size_t symbol_count, IRProgram *out_ir);

#endif
