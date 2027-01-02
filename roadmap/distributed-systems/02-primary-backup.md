# DIST-2 · Primary-Backup Key-Value Replication

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Replicate a durable key-value store across fixed primary and follower processes in C++20 — starting with crash-safe idempotent request deduplication, streaming ordered journal replication with disconnect catch-up, injecting repeatable delays/drops/partitions via a fault relay, and testing ambiguous timeout outcomes across a replicated primary-backup KV service.

- **Platform:** Linux (`x86_64`), C++20 (`g++`), loopback TCP processes
- **Default flags:** `g++ -std=c++20 -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` inside each folder (gitignored)

**Exercises:** [Ex 1 · Idempotent deduplication](#ex-1--deduplicate-retried-counter-updates-with-request-ids) · [Ex 2 · Journal replication](#ex-2--replicate-a-journal-from-a-primary-to-a-follower) · [Ex 3 · Fault relay & retries](#ex-3--test-client-retries-with-delayed-and-lost-replies) · [Final Project · Replicated KV](#final-project--replicate-a-key-value-service-and-test-ambiguous-write-outcomes)

---

## Ex 1 · Deduplicate retried counter updates with request IDs

**Work in:** `ex1-dedup/` (`counter_server.cpp`, `counter_client.cpp`)

**Goal:** Build a durable counter service that accepts `(client_id, req_id, delta)`, persists the counter update **and** its `(client_id, req_id -> result)` deduplication record together atomically in one journal record, and returns the cached result without re-applying `delta` if the same `(client_id, req_id)` is retried — even after dropping the first reply and restarting the server process.

**Example:**
```console
$ ./build/counter_client --client c1 --req 7 --add 3 --drop-reply
[timeout: reply dropped after server persisted]
# restart counter_server from same journal
$ ./build/counter_client --client c1 --req 7 --add 3
result=13 (deduplicated: cached reply)
$ ./build/counter_client --client c1 --req 8 --add 2
result=15 (applied)
```

**Expected behavior:**
- Starting at `10`, request `(c1, 7, +3)` produces `13`; dropping the reply, restarting the server, and retrying `(c1, 7, +3)` returns `13` again instead of `16`.
- A new request `(c1, 8, +2)` advances the counter to `15`.
- Reusing an already-seen `(client_id, req_id)` with a **different** payload (`delta`) triggers an explicit error/conflict response rather than silently corrupting state.

**Requirements & edge cases to think about:**
- Store the mutation (`delta` / new value) and `(client_id, req_id, result)` in the **same** checksummed, `fsync()`-ed journal record so a crash can never persist the counter change while forgetting that `req_id` already ran!
- Support one outstanding request per client (`last_req_id` + cached reply per `client_id`), and reject stale/older `req_id < last_req_id` explicitly.

**Scope:** Single durable counter server, one outstanding request per client, atomic effect + dedup persistence.

**Sources:** *DDIA* Ch. 7 (ACID), Ch. 8 (Timeouts), Ch. 12 (End-to-End Argument) · *OSTEP* §42.3 · Raft Paper (§8: Client Interaction) · AWS Builders' Library (Idempotent APIs) · RFC 9110 §9.2.2

---

## Ex 2 · Replicate a journal from a primary to a follower

**Work in:** `ex2-repl/` (`primary.cpp`, `follower.cpp`)

**Goal:** Stream numbered length-prefixed journal records (4-byte big-endian length + framed record payload, as in F-10) over loopback TCP from a **primary** process to a **follower** process. Track `received`, `durable` (`fsync`-ed), and `confirmed` sequence positions separately; when the follower disconnects and reconnects, resume cleanly at `confirmed + 1`, reject sequence gaps, and ignore duplicate resends without appending a second copy.

**Example:**
```console
$ ./build/follower --port 9101 --dir /tmp/fol
[follower] confirmed seq=40 (durable=40)
# disconnect & reconnect
[primary]  follower handshake: last_durable=40 -> streaming from seq=41
[follower] duplicate seq=40 received -> acked without re-appending
[follower] seq=43 received while expecting 41 -> GAP rejected
```

**Expected behavior:**
- After confirming sequence `40` and reconnecting, the follower requests and receives `41` next.
- Re-sending sequence `40` (e.g., after a lost ACK) is acknowledged idempotently without writing a duplicate record to the follower's journal.
- Sending out-of-order sequence `43` when `41` is expected is rejected cleanly (ordered prefix catch-up only).

**Requirements & edge cases to think about:**
- Only advance `durable_seq` and send the confirmation ACK *after* the complete record is written and `fsync()`-ed on the follower (distinguish `received` bytes in RAM from `durable` bytes on disk).
- Retain each record on the primary until its storage result is known, and decode TCP streams incrementally so partial/coalesced frames never corrupt record boundaries.

**Scope:** Fixed primary and single follower, ordered append-only stream over loopback TCP.

**Sources:** *DDIA* Ch. 5 (Leaders & Followers, Replication Logs, Sync vs Async), Ch. 11–12 · Raft Paper (§5.3) · MIT 6.5840 · `man 2 fsync`

---

## Ex 3 · Test client retries with delayed and lost replies

**Work in:** `ex3-relay/` (`fault_relay.cpp`, `retry_client.cpp`)

**Goal:** Insert a controllable **fault-injecting TCP/framed relay** between a client and your Ex 1 service that can deterministically drop requests, drop replies, inject fixed delays, or simulate a one-way partition (requests arrive, replies are dropped). Compare immediate retries against **exponential backoff with seeded jitter** and a strict retry budget, logging client attempts vs server-committed operations by `req_id`.

**Example:**
```console
$ ./build/fault_relay --listen 9200 --target 127.0.0.1:9100 --drop-reply 1 --delay-ms 150
$ ./build/retry_client --addr 127.0.0.1:9200 --timeout-ms 100 --max-retries 3 --seed 7
attempt 1 (req=1): TIMEOUT (100ms) -> backoff 42ms
attempt 2 (req=1): OK result=13 (server committed=1, attempts=2)
one-way partition test (3/3 replies dropped): OUTCOME_UNKNOWN after budget exhausted (server committed=1!)
```

**Expected behavior:**
- Delaying a reply past the client timeout triggers retries up to the configured retry budget, clearly reporting total client attempts vs server commits.
- Dropping a **request** before the server vs dropping a **reply** after the server commits produces identical client-side timeout behavior (`OUTCOME_UNKNOWN` if retries exhaust), demonstrating what a timeout alone can and cannot prove!

**Requirements & edge cases to think about:**
- Use a fixed PRNG seed (`--seed`) for jitter so backoff schedules and retry counts are 100% reproducible in tests.
- Distinguish an application deadline expiring while TCP is still retransmitting from a clean connection refusal or reset.

**Scope:** Loopback/in-memory fault relay controlling application-level message delivery, delays, drops, and one-way partitions.

**Sources:** *DDIA* Chs. 8–9 (Unreliable Networks & Linearizability) · *Kurose & Ross* §3.5.3 · *Site Reliability Engineering* Ch. 22 (Retries) · AWS Builders' Library (Timeouts, Retries & Jitter) · RFC 6298 §2

---

## Final Project · Replicate a key-value service and test ambiguous write outcomes

**Work in:** `pbkv/` (`journal.hpp/.cpp`, `framing.hpp/.cpp`, `primary.cpp`, `follower.cpp`, `client.cpp`, `relay.cpp`, `test_pbkv.cpp`, `Makefile`)

**Goal:** Combine durable checksummed KV storage (`put`, `get`, `delete`, as in DIST-1), atomic `(client_id, req_id -> reply)` deduplication, framed journal replication, and your fault relay into **`build/pbkv`** (fixed primary + follower). Assign every mutation a strictly increasing log index, state explicitly whether the primary acknowledges writes after **primary-only** or **primary+follower** durability, report follower replication lag (`primary_seq - follower_durable_seq`), serve current reads from the primary, and test crash/restart + dropped-reply + follower-disconnect convergence.

**Example:**
```console
$ ./build/test_pbkv
case 1 (drop reply after persist + primary restart + retry): 1 logical effect, cached reply returned (OK)
case 2 (follower disconnect during 5 puts -> reconnect): lag 5 -> 0, primary & follower byte-identical (OK)
case 3 (one-way partition timeout): client reports UNKNOWN, retry with same req_id resolves exact outcome (OK)
case 4 (positions audit): received >= durable >= applied verified on both nodes (OK)
```

**Expected behavior:**
- Withholding a reply after persistence, restarting the primary, reconnecting the follower, and retrying with the original `(client_id, req_id)` applies **exactly one** logical update and returns the saved answer.
- After reconnecting a disconnected follower, both primary and follower converge to identical live key-value maps and log indices.
- **Boundary check:** withhold a reply after durable write, reconnect the follower, retry with the original request ID, and verify `1` logical effect plus consistent `(received, durable, applied)` counters on both nodes.

**Requirements:**
1. **Explicit durability & consistency contract:** document in code/README which copies must `fsync()` before acknowledging `put`/`delete`, why reads are served from the primary (avoiding stale follower reads), and why fixed-primary replication cannot automatically fail over on primary loss (motivating Raft in DIST-3).
2. **Atomic dedup + replication:** persist `(client_id, req_id, result)` inside the replicated journal entry so deduplication survives both primary restarts and follower catch-up.
3. **Optional snapshot catch-up:** if compaction removes old journal entries a lagging follower still needs, transfer an atomic compacted snapshot at a known log index and resume streaming from `snapshot_index + 1`.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering Ex 1–3 unit tests, dropped-reply retries across primary restart, follower disconnect/reconnect convergence, ambiguous timeout histories, and zero leaks.

**Scope:** Fixed primary + single follower over loopback TCP, `put`/`get`/`delete`, fault relay testing (no automatic leader election yet).

**Sources:** *DDIA* Ch. 5 (Replication Lag, Sync vs Async, Setting Up Followers), Ch. 7–9, Ch. 12 · Raft Paper (§8) · Jepsen (Linearizability) · AWS Builders' Library (Retries & Jitter) · `man 2 fsync`, `man 2 rename`
