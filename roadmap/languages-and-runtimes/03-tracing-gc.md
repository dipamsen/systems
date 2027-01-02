# LANG-3 · A Tracing Garbage Collector

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a stop-the-world, nonmoving mark-and-sweep tracing garbage collector from scratch — starting with generational handles and tagged values in a fixed heap of pairs, tracing cycles iteratively with a bounded worklist, sweeping unreachable components without moving survivors, rooting temporary values across allocation points, and integrating the collector into a small pair-building stack machine under both lazy and stress-collection policies.

- **Platform:** Linux (`x86_64`), C17 (`gcc`) or C++20 (`g++`)
- **Default flags (C17):** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Tagged pairs & handles](#ex-1--allocate-tagged-pairs-in-a-fixed-heap) · [Ex 2 · Reachability tracing](#ex-2--trace-all-objects-reachable-from-the-roots) · [Ex 3 · Mark-and-sweep](#ex-3--sweep-unmarked-slots-and-reset-survivors) · [Ex 4 · Temporary roots](#ex-4--keep-temporary-values-alive-across-allocation) · [Final Project · GC stack machine](#final-project--collect-garbage-while-a-stack-machine-constructs-values)

### Heap & Value Contract

All exercises share this minimal nonmoving runtime model:

- **Tagged `Value`:** every runtime value carries an explicit tag — `VAL_NIL`, `VAL_INT` (integer payload), or `VAL_REF` (`{ uint32_t slot; uint32_t gen; }`). Only `VAL_REF` values point into the heap; an integer whose value happens to match a slot index is never treated as a pointer.
- **Fixed heap:** an array of `N` slots, each storing `occupied`, `marked`, `uint32_t gen`, and two child values (`first`, `second`).
- **Handle validity:** a `VAL_REF` is valid iff `slot < N && slots[slot].occupied && slots[slot].gen == ref.gen`. Releasing and reusing a slot increments its `gen` (failing explicitly before `gen` wraps around `UINT32_MAX`).
- **Roots & pause:** a root is any currently active value on the VM operand stack, binding stack, or explicit temporary root stack. Collection is synchronous (stop-the-world) and uses a preallocated worklist of size `N` so tracing never triggers another allocation.

---

## Ex 1 · Allocate tagged pairs in a fixed heap

**Create:** `heap_pairs.c` (or `heap_pairs.cpp`)

**Goal:** Implement a fixed-capacity heap of tagged pairs supporting `heap_alloc(first, second)`, field getters (`pair_first`, `pair_second`), and a test-only `heap_free_slot(ref)` that increments the slot's generation counter on reuse. Validate the tag, bounds, occupancy, and generation on every dereference.

**Example:**
```console
$ ./build/heap_pairs
alloc (7, nil)  -> ref(slot=0, gen=1) | first=7 second=nil
free slot 0; alloc (9, nil) -> ref(slot=0, gen=2)
read old ref(slot=0, gen=1) -> REJECTED (stale generation)
read int 0 as pair          -> REJECTED (wrong tag; int 0 stays integer 0)
```

**Expected behavior:**
- Allocating `(7, nil)` in slot `0`, saving its handle, freeing it, and allocating `(9, nil)` reuses slot `0` with a new generation so dereferencing the old handle fails cleanly.
- Reading a `VAL_INT` (`0`) or `VAL_NIL` through a pair accessor fails cleanly; integer `0` still evaluates as the number `0`, never as slot `0`.
- Out-of-bounds slots, free slots, and generation exhaustion (approaching wraparound) all return explicit errors.

**Requirements & edge cases to think about:**
- Scan for the lowest available free slot (or maintain a free bitmap/list) and keep `gen` persistent inside each slot across free/reuse cycles rather than resetting it to `0`.
- Test allocating until the heap is full (returning an explicit `OOM` error cleanly) and freeing in arbitrary orders.

**Scope:** Nonmoving fixed heap with explicit test-only deallocation; no tracing or GC yet.

**Sources:** Cornell CS 4120 (Garbage Collection: Distinguishing Pointers) · *Beej's Guide to C* (Structs & Object Lifetime)

---

## Ex 2 · Trace all objects reachable from the roots

**Create:** `trace.c` (or `trace.cpp`)

**Goal:** Add a test helper to mutate pair fields (so you can construct cycles, self-loops, and shared children) and implement an iterative **mark phase** backed by a preallocated worklist (`uint32_t worklist[N]`) that marks every slot reachable from a caller-supplied root array without freeing anything. Include a CLI mode over the fixed graph `A=(B,C), B=(C,nil), C=(A,4), D=(D,nil)` that reads a root-label string (or `-` for none) and prints reachable labels alphabetically (or `-`).

**Example:**
```console
$ printf 'AB\n' | ./build/trace
ABC
$ printf 'D\n' | ./build/trace
D
$ printf '-\n' | ./build/trace
-
```

**Expected behavior:**
- On `A=(B,C), B=(C,nil), C=(A,4), D=(D,nil)`:
  - `-` → `-`
  - `D` → `D` (self-loop terminates cleanly)
  - `C` → `ABC` (cycle terminates cleanly)
  - `AB` → `ABC` (shared child `C` visited once)
  - `BB` → `ABC` (repeated root visited once)
  - `DA` → `ABCD` (both components)
- Marking an invalid/stale handle fails immediately without mutating or reclaiming any slot.

**Requirements & edge cases to think about:**
- **Mark before pushing** onto the worklist (`if (!slots[s].marked) { slots[s].marked = true; push(s); }`) — that guarantees each slot enters the worklist at most once, so a worklist of capacity `N` can never overflow even on dense cycles!
- Clear all mark bits at the start of every independent trace, follow **only** `VAL_REF` children (skipping `VAL_INT` and `VAL_NIL`), and count discovered objects separately from roots inspected.

**Scope:** Iterative mark phase with preallocated worklist; no sweeping or deallocation yet.

**Sources:** Cornell CS 4120 (Garbage Collection: Reachability & Mark Phase)

---

## Ex 3 · Sweep unmarked slots and reset survivors

**Create:** `sweep.c` (or `sweep.cpp`)

**Goal:** Pair your Ex 2 mark phase with a full-heap **sweep phase** (`gc_collect(heap, roots, root_count, &stats)`) that scans every slot, reclaims every occupied-but-unmarked slot (incrementing its generation so stale handles stay invalid), clears the `marked` bit on every surviving slot, and reports `discovered`, `inspected`, `reclaimed`, `occupied`, and `free`.

**Example:**
```console
$ ./build/sweep
initial 4-slot heap: A=(B,C), B=(C,nil), C=(A,4), D=(D,nil) | root=[A]
collect #1: discovered=3 inspected=4 reclaimed=1 occupied=3 free=1 (D freed)
collect #2: discovered=3 inspected=4 reclaimed=0 occupied=3 free=1 (survivors intact)
drop root A -> collect #3: discovered=0 inspected=4 reclaimed=3 occupied=0 free=4
```

**Expected behavior:**
- With the 4-slot Ex 2 graph and root `A`, collection #1 reclaims `D` (its self-cycle!) and leaves `A, B, C` live (`occupied=3, free=1`).
- Running collection #2 immediately reclaims `0` slots and leaves every survivor handle and both of its fields unchanged (nonmoving!).
- Dropping root `A` and running collection #3 reclaims all three remaining cyclic objects (`A, B, C`), leaving `occupied=0, free=4`; allocating a new pair into `D`'s old slot leaves survivors untouched and keeps `D`'s old handle invalid.

**Requirements & edge cases to think about:**
- Always reset `marked = false` on survivors during sweep so the next collection starts clean without an extra pass.
- Do not run sweep if the mark phase fails on a corrupt/invalid handle.
- Verify that `inspected == heap_capacity` (mark work scales with live objects, while sweep work scales with total heap slots).

**Scope:** Stop-the-world nonmoving mark-and-sweep collector with per-collection statistics.

**Sources:** Cornell CS 4120 (Garbage Collection: Sweep Phase & Nonmoving Collection)

---

## Ex 4 · Keep temporary values alive across allocation

**Create:** `temp_roots.c` (or `temp_roots.cpp`)

**Goal:** Add an explicit **temporary root stack** (`root_push`, `root_pop`, `root_depth` / `root_restore`) and a **stress-GC mode** that forces a full collection immediately *before* every allocation. Write a helper `build_nested_pair()` that allocates `left = (1, 2)`, then `right = (3, 4)`, then `parent = (left, right)`, keeping intermediate children rooted across each subsequent allocation and restoring the exact entry root depth on both success and `OOM` failure.

**Example:**
```console
$ ./build/temp_roots
cap=3 (stress GC before every alloc): build ((1,2),(3,4)) -> OK (3 live pairs)
cap=2 (stress GC before every alloc): build ((1,2),(3,4)) -> OOM on parent, root_depth restored (older root intact)
```

**Expected behavior:**
- With heap capacity `3` and forced GC before every allocation, building `((1, 2), (3, 4))` succeeds with all three pairs intact (if `left` wasn't rooted before allocating `right`, stress GC would immediately reclaim `left`!).
- With heap capacity `2`, `left` and `right` fill the heap, allocating `parent` fails with `OOM` after GC finds nothing reclaimable, and unwinding pops only the temporary roots pushed by `build_nested_pair()` — leaving any pre-existing caller root alive and valid.

**Requirements & edge cases to think about:**
- Record `size_t saved_depth = root_depth(rt)` on entry to any multi-allocation helper so every error exit path cleanly calls `root_restore(rt, saved_depth)`.
- Test calling `build_nested_pair()` while an unrelated live pair is already rooted on the root stack, verifying the older root survives both a successful build and an `OOM` rollback!

**Scope:** Synchronous explicit root stack, forced pre-allocation stress GC, unwind-safe root-depth restoration.

**Sources:** LLVM Garbage Collection Docs (Identifying GC Roots on the Stack) · Cornell CS 4120 (Identifying the Root Set)

---

## Final Project · Collect garbage while a stack machine constructs values

**Work in:** `gcvm/` (`heap.h/.c`, `gc.h/.c`, `vm.h/.c`, `main.c`, `test_gcvm.c`, `Makefile`)

**Goal:** Integrate your generational pair heap and tracing mark-and-sweep collector into a small stack-machine driver **`build/gcvm`** supporting `PUSH <int|nil>`, `PAIR` (builds `(left, right)` from the top two stack items, keeping both rooted across allocation!), `FIRST`, `SECOND`, `DROP`, `BIND`, `GET <d>`, `UNBIND`, and `COLLECT`. Support two configurable GC policies — **on-exhaustion** (collect only when allocation finds no free slot) and **stress** (collect before *every* allocation) — and verify identical results across both policies while reporting peak occupancy, collection count, objects discovered, and slots swept.

**Example:**
```console
$ ./build/gcvm --cap 3 --policy exhaust  "PUSH 1 PUSH 2 PAIR PUSH 3 PUSH 4 PAIR PAIR SECOND FIRST COLLECT"
policy=exhaust cap=3 -> top=3 live_pairs=0 peak=3 collections=1 swept_slots=3
$ ./build/gcvm --cap 3 --policy stress   "PUSH 1 PUSH 2 PAIR PUSH 3 PUSH 4 PAIR PAIR SECOND FIRST COLLECT"
policy=stress  cap=3 -> top=3 live_pairs=0 peak=3 collections=4 swept_slots=12
```

**Expected behavior:**
- `PUSH 1, PUSH 2, PAIR, PUSH 3, PUSH 4, PAIR, PAIR, SECOND, FIRST, COLLECT` leaves integer `3` on the stack and `0` live pairs under **both** `--policy exhaust` and `--policy stress` in a `3`-slot heap!
- **Boundary check:** construct a dead cycle alongside a live pair stored **only** in the binding stack (not on the operand stack); run `COLLECT` twice (confirming the dead cycle is reclaimed while the bound pair survives both collections), read the bound pair via `GET 0`, then `DROP` + `UNBIND` + `COLLECT` — confirming the final pair is now reclaimed (`live_pairs=0`).

**Requirements:**
1. **Complete root inventory:** every collection scans **all** active operand-stack slots (`0..val_sp-1`) and **all** active binding-stack slots (`0..bind_sp-1`) — and **never** scans stale values sitting above `val_sp` or `bind_sp`!
2. **Safe `PAIR` collection point:** keep `left` and `right` visible on the VM operand stack while `heap_alloc(left, right)` runs (which may trigger GC!), replacing the two operands with the new pair reference only *after* allocation succeeds.
3. **Policy equivalence & metrics:** verify that `--policy exhaust` and `--policy stress` produce identical final printable values and identical `OOM` behavior (when capacity is genuinely too small, e.g., `--cap 2` for `((1,2),(3,4))`), while logging peak occupancy, total collections, total objects marked, and total slots swept.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering stale-handle rejection, Ex 2 cyclic graphs, Ex 3 idempotent sweeps, Ex 4 `OOM` root unwinding, the 3-slot `((1,2),(3,4))` VM trace under both policies, binding-only root survival + release, and zero memory leaks.

**Scope:** Standalone GC stack machine with integers, `nil`, and pairs (keeping LANG-1/LANG-2's arithmetic parser separate).

**Sources:** LLVM Garbage Collection Docs (Stack Roots) · Cornell CS 4120 (Mark-and-Sweep & GC Costs)
