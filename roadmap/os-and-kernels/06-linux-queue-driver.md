# OS-6 · Linux Character Driver with a Shared Byte Queue

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a production-style Linux kernel character driver (`/dev/qdev`) in a disposable Linux VM — progressing from safe staged user-space copies, blocking wait queues and `poll`/`epoll` readiness, and `kref`-protected synchronous workqueue cancellation, up to a full `kfifo`-backed byte queue supporting blocking/nonblocking I/O, signal interruption, `epoll`, and race-free shutdown.

- **Platform:** **Disposable Linux VM** with matching `linux-headers-$(uname -r)` (optionally enable `KASAN`/`LOCKDEP` in a debug kernel to verify teardown)
- **Build:** Linux Kbuild (`make -C /lib/modules/$(uname -r)/build M=$(PWD) modules`) + C17 userspace tests
- **Safety note:** always develop and test inside a disposable VM snapshot

**Exercises:** [Ex 1 · Single-message read/write](#ex-1--implement-device-reads-and-writes-for-a-single-message) · [Ex 2 · Wait queues & `poll`](#ex-2--implement-blocking-reads-and-polling-with-kernel-wait-queues) · [Ex 3 · Delayed work & `kref`](#ex-3--cancel-delayed-kernel-work-during-module-removal) · [Final Project · `kfifo` byte-queue driver](#final-project--integrate-blocking-io-polling-and-a-kernel-byte-queue)

---

## Ex 1 · Implement device reads and writes for a single message

**Work in:** `ex1-msgdev/` (`msgdev.c`, `Makefile`, `test_msgdev.c`)

**Goal:** Register a writable `miscdevice` (`/dev/msgdev`) storing one fixed-capacity message buffer shared across processes. Stage `copy_from_user()` into a temporary kernel buffer *before* publishing under a `struct mutex` so an invalid user pointer (`-EFAULT`) or concurrent write never exposes a half-written/mixed message to readers.

**Example:**
```console
$ printf 'ready' > /dev/msgdev
$ cat /dev/msgdev
ready
$ ./build/test_msgdev /dev/msgdev
faulting write (NULL/unmapped ptr): returned -1 (EFAULT), previous "ready" preserved (OK)
concurrent 2-writer pattern test (10000 reads): 0 torn/mixed records (OK)
```

**Expected behavior:**
- Writing `"ready"` from one process makes `"ready"` readable from another process.
- Passing an invalid user pointer or a write failing mid-copy returns `-EFAULT` and leaves the previously stored message completely intact (all-or-nothing replacement).
- Two concurrent writers alternating distinct patterns (e.g., `"AAAA..."` vs `"BBBB..."`) never cause a concurrent reader to observe a mixed record (`"AAB..."`).

**Requirements & edge cases to think about:**
- Remember `copy_from_user(dst, src, n)` returns the number of **uncopied** bytes (`0` means full success!) and **may sleep** on user page faults — so never hold a `spinlock_t` across `copy_from_user()` / `copy_to_user()`!
- Cap incoming write length to your fixed buffer size cleanly (rejecting oversized writes with `-EINVAL` or `-EMSGSIZE`, or documenting a clean partial-write contract) and use a `struct mutex` to serialize publication and snapshot copies.

**Scope:** Single fixed-size shared message device in a disposable VM; no blocking/waiting yet.

**Sources:** *Linux Device Drivers* §§3.7, 5.5.2 · *Kernel Module Guide* Ch. 17 · *LKD* Ch. 10 (pp. 183–188, 197) · Linux Kernel Docs (`locking/locktypes.html`, `kernel-hacking/locking.html`)

---

## Ex 2 · Implement blocking reads and polling with kernel wait queues

**Work in:** `ex2-evtdev/` (`evtdev.c`, `Makefile`, `test_evtdev.c`)

**Goal:** Build a `miscdevice` (`/dev/evtdev`) backed by a single pending event flag protected by a mutex and a `wait_queue_head_t`. A write sets the flag and wakes waiting readers; a read clears/consumes the flag (blocking via `wait_event_interruptible` when empty, or returning `-EAGAIN` if opened with `O_NONBLOCK`); and `.poll` registers the wait queue via `poll_wait()` and reports `EPOLLIN | EPOLLRDNORM` whenever an event is pending.

**Example:**
```console
$ ./build/test_evtdev /dev/evtdev
nonblocking read on empty: -1 (EAGAIN) (OK)
blocking read + delayed writer: woke on write & consumed 1 event (OK)
signal interruption (SIGUSR1 while blocked): returned -1 (EINTR) cleanly (OK)
epoll_wait: woke on write -> read consumed event -> next poll returns 0 (OK)
2-reader race for 1 event: exactly 1 reader consumed, 2nd stayed blocked/EAGAIN (OK)
```

**Expected behavior:**
- When no event is pending: a blocking `read()` sleeps until a write arrives (or returns `-ERESTARTSYS` → `EINTR` if interrupted by a signal), while a nonblocking `read()` (`file->f_flags & O_NONBLOCK`) immediately returns `-EAGAIN`.
- When two readers wait for a single event, **exactly one** consumes it; the other re-checks the predicate under the lock after waking and returns to sleep (or `-EAGAIN`).
- `poll()` / `epoll_wait()` readiness agrees strictly with `read()` availability under concurrent writes and reads.

**Requirements & edge cases to think about:**
- Always re-check the event condition **under the lock** after waking from `wait_event_interruptible` (release the lock *before* sleeping so writers can acquire it!).
- In `.poll`, call `poll_wait(file, &dev->read_wq, wait)` *before* checking the event flag under the lock so no wakeup between check and sleep is lost!

**Scope:** Single pending event flag, blocking/nonblocking `read`, `SIGUSR1` interruption, `poll`/`epoll` readiness.

**Sources:** *Linux Device Drivers* §§5.5.2, 6.2.1–6.2.3, 6.3.1–6.3.2 · *TLPI* §§5.9, 21.5, 63.2.3 · *Beej's Guide to C* §40.4 · Linux Kernel Docs (`driver-api/basics.html`, `core-api/wrappers/memory-barriers.html`) · `man 2 poll`, `man 7 epoll`

---

## Ex 3 · Cancel delayed kernel work during module removal

**Work in:** `ex3-dwork/` (`dwork_mod.c`, `Makefile`)

**Goal:** Build a kernel module that dynamically allocates a counter object embedding a `struct delayed_work` and a `struct kref` (`refcount = 1` for the module owner + `+1` held whenever work is scheduled/requeued). Periodically increment and log the counter from the delayed work handler, and on `module_exit` set a `stopping` flag, prevent further requeues, synchronously cancel pending work with `cancel_delayed_work_sync()`, drop the appropriate `kref` reference(s), and log the single final `kref` release callback.

**Example:**
```console
$ sudo insmod dwork_mod.ko interval_ms=500
# wait ~1.6s (count reaches 3), then unload before count 4 fires
$ sudo rmmod dwork_mod
$ dmesg | tail -n 6
dwork_mod: tick count=1
dwork_mod: tick count=2
dwork_mod: tick count=3
dwork_mod: exit requested -> cancelled pending work (was_pending=1)
dwork_mod: final kref_release -> freed counter object (last_count=3)
```

**Expected behavior:**
- Unloading while the next tick is still pending either cancels it cleanly or waits for an in-flight callback to finish before `rmmod` returns.
- Both the cancelled-while-pending case and the already-running-callback case execute `kref_release` **exactly once**, with zero counter updates or memory accesses afterward!

**Requirements & edge cases to think about:**
- **Never hold a lock required by the work callback when calling `cancel_delayed_work_sync()`** — that causes an immediate self-deadlock if the worker is currently running and waiting on that lock!
- Account for `kref` references carefully: if `cancel_delayed_work_sync()` returns `true` (it cancelled a queued item before the callback ran), the teardown path drops the work's reference via `kref_put`; if it returns `false` (the callback already ran and saw `stopping` so it did not requeue), the callback itself drops the work's reference before exiting — and then teardown drops the owner's reference!

**Scope:** Single `delayed_work` item + `kref` object lifetime and deadlock-free synchronous teardown.

**Sources:** *Kernel Module Guide* §22.2 · *Linux Device Drivers* §§5.6.2, 5.7.5, 7.6, 14.1.1.3 · *LKD* Ch. 8 (pp. 142–157) · Linux Kernel Docs (`core-api/workqueue.html`, `core-api/kref.html`)

---

## Final Project · Integrate blocking I/O, polling and a kernel byte queue

**Work in:** `qdev/` (`qdev.c`, `Makefile`, `test_qdev.c`)

**Goal:** Build **`/dev/qdev`**, combining a bounded Linux **`kfifo`** byte queue (e.g., `4`-byte test capacity or configurable power-of-two `cap`), dual wait queues (`read_wq` and `write_wq`), full `read`/`write`/`poll`/`epoll` support (blocking, `O_NONBLOCK`, and signal-interruptible), and a `kref`-managed background `delayed_work` stats reporter — all housed in one device struct with separate statistics exposure (e.g., `/dev/qdev_stats` or sysfs/debugfs attribute) and clean shutdown.

**Example:**
```console
$ sudo insmod qdev.ko cap=4
$ ./build/test_qdev /dev/qdev
write "abcd" (4/4 full) -> 5th byte 'e' blocks waiting for room
reader reads "ab" (2B)  -> writer wakes and writes 'e'
reader reads remaining  -> "cde" (exact FIFO order: OK)
empty device: nonblocking read=-1(EAGAIN), epoll readiness=0 -> write 1B to 2 waiting readers: only 1 gets it (OK)
$ sudo rmmod qdev
$ dmesg | tail -n 1
qdev: stats work cancelled, kref released, unloaded cleanly
```

**Expected behavior:**
- With capacity `4` holding `"abcd"`, writing a `5`th byte (`'e'`) blocks until a reader reads `"ab"`, after which `'e'` succeeds and subsequent reads return `"cde"`.
- On an empty queue, a nonblocking read returns `-EAGAIN` and `epoll` reports not-readable; writing `1` byte while two readers wait delivers that byte to **exactly one** reader while the second waits cleanly (and exits cleanly on signal or shutdown).
- Closing test descriptors and unloading with stats work pending cancels the work cleanly with zero KASAN/lockdep warnings.

**Requirements:**
1. **Partial-transfer & `kfifo` safety:** use `kfifo_from_user` / `kfifo_to_user` (or staged copies under a `struct mutex`) so partial user faults advance queue head/tail **only** for bytes actually copied and never silently drop or duplicate bytes.
2. **Symmetric read/write blocking & `poll`:** wake `read_wq` after writing bytes, wake `write_wq` after reading bytes, and register **both** wait queues in `.poll` (`EPOLLIN | EPOLLRDNORM` when `!kfifo_is_empty`, `EPOLLOUT | EPOLLWRNORM` when `!kfifo_is_full`), returning `-ERESTARTSYS` on signal interruption when `0` bytes were moved.
3. **Unified device struct & clean teardown:** keep the `kfifo`, `mutex`, `read_wq`, `write_wq`, `delayed_work`, `kref`, and `stopping` flag inside one dynamically allocated device struct recovered via `container_of` in the work callback and `file->private_data` in file ops; cancel work synchronously outside the mutex on `module_exit`.
4. **Build & tests:** Kbuild `Makefile` + userspace `test_qdev.c` verifying the 4-byte `"abcd"`/`"ab"`/`"e"`/`"cde"` FIFO wrap test, nonblocking `EAGAIN`, `epoll` readability/writability transitions, 2-reader single-byte contention, signal interruption, and clean `rmmod` with pending work.

**Scope:** Single `kfifo`-backed `/dev/qdev` character driver in a disposable Linux VM with separate stats reporting and safe unload.

**Sources:** *LKD* Ch. 6 (pp. 96–99), Ch. 8 (pp. 149–154), Ch. 17, Ch. 18 (KASAN/lockdep, pp. 370–372) · *Linux Device Drivers* §§3.7, 5.5.2, 6.2.3, 6.3.1–6.3.2 · *Kernel Module Guide* Ch. 17 · Linux Kernel Docs (`core-api/workqueue.html`, `dev-tools/kasan.html`, `locking/lockdep-design.html`)
