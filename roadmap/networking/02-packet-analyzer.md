# NET-2 · Offline Packet Capture and Flow Analyzer

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build an offline packet capture (`pcap`) decoder, TCP stream analyzer, and network topology toolkit in C++20 — parsing Ethernet II, ARP, IPv4 headers and longest-prefix routes, grouping bidirectional TCP/UDP flows, reconstructing TCP sequence intervals across overlaps and wraparound, computing reachability and least-cost routes with DFS/BFS/Dijkstra (and optional union-find), and assembling unified protocol timelines in `flowview`.

- **Platform:** Linux (`x86_64`), C++20 (`g++`)
- **Default flags:** `g++ -std=c++20 -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Ethernet & ARP](#ex-1--decode-ethernet-and-arp-records-from-a-packet-capture) · [Ex 2 · IPv4 & routing](#ex-2--validate-ipv4-headers-and-select-routes-by-longest-prefix) · [Ex 3 · TCP/UDP flows](#ex-3--group-tcp-and-udp-packets-into-flows) · [Ex 4 · TCP byte ranges](#ex-4--reconstruct-tcp-byte-ranges-and-retransmissions) · [Ex 5 · DFS & BFS](#ex-5--find-reachable-hosts-and-shortest-paths-with-dfs-and-bfs) · [Ex 6 · Dijkstra routes](#ex-6--compute-least-cost-routes-with-dijkstras-algorithm) · [Ex 7 · Union-find *(opt)*](#ex-7--track-host-connectivity-with-union-find-optional) · [Final Project · `flowview`](#final-project--reconstruct-network-flows-and-protocol-timelines-from-packet-captures)

---

## Ex 1 · Decode Ethernet and ARP records from a packet capture

**Create:** `arp_dump.cpp`

**Goal:** Read a classic `.pcap` capture file (`./build/arp_dump <capture.pcap>`), validate its global header and Ethernet II link type, narrow each record strictly to its captured byte slice via `std::span<const std::byte>`, and print every ARP (EtherType `0x0806`) request and reply pairing IPv4 addresses with 6-byte Ethernet MAC addresses.

**Example:**
```console
$ ./build/arp_dump arp_sample.pcap
[0.000000] ARP REQUEST: who-has 192.0.2.7 tell 192.0.2.1 (02:00:00:00:00:01)
[0.000412] ARP REPLY:   192.0.2.7 is-at 02:00:00:00:00:07
```

**Expected behavior:**
- Matches an ARP request asking who owns `192.0.2.7` with the corresponding reply naming its hardware address.
- Rejects unsupported link types (anything other than Ethernet II, `linktype == 1`), truncated global/packet headers, and truncated ARP frames cleanly without reading into the next record.

**Requirements & edge cases to think about:**
- Parse the 24-byte `pcap` global header (`magic` determines endianness and microsecond vs nanosecond timestamps) and each 16-byte packet header (`ts_sec`, `ts_subsec`, `incl_len`, `orig_len`); always parse only `incl_len` bytes even when `orig_len > incl_len`.
- Validate ARP fields (`htype == 1`, `ptype == 0x0800`, `hlen == 6`, `plen == 4`, `oper == 1` or `2`) and verify at least `14 + 28 = 42` captured bytes exist before decoding.
- Include a small synthetic `.pcap` generator in your tests so every fixture is reproducible offline without needing live packet capture.

**Scope:** Classic `pcap` format, Ethernet II (`linktype == 1`), ARP over IPv4 only.

**Sources:** *Kurose & Ross* §§1.5.2, 6.4.1–6.4.2 · *CS:APP* §2.1.3 · *TLPI* §59.3 · *A Tour of C++* §15.3 · *Systems Performance* §§10.6.13–10.6.14 · RFC 826 (ARP) · IETF `pcap` Format Draft

---

## Ex 2 · Validate IPv4 headers and select routes by longest prefix

**Create:** `ipv4_route.cpp`

**Goal:** Decode and validate raw IPv4 headers (version, `IHL`, `total_len` vs captured span, fragment flags/offset, and RFC 1071 one's-complement header checksum) and match each destination IPv4 address against a CIDR routing table (`prefix/len -> next_hop`) by **longest prefix match**. Implement a linear scan first, then verify exact agreement against a 32-bit binary prefix trie.

**Example:**
```console
$ ./build/ipv4_route
hdr 1 (dst=192.0.2.7, ihl=5, csum=OK):  match 192.0.2.0/24 -> local (beats 0.0.0.0/0)
hdr 2 (dst=198.51.100.4, csum=OK):      match 0.0.0.0/0    -> gw 192.0.2.1
hdr 3 (corrupted byte):                 REJECTED (checksum mismatch)
linear vs binary prefix trie (1000 lookups): MATCH
```

**Expected behavior:**
- For destination `192.0.2.7`, `192.0.2.0/24` wins over the default route `0.0.0.0/0`.
- Flipping any single bit in the IPv4 header (including inside IPv4 options when `IHL > 5`) fails checksum verification.
- Fragmented packets (`MF` flag set or `fragment_offset != 0`) are flagged explicitly rather than silently passed as complete datagrams.

**Requirements & edge cases to think about:**
- Validate `version == 4`, `ihl >= 5`, `ihl * 4 <= total_len`, and `total_len <= captured_bytes` before slicing payload bytes.
- Verify the one's-complement checksum by summing all 16-bit big-endian words across `ihl * 4` bytes (including the checksum field itself), folding carries back into the low 16 bits, and checking `sum == 0xFFFF`.
- **Watch shift UB for `/0`:** in C++, shifting a `uint32_t` by `32` bits is undefined behavior — handle `prefix_len == 0` (`mask = 0`) explicitly!

**Scope:** Unfragmented IPv4 validation + linear and binary-trie longest-prefix lookup (flag fragments separately).

**Sources:** *Kurose & Ross* §§3.3.2, 4.2.1, 4.3.1–4.3.2, 6.4.1 · *ODS* §13.1 (Binary Tries) · RFC 791 §3.1 · RFC 1071 (Internet Checksum) · RFC 1812 §5.2.4.3

---

## Ex 3 · Group TCP and UDP packets into flows

**Create:** `flows.cpp`

**Goal:** Given validated IPv4 payloads with source/destination addresses and protocol number, dispatch on protocol (`6` = TCP, `17` = UDP, preserving unknown protocols explicitly without port decoding), validate transport header lengths (`udp_len`, TCP `data_offset`), slice the application payload with `std::span`, and group packets into **bidirectional 5-tuple flows** while recording each packet's direction (`A->B` vs `B->A`).

**Example:**
```console
$ ./build/flows sample.pcap
flow 0 [TCP 192.0.2.1:51000 <-> 192.0.2.7:80]:
  pkt 1: A->B flags=SYN     payload=0B
  pkt 2: B->A flags=SYN,ACK payload=0B
  pkt 3: A->B flags=ACK     payload=42B
