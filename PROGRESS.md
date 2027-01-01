# Roadmap Progress

## Core

| Track | IDs | Focus | Projects | Core items | Optional |
| --- | --- | --- | --- | --- | --- |
| [Foundation](#foundation) | `F-1`–`F-10` | C, data structures, processes, memory, IPC, C++, concurrency, TCP | 10 | 64 | 10 |

## Specializations

| Track | IDs | Focus | Projects | Core items | Optional |
| --- | --- | --- | --- | --- | --- |
| [Computer Architecture](#computer-architecture) | `ARCH-1`–`ARCH-3` | 16-bit CPU sim, assembler & static linker, pipelined CPU sim | 3 | 15 | 0 |
| [Database Systems](#database-systems) | `DB-1`–`DB-3` | Page-based B+ tree, relational query engine, txn scheduler & deadlock detection | 3 | 15 | 0 |
| [Distributed Systems](#distributed-systems) | `DIST-1`–`DIST-5` | Journaled KV, primary-backup, Raft, sharding, deterministic fault sim | 5 *(+1 shared)* | 22 | 0 |
| [Languages and Runtimes](#languages-and-runtimes) | `LANG-1`–`LANG-3` | Expression interpreter, bytecode compiler & VM, tracing GC | 3 | 15 | 0 |
| [Networking](#networking) | `NET-1`–`NET-4` | Reliable UDP, packet/flow analyzer, event-driven HTTP/1.1, Linux monitor | 4 | 24 | 4 |
| [OS and Kernels](#os-and-kernels) | `OS-1`–`OS-8` | Scheduling, xv6, buddy/slab allocators, disk FS, Linux drivers & patches | 7 *(+1 opt)* | 33 | 6 |
| [Systems Performance](#systems-performance) | `PERF-1` | Scheduling (`OS-1`), SIMD word counting, Linux monitor (`NET-4`) | 1 *(+2 shared)* | 5 | 0 |

**Total:** 36 core projects *(+1 optional)* · 193 core items · 20 optional items

---

## Foundation

### F-1 · [Unix command-line utilities in C](roadmap/foundation/01-unix-utils.md)
Solutions: [`solutions/foundation/01-unix-utils/`](solutions/foundation/01-unix-utils/)

- [x] Ex 1 · Implement `echo` using `argc` and `argv` in C
- [x] Ex 2 · Write regression tests and debug the `say` command
- [x] Ex 3 · Implement `cat` with standard input and output
- [x] Ex 4 · Implement `wc` with a word-counting state machine
- [x] Ex 5 · Implement `hexdump` with hexadecimal byte formatting
- [x] Ex 6 · Implement `head` with buffered file input
- [x] Ex 7 · Implement `cp` with POSIX file descriptors
- [x] Ex 8 · Implement literal substring matching for `grep`
- [x] **Final project · Combine seven Unix commands with a function pointer table**

### F-2 · [C library for byte buffers and text parsing](roadmap/foundation/02-byte-buffers.md)
Solutions: [`solutions/foundation/02-byte-buffers/`](solutions/foundation/02-byte-buffers/)

- [x] Ex 1 · Implement a resizable byte array in C
- [x] Ex 2 · Read arbitrary-length lines with a growable buffer
- [x] Ex 3 · Split delimited text into zero-copy field views
- [x] Ex 4 · Find the most delimiters in a fixed-size sliding window
- [ ] Ex 5 · Load a shared library at runtime with `dlopen` *(optional)*
- [x] **Final project · Package `libbytes` and link a text-processing client**

### F-3 · [Least recently used (LRU) cache in C](roadmap/foundation/03-lru-cache.md)
Solutions: [`solutions/foundation/03-lru-cache/`](solutions/foundation/03-lru-cache/)

- [x] Ex 1 · Reorder a playlist with an intrusive linked list
- [x] Ex 2 · Count word frequencies with a hash table
- [ ] Ex 3 · Allocate and reuse record slots with a bitmap
- [ ] Ex 4 · Index cache entries with linear probing
- [ ] **Final project · Combine a hash table and a recency list for LRU eviction**

### F-4 · [Unix shell with pipelines and job control](roadmap/foundation/04-unix-shell.md)
Directory: `solutions/foundation/04-unix-shell/`

- [ ] Ex 1 · Launch and wait for a child process with `fork` and `exec`
- [ ] Ex 2 · Redirect file descriptors with `dup2`
- [ ] Ex 3 · Connect two child processes with a Unix pipe
- [ ] Ex 4 · Parse shell commands, pipelines and redirections
- [ ] Ex 5 · Implement shell built-ins for directories and environment variables
- [ ] Ex 6 · Inspect ELF loading and process memory maps on Linux
- [ ] Ex 7 · Implement foreground and background job control *(optional)*
- [ ] Ex 8 · Trace directory enumeration and path lookup in `ls` *(optional)*
- [ ] Ex 9 · Build a shell syntax tree from postfix tokens *(optional)*
- [ ] **Final project · Combine shell built-ins, redirection and pipelines in `msh`**

### F-5 · [Memory allocator library in C](roadmap/foundation/05-memory-allocator.md)
Directory: `solutions/foundation/05-memory-allocator/`

- [ ] Ex 1 · Implement aligned allocation and deallocation
- [ ] Ex 2 · Implement a bump allocator with arena reset
- [ ] Ex 3 · Implement a fixed-size object pool with a free list
- [ ] Ex 4 · Implement a first-fit allocator with block coalescing
- [ ] Ex 5 · Build a polymorphic allocator interface with function pointers
- [ ] **Final project · Build a word index with arena, pool and free-list allocators**

### F-6 · [Virtual memory and page replacement simulator](roadmap/foundation/06-virtual-memory.md)
Directory: `solutions/foundation/06-virtual-memory/`

- [ ] Ex 1 · Trace CPU loads and memory access patterns
- [ ] Ex 2 · Implement two-level page table translation
- [ ] Ex 3 · Cache address translations in a simulated TLB
- [ ] Ex 4 · Measure page faults and copy-on-write after `fork`
- [ ] Ex 5 · Compare FIFO and Clock page replacement
- [ ] Ex 6 · Implement virtual memory range lookup and updates
- [ ] Ex 7 · Index virtual memory regions with a red-black tree *(optional)*
- [ ] **Final project · Simulate address translation, page faults and eviction**

### F-7 · [Local publish-subscribe message broker](roadmap/foundation/07-pubsub-broker.md)
Directory: `solutions/foundation/07-pubsub-broker/`

- [ ] Ex 1 · Control a worker process with POSIX signals
- [ ] Ex 2 · Exchange a record through POSIX shared memory
- [ ] Ex 3 · Exchange messages over Unix domain sockets
- [ ] Ex 4 · Synchronize a shared ring buffer with semaphores
- [ ] **Final project · Route local messages by topic and handle slow subscribers**

### F-8 · [C++ resource management and binary record library](roadmap/foundation/08-binary-records.md)
Directory: `solutions/foundation/08-binary-records/`

- [ ] Ex 1 · Manage a file descriptor with a C++ RAII wrapper
- [ ] Ex 2 · Transfer byte buffer ownership with C++ move semantics
- [ ] Ex 3 · Read a memory-mapped file through a bounded view
- [ ] Ex 4 · Parse length-prefixed binary records with C++ templates
- [ ] Ex 5 · Switch between file and memory sources with virtual dispatch
- [ ] Ex 6 · Replace a record source with strong exception safety
- [ ] Ex 7 · Compare C++ templates and `std::function` for record visitors *(optional)*
- [ ] **Final project · Package `librecords` and call C code from C++**

### F-9 · [Parallel file search engine in C++](roadmap/foundation/09-parallel-search.md)
Directory: `solutions/foundation/09-parallel-search/`

- [ ] Ex 1 · Reverse input lines with `std::string` and `std::vector`
- [ ] Ex 2 · Search a text file with C++ streams and predicates
- [ ] Ex 3 · Implement a fixed-capacity circular queue with C++ templates
- [ ] Ex 4 · Compare mutexes and atomic counters across threads
- [ ] Ex 5 · Synchronize a bounded work queue with condition variables
- [ ] Ex 6 · Compare mutexes and reader-writer locks on a shared index *(optional)*
- [ ] Ex 7 · Implement a single-producer, single-consumer ring with atomics *(optional)*
- [ ] Ex 8 · Find approximate word matches with edit distance *(optional)*
- [ ] Ex 9 · Compare mutex and lock-free multi-producer queues *(optional)*
- [ ] **Final project · Search files in parallel with a worker pool and bounded queues**

### F-10 · [Multi-client TCP echo server with message framing](roadmap/foundation/10-tcp-echo-server.md)
Directory: `solutions/foundation/10-tcp-echo-server/`

- [ ] Ex 1 · Connect a TCP client and server over loopback
- [ ] Ex 2 · Implement a single-client TCP echo server
- [ ] Ex 3 · Encode length-prefixed messages in network byte order
- [ ] Ex 4 · Decode partial and consecutive length-prefixed frames
- [ ] Ex 5 · Upload a file over TCP and receive a reply after half-close
- [ ] Ex 6 · Implement a nonblocking TCP relay with `poll` and backpressure
- [ ] **Final project · Multiplex framed TCP echo clients with `poll`**

## Computer Architecture

*Relevant foundation:* [`F-2`](#f-2--c-library-for-byte-buffers-and-text-parsing) (buffers & parsing) · [`F-4`](#f-4--unix-shell-with-pipelines-and-job-control) (ELF & process maps) · [`F-6`](#f-6--virtual-memory-and-page-replacement-simulator) (address translation & TLB)

### ARCH-1 · [A 16-bit CPU simulator](roadmap/computer-architecture/01-cpu-16bit.md)
Directory: `solutions/computer-architecture/01-cpu-16bit/`

- [ ] Ex 1 · Build an adder one bit at a time
- [ ] Ex 2 · Commit a register update on a clock edge
- [ ] Ex 3 · Decode and validate an instruction word
- [ ] Ex 4 · Execute one instruction and report its effects
- [ ] **Final project · Run and trace a complete machine program**

### ARCH-2 · [An assembler and static linker](roadmap/computer-architecture/02-assembler-linker.md)
Directory: `solutions/computer-architecture/02-assembler-linker/`

- [ ] Ex 1 · Translate assembly with numeric operands
- [ ] Ex 2 · Resolve forward and backward labels
- [ ] Ex 3 · Emit symbols and relocation records
- [ ] Ex 4 · Place modules and apply fixups
- [ ] **Final project · Link two modules and run the resulting image**

### ARCH-3 · [A pipelined CPU simulator](roadmap/computer-architecture/03-pipelined-cpu.md)
Directory: `solutions/computer-architecture/03-pipelined-cpu/`

- [ ] Ex 1 · Move independent instructions through three stages
- [ ] Ex 2 · Forward arithmetic results into dependent operations
- [ ] Ex 3 · Hold a consumer until a load completes
- [ ] Ex 4 · Squash the wrong path after a branch
- [ ] **Final project · Check retirement against a sequential CPU**

## Database Systems

*Relevant foundation:* [`F-3`](#f-3--least-recently-used-lru-cache-in-c) (hash tables & LRU) · [`F-5`](#f-5--memory-allocator-library-in-c) (arenas & pools) · [`F-8`](#f-8--c-resource-management-and-binary-record-library) (binary records & `mmap`) · [`F-9`](#f-9--parallel-file-search-engine-in-c) (concurrency)

### DB-1 · [A page-based B+ tree index](roadmap/database-systems/01-bplus-tree.md)
Directory: `solutions/database-systems/01-bplus-tree/`

- [ ] Ex 1 · Encode and validate a leaf page
- [ ] Ex 2 · Route point lookups through separators
- [ ] Ex 3 · Bulk-load sorted keys into balanced levels
- [ ] Ex 4 · Scan across linked leaves
- [ ] **Final project · Reopen and audit a searchable index image**

### DB-2 · [A relational query engine](roadmap/database-systems/02-query-engine.md)
Directory: `solutions/database-systems/02-query-engine/`

- [ ] Ex 1 · Pull rows through a scan and a filter
- [ ] Ex 2 · Join rows with nested loops
- [ ] Ex 3 · Build and probe a hash join
- [ ] Ex 4 · Count matches by group and sort the result
- [ ] **Final project · Explain three plans for the same query**

### DB-3 · [A transaction scheduler and deadlock detector](roadmap/database-systems/03-txn-scheduler.md)
Directory: `solutions/database-systems/03-txn-scheduler/`

- [ ] Ex 1 · Build a conflict graph from a history
- [ ] Ex 2 · Grant shared and exclusive locks
- [ ] Ex 3 · Undo a failed transfer before releasing locks
- [ ] Ex 4 · Find a cycle among waiting transactions
- [ ] **Final project · Replay concurrent transfers and verify committed history**

## Distributed Systems

*Relevant foundation:* [`F-7`](#f-7--local-publish-subscribe-message-broker) (pub-sub & backpressure) · [`F-9`](#f-9--parallel-file-search-engine-in-c) (concurrency) · [`F-10`](#f-10--multi-client-tcp-echo-server-with-message-framing) (TCP framing & `poll`)

### DIST-1 · [Journaled key-value store with crash recovery](roadmap/distributed-systems/01-journaled-kv.md)
Directory: `solutions/distributed-systems/01-journaled-kv/`

- [ ] Ex 1 · Encode and append binary journal records
- [ ] Ex 2 · Recover a journal after an interrupted write
- [ ] Ex 3 · Compact a journal into an atomic snapshot
- [ ] Ex 4 · Index journal offsets with a skip list
- [ ] Ex 5 · Filter key lookups with a Bloom filter
- [ ] **Final project · Build a key-value store with journal replay and compaction**

### DIST-2 · [Primary-backup key-value replication](roadmap/distributed-systems/02-primary-backup.md)
Directory: `solutions/distributed-systems/02-primary-backup/`

- [ ] Ex 1 · Deduplicate retried counter updates with request IDs
- [ ] Ex 2 · Replicate a journal from a primary to a follower
- [ ] Ex 3 · Test client retries with delayed and lost replies
- [ ] **Final project · Replicate a key-value service and test ambiguous write outcomes**

### DIST-3 · [Raft consensus for a replicated key-value store](roadmap/distributed-systems/03-raft-kv.md)
Directory: `solutions/distributed-systems/03-raft-kv/`

- [ ] Ex 1 · Simulate Raft leader elections
- [ ] Ex 2 · Replicate and commit Raft log entries
- [ ] Ex 3 · Recover Raft state across crashes and leadership changes
- [ ] **Final project · Implement linearizable key-value operations with Raft**

### DIST-4 · [Sharded key-value store with range migration](roadmap/distributed-systems/04-sharded-kv.md)
Directory: `solutions/distributed-systems/04-sharded-kv/`

- [ ] Ex 1 · Assign keys to shards with consistent hashing
- [ ] Ex 2 · Route key operations to replicated shard groups
- [ ] Ex 3 · Migrate a key range between shards
- [ ] **Final project · Benchmark a sharded key-value store under skewed workloads**

### DIST-5 · [Deterministic distributed systems test harness](roadmap/distributed-systems/05-fault-sim.md)
Directory: `solutions/distributed-systems/05-fault-sim/`

- [ ] Ex 1 · Replay distributed events with a virtual clock
- [ ] Ex 2 · Inject network and node failures and compare clocks
- [ ] Ex 3 · Check single-key histories for linearizability
- [ ] **Final project · Replay distributed failures and verify operation histories**

- **Shared:** [`OS-4`](#os-4--block-based-filesystem-in-a-disk-image) *Block-based filesystem in a disk image* (tracked under OS and Kernels)

## Languages and Runtimes

*Relevant foundation:* [`F-2`](#f-2--c-library-for-byte-buffers-and-text-parsing) (text parsing & views) · [`F-4`](#f-4--unix-shell-with-pipelines-and-job-control) (syntax trees) · [`F-5`](#f-5--memory-allocator-library-in-c) (memory allocators)

### LANG-1 · [An interpreter for a small expression language](roadmap/languages-and-runtimes/01-interpreter.md)
Directory: `solutions/languages-and-runtimes/01-interpreter/`

- [ ] Ex 1 · Scan a line into tokens and byte ranges
- [ ] Ex 2 · Parse nested expressions into a syntax tree
- [ ] Ex 3 · Resolve each name to its enclosing binding
- [ ] Ex 4 · Evaluate a resolved tree with explicit arithmetic rules
- [ ] **Final project · Run a line-oriented interpreter with diagnostics**

### LANG-2 · [A bytecode compiler and virtual machine](roadmap/languages-and-runtimes/02-bytecode-vm.md)
Directory: `solutions/languages-and-runtimes/02-bytecode-vm/`

- [ ] Ex 1 · Run an arithmetic stack machine
- [ ] Ex 2 · Compile arithmetic and scoped names
- [ ] Ex 3 · Patch forward jumps for conditionals
- [ ] Ex 4 · Reject inconsistent stack states before execution
- [ ] **Final project · Compare the compiler and interpreter on the same inputs**

### LANG-3 · [A tracing garbage collector](roadmap/languages-and-runtimes/03-tracing-gc.md)
Directory: `solutions/languages-and-runtimes/03-tracing-gc/`

- [ ] Ex 1 · Allocate tagged pairs in a fixed heap
- [ ] Ex 2 · Trace all objects reachable from the roots
- [ ] Ex 3 · Sweep unmarked slots and reset survivors
- [ ] Ex 4 · Keep temporary values alive across allocation
- [ ] **Final project · Collect garbage while a stack machine constructs values**

## Networking

*Relevant foundation:* [`F-7`](#f-7--local-publish-subscribe-message-broker) (sockets & backpressure) · [`F-10`](#f-10--multi-client-tcp-echo-server-with-message-framing) (TCP framing, half-close & `poll`)

### NET-1 · [Reliable file transfer over UDP](roadmap/networking/01-reliable-udp.md)
Solutions: [`solutions/networking/01-reliable-udp/`](solutions/networking/01-reliable-udp/)

- [ ] Ex 1 · Implement a UDP datagram echo service
- [ ] Ex 2 · Encode DNS address queries and parse UDP replies
- [ ] Ex 3 · Simulate UDP loss, delay and reordering with a relay
- [ ] Ex 4 · Implement stop-and-wait retransmission with acknowledgements
- [ ] Ex 5 · Simulate a sliding window with selective retransmission
- [ ] **Final project · Transfer files over UDP with a sliding window and retransmissions**

### NET-2 · [Offline packet capture and flow analyzer](roadmap/networking/02-packet-analyzer.md)
Directory: `solutions/networking/02-packet-analyzer/`

- [ ] Ex 1 · Decode Ethernet and ARP records from a packet capture
- [ ] Ex 2 · Validate IPv4 headers and select routes by longest prefix
- [ ] Ex 3 · Group TCP and UDP packets into flows
- [ ] Ex 4 · Reconstruct TCP byte ranges and retransmissions
- [ ] Ex 5 · Find reachable hosts and shortest paths with DFS and BFS
- [ ] Ex 6 · Compute least-cost routes with Dijkstra’s algorithm
- [ ] Ex 7 · Track host connectivity with union-find *(optional)*
- [ ] **Final project · Reconstruct network flows and protocol timelines from packet captures**

### NET-3 · [Event-driven HTTP/1.1 file server](roadmap/networking/03-http-server.md)
Directory: `solutions/networking/03-http-server/`

- [ ] Ex 1 · Parse incremental HTTP/1.1 requests
- [ ] Ex 2 · Generate HTTP responses for file requests
- [ ] Ex 3 · Compare level-triggered and edge-triggered `epoll`
- [ ] Ex 4 · Schedule connection deadlines with a min-heap and `timerfd`
- [ ] Ex 5 · Deliver worker results to an event loop with `eventfd`
- [ ] Ex 6 · Verify an HTTPS server certificate and hostname *(optional)*
- [ ] **Final project · Serve HTTP files with an event loop and worker threads**

### NET-4 · [Linux process, TCP and scheduler monitor](roadmap/networking/04-linux-monitor.md)
Directory: `solutions/networking/04-linux-monitor/`

- [ ] Ex 1 · Sample Linux process CPU, memory and context switches
- [ ] Ex 2 · Measure TCP socket queues under receiver load
- [ ] Ex 3 · Trace scheduler wakeups and build a latency histogram
- [ ] Ex 4 · Compare insertion sort, merge sort and quicksort on scheduler traces
- [ ] Ex 5 · Simulate network receive interrupts and NAPI polling *(optional)*
- [ ] Ex 6 · Trace Linux network interrupts, softirqs and NAPI *(optional)*
- [ ] **Final project · Correlate process samples, TCP queues and scheduler latency**

## OS and Kernels

*Relevant foundation:* [`F-4`](#f-4--unix-shell-with-pipelines-and-job-control) (processes & signals) · [`F-5`](#f-5--memory-allocator-library-in-c) (memory allocators) · [`F-6`](#f-6--virtual-memory-and-page-replacement-simulator) (virtual memory & page faults) · [`F-7`](#f-7--local-publish-subscribe-message-broker) (IPC)

### OS-1 · [CPU scheduling policy simulator](roadmap/os-and-kernels/01-cpu-scheduler.md)
Directory: `solutions/os-and-kernels/01-cpu-scheduler/`

- [ ] Ex 1 · Simulate first-come, first-served and round-robin scheduling
- [ ] Ex 2 · Simulate multilevel feedback queue scheduling
- [ ] Ex 3 · Measure Linux scheduler wakeup latency under CPU contention
- [ ] Ex 4 · Simulate priority inversion and priority inheritance
- [ ] **Final project · Compare round-robin and feedback queue scheduling on task traces**

### OS-2 · [Process monitoring and scheduling in xv6](roadmap/os-and-kernels/02-xv6-monitor.md)
Directory: `solutions/os-and-kernels/02-xv6-monitor/`

- [ ] Ex 1 · Trace xv6 boot and shell startup in QEMU
- [ ] Ex 2 · Add a per-process system call counter to xv6
- [ ] Ex 3 · Map a read-only process ID page into xv6 user space
- [ ] Ex 4 · Implement weighted CPU scheduling in xv6
- [ ] Ex 5 · Trace pipe blocking and wakeups in xv6
- [ ] Ex 6 · Inspect Linux namespaces and cgroup resource limits *(optional)*
- [ ] **Final project · Monitor process dispatches and sleeps under two xv6 schedulers**

### OS-3 · [Buddy and slab allocator simulator](roadmap/os-and-kernels/03-buddy-slab-allocator.md)
Directory: `solutions/os-and-kernels/03-buddy-slab-allocator/`

- [ ] Ex 1 · Track physical page allocation with a bitmap
- [ ] Ex 2 · Implement buddy allocation for contiguous pages
- [ ] Ex 3 · Implement a slab cache for fixed-size objects
- [ ] **Final project · Combine buddy page allocation with slab object caches**

### OS-4 · [Block-based filesystem in a disk image](roadmap/os-and-kernels/04-disk-filesystem.md)
Directory: `solutions/os-and-kernels/04-disk-filesystem/`

- [ ] Ex 1 · Identify hard links by walking a directory tree
- [ ] Ex 2 · Compare buffered file copying with memory-mapped copying
- [ ] Ex 3 · Implement block I/O on a disk image
- [ ] Ex 4 · Map directory entries to inodes and data blocks
- [ ] **Final project · Implement file storage and hard links in a disk image**

### OS-5 · [Linux character device for system status snapshots](roadmap/os-and-kernels/05-linux-status-dev.md)
Directory: `solutions/os-and-kernels/05-linux-status-dev/`

- [ ] Ex 1 · Build, load and unload a Linux kernel module
- [ ] Ex 2 · Manage dynamically allocated records in a Linux kernel list
- [ ] Ex 3 · Implement a read-only Linux character device
- [ ] **Final project · Expose per-open status snapshots through a Linux device**

### OS-6 · [Linux character driver with a shared byte queue](roadmap/os-and-kernels/06-linux-queue-driver.md)
Directory: `solutions/os-and-kernels/06-linux-queue-driver/`

- [ ] Ex 1 · Implement device reads and writes for a single message
- [ ] Ex 2 · Implement blocking reads and polling with kernel wait queues
- [ ] Ex 3 · Cancel delayed kernel work during module removal
- [ ] **Final project · Integrate blocking I/O, polling and a kernel byte queue**

### OS-7 · [Linux kernel patch for per-CPU statistics](roadmap/os-and-kernels/07-linux-percpu-patch.md)
Directory: `solutions/os-and-kernels/07-linux-percpu-patch/`

- [ ] Ex 1 · Build and boot an ARM64 Linux kernel in QEMU
- [ ] Ex 2 · Read Linux CPU time counters from procfs
- [ ] Ex 3 · Generate a procfs report with `seq_file`
- [ ] Ex 4 · Compute a rebuild order from a dependency graph
- [ ] Ex 5 · Trace ARM64 exceptions and interrupts in QEMU *(optional)*
- [ ] **Final project · Add a per-CPU procfs report to Linux and prepare a patch series**

### OS-8 · [Linux kernel regression and rollback testing](roadmap/os-and-kernels/08-linux-regression.md) *(optional project)*
Directory: `solutions/os-and-kernels/08-linux-regression/`

- [ ] Ex 1 · Automate Linux guest boot and kernel version checks *(optional)*
- [ ] Ex 2 · Generate a repeatable TCP service workload *(optional)*
- [ ] Ex 3 · Rehearse a Linux kernel rollback and verify service recovery *(optional)*
- [ ] Final project · Compare Linux kernel releases under a network service workload *(optional)*

## Systems Performance

*Relevant foundation:* [`F-5`](#f-5--memory-allocator-library-in-c) (allocators) · [`F-6`](#f-6--virtual-memory-and-page-replacement-simulator) (memory access patterns & TLB) · [`F-9`](#f-9--parallel-file-search-engine-in-c) (atomics & false sharing)

- **Shared:** [`OS-1`](#os-1--cpu-scheduling-policy-simulator) *CPU scheduling policy simulator* (tracked under OS and Kernels)

### PERF-1 · [CPU and SIMD optimization of a word counter](roadmap/systems-performance/01-simd-word-count.md)
Directory: `solutions/systems-performance/01-simd-word-count/`

- [ ] Ex 1 · Call an ARM64 or x86-64 assembly routine from C
- [ ] Ex 2 · Benchmark array access patterns and compiler optimizations
- [ ] Ex 3 · Count matching bytes with Neon or SSE2 intrinsics
- [ ] Ex 4 · Simulate cache hits, misses and LRU eviction
- [ ] **Final project · Implement and benchmark scalar and SIMD word counting**

- **Shared:** [`NET-4`](#net-4--linux-process-tcp-and-scheduler-monitor) *Linux process, TCP and scheduler monitor* (tracked under Networking)
