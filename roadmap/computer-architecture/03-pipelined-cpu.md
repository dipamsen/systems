# ARCH-3 · A Pipelined CPU Simulator

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Overlap execution of the 16-bit teaching ISA across a three-stage pipeline (**Fetch → Execute → Retire**) without changing any observable program result — starting with independent instructions flowing through pipeline latches, adding `E`-to-`E` register forwarding, stalling on load-use hazards, squashing wrong-path speculative fetches and deferred faults on taken branches, and verifying every retirement lockstep against a sequential reference CPU.

- **Platform:** Linux (`x86_64`), C17 (`gcc`) or C++20 (`g++`)
- **Default flags (C17):** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Three-stage flow](#ex-1--move-independent-instructions-through-three-stages) · [Ex 2 · Forwarding](#ex-2--forward-arithmetic-results-into-dependent-operations) · [Ex 3 · Load-use stalls](#ex-3--hold-a-consumer-until-a-load-completes) · [Ex 4 · Branch squashing](#ex-4--squash-the-wrong-path-after-a-branch) · [Final Project · Lockstep verification](#final-project--check-retirement-against-a-sequential-cpu)

### Pipeline Timing & ISA Contract

All exercises execute the 7-opcode 16-bit Harvard ISA (`NOP=0`, `LDI x,n=1`, `ADD x,y=2`, `LD x,n=3`, `ST x,n=4`, `JZ x,n=5`, `HALT=F`; bits `15..12`=opcode, `11..10`=`x`, `9..8`=`y`, `7..0`=`n`, unused bits `0`; four 16-bit registers `r0`–`r3`, 256 data words, `1..256` read-only instruction words):

- **Three stages & two latches (`FE`, `ER`):**
  - **Fetch (`F`):** reads `imem[fetch_pc]` (predicting sequential fall-through `fetch_pc + 1`). Out-of-bounds fetches are tagged with a deferred fault marker rather than halting immediately, since an older taken branch or `HALT` may squash them.
  - **Execute (`E`):** decodes the word in `FE` (tagging invalid words as deferred faults), reads registers from the cycle-start snapshot (or bypassed from `ER`), computes `ADD`/`LDI` values, and resolves `JZ` predicates.
  - **Retire (`R`):** processes `ER` in program order — commits register writes, performs single-cycle data memory reads (`LD`) and writes (`ST`), reports retired instructions, and stops the machine on `HALT` or a surviving fault.
- **Hazard rules:**
  - **Forwarding:** an `LDI` or `ADD` currently in `R` (`ER`) forwards its computed value to matching source operands read by `E`.
  - **Load-use stall:** a `LD` in `R` (`ER`) only produces its data at the end of `R` (too late to forward to `E`). If `E` actually reads `ER.dst`, `R` retires the load, `ER_next` receives a bubble (invalid slot), and `FE` and `fetch_pc` hold for one cycle.
  - **Control & stop squash:** a taken `JZ` in `E` squashes the simultaneous `F` (`FE_next = invalid`) and sets `fetch_pc_next = target` (always predict fall-through; even a taken branch whose target equals `pc + 1` squashes `F`). A `HALT` or fault in `E` cancels younger fetches so older work drains and stops cleanly in `R`.
- **Cycle counting:** count the first fetch as cycle `1` and include the final retirement cycle (`retired + 2 + load_stalls + taken_branches` for any halting program).

---

## Ex 1 · Move independent instructions through three stages

**Create:** `pipe_basic.c` (or `pipe_basic.cpp`)

**Goal:** Implement the `F`, `E`, and `R` stages with explicit `FE` and `ER` pipeline latches for `NOP`, `LDI`, and `HALT`, computing every next-cycle latch strictly from the pre-edge state snapshot. Print the PC (or `-` for an invalid bubble) in each stage every cycle, stop fetching younger instructions once `HALT` reaches `E`, and let older instructions finish retiring.

**Example:**
```console
$ ./build/pipe_basic "1003 1404 f000"
cyc 1: F=0    E=-    R=-
cyc 2: F=1    E=0    R=-
cyc 3: F=2    E=1    R=0  [retire PC=0 r0=0003]
cyc 4: F=-    E=2    R=1  [retire PC=1 r1=0004]
cyc 5: F=-    E=-    R=2  [retire PC=2 HALT]
STOP=HALT retired=3 cycles=5 r0=0003 r1=0004
```

**Expected behavior:**
- `f000` retires `1` instruction in `3` cycles (fill + drain).
- `1003 1404 f000` retires `3` instructions in `5` cycles; cycle `3` holds PC `2` in `F`, PC `1` in `E`, and PC `0` in `R`, and final registers hold `r0=3, r1=4`.
- A real `NOP` (`0x0000`) is a **valid** instruction that counts toward `retired` — never confuse a `NOP` with an invalid empty bubble (`valid == false`)!

**Requirements & edge cases to think about:**
- Compute `next_state` into fresh temporary latch variables before committing at the clock edge so an instruction fetched in cycle `c` never advances more than one stage per cycle.
- Keep separate explicit `valid` booleans on `FE` and `ER` rather than encoding emptiness with `word == 0`.

**Scope:** Independent `NOP`, `LDI`, and `HALT` instructions only; no data or control hazards yet.

**Sources:** Brown CSCI 1952Y (Pipelined CPU: Pipeline Registers) · EECS 370 (Project 3 spec: Simulator Loop & Halting)

---

## Ex 2 · Forward arithmetic results into dependent operations

**Create:** `pipe_fwd.c` (or `pipe_fwd.cpp`)

**Goal:** Add `ADD` and `ST` to your pipeline and implement `R`-to-`E` **register forwarding**: whenever `ER` holds a valid `LDI` or `ADD` writing register `d`, bypass its computed result into any source operand actually read by the instruction in `E` (`ADD` reads `x` and `y`; `ST` reads `x`). Carry store data through the `ER` latch so `ST` writes data memory in `R`.

**Example:**
```console
$ ./build/pipe_fwd "1003 2000 2000 4009 f000"
STOP=HALT retired=5 cycles=7 r0=000c data[9]=000c (forwards=3)
```

**Expected behavior:**
- `1003 2000 2000 4009 f000` (`LDI r0,3`, `ADD r0,r0`, `ADD r0,r0`, `ST r0,9`, `HALT`) computes `3 -> 6 -> 12` and stores `12` (`0x000c`) at `data[9]` in exactly `7` cycles (`0` stalls!).
- Both source operands of `ADD r0, r0` (`2000`) receive the forwarded value simultaneously, and `ST r0, 9` (`4009`) receives the forwarded `12` from the preceding `ADD`.

**Requirements & edge cases to think about:**
- Decode each opcode's **actual source register read set** explicitly (`LDI` and `NOP` read *zero* registers — never accidentally treat bits `11..10` or `9..8` of an instruction that doesn't read them as a source dependency!).
- Snapshot the register file at the start of each cycle (do **not** rely on an implicit write-first register file shortcut — forwarding must be explicit in `E`).
- Carry the store's resolved data value inside `ER` so a subsequent write to the same register cannot overwrite the pending store's payload.

