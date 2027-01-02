# DB-1 · A Page-Based B+ Tree Index

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build an immutable, page-based B+ tree index from sorted unique `(key, value)` pairs of unsigned 16-bit integers — starting with a 20-byte fixed-width page encoder/validator, adding separator-based point lookups, bulk-loading balanced levels bottom-up, scanning across linked leaves, and auditing a reopened raw byte image against every structural invariant.

- **Platform:** Linux (`x86_64`), C17 (`gcc`) or C++20 (`g++`)
- **Default flags (C17):** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Leaf page codec](#ex-1--encode-and-validate-a-leaf-page) · [Ex 2 · Point lookup](#ex-2--route-point-lookups-through-separators) · [Ex 3 · Bulk loader](#ex-3--bulk-load-sorted-keys-into-balanced-levels) · [Ex 4 · Range scans](#ex-4--scan-across-linked-leaves) · [Final Project · Reopen & audit image](#final-project--reopen-and-audit-a-searchable-index-image)

### Page Format

All exercises share this fixed 20-byte little-endian page layout (small enough to inspect an entire tree by hand):

- **Page IDs:** numbered from `0` in write order; `65535` (`0xFFFF`) is reserved as the end-of-chain sentinel (`END_PAGE`) and may never be used as a real page ID. The root page ID travels separately from the flat byte array of pages.
- **Header (4 bytes):** byte `0` = `kind` (`1` = leaf, `2` = internal), byte `1` = `count` (number of populated 4-byte entry slots, `0..4`), bytes `2..3` = `link` (`uint16_t` little-endian).
- **Body (16 bytes):** four 4-byte entry slots (`uint16_t` + `uint16_t`, little-endian). Unused trailing slots must be zeroed.

| Kind | `link` (bytes `2..3`) | Each 4-byte slot (`count` entries) | Valid occupancy (non-root) | Valid occupancy (root) |
| --- | --- | --- | --- | --- |
| `1` (leaf) | `next_leaf` ID or `0xFFFF` | `(key, value)` | `2..4` records | `0..4` records |
| `2` (internal) | `first_child` page ID | `(separator, right_child)` | `2..4` entries (`3..5` children) | `1..4` entries (`2..5` children) |

- **Tree invariants:** every separator equals the **smallest key in its right subtree**; keys within a leaf and separators within an internal page are strictly increasing; all leaves sit at the exact same depth.

---

## Ex 1 · Encode and validate a leaf page

**Create:** `leaf_page.c` (or `leaf_page.cpp`)

**Goal:** Implement a leaf page encoder and decoder strictly following the [Page Format](#page-format). Pack sorted `(uint16_t key, uint16_t value)` pairs into a 20-byte buffer (zeroing unused slots), and decode raw 20-byte pages into a clean host struct while validating buffer length, `kind == 1`, valid `count`, strictly increasing keys, zeroed unused bytes, and a valid `next_leaf` link (`< total_pages` or `0xFFFF`).

**Example:**
```console
$ ./build/leaf_page
encoded root leaf [(1,20), (257,7)] next=ffff:
  01 02 ff ff 01 00 14 00 01 01 07 00 00 00 00 00 00 00 00 00
decode valid: OK (count=2)
decode count=5: REJECTED
decode duplicate/unsorted keys: REJECTED
decode key=65535 with next=ffff: OK
```

**Expected behavior:**
- A root leaf holding `(1, 20)` and `(257, 7)` with no successor encodes to `01 02 ff ff 01 00 14 00 01 01 07 00` followed by 8 zero bytes.
- A page claiming `count = 5`, duplicate/descending keys, non-zero trailing unused bytes, or an out-of-range `next_leaf` (other than `0xFFFF`) is rejected before returning any records.
- Key `65535` is a completely valid data key even though `0xFFFF` is the `next_leaf` end sentinel — keep the sentinel check scoped strictly to the link field.

**Requirements & edge cases to think about:**
- Read and write every multi-byte field explicitly at its byte offset in little-endian order — never rely on `sizeof(struct)` or casting a raw byte slice to a C struct.
- Enforce occupancy separately for root (`0..4`) vs non-root (`2..4`) leaves, and check `next_leaf != self_page_id`.

**Scope:** Single-page leaf encoding and validation; cross-page ordering and tree structure come in later exercises.

**Sources:** Berkeley CS 186 (Note 3: fixed-length records & pages) · SQLite File Format (§1.6: page headers)

---

## Ex 2 · Route point lookups through separators

**Create:** `lookup.c` (or `lookup.cpp`)

**Goal:** Add an internal page encoder/decoder and implement point lookup (`bpt_get(image, root_id, key, &val, &pages_read)`) routed exclusively through a `read_page()` helper that counts every logical page fetch. At each internal page, pick the child immediately after all separators `<= key`; at a leaf, locate the first key `>= key` and return a hit only on exact equality.

**Example:**
```console
$ ./build/lookup
tree: root separators=[6, 11] -> leaves [2,4] [6,8] [11,13]
lookup(6):  FOUND val=60  (pages_read=2)
lookup(5):  MISS          (pages_read=2)
lookup(11): FOUND val=110 (pages_read=2)
lookup(14): MISS          (pages_read=2)
```

**Expected behavior:**
- On leaves `[2, 4]`, `[6, 8]`, `[11, 13]` under root separators `[6, 11]`, looking up `6` descends into the middle leaf (`[6, 8]`) and hits at slot `0`; looking up `5` descends into the left leaf (`[2, 4]`) and misses — both read `2` pages.
- Even when `key` equals an internal separator, traversal still descends to the leaf to retrieve its value.

**Requirements & edge cases to think about:**
- Implement internal routing with **upper bound** (first separator `> key`) and leaf search with **lower bound** (first key `>= key`) — verify bounds before dereferencing when the target is larger than all keys in a leaf!
- Guard against corrupt cycles or invalid child IDs by failing cleanly if a child ID is `>= total_pages` or descent depth exceeds `total_pages`.

**Scope:** Hand-constructed small in-memory page images; single-key lookups and logical page-read counting.

**Sources:** Berkeley CS 186 (Note 4: B+ tree lookup) · SQLite Query Planner (binary search in indexes)

---

## Ex 3 · Bulk-load sorted keys into balanced levels

**Create:** `bulk_load.c` (or `bulk_load.cpp`)

**Goal:** Build a bottom-up bulk loader that takes sorted, strictly increasing `(key, value)` pairs and packs them into the fewest legal leaves (capacity `4`), distributing records evenly across leaves by giving earlier leaves `1` extra record until the remainder is exhausted, linking leaves left-to-right, and applying the exact same balanced partitioning rule to build each internal level (fanout `5` children) until a single root page remains. Include a CLI mode reading a record count `N` (`0..1000`) from `stdin`, building keys `1..N`, and printing `<total_pages> <levels>`.

**Example:**
```console
$ printf '9\n' | ./build/bulk_load
4 2
$ printf '21\n' | ./build/bulk_load
9 3
$ printf '101\n' | ./build/bulk_load
35 4
```

**Expected behavior:**
- Exact `(total_pages, levels)` counts for `1..N`: `0 -> 1 1`, `4 -> 1 1`, `5 -> 3 2`, `9 -> 4 2`, `20 -> 6 2`, `21 -> 9 3`, `101 -> 35 4`.
- For `1..9`, leaves hold `3, 3, 3` records and root separators are `4` and `7` (note: greedy 4-4-1 packing would violate the minimum non-root occupancy of `2`!).
- For `1..21`, `6` leaves (`4, 4, 4, 3, 3, 3`) feed `2` internal nodes (`3` children each) under `1` root with separator `13`; looking up `21` reads `3` pages.

**Requirements & edge cases to think about:**
- Carry each node's `(page_id, subtree_min_key)` up to the parent level: an internal node's first separator is the `subtree_min_key` of its **second** child, while its own `subtree_min_key` comes from its **first** child.
- Reject unsorted or duplicate input keys, and reject builds that would exhaust page IDs before `0xFFFF` (`65535`).
- Check that every non-root leaf (`2..4` records) and non-root internal node (`3..5` children) obeys the occupancy invariant across all counts `0..1000`.

**Scope:** Sorted unique input only; immutable bottom-up construction in an in-memory byte buffer.

**Sources:** Berkeley CS 186 (Note 4: bulk loading & fill factor)

---

## Ex 4 · Scan across linked leaves

**Create:** `range_scan.c` (or `range_scan.cpp`)

**Goal:** Implement a half-open range scan `[lo, hi)` (where `lo` and `hi` are stored in a wider host type such as `uint32_t` so `hi = 65536` can include key `65535`). Seek once from the root to find the starting leaf and slot, then walk across `next_leaf` links emitting matching `(key, value)` pairs until reaching a key `>= hi` or `END_PAGE` (`0xFFFF`).

**Example:**
```console
$ ./build/range_scan
keys 1..9 (3 leaves of 3):
  scan [3, 7): (3,6) (4,8) (5,10) (6,12) | pages_read=4
  scan [7, 7): (empty)                   | pages_read=0
  scan [4, 10): (4,8) (5,10) (6,12) (7,14) (8,16) (9,18) | pages_read=3
```

**Expected behavior:**
- On keys `1..9` in three equal leaves (`[1,2,3]`, `[4,5,6]`, `[7,8,9]`), `[3, 7)` returns `3, 4, 5, 6` and reads `4` pages (root + all three leaves, stopping upon seeing `7`).
- `[7, 7)` returns an empty result; reversed bounds (`lo > hi`) or `hi > 65536` are rejected cleanly.
- If `lo` lands past the last key of the initial leaf (e.g., `lo = 4` on leaves `[1,3]`, `[5,7]`), the cursor advances to slot `0` of `next_leaf` rather than missing `[5, 7)`!

**Requirements & edge cases to think about:**
- Count `read_page` calls accurately without double-reading the starting leaf.
- Guard against corrupt leaf cycles by bounding visited leaves to `total_pages`.
- **Buffer-pool comparison:** optionally run the same 4-page scan twice through a tiny LRU page cache (either a quick helper or your cache from F-3) and observe why a 4-slot cache hits 100% on the second pass while a 3-slot cache suffers 100% sequential-flooding misses!

**Scope:** Half-open `[lo, hi)` cursor scans over an immutable B+ tree image.

**Sources:** Berkeley CS 186 (Note 4: range search costs; Note 5: buffer pool requests)

---

## Final Project · Reopen and audit a searchable index image

**Work in:** `bptree/` (`page.h/.c`, `bptree.h/.c`, `audit.h/.c`, `main.c`, `test_bptree.c`, `Makefile`)

**Goal:** Package your page codec, bulk loader, point lookup, range scan, and a full structural **image auditor** into **`build/bptree`**. Build an index into a flat byte image (or file), discard all builder state, reopen it using only `(root_id, bytes, byte_len)`, and reject any corrupt image *before* serving queries. Verify every page, occupancy bound, key/separator ordering, subtree-minimum separator match, equal leaf depth, single-parent page ownership (every page reachable from the root exactly once), and exact agreement between the leaf sibling chain and the tree's in-order leaf traversal.

**Example:**
```console
$ ./build/bptree --build 21 --out idx.bin
built 21 records -> 9 pages, 3 levels, root=8 (sep=13)
$ ./build/bptree --open idx.bin --root 8 --audit --get 13 --range 19 22
audit: OK (9 pages verified, depth=3, 6 leaves)
get(13): 26 (pages_read=3)
range([19, 22)): (19,38) (20,40) (21,42)
```

**Expected behavior:**
- For `21` consecutive keys `1..21` with `value = 2 * key`: `9` pages total, root separator is `13`, `get(13)` returns `26`, and range `[19, 22)` yields `(19, 38)`, `(20, 40)`, `(21, 42)`.
- **Boundary & corruption checks:** passing every record count `0..100` (especially `0, 1, 4, 5, 20, 21`) agrees 100% with an independent linear-scan oracle on probes just before, at, and after every separator; corrupting any separator by `±1`, skipping a leaf link, introducing a leaf cycle, or orphaning a page causes the auditor to reject the image before any query runs.

**Requirements:**
1. **Strict reopen isolation:** after writing the byte image, free the builder and reopen strictly from `(root_id, raw_bytes, len)` — no hidden pointers or side metadata.
2. **Complete auditor invariants:** track a visited-page bitmap during tree DFS (rejecting cycles, shared children, and unreachable orphan pages), verify uniform leaf depth, check exact `subtree_min` equality for every separator, and confirm the `next_leaf` chain visits the exact same leaf IDs in the exact same order as the DFS.
3. **Independent oracle tests:** compare point lookups and range scans across all `N = 0..100` against a plain sorted-array linear scan, logging the failing image/query/path if any mismatch occurs.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering page codecs, bulk-load sizes (`0..100` + `101`), range boundaries (including `key=65535`, `hi=65536`), and independent corruption tests (bad separator, bad sibling link, orphan page, count overflow, trailing junk).

**Scope:** Write-once, read-many immutable B+ tree index with file/memory persistence and full structural auditing (in-place inserts/splits and WAL are separate projects).

**Sources:** Berkeley CS 186 (Note 4: structural invariants) · SQLite Query Planner (index search vs full scan) · SQLite File Format (§1.6)
