# Lox interpreter in C++

A tree-walk interpreter for [Lox](https://craftinginterpreters.com/the-lox-language.html), the scripting language from Robert Nystrom's book [*Crafting Interpreters*](https://craftinginterpreters.com/). It is written in C++23 and covers the whole of the book's jlox part (chapters 4–13): scanning, parsing, evaluation, statements and state, control flow, functions and closures, variable resolution, classes, and inheritance.

## Building

You need CMake 3.20 or newer and a C++23 compiler (GCC 13+ or Clang 17+).

```sh
cmake -B build -S .
cmake --build build
```

This produces `build/lox`. To install it, run `cmake --install build` (add `--prefix ~/.local` for a user install). To treat warnings as errors, configure with `-DLOX_WARNINGS_AS_ERRORS=ON`.

## Usage

```sh
./build/lox script.lox            # run a program
./build/lox tokenize script.lox   # print the tokens
./build/lox parse script.lox      # print the expression tree
./build/lox evaluate script.lox   # print the value of one expression
```

Exit codes: `65` for a lexical, syntax or resolution error, `70` for a runtime error, and `1` for bad usage or an unreadable file.Testing

```sh
ctest --test-dir build --output-on-failure
```

Each `.lox` file under `tests/` is a test. Comments in it say what it expects: `// expect:` lines for stdout, `// error:` lines for stderr, and `// exit:` for the exit code. To run part of the suite, use `python3 tests/run_tests.py build/lox classes`. To add a test, drop a new `.lox` file into the right folder.

## Documentation

`docs/` has one guide per feature, each linking the book's theory to the code here. Start with [docs/lexer.md](docs/lexer.md); each guide links to the next.

## Project layout

Each stage of the interpreter is its own module. Headers live in  `include/<module>/` and sources in `src/<module>/`. Include a header by its module, for example `#include "lexer/Token.hpp"`.

| Module          | Contents                                                                        | Guide                                                          |
| --------------- | ------------------------------------------------------------------------------- | -------------------------------------------------------------- |
| `common`      | `Value` (runtime values) and `ErrorReporter` (compile errors)               | —                                                             |
| `lexer`       | `Token` and `Scanner`: turn source text into tokens                         | [lexer.md](docs/lexer.md)                                       |
| `ast`         | `Expr` and `Stmt` node types, and `AstPrinter`                            | [parser.md](docs/parser.md)                                     |
| `parser`      | `Parser`: recursive descent from tokens to an AST                             | [parser.md](docs/parser.md)                                     |
| `resolver`    | `Resolver`: static pass that binds variables to scopes                        | [resolver.md](docs/resolver.md)                                 |
| `interpreter` | `Interpreter`, `Environment` and `RuntimeError`                           | [evaluator.md](docs/evaluator.md)                               |
| `runtime`     | Objects the program creates: functions, classes, instances and native functions | [functions.md](docs/functions.md), [classes.md](docs/classes.md) |

`src/main.cpp` runs the pipeline: Scanner -> Parser -> Resolver -> Interpreter. It supports four commands: `tokenize`, `parse`, `evaluate` and `run`.

The build turns on strict warnings (`-Wall -Wextra -Wpedantic -Wshadow -Wconversion` and others, see `CMakeLists.txt`). It currently builds with no warnings.
