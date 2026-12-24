# User guide {#user_guide}

[TOC]

This guide walks through every feature of `calc::Calculator`.
The exact syntax accepted by the parser is in the
@ref syntax "language reference"; the full list of members is in the
API reference of calc::Calculator.

## Including the library {#ug_include}

The library is the single header `include/calc.hh`; there is nothing to link.

```cpp
#include "calc.hh"
```

With CMake, link the interface target `calc::calc`, which adds the include
directory and requires C++20 (see @ref building).

All names live in the namespace `calc`. The namespaces `calc_load` and
`calc_defs` of previous versions are still provided as aliases.

## Creating an evaluator {#ug_create}

```cpp
calc::Calculator<double> ee;   // or calc::Calculator<> ee;
```

The template argument is the number type: `float`, `double` (default),
`long double`, or any type satisfying the calc::Number concept.
A new evaluator already knows the @ref syn_functions "predefined functions" and
the constants `pi` and `e` (at the full precision of the number type).

Evaluators are ordinary values: they can be copied (the copy has its own
variables and functions) and moved. An evaluator is **not** thread safe; use
one instance per thread.

## Evaluating strings {#ug_eval}

There are two interfaces.

### Exceptions: `eval()` {#ug_eval_exc}

```cpp
double v = ee.eval("1 + sin(3.5)/4");
```

`eval()` returns the value of the **last** expression of the string (if the
string contains no expression, only blanks or comments, the previous value is
returned) and throws calc::Error on any error:

```cpp
try {
  double v = ee.eval("1 + foo(2)");
} catch ( calc::Error const & e ) {
  std::cerr << e.what() << " at position " << e.position() << '\n';
  // unknown variable or function 'foo' at position 4
}
```

calc::Error derives from `std::runtime_error` and offers `code()`
(a calc::ErrorCode), `token()`, `position()` (offset in the string) and
`detail()`.

### Return code: `parse()` {#ug_eval_parse}

```cpp
bool err = ee.parse("1 + sin(3.5)/4");
if ( err ) ee.report_error(std::cerr);
else       std::cout << ee.get_value() << '\n';
```

@warning `parse()` returns **`true` when an error is found** (this is the
historical convention). `no_error()` returns the opposite.

After `parse()`:

| member | meaning |
|---|---|
| `get_value()`      | value of the last evaluated expression |
| `no_error()`       | `true` if the last parse succeeded |
| `error_code()`     | a calc::ErrorCode (`ErrorCode::NoError` on success) |
| `error_message()`  | message such as `expected ')' but found 'end of input'` |
| `error_position()` | offset of the offending token |
| `report_error(os)` | prints message, offending line and a marker |

`report_error` prints, for example,

```
division by zero
	: 12 + 23/0
	: -------^
```

### Several expressions {#ug_multi}

A string can contain several expressions separated by `;` or by newlines;
the value of the last one is returned:

```cpp
ee.eval("a = 1+sin(3); b = 1-sin(3); sqrt(a*b)");   // returns sqrt(a*b)
```

Evaluation stops at the first error. Assignments made before the error are
kept, those after are not executed.

Two expressions **must** be separated: `"1 2"` or `"2(3+1)"` are errors
(`ErrorCode::ExpectedSeparator`); there is no implicit multiplication.

A `\` at the end of a line continues the statement on the next line (a
comment may follow the `\`):

```
L = L1 + L2 + \    # straight parts
    L3 + L4        # arcs
```

### Conditions {#ug_conditions}

Comparisons (`<`, `<=`, `>`, `>=`, `==`, `!=`) and logical operators
(`&&`, `||`, `!`) give `1` or `0`; any non zero value counts as true.
`if(cond, a, b)` evaluates only the selected branch:

```
lambda = if(Re < 2300, 64/Re, 0.316*Re^-0.25)     # laminar / turbulent
inv_x  = if(x == 0, 0, 1/x)                       # no division by zero
ok     = x > 0 && x < 1
```

`&&` and `||` stop as soon as the result is known, so
`x != 0 && 1/x > 2` is safe as well.

## Variables {#ug_variables}

A variable is created by assigning to it, inside an expression or from C++:

```cpp
ee.parse("abc = 1/3");
ee.set("abc", 1.0/3.0);           // same effect
ee.eval("zz = abc*sin(3)/(1+abc)");
ee.eval("u = v = 0");             // assignment is right associative
ee.eval("(w = 2) * 3");           // and is an expression (value 6)
```

Names start with a letter and continue with letters, digits, `_` and `@`
(see @ref ug_indexed "indexed variables"). Names are case sensitive.

Query and remove variables:

```cpp
bool ex = ee.exist("abc");                 // true

