# F-6 · Virtual Memory and Page Replacement Simulator

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Explore how the CPU and OS translate virtual addresses into physical frames, cache translations in a TLB, handle page faults and copy-on-write on Linux, index virtual memory regions, and evict pages under FIFO and Clock replacement policies.

- **Platform:** Linux (`x86_64`), C17 and POSIX
- **Default flags:** `-std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined -fno-omit-frame-pointer` for sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · CPU loads](#ex-1--trace-cpu-loads-and-memory-access-patterns) · [Ex 2 · Page tables](#ex-2--implement-two-level-page-table-translation) · [Ex 3 · TLB](#ex-3--cache-address-translations-in-a-simulated-tlb) · [Ex 4 · CoW & faults](#ex-4--measure-page-faults-and-copy-on-write-after-fork) · [Ex 5 · FIFO & Clock](#ex-5--compare-fifo-and-clock-page-replacement) · [Ex 6 · VM regions](#ex-6--implement-virtual-memory-range-lookup-and-updates) · [Ex 7 · RB-tree *(opt)*](#ex-7--index-virtual-memory-regions-with-a-red-black-tree-optional) · [Final Project · `vmsim`](#final-project--simulate-address-translation-page-faults-and-eviction)

---

## Ex 1 · Trace CPU loads and memory access patterns

**Create:** `trace_loads.c`

**Goal:** Build a small offset-trace reader that sums the unsigned bytes at each valid offset into a fixed byte array, rejecting out-of-range offsets before indexing. Write a second version using two independent partial accumulators, inspect both loops in `gdb` disassembly (`-O0` vs `-O2`), and record one iteration in terms of registers, memory loads, and branch guards.

**Example:**
With array bytes `{2, 5, 8}`:
- Offsets `2 0 2` → sum `18` (`8 + 2 + 8`)
- Offset `3` → out-of-range error (exits non-zero without indexing)

**Expected behavior:**
- Single-accumulator and dual-accumulator loops produce identical sums on all valid traces and reject invalid offsets identically.
- Disassembly at `-O2` shows the two independent accumulators breaking the loop-carried data dependency compared to a single accumulator.

**Requirements & edge cases to think about:**
- Use a wide unsigned accumulator (`uint64_t`) so large traces never overflow.
- Check bounds (`offset < array_len`) strictly before reading memory.
- Also classify accesses against an assumed 64-byte cache line (sequential vs strided vs repeated offsets) to see spatial and temporal locality.

**Scope:** Single process, small inputs, debugger disassembly inspection (`gdb` `disassemble` / `stepi`). No hand-written assembly required.

**Sources:** *CS:APP* §§3.4, 4.4, 5.7.1, 5.9.1, 5.11.2, 6.2–6.4 · *OSTEP* Ch. 18 · *GDB* manual

---

## Ex 2 · Implement two-level page table translation

**Create:** `pagetable.c`

**Goal:** Implement a simulated 32-bit **two-level page table** (10-bit top index, 10-bit second-level index, 12-bit offset for 4 KiB pages) that allocates leaf tables lazily on first mapping and translates virtual addresses with read/write permission checks.

**Expected behavior:**
- Virtual address `0x1003` splits into `(dir=0, tbl=1, off=0x003)`. If page `1` maps to frame `5` (read-only), its 32-bit leaf entry is `0x00005001` (`(5 << 12) | PRESENT`), a read translates to physical address `0x5003`, and a write reports a **protection fault**.
- Mapping pages `0` and `1` allocates **1** leaf table; mapping pages `0` and `1024` allocates **2** leaf tables.

**Requirements & edge cases to think about:**
- Encode each 32-bit PTE explicitly using unsigned bitmasks and shifts: frame number in bits `31..12`, `PRESENT` in bit `0`, `WRITABLE` in bit `1`, remaining bits `0` (avoid compiler-dependent C bit fields).
- Use `_Static_assert` to verify at compile time that masks don't overlap and index/offset bit widths sum to `32`.
- Reject frame numbers that exceed 20 bits before shifting.
- Distinguish **unmapped / not-present** faults from **permission** faults, and free all allocated leaf tables cleanly on destroy.

**Scope:** Simulated 32-bit addresses (`10 + 10 + 12`), lazy leaf-table allocation, read/write permissions.

**Sources:** *CS:APP* §§9.5, 9.6.3–9.6.4 · *TLPI* §§6.4, 50.1 · *xv6* §3.1 · *OSTEP* Chs. 18, 20 · *Beej's Guide to C* §§20.8, 24.1–24.2, 37.3–37.4

---

## Ex 3 · Cache address translations in a simulated TLB

**Create:** `tlb.c`

**Goal:** Add a **4-entry TLB** in front of your two-level page table that caches recent virtual-page-to-frame mappings (including permissions), supports single-page invalidation and full flush, and reports for every lookup whether it was a **TLB hit**, a **TLB miss (page-table walk)**, or a **fault**.

**Expected behavior:**
- Reading two different byte offsets on page `1` causes a TLB miss on the first lookup and a **TLB hit** on the second.
- Remapping or changing permissions on page `1` invalidates its stale TLB entry so subsequent accesses never observe the old frame or stale write permission.
- Accessing a 5th distinct page evicts one cached entry (verify TLB reach: 4 entries × 4 KiB = 16 KiB).

**Requirements & edge cases to think about:**
- Key the TLB by virtual page number (VPN), never by full byte address (the 12-bit offset passes through untouched).
- Enforce write permission checks on **TLB hits** as well as page-table walks!
- Compare hit rates on sequential byte accesses within a page vs page-strided accesses across 5+ pages.

**Scope:** Single address space, fixed 4-entry TLB with explicit invalidation on remap/unmap.

**Sources:** *OSTEP* §§19.1–19.2, 19.5–19.6 · *CS:APP* §9.6.2 · *xv6* §3.2 · Linux Kernel Docs (`mm/page_tables.html`, `core-api/cachetlb.html`)

---

## Ex 4 · Measure page faults and copy-on-write after `fork`

**Create:** `cow_faults.c`

**Goal:** Run a real Linux experiment using `mmap`, `fork`, two synchronization pipes, and `getrusage` to observe demand paging and **copy-on-write (CoW)** across private (`MAP_PRIVATE`) and shared (`MAP_SHARED`) anonymous mappings.
- Map 4 system pages, initialize one byte per page to `'a'`, `'b'`, `'c'`, `'d'`, `fork`, and synchronize via two pipes while the child uppercases pages `0` and `2` (`'A'`, `'b'`, `'C'`, `'d'`) and both processes inspect their values, virtual addresses, and `/proc/<pid>/smaps` (or `maps`) plus `getrusage` minor/major fault counts.

**Expected behavior:**
- In the `MAP_PRIVATE` run: child sees `AbCd` while parent still sees `abcd` at the **same virtual addresses**, and minor page faults increase as the child triggers CoW writes.
- In the `MAP_SHARED` run: after synchronization (and after child exit), the parent also sees `AbCd`.

**Requirements & edge cases to think about:**
- Query the actual host page size via `sysconf(_SC_PAGESIZE)` instead of hardcoding `4096`.
- Create both pipes before `fork` and close unused pipe ends in each process so the handshake never deadlocks.
- Check `mmap == MAP_FAILED` (not `NULL`), reap the child with `waitpid`, and `munmap` cleanly.
- Remember minor fault counts from `getrusage(RUSAGE_SELF, ...)` can include incidental process activity — compare deltas before and after touching pages.

**Scope:** Linux `MAP_PRIVATE | MAP_ANONYMOUS` vs `MAP_SHARED | MAP_ANONYMOUS` over 4 pages with pipe-synchronized inspection.

**Sources:** *TLPI* §§7.1.1–7.1.3, 24.2.2, 36.1, 49.2–49.4, 49.7 · *CS:APP* §9.3.4 · *xv6* §§5.1, 5.3 · *OSTEP* §18.1 · `man 2 mmap` · `man 2 getrusage` · `man 3 sysconf` · `man 5 proc_pid_smaps`

---

## Ex 5 · Compare FIFO and Clock page replacement

**Create:** `replace.c`

**Goal:** Build a 3-frame page-replacement simulator supporting **FIFO** and **Clock (second-chance)** behind a common policy callback interface (vtable + per-run state pointer), replaying the same page trace through both policies without branching on the policy name inside the simulation loop.

**Example:**
```console
$ printf '1 2 3 4 2 5\n' | ./build/replace
```
- **FIFO:** `4` evicts `1`; `2` hits; `5` evicts `2`.
- **Clock:** `4` evicts `1`; `2` hits (sets reference bit); `5` gives `2` a second chance (clears its bit) and evicts `3`.

**Expected behavior:**
- Both policies fill empty frames `0, 1, 2` in order before evicting.
- On `1 2 3 4 2 5`, FIFO evicts `1` then `2`, while Clock evicts `1` then `3`.
- Replaying a second trace uses fresh policy state so reference bits / queue indices never leak across runs.

**Requirements & edge cases to think about:**
- For Clock: start the clock hand at frame `0`, mark `ref = 1` on every load and hit, scan circularly clearing `ref = 1 → 0`, replace the first frame with `ref == 0`, and advance the hand past the replaced frame.
- For FIFO: hits must **not** refresh arrival order.
- Keep policy state separate from frame-to-page mapping so both policies share one clean interface.

**Scope:** Page numbers and read accesses only; 3 frames (or configurable frame count).

**Sources:** *OSTEP* §§22.3, 22.8 · *Beej's Guide to C* §23.7

---

## Ex 6 · Implement virtual memory range lookup and updates

**Create:** `regions.c`

**Goal:** Build `regions`, a virtual-memory area (VMA) manager supporting `map [start, end)`, `unmap [start, end)`, `lookup(addr)`, and `dump` over half-open, page-aligned, non-overlapping address ranges stored in a sorted array with binary search.
- Implement **both** iterative and recursive predecessor binary search, compare them across edge cases, and record the maximum call depth on a sorted table of 1,024 ranges.

**Expected behavior:**
- Mapping `[0x1000, 0x4000)` and unmapping `[0x2000, 0x3000)` splits it into `[0x1000, 0x2000)` and `[0x3000, 0x4000)`.
- `lookup(0x2000)` fails (unmapped gap), `lookup(0x3000)` succeeds, and `dump` prints both surviving ranges in sorted order.
- Attempting to map a range overlapping any existing region is rejected without altering the table.

**Requirements & edge cases to think about:**
- Validate page alignment and `start < end` on every `map` / `unmap`.
- Handle all 4 `unmap` overlap shapes: full removal, trimming the left prefix, trimming the right suffix, and splitting one region into two (plus unmapping across multiple regions or a gap!).
- Predecessor search finds the last region with `region.start <= addr`, then checks `addr < region.end` — finding a predecessor alone does not prove containment!
- Test iterative and recursive binary search identically on: empty table, single range, gap before/between/after ranges, first byte (`start`), last byte (`end - 1`), and exclusive `end`.

**Scope:** Page-aligned simulated addresses; sorted dynamic array with binary search; no physical memory allocation.

**Sources:** *ODS* §§2.1, 6.2 · *CS:APP* §3.7.6 · Linux Kernel Docs (`core-api/maple_tree.html`)

---

## Ex 7 · Index virtual memory regions with a red-black tree *(optional)*

**Create:** `region_tree.c`

**Goal:** Build `region_tree` indexing disjoint VM regions by starting page number — first as a plain binary search tree (BST), then upgraded to a **red-black tree** (insert + predecessor lookup). Replay both sorted and shuffled region inputs, compare heights of the plain BST vs red-black tree, and cross-check every predecessor lookup against Ex 6's sorted array.

**Expected behavior:**
- Inserting regions starting at pages `10`, `20`, `30` (length 4 pages each) in sorted order produces height `3` in the unbalanced BST and height `2` in the red-black tree.
- Page `23` resolves to region `[20, 24)` while page `24` is a gap; overlapping insertions are rejected without mutating the tree.

**Requirements & edge cases to think about:**
- Write an invariant verifier run after every insertion checking: BST key order, black root, no red node with a red child, and equal black-height along every root-to-leaf path.
- Verify inorder traversal matches Ex 6's sorted array identically.
- Free every node cleanly at shutdown with zero leaks under ASan/UBSan.

**Scope:** Insert and predecessor lookup only (no deletion required); small integer page numbers.

**Sources:** *ODS* §§6.2, 9.1–9.2 · Linux Kernel Docs (`core-api/rbtree.html`)

---

## Final Project · Simulate address translation, page faults and eviction

**Work in:** `vmsim/`

**Goal:** Combine your VM regions (Ex 6), two-level page table (Ex 2), TLB (Ex 3), and FIFO/Clock replacement policies (Ex 5) into **`build/vmsim`** — a demand-paged virtual memory simulator with a simulated physical frame pool and backing-store array (disk), replaying read/write traces and reporting TLB misses, page faults, evictions, and dirty writebacks for each policy.

**Expected behavior:**
- Map pages `1`–`3` (writable) and leave page `4` unmapped: accessing page `4` fails cleanly **without** evicting any frame.
- With only **2 physical frames**: write `42` to page `1`, read pages `2` and `3` (forcing page `1` to be evicted and written back to backing store), then read page `1` again — the reload returns `42`!
- Writing to a mapped read-only page reports a protection fault and leaves stored bytes unchanged.

**Requirements:**
1. **Strict access pipeline:** validate region mapping & permissions first → check TLB → walk two-level page table → demand-page from backing store on valid non-resident page (evicting a victim via the active policy when frames are full).
2. **Dirty tracking & writeback:** track dirty bits on writes; flush dirty victims to the backing-store array before reusing their frame, while clean victims can be dropped directly.
3. **TLB consistency on eviction & remap:** invalidate the evicted page's TLB entry (and clear its PTE `PRESENT` bit) before assigning the physical frame to a new page so stale translations can never leak old data.
4. **Build & tests:** `Makefile` with separate modules, sanitizer build, and `make test` comparing FIFO vs Clock on the same trace, testing unmapped rejection, read-only protection faults, dirty eviction + reload recovery, and zero leaks under ASan/UBSan.

**Scope:** Single simulated process with an in-memory backing array acting as disk.

**Sources:** *CS:APP* §§9.6.2–9.6.4 · *OSTEP* §§19.5, 21.2–21.5, 22.3, 22.8–22.9 · *xv6* §§3.2, 5.4 · Linux Kernel Docs (`core-api/cachetlb.html`)
