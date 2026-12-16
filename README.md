# Bugzero: language and compiler

Bugzero is a compact language for writing numeric exercises with variables, expressions, decisions, and loops. Its compiler is designed to make the six stages visible: **Flex scans source text into tokens; a parser builds a syntax tree; a semantic pass resolves names and slots; a constant-folding optimizer simplifies literal expressions; a code generator emits stack bytecode; and a small virtual machine executes that bytecode.**

The implementation uses C11 and Flex. The generated `scanner.c` is checked in beside the `.l` source so the generated output can be inspected. Regenerate it with `flex -o scanner.c lexer.l`.

## Project files

| File | Purpose |
| --- | --- |
| `language.md` | Language goals, syntax, rules, and worked examples |
| `grammar.ebnf` | Formal grammar; start symbol is `program` |
| `declaration-activity.bnf`, `declaration-activity.md` | CFG exercise for typed declarations, tokens, reserved words, regexes, and derivation |
| `declaration_activity.l` | Standalone Flex lexer for the declaration grammar exercise |
| `declaration_activity.c` | Generated C scanner for the declaration activity lexer |
| `declaration_activity.exe` | Windows token-dump demonstration build |
| `implementation.md` | Stage-by-stage compiler walkthrough and design decisions |
| `lexer.l` | Flex rules and C actions for token recognition |
| `scanner.c` | C scanner generated from `lexer.l` by Flex |
| `lang.h` | Shared token kinds and token record |
| `ast.h`, `ast.c` | Syntax tree node types, constructors, cleanup, and `--dump-ast` printing |
| `compiler.c` | Parser, semantic analysis, constant folding, bytecode generator, disassembler, and VM |
| `bugzero.exe` | Windows command-line demo build |
| `examples/` | Valid programs and deliberate error examples |
| `tests/` | Smoke checks and exact golden tests for stdout, stderr, and exit codes |
| `build.ps1`, `Makefile` | Windows and Unix-like build entry points |

## Build

Install Flex (or `win_flex`) and a C11 compiler such as GCC or Clang, then run one of:

**Windows PowerShell**

```powershell
./build.ps1
```

**Linux, macOS, or a Unix-like shell**

```sh
make
```

The build regenerates `scanner.c` from `lexer.l`, then compiles `compiler.c`, `ast.c`, and `scanner.c` into `bugzero` (or `bugzero.exe`). If you already have the generated scanner, compile directly with:

```sh
cc -std=c11 -Wall -Wextra -Wpedantic compiler.c ast.c scanner.c -o bugzero
```

## Run the compiler

```sh
./bugzero examples/counter.bg
./bugzero --tokens examples/tokens.bg
./bugzero --dump-ast examples/demo.bg
./bugzero --dump-bytecode examples/counter.bg
```

The first command compiles and executes the program. `--tokens` prints the Flex scanner's token stream. `--dump-ast` prints the syntax tree after semantic analysis and constant folding. `--dump-bytecode` shows the generated instructions without executing them.

In Windows PowerShell, use the same commands with `.\bugzero.exe` in place of `./bugzero`.

For `examples/counter.bg`, output is:

```text
55
```

For `examples/tokens.bg`, the beginning of the token stream is:

```text
   1  LET
   1  IDENTIFIER      answer
   1  ASSIGN
   1  INTEGER         6
   1  STAR
   1  INTEGER         7
   1  SEMICOLON
```

`examples/demo.bg` contains `let result = 4 + 2; print result;`. Its `--dump-bytecode` output starts with `PUSH 6` because constant folding replaces `4 + 2`, while `print 1 / 0;` is deliberately not folded and still fails with a runtime division-by-zero error.

## Run the checks

```sh
make test
```

On Windows, after building, run:

```powershell
./tests/run-tests.ps1
```

The smoke checks cover arithmetic precedence, boolean values, a branch, a loop, token output, folded/unfolded equivalence, and lexical, syntax, and runtime errors. Both test scripts also run the exact golden suite in `tests/golden/`: each case records expected stdout, stderr, and exit code, including mixed lexical/syntax/semantic errors, self-referential declarations, and runtime errors that must not be folded.

## Compiler stages

1. **Lexical analysis:** Flex applies the rules in `lexer.l` (`yylex()` in generated `scanner.c`). It recognizes keywords before the identifier rule, parses decimal integers, handles comments and whitespace, and records a line number for each token.
2. **Syntax analysis:** `compiler.c` (`parse_program()`, `parse_statement()`, `parse_expression()`) builds an AST defined in `ast.h`/`ast.c`. A precedence-climbing expression parser implements the EBNF's operator tiers. Syntax errors keep their existing messages and lines, and parsing stops at the first lexical or syntax error.
3. **Semantic analysis:** `compiler.c` (`analyze_program()`, `analyze_stmt()`, `analyze_expr()`) walks the AST with a global symbol table. It rejects duplicate declarations, undeclared names, and more than 256 variables, and assigns variable slots. A declaration enters the symbol table after its initializer is analyzed, so `let x = x + 1;` still reports an undeclared `x`. Parsing completes before semantic analysis, so syntax errors take priority over semantic errors in mixed-error files; this change is documented in `implementation.md`.
4. **Intermediate code generation:** `compiler.c` (`generate_code()`, `generate_stmt()`, `generate_expr()`, `emit_instruction()`) walks the validated AST and emits the existing stack bytecode with the same opcodes, slots, and jump patching. The 65,536-instruction limit is checked here.
5. **Code optimization:** `compiler.c` (`optimize_program()`, `optimize_expr()`) performs constant folding on all-literal unary and binary operations. It shares `evaluate_binary()`/`evaluate_unary()` with the VM so overflow, division, remainder, and comparison rules cannot diverge; operations that would raise a runtime error are left unfolded. This is a single AST-level optimization that runs before stage 4's bytecode emission, not a separate bytecode optimizer. Because folding only shrinks code and stack use, a program that previously hit the 65,536-instruction limit or the 4,096-value evaluation-stack limit solely through unfolded literals may now succeed; folding cannot create new failures.
6. **Target code generation:** the target is Bugzero's stack VM bytecode. `disassemble()` prints it and `execute()` interprets it. Stages 4 and 6 share the bytecode artifact; there is no native-code backend, which is out of scope for this teaching compiler.

Note that the numbered stage list follows the course order; in the implemented pipeline, semantic analysis runs first, then AST constant folding, then bytecode emission and VM execution.

The formal rules and language behavior are described in [language.md](language.md) and [grammar.ebnf](grammar.ebnf). The test programs are examples of expected valid and invalid inputs; the error examples are intentionally not valid Bugzero programs.
