# F-5 · Memory Allocator Library in C

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build three classic memory allocation strategies in C — an **arena (bump) allocator** for bulk lifetimes, a **fixed-size object pool** for equal-sized records, and a **first-fit coalescing free-list allocator** for variable-size blocks — then unify them behind a polymorphic function-pointer allocator interface powering a word index.

- **Platform:** Linux (`x86_64`), C17
- **Default flags:** `-std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined -fno-omit-frame-pointer` for sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Aligned alloc](#ex-1--implement-aligned-allocation-and-deallocation) · [Ex 2 · Bump arena](#ex-2--implement-a-bump-allocator-with-arena-reset) · [Ex 3 · Object pool](#ex-3--implement-a-fixed-size-object-pool-with-a-free-list) · [Ex 4 · Coalescing free list](#ex-4--implement-a-first-fit-allocator-with-block-coalescing) · [Ex 5 · Allocator interface](#ex-5--build-a-polymorphic-allocator-interface-with-function-pointers) · [Final Project · Word index](#final-project--build-a-word-index-with-arena-pool-and-free-list-allocators)

---

## Ex 1 · Implement aligned allocation and deallocation

**Create:** `aligned.c`

**Goal:** Implement `void *aligned_malloc(size_t size, size_t alignment)` and `void aligned_free(void *ptr)` on top of `malloc` and `free`, returning a payload pointer aligned to the requested power-of-two boundary while storing enough metadata to free the original `malloc` pointer later.

**Expected behavior:**
- `aligned_malloc(24, 64)` returns a non-null address divisible by `64` with 24 usable bytes.
- Freeing multiple allocations in an arbitrary order leaves zero leaks and zero invalid frees under ASan/UBSan.
- Rejects invalid alignments (non-power-of-two or `< _Alignof(void *)`) and sizes that would overflow the internal size calculation (returning `NULL`).

**Requirements & edge cases to think about:**
- Define and test a clear zero-size policy (`size == 0` → `NULL` or valid freeable pointer) and `aligned_free(NULL)` (safe no-op).
- Account for **both** hidden metadata (the original pointer) and worst-case alignment padding (`alignment - 1`) in checked `size_t` arithmetic before calling `malloc`.
- Use `unsigned char *` for byte offsets and `memcpy` (or properly aligned storage) when storing/recovering the original pointer before the payload.
- Verify that writing to every byte of the payload `[0, size)` never corrupts your stored metadata.
- Experiment with struct layout (`sizeof`, `_Alignof`, `offsetof`) on a header struct before and after reordering its fields.

**Scope:** Built on `malloc`/`free`; power-of-two alignments `>= _Alignof(void *)`.

**Sources:** *CS:APP* §§2.3.1, 2.3.4, 3.9.3, 9.9.1, 9.11.5 · *TLPI* §7.1.2 · *CII* §§2.4, 5.3 · *Beej's Guide to C* §§11.1, 12.6, 20.5–20.6 · *Modern C* §12.7 · `man 3 posix_memalign` · `man 3 malloc`

---

## Ex 2 · Implement a bump allocator with arena reset

**Create:** `arena.c`

**Goal:** Build a fixed-block bump (arena) allocator supporting aligned allocations, full reset (`arena_reset`), destruction, and **nested checkpoints** (`arena_save` / `arena_restore`) that rewind the cursor to discard only newer temporary allocations.

**Expected behavior:**
- Allocate and store a filename in the arena, save a checkpoint, then split a line into temporary words allocated from the same arena.
- Rewind to the saved checkpoint: the filename remains valid and intact, while the temporary space is immediately reusable for the next line.
- Requests that don't fit (including alignment padding) return `NULL` without advancing the cursor or corrupting earlier allocations.

**Requirements & edge cases to think about:**
- Always check **both** alignment padding and requested size against remaining capacity (guarding `size_t` overflow) before moving the cursor.
- Test boundary cases: `0`-byte request, exact fit to the final byte, 1 byte too large, and varied alignments (`1`, `4`, `8`, `16`, `64`).
- Support nested checkpoints restored in LIFO order; verify restoring resets only the cursor (does not alter earlier data).
- No individual `free` operation — storage is reclaimed only on checkpoint restore, full reset, or destroy.

**Scope:** One fixed backing block, aligned allocations, nested checkpoints, reset, and destroy.

**Sources:** *CII* §§6.1–6.2 · *CS:APP* §§2.3.1, 3.9.3 · Chris Wellons (Arena allocator tips) · Ginger Bill (Linear allocation)

---

## Ex 3 · Implement a fixed-size object pool with a free list

**Create:** `pool.c`

**Goal:** Build a fixed-capacity object pool dividing one backing block into equal-sized slots for connection records (e.g., numeric ID + byte counter), linking unused slots through an **intrusive free list** stored inside the unused slots themselves.

**Expected behavior:**
- A 2-slot pool serves two live records and returns `NULL` on a third request.
- Releasing the first record pushes its slot onto the free list so a subsequent allocation reuses that slot without disturbing the other live record.

**Requirements & edge cases to think about:**
- **Slot stride & alignment:** each slot must be large enough and properly aligned for **both** the payload record and the intrusive free-list link pointer — check that slot 1, slot 2, … all satisfy both alignments!
- **Effective type & strict aliasing:** write the free-list link before reading it, and initialize every field of a newly allocated record before reading it.
- Guard invalid frees (e.g., `NULL`, out-of-range pointer, misaligned pointer, or double-free if tracked in debug checks).
- Releasing the whole pool frees the single backing block once cleanly with zero leaks.

**Scope:** Single backing block, one record type, `O(1)` allocate and release.

**Sources:** *CS:APP* §§3.9.3, 9.9.4, 9.9.13–9.9.14 · *OSTEP* §17.4 · *CII* §6.2 · *Modern C* §§12.3, 12.6–12.7 · Ginger Bill (Pool allocators)

---

## Ex 4 · Implement a first-fit allocator with block coalescing

**Create:** `freelist.c`

**Goal:** Build a variable-size **first-fit** allocator inside a single fixed backing block. Maintain a list of free ranges sorted by address, split oversized free blocks on allocation, **coalesce** adjacent free blocks on deallocation, and print the current free holes after each operation.

**Expected behavior:**
- Allocating three blocks `A`, `B`, `C` and freeing `A` then `B` merges their adjacent ranges into one larger contiguous free block (e.g., two adjacent 32-byte holes coalesce into a 64-byte hole, minus/plus header overhead).
- Freeing in any order (`A` then `B`, `B` then `A`, or `A`, `C`, then `B` in the middle) merges both left and right neighbors cleanly so a subsequent large allocation succeeds.

**Requirements & edge cases to think about:**
- **Block headers & alignment:** store each block's total size and status (free/used) cleanly, ensuring returned payloads satisfy alignment and headers are accessed safely without misaligned dereferences (`memcpy` or aligned header strides).
- **Splitting threshold:** only split a free block if the leftover remainder is large enough to hold a valid header plus a minimum usable payload (avoid tiny unusable slivers).
- **Adjacency vs list order:** coalesce only physically adjacent neighbors in memory (`block_end == next_block_start`).
- Test: exact-fit allocation, split allocation, left coalesce, right coalesce, 3-way (left + right) coalesce, external fragmentation rejection (total free bytes sufficient, no single contiguous hole big enough), and `free(NULL)`.

**Scope:** Fixed backing block, single-threaded, first-fit search, splitting, and immediate coalescing.

**Sources:** *CS:APP* §§9.9.4, 9.9.6, 9.9.8, 9.9.10–9.9.11, 9.11.5 · *OSTEP* Ch. 17 · *Modern C* §§12.1–12.2, 12.6 · *Beej's Guide to C* §20.9.1 · Ginger Bill (Free-list allocators)

---

## Ex 5 · Build a polymorphic allocator interface with function pointers

**Create:** `grow.c` (plus allocator interface header/adapters)

**Goal:** Define a C-style polymorphic allocator interface pairing a read-only **vtable** (operation table of function pointers for `alloc(void *ctx, size_t size, size_t align)` and optional `free(void *ctx, void *ptr)`) with a `void *ctx` instance pointer. Build `grow` (`./build/grow <arena|freelist> <text> [--fail-second]`), a growable byte array starting at capacity `4` that doubles via allocate-and-copy using whichever allocator is chosen at runtime.

**Example:**
```console
$ ./build/grow arena abcdef
length=6 capacity=8 data=abcdef
$ ./build/grow freelist abcdef
length=6 capacity=8 data=abcdef
$ ./build/grow freelist abcdef --fail-second
growth failed length=4 capacity=4 data=abcd
```

**Expected behavior:**
- Identical byte-array code works unchanged with both the arena and free-list adapters.
- With `--fail-second` (forcing the 2nd allocation request to fail), growth fails cleanly while preserving `length=4`, `capacity=4`, and `data=abcd`.
- On successful growth, the free-list adapter releases the old 4-byte block immediately (1 individual release), whereas the arena adapter has a `NULL` release callback (0 individual releases; reclaimed only when the owner resets/destroys the arena).

**Requirements & edge cases to think about:**
- Every adapter function must match the exact function pointer signature (no UB casts of incompatible function pointer types).
- Support multiple independent instances sharing one `static const` vtable (e.g., two arenas with separate cursors).
- Never reset a shared arena from inside the byte array; only call `vtable->free` when non-`NULL`.
- Test `--fail-second` under both `arena` and `freelist`, and verify zero leaks under ASan/UBSan.

**Scope:** Two adapters (`arena` and `freelist`), one array client, allocate-and-copy growth only. Save the pool adapter for the final project.

**Sources:** *Beej's Guide to C* §§11.3, 23.7 · *CII* §§5.1, 6.1 · SQLite `sqlite3_mem_methods`

---

## Final Project · Build a word index with arena, pool and free-list allocators

**Work in:** `alloc/`

**Goal:** Build a word-counting text index that accepts **three** polymorphic allocator instances — an **arena** for temporary per-line tokens, an **object pool** for fixed-size word records, and a **coalescing free list** for persistent copied word spellings — and advertises each allocator's capabilities (size/alignment constraints and whether individual release is supported).

**Expected behavior:**
- After processing `red red` across lines and resetting the temporary arena between lines, the index still holds `red 2` with its spelling intact.
- Deleting `red` returns both the word record to the pool and its spelling to the free list.
- An oversized request to the pool adapter fails cleanly without consuming a slot.
- If the spelling allocation fails **after** reserving a record from the pool, the record slot is rolled back (returned to the pool) so earlier counts stay intact and the slot remains available for the next insert.
- Running the same input with the free list supplying **both** records and spellings produces identical counts.

**Requirements:**
1. **Capability checks:** advertise each allocator's limits (e.g., fixed size / max alignment / supports individual free) and verify client requirements before accepting an allocator.
2. **Consistent contracts & rollback:** uniform alignment, overflow, zero-size, and failure semantics across all three backends; publish a new entry only after both record and spelling allocations succeed.
3. **Owner-controlled arena lifecycle:** reset the temporary line arena between lines while permanent records and spellings outlive resets.
4. **Build & tests:** `Makefile` with separate allocator modules, sanitizer build, and `make test` covering multi-line arena resets, deletion + slot/hole reuse, oversized pool rejection, injected mid-insert allocation failure + rollback, free-list-only comparison run, and zero leaks under ASan/UBSan.

**Scope:** Single-threaded, one backing region per allocator, whole-arena reset plus individual release for pool and free list.

**Sources:** *CS:APP* §§9.9.3, 9.9.12–9.9.14 · *CII* §§5.1, 6.1 · *Beej's Guide to C* §23.7 · `man 3 posix_memalign`
