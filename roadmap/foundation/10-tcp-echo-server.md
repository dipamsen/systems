# F-10 · Multi-Client TCP Echo Server with Message Framing

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build multi-client TCP stream servers in C17 — starting with a loopback greeting and single-client echo, then building a length-prefixed wire encoder and streaming decoder with strict ownership and overflow checks, exploring TCP half-close and `poll`-based backpressure, and combining everything into a multiplexed framed echo server resilient to partial reads, partial writes, and stalled clients.

- **Platform:** Linux (`x86_64`), C17 (`gcc`)
- **Default flags:** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` inside each folder (gitignored)

**Exercises:** [Ex 1 · Loopback TCP](#ex-1--connect-a-tcp-client-and-server-over-loopback) · [Ex 2 · Single-client echo](#ex-2--implement-a-single-client-tcp-echo-server) · [Ex 3 · Frame encoder](#ex-3--encode-length-prefixed-messages-in-network-byte-order) · [Ex 4 · Frame decoder](#ex-4--decode-partial-and-consecutive-length-prefixed-frames) · [Ex 5 · Half-close upload](#ex-5--upload-a-file-over-tcp-and-receive-a-reply-after-half-close) · [Ex 6 · Nonblocking relay](#ex-6--implement-a-nonblocking-tcp-relay-with-poll-and-backpressure) · [Final Project · Framed `poll` server](#final-project--multiplex-framed-tcp-echo-clients-with-poll)

---

## Ex 1 · Connect a TCP client and server over loopback

**Work in:** `ex1-hello/` (`hello_server.c`, `hello_client.c`)

**Goal:** Write `hello-server` (`./build/hello-server <port>`) and `hello-client` (`./build/hello-client <ip> <port>`) over IPv4 TCP on loopback (`127.0.0.1`). The server binds, listens, accepts one connection, sends a fixed greeting (`hello\n`), closes the accepted socket, and exits; the client connects, reads until EOF, writes everything received to `stdout`, and exits.

**Example:**
```console
# Terminal 1
$ ./build/hello-server 9000

# Terminal 2
$ ./build/hello-client 127.0.0.1 9000
hello
```

**Expected behavior:**
- Running `./build/hello-server 9000` and `./build/hello-client 127.0.0.1 9000` prints `hello` on the client terminal and both processes exit `0`.
- Client reads in a loop until `recv` returns `0` (clean EOF), rather than assuming a single `recv` delivers the entire greeting.

**Requirements & edge cases to think about:**
- Enable `SO_REUSEADDR` on the listening socket so restarting on the same port doesn't fail with `EADDRINUSE` during `TIME_WAIT`.
- Loop on short `send`/`write` calls (and retry on `EINTR`) rather than assuming one call sends all bytes.
- Close both the accepted socket and the listening socket cleanly, and handle invalid ports or connection-refused errors with clear messages on `stderr`.

**Scope:** Blocking IPv4 loopback TCP, single connection, fixed greeting.

**Sources:** *TLPI* §§56.2–56.3, 56.5.1–56.5.5, 58.4–58.6, 61.1 · *Kurose & Ross* §§2.7.2, 3.2 · *Beej's Guide to Network Programming* (Socket Calls) · `man 2 socket`, `man 2 recv`, `man 7 ip`

---

## Ex 2 · Implement a single-client TCP echo server

**Work in:** `ex2-echo/` (`echo_server.c`, `echo_client.c`)

**Goal:** Write a single-client-at-a-time TCP echo server (`./build/echo-server <port>`) that loops accepting clients sequentially and echoes back every byte each client sends until EOF, paired with a client (`./build/echo-client <ip> <port>`) that sends test chunks, reads back the exact byte count, and verifies the echoed bytes match.

**Example:**
```console
# Terminal 1
$ ./build/echo-server 9000

