# C Coding Style

Follow Espressif's official ESP-IDF C coding style (AStyle OTBS) across `src/`.

## Formatting
- **Encoding / line endings:** UTF-8, LF (`\n`), final newline required, no trailing whitespace.
- **Indentation:** 4 spaces (never tabs for code or alignment).
- **Line length:** max 120 characters.
- **Vertical space:** 1 blank line between functions; no blank line immediately after `{` or before `}` of a function.
- **Horizontal space:**
  - Single space after `if`, `else`, `for`, `while`, `switch`.
  - Single space around binary operators (optional around `*` and `/`).
  - No space inside parentheses, no space for unary operators, `.`, or `->`.
  - Pointer `*` binds to the variable/parameter name: `const void *key`.
- **AStyle equivalent:**
  ```text
  --style=otbs --attach-namespaces --attach-classes --indent=spaces=4 --convert-tabs
  --align-reference=name --keep-one-line-statements --pad-header --pad-oper --unpad-paren
  --max-continuation-indent=120
  ```

## Braces
- Function definitions: opening `{` on its own line.
- Control flow (`if`, `else`, `for`, `while`, `switch`): opening `{` on the same line.
- `} else {` / `} else if (...) {` hugs the closing brace.

## Naming & Declarations
- File-local functions and variables must be `static`.
- Static variables use the `s_` prefix (e.g., `static bool s_invert;`).
- Public symbols keep their exact ROM / component prefix (`ets_*`, `uart_*`, `spi_*`, `gpio_*`, `rtc_*`).
- Typedefs are `snake_case` ending in `_t` (preserve exact ROM typedefs when matching `esp-idf` headers).
- Enums use `typedef enum` with namespaced `UPPER_SNAKE_CASE` members (except legacy ROM enums frozen in `esp-idf/components/esp_rom/`).
- Avoid unnecessary abbreviations.
- Use `(void)` for zero-parameter functions.

## Headers, Includes & Comments
- SPDX header at top of source/header files:
  ```c
  /*
   * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
   * SPDX-FileCopyrightText: 2026 EspressifDecomp contributors
   *
   * SPDX-License-Identifier: Apache-2.0
   */
  ```
- If a file is based on an ESP-IDF file, use the years of that file and name it in a comment below the header.
- Third-party code goes in `src/third_party/` with its original notices, unchanged, and a line in the README there. Put
  `/* CFLAGS: ... */` on the first line: the build only looks for it in the first 1024 characters.
- Header guard order: `#pragma once` → `#include`s → `#ifdef __cplusplus extern "C" { #endif`.
- Include order: C stdlib (`<...>`) → POSIX (`<...>`) → shared headers (`"..."`) → module headers (`"..."`).
- Single-line comments: `//`. Multi-line: `//` per line or `/* ... */`.
- No dead commented-out code or `#if 0` without a `TODO` / reason; no author/date changelog comments.
- Keep `/* CFLAGS: ... */` near the top of a `.c` file when overriding `target.json`'s default optimization flags.
