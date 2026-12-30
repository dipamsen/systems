# F-1 · Unix Command-Line Utilities in C

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md) · [Solutions](../../solutions/foundation/01-unix-utils/)

Build seven classic Unix utilities in C and combine them into a single `utils` binary dispatched through a function pointer table.

- **Platform:** Linux (`x86_64`), C17 and POSIX
- **Default flags:** `-std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` for debugging and leak checks)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · `echo`](#ex-1--implement-echo-using-argc-and-argv-in-c) · [Ex 2 · Tests & GDB](#ex-2--write-regression-tests-and-debug-the-say-command) · [Ex 3 · `cat`](#ex-3--implement-cat-with-standard-input-and-output) · [Ex 4 · `wc`](#ex-4--implement-wc-with-a-word-counting-state-machine) · [Ex 5 · `hexdump`](#ex-5--implement-hexdump-with-hexadecimal-byte-formatting) · [Ex 6 · `head`](#ex-6--implement-head-with-buffered-file-input) · [Ex 7 · `cp`](#ex-7--implement-cp-with-posix-file-descriptors) · [Ex 8 · `grep`](#ex-8--implement-literal-substring-matching-for-grep) · [Final Project · `utils`](#final-project--combine-seven-unix-commands-with-a-function-pointer-table)

---

## Ex 1 · Implement `echo` using `argc` and `argv` in C

**Create:** `say.c`

**Goal:** Write `say`, a minimal `echo`. Print all command-line arguments after the program name in order, separated by a single space, followed by a trailing newline. With no arguments, print only a newline.

**Example:**
```console
$ cc -std=c17 -Wall -Wextra -Werror -g -O0 say.c -o build/say
$ ./build/say hello world
hello world
```

**Edge cases to think about:**
- What should `./build/say a "" b` print? There are three arguments after the program name, including an empty string, so expect two spaces between `a` and `b`.
- Keep the final newline outside the loop.
- Quoted spaces (e.g., `"red fox"`) arrive as a single argument.
- Treat option-like words (e.g., `-n`) as ordinary text.

**Scope:** One C file. Leave options and escape sequences out.

**Sources:** *Beej's Guide to C* §§2.3–2.5, 7.3–7.6, 18.1–18.2 · *CS:APP* §1.2 · *TLPI* §§6.6, 25.1 · `man 3 strlen` · `man 3 printf`

---

## Ex 2 · Write regression tests and debug the `say` command

**Work in:** `fixtures/`, `test.sh` (or a `Makefile`)

**Goal:**
1. Save exact expected stdout fixtures in separate files for:
   - **no arguments**
   - **one word**
   - **two words**
2. Write a test command that:
   - builds `say.c` with `-std=c17 -Wall -Wextra -Werror -g`
   - compares **stdout byte-for-byte**, **stderr** (empty), and **exit status** (`0`) separately
   - preserves trailing newlines and exact bytes when capturing output
   - runs every test and fails with a non-zero exit status on **any** mismatch **or** build error (even if an old `say` binary is still sitting on disk!)
   - cleans up any temporary files on exit
3. Commit your passing baseline (`say.c`, fixtures, and test script — **not** the binary) to Git.
4. Practice debugging a regression:
   - Temporarily break the spacing between two words → run your test command and confirm **only** the two-word test fails
   - Open `gdb ./build/say`, set a breakpoint on the output call, run with two words, and inspect `argc`, `argv[1]`, `argv[2]`, and `i`
   - Fix the defect, rerun all checks, and confirm everything passes

**Scope:** One script or `Makefile` target. Keep fixtures and the test in version control; leave binaries out.

**Sources:** *Pro Git* §2.2 · *CS:APP* §§1.2, 3.7.1 · *GDB* manual · `man 1 diff` · `man 1 cmp` · `man 1 mktemp` · `man bash` (`REDIRECTION`, `trap`)

---

## Ex 3 · Implement `cat` with standard input and output

**Create:** `copyin.c`

**Goal:** Write `copyin`, reading bytes from `stdin` and writing each byte unchanged to `stdout` until input ends.

**Example:**
```console
$ printf 'red\nblue\n' | ./build/copyin
red
blue
```

**Things to think about:**
- What type should hold `getchar()`'s return value, and why?
- How do you distinguish normal `EOF` from a read error?
- How do you detect write or final flush failures (try redirecting stdout to `/dev/full`)?
- Check empty input, no trailing newline, and all 256 byte values (`0x00`–`0xff`).

**Scope:** One byte at a time using `getchar` and `putchar`. Leave filenames and dynamic arrays for later.

**Sources:** *CS:APP* §10.10 · *K&R* §1.5.1 · *Beej's Guide to C* §§9.2–9.3, 9.5 · *TLPI* §13.2 · `man 3 stdin` · `man 3 getchar` · `man 3 putchar` · `man 3 ferror` · `man 3 fflush` · `man 3 setbuf`

---

## Ex 4 · Implement `wc` with a word-counting state machine

**Create:** `count.c`

**Goal:** Write `count`, reading from `stdin` and printing the number of **lines**, **words**, and **bytes** (in that order, separated by spaces, trailing newline).
- **Line:** each `'\n'`
- **Word:** each run of non-whitespace bytes (treat `' '`, `'\t'`, `'\n'`, `'\r'`, `'\f'`, `'\v'` as whitespace)
- **Byte:** every byte read (spaces, newlines, UTF-8 multi-byte sequences, and NUL bytes)

**Examples:**
```console
$ printf 'one  two\n' | ./build/count
1 2 9
$ printf 'one' | ./build/count
0 1 3
```

**Things to think about:**
- What does character classification (`isspace`) guarantee about its return value and valid input range?
- Compare `é\n` (3 bytes in UTF-8) vs `e\n` (2 bytes) under the C locale.
- Check for counter **overflow** before incrementing — and test it with a small artificial limit of `10` bytes (10 succeeds, 11 reports overflow and exits non-zero).
- Carry forward stream-error checking (`ferror(stdin)`, output/flush failures).
- Test empty input (`0 0 0`), whitespace-only, leading/trailing/multiple spaces, no trailing newline, embedded `0x00`, and high bytes (`0x80`–`0xff`).

**Scope:** Keep just counters and a two-state machine (`inside` / `outside` a word).

**Sources:** *CS:APP* §§2.1.4, 2.2.1, 2.3.1 · *K&R* §§1.5.3–1.5.4 · *Beej's Guide to C* Ch. 27 · `man 7 ascii` · `man 3 isspace` · `man 1 wc` · `<stdint.h>` · `<inttypes.h>` · RFC 3629

---

## Ex 5 · Implement `hexdump` with hexadecimal byte formatting

**Create:** `showbytes.c`

**Goal:** Write `showbytes`. Read bytes from `stdin` and print each byte as two lowercase hex digits so spaces, newlines, and NUL bytes are visible. Start each row with the 8-digit lowercase hex byte offset of its first byte (counting from zero), followed by two spaces, **up to 16 bytes per row**, in the order read.

**Example:**
```console
$ printf 'A\n' | ./build/showbytes
00000000  41 0a
```

**Edge cases to think about:**
- Empty input (0 bytes) — print nothing.
- Exact multiple of 16 bytes — don't print an extra blank offset row or extra newline.
- No trailing space after the last byte on a row.
- Bytes with the high bit set (`0x80`–`0xff`) — must print as two hex digits without sign extension.
- Trailing newline on the last row whether it has 1 byte or 16 bytes.
- Stream errors (`ferror(stdin)`, output/flush failures).

**Scope:** Print up to 16 bytes per row in the order read. *(Optional check: inspect the raw bytes of IEEE 754 `float` `1.0f`, `0.0f`, and `-0.0f`.)*

**Sources:** *CS:APP* §§2.1.1, 2.1.3, 2.1.7, 2.1.9 · *Beej's Guide to C* §§15.4.1–15.4.2 (and bitwise ops) · `man 3 printf` · `man 3 endian`

---

## Ex 6 · Implement `head` with buffered file input

**Create:** `first.c`

**Goal:** Write `first`, taking a line count and a filename (`./build/first <count> <file>`). Open the file, print up to that many lines using a fixed buffer and `fgets`, and close it cleanly.
- A line **longer than your fixed buffer** must still count as **one** line.
- Reject **negative counts**, **trailing junk** (e.g., `2abc`), **empty string / non-numbers**, and **counts that overflow** your chosen type — **before** opening the file.

**Example:**
```console
$ printf 'red\nblue\ngreen\n' > colors.txt
$ ./build/first 2 colors.txt
red
blue
```

**Edge cases to think about:**
- Count of `0` (print nothing, exit `0`).
- Last line with no trailing newline.
- Lines much longer than your `fgets` buffer (use a small buffer like `8` or `16` bytes while testing so it's easy to trigger).
- Empty file and leading NUL byte.
- Missing file, wrong argument count, and sending diagnostics to `stderr`.
- Stream errors (`ferror`, `fclose` failure, write failures).

**Scope:** Fixed-size buffer with `fgets`, reading from the named file path.

**Sources:** *Beej's Guide to C* §§5.1–5.5, 9.1–9.3, 9.6 · *TLPI* §3.4 · `man 3 fopen` · `man 3 fgets` · `man 3 strtol` · `man 3 errno`

---

## Ex 7 · Implement `cp` with POSIX file descriptors

**Create:** `copyfile.c`

**Goal:** Write `copyfile` (`./build/copyfile <source> <dest>`). Copy `<source>` to a **new** `<dest>` in fixed-size chunks using POSIX file descriptors (`open`, `read`, `write`, `close`) — not `fopen`/`fread`/`fwrite`.

**Example:**
```console
$ printf 'example\n' > source.txt
$ ./build/copyfile source.txt backup.txt
$ cmp source.txt backup.txt && echo identical
identical
```

**Requirements & edge cases to think about:**
- **Refuse to overwrite** an existing `<dest>` and give the created file sensible permissions.
- Handle **short reads**, **partial writes**, **zero-byte write progress**, and **interrupted syscalls**.
- Close **every** opened fd on every exit path (including if the second `open()` fails), and check `close()`'s return value on the output fd.
- Preserve `errno` if you report an error after cleanup calls.
- Test with an empty file, a file larger than your buffer, binary bytes (`0x00`–`0xff`), an already-existing destination, a missing source, and wrong `argc`.

**Bonus:** Run `strace ./build/copyfile source.txt backup.txt` to inspect the exact syscalls your program makes.

**Sources:** *TLPI* §§3.1–3.4, 4.1–4.6 · *CS:APP* §10.5.1 · `man 2 syscalls` · `man 2 open` · `man 2 read` · `man 2 write` · `man 2 close` · `man 3 errno`

---

## Ex 8 · Implement literal substring matching for `grep`

**Create:** `findtext.c`

**Goal:** Write `findtext` (`./build/findtext <pattern>`). Read lines from `stdin` using POSIX `getline()`, and print every line containing `<pattern>` (plain literal text, case-sensitive).

**Example:**
```console
$ printf 'red\nblue\ngreen\n' | ./build/findtext re
red
green
```

**Note on `-std=c17`:** `getline` is POSIX, not ISO C17 — check `man 3 getline` for the feature test macro needed to compile cleanly under `-std=c17 -Wall -Wextra -Werror`.

**Edge cases to think about:**
- Wrong `argc`.
- Empty pattern `""`.
- Very long line (bigger than any fixed buffer — let `getline` resize as needed).
- Last line with no trailing newline.
- Matching line already ends with `'\n'` (don't add a second blank line).
- Regex metacharacters (e.g., `a.b*`) matched literally.
- **Memory ownership:** release the buffer allocated by `getline` on **every** exit path, including after EOF or error (verify with LeakSanitizer or `valgrind`).
- `ferror(stdin)` vs normal EOF.

**Scope:** Plain literal text, case-sensitive matching.

**Sources:** *Beej's Guide to C* §§5.4, 7.6, 9.3.1, 12.1–12.2, 12.5.1 · `man 3 malloc` · `man 3 getline` · `man 3 strstr`

---

## Final Project · Combine seven Unix commands with a function pointer table

**Work in:** `utils/` (keep Ex 1–8 standalone and runnable; copy/adapt them into `utils/` for the combined build)

**Goal:** Build a single `build/utils` binary that dispatches to all 7 commands (`echo`, `cat`, `wc`, `hexdump`, `head`, `cp`, `grep`) via a **function pointer table**, using separate `.c`/`.h` files and a **`Makefile`**.

**Examples:**
```console
$ ./build/utils echo red blue | ./build/utils wc
1 2 9
$ printf 'red\nblue\ngreen\n' > colors.txt
$ ./build/utils head 2 colors.txt | ./build/utils grep blue
blue
```

**Requirements:**
1. First word after `utils` selects the command; the remaining words are passed as that command's `(argc, argv)`.
2. Define one shared handler type (`int (*handler)(int argc, char **argv)`) in a header with an include guard, alongside each command's entry function.
3. Store the command table as read-only and file-private, and dispatch through the function pointer.
4. Keep file-local helpers private to their translation unit (internal linkage).
5. Unknown command (or missing command) prints available commands to `stderr` and exits non-zero.
6. Split each command into its own `.c` file, compile object files into `build/`, and link `build/utils` with a **`Makefile`** (incremental builds: editing one `.c` file only recompiles that `.o` and relinks).
7. Add a `make test` target (or update `test.sh`) covering all 7 commands, an unknown command, and an empty argument between two words (`utils echo a "" b`).

**Linkage check to try:** Inspect your `.o` files with `nm` to see internal vs external symbols. *(Optional: expose a single read-only command count defined in one `.c` file and declared in the shared header to compare symbols across objects with `nm`.)*

**Sources:** *CS:APP* §§7.1–7.6.1 · *Beej's Guide to C* §§16.2.2–16.2.3, 19.3.2 · *GNU Make* §§1.1–1.5, 2.7 · `man 1 nm`
