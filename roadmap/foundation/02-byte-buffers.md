# 1.2 · C Library for Byte Buffers and Text Parsing

Build a reusable C library for storing bytes, reading arbitrary-length lines, and splitting delimited text into zero-copy field views, then package it as a static library (`libbytes`) linked into a field-extraction CLI tool.

- **Platform:** Linux (`x86_64`), C17
- **Default flags:** `-std=c17 -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined -fno-omit-frame-pointer` for sanitizer builds)
- **Build dir:** `build/` (gitignored)
- **References:** See [REFERENCES.md](../REFERENCES.md) for book abbreviations (`TLPI`, `CS:APP`, `ODS`, etc.)

---

## Ex 1 · Implement a resizable byte array in C

**Create:** `reverse.c`

**Goal:** Build a dynamic byte array in C (`struct` holding pointer, length, and capacity) with operations to:
- create/initialize an empty byte array
- append a byte (growing capacity when full)
- read a byte by position
- release its memory

Use it in a program named `reverse` that reads all bytes from `stdin` and writes them to `stdout` in reverse order.

**Example:**
```console
$ printf 'hello world' | ./build/reverse
dlrow olleh
```

**Requirements & edge cases to think about:**
- Start with an initial capacity of **4 bytes** so small examples force multiple growths.
- Preserve **all** bytes — including embedded NUL bytes (`0x00`), high bytes (`0xff`), and newlines (reverse every byte, including any trailing newline).
- Handle empty input (`0` bytes) cleanly with zero leaks.
- **Safe reallocation:** if growth fails (or the new capacity would overflow `size_t`), leave the original pointer, length, and capacity completely intact — don't leak or overwrite the old buffer!
- **Growth cost experiment:** count how many existing bytes would need copying across growths when increasing capacity by `+1` vs **doubling** on the same input stream.
- **Sanitizer build:** keep both a normal build and a debug build with `-fsanitize=address,undefined -fno-omit-frame-pointer -g`, and verify zero leaks and zero out-of-bounds accesses.

**Scope:** One C file using `malloc`, `realloc`, and `free`.

**Sources:** *TLPI* §§6.3, 7.1.2 · *Beej's Guide to C* §§12.1–12.2 · *CS:APP* §§2.3.4, 9.11 · *ODS* §§1.3–1.5, 2.1 · `man 3 malloc` · `man 3 realloc`