std::optional<double> v = ee.get("abc");   // std::nullopt if undefined
double w = ee.get_or("cfl", 0.9);          // default when undefined
double g = ee.require("gamma");            // throws calc::Error if undefined

bool ok;
double x = ee.get("pippo", ok);            // classic form: x = 0, ok = false

ee.drop("abc");                            // true if it existed
```

`require` is the natural way to read the mandatory parameters of an input
file: the exception message names the missing variable
(`unknown variable or function 'gamma': required variable is not defined`).

`variables_map()` gives read-only access to all variables
(a `std::map<std::string, T>`), and `variables_merge(range)` copies
variables from any range of name/value pairs, for example from another
evaluator:

```cpp
ee2.variables_merge(ee.variables_map());
```

### Constants {#ug_constants}

`pi` and `e` are **constants**: `pi = 3`, `set("pi", 3)` and `drop("pi")` fail
(`ErrorCode::AssignToConstant`). Define your own with `set_constant`:

```cpp
ee.set_constant("g", 9.81);
ee.is_constant("g");          // true
ee.make_variable("e");        // e becomes an ordinary variable (e.g. for an eccentricity)
```

`variables_merge` does not overwrite constants; `init()` restores `pi` and `e`
as constants.

## Indexed variables {#ug_indexed}

A name of the form `base[expr]` or `base@index` builds a variable name from
the **value** of the index. This makes input files describing lists compact:

```
i = 0
i = i+1;  L[i] = 100;  K[i] = 0         # L1, K1
i = i+1;  L[i] = pi*R; K[i] = 1/R       # L2, K2
number_of_segments = i
total = L[1] + L[2]
```

With brackets the index is any expression (`K[i+1]`, `L[K[2]]`) and several
indices are joined by `_`: `A[1][2]` is the variable `A1_2` (so `A[11][2]` and
`A[1][12]` are different). `K[i]` and `K@i` name the same variable `K2` when
`i = 2`.

Rules:

- `index` is a variable name or a non negative integer literal (`K@3` is `K3`);
- integral values are written without decimals or exponent (`i = 1000000`
  gives `K1000000`, `i = -1` gives `K-1`); other values use the shortest text
  that reads back to the same number (`i = 1.5` gives `K1.5`,
  `i = 0.1+0.2` gives `K0.30000000000000004`), so different values never
  give the same name. Use integral indices: computed non integral values are
  rarely what you expect;
- only one `@` is allowed (use brackets for more indices);
- if `index` is not defined the expression fails with
  `ErrorCode::UnknownVariable`.

The C++ members `set`, `get`, `exist` and `drop` understand the `@` notation
(for brackets use the resulting name, e.g. `get("A1_2")`):

```cpp
for ( int i = 1; i <= n; ++i ) {
  ee.set("i", i);
  double L = ee.get("L@i").value();
}
```

`set("K@j", v)` throws calc::Error if `j` is not defined.

## Functions {#ug_functions}

The predefined functions are listed in the @ref syn_functions "language reference".
New functions are added with `set_unary_fun` and `set_binary_fun`, which accept
any callable: plain functions, lambdas (also capturing), function objects.

```cpp
ee.set_unary_fun("power2", [](double a) { return a*a; });
ee.set_binary_fun("add",   [](double a, double b) { return a+b; });

double scale = 10;
ee.set_unary_fun("scaled", [scale](double x) { return scale*x; });

static double twice(double const & a) { return 2*a; }
ee.set_unary_fun("twice", twice);

