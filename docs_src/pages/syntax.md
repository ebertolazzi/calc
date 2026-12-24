# Language reference {#syntax}

[TOC]

## Grammar {#syn_grammar}

From the lowest to the highest precedence:

```
input      := [ statement ] { separator [ statement ] }
separator  := ';' | newline
statement  := name '(' [ id { ',' id } ] ')' '=' statement     function definition
            | name { '[' statement ']' } '=' statement         assignment (right associative)
            | or
or         := and      { '||' and }                            short circuit
and        := equality { '&&' equality }                       short circuit
equality   := relation { ('==' | '!=') relation }
relation   := sum      { ('<' | '<=' | '>' | '>=') sum }
sum        := product  { ('+' | '-') product }
product    := power    { ('*' | '/' | '%') power }
power      := unary    [ ('^' | '**') power ]                   right associative
unary      := ('+' | '-' | '!') unary | primary
primary    := number
            | '(' statement ')'
            | name { '[' statement ']' }                        variable
            | name '(' [ statement { ',' statement } ] ')'       function call
            | 'if' '(' statement ',' statement ',' statement ')'
```

Blanks (space, tab, carriage return, vertical tab, form feed) between tokens
are ignored. A `#` starts a comment that ends at the end of the line.
A `\` as the last character of a line (before an optional comment) joins the
line with the next one.

## Operators {#syn_operators}

| precedence | operator | meaning | associativity | example |
|:-:|:-:|---|:-:|---|
| 1 (lowest) | `;` newline | expression separator | | `a = 1; b = 2` |
| 2  | `=`        | assignment; its value is the assigned value | right | `a = b = 0` |
| 3  | `\|\|`     | logical or (1 or 0) | left | `x < 0 \|\| x > 1` |
| 4  | `&&`       | logical and (1 or 0) | left | `x > 0 && x < 1` |
| 5  | `==` `!=`  | equal, not equal (1 or 0) | left | `n == 3` |
| 6  | `<` `<=` `>` `>=` | comparisons (1 or 0) | left | `Re < 2300` |
| 7  | `+` `-`    | addition, subtraction | left | `10 + 2 - 4` |
| 8  | `*` `/` `%`| multiplication, division, remainder | left | `7 % 3` = 1 |
| 9  | `^` `**`   | power, `pow(x, y)` | right | `2^3^2` = 512 |
| 10 (highest) | `+` `-` `!` | unary plus, minus, logical not | | `--2`, `!x` |
|    | `( )`      | grouping | | `12-(2-2)` = 12 |
|    | `[ ]`      | index of a variable name | | `K[i+1]` |

@note Unary minus binds **tighter** than `^`, so `-2^2` is `(-2)^2 = 4`
(this is the historical behaviour of the library; write `-(2^2)` for `-4`).
On the other hand `2^-1` is `0.5`.

- A value is *true* when it is different from zero; comparisons and logical
  operators give `1` or `0`.
- `&&` and `||` evaluate their right operand only when needed:
  `x != 0 && 1/x > 2` never divides by zero.
- `%` is the remainder of `fmod`: it has the sign of the left operand
  (`-7 % 3` is `-1`).
- Division (and `%`) by an exact zero is an error (`ErrorCode::DivideByZero`),
  also for floating point types. Other operations follow the rules of `T`:
  for example `sqrt(-1)` gives NaN for `double`.

## Conditional expression {#syn_if}

```
if(condition, value_if_true, value_if_false)
```

Only the selected branch is evaluated, so `if(x == 0, 0, 1/x)` is safe and
assignments in the other branch are not executed. Names in the branch that is
not taken are not checked. `if` is not a function: it cannot be redefined by
`set_unary_fun` and friends unless a function named `if` is registered
explicitly.

## Numbers {#syn_numbers}

```
number   := digits [ '.' [digits] ] [ exponent ]
          | '.' digits [ exponent ]
