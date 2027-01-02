# F-7 · Local Publish-Subscribe Message Broker

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Explore Linux interprocess communication (IPC) — POSIX signals, shared memory, Unix domain sockets (`SOCK_SEQPACKET`), and process-shared semaphores — then combine them into a local topic-routing pub/sub broker that isolates slow subscribers and publishes live counters in shared memory.

- **Platform:** Linux (`x86_64`), C17 and POSIX IPC
- **Default flags:** `-std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0 -pthread` (add `-fsanitize=address,undefined -fno-omit-frame-pointer` for sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · POSIX signals](#ex-1--control-a-worker-process-with-posix-signals) · [Ex 2 · Shared memory](#ex-2--exchange-a-record-through-posix-shared-memory) · [Ex 3 · Unix sockets](#ex-3--exchange-messages-over-unix-domain-sockets) · [Ex 4 · Semaphores & ring](#ex-4--synchronize-a-shared-ring-buffer-with-semaphores) · [Final Project · `broker`](#final-project--route-local-messages-by-topic-and-handle-slow-subscribers)

---

## Ex 1 · Control a worker process with POSIX signals

**Work in:** `ex1-signals/` (`worker.c`)

**Goal:** Build a periodic status worker (`./build/worker <config_file>`) that reads its sleep interval (in milliseconds) from `<config_file>`, prints periodic status lines, reloads `<config_file>` without restarting when sent **`SIGHUP`**, and shuts down cleanly when sent **`SIGTERM`** (or `SIGINT`).

**Example:**
```console
$ printf '1000\n' > interval.conf
$ ./build/worker interval.conf &
$ printf '200\n' > interval.conf
$ kill -HUP $!
$ kill -TERM $!
```

**Expected behavior:**
- Updating `interval.conf` and sending `SIGHUP` changes the worker's print cadence live without restarting the process.
- Sending `SIGTERM` breaks out of the loop, performs cleanup, and exits `0` cleanly.

**Requirements & edge cases to think about:**
- Register handlers with `sigaction` (not legacy `signal`).
- Keep handlers strictly **async-signal-safe**: set only `volatile sig_atomic_t` flags inside the handler (never call `printf`, `fopen`, `malloc`, etc. inside a handler!).
- Block the signal with `sigprocmask` when checking/clearing the flag so a rapid reload isn't lost, and handle `EINTR` on sleep/wait calls cleanly.
- If a reload finds an invalid config file, log to `stderr` and keep the previous valid interval intact.

**Scope:** Single process; signal handler sets flags only, main loop does all file I/O.

**Sources:** *TLPI* §§20.1, 20.10–20.13, 21.1.2–21.1.3 · *Beej's Guide to C* §16.1.3 · `man 2 sigaction` · `man 7 signal` · `man 7 signal-safety` · `man 2 sigprocmask`

---

## Ex 2 · Exchange a record through POSIX shared memory

**Work in:** `ex2-shm/` (`shm_write.c`, `shm_read.c`)

**Goal:** Build a writer and reader that exchange a fixed-size binary status record (e.g., `uint32_t revision`, fixed `char status[32]`) through a **named POSIX shared memory object** (`shm_open` + `ftruncate` + `mmap`), printing the virtual mapping address seen by each process.

**Example:**
```console
$ ./build/shm_write /demo_shm 3 ready
writer mapped at 0x...
$ ./build/shm_read /demo_shm --unlink
reader mapped at 0x...
revision 3, status ready
```

**Expected behavior:**
- `shm_write` stores `revision 3, status ready` and exits; `shm_read` later opens `/demo_shm` and prints `revision 3, status ready` even when `mmap` maps the object at a different virtual address.
- Unlinking removes `/dev/shm/demo_shm` cleanly after use (existing mappings remain valid until unmapped/closed).

**Requirements & edge cases to think about:**
- Validate that the shared memory name starts with `'/'` and contains no other `'/'`.
- Store only self-contained fixed fields or offsets in shared memory — never raw virtual pointers!
- Open, size (`ftruncate`), and map (`MAP_SHARED`) in the right order, checking every return value (`MAP_FAILED`, `-1`) and calling `munmap`/`close`.
- Handle missing shared memory object cleanly in `shm_read`.

**Scope:** Sequential writer then reader over a named POSIX shared memory object with a fixed-size record.

**Sources:** *TLPI* §§49.4.2, 54.2–54.4, 59.3 · *CS:APP* §3.9.1 · `man 3 shm_open` · `man 2 ftruncate` · `man 2 mmap` · `man 7 shm_overview`

---

## Ex 3 · Exchange messages over Unix domain sockets

**Work in:** `ex3-unix-sockets/` (`uds_server.c`, `uds_client.c`)

**Goal:** Build a local listener (`./build/uds_server <sock_path>`) and sender (`./build/uds_client <sock_path> <msg...>`) communicating over a Linux Unix domain socket using **`SOCK_SEQPACKET`**, preserving message boundaries, reporting each received message and peer disconnection, and multiplexing multiple concurrent clients with `poll`.

**Example:**
```console
$ ./build/uds_server /tmp/demo.sock &
$ ./build/uds_client /tmp/demo.sock red blue
```

**Expected behavior:**
- Sending `red` then `blue` delivers two distinct messages (`red` and `blue`) to the listener, followed by a clean disconnect notification when the client closes.
- Two concurrent clients can send messages interleaved through `poll` without blocking each other.

**Requirements & edge cases to think about:**
- Remove any stale socket file at `<sock_path>` before `bind` (or use a private scratch directory), and `unlink(<sock_path>)` on clean shutdown.
- Check `sockaddr_un.sun_path` length before copying `<sock_path>`.
- Define a maximum message size and detect truncated packets (`MSG_TRUNC` / `recvmsg` or `recv`).
- Keep the listening fd separate from accepted client fds and remove disconnected clients from the `pollfd` array cleanly.

**Scope:** Linux `AF_UNIX` + `SOCK_SEQPACKET`, private scratch path, fixed max message size, `poll` multiplexing.

**Sources:** *TLPI* §§56.2–56.5, 57.1–57.3, 63.2.2–63.2.3 · `man 7 unix` · `man 2 socket` · `man 2 poll`

---

## Ex 4 · Synchronize a shared ring buffer with semaphores

**Work in:** `ex4-ring-sem/` (`ring_ipc.c` or `ring_prod.c` + `ring_cons.c`)

**Goal:** Synchronize a single-producer, single-consumer **circular ring buffer** living in shared memory across two processes using two **process-shared POSIX counting semaphores** (`free_slots` initialized to `N`, `ready_items` initialized to `0`), so the writer blocks when full and the reader blocks when empty.

**Expected behavior:**
- With a **2-slot** ring buffer, writing events `1`, `2`, `3`: the 3rd write blocks until the reader consumes slot `1`, and the reader receives `1 2 3` in exact FIFO order without busy-waiting.

**Requirements & edge cases to think about:**
- Place both `sem_t` objects **inside** the shared memory mapping and initialize them with `sem_init(&sem, 1, count)` (`pshared = 1` for inter-process sharing!).
- Wrap head and tail indices cleanly modulo capacity (or masked for power-of-two capacity).
- Handle `EINTR` on `sem_wait` carefully: an interrupted wait did **not** acquire a unit — retry or exit without posting a spurious unit!
- Destroy semaphores (`sem_destroy`) and unmap/unlink shared memory cleanly when both processes finish.

**Scope:** One producer, one consumer, fixed-capacity ring buffer and two counting semaphores in shared memory.

**Sources:** *OSTEP* §31.4 · *TLPI* §§21.5, 53.3–53.4 · *ODS* §2.3 · `man 3 sem_init` · `man 3 sem_wait` · `man 7 sem_overview`

---

## Final Project · Route local messages by topic and handle slow subscribers

**Work in:** `broker/` (`broker.c`, `pub.c`, `sub.c`, `status.c`)

**Goal:** Build a local topic-routing publish-subscribe broker (`./build/broker <sock_path> <shm_name>`) with three small clients (`pub`, `sub`, `status`):
- Subscribers connect over `AF_UNIX` `SOCK_SEQPACKET` and subscribe to a named topic.
- Publishers connect and publish `<topic> <message>`; the broker routes each message to all active subscribers of `<topic>`.
- Each subscriber has a **bounded outbound queue** drained via nonblocking I/O and `poll` (`POLLOUT`) so a stalled subscriber never blocks fast subscribers — when a subscriber's queue is full, reject/drop further messages for that subscriber and increment drop counters.
- Publish live traffic counters (**published**, **delivered**, **dropped**, **active subscribers**) in POSIX shared memory protected by a process-shared semaphore/mutex so `status` can read a consistent snapshot.
- Shut down cleanly on `SIGTERM`/`SIGINT`, unlinking both the socket path and shared memory object.

**Example:**
```console
$ ./build/broker /tmp/broker.sock /broker_stats &
$ ./build/sub /tmp/broker.sock build &
$ ./build/sub /tmp/broker.sock build &
$ ./build/sub /tmp/broker.sock music &
$ ./build/pub /tmp/broker.sock build done
$ ./build/status /broker_stats
published=1 delivered=2 dropped=0
```

**Expected behavior:**
- Two listeners on `build` and one on `music`: publishing `build done` delivers to both `build` listeners (not `music`), and `status` reports `published=1 delivered=2 dropped=0`.
- Pausing one `build` subscriber (e.g., `SIGSTOP`) while publishing many messages fills that subscriber's bounded queue and counts drops, while the healthy `build` subscriber keeps receiving without stalling!
- Disconnecting a slow subscriber frees its queued bytes and removes its subscription; reconnecting starts clean with no leftover queued messages.

**Requirements:**
1. **Nonblocking broker event loop:** `poll` over listener + all connected clients; register `POLLOUT` only when a client has pending outbound messages, and handle `EAGAIN`/`EWOULDBLOCK` + `EPIPE`/`SIGPIPE` (`MSG_NOSIGNAL` or ignoring `SIGPIPE`) safely.
2. **Topic index & disconnect cleanup:** map topic names to subscribers cleanly (handle disconnects mid-delivery or unexpected peer exits without dangling pointers).
3. **Consistent shared-memory snapshot:** synchronize multi-counter updates and reads so `status` never observes a torn snapshot (e.g., `delivered` updated without `published`).
4. **Build & tests:** `Makefile` with sanitizer builds and `make test` covering multi-topic routing, slow-subscriber backpressure & drop accounting, disconnect + reconnect cleanup, `status` snapshot verification, and clean `SIGTERM` shutdown leaving zero leaked socket/shm files.

**Scope:** Single broker process, fixed per-subscriber queue limit, drop-on-full policy, counters only in shared memory.

**Sources:** *TLPI* §§5.9, 21.1.3, 53.3, 54.3–54.4, 56.5.5, 63.2.2–63.2.3 · *CII* §8.3 · *OSTEP* Ch. 31 · `man 2 poll` · `man 2 send` · `man 7 unix` · `man 7 shm_overview`
