# DIST-1 · Journaled Key-Value Store with Crash Recovery

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a durable, crash-recoverable single-node key-value store in C++20 — starting with a checksummed append-only binary journal, recovering cleanly from torn writes while flagging interior corruption, publishing atomic compacted snapshots with `rename` + `fsync`, indexing journal offsets with a skip list and Bloom filter, and integrating everything into a restart-safe `kv` CLI.

- **Platform:** Linux (`x86_64`), C++20 (`g++`)
- **Default flags:** `g++ -std=c++20 -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Binary journal](#ex-1--encode-and-append-binary-journal-records) · [Ex 2 · Crash recovery](#ex-2--recover-a-journal-after-an-interrupted-write) · [Ex 3 · Atomic compaction](#ex-3--compact-a-journal-into-an-atomic-snapshot) · [Ex 4 · Skip list index](#ex-4--index-journal-offsets-with-a-skip-list) · [Ex 5 · Bloom filter](#ex-5--filter-key-lookups-with-a-bloom-filter) · [Final Project · `kv` store](#final-project--build-a-key-value-store-with-journal-replay-and-compaction)

---

## Ex 1 · Encode and append binary journal records

**Create:** `journal.cpp`

**Goal:** Write a tool (`./build/journal`) that appends variable-length numbered records to a binary journal file and reads them back sequentially, printing each record's starting byte offset, sequence number, and payload. Use an explicit fixed-width big-endian **16-byte header** containing a format version, flags/op, sequence number, payload length, and CRC32 checksum so damaged bytes are caught on read.

**Example:**
```console
$ ./build/journal append data.jnl 1 "abc"
appended seq=1 offset=0 size=19
$ ./build/journal append data.jnl 2 "hello"
appended seq=2 offset=19 size=21
$ ./build/journal dump data.jnl
offset=0  seq=1 len=3 payload="abc" (crc=OK)
offset=19 seq=2 len=5 payload="hello" (crc=OK)
```

**Expected behavior:**
- With a 16-byte header (e.g., `version:u16`, `op:u16`, `seq:u32`, `payload_len:u32`, `crc32:u32`) and a 3-byte first payload, the second record begins at exact byte offset `19`.
- Flipping any single bit in a record's header or payload causes the reader to detect a checksum mismatch and report the failing offset.

**Requirements & edge cases to think about:**
- Serialize every header field explicitly in network byte order (never dump a raw C++ struct onto disk) and validate `version` and a maximum payload bound (e.g., `65536` bytes) *before* allocating payload buffers.
- Loop on short POSIX `write()`/`read()` calls (and `EINTR`), and compare your encoded record bytes against a hand-calculated hex fixture before trusting your decoder.
- Explicitly note the difference between `write()` returning (buffered in the OS page cache) and `fsync(fd)` succeeding (flushed to storage) before moving to Ex 2.

**Scope:** Single append-only file, single writer, sequential scan; binary-safe payloads.

**Sources:** *DDIA* Ch. 3 (Hash Indexes), Ch. 4 (Formats for Encoding Data) · *TLPI* §§4.5, 4.7, 5.1, 5.6 · *CS:APP* §10.5.2 · *OSTEP* §§45.3–45.4 · *Beej's Guide to Network Programming* Ch. 7 · `man 2 write`, `man 2 lseek`

---

## Ex 2 · Recover a journal after an interrupted write

**Create:** `recover.cpp`

**Goal:** Write a recovery tool (`./build/recover <journal>`) that scans a journal copy whose write may have been interrupted at any byte offset. Recover every complete, checksum-valid prefix record, distinguish an expected **torn tail** (incomplete or invalid final record at EOF) from **interior corruption** (a damaged record with valid data or additional bytes beyond a clean tail), and report both clearly.

**Example:**
```console
$ ./build/recover torn.jnl
recovered: seq=1 (offset=0), seq=2 (offset=19)
status: TORN_TAIL at offset=40 (11 trailing bytes incomplete)
$ ./build/recover corrupt_mid.jnl
recovered: seq=1 (offset=0)
status: CORRUPT_INTERIOR at offset=19 (checksum mismatch before EOF)
```

**Expected behavior:**
- When records `1` and `2` are intact and only half of record `3` was written, recovery recovers `1` and `2` and reports a torn tail at record `3`'s offset.
- When record `2` has a flipped bit while record `3` still follows, recovery reports interior corruption rather than silently truncating valid later data or skipping record `2`.

**Requirements & edge cases to think about:**
- Test disposable copies truncated at every tricky boundary: mid-header (1 byte, 8 bytes, 15 bytes), right after header (0 payload bytes written), and mid-payload.
- Check the return value of `fsync()` on writes — a failed sync means durability is uncertain and must not be reported as committed!
- Verify that a torn-tail truncation/repair produces an identical recovered set if recovery is run a second time.

**Scope:** Disposable journal copies cut at multiple offsets; single-file recovery analysis.

**Sources:** *TLPI* §13.3 · *OSTEP* §§42.1–42.3 · *xv6* §§10.5–10.6 · SQLite Atomic Commit · `man 2 fsync`

---

## Ex 3 · Compact a journal into an atomic snapshot

**Create:** `compact.cpp`

**Goal:** Write a compactor (`./build/compact <history_file> <snapshot_file>`) that replays a plain-text history of `set <key> <val>` and `del <key>` operations, emits a minimal snapshot containing only the latest surviving key-value pairs, and publishes it atomically over `<snapshot_file>` using a sibling temporary file, `fsync()`, `rename()`, and a parent-directory `fsync()` so a crash at any step never exposes a half-written snapshot.

**Example:**
```console
$ printf 'set x 1\nset y 2\nset x 3\ndel y\n' > history.txt
$ ./build/compact history.txt snap.txt
compacted 4 ops -> 1 live key (published atomically to snap.txt)
$ cat snap.txt
x 3
```

**Expected behavior:**
- Replaying `x=1`, `y=2`, `x=3`, `del y` produces a snapshot containing only `x=3`.
- Re-reading `snap.txt` at any instant before or after `rename()` sees either the complete old snapshot or the complete new snapshot — never a truncated file.

**Requirements & edge cases to think about:**
- Create the temporary file in the **same directory** as `<snapshot_file>` (otherwise `rename()` across mount points fails with `EXDEV`).
- Enforce the exact durability order: write temp file → `fsync(tmp_fd)` → `close(tmp_fd)` → `rename(tmp_path, target_path)` → `open(parent_dir, O_RDONLY | O_DIRECTORY)` → `fsync(dir_fd)` → `close(dir_fd)`.
- Clean up the temp file on any write/sync error without disturbing the previous snapshot.

**Scope:** Single directory, paused updates, plain-text history and snapshot format.

**Sources:** *TLPI* §§13.3, 18.4 · *OSTEP* §§42.1, 42.3 · *DDIA* Ch. 3 (Hash Indexes) · SQLite WAL · `man 2 rename`, `man 2 fsync`

---

## Ex 4 · Index journal offsets with a skip list

**Create:** `offsets.cpp`

**Goal:** Implement an ordered **skip list** (`SkipList`) mapping `std::string` keys to their latest `uint64_t` journal byte offset, supporting `upsert(key, offset)`, `get(key)`, and ordered range scans starting from a `lower_bound(key)`. Compare results and key-comparison counts against a sorted reference (`std::map`) and a plain singly linked list.

**Example:**
```console
$ ./build/offsets
insert c@8, a@16, b@24; update b@32
scan from "b": b@32, c@8
lookup "d": MISS
bench (10000 keys): skiplist avg_cmps=24.1 vs flat_list avg_cmps=5000.5 (matches std::map: OK)
```

**Expected behavior:**
- Inserting `c -> 8`, `a -> 16`, `b -> 24`, then updating `b -> 32`: scanning from `"b"` yields `b -> 32` then `c -> 8`; looking up `"d"` misses.
- Matches `std::map<std::string, uint64_t>` on every lookup and lower-bound scan across thousands of randomized operations.

**Requirements & edge cases to think about:**
- Cap the maximum tower height (e.g., `16` or `32`) and seed the PRNG explicitly (`std::mt19937`) so tests are 100% deterministic and reproducible.
- Ensure updating an existing key modifies its offset in place without inserting a duplicate node at any level.
- Free every allocated node cleanly on destruction (verify zero leaks under ASan/UBSan).

**Scope:** Single-writer in-memory skip list (no deletion needed — rebuild when offsets change after compaction).

**Sources:** *ODS* §§4.1–4.2, 4.4 · LevelDB (`db/skiplist.h`)

---

## Ex 5 · Filter key lookups with a Bloom filter

**Create:** `maybe.cpp`

**Goal:** Implement a fixed-size **Bloom filter** (`BloomFilter`) over a set of compacted keys using a bit array and multiple hash positions per key. Report each lookup as either `DEFINITELY_ABSENT` or `POSSIBLY_PRESENT`, verifying every `POSSIBLY_PRESENT` hit against an exact backing map and measuring the false-positive rate across two bitmap sizes.

**Example:**
```console
$ ./build/maybe
1-bit filter (keys={red, blue}):
  red   -> POSSIBLY_PRESENT -> exact: FOUND
  blue  -> POSSIBLY_PRESENT -> exact: FOUND
  green -> POSSIBLY_PRESENT (forced false positive) -> exact: ABSENT
