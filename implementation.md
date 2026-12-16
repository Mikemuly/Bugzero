# Bugzero compiler implementation walkthrough

Bugzero is a C11 teaching compiler with a Flex scanner and a stack-based virtual machine. This walkthrough records the inspected architecture and the six-stage pipeline now implemented on `six-stage-compiler`.

## Architecture assessment

The initial assessment was accurate for the original implementation: `compiler.c` parsed and semantically analyzed the AST, optimized expressions in that AST, and walked the AST again to emit VM bytecode. There was no independently represented IR, and the alleged ICG and target-generation responsibilities were coupled. The VM itself only executed bytecode; it did not generate it.

The current implementation separates those responsibilities. The AST remains the parser's output and semantic analysis assigns stable symbol slots to it. A dedicated ICG pass lowers that validated tree to a VM-independent three-address representation. Optimization transforms that representation, and a separate target backend translates it to the existing VM instruction set. The VM and its execution model remain in `compiler.c`.

Three-address code was selected over an expression-only tree or a VM-like stack IR. Bugzero has arithmetic and comparison expressions, unary operators, booleans, assignments, print, blocks, if/else and while. TAC represents expression results with temporaries and represents control flow with labels and jumps, while remaining independent of `PUSH`, `LOAD` and other VM opcodes. An expression-tree IR would need additional control-flow nodes and ownership rules; stack bytecode would make ICG target-specific and preserve the original coupling. A small in-repository IR requires no external framework or dependency.

| Stage | Responsibility and implementation | Input → output |
| --- | --- | --- |
| 1. Lexical analysis | Flex rules in `lexer.l` (generated `scanner.c`), shared token definitions in `lang.h` | Source → tokens with line metadata |
| 2. Syntax analysis | `parse_program()`, `parse_statement()`, and expression parsing in `compiler.c`; AST definitions and ownership in `ast.h`/`ast.c` | Tokens → AST |
| 3. Semantic analysis | `analyze_program()`, `analyze_stmt()`, `analyze_expr()` and the symbol table in `compiler.c` | AST → validated AST with variable slots |
| 4. Intermediate code generation | `icg_generate()` in `icg.c`; representation and validation in `ir.c`/`ir.h` | Validated AST → unoptimized IR |
| 5. Code optimization | `ir_optimize()` in `opt.c`; checked arithmetic in `eval.c` | IR → optimized IR |
| 6. Target code generation | `codegen_generate()` in `codegen.c`; VM instruction types in `vm.h` | Optimized IR → Bugzero VM bytecode |

The VM execution loop in `compiler.c` consumes the bytecode and produces program output. It is a runtime after the six compiler stages, not a code-generation stage. No native machine code or LLVM is involved.

## Stage 1: Lexical analysis

`lexer.l` defines the Flex patterns and actions. Keywords precede the general identifier rule; Flex's longest-match rule recognizes multi-character operators such as `==`. Whitespace and comments are consumed without tokens. Decimal integers are checked against the signed 64-bit range, identifiers are limited to 63 characters, and token records retain source lines. `scanner.c` is generated from this source with `flex -o scanner.c lexer.l`.

## Stage 2: Syntax analysis

`compiler.c` calls `yylex()` through `advance_token()`. `parse_program()` reads statements and `parse_statement()` dispatches declarations, assignments, print, if, while, and blocks. Expression parsing uses precedence climbing; `parse_unary()` and `parse_primary()` handle unary operators, literals, identifiers and grouping. The parser constructs AST nodes instead of emitting code. AST constructors, cleanup and display live in `ast.c`.

Parsing completes before semantic analysis. Lexical or syntax errors therefore take priority over semantic errors later in the source. Among parse errors, the first error reached while scanning on demand is reported.

## Stage 3: Semantic analysis

`analyze_program()` walks the AST and uses the compiler's symbol table. It rejects duplicate declarations and undeclared identifiers, enforces the 256-variable limit, and assigns each declaration and identifier a stable slot. A declaration initializer is analyzed before its name is added, so `let x = x + 1;` remains an undeclared-name error. The AST carries those slots into ICG; the backend does not redo name resolution.

The VM also tracks whether each slot has been initialized. A declaration skipped by control flow can therefore still produce the existing runtime diagnostic if its value is later read.

## Stage 4: Intermediate code generation

