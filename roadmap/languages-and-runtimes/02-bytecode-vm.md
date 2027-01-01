# LANG-2 · A Bytecode Compiler and Virtual Machine

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Compile a lexically scoped 16-bit expression language down to a verified stack-machine bytecode and run it on an instruction loop — starting with an arithmetic stack VM, lowering resolved ASTs with separate value and binding stacks, patching forward jumps for lazy conditionals, building a static single-pass bytecode verifier, and differentially testing the compiler + VM against a tree-walking evaluator.

- **Platform:** Linux (`x86_64`), C17 (`gcc`) or C++20 (`g++`)
- **Default flags (C17):** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Arithmetic stack VM](#ex-1--run-an-arithmetic-stack-machine) · [Ex 2 · Straight-line compiler](#ex-2--compile-arithmetic-and-scoped-names) · [Ex 3 · Conditional jump patching](#ex-3--patch-forward-jumps-for-conditionals) · [Ex 4 · Bytecode verifier](#ex-4--reject-inconsistent-stack-states-before-execution) · [Final Project · Differential testing](#final-project--compare-the-compiler-and-interpreter-on-the-same-inputs)

### Bytecode Contract

Every program is an array of fixed instruction structs `(opcode, uint16_t operand, size_t src_offset)` indexed from `0`. The VM maintains two initially empty stacks of `uint16_t` values — an **operand (value) stack** and a **binding stack** — and advances `pc` by `1` unless a jump or `RET` overrides it. Jumps are forward-only (`pc < target < prog_len`).

- **Arithmetic & language rules:** `+`, `-`, `*` wrap modulo `65536` (widen to `uint32_t` before multiplying to avoid C/C++ signed-promotion UB!); `/` performs unsigned integer division (truncating toward zero) and faults with division-by-zero carrying the `/` instruction's `src_offset`. In `let name = init in body`, `name` is pushed onto the binding stack after `init` and popped after `body`; lexical distance `0` is the newest binding. In `ifz(test, yes, no)`, only `yes` runs when `test == 0`, otherwise only `no`.

| Instruction | Value stack effect | Binding stack effect | Behavior |
| --- | --- | --- | --- |
| `PUSH n` | `-> n` (`+1`) | — | Push 16-bit literal `n` |
| `ADD` / `SUB` / `MUL` / `DIV` | `left, right -> res` (`-1`) | — | Pop `right`, then pop `left`, push `left op right` |
| `BIND` | `val ->` (`-1`) | `-> val` (`+1`) | Move top value onto binding stack |
| `GET d` | `-> val` (`+1`) | reads depth `d` | Push binding at distance `d` from top (`0` = newest) |
| `UNBIND` | — | `val ->` (`-1`) | Pop newest binding (leaves value stack untouched) |
| `JZ t` | `test ->` (`-1`) | — | Pop `test`; if `test == 0`, set `pc = t` |
| `JMP t` | — | — | Set `pc = t` unconditionally |
| `RET` | `res ->` (must be depth `1`) | must be depth `0` | Halt and return `res` |

---

## Ex 1 · Run an arithmetic stack machine

**Create:** `vm_arith.c` (or `vm_arith.cpp`)

**Goal:** Implement a fixed-capacity stack VM supporting `PUSH`, `ADD`, `SUB`, `MUL`, `DIV`, and `RET` from the [Bytecode Contract](#bytecode-contract), logging each step's `pc` and stack contents, and reporting distinct errors for stack underflow, stack overflow, division by zero, missing `RET`, and invalid final stack height. Include a CLI mode that reads space-separated tokens (bare decimals as `PUSH` shorthand) from `stdin` and prints the result or `error`.

**Example:**
```console
$ printf '8 3 SUB 2 MUL RET\n' | ./build/vm_arith
10
$ printf '0 1 SUB RET\n' | ./build/vm_arith
65535
$ printf '4 SUB RET\n' | ./build/vm_arith
error
```

**Expected behavior:**
- `PUSH 8, PUSH 3, SUB, PUSH 2, MUL, RET` returns `10` with peak value-stack depth `2`.
- `PUSH 4, SUB` fails at index `1` (`UNDERFLOW`) without popping `4`.
- Single-line check cases: `8 3 SUB 2 MUL RET -> 10`, `9 2 DIV RET -> 4`, `0 1 SUB RET -> 65535`, `4 SUB RET -> error`, `1 2 RET -> error`, `8 0 DIV RET -> error`, `4 -> error`.

**Requirements & edge cases to think about:**
- Pop `right` first, then `left` for `SUB` and `DIV` (`PUSH 8, PUSH 3, SUB` must compute `8 - 3 = 5`, not `3 - 8`!).
- Check `pc < prog_len` before fetching, check stack capacity before pushing, and check stack depth `>= 2` before popping either operand.
- Widen operands to `uint32_t` before multiplying so `65535 * 65535` wraps cleanly to `1` without UBSan signed-overflow errors.

**Scope:** Arithmetic instructions + `RET` only, fixed stack capacity, direct instruction input.

**Sources:** Nand2Tetris (Project 7: Stack Arithmetic) · JVM Spec SE 21 (§2.6 Frames, §2.11 Instruction Summary)

---

## Ex 2 · Compile arithmetic and scoped names

**Create:** `compile_expr.c` (or `compile_expr.cpp`)

**Goal:** Write a postorder compiler over a resolved AST (either parsed by your LANG-1 front end or constructed directly in tests with lexical distances and source offsets) that emits bytecode for literals, binary operators, `let` bindings (`init` → `BIND` → `body` → `UNBIND`), and variable references (`GET d`), ending with a single `RET`. Extend your VM with `BIND`, `GET`, and `UNBIND` and run the emitted bytecode.

**Example:**
```console
$ ./build/compile_expr "let x=5 in x-2"
0: PUSH 5
1: BIND
2: GET 0
3: PUSH 2
4: SUB
5: UNBIND
6: RET
result: 3
```

**Expected behavior:**
- `let x=5 in x-2` compiles to `PUSH 5, BIND, GET 0, PUSH 2, SUB, UNBIND, RET` and evaluates to `3`.
- Nested bindings (`let x=2 in let y=x in x+y`) read the outer variable via `GET 1` and the inner via `GET 0`, preserving intermediate values on the operand stack while `UNBIND` removes expired bindings cleanly.

**Requirements & edge cases to think about:**
- Verify every compiled expression has net value-stack effect **`+1`** and net binding-stack effect **`0`** — leaving `RET` with exact heights `(value=1, binding=0)`.
- Preserve each node's original `src_offset` on every emitted instruction (especially `DIV`, and even inside unused bindings) so runtime diagnostics still point to the exact input byte.
- Keep separate stacks for operands and bindings so temporary sub-expression results never shift variable distances `d`.

**Scope:** Straight-line expressions (no `ifz` jumps yet), in-memory bytecode emission + VM execution.

**Sources:** Cornell CS 4120 (Lowering to IR) · JVM Spec SE 21 (§2.6: Local Variables & Operand Stacks)

---

## Ex 3 · Patch forward jumps for conditionals

**Create:** `compile_ifz.c` (or `compile_ifz.cpp`)

**Goal:** Extend your compiler and VM to support `ifz(test, yes, no)` using `JZ` and `JMP` with forward **backpatching**: emit `test`, emit a placeholder `JZ`, emit the nonzero (`no`) arm, emit a placeholder `JMP`, patch the `JZ` target to the start of the zero (`yes`) arm, emit `yes`, and patch the `JMP` target to the common join point immediately after `yes`.

**Example:**
```console
$ ./build/compile_ifz "ifz(0,7,9/0)"
0: PUSH 0
1: JZ 6
2: PUSH 9
3: PUSH 0
4: DIV
5: JMP 7
6: PUSH 7
7: RET
trace: pc=0 -> pc=1 (taken -> 6) -> pc=6 -> pc=7 | result: 7
```

**Expected behavior:**
- `ifz(0,7,9/0)` emits `0: PUSH 0, 1: JZ 6, 2: PUSH 9, 3: PUSH 0, 4: DIV, 5: JMP 7, 6: PUSH 7, 7: RET`, executing only indices `0, 1, 6, 7` and returning `7`.
- Changing `0` to `1` executes `0, 1 (not taken), 2, 3, 4` and faults with division-by-zero carrying the original byte offset of `/`.
- Deeply nested conditionals (`ifz(ifz(...), ..., ifz(...))`) patch each jump site independently without clobbering outer patch slots.

**Requirements & edge cases to think about:**
- Store each unfinished jump's instruction index in a local variable (stack frame of the recursive emitter) so nested `ifz` expressions never collide.
- Verify both arms leave identical stack heights `(value + 1, binding + 0)` at the common continuation point regardless of differing arm lengths or inner `let` bindings.

**Scope:** Forward jumps only (`JZ`, `JMP`) measured in absolute instruction indices; nested conditionals and `let` inside arms.

**Sources:** Nand2Tetris (Project 8: Program Control) · LLVM Kaleidoscope Tutorial (Ch. 5: Control Flow & Merge Blocks)

---

## Ex 4 · Reject inconsistent stack states before execution

**Create:** `verify.c` (or `verify.cpp`)

**Goal:** Write a static single-pass **bytecode verifier** (`vm_verify(prog, &max_val_depth, &max_bind_depth)`) that validates a bytecode program *before* execution. Check valid opcodes, operand bounds, and strictly forward jump targets (`pc < t < prog_len`), then propagate `(value_depth, binding_depth)` forward from index `0` (`(0, 0)`), rejecting stack underflow/overflow, out-of-range `GET d`, mismatched incoming `(value_depth, binding_depth)` at any join point, unreachable instructions, fall-through past the end, and invalid `RET` states.

**Example:**
```console
$ ./build/verify
prog "ifz(0,7,9/0)": ACCEPTED (max_val_depth=2, max_bind_depth=0)
prog "PUSH 0, JZ 3, PUSH 1, PUSH 2, RET": REJECTED at pc=3 (stack height mismatch: 0 vs 1)
prog "PUSH 1, RET, PUSH 2, RET": REJECTED at pc=2 (unreachable instruction)
prog "GET 0, RET": REJECTED at pc=0 (binding depth 0 <= d=0)
```

**Expected behavior:**
- `PUSH 0, JZ 3, PUSH 1, PUSH 2, RET` is **rejected** at index `3` because `JZ 3` arrives with value depth `0` while fall-through from `PUSH 1` arrives with value depth `1` (even though literal `0` would take only one path at runtime!).
- The compiled `ifz(0,7,9/0)` program from Ex 3 is **accepted** with `max_val_depth = 2` and `max_bind_depth = 0`.
- Programs with backward jumps (`t <= pc`), out-of-bounds jumps (`t >= prog_len`), missing `RET` (falling off the end), or dead/unreachable instructions are all rejected statically.

**Requirements & edge cases to think about:**
- Because all jumps are strictly forward, processing `pc = 0 .. prog_len - 1` guarantees every predecessor of `pc` has already propagated its state before `pc` is inspected!
- Track for each instruction `i` whether it has been reached (`bool seen[i]`) and its expected `(val_depth[i], bind_depth[i])`: if `!seen[i]` when visiting `i`, reject as unreachable; when propagating to a successor `s`, either record `(v, b)` if unseen or require exact equality if already seen.
- Remember static verification proves structural/stack safety, while dynamic division-by-zero (`DIV` by `0`) remains the VM's runtime check.

**Scope:** Single-pass structural and stack-depth verifier for forward-jump bytecode; reports predicted peak value and binding depths.

**Sources:** JVM Spec SE 21 (§4.9 Static & Structural Constraints, §4.10 Verification of Class Files)

---

## Final Project · Compare the compiler and interpreter on the same inputs

**Work in:** `vm/` (`frontend.h/.c`, `eval.h/.c`, `compiler.h/.c`, `verify.h/.c`, `vm.h/.c`, `main.c`, `test_diff.c`, `Makefile`)

**Goal:** Combine one shared front end (`scan` → `parse` → `resolve`, as in LANG-1), a tree-walking reference evaluator, your bytecode compiler, static verifier, and stack VM into **`build/vm`**, and run **differential testing** across both hand-written edge cases and a seeded random expression generator (nested `let`s, shadowing, `ifz`, and wrapping arithmetic). Verify that both back ends agree 100% on every result, runtime error kind, and exact error byte offset, and that runtime peak depths never exceed the verifier's static prediction.

**Example:**
```console
$ ./build/vm --diff
case "ifz(1,99,9/0)":             tree=evaluate:10  vm=evaluate:10  (MATCH)
case "let x=3 in ifz(x-3,x*x,1/0)": tree=9          vm=9            (MATCH, peak_v=2/pred=2)
case "8-3-1":                     tree=4            vm=4            (MATCH)
random diff-fuzz (5000 trees, seed=42): 5000/5000 MATCH, 0 verifier failures
```

**Expected behavior:**
- Both back ends agree on `ifz(1,99,9/0)` (division by zero at byte `10`), `let x=3 in ifz(x-3,x*x,1/0)` (`9`), and `8-3-1` (`4`).
- **Boundary check:** flipping only a `0` test to `1` in `ifz` flips execution to the alternate arm with the exact original source offset for any error, and running consecutive expressions starts with both stacks completely empty (`depth = 0`) even after prior runtime errors.
- On every generated program, `vm_verify` succeeds and `observed_peak_val <= predicted_max_val` and `observed_peak_bind <= predicted_max_bind`.

**Requirements:**
1. **Independent hand-computed oracle:** keep explicit hand-computed precedence, shadowing, wraparound, and error-offset tests alongside differential tests (two back ends sharing one front end can still share a parser bug!).
2. **Failure minimization output:** whenever a differential mismatch occurs, print the input expression, full bytecode disassembly, and step-by-step VM stack trace so the smallest bug is immediately debuggable.
3. **Reproducible generator:** seed the random AST generator (`--seed <N>`) and cap tree depth/size so every run is 100% reproducible.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` running Ex 1–4 unit tests, verifier negative tests, hand-computed oracle cases, and seeded differential testing with zero leaks or UB.

**Scope:** Shared front end + tree evaluator + bytecode compiler + static verifier + stack VM + seeded differential tester (no native code generation).

**Sources:** Cornell CS 3110 (Substitution as a Reference Model) · JVM Spec SE 21 (§2.6.2 Operand Stack Depth, §4.10 Verification)