**Scope:** Arithmetic and immediate bypass (`LDI`/`ADD` → `ADD`/`ST`); loads and branches come next.

**Sources:** Brown CSCI 1952Y (Pipelined CPU: Ex/Ex Hazards) · EECS 370 (Project 3 spec: Data Hazards & Forwarding)

---

## Ex 3 · Hold a consumer until a load completes

**Create:** `pipe_stall.c` (or `pipe_stall.cpp`)

**Goal:** Add `LD` (performing its single-cycle data memory read in `R`) and implement **load-use hazard detection**: when `ER` holds a valid `LD` targeting register `d` and the instruction in `E` actually reads `d`, let `R` retire the load, inject a bubble (`valid = false`) into `ER_next`, hold `FE` and `fetch_pc` unchanged for one cycle, and re-execute `E` next cycle using the updated register file.

**Example:**
```console
$ ./build/pipe_stall "1007 4003 3403 2500 f000"
cyc 5: F=4(held) E=3(STALL on r1) R=2(LD r1,3 -> r1=0007)
STOP=HALT retired=5 cycles=8 stalls=1 r1=000e data[3]=0007
$ ./build/pipe_stall "1007 4003 3403 1409 f000"
STOP=HALT retired=5 cycles=7 stalls=0 r1=0009 data[3]=0007
```

