# LANG-1 · An Interpreter for a Small Expression Language

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a complete four-phase tree-walking interpreter (`scan` → `parse` → `resolve` → `evaluate`) for a small lexically scoped 16-bit unsigned expression language — tracking exact zero-based byte offsets through every phase, catching static binding errors across untaken branches, avoiding C/C++ integer-promotion UB in 16-bit arithmetic, and recovering cleanly across lines.

- **Platform:** Linux (`x86_64`), C17 (`gcc`) or C++20 (`g++`)
- **Default flags (C17):** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Scanner](#ex-1--scan-a-line-into-tokens-and-byte-ranges) · [Ex 2 · Parser](#ex-2--parse-nested-expressions-into-a-syntax-tree) · [Ex 3 · Name resolver](#ex-3--resolve-each-name-to-its-enclosing-binding) · [Ex 4 · Evaluator](#ex-4--evaluate-a-resolved-tree-with-explicit-arithmetic-rules) · [Final Project · Line interpreter](#final-project--run-a-line-oriented-interpreter-with-diagnostics)

### Language Specification

All exercises implement this exact expression language:

- **Lexical rules:** ignore ASCII whitespace; identifiers start with an ASCII letter (`[A-Za-z]`) and continue with ASCII letters or digits (`[A-Za-z0-9]`); reserved lowercase keywords are `let`, `in`, and `ifz`; integer literals are unsigned decimal integers in `0..65535`; `-` is always a separate binary operator token (no unary minus).
- **Grammar** (braces `{ ... }` denote zero or more repetitions):
  ```text
  expr    = "let" name "=" expr "in" expr | sum
  sum     = product { ("+" | "-") product }
  product = primary { ("*" | "/") primary }
  primary = number | name | "(" expr ")" | "ifz" "(" expr "," expr "," expr ")"
  ```
- **Precedence & evaluation:** `*` and `/` bind tighter than `+` and `-`; operators at the same level associate **left-to-right**; operands evaluate **left-to-right**. Arithmetic wraps modulo `65536` (`+`, `-`, `*`); `/` performs unsigned integer division (truncating toward zero) and reports a runtime error at the `/` byte offset on division by zero. `ifz(test, yes, no)` evaluates `test` once, then evaluates **only** `yes` if `test == 0` or **only** `no` otherwise.
- **Scoping & diagnostics:** in `let name = init in body`, `name` is visible inside `body` (shadowing any outer binding of the same name) but **not** inside `init`. Name resolution checks the entire AST (including both arms of `ifz`) before evaluation begins. All error offsets are 0-based byte offsets into the input line (excluding any trailing `\n`).

---

## Ex 1 · Scan a line into tokens and byte ranges

**Create:** `scan.c` (or `scan.cpp`)

**Goal:** Write a scanner for the [Language Specification](#language-specification) that tokenizes an input line into typed tokens carrying their half-open byte span `[start, end)` (plus numeric value for literals) terminated by an `EOF` token at `len`. Stop at the first malformed byte or out-of-range integer (`> 65535`) and report its exact starting byte offset.

**Example:**
```console
$ printf 'let x=12 in x\n' | ./build/scan
LET[0,3) NAME[4,5) EQ[5,6) NUM(12)[6,8) IN[9,11) NAME[12,13) EOF[13,13)
$ printf '3+@\n' | ./build/scan
scan error at byte 2: unexpected character '@'
```

**Expected behavior:**
- `let x=12 in x` yields spans `[0,3)`, `[4,5)`, `[5,6)`, `[6,8)`, `[9,11)`, `[12,13)` followed by `EOF` at `13`.
- `let2` scans as a single `NAME` token (`[0,4)`), not `LET` followed by `2` (maximal munch).
- `3+@` fails at byte `2`; `65536` fails at byte `0` (start of the out-of-range literal).

**Requirements & edge cases to think about:**
- Consume the entire `[A-Za-z][A-Za-z0-9]*` run before checking whether it equals `"let"`, `"in"`, or `"ifz"`.
- Keep tokens as lightweight spans referencing the original line buffer (avoid copying every identifier) while keeping the line buffer alive for the token array's lifetime.
- Check for overflow *before* multiplying/adding each decimal digit so `99999999999999999999` never triggers integer overflow UB.

**Scope:** ASCII-only single-line scanner stopping at the first error; `-` is always a standalone token.

**Sources:** Cornell CS 4120 (Lexical Analysis / Finite Automata) · LLVM Kaleidoscope Tutorial (Ch. 1: Lexer)

---

## Ex 2 · Parse nested expressions into a syntax tree

**Create:** `parse.c` (or `parse.cpp`)

**Goal:** Write a recursive-descent parser over your token stream implementing the full grammar (`let`, `sum`, `product`, `primary`, `ifz`, and parentheses), printing the resulting AST in prefix S-expression form. Preserve source byte offsets on operators and names, enforce end-of-input after the root expression, and bound nesting depth cleanly.

**Example:**
```console
$ printf '8-3-1*2\n' | ./build/parse
(- (- 8 3) (* 1 2))
$ printf '8-(3-1)*2\n' | ./build/parse
(- 8 (* (- 3 1) 2))
$ printf '1 2\n' | ./build/parse
parse error at byte 2: unexpected token '2'
$ printf '(1\n' | ./build/parse
parse error at byte 2: expected ')'
```

**Expected behavior:**
- `8-3-1*2` parses as `(- (- 8 3) (* 1 2))`; `8-(3-1)*2` parses as `(- 8 (* (- 3 1) 2))`.
- `1 2` (trailing junk) fails at byte `2`; `(1` (missing closing paren) fails at byte `2` (the `EOF` offset).
- `let x=1 in x+2` parses `x+2` as the body of `let`; `let x=1 in let y=2 in x+y` nests right-associatively as specified by `expr`.

**Requirements & edge cases to think about:**
- Parse left-associative binary levels (`sum`, `product`) with an iterative loop rather than right-recursion so `a-b-c` groups as `(a-b)-c` and long flat chains don't blow the parser call stack!
- Track explicit recursion depth (e.g., max `64` or `128`) separately from total token count so deeply nested `(((...)))` fails cleanly instead of overflowing the C stack.
- Free all AST nodes cleanly on both normal exit and mid-parse failure (zero leaks under ASan).

**Scope:** AST construction, prefix printing, and syntax-error offset reporting; no name resolution or evaluation yet.

**Sources:** Cornell CS 3110 (Abstract Syntax & Parsing) · LLVM Kaleidoscope Tutorial (Ch. 2: Implementing a Parser and AST)

---

## Ex 3 · Resolve each name to its enclosing binding

**Create:** `resolve.c` (or `resolve.cpp`)

**Goal:** Walk the parsed AST with a lexical binding stack to resolve every identifier reference before evaluation. For each `let name = init in body`, resolve `init` *before* pushing `name`, resolve `body` with `name` on top, and pop `name` upon leaving `body`. Annotate every variable reference node with its lexical distance (`0` = top/nearest binding, `1` = next enclosing, etc.), checking **all** branches and reporting the first unbound identifier's byte offset.

**Example:**
```console
$ printf 'let x=2 in let y=x in x+y\n' | ./build/resolve
(let x=2 (let y=x@0 (+ x@1 y@0)))
$ printf 'ifz(0,4,z)\n' | ./build/resolve
resolve error at byte 8: unbound name 'z'
```

**Expected behavior:**
- In `let x=2 in let y=x in x+y`, the `x` inside `y`'s initializer resolves to depth `0`; in `x+y`, `x` resolves to depth `1` and `y` resolves to depth `0`.
- In `let x=4 in (let x=x+1 in x)*x`, the `x` in `x+1` resolves to the *outer* `x` (`depth 0` before inner `x` is pushed), the inner body's `x` resolves to the inner `x` (`depth 0`), and the trailing `*x` resolves to the outer `x` (`depth 0` after inner `x` is popped)!
- `ifz(0,4,z)` reports unbound `z` at byte `8` even though `0` would select the `4` arm at runtime.

**Requirements & edge cases to think about:**
- Search the binding stack from top to bottom so inner declarations cleanly shadow outer ones without mutating or destroying the outer entry.
- Verify `let x=x in x` fails resolution on the initializer's `x` (byte `6`), since `x` is not yet in scope during its own initializer.

**Scope:** Static lexical scope resolution via a binding stack; no global variables, functions, or mutation.

**Sources:** Cornell CS 3110 (Environments; Substitution & Binding)

---

## Ex 4 · Evaluate a resolved tree with explicit arithmetic rules

**Create:** `eval.c` (or `eval.cpp`)

**Goal:** Write a tree-walking evaluator over a resolved AST using a runtime value stack indexed directly by each variable node's annotated lexical distance. Evaluate `ifz` lazily (running only the selected arm), perform exact unsigned 16-bit wrapping arithmetic (`+`, `-`, `*`) and unsigned division (`/`), report division by zero at the `/` token's byte offset, and unwind the value stack cleanly on error.

**Example:**
```console
$ ./build/eval
let x=3 in ifz(x-3,7,9/0) -> 7
65535+2                   -> 1
0-1                       -> 65535
65535*65535               -> 1
9/0                       -> evaluate error at byte 1: division by zero
```

**Expected behavior:**
- `let x=3 in ifz(x-3,7,9/0)` evaluates to `7` without triggering `9/0`.
- `65535+2 -> 1`, `0-1 -> 65535`, `65535*65535 -> 1`.
- `9/0` reports an evaluation error at byte `1` (the offset of `/`) and leaves the value stack empty/clean.

**Requirements & edge cases to think about:**
- **Watch C/C++ integer promotion UB:** in C and C++, multiplying two `uint16_t` values promotes both to signed `int`, where `65535 * 65535` overflows `INT32_MAX` (undefined behavior caught by UBSan!). Cast both operands to `uint32_t` before `+`, `-`, `*`, and narrow the result back to `uint16_t`.
- Evaluate binary operands strictly left-to-right (so `(1/0) + (2/0)` reports byte `2`, not byte `10`).
- Enforce an evaluation depth bound (or explicit stack) so long flat chains don't overflow the host call stack.

**Scope:** Unsigned 16-bit wrapping arithmetic, lazy `ifz`, lexical value stack, clean error unwinding.

**Sources:** LLVM Kaleidoscope Tutorial (Ch. 5: Control Flow) · *Beej's Guide to C* (Integer Types & Conversions)

---

## Final Project · Run a line-oriented interpreter with diagnostics

**Work in:** `interp/` (`scan.h/.c`, `parse.h/.c`, `resolve.h/.c`, `eval.h/.c`, `main.c`, `test_interp.c`, `Makefile`)

**Goal:** Connect all four phases (`scan` → `parse` → `resolve` → `evaluate`) into **`build/interp`**, a line-oriented interpreter that reads one expression per line from `stdin` (or a file), stops at the first failing phase, and prints either the decimal result or `<phase> <offset>` (plus optional diagnostic text in verbose mode). Reset all bindings and temporary storage cleanly between lines so an error on one line never poisons the next.

**Example:**
```console
$ printf 'let x=4 in (let x=x+1 in x)*x\nx\n2/(3-3)\n6*7\n' | ./build/interp
20
resolve 0
evaluate 1
42
```

**Expected behavior:**
- Exact single-line contract (`<value>` on success, `<phase> <offset>` on failure):
  - `8-3-1*2` → `3`
  - `65535*65535` → `1`
  - `let x=4 in (let x=x+1 in x)*x` → `20`
  - `ifz(0,7,9/0)` → `7`
  - `ifz(0,4,z)` → `resolve 8`
  - `3+@` → `scan 2`
  - `(1` → `parse 2`
  - `2/(3-3)` → `evaluate 1`
- **Boundary check:** executing a valid expression immediately after a nesting-depth error, a bad token (`scan`), an unclosed paren (`parse`), and a failed `let` initializer (`evaluate`) produces the exact original result every time with zero leaked memory or stale stack entries.

**Requirements:**
1. **Strict phase ordering:** scan the full line first, then parse the full token stream, then resolve the whole AST, then evaluate — never mix evaluation with parsing or skip static resolution on untaken branches.
2. **Clean per-line lifetimes:** keep the input line alive until diagnostics are formatted, then release all tokens, AST nodes, and stacks cleanly on every exit path before reading the next line.
3. **Documented resource limits:** explicitly document your maximum line length, token/AST node cap, and nesting depth cap, and test that exceeding any cap produces a clean error rather than a crash.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` verifying all 8 reference cases above, left-to-right evaluation order, shadowing edge cases, 16-bit wraparound (`65535*65535`), post-error recovery across consecutive lines, and zero memory leaks.

**Scope:** Line-oriented expression interpreter (one complete expression per line, fixed grammar, deterministic `scan`/`parse`/`resolve`/`evaluate` diagnostics).

**Sources:** Cornell CS 3110 (From Source to Evaluation) · Clang AddressSanitizer Documentation
