# DB-3 · A Transaction Scheduler and Deadlock Detector

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a deterministic single-threaded transaction scheduler enforcing **Rigorous Two-Phase Locking (Strict/Rigorous 2PL)** with before-image rollback and waits-for deadlock detection — starting with conflict-serializability analysis, adding shared/exclusive locks with upgrades, implementing atomic undo before lock release, breaking deadlock cycles deterministically, and verifying committed histories against serial replays.

- **Platform:** Linux (`x86_64`), C17 (`gcc`) or C++20 (`g++`)
- **Default flags (C17):** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Conflict graph](#ex-1--build-a-conflict-graph-from-a-history) · [Ex 2 · Shared & exclusive locks](#ex-2--grant-shared-and-exclusive-locks) · [Ex 3 · Before-image rollback](#ex-3--undo-a-failed-transfer-before-releasing-locks) · [Ex 4 · Deadlock detection](#ex-4--find-a-cycle-among-waiting-transactions) · [Final Project · Concurrent transfers](#final-project--replay-concurrent-transfers-and-verify-committed-history)

### Scheduler Rules

All exercises from Ex 2 onward follow this deterministic concurrency model:

- **State & commands:** a fixed map of existing keys to signed integer counters (no inserts or range queries). Transactions carry strictly increasing numeric IDs (`1, 2, ...`) and a command list of:
  - `READ k` — requires a **shared (`S`)** lock on `k` and returns its current value.
  - `ADD k delta` — requires an **exclusive (`X`)** lock on `k`, checks signed overflow *before* mutating, and adds `delta` to `k`.
  - `COMMIT` / `ABORT` — ends the transaction.
- **Rigorous 2PL & turns:** execute one command per requested turn. A blocked command remains at the front of its transaction and re-checks current lock owners when retried (no priority request queue). All locks held by a transaction are retained until `COMMIT` or until `ABORT` has finished restoring all before-images.

---

## Ex 1 · Build a conflict graph from a history

**Create:** `conflict_graph.c` (or `conflict_graph.cpp`)

**Goal:** Parse a completed schedule of primitive operations (`R<tid>(<key>)` and `W<tid>(<key>)`), construct its **conflict (precedence) graph** — adding a directed edge `Ti -> Tj` (`i != j`) whenever `Ti` operates before `Tj` on the same key and at least one of the two operations is a write — and output either a valid topological serial order or a concrete directed cycle with the conflicting keys that produced it. Include a CLI mode reading space-separated operations from `stdin` and printing `acyclic` or `cycle`.

**Example:**
```console
$ printf 'R1(x) R2(x) W2(x)\n' | ./build/conflict_graph
acyclic
$ printf 'R1(x) W2(x) R2(y) W1(y)\n' | ./build/conflict_graph
cycle
```

**Expected behavior:**
- Exact single-line check cases:
  - `R1(x) R2(x)` → `acyclic` (two reads never conflict)
  - `W1(x) R1(x) W1(x)` → `acyclic` (same-transaction ops never add self-edges)
  - `R1(x) R2(x) W2(x)` → `acyclic` (only edge `1 -> 2` on `x`)
  - `R1(x) W2(x) R2(y) W1(y)` → `cycle` (`1 -> 2` on `x`, `2 -> 1` on `y`)
  - `W1(x) W2(x) W1(x)` → `cycle` (`1 -> 2` and `2 -> 1` on `x`)
  - `W1(x) R2(x) W2(y) R3(y) W3(z) R1(z)` → `cycle` (`1 -> 2 -> 3 -> 1`)
- Transactions with zero conflict edges still appear in the topological serial order.

**Requirements & edge cases to think about:**
- Compare all pairs `(a < b)` directly first for crystal-clear correctness, deduplicating parallel edges while preserving the conflicting key(s) for diagnostics.
- Verify your returned topological order satisfies every directed edge in the conflict graph (`pos[u] < pos[v]` for all edges `u -> v`).

**Scope:** Completed histories of committed transactions only; conflict serializability (pairwise `RW`/`WR`/`WW` conflicts).

**Sources:** Berkeley CS 186 (Note 11: Conflict Serializability & Conflict Dependency Graphs)

---

## Ex 2 · Grant shared and exclusive locks

**Create:** `lock_table.c` (or `lock_table.cpp`)

**Goal:** Build a per-key **lock manager** (`LockTable`) supporting shared (`S`) and exclusive (`X`) locks, in-place upgrades (`S -> X` when the requester is the sole holder), and `release_all(tid)`. On a denied request, return the complete set of incompatible holding transaction IDs (excluding the requester itself).

**Example:**
```console
$ ./build/lock_table
T1 lock S(x): GRANTED
T2 lock S(x): GRANTED
T3 lock X(x): BLOCKED by {1, 2}
T1 upgrade X(x): BLOCKED by {2} (T1 retains S(x))
T2 release_all: OK
T1 upgrade X(x): GRANTED
T3 lock X(x): BLOCKED by {1}
```

**Expected behavior:**
- Readers `1` and `2` hold `S(x)` concurrently; writer `3` is blocked by `{1, 2}`.
- An upgrade request `X(x)` by `1` is blocked **only** by `{2}` and preserves `1`'s existing `S(x)` lock.
- After `2` releases its locks, `1` retries and upgrades to `X(x)`, while `3` remains blocked by `{1}`.

**Requirements & edge cases to think about:**
- Re-requesting `S(x)` while already holding `X(x)` must succeed **without** weakening `X(x)` down to `S(x)`!
- Repeating an identical already-held lock request must be idempotent (never duplicate ownership records).
- Always exclude the requesting transaction from the returned blocker set so a transaction never appears to block itself on an upgrade.

**Scope:** Exact single-key `S`/`X` lock table; callers drive retries explicitly.

**Sources:** Berkeley CS 186 (Note 12: Lock Types & Management) · PostgreSQL Docs (Explicit Locking & Conflicting Modes)

---

## Ex 3 · Undo a failed transfer before releasing locks

**Create:** `undo_sched.c` (or `undo_sched.cpp`)

**Goal:** Implement a transaction runner supporting `READ`, `ADD`, `COMMIT`, and `ABORT` backed by your Ex 2 lock table and a per-transaction **before-image undo log**. On each transaction's *first* successful `ADD` to a key, record that key's original value; on `ABORT` (explicit or triggered by checked signed integer overflow), restore every saved before-image **before** releasing any lock.

**Example:**
```console
$ ./build/undo_sched
init: x=10 y=4
T1 ADD x -3 -> GRANTED (x=7, undo[x]=10)
T1 ADD x -2 -> GRANTED (x=5, undo[x]=10 unchanged)
T2 READ x   -> BLOCKED by {1}
T1 ABORT    -> restored x=10, released locks
T2 READ x   -> GRANTED (val=10)
transfer test (T3: ADD x -3, ADD y +3, COMMIT): x=7 y=7
```

**Expected behavior:**
- Starting at `x=10, y=4`: T1 adds `-3` then `-2` to `x`; T2's `READ x` blocks; T1 aborts; T2's retried `READ x` returns `10` (never seeing the uncommitted `7` or `5`!).
- A committed transfer of `3` from `x` to `y` leaves `x=7, y=7`.
- An `ADD` that would overflow signed integer bounds aborts the entire transaction (restoring any *earlier* keys that transaction already modified) before releasing locks.

**Requirements & edge cases to think about:**
- Never overwrite a key's saved before-image on a second `ADD` to the same key within the same transaction — otherwise rollback restores the intermediate value (`7`) instead of the pre-transaction value (`10`)!
- Enforce strict undo-then-unlock ordering so no concurrent reader can ever observe a dirty pre-rollback value.

**Scope:** Single in-memory counter table with before-image rollback (no disk durability or automatic deadlock detection yet).

**Sources:** SQLite Docs (Atomic Commit: Rollback Journal Before-Images) · PostgreSQL Docs (`COMMIT` & `ROLLBACK`)

---

## Ex 4 · Find a cycle among waiting transactions

**Create:** `deadlock.c` (or `deadlock.cpp`)

**Goal:** Add a **waits-for graph** builder and deterministic cycle detector to your scheduler. Whenever a command blocks, recompute current wait edges (`waiter -> blocker` for every incompatible lock owner of each currently blocked transaction), search for a directed cycle by DFS visiting transactions and neighbors in increasing ID order, abort the **largest transaction ID on that cycle** (restoring its before-images and releasing its locks), and recompute until acyclic.

**Example:**
```console
$ ./build/deadlock
T1 ADD x -3 -> GRANTED (x=7)
T2 ADD y -4 -> GRANTED (y=6)
T1 ADD y +3 -> BLOCKED by {2} | waits-for: 1->2 (acyclic)
T2 ADD x +4 -> BLOCKED by {1} | waits-for: 1->2, 2->1 -> DEADLOCK cycle=[1, 2], abort victim=T2
T2 ABORT    -> restored y=10, released X(y)
T1 ADD y +3 -> GRANTED (y=13)
```

**Expected behavior:**
- T1 modifies `x`, T2 modifies `y`, T1 blocks on `y` (`1 -> 2`), T2 blocks on `x` (`2 -> 1`) → detects cycle `{1, 2}`, aborts victim `T2` (largest ID on the cycle), restores `y`, and lets `T1` retry and succeed!
- When a third transaction `T3` waits behind the cycle (`3 -> 1 -> 2 -> 1`), `T3` is **not** part of the cycle `{1, 2}` — victim selection still picks `T2` (`max({1, 2})`) and leaves `T3` alive!

**Requirements & edge cases to think about:**
- Recompute waits-for edges fresh from live lock ownership (including a blocked upgrade's retained `S` lock — e.g., two readers both upgrading `x` create `1 -> 2` and `2 -> 1`!).
- Extract **only** the exact nodes belonging to the discovered cycle (from the back-edge target up to the current DFS node on the recursion stack) before taking `max(tid)`, rather than taking the max across the entire DFS path!
- Do not automatically restart aborted transactions; keep victim selection 100% deterministic.

**Scope:** Deterministic waits-for cycle detection and largest-ID-on-cycle victim abortion.

**Sources:** Berkeley CS 186 (Note 12: Deadlock Detection) · PostgreSQL Docs (Deadlocks & Acquisition Order)

---

## Final Project · Replay concurrent transfers and verify committed history

**Work in:** `txnsched/` (`conflict.h/.c`, `lock.h/.c`, `sched.h/.c`, `main.c`, `test_txn.c`, `Makefile`)

**Goal:** Combine your conflict-graph verifier, Rigorous 2PL lock manager, before-image rollback, and deadlock detector into **`build/txnsched`**. Replay concurrent transfers under deterministic turn schedules, log every grant/wait/abort/retry/commit event, build the conflict graph over **only** the successful operations of **committed** transactions (expanding each `ADD` into adjacent `R` then `W`), and verify that replaying those committed transactions in the resulting topological serial order reproduces every committed read value and every final counter byte-for-byte.

**Example:**
```console
$ ./build/txnsched --scenario alternating
init: x=10 y=10 (total=20)
turn 1: T1 ADD x -3 -> GRANTED (x=7)
turn 2: T2 ADD y -4 -> GRANTED (y=6)
turn 3: T1 ADD y +3 -> BLOCKED by {2}
turn 4: T2 ADD x +4 -> BLOCKED by {1} -> DEADLOCK cycle=[1,2] -> ABORT T2 (y=10)
turn 5: T1 ADD y +3 -> GRANTED (y=13)
turn 6: T1 COMMIT
final: x=7 y=13 (total=20) | committed=[T1] | serial_order=[T1] -> serial replay MATCH

$ ./build/txnsched --scenario ordered
final: x=11 y=9 (total=20) | committed=[T1, T2] | serial_order=[T1, T2] -> serial replay MATCH
```

**Expected behavior:**
- Starting at `x=10, y=10` with `T1` moving `3` from `x` to `y` and `T2` moving `4` from `y` to `x`:
  - **Alternating (conflicting order):** `T2` aborts on turn `4`, `T1` completes and commits leaving `x=7, y=13` (total `20`).
  - **Ordered (`x` then `y` for both, where `T2` credits `x` before debiting `y`):** both commit leaving `x=11, y=9` (total `20`).
- **Boundary check:** test (1) two readers both upgrading the same key `x` (deadlock resolves cleanly by aborting the larger ID while the smaller completes), and (2) a third transaction waiting outside a 2-party cycle (outside waiter survives, and every actual debit applies exactly once).

**Requirements:**
1. **Committed-history serializability oracle:** filter the execution trace to *only* successful operations of committed transactions (excluding aborted transactions and blocked retries), expand each `ADD k delta` into `R(k)` followed immediately by `W(k)`, verify the conflict graph is **always acyclic** under Rigorous 2PL, and replay the committed transactions in that topological order checking every read return value and final counter!
2. **Conservation + equivalence checks:** check both total sum conservation (`x + y == 20`) and exact per-key / per-read equality against serial replay (conservation alone cannot detect a lost or duplicated transfer).
3. **Turn budget & diagnostics:** enforce an explicit turn limit so a misconfigured driver that never schedules a lock owner terminates cleanly with a report of pending requests rather than hanging.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering Ex 1's 6 conflict-graph cases, Ex 2 lock upgrades, Ex 3 overflow & explicit rollback, Ex 4 deadlock & outside-waiter survival, alternating vs ordered transfers, upgrade-deadlock boundary, and zero leaks.

**Scope:** Deterministic single-threaded Rigorous 2PL scheduler over fixed integer keys with conflict-serializability verification (no persistence, predicate locks, or SQL parsing).

**Sources:** Berkeley CS 186 (Notes 11–12: Conflict Serializability, Lock Management & Deadlock) · PostgreSQL Docs (Isolation Levels & Explicit Locking)
