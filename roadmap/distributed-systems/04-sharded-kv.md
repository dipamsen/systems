# DIST-4 · Sharded Key-Value Store with Range Migration

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Partition a replicated key-value store across multiple independent Raft groups in C++20 — starting with consistent-hash ring placement, routing single-key operations with versioned placement tables and leader hints, executing safe paused range migrations that preserve deduplication history, and benchmarking uniform vs hot-key skewed workloads in `shardbench`.

- **Platform:** Linux (`x86_64`), C++20 (`g++`)
- **Default flags:** `g++ -std=c++20 -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Consistent hashing](#ex-1--assign-keys-to-shards-with-consistent-hashing) · [Ex 2 · Replicated shard routing](#ex-2--route-key-operations-to-replicated-shard-groups) · [Ex 3 · Range migration](#ex-3--migrate-a-key-range-between-shards) · [Final Project · `shardbench`](#final-project--benchmark-a-sharded-key-value-store-under-skewed-workloads)

---

## Ex 1 · Assign keys to shards with consistent hashing

**Create:** `ring.cpp`

**Goal:** Implement a **consistent-hash ring** mapping keys and virtual shard tokens onto a circular `uint64_t` (or configurable) ring via a documented deterministic hash function (such as FNV-1a 64-bit, plus an explicit-position test API). Route each key to the first token at or above its position (`std::lower_bound`, wrapping around to the lowest token past the end), reject duplicate token positions, and compare the fraction of keys that move when adding a token vs naive `hash(key) % num_shards`.

**Example:**
```console
$ ./build/ring
ring tokens=[20, 80]: pos 12->20, pos 35->80, pos 95->20
add token 50:         pos 12->20 (stayed), pos 35->50 (MOVED), pos 95->20 (stayed)
10000 keys, 3->4 shards:
  modulo (hash % N):     7492 keys moved (74.9%)
  consistent (16 vnodes): 2514 keys moved (25.1%)
```

**Expected behavior:**
- With tokens at `20` and `80`: positions `12` and `95` both map to `20`; adding token `50` moves `35` from `80` to `50` while `12` and `95` stay on `20`.
- Rejects duplicate token positions cleanly and uses a deterministic cross-process hash function (never `std::hash<std::string>`, whose output is implementation-defined).

**Requirements & edge cases to think about:**
- Test keys landing **exactly** on a token position (`pos == 20` maps to `20`), at `0`, at `max`, and past the largest token (wrapping cleanly to `tokens[0]`).
- Compare shard key-count balance with `1` token per shard vs `16`/`64` virtual tokens per shard — and note that a single hot key still hits only one owner regardless of virtual-node count!

**Scope:** Deterministic in-memory consistent-hash ring with explicit test positions and multi-vnode balance comparison.

**Sources:** *DDIA* Ch. 6 (Partitioning by Hash of Key) · Amazon Dynamo Paper (SOSP 2007: Partitioning) · cppreference (`std::lower_bound`)

---

## Ex 2 · Route key operations to replicated shard groups

**Create:** `shard_router.cpp`

**Goal:** Run two independent 3-node Raft replica groups (as in DIST-3) behind a client router holding a **versioned placement table** and per-group leader hints. Route single-key `put`/`get`/`delete` requests to the owning group's leader, reject stale placement versions at the destination with a refresh hint, retry stale leader hints with the original `(client_id, req_id)` within a strict retry deadline, and measure per-group load under uniform vs single-hot-key traffic.

**Example:**
```console
$ ./build/shard_router
group 0 leader fails over -> group 1 continues serving uninterrupted (OK)
stale placement version v1 sent when active=v2 -> ERR_STALE_VERSION(refresh->v2) -> retried OK
stale leader hint -> redirected to new leader with same req_id (1 logical apply, bounded retries)
uniform (1000 reqs): g0=504 g1=496 | hot-key (80% key "hot"): g0=901 g1=99
```

**Expected behavior:**
- A leader election or failover inside group `0` leaves group `1` completely available.
- A request carrying an obsolete placement version is rejected by the destination shard with a refresh instruction; the router fetches the new version and retries cleanly.
- A write is never forwarded indefinitely — retry loops enforce a bounded hop/deadline budget and preserve the original `(client_id, req_id)`.

**Requirements & edge cases to think about:**
- Enforce shard ownership validation at the **destination group** as well as in the router (never trust client-side routing alone!).
- Keep group placement (which group owns a key) cleanly decoupled from consensus leadership (which replica leads that group), and balance only among replicas permitted to serve a given request type.

**Scope:** Two 3-node Raft groups, versioned placement discovery table, single-key serialized client operations.

**Sources:** *DDIA* Ch. 6 (Partitioning & Replication, Request Routing) · *Site Reliability Engineering* Ch. 20 (Load Balancing in the Datacenter) · Raft Paper (§8) · MIT 6.5840

---

## Ex 3 · Migrate a key range between shards

**Create:** `migrate.cpp`

**Goal:** Implement a coordinator-driven **paused range migration** moving one key range from a source Raft group to a destination Raft group without losing writes or breaking idempotency: pause requests for only the migrating range (keeping unrelated ranges available!), drain in-flight operations, copy committed key-value pairs, deletion tombstones, **and** per-client deduplication history for that range to the destination, verify the copy, and atomically publish the new placement version before resuming and fencing off the old owner.

**Example:**
```console
$ ./build/migrate
migration [range B: g0 -> g1] interrupted mid-copy before publish:
  g0 remains authoritative (v1), client reads/writes intact (OK)
