# OS-5 · Linux Character Device for System Status Snapshots

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Write your first out-of-tree Linux kernel modules and character device driver inside a disposable Linux VM — starting with module lifecycle, parameters, and failure cleanup, managing dynamic records in intrusive `struct list_head` lists, registering a read-only `miscdevice`, and building a `/dev` status device that captures coherent per-open monotonic snapshots in `file->private_data`.

- **Platform:** **Disposable Linux VM** (QEMU/KVM or VirtualBox) with matching `linux-headers-$(uname -r)` and root inside the VM for `insmod`/`rmmod`
- **Build:** Linux Kbuild (`make -C /lib/modules/$(uname -r)/build M=$(PWD) modules`) for kernel modules + C17 (`gcc -std=c17 -Wall -Wextra -Werror`) for userspace tests
- **Safety note:** always develop and test kernel modules inside a disposable VM snapshot — never load experimental modules on your host workstation

**Exercises:** [Ex 1 · Kernel module lifecycle](#ex-1--build-load-and-unload-a-linux-kernel-module) · [Ex 2 · Kernel intrusive list](#ex-2--manage-dynamically-allocated-records-in-a-linux-kernel-list) · [Ex 3 · Read-only `miscdevice`](#ex-3--implement-a-read-only-linux-character-device) · [Final Project · Snapshot device](#final-project--expose-per-open-status-snapshots-through-a-linux-device)

---

## Ex 1 · Build, load and unload a Linux kernel module

**Work in:** `ex1-hello-mod/` (`hello_mod.c`, `Makefile`)

**Goal:** Build an out-of-tree Linux kernel module via Kbuild that accepts two module parameters — `start_count` (`int`) and `fail_init` (`bool`) — logs `start_count` on load (`pr_info`), allocates a small heap buffer with `kmalloc(..., GFP_KERNEL)`, and frees it cleanly both on normal `rmmod` and immediately on an injected init failure when `fail_init=1`.

**Example:**
```console
$ sudo insmod hello_mod.ko start_count=7
$ dmesg | tail -n 2
hello_mod: loaded (start_count=7, allocated 64B)
$ sudo rmmod hello_mod
$ dmesg | tail -n 1
hello_mod: unloaded (freed 64B)
$ sudo insmod hello_mod.ko start_count=7 fail_init=1
insmod: ERROR: could not insert module hello_mod.ko: Cannot allocate memory
$ dmesg | tail -n 1
hello_mod: injected failure -> cleaned up 64B before returning -ENOMEM
```

**Expected behavior:**
- Loading with `start_count=7` logs `7` and unloads cleanly with `rmmod`, freeing the allocation exactly once.
- Loading with `fail_init=1` rejects the load cleanly, returns an error code (e.g., `-ENOMEM` or `-EINVAL`), and immediately frees the acquired allocation without relying on `module_exit` (which the kernel never calls if `module_init` fails!).

**Requirements & edge cases to think about:**
- Define `#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt` before `<linux/printk.h>` so every log line carries a clean module prefix.
- Mark init/exit functions with `__init` and `__exit` (remembering `__init` code is freed after load so runtime callbacks must never call it!), and include `MODULE_LICENSE("GPL")`.
- Respect the VM's existing module-signing policy (do not weaken host security).

**Scope:** Disposable Linux VM with matching kernel headers; module params, `kmalloc`/`kfree`, clean error unwinding.

**Sources:** *Kernel Module Guide* §§4.7, 5.1, 5.3, Ch. 33 · *Linux Device Drivers* §§2.4.1, 2.7.1–2.7.2, 4.2.1 · *LKD* Ch. 17 (pp. 353–354) · *Beej's Guide to C* §19.5.3 · Linux Kernel Docs (`kbuild/modules.html`, `core-api/printk-basics.html`)

---

## Ex 2 · Manage dynamically allocated records in a Linux kernel list

**Work in:** `ex2-klist/` (`klist_mod.c`, `Makefile`)

**Goal:** Build a kernel module accepting `num_records` and `fail_after` parameters that dynamically allocates named structs embedding `struct list_head` **after** the name field (at a nonzero offset!), inserts them into a private list (`LIST_HEAD`), logs every record via `list_for_each_entry`, and frees all allocated records using `list_for_each_entry_safe` on both normal unload and partial-init failure.

**Example:**
```console
$ sudo insmod klist_mod.ko num_records=4 fail_after=2
insmod: ERROR: could not insert module klist_mod.ko: Cannot allocate memory
$ dmesg | tail -n 5
klist_mod: added rec 0 ("rec-0"), live=1
klist_mod: added rec 1 ("rec-1"), live=2
klist_mod: injected failure at 2 -> unwinding 2 records
klist_mod: freed 2 records, live=0
```

**Expected behavior:**
- Requesting `4` records with `fail_after=2` creates records `0` and `1`, fails cleanly before publishing anything, and frees **only** the `2` allocated records (`live` returns to `0`).
- Loading with `num_records=4 fail_after=0` visits all `4` records in insertion order and frees all `4` on `rmmod` (`live == 0`).

**Requirements & edge cases to think about:**
- Place `struct list_head node` *after* `char name[32]` in your struct so `container_of` genuinely subtracts a nonzero `offsetof`!
- Always use `list_for_each_entry_safe` + `list_del` + `kfree` when removing items during traversal (ordinary `list_for_each_entry` reads `pos->next` after `kfree(pos)` — use-after-free!).
- Validate module parameters (`num_records` within a sane bound like `0..64`) before allocating.

**Scope:** Private kernel `list_head` lifecycle during `module_init` and `module_exit` with partial-init unwinding.

**Sources:** *LKD* Ch. 6 (pp. 85–96) · *Linux Device Drivers* §§2.7.2, 5.5.2, 8.1.1 · *Beej's Guide to C* §§20.6–20.7 · Linux Kernel Docs (`core-api/list.html`, `core-api/memory-allocation.html`)

---

## Ex 3 · Implement a read-only Linux character device

**Work in:** `ex3-rodev/` (`rodev.c`, `Makefile`, `test_rodev.c`)

**Goal:** Register a read-only Linux miscellaneous character device (`struct miscdevice`, e.g., `/dev/rodev`) with `.owner = THIS_MODULE` and `.read` in `struct file_operations` that serves a fixed message (`"hello"`). Verify `cat /dev/rodev` prints `hello`, and write a C17 userspace test (`test_rodev.c`) that reads `2` bytes per `read()` call and verifies two independent `open()` descriptors each start at byte `0`.

**Example:**
```console
$ sudo insmod rodev.ko
$ cat /dev/rodev
hello
$ ./build/test_rodev /dev/rodev
2-byte reads: "he" (2) -> "ll" (2) -> "o" (1) -> EOF (0)
two independent opens: fd1="hello", fd2="hello" (independent offsets: OK)
```

**Expected behavior:**
- Serving `"hello"` in `2`-byte reads returns `"he"` (`2`), `"ll"` (`2`), `"o"` (`1`), then `0` (EOF).
- Opening `/dev/rodev` twice produces two independent file offsets (reading from `fd1` does not advance `fd2`).
- Deregistering in `module_exit` (`misc_deregister`) cleanly removes `/dev/rodev`.

**Requirements & edge cases to think about:**
- Use `simple_read_from_buffer(buf, count, ppos, msg, msg_len)` (or explicit bounds checks + `copy_to_user` + advancing `*ppos`, returning `-EFAULT` on copy failure) — never dereference a `__user` pointer directly in kernel space!
- Set `.owner = THIS_MODULE` in `file_operations` so VFS holds a module reference while any file descriptor is open (preventing `rmmod` while a reader is active).

**Scope:** Software-only `miscdevice` serving one constant message; no hardware, IRQ, or write path.

**Sources:** *Linux Device Drivers* §§3.3.1–3.3.2, 3.7, 12.1.4–12.1.6, 14.1.1.3 · *Kernel Module Guide* §§6.3–6.4, Ch. 17 · *TLPI* §5.4 · *Beej's Guide to C* §20.1 · Linux Kernel Docs (`driver-api/misc_devices.html`, `filesystems/vfs.html`)

---

## Final Project · Expose per-open status snapshots through a Linux device

**Work in:** `statusdev/` (`statusdev.c`, `Makefile`, `test_statusdev.c`)

**Goal:** Combine your kernel record list (Ex 2) and `miscdevice` (Ex 3) into `/dev/statusdev`. On every `.open`, acquire a mutex to capture one coherent snapshot — `(seq_num, monotonic_ns, record_count)` — formatted into a per-open buffer attached to `file->private_data`, serve partial reads from that immutable snapshot across `.read` calls, and free it in `.release`. Write a userspace C17 test (`test_statusdev.c`) verifying interleaved 1-byte reads across two opens and shared-offset `dup()` semantics.

**Example:**
```console
$ sudo insmod statusdev.ko num_records=4
$ ./build/test_statusdev /dev/statusdev
open A -> seq=8, open B -> seq=9
interleaved 1-byte reads:
  A complete: "seq=8 mono_ns=19421004512 records=4\n" (coherent!)
  B complete: "seq=9 mono_ns=19421088901 records=4\n" (coherent!)
dup(A) test: shared offset across fd_a1 & fd_a2; closing fd_a1 leaves fd_a2 readable (OK)
$ sudo rmmod statusdev
$ dmesg | tail -n 1
statusdev: deregistered, freed 4 records, open_snapshots=0
```

**Expected behavior:**
- Opening `A` (sequence `8`) then `B` (sequence `9`) and alternating 1-byte reads from `A` and `B` yields the complete, uncorrupted snapshot `8` on `A` and snapshot `9` on `B`.
- Duplicating an open descriptor (`dup(fd_a)`) shares the exact same open file description (same snapshot & read offset), and closing the first copy leaves the second copy valid — `.release` runs only when the **last** descriptor referencing that open file description closes!
- Closing all descriptors allows clean `rmmod` with `0` leaked snapshots or records.

**Requirements:**
1. **Atomic coherent snapshot on `.open`:** hold a `struct mutex` while incrementing `seq_num`, reading `ktime_get_ns()` (monotonic clock), and reading `record_count` so concurrent opens never observe torn `(seq, timestamp, count)` tuples (an `atomic_inc` on `seq` alone is not enough!).
2. **Registration & teardown order:** initialize the mutex and record list **before** calling `misc_register()`, unwind cleanly if `misc_register()` fails, and call `misc_deregister()` before freeing module-owned records in `module_exit`.
3. **Per-open memory ownership:** allocate the snapshot buffer in `.open` (`kmalloc(GFP_KERNEL)`), store it in `file->private_data` (freeing locally if anything in `.open` fails), serve reads via `simple_read_from_buffer`, and `kfree(file->private_data)` in `.release`.
4. **Build & tests:** Kbuild `Makefile` + userspace `test_statusdev.c` verifying interleaved 1-byte reads across two opens, `dup()` shared-offset + half-close behavior, concurrent multi-process opens, `rmmod` refusal while open, and clean `rmmod` after close.

**Scope:** Disposable Linux VM, `miscdevice` `/dev/statusdev`, read-only coherent monotonic per-open snapshots.

**Sources:** *Linux Device Drivers* §§2.7.3, 3.5.1–3.5.2, 5.7.2, 14.1.1.3 · *Kernel Module Guide* §6.2 · *LKD* Ch. 17 · *TLPI* §23.5.1 · Linux Kernel Docs (`core-api/timekeeping.html`, `core-api/kref.html`) · `man 2 open`, `man 2 init_module`, `man 2 delete_module`