`icg_generate()` in `icg.c` consumes the semantically validated AST. It emits `IRProgram` instructions defined in `ir.h`; `ir.c` owns dynamic instruction storage, operand constructors, validation and textual output. Operands are constants (with boolean metadata), named variables (with semantic slot), or numbered temporaries. Instructions represent copy, unary and binary operations, print, labels, unconditional jumps and conditional jumps. Each instruction retains a source line. No VM opcode appears in this representation.

Expression traversal emits operations into temporaries while preserving left-to-right evaluation. The generator materializes a leaf left operand when a compound right operand follows, so any runtime read error is observed in source evaluation order. Declarations and assignments copy their result to the symbol's slot. If/else and while use labels and jumps; blocks lower their statements in order.

For `examples/demo.bg`:

```text
  t1 = 4 + 2
  result = t1
  print result
```

The ICG validates operands and ensures every referenced label is defined. Generation failures release the partially built IR.

## Stage 5: Code optimization

`ir_optimize()` in `opt.c` folds constant unary and binary operations in the IR, removes unused pure temporary copies, and propagates adjacent single-use copies. It does not perform variable constant propagation across assignments or control-flow edges, so runtime-dependent expressions remain runtime-dependent. Basic-block boundaries prevent temporary facts from being carried through labels and jumps.

The optimizer and VM use the checked helpers in `eval.c`. Thus signed addition, subtraction and multiplication overflow, division by zero, remainder by zero, `INT64_MIN / -1`, `INT64_MIN % -1`, comparisons, and unary negation follow the same rules. A failing constant operation is left unfolded; for example, the IR for `1 / 0` remains an operation and the VM reports the runtime error at its source line.

For the same demo, optimized IR is:

```text
  result = 6
  print result
```

`--dump-ir` displays the output of stage 4. `--dump-optimized-ir` displays the output of stage 5. Neither command executes the program.

## Stage 6: Target code generation

`codegen_generate()` in `codegen.c` consumes only `IRProgram`; it does not inspect AST nodes. It maps constants to VM pushes, variables to slot loads/stores, arithmetic and comparisons to existing VM operations, and IR labels to bytecode addresses. Each expression temporary is represented by a pending value on the VM stack; the backend checks temporary consumption order and requires a balanced stack at labels, jumps and end of program. Jump operands are patched after label addresses are known. Source lines pass through to bytecode for runtime diagnostics, and the backend appends `HALT`.

The output for the demo is:

```text
0000  PUSH            6
0001  STORE           result (slot 0)
0002  LOAD            result (slot 0)
0003  PRINT
0004  HALT
```

`disassemble()` in `compiler.c` prints bytecode for both inspection options. `--dump-bytecode` follows the normal path through `ir_optimize()` and displays optimized bytecode. `--dump-unoptimized-bytecode` skips `ir_optimize()`, sends the generated IR directly to the same `codegen_generate()` backend, and displays the resulting bytecode. Neither inspection option executes the program. Normal execution uses optimized bytecode; the VM's `execute()` loop runs it and the demo prints `6`. Bugzero targets its own VM bytecode; it does not generate native instructions.

## Pipeline and inspection commands

The complete flow is:

```text
source → tokens → AST → semantically validated AST → unoptimized IR
       → optimized IR → VM bytecode → VM execution → output
```

For the single example `let result = 4 + 2; print result;`, inspect each requested representation with:

```sh
./bugzero --tokens examples/demo.bg
./bugzero --dump-ast examples/demo.bg
./bugzero --dump-ir examples/demo.bg
./bugzero --dump-optimized-ir examples/demo.bg
./bugzero --dump-unoptimized-bytecode examples/demo.bg
./bugzero --dump-bytecode examples/demo.bg
./bugzero examples/demo.bg
```

These commands show the tokens, AST, `t1 = 4 + 2` TAC, folded `result = 6` TAC, unoptimized VM bytecode, optimized VM bytecode, and final output `6`. For the demo, unoptimized bytecode starts with `PUSH 4`, `PUSH 2`, `ADD`; optimized bytecode starts with `PUSH 6`. Both inspection commands display instructions without executing them. Normal invocation automatically runs all compiler stages, optimizes the IR, generates bytecode, and executes it in the VM.

## Build and regression checks

On Unix-like systems, `make` regenerates `scanner.c` from `lexer.l` and builds all compiler components. `make test` runs smoke checks and the exact golden suite in `tests/golden/`. The build compiles the listed C sources with C11 warnings enabled. Windows uses `build.ps1` and `tests/run-tests.ps1`.

The 65,536-instruction limit is enforced by target code generation. Runtime stack limits, initialization checks, arithmetic diagnostics, and program output remain VM behavior. The ICG and optimizer do not execute source programs.
