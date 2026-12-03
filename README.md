# Bugzero: language and compiler

Bugzero is a compact language for writing numeric exercises with variables, expressions, decisions, and loops. Its compiler is designed to make the stages visible: **Flex (Fast Lexical Analyzer Generator) scans source text into tokens; a recursive-descent compiler parses and checks those tokens; the compiler emits stack instructions; a small virtual machine executes them.**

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
| `implementation.md` | Stage-by-stage compiler walkthrough |
| `lexer.l` | Flex rules and C actions for token recognition |
| `scanner.c` | C scanner generated from `lexer.l` by Flex |
| `lang.h` | Shared token kinds and token record |
| `compiler.c` | Recursive-descent parser, bytecode compiler, disassembler, and VM |
| `bugzero.exe` | Windows command-line demo build |
| `examples/` | Valid programs and deliberate error examples |
| `tests/` | Smoke checks for output, tokens, and errors |
| `build.ps1`, `Makefile` | Windows and Unix-like build entry points |

## Build

Install Flex (or `win_flex`) and a C11 compiler such as GCC or Clang, then run one of:

**Windows PowerShell**

```powershell
cd outputs/bugzero
./build.ps1
```

**Linux, macOS, or a Unix-like shell**

```sh
cd outputs/bugzero
make
```

The build regenerates `scanner.c` from `lexer.l`, then compiles `compiler.c` and `scanner.c` into `bugzero` (or `bugzero.exe`). If you already have the generated scanner, compile directly with:

```sh
cc -std=c11 -Wall -Wextra -Wpedantic compiler.c scanner.c -o bugzero
```

## Run the compiler

```sh
./bugzero examples/counter.bg
./bugzero --tokens examples/tokens.bg
./bugzero --dump-bytecode examples/counter.bg
```

The first command compiles and executes the program. `--tokens` prints the Flex scanner's token stream. `--dump-bytecode` shows the instructions the parser and compiler produced without executing them.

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

## Run the checks

```sh
make test
```

On Windows, after building, run:

```powershell
./tests/run-tests.ps1
```

The checks cover arithmetic precedence, boolean values, a branch, a loop, token output, and lexical, syntax, and runtime errors.

## Compiler stages

1. **Lexical analysis:** Flex applies the regular expressions in `lexer.l`. It recognizes keywords before the identifier rule, parses decimal integers, handles comments and whitespace, and records a line number for each token.
2. **Parsing:** `compiler.c` reads one token at a time. Statement routines recognize declarations, assignments, `print`, blocks, `if`/`else`, and `while`. A precedence-climbing expression parser implements the EBNF's operator tiers and emits bytecode directly, without building a separate syntax tree.
3. **Semantic checks:** the compiler rejects duplicate declarations and uses of names that have not been declared in source order. It also bounds identifiers, variables, and bytecode size.
4. **Code generation:** each expression becomes stack operations. Branches and loops use jump instructions; jump destinations are patched after their bodies are compiled.
5. **Execution:** the VM owns an integer stack and variable slots. It checks division by zero, signed integer overflow, uninitialized reads, and stack limits at runtime.

The formal rules and language behavior are described in [language.md](language.md) and [grammar.ebnf](grammar.ebnf). The test programs are examples of expected valid and invalid inputs; the error examples are intentionally not valid Bugzero programs.
