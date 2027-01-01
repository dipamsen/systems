# OS-4 · Block-Based Filesystem in a Disk Image

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a persistent block-based filesystem (`imgfs`) inside a regular Linux file in C17 — starting by inspecting real Linux inodes and hard links, comparing buffered vs memory-mapped file copies, abstracting positioned block I/O across memory and file backends, modeling directories, inodes, and link counts, and encoding a complete superblock, free-block bitmap, inode table, and flat directory on disk.

- **Platform:** Linux (`x86_64`), C17 (`gcc`)
- **Default flags:** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Hard links & inodes](#ex-1--identify-hard-links-by-walking-a-directory-tree) · [Ex 2 · Buffered vs `mmap` copy](#ex-2--compare-buffered-file-copying-with-memory-mapped-copying) · [Ex 3 · Block I/O backends](#ex-3--implement-block-io-on-a-disk-image) · [Ex 4 · Directories & inodes](#ex-4--map-directory-entries-to-inodes-and-data-blocks) · [Final Project · `imgfs`](#final-project--implement-file-storage-and-hard-links-in-a-disk-image)

---

## Ex 1 · Identify hard links by walking a directory tree

**Create:** `linkwalk.c`

**Goal:** Write a recursive directory tree walker (`./build/linkwalk <dir>`) that calls `lstat()` on each entry (skipping `.` and `..` and never following symbolic links), prints each entry's type, byte size, link count (`st_nlink`), device ID (`st_dev`), and inode number (`st_ino`), and groups paths sharing the exact same `(st_dev, st_ino)` as hard links to one file.

**Example:**
```console
$ ./build/linkwalk ./testtree
reg  size=12  nlink=2  dev=2050 ino=1048577  ./testtree/a.txt
reg  size=12  nlink=2  dev=2050 ino=1048577  ./testtree/sub/b.txt
lnk  size=5   nlink=1  dev=2050 ino=1048578  ./testtree/sym -> a.txt
hard-link group (dev=2050 ino=1048577): ./testtree/a.txt, ./testtree/sub/b.txt
```

**Expected behavior:**
- Two names created with `ln` report the same `(st_dev, st_ino)` and `nlink=2`; unlinking one leaves the other readable with `nlink=1`.
- Symbolic links are reported with their own `lstat` metadata (`S_ISLNK`) and never traversed into cycles.

**Requirements & edge cases to think about:**
- Do not rely on `dirent->d_type` (some filesystems return `DT_UNKNOWN`) — always use `lstat()` on the joined path!
- Reset `errno = 0` before `readdir()` to distinguish end-of-directory from read errors, and close every `DIR *` cleanly so deep trees don't exhaust file descriptors.

**Scope:** Controlled local directory tree, recursive `opendir`/`readdir`/`lstat` traversal, no symlink following.

**Sources:** *TLPI* §§14.5, 15.1, 18.8–18.9 · *LKD* Ch. 13 (VFS, pp. 275–278) · `man 2 lstat`, `man 3 readdir`

---

## Ex 2 · Compare buffered file copying with memory-mapped copying

**Create:** `copycmp.c`

**Goal:** Implement two file-copying modes (`./build/copycmp --mode <buf|mmap> <src> <dst>`): (1) a fixed-buffer `read`/`write` loop handling short transfers and `EINTR`, and (2) mapping the input read-only with `mmap(PROT_READ, MAP_PRIVATE)` and writing from the mapped address range (plus `fsync(dst_fd)` before closing). Verify both produce byte-for-byte identical outputs on empty files, small files, and `4097`-byte (`page + 1`) files.

**Example:**
```console
$ head -c 4097 /dev/urandom > big.bin
$ ./build/copycmp --mode buf  big.bin out_buf.bin && cmp big.bin out_buf.bin
$ ./build/copycmp --mode mmap big.bin out_mmap.bin && cmp big.bin out_mmap.bin
$ : > empty.bin
$ ./build/copycmp --mode mmap empty.bin out_empty.bin && cmp empty.bin out_empty.bin
```

**Expected behavior:**
- Both `--mode buf` and `--mode mmap` produce exact copies on `0`-byte files and `4097`-byte (`page_size + 1`) binary files.
- `empty.bin` succeeds cleanly in `--mode mmap` without calling `mmap` with length `0` (which fails with `EINVAL` on Linux!).

**Requirements & edge cases to think about:**
- Check `fstat(src_fd, &st)` and verify `S_ISREG(st.st_mode)` before `mmap`; handle `st.st_size == 0` by creating/truncating `<dst>` and skipping `mmap`/`munmap`.
- Always loop on short `write()` calls even when writing from an `mmap`ped source buffer, check `fsync(dst_fd)` and `close(dst_fd)` errors, and always `munmap()` before returning.

**Scope:** Regular file copies into a new output file, `0`-byte and cross-page boundary tests, explicit durability via `fsync`.

**Sources:** *TLPI* §§4.4–4.5, 13.1, 13.3, 49.4–49.5 · *CS:APP* §10.5.1 · `man 2 read`, `man 2 write`, `man 2 mmap`, `man 2 fsync`

---

## Ex 3 · Implement block I/O on a disk image

**Create:** `blockdev.h`, `blockdev.c`, `test_blockdev.c`

**Goal:** Define a clean **block-device interface** (function pointers `read_block` / `write_block` + `void *ctx`, fixed `512`-byte block size, explicit block count) implemented by **two interchangeable backends**: an in-memory byte array and a regular disk-image file backed by `pread()`/`pwrite()`. Add a free-block bitmap reserving metadata blocks at the front of the image, run an identical sequence of reads/writes against both backends, and verify exact agreement including boundary blocks.

**Example:**
```console
$ ./build/test_blockdev
block 3 -> byte offset 1536 (writing block 3 leaves block 2 & block 4 intact: OK)
last valid block (N-1): OK | block N (out of range): REJECTED
reserved metadata blocks (0..3): protected from data allocation (OK)
mem backend vs file backend (200 ops): byte-for-byte MATCH
```

**Expected behavior:**
- With `512`-byte blocks numbered from `0`, block `3` maps to exact byte offset `1536`, and writing block `3` leaves adjacent blocks `2` and `4` untouched.
- Reading or writing block `N` (first out-of-range block) returns an explicit error on both backends without modifying the image.
- The free-block allocator never allocates reserved metadata blocks (`0..first_data_block - 1`).

**Requirements & edge cases to think about:**
- Check `block_num * block_size` for overflow before casting to `off_t` (using `size_t` / `__builtin_mul_overflow`), and loop on short `pread()`/`pwrite()` transfers so a full `512`-byte block is always moved!
- Pre-size a newly formatted disk image (`ftruncate` or writing zero blocks) so `pread` on valid untouched blocks returns zeros rather than short EOF.

**Scope:** Single-writer `512`-byte block device abstraction with memory and file backends + reserved-range bitmap.

**Sources:** *TLPI* §5.6 · *CS:APP* §§2.3.1, 2.3.4 · *OSTEP* §40.5 · *xv6* §10.7 · *CII* §§2.1–2.4 · *Beej's Guide to C* §23.7 · `man 2 pread`

---

## Ex 4 · Map directory entries to inodes and data blocks

**Create:** `inmem_fs.c`

**Goal:** Build an in-memory flat filesystem separating **directory entries** (`name -> inode_num`) from **inodes** (`in_use`, `size`, `link_count`, fixed array of direct data-block numbers) and a free-block bitmap. Implement `create`, `find`, `link`, `remove` (unlink), and a diagnostic dump showing active inodes, link counts, and allocated data blocks.

**Example:**
```console
$ ./build/inmem_fs
create "a" (700B -> 2 blocks: [4, 5], ino=1, nlink=1)
link "a" -> "b" (ino=1, nlink=2; same blocks [4, 5], zero data copied)
remove "a" -> ino=1 nlink=1, blocks [4, 5] STILL allocated, find("b") -> OK
remove "b" -> ino=1 nlink=0, blocks [4, 5] RECLAIMED (free bitmap restored)
```

**Expected behavior:**
- Creating `a`, hard-linking `b` to `a`, and removing `a` keeps the inode and all its data blocks alive (`nlink == 1`) and readable via `b`.
- Removing `b` drops `nlink` to `0`, freeing the inode and returning every one of its data blocks to the free bitmap!
- Attempting to create/link an already-existing filename or remove a missing filename fails cleanly without mutating state.

**Requirements & edge cases to think about:**
- Translate logical file offsets into `(direct_index = offset / 512, block_offset = offset % 512)` and handle partially occupied final blocks (e.g., `700`-byte file occupies `512` bytes in block 0 + `188` bytes in block 1).
- Check inode/block capacity before partially committing a `create` so out-of-space errors roll back cleanly without leaking blocks or directory slots.

**Scope:** Flat single-directory in-memory filesystem with direct block pointers and hard-link reference counting (no open-file handles).

**Sources:** *OSTEP* §40.4 · *xv6* §§10.8–10.9 · *TLPI* §§18.1–18.2 · `man 2 link`, `man 2 unlink`

---

## Final Project · Implement file storage and hard links in a disk image

**Work in:** `imgfs/` (`blockdev.h/.c`, `layout.h/.c`, `fs.h/.c`, `main.c`, `test_imgfs.c`, `Makefile`)

**Goal:** Build **`build/imgfs`** (`./build/imgfs <image> <format|list|put|get|link|rm|fsck> ...`), persisting your superblock (magic, format version, block size, region offsets/counts), free-block bitmap, inode table, flat directory, and data blocks inside a fixed-size disk image file using explicit fixed-width little-endian serialization (zero raw C struct dumps!). Reopen the image fresh on every command, reject unknown format versions or truncated images, and include an `fsck` audit verifying bitmap-vs-inode consistency.

**Example:**
```console
$ ./build/imgfs disk.img format
formatted disk.img (256 blocks x 512B = 131072B, version=1)
$ ./build/imgfs disk.img put a hello.bin
stored "a" (ino=1, 700B, 2 blocks)
$ ./build/imgfs disk.img link a b
linked "b" -> ino=1 (nlink=2)
$ ./build/imgfs disk.img rm a
removed "a" (ino=1 still alive, nlink=1)
$ ./build/imgfs disk.img get b out.bin && cmp hello.bin out.bin
$ ./build/imgfs disk.img fsck
fsck: OK (1 live inode, 1 dirent, 2 data blocks match bitmap)
```

**Expected behavior:**
- `put a`, `link a b`, `rm a`, exit, reopen, `get b` recovers the exact original bytes (verified with both buffered and `mmap` copies from Ex 2!).
- Removing `b` (last name) reclaims the inode and all its data blocks so `fsck` confirms the free bitmap matches a fresh reachability scan (`0` leaked blocks).
- **Boundary check:** truncating a disposable copy of `disk.img` by `1` block (`512` bytes) or bumping its superblock version byte causes `imgfs` to reject the image cleanly on reopen rather than silently reading garbage.

**Requirements:**
1. **Explicit on-disk encoding:** define exact fixed byte offsets and little-endian field widths for the superblock, inode records, and directory entries (reject unknown `magic`/`version` and verify `image_size == total_blocks * block_size` on open).
2. **Backend parity:** run the exact same filesystem test suite against both the **in-memory** and **file-backed** `blockdev` implementations from Ex 3.
3. **Full `fsck` consistency checker:** verify every directory entry points to an in-use inode, every inode's `nlink` equals its actual directory-entry count, no two inodes share a data block, and the free-block bitmap matches the exact union of reserved metadata blocks + live inode blocks.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering Ex 1–4 unit tests, format/put/get/link/rm across separate invocations, hard-link survival + final-unlink reclamation, `fsck`, truncated-image & bad-version rejection, and zero leaks.

**Scope:** Fixed-size single-image persistent filesystem, one flat directory, direct inode block pointers, clean-close consistency (crash journaling and kernel mounting out of scope).

**Sources:** *OSTEP* §§40.2–40.5, 42.1 · *xv6* §§10.4–10.9 (`fs.c`, `log.c`) · *TLPI* §§18.1–18.4 · SQLite File Format
