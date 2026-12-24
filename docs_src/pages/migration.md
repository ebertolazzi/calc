# Migrating from 5.x {#migration}

[TOC]

Version 6 keeps the interface of version 5, so most programs compile
unchanged with `-std=c++20`. This page lists what may require attention.

## Build {#mig_build}

- C++20 is required.
- The header moved from `src/calc.hh` to `include/calc.hh`
  (`#include "calc.hh"` is unchanged; update `-I` paths).
- The old `makefile` has been replaced by CMake + Rake (@ref building).

## Source compatibility {#mig_source}

| 5.x | 6.0 |
|---|---|
| `calc_load::Calculator`, `calc_defs::Calculator` | still available; the new name is `calc::Calculator` |
| `parse(char const *)`, `parse(std::string const &)` | `parse(std::string_view)`, same semantics (`true` = error) |
| `Func1`, `Func2` were function pointers | now `std::function`: lambdas and functors are accepted; existing function pointers still work |
| `set_unary_fun(name, Func1)` | accepts any callable `T(T)`, also `T(T const &)` |
| `parse_file(...)` returned `void` | returns `bool` (`true` = error); the name is a `std::filesystem::path` |
| `get(name, ok)` | unchanged; added `std::optional<T> get(name)` |
| `variables_merge(map_real const &)` | accepts any range of name/value pairs |
| copy constructor and assignment were disabled | `Calculator` is copyable and movable |
| `using namespace std` inside `calc_defs` | removed: qualify `std::` names in your code |

New members: `eval()`, `parse_stream()`, `diagnostics()`, `error_code()`,
`error_message()`, `error_position()`, `get_or()`, `require()`,
`set_constant()`, `is_constant()`, `make_variable()`, `set_nary_fun()`,
`exist_unary_fun()`, `exist_binary_fun()`, `exist_nary_fun()`,
`exist_user_fun()`, `exist_function()`, `drop_user_fun()`,
`unary_functions()`, `binary_functions()`, `nary_functions()`,
`user_functions()`, `save()`, `operator<<`; new types calc::Error,
calc::ErrorCode, calc::Diagnostic; the concept calc::Number.

New language features (no effect on valid 5.x input, except the protected
constants above): comparison and logical operators, `if(c, a, b)`, `%`, `**`,
n-ary functions (`max`, `min`, `sum`, `mean`, `clamp`), functions defined in
the input (`f(x) = ...`), bracket indices (`K[i+1]`), line continuation and
`include` in files.

## Behaviour changes {#mig_behaviour}

These inputs were silently accepted, or behaved in a surprising way, and
now give an error or a different result:

| input | 5.x | 6.0 |
|---|---|---|
| `1 2`        | value `2`, no error | `ExpectedSeparator` |
| `2(3+1)`     | value `4`, no error | `ExpectedSeparator` |
| `1e999`      | `inf`, no error | `InvalidNumber` |
| `2^3^2`      | error | `512` (right associative power) |
| `--2`        | error | `2` |
| `.5`         | error | `0.5` |
| `a = b = 3`  | error | assigns both |
| newline inside a string passed to `parse` | ignored like a blank | separates expressions, like `;` |
| `K@3`        | error (index must be a variable) | `K3` |
| `K@i` with `i = 1000000` | `K1e+06` | `K1000000` |
| `K@i` with non integral `i` | 6 significant digits (`1.0000001` gives `K1`) | shortest exact text (`K1.0000001`) |
| very deep nesting, e.g. 100000 `(` | stack overflow | `NestingTooDeep` |
| `Calculator<int>` | compiled, with undefined behaviour on overflow | rejected by the calc::Number concept |
| `exist("K@i")`, `drop("K@i")` | looked for the literal name | resolve the index |
| `pi = 3`, `e = 0.5`, `set("e", …)` | allowed | `AssignToConstant`: `pi` and `e` are protected; call `make_variable("e")` to use `e` as an ordinary variable |
| `sin = 2; sin(1)` | error (the variable hid the function) | calls `sin`: a name followed by `(` is a function |
| `max(1)`, `min(1)` | error | `1` (n-ary `max`/`min`) |
| `sin()` | `BadPosition` | `WrongArgumentCount` |
| `a \` at the end of a line in a file | error | continues on the next line |
| a line `include "file"` in a file | error | reads the file |
| `print()` | functions and variables | also n-ary and language-defined functions; constants marked `(constant)` |
| `get("K@j", ok)`, `j` undefined | threw an internal enum | `ok = false` |
| exception thrown by a user function | `Unknown_Error` | `FunctionError`, with the function name and message |
| `report_error` | marker placed 3 characters before the end of the scanned text (correct only for some tokens); the whole multi-line input printed; messages such as `divide by 0` | marker under the first character of the offending token; only the offending line printed; reworded messages (`division by zero`, `expected ')' but found 'x'`, ...) |

Other fixes:

- characters outside ASCII no longer reach `isalpha`/`isspace` with a
  negative value (undefined behaviour);
- the error report no longer keeps a pointer to the caller's string, which
  could dangle after `parse(std::string(...))`;
- numbers are read independently of the global locale;
- `pi` and `e` have the full precision of `long double` for `Calculator<long double>`;
- taking the address of standard library functions (unspecified in C++20)
  is no longer done: predefined functions are wrapped in lambdas.

Files read with `parse_file` are not affected by the newline change, since
they are parsed one line at a time.

## Precedence {#mig_precedence}

Unchanged: unary minus binds tighter than `^`, so `-2^2` is `4`.
