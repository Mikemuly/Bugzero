# Bugzero compiler implementation walkthrough

Bugzero is a teaching compiler for a small integer language. It is written in C11 with a Flex scanner. The pipeline is deliberately split into six visible stages:

| Stage | File and entry points | Coverage in this repository |
| --- | --- | --- |
| 1. Lexical analysis | `lexer.l` (and generated `scanner.c`), `yylex()` | Complete for the current language |
| 2. Syntax analysis | `compiler.c`: `parse_program()`, `parse_statement()`, `parse_expression()`; `ast.h`/`ast.c` | Complete; builds an AST |
| 3. Semantic analysis | `compiler.c`: `analyze_program()`, `analyze_stmt()`, `analyze_expr()`; `find_symbol()`, `add_symbol()` | Complete for the current checks |
| 4. Intermediate code generation | `compiler.c`: `generate_code()`, `generate_stmt()`, `generate_expr()`, `emit_instruction()`, `patch_jump()` | Complete; emits stack bytecode from the AST |
| 5. Code optimization | `compiler.c`: `optimize_program()`, `optimize_expr()`; shared `evaluate_binary()`, `evaluate_unary()` | Partial: one AST-level optimization (constant folding); no bytecode-level passes |
| 6. Target code generation | `compiler.c`: `disassemble()`, `execute()`; target is the stack VM bytecode | Partial: target shares the bytecode emitted by stage 4; there is no separate native-code backend |

`lexer.l` describes the Flex scanner, `lang.h` defines the shared token record, `ast.h` and `ast.c` define, free, and print the syntax tree, and `compiler.c` implements parsing, semantic analysis, constant folding, bytecode generation, disassembly, and the VM. Flex generates `scanner.c` from `lexer.l`.

## Stage 1: Lexical analysis

The lexer rules are ordered from specific forms to general forms. Literal keyword rules (`"let"`, `"while"`, and the rest) appear before `{IDENT}`, so a complete keyword becomes its own token while `letter` or `while_count` stays an identifier. Flex also selects the longest matching rule, which makes `==` one token rather than two assignment tokens.

The named patterns in `lexer.l` define the regular-expression layer:

```lex
IDENT_START [A-Za-z_]
IDENT_CONT  [A-Za-z0-9_]
IDENT       {IDENT_START}{IDENT_CONT}*
INTEGER     [DIGIT]+
```

Rules for whitespace and comments consume input without returning tokens. The integer action converts the text with `strtoll` and reports a lexical error if it exceeds the maximum positive signed 64-bit value. The identifier action enforces the 63-character limit and copies the spelling into `lexer_token`. The scanner also retains the current line for diagnostics in `lang.h`'s `Token` record.

Run `flex -o scanner.c lexer.l` (or `win_flex -o scanner.c lexer.l` on Windows). The generated file implements `yylex()`. It returns a `TokenKind` and fills the shared `lexer_token` record.

## Stage 2: Syntax analysis

`compiler.c` calls `yylex()` through `advance_token()`. `parse_program()` reads statements until `TOK_EOF`, and `parse_statement()` dispatches to `parse_declaration()`, `parse_assignment()`, `parse_print()`, `parse_if()`, `parse_while()`, or `parse_block()`. These routines consume their required punctuation (`=`, parentheses, braces, and semicolons) with `expect_token()` and build AST nodes from `ast.h` instead of emitting instructions.

Expressions use a precedence-climbing parser in `parse_expression()`. `parse_unary()` handles prefix `-` and `!`; `parse_primary()` handles values, names, and parentheses. `precedence()` assigns each binary operator to the same tier shown in `grammar.ebnf`. Parentheses group the tree without adding a separate node. Each AST node records the source line needed by later diagnostics and bytecode line numbers.

The parser no longer compiles as it parses. Syntax errors keep their existing messages and line numbers, and parsing stops at the first lexical or syntax error. Only `parse_*` creates tree nodes; semantic checks happen in stage 3.

## Stage 3: Semantic analysis

`analyze_program()` walks the finished AST with the global symbol table (`symbols[]`, `find_symbol()`, `add_symbol()`). Slots are assigned in declaration order and stored on the corresponding AST nodes so code generation can use them later.

`analyze_stmt()` and `analyze_expr()` implement the checks that used to run inside the parser:

- A duplicate declaration is reported at the declared name.
- An undeclared variable in an expression or assignment target is reported at the identifier or assignment line.
- A program may declare at most 256 variables.
- A declaration's initializer is analyzed before the name is added to the symbol table. Therefore `let x = x + 1;` still reports that `x` is not declared. The duplicate-name check runs before the initializer, preserving the old order (`let value = 1; let value = z;` still reports the duplicate).

The first semantic error stops compilation. A branch can reserve a name that is not initialized at runtime if its declaration is skipped; the VM checks that case when the name is read.

### Decision: error priority in mixed-error files

**Syntax and lexical errors take priority over semantic errors.** Parsing completes before semantic analysis runs. If parsing reaches a lexical or syntax error, no semantic analysis happens and that parse error is reported. Among lexical and syntax errors, the first one reached during parsing still wins because the scanner remains on demand and there is no whole-file token pre-pass.

This is a deliberate output change from the old parser, which mixed semantic checks into parsing and could report a semantic error before a later syntax error. For example, a semantic error on line 2 followed by a syntax error on line 3 now reports the line 3 syntax error. The exact golden files in `tests/golden/` record this new output. `let x = x + 1;` keeps its previous result.