ee.eval("power2(add(2, e))");
```

Functions with any number of arguments are registered with
`set_nary_fun(name, f, min_args, max_args)`; `f` receives the arguments as a
`std::span<T const>`:

```cpp
// poly(x, c0, c1, c2, ...) = c0 + c1*x + c2*x^2 + ...
ee.set_nary_fun("poly", [](std::span<double const> v) {
  double r = 0;
  for ( std::size_t i = v.size()-1; i > 0; --i ) r = r*v[0] + v[i];
  return r;
}, 2);                                  // at least 2 arguments, no upper limit
ee.eval("poly(2, 1, 0, 3)");           // 13
```

A name may have a unary, a binary and a n-ary version at the same time: the
call is resolved by the number of arguments (this is how `max(a,b)` and
`max(a,b,c)` coexist). A call that matches none of them fails with
`ErrorCode::WrongArgumentCount`.

Defining a function with the name of an existing one replaces it; `init()`
restores the predefined ones, removing language functions with the same name
and number of arguments (other user functions are kept). An exception thrown
by a registered function is reported at the position of the call; a
`calc::Error` (from `require()`, for instance) keeps its code.
`exist_unary_fun`, `exist_binary_fun`, `exist_nary_fun`, `exist_user_fun`,
`exist_function` and the maps `unary_functions()`, `binary_functions()`,
`nary_functions()`, `user_functions()` inspect the registered functions.

A function signals a domain error by throwing an exception; the evaluator
reports it as `ErrorCode::FunctionError` with the function name and the
exception message:

```cpp
ee.set_unary_fun("checked_sqrt", [](double x) {
  if ( x < 0 ) throw std::domain_error("negative argument");
  return std::sqrt(x);
});
ee.parse("checked_sqrt(-1)");
// error in function evaluation 'checked_sqrt': negative argument
```

A name followed by `(` is always a function call, otherwise a variable:
a variable and a function may share a name (`sin = 2; sin(0) + sin` is 2).

A function called during an evaluation must not evaluate expressions with the
**same** calculator (`parse`, `eval`, `parse_file`): that call throws
`std::logic_error`, reported as `ErrorCode::FunctionError`. Use a second
calculator if you need nested evaluations. Changing variables or functions
from inside a function is allowed.

## Functions defined in the input {#ug_langfun}

Functions can also be defined in the input itself:

```
f(x)       = x^2 + 1
dist(x, y) = sqrt(x^2 + y^2)
fact(n)    = if(n <= 1, 1, n*fact(n-1))    # recursion
friction(Re) = if(Re < 2300, 64/Re, 0.316*Re^-0.25)
lambda = friction(rho*U*D/mu)
```

- The body is checked when the function is defined and evaluated at each call.
- Parameters are **local** to the body: they hide global variables with the
  same name, assigning to them changes only the local copy, and functions
  called from the body do not see them (`x = 10; h(t) = x*t; f(x) = h(1); f(2)`
  is 10). Other names refer to the global variables **at the time of the call**
  (`k = 2; h(x) = k*x; k = 3; h(1)` is 3).
- Assignments in the body to names that are not parameters change the global
  variables.
- A definition must be a whole statement: `x = f(y) = 3` and definitions
  inside a body are errors (`ErrorCode::BadPosition`).
- The most recent definition wins: a language function hides a C++ function
  of the same name callable with the same number of arguments, and a later
  `set_unary_fun` / `set_binary_fun` / `set_nary_fun` removes a language
  function of the same name and arity.
- Recursion is allowed; its depth is limited by `Calculator::max_depth`
  (about 35 nested calls for a body such as `fact` above), beyond which `ErrorCode::NestingTooDeep` is reported.
- Errors inside the body are reported as `ErrorCode::FunctionError` at the
  call, with the inner message:
  `error in function evaluation 'u': division by zero`.
- A definition is not an expression: it does not change `get_value()`.

From C++: `exist_user_fun(name)`, `user_functions()` (name → parameters and
body text), `drop_user_fun(name)`.

## Reading input files {#ug_files}

```cpp
bool any_error = ee.parse_file("input.calc", /*show_err=*/true, std::cerr);
```

The file is read **line by line** and each line is parsed independently:
an error on one line is reported (when `show_err` is `true`) and parsing
continues with the next line. `parse_file` returns `true` if the file could
not be opened or if at least one line contained an error. The file name is a
`std::filesystem::path`.

`parse_stream(std::istream &, show_err, err_stream, name)` does the same on
any input stream and returns the number of errors.

Lines ending with `\` are joined with the next one before parsing.

### Including other files {#ug_include_files}

```
include "materials/steel.calc"     # relative to the directory of this file
include "/opt/data/common.calc"    # absolute path
```

The included file is read as if its lines were in place of the directive.
A missing file, an include of a file that is already being read (a cycle),
more than `Calculator::max_include_depth` (32) nested files, or a malformed
directive are reported as `ErrorCode::IncludeError`, and reading continues
with the next line. `include` is recognised only as a whole line in files and
streams, not by `parse()`.

### Collected diagnostics {#ug_diagnostics}

Besides being printed (when `show_err` is `true`), the errors of the last
`parse_file` / `parse_stream` are collected:

```cpp
if ( ee.parse_file("case.calc") )
  for ( calc::Diagnostic const & d : ee.diagnostics() )
    std::cerr << d << '\n';     // case.calc:12:7: error: unknown variable or function 'rh0'
```

calc::Diagnostic has the fields `source`, `line`, `column` (from 1; for a
continued statement they refer to the physical line), `code` and `message`.
Errors in included files carry the name of the included file.

Example input file (`tests/data/road.calc` is a longer one):

```
# this is a comment line
gamma = 1.4
# left state
rin = 1    # density
vin = 0    # velocity
pin = 1    # pressure
ein = rin*vin*vin/2 + pin/(gamma-1)
```

```cpp
calc::Calculator<> ee;
ee.parse_file("file.data", true);
double ein = ee.get("ein").value();
```

The advantages over a fixed-format reader: free layout, comments everywhere,
and simple computations inside the input data.

## Inspecting and saving the state {#ug_print}

`print(os)` (or `os << ee`) lists functions and variables:

```
UNARY FUNCTIONS
abs, acos, acosh, asin, ...

BINARY FUNCTIONS
atan2, fmod, hypot, max, min, pow,

N-ARY FUNCTIONS
clamp, max, mean, min, sum,

USER FUNCTIONS
f(x) = x^2 + 1

VARIABLES
e = 2.71828  (constant)
pi = 3.14159  (constant)
END LIST
```

`save(os)` or `save(path)` writes the variables and the functions defined in
the input in a format that `parse_file` reads back **exactly** (numbers are
written with the shortest text that round-trips):

```cpp
ee.save("state.calc");
calc::Calculator<> other;
other.parse_file("state.calc");      // same variables and functions
```

Constants are not written. A variable whose name is not a plain identifier
(for instance `K-1`, from `K[i]` with `i = -1`), whose value is not finite,
or named `pi` or `e` after `make_variable` (they are constants in a new
calculator) is written as a comment. Bodies written on several lines with `\`
are saved on one line.

Every number is written with the shortest text found that reads back to the
same value: `std::to_chars` for the standard floating types (checked, since
some libraries format `long double` through `double`), otherwise `operator<<`
starting at `std::numeric_limits<T>::max_digits10` digits (6 when
`numeric_limits` is not specialized) and adding digits until `operator>>`
gives the value back. The same text names indexed variables, so distinct
indices give distinct names for any number type.
On standard libraries without floating point `std::from_chars` (libc++ before
LLVM 20), literals are read with `operator>>`, which may reject subnormal
values such as `5e-324`.

## An interactive calculator {#ug_repl}

`examples/calculator.cc` (`rake repl`):

```cpp
#include "calc.hh"
#include <iostream>
#include <string>

int main() {
  calc::Calculator<double> ee;
  std::string line;
  for (;;) {
    std::cout << "> " << std::flush;
    if ( !std::getline(std::cin, line) ) break;
    if ( line == "end" || line == "bye" || line == "quit" || line == "exit" ) break;
    if ( line == "list" )       std::cout << ee;
    else if ( ee.parse(line) )  ee.report_error(std::cout);
    else                        std::cout << ee.get_value() << '\n';
  }
  std::cout << "\nbye\n";
}
```

```
> 1+1
2
> a = 2
2
> b = pi
3.14159
> a*b
6.28319
```

## Custom number types {#ug_types}

`Calculator<T>` accepts any `T` modelling calc::Number: regular, totally
ordered, not integral, constructible from `int` and `double`, with `+ - * /`,
unary `-`, and stream input/output. Integral types are rejected because
overflow and conversions of out of range values would be undefined behaviour.
The predefined functions are called unqualified after `using std::sin;` etc.,
so a custom type (an extended precision type, for instance) must provide
`sin`, `cos`, `pow`, ... in its own namespace, found by argument dependent
lookup. The extra functions (`cbrt`, `hypot`, `log2`, ...) are registered only
for the standard floating point types.

Numeric literals are converted with `std::from_chars` when the standard library
supports it for `T`, otherwise with `operator>>` in the classic locale.
Either way, the conversion does not depend on the global locale.
