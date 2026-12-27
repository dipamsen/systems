# OSER Systems Engineering Progress

Tracking the [Open Systems Engineering Roadmap](https://oser.cc/systems-engineering-roadmap.md) (local reference: `reference/oser-roadmap.md`).

- **Mode:** Coach mode (brief → implement → test/review → iterate)
- **Languages:** C17 / C++20 (default flags: `-std=c17 -Wall -Wextra -Werror -g -O0`, plus `-fsanitize=address,undefined` for debugging)
- **Strategy:** Core exercises first (skip macOS-only); optional exercises in a second pass

## Overall totals (Linux scope)
- **Core projects:** 36 (157 exercises + 36 final projects = 193 items)
- **Optional (second pass):** 16 optional exercises in core projects + 1 optional project (Linux kernel regression testing)
- **Completed:** 1 / 193 core items

---

## Foundation

### Unix command-line utilities in C
Directory: `foundation/01-unix-utils/`

- [x] Ex 1 · Implement `echo` using `argc` and `argv` in C
- [ ] Ex 1 · Write regression tests and debug the `say` command
- [ ] Ex 1 · Implement `cat` with standard input and output
- [ ] Ex 1 · Implement `wc` with a word-counting state machine
- [ ] Ex 1 · Implement `hexdump` with hexadecimal byte formatting
- [ ] Ex 1 · Implement `head` with buffered file input
- [ ] Ex 1 · Implement `cp` with POSIX file descriptors
- [ ] Ex 1 · Implement literal substring matching for `grep`
- [ ] **Final project · Combine seven Unix commands with a function pointer table**

### C library for byte buffers and text parsing
Directory: `foundation/02-byte-buffers/`

- [ ] Ex 1 · Implement a resizable byte array in C
- [ ] Ex 1 · Read arbitrary-length lines with a growable buffer
- [ ] Ex 1 · Split delimited text into zero-copy field views
- [ ] Ex 1 · Find the most delimiters in a fixed-size sliding window
- [ ] **Final project · Package `libbytes` and link a text-processing client**
- *Optional (second pass):*
  - [ ] Ex 1 · Load a shared library at runtime with `dlopen` *(optional)*

### Least recently used (LRU) cache in C
Directory: `foundation/03-lru-cache/`

- [ ] Ex 1 · Reorder a playlist with an intrusive linked list
- [ ] Ex 1 · Count word frequencies with a hash table
- [ ] Ex 1 · Allocate and reuse record slots with a bitmap
- [ ] Ex 1 · Index cache entries with linear probing
- [ ] **Final project · Combine a hash table and a recency list for LRU eviction**

### Unix shell with pipelines and job control
Directory: `foundation/04-unix-shell/`

- [ ] Ex 1 · Launch and wait for a child process with `fork` and `exec`
- [ ] Ex 1 · Redirect file descriptors with `dup2`
- [ ] Ex 1 · Connect two child processes with a Unix pipe
- [ ] Ex 1 · Parse shell commands, pipelines and redirections
- [ ] Ex 1 · Implement shell built-ins for directories and environment variables
- [ ] Ex 1 · Inspect ELF loading and process memory maps on Linux
- [ ] **Final project · Combine shell built-ins, redirection and pipelines in `msh`**
- *Optional (second pass):*
  - [ ] Ex 1 · Implement foreground and background job control *(optional)*
  - [ ] Ex 1 · Trace directory enumeration and path lookup in `ls` *(optional)*
  - [ ] Ex 1 · Build a shell syntax tree from postfix tokens *(optional)*

### Memory allocator library in C
Directory: `foundation/05-memory-allocator/`

- [ ] Ex 1 · Implement aligned allocation and deallocation
- [ ] Ex 1 · Implement a bump allocator with arena reset
- [ ] Ex 1 · Implement a fixed-size object pool with a free list
- [ ] Ex 1 · Implement a first-fit allocator with block coalescing
- [ ] Ex 1 · Build a polymorphic allocator interface with function pointers
- [ ] **Final project · Build a word index with arena, pool and free-list allocators**

### Virtual memory and page replacement simulator
Directory: `foundation/06-virtual-memory/`

- [ ] Ex 1 · Trace CPU loads and memory access patterns
- [ ] Ex 1 · Implement two-level page table translation
- [ ] Ex 1 · Cache address translations in a simulated TLB
- [ ] Ex 1 · Measure page faults and copy-on-write after `fork`
- [ ] Ex 1 · Compare FIFO and Clock page replacement
- [ ] Ex 1 · Implement virtual memory range lookup and updates
- [ ] **Final project · Simulate address translation, page faults and eviction**
- *Optional (second pass):*
  - [ ] Ex 1 · Index virtual memory regions with a red-black tree *(optional)*

### Local publish-subscribe message broker
Directory: `foundation/07-pubsub-broker/`

- [ ] Ex 1 · Control a worker process with POSIX signals
- [ ] Ex 1 · Exchange a record through POSIX shared memory
- [ ] Ex 1 · Exchange messages over Unix domain sockets
- [ ] Ex 1 · Synchronize a shared ring buffer with semaphores
- [ ] **Final project · Route local messages by topic and handle slow subscribers**

### C++ resource management and binary record library
Directory: `foundation/08-binary-records/`

- [ ] Ex 1 · Manage a file descriptor with a C++ RAII wrapper
- [ ] Ex 1 · Transfer byte buffer ownership with C++ move semantics
- [ ] Ex 1 · Read a memory-mapped file through a bounded view
- [ ] Ex 1 · Parse length-prefixed binary records with C++ templates
- [ ] Ex 1 · Switch between file and memory sources with virtual dispatch
- [ ] Ex 1 · Replace a record source with strong exception safety
- [ ] **Final project · Package `librecords` and call C code from C++**
- *Optional (second pass):*
  - [ ] Ex 1 · Compare C++ templates and `std::function` for record visitors *(optional)*

### Parallel file search engine in C++
Directory: `foundation/09-parallel-search/`

- [ ] Ex 1 · Reverse input lines with `std::string` and `std::vector`
- [ ] Ex 1 · Search a text file with C++ streams and predicates
- [ ] Ex 1 · Implement a fixed-capacity circular queue with C++ templates
- [ ] Ex 1 · Compare mutexes and atomic counters across threads
- [ ] Ex 1 · Synchronize a bounded work queue with condition variables
- [ ] **Final project · Search files in parallel with a worker pool and bounded queues**
- *Optional (second pass):*
  - [ ] Ex 1 · Compare mutexes and reader-writer locks on a shared index *(optional)*
  - [ ] Ex 1 · Implement a single-producer, single-consumer ring with atomics *(optional)*
  - [ ] Ex 1 · Find approximate word matches with edit distance *(optional)*
  - [ ] Ex 1 · Compare mutex and lock-free multi-producer queues *(optional)*

### Multi-client TCP echo server with message framing
Directory: `foundation/10-tcp-echo-server/`

- [ ] Ex 1 · Connect a TCP client and server over loopback
- [ ] Ex 1 · Implement a single-client TCP echo server
- [ ] Ex 1 · Encode length-prefixed messages in network byte order
- [ ] Ex 1 · Decode partial and consecutive length-prefixed frames
- [ ] Ex 1 · Upload a file over TCP and receive a reply after half-close
- [ ] Ex 1 · Implement a nonblocking TCP relay with `poll` and backpressure
- [ ] **Final project · Multiplex framed TCP echo clients with `poll`**

## OS and Kernels

### CPU scheduling policy simulator
Directory: `os-and-kernels/01-cpu-scheduler/`

- [ ] Ex 1 · Simulate first-come, first-served and round-robin scheduling
- [ ] Ex 1 · Simulate multilevel feedback queue scheduling
- [ ] Ex 1 · Measure Linux scheduler wakeup latency under CPU contention
- [ ] Ex 1 · Simulate priority inversion and priority inheritance
- [ ] **Final project · Compare round-robin and feedback queue scheduling on task traces**

### Process monitoring and scheduling in xv6
Directory: `os-and-kernels/02-xv6-monitor/`

- [ ] Ex 1 · Trace xv6 boot and shell startup in QEMU
- [ ] Ex 1 · Add a per-process system call counter to xv6
- [ ] Ex 1 · Map a read-only process ID page into xv6 user space
- [ ] Ex 1 · Implement weighted CPU scheduling in xv6
- [ ] Ex 1 · Trace pipe blocking and wakeups in xv6
- [ ] **Final project · Monitor process dispatches and sleeps under two xv6 schedulers**
- *Optional (second pass):*
  - [ ] Ex 1 · Inspect Linux namespaces and cgroup resource limits *(optional)*

### Buddy and slab allocator simulator
Directory: `os-and-kernels/03-buddy-slab-allocator/`

- [ ] Ex 1 · Track physical page allocation with a bitmap
- [ ] Ex 1 · Implement buddy allocation for contiguous pages
- [ ] Ex 1 · Implement a slab cache for fixed-size objects
- [ ] **Final project · Combine buddy page allocation with slab object caches**

### Block-based filesystem in a disk image
Directory: `os-and-kernels/04-disk-filesystem/`

- [ ] Ex 1 · Identify hard links by walking a directory tree
- [ ] Ex 1 · Compare buffered file copying with memory-mapped copying
- [ ] Ex 1 · Implement block I/O on a disk image
- [ ] Ex 1 · Map directory entries to inodes and data blocks
- [ ] **Final project · Implement file storage and hard links in a disk image**

### Linux character device for system status snapshots
Directory: `os-and-kernels/05-linux-status-dev/`

- [ ] Ex 1 · Build, load and unload a Linux kernel module
- [ ] Ex 1 · Manage dynamically allocated records in a Linux kernel list
- [ ] Ex 1 · Implement a read-only Linux character device
- [ ] **Final project · Expose per-open status snapshots through a Linux device**

### Linux character driver with a shared byte queue
Directory: `os-and-kernels/06-linux-queue-driver/`

- [ ] Ex 1 · Implement device reads and writes for a single message
- [ ] Ex 1 · Implement blocking reads and polling with kernel wait queues
- [ ] Ex 1 · Cancel delayed kernel work during module removal
- [ ] **Final project · Integrate blocking I/O, polling and a kernel byte queue**

### Linux kernel patch for per-CPU statistics
Directory: `os-and-kernels/07-linux-percpu-patch/`

- [ ] Ex 1 · Build and boot an ARM64 Linux kernel in QEMU
- [ ] Ex 1 · Read Linux CPU time counters from procfs
- [ ] Ex 1 · Generate a procfs report with `seq_file`
- [ ] Ex 1 · Compute a rebuild order from a dependency graph
- [ ] **Final project · Add a per-CPU procfs report to Linux and prepare a patch series**
- *Optional (second pass):*
  - [ ] Ex 1 · Trace ARM64 exceptions and interrupts in QEMU *(optional)*

### macOS virtual memory monitor *(skipped — macOS only)*

### Linux kernel regression and rollback testing *(optional project)*
Directory: `os-and-kernels/08-linux-regression/`

- [ ] Final project · Compare Linux kernel releases under a network service workload *(optional)*
- *Optional (second pass):*
  - [ ] Ex 1 · Automate Linux guest boot and kernel version checks *(optional)*
  - [ ] Ex 1 · Generate a repeatable TCP service workload *(optional)*
  - [ ] Ex 1 · Rehearse a Linux kernel rollback and verify service recovery *(optional)*

## Networking

### Reliable file transfer over UDP
Directory: `networking/01-reliable-udp/`

- [ ] Ex 1 · Implement a UDP datagram echo service
- [ ] Ex 1 · Encode DNS address queries and parse UDP replies
- [ ] Ex 1 · Simulate UDP loss, delay and reordering with a relay
- [ ] Ex 1 · Implement stop-and-wait retransmission with acknowledgements
- [ ] Ex 1 · Simulate a sliding window with selective retransmission
- [ ] **Final project · Transfer files over UDP with a sliding window and retransmissions**

### Offline packet capture and flow analyzer
Directory: `networking/02-packet-analyzer/`

- [ ] Ex 1 · Decode Ethernet and ARP records from a packet capture
- [ ] Ex 1 · Validate IPv4 headers and select routes by longest prefix
- [ ] Ex 1 · Group TCP and UDP packets into flows
- [ ] Ex 1 · Reconstruct TCP byte ranges and retransmissions
- [ ] Ex 1 · Find reachable hosts and shortest paths with DFS and BFS
- [ ] Ex 1 · Compute least-cost routes with Dijkstra’s algorithm
- [ ] **Final project · Reconstruct network flows and protocol timelines from packet captures**
- *Optional (second pass):*
  - [ ] Ex 1 · Track host connectivity with union-find *(optional)*

### Event-driven HTTP/1.1 file server
Directory: `networking/03-http-server/`

- [ ] Ex 1 · Parse incremental HTTP/1.1 requests
- [ ] Ex 1 · Generate HTTP responses for file requests
- [ ] Ex 1 · Compare level-triggered and edge-triggered `epoll`
- [ ] Ex 1 · Schedule connection deadlines with a min-heap and `timerfd`
- [ ] Ex 1 · Deliver worker results to an event loop with `eventfd`
- [ ] **Final project · Serve HTTP files with an event loop and worker threads**
- *Optional (second pass):*
  - [ ] Ex 1 · Verify an HTTPS server certificate and hostname *(optional)*

### Linux process, TCP and scheduler monitor
Directory: `networking/04-linux-monitor/`

- [ ] Ex 1 · Sample Linux process CPU, memory and context switches
- [ ] Ex 1 · Measure TCP socket queues under receiver load
- [ ] Ex 1 · Trace scheduler wakeups and build a latency histogram
- [ ] Ex 1 · Compare insertion sort, merge sort and quicksort on scheduler traces
- [ ] **Final project · Correlate process samples, TCP queues and scheduler latency**
- *Optional (second pass):*
  - [ ] Ex 1 · Simulate network receive interrupts and NAPI polling *(optional)*
  - [ ] Ex 1 · Trace Linux network interrupts, softirqs and NAPI *(optional)*

## Distributed Systems

### Journaled key-value store with crash recovery
Directory: `distributed-systems/01-journaled-kv/`

- [ ] Ex 1 · Encode and append binary journal records
- [ ] Ex 1 · Recover a journal after an interrupted write
- [ ] Ex 1 · Compact a journal into an atomic snapshot
- [ ] Ex 1 · Index journal offsets with a skip list
- [ ] Ex 1 · Filter key lookups with a Bloom filter
- [ ] **Final project · Build a key-value store with journal replay and compaction**

### Primary-backup key-value replication
Directory: `distributed-systems/02-primary-backup/`

- [ ] Ex 1 · Deduplicate retried counter updates with request IDs
- [ ] Ex 1 · Replicate a journal from a primary to a follower
- [ ] Ex 1 · Test client retries with delayed and lost replies
- [ ] **Final project · Replicate a key-value service and test ambiguous write outcomes**

### Raft consensus for a replicated key-value store
Directory: `distributed-systems/03-raft-kv/`

- [ ] Ex 1 · Simulate Raft leader elections
- [ ] Ex 1 · Replicate and commit Raft log entries
- [ ] Ex 1 · Recover Raft state across crashes and leadership changes
- [ ] **Final project · Implement linearizable key-value operations with Raft**

### Sharded key-value store with range migration
Directory: `distributed-systems/04-sharded-kv/`

- [ ] Ex 1 · Assign keys to shards with consistent hashing
- [ ] Ex 1 · Route key operations to replicated shard groups
- [ ] Ex 1 · Migrate a key range between shards
- [ ] **Final project · Benchmark a sharded key-value store under skewed workloads**

### Deterministic distributed systems test harness
Directory: `distributed-systems/05-fault-sim/`

- [ ] Ex 1 · Replay distributed events with a virtual clock
- [ ] Ex 1 · Inject network and node failures and compare clocks
- [ ] Ex 1 · Check single-key histories for linearizability
- [ ] **Final project · Replay distributed failures and verify operation histories**

- **Shared:** *Block-based filesystem in a disk image* (tracked in its primary track)

## Systems Performance

- **Shared:** *CPU scheduling policy simulator* (tracked in its primary track)

### CPU and SIMD optimization of a word counter
Directory: `systems-performance/01-simd-word-count/`

- [ ] Ex 1 · Call an ARM64 or x86-64 assembly routine from C
- [ ] Ex 1 · Benchmark array access patterns and compiler optimizations
- [ ] Ex 1 · Count matching bytes with Neon or SSE2 intrinsics
- [ ] Ex 1 · Simulate cache hits, misses and LRU eviction
- [ ] **Final project · Implement and benchmark scalar and SIMD word counting**

- **Shared:** *Linux process, TCP and scheduler monitor* (tracked in its primary track)

## Computer Architecture

### A 16-bit CPU simulator
Directory: `computer-architecture/01-cpu-16bit/`

- [ ] Ex 1 · Build an adder one bit at a time
- [ ] Ex 1 · Commit a register update on a clock edge
- [ ] Ex 1 · Decode and validate an instruction word
- [ ] Ex 1 · Execute one instruction and report its effects
- [ ] **Final project · Run and trace a complete machine program**

### An assembler and static linker
Directory: `computer-architecture/02-assembler-linker/`

- [ ] Ex 1 · Translate assembly with numeric operands
- [ ] Ex 1 · Resolve forward and backward labels
- [ ] Ex 1 · Emit symbols and relocation records
- [ ] Ex 1 · Place modules and apply fixups
- [ ] **Final project · Link two modules and run the resulting image**

### A pipelined CPU simulator
Directory: `computer-architecture/03-pipelined-cpu/`

- [ ] Ex 1 · Move independent instructions through three stages
- [ ] Ex 1 · Forward arithmetic results into dependent operations
- [ ] Ex 1 · Hold a consumer until a load completes
- [ ] Ex 1 · Squash the wrong path after a branch
- [ ] **Final project · Check retirement against a sequential CPU**

## Languages and Runtimes

### An interpreter for a small expression language
Directory: `languages-and-runtimes/01-interpreter/`

- [ ] Ex 1 · Scan a line into tokens and byte ranges
- [ ] Ex 1 · Parse nested expressions into a syntax tree
- [ ] Ex 1 · Resolve each name to its enclosing binding
- [ ] Ex 1 · Evaluate a resolved tree with explicit arithmetic rules
- [ ] **Final project · Run a line-oriented interpreter with diagnostics**

### A bytecode compiler and virtual machine
Directory: `languages-and-runtimes/02-bytecode-vm/`

- [ ] Ex 1 · Run an arithmetic stack machine
- [ ] Ex 1 · Compile arithmetic and scoped names
- [ ] Ex 1 · Patch forward jumps for conditionals
- [ ] Ex 1 · Reject inconsistent stack states before execution
- [ ] **Final project · Compare the compiler and interpreter on the same inputs**

### A tracing garbage collector
Directory: `languages-and-runtimes/03-tracing-gc/`

- [ ] Ex 1 · Allocate tagged pairs in a fixed heap
- [ ] Ex 1 · Trace all objects reachable from the roots
- [ ] Ex 1 · Sweep unmarked slots and reset survivors
- [ ] Ex 1 · Keep temporary values alive across allocation
- [ ] **Final project · Collect garbage while a stack machine constructs values**

## Database Systems

### A page-based B+ tree index
Directory: `database-systems/01-bplus-tree/`

- [ ] Ex 1 · Encode and validate a leaf page
- [ ] Ex 1 · Route point lookups through separators
- [ ] Ex 1 · Bulk-load sorted keys into balanced levels
- [ ] Ex 1 · Scan across linked leaves
- [ ] **Final project · Reopen and audit a searchable index image**

### A relational query engine
Directory: `database-systems/02-query-engine/`

- [ ] Ex 1 · Pull rows through a scan and a filter
- [ ] Ex 1 · Join rows with nested loops
- [ ] Ex 1 · Build and probe a hash join
- [ ] Ex 1 · Count matches by group and sort the result
- [ ] **Final project · Explain three plans for the same query**

### A transaction scheduler and deadlock detector
Directory: `database-systems/03-txn-scheduler/`

- [ ] Ex 1 · Build a conflict graph from a history
- [ ] Ex 1 · Grant shared and exclusive locks
- [ ] Ex 1 · Undo a failed transfer before releasing locks
- [ ] Ex 1 · Find a cycle among waiting transactions
- [ ] **Final project · Replay concurrent transfers and verify committed history**
