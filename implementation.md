# Bugzero compiler implementation walkthrough

This note follows one source file through the implementation. The code is split into three authored components: `lexer.l` describes the Flex scanner, `lang.h` defines the shared token record, and `compiler.c` implements parsing, code generation, and execution. Flex generates `scanner.c` from the `.l` file.

## 1. Flex reads characters and returns tokens

The lexer rules are ordered from specific forms to general forms. Literal keyword rules (`"let"`, `"while"`, and the rest) appear before `{IDENT}`, so a complete keyword becomes its own token while `letter` or `while_count` stays an identifier. Flex also selects the longest matching rule, which makes `==` one token rather than two assignment tokens.

The named patterns in `lexer.l` define the regular-expression layer:

```lex
IDENT_START [A-Za-z_]
IDENT_CONT  [A-Za-z0-9_]
IDENT       {IDENT_START}{IDENT_CONT}*
INTEGER     [0-9]+
```

Rules for whitespace and comments consume input without returning tokens. The integer action converts the text with `strtoll` and reports a lexical error if it exceeds the maximum positive signed 64-bit value. The identifier action enforces the 63-character limit and copies the spelling into `lexer_token`. The scanner also retains the current line for diagnostics.

Run `flex -o scanner.c lexer.l` (or `win_flex -o scanner.c lexer.l` on Windows). The generated file implements `yylex()`. It returns a `TokenKind` and fills the shared `lexer_token` record declared in `lang.h`.

## 2. The parser checks grammar and names

`compiler.c` calls `yylex()` through `advance_token()`. `parse_statement()` dispatches based on the next token to a declaration, assignment, print, branch, loop, or block routine. These routines consume their required punctuation (`=`, parentheses, braces, and semicolons) with `expect_token()`.

Expressions use a precedence-climbing parser. `parse_unary()` handles prefix `-` and `!`; `parse_primary()` handles values, names, and parentheses; `precedence()` assigns each binary operator to the same tier shown in `grammar.ebnf`. The parser compiles as it parses, so it does not build a separate syntax tree.

The symbol table is global and source ordered. A `let` declaration adds one unique name after its initializer is parsed. Assignments and variable expressions must find an existing name. A branch can reserve a name that is not initialized at runtime if its declaration is skipped; the VM checks that case when the name is read.

## 3. The compiler emits stack instructions

Each parsed expression leaves one integer on the VM stack. For `let answer = 6 * 7;`, the key instructions are:

```text
PUSH 6
PUSH 7
MULTIPLY
STORE answer
```

The multiplication instruction pops its two inputs and pushes their product. `STORE` removes that result from the stack and writes it to the variable slot. A later `print answer;` emits `LOAD answer` followed by `PRINT`.

For an `if`, the compiler emits `JUMP_IF_FALSE` with a placeholder destination, compiles the then-branch, and patches the destination to the following code (or to an `else` branch). A `while` records its first instruction, emits a conditional exit jump, compiles the body, and jumps back to the condition. `--dump-bytecode` prints these instructions without running them.

## 4. The VM executes and checks operations

`execute()` maintains an integer stack, a fixed set of variable slots, and an initialization flag for each slot. Arithmetic and comparison instructions pop operands, compute a result, and push it. Comparisons and `!` return `1` or `0`. `JUMP_IF_FALSE` uses zero as false; `JUMP` updates the instruction pointer. `PRINT` writes one signed integer and a newline.

Before the C operation can overflow, addition, subtraction, multiplication, and negation check their bounds. Division and remainder check for zero. The division case `INT64_MIN / -1` is also rejected. Stack overflow, invalid compiler stack state, and reads from a skipped declaration produce runtime diagnostics.

## 5. Errors are reported at the right stage

| Stage | Example | Result |
| --- | --- | --- |
| Lexical analysis | `print 1 @ 2;` | unexpected-character error |
| Parsing | `let broken = ;` | expected-expression syntax error |
| Semantic analysis | `print missing;` | undeclared-name error |
| Execution | `print 42 / 0;` | division-by-zero runtime error |
| Execution | `print 9223372036854775807 + 1;` | signed overflow runtime error |

Errors include the source path and line where the scanner, parser, semantic check, or VM detected the problem. Compilation stops after the first error so one malformed token does not cascade into misleading parser errors.

## 6. Reproduce the demonstration

From this directory, first build with Flex and a C11 compiler:

```sh
flex -o scanner.c lexer.l
cc -std=c11 -Wall -Wextra -Wpedantic compiler.c scanner.c -o bugzero
```

Then run:

```sh
./bugzero --tokens examples/tokens.bg
./bugzero --dump-bytecode examples/counter.bg
./bugzero examples/counter.bg
```

The final command prints `55`. The test scripts exercise valid arithmetic, comparisons, comments, a branch, a loop, and token output, along with malformed input and runtime failures. Use `build.ps1` and `tests/run-tests.ps1` on Windows, or `make` and `make test` in a Unix-like shell.
