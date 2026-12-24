# Changelog {#changelog}

All notable changes to this project. Versions follow [Semantic Versioning](https://semver.org).

## 6.0.0 — 2026-12-24

C++20 rewrite. See the migration notes (`docs_src/pages/migration.md`) for details.

### Added
- `calc` namespace, `calc::Error` exception, `calc::ErrorCode`, `calc::Number` concept.
- `eval()` (throws), `parse_stream()`, `error_code()`, `error_message()`, `error_position()`,
  `std::optional` overload of `get()`, `exist_unary_fun()`, `exist_binary_fun()`,
  `unary_functions()`, `binary_functions()`, `operator<<`.
- User functions may be any callable (lambdas, functors); exceptions they throw are
  reported as `FunctionError`.
- Right associative `^`, chained assignment, repeated unary signs, `.5` literals,
  numeric indices `K@3`.
- Functions `acosh asinh atanh cbrt exp2 expm1 log1p log2 round trunc hypot fmod`
  for the standard floating point types.
- Language: comparisons `< <= > >= == !=`, logical `&& || !` (short circuit),
  `if(cond, a, b)` evaluating only the selected branch, remainder `%`, `**` as `^`.
- Functions with any number of arguments (`set_nary_fun`); predefined `max`, `min`
  (one or more arguments), `sum`, `mean`, `clamp`.
- Functions defined in the input: `f(x, y) = body`, with local parameters and recursion.
- Bracket indices `K[i+1]`, `A[i][j]`.
- Protected constants (`set_constant`, `is_constant`, `make_variable`); `pi` and `e` are constants.
- `get_or()`, `require()`.
- Files: line continuation with `\`, `include "file"` (relative paths, cycle detection),
  diagnostics collected in `diagnostics()` (`calc::Diagnostic`, printed as `file:line:col: error: ...`).
- `save()` writes variables and language functions in a format read back exactly.
- CMake build with install/export (`find_package(calc)`), presets, Rakefile,
  self-contained unit tests and a test battery (`calc_suite`: API, language, errors,
  files, functions, number types, differential fuzzing) run by CTest, sanitizer preset, Doxygen documentation
  with user guide, language reference, build guide and migration notes.

### Changed
- Header moved to `include/calc.hh`; C++20 required.
- Expressions must be separated by `;` or a newline (`1 2` is now an error).
- Out of range literals (`1e999`) are errors.
- Indices are formatted exactly: integers as integers (`K1000000`, not `K1e+06`), other
  values with the shortest round-trip text, so distinct values give distinct names.
- Nesting depth limited (`NestingTooDeep`) instead of overflowing the stack.
- Re-entrant evaluation on the same object from a user function is rejected
  (`parse()`, `eval()`, `parse_stream()`, `parse_file()`).
- Integral number types are rejected by the `calc::Number` concept.
- `parse_file()` returns `bool`; `Calculator` is copyable and movable.
- Error messages reworded; `report_error()` marks the offending token on its line.
- License header aligned to `license.txt` (BSD 2-Clause).

### Fixed
- Juxtaposed expressions (`2(3+1)`) silently evaluated to the last one.
- Undefined behaviour of `<cctype>` functions on non-ASCII characters.
- Possible dangling pointer in `report_error()` after parsing a temporary string.
- Locale dependent number parsing; reduced precision of `pi`, `e` for `long double`.
- `get()` with an undefined index threw an internal enum.
- `parse_file()` on a directory reported success with no content; now an error, also for `include`.
- `init()` did not restore a predefined function hidden by a language function.
- For number types without `numeric_limits`, indices and `save()` used 6 digits
  (distinct indices could share a name); the text is now checked to read back.
- `save()` wrote non-finite values of non-standard number types as assignments.
- A `calc::Error` thrown by a registered function was reported at position 0.
- A copy of a calculator made during its own evaluation could not be used.
- A lexical error after the first syntax error could be reported in its place.
- `atan2` documented with swapped arguments; README examples that did not compile.

## 5.1 — 2009

Version distributed until 2020 (namespaces `calc_defs`, `calc_load`; Sphinx documentation).