# Terminal 2
$ ./build/echo-client 127.0.0.1 9000 red blue
sent 7 bytes, received 7 bytes: OK (redblue)
```

**Expected behavior:**
- Sending `red` and `blue` in two separate writes yields `redblue` back regardless of how TCP splits or coalesces reads on either side.
- After the first client disconnects, the server keeps its listening socket open and serves a second client without restarting.

**Requirements & edge cases to think about:**
- Use a small receive buffer (e.g., 16 or 64 bytes) and a short-write helper that advances by the actual byte count returned by `send()` — never retry from offset `0`.
- Ignore `SIGPIPE` (or pass `MSG_NOSIGNAL`) so a client disconnecting mid-echo does not crash the server process.
- Keep the listening fd distinct from the accepted client fd, closing only the client fd when `recv()` returns `0`.

**Scope:** One client at a time, blocking I/O, raw byte stream (no message framing yet).

**Sources:** *TLPI* §§56.5.2, 56.5.5, 61.1 · `man 2 accept`, `man 2 send`

---

## Ex 3 · Encode length-prefixed messages in network byte order

**Work in:** `ex3-frame-encode/` (`frame_encode.c`)

**Goal:** Build a length-prefixed frame encoder (`./build/frame-encode`) that reads a payload from `stdin` (or a file argument) and writes a 4-byte unsigned big-endian (network byte order) length prefix followed immediately by the raw payload bytes to `stdout`. The length excludes the 4-byte header itself and must be within `0..65536`.

**Example:**
```console
$ printf 'Hi' | ./build/frame-encode | od -An -tx1
 00 00 00 02 48 69
$ printf '' | ./build/frame-encode | od -An -tx1
 00 00 00 00
$ head -c 256 /dev/zero | ./build/frame-encode | head -c 4 | od -An -tx1
 00 00 01 00
```

**Expected behavior:**
- `Hi` encodes to `00 00 00 02 48 69` (6 bytes total).
- An empty payload encodes to `00 00 00 00` (4 bytes total).
- A 256-byte payload begins with header `00 00 01 00`; payloads larger than `65536` bytes are rejected with a non-zero exit code and error on `stderr`.

**Requirements & edge cases to think about:**
- Serialize the 4 header octets explicitly (bit shifts or `htonl` + `memcpy` into a 4-byte buffer) — never dump a C struct directly onto the wire or rely on packed-struct extensions.
- Treat payloads as arbitrary binary bytes (embedded `NUL` bytes are valid).
- Save the empty frame, `"Hi"`, and 256-byte frame outputs as fixed test vectors for Ex 4.

**Scope:** Local file / `stdin` → `stdout` encoder only (no sockets), payload lengths `0..65536`.

**Sources:** *TLPI* §§56.5.4, 59.2–59.3 · *CS:APP* §3.9.1 · *Kurose & Ross* §3.5.1 · RFC 9293 §3.7 · `man 3 byteorder`

---

## Ex 4 · Decode partial and consecutive length-prefixed frames

**Work in:** `ex4-frame-decode/` (`frame_decode.c`, `frame_decode.h`, `test_decode.c`)

**Goal:** Implement a stateful streaming frame decoder that accepts arbitrary input slices (from 1 byte up to multiple concatenated frames), validates the 4-byte big-endian length against the `65536`-byte maximum *before* allocating, stores each decoded frame in a single heap allocation using a **flexible array member** (`uint32_t len; uint8_t data[];`), and hands ownership of each completed frame to a caller-supplied callback. Report malformed lengths and truncated trailing input cleanly.

**Example:**
```console
$ ./build/test-decode
split-chunks (00 00 | 00 02 48 | 69): PASS (1 frame: "Hi")
all-byte-splits (256-byte frame): PASS
empty-frame (00 00 00 00): PASS
two-frames-in-one-chunk (live simultaneously): PASS
oversized-length (65537): PASS (rejected before allocation)
truncated-eof: PASS (error reported, partial freed)
unaligned-buffer (+1 offset): PASS
```

**Expected behavior:**
- Feeding `00 00`, then `00 02 48`, then `69` emits nothing on the first two calls and delivers `"Hi"` on the third.
- Feeding two concatenated frames delivers both to the callback while keeping the first frame alive and valid as the second is decoded; caller prints both in order and frees them cleanly.
- Feeding a valid frame one byte at a time — and across every possible two-piece split — reproduces the exact same output as feeding it in one chunk.
- Declared lengths `> 65536` fail immediately *before* allocating payload storage; ending the stream mid-header or mid-payload reports a truncation error and frees any partial frame.

**Requirements & edge cases to think about:**
- Start a test frame 1 byte into a larger buffer and decode the 4-byte header safely from `uint8_t` bytes (or `memcpy` + `ntohl`) — never cast an unaligned pointer to `uint32_t *`!
- Check for integer overflow before computing `sizeof(struct frame) + len`, and handle zero-length frames (`00 00 00 00`) without indexing `data[0]` (callback still takes ownership and frees the frame).
- Write a quick random/mutation fuzz test loop in `test_decode.c` feeding thousands of random and mutated byte splits under ASan/UBSan to verify zero crashes, out-of-bounds accesses, or leaks.

**Scope:** In-memory streaming decoder + comprehensive unit & fuzz tests under ASan/UBSan (no sockets).

**Sources:** *TLPI* §§59.3, 61.1 · *CS:APP* §§2.3.1, 2.3.4 · *CII* §2.4 · *Beej's Guide to C* §20.4 · *Modern C* §§12.5–12.7 · *Beej's Guide to Network Programming* Ch. 7 · *The Fuzzing Book* (A Simple Fuzzer) · RFC 9293 §3.7 · `man 3 byteorder`

---

## Ex 5 · Upload a file over TCP and receive a reply after half-close

**Work in:** `ex5-upload/` (`upload_sender.c`, `upload_receiver.c`)

**Goal:** Write an uploader (`./build/upload-sender <host> <port> <file>`) using `getaddrinfo` and a receiver (`./build/upload-receiver <port>`). The sender streams the entire file over TCP, performs a **TCP half-close** (`shutdown(fd, SHUT_WR)`) to signal end-of-file without closing the receive side, and reads back a receipt (`received <N>\n`) that the receiver sends upon seeing EOF.

**Example:**
```console
# Terminal 1
$ ./build/upload-receiver 9001

