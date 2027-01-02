# NET-3 · Event-Driven HTTP/1.1 File Server

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a high-concurrency Linux HTTP/1.1 file server (`tinyhttp`) in C++20 combining an `epoll` event loop with a bounded worker pool — starting with an incremental HTTP/1.1 request parser and safe route-based response builder, exploring level- vs edge-triggered `epoll`, scheduling connection timeouts with a min-heap + `timerfd`, delivering ordered worker completions via `eventfd` with generational connection IDs, and tying everything together with persistent connections and backpressure.

- **Platform:** Linux (`x86_64`), C++20 (`g++`), `epoll`, `timerfd`, `eventfd`, POSIX threads (`-pthread`)
- **Default flags:** `g++ -std=c++20 -Wall -Wextra -Werror -g -O0 -pthread` (add `-fsanitize=address,undefined` or `-fsanitize=thread` in separate sanitizer builds; Ex 6 optional links `-lssl -lcrypto`)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · HTTP/1.1 parser](#ex-1--parse-incremental-http11-requests) · [Ex 2 · File responses](#ex-2--generate-http-responses-for-file-requests) · [Ex 3 · `epoll` LT vs ET](#ex-3--compare-level-triggered-and-edge-triggered-epoll) · [Ex 4 · Min-heap & `timerfd`](#ex-4--schedule-connection-deadlines-with-a-min-heap-and-timerfd) · [Ex 5 · `eventfd` completions](#ex-5--deliver-worker-results-to-an-event-loop-with-eventfd) · [Ex 6 · HTTPS verification *(opt)*](#ex-6--verify-an-https-server-certificate-and-hostname-optional) · [Final Project · `tinyhttp`](#final-project--serve-http-files-with-an-event-loop-and-worker-threads)

---

## Ex 1 · Parse incremental HTTP/1.1 requests

**Create:** `http_parse.cpp`

**Goal:** Build a stateful incremental HTTP/1.1 parser (`HttpParser`) that accepts arbitrary byte slices (from 1 byte up to multiple pipelined requests), emits each completed request's method, target, version, and headers upon seeing the `\r\n\r\n` terminator, and preserves any trailing bytes belonging to the next request. Support bodyless `GET` and `HEAD` with a required `Host` header, and reject malformed framing or oversized headers cleanly.

**Example:**
```console
$ printf 'GET / HTTP/1.1\r\nHost: demo.test\r\n\r\nHEAD /a HTTP/1.1\r\nHost: demo.test\r\n\r\n' | ./build/http_parse --chunk 3
req 1: GET / HTTP/1.1 [Host: demo.test]
req 2: HEAD /a HTTP/1.1 [Host: demo.test]
```

**Expected behavior:**
- `GET / HTTP/1.1\r\nHost: demo.test\r\n\r\n` completes at the first blank line (`\r\n\r\n`), regardless of whether fed 1 byte at a time or in one buffer.
- Two pipelined requests in one chunk yield both requests in order without dropping bytes after the first `\r\n\r\n`.
- Missing `Host`, duplicate `Host`, unsupported `Transfer-Encoding` or non-zero `Content-Length`, bare `\n` / malformed request lines, or headers exceeding your configured byte cap are rejected cleanly.

**Requirements & edge cases to think about:**
- Copy owned strings (method, target, needed headers) before compacting or recycling the parser's input buffer so no `std::string_view` outlives the backing buffer.
- Enforce explicit maximum request-line length, header count, and total header size (e.g., `8 KiB`) before growing buffers.
- Add a small mutation/split fuzz loop testing arbitrary split boundaries and malformed headers under ASan/UBSan.

**Scope:** Bodyless `GET` and `HEAD` over HTTP/1.1 with one valid `Host` header; no sockets yet.

**Sources:** *Kurose & Ross* §2.2.3 · *CS:APP* §11.5.3 · *TLPI* §61.1 · *A Tour of C++* §10.3 · *The Fuzzing Book* (A Simple Fuzzer) · RFC 9110 §9.3 · RFC 9112 §§2, 6.3

---

## Ex 2 · Generate HTTP responses for file requests

**Create:** `http_resp.cpp`

**Goal:** Write a response generator (`./build/http_resp <GET|HEAD> <route> <root_dir>`) that resolves `<route>` strictly against a fixed route table mapping known routes to files inside `<root_dir>`, opens the file once, reads its size via `fstat`, and writes a complete binary-safe HTTP/1.1 response (`200 OK`, `404 Not Found`, or `405 Method Not Allowed`) to `stdout`.

**Example:**
```console
$ ./build/http_resp GET / ./www
HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 5\r\n\r\nhello
$ ./build/http_resp HEAD / ./www
HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 5\r\n\r\n
$ ./build/http_resp GET /../etc/passwd ./www
HTTP/1.1 404 Not Found\r\nContent-Type: text/plain\r\nContent-Length: 9\r\n\r\nnot found
```

**Expected behavior:**
- When `/` maps to a 5-byte file, `GET /` sends `Content-Length: 5` plus the 5 bytes; `HEAD /` sends the **exact same headers** (`Content-Length: 5`) with **0** body bytes.
- Unknown routes (including path-traversal attempts like `/../etc/passwd`) cannot open arbitrary files and return `404 Not Found`.

**Requirements & edge cases to think about:**
- Call `fstat(fd, &st)` on the already-opened file descriptor (checking `S_ISREG(st.st_mode)`) and stream from that exact fd so the file size matches the bytes sent without TOCTOU races.
- Handle binary files containing embedded `0x00` bytes cleanly (never treat file bodies as NUL-terminated strings).
- Run as an ordinary unprivileged user with `<root_dir>` separate from the source/working directory.

**Scope:** Fixed route table, a few static `Content-Type` values, `GET`/`HEAD` responses to `stdout` (no sockets yet; `sendfile(2)` is an optional optimization for the final server).

**Sources:** *Kurose & Ross* §2.2.3 · *CS:APP* §11.5.3 · *TLPI* §§14.4, 15.1, 61.4 · RFC 9110 · RFC 9112 §6.3 · `man 2 stat`, `man 2 sendfile`

---

## Ex 3 · Compare level-triggered and edge-triggered `epoll`

**Create:** `epoll_modes.cpp`

**Goal:** Watch multiple nonblocking Linux pipes with `epoll_create1` / `epoll_ctl` / `epoll_wait`, directly comparing **level-triggered (LT)** vs **edge-triggered (`EPOLLET`)** readiness notifications when only a prefix of buffered bytes is read. Also demonstrate batched-event invalidation by closing and immediately reopening a pipe fd mid-batch while tagging each registration with a unique generational connection ID in `epoll_event.data.u64`.

**Example:**
```console
$ ./build/epoll_modes
[LT] write 10B -> read 2B -> next epoll_wait: READY immediately (8B remaining)
[ET] write 10B -> read 2B -> next epoll_wait(timeout=50ms): TIMEOUT (must drain to EAGAIN!)
[ET] drain loop -> read remaining 8B until EAGAIN -> next write triggers READY
[stale-batch] event 0 closes fd=5 & opens new fd=5 (conn_id 1 -> 2) -> event 1 (conn_id=1) safely ignored
```

**Expected behavior:**
- Writing `10` bytes to a pipe and reading only `2`: LT mode wakes again immediately on the next `epoll_wait` (`8` bytes still readable), whereas ET mode does **not** wake again until new data arrives (proving ET consumers must loop `read()` until `EAGAIN`/`EWOULDBLOCK` or explicitly track unread state).
- Closing fd `k` and reusing fd `k` for a new pipe inside the same `epoll_wait` batch does not deliver a stale queued event to the new connection because `data.u64` carries a unique `conn_id`.

**Requirements & edge cases to think about:**
- Set `O_NONBLOCK` on all pipe endpoints (`pipe2(fds, O_NONBLOCK | O_CLOEXEC)`), and store a monotonic `uint64_t conn_id` (not the raw `int fd`) in `ev.data.u64` to map events safely to live state.
- Compare the same partial-read scenario against `poll()` (which is always level-triggered) so the contrast is concrete.

**Scope:** Single-threaded nonblocking pipes with Linux `epoll` (LT & `EPOLLET`); no network sockets.

**Sources:** *TLPI* §§5.4, 63.1.1, 63.4.2–63.4.4, 63.4.6 · `man 7 epoll`, `man 2 epoll_ctl`, `man 2 epoll_wait`, `man 2 close`

---

## Ex 4 · Schedule connection deadlines with a min-heap and `timerfd`

**Create:** `timers.cpp`

**Goal:** Build a deadline scheduler (`TimerWheel` / `TimerHeap`) backed by a binary min-heap supporting `schedule(id, deadline)`, `cancel(id)`, and `reschedule(id, new_deadline)` with deterministic ordering for ties. Verify all reschedule/cancel semantics against a simulated clock first, then integrate it with a single Linux **`timerfd`** (`CLOCK_MONOTONIC`) watched by `epoll` so the kernel wakes the loop at the exact next heap deadline.

**Example:**
```console
$ ./build/timers
[sim] schedule A@5, B@7; move A->9 -> fire order: B@7, A@9 (OK)
[sim] cancel B before t=7 -> fire order: A@9 (stale B@7 discarded)
[timerfd] scheduled 30ms & 70ms -> woke at 30.2ms (id=1), 70.3ms (id=2)
```

**Expected behavior:**
- Scheduling `A` at tick `5` and `B` at tick `7`, then extending `A` to `9`, fires `B` first (`7`) and `A` second (`9`).
- Cancelling a scheduled timer prevents it from firing even if its stale entry still sits inside the heap (lazy cancellation via per-timer version counter, or eager indexed-heap removal).
- Re-arming the single `timerfd` (`TFD_TIMER_ABSTIME`) whenever the earliest live deadline changes fires every due connection deadline on time without polling in a busy loop.

**Requirements & edge cases to think about:**
- Use `timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC)` and arm with `TFD_TIMER_ABSTIME` so wall-clock jumps or unrelated wakeups never stretch deadlines.
- Always drain the `uint64_t` expiration counter via `read(tfd, &exp, sizeof(exp))` when `timerfd` fires, then pop **all** heap entries with `deadline <= now` before re-arming `timerfd` for the next future entry (or disarming with `{0, 0}` if the heap is empty).
- If using lazy cancellation, cap/compact dead entries if cancelled items accumulate.

**Scope:** Single `timerfd` + binary min-heap tested on both a simulated clock and real `CLOCK_MONOTONIC` intervals (no sockets).

**Sources:** *ODS* §10.1 · *TLPI* §§23.5.1, 23.7 · *A Tour of C++* §16.2 · `man 2 timerfd_create`, `man 2 timerfd_settime`

---

## Ex 5 · Deliver worker results to an event loop with `eventfd`

**Create:** `worker_notify.cpp`

**Goal:** Connect two worker threads to an `epoll`-driven main loop via a bounded work queue, a mutex-protected completion queue, and a Linux **`eventfd`**. Workers execute numbered jobs asynchronously, push owned results to the completion queue, and signal the `eventfd`; the main loop drains completions in request order, skips cancelled jobs, and drops late completions for reused job slots using a monotonic **generation** counter.

**Example:**
```console
$ ./build/worker_notify
submit job 1 (slow), job 2 (fast):
  worker completes job 2 -> held (waiting on job 1)
  cancel job 1           -> job 2 released & delivered immediately!
reuse slot 1 (gen 1 -> gen 2):
  late completion for (slot=1, gen=1) -> DROPPED (stale generation)
  completion for (slot=1, gen=2)      -> DELIVERED
full work queue test: main loop returns BUSY immediately (never deadlocks)
```

**Expected behavior:**
- When job `2` finishes before job `1`, job `2`'s result is held until job `1` either completes or is cancelled; once job `1` is cancelled, job `2` delivers immediately.
- Reusing a cancelled job slot increments its generation so a delayed completion from the previous job is silently ignored.
- Submitting to a **full** bounded work queue returns a nonblocking `BUSY`/backpressure result to the event loop instead of blocking the event loop (which would deadlock because the event loop is the only thread draining completions!).

**Requirements & edge cases to think about:**
- Create with `eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC)`; remember `eventfd` coalesces multiple `write(efd, &one, 8)` increments into a single `uint64_t` count, so on wakeup drain the `eventfd` and pop **all** currently queued items from the completion queue!
- Synchronize completion payloads with a `std::mutex` (never assume `eventfd` alone orders arbitrary heap memory without proper synchronization), and verify cleanly under `-fsanitize=thread`!

**Scope:** Two workers, bounded work and completion queues, `eventfd` wakeup, ordered delivery + generational cancellation (no sockets).

**Sources:** *TLPI* §63.2.3 · *C++ Concurrency in Action* §§3.2.1, 4.1.2, 5.3.3, 5.3.6 · *Effective Modern C++* Items 19–20 · *Site Reliability Engineering* Ch. 22 · `man 2 eventfd`, `man 7 epoll`

---

## Ex 6 · Verify an HTTPS server certificate and hostname *(optional)*

**Create:** `https_client.cpp`

**Goal:** Write a blocking HTTPS test client using **OpenSSL 3** (`-lssl -lcrypto`) against a local loopback TLS terminator (e.g., `openssl s_server` or a reverse proxy in front of your HTTP server) using a dedicated test CA trust store. Perform full certificate-chain **and** hostname verification *before* sending the HTTP request, reporting TLS verification failures separately from HTTP status codes.

**Example:**
```console
$ ./build/https_client --ca test-ca.pem --host demo.local 127.0.0.1 8443 /
TLS verified (demo.local) -> HTTP/1.1 200 OK (5 bytes)
$ ./build/https_client --ca test-ca.pem --host wrong.local 127.0.0.1 8443 /
TLS VERIFY ERROR: hostname mismatch (request NOT sent)
$ ./build/https_client --ca other-ca.pem --host demo.local 127.0.0.1 8443 /
TLS VERIFY ERROR: untrusted issuer (request NOT sent)
```

**Expected behavior:**
- Connecting with the trusted test CA and matching hostname succeeds and returns the exact HTTP response body.
- Supplying a mismatched expected hostname or an untrusted CA aborts during handshake **before** transmitting any HTTP bytes, reporting a distinct TLS error.

**Requirements & edge cases to think about:**
- Call `SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr)`, `SSL_CTX_load_verify_file(ctx, ca_path)`, `SSL_set_tlsext_host_name(ssl, host)` (SNI), **and** `SSL_set1_host(ssl, host)` (actual hostname verification — SNI alone does *not* verify the certificate identity!).
- Handle partial `SSL_read`/`SSL_write` loops and never commit test private keys to version control (`*.key` / disposable `/tmp` certs only).

**Scope:** Blocking OpenSSL 3 client, disposable local test CA/cert, strict verification (no nonblocking TLS or custom crypto).

**Sources:** *Kurose & Ross* §8.6 · RFC 8446 (TLS 1.3) · OpenSSL 3 Docs (`SSL_set1_host`, `SSL_CTX_set_verify`, `ossl-guide-tls-client-block`)

---

## Final Project · Serve HTTP files with an event loop and worker threads

**Work in:** `tinyhttp/` (`http.hpp/.cpp`, `timer.hpp/.cpp`, `workers.hpp/.cpp`, `server.cpp`, `test_tinyhttp.cpp`, `Makefile`)

**Goal:** Build **`build/tinyhttp`** (`./build/tinyhttp --port <port> --root <dir> [--workers N]`), a single-threaded `epoll` HTTP/1.1 static file server offloading file reads to a bounded worker pool. Support persistent keep-alive connections, `GET` and `HEAD` over a fixed route table, `timerfd`-backed idle/slow-client deadlines, `eventfd`-driven completion delivery with generational connection IDs, nonblocking partial-write buffering, and per-client + global backpressure caps.

**Example:**
```console
# Terminal 1
$ ./build/tinyhttp --port 8080 --root ./www --workers 2

# Terminal 2 (automated concurrency test)
$ ./build/test_tinyhttp 127.0.0.1 8080
slow-file + concurrent 404 (second client answered immediately): PASS
keep-alive + HEAD alignment (next GET cleanly framed): PASS
disconnect-during-slow-job + fd-reuse (zero cross-client leak): PASS
backpressure + slow-reader timeout (bounded memory): PASS
```

**Expected behavior:**
- While client 1 waits on a deliberately delayed file job, client 2 requesting an unknown route receives `404 Not Found` promptly without waiting on client 1.
- A persistent connection sending `HEAD /` followed immediately by `GET /` receives exact headers (`0`-byte body for `HEAD`) and a cleanly aligned `GET` response right after.
- **Boundary check:** if client 1 submits a slow file job and disconnects before it completes, and client 2 opens a new connection reusing the exact same socket fd number, client 1's late worker completion is dropped cleanly (never written to client 2!), and the bounded worker queue never deadlocks the event loop.

**Requirements:**
1. **Strict ownership & connection identity:** enqueue owned request structs (never views into a connection's reusable read buffer) tagged with a unique `uint64_t conn_id`; look up `conn_id` on `eventfd` completion and drop any reply whose connection has closed.
2. **Nonblocking I/O, framing & `SIGPIPE`:** ignore `SIGPIPE` (or use `MSG_NOSIGNAL`), track unsent response header/body offsets per connection (enabling `EPOLLOUT` only while data remains), preserve unread bytes for the next keep-alive request, and close cleanly on ambiguous framing.
3. **Bounded queues & timeouts:** enforce explicit caps on queued worker jobs and per-connection/global buffered response bytes (returning `503 Service Unavailable` or pausing reads when saturated — never blocking the `epoll` thread!), and evict idle/stalled clients via your `timerfd` min-heap.
4. **Build & tests:** `Makefile` with normal, ASan/UBSan, and **ThreadSanitizer (`-fsanitize=thread`)** builds + `make test` covering Ex 1–5 unit tests, slow-job + fast-`404` concurrency, `HEAD` + pipelined keep-alive alignment, disconnect + fd-reuse isolation, and bounded-queue backpressure with zero races or leaks.

**Scope:** Loopback Linux HTTP/1.1 (`GET` and `HEAD`), fixed route table, one active in-flight response per connection, `epoll` + `timerfd` + `eventfd` + worker pool.

**Sources:** *Kurose & Ross* §§2.2.2–2.2.3, 3.5.5 · *TLPI* §§23.7, 63.4.3–63.4.4 · *A Tour of C++* §15.3 · *C++ Concurrency in Action* §§2.2, 4.1.2 · *ODS* §10.1 · *Site Reliability Engineering* Ch. 22 · RFC 9110 · RFC 9112 §9.3 · `man 2 epoll_ctl`, `man 2 eventfd`, `man 2 timerfd_create`, `man 2 send`