**Expected behavior:**
- `1007 4003 3403 2500 f000` (`LDI r0,7`, `ST r0,3`, `LD r1,3`, `ADD r1,r1`, `HALT`) finishes with `r1 = 14` in `8` cycles (`1` load-use stall).
- Replacing `2500` (`ADD r1, r1`) with `1409` (`LDI r1, 9`, which *overwrites* `r1` without reading it!) causes **zero** stalls and finishes in `7` cycles with `r1 = 9`.
- `ST` followed immediately by `LD` to the same address (`4003` then `3403`) works cleanly without extra memory hazards because both access data memory in order inside `R`.

**Requirements & edge cases to think about:**
- Assert on every stall that the stalled `LD` retires **exactly once** (cleared out of `ER` by the injected bubble) and that `fetch_pc` does not skip or duplicate the instruction waiting behind `E`.
- Test a `LD` immediately followed by a `ST` of the loaded register (`3403 4409`): `ST` reads `r1`, so it **must** stall 1 cycle just like `ADD`!

**Scope:** Single-cycle data memory in `R`, 1-cycle load-use stall + bubble insertion.

**Sources:** Brown CSCI 1952Y (Pipelined CPU: Load-Use Hazard) · EECS 370 (Project 3 spec: Stalling After a Load)

---

## Ex 4 · Squash the wrong path after a branch

**Create:** `pipe_branch.c` (or `pipe_branch.cpp`)

**Goal:** Add `JZ` with full forwarding and load-use stall support, plus **wrong-path squashing** and **deferred fault delivery**. When `E` resolves a taken `JZ` (`r[x] == 0`), discard the speculatively fetched instruction in `F` (`FE_next = invalid`) and redirect `fetch_pc_next = target`. Tag out-of-bounds fetches and illegal opcodes as deferred faults carried down the pipeline so they trigger a fault **only** if they actually reach `R` without being squashed.

**Example:**
```console
$ ./build/pipe_branch "5002 4009 f000"
cyc 2: F=1(squashed) E=0(JZ r0,2 TAKEN -> pc=2) R=-
STOP=HALT retired=2 cycles=5 squashes=1 data[9]=0000
$ ./build/pipe_branch "5002 ffff f000"
STOP=HALT retired=2 cycles=5 squashes=1
$ ./build/pipe_branch "3000 5003 ffff f000"
STOP=HALT retired=3 cycles=7 stalls=1 squashes=1
```

**Expected behavior:**
- `5002 4009 f000` retires only PCs `0` and `2`, takes `5` cycles, and never executes the squashed `ST` (`data[9]` stays `0`).
- `5002 ffff f000` squashes the illegal word `ffff` before it reaches `R` and halts cleanly in `5` cycles!
- `3000 5003 ffff f000` (with zeroed memory) stalls `JZ r0, 3` 1 cycle waiting for `LD r0, 0`, then redirects past `ffff` and halts in `7` cycles — whereas an invalid word on the **taken** path reaches `R` and faults cleanly.

