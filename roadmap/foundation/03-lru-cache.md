# F-3 · Least Recently Used (LRU) Cache in C

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md) · [Solutions](../../solutions/foundation/03-lru-cache/)

Build a fixed-capacity key-value cache in C that evicts the least recently used entry in `O(1)` average time, combining an intrusive doubly linked recency list, open-addressed hash table, and bitmap slot allocator.

- **Platform:** Linux (`x86_64`), C17
- **Default flags:** `-std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined -fno-omit-frame-pointer` for sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Intrusive list](#ex-1--reorder-a-playlist-with-an-intrusive-linked-list) · [Ex 2 · Hash table](#ex-2--count-word-frequencies-with-a-hash-table) · [Ex 3 · Bitmap slots](#ex-3--allocate-and-reuse-record-slots-with-a-bitmap) · [Ex 4 · Linear probing](#ex-4--index-cache-entries-with-linear-probing) · [Final Project · `lru`](#final-project--combine-a-hash-table-and-a-recency-list-for-lru-eviction)

---

## Ex 1 · Reorder a playlist with an intrusive linked list

**Create:** `playlist.c`

**Goal:** Build a playlist of tracks supporting O(1) **add**, **remove**, and **move-to-front** operations without shifting an array of songs:
1. **Warm-up (singly linked):** start with a forward-only playlist; remove the first track matching a given title and return the detached node (test empty list, matching head, interior node, tail, and missing title).
2. **Doubly linked:** add `prev` links and implement add, remove, and move-to-front directly on a track pointer.
3. **Intrusive link struct:** move `prev`/`next` into a reusable link struct embedded as the **first member** of each `Track` struct, and traverse/print the playlist using only the embedded links.

**Expected behavior:**
- Moving `C` to the front of `A B C` produces `C A B`.
- Removing `A` from `C A B` leaves `C B`.

**Requirements & edge cases to think about:**
- Empty list, single-node list (removing the only node must clear both head and tail!), moving the head to front (no-op — don't create a self-cycle!), moving the tail to front, removing head/middle/tail.
- Forward **and** backward link consistency after every operation (write a small invariant checker that walks forward from head to tail and backward from tail to head!).
- Keep linked tracks at stable memory addresses while they are in the list.
- Zero leaks and zero use-after-free under ASan/UBSan.

**Scope:** First-member embedded link struct (portable ISO C17 — also read how Linux uses `offsetof` / `container_of` for non-first members). Traversal macros are optional.

**Sources:** *ODS* §§3.1–3.2 · *LKD* Ch. 6 · *Beej's Guide to C* §§19.5, 20.5–20.7 · `man 3 offsetof` · Linux Kernel Docs (`core-api/list.html`, `include/linux/list.h`)

---

## Ex 2 · Count word frequencies with a hash table

**Create:** `wordfreq.c`

**Goal:** Build a separate-chaining hash table in C that reads whitespace-separated words from `stdin` and counts each distinct spelling.
- Expose a traversal function that invokes a **caller-supplied visitor callback** `(const char *word, size_t count, void *ctx)` for every entry.
- Use that same traversal **twice**: once with a printing visitor (printing `<word> <count>`) and once with a counting visitor (updating caller-owned state through `void *ctx` to count distinct spellings — no global variables!).

**Example:**
```console
$ printf 'pear plum pear\n' | ./build/wordfreq
pear 2
plum 1
```
*(Entry order is unspecified.)*

**Requirements & edge cases to think about:**
- **Separate chaining & collisions:** start with a small bucket count (e.g., 4 or 8) so collisions happen immediately; compare actual key strings, never rely on hash equality alone.
- **Load factor & resizing:** track entry count vs bucket count and rehash all existing entries into a larger bucket array when load exceeds your threshold (e.g., `0.75`).
- **Key ownership:** if you reuse a scratch buffer while reading words, the table must own its own copy of each inserted key and free every key, entry, and bucket array on destroy.
- **Comparison-count experiment:** measure key comparisons for (1) a hit at the head of a bucket, (2) an ordinary input, and (3) a failed lookup with every key forced into one bucket (best, average, and worst case).
- **Edge cases:** empty input, repeated words, very long words (or arbitrary-length input), resizing across multiple doublings, and zero leaks under ASan / LSan / UBSan.

**Scope:** Separate chaining with dynamic growth/rehashing and a `void *ctx` visitor callback.

**Sources:** *ODS* §5.1 · *CII* §§2.4, 8.1–8.3 · *Beej's Guide to C* §23.7 · `man 3 strdup`

---

## Ex 3 · Allocate and reuse record slots with a bitmap

**Create:** `slots.c`

**Goal:** Build a fixed-capacity record store that hands out slot handles (slot index, optionally paired with a generation counter) and tracks occupancy using a **bitmap** (one bit per slot across fixed-width unsigned words).
- Support creating the store for `N` slots, allocating a free slot for a record, looking up a live record by handle, releasing a slot back to the bitmap, and destroying the store.

**Expected behavior:**
- With two slots, adding `A` and `B` fills the store (a third insert fails cleanly).
- Removing `A` frees slot `0`, allowing `C` to reuse slot `0`.
- The old handle for `A` must be rejected/discarded once `A` is removed (and must not accidentally resolve to `C` if you track generations).

**Requirements & edge cases to think about:**
- **Word & bit indexing:** split a slot number into word index and bit position; handle non-multiples of the word width cleanly so spare bits in the final partial word can never be allocated.
- **Word boundaries:** test allocating/freeing across the last bit of one word (e.g., bit 63) and the first bit of the next (bit 64).
- **Unsigned masks & shift width:** use unsigned constants matching the word width (`uint64_t` / `uint32_t`) — shifting a signed 32-bit `1` by `>= 31` is undefined behavior!
- **Double-free & out-of-range handles:** releasing an already-free or out-of-bounds slot must fail safely without corrupting the bitmap.
- **GDB watchpoint practice:** set a hardware `watch` on a recycled slot's field in `gdb` to see which function overwrites it upon reuse.

**Scope:** Fixed slot count chosen at creation; one bit per slot in an unsigned word array.

**Sources:** *CII* §§5.3, 13.2 · *Beej's Guide to C* §§24.1–24.2 · *GDB* manual §5.1.2 (watchpoints) · Linux Kernel Docs (`core-api/kernel-api.html`)

---

## Ex 4 · Index cache entries with linear probing

**Create:** `probe.c`

**Goal:** Build `probe`, a fixed-size open-addressed hash table using **linear probing** to map nonnegative integer keys to slot numbers.
- Support `put(key, slot)`, `find(key)`, and `delete(key)` with wraparound starting at `key % capacity`.
- Print probe counts per operation, handle a full table cleanly, and cross-check behavior against a simple reference list of live `(key, slot)` pairs.

**Expected behavior:**
- With 5 cells, insert keys `4`, `9`, and `14` (all collide at bucket `4`), then delete `4`.
- `find(14)` still succeeds (doesn't stop at the deleted cell!).
- Updating `9` updates in place and leaves **one** copy (no duplicate keys!).
- Searching for a missing key always terminates even if every cell has been occupied or deleted before.

**Requirements & edge cases to think about:**
- **Three cell states:** empty (never used), occupied, and deleted (**tombstone**).
- **Tombstone reuse without duplicates:** on `put`, remember the first tombstone you pass, **but keep probing** until you hit a never-used cell (or wrap all the way around) so you don't insert a duplicate of an existing key further down the chain!
- **Termination bound:** never probe more than `capacity` cells — if all cells are occupied/tombstones, a lookup for a missing key must terminate and report not found.
- **Full table:** `put` of a new key on a full table returns a clean error while updating an existing key still succeeds.

**Scope:** Nonnegative integer keys, fixed capacity (no resizing), probe count reporting.

**Sources:** *ODS* §5.2 · Princeton Algorithms §3.4 (linear probing)

---

## Final Project · Combine a hash table and a recency list for LRU eviction

**Work in:** `lru/` (keep Ex 1–4 standalone and runnable; combine the pieces in `lru/`)

**Goal:** Build `lru`, a fixed-capacity LRU cache supporting `put <key> <val>`, `get <key>`, and `delete <key>` (string keys, integer values), combining:
- **Fixed slot store** (bitmap from Ex 3) to bound storage
- **Intrusive doubly linked list** (from Ex 1) embedded inside each slot record to track recency in `O(1)`
- **Hash index** (from Ex 2 / Ex 4) mapping keys directly to live slot records in `O(1)` average time

Move a record to the front (most recent) on every `get` hit, `put` insert, or `put` update. When full, inserting a new key evicts the record at the back (least recent), detaching it from **both** the hash index and recency list before reusing its slot. Print hits, misses, and evictions.

**Expected behavior:**
- At capacity `2`: `put a 1`, `put b 2`, `get a` (hit → promotes `a`), `put c 3` → evicts `b`. A subsequent `get b` misses.
- Updating `a` at capacity `2` (`put a 1`, `put b 2`, `put a 10`, `put c 3`) evicts `b`, keeps `a = 10`, and `delete b` must not affect `c` even though `c` reused `b`'s slot.

**Requirements:**
1. **Consistency across all structures:** after every operation (including failed updates / OOM!), the set of live keys in the hash index, the nodes in the recency list, the occupied bits in the bitmap, and the cache size must all agree.
2. **No stale slot leakage:** deleting or evicting a key removes it from both indexes before its slot is reassigned; old keys or handles can never read or delete the new occupant.
3. **Compare both hash backends:** replay the same eviction trace against both a separate-chaining index and a linear-probing index (adapted to string keys) and verify identical hit/miss/eviction outputs.
4. **Build & tests:** `Makefile` with incremental builds, sanitizer target (`-fsanitize=address,undefined`), and `make test` covering capacity 1, capacity 2 promotion/update/eviction, delete of head/middle/tail, repeated deletes, and zero memory leaks.

**Scope:** String keys, integer values, single-threaded, average `O(1)` lookup, promotion, and eviction.

**Sources:** *CII* §§5.3, 8.3, 13.2 · *ODS* §§3.2, 5.1–5.2 · *Beej's Guide to C* §12.5 · Linux Kernel Docs (`core-api/list.html`, `core-api/kernel-api.html`)