# Terminal 2
$ head -c 700 /dev/urandom > sample.bin
$ ./build/upload-sender localhost 9001 sample.bin
received 700
```

**Expected behavior:**
- Uploading a 700-byte file and half-closing the write side causes the receiver to detect EOF, reply `received 700\n` over the same connection, and close cleanly; the sender prints `received 700`.
- Works with hostnames like `localhost` (iterating through `getaddrinfo` results so both IPv4 `127.0.0.1` and IPv6 `::1` are handled cleanly).

**Requirements & edge cases to think about:**
- Always iterate over the linked list returned by `getaddrinfo` until `connect` succeeds (the first address returned for `localhost` may not match the family the receiver bound!), and always call `freeaddrinfo`.
- Handle short writes when uploading the file and distinguish clean EOF (`recv() == 0`) from errors (`recv() < 0`).
- Optionally capture one loopback transfer with `tcpdump -i lo port 9001` or Wireshark to compare application `write`/`send` sizes against actual TCP segment boundaries and observe the `FIN` half-close.

**Scope:** One file upload per connection over loopback (IPv4 and optionally IPv6); packet capture optional.

**Sources:** *TLPI* §§56.5.1–56.5.5, 59.10.1, 61.1–61.2, 61.6.5–61.6.6, 61.8 · *Kurose & Ross* §3.5.2 · *Beej's Guide to Network Programming* (Client-Server Background) · RFC 9293 §3.7 · `man 3 getaddrinfo`, `man 2 shutdown`, `man 2 send`, `man 2 recv`

---

## Ex 6 · Implement a nonblocking TCP relay with `poll` and backpressure

**Work in:** `ex6-relay/` (`relay.c`, `test_relay.c`)

**Goal:** Build a single-threaded nonblocking TCP relay (`./build/relay <listen_port> <dst_host> <dst_port>`) using `poll` that forwards raw bytes from multiple concurrent senders to a downstream slow reader. Enforce **backpressure** with hysteresis: pause reading from senders when queued outbound bytes reach `64 KiB` (`65536`), resume reading only when queued bytes drop strictly **below `32 KiB`** (`< 32768`), and close idle/stalled connections that make no progress past a monotonic deadline.

**Example:**
```console
$ ./build/relay 9002 127.0.0.1 9003
[relay] listening on 127.0.0.1:9002 -> 127.0.0.1:9003 (high=65536 low=32768 idle=5000ms)
[relay] queued=65536B -> pausing sender POLLIN
[relay] queued=32768B -> still paused
[relay] queued=32767B -> resuming sender POLLIN
```

**Expected behavior:**
- When queued bytes hit `65536`, the relay removes `POLLIN` interest on senders so memory stays bounded instead of growing without limit.
- Draining exactly `32768` bytes leaves `32768` bytes queued — reads remain **paused**; draining one more byte (`32767` remaining) re-enables `POLLIN`!
- A connection that stops making progress beyond the configured idle timeout is closed cleanly using `CLOCK_MONOTONIC` deadlines.

**Requirements & edge cases to think about:**
- Explicitly set `O_NONBLOCK` via `fcntl` on every socket returned by `accept()` (on Linux, accepted sockets do not inherit `O_NONBLOCK` from the listener), and loop `accept()` until `EAGAIN`/`EWOULDBLOCK`.
- Request `POLLOUT` **only** while outbound bytes are waiting to be sent — leaving `POLLOUT` enabled on idle sockets causes `poll()` to spin at 100% CPU.
- If `poll()` reports both `POLLIN` and `POLLHUP`, drain all readable bytes with `recv()` before closing on EOF (`0`).
- Ignore `SIGPIPE` (or use `MSG_NOSIGNAL`), treat `EAGAIN`/`EWOULDBLOCK` as normal nonblocking pauses (not stream errors), and compute `poll()` timeout from absolute `CLOCK_MONOTONIC` deadlines so unrelated wakeups don't reset idle timers.

**Scope:** Single-threaded, nonblocking raw-byte TCP relay using `poll`, fixed hysteresis watermarks, and monotonic idle deadlines.

**Sources:** *TLPI* §§5.3, 5.9, 23.5.1, 56.5.2, 61.1, 61.11, 63.2.2–63.2.3 · *Kurose & Ross* §3.5.5 · *Systems Performance* §10.3.6 · `man 2 poll`, `man 2 accept`, `man 2 fcntl`, `man 2 clock_gettime`, `man 7 tcp`

---

## Final Project · Multiplex framed TCP echo clients with `poll`

**Work in:** `framed-echo/` (`buffer.h`, `buffer.c`, `frame.h`, `frame.c`, `server.c`, `test_client.c`, `Makefile`)

**Goal:** Build a small reusable growable byte buffer (`buffer.h`/`buffer.c` with `data`, `len`, `cap` and checked capacity growth — or reuse yours from F-2) alongside your Ex 4 streaming frame decoder (`frame.h`/`frame.c`), and build **`build/framed-echo`** (`./build/framed-echo <port>`), a single-threaded `poll`-multiplexed TCP server that decodes and echoes length-prefixed frames across multiple concurrent connections. Maintain independent per-connection decoder state and bounded outbound queues, enforce both per-client and global buffered-byte limits with backpressure and stall deadlines, and handle half-close (`SHUT_WR`) by flushing already-accepted replies before closing.

**Example:**
```console
# Terminal 1
$ ./build/framed-echo 9000

