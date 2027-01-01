# DIST-5 · Deterministic Distributed Systems Test Harness

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a single-process deterministic simulation and linearizability testing harness (`replay`) in C++20 inspired by FoundationDB and Porcupine — scheduling messages, timers, and client requests over a virtual clock, injecting repeatable network/node/clock faults, checking single-key histories for linearizability via backtracking search, and shrinking failing scenarios down to minimal reproducible regression traces.

- **Platform:** Linux (`x86_64`), C++20 (`g++`)
- **Default flags:** `g++ -std=c++20 -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Virtual-clock event loop](#ex-1--replay-distributed-events-with-a-virtual-clock) · [Ex 2 · Fault injection & clocks](#ex-2--inject-network-and-node-failures-and-compare-clocks) · [Ex 3 · Linearizability checker](#ex-3--check-single-key-histories-for-linearizability) · [Final Project · `replay` & trace shrinking](#final-project--replay-distributed-failures-and-verify-operation-histories)

---

## Ex 1 · Replay distributed events with a virtual clock

**Create:** `vclock_sim.cpp`

**Goal:** Build a single-process deterministic discrete-event scheduler backed by a min-heap ordered by `(virtual_time, seq_num)` that drives three simulated nodes without any real wall-clock sleeps. Advance virtual time directly to the next scheduled message, timer expiry, or client request; record the seed, configuration, and every delivery decision; and prove that replaying the same seed yields byte-for-byte identical traces while flipping a simultaneous tie-break produces a distinct reproducible trace.

**Example:**
```console
$ ./build/vclock_sim --seed 17 --tie heartbeat-first
t=100 seq=4: DELIVER heartbeat(A->B) -> B resets election timer
t=100 seq=5: TIMER   election_timeout(B) -> cancelled (stale)
run1 == run2 (byte-identical): OK

