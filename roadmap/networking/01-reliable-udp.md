# NET-1 · Reliable File Transfer over UDP

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md) · [Solutions](../../solutions/networking/01-reliable-udp/)

UDP sends individual datagrams that can be lost, duplicated, or reordered. Build a local fault-injecting relay, stop-and-wait ARQ, a selective-repeat sliding window, and a reliable UDP file sender/receiver (`usend` / `urecv`) verified byte-for-byte over loopback.

- **Platform:** Linux (`x86_64`), C17 and POSIX sockets
- **Default flags:** `-std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined -fno-omit-frame-pointer` for sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · UDP echo](#ex-1--implement-a-udp-datagram-echo-service) · [Ex 2 · DNS client](#ex-2--encode-dns-address-queries-and-parse-udp-replies) · [Ex 3 · Fault relay](#ex-3--simulate-udp-loss-delay-and-reordering-with-a-relay) · [Ex 4 · Stop-and-wait](#ex-4--implement-stop-and-wait-retransmission-with-acknowledgements) · [Ex 5 · Sliding window](#ex-5--simulate-a-sliding-window-with-selective-retransmission) · [Final Project · `usend`/`urecv`](#final-project--transfer-files-over-udp-with-a-sliding-window-and-retransmissions)

---

## Ex 1 · Implement a UDP datagram echo service

**Work in:** `ex1-udp-echo/` (`udp_echo_server.c`, `udp_echo_client.c`)

**Goal:** Build a loopback UDP echo server and client:
- **Server (`./build/udp_echo_server <port>`):** bind a UDP socket on `127.0.0.1:<port>`, receive datagrams (up to 1 KiB), print the sender's IP, port, and byte length, and echo the exact payload back to that sender.
- **Client (`./build/udp_echo_client <port> <msg...>`):** send each message argument as its own UDP datagram to `127.0.0.1:<port>`, wait for each echoed reply with a **receive timeout** (e.g., 1 s), verify the reply came from the server, and print the reply.

**Example:**
```console
$ ./build/udp_echo_server 9000 &
$ ./build/udp_echo_client 9000 red blue ""
reply (3 bytes): red
reply (4 bytes): blue
reply (0 bytes):
```
*(Server logs sender address, port, and length for each received datagram.)*

**Expected behavior:**
- Sending `red` then `blue` delivers **two distinct datagrams** (message boundaries are preserved, unlike TCP streams).
- A **0-byte (empty) datagram** is still a valid message and gets echoed back.
- A datagram **larger than the receiver's buffer** is truncated on receive rather than split into a second read.
- With no server listening, the client times out cleanly instead of blocking forever.

**Requirements & edge cases to think about:**
- Observe `MSG_TRUNC` / truncated behavior when sending an oversized payload (> 1 KiB).
- Distinguish receive timeouts (`EAGAIN`/`EWOULDBLOCK`) from real socket errors, and exit non-zero on timeout/error.
- Use `recvfrom` / `sendto` with `sockaddr_in` (or `sockaddr_storage` + `inet_ntop` / `ntohs`) to identify peers cleanly.
- Clean socket cleanup and zero sanitizer errors.

**Scope:** Loopback (`127.0.0.1`), 1 KiB payload limit, receive timeout on client.

**Sources:** *Kurose & Ross* §§2.7.1, 3.2, 3.3 · *TLPI* §§56.6, 59.7 · *Systems Performance* §10.3.4 · `man 7 udp` · `man 2 recvfrom` · `man 2 sendto` · `man 2 setsockopt` · RFC 8085 §3.2

---

## Ex 2 · Encode DNS address queries and parse UDP replies

**Work in:** `ex2-dns/` (`dns_client.c`)

**Goal:** Build a minimal DNS client that encodes a single `A`-record (IPv4 address) query for a hostname and parses a DNS reply packet to print the returned IPv4 address(es).
- **Offline fixture mode (`./build/dns_client --file <reply.bin> <txid_hex> <hostname>`):** parse a saved binary DNS reply and print matching IPv4 addresses.
- **Live UDP mode (`./build/dns_client --server <ip> <port> <hostname>`):** send the encoded query over UDP (with a receive timeout), ignore packets from unrelated senders or with mismatched transaction IDs, and print the returned IPv4 addresses.

**Example & prepared offline fixture:**
Minimal 43-byte RFC 1035 reply for `demo.test` (TXID `0x1234`, compressed answer name `c0 0c`, `A = 192.0.2.10`):
```text
12 34 81 80 00 01 00 01 00 00 00 00
04 64 65 6d 6f 04 74 65 73 74 00 00 01 00 01
c0 0c 00 01 00 01 00 00 00 3c 00 04 c0 00 02 0a
```
```console
$ ./build/dns_client --file fixtures/demo.bin 1234 demo.test
192.0.2.10
$ ./build/dns_client --file fixtures/demo.bin 9999 demo.test   # mismatched TXID → ignored / non-zero
```

**Expected behavior:**
- Prints `192.0.2.10` for the prepared `demo.test` reply, whether parsed from an aligned buffer or a 1-byte offset (`buf + 1`).
- Ignores replies carrying another transaction ID, wrong question, or unrelated sender (live mode).
- Rejects truncated packets and cyclic/self-pointing compression pointers cleanly within a fixed traversal budget.

**Requirements & edge cases to think about:**
- **Wire encoding & byte order:** encode/decode 16-bit and 32-bit fields explicitly in network byte order (big-endian) without unaligned struct casts — test parsing the fixture starting at both an aligned pointer and a **1-byte offset** (`buf + 1`).
- **Length validation:** validate packet length before reading headers, questions, resource records, and `RDLENGTH` so truncated/malformed packets never read out of bounds.
- **DNS labels & name compression:** decode length-prefixed labels and compression pointers (`0xC0` top two bits) with a **strict jump/traversal budget** so a malicious self-pointing or cyclic pointer terminates safely with an error.
- **Header checks:** verify transaction ID, response flag (`QR`), error code (`RCODE`), truncation flag (`TC`), and echoed question before accepting answers.
- Test with: valid single/multiple `A` answers, compressed names, mismatched TXID, truncated packet, self-looping compression pointer, and 1-byte-unaligned buffer under ASan/UBSan.

**Scope:** One `A` question at a time; offline fixture mode + live UDP mode.

**Sources:** *Kurose & Ross* §§2.4.3, 3.3.1 · *TLPI* §§56.5.4, 56.6 · RFC 1035 §§4.1.1, 4.1.4 · RFC 768 · RFC 7766 · `man 3 byteorder`

---

## Ex 3 · Simulate UDP loss, delay and reordering with a relay

**Work in:** `ex3-relay/` (`relay.c`)

**Goal:** Build a deterministic UDP fault-injecting relay sitting between a sender and receiver on loopback (`./build/relay <listen_port> <dst_port> <rules_file>`).
- Forward datagrams from sender → receiver **and** route replies/ACKs from receiver → sender (remembering the sender's address from the first packet).
- Apply a repeatable rule list keyed by **direction** (`fwd` or `rev`) and **1-based arrival index** in that direction: `drop`, `delay <ms>`, or `dup <ms>` (send immediately plus a copy after `<ms>` ms; unspecified packets forward immediately).
- Use a **monotonic clock** (`CLOCK_MONOTONIC`) and a **min-heap / priority queue** of scheduled send deadlines so later datagrams overtake delayed ones without pausing the relay.

**Example:**
Rules file (`rules.txt`):
```text
fwd 2 drop
fwd 3 delay 150
fwd 5 dup 50
```

**Expected behavior:**
Drop `2`, hold `3` until after `4`, and duplicate `5`: sending `1 2 3 4 5` delivers `1 4 3 5 5` identically across repeated runs.

**Requirements & edge cases to think about:**
- **Event loop:** use `poll` (or `epoll`) with timeout computed from the earliest deadline in the min-heap so incoming datagrams are read immediately while due datagrams are flushed on time.
- **Bidirectional rules:** supporting `rev <n> drop` lets you drop specific ACKs in Ex 4 and the Final Project!
- **Bounded delay queue:** enforce a fixed queue cap and drop cleanly if full (no unbounded memory growth).
- **Repeatability:** running the exact same fault script twice produces the exact same delivery order.

**Scope:** Loopback with a bounded delay queue. *(Optional: test across two Linux network namespaces joined by a `veth` pair — see `man 7 network_namespaces`, `man 4 veth`, `man 8 ip-netns`.)*

**Sources:** *ODS* §10.1 (heaps) · *TLPI* §23.5.1 · *Kurose & Ross* §4.1.1 · *Systems Performance* §§10.6.2, 11.3.1 · `man 2 clock_gettime` · `man 2 poll`

---

## Ex 4 · Implement stop-and-wait retransmission with acknowledgements

**Work in:** `ex4-stop-and-wait/` (`saw_send.c`, `saw_recv.c`)

**Goal:** Build a stop-and-wait reliable message sender and receiver over UDP (tested through your Ex 3 relay):
- **`./build/saw_recv <port>`:** receives numbered datagrams, prints each newly received message payload **once**, and sends a matching ACK back to the sender (also re-ACKing duplicates without re-printing them).
- **`./build/saw_send <port> <max_retries> <base_timeout_ms>`:** reads messages (one per line from `stdin`), assigns a session ID and incrementing sequence number, sends one message at a time, and waits for its matching ACK before advancing — retransmitting with timeout backoff up to `<max_retries>`.

*(Design your own fixed network-byte-order binary header carrying packet type, session ID, sequence number, and payload length.)*

**Expected behavior:**
With relay rule `rev 7 drop` (lose **only** the ACK for message `7`): the sender times out and retransmits `7`, the receiver re-ACKs `7` without printing `7` twice, and both sides move on cleanly to `8`.

**Requirements & edge cases to think about:**
- Ignore ACKs with the wrong session ID, wrong peer address, or stale sequence numbers (delayed ACK from an earlier packet).
- Back off the timeout on repeated losses (e.g., doubling up to a cap) and fail cleanly with non-zero exit status when `<max_retries>` is exhausted.
- Test through the relay: dropped data packet, dropped ACK, duplicated data packet, and delayed duplicate ACK.

**Scope:** One unconfirmed message at a time, session ID, timeout backoff, and bounded retries.

**Sources:** *Kurose & Ross* §§3.4.1, 3.5.3, 3.6.1, 3.7.1 · RFC 1350 §5 · RFC 6298 §2 · RFC 8085 §3.1

---

## Ex 5 · Simulate a sliding window with selective retransmission

**Work in:** `ex5-window/` (`window_sim.c`)

**Goal:** Build an in-memory **selective-repeat sliding window simulator** (`./build/window_sim <window_size> <total_msgs>`) with no sockets or file I/O. Read event lines from `stdin` (`ack <seq>` or `timeout <seq>`) and print each transmission action (`send <seq>` / `resend <seq>`) and `done` once all messages are confirmed.

**Example:**
```console
$ printf 'ack 1\nack 3\ntimeout 2\nack 2\nack 4\nack 5\n' | ./build/window_sim 3 5
send 1
send 2
send 3
send 4
resend 2
send 5
done
```

**Expected behavior:**
A window of width `3` starts with `1`, `2`, and `3`. Confirming `1` lets the sender transmit `4`. Confirming `3` while `2` is missing does **not** open a slot for `5`. When `2` times out, resend **only `2`**. Once `2` is confirmed, the window jumps past both `2` and `3`, transmitting `5`.

**Requirements & edge cases to think about:**
- Track per-slot confirmation state across the active window (`[base, base + W)`).
- Ignore duplicate ACKs, out-of-window ACKs, and timeouts for already-acked or unsent sequence numbers without corrupting state.
- Handle `<total_msgs> < <window_size>`, `<total_msgs> == 0`, and invalid arguments cleanly.

**Scope:** Sequence numbers in memory only; per-message ACKs; hold the left edge at the oldest unconfirmed sequence number.

**Sources:** *Kurose & Ross* §§3.4.2, 3.4.4 · RFC 7440 §3 · RFC 8085 §3.3 · RFC 6298 §2

---

## Final Project · Transfer files over UDP with a sliding window and retransmissions

**Work in:** `transfer/` (`usend.c`, `urecv.c`)

**Goal:** Build **`usend`** and **`urecv`** to reliably transfer an arbitrary file over UDP through your fault-injecting relay using your selective-repeat sliding window and session/peer validation, reassembling the file in order so `cmp` finds it byte-for-byte identical:
- **`./build/urecv <listen_port> <output_file>`**
- **`./build/usend <dst_port> <input_file>`** *(plus optional flags for window size, chunk size, timeout, retries)*

**Example:**
```console
$ ./build/urecv 9001 out.bin &
$ ../ex3-relay/build/relay 9000 9001 rules.txt &
$ ./build/usend 9000 in.bin
$ cmp in.bin out.bin && echo identical
identical
```

**Expected behavior:**
Drop chunk `2` once, drop the **final ACK** once, and inject a delayed reply from an earlier session: both programs ignore the stale-session reply, recover from both drops, terminate cleanly, and `cmp` finds identical files.

**Requirements:**
1. **Explicit wire format (your design):** network byte order fields separating packet type (`DATA` / `ACK` / `FIN` or explicit EOF flag), session ID, sequence number, and payload length; validate header, peer, session ID, and window bounds before buffering.
2. **Bounded buffering on both sides:** fixed sender window and fixed receiver out-of-order buffer — never buffer unbounded packets.
3. **Completion & final ACK handling:** handle **empty files (0 bytes)**, files that are an **exact multiple** of the chunk size, and dropping **only the final ACK** (the receiver stays ready long enough to re-ACK duplicates without writing the final chunk twice, and the sender terminates cleanly within its retry budget).
4. **Build & tests:** `Makefile` with sanitizer builds and a `make test` target running automated end-to-end transfers through the relay (empty file, exact multiple of chunk size, binary file, chunk loss, reordering, duplication, final-ACK loss, and stale-session packet injection) verified with `cmp`.

**Scope:** One local transfer at a time over loopback; fixed window size, bounded send rate, and bounded retries.

**Sources:** *Kurose & Ross* §§3.3.1, 3.4.1–3.4.4, 3.5.3 · *TLPI* §§59.2–59.3 · RFC 7440 §3 · RFC 1350 · RFC 6298 §5 · RFC 8085 §§3.2–3.3 · `man 3 byteorder`
