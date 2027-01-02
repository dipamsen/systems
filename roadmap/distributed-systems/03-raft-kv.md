# DIST-3 · Raft Consensus for a Replicated Key-Value Store

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Implement the **Raft consensus algorithm** in C++20 as an explicit message-passing state machine over a controllable transport — starting with term-based leader elections and split-vote recovery, adding `AppendEntries` log matching and Figure-8-safe commitment, persisting `(currentTerm, votedFor, log[])` across crashes with up-to-date log voting checks, and building `raftkv` for linearizable, deduplicated key-value operations across leader changes and partitions.

- **Platform:** Linux (`x86_64`), C++20 (`g++`)
- **Default flags:** `g++ -std=c++20 -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Leader elections](#ex-1--simulate-raft-leader-elections) · [Ex 2 · Log replication & commit](#ex-2--replicate-and-commit-raft-log-entries) · [Ex 3 · Crash recovery & log freshness](#ex-3--recover-raft-state-across-crashes-and-leadership-changes) · [Final Project · `raftkv`](#final-project--implement-linearizable-key-value-operations-with-raft)

---

## Ex 1 · Simulate Raft leader elections

**Create:** `raft_elect.cpp`

**Goal:** Model each Raft node as a deterministic state machine (`Follower`, `Candidate`, `Leader`) driven strictly by timer ticks and explicit RPC messages (`RequestVote`, `RequestVoteReply`, `AppendEntries` heartbeats) routed through a simulated transport that can drop, delay, duplicate, or partition messages. Verify majority election in a 3-node cluster with 1 node partitioned, split-vote resolution, a 2-vs-3 partition in a 5-node cluster, and stale-leader step-down on higher terms.

**Example:**
```console
$ ./build/raft_elect
[3-node, C partitioned] A starts term 1 -> B grants vote -> A becomes LEADER (2/3)
[3-node, split vote]    A,B,C vote for self in term 1 -> staggered timeout -> B wins term 2
[3-node, dup vote]      replaying B's RequestVoteReply never counts twice (distinct voters only)
[5-node, {A,B} | {C,D,E}] minority {A,B}: 0 leaders; majority {C,D,E}: D elected term 2 -> heal -> stale leader steps down
```

**Expected behavior:**
- With 1 of 3 nodes disconnected, the remaining 2 form a majority and elect one leader; splitting 5 nodes into `{2}` and `{3}` allows a leader **only** on the 3-node side.
- When all 3 nodes time out simultaneously and vote for themselves, staggered seeded election timeouts resolve the split vote in a subsequent term.
- Replaying the same `RequestVoteReply` never grants a duplicate vote; seeing any RPC or reply with `term > currentTerm` immediately converts the node to `Follower`, updates `currentTerm`, and clears `votedFor`.

**Requirements & edge cases to think about:**
- Track granted votes as a **set of distinct voter IDs** per term (never an integer counter that a duplicated reply can inflate!).
- Grant at most **one** vote per term per node (`votedFor == NONE || votedFor == candidateId`), and ignore stale replies from older terms (`reply.term < currentTerm`).
- Keep the transport interface clean (`send(msg)` / `step(tick)`) so later exercises and deterministic fault tests can replay runs from a fixed seed.

**Scope:** Empty logs, fixed 3-node and 5-node clusters, seeded timeouts, periodic heartbeats, in-memory state.

**Sources:** *DDIA* Ch. 8 (Timeouts), Ch. 9 (Fault-Tolerant Consensus) · Raft Paper (§§5.2, 5.4.1, 5.6, Figure 2) · etcd `raft` State Machine

---

## Ex 2 · Replicate and commit Raft log entries

**Create:** `raft_log.cpp`

**Goal:** Give every Raft node a 1-indexed log of `(index, term, command)` entries and implement full `AppendEntries` replication, `prevLogIndex`/`prevLogTerm` prefix matching, follower conflict truncation, leader `nextIndex[]`/`matchIndex[]` tracking, and **current-term majority commitment** (Raft §5.4.2). Apply committed entries in strict index order and propagate `leaderCommit` on both appends and heartbeats.

**Example:**
```console
$ ./build/raft_log
partition C -> A(leader, term 1) & B replicate idx=1 "put red 1" -> commitIndex=1, applied on A,B
reconnect C (has conflicting uncommitted suffix at idx=1 term 0):
  AppendEntries(prev=0) -> C truncates conflict, appends idx=1 term 1 -> applied once
