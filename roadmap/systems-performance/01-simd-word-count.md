# PERF-1 · CPU and SIMD Optimization of a Word Counter

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Explore low-level CPU performance on Linux `x86_64` — calling hand-written System V AMD64 assembly from C17, measuring cache locality, branch prediction, and `restrict` auto-vectorization, writing SSE2 byte-matching intrinsics with safe scalar tails, simulating set-associative LRU caches, and building a benchmarked scalar-vs-SSE2 word counter (`vwc`).

- **Platform:** Linux (`x86_64`), C17 (`gcc`) + GNU assembler (`.S`) + SSE2 (`<emmintrin.h>`)
- **Default flags:** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (use `-O2` for benchmarks; add `-fsanitize=address,undefined` in correctness/tail-overread builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · x86-64 assembly from C](#ex-1--call-an-arm64-or-x86-64-assembly-routine-from-c) · [Ex 2 · Locality & compiler opts](#ex-2--benchmark-array-access-patterns-and-compiler-optimizations) · [Ex 3 · SSE2 byte matching](#ex-3--count-matching-bytes-with-neon-or-sse2-intrinsics) · [Ex 4 · LRU cache simulator](#ex-4--simulate-cache-hits-misses-and-lru-eviction) · [Final Project · `vwc`](#final-project--implement-and-benchmark-scalar-and-simd-word-counting)

---

## Ex 1 · Call an ARM64 or x86-64 assembly routine from C

**Work in:** `ex1-asm/` (`sum_c.c`, `sum_asm.S`, `main.c`)

**Goal:** Implement a leaf function `uint64_t sum_bytes(const uint8_t *buf, size_t len)` that sums unsigned bytes into a 64-bit total — once in C17 and once in hand-written **x86-64 System V AMD64 assembly** (`.S`) — and invoke both through the exact same C function pointer to verify identical results across empty, short, and large inputs.

**Example:**
```console
$ ./build/ex1-asm
input [01 02 ff]: C=258 ASM=258 (OK)
input []:         C=0   ASM=0   (OK)
input 4096 bytes: C=522240 ASM=522240 (OK)
```

**Expected behavior:**
- Bytes `01 02 ff` sum to `258` in both the C and assembly implementations.
- An empty input (`len == 0`) returns `0` cleanly without dereferencing `buf`.

**Requirements & edge cases to think about:**
- Follow the **System V AMD64 ABI** on Linux `x86_64`: first argument (`buf`) arrives in `rdi`, second (`len`) in `rsi`, and the `uint64_t` return value goes in `rax`; preserve all callee-saved registers (`rbx`, `rbp`, `r12`–`r15`) and keep the stack 16-byte aligned if you touch it.
- Load each byte zero-extended (`movzbl` / `movzx`) so bytes `>= 0x80` (like `0xff`) add `255`, never `-1`!
- Add `.section .note.GNU-stack,"",@progbits` at the end of `sum_asm.S` so the linker doesn't warn about an executable stack.
- Break at the function entry in `gdb`, inspect `info registers rdi rsi rax`, and compare `objdump -d` between `-O0` and `-O2` builds of the C version.

**Scope:** Leaf assembly routine on Linux `x86_64` (System V AMD64 ABI), 64-bit unsigned sum, zero external calls.

**Sources:** *CS:APP* §§3.7.1–3.7.3 · System V AMD64 ABI · *GDB* (Disassembly & Registers)

---

## Ex 2 · Benchmark array access patterns and compiler optimizations

**Create:** `bench_mem.c`

**Goal:** Write a `-O2` microbenchmark comparing: (1) sequential vs strided (`stride = 4, 64, 4096`) array sums over both a small L1-resident working set (e.g., `16 KiB`) and a large LLC-exceeding working set (e.g., `64 MiB`), (2) counting spaces in predictable (sorted/patterned) vs randomized text to observe branch prediction vs branchless optimization, and (3) a C loop writing one classification byte per input byte into a separate output array compiled **with vs without `restrict`** on the two pointers.

**Example:**
```console
$ gcc -std=c17 -D_POSIX_C_SOURCE=200809L -O2 -Wall -Wextra -Werror -fopt-info-vec-missed bench_mem.c -o build/bench_mem
$ ./build/bench_mem
[sum 16KiB]  seq: 18.4 GB/s | stride-4 (4 passes): 12.1 GB/s (sums match: OK)
[sum 64MiB]  seq: 11.2 GB/s | stride-64: 1.4 GB/s (sums match: OK)
[spaces 4MiB] predictable: 4.9 GB/s | random: 4.8 GB/s (branchless cmov/vectorized)
[classify]    no-restrict vs restrict: inspect objdump -d for alias check removal
```

**Expected behavior:**
- Visiting every byte sequentially and visiting every fourth byte across four disjoint passes (`offset = 0, 1, 2, 3`) produce the exact same sum while showing distinct throughput behavior across working-set sizes.
- Inspecting compiler diagnostics (`-fopt-info-vec-all` on GCC) and disassembly (`objdump -d`) shows whether the compiler emitted a runtime pointer-overlap check without `restrict` vs eliminated it with `restrict`.

**Requirements & edge cases to think about:**
- Prevent dead-code elimination by accumulating and printing/consuming every trial's result (or using a `volatile` sink), warm up before timing, and report median + min/max spread across multiple trials using `CLOCK_MONOTONIC`.
- Keep total useful bytes processed equal across compared runs so throughput (`useful bytes / sec`) is apples-to-apples.
- Always pass genuinely disjoint arrays to the `restrict` version (overlapping pointers violate `restrict` and are undefined behavior).

**Scope:** Optimized (`-O2`) C17 microbenchmarks + disassembly / vectorization report inspection.

**Sources:** *CS:APP* §§5.1, 5.7.1, 5.9.1–5.9.2, 5.11.2, 6.2, 6.4.1, 6.6.1 · *Systems Performance* §§12.1.2–12.1.3, 12.2.1 · *Beej's Guide to C* §16.1.2 (`restrict`) · Ulrich Drepper (*What Every Programmer Should Know About Memory*)

---

## Ex 3 · Count matching bytes with Neon or SSE2 intrinsics

**Create:** `simd_count.c`

**Goal:** Using **x86-64 SSE2 intrinsics** (`<emmintrin.h>`), implement `size_t count_byte_sse2(const uint8_t *buf, size_t len, uint8_t target)` processing 16 bytes per vector iteration with a safe scalar tail, and verify exact agreement against a plain scalar reference across edge lengths, unaligned start pointers, and long all-match runs.

**Example:**
```console
$ ./build/simd_count
len=0..65 (all-match, single-match sliding 0..len-1, unaligned +1..+15): PASS
17 spaces (16 vector + 1 tail): scalar=17 sse2=17 (OK)
100000 all-match bytes (no 8-bit lane wrap): scalar=100000 sse2=100000 (OK)
crossover bench: len=8 (scalar faster) ... len=4096 (sse2 4.2x faster)
```

**Expected behavior:**
- On `17` spaces, one 16-byte SSE2 step handles the first `16` bytes and the scalar tail counts the `17`th byte.
- Sliding a single matching byte from index `15` (last lane of vector 0) to index `16` (first byte of the tail) keeps both scalar and SSE2 counts equal to `1`.
- Runs cleanly under **AddressSanitizer** (`-fsanitize=address,undefined`) on exact-size `malloc(len)` allocations for every `len` in `0..65` — proving zero buffer overreads past `buf + len`!

**Requirements & edge cases to think about:**
- Use unaligned loads (`_mm_loadu_si128`), bytewise equality (`_mm_cmpeq_epi8`), and either bitmask extraction (`_mm_movemask_epi8` + portable bit-count without assuming `-mpopcnt`) or 8-bit lane accumulation (`_mm_sub_epi8` — since `_mm_cmpeq_epi8` yields `0xFF == -1`!) widened via `_mm_sad_epu8` **at least every 255 iterations** so 8-bit lanes never wrap!
- Never read a 16-byte vector when fewer than 16 bytes remain — even if you think the page won't fault, reading past the allocation boundary is UB and ASan will rightly flag it.
- Benchmark across small (`8, 16, 32 B`) and large (`4 KiB, 1 MiB`) buffers to locate the scalar-vs-SIMD crossover point.

**Scope:** Baseline x86-64 SSE2 intrinsics (`<emmintrin.h>`, no AVX2 or `POPCNT` required), scalar tail, exact-bound ASan testing.

**Sources:** *CS:APP* §§2.3.1, 3.4, 5.2, 5.9, 9.11.5 · *Systems Performance* §12.2.1 · Intel Intrinsics Guide (SSE2)

---

## Ex 4 · Simulate cache hits, misses and LRU eviction

**Create:** `cache_sim.c`

**Goal:** Build a read-only set-associative CPU cache simulator parameterized by `(num_sets S, ways E, line_bytes B)` with per-set **LRU eviction** (`./build/cache_sim -s <S> -e <E> -b <B>`). Replay byte-address traces through the cache, splitting each address into `(tag, set_index, line_offset)`, and report total hits, misses, and evictions.

**Example:**
```console
$ printf '0\n32\n0\n' | ./build/cache_sim -s 2 -e 1 -b 16
config: S=2 E=1 B=16 (32B total)
hits=0 misses=3 evictions=2
$ printf '0\n32\n0\n' | ./build/cache_sim -s 1 -e 2 -b 16
config: S=1 E=2 B=16 (32B total)
hits=1 misses=2 evictions=0
```

**Expected behavior:**
- With `16`-byte lines and `32` bytes total capacity, replaying addresses `0, 32, 0`:
  - Direct-mapped (`S=2, E=1, B=16`): `0` and `32` both map to set `0`, thrashing each other on every subsequent access and yielding **3 misses, 0 hits, 2 evictions**.
  - 2-way set-associative (`S=1, E=2, B=16`): `0` and `32` coexist in the two ways, yielding **2 misses, 1 hit, 0 evictions**.
- On equal-capacity caches, comparing sequential, strided, row-major, and column-major matrix traces clearly shows spatial locality and conflict-miss spikes at power-of-two strides.

**Requirements & edge cases to think about:**
- Validate that `S` and `B` are powers of two (`>= 1`) and `E >= 1`, and compute `set_index = (addr >> log2(B)) & (S - 1)` and `tag = addr >> (log2(B) + log2(S))` using `uint64_t` addresses.
- Track LRU recency per set (e.g., monotonic access timestamp per way or a small recency list — optionally echoing the LRU ordering from F-3), preferring any invalid/empty way before evicting the least recently used valid line.
- Keep simulated miss counts distinct from wall-clock timings (real CPUs add hardware prefetchers and out-of-order memory-level parallelism that this model intentionally omits).

**Scope:** Read-only address-trace cache simulator comparing equal capacities across associativities and access patterns.

**Sources:** *CS:APP* §§6.2, 6.4.1–6.4.3, 6.4.7 · CMU 15-213 Cache Lab · `man 1 perf-stat`

---

## Final Project · Implement and benchmark scalar and SIMD word counting

**Work in:** `vwc/` (`wc_core.h`, `wc_scalar.c`, `wc_sse2.c`, `main.c`, `bench.c`, `test_vwc.c`, `Makefile`)

**Goal:** Build **`build/vwc`** (`./build/vwc [--mode scalar|sse2] [file]`) that counts newlines, words, and bytes (using ASCII whitespace: `' '`, `'\t'`, `'\n'`, `'\r'`, `'\v'`, `'\f'`, where a word starts on any transition from whitespace to non-whitespace) from `stdin` or a file. Select either the scalar or SSE2 scanning engine once per run through a common function pointer signature, carry cross-chunk `in_word` state in a caller-owned struct, and benchmark inner-loop scan speed separately from end-to-end file I/O time.

**Example:**
```console
$ printf 'one two\n' | ./build/vwc --mode scalar
1 2 8
$ printf 'one two\n' | ./build/vwc --mode sse2
1 2 8
$ ./build/bench big.txt
config: x86_64 System V ABI | gcc -O2 | SSE2 (16B lanes) | input=64.0 MiB
scalar: scan=410 MB/s (e2e=360 MB/s) | 1200000 10485760 67108864
sse2:   scan=3.8 GB/s (e2e=1.9 GB/s) | 1200000 10485760 67108864 (exact match: OK)
```

**Expected behavior:**
- `printf 'one two\n' | ./build/vwc` prints `1 2 8` in both `--mode scalar` and `--mode sse2`.
- **Boundary check:** splitting the exact same text at chunk sizes `1, 7, 15, 16, 17, 63, 64, 65` — with words straddling both 16-byte vector boundaries and read-buffer boundaries — yields byte-for-byte identical `(lines, words, bytes)` across both engines and every split!

**Requirements:**
1. **Common engine signature & cross-chunk state:** expose one function pointer type (e.g., `void (*wc_scan_fn)(const uint8_t *buf, size_t len, struct wc_state *st)`) storing `lines`, `words`, `bytes`, and `prev_is_space` (initialized to `1` at stream start) inside caller-owned `struct wc_state` — zero global mutable state.
2. **SSE2 whitespace & boundary detection:** classify all six ASCII whitespace bytes in parallel into a 16-bit lane mask (`ws_mask`), derive word-start transitions across both intra-vector lanes and the carried `prev_is_space` bit from the previous vector/chunk, and finish leftover `< 16` bytes safely with the scalar loop (zero overreads under ASan!).
3. **Separate inner-loop vs end-to-end benchmarks:** report scan-only throughput (pre-loaded buffer in RAM) separately from end-to-end file-read + scan throughput, across multiple trials (median + spread), recording compiler flags, ABI, and whether the scan hits memory bandwidth vs compute limits.
4. **Build & tests:** `Makefile` with `-O2` benchmark build and ASan/UBSan test build + `make test` testing empty input, all-whitespace, all-non-whitespace, embedded `NUL` bytes (non-whitespace), lengths `0..65` in exact-size heap buffers, words straddling byte `15/16` and chunk splits, and exact agreement with your scalar engine (and system `LC_ALL=C wc`).

**Scope:** ASCII whitespace word/line/byte counter on Linux `x86_64`, scalar + SSE2 engines, separate scan vs end-to-end benchmarking (AVX2 is an optional extra).

**Sources:** *CS:APP* §§5.7–5.9, 5.12, 9.11.5 · *Systems Performance* §§12.3.5, 12.3.9 · System V AMD64 ABI · Intel Intrinsics Guide (SSE2) · musl `strlen.c` (tail-handling comparison)
