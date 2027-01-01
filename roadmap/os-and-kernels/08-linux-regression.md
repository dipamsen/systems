# OS-8 · Linux Kernel Regression and Rollback Testing *(optional project)*

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build an automated kernel qualification and rollback harness (`qualify`) for disposable QEMU Linux guests — automating boot + `uname -r` verification, driving a repeatable TCP workload with honest error/timeout accounting, rehearsing automated rollbacks with persistent-volume checks, and comparing baseline vs candidate kernel releases against baseline-vs-baseline noise thresholds.

- **Platform:** Linux (`x86_64`) host driving disposable **ARM64** (or native `x86_64`) QEMU Linux guests; C/C++ workload generator + Python/shell orchestrator
- **Toolchain (Ubuntu/Debian):** `qemu-system-arm` (or `qemu-system-x86`), `python3`, `gcc`/`g++`
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Automated guest boot *(opt)*](#ex-1--automate-linux-guest-boot-and-kernel-version-checks-optional) · [Ex 2 · Repeatable TCP workload *(opt)*](#ex-2--generate-a-repeatable-tcp-service-workload-optional) · [Ex 3 · Rollback rehearsal *(opt)*](#ex-3--rehearse-a-linux-kernel-rollback-and-verify-service-recovery-optional) · [Final Project · `qualify` *(opt)*](#final-project--compare-linux-kernel-releases-under-a-network-service-workload-optional)

---

## Ex 1 · Automate Linux guest boot and kernel version checks *(optional)*

**Work in:** `ex1-bootcheck/` (`bootcheck.py` or `bootcheck.sh`)

**Goal:** Build a command (`./bootcheck --kernel <Image> --expect-release <ver> --timeout <sec>`) that launches a disposable QEMU guest with a fixed rootfs template, streams serial console output into a per-run log file, waits for a ready prompt / userspace probe within `--timeout`, reads the actual booted `uname -r` from inside the guest, and exits non-zero if boot times out or the booted release differs from `--expect-release`.

**Example:**
```console
$ ./bootcheck --kernel Image-baseline --expect-release 6.12.0-base --timeout 20
booted in 2.4s | uname -r = 6.12.0-base (MATCH) | log: runs/run_01.console.log
$ ./bootcheck --kernel Image-baseline --expect-release 6.12.0-cand --timeout 20
ERROR: kernel mismatch (expected 6.12.0-cand, booted 6.12.0-base) | log: runs/run_02.console.log
```

**Expected behavior:**
- Reaching the guest shell under the **wrong** kernel release still fails with an explicit version-mismatch error (a filename alone never proves which kernel booted!).
- A hanging or panicking kernel hits the boot timeout, terminates QEMU cleanly, and preserves the full console log for diagnosis.

**Requirements & edge cases to think about:**
- Keep the QEMU machine type, CPU model, memory size, and rootfs identical across invocations so the kernel image is the sole variable.
- Record the exact QEMU command line, kernel file SHA-256, and guest `uname -r` in each run's metadata directory.

**Scope:** Disposable QEMU guest template, boot timeout enforcement, `uname -r` verification, saved serial logs.

**Sources:** *Systems Performance* §§4.3.1, 11.2.1, 11.2.4, 12.3.5 · *Site Reliability Engineering* Ch. 8 (Hermetic Builds) · *Kernel Module Guide* §1.8 · *TLPI* §12.2 · `man 2 uname`

---

## Ex 2 · Generate a repeatable TCP service workload *(optional)*

**Work in:** `ex2-workload/` (`loadgen.cpp`, `Makefile`)

**Goal:** Write a deterministic TCP load generator (`./build/loadgen --host <ip> --port <port> --trace <trace_file>`) targeting a local echo or HTTP service (such as F-10 `framed-echo` or NET-3 `tinyhttp`) that replays bursts of requests, idle connections, slow readers, and framing edge cases (split headers, empty frames) from a fixed trace file. Record individual request latencies and report `succeeded`, `failed`, and `timed_out` counts strictly separately alongside p50/p95/p99 percentiles.

**Example:**
```console
$ ./build/loadgen --host 127.0.0.1 --port 9000 --trace workloads/mixed.trace
requests=100 | ok=92 failed=5 timed_out=3
latency (ok only): p50=1.2ms p95=18.4ms p99=80.0ms (raw samples: runs/load_01.csv)
```

**Expected behavior:**
- Out of `100` requests where `92` succeed, `5` fail, and `3` time out, reports all three counts alongside response-time percentiles (never silently dropping failures or timeouts to make percentiles look artificially fast!).
- Replaying the exact same trace file sends identical offered load, framing splits, and connection concurrency across runs.

**Requirements & edge cases to think about:**
- Measure request latency with `CLOCK_MONOTONIC` and save every raw observation (status + duration) to CSV so later analysis can check for coordinated omission or tail shifts.
- Monitor CPU/memory/socket pressure on the load generator as well as the guest so a saturated client isn't misdiagnosed as a kernel regression!

**Scope:** Local TCP service workload generator with fixed trace input, raw sample recording, and honest error/timeout accounting.

**Sources:** *Systems Performance* §§2.5.9, 2.8.3–2.8.6, 10.3.6 · *Kurose & Ross* §3.5.5 · *Site Reliability Engineering* Ch. 22 (Latency & Deadlines) · HdrHistogram (Coordinated Omission) · `man 7 tcp`, `man 8 ss`

---

## Ex 3 · Rehearse a Linux kernel rollback and verify service recovery *(optional)*

**Work in:** `ex3-rollback/` (`rollback.py` or `rollback.sh`)

**Goal:** Write a rollback rehearsal script that saves a known marker to a separate disposable persistent data volume (synced with `fsync`), switches a guest from a working baseline kernel to a deliberately failing candidate kernel (e.g., bad boot / failing smoke test), preserves the candidate's failure logs and environment record, automatically rolls back to the baseline kernel, and verifies `uname -r`, a live TCP smoke request, and the pre-switch persistent marker.

**Example:**
```console
$ ./rollback --baseline Image-base --candidate Image-broken --data-vol /tmp/data.img
[1] baseline 6.12.0-base: marker "pre-upgrade-v1" persisted, echo smoke OK
[2] candidate Image-broken: FAILED (boot timeout 20s) -> evidence saved in runs/fail_01/
[3] rollback -> booted 6.12.0-base (MATCH) | echo smoke OK | marker "pre-upgrade-v1" intact (OK)
```

**Expected behavior:**
- After a failed candidate boot or failed smoke test, the script preserves all candidate failure logs, restores the baseline kernel, confirms the actual running `uname -r` matches baseline, passes the TCP smoke test, and reads back the exact pre-switch marker from persistent storage.

**Requirements & edge cases to think about:**
- Keep the persistent test volume separate from the rootfs image and ensure the marker is `fsync()`-ed before switching kernels so you clearly distinguish durable state from discarded volatile memory.
- Never overwrite or delete the failing candidate's logs/config during rollback.

**Scope:** Two compatible QEMU kernel images + separate disposable data volume, automated rollback & recovery checks.

**Sources:** *Site Reliability Engineering* Ch. 8 · *TLPI* §§12.2, 13.3 · *OSTEP* §42.1 · *Systems Performance* §4.3.1 · `man 2 fsync`, `man 2 rename`, `man 2 uname`

---

## Final Project · Compare Linux kernel releases under a network service workload *(optional)*

**Work in:** `qualify/` (`qualify.py`, `loadgen.cpp`, `Makefile`, `workloads/`)

**Goal:** Build **`qualify`** (`./qualify <baseline_kernel> <candidate_kernel> --trace <workload> --trials N`) to coordinate alternating QEMU runs of a baseline and candidate kernel running the exact same guest image, TCP service, warmup, and workload trace. First calibrate noise by comparing **baseline vs baseline**, enforce explicit pre-declared correctness and performance acceptance criteria, classify the candidate as `IMPROVEMENT`, `REGRESSION`, `CORRECTNESS_FAIL`, or `INCONCLUSIVE`, and automatically execute and verify a baseline rollback on failure.

**Example:**
```console
$ ./qualify Image-base Image-cand --trace workloads/mixed.trace --trials 5
=== Baseline-vs-Baseline Noise Calibration ===
6.12.0-base (A vs B): p95 delta = +1.8% (noise floor = +-4.0%)
=== Candidate Qualification (alternating 5x) ===
baseline  (6.12.0-base): ok=500/500 fail=0 timeout=0 | p50=1.2ms p95=17.9ms
candidate (6.12.0-cand): ok=496/500 fail=4 timeout=0 | p50=1.0ms p95=15.1ms
VERDICT: CORRECTNESS_FAIL (4 missing/failed replies; faster p95 cannot override correctness!)
rollback -> 6.12.0-base verified (uname OK, marker intact, smoke 100/100 OK)
```

**Expected behavior:**
- A candidate with faster p95 latency on successful requests **still fails** with `CORRECTNESS_FAIL` if it drops or fails replies compared to baseline.
- A candidate whose latency shift falls within the measured baseline-vs-baseline noise spread is reported as **`INCONCLUSIVE`** rather than falsely promoted or rejected.
- Changing only the workload trace (offered load) between two saved runs is flagged automatically as an **invalid comparison** because each run's manifest records its workload hash!

**Requirements:**
1. **Strict run identity & invalid-comparison guard:** record booted `uname -r`, effective kernel config hash, guest image hash, workload trace hash, tool versions, and QEMU invocation in every run manifest — refusing to compare runs whose workload or guest config differs.
2. **Alternating A/B/A/B trials + baseline noise check:** interleave baseline and candidate runs (not all baselines then all candidates!) to guard against host drift, and run a baseline-vs-baseline calibration to ground your decision threshold.
3. **Correctness before latency:** separate boot failures, service errors, and timeouts from latency percentiles; a regression in correctness always fails regardless of speed.
4. **Rollback verification & artifacts:** retain all failing logs and raw CSV samples, rehearse rollback back to baseline on any failure, and re-verify `uname -r`, persistent marker, and smoke tests.

**Scope:** Two local QEMU Linux kernels, one fixed local TCP service & workload, automated alternating qualification + rollback report.

**Sources:** *The Site Reliability Workbook* Ch. 16 (Canarying Releases) · *Site Reliability Engineering* Ch. 8 · *Systems Performance* §§2.8.4, 12.3.5, 12.3.9 · HdrHistogram · Linux Kernel Docs (`admin-guide/reporting-issues.html`, `dev-tools/kselftest.html`)
