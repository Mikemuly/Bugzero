# CFG exercise: typed declarations

This grammar addresses the class activity shown in the provided slide. It accepts declarations with a type, an identifier, an optional initializer, and a terminating semicolon. The initializer can use a simple addition expression.

This is a separate grammar exercise from Bugzero's implemented language. Bugzero currently uses `let` declarations and integer values. The CFG below demonstrates the requested typed-declaration syntax; it does not claim that the current executable accepts `int` or `float` declarations.

## Grammar and start symbol

The start symbol is `<program>`:

```bnf
<program> ::= <declaration> <program> | ε

<declaration> ::= <type> IDENTIFIER <initializer> SEMICOLON
<type> ::= TYPE_INT | TYPE_FLOAT
<initializer> ::= ASSIGN <expression> | ε

<expression> ::= <term> <expression_tail>
<expression_tail> ::= PLUS <term> <expression_tail> | ε
<term> ::= IDENTIFIER | INTEGER | LPAREN <expression> RPAREN
```

The grammar uses right recursion for the declaration list and addition tail, which suits recursive-descent parsing. `ε` means the empty string. It allows a declaration to omit initialization and marks the end of the declaration list.

## Tokens and lexemes

| Token | Lexeme or regular expression | Role |
| --- | --- | --- |
| `TYPE_INT` | `int` | Reserved type keyword |
| `TYPE_FLOAT` | `float` | Reserved type keyword |
| `IDENTIFIER` | `[A-Za-z_][A-Za-z0-9_]*` | Variable name |
| `INTEGER` | `[0-9]+` | Decimal integer literal |
| `ASSIGN` | `=` | Optional initializer marker |
| `SEMICOLON` | `;` | Declaration terminator |
| `PLUS` | `+` | Addition operator |
| `LPAREN` | `(` | Opens a grouped expression |
| `RPAREN` | `)` | Closes a grouped expression |

The reserved keywords in this grammar are **`int`** and **`float`**. Their lexer rules appear before the general identifier rule. Flex chooses the longest match, so `int` is a type keyword while `integer` is one complete identifier.

The regular-expression definitions and actions are in [`declaration_activity.l`](declaration_activity.l). The scanner skips whitespace, returns the token names above, and reports unmatched characters as lexical errors. `TYPE_FLOAT` is only a type keyword here; this exercise does not define floating-point literals or runtime type semantics.

For `int total = x + 10;`, the scanner returns:

```text
TYPE_INT(int) IDENTIFIER(total) ASSIGN(=) IDENTIFIER(x) PLUS(+) INTEGER(10) SEMICOLON(;)
```

## Examples accepted by the grammar

```text
int x;
float total;
int count = 10;
int total = x + 10;
```

For `int total = x + 10;`, one derivation is:

```text
<program>
⇒ <declaration> <program>
⇒ <type> IDENTIFIER <initializer> SEMICOLON <program>
⇒ TYPE_INT total ASSIGN <expression> SEMICOLON <program>
⇒ TYPE_INT total <term> <expression_tail> SEMICOLON <program>
⇒ TYPE_INT total x PLUS <term> <expression_tail> SEMICOLON <program>
⇒ TYPE_INT total x PLUS 10 SEMICOLON <program>
⇒ TYPE_INT total x PLUS 10 SEMICOLON
```

## Terminals and nonterminals

- **Terminals:** `TYPE_INT`, `TYPE_FLOAT`, `IDENTIFIER`, `INTEGER`, `ASSIGN`, `SEMICOLON`, `PLUS`, `LPAREN`, and `RPAREN`. The lexer maps source lexemes such as `int`, `total`, and `10` to these tokens.
- **Nonterminals:** `<program>`, `<declaration>`, `<type>`, `<initializer>`, `<expression>`, `<expression_tail>`, and `<term>`. These are grammar categories expanded by production rules.
- **`ε`:** the empty string, used for an omitted initializer or the end of the declaration list. It is not a terminal.

The Flex file can be generated and compiled as a standalone token demonstration:

```sh
flex -o declaration_activity.c declaration_activity.l
cc -std=c11 -Wall -Wextra -Wpedantic declaration_activity.c -o declaration_activity
printf 'int total = x + 10;\n' | ./declaration_activity
```

This command demonstrates lexical recognition. The CFG and derivation demonstrate the syntax accepted by the activity grammar.

On Windows with MSYS2, add the UCRT64 directory to the current PowerShell process's `PATH` before running GCC so its internal compiler tools can load their DLLs:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
& 'C:\msys64\usr\bin\flex.exe' -o declaration_activity.c declaration_activity.l
& 'C:\msys64\ucrt64\bin\gcc.exe' -std=c11 -Wall -Wextra -Wpedantic declaration_activity.c -o declaration_activity.exe
'int total = x + 10;' | .\declaration_activity.exe
```
