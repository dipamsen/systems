# Roadmap Progress


Start with **Foundation** in order, then take any specialization track. See [roadmap/REFERENCES.md](roadmap/REFERENCES.md) for book abbreviations.

## Summary

| Track | Focus | Projects | Core items | Optional |
| --- | --- | --- | --- | --- |
| [1. Foundation](#1-foundation) | C, data structures, processes, memory, IPC, C++, concurrency, TCP | 10 | 64 | 10 |
| [2. OS and Kernels](#2-os-and-kernels) | Scheduling, xv6, buddy/slab allocators, disk FS, Linux drivers & patches | 7 *(+1 opt)* | 33 | 6 |
| [3. Networking](#3-networking) | Reliable UDP, packet/flow analyzer, event-driven HTTP/1.1, Linux monitor | 4 | 24 | 4 |
| [4. Distributed Systems](#4-distributed-systems) | Journaled KV, primary-backup, Raft, sharding, deterministic fault sim | 5 | 22 | 0 |
| [5. Systems Performance](#5-systems-performance) | Scheduling, SIMD word counting, Linux perf/TCP/scheduler monitoring | 1 *(+2 shared)* | 5 | 0 |
| [6. Computer Architecture](#6-computer-architecture) | 16-bit CPU sim, assembler & static linker, pipelined CPU sim | 3 | 15 | 0 |
| [7. Languages and Runtimes](#7-languages-and-runtimes) | Expression interpreter, bytecode compiler & VM, tracing GC | 3 | 15 | 0 |
| [8. Database Systems](#8-database-systems) | Page-based B+ tree, relational query engine, txn scheduler & deadlock detection | 3 | 15 | 0 |
| **Total** | | **36** *(+1 opt)* | **193** | **20** |

---

## 1. Foundation

### 1.1 [Unix command-line utilities in C](roadmap/foundation/01-unix-utils.md)
Directory: `solutions/foundation/01-unix-utils/`

- [x] Ex 1 · Implement `echo` using `argc` and `argv` in C
- [x] Ex 2 · Write regression tests and debug the `say` command
- [x] Ex 3 · Implement `cat` with standard input and output
- [x] Ex 4 · Implement `wc` with a word-counting state machine
- [x] Ex 5 · Implement `hexdump` with hexadecimal byte formatting
- [x] Ex 6 · Implement `head` with buffered file input
- [x] Ex 7 · Implement `cp` with POSIX file descriptors
- [x] Ex 8 · Implement literal substring matching for `grep`
- [x] **Final project · Combine seven Unix commands with a function pointer table**

### 1.2 [C library for byte buffers and text parsing](roadmap/foundation/02-byte-buffers.md)
Directory: `solutions/foundation/02-byte-buffers/`

- [x] Ex 1 · Implement a resizable byte array in C
- [x] Ex 2 · Read arbitrary-length lines with a growable buffer
- [x] Ex 3 · Split delimited text into zero-copy field views
- [x] Ex 4 · Find the most delimiters in a fixed-size sliding window
- [ ] **Final project · Package `libbytes` and link a text-processing client**
- *Optional:*
  - [ ] Ex 5 · Load a shared library at runtime with `dlopen` *(optional)*

### 1.3 Least recently used (LRU) cache in C
Directory: `solutions/foundation/03-lru-cache/`

- [ ] Ex 1 · Reorder a playlist with an intrusive linked list
- [ ] Ex 2 · Count word frequencies with a hash table
- [ ] Ex 3 · Allocate and reuse record slots with a bitmap
- [ ] Ex 4 · Index cache entries with linear probing
- [ ] **Final project · Combine a hash table and a recency list for LRU eviction**

### 1.4 Unix shell with pipelines and job control
Directory: `solutions/foundation/04-unix-shell/`

- [ ] Ex 1 · Launch and wait for a child process with `fork` and `exec`
- [ ] Ex 2 · Redirect file descriptors with `dup2`
- [ ] Ex 3 · Connect two child processes with a Unix pipe
- [ ] Ex 4 · Parse shell commands, pipelines and redirections
- [ ] Ex 5 · Implement shell built-ins for directories and environment variables
- [ ] Ex 6 · Inspect ELF loading and process memory maps on Linux
- [ ] **Final project · Combine shell built-ins, redirection and pipelines in `msh`**
- *Optional:*
  - [ ] Ex 7 · Implement foreground and background job control *(optional)*
  - [ ] Ex 8 · Trace directory enumeration and path lookup in `ls` *(optional)*
  - [ ] Ex 9 · Build a shell syntax tree from postfix tokens *(optional)*

### 1.5 Memory allocator library in C
Directory: `solutions/foundation/05-memory-allocator/`

- [ ] Ex 1 · Implement aligned allocation and deallocation
- [ ] Ex 2 · Implement a bump allocator with arena reset
- [ ] Ex 3 · Implement a fixed-size object pool with a free list
- [ ] Ex 4 · Implement a first-fit allocator with block coalescing
- [ ] Ex 5 · Build a polymorphic allocator interface with function pointers
- [ ] **Final project · Build a word index with arena, pool and free-list allocators**

### 1.6 Virtual memory and page replacement simulator
Directory: `solutions/foundation/06-virtual-memory/`

- [ ] Ex 1 · Trace CPU loads and memory access patterns
- [ ] Ex 2 · Implement two-level page table translation
- [ ] Ex 3 · Cache address translations in a simulated TLB
- [ ] Ex 4 · Measure page faults and copy-on-write after `fork`
- [ ] Ex 5 · Compare FIFO and Clock page replacement
- [ ] Ex 6 · Implement virtual memory range lookup and updates
- [ ] **Final project · Simulate address translation, page faults and eviction**
- *Optional:*
  - [ ] Ex 7 · Index virtual memory regions with a red-black tree *(optional)*

### 1.7 Local publish-subscribe message broker
Directory: `solutions/foundation/07-pubsub-broker/`

- [ ] Ex 1 · Control a worker process with POSIX signals
- [ ] Ex 2 · Exchange a record through POSIX shared memory
- [ ] Ex 3 · Exchange messages over Unix domain sockets
- [ ] Ex 4 · Synchronize a shared ring buffer with semaphores
- [ ] **Final project · Route local messages by topic and handle slow subscribers**

### 1.8 C++ resource management and binary record library
Directory: `solutions/foundation/08-binary-records/`

- [ ] Ex 1 · Manage a file descriptor with a C++ RAII wrapper
- [ ] Ex 2 · Transfer byte buffer ownership with C++ move semantics
- [ ] Ex 3 · Read a memory-mapped file through a bounded view
- [ ] Ex 4 · Parse length-prefixed binary records with C++ templates
- [ ] Ex 5 · Switch between file and memory sources with virtual dispatch
- [ ] Ex 6 · Replace a record source with strong exception safety
- [ ] **Final project · Package `librecords` and call C code from C++**
- *Optional:*
  - [ ] Ex 7 · Compare C++ templates and `std::function` for record visitors *(optional)*

### 1.9 Parallel file search engine in C++
Directory: `solutions/foundation/09-parallel-search/`

- [ ] Ex 1 · Reverse input lines with `std::string` and `std::vector`
- [ ] Ex 2 · Search a text file with C++ streams and predicates
- [ ] Ex 3 · Implement a fixed-capacity circular queue with C++ templates
- [ ] Ex 4 · Compare mutexes and atomic counters across threads
- [ ] Ex 5 · Synchronize a bounded work queue with condition variables
- [ ] **Final project · Search files in parallel with a worker pool and bounded queues**
- *Optional:*
  - [ ] Ex 6 · Compare mutexes and reader-writer locks on a shared index *(optional)*
  - [ ] Ex 7 · Implement a single-producer, single-consumer ring with atomics *(optional)*
  - [ ] Ex 8 · Find approximate word matches with edit distance *(optional)*
  - [ ] Ex 9 · Compare mutex and lock-free multi-producer queues *(optional)*

### 1.10 Multi-client TCP echo server with message framing
Directory: `solutions/foundation/10-tcp-echo-server/`

- [ ] Ex 1 · Connect a TCP client and server over loopback
- [ ] Ex 2 · Implement a single-client TCP echo server
- [ ] Ex 3 · Encode length-prefixed messages in network byte order
- [ ] Ex 4 · Decode partial and consecutive length-prefixed frames
- [ ] Ex 5 · Upload a file over TCP and receive a reply after half-close
- [ ] Ex 6 · Implement a nonblocking TCP relay with `poll` and backpressure
- [ ] **Final project · Multiplex framed TCP echo clients with `poll`**

## 2. OS and Kernels

### 2.1 CPU scheduling policy simulator
Directory: `solutions/os-and-kernels/01-cpu-scheduler/`

- [ ] Ex 1 · Simulate first-come, first-served and round-robin scheduling
- [ ] Ex 2 · Simulate multilevel feedback queue scheduling
- [ ] Ex 3 · Measure Linux scheduler wakeup latency under CPU contention
- [ ] Ex 4 · Simulate priority inversion and priority inheritance
- [ ] **Final project · Compare round-robin and feedback queue scheduling on task traces**

### 2.2 Process monitoring and scheduling in xv6
Directory: `solutions/os-and-kernels/02-xv6-monitor/`

- [ ] Ex 1 · Trace xv6 boot and shell startup in QEMU
- [ ] Ex 2 · Add a per-process system call counter to xv6
- [ ] Ex 3 · Map a read-only process ID page into xv6 user space
- [ ] Ex 4 · Implement weighted CPU scheduling in xv6
- [ ] Ex 5 · Trace pipe blocking and wakeups in xv6
- [ ] **Final project · Monitor process dispatches and sleeps under two xv6 schedulers**
- *Optional:*
  - [ ] Ex 6 · Inspect Linux namespaces and cgroup resource limits *(optional)*

### 2.3 Buddy and slab allocator simulator
Directory: `solutions/os-and-kernels/03-buddy-slab-allocator/`

- [ ] Ex 1 · Track physical page allocation with a bitmap
- [ ] Ex 2 · Implement buddy allocation for contiguous pages
- [ ] Ex 3 · Implement a slab cache for fixed-size objects
- [ ] **Final project · Combine buddy page allocation with slab object caches**

### 2.4 Block-based filesystem in a disk image
Directory: `solutions/os-and-kernels/04-disk-filesystem/`

- [ ] Ex 1 · Identify hard links by walking a directory tree
- [ ] Ex 2 · Compare buffered file copying with memory-mapped copying
- [ ] Ex 3 · Implement block I/O on a disk image
- [ ] Ex 4 · Map directory entries to inodes and data blocks
- [ ] **Final project · Implement file storage and hard links in a disk image**

### 2.5 Linux character device for system status snapshots
Directory: `solutions/os-and-kernels/05-linux-status-dev/`

- [ ] Ex 1 · Build, load and unload a Linux kernel module
- [ ] Ex 2 · Manage dynamically allocated records in a Linux kernel list
- [ ] Ex 3 · Implement a read-only Linux character device
- [ ] **Final project · Expose per-open status snapshots through a Linux device**

### 2.6 Linux character driver with a shared byte queue
Directory: `solutions/os-and-kernels/06-linux-queue-driver/`

- [ ] Ex 1 · Implement device reads and writes for a single message
- [ ] Ex 2 · Implement blocking reads and polling with kernel wait queues
- [ ] Ex 3 · Cancel delayed kernel work during module removal
- [ ] **Final project · Integrate blocking I/O, polling and a kernel byte queue**

### 2.7 Linux kernel patch for per-CPU statistics
Directory: `solutions/os-and-kernels/07-linux-percpu-patch/`

- [ ] Ex 1 · Build and boot an ARM64 Linux kernel in QEMU
- [ ] Ex 2 · Read Linux CPU time counters from procfs
- [ ] Ex 3 · Generate a procfs report with `seq_file`
- [ ] Ex 4 · Compute a rebuild order from a dependency graph
- [ ] **Final project · Add a per-CPU procfs report to Linux and prepare a patch series**
- *Optional:*
  - [ ] Ex 5 · Trace ARM64 exceptions and interrupts in QEMU *(optional)*

### 2.8 Linux kernel regression and rollback testing *(optional project)*
Directory: `solutions/os-and-kernels/08-linux-regression/`

- [ ] Final project · Compare Linux kernel releases under a network service workload *(optional)*
- *Optional:*
  - [ ] Ex 1 · Automate Linux guest boot and kernel version checks *(optional)*
  - [ ] Ex 2 · Generate a repeatable TCP service workload *(optional)*
  - [ ] Ex 3 · Rehearse a Linux kernel rollback and verify service recovery *(optional)*

## 3. Networking

### 3.1 Reliable file transfer over UDP
Directory: `solutions/networking/01-reliable-udp/`

- [ ] Ex 1 · Implement a UDP datagram echo service
- [ ] Ex 2 · Encode DNS address queries and parse UDP replies
- [ ] Ex 3 · Simulate UDP loss, delay and reordering with a relay
- [ ] Ex 4 · Implement stop-and-wait retransmission with acknowledgements
- [ ] Ex 5 · Simulate a sliding window with selective retransmission
- [ ] **Final project · Transfer files over UDP with a sliding window and retransmissions**

### 3.2 Offline packet capture and flow analyzer
Directory: `solutions/networking/02-packet-analyzer/`

- [ ] Ex 1 · Decode Ethernet and ARP records from a packet capture
- [ ] Ex 2 · Validate IPv4 headers and select routes by longest prefix
- [ ] Ex 3 · Group TCP and UDP packets into flows
- [ ] Ex 4 · Reconstruct TCP byte ranges and retransmissions
- [ ] Ex 5 · Find reachable hosts and shortest paths with DFS and BFS
- [ ] Ex 6 · Compute least-cost routes with Dijkstra’s algorithm
- [ ] **Final project · Reconstruct network flows and protocol timelines from packet captures**
- *Optional:*
  - [ ] Ex 7 · Track host connectivity with union-find *(optional)*

### 3.3 Event-driven HTTP/1.1 file server
Directory: `solutions/networking/03-http-server/`

- [ ] Ex 1 · Parse incremental HTTP/1.1 requests
- [ ] Ex 2 · Generate HTTP responses for file requests
- [ ] Ex 3 · Compare level-triggered and edge-triggered `epoll`
- [ ] Ex 4 · Schedule connection deadlines with a min-heap and `timerfd`
- [ ] Ex 5 · Deliver worker results to an event loop with `eventfd`
- [ ] **Final project · Serve HTTP files with an event loop and worker threads**
- *Optional:*
  - [ ] Ex 6 · Verify an HTTPS server certificate and hostname *(optional)*

### 3.4 Linux process, TCP and scheduler monitor
Directory: `solutions/networking/04-linux-monitor/`

- [ ] Ex 1 · Sample Linux process CPU, memory and context switches
- [ ] Ex 2 · Measure TCP socket queues under receiver load
- [ ] Ex 3 · Trace scheduler wakeups and build a latency histogram
- [ ] Ex 4 · Compare insertion sort, merge sort and quicksort on scheduler traces
- [ ] **Final project · Correlate process samples, TCP queues and scheduler latency**
- *Optional:*
  - [ ] Ex 5 · Simulate network receive interrupts and NAPI polling *(optional)*
  - [ ] Ex 6 · Trace Linux network interrupts, softirqs and NAPI *(optional)*

## 4. Distributed Systems

### 4.1 Journaled key-value store with crash recovery
Directory: `solutions/distributed-systems/01-journaled-kv/`

- [ ] Ex 1 · Encode and append binary journal records
- [ ] Ex 2 · Recover a journal after an interrupted write
- [ ] Ex 3 · Compact a journal into an atomic snapshot
- [ ] Ex 4 · Index journal offsets with a skip list
- [ ] Ex 5 · Filter key lookups with a Bloom filter
- [ ] **Final project · Build a key-value store with journal replay and compaction**

### 4.2 Primary-backup key-value replication
Directory: `solutions/distributed-systems/02-primary-backup/`

- [ ] Ex 1 · Deduplicate retried counter updates with request IDs
- [ ] Ex 2 · Replicate a journal from a primary to a follower
- [ ] Ex 3 · Test client retries with delayed and lost replies
- [ ] **Final project · Replicate a key-value service and test ambiguous write outcomes**

### 4.3 Raft consensus for a replicated key-value store
Directory: `solutions/distributed-systems/03-raft-kv/`

- [ ] Ex 1 · Simulate Raft leader elections
- [ ] Ex 2 · Replicate and commit Raft log entries
- [ ] Ex 3 · Recover Raft state across crashes and leadership changes
- [ ] **Final project · Implement linearizable key-value operations with Raft**

### 4.4 Sharded key-value store with range migration
Directory: `solutions/distributed-systems/04-sharded-kv/`

- [ ] Ex 1 · Assign keys to shards with consistent hashing
- [ ] Ex 2 · Route key operations to replicated shard groups
- [ ] Ex 3 · Migrate a key range between shards
- [ ] **Final project · Benchmark a sharded key-value store under skewed workloads**

### 4.5 Deterministic distributed systems test harness
Directory: `solutions/distributed-systems/05-fault-sim/`

- [ ] Ex 1 · Replay distributed events with a virtual clock
- [ ] Ex 2 · Inject network and node failures and compare clocks
- [ ] Ex 3 · Check single-key histories for linearizability
- [ ] **Final project · Replay distributed failures and verify operation histories**

- **Shared:** *Block-based filesystem in a disk image* (tracked in its primary track)

## 5. Systems Performance

- **Shared:** *CPU scheduling policy simulator* (tracked in its primary track)

### 5.1 CPU and SIMD optimization of a word counter
Directory: `solutions/systems-performance/01-simd-word-count/`

- [ ] Ex 1 · Call an ARM64 or x86-64 assembly routine from C
- [ ] Ex 2 · Benchmark array access patterns and compiler optimizations
- [ ] Ex 3 · Count matching bytes with Neon or SSE2 intrinsics
- [ ] Ex 4 · Simulate cache hits, misses and LRU eviction
- [ ] **Final project · Implement and benchmark scalar and SIMD word counting**

- **Shared:** *Linux process, TCP and scheduler monitor* (tracked in its primary track)

## 6. Computer Architecture

### 6.1 A 16-bit CPU simulator
Directory: `solutions/computer-architecture/01-cpu-16bit/`

- [ ] Ex 1 · Build an adder one bit at a time
- [ ] Ex 2 · Commit a register update on a clock edge
- [ ] Ex 3 · Decode and validate an instruction word
- [ ] Ex 4 · Execute one instruction and report its effects
- [ ] **Final project · Run and trace a complete machine program**

### 6.2 An assembler and static linker
Directory: `solutions/computer-architecture/02-assembler-linker/`

- [ ] Ex 1 · Translate assembly with numeric operands
- [ ] Ex 2 · Resolve forward and backward labels
- [ ] Ex 3 · Emit symbols and relocation records
- [ ] Ex 4 · Place modules and apply fixups
- [ ] **Final project · Link two modules and run the resulting image**

### 6.3 A pipelined CPU simulator
Directory: `solutions/computer-architecture/03-pipelined-cpu/`

- [ ] Ex 1 · Move independent instructions through three stages
- [ ] Ex 2 · Forward arithmetic results into dependent operations
- [ ] Ex 3 · Hold a consumer until a load completes
- [ ] Ex 4 · Squash the wrong path after a branch
- [ ] **Final project · Check retirement against a sequential CPU**

## 7. Languages and Runtimes

### 7.1 An interpreter for a small expression language
Directory: `solutions/languages-and-runtimes/01-interpreter/`

- [ ] Ex 1 · Scan a line into tokens and byte ranges
- [ ] Ex 2 · Parse nested expressions into a syntax tree
- [ ] Ex 3 · Resolve each name to its enclosing binding
- [ ] Ex 4 · Evaluate a resolved tree with explicit arithmetic rules
- [ ] **Final project · Run a line-oriented interpreter with diagnostics**

### 7.2 A bytecode compiler and virtual machine
Directory: `solutions/languages-and-runtimes/02-bytecode-vm/`

- [ ] Ex 1 · Run an arithmetic stack machine
- [ ] Ex 2 · Compile arithmetic and scoped names
- [ ] Ex 3 · Patch forward jumps for conditionals
- [ ] Ex 4 · Reject inconsistent stack states before execution
- [ ] **Final project · Compare the compiler and interpreter on the same inputs**

### 7.3 A tracing garbage collector
Directory: `solutions/languages-and-runtimes/03-tracing-gc/`

- [ ] Ex 1 · Allocate tagged pairs in a fixed heap
- [ ] Ex 2 · Trace all objects reachable from the roots
- [ ] Ex 3 · Sweep unmarked slots and reset survivors
- [ ] Ex 4 · Keep temporary values alive across allocation
- [ ] **Final project · Collect garbage while a stack machine constructs values**

## 8. Database Systems

### 8.1 A page-based B+ tree index
Directory: `solutions/database-systems/01-bplus-tree/`

- [ ] Ex 1 · Encode and validate a leaf page
- [ ] Ex 2 · Route point lookups through separators
- [ ] Ex 3 · Bulk-load sorted keys into balanced levels
- [ ] Ex 4 · Scan across linked leaves
- [ ] **Final project · Reopen and audit a searchable index image**

### 8.2 A relational query engine
Directory: `solutions/database-systems/02-query-engine/`

- [ ] Ex 1 · Pull rows through a scan and a filter
- [ ] Ex 2 · Join rows with nested loops
- [ ] Ex 3 · Build and probe a hash join
- [ ] Ex 4 · Count matches by group and sort the result
- [ ] **Final project · Explain three plans for the same query**

### 8.3 A transaction scheduler and deadlock detector
Directory: `solutions/database-systems/03-txn-scheduler/`

- [ ] Ex 1 · Build a conflict graph from a history
- [ ] Ex 2 · Grant shared and exclusive locks
- [ ] Ex 3 · Undo a failed transfer before releasing locks
- [ ] Ex 4 · Find a cycle among waiting transactions
- [ ] **Final project · Replay concurrent transfers and verify committed history**
