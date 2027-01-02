# OS-3 · Buddy and Slab Allocator Simulator

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Model the two layers of Linux kernel physical memory management in C17 — starting with a reserved-aware page-frame bitmap, building a power-of-two buddy allocator with `XOR` sibling coalescing, carving backing pages into aligned fixed-size slab caches with `empty`/`partial`/`full` lists, and combining both layers so empty slabs return frames to the buddy allocator under memory pressure.

- **Platform:** Linux (`x86_64`), C17 (`gcc`)
- **Default flags:** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Frame bitmap](#ex-1--track-physical-page-allocation-with-a-bitmap) · [Ex 2 · Buddy allocator](#ex-2--implement-buddy-allocation-for-contiguous-pages) · [Ex 3 · Slab cache](#ex-3--implement-a-slab-cache-for-fixed-size-objects) · [Final Project · Buddy + slab manager](#final-project--combine-buddy-page-allocation-with-slab-object-caches)

---

## Ex 1 · Track physical page allocation with a bitmap

**Create:** `frame_bitmap.c`

**Goal:** Build a physical page-frame bitmap tracker (`1` bit per frame, supporting arbitrary non-multiple-of-64 frame counts) with explicit reserved ranges, single-frame and contiguous-run allocation, checked deallocation, and a query reporting the longest uninterrupted run of free frames.

**Example:**
```console
$ ./build/frame_bitmap
frames 0..7 (reserved: 0, 4): free=6 longest_run=3
alloc_run(3) -> frame 1..3 | free=3 longest_run=3
free(0) [reserved] -> REJECTED
free(1) twice      -> REJECTED (double free)
```

**Expected behavior:**
- With frames `0..7` and frames `0` and `4` reserved, free frames form `{1, 2, 3}` and `{5, 6, 7}`, so the longest free run is `3`.
- Attempting to free a reserved frame, an already-free frame, or an out-of-range frame fails cleanly without corrupting the bitmap.

**Requirements & edge cases to think about:**
- Mask unused trailing bits in the final bitmap word when `num_frames` is not a multiple of `64` so scans never hand out nonexistent frames!
- Keep reserved frames tracked separately (or immutable) so a bug can never accidentally release kernel/MMIO reserved memory into the free pool.

**Scope:** Flat 1-bit-per-frame bitmap with reserved ranges and contiguous run scanning.

**Sources:** *LKD* Ch. 12 (pp. 231–237) · *CII* §13.2 · *Linux Virtual Memory* §§6.1–6.3 · Linux Kernel Docs (`mm/physical_memory.html`)

---

## Ex 2 · Implement buddy allocation for contiguous pages

**Create:** `buddy.c`

**Goal:** Implement a power-of-two **buddy page allocator** over a region of `2^MAX_ORDER` frames organized into per-order free lists (`order 0` = 1 page, `order 1` = 2 pages, ..., `order k` = `2^k` pages). Round each request up to the smallest order `k` with `2^k >= pages`, split higher-order blocks down as needed, and on free merge recursively **only** with the exact same-order sibling buddy (`frame ^ (1u << k)`) when that buddy is also free.

**Example:**
```console
$ ./build/buddy
init 16 pages: order4=[0]
alloc(3 pages -> order 2, 4 pages): granted frame 0 (waste=1 page) | free: order2=[4] order3=[8]
alloc(4 pages -> order 2):          granted frame 4                | free: order3=[8]
free(frame 0, order 2) + free(frame 4, order 2) -> merged to order 3 [0], merged with [8] -> order4=[0]
```

**Expected behavior:**
- Requesting `3` pages allocates a `4`-page (`order 2`) block and reports `1` page of internal rounding waste.
- Freeing both order-2 halves (`0` and `4`) merges them into an `8`-page (`order 3`) block; freeing non-buddies (e.g., `2` and `4` of order `1`) does **not** merge them even though they are adjacent!
- Demonstrates external fragmentation where total free pages exceed a request yet no single aligned contiguous block of the required order exists.

**Requirements & edge cases to think about:**
- Compute a block's unique buddy at order `k` as `buddy = frame_idx ^ (1u << k)` (relative to base `0`), and check **both** that `buddy` is free **and** that its current free order equals `k` before removing it from free list `k` and climbing to `k + 1`!
- Validate every free against allocated-block metadata (reject double frees, unaligned frame indices, and mismatched orders) and print free blocks grouped by order.

**Scope:** Power-of-two frame pool, per-order free lists, splitting, buddy coalescing, fragmentation & rounding reporting.

**Sources:** *Linux Virtual Memory* §§6.1–6.3 · *CS:APP* §9.9.4 · *OSTEP* §17.4 · Ginger Bill (*Memory Allocation Strategies: Buddy Allocators*)

---

## Ex 3 · Implement a slab cache for fixed-size objects

**Create:** `slab.c`, `slab_util.h`

**Goal:** Build a fixed-size **slab object cache** (`SlabCache`) backed by simulated page-sized slabs that subdivides each slab into aligned object slots with an intrusive free list and classifies every slab into `empty`, `partial`, or `full` lists. Use `static inline` helpers in `slab_util.h` for repeated slot/alignment math (avoiding macro side-effect bugs), and run the same workload on two struct layouts (poorly ordered vs tightly ordered fields) to show how compiler padding changes objects-per-slab.

**Example:**
```console
$ ./build/slab
cache (4 objects/slab):
  alloc #1..#4 -> slabs: full=1 partial=0 empty=0
  alloc #5     -> slabs: full=1 partial=1 empty=0 (allocated slab #2)
  free  #5     -> slabs: full=1 partial=0 empty=1 (slab #2 now empty)
padding check (64B slab): padded struct (24B) -> 2 objs/slab | compact struct (16B) -> 4 objs/slab
```

**Expected behavior:**
- When each slab holds `4` objects, allocating a `5`th live object allocates a second slab; freeing that `5`th object transitions the second slab from `partial` to `empty`.
- Every returned slot meets the object's required alignment (`alignof`), and `static inline` helpers evaluate arguments exactly once with full C type checking.

**Requirements & edge cases to think about:**
- Ensure every slot is at least `sizeof(void *)` (or your embedded free-index width) and properly aligned to `max(align, alignof(void *))`, and track `live_count` per slab so transitions between `empty` (`0`), `partial` (`1..cap-1`), and `full` (`cap`) are always exact.
- Reject double frees and pointers not belonging to any slab owned by that cache.

**Scope:** Ordinary heap-allocated pages simulating multiple slabs, two record layouts, alignment + `static inline` helpers.

**Sources:** *LKD* Ch. 12 (pp. 245–249) · *Linux Virtual Memory* §§8.1.7–8.1.8, 8.2.3 · *Beej's Guide to C* §§19.5.1, 41.1.1 · Linux Kernel Docs (`mm/slab.html`)

---

## Final Project · Combine buddy page allocation with slab object caches

**Work in:** `kmem/` (`buddy.h/.c`, `slab.h/.c`, `kmem.h/.c`, `main.c`, `test_kmem.c`, `Makefile`)

**Goal:** Build **`build/kmem`**, a unified kernel-style memory manager handling both contiguous page-order requests (via your Ex 2 buddy allocator) and small fixed-size object requests across two distinct slab caches (Ex 3) backed by buddy pages. Retain empty slabs for fast object reuse under normal load, automatically shrink/reclaim `empty` slabs back to the buddy allocator whenever a page request needs space, and report live ownership, rounding waste, failures, and largest contiguous free block.

**Example:**
```console
$ ./build/kmem
region: 8 pages (4096B each), caches: small(32B), medium(128B)
boundary check:
  1 live obj in slab on frame 0 -> alloc_pages(8): FAILED (live slab preserved!)
  free last live obj -> slab moves to empty -> alloc_pages(8): reclaimed empty slab, merged to order 3 -> GRANTED!
stats: page_allocs=4 obj_allocs=120 rounding_waste_pages=1 empty_slabs_reclaimed=2
```

**Expected behavior:**
- After all objects in a slab are freed, a subsequent page request reclaims that empty slab back to the buddy allocator (coalescing buddies if possible) so the page request succeeds without touching any live object!
- **Boundary check:** leave **one** live object inside a slab and request a full-region contiguous page block — verify the request fails safely while keeping the live object intact; then free that single live object, repeat the page request, and confirm empty-slab reclamation + buddy merging succeeds and restores the full contiguous block.

**Requirements:**
1. **Strict single-owner page invariant:** every managed physical frame has **exactly one** owner at any instant (`BUDDY_FREE`, `PAGE_ALLOC`, or `SLAB_CACHE[i]`), verified by an audit function asserting `buddy_free_pages + direct_alloc_pages + sum(slab_pages) == total_pages`!
2. **Pressure-triggered slab shrinking:** allocate from `partial` slabs first, then `empty` cached slabs, and request a fresh buddy page only when neither exists; when a buddy allocation cannot be satisfied, drain `empty` slabs from caches back to the buddy allocator and retry before reporting `OOM`.
3. **Kernel mapping notes:** briefly note in comments/README how this model maps onto Linux's `alloc_pages`, `kmalloc` (slab-backed physically contiguous), and `vmalloc` (virtually contiguous, non-contiguous physical frames).
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering Ex 1–3 unit tests, single-owner frame accounting, partial-slab protection, empty-slab shrink + full-order coalescing, and zero leaks.

**Scope:** One simulated physical memory region, buddy page allocator + two slab caches (virtual address translation kept separate).

**Sources:** *LKD* Ch. 12 (pp. 238–249) · *Linux Device Drivers* §8.1.1 · *Linux Virtual Memory* §§6.1–6.3, 8.1.7–8.1.8 · *xv6* §§3.4–3.5 · Linux Kernel Docs (`mm/slab.html`, `mm/physical_memory.html`, `core-api/memory-allocation.html`)
