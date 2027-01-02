# OS-7 · Linux Kernel Patch for Per-CPU Statistics

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build, boot, and patch a real Linux kernel in QEMU — cross-compiling an ARM64 kernel into an out-of-tree build directory, reading and tracing `/proc/stat`, writing a `seq_file` `/proc` report module, modeling incremental rebuild dependency graphs, optionally tracing ARM64 exceptions in QEMU, and shipping a Kconfig-gated per-CPU `/proc` report as a clean reviewable Git patch series.

- **Platform:** Linux (`x86_64`) host cross-building an **ARM64** Linux kernel (`ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu-`) booted in `qemu-system-aarch64` (native `x86_64` QEMU boot also works identically for Ex 2–4 and the Final Project)
- **Toolchain (Ubuntu/Debian):** `sudo apt install gcc-aarch64-linux-gnu qemu-system-arm gdb-multiarch bc bison flex libssl-dev libelf-dev`
- **Build dir:** always pass `O=<build_dir>` so generated kernel artifacts stay strictly outside the source tree

**Exercises:** [Ex 1 · Boot ARM64 kernel](#ex-1--build-and-boot-an-arm64-linux-kernel-in-qemu) · [Ex 2 · `/proc/stat` reader](#ex-2--read-linux-cpu-time-counters-from-procfs) · [Ex 3 · `seq_file` `/proc` module](#ex-3--generate-a-procfs-report-with-seq_file) · [Ex 4 · Rebuild dependency graph](#ex-4--compute-a-rebuild-order-from-a-dependency-graph) · [Ex 5 · ARM64 exception trace *(opt)*](#ex-5--trace-arm64-exceptions-and-interrupts-in-qemu-optional) · [Final Project · Per-CPU patch series](#final-project--add-a-per-cpu-procfs-report-to-linux-and-prepare-a-patch-series)

---

## Ex 1 · Build and boot an ARM64 Linux kernel in QEMU

**Work in:** `ex1-boot/` (build notes, saved `.config`, boot log)

**Goal:** Check out a clean Linux kernel release, build an ARM64 `Image` into a separate out-of-tree build directory (`O=../build-arm64`) with a custom local version suffix (e.g., `CONFIG_LOCALVERSION="-lab1"`), boot it under `qemu-system-aarch64 -M virt` with a minimal initramfs / rootfs to a serial console (`console=ttyAMA0`), and verify `uname -r` inside the guest ends in `-lab1`.

**Example:**
```console
$ make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- O=../build-arm64 -j$(nproc) Image
$ qemu-system-aarch64 -M virt -cpu cortex-a57 -m 512M -nographic \
    -kernel ../build-arm64/arch/arm64/boot/Image -initrd initramfs.cpio.gz \
    -append "console=ttyAMA0 rdinit=/init"
...
/ # uname -r
6.12.0-lab1
```

**Expected behavior:**
- The guest boots cleanly to an interactive shell or init script over the serial console, and `uname -r` ends with your configured `-lab1` suffix.
- Source tree remains completely clean (`git status` shows no generated files) because all build outputs live under `O=...`.

**Requirements & edge cases to think about:**
- Save the exact Linux commit/tag, `.config`, compiler version (`aarch64-linux-gnu-gcc --version`), and baseline console boot log so every later change or `git bisect` compares against a known-good baseline.
- Ensure the initramfs contains a static executable `/init` (e.g., BusyBox static ARM64 binary) and drivers matching `-M virt` (`ttyAMA0` PL011 serial, `virtio`).

**Scope:** Clean out-of-tree ARM64 kernel build + QEMU serial boot to a known working initramfs/rootfs.

**Sources:** *Kernel Module Guide* §1.8 · *LKD* Ch. 2 (pp. 13–17) · Linux Kernel Docs (`filesystems/ramfs-rootfs-initramfs.html`, `admin-guide/quickly-build-trimmed-linux.html`, `process/changes.html`)

---

## Ex 2 · Read Linux CPU time counters from procfs

**Create:** `stat_delta.c`

**Goal:** Write a C17 userspace program (`./build/stat_delta <interval_ms>`) that reads `/proc/stat` twice across a monotonic interval and prints per-CPU and aggregate tick deltas (`user`, `nice`, `system`, `idle`, `iowait`, `irq`, `softirq`) alongside tick units (`sysconf(_SC_CLK_TCK)`). Separately, trace `/proc/stat` inside your Linux source tree (`fs/proc/stat.c`) from its registration table down to the function formatting each `cpuN` line.

**Example:**
```console
$ ./build/stat_delta 500
interval=500.2ms (USER_HZ=100 ticks/s):
  cpu   user=+17 nice=+0 sys=+4 idle=+79
  cpu0  user=+17 nice=+0 sys=+3 idle=+30
  cpu1  user=+0  nice=+0 sys=+1 idle=+49
```

**Expected behavior:**
- When a CPU's `user` counter advances from `110` to `127`, reports a delta of `+17` ticks for that interval.
- Handles optional newer columns, missing fields, and CPUs that go offline or come online between the two samples cleanly without crashing or subtracting mismatched CPUs!

**Requirements & edge cases to think about:**
- Parse per-CPU lines by their explicit numeric CPU index (`cpu0`, `cpu1`, ...) rather than assuming contiguous array positions across hotplug events.
- Record in your source-reading notes how `fs/proc/stat.c` registers `proc_create_single("stat", ...)` and compares with your custom `miscdevice` callbacks from OS-5.

**Scope:** Userspace C17 `/proc/stat` delta reader + short kernel source walkthrough of `fs/proc/stat.c`.

**Sources:** *Systems Performance* §4.3.1 · *TLPI* §10.7 · *Kernel Module Guide* §§7.1–7.2, 7.4 · *Linux Device Drivers* §4.3.1.4 · Linux Kernel Docs (`filesystems/seq_file.html`) · `man 5 proc_stat`

---

## Ex 3 · Generate a procfs report with `seq_file`

**Work in:** `ex3-seqproc/` (`seqproc.c`, `Makefile`, `test_seqproc.c`)

**Goal:** Build a Linux kernel module creating a read-only `/proc` entry (e.g., `/proc/seqproc`) using `proc_create()` + `struct proc_ops` + Linux's **`seq_file`** helpers (`single_open` or custom `seq_operations`). On each successful open, capture a coherent snapshot of `(open_count, uptime_since_load_ns)` into private per-open state so `seq_file`'s `.show` callback is completely side-effect free across short reads and retries.

**Example:**
```console
$ sudo insmod seqproc.ko
$ ./build/test_seqproc /proc/seqproc
open #1 (2-byte reads): "opens=1 loaded_ns=4812004120\n" (coherent, 1 open counted!)
open #2 (full read):    "opens=2 loaded_ns=4815900112\n"
$ sudo rmmod seqproc
$ test ! -e /proc/seqproc && echo "removed cleanly"
```

**Expected behavior:**
- Opening `/proc/seqproc` once and reading `2` bytes at a time yields one consistent report with `opens=1` (incrementing `opens` on `.open`, **not** inside `.show`!).
- Opening a second time increments `opens` to `2`; unloading removes `/proc/seqproc` cleanly (`proc_remove`).

**Requirements & edge cases to think about:**
- Check `proc_create()` against `NULL` (not `IS_ERR`! — distinguish `NULL`-returning helpers from `IS_ERR`/`PTR_ERR`-encoded helpers in kernel code), and synchronize `open_count` with `atomic64_inc_return` or a `mutex`.
- Use `ktime_get_ns()` (monotonic time) to measure elapsed time since `module_init`, and free any per-open snapshot cleanly in `.proc_release`.

**Scope:** Single read-only `/proc` entry using `struct proc_ops` and `seq_file` inside a disposable Linux VM.

**Sources:** *Kernel Module Guide* §§5.1, 7.4 · *Linux Device Drivers* §§2.7.1–2.7.3, 5.7.2, 7.1 · Linux Kernel Docs (`filesystems/seq_file.html`, `core-api/timekeeping.html`)

---

## Ex 4 · Compute a rebuild order from a dependency graph

**Create:** `rebuild.c`

**Goal:** Write a standalone C17 userspace tool (`./build/rebuild <graph_file> <changed_target>`) that parses a directed dependency graph (`prereq -> dependent` edges), finds every target reachable from `<changed_target>` (the affected subgraph), and prints a valid **topological rebuild order** (Kahn's algorithm or postorder DFS) — or reports a cycle if the affected portion contains a dependency cycle.

**Example:**
```console
$ cat deps.txt
header parser
header shell
parser shell
other driver
$ ./build/rebuild deps.txt header
affected rebuild order: header parser shell
$ printf 'shell parser\n' >> deps.txt
$ ./build/rebuild deps.txt header
ERROR: dependency cycle detected in affected targets (parser, shell)
```

**Expected behavior:**
- Given `header -> parser`, `header -> shell`, `parser -> shell`, and unrelated `other -> driver`: changing `header` outputs `header, parser, shell` (excluding `other` and `driver`!).
- Adding `shell -> parser` reports a cycle among the affected targets rather than looping or outputting a partial invalid order.
- A cycle strictly inside an *unrelated* disconnected component does not block rebuilding `header`!

**Requirements & edge cases to think about:**
- Restrict in-degree counting strictly to edges **within the affected reachable subgraph** (treating prerequisites outside the affected set as already up to date!).
- Deduplicate targets reachable along multiple paths (diamond graphs), and handle a changed leaf target with no outgoing edges (outputs just itself).

**Scope:** Userspace C17 directed reachability + topological sort + cycle detection modeling incremental kernel rebuilds.

**Sources:** *ODS* §§12.2–12.3 · *Algorithms (Sedgewick and Wayne)* §4.2 · Linux Kernel Docs (`kbuild/kconfig-language.html`)

---

## Ex 5 · Trace ARM64 exceptions and interrupts in QEMU *(optional)*

**Work in:** `ex5-arm64-trace/` (guest marker program, QEMU log & annotated trace notes)

**Goal:** Run a small guest program inside your unmodified ARM64 QEMU kernel (Ex 1, built with `CONFIG_DEBUG_INFO`) that writes a marker and sleeps on a timer. Using QEMU exception logging (`-d int,exec` / `-d help`) and `aarch64-linux-gnu-gdb` / `vmlinux` symbols, locate and annotate one synchronous **user system call** (`EL0 -> EL1`) and one asynchronous **timer interrupt**, recording the exception level, vector entry (`arch/arm64/kernel/entry.S`), `ELR_EL1`, `SPSR_EL1`, `ESR_EL1`, and kernel handler.

**Example:**
```console
$ qemu-system-aarch64 -M virt -cpu cortex-a57 -smp 1 -nographic \
    -d int -D qemu_int.log -kernel ../build-arm64/arch/arm64/boot/Image ...
# Annotated trace notes:
# 1) Synchronous SVC (EL0 -> EL1): ESR_EL1=0x56000000 (SVC64) -> el0t_64_sync -> el0_svc -> __arm64_sys_write
# 2) Asynchronous IRQ (EL1/EL0 -> EL1): GIC PPI 27/30 -> el0t_64_irq -> arch_timer_handler_virt
```

**Expected behavior:**
- Clearly distinguishes a synchronous `SVC` exception tied to a user instruction from an asynchronous IRQ arriving at an arbitrary PC, matching addresses to real `vmlinux` symbols.
- Documents how `ELR_EL1` and `SPSR_EL1` restore execution on `ERET` (and what `FAR_EL1` records on a data abort).

**Scope:** Single virtual CPU (`-smp 1`), unmodified ARM64 kernel with debug symbols, short annotated trace.

**Sources:** *CS:APP* §§8.1.1–8.1.2 · Linux Kernel Source (`arch/arm64/kernel/entry.S`, `arch/arm64/kernel/entry-common.c`, `arch/arm64/mm/fault.c`) · QEMU Docs (GDB & Logging)

---

## Final Project · Add a per-CPU procfs report to Linux and prepare a patch series

**Work in:** `percpu-patch/` (2-patch Git series via `git format-patch`, userspace test, build/boot verification log)

**Goal:** Add a new **Kconfig-controlled** read-only `/proc` file (e.g., `CONFIG_PROC_PERCPU_DEMO` exposing `/proc/percpu_demo`) to your local Linux kernel tree that reports monotonic uptime since boot alongside selected existing per-CPU counters iterated across `for_each_possible_cpu` / `for_each_online_cpu` via `seq_file`. Build and boot **both** configurations (`=y` and `=n`) in QEMU, write a userspace/kselftest verification program testing formatting and 1-byte/short reads, and package the work as a clean **2-patch Git series** (Patch 1: Kconfig + kernel feature; Patch 2: userspace/KUnit test).

**Example:**
```console
# Booted with CONFIG_PROC_PERCPU_DEMO=y
/ # cat /proc/percpu_demo
uptime_ns: 14820911200
cpu0: user=24 sys=9 idle=1449
cpu1: user=11 sys=4 idle=1465
/ # ./test_percpu_demo /proc/percpu_demo
short-read (2B) == full-read format: OK | online CPUs match /proc/stat: OK

# Booted with CONFIG_PROC_PERCPU_DEMO=n
/ # test ! -e /proc/percpu_demo && echo "disabled build clean: OK"

# Exported patch series
$ git format-patch -2 -o patches/
patches/0001-proc-add-optional-per-CPU-statistics-report.patch
patches/0002-selftests-proc-add-per-CPU-report-format-and-short-r.patch
```

**Expected behavior:**
- Kernel built with `CONFIG_PROC_PERCPU_DEMO=y` exposes `/proc/percpu_demo` and passes format, short-read, and idle-CPU counter checks.
- Kernel built with `CONFIG_PROC_PERCPU_DEMO=n` compiles cleanly with zero warnings and does **not** create `/proc/percpu_demo`.
- Applying both exported patches cleanly to your clean starting commit (`git am`) reproduces the exact build and test pass.

**Requirements:**
1. **Clean Kconfig & conditional compilation:** gate compilation via `obj-$(CONFIG_PROC_PERCPU_DEMO) += ...` (keeping `#ifdef` clutter out of `.c` files where possible) and document clearly what consistency guarantee the multi-CPU report makes (per-CPU counters sampled sequentially are **not** a simultaneous stop-the-world global snapshot!).
2. **Reviewable 2-patch series:** separate Patch 1 (kernel feature + Kconfig/Makefile) and Patch 2 (test) with clean commit messages explaining *what*, *why*, and *how tested*, passing `./scripts/checkpatch.pl` with zero errors.
3. **Separate regression-repro practice:** separately pick a small real historical bug/selftest in a local branch, reproduce the failure before applying a fix, and practice `git bisect` or a minimal fix comparison locally.
4. **Verification matrix:** record boot logs and test results for `=y`, `=n`, short vs large reads, and clean patch re-application onto the baseline revision.

**Scope:** Local Linux kernel branch + QEMU guest verification + `git format-patch` series reusing existing kernel counters (leave existing `/proc` formats and syscalls untouched).

**Sources:** *LKD* Ch. 17 (Kconfig, pp. 338–346), Ch. 20 (Patch Submission, pp. 404–406) · *Kernel Module Guide* §7.4 · *Linux Device Drivers* §8.5 · *Pro Git* §7.10 (`git bisect`) · *Site Reliability Engineering* Ch. 17 · *Beej's Guide to C* §§19.5.4–19.5.5 · Linux Kernel Docs (`process/submitting-patches.html`, `dev-tools/kselftest.html`, `dev-tools/kunit/usage.html`)