**Requirements & edge cases to think about:**
- Never evaluate a `JZ` predicate while it is stalled on a preceding `LD` — a stale `0` left in `r[x]` before the load completes would cause a false branch!
- Even if a taken `JZ` jumps to `pc + 1`, still follow the timing contract (always predict fall-through; taken `JZ` squashes `F` and fetches target next cycle).
- If a `JZ` jumps out of bounds (`target >= prog_len`), `JZ` itself retires cleanly in `R`, and the deferred out-of-bounds fetch fault at `target` triggers when it reaches `R` (leaving `PC == target` and architectural state matching the sequential CPU!).

**Scope:** Always-not-taken (fall-through) prediction, 1-cycle taken-branch squash, deferred precise faults in `R`.

**Sources:** Brown CSCI 1952Y (Pipelined CPU: Control Hazards) · EECS 370 (Project 3 spec: Control Hazards)

---

## Final Project · Check retirement against a sequential CPU

**Work in:** `pipe16/` (`isa.h/.c`, `seq_cpu.h/.c`, `pipe_cpu.h/.c`, `main.c`, `test_pipe.c`, `Makefile`)

**Goal:** Build **`build/pipe16`**, pairing your 3-stage pipelined simulator with an independent sequential reference CPU (from ARCH-1 or a sequential stepper implementing the 7-opcode contract above). Advance the sequential CPU once for every valid retirement in `R`, verifying exact agreement on original `PC`, word, register/memory effect, and stop reason (`HALT`, `FAULT`, or `LIMIT`), and reporting total cycles, retired instructions, CPI, load stalls, and branch squashes. Include a CLI mode reading space-separated hex words from `stdin` and printing `<retired> <cycles>`.

**Example:**
```console
$ printf '1007 4003 3403 2500 f000\n' | ./build/pipe16 --summary
5 8
$ ./build/pipe16 --verify "1007 4003 3403 2500 5410 4409 f000"
lockstep vs sequential: MATCH (7/7 retirements, data[9]=000e)
cycles=10 retired=7 cpi=1.43 stalls=1 squashes=0
```

**Expected behavior:**
- Exact `<retired> <cycles>` reference table:
  - `f000` → `1 3`
  - `1003 1404 f000` → `3 5`
  - `1003 2000 2000 4009 f000` → `5 7`
  - `1007 4003 3403 2500 f000` → `5 8`
  - `5002 ffff f000` → `2 5`
  - `3000 5003 ffff f000` → `3 7`
- `1007 4003 3403 2500 5410 4409 f000` stores `14` at `data[9]` in `10` cycles (`7` retirements, `1` load stall, `0` taken branches).
- **Boundary check:** `3000 5003 ffff f000` halts in `7` cycles skipping `ffff`, whereas placing `ffff` on the taken target faults cleanly with identical pre-fault committed state in both CPUs.

**Requirements:**
1. **Lockstep retirement oracle:** compare **only** committed retirements and final state (`r0`–`r3`, `data[]`, stop reason) — never fail because `fetch_pc` speculates ahead of the sequential PC! On any divergence, dump a small rolling ring buffer of recent cycle-by-cycle stage snapshots (`F`/`E`/`R`) to aid debugging.
2. **Independent cycle watchdog:** enforce both a retirement budget (for infinite loops like `5000`) and a separate cycle watchdog so a broken stall condition cannot spin forever.
3. **Performance breakdown:** track fill/drain cycles, load-use stalls, and taken-branch squashes separately, guarding CPI (`cycles / retired`) against `retired == 0` (e.g., an immediate fault at `PC=0`).
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` verifying all 6 reference table cases, the 10-cycle mixed trace, linked images from ARCH-2, taken vs untaken branch faults, loop limits, and zero leaks.

**Scope:** 3-stage in-order scalar pipeline (`F`/`E`/`R`) verified lockstep against an independent sequential model on the 7-opcode 16-bit ISA.

**Sources:** EECS 370 (Project 3 spec: Pipeline Simulator Testing) · Brown CSCI 1952Y (Pipeline Performance & Hazards)
