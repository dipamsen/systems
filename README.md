# systems

A hands-on, Linux-focused systems roadmap in C17 and C++20. Covers Unix utilities, memory allocators, and shells up to kernels, networking, compilers, databases, and distributed systems through various projects and exercises. (Heavily based on [OSER](https://oser.cc), see credits below.)

See [PROGRESS.md](PROGRESS.md) for the full checklist across all 36 core projects.

## Tracks

The roadmap is organized into a **Foundation** core (`F-1`–`F-10`) and seven specialization tracks, each composed of multiple projects. Every project breaks down into small, focused exercises that build up to a final project combining the pieces; optional items are marked `(optional)`.

| Track | IDs | Focus |
| --- | --- | --- |
| [Foundation](PROGRESS.md#foundation) | `F-1`–`F-10` | C, data structures, processes, memory, IPC, C++, concurrency, TCP |
| [Computer Architecture](PROGRESS.md#computer-architecture) | `ARCH-1`–`ARCH-3` | 16-bit CPU sim, assembler & static linker, pipelined CPU sim |
| [Database Systems](PROGRESS.md#database-systems) | `DB-1`–`DB-3` | Page-based B+ tree, relational query engine, txn scheduler & deadlock detection |
| [Distributed Systems](PROGRESS.md#distributed-systems) | `DIST-1`–`DIST-5` | Journaled KV, primary-backup, Raft, sharding, deterministic fault sim |
| [Languages and Runtimes](PROGRESS.md#languages-and-runtimes) | `LANG-1`–`LANG-3` | Expression interpreter, bytecode compiler & VM, tracing GC |
| [Networking](PROGRESS.md#networking) | `NET-1`–`NET-4` | Reliable UDP, packet/flow analyzer, event-driven HTTP/1.1, Linux monitor |
| [OS and Kernels](PROGRESS.md#os-and-kernels) | `OS-1`–`OS-8` | Scheduling, xv6, buddy/slab allocators, disk FS, Linux drivers & patches |
| [Systems Performance](PROGRESS.md#systems-performance) | `PERF-1` | Scheduling (`OS-1`), SIMD word counting, Linux monitor (`NET-4`) |

## How to Use

Work through the **Foundation** track first, then pick whichever specialization tracks you care about in any order. You can also jump straight into any individual project that looks interesting!

Create project directories under `solutions/` as you go (matching the paths in [PROGRESS.md](PROGRESS.md)) and check off items as you complete them. For reference solutions, see the `master` branch.

## Repository Layout

- [PROGRESS.md](PROGRESS.md) — track-by-track checklist linking to each project description and solution folder
- `roadmap/` — standalone exercise problem statements and [reading references](./roadmap/REFERENCES.md)
- `solutions/` — your C/C++ implementations, Makefiles, and tests (create as you go)

## Environment & Build

- **Platform:** Linux (`x86_64`), GCC/Clang, GNU Make, GDB, Valgrind, `strace`, `perf`
- **Local man pages (Ubuntu/Debian):** `sudo apt install manpages-dev` (adds section 2 syscall and section 3 C library docs)
- **Default C flags:**
  ```sh
  cc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0 <source.c> -o build/<binary>
  ```
- **Sanitizers (recommended during development):** add `-fsanitize=address,undefined -fno-omit-frame-pointer` for memory, leak, and undefined-behavior checks.

## Credits & License

The roadmap structure and problem descriptions in `roadmap/` and [PROGRESS.md](PROGRESS.md) are based on the [Open Systems Engineering Roadmap (OSER)](https://github.com/sampsn/oser/) by Gabriel Sampson and OSER contributors, licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

Original code, Makefiles, and tests in this repository are licensed under the [MIT License](LICENSE).
