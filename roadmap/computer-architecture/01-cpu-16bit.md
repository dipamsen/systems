# ARCH-1 · A 16-Bit CPU Simulator

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a software model of a small 16-bit CPU from the ground up — starting with a 1-bit full adder chained into a 16-bit ALU with a selector, adding clocked register commits, implementing an exhaustive instruction decoder/encoder, executing single steps with fault isolation, and wrapping everything in a bounded program runner with an architectural trace.

- **Platform:** Linux (`x86_64`), C17 (`gcc`) or C++20 (`g++`)
- **Default flags (C17):** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · 16-bit adder](#ex-1--build-an-adder-one-bit-at-a-time) · [Ex 2 · Clocked registers](#ex-2--commit-a-register-update-on-a-clock-edge) · [Ex 3 · Instruction decoder](#ex-3--decode-and-validate-an-instruction-word) · [Ex 4 · Single-step execution](#ex-4--execute-one-instruction-and-report-its-effects) · [Final Project · Program runner & trace](#final-project--run-and-trace-a-complete-machine-program)

### Machine Contract

All exercises from Ex 3 onward share this 16-bit Harvard-architecture teaching machine:

- **State:** four writable 16-bit registers (`r0`–`r3`), a program counter (`PC`) starting at `0` (stored in a host integer wide enough to hold `256`, e.g., `uint16_t` — **not** `uint8_t`), 256 16-bit data words (`data[0..255]`, zero-initialized), and a separate read-only instruction array of `1..256` 16-bit words (`imem[0..len-1]`).
- **Bit fields (LSB = bit 0):** bits `15..12` = opcode (high nibble), bits `11..10` = `x` (`0..3`), bits `9..8` = `y` (`0..3`), bits `7..0` = unsigned byte `n` (`0..255`). **Every unused bit must be `0`**; all other encodings fault.

| Operation | Opcode (`15..12`) | Used fields | Effect |
| --- | --- | --- | --- |
| `NOP` | `0x0` | *(none)* | Advance `PC` by `1` |
| `LDI x, n` | `0x1` | `x`, `n` | `r[x] = n` (zero-extended `0..255`) |
| `ADD x, y` | `0x2` | `x`, `y` | `r[x] = (r[x] + r[y]) mod 65536` |
| `LD x, n` | `0x3` | `x`, `n` | `r[x] = data[n]` |
| `ST x, n` | `0x4` | `x`, `n` | `data[n] = r[x]` |
| `JZ x, n` | `0x5` | `x`, `n` | If `r[x] == 0`, set `PC = n`; else `PC += 1` |
| `HALT` | `0xF` | *(none)* | Stop cleanly; leave `PC` unchanged |

- **Fault rules:** fetching outside `[0, len)` (including after an out-of-program branch target on the *next* fetch) or decoding an invalid word faults and leaves **all** architectural state (`r0`–`r3`, `PC`, `data[]`) completely unchanged.

---

## Ex 1 · Build an adder one bit at a time

**Create:** `adder.c` (or `adder.cpp`)

**Goal:** Implement a 1-bit full adder (`(a, b, cin) -> (sum, cout)`), chain 16 copies from bit `0` to bit `15` to build a 16-bit ripple-carry adder, and add a 16-bit mux/selector that outputs either the computed sum or the second operand `b` (serving both addition and pass-through loads). Include a CLI mode that reads two 16-bit hex words from `stdin` and prints `<sum_hex> <cout>`.

**Example:**
```console
$ printf 'ffff 0001\n' | ./build/adder
0000 1
$ printf '00ff 0001\n' | ./build/adder
0100 0
```

**Expected behavior:**
- All 8 combinations of the 1-bit full adder match ordinary integer addition.
- With carry-in `0`: `0000 + 0000 -> 0000 0`, `00ff + 0001 -> 0100 0`, `7fff + 0001 -> 8000 0`, `ffff + 0001 -> 0000 1`, `8001 + 8002 -> 0003 1`, `ffff + ffff -> fffe 1`.
- Switching the selector to pass-through returns the second operand (`0001` for `ffff, 0001`) unchanged.

**Requirements & edge cases to think about:**
- Compute the 16-bit sum strictly by propagating bits through your 1-bit full adder (use host unsigned 32-bit addition only inside your self-tests as an oracle).
- Test intermediate carry propagation across bit 7→8 and bit 14→15, plus nonzero carry-in.

**Scope:** Combinational bit-level arithmetic and mux selection; no registers or instructions yet.

**Sources:** Nand2Tetris (Projects 1–2: Mux/Mux16, FullAdder/Add16)

---

## Ex 2 · Commit a register update on a clock edge

**Create:** `regfile.c` (or `regfile.cpp`)

**Goal:** Model the four 16-bit registers (`r0`–`r3`) and `PC` with explicit synchronous clock-edge updates. Each `tick` accepts two source register indices (`src_a`, `src_b`), a destination index (`dst`), a write-enable bit, and an operation selector (add via your Ex 1 adder vs copy `src_b`), reads strictly from the pre-tick state, and publishes all updated values together while advancing `PC`.

**Example:**
```console
$ ./build/regfile
init:   PC=0 r0=0000 r1=0003 r2=0005 r3=0000
tick 1: ADD r1 <- r1, r2 (we=1) | sampled=(0003, 0005) -> PC=1 r1=0008 r2=0005
tick 2: ADD r1 <- r1, r2 (we=0) | sampled=(0008, 0005) -> PC=2 r1=0008 r2=0005
```

**Expected behavior:**
- Starting at `r1=3, r2=5`, ticking `r1 <- r1 + r2` samples `3` and `5` before committing `r1=8` for the next tick; `r0`, `r2`, and `r3` stay untouched.
- Disabling `write_enable` leaves every register unchanged while still advancing `PC`.

**Requirements & edge cases to think about:**
- Compute the entire next-state snapshot from the current state before committing it (avoid mutating registers mid-tick so `dst == src_a` or `dst == src_b` behaves identically to clocked hardware).
- Assert on every tick that all unselected registers retain their exact prior values.

**Scope:** Four 16-bit registers + `PC` driven by an explicit control-input struct; no instruction decoding yet.

**Sources:** Nand2Tetris (Project 3: Bit, Register, PC)

---

## Ex 3 · Decode and validate an instruction word

**Create:** `decode.c` (or `decode.cpp`)

**Goal:** Implement `decode(uint16_t word, ...)` and `encode(decoded_insn, ...)` strictly following the [Machine Contract](#machine-contract) above, rejecting any unrecognized opcode or non-zero unused bit. Exhaustively test all `65,536` possible 16-bit words (`0x0000`–`0xFFFF`) to verify that every accepted word round-trips identically and the total count of accepted words matches the exact theoretical count.

**Example:**
```console
$ ./build/decode
0x1407 -> LDI r1, 7 (round-trip: 0x1407)
0x2100 -> ADD r0, r1 (round-trip: 0x2100)
0x2101 -> INVALID (unused low byte non-zero)
exhaustive 0x0000..0xffff: accepted=4114 rejected=61422 round-trip=OK
```

**Expected behavior:**
- `0x1407` decodes to `LDI r1, 7`; `0x2100` decodes to `ADD r0, r1`.
- `0x2101` is rejected because `ADD` requires bits `7..0` to be `0`.
- Across all `65,536` words, **exactly `4,114`** words are accepted (`1` `NOP` + `4×256` `LDI` + `4×4` `ADD` + `4×256` `LD` + `4×256` `ST` + `4×256` `JZ` + `1` `HALT`) and every single one re-encodes to its exact original word.

**Requirements & edge cases to think about:**
- Extract fields with shifts and masks on `uint16_t` (avoid signed shifts or bitfield layout assumptions).
- Check unused fields explicitly per opcode (e.g., bits `9..8` must be `0` for `LDI`/`LD`/`ST`/`JZ`; bits `11..0` must be `0` for `NOP`/`HALT`).
- Compute the expected valid count (`4,114`) independently in your test rather than trusting the decoder's own loop.

**Scope:** Pure in-memory 16-bit word decoding and encoding; no execution or file I/O yet.

**Sources:** EECS 370 (Project 1 spec: instruction formats) · RISC-V Unprivileged Spec (RV32I base formats)

---

## Ex 4 · Execute one instruction and report its effects

**Create:** `step.c` (or `step.cpp`)

**Goal:** Combine your register file, ALU, data memory (`data[256]`), and decoder into a single-step execution function `cpu_step(...)` that fetches one instruction at `PC`, validates it before mutating anything, executes it, records a structured trace of its visible effect (register write, memory write, or branch taken/not taken), and returns a distinct status (`STEP_OK`, `STEP_HALT`, or `STEP_FAULT`).

**Example:**
```console
$ ./build/step
prog1 (1007 4003 3403 f000):
  step 0: PC=0 word=1007 LDI r0, 7   -> r0=0007 PC=1 (OK)
  step 1: PC=1 word=4003 ST r0, 3    -> data[3]=0007 PC=2 (OK)
  step 2: PC=2 word=3403 LD r1, 3    -> r1=0007 PC=3 (OK)
  step 3: PC=3 word=f000 HALT        -> PC=3 (HALT)
prog2 (5002 1001 f000):
  step 0: PC=0 word=5002 JZ r0, 2    -> branch taken, PC=2 (OK)
  step 1: PC=2 word=f000 HALT        -> r0=0000 PC=2 (HALT)
```

**Expected behavior:**
- Running `1007 4003 3403 f000` sets `data[3] = 7` and `r1 = 7` after 3 steps, and halts on step 4 with `PC == 3`.
- Running `5002 1001 f000` jumps over `1001` (`r0` remains `0`) and halts at `PC == 2`.
- Fetching out of bounds (`PC >= prog_len`) or decoding an invalid word returns `STEP_FAULT` with all registers, `PC`, and `data[]` byte-for-byte identical to the pre-step state.

**Requirements & edge cases to think about:**
- Keep the instruction array `const uint16_t *` (read-only) and separate from `data[256]`.
- Remember `JZ x, n` jumps to instruction index `n` (even if `n >= prog_len`: the `JZ` itself succeeds and sets `PC = n`, and the *next* fetch detects the out-of-program fault!).
- Test `ADD` 16-bit wraparound (`0xffff + 0x0001 -> 0x0000`), `JZ` not-taken (`r[x] != 0`), and fault state preservation (snapshot + `memcmp` against pre-step state).

**Scope:** Single-instruction step function + unit tests; no multi-step runner loop yet.

**Sources:** Nand2Tetris (Project 5: CPU & memory) · EECS 370 (Project 1 spec: instruction-level simulation)

---

## Final Project · Run and trace a complete machine program

**Work in:** `cpu16/` (`adder.h/.c`, `decode.h/.c`, `cpu.h/.c`, `main.c`, `test_cpu.c`, `Makefile`)

**Goal:** Build **`build/cpu16`**, a complete simulator and trace runner over your `cpu_step` function that loads a hexadecimal program (from a file or `stdin`), executes up to a caller-supplied instruction budget, logs each retired instruction's original `PC`, word, and architectural effect, and prints the final state (`r0`–`r3`, `PC`, modified data words, retired count, and stop reason: `HALT`, `FAULT`, or `LIMIT`).

**Example:**
```console
$ printf '1003 1404 2100 4009 f000\n' | ./build/cpu16 --limit 100
000: 1003 LDI r0, 3   | r0=0003
001: 1404 LDI r1, 4   | r1=0004
002: 2100 ADD r0, r1  | r0=0007
003: 4009 ST r0, 9    | data[9]=0007
004: f000 HALT
STOP=HALT retired=5 PC=4 r0=0007 r1=0004 r2=0000 r3=0000 data[9]=0007
```

**Expected behavior:**
- `1003 1404 2100 4009 f000` retires PCs `0..4`, stores `7` at `data[9]`, and stops with `HALT` after `5` retired instructions.
- `5000` (`JZ r0, 0`) with `--limit 3` retires PC `0` three times and stops cleanly with `LIMIT` (`retired=3`).
- **Boundary check:** a 256-word image of `0000` (`NOP`) with `--limit 257` retires `256` instructions (`PC` reaches `256`) and stops with `FAULT` at `PC=256`; replacing word `255` with `f000` (`HALT`) stops with `HALT` after `256` retired instructions.

**Requirements:**
1. **Budget accounting:** check the budget *before* fetching; charge `1` unit for every retired instruction including `HALT` (so `HALT` on the last allowed step succeeds with `HALT`, not `LIMIT`); faults retire `0` instructions and leave state unchanged.
2. **Clean reusable API:** expose a single-step and runner/trace callback API independent of CLI printing so later simulators (like an assembler/linker or pipelined CPU) can load the same images and compare retirement traces directly.
3. **Input validation:** reject empty programs (`0` words), programs longer than `256` words, and malformed hex tokens cleanly on `stderr` with non-zero exit status.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering the 16-bit adder, clocked registers, all `65,536` decode/encode words (`4,114` valid), fault rollback, loop budget limit, and the 256-word `NOP`/`HALT` boundary check.

**Scope:** Exactly the seven operations in the Machine Contract, sequential execution, deterministic text/callback trace output.

**Sources:** EECS 370 (Project 1 spec: simulator output & tests) · Nand2Tetris (Project 5: testing the complete computer)