flow 1 [UDP 192.0.2.1:53012 <-> 192.0.2.2:53]: 2 pkts (1 A->B, 1 B->A)
skipped: 1 packet (protocol=1 ICMP, no port decode)
```

**Expected behavior:**
- A TCP packet from `client:51000 -> server:80` and its reply `server:80 -> client:51000` map to the **same** flow entry with opposite direction tags.
- Truncated UDP (`udp_len < 8` or `udp_len > ip_payload.size()`) and TCP (`data_offset < 5` or `data_offset * 4 > ip_payload.size()`) headers are rejected cleanly.

**Requirements & edge cases to think about:**
- Canonicalize the flow key by ordering the two `(ip, port)` endpoints deterministically (e.g., `endpoint_min`, `endpoint_max`), setting direction to `A->B` if `src == endpoint_min` else `B->A`.
- Remember UDP's length field **includes** its 8-byte header, and TCP's data offset is measured in 32-bit words (`* 4`) and may exceed `20` bytes when TCP options are present.

**Scope:** Unfragmented IPv4 carrying TCP, UDP, and explicit handling of unknown protocol numbers.

**Sources:** *Kurose & Ross* §§3.2, 3.3.1, 3.5.2 · *A Tour of C++* §12.6 · *ODS* Ch. 5 · RFC 768 (UDP) · RFC 9293 §3.1 (TCP Header)

---

## Ex 4 · Reconstruct TCP byte ranges and retransmissions

**Create:** `tcp_ranges.cpp`

**Goal:** Feed a sequence of TCP segment records `(timestamp, direction, seq, ack, flags, payload_len)` into a per-direction stream reconstructor that merges contiguous and overlapping byte intervals, classifies bytes as **new** vs **retransmitted/overlapping**, identifies **missing gaps** in the capture, detects duplicate ACKs, and estimates RTT from unambiguous ACK pairs.

**Example:**
```console
$ ./build/tcp_ranges
dir A->B:
  seg 1 [100..109] (10B): new=10 overlap=0
  seg 2 [105..114] (10B): new=5  overlap=5 (retransmitted 105..109, new 110..114)
  seg 3 [130..139] (10B): new=10 overlap=0 | GAP [115..129] (15B missing)
