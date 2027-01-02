# OS-1 · CPU Scheduling Policy Simulator

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a single-CPU discrete-event scheduling simulator in C++20 and pair it with real Linux scheduler measurements — starting with an array-backed min-heap driving FCFS and Round-Robin, adding two-level MLFQ with periodic boosts, measuring real Linux wakeup latency and `nice` contention with CPU affinity, simulating priority inversion and priority inheritance, and comparing policies deterministically on shared traces.

- **Platform:** Linux (`x86_64`), C++20 (`g++`) and POSIX threads (`-pthread`)
- **Default flags:** `g++ -std=c++20 -Wall -Wextra -Werror -g -O0 -pthread` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · FCFS & Round-Robin](#ex-1--simulate-first-come-first-served-and-round-robin-scheduling) · [Ex 2 · Multilevel feedback queue](#ex-2--simulate-multilevel-feedback-queue-scheduling) · [Ex 3 · Linux wakeup latency](#ex-3--measure-linux-scheduler-wakeup-latency-under-cpu-contention) · [Ex 4 · Priority inversion & inheritance](#ex-4--simulate-priority-inversion-and-priority-inheritance) · [Final Project · `schedsim`](#final-project--compare-round-robin-and-feedback-queue-scheduling-on-task-traces)

---

## Ex 1 · Simulate first-come, first-served and round-robin scheduling

**Create:** `rr_fcfs.cpp`

**Goal:** Build a discrete-event single-CPU simulator backed by your own **array-based binary min-heap** (breaking equal-timestamp ties by insertion sequence number) and compare **FCFS** (run to completion in arrival order) against **Round-Robin** (fixed time quantum `q`, requeuing unfinished tasks at the tail). Report the per-tick timeline plus each task's response time and turnaround time.

**Example:**
```console
$ ./build/rr_fcfs
FCFS (A: arr=0 burst=3, B: arr=0 burst=2):
  timeline: A A A B B
  A: response=0 turnaround=3 | B: response=3 turnaround=5
RR q=1 (A: arr=0 burst=3, B: arr=0 burst=2):
  timeline: A B A B A
  A: response=0 turnaround=5 | B: response=1 turnaround=4
min-heap oracle check (1000 ops): PASS
```

**Expected behavior:**
- With `A` (burst `3`) and `B` (burst `2`) both arriving at tick `0` (`A` first), Round-Robin with quantum `1` produces `A B A B A`.
- A job arriving at tick `2`, first running at tick `5`, and finishing at tick `9` reports `response = 3` and `turnaround = 7`.
- After every heap push/pop in your unit test, the min-heap's top element matches a linear scan of a reference vector.

**Requirements & edge cases to think about:**
- Implement the binary min-heap yourself over a `std::vector` (sift-up / sift-down) rather than `std::priority_queue`, storing a monotonic `seq` counter so equal-time events pop deterministically in insertion order.
- Handle idle gaps cleanly (when no task is ready, advance the clock to the next arrival event rather than spinning or stopping early).
- Document your tie-breaking rule when a new arrival coincides with a quantum expiry on the exact same tick.

**Scope:** Single simulated CPU, arrival + CPU-burst workloads, FCFS vs Round-Robin, custom array min-heap.

**Sources:** *OSTEP* §§7.1–7.3, 7.6–7.8 · *xv6* §8.1 · *ODS* §10.1 · `man 7 sched`

---

## Ex 2 · Simulate multilevel feedback queue scheduling

**Create:** `mlfq.cpp`

**Goal:** Build a two-level **Multilevel Feedback Queue (MLFQ)** simulator (`Q0` high priority with quantum `2`, `Q1` low priority with quantum `4`, plus a fixed periodic priority boost interval) and run mixed workloads combining CPU-bound tasks and I/O-bound tasks that periodically sleep and wake up.

**Example:**
```console
$ ./build/mlfq
config: Q0(q=2) Q1(q=4) boost_every=10
tick 0..1: CPU(Q0) -> demoted to Q1 (used full 2-tick allotment)
tick 2:    IO(Q0)  -> sleeps for 2 ticks (1 tick allotment remaining)
tick 3..4: CPU(Q1)
tick 5:    IO(Q0)  -> preempts CPU(Q1), finishes burst
tick 10:   BOOST   -> all tasks reset to Q0
```

**Expected behavior:**
- A CPU-bound task exhausting its `2`-tick allotment in `Q0` demotes to `Q1`.
- An interactive task sleeping after `1` tick keeps its remaining `Q0` allotment (`1` tick left) upon waking, rather than resetting infinitely (preventing gaming) or demoting prematurely.
- At each periodic boost interval, all tasks move back to `Q0` with fresh allotments so lower-queue jobs cannot starve.

**Requirements & edge cases to think about:**
- Track cumulative CPU time spent at the current priority level (OSTEP MLFQ Rule 4) rather than only the single continuous slice before blocking.
- Compare response time for the interactive job and turnaround time for the CPU-bound job against Round-Robin on the exact same trace.
- Note conceptually how fixed priority queues differ from Linux's virtual-runtime / eligibility schedulers (CFS and EEVDF).

**Scope:** Two priority queues, fixed periodic boost, single CPU, mixed CPU-bound and sleeping tasks.

**Sources:** *OSTEP* §§8.1–8.4 · *LKD* Ch. 4 (CFS, pp. 48–52) · Linux Kernel Docs (`sched-eevdf.html`)

---

## Ex 3 · Measure Linux scheduler wakeup latency under CPU contention

**Create:** `wakeup_bench.cpp`

**Goal:** Run two controlled Linux scheduler experiments in C++20:
1. **Wakeup latency:** sleep a periodic timer thread (e.g., every `10 ms`) while a CPU-bound spinner competes, recording intended wakeup time vs actual execution time (`lateness = actual - intended`) and comparing unpinned scheduling vs pinning both threads to one CPU (`sched_setaffinity`).
2. **Nice contention:** pin two CPU-bound worker threads (or forked child processes) to one CPU for a fixed interval (e.g., `1 s`), recording each worker's policy, `nice` value, CPU time, context switches, and iteration count at equal `nice` (`0` vs `0`) and unequal `nice` (`0` vs `+10`).

**Example:**
```console
$ ./build/wakeup_bench
[wakeup] unpinned  (100 samples): p50=0.04ms p95=0.12ms max=0.45ms (vol=100 invol=1)
[wakeup] 1-cpu pin (100 samples): p50=1.82ms p95=4.10ms max=6.30ms (vol=100 invol=24)
[nice]   0 vs 0   (1.0s, 1 CPU):  w0=498ms (50.1%) w1=496ms (49.9%)
[nice]   0 vs +10 (1.0s, 1 CPU):  w0=901ms (90.4%) w1=96ms  (9.6%)
```

**Expected behavior:**
- A thread due at `100 ms` that first runs at `103 ms` records `3 ms` of wakeup latency; pinning the sleeper and spinner to the same CPU visibly increases wakeup latency and involuntary context switches.
- Starting one CPU-bound worker at `nice +10` (less favorable, no root required!) gives it a dramatically smaller CPU share than the `nice 0` worker on the same pinned CPU.

**Requirements & edge cases to think about:**
- Use `clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, ...)` for periodic wakeups so timer drift doesn't accumulate and intended wakeup timestamps are exact.
- Pin with `sched_setaffinity` (choosing a CPU from your current `sched_getaffinity` mask rather than blindly hardcoding CPU `0`) and read voluntary/involuntary context switches via `getrusage(RUSAGE_THREAD, ...)`.
- Remember that on Linux, `setpriority(PRIO_PROCESS, 0, 10)` adjusts a single thread/process's nice value (use two child processes or call `setpriority` inside the worker thread — since Linux treats thread nice per-TID — and always verify with `getpriority()`).
- Optionally inspect one run with `perf sched record` / `perf sched latency` if permitted on your machine to separate wakeup-to-run delay from timer slack.

**Scope:** Real Linux user-space measurements using unprivileged CPU affinity and positive `nice` values; leave system-wide kernel settings unchanged.

**Sources:** *TLPI* §§35.1–35.2, 35.4, 36.1 · *Systems Performance* §§6.5.10, 6.6.16 · `man 2 sched_setaffinity`, `man 2 getrusage`, `man 2 clock_nanosleep`, `man 7 sched`, `man 1 perf-sched`

---

## Ex 4 · Simulate priority inversion and priority inheritance

**Create:** `pi_sim.cpp`

**Goal:** Simulate a single CPU with strict preemptive priorities and one mutex lock across three tasks — **Low (`L`)**, **Medium (`M`)**, and **High (`H`)** — where `L` acquires the lock first, `H` wakes and blocks on that lock, and `M` arrives to compete for the CPU. Run the exact same scenario **without** and **with priority inheritance**, printing every task's base and effective priority on lock acquire, block, unlock, and wakeup.

**Example:**
```console
$ ./build/pi_sim
=== Without Priority Inheritance ===
t=0: L(base=1,eff=1) acquires lock
t=1: H(base=3,eff=3) blocks on lock (owner=L)
t=2: M(base=2,eff=2) preempts L -> runs t=2..6 (H delayed by M!)
t=7: L resumes, unlocks at t=8 -> H finally runs t=8..9

=== With Priority Inheritance ===
t=0: L(base=1,eff=1) acquires lock
t=1: H(base=3,eff=3) blocks on lock -> L boosted (base=1,eff=3)
t=2: M(base=2,eff=2) arrives -> cannot preempt L(eff=3)
t=3: L unlocks -> L reverts (base=1,eff=1), H runs t=3..4, M runs t=5..9
```

**Expected behavior:**
- Without priority inheritance, `M` preempts `L` and delays `H` until `M` finishes.
- With priority inheritance, `L` inherits `H`'s priority (`eff=3`), stays ahead of `M`, releases the lock promptly, immediately reverts to `base=1` once its only high-priority waiter is released, and `H` finishes before `M`.

**Requirements & edge cases to think about:**
- Keep `base_priority` and `effective_priority` distinct fields on each task; verify `effective_priority` resets accurately on unlock (recomputing from any remaining held locks if you support multiple locks, or restoring `base_priority` when none remain).
- Verify that a lock with a known owner supports inheritance (unlike an unowned counting semaphore), and contrast temporary lock-driven priority inheritance against MLFQ's periodic starvation boost from Ex 2.

**Scope:** Single simulated CPU, strict preemptive priorities, one contested mutex lock.

**Sources:** *Operating System Concepts* §6.8.2 (Priority Inversion) · *LKD* Ch. 4 (pp. 62–63), Ch. 10 (pp. 183–187, 197) · *OSTEP* §6.3 · Linux Kernel Docs (`rt-mutex-design.html`, `locktypes.html`) · `man 7 sched`

---

## Final Project · Compare round-robin and feedback queue scheduling on task traces

**Work in:** `schedsim/` (`heap.hpp`, `trace.hpp/.cpp`, `sched.hpp/.cpp`, `main.cpp`, `test_schedsim.cpp`, `Makefile`)

**Goal:** Build **`build/schedsim`** (`./build/schedsim --policy <rr|mlfq|pi> <trace_file>`), a deterministic single-CPU scheduling simulator that replays identical task traces (arrivals, CPU bursts, sleeps/wakeups, and optional lock acquire/release events) across Round-Robin, two-level MLFQ, and priority inheritance. Print the per-tick execution trace (explicitly flagging preemptions vs non-preemptive wakeups), per-task wait/response/turnaround times, and CPU utilization summary.

**Example:**
```console
$ ./build/schedsim --policy mlfq traces/mixed.trace
t=0:  run A(Q0)
t=1:  run A(Q0) [demote A -> Q1]
t=2:  run A(Q1)
t=3:  wake B(Q0) -> PREEMPT A(Q1) | run B(Q0)
t=4:  run B(Q0) [finish B]
...
summary: makespan=12 running=10 idle=2 avg_response=0.5 avg_turnaround=6.0
```

**Expected behavior:**
- When a higher-priority task wakes while a lower-priority task is running, the trace clearly shows immediate preemption under MLFQ vs waiting for quantum expiry under Round-Robin.
- **Boundary check:** on a trace where a wakeup occurs on the **exact tick** of a quantum expiry, replaying twice produces byte-for-byte identical traces and metrics, and `running_ticks + idle_ticks == total_ticks` holds for every policy!
- Optional lock extension reproduces the Ex 4 priority-inversion vs priority-inheritance speedup on the same trace format.

**Requirements:**
1. **Explicit deterministic tie-breaking:** document and test a fixed event-ordering rule when arrivals, wakeups, boosts, and quantum expiries land on the exact same tick (backed by your array min-heap).
2. **Exact accounting invariant:** verify on every run that `sum(task_cpu_bursts) == running_ticks` and `running_ticks + idle_ticks == makespan`, and that every task's `response <= turnaround` and `wait == turnaround - burst - sleep`.
3. **Model vs Linux comparison:** include a brief note (in comments or `README`) explaining where your discrete-tick simulator diverges from real Linux scheduling (e.g., EEVDF virtual deadlines, wakeup-to-switch latency measured in Ex 3, timer tick granularity, SMP migration).
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering heap oracle validation, FCFS/RR/MLFQ timelines, simultaneous wakeup+quantum-expiry determinism, tick conservation, and priority inheritance with zero memory leaks.

**Scope:** Single simulated CPU, reproducible text trace files, Round-Robin + 2-level MLFQ (+ optional 1-lock priority inheritance mode).

**Sources:** *ODS* §10.1 · *OSTEP* §§7.8, 8.1–8.4 · *Operating System Concepts* §6.8.2 · *LKD* Ch. 4 (pp. 48–52, 58, 62–63) · Linux Kernel Docs (`sched-eevdf.html`, `rt-mutex-design.html`) · `man 7 sched`, `man 1 perf-sched`
