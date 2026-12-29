# 1.3 · Least Recently Used (LRU) Cache in C

Build a fixed-capacity key-value cache in C that evicts the least recently used entry in `O(1)` average time, combining an intrusive doubly linked recency list, open-addressed hash table, and bitmap slot allocator.

- **Platform:** Linux (`x86_64`), C17
- **Default flags:** `-std=c17 -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined -fno-omit-frame-pointer` for sanitizer builds)
- **Build dir:** `build/` (gitignored)
- **References:** See [REFERENCES.md](../REFERENCES.md) for book abbreviations (`ODS`, `LKD`, `Beej's Guide to C`, etc.)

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
