# F-2 · C Library for Byte Buffers and Text Parsing

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md) · [Solutions](../../solutions/foundation/02-byte-buffers/)

Build a reusable C library for storing bytes, reading arbitrary-length lines, and splitting delimited text into zero-copy field views, then package it as a static library (`libbytes`) linked into a field-extraction CLI tool.

- **Platform:** Linux (`x86_64`), C17
- **Default flags:** `-std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined -fno-omit-frame-pointer` for sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Resizable array](#ex-1--implement-a-resizable-byte-array-in-c) · [Ex 2 · Line reader](#ex-2--read-arbitrary-length-lines-with-a-growable-buffer) · [Ex 3 · Field views](#ex-3--split-delimited-text-into-zero-copy-field-views) · [Ex 4 · Sliding window](#ex-4--find-the-most-delimiters-in-a-fixed-size-sliding-window) · [Ex 5 · `dlopen` *(opt)*](#ex-5--load-a-shared-library-at-runtime-with-dlopen-optional) · [Final Project · `libbytes`](#final-project--package-libbytes-and-link-a-text-processing-client)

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

---

## Ex 2 · Read arbitrary-length lines with a growable buffer

**Create:** `number.c`

**Goal:** Build `number` **without** using `getline()`. Write a reusable line-reading function backed by your growable byte buffer that reads one line at a time from a `FILE *`, and use it in `number` to print each line prefixed by its 1-based line number.

**Example:**
```console
$ printf 'first\n\nlast' | ./build/number
1 first
2
3 last
```

**Requirements & edge cases to think about:**
- **Distinct return statuses:** let the caller cleanly distinguish between **(1) line read**, **(2) clean EOF**, and **(3) error** (read error or allocation failure) — a zero-length payload is an *empty line*, not EOF!
- **Buffer reuse:** reset the buffer's `len` to `0` for each new line while keeping its grown `cap` — a short line after a very long line must not show stale bytes from the previous line.
- **Empty lines:** notice in the example that an empty line (`\n`) prints `2` (no trailing space after `2`!).
- **Final line without a newline:** deliver that last line once, then report clean EOF on the next call.
- **Empty input:** 0 bytes prints nothing and exits `0`.
- **Allocation failure mid-line:** keep the partial line's existing allocation valid and safe to inspect/destroy, and report an error status.
- **Memory safety:** zero leaks and zero out-of-bounds reads under ASan/UBSan or `valgrind`.

**Scope:** Keep one line in memory at a time and reuse the same growable buffer across calls.

**Sources:** *CS:APP* §§9.11.9–9.11.10, 10.5.2 · *Beej's Guide to C* §§9.3, 12.5 · *CII* §§2.1–2.4, 5.3 · `man 3 getline` · `man 3 ferror` · `man 3 realloc`

---

## Ex 3 · Split delimited text into zero-copy field views

**Create:** `fields.c`

**Goal:** Write `fields`. Read one line from `stdin` (reusing your growable line reader) and print the byte length of each comma-separated field on a single line, separated by spaces.
- Represent each field as a **zero-copy view** — a struct holding a `const` pointer into the line buffer and a byte length (no copying of field bytes!).
- Collect the views into a dynamically growing array of views using the same doubling rule as Ex 1 — this time checking that `capacity * sizeof(view)` fits in `size_t` before allocating.

**Example:**
```console
$ printf 'red,,blue,\n' | ./build/fields
3 0 4 0
```

**Requirements & edge cases to think about:**
- **Empty fields:** consecutive delimiters (`,,`), a leading delimiter (`,a`), and a trailing delimiter (`blue,`) all produce empty (`0`-length) fields.
- **Line ending:** strip/ignore the line ending (`\n`) before splitting; handle a line without a trailing newline too.
- **Empty line vs empty input:** what should `"\n"` print (`0`) vs `""` (empty input — nothing)?
- **Bounded search:** use a length-bounded search (like `memchr`) rather than NUL-terminated string functions so embedded NUL bytes (`0x00`) work and searches never read past the valid slice length.
- **Ownership & lifetime:** the line buffer owns the bytes; views only borrow them — never free a view's pointer, and keep the line buffer alive and un-reallocated until after all views have been used.
- **Overflow & leaks:** guard `capacity * sizeof(view)` against `size_t` overflow, handle allocation failures cleanly, and verify zero leaks under ASan/UBSan.

**Scope:** Single delimiter (`,`), omit quoting, ignore the line ending, keep empty fields.

**Sources:** *CII* §§2.4, 15.3, 16.1 · *Beej's Guide to C* §§12.5, 16.1.1 · `man 3 memchr` · `man 3 realloc`

---

## Ex 4 · Find the most delimiters in a fixed-size sliding window

**Create:** `span.c`

**Goal:** Build `span` on top of your growable line reader (`./build/span <width> <delim>`). For each line read from `stdin` (excluding the newline), find the contiguous span of width `k` containing the most occurrences of the delimiter byte, and print its starting byte offset and delimiter count (`<offset> <count>`). Break ties by keeping the **earliest** starting offset.
- Implement a **baseline** version that rescans each window (`O(nk)`), then a **sliding-window** version using two moving boundaries (`O(n)`), and compare the number of byte inspections in each (especially when `k` is near `n / 2`).

**Example:**
```console
$ printf 'a,,b,c\n' | ./build/span 3 ,
0 2
```

**Requirements & edge cases to think about:**
- **Argument validation:** reject width `<= 0`, trailing junk, overflow, wrong `argc`, or a delimiter argument that isn't a single byte — exit non-zero with a diagnostic on `stderr`.
- **Line shorter than `k`:** has no valid width-`k` span (handle cleanly without underflowing `len - k`!).
- **Exact length `k`:** single valid window starting at offset `0`.
- **Ties:** keep the earliest starting offset (strictly `>` updates the best, not `>=`).
- **Last window:** make sure you inspect the final full window (`[len - k, len)`) without reading past `len`.
- **Zero matches:** a line of length `>= k` with zero delimiters still has a best span (`0 0`).
- **In-place & constant space:** do not mutate the line buffer, use `O(1)` extra storage, and verify zero leaks/OOB accesses under ASan/UBSan.

**Scope:** One line at a time, excluding `\n`. Constant auxiliary storage.

**Sources:** *ODS* §§1.3–1.5 · USACO Guide (two pointers & sliding windows) · `man 3 strtol`

---

## Ex 5 · Load a shared library at runtime with `dlopen` *(optional)*

**Create:** `dltest.c` (plus a shared-library build of your field splitter)

**Goal:** Package your field splitter behind a narrow function accepting a borrowed byte range, then build three separate clients against it:
1. A **static** client (linked against `.a`)
2. A **shared-library** client (linked dynamically against `.so`)
3. A **runtime-loading** client that loads your `.so` explicitly by path at runtime (`dlopen` / `dlsym` / `dlclose`)

Inspect dynamic dependencies, exported symbol tables, and relocation entries for a call (`readelf` / `nm` / `ldd`).

**Expected behavior:**
- All three clients produce identical results (including on empty fields).
- In a temporary copy, rename the `.so` file: the static client still runs, while the explicit loader cleanly reports a missing file and handles an unknown symbol without calling it.

**Requirements & edge cases to think about:**
- Export the splitter symbol while keeping internal helpers hidden from dynamic exports.
- Clear and check `dlerror()` properly around `dlsym()` (distinguish lookup failure from a valid null-valued symbol).
- Match the function pointer type exactly across the `dlsym` boundary, keep the library handle open while the pointer is in use, and release all library-owned objects before unloading.

**Scope:** Trusted local library; inspect only the relocation mechanism your compiler emitted (PLT/GOT).

**Sources:** *CS:APP* §§7.10–7.12 · `man 8 ld.so` · `man 3 dlopen` · `man 3 dlsym` · `man 1 readelf` · `man 1 nm`

---

## Final Project · Package `libbytes` and link a text-processing client

**Work in:** `libbytes/` (keep Ex 1–4 standalone and runnable; package the library and clients in `libbytes/`)

**Goal:** Package your byte buffer, line reader, and field splitter into a static library **`libbytes.a`**, and link two separate client executables against it:
1. **`pick`** (`./build/pick <field_num>`): prints the 1-based comma-separated field from every line of `stdin`.
2. **`grep`** (`./build/grep <pattern>`): reuses `libbytes`'s line reader to print matching lines (verifying a second independent client works against the same library).

**Example:**
```console
$ printf 'red,10\nblue,20\n' | ./build/pick 2
10
20
```

**Requirements:**
1. **Opaque buffer type (information hiding):** declare the buffer struct as an incomplete type in the public header (`bytes.h`), keeping its fields private to the `.c` implementation. Expose create, destroy, length, and borrowed read-only view functions in the public API (keep the small `view` struct public).
2. **One generic growable array:** reuse a single generic array implementation (fixed element size, `void *` + `memcpy`, checked byte-size overflow before growth) to back **both** byte storage and the array of field views in `pick`.
3. **ABI stability check:** reorder the private fields inside your opaque buffer struct, rebuild `libbytes.a`, and **relink** the existing client `.o` files (without recompiling them) — both `pick` and `grep` must still produce identical results!
4. **Static archive & `Makefile`:** archive the library objects into `build/libbytes.a` (`ar`) and link `build/pick` and `build/grep` against it, with incremental rebuilds and a `make test` target.
5. **Edge cases to test:**
   - 1-based field indexing (`pick 0`, negative, non-numeric, or overflow rejected before reading).
   - Requested field beyond the number of fields on a line (decide/handle cleanly — e.g., empty line or skip, consistently).
   - Adjacent empty fields (`,`, `,,`, trailing `,`), short row followed by a long row that forces buffer reallocation (verify no stale pointer into old storage is ever used!), and lines without a trailing newline.
   - Zero leaks and zero OOB accesses under ASan / LSan / UBSan.

**Scope:** Static library (`libbytes.a`) with `pick` and `grep` clients. Shared library (`.so`) and CMake are optional.

**Sources:** *CII* §§2.1–2.4, 10.1–10.2 · *Beej's Guide to C* §§11.3, 12.2, 12.5, 35.5 · *TLPI* §41 · `man 1 ar` · `man 3 memcpy` · `man 3 realloc`
