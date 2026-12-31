# F-9 · Parallel File Search Engine in C++

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a multi-threaded C++20 parallel file search engine (`pfind`) from the ground up — starting with C++ containers, streams, and templated circular queues, then comparing mutexes, atomics, false sharing, and condition-variable bounded queues before combining them into a clean worker pool with graceful shutdown and throughput reporting.

- **Platform:** Linux (`x86_64`), C++20 (`g++`) and POSIX threads (`-pthread`)
- **Default flags:** `g++ -std=c++20 -Wall -Wextra -Werror -g -O0 -pthread` (add `-fsanitize=address,undefined` or `-fsanitize=thread` in separate sanitizer builds — note ASan and TSan cannot be combined in one binary)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Reverse lines](#ex-1--reverse-input-lines-with-stdstring-and-stdvector) · [Ex 2 · File search](#ex-2--search-a-text-file-with-c-streams-and-predicates) · [Ex 3 · Circular queue](#ex-3--implement-a-fixed-capacity-circular-queue-with-c-templates) · [Ex 4 · Mutexes & atomics](#ex-4--compare-mutexes-and-atomic-counters-across-threads) · [Ex 5 · Bounded work queue](#ex-5--synchronize-a-bounded-work-queue-with-condition-variables) · [Ex 6 · RW locks *(opt)*](#ex-6--compare-mutexes-and-reader-writer-locks-on-a-shared-index-optional) · [Ex 7 · Atomic SPSC ring *(opt)*](#ex-7--implement-a-single-producer-single-consumer-ring-with-atomics-optional) · [Ex 8 · Edit distance *(opt)*](#ex-8--find-approximate-word-matches-with-edit-distance-optional) · [Ex 9 · Lock-free MPMC *(opt)*](#ex-9--compare-mutex-and-lock-free-multi-producer-queues-optional) · [Final Project · `pfind`](#final-project--search-files-in-parallel-with-a-worker-pool-and-bounded-queues)

---

## Ex 1 · Reverse input lines with `std::string` and `std::vector`

**Create:** `lines.cpp`

**Goal:** Write `lines` in C++20. Read all lines from `std::cin` using `std::getline` into a `std::vector<std::string>`, then print each line with its original 1-based line number in reverse order.

**Example:**
```console
$ printf 'oak\nelm\n' | ./build/lines
2 elm
1 oak
```

**Expected behavior:**
- Prints lines from last to first with their original 1-based line numbers.
- Empty input prints nothing and exits `0`; empty lines (`\n`) still receive line numbers.

**Requirements & edge cases to think about:**
- Pass lines to any helper function by `const std::string&` (avoid unnecessary copies).
- Handle empty input, blank lines, and a final line without a trailing newline cleanly.
- Distinguish `reserve` (capacity) from `size` (live elements).

**Scope:** Single C++20 file, single-threaded, standard library containers only.

**Sources:** *A Tour of C++* §§1.2, 1.5, 1.7, 3.2, 10.2, 11.3–11.4 · cppreference (`std::vector`, `std::getline`)

---

## Ex 2 · Search a text file with C++ streams and predicates

**Create:** `findone.cpp`

**Goal:** Write `findone` (`./build/findone <needle> <file>`). Wrap a text file stream (e.g., `std::ifstream`, or a small RAII `mmap` wrapper such as `MappedFile` from F-8) in a small RAII reader class, and print the 1-based line numbers of every line satisfying a caller-supplied match predicate (lambda or function).

**Example:**
```console
$ printf 'oak\nelm\noak tree\n' > trees.txt
$ ./build/findone oak trees.txt
1
3
```

**Expected behavior:**
- Given `oak`, `elm`, and `oak tree` on separate lines, searching for `oak` prints `1` and `3`.
- Missing or unreadable files report an error on `std::cerr` and exit non-zero cleanly (remember `std::ifstream` does not throw on open failure by default!).

**Requirements & edge cases to think about:**
- Pass line text to the predicate as `std::string_view` without copying, ensuring no view escapes the line's lifetime.
- Let RAII close the file automatically on normal return and error paths alike.
- Handle empty files, no matches, and missing arguments cleanly.

**Scope:** Single file, single-threaded, literal substring predicate.

**Sources:** *A Tour of C++* §§1.7, 2.3, 6.2–6.3, 10.3, 13.2–13.4, 15.2 · cppreference (`std::ifstream`, `std::string_view`, lambdas)

---

## Ex 3 · Implement a fixed-capacity circular queue with C++ templates

**Create:** `ring_queue.cpp`

**Goal:** Implement a templated fixed-capacity FIFO circular queue (`RingQueue<T>`) supporting both copyable types (like `int`) and **move-only** types (like `std::unique_ptr<int>` or a move-only message struct), destroying removed elements promptly rather than leaving stale objects in unused slots.

**Expected behavior:**
- With capacity `3`: push `A`, `B`, `C` (4th push fails cleanly), pop `A`, push `D` (wrapping around index `0`), then pop `B`, `C`, `D` in FIFO order.
- Works identically with a move-only element type whose destructor count verifies every popped element is destroyed before its slot is reused.

**Requirements & edge cases to think about:**
- Use `std::optional<T>` (in a fixed `std::vector<std::optional<T>>`) so empty slots don't require `T` to be default-constructible, and `reset()` slots immediately on pop!
- Maintain `head`, `tail`, and `count` (or reserved-slot math) cleanly so empty (`count == 0`) and full (`count == cap`) are unambiguous.
- Test repeated wraparounds, capacity `1`, pop on empty, and push on full under ASan/UBSan.

**Scope:** Single-threaded, templated fixed-capacity circular queue; no dynamic resizing.

**Sources:** *A Tour of C++* §§6.2, 7.2, 12.2, 15.4, 16.6 · *ODS* §2.3 · cppreference (`std::optional`, move constructors)

---

## Ex 4 · Compare mutexes and atomic counters across threads

**Create:** `counters.cpp`, `c_atomics.c`

**Goal:** Spawn multiple worker threads incrementing an event counter and compare four approaches in C++20: (1) a shared counter guarded by `std::mutex`, (2) a shared `std::atomic<uint64_t>` counter, (3) per-thread local counters packed adjacently in an array (experiencing **false sharing**), and (4) per-thread counters padded to separate cache lines (`alignas(64)`) combined after joining. Also write a small C17 companion (`c_atomics.c`) using `pthread_create`/`pthread_join`, `<stdatomic.h>` (`_Atomic`), and `_Thread_local` to inspect shared vs stack vs thread-local addresses and compare sequentially consistent vs relaxed increments.

**Expected behavior:**
- 4 threads × 1,000,000 increments always yield `4,000,000` in every synchronized version (and report timings for each).
- Building a separate **ThreadSanitizer** binary (`-fsanitize=thread -g`) flags an intentionally unsynchronized version as a data race while reporting zero races on all synchronized versions.

**Requirements & edge cases to think about:**
- Time only the synchronized versions with `std::chrono::steady_clock` under `-O2` so false sharing and lock contention are measurable.
- Never combine `-fsanitize=address` and `-fsanitize=thread` in the same binary (build a dedicated TSan target!).
- Build `c_atomics.c` with `gcc -std=c17 -Wall -Wextra -Werror -pthread` (add `-D_GNU_SOURCE` if calling `gettid()`) and inspect `/proc/self/task` to see Linux threads sharing one PID/address space while having distinct thread IDs and stacks.

**Scope:** Multi-threaded counter benchmarks in C++20 + small C17 `pthreads`/`<stdatomic.h>` companion + TSan verification.

**Sources:** *C++ Concurrency in Action* §§5.3.2–5.3.3, 8.2.2–8.2.3 · *OSTEP* §§28.14–28.15 · *CS:APP* §§6.4, 6.4.5 · *TLPI* §29.1 · *LKD* Ch. 3 · *Beej's Guide to C* §§40.2–40.5, 40.13.6 · `man 2 futex` · `man 7 pthreads`

---

## Ex 5 · Synchronize a bounded work queue with condition variables

**Create:** `work_queue.cpp`

**Goal:** Build a thread-safe bounded multi-producer, multi-consumer queue (`BoundedQueue<T>`) backed by your circular queue, a `std::mutex`, and two `std::condition_variable`s (`not_full`, `not_empty`), supporting blocking `push`, blocking `pop`, and a graceful **`close()`** that wakes all waiting threads, rejects further pushes, and lets already-accepted items drain cleanly.

**Expected behavior:**
- Closing the queue while tickets `4` and `5` are still waiting rejects any new `push` (returning `false`), delivers `4` and `5` each **exactly once**, and wakes every waiting consumer so all worker threads exit cleanly without hanging.
- Works cleanly even with **capacity `1`** and multiple producers + multiple consumers under ThreadSanitizer!

**Requirements & edge cases to think about:**
- Always wait with a **predicate lambda** (`cv.wait(lock, [&]{ ... })`) — never a bare `if` — to handle spurious wakeups and competing consumers.
- Notify both `not_empty` and `not_full` with `notify_all()` on `close()` so blocked producers *and* blocked consumers wake up immediately.
- Test a **1-slot queue** with a producer blocked on full when `close()` is called, plus joining every thread cleanly (`std::jthread` or explicit `join()`).

**Scope:** Single mutex + two condition variables + graceful close/drain; test under both normal runs and `-fsanitize=thread`.

**Sources:** *C++ Concurrency in Action* §§2.1.2, 3.2.4–3.2.6, 4.1.1 · *OSTEP* §§30.2, 32 · *A Tour of C++* §18.2 · cppreference (`std::unique_lock`, `std::condition_variable`, `std::jthread`)

---

## Ex 6 · Compare mutexes and reader-writer locks on a shared index *(optional)*

**Create:** `rwlock_bench.cpp`

**Goal:** Build a small shared filename→`(count, version)` index updated atomically as a pair, and benchmark `std::mutex` vs `std::shared_mutex` under four readers and one writer across both read-heavy (e.g., 95% reads) and balanced (50/50) workloads.

**Expected behavior:**
- Readers **never** observe a torn pair (new version paired with old count, or vice versa).
- Reports total operations and writer wait time for both lock types under both workloads, cleanly under ThreadSanitizer.

**Requirements & edge cases to think about:**
- Return entries by value (copy) while holding the lock so callers never hold references into shared storage after unlocking.
- Observe how `std::shared_mutex` can either help on long read-heavy critical sections or suffer writer starvation / overhead on tiny ones.

**Scope:** Fixed thread counts (4 readers, 1 writer), two workload ratios, `std::mutex` vs `std::shared_mutex`.

**Sources:** *A Tour of C++* §18.3 · cppreference (`std::shared_mutex`) · `man 3p pthread_rwlock_rdlock`

---

## Ex 7 · Implement a single-producer, single-consumer ring with atomics *(optional)*

**Create:** `spsc_ring.c`, `spsc_ring.cpp`

**Goal:** Implement a lock-free **single-producer, single-consumer (SPSC)** fixed-capacity ring buffer using acquire/release atomic indices (first with integers in C17 `<stdatomic.h>`, then as a C++20 template) — reserving one slot to distinguish full from empty and padding producer/consumer indices onto separate cache lines.

**Expected behavior:**
- Pausing the consumer until the ring fills, then resuming, delivers every sequential number in exact order with zero loss or corruption.
- Pausing the producer between writing a slot and releasing the write index proves the consumer never observes half-written data (clean under ThreadSanitizer!).

**Requirements & edge cases to think about:**
- Producer writes payload → `store(next_head, memory_order_release)`; consumer `load(memory_order_acquire)` on head → reads payload → `store(next_tail, memory_order_release)`; producer `load(memory_order_acquire)` on tail before overwriting a reused slot.
- Never reuse a slot before acquiring the consumer's updated tail, and test repeated wraparounds on a 2-slot (1-usable-item) ring.
- Build `spsc_ring.c` with `gcc -std=c17 -Wall -Wextra -Werror -pthread` and `spsc_ring.cpp` with `g++ -std=c++20` (both also clean under `-fsanitize=thread`).

**Scope:** Strictly 1 producer thread and 1 consumer thread; separate C17 and C++20 implementations.

**Sources:** *C++ Concurrency in Action* §§5.2.1, 5.3.2–5.3.3, 7.1.2, 7.2.6, 8.2.3 · *Beej's Guide to C* §§40.4, 40.13.2–40.13.3 · cppreference (`std::memory_order`)

---

## Ex 8 · Find approximate word matches with edit distance *(optional)*

**Create:** `near.cpp`

**Goal:** Write `near` (`./build/near <query> <max_dist> <file>`) to find every whitespace-separated word in `<file>` within Levenshtein edit distance `<= max_dist` of `<query>`, printing `<word> <distance>`. Implement the full DP table first, then compare with a 2-row space-optimized version.

**Example:**
```console
$ printf 'cat cart cut dog\n' > words.txt
$ ./build/near cat 1 words.txt
cat 0
cart 1
cut 1
```

**Expected behavior:**
- `cat` with limit `1` on `cat cart cut dog` reports `cat 0`, `cart 1`, `cut 1`.
- Distance between `""` and `cat` is `3`; limit `0` matches exact words only.

**Requirements & edge cases to think about:**
- Bound ASCII word length (e.g., 64 bytes) cleanly, verify both full-table and 2-row versions agree on every input, and handle invalid arguments/missing files cleanly.

**Scope:** Single-threaded ASCII edit distance (insert, delete, substitute = cost 1).

**Sources:** *Algorithms (Erickson)* Ch. 3 (Edit Distance)

---

## Ex 9 · Compare mutex and lock-free multi-producer queues *(optional)*

**Create:** `mpmc_bench.cpp`

**Goal:** Stress-test 2 producers (each pushing 1,000 distinct integer IDs) and 2 consumers through both your `BoundedQueue<int>` (Ex 5) and a fixed-capacity `boost::lockfree::queue<int>` (capacity `8`), verifying every ID `0..1999` arrives **exactly once** and reporting retry counts and `is_lock_free()`.

**Expected behavior:**
- Both queues deliver all `2,000` distinct IDs with zero duplicates and zero drops even at capacity `8`.
- Consumers wait/retry through temporary emptiness without losing later items, and exit cleanly once producers join and the queue drains.

**Requirements & edge cases to think about:**
- Track seen IDs in a per-consumer vector and merge/verify the complete set `{0..1999}` after joining — matching totals alone cannot detect duplicates paired with drops!
- Configure Boost's queue with `boost::lockfree::capacity<8>` (or `boost::lockfree::fixed_sized<true>`) so it genuinely rejects pushes when full rather than dynamically allocating nodes.
- Note `libboost-dev` (`sudo apt install libboost-dev`) provides header-only `boost/lockfree/queue.hpp` on Ubuntu.

**Scope:** Integer IDs, 2 producers + 2 consumers, capacity `8`, retry/lock-free reporting.

**Sources:** *C++ Concurrency in Action* §§7.1.2, 7.2.6 · Boost.Lockfree documentation

---

## Final Project · Search files in parallel with a worker pool and bounded queues

**Work in:** `pfind/`

**Goal:** Build **`build/pfind`** (`./build/pfind [--workers N] <needle> <file...>`), a parallel literal-text file search engine using a bounded work queue of filenames, a fixed pool of worker threads, and a bounded results queue drained by a single reporter thread. Print `<path>:<line_num>: <line>` for each match, report failed file opens separately on `stderr`, and print a consistent summary (total matches, files searched, elapsed time, and throughput in bytes/sec).

**Example:**
```console
$ ./build/pfind --workers 4 oak a.txt missing.txt
a.txt:1: oak
a.txt:3: oak tree
error: cannot open missing.txt
summary: matches=2 files=1 elapsed=0.4ms throughput=32500B/s
```

**Expected behavior:**
- If `a.txt` has 2 matches and `b.txt` cannot be opened, reports both matches, prints an error for `b.txt` on `stderr`, and totals `2`.
- Running with `1`, `2`, and `4` workers produces the exact same sorted set of matches and identical total count (including duplicate matching lines).
- Shutdown never deadlocks even with a **1-slot** work queue and a **1-slot** results queue under slow reporting!

**Requirements:**
1. **Owned queued messages:** enqueue owned strings/records (`std::string`, path + line number + text) — never borrowed views into a worker's reusable line buffer.
2. **Deadlock-free shutdown order:** close the work queue after submitting all files → join all workers → **then** close the results queue → join the reporter thread (joining workers *after* closing results early, or joining reporter *before* workers finish, causes deadlocks or dropped matches!).
3. **Bounded memory under slow reporting:** because both queues are bounded, memory stays bounded even if the reporter pauses briefly.
4. **Build & tests:** `Makefile` with normal (`-O2`), ASan/UBSan, and **ThreadSanitizer (`-fsanitize=thread`)** builds, plus `make test` comparing 1 vs 2 vs 4 workers against serial results, testing missing files, duplicate lines, and 1-slot bounded queues with zero races or leaks.

**Scope:** Literal text search over regular files, bounded mutex+CV queues (optionally swap in per-worker SPSC rings from Ex 7 or edit-distance matching from Ex 8).

**Sources:** *C++ Concurrency in Action* §§2.1.2, 2.2, 4.1.1–4.1.2, 5.2.5, 5.3.6, 6.2.2 · *A Tour of C++* §6.2 · *Systems Performance* §§12.3.5, 12.3.9 · cppreference (`std::chrono::steady_clock`, `std::jthread`)
