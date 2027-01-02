# OS-2 · Process Monitoring and Scheduling in xv6

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Modify **xv6-riscv** running under QEMU to instrument kernel execution, add new system calls and read-only user memory mappings, implement weighted CPU scheduling, trace pipe sleep/wakeup transitions, and monitor process dispatches and sleeps end to end in `pwatch`.

- **Platform:** Linux (`x86_64`) host running `qemu-system-riscv64` with `xv6-riscv` (`make CPUS=1 qemu`)
- **Toolchain (Ubuntu/Debian):** `sudo apt install qemu-system-misc gcc-riscv64-linux-gnu gdb-multiarch` (keep a clean upstream `xv6-riscv` clone or branch for diffs/patches)
- **Workspace convention:** store patches, notes, and any host-side helper tools (Ex 6) under `solutions/os-and-kernels/02-xv6-monitor/`

**Exercises:** [Ex 1 · xv6 boot trace](#ex-1--trace-xv6-boot-and-shell-startup-in-qemu) · [Ex 2 · Syscall counter](#ex-2--add-a-per-process-system-call-counter-to-xv6) · [Ex 3 · Read-only PID page](#ex-3--map-a-read-only-process-id-page-into-xv6-user-space) · [Ex 4 · Weighted scheduler](#ex-4--implement-weighted-cpu-scheduling-in-xv6) · [Ex 5 · Pipe sleep & wakeup](#ex-5--trace-pipe-blocking-and-wakeups-in-xv6) · [Ex 6 · Namespaces & cgroups *(opt)*](#ex-6--inspect-linux-namespaces-and-cgroup-resource-limits-optional) · [Final Project · `pwatch`](#final-project--monitor-process-dispatches-and-sleeps-under-two-xv6-schedulers)

---

## Ex 1 · Trace xv6 boot and shell startup in QEMU

**Work in:** `xv6-riscv` patch / `ex1-boot.patch`

**Goal:** Build and boot `xv6-riscv` in QEMU with a single virtual CPU (`make CPUS=1 qemu`), save an unmodified baseline boot log, and add minimal trace `printf`s showing: (1) supervisor-mode kernel entry (`main()`), (2) memory/trap/scheduler initialization milestones, (3) creation of the first user process (`userinit()`), and (4) `init` launching the interactive shell (`sh`) prompt.

**Example:**
```console
$ make CPUS=1 qemu
xv6 kernel is booting
[boot] hart 0 entered main()
[boot] kinit/kvminit/trapinit complete
[boot] userinit() created pid=1 (initcode)
init: starting sh
$
```

**Expected behavior:**
- Console cleanly logs CPU startup, kernel subsystem init, first user process creation, and finally reaches the working `$ ` shell prompt (exit QEMU with `Ctrl-a x`).
- Diffing against your clean baseline shows only the targeted instrumentation lines with zero boot regressions.

**Requirements & edge cases to think about:**
- Trace the privilege transition from M-mode (`kernel/start.c`) into S-mode (`kernel/main.c`) and understand why `consoleinit()` must run before your first `printf` works!
- Keep `CPUS=1` so boot output and subsequent scheduler experiments are deterministic without multi-hart interleaving.

**Scope:** Single-CPU `xv6-riscv` boot tracing in QEMU; keep a clean upstream reference branch/copy.

**Sources:** *xv6* §§2.2, 2.6, 4.1 · MIT 6.1810 (`xv6-riscv`: `kernel/start.c`, `kernel/main.c`)

---

## Ex 2 · Add a per-process system call counter to xv6

**Work in:** `xv6-riscv` patch + `user/syscount.c`

**Goal:** Add a per-process system call counter to `struct proc` and expose a new system call (`int getsyscalls(void)`) wired end to end through `kernel/syscall.h`, `user/user.h`, `user/usys.pl`, `kernel/syscall.c`, and `kernel/sysproc.c`. Write an xv6 user program `syscount` that reads the counter before and after a single `getpid()` call (excluding the query syscall itself!), compares parent vs child counts immediately after `fork()`, and confirms invalid syscall numbers still hit the kernel's unknown-syscall path.

**Example:**
```console
$ syscount
before=1 after_getpid=2 (delta=1, query excluded)
parent_count=4 child_first_count=0 (fresh child counter)
unknown_syscall(-1): OK
```

**Expected behavior:**
- Two `getsyscalls()` calls bracketing a single `getpid()` differ by **exactly `1`** (the `getsyscalls()` query itself is excluded from the count).
- A newly `fork()`-ed child starts with a counter of **`0`** (and reused `struct proc` slots always reset to `0`).
- Passing an unused/out-of-bounds syscall number hits the kernel's unknown-syscall error path cleanly without panicking.

**Requirements & edge cases to think about:**
- Initialize `p->syscalls = 0` inside `allocproc()` (not just once at boot!) so both `fork()` children and recycled process slots start at `0`.
- Capture counts into local variables **before** calling `printf()`, because `printf()` issues `write()` syscalls that would inflate the count!
- Wire the designated initializer `[SYS_getsyscalls] sys_getsyscalls` cleanly in `syscalls[]` and verify bounds checks (`num > 0 && num < NELEM(syscalls) && syscalls[num]`).

**Scope:** Single integer counter per `struct proc`, initialized to `0` on allocation/fork; query syscall excluded from count.

**Sources:** *xv6* §§2.5, 4.1–4.4, 9.4 · *Beej's Guide to C* §§6.3, 23.7 (`xv6-riscv`: `user/usys.pl`, `kernel/syscall.c`, `kernel/trap.c`, `kernel/proc.c`)

---

## Ex 3 · Map a read-only process ID page into xv6 user space

**Work in:** `xv6-riscv` patch + `user/pidpage.c`

**Goal:** Allocate one private physical page per process (`kalloc()`), store the process's immutable `pid` in it, and map it at a fixed user-space virtual address (e.g., `USYSCALL` right below `TRAPFRAME`) with **`PTE_R | PTE_U`** permissions (no `PTE_W`!). Write a user test `pidpage` that reads its PID directly from that mapped address without trapping into the kernel, verifies agreement with `getpid()` across `fork()`, and forks a disposable child that attempts to write to the page to confirm a store page fault kills only the child.

**Example:**
```console
$ pidpage
parent: page_pid=3 getpid=3 (MATCH)
child:  page_pid=4 getpid=4 (MATCH)
child write test: usertrap scause=0xf (store page fault) -> child killed, parent alive (OK)
```

**Expected behavior:**
- Parent and forked child each read their own exact `pid` from the mapped page (matching `getpid()`).
- Writing to the page inside a child triggers a RISC-V store page fault (`scause == 15` / `0xf`) that terminates the child cleanly while leaving the parent running.
- Repeatedly creating and exiting processes leaks **zero** physical pages!

**Requirements & edge cases to think about:**
- Clean up the mapped page on **every** lifecycle path: `allocproc()` failure rollback, `proc_pagetable()` failure rollback, `proc_freepagetable()` (`uvmunmap` without double-freeing!), `freeproc()` (`kfree`), and `exec()` (preserve or re-map cleanly without leaking).
- Never set `PTE_W` or `PTE_X` on the user mapping, and check how xv6 flushes TLB entries (`sfence_vma`) across address-space switches.

**Scope:** One immutable read-only per-process page holding `pid`; clean allocation, `fork`/`exec` handling, and deallocation.

**Sources:** *xv6* §§3.1–3.6, 5.1–5.3 · *OSTEP* §19.5 (`xv6-riscv`: `kernel/vm.c`, `kernel/proc.c`, `kernel/trap.c`, `kernel/riscv.h`)

---

## Ex 4 · Implement weighted CPU scheduling in xv6

**Work in:** `xv6-riscv` patch + `user/wbench.c`

**Goal:** Add a per-process scheduling weight (e.g., via `setweight(int w)` defaulting to `1`) and a weighted scheduling policy (such as stride scheduling or virtual-runtime weighted selection) in `kernel/proc.c` while keeping xv6's original round-robin scheduler selectable (e.g., via a compile-time flag or sysctl/syscall toggle). Track each process's dispatch count and run two continuously ready CPU-bound workers with weights `1` and `2`, comparing work completed and dispatch counts under both schedulers.

**Example:**
```console
$ wbench
[round-robin] pid=4(w=1): work=50200 dispatches=81 | pid=5(w=2): work=49950 dispatches=80
[weighted]    pid=4(w=1): work=33400 dispatches=54 | pid=5(w=2): work=66900 dispatches=108 (ratio=2.00x)
```

**Expected behavior:**
- Under weighted scheduling with weights `1` and `2`, the weight-`2` continuously ready worker receives roughly **twice** the CPU time and completed work of the weight-`1` worker over a long run.
- Under original round-robin, both workers receive roughly equal shares (~`1:1`).

**Requirements & edge cases to think about:**
- Respect xv6's per-process spinlock discipline (`acquire(&p->lock)` before inspecting/mutating `p->state`, holding the lock across `swtch()`, releasing after returning — never hold two process locks simultaneously in a way that can deadlock!).
- Validate weights (`w >= 1`, bounded max) so division by zero or overflow in stride/vruntime math is impossible.
- Report completed work iterations separately from dispatch counts (remember a process that blocks quickly can accumulate many short dispatches with little CPU work).

**Scope:** Single virtual CPU (`CPUS=1`), fixed positive integer weights, toggleable original vs weighted scheduler.

**Sources:** *xv6* §§4.5, 6.4, 8.2–8.4, 9.5 · *OSTEP* §§7.2, 7.6 (`xv6-riscv`: `kernel/proc.c`, `kernel/swtch.S`, `kernel/trap.c`)

---

## Ex 5 · Trace pipe blocking and wakeups in xv6

**Work in:** `xv6-riscv` patch + `user/pipetrace.c`

**Goal:** Instrument xv6's pipe implementation (`kernel/pipe.c`) and `sleep()`/`wakeup()` transitions (`kernel/proc.c`) to trace a writer filling a pipe faster than a slow reader drains it, followed by the reader closing its read end early. Log the exact transitions where the writer sleeps on a full pipe, wakes when a read frees space, and observes error/EOF when the last reader exits.

**Example:**
```console
$ pipetrace
[pipe] writer pid=4: pipe full (512/512B) -> sleep(&pi->nwrite)
[pipe] reader pid=5: read 128B -> wakeup(&pi->nwrite)
[pipe] writer pid=4: resumed, wrote remaining bytes
[pipe] reader pid=5: closed last read fd -> wakeup(&pi->nwrite)
[pipe] writer pid=4: write() returned -1 (no readers)
```

**Expected behavior:**
- Writing more than xv6's `PIPESIZE` (`512` bytes) puts the writer to sleep; a subsequent read frees buffer space and wakes the writer cleanly.
- Closing the last read descriptor wakes any sleeping writer and causes subsequent writes to fail cleanly (`-1`) instead of hanging forever.

**Requirements & edge cases to think about:**
- Trace how `sleep(chan, &pi->lock)` acquires `p->lock` *before* releasing `pi->lock` — closing the lost-wakeup race window!
- Verify descriptor reference counting across `fork()`: the pipe's read end is truly closed only when **every** process holding a duplicate of that read fd closes it.

**Scope:** Standard xv6 `512`-byte pipes under `CPUS=1`, writer exceeding `PIPESIZE`, early reader close.

**Sources:** *xv6* §§1.2–1.3, 9.2–9.3 (`xv6-riscv`: `kernel/pipe.c`, `kernel/proc.c`, `kernel/file.c`)

---

## Ex 6 · Inspect Linux namespaces and cgroup resource limits *(optional)*

**Create:** `ns_cgroup.c` (host Linux C17 tool, separate from xv6)

**Goal:** Write a small unprivileged Linux C17 reporter (`./build/ns_cgroup`) that prints its PID, effective UID/GID, namespace inode identifiers from `/proc/self/ns/*` (`readlink`), and cgroup v2 membership (`/proc/self/cgroup` plus `cpu.max` and `cpu.stat` under `/sys/fs/cgroup`), comparing a normal shell run against an isolated run (e.g., inside an unprivileged container or `unshare --user --pid --fork --mount-proc` + user cgroup slice if available).

**Example:**
```console
$ ./build/ns_cgroup
pid=18421 euid=1000
ns: pid=pid:[4026531836] mnt=mnt:[4026531841] user=user:[4026531837]
cgroup: /user.slice/... | cpu.max=max 100000 | usage_usec=4210 nr_throttled=0
```

**Expected behavior:**
- Running inside a private PID namespace reports `pid=1` (or local PID) alongside a distinct `pid:[...]` namespace ID compared to the host view of the exact same process.
- When a cgroup v2 CPU quota applies, `cpu.stat` (`usage_usec`, `nr_throttled`, `throttled_usec`) reflects throttling after a bounded CPU work burst; unavailable controllers or permissions are reported explicitly rather than crashing.

**Requirements & edge cases to think about:**
- Run strictly unprivileged without modifying host kernel configuration; check ancestor cgroup directories if the leaf `cpu.max` is `max`.

**Scope:** Read-only unprivileged Linux namespace and cgroup v2 inspection (compare saved reports if container isolation is unavailable).

**Sources:** *TLPI* §9.8, Ch. 39 · *CS:APP* §8.2 · Linux Kernel Docs (`cgroup-v2.html`) · `man 7 namespaces`, `man 7 cgroups`, `man 7 credentials`, `man 7 capabilities`, `man 2 seccomp`

---

## Final Project · Monitor process dispatches and sleeps under two xv6 schedulers

**Work in:** `pwatch/` (`xv6` patch series + `user/pwatch.c` + comparison notes)

**Goal:** Combine your read-only PID page (Ex 3), extended per-process stats syscall (Ex 2, returning coherent `dispatches` and `sleeps` counts), and toggleable round-robin vs weighted scheduler (Ex 4) to build **`pwatch`** inside `xv6-riscv`. Launch a continuously ready compute worker and a pipe reader worker, have both report `(pid, dispatches, sleeps)` over a dedicated reporting pipe (separate from the workload pipe!) to a collector process, and compare how dispatch and sleep counts shift across the two schedulers.

**Example:**
```console
$ pwatch
[round-robin]
  compute pid=4 (w=1): dispatches=62 sleeps=0  work=48100
  reader  pid=5 (w=2): dispatches=9  sleeps=8  bytes=1024
[weighted]
  compute pid=4 (w=1): dispatches=34 sleeps=0  work=25900
  reader  pid=5 (w=2): dispatches=11 sleeps=8  bytes=1024
```

**Expected behavior:**
- A pipe reader started before any data is written records `sleeps >= 1` and accumulates **zero** dispatches while blocked waiting on input.
- A continuously runnable compute worker accumulates many dispatches with `sleeps == 0`.
- Closing all writer ends of the reporting pipe causes the collector to see clean EOF and exit without hanging.

**Requirements:**
1. **Clean kernel instrumentation:** increment `p->dispatches` strictly on the `RUNNABLE -> RUNNING` transition in `scheduler()` and `p->sleeps` strictly when `sleep()` transitions `p->state` to `SLEEPING` (independent of how many wakeups arrive!), resetting both to `0` in `allocproc()`.
2. **Coherent userspace sampling:** read immutable `pid` from the read-only PID page (Ex 3) and copy changing counters (`dispatches`, `sleeps`, `syscalls`) out of the kernel via a single syscall (`copyout`) under `p->lock` so userspace never observes torn samples.
3. **Isolated reporting & Linux comparison:** keep the collector's reporting pipe separate from the workload pipe, close unused pipe ends properly so EOF terminates the collector cleanly, and write a brief comparison mapping xv6's `dispatches`/`sleeps` to their Linux `/proc/<pid>/status` equivalents.
4. **Reproducible patch & verification:** export clean git patches (`git diff` / `git format-patch`) against upstream `xv6-riscv` with a test script verifying `syscount`, `pidpage` fault isolation, `wbench` 2:1 ratio, `pipetrace`, and `pwatch` under `CPUS=1` with zero page leaks.

**Scope:** Single-CPU `xv6-riscv` in QEMU (`CPUS=1`), two measured workers + collector, original round-robin vs weighted scheduler.

**Sources:** *xv6* §§1.3, 2.5, 4.4, 8.4, 9.2–9.5 (`xv6-riscv`: `kernel/proc.c`, `kernel/vm.c`, `kernel/syscall.c`, `kernel/pipe.c`)
