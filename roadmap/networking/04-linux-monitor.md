# NET-4 · Linux Process, TCP and Scheduler Monitor

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a Linux observability tool (`syswatch`) in C++20 that correlates process metrics, kernel TCP socket queues, and scheduler wakeup latency — distinguishing a receiver that is sleeping from one that is runnable but starved for CPU, sorting multi-CPU event traces with insertion/merge/quicksort, and optionally modeling and tracing Linux NAPI network receive interrupts.

- **Platform:** Linux (`x86_64`), C++20 (`g++`), `procfs`, Linux tracing (`ftrace` / `perf` / saved traces)
- **Default flags:** `g++ -std=c++20 -Wall -Wextra -Werror -g -O0 -pthread` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Process sampling](#ex-1--sample-linux-process-cpu-memory-and-context-switches) · [Ex 2 · TCP socket queues](#ex-2--measure-tcp-socket-queues-under-receiver-load) · [Ex 3 · Wakeup latency histogram](#ex-3--trace-scheduler-wakeups-and-build-a-latency-histogram) · [Ex 4 · Trace sorting](#ex-4--compare-insertion-sort-merge-sort-and-quicksort-on-scheduler-traces) · [Ex 5 · NAPI simulation *(opt)*](#ex-5--simulate-network-receive-interrupts-and-napi-polling-optional) · [Ex 6 · IRQ & NAPI tracing *(opt)*](#ex-6--trace-linux-network-interrupts-softirqs-and-napi-optional) · [Final Project · `syswatch`](#final-project--correlate-process-samples-tcp-queues-and-scheduler-latency)

---

## Ex 1 · Sample Linux process CPU, memory and context switches

**Create:** `proc_sample.cpp`

**Goal:** Write a sampler (`./build/proc_sample <pid> <interval_ms>`) that reads `/proc/<pid>/stat` and `/proc/<pid>/status` across two `CLOCK_MONOTONIC` timestamps, computes CPU time delta (`utime + stime`), CPU percentage, resident (`VmRSS`) vs virtual (`VmSize`) memory, and voluntary vs involuntary context-switch deltas, and detects process exit or PID reuse via process `starttime`.

**Example:**
```console
$ ./build/proc_sample 12345 200
pid=12345 (start=984210) interval=200.1ms:
  cpu_delta=50.0ms (25.0% of 1 CPU) | rss=4096 KiB vsz=28160 KiB | vol_csw=+12 invol_csw=+3
```

**Expected behavior:**
- `50 ms` of cumulative CPU delta over a `200 ms` monotonic interval reports `25.0%` of one logical CPU (explicitly stating per-CPU vs whole-machine units).
- If the target process exits or its PID is recycled by a different process (different `starttime` in field 22 of `/proc/<pid>/stat`), the sampler stops cleanly and reports exit / PID reuse rather than subtracting unrelated counters.

**Requirements & edge cases to think about:**
- Parse `/proc/<pid>/stat` by locating the **last** `')'` (not the first space!) so command names containing spaces or parentheses (like `(my app (1))`) never misalign subsequent fields!
- Convert kernel clock ticks to milliseconds using `sysconf(_SC_CLK_TCK)` (never hardcode `100`).
- Read `voluntary_ctxt_switches`, `nonvoluntary_ctxt_switches`, `VmRSS`, and `VmSize` from `/proc/<pid>/status`, handling `ENOENT`/`ESRCH` races gracefully.

**Scope:** Single Linux process identified by `(pid, starttime)`, monotonic wall clock, plain text output.

**Sources:** *TLPI* §§6.2, 23.5.1, 36.1 · *Systems Performance* §§2.5.11, 4.3.1, 6.6.7 · `man 5 proc_pid_stat`, `man 5 proc_pid_status`, `man 3 sysconf`, `man 2 clock_gettime`

---

## Ex 2 · Measure TCP socket queues under receiver load

**Create:** `tcp_queues.cpp`

**Goal:** Sample kernel TCP receive (`Recv-Q`) and send (`Send-Q`) queue depths on an established local TCP connection (reading `/proc/net/tcp` hex `tx_queue:rx_queue` columns or `ioctl` `FIONREAD`/`TIOCOUTQ`, cross-checked with `ss -ti`), and compare a **sleeping** receiver against a **runnable** receiver competing for CPU time on a single pinned core (`sched_setaffinity`).

**Example:**
```console
$ ./build/tcp_queues --mode sleep
t=0.0s:   recv_q=0B       send_q=0B       (normal flow)
t=0.2s:   recv_q=131072B  send_q=0B       (receiver paused; Recv-Q fills first)
t=0.4s:   recv_q=349520B  send_q=262144B  (TCP zero-window -> sender Send-Q backs up)
$ ./build/tcp_queues --mode cpu-contend
t=0.2s:   recv_q=98304B   send_q=16384B   (receiver runnable but starved on pinned CPU)
```

**Expected behavior:**
- Pausing the receiver causes bytes to accumulate in the receiver's kernel `Recv-Q` first; once the TCP receive window fills, the sender's kernel `Send-Q` begins queuing as well.
- Comparing a sleeping receiver against a CPU-contended receiver pinned to one core shows similar kernel queue growth caused by two completely different application states (voluntary sleep vs involuntary scheduler waiting).

**Requirements & edge cases to think about:**
- Report kernel socket queue bytes strictly separately from any user-space application buffer bytes.
- Remember `/proc/net/tcp` stores IPv4 addresses in host-endian hex (`0100007F` for `127.0.0.1` on little-endian `x86_64`) and ports/queues in big-endian hex (`tx_queue:rx_queue`) — cross-check your parser against `ss -nt`!
- Choose a valid CPU from `sched_getaffinity()` when pinning the contention test.

**Scope:** Single established loopback TCP connection; kernel queue depth sampling + sleep vs CPU-contention comparison.

**Sources:** *Systems Performance* §§6.5.10, 10.3.6, 10.4.3, 10.6.1 · `man 8 ss`, `man 2 sched_setaffinity`, `man 5 proc_net_tcp`

---

## Ex 3 · Trace scheduler wakeups and build a latency histogram

**Create:** `sched_hist.cpp`

**Goal:** Parse scheduler wakeup and switch-in events (`sched_wakeup` and `sched_switch`, from a saved trace file or live Linux `ftrace`/`perf` capture), pair each wakeup with the next execution start for the same thread ID (`tid`), group measured wake-to-run delays into a configurable latency histogram, and count unmatched wakeups and dropped-event gaps separately.

**Example:**
```console
$ ./build/sched_hist trace.txt
paired=3 unmatched_wakeups=1 dropped_gaps=0 cross_cpu_ties=0
latency histogram (ms):
  [0, 5):  2  ##
  [5, 10): 1  #
```

**Expected behavior:**
- A `sched_wakeup` at `11 ms` followed by `sched_switch` (switching in that TID) at `14 ms` records a `3 ms` delay; a wakeup with no recorded switch-in increments `unmatched_wakeups` rather than fabricating a delay.
- Delays of `1 ms`, `2 ms`, and `8 ms` put `2` observations in `[0, 5)` and `1` observation in `[5, 10)`.
- Sorting a saved two-CPU trace by timestamp preserves original per-CPU event order on ties and flags equal-timestamp cross-CPU events whose ordering the clock cannot resolve.

**Requirements & edge cases to think about:**
- Never pair a wakeup across a lost/dropped trace-buffer marker (reset pending wakeups on a dropped-events indicator so missing records aren't misreported as huge latency!).
- Check whether merging two already-sorted per-CPU streams produces the exact same ordered sequence as a full stable sort.
- Provide a clean self-contained saved text trace fixture in tests so the program works identically even without root tracefs permissions.

**Scope:** Saved scheduler event trace (with optional live `ftrace` / `perf` / `bpftrace` capture on Linux).

**Sources:** *Systems Performance* §§4.3.5, 14.4.3, 14.5, 14.10, 15.2 · *ODS* §11.1 · Linux Kernel Docs (`trace/events.html`, `trace/ftrace.html`)

---

## Ex 4 · Compare insertion sort, merge sort and quicksort on scheduler traces

**Create:** `traceorder.cpp`

**Goal:** Implement **insertion sort**, **merge sort**, and **quicksort** from scratch on separate copies of saved scheduler trace records `(timestamp, cpu, orig_seq, event)`, ordering by `timestamp`. Report exact comparison counts, extra auxiliary memory, max recursion depth (for quicksort), and whether each algorithm preserved relative input order on tied timestamps — verifying against `std::stable_sort`.

**Example:**
```console
$ ./build/traceorder
input:     4A 2B 4C 1D
insertion: 1D 2B 4A 4C (stable=YES, cmps=5, aux=0 records)
merge:     1D 2B 4A 4C (stable=YES, cmps=5, aux=4 records)
quicksort: 1D 2B 4C 4A (stable=NO,  cmps=4, max_depth=2)
stress (n=2000 sorted / reversed / all-equal): all 3 match multiset, insertion+merge match std::stable_sort
```

**Expected behavior:**
- For `(4, A), (2, B), (4, C), (1, D)`, both insertion sort and merge sort produce the stable order `1D, 2B, 4A, 4C` matching `std::stable_sort`.
- All three algorithms preserve the exact multiset of records across sorted, reverse-sorted, random, and **all-equal** inputs without crashing or quadratic stack overflow!

**Requirements & edge cases to think about:**
- In insertion sort and merge sort, use strict `<` (`right < left` takes right, so equal timestamps keep the earlier element first) to guarantee stability!
- In quicksort, use 3-way partitioning (Dutch National Flag) or Hoare partitioning with median-of-three / random pivot so all-equal and already-sorted inputs shrink unresolved ranges cleanly and avoid `O(n^2)` stack depth.
- Use `orig_seq` as a secondary comparator key when comparing reproducibility against an unstable sort (remember equal timestamps alone cannot prove cross-CPU causality).

**Scope:** In-memory arrays of saved trace records; comparison counts, auxiliary space, recursion depth, and stability verification.

**Sources:** *Algorithms (Sedgewick and Wayne)* §§2.1, 2.3 · *ODS* §11.1

---

## Ex 5 · Simulate network receive interrupts and NAPI polling *(optional)*

**Create:** `napi_sim.cpp`

**Goal:** Simulate a NIC receive descriptor ring with explicit per-buffer ownership (`NIC` vs `CPU`, flagging any illegal reuse while owned by the device) and compare per-packet interrupts against **NAPI polling** (one initial interrupt followed by budgeted poll passes). Track attempted arrivals, accepted packets, ring-full drops, interrupts raised, poll passes (separating empty completion checks), and buffer replenishments.

**Example:**
```console
$ ./build/napi_sim
case 1 (10 arrivals, ring=16, budget=4):
  per-pkt IRQ: irqs=10 accepted=10 drops=0
  NAPI:        irqs=1  polls=3 (work: 4, 4, 2) accepted=10 drops=0
case 2 (10 arrivals before poll, ring=8, budget=4):
  NAPI:        irqs=1  polls=2 (+1 empty check) accepted=8 drops=2
```

**Expected behavior:**
- `10` packets arriving with room for all `10` and `budget = 4` takes `3` NAPI poll passes (`4`, `4`, `2`), leaving `6` packets after pass 1 and `1` total interrupt instead of `10`.
- `10` arrivals into `8` empty ring slots with no draining during arrival accepts `8`, drops `2`, and drains in `2` full batches of `4` (plus `1` empty check counted separately if exiting poll requires `work < budget`).
- Attempting to overwrite or read a descriptor owned by the opposite side triggers an explicit ownership assertion.

**Requirements & edge cases to think about:**
- Model the full buffer lifecycle cleanly: CPU posts empty buffer to ring (`CPU -> NIC`) → NIC DMA-writes packet & marks ready (`NIC -> CPU`) → driver delivers packet in NAPI poll → driver replenishes slot with a fresh buffer (`CPU -> NIC`).
- Treat this strictly as a conceptual model separate from local loopback measurements (loopback does not use a hardware NIC ring).

**Scope:** Bounded simulated RX descriptor ring comparing per-packet IRQ vs budgeted NAPI polling.

**Sources:** *Kernel Module Guide* §§23.1, 28.3 · *Linux Device Drivers* §§12.1, 15.4.1, 15.4.3–15.4.4 · *OSTEP* §36.5 · *Systems Performance* §§6.6.18, 10.4.2–10.4.3 · Linux Kernel Docs (`networking/napi.html`, `core-api/dma-api-howto.html`)

---

## Ex 6 · Trace Linux network interrupts, softirqs and NAPI *(optional)*

**Create:** `irqview.cpp`

**Goal:** Build `irqview` (`./build/irqview <trace_file>`) to summarize IRQ handler intervals, softirq intervals, and NAPI poll work/budget ratios grouped by CPU, IRQ number, and softirq vector, maintaining a per-CPU nesting stack to separate inclusive vs exclusive time and flagging unclosed/incomplete intervals.

**Example:**
```console
$ cat fixture.trace
10 0 irq_entry 42
12 0 irq_exit 42
15 0 softirq_entry NET_RX
16 0 napi_poll 4 4
19 0 napi_poll 2 4
21 0 softirq_exit NET_RX
$ ./build/irqview fixture.trace
cpu 0:
  irq 42:         count=1 total=2us
  softirq NET_RX: count=1 total=6us (polls=2 work=6 budget_hit=1)
  incomplete:     0
```

**Expected behavior:**
- On the 6-line fixture above: reports `1` IRQ `42` interval of `2 µs`, `1` `NET_RX` softirq interval of `6 µs`, `2` NAPI polls, and `6` total units of receive work (`4 + 2`).
- Removing the final `softirq_exit` reports `1` incomplete open interval rather than silently dropping it or fabricating a duration.

**Requirements & edge cases to think about:**
- Use a per-CPU stack for nested events (e.g., a hardware IRQ preempting a softirq!) so exclusive CPU time never double-counts nested durations.
- Remember that full-budget polls (`work == budget`) signal backlog pressure but alone cannot prove packet drops without checking interface drop counters, and loopback traffic does not exercise hardware NIC IRQs.

**Scope:** Saved fixture format (plus optional conversion from Linux `tracefs` events `irq_handler_entry`/`exit`, `softirq_entry`/`exit`, `napi_poll` on a VM/host with tracefs access).

**Sources:** *LKD* Ch. 7 (pp. 113–127), Ch. 8 (pp. 136–141, 146) · Linux Kernel Docs (`networking/napi.html`, `trace/events.html`) · `man 5 proc_interrupts`

---

## Final Project · Correlate process samples, TCP queues and scheduler latency

**Work in:** `syswatch/` (`proc.hpp/.cpp`, `tcpq.hpp/.cpp`, `trace.hpp/.cpp`, `sort.hpp`, `main.cpp`, `test_syswatch.cpp`, `Makefile`)

**Goal:** Build **`build/syswatch`** (`./build/syswatch <pid> [--port <port>] [--trace <file>] [--interval-ms N]`), combining live procfs process sampling (CPU%, RSS, context switches, and `/proc/psi/cpu` pressure stall information if available), TCP socket queue depths (`Recv-Q`/`Send-Q`), and a stably sorted/merged scheduler wakeup latency histogram on a shared monotonic time axis. Clearly separate measured signals from missing data (and from any optional simulated NAPI burst replay).

**Example:**
```console
$ ./build/syswatch 12345 --port 9000 --trace sched.trace --interval-ms 200
[t=0.200s] pid=12345 (start=984210) cpu=4.2% rss=5120KiB vol_csw=+2 invol_csw=+0
  tcp(9000): recv_q=196608B send_q=65536B
  sched_lat: paired=18 p50=0.05ms p95=0.14ms unmatched=0 [DIAG: sleeping receiver]
[t=0.400s] pid=12345 (start=984210) cpu=49.8% rss=5120KiB vol_csw=+1 invol_csw=+41
  tcp(9000): recv_q=163840B send_q=32768B
  sched_lat: paired=22 p50=4.20ms p95=11.50ms unmatched=0 [DIAG: runnable / CPU-contended]
```

**Expected behavior:**
- In an interval showing both growing `Recv-Q` and high wake-to-run delays, displays both signals aligned by timestamp and distinguishes a **sleeping** receiver (low wakeup latency, low CPU/involuntary switches) from a **CPU-contended** receiver (high wakeup latency, rising involuntary context switches).
- When scheduler trace events are absent or dropped, marks latency explicitly as `MISSING` / `INCOMPLETE` and notes when missing evidence prevents distinguishing sleep from contention.
- **Boundary check:** run a delayed-receive experiment once with a sleeping receiver and once with CPU contention; verify that sorting a saved two-CPU trace with your Ex 4 merge sort vs merging two sorted per-CPU streams produces identical paired-event counts and histograms.

**Requirements:**
1. **Compatible clocks & explicit gaps:** join observations only on compatible timestamps and `(pid/tid, starttime)` identities; explicitly display missing counters, dropped trace spans, and unmatched wakeups rather than substituting `0`.
2. **Trace ordering verification:** prepare saved multi-CPU traces with your Ex 4 stable sort and verify identical paired-event counts against a 2-way stable merge of per-CPU streams.
3. **Optional NAPI extension:** if you implemented Ex 5/Ex 6, allow replaying simulated NAPI bursts or `irqview` summaries alongside measured intervals, explicitly tagging simulated vs measured lines.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering `/proc/<pid>/stat` parsing with tricky command names, PID-reuse detection, TCP queue sampling, scheduler histogram + unmatched/dropped handling, Ex 4 sorting stability & stress cases, and the sleep-vs-contention correlation test.

**Scope:** Single Linux machine/guest, ordinary `procfs` counters (no root required for core procfs/socket sampling; saved traces supported for scheduler/NAPI analysis).

**Sources:** *Systems Performance* §§2.5.9, 2.10.4, 4.3.1, 5.4.1–5.4.2, 10.3.6, 10.6.1, 14.4.3 · Linux Kernel Docs (`filesystems/proc.html`, `accounting/psi.html`, `trace/ftrace.html`) · `man 8 ss`