A code-generation error (the 65,536-instruction limit) also follows semantic analysis now, since it is detected after the AST has been validated.

## Stage 4: Intermediate code generation

`generate_code()` walks the validated, optimized AST and emits the existing stack instructions through `generate_stmt()` and `generate_expr()`. Each expression leaves one integer on the VM stack. For `let answer = 6 * 7;`, the key instructions are:

```text
PUSH 6
PUSH 7
MULTIPLY
STORE answer
```

The multiplication instruction pops its two inputs and pushes their product. `STORE` removes that result from the stack and writes it to the variable slot assigned during semantic analysis. A later `print answer;` emits `LOAD answer` followed by `PRINT`.

For an `if`, `generate_stmt()` emits `JUMP_IF_FALSE` with a placeholder destination, generates the then-branch, and patches the destination to the following code (or to an `else` branch) with `patch_jump()`. A `while` records its first instruction, emits a conditional exit jump, generates the body, and jumps back to the condition. Slot numbers and instruction order match the old compiler for every node the optimizer leaves unchanged. Programs containing foldable literal expressions have shorter instruction sequences because folding runs before emission.

The `program is too large (maximum 65,536 instructions)` check stays in `emit_instruction()`. Its diagnostic category is unchanged so existing output stays stable.

## Stage 5: Code optimization

The one optimization is constant folding in `optimize_program()` and `optimize_expr()`. It folds a unary or binary operation only when all operands are integer or boolean literals. Folding is bottom-up, so `7 + 2 * 3` becomes `PUSH 13`. For `examples/demo.bg`, `4 + 2` becomes `PUSH 6`; `examples/arithmetic.bg` and `examples/tokens.bg` fold literal arithmetic in the same way.

Folding shares the VM's arithmetic and comparison rules through `evaluate_binary()` and `evaluate_unary()`, which `execute()` also calls. The shared helpers keep the checked addition, subtraction, and multiplication, the `INT64_MIN / -1` overflow, the `INT64_MIN % -1` result of `0`, division and remainder by zero, and unary negation overflow identical between compile time and runtime.

If an operation would fail at runtime (`division by zero`, `remainder by zero`, signed overflow, or unary negation overflow), `optimize_expr()` leaves the node unfolded. The program still reports the same runtime error at the same line. For example, `print 1 / 0;` is still a runtime error and is not folded.

The optimizer runs on the AST after semantic analysis and before bytecode generation. In course-stage terms this is an AST-level optimization placed before stage 4's emission; there is no separate bytecode optimization pass. `--dump-ast` prints the tree after optimization, which shows folded literals and unchanged nodes for operations that would fail at runtime.

Because folding happens before emission and only reduces instruction count and stack depth, it can relax two existing resource-limit failures. A program that previously exceeded the 65,536-instruction limit only because literal expressions were not folded can now fit and run, and a deeply nested literal expression that previously exceeded the 4,096-value evaluation stack can now fold to one value and run. Folding never increases code size or stack use, so it cannot introduce a new limit failure. The limits, messages, and checks themselves are unchanged; no artificial rule refuses a fold to preserve an old limit failure.

## Stage 6: Target code generation

The target is Bugzero's stack-based VM bytecode. `disassemble()` prints the emitted instructions for `--dump-bytecode`, and `execute()` interprets them with an integer stack, fixed variable slots, and initialization flags.

Native code generation is out of scope for this project. The course requires a six-stage teaching compiler and the existing VM already defines the observable execution, error messages, and stack-limit behavior; a native backend would add target architecture, calling-convention, and runtime-support scope without changing the language. Stages 4 and 6 therefore share the bytecode artifact: there is no separate lowering pass from intermediate code to native code, and the stage table above says so rather than claiming a distinct target emitter.

## Errors by stage

| Stage | Example | Result |
| --- | --- | --- |
| Lexical analysis | `print 1 @ 2;` | unexpected-character error |
| Syntax analysis | `let broken = ;` | expected-expression syntax error |
| Syntax before semantics | semantic error on line 2, syntax error on line 3 | line 3 syntax error |
| Semantic analysis | `print missing;` | undeclared-name error |
| Code generation | more than 65,536 instructions | program-too-large error |
| Execution | `print 42 / 0;` | division-by-zero runtime error |
| Execution | `print 9223372036854775807 + 1;` | signed overflow runtime error |

Errors include the source path and line where the scanner, parser, semantic check, code generator, or VM detected the problem. Compilation stops after the first error so one malformed token does not cascade into misleading parser errors. The 65,536-instruction and 4,096-value stack limits still apply, but constant folding can reduce a program's instruction count or stack depth enough that a program which previously hit one of those limits now succeeds.

## Reproduce the demonstration

From this directory, first build with Flex and a C11 compiler:

```sh
flex -o scanner.c lexer.l
cc -std=c11 -Wall -Wextra -Wpedantic compiler.c ast.c scanner.c -o bugzero
```

Then run:

```sh
./bugzero --tokens examples/tokens.bg
./bugzero --dump-ast examples/demo.bg
./bugzero --dump-bytecode examples/demo.bg
./bugzero examples/counter.bg
```

The final command prints `55`. `tests/run-tests.sh` runs the smoke checks and delegates to `tests/run-golden.sh`, which compares stdout, stderr, and exit status byte-for-byte against `tests/golden/expected/`. `--tokens`, execution, and `--dump-bytecode`/`--dump-ast` outputs are covered. Use `build.ps1` and `tests/run-tests.ps1` on Windows.