sized filters (1000 keys, 5000 absent queries):
  m=4096  bits (k=3): false_positives=704  (14.1%), avoided=4296 exact lookups
  m=16384 bits (k=7): false_positives=3    (0.06%), avoided=4997 exact lookups
```

**Expected behavior:**
- Every inserted key (`red`, `blue`, and all `1,000` benchmark keys) **always** passes the filter (`0` false negatives).
- A 1-bit filter forces a false positive for `green`, yet the combined lookup (Bloom + exact check) still reports `ABSENT`.
- Increasing bitmap size measurably cuts false positives and exact-index misses on the same absent query set.

**Requirements & edge cases to think about:**
- Use identical hash functions on insert and lookup (e.g., double hashing `h_i(key) = (h1(key) + i * h2(key)) % m` with an odd or nonzero `h2`).
- Never clear bits to represent deletions (shared bits would introduce false negatives for other keys!) — rebuild the filter on compaction.

**Scope:** Immutable key set per compacted segment; false-positive measurement across two sizes.

**Sources:** *DDIA* Ch. 3 (SSTables & LSM-Trees) · RocksDB Wiki (Bloom Filter)

---

## Final Project · Build a key-value store with journal replay and compaction

**Work in:** `kv/` (`journal.hpp/.cpp`, `skiplist.hpp`, `bloom.hpp`, `kv.hpp/.cpp`, `main.cpp`, `test_kv.cpp`, `Makefile`)

**Goal:** Combine your checksummed binary journal, crash recovery, atomic compaction, skip-list index, and immutable-segment Bloom filter into **`build/kv`** (`./build/kv --dir <path> <put|get|delete|compact> ...`). Rebuild the in-memory index on every startup, document your exact durability/commit policy, and verify that acknowledged writes survive interrupted appends and interrupted compactions.

**Example:**
```console
$ ./build/kv --dir /tmp/kvdata put color red
OK
$ ./build/kv --dir /tmp/kvdata put color blue
OK
$ ./build/kv --dir /tmp/kvdata compact
compacted: 1 live key
$ ./build/kv --dir /tmp/kvdata get color
blue
$ ./build/kv --dir /tmp/kvdata delete color
OK
$ ./build/kv --dir /tmp/kvdata get color
NOT_FOUND
```

**Expected behavior:**
- `put color red`, `put color blue`, `compact`, restart, `get color` prints `blue`.
- Deleting a key persists a tombstone record in the journal so `get` returns `NOT_FOUND` across restarts (even if an older compacted snapshot still contained that key!).
- **Boundary check:** truncating a copy of the final journal record at multiple byte offsets and restarting twice recovers the exact same committed key set on both restarts; corrupting an *interior* record fails recovery with an explicit corruption error rather than silently dropping later records.

**Requirements:**
1. **Explicit durability contract:** `put` and `delete` report `OK` only after writing the complete record and `fsync()`-ing the journal; `compact` writes the new snapshot, `fsync()`s it, atomically `rename()`s it into place, and `fsync()`s the directory (document clearly which failures this model covers vs does not cover, such as multi-process access or unverified storage write caches).
2. **Correct Bloom + journal layering:** use the Bloom filter **only** for the immutable compacted snapshot, and always check the skip-list index for newer uncompacted journal entries/tombstones before trusting a negative Bloom result!
3. **RAII file ownership & compatibility fixture:** wrap POSIX file descriptors in an RAII owner (optionally reusing `UniqueFd` from F-8) so no fd leaks on error paths; save a real binary journal fixture in `tests/` and verify future code changes remain backward-compatible with it.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering `put`/`get`/`delete`/`compact`, restart replay, tombstone-over-snapshot shadowing, torn-tail truncation at multiple offsets + double restart, interior corruption rejection, and zero leaks.

**Scope:** Single active process per data directory, bounded keys and values (e.g., max `65536` bytes), durable append-only journal + atomic snapshot compaction.

**Sources:** *DDIA* Ch. 3 (Hash Indexes), Ch. 4 (Formats for Encoding Data) · *TLPI* §§13.3, 18.4 · *xv6* §10.5 · *OSTEP* Ch. 42 (Crash Consistency) · *CII* §8.3 · *ODS* Ch. 5 · SQLite Atomic Commit · `man 2 write`, `man 2 fsync`, `man 2 rename`