retry migration [range B: g0 -> g1]:
  paused range B (range A still serving!) -> copied 24 keys + 3 tombstones + 5 dedup records -> published v2
stale request (v1) to g0 for range B -> REJECTED (moved) -> client refreshes v2 -> served by g1
retry pre-migration req_id at g1     -> deduplicated from migrated retry table (OK)
```

**Expected behavior:**
- Interrupting a migration *before* publishing the new placement version leaves the source shard authoritative and all data intact.
- After publishing `v2`, requests for the moved range sent to the old owner with `v1` are rejected (forcing a version refresh), while unrelated ranges keep serving throughout.
- Retrying a request whose reply was lost just before migration hits the migrated deduplication table on the new owner and never applies a second time!

**Requirements & edge cases to think about:**
- Retain the source data intact until the destination commits and verifies the transferred range *and* the new placement version is active; only then fence the old owner from serving that range.
- Include deletion tombstones and retry-dedup records in the transferred range payload so deleted keys cannot resurrect and retried writes cannot double-apply after cutover.

**Scope:** Single alive coordinator, one paused range migration at a time (no live dual-writing or cross-shard 2PC transactions).

**Sources:** *DDIA* Ch. 6 (Rebalancing Partitions), Ch. 9 (Atomic Commit & 2PC background) · Amazon Dynamo Paper (SOSP 2007)

---

## Final Project · Benchmark a sharded key-value store under skewed workloads

**Work in:** `shardbench/` (`ring.hpp/.cpp`, `raft_group.hpp/.cpp`, `router.hpp/.cpp`, `migrate.hpp/.cpp`, `main.cpp`, `test_shardbench.cpp`, `Makefile`)

**Goal:** Build **`build/shardbench`**, combining consistent-hash placement, multiple 3-node Raft shard groups, versioned routing, and paused range migration under a seeded workload generator. Run identical request volumes once with **uniform keys** and once with **hot-key skewed traffic**, add a third shard group mid-run, migrate ranges onto it, and report per-group request counts, stored-key counts, moved keys, retries, errors, and p50/p95/p99 latency — verifying final shard state against an unsharded reference map.

**Example:**
```console
$ ./build/shardbench --seed 42 --ops 2000
=== Uniform Workload (2 -> 3 groups, 16 vnodes/group) ===
moved_keys=312 | reqs: g0=658 g1=671 g2=671 | p50=1.2ms p95=3.1ms p99=6.4ms (migration_pause=4.8ms)
=== Skewed Workload (80% single hot key, 2 -> 3 groups) ===
moved_keys=312 | reqs: g0=1729 g1=138 g2=133 | p50=1.4ms p95=14.2ms p99=28.5ms
reference-map audit: 100% of live keys owned by exactly 1 shard, all values MATCH
```

**Expected behavior:**
- After adding group `2` and migrating ranges, every previously acknowledged key reads back accurately from its new owning group.
- Increasing virtual tokens balances uniform key/request distribution across groups, while a single hot key still concentrates traffic onto whichever single group owns it.
- **Boundary check:** trigger a range migration *during* an active update while another client submits a request carrying the previous placement version — verify zero lost/duplicated updates against the unsharded reference map!

**Requirements:**
1. **Unsharded reference-map oracle:** replay every acknowledged operation in order into a plain `std::map`, pause writes at the end of the run, enumerate every logical shard once (ignoring follower copies), and assert that every live key lives in **exactly one** serving shard with the exact expected value!
2. **Separated latency & load metrics:** report stored-key count vs request count per group separately, and separate normal service latency from retry/migration-pause latency.
3. **Seeded reproducibility:** drive all key generation, skew distributions, and transport timing from `--seed <N>` so benchmark runs and regression tests reproduce deterministically.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering Ex 1–3 unit tests, interrupted vs completed migrations, stale-version fencing, migrated-dedup retries, uniform vs skewed runs, and reference-map audits with zero leaks.

**Scope:** Local simulated multi-group Raft cluster, fixed coordinator, single-key operations, seeded uniform & skewed benchmarks.

**Sources:** *DDIA* Ch. 6 (Skewed Workloads & Rebalancing) · *Site Reliability Engineering* Ch. 20 · Amazon Dynamo Paper (SOSP 2007) · MIT 6.5840
