# The Bugzero language

## Purpose

Bugzero is a small teaching language for numeric algorithms. It gives a compiler course a compact path from source characters to tokens, grammar checks, stack bytecode, and execution. It is intentionally limited to signed 64-bit integers and structured control flow.

## A complete example

```bugzero
// Sum integers from 1 to 10.
let total = 0;
let i = 1;
while (i <= 10) {
    total = total + i;
    i = i + 1;
}
print total;
```

The program prints `55`. `let` introduces a name; assignments update it; braces group statements; `while` repeats its body as long as the condition is nonzero; and `print` writes one integer per line.

## Lexical elements

| Element | Rule | Examples |
| --- | --- | --- |
| Identifier | ASCII letter or `_`, followed by letters, digits, or `_`; at most 63 characters | `total`, `_limit2` |
| Integer | One or more decimal digits with a value from `0` through `9223372036854775807`; unary `-` forms negative values | `0`, `922` |
| Keywords | `let`, `print`, `if`, `else`, `while`, `true`, `false` | `while` |
| Arithmetic operators | `+`, `-`, `*`, `/`, `%` | `total + i` |
| Comparison operators | `==`, `!=`, `<`, `<=`, `>`, `>=` | `i <= 10` |
| Unary operators | `-`, `!` | `-4`, `!done` |
| Delimiters | `(`, `)`, `{`, `}`, `;` | `print (2 + 3);` |
| Assignment | `=` | `i = i + 1;` |
| Comments | `//` to line end or `/* ... */` | `// note` |

Whitespace separates tokens but has no effect on program meaning. Keywords are reserved and cannot be used as identifiers. Bugzero has no strings, functions, arrays, floating point values, or logical `&&`/`||` operators.

The magnitude `9223372036854775808` is rejected as a literal. The minimum signed 64-bit value can be formed with the expression `-9223372036854775807 - 1`.

## Statements and rules

```bugzero
let name = expression;
name = expression;
print expression;
if (expression) statement else statement
while (expression) statement
{ statement ... }
```

The `else` branch is optional. `if` and `while` conditions use integer truthiness: zero is false and every nonzero value is true. `true` and `false` are literals for `1` and `0`. Comparisons and `!` also produce `1` or `0`.

Each declaration name may appear once in the program. Names share a program-wide namespace, and a name must be declared earlier in source order before an expression or assignment refers to it. A declaration inside a block is visible after that declaration in source order; if control skips its initialization and a later path reads it, the VM reports an uninitialized read. Assignment statements do not declare names.

## Expression precedence

From highest to lowest; operators at the same tier group from left to right. Unary `-` and `!` group from right to left.

| Level | Operators | Example |
| --- | --- | --- |
| 1 | unary `-`, `!` | `-(1 + 2)`, `!false` |
| 2 | `*`, `/`, `%` | `6 * 7 % 5` |
| 3 | `+`, `-` | `1 + 2 * 3` is `7` |
| 4 | `<`, `<=`, `>`, `>=` | `score >= 70` |
| 5 | `==`, `!=` | `answer != 0` |

Parentheses can make grouping explicit. Integer division truncates toward zero; remainder follows C integer remainder rules. Arithmetic overflow, division by zero, and remainder by zero are runtime errors.

## Worked examples

Arithmetic:

```bugzero
let result = 7 + 2 * 3;
print result;           // 13
print !(result == 13);  // 0
```

Branch:

```bugzero
let score = 81;
if (score >= 70) {
    print 1;
} else {
    print 0;
}
```

The complete formal grammar is in `grammar.ebnf`, whose start symbol is `program`.