$ ./build/vclock_sim --seed 17 --tie timeout-first
t=100 seq=4: TIMER   election_timeout(B) -> B starts term 2!
t=100 seq=5: DELIVER heartbeat(A->B, term=1) -> rejected (stale term)
```

**Expected behavior:**
- Running a scenario where a leader election timeout and a delayed heartbeat land at the exact same virtual timestamp produces identical traces across repeated runs with the same seed.
- Reversing the tie-break order yields a second completely reproducible execution.

**Requirements & edge cases to think about:**
- Eliminate **every** hidden source of nondeterminism: never iterate `std::unordered_map` to choose event/send order (use `std::map` or sorted vectors), never call `std::random_device` or system wall-clock time inside simulated nodes, and route all randomness through one seeded PRNG.
- Log a self-contained run manifest (seed, initial state, node count, tie-break policy) at the top of every trace.

**Scope:** 3 simulated nodes in one process, virtual clock + priority queue, zero real-time sleeps.

**Sources:** *Site Reliability Engineering* Ch. 17 (Testing for Reliability) · FoundationDB Testing Docs (Simulation) · etcd `raft` State Machine

---

## Ex 2 · Inject network and node failures and compare clocks

**Create:** `faults_clocks.cpp`

**Goal:** Extend your virtual-clock simulator with programmable fault events — **directed link outage** (asymmetric partition), **delayed replies**, **duplicate delivery**, **process pause** (preserves RAM), and **crash + restart** (discards volatile state, reloads durable storage) — and give each node three distinct clocks: a skewed/jumpable **wall clock**, a **monotonic deadline clock**, and a **Lamport logical clock** (`L = max(L, msg.L) + 1`).

**Example:**
```console
$ ./build/faults_clocks
[clock-jump] wall clock jumped -60s on node B while req pending -> monotonic deadline still expires at +100ms (OK)
[lamport]    send(A, L=3) -> recv(B, L=4) [wall_B < wall_A despite causal order!]
[pause vs crash] pause preserves volatile state; crash wipes volatile & reloads durable log
[partition heal] directed drop A->B cleared -> majority resumes progress
```

**Expected behavior:**
- Stepping a node's wall clock backward by 60 seconds while a request is pending does **not** extend its monotonic timeout deadline.
- A delayed reply arriving across a node crash/restart is handled cleanly; once a partition heals and a majority can communicate, the cluster resumes making progress.
- Logging wall time, monotonic time, and Lamport logical timestamps side by side demonstrates both a causal send→receive where wall clocks disagree and two concurrent events that neither wall clocks nor Lamport numbers alone can causally order!

**Requirements & edge cases to think about:**
- Test each fault type in isolation first before combining two (e.g., asymmetric link drop + delayed duplicate reply across a restart).
- Keep cluster membership fixed — explain why two partitioned sides must never independently lower their quorum size on a timeout.

**Scope:** Programmable deterministic fault events + wall/monotonic/Lamport clock comparison inside the single-process simulator.

**Sources:** *DDIA* Ch. 8 (Unreliable Clocks), Ch. 9 (Ordering & Causality, Membership) · Lamport (*Time, Clocks, and the Ordering of Events in a Distributed System*) · Raft Paper (§6)

---

## Ex 3 · Check single-key histories for linearizability

**Create:** `lincheck.cpp`

**Goal:** Implement a single-key **linearizability checker** over recorded client histories of `(op_id, kind: PUT|GET, arg, ret, invoke_time, complete_time)` starting from a known initial value. Build the real-time precedence graph (op `A` must precede op `B` whenever `A.complete_time < B.invoke_time`), and use **backtracking search** over ready operations (at most `8` operations per check) to find a valid sequential linearization matching a plain register model — or report the failing history. Handle unresolved/timed-out writes by allowing either omission or completion!

**Example:**
```console
$ ./build/lincheck
history 1: PUT(2) [0..2], GET()->1 [3..4]            -> NON-LINEARIZABLE (stale read after PUT(2))
history 2: PUT(2) [0..4], GET()->1 [1..3]            -> LINEARIZABLE (order: GET()->1, PUT(2))
history 3: PUT(2) [0..4], GET()->2 [1..3]            -> LINEARIZABLE (order: PUT(2), GET()->2)
history 4: PUT(2) [0..TIMEOUT], GET()->2 [3..4]      -> LINEARIZABLE (unresolved PUT(2) linearized before GET)
history 5: PUT(2) [0..TIMEOUT], GET()->0 [3..4]      -> LINEARIZABLE (unresolved PUT(2) omitted)
```

**Expected behavior:**
- After a completed `PUT(2)`, a subsequent non-overlapping `GET()` returning `1` (with no intervening writes) is rejected as **non-linearizable**.
- A `GET()` overlapping `PUT(2)` may legally return either the old value or `2`.
- An incomplete/timed-out `PUT(2)` allows linearizations both *with* `PUT(2)` taking effect and *without* `PUT(2)` taking effect; histories exceeding the configured operation bound (`> 8`) are reported explicitly as `INCONCLUSIVE` rather than silently timing out or claiming `OK`!

**Requirements & edge cases to think about:**
- Backtrack cleanly: at each step, pick any unscheduled operation whose real-time predecessors are all scheduled, check whether its return value matches the sequential register state (for `GET`) or updates the state (for `PUT`), recurse, and undo on failure.
- Remember that an incomplete `PUT` that *did* take effect can linearize at any time `>= invoke_time` (even after later operations started!).
- Distinguish `LINEARIZABLE`, `NON_LINEARIZABLE`, and `INCONCLUSIVE` (oversized history) explicitly.

**Scope:** Single-key `PUT`/`GET` register specification, up to `8` operations per check, exact backtracking search.

**Sources:** *DDIA* Ch. 9 (Linearizability) · *ODS* §12.3 (DFS/Graphs) · Porcupine Linearizability Checker

---

## Final Project · Replay distributed failures and verify operation histories

**Work in:** `replay/` (`sim.hpp/.cpp`, `faults.hpp/.cpp`, `lincheck.hpp/.cpp`, `shrink.hpp/.cpp`, `main.cpp`, `test_replay.cpp`, `Makefile`)

**Goal:** Build **`build/replay`**, a deterministic distributed-systems test runner that drives your Raft KV state machine (DIST-3) and a single key in your sharded KV store (DIST-4) — plus an intentionally buggy stale-read test double — through seeded fault schedules, checks every recorded history with your Ex 3 linearizability checker, correlates client `req_id`s, placement versions, terms, and applied log indices, and **shrinks** failing traces by removing unrelated events while preserving the exact failure.

**Example:**
```console
$ ./build/replay --target buggy-stale-double --seed 99 --shrink
seed=99: NON_LINEARIZABLE detected (42 events -> shrunk to 7 events!)
minimal trace saved to regressions/stale_read_seed99.trace
$ ./build/replay --replay regressions/stale_read_seed99.trace --target buggy-stale-double
reproduced: NON_LINEARIZABLE at event #6 (stale GET returned 1 after PUT(2) committed)
$ ./build/replay --replay regressions/stale_read_seed99.trace --target raftkv
safety during partition: PASS | recovery_time_after_heal=140ms | LINEARIZABLE (OK)
```

**Expected behavior:**
- Running against a deliberate stale-read test double catches the linearizability violation, shrinks the trace to a minimal reproducible regression file, and replays it deterministically.
- Swapping in the correct Raft / sharded KV implementation passes the exact same scenario, separately reporting safety during the partition and time-to-recovery after healing.
- **Boundary check:** replay a saved failure from its manifest (seed + explicit event schedule), identify the earliest divergent event, then flip a single simultaneous tie-break and verify whether the altered schedule still violates linearizability.

**Requirements:**
1. **Self-contained regression manifest:** save the git revision/label, initial state, PRNG seed, fault config, **and** explicit event schedule so a failing trace reproduces cleanly on a fresh checkout.
2. **Valid trace shrinking:** when removing candidate events during shrinking, keep only reduced schedules that remain legal/executable and still trigger the same violation (revert any removal that makes the schedule impossible).
3. **Honest classification:** report `LINEARIZABLE`, `NON_LINEARIZABLE`, `INCONCLUSIVE` (oversized), and `INCOMPLETE_ONLY` (timeouts with no violation) separately, noting explicitly that passing tests prove absence of violations only for the explored schedules.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering Ex 1–3 unit tests, buggy-double detection + shrinking + replay, correct Raft & sharded KV verification, tie-break sensitivity check, and zero leaks.

**Scope:** Single-process deterministic simulation over single-key histories, Raft & sharded KV integration, trace saving & shrinking.

**Sources:** *Site Reliability Engineering* Ch. 17 · *DDIA* Ch. 9 (Linearizability) · FoundationDB Testing Docs · Porcupine · MIT 6.5840
