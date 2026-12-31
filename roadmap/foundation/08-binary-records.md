# F-8 · C++ Resource Management and Binary Record Library

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Transition from C to **C++20** by wrapping OS resources in RAII owners, enforcing move-only ownership, slicing memory-mapped files with `std::span` and `std::string_view`, parsing length-prefixed binary records with constrained templates and virtual dispatch, and calling C code cleanly across an `extern "C"` boundary.

- **Platform:** Linux (`x86_64`), C++20 (`g++`) and POSIX
- **Default flags:** `g++ -std=c++20 -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined -fno-omit-frame-pointer` for sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · RAII fd](#ex-1--manage-a-file-descriptor-with-a-c-raii-wrapper) · [Ex 2 · Move semantics](#ex-2--transfer-byte-buffer-ownership-with-c-move-semantics) · [Ex 3 · `mmap` & views](#ex-3--read-a-memory-mapped-file-through-a-bounded-view) · [Ex 4 · Binary records](#ex-4--parse-length-prefixed-binary-records-with-c-templates) · [Ex 5 · Virtual sources](#ex-5--switch-between-file-and-memory-sources-with-virtual-dispatch) · [Ex 6 · Exception safety](#ex-6--replace-a-record-source-with-strong-exception-safety) · [Ex 7 · Templates vs `std::function` *(opt)*](#ex-7--compare-c-templates-and-stdfunction-for-record-visitors-optional) · [Final Project · `librecords`](#final-project--package-librecords-and-call-c-code-from-c)

---

## Ex 1 · Manage a file descriptor with a C++ RAII wrapper

**Create:** `fdinfo.cpp`

**Goal:** Build `fdinfo`, wrapping a POSIX file descriptor in a non-copyable C++ RAII class whose destructor closes the descriptor automatically when leaving scope. Open a path, query its size (`fstat`), and verify descriptor cleanup across repeated successes and failures inside one process.

**Expected behavior:**
- Opening a 3-byte file prints `3`.
- Interleaving 100 successful opens with 100 missing-file opens leaves the process's open file descriptor count (`/proc/self/fd`) unchanged at the end.

**Requirements & edge cases to think about:**
- Delete copy constructor and copy assignment so two wrappers can never double-close the same fd.
- Handle invalid/empty descriptor state (`fd == -1`) safely in the destructor without calling `close(-1)`.
- Acquire the descriptor inside its RAII owner before performing subsequent operations that might throw or return early.
- Destructors must never throw exceptions (`noexcept`).

**Scope:** Non-copyable `UniqueFd` wrapper + `fdinfo` driver testing normal opens, missing files, and fd-count invariance.

**Sources:** *A Tour of C++* §§1.2, 2.3, 4.2–4.3, 5.2, 6.3 · `man 2 open` · `man 2 fstat` · `man 2 close` · cppreference (RAII)

---

## Ex 2 · Transfer byte buffer ownership with C++ move semantics

**Create:** `movebuf.cpp`

**Goal:** Build a move-only byte buffer owning a `std::unique_ptr<std::byte[]>` (plus length) and extend your `UniqueFd` wrapper to be movable too. Read a known-size file into a buffer and transfer ownership to another object without copying its bytes.

**Expected behavior:**
- Moving a buffer holding `abc` transfers ownership to the recipient at the **exact same data address** (`ptr_before == ptr_after`) and leaves the moved-from buffer empty (`size() == 0`, `data() == nullptr`).
- Passing a named move-only buffer by value without `std::move` fails to compile; passing with `std::move` succeeds.
- Move-assigning over an already-filled buffer releases the target's previous allocation without leaking, and self-move-assignment stays safe to destroy.

**Requirements & edge cases to think about:**
- Follow the **Rule of Zero** where `std::unique_ptr` manages storage (keeping moved-from length consistent!), and the **Rule of Five** for your raw-descriptor `UniqueFd` (deleting copy ops, implementing `noexcept` move constructor & move assignment that leaves the source `-1`).
- Handle short `read()` calls when filling the buffer.
- Verify zero leaks and zero double-closes under ASan/UBSan.

**Scope:** `std::unique_ptr<std::byte[]>` buffer + movable `UniqueFd`; test move construction, move assignment, replacement, and self-assignment.

**Sources:** *A Tour of C++* §§1.7, 6.2–6.3, 15.2, 16.6 · *Effective Modern C++* Items 17–18, 23 · cppreference (`unique_ptr`, value categories)

---

## Ex 3 · Read a memory-mapped file through a bounded view

**Create:** `mapped_file.cpp`

**Goal:** Build a move-only RAII `MappedFile` class providing a read-only `mmap` of a regular file and exposing its bytes as a bounded `std::span<const std::byte>` (and `std::string_view`), then print the file's first line without copying its bytes.

**Expected behavior:**
- On a file containing `red\nblue\n`, prints `red` via a zero-copy view.
- On an empty (0-byte) file, reports 0 bytes cleanly **without** calling `mmap` with length `0` (which fails with `EINVAL` on Linux!).
- On a file without a trailing newline, prints the entire line up to the mapping boundary without reading past the end.

**Requirements & edge cases to think about:**
- Use your `UniqueFd` while opening and `fstat`-ing the file: if `fstat` or `mmap` fails, the fd closes automatically, and once `mmap` succeeds, the fd can close while the mapping stays valid until `munmap`.
- Guard `MAP_FAILED` (never store `MAP_FAILED` as if it were `nullptr`) and unmap only when `data != nullptr && size > 0`.
- Consume all `std::span` / `std::string_view` views strictly while the owning `MappedFile` is alive.

**Scope:** Read-only `MAP_PRIVATE` mapping of regular files; zero-copy first-line extraction.

**Sources:** *A Tour of C++* §§4.2–4.4, 6.3, 10.3, 15.3 · `man 2 mmap` · `man 2 fstat` · cppreference (`std::span`, `std::string_view`)

---

## Ex 4 · Parse length-prefixed binary records with C++ templates

**Create:** `record_parser.cpp`

**Goal:** Implement a binary record reader for a stream of big-endian 2-byte length prefixes followed by that many payload bytes, using a **C++20 concept-constrained template** integer decoder (tested on both `uint16_t` and `uint32_t`) and returning a `std::variant` distinguishing a borrowed payload (`std::span<const std::byte>`), clean end-of-input, and a structured decoding error (with byte offset).

**Example:**
Input bytes `00 02 48 69 00 00`:
- Record 0: `2` bytes → `"Hi"`
- Record 1: `0` bytes → empty record (valid!)
- Next read → clean end-of-input

Input bytes `00 02 48 69 00 00 00`:
- Records 0 and 1 succeed; next read reports a **short-header error at offset 6** without advancing past the end.

**Expected behavior:**
- Correctly decodes non-empty records, 0-length records, and records containing embedded NUL (`0x00`) bytes via explicit-length `std::string_view`.
- Rejects short headers, short payloads, and lengths exceeding the 4,096-byte maximum with exact byte offsets and without out-of-bounds reads.

**Requirements & edge cases to think about:**
- Constrain the integer decoder with `std::unsigned_integral` (and `constexpr` header size) and decode byte-by-byte in big-endian order (works at any alignment).
- Copy any text needed beyond the backing buffer's lifetime into an owning `std::string` before reusing/destroying input storage.
- Verify embedded NULs are preserved when exposing `std::string_view(ptr, len)`.

**Scope:** In-memory `std::span<const std::byte>` input, 4,096-byte max record length, big-endian decoding.

**Sources:** *A Tour of C++* §§1.6, 7.3, 8.2, 10.3, 14.2, 15.4 · cppreference (`std::unsigned_integral`, `std::variant`, `std::optional`)

---

## Ex 5 · Switch between file and memory sources with virtual dispatch

**Create:** `sources.cpp`

**Goal:** Define an abstract `ByteSource` base class (with a `virtual ~ByteSource() = default;` and a pure virtual `bytes()` returning `std::span<const std::byte>`) with two concrete implementations — a borrowed `MemorySource` and an owning `FileSource` (`MappedFile`) — select the source at runtime, and pass every decoded record payload to a caller-supplied lambda visitor.

**Expected behavior:**
- Feeding the same 6 bytes (`00 02 48 69 00 00`) via either `MemorySource` or `FileSource` reports `2` records and `2` total payload bytes.
- Destroying a `std::unique_ptr<ByteSource>` invokes the derived destructor and releases file mappings cleanly once.

**Requirements & edge cases to think about:**
- Always declare a `virtual` destructor on any polymorphic base class deleted through a base pointer.
- Capture local counters by reference in a synchronous lambda visitor cleanly, and document that the reader does not store the callback past the call.
- Compare virtual dispatch here against manual C function-pointer tables (vtable structs, as in F-1 `utils` / F-5 `grow`).

**Scope:** One abstract `ByteSource` interface, `MemorySource` + `FileSource`, runtime selection, synchronous lambda visitor.

**Sources:** *A Tour of C++* §§5.3–5.5, 13.4 · *C++ Software Design* Ch. 5 · *Effective Modern C++* Items 31–32 · cppreference (virtual functions, lambdas)

---

## Ex 6 · Replace a record source with strong exception safety

**Create:** `replace_source.cpp`

**Goal:** Extend your record reader to own its active `std::unique_ptr<ByteSource>` and provide a `replace_source(...)` method with the **strong exception safety guarantee**: open and validate the new source completely before swapping it in so any failure leaves the current source, read position, and live resource count untouched.

**Expected behavior:**
- Read record 1 from valid source `A`.
- Attempt to switch to a missing file or a truncated/invalid source `B`: switching throws/fails, `B` is cleanly destroyed, and the next read **still yields record 2 from `A`**!
- Switching to a valid source `C` swaps `C` in and destroys `A` exactly once.

**Requirements & edge cases to think about:**
- Perform all operations that can fail (opening, mapping, header validation) into a local temporary `std::unique_ptr<ByteSource>` before committing via `noexcept` swap/move.
- Track live source counts (e.g., via an injected counter) to prove zero leaks and exact destruction counts on both success and failure paths.
- Keep destructors `noexcept` so stack unwinding can never call `std::terminate`.

**Scope:** Two valid fixtures + one missing/malformed fixture; verify basic vs strong guarantee with live-instance counts.

**Sources:** *A Tour of C++* §§4.2, 5.4, 6.2, 15.2 · cppreference (`std::unique_ptr`, exception safety)

---

## Ex 7 · Compare C++ templates and `std::function` for record visitors *(optional)*

**Create:** `visitors.cpp`

**Goal:** Implement two overloads/versions of your record-visiting loop — one accepting a **C++20 concept-constrained template callable** (`std::invocable<F, std::span<const std::byte>>`) and one accepting a type-erased **`std::function<void(std::span<const std::byte>)>`** — and compare their compile-time checking, runtime swappability, object sizes, and optimized assembly.

**Expected behavior:**
- On payloads of lengths `2`, `0`, and `5`, both versions report `3` records and `7` bytes.
- Passing a callable with the wrong signature fails the concept constraint at compile time.
- Swapping the `std::function` target at runtime changes behavior without recompiling the parser.

**Requirements & edge cases to think about:**
- Inspect `sizeof` of a capturing lambda vs `std::function` and compare `-O2` generated code for both versions.
- Document lifetime contracts for captured references in synchronous callbacks.

**Scope:** Shared parser, synchronous visitors, compile-time vs runtime-erased dispatch comparison.

**Sources:** *A Tour of C++* §§5.4, 7.2, 8.2, 13.4 · cppreference (`std::invocable`, `std::function`)

---

## Final Project · Package `librecords` and call C code from C++

**Work in:** `librecords/`

**Goal:** Package your RAII owners, `ByteSource` hierarchy, and binary record reader into a static C++ library **`build/librecords.a`** and build two clients against it:
1. **`records` (`./build/records <file>`):** counts all records in `<file>` and prints each record's length (plus total count/bytes), reporting the exact byte offset on truncated/malformed input.
2. **`firsthex` (`./build/firsthex <file>`):** prints the first record's payload as space-separated lowercase hex bytes (e.g., `68 65 6c 6c 6f`) by calling a **C17 object file** (`hexformat.c`, optionally adapted from F-1 `showbytes`) across an **`extern "C"`** header boundary!

**Expected behavior:**
- Both clients accept the same file and memory fixtures and report identical error offsets on truncated records.
- No partial payload reaches the C hex formatter on malformed input.
- Repeating a failing parse in a loop leaves zero leaked file descriptors, mappings, or heap memory under ASan/UBSan.

**Requirements:**
1. **Clean C / C++ boundary:** share one header guarded with `#ifdef __cplusplus` / `extern "C"` declaring a narrow C function `(const uint8_t *data, size_t len, FILE *out)` compiled with `cc -std=c17`, and catch all C++ exceptions before crossing back into C.
2. **Strong source-replacement & lifetime checks:** verify `replace_source` rollback against both memory and file backends, and confirm no borrowed `std::span` outlives its owning source.
3. **Build & tests:** `Makefile` compiling `hexformat.c` with `cc -std=c17`, C++ library/clients with `g++ -std=c++20`, archiving `build/librecords.a`, and providing `make test` covering valid fixtures, 0-length records, embedded NULs, truncated header/body error offsets, strong-guarantee rollback, and fd/memory leak checks.

**Scope:** One static C++ library + one C17 object file + two CLI clients (`records`, `firsthex`). `std::pmr` batch allocation is optional.

**Sources:** *A Tour of C++* §§3.2, 4.2, 5.4, 7.2–7.3, 12.7 · cppreference (`extern "C"` language linkage)