resend AppendEntries(idx=1) twice -> C stays idempotent (still applied once)
```

**Expected behavior:**
- Disconnecting `C`, `A` and `B` commit `put red 1`; reconnecting `C` and resending the final `AppendEntries` twice causes all three nodes to apply `put red 1` **exactly once**.
- When a follower rejects `AppendEntries` due to a `prevLogIndex`/`prevLogTerm` mismatch, the leader backs up `nextIndex[follower]` until the matching prefix is found, and the follower truncates **only** the conflicting uncommitted suffix (never truncating an already-matching prefix on a stale/reordered duplicate RPC!).

**Requirements & edge cases to think about:**
- **Raft §5.4.2 / Figure 8 rule:** a leader may advance `commitIndex` to `N` by counting `matchIndex[]` replicas **only when `log[N].term == currentTerm`** (older-term entries are committed indirectly once a current-term entry after them commits!).
- **Idempotency trap on out-of-order `AppendEntries`:** if an older `AppendEntries` carrying a prefix arrives after a longer valid append, do **not** blindly truncate entries past the end of the shorter RPC — only truncate when an existing entry conflicts (`same index, different term`)!
- Include `leaderCommit` in heartbeats so idle followers learn of commits without waiting for another write.

**Scope:** Fixed leader, 3-node cluster, conflicting uncommitted suffixes, idempotent duplicate delivery, in-memory logs.

**Sources:** *DDIA* Ch. 5 (Replication Logs), Ch. 9 (Total Order Broadcast) · Raft Paper (§5.3, §5.4.2, Figure 2, Figure 8)

---

## Ex 3 · Recover Raft state across crashes and leadership changes

**Create:** `raft_recover.cpp`

**Goal:** Persist Raft's three durable fields — **`currentTerm`**, **`votedFor`**, and **`log[]`** — in per-node state directories (`fsync`-ed atomically *before* sending any RPC reply!), and enforce Raft's **up-to-date log freshness rule** in `RequestVote`. Test isolating a leader after an uncommitted local append, electing a new leader on the majority side, crashing and restarting the old leader, and verifying full log reconciliation.

**Example:**
```console
$ ./build/raft_recover
A(leader, term 1) commits idx=1 "k=1", then isolated & appends uncommitted idx=2 "k=stale"
majority {B,C}: B elected leader (term 2), commits idx=2 "k=2"
stale-log candidate test: node missing idx=2 rejected by B & C (log freshness rule)
crash & restart voter B in term 2: votedFor persisted -> refuses second vote in term 2
restart & reconnect A: A steps down, truncates uncommitted idx=2 "k=stale", converges to [idx=1 k=1, idx=2 k=2]
```

**Expected behavior:**
- Every acknowledged committed write survives leader isolation, crashes, and restarts; an uncommitted write present only on an isolated old leader is cleanly overwritten upon reconnection.
- A candidate whose log is less up-to-date than a voter's log (comparing `lastLogTerm` first, then `lastLogIndex` on a tie) cannot win that voter's vote — even if the candidate carries a higher election term!
- A restarted node remembers its durable `(currentTerm, votedFor)` and never grants two votes in the same term.

**Requirements & edge cases to think about:**
- Persist `(currentTerm, votedFor)` atomically (e.g., temp file + `fsync` + `rename` + dir `fsync`, or checksummed journal record + `fsync`) **strictly before** sending `RequestVote`, `RequestVoteReply`, or `AppendEntriesReply`! If storage fails, stop that node without replying.
- Handle truncated/torn tails in a node's durable log cleanly on restart (as in DIST-1 Ex 2), and rebuild volatile state (`commitIndex = 0`, `lastApplied = 0`) cleanly from the log.

**Scope:** 3 local per-node storage directories, full Raft persistence + log-freshness voting, crash/restart recovery (no log compaction or dynamic membership).

**Sources:** *DDIA* Ch. 5 (Node Outages), Ch. 9 (Fault-Tolerant Consensus) · Raft Paper (§§5.4.1–5.4.3, Figure 2) · `man 2 fsync`

---

## Final Project · Implement linearizable key-value operations with Raft

**Work in:** `raftkv/` (`raft.hpp/.cpp`, `storage.hpp/.cpp`, `transport.hpp/.cpp`, `kv_sm.hpp/.cpp`, `main.cpp`, `test_raftkv.cpp`, `Makefile`)

**Goal:** Build **`build/raftkv`**, a 3-node replicated key-value service (`put`, `get`, `delete`) layered over your persistent Raft engine and pluggable transport. Route client commands to the current leader, replicate `(client_id, req_id, op)` through the Raft log (including **reads** so stale isolated leaders cannot serve non-linearizable reads!), store `(client_id -> last_req_id, last_reply)` inside the replicated state machine, and verify safety and progress across dropped replies, leader failovers, partitions, and restarts.

**Example:**
```console
$ ./build/test_raftkv
1. drop reply + leader failover + retry (same req_id): original reply returned, 1 logical apply (OK)
2. minority partition write & read: blocked / NOT confirmed on minority (OK)
3. stale follower read vs Raft-logged read: stale observation classified vs linearizable read (OK)
4. partition leader -> elect new leader -> commit -> heal & restart old leader: committed prefixes match 100% (OK)
```

**Expected behavior:**
- Dropping a reply after a write commits, changing leaders, and retrying with the same `(client_id, req_id)` returns the original reply without applying the command twice.
- An isolated minority (including a partitioned former leader!) cannot commit a new write or complete a linearizable read.
- **Boundary check:** partition the leader from both peers, elect a new leader on the majority side, commit an update, reconnect and restart the old leader — verify all three nodes have byte-identical committed prefixes before checking client-visible replies.

**Requirements:**
1. **Linearizable reads & replicated dedup:** append `get` operations through the Raft log (so an isolated old leader cannot answer with stale state — also demonstrate a direct stale follower read in a test to contrast!), and update the per-client deduplication table deterministically inside the state machine's `apply()` loop so every replica holds the exact same cached replies after failover.
2. **State-machine safety assertion:** on every test run, continuously assert Raft's State Machine Safety invariant — no two nodes ever apply different commands at the same log index, and at most one leader exists per term!
3. **Pluggable transport boundary:** keep the Raft state machine and `raftkv` server decoupled from real sockets via an abstract transport interface so DIST-5's deterministic simulator can drive it directly without modifying Raft logic.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering Ex 1–3 unit tests, Figure-8 commit safety, dropped-reply failover retries, minority read/write rejection, leader partition + restart convergence, and zero leaks.

**Scope:** Fixed 3-node cluster, one outstanding request per client, logged reads, crash recovery via per-node persistent directories (no snapshotting or dynamic membership changes).

**Sources:** *DDIA* Ch. 9 (Linearizability & Consensus), Ch. 12 · Raft Paper (§8, Figure 2, Figure 3) · MIT 6.5840 · Jepsen (Linearizability)
