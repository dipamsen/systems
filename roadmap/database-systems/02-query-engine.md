# DB-2 · A Relational Query Engine

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a pull-based (Volcano-style) relational query executor in C17 or C++20 and compare three physical plans for the same analytical query — starting with scan, filter, and projection iterators, implementing nested-loop and hash inner joins, adding hash-based and sort-based `GROUP BY` aggregation, and instrumenting operator trees to compare nested-loop, hash, and B+ tree index plans side by side.

- **Platform:** Linux (`x86_64`), C17 (`gcc`) or C++20 (`g++`)
- **Default flags (C17):** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Scan, filter & project](#ex-1--pull-rows-through-a-scan-and-a-filter) · [Ex 2 · Nested-loop join](#ex-2--join-rows-with-nested-loops) · [Ex 3 · Hash join](#ex-3--build-and-probe-a-hash-join) · [Ex 4 · Group & sort](#ex-4--count-matches-by-group-and-sort-the-result) · [Final Project · Three physical plans](#final-project--explain-three-plans-for-the-same-query)

### Reference Schema & Query

All exercises operate on two unsigned 16-bit tables and one target query:

- **`orders(id, customer)`:** `(1,7), (2,7), (3,8), (4,9), (5,10), (6,7)` (`id` unique)
- **`customers(id, segment)`:** `(7,2), (8,1), (9,2)` (`id` unique; customer `10` is intentionally absent)

```sql
SELECT c.segment, COUNT(*)
FROM orders AS o JOIN customers AS c ON o.customer = c.id
WHERE o.id >= <threshold>
GROUP BY c.segment
ORDER BY c.segment
```

Every operator follows a uniform pull-iterator protocol (`open`/`reset`, `next(&row) -> ROW | END | ERR`, `close`) and tracks input/output row counts at every boundary.

---

## Ex 1 · Pull rows through a scan and a filter

**Create:** `scan_filter.c` (or `scan_filter.cpp`)

**Goal:** Implement pull-based `TableScan`, `Filter` (`o.id >= threshold`), and `Project` (emitting only `o.customer`) operators over the [Reference Schema & Query](#reference-schema--query). Support resetting and replaying the pipeline cleanly, and track how many input rows each `next()` call inspects.

**Example:**
```console
$ ./build/scan_filter
threshold=2: 7 8 9 10 7 (first row inspected 2 orders; total scanned=6 emitted=5)
replay after reset: 7 8 9 10 7 (OK)
threshold=7: (empty; scanned=6 emitted=0)
```

**Expected behavior:**
- With `threshold = 2`, projected `customer` values in input order are `7 8 9 10 7`, and the very first successful `next()` inspects `2` orders (`id=1` rejected, `id=2` accepted).
- With `threshold = 7`, the pipeline returns `END` immediately (`0` rows).
- Calling `next()` repeatedly after `END` continues returning `END` cleanly until `reset()` is called; preserving duplicate `7` values verifies projection does not implicitly deduplicate.

**Requirements & edge cases to think about:**
- Keep `ROW`, `END`, and `ERR` as three distinct status codes so errors propagate cleanly up the operator tree instead of looking like end-of-stream.
- Test resetting mid-stream (e.g., after pulling 2 rows) and verify the full `5`-row sequence replays identically.

**Scope:** Fixed 16-bit integer columns, single `>=` predicate, in-memory table arrays (no SQL parser needed).

**Sources:** Berkeley CS 186 (Note 10: Iterator Interface) · SQLite Docs (`SELECT` Result Generation & `DISTINCT`)

---

## Ex 2 · Join rows with nested loops

**Create:** `nlj.c` (or `nlj.cpp`)

**Goal:** Implement a general pull-based **nested-loop inner join** operator (`NestedLoopJoin`) that scans the inner input once for each qualifying outer row and yields `(order_id, segment)` on equal keys, preserving both outer and inner cursor positions between `next()` calls. Support duplicate join keys on both sides, and count every key comparison.

**Example:**
```console
$ ./build/nlj
project tables (threshold=2): (2,2) (3,1) (4,2) (6,2) | key_cmps=15
dup-key fixture (2 left x 3 right): 6 pairs emitted (OK)
```

**Expected behavior:**
- On the reference tables (`threshold = 2`), emits `(2,2) (3,1) (4,2) (6,2)` in exactly `15` key comparisons (`5` qualifying orders × `3` customers); order `5` (customer `10`) produces no output row.
- On a separate duplicate-key fixture where `2` left rows and `3` right rows share the same join key, emits all `6` Cartesian pairs without skipping any inner match.

**Requirements & edge cases to think about:**
- After yielding a match, keep the **same** outer row active and resume the inner scan at the next inner position; reset the inner child and pull the next outer row *only* when the inner child returns `END`.
- Test an empty outer input, an empty inner input, and non-matching inputs (verifying `0` emitted rows and clean `reset()`).

**Scope:** In-memory simple nested-loop inner join serving as the correctness oracle for Ex 3 and the Final Project.

**Sources:** Berkeley CS 186 (Note 2: Inner Joins; Note 9: Simple Nested Loop Join)

---

## Ex 3 · Build and probe a hash join

**Create:** `hash_join.c` (or `hash_join.cpp`)

**Goal:** Implement an in-memory **hash inner join** (`HashJoin`) that builds a hash table from the customer (build) side storing **all** rows matching each key, then probes once per qualifying outer row and compares full keys before yielding each matching pair. Track build rows, probe calls, key comparisons, and emitted pairs separately, and verify multiset agreement against your Ex 2 nested-loop join — including under a deliberately broken constant hash function that forces 100% bucket collisions!

**Example:**
```console
$ ./build/hash_join
normal hash (threshold=2): (2,2) (3,1) (4,2) (6,2) | build=3 probes=5 cmps=4
1-bucket hash (forced collisions): (2,2) (3,1) (4,2) (6,2) | build=3 probes=5 cmps=15
dup-key fixture (2 left x 3 right): 6 pairs emitted (matches NLJ: OK)
```

**Expected behavior:**
- On the reference tables (`threshold = 2`), builds `3` rows, executes `5` probes, emits `(2,2) (3,1) (4,2) (6,2)`, and returns no match for customer `10`.
- Forcing all keys into a single bucket still emits the exact same `4` pairs (and exact same `6` pairs on the duplicate-key fixture), confirming collisions never overwrite or drop distinct keys.

**Requirements & edge cases to think about:**
- Keep the build phase lazy (on first `next()` or inside `open()`), and resume mid-bucket cleanly across `next()` calls when multiple build rows share the same join key!
- Compare key-comparison counts between NLJ and HashJoin as customer count scales from `3` to `1,000` with `1` qualifying order vs `1,000` qualifying orders.

**Scope:** In-memory build-and-probe inner hash join (no disk spilling); supports duplicate keys on both inputs.

**Sources:** Berkeley CS 186 (Note 9: Naive Hash Join) · PostgreSQL Docs (`EXPLAIN` & Join Nodes)

---

## Ex 4 · Count matches by group and sort the result

**Create:** `group_agg.c` (or `group_agg.cpp`)

**Goal:** Implement two blocking **`GROUP BY segment` + `COUNT(*)` + `ORDER BY segment`** operators over the joined stream and compare their outputs: (1) a **hash-aggregate** operator that maintains a per-segment `uint64_t` counter and sorts the final `(segment, count)` groups before yielding, and (2) a **sort-aggregate** operator that materializes and sorts all segment IDs first, then emits counts by scanning adjacent equal runs.

**Example:**
```console
$ ./build/group_agg
hash-agg (threshold=2): (1,1) (2,3) | sum_counts=4 == joined_rows=4
sort-agg (threshold=2): (1,1) (2,3) | matches hash-agg: OK
threshold=7: (empty; 0 groups)
```

**Expected behavior:**
- For `threshold = 2`, both implementations emit `(1, 1)` then `(2, 3)`.
- Raising `threshold` to `7` produces `0` groups.
- For every input, the sum of emitted group counts equals the exact number of joined rows pulled from the child.

**Requirements & edge cases to think about:**
- Because aggregation is a **blocking** operator on unsorted input, drain the entire child before emitting the first sorted group (and ensure `reset()` clears all accumulated state cleanly).
- Use a wide counter (`uint64_t`) with overflow checking, and test a single group, all-distinct groups, and empty input.

**Scope:** Single 16-bit grouping key with `COUNT(*)` and ascending `ORDER BY`; no `NULL`s, strings, or external sort spilling.

**Sources:** Berkeley CS 186 (Note 1: `GROUP BY` & `COUNT`) · SQLite Docs (Grouped `SELECT` & `ORDER BY`)

---

## Final Project · Explain three plans for the same query

**Work in:** `qengine/` (`iter.h`, `ops.c`, `bpt_index.h/.c`, `plans.c`, `main.c`, `test_qengine.c`, `Makefile`)

**Goal:** Wire all operators into **`build/qengine`** executing the target query via **three distinct physical plans**:
1. **Nested-Loop Plan:** `Filter(orders) -> NLJ(customers) -> GroupSort`
2. **Hash-Join Plan:** `Filter(orders) -> HashJoin(customers) -> GroupSort`
3. **Index-Nested-Loop Plan:** `Filter(orders) -> IndexLookup(customer B+ tree, as in DB-1) -> GroupSort` (rejecting duplicate customer IDs before using the unique index!)

Print an `EXPLAIN ANALYZE`-style operator tree showing each node's input rows, output rows, and operator-specific counters (`key_cmps`, `build_rows`, `probes`, `logical_page_reads`), and verify exact row-level and grouped agreement across all three plans. Include a summary CLI mode reading `<threshold>` from `stdin` and printing `<seg1_count> <seg2_count>`.

**Example:**
```console
$ printf '2\n' | ./build/qengine --summary
1 3
$ ./build/qengine --explain 2
Plan 1 (NLJ):   Filter(in=6 out=5) -> NLJ(cmps=15 out=4) -> GroupSort(out=2)
Plan 2 (Hash):  Filter(in=6 out=5) -> HashJoin(build=3 probes=5 out=4) -> GroupSort(out=2)
Plan 3 (Index): Filter(in=6 out=5) -> BptLookup(pages_read=5 out=4) -> GroupSort(out=2)
Result (all 3 plans match): (1,1) (2,3)
```

**Expected behavior:**
- Exact `<seg1> <seg2>` summary counts on the reference tables: `1 -> 1 4`, `2 -> 1 3`, `3 -> 1 2`, `4 -> 0 2`, `5 -> 0 1`, `7 -> 0 0`.
- At `threshold = 2`: NLJ performs `15` key comparisons; HashJoin builds `3` rows and performs `5` probes; a prebuilt single-leaf customer B+ tree index performs `5` logical page reads.
- **Boundary check:** test empty `orders`, empty `customers`, zero matches, all orders matching one customer, and duplicate customer IDs (verifying the unique-index plan refuses duplicates cleanly).

**Requirements:**
1. **Verify joined pairs, not just final counts:** assert all three plans produce the exact same multiset of `(order_id, segment)` pairs before aggregation (swapping two orders between segments could keep group totals unchanged while hiding a join bug!).
2. **Selectivity & scale comparison:** run a small comparison varying filter selectivity (e.g., `2` qualifying orders vs `1,000` qualifying orders over `500` customers) and explicitly report whether index-build cost is separated from prebuilt-index lookup cost.
3. **Clean plan instrumentation:** every operator tracks its own `rows_in`, `rows_out`, and work counter inside its struct so `EXPLAIN` walks the tree generically without special-casing outputs.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering Ex 1–4 unit tests, all 6 summary thresholds, duplicate-key joins, unique-index duplicate rejection, scale/selectivity checks, and zero leaks.

**Scope:** Fixed query shape (`Scan -> Filter -> Join -> GroupSort`) assembled programmatically as operator trees (no SQL parser required; optionally cross-check against `sqlite3` locally).

**Sources:** SQLite Docs (`EXPLAIN QUERY PLAN`; Query Planner & Index Lookup) · PostgreSQL Docs (Using `EXPLAIN`) · Berkeley CS 186 (Notes 9–10)
