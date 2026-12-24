# Build and integration {#building}

[TOC]

## Requirements {#bld_req}

- a C++20 compiler and standard library;
- CMake ≥ 3.21 (≥ 3.25 to use `CMakePresets.json`);
- optional: Ninja, Ruby with Rake, Doxygen ≥ 1.9.5 (and Graphviz) for the documentation.

## Rake tasks {#bld_rake}

The `Rakefile` drives CMake; every task configures the build tree when needed.
Build trees live in `build/<preset>`.

| task | what it does |
|---|---|
| `rake` / `rake test[preset]` | configure, build, run CTest (default preset `debug`) |
| `rake build[preset]`   | configure and build tests and examples |
| `rake configure[preset]` | configure only |
| `rake check`           | build and test with every preset |
| `rake run[preset]`     | run `examples/basic_usage` on `tests/data/road.calc` |
| `rake repl[preset]`    | start the interactive calculator |
| `rake docs`            | generate the HTML documentation in `docs/` |
| `rake docs:open`       | generate and open it |
| `rake install[prefix]` | release build, then install (default `/usr/local`, or `$PREFIX`) |
| `rake clean`           | remove `build/` |
| `rake clobber`         | also remove the generated documentation |

Presets: `debug` (warnings as errors), `release`, `sanitize`
(AddressSanitizer + UndefinedBehaviorSanitizer). The environment variables
`CMAKE_GENERATOR`, `JOBS`, `CMAKE`, `CTEST` override the defaults
(Ninja is used when available).

## Plain CMake {#bld_cmake}

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

or without presets:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
cmake --install build --prefix /opt/calc
```

### Options {#bld_options}

| option | default | meaning |
|---|---|---|
| `CALC_BUILD_TESTS`        | ON if top level | unit tests and example tests |
| `CALC_BUILD_EXAMPLES`     | ON if top level | `examples/` |
| `CALC_BUILD_DOCS`         | ON if top level | `docs` target (only if Doxygen is found) |
| `CALC_INSTALL`            | ON if top level | install rules and package files |
| `CALC_WARNINGS_AS_ERRORS` | OFF | `-Werror` / `/WX` |
| `CALC_SANITIZERS`         | OFF | ASan + UBSan for tests and examples (GCC/Clang) |
| `CALC_DOCS_OUTPUT_DIR`    | `docs/` | where the HTML is written |

"Top level" means that calc is the main project, not a subproject added with
`add_subdirectory` or `FetchContent`: then only the `calc::calc` target is defined.

## Using calc in your project {#bld_use}

The CMake target is `calc::calc`, an `INTERFACE` library that adds the include
directory and the `cxx_std_20` requirement.

**Installed package**

```cmake
find_package(calc 6 REQUIRED CONFIG)   # add the prefix to CMAKE_PREFIX_PATH if needed
target_link_libraries(my_app PRIVATE calc::calc)
```

The package files are installed in `<prefix>/share/cmake/calc`; the version
file accepts any 6.x release.

**FetchContent**

```cmake
include(FetchContent)
FetchContent_Declare(calc
  GIT_REPOSITORY https://github.com/ebertolazzi/calc.git
  GIT_TAG        master)
FetchContent_MakeAvailable(calc)
target_link_libraries(my_app PRIVATE calc::calc)
```

**Subdirectory**

```cmake
add_subdirectory(external/calc)
target_link_libraries(my_app PRIVATE calc::calc)
```

**No build system**: copy `include/calc.hh` and compile with `-std=c++20`.

## Tests {#bld_tests}

| CTest name | content |
|---|---|
| `calc.unit`                  | `tests/test_calc.cc`: operators, numbers, functions, variables, indexed variables, errors and their positions, files, user functions, copies, `float`/`long double`, legacy namespaces |
| `calc.header_self_contained` | the header compiles alone and in two translation units |
| `calc.example.basic_usage`   | runs the API tour on `tests/data/road.calc` and checks the output |
| `calc.example.calculator`    | feeds `tests/data/repl_input.txt` to the REPL and checks the output |
| `calc.suite.api`             | every public member of `Calculator`, `Error`, `Diagnostic`; copies, threads, callbacks |
| `calc.suite.language`        | every operator; precedence and associativity of all operator pairs, checked against an independent reference model; numbers, names, `if`, short circuit, indices, language functions |
| `calc.suite.errors`          | every `ErrorCode` with its exact message, token and position; `report_error()` layout; nesting limits |
| `calc.suite.files`           | `parse_stream`, `parse_file`, continuation lines, `include` (relative, absolute, cycles, depth, malformed), diagnostics, `save()` round trip |
| `calc.suite.functions`       | every predefined function for `float`, `double`, `long double`, bit for bit against `<cmath>` |
| `calc.suite.types`           | the `calc::Number` concept; user defined number types with and without `fmod` / `numeric_limits` |
| `calc.suite.fuzz`            | random expressions against the reference model, random and mutated inputs (no crash, only `calc::Error`), random `save()` round trips |

The battery is the executable `calc_suite` (sources in `tests/suite/`):
`calc_suite --list` lists the tests, `calc_suite files fuzz` runs only the named suites.
The fuzz tests use fixed seeds; set `CALC_FUZZ_SCALE=N` to run `N` times more iterations.

## Documentation {#bld_docs}

The documentation sources are in `docs_src/`:

- `pages/*.md`: user guide, language reference, this page, migration notes;
- `Doxyfile.in`: Doxygen configuration, completed by CMake;
- the API reference comes from the comments in `include/calc.hh`;
- `README.md` is the main page and `CHANGELOG.md` the release history.

`rake docs` regenerates `docs/`, which is published by GitHub Pages; the
directory is fully rewritten, do not edit it by hand.