exponent := ('e' | 'E') [ '+' | '-' ] digits
```

Examples: `12`, `0.5`, `.5`, `1.`, `1e-3`, `2.5E+10`.
An exponent without digits (`1e`, `2e+`) and a value out of the range of the
number type (`1e999` for `double`) are errors (`ErrorCode::InvalidNumber`).
There is no implicit multiplication: `2e` is not `2*e`.

## Names {#syn_identifiers}

A name starts with an ASCII letter and continues with letters, digits, `_`
and `@`. Names are case sensitive.

- A name followed by `(` is a **function call**; otherwise it is a
  **variable**. A variable and a function may therefore have the same name
  (`sin = 2; sin(0) + sin` is 2).
- `base@index` and `base[expr]` denote @ref ug_indexed "indexed variables".

## Constants {#syn_constants}

| name | value |
|---|---|
| `pi` | π = 3.14159265358979323846… (`std::numbers::pi_v<T>`) |
| `e`  | e = 2.71828182845904523536… (`std::numbers::e_v<T>`) |

They are **protected**: assigning to them is an error
(`ErrorCode::AssignToConstant`). More constants can be defined with
`set_constant()`; `make_variable("e")` removes the protection.

## Predefined functions {#syn_functions}

Available for every number type:

| function | description | function | description |
|---|---|---|---|
| `abs(x)`   | absolute value              | `pos(x)`     | positive part, `max(x,0)` |
| `neg(x)`   | negative part, `min(x,0)`   | `sqrt(x)`    | square root |
| `sin(x)`   | sine                        | `cos(x)`     | cosine |
| `tan(x)`   | tangent                     | `asin(x)`    | arc sine |
| `acos(x)`  | arc cosine                  | `atan(x)`    | arc tangent |
| `sinh(x)`  | hyperbolic sine             | `cosh(x)`    | hyperbolic cosine |
| `tanh(x)`  | hyperbolic tangent          | `exp(x)`     | exponential |
| `log(x)`   | natural logarithm           | `log10(x)`   | base 10 logarithm |
| `ceil(x)`  | smallest integer ≥ x        | `floor(x)`   | largest integer ≤ x |
| `pow(x,y)` | x raised to y               | `atan2(y,x)` | arc tangent of y/x, in (−π, π] |
| `max(x,…)` | maximum of one or more values | `min(x,…)` | minimum of one or more values |
| `sum(x,…)` | sum of one or more values   | `mean(x,…)`  | arithmetic mean |
| `clamp(x,lo,hi)` | x limited to [lo, hi] (error if hi < lo) | | |

Available for `float`, `double` and `long double`:

| function | description | function | description |
|---|---|---|---|
| `asinh(x)` | inverse hyperbolic sine     | `acosh(x)`   | inverse hyperbolic cosine |
| `atanh(x)` | inverse hyperbolic tangent  | `cbrt(x)`    | cube root |
| `exp2(x)`  | 2 raised to x               | `expm1(x)`   | exp(x) − 1, accurate near 0 |
| `log2(x)`  | base 2 logarithm            | `log1p(x)`   | log(1 + x), accurate near 0 |
| `round(x)` | nearest integer, halves away from zero | `trunc(x)` | integer part |
| `hypot(x,y)` | √(x²+y²) without overflow | `fmod(x,y)`  | remainder of x/y, sign of x |

The one-argument functions call the corresponding function of `<cmath>`.

## Functions defined in the language {#syn_userfun}

```
f(x) = x^2 + 1
dist(x, y) = sqrt(x^2 + y^2)
fact(n) = if(n <= 1, 1, n*fact(n-1))
```

See @ref ug_langfun "the user guide".

## Directives in files {#syn_directives}

Only in files and streams read by `parse_file()` / `parse_stream()`, as a
whole line (`include = 3` is still an ordinary assignment):

```
include "relative/or/absolute/path.calc"   # optional comment
```

## Errors {#syn_errors}

| calc::ErrorCode | cause | example |
|---|---|---|
| `DivideByZero`         | right operand of `/` or `%` is zero | `1/0` |
| `ExpectedOpenPar`      | function name not followed by `(` | `sin 1` |
| `ExpectedClosePar`     | missing `)` | `(1+2`, `sin(1 2)` |
| `ExpectedComma`        | missing `,` between arguments | `max(1 2)` |
| `ExpectedCloseBracket` | missing `]` | `K[1 = 2` |
| `UnknownVariable`      | undefined name or index | `foo + 1`, `K@j` with `j` undefined |
| `BadPosition`          | token not allowed there | `*2`, `max(1,)`, `1 + $` |
| `UnexpectedEnd`        | expression ends where an operand is needed | `1 +`, `a =` |
| `ExpectedSeparator`    | two expressions not separated | `1 2`, `2(3)`, `(1))` |
| `InvalidNumber`        | malformed or out of range literal | `1e`, `1e999` |
| `NestingTooDeep`       | more than `Calculator::max_depth` (256) nested levels: about 84 nested parentheses, or about 35 nested calls of a language function | `((((…))))` |
| `WrongArgumentCount`   | no function with that number of arguments | `sin()`, `clamp(1,2)` |
| `AssignToConstant`     | assignment to a protected constant | `pi = 3` |
| `IncludeError`         | `include` file missing, recursive or malformed | `include "nope.calc"` |
| `FunctionError`        | a function threw an exception, or an error inside a language function | `clamp(1, 2, 0)` |
| `UnknownError`         | any other exception | |
