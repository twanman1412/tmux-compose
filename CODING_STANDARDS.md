# Coding Standards: C

These rules apply to all C code in this repository. If something isn't covered
here, follow the [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html)
wherever its rules apply to C.

## Formatting

- **Indentation:** 4 spaces, no tabs. A continuation line is indented 8 spaces.
- **Line length:** no hard limit. Break long lines where that reads better,
  not to reach a column count.
- **Braces:** the opening brace goes on the same line as the statement or
  function signature (`if (x) {`, `void f(void) {`).
- **Pointers:** the `*` goes next to the variable name: `int *p`, `const char *name`,
  `void process(Buffer *buffer)`.
- **Spaces:** one space after `if`, `for`, `while`, `switch`. No space between a
  function name and its `(`. Spaces around binary operators.

## Braces and guard clauses

Braces are required on every `if`, `else`, `for`, `while` and `do`.

The one exception is a **guard clause**: a single `return`, `break`, `continue`
or `goto` that leaves early. A guard may drop its braces, but then it must sit
on the **same line** as its condition:

```c
if (buffer == NULL) return false;          // good
if (index >= size) continue;               // good

if (buffer == NULL)                        // bad: braceless body on the next line
    return false;
```

A guard with more than one statement uses braces as normal.

## Vertical spacing

Code should be spacious:

- Put **a blank line after a group of guard clauses**, to separate them from the
  main body of the function.
- Separate logical steps inside a function with a blank line.
- Put one blank line between functions and between top-level declarations.
- Never put more than one blank line in a row.

## Naming

| Kind                       | Style                                    | Example                     |
|----------------------------|------------------------------------------|-----------------------------|
| Functions                  | `snake_case`, prefixed with the module   | `sensor_buffer_push()`      |
| Types (`typedef` structs, enums) | `PascalCase`                       | `SensorBuffer`              |
| Variables, parameters, struct fields | `snake_case`                   | `sample_count`              |
| Macros and enum values     | `UPPER_SNAKE_CASE`, prefixed with the module | `SENSOR_MAX_SAMPLES`    |
| Files                      | `snake_case`                             | `sensor_buffer.c`           |

Functions that are local to one file are `static` and may leave out the module prefix.

## Headers

- Every header has an include guard named after its path, with a trailing underscore.
  Don't use `#pragma once`.

  ```c
  #ifndef SENSOR_SENSOR_BUFFER_H_
  #define SENSOR_SENSOR_BUFFER_H_
  ...
  #endif  // SENSOR_SENSOR_BUFFER_H_
  ```

- Include order, with a blank line between groups:
  1. The header for this `.c` file
  2. C standard library headers (`<stdio.h>`)
  3. Other libraries' headers
  4. This project's headers
- Sort the includes inside each group alphabetically.

## Comments

- Use `//` for comments. `/* */` is fine for a block comment above a function.
- Document every function in a header: what it does, what its parameters mean,
  what it returns, and who owns any memory it hands out.

## Example

```c
#ifndef SENSOR_SENSOR_BUFFER_H_
#define SENSOR_SENSOR_BUFFER_H_

#include <stdbool.h>
#include <stddef.h>

#define SENSOR_DEFAULT_CAPACITY 1024

typedef struct {
    double *samples;
    size_t size;
    size_t capacity;
} SensorBuffer;

// Appends a sample. Returns false if the buffer is NULL or full.
bool sensor_buffer_push(SensorBuffer *buffer, double sample);

// Returns the mean of all samples, or 0.0 if the buffer is NULL or empty.
double sensor_buffer_average(const SensorBuffer *buffer);

#endif  // SENSOR_SENSOR_BUFFER_H_
```

```c
#include "sensor/sensor_buffer.h"

bool sensor_buffer_push(SensorBuffer *buffer, double sample) {
    if (buffer == NULL) return false;
    if (buffer->size >= buffer->capacity) return false;

    buffer->samples[buffer->size++] = sample;
    return true;
}

double sensor_buffer_average(const SensorBuffer *buffer) {
    if (buffer == NULL || buffer->size == 0) return 0.0;

    double sum = 0.0;
    for (size_t i = 0; i < buffer->size; i++) {
        sum += buffer->samples[i];
    }

    return sum / (double)buffer->size;
}
```

## Formatter

Use `clang-format` with this `.clang-format` file. It cannot add the blank line
after guard clauses, so add that by hand.

```yaml
BasedOnStyle: Google
IndentWidth: 4
ContinuationIndentWidth: 8
ColumnLimit: 0
PointerAlignment: Right
DerivePointerAlignment: false
AllowShortIfStatementsOnASingleLine: WithoutElse
AllowShortLoopsOnASingleLine: false
AllowShortFunctionsOnASingleLine: None
MaxEmptyLinesToKeep: 1
```