summary A->B: distinct_bytes=25 overlap_bytes=5 gaps=1
```

**Expected behavior:**
- Segment `100..109` followed by `105..114` reports `5` overlapping bytes and `5` new bytes (`110..114`), totaling `15` distinct bytes.
- `SYN` and `FIN` flags each consume `1` sequence position even with `0` payload bytes.
- Segments crossing the 32-bit wraparound boundary (`0xFFFFFFFA` + `10` bytes → `0x00000004`) merge accurately without breaking ordering!

**Requirements & edge cases to think about:**
- Compare 32-bit sequence numbers using modular signed differences (`static_cast<int32_t>(a - b) < 0`) relative to the connection's initial sequence number (`ISN`), documenting your window assumption (`< 2^31` bytes in flight).
- Follow Karn's algorithm for RTT: skip RTT samples for segments that were retransmitted (since an ACK cannot distinguish the original send from the retransmission).
- Label missing sequence intervals as **missing from capture** rather than assuming they were definitely dropped on the wire.

**Scope:** Single bidirectional TCP connection sequence-interval analysis, wraparound, duplicate ACKs, and RTT sampling.

**Sources:** *Kurose & Ross* §§3.5.2–3.5.4, 3.7.1 · RFC 9293 §3.4 · RFC 5681 §3 · RFC 6298 §2

---

## Ex 5 · Find reachable hosts and shortest paths with DFS and BFS

**Create:** `hops.cpp`

**Goal:** Build `hops` (`./build/hops <topo_file> <src> <dst>`) over an undirected adjacency-list graph of host names and links. Use **DFS** to list all hosts reachable from `<src>`, and **BFS** with predecessor tracking to reconstruct a minimum-hop path from `<src>` to `<dst>` (reporting unreachability cleanly and printing neighbor-inspection counts).

**Example:**
```console
$ ./build/hops topo.txt A D
DFS reachable from A: A B C D (4 hosts, E unreachable)
BFS shortest path A -> D: A-C-D (2 hops)
```

**Expected behavior:**
- For undirected links `A–B`, `B–C`, `C–A`, `C–D` and isolated host `E`: both DFS and BFS from `A` visit `{A, B, C, D}`, `E` is unreachable, and BFS reports `A–C–D` (`2` hops).
- Terminates cleanly on cycles, visits every reachable host once per search, and handles `src == dst` (`0` hops).

**Requirements & edge cases to think about:**
- Insert each undirected edge into **both** endpoints' adjacency lists, and mark vertices visited when *discovered* (enqueued in BFS) so nodes aren't pushed repeatedly on cycles.
- Keep adjacency iteration deterministic (e.g., sorted neighbor order) so path reconstruction is repeatable in tests.

**Scope:** Unweighted undirected topology graph, DFS reachability, BFS shortest-hop path, and operation counting.

**Sources:** *ODS* §§12.2–12.3 · *Algorithms (Sedgewick and Wayne)* §4.1

---

## Ex 6 · Compute least-cost routes with Dijkstra’s algorithm

**Create:** `dijkstra.cpp`

**Goal:** Extend your topology tool with nonnegative integer link delays and compute least-cost paths with **Dijkstra's algorithm**, printing total cost, full path, and first hop — and contrasting it against Ex 5's unweighted BFS path. Implement both a linear-scan unsettled-table version and a min-heap version (`std::priority_queue` or your own binary heap) and compare their operation counts.

**Example:**
```console
$ ./build/dijkstra weighted_topo.txt A C
BFS (min-hop):      A-C   (hops=1, delay=9)
Dijkstra (min-cost): A-B-C (hops=2, delay=5, next_hop=B)
linear vs min-heap agreement: OK
```

**Expected behavior:**
- With `A–C = 9`, `A–B = 2`, `B–C = 3`: BFS picks 1-hop `A–C` (cost `9`), while Dijkstra picks 2-hop `A–B–C` (cost `5`, first hop `B`).
- Zero-cost links (`delay == 0`) work cleanly; negative edge weights are rejected immediately; unreachable destinations report no route cleanly.

**Requirements & edge cases to think about:**
- Check `dist[u] + weight` for `uint64_t` overflow before relaxing an edge!
- In the min-heap version, skip stale popped entries (`popped_dist > dist[u]`) rather than re-relaxing an already-settled vertex.

**Scope:** Nonnegative integer link costs, fixed undirected/directed topology, linear vs min-heap Dijkstra.

**Sources:** *Algorithms (Sedgewick and Wayne)* §4.4 · Princeton `algs4` (`DijkstraSP`)

---

## Ex 7 · Track host connectivity with union-find *(optional)*

**Create:** `groups.cpp`

**Goal:** Build `groups` using **weighted quick-union with path compression** (Disjoint Set Union) to track connected components incrementally as undirected links arrive, printing the live component count after each edge and verifying `connected(u, v)` against a fresh Ex 5 traversal. Compare total parent hops with and without weighting + path compression.

**Example:**
```console
$ ./build/groups
hosts: A B C D (components=4)
add A-B -> components=3
add C-D -> components=2
add B-C -> components=1
add A-B -> components=1 (already connected)
```

**Expected behavior:**
- Starting with `A, B, C, D` (`4` components): `A–B` → `3`, `C–D` → `2`, `B–C` → `1`, duplicate `A–B` → `1`.
- Matches fresh BFS/DFS connectivity on every query across random link sequences while dramatically reducing average `find()` parent hops.

**Requirements & edge cases to think about:**
- Union by tree size (or rank) and apply path compression during `find()`; decrement the component count **only** when `find(u) != find(v)`.

**Scope:** Fixed host set, link additions only (no deletions).

**Sources:** *Algorithms (Sedgewick and Wayne)* §1.5

---

## Final Project · Reconstruct network flows and protocol timelines from packet captures

**Work in:** `flowview/` (`pcap.hpp/.cpp`, `net_parse.hpp/.cpp`, `tcp_stream.hpp/.cpp`, `topo.hpp/.cpp`, `main.cpp`, `test_flowview.cpp`, `Makefile`)

**Goal:** Combine your `pcap` reader, Ethernet/ARP/IPv4/UDP/TCP decoders, DNS question parser (decoding the first question name from RFC 1035 UDP port 53 payloads: 12-byte header followed by length-prefixed labels ending in `0x00`), TCP stream reconstructor, CIDR route table, and topology analyzer into **`build/flowview`** (`./build/flowview <capture.pcap> [--routes routes.txt] [--topology topo.txt]`). Emit a unified timestamped protocol timeline covering ARP resolution, DNS lookup, TCP handshake (`SYN`, `SYN-ACK`, `ACK`), deduplicated byte ranges, latency from DNS → `SYN` → first payload, explicit evidence gaps, and clearly separated model predictions (next hop + shortest topology path).

**Example:**
```console
$ ./build/flowview fixtures/http_exchange.pcap --routes fixtures/routes.txt --topology fixtures/topo.txt
=== Observed Timeline (capture facts) ===
[0.000000] ARP  who-has 192.0.2.1 -> 02:00:00:00:00:01
[0.001200] DNS  query #0x1234 A example.com (192.0.2.10:53012 -> 192.0.2.2:53)
[0.004500] DNS  reply #0x1234 -> 198.51.100.7 (dns_rtt=3.30ms)
[0.005100] TCP  SYN -> SYN-ACK -> ACK (192.0.2.10:51000 <-> 198.51.100.7:80, hs_rtt=2.10ms)
[0.007800] TCP  A->B 80 distinct bytes (20B duplicate retransmitted; gaps=0)
=== Model Predictions (separate from capture) ===
route(198.51.100.7): 0.0.0.0/0 -> gateway 192.0.2.1 (MAC 02:00:00:00:00:01)
topology path: A-B-C (cost=5, reachable=4/5)
```

**Expected behavior:**
- On a saved exchange containing ARP, DNS lookup, TCP 3-way handshake, and `80` bytes of payload with `20` bytes retransmitted, `flowview` prints the chronological events and reports **`80` distinct bytes** (counting the `20`-byte duplicate once).
- **Boundary check:** comparing a complete capture against a modified copy missing a middle TCP segment *and* containing a duplicate reports an explicit visible byte gap in the modified capture while still counting duplicate bytes only once.

**Requirements:**
1. **Strict layered bounds:** each layer narrows a `std::span<const std::byte>` (`pcap incl_len` → Ethernet payload → IPv4 `total_len` → TCP/UDP payload) so truncated/malformed frames never read past any enclosing boundary.
2. **Observed facts vs model predictions:** keep captured packet evidence strictly separate from routing-table next hops and topology-graph shortest paths; flag ambiguous DNS-to-TCP correlations rather than guessing.
3. **Gateway vs remote host clarity:** correctly relate an off-subnet IP destination (`198.51.100.7`) to the local gateway's Ethernet MAC (`192.0.2.1`) without assuming remote IP and Ethernet destination belong to the same host.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` with checked-in synthetic `.pcap` fixtures covering ARP, IPv4 checksum/LPM, UDP/TCP flows, complete vs gap+duplicate TCP captures, DFS/BFS/Dijkstra (+ optional union-find), and zero leaks.

**Scope:** Offline classic `.pcap` Ethernet II IPv4 captures, unfragmented packets, plaintext DNS/TCP timelines (no live capture or TLS decryption).

**Sources:** *Kurose & Ross* §§1.5.2, 2.4.3, 3.5.2, 3.5.4, 4.2.1, 6.4.1, 6.7 · *A Tour of C++* §15.3 · *Systems Performance* §2.10.4 · *Algorithms (Sedgewick and Wayne)* §§1.5, 4.1, 4.4 · RFC 826 · RFC 1035 §§4.1.1–4.1.2 · RFC 1812 · RFC 9293 §3.4
