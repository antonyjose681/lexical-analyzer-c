# C Lexical Analyzer

[![CI](https://github.com/antonyjose681/lexical-analyzer-c/actions/workflows/ci.yml/badge.svg)](https://github.com/antonyjose681/lexical-analyzer-c/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A lightweight, modular, dependency-free **Lexical Analyzer (Scanner)** written in standard **C11** for a subset of the C programming language.

It tokenizes `.c` source files into structured tokens with exact `line:column` source locations, validates numeric/string/character literals, identifies arrays and preprocessor directives, checks delimiter nesting, and reports clear lexical diagnostics.

## Features

- **Full C89 & C99 Keyword Recognition**: Identifies all 32 ANSI C89 keywords plus C99 additions (`inline`, `restrict`, `_Bool`, `_Complex`, `_Imaginary`).
- **Identifiers, Arrays & Standard Functions**: Classifies identifiers, array subscript identifiers (`arr[i]`), and standard C library calls (`printf(...)`, `scanf(...)`, etc.).
- **Complete Literal Support**:
  - Decimal integers (`0`, `42`, `100UL`)
  - Floating-point literals (`3.14`, `0.5`, `.25`, `10.`, `2.5e-3f`, `3.14L`)
  - Hexadecimal (`0x1A`, `0XFFu`), Octal (`017`, `0755`), and Binary (`0b1010`) integers
  - Character literals with standard, octal (`'\012'`), and hex (`'\x41'`) escape validation
  - String literals with escape handling and line continuation support
- **Operators & Punctuators**: Recognizes 1-, 2-, and 3-character C operators (`+`, `+=`, `++`, `->`, `<<=`, `>>=`, `...`, etc.) and delimiters (`;`, `{}`, `()`, `[]`, `,`, `.`, `:`).
- **Comments & Preprocessor Directives**: Handles `//` single-line comments, `/* ... */` multi-line comments, and `#include` / `#define` directives (including backslash line continuations and trailing comments).
- **Rich Error Diagnostics**: Reports exact `file:line:col` errors for invalid numeric constants, digit-prefixed identifiers (`123abc`), unterminated strings/chars/comments, empty/multi-character literals, unrecognized characters, and unmatched or cross-nested `()`, `{}`, `[]` delimiters.
- **Memory-Safe & Reentrant Core**: Uses dynamically resized buffers (no fixed-length token overflows), zero global mutable state, and clean resource management verified under AddressSanitizer and UndefinedBehaviorSanitizer.
- **Multiple Output Formats**: Pretty ASCII table (default), compact format, and machine-readable JSON (`--format json`), plus an optional `--summary` report.

## Project Structure

```text
.
├── .github/workflows/ci.yml   # GitHub Actions CI (GCC, Clang, ASan/UBSan, Windows MSVC)
├── docs/
│   └── lexical_analyzer.pdf   # Requirements & Design Document
├── examples/
│   ├── tables.c               # Multiplication table sample
│   ├── sample_valid.c         # Comprehensive valid C showcase
│   └── sample_errors.c        # Intentional lexical error showcase
├── include/
│   └── lexical.h              # Public lexer API and token definitions
├── src/
│   ├── lexical.c              # Core scanner, validators, and formatters
│   └── main.c                 # Command-line interface
├── tests/
│   └── test_lexer.c           # Unit & integration test suite
├── CMakeLists.txt             # Cross-platform CMake build configuration
├── Makefile                   # GNU Make build, test, and sanitizer targets
├── .editorconfig              # Consistent editor formatting rules
├── .gitattributes             # Cross-platform LF line-ending enforcement
├── CONTRIBUTING.md            # Contribution guidelines
├── SECURITY.md                # Security vulnerability reporting policy
├── LICENSE                    # MIT License
└── README.md
```

## Build Instructions

### Using GNU Make (Linux, macOS, WSL, MinGW)

```bash
# Build the CLI executable (build/lexer)
make

# Run the unit and integration test suite
make test

# Run tests and CLI checks with AddressSanitizer + UBSan
make sanitize

# Build and run against the sample program
make run

# Clean build artifacts
make clean
```

### Using CMake (Windows MSVC, Linux, macOS)

```bash
cmake -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Usage

```text
Usage: ./build/lexer [options] <file.c>

Options:
  -f, --format <fmt>     Output format: table (default), compact, json
  -s, --summary          Print token count summary
      --no-preprocessor  Omit preprocessor directives from token output
      --no-brackets      Disable delimiter/bracket matching checks
  -v, --version          Show version information
  -h, --help             Show this help message
```

### Examples

```bash
# Default formatted table with summary
./build/lexer --summary examples/tables.c

# Compact token stream output
./build/lexer --format compact examples/sample_valid.c

# JSON output (for tooling or scripting)
./build/lexer --format json examples/sample_valid.c

# Error detection demo (exits with status 1)
./build/lexer examples/sample_errors.c
```

### Sample Output

```text
$ ./build/lexer --summary examples/tables.c

Lexical Analysis of: examples/tables.c
+----------+-----------------+-----------------------------------------+
| Line:Col | Type            | Value                                   |
+----------+-----------------+-----------------------------------------+
| 1:1      | Preprocessor    | #include<stdio.h>                       |
| 6:1      | Keyword         | int                                     |
| 6:5      | Identifier      | main                                    |
| 6:9      | Delimiter       | (                                       |
| 6:10     | Delimiter       | )                                       |
| 7:1      | Delimiter       | {                                       |
| 8:5      | Keyword         | int                                     |
| 8:9      | Identifier      | n                                       |
| 8:10     | Delimiter       | ;                                       |
| 9:5      | Function        | scanf                                   |
...
+----------+-----------------+-----------------------------------------+

Analysis complete: 64 token(s), 0 errors.
```

## Documentation

See the original Requirements & Design Document in [`docs/lexical_analyzer.pdf`](docs/lexical_analyzer.pdf).

## License

This project is licensed under the MIT License — see [`LICENSE`](LICENSE) for details.
