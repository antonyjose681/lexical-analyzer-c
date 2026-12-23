# Contributing to Lexical Analyzer

Thank you for your interest in contributing to this project!

## Development Setup

1. Clone the repository and build with warnings treated as errors:
   ```bash
   make all
   make test
   ```
2. On Linux or macOS, also run the AddressSanitizer and UndefinedBehaviorSanitizer checks:
   ```bash
   make sanitize
   ```

## Coding Standards

- Target standard **C11** (`-std=c11 -Wall -Wextra -Wpedantic -Werror`).
- Avoid fixed-size stack buffers for arbitrary input tokens; use dynamic buffers (`StrBuf`) or explicit bounds checks.
- Keep core scanning logic in `src/lexical.c` free of global mutable state and CLI I/O so it stays reusable and unit-testable.
- Add unit tests in `tests/test_lexer.c` for every new lexical rule or bug fix.

## Pull Request Checklist

- [ ] Code compiles cleanly with zero warnings under GCC/Clang (or MSVC `/W4`).
- [ ] `make test` and `make sanitize` pass without errors or memory leaks.
- [ ] New behavior is documented in `README.md` if CLI flags or token categories changed.