# Terminal 2 (automated stress client)
$ ./build/test-client 127.0.0.1 9000
fast-sender (500 frames, binary payloads): PASS
byte-by-byte-header (1B writes): PASS
stalled-client + active-client ("Hi" echoed promptly): PASS
backpressure-cap + resume: PASS
half-close-drain (queued replies flushed before close): PASS
```

**Expected behavior:**
- While one client stops reading (filling its outbound cap and triggering backpressure / stall timeout), a second client trickling a header one byte at a time and a third active client sending `"Hi"` both receive exact framed replies promptly without blocking.
- When a client half-closes (`shutdown(SHUT_WR)`), the server finishes sending all already-decoded replies queued for that client before closing the connection.
- Malformed frames (e.g., declared length `> 65536`) disconnect only the offending client cleanly without affecting other clients or leaking memory.

**Requirements:**
1. **Reusable components & callback ownership:** wire the frame decoder callback with the connection struct as its `void *ctx`; transfer each completed frame into that connection's outbound queue and reclaim each frame once its final byte is sent or the connection is discarded.
2. **Independent state & partial I/O:** each connection tracks its own partial header/body decoder state, outbound frame queue, and current unsent byte offset; monitor `POLLOUT` only while outbound data remains.
3. **Fairness, bounds & deadlines:** enforce both a per-connection outbound cap (pausing `POLLIN` on that connection until it drains below the low watermark) and a global buffered-byte limit across all connections, plus a `CLOCK_MONOTONIC` progress deadline to evict permanently stalled peers.
4. **Build, regression test & verification:** `Makefile` with normal and ASan/UBSan builds + `make test` covering fast senders, 1-byte header splits, arbitrary binary payloads (including `0`-byte frames and embedded `NUL`s), stalled readers alongside active clients, half-close draining, and a dedicated partial-write boundary regression test with zero leaks or `SIGPIPE` crashes.

**Scope:** Loopback TCP, single thread, `poll`, fixed per-client and global queue limits, binary-safe length-prefixed framing (`0..65536` bytes).

**Sources:** *TLPI* §§59.3, 61.1, 61.6.5–61.6.7, 63.2.3 · *Kurose & Ross* §3.5.5 · *Site Reliability Engineering* Ch. 22 (Queue Management) · *Beej's Guide to Network Programming* Ch. 7 · RFC 9293 §3.7 · `man 2 poll`, `man 2 send`, `man 2 shutdown`, `man 2 clock_gettime`, `man 7 tcp`
