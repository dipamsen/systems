# F-4 · Unix Shell with Pipelines and Job Control

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a Unix shell (`msh`) that launches programs, redirects file descriptors, connects pipelines across processes, handles built-ins, and lets you trace everything the kernel does when running `ls | wc -l`.

- **Platform:** Linux (`x86_64`), C17 and POSIX
- **Default flags:** `-std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined -fno-omit-frame-pointer` for sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · `fork`/`exec`](#ex-1--launch-and-wait-for-a-child-process-with-fork-and-exec) · [Ex 2 · `dup2`](#ex-2--redirect-file-descriptors-with-dup2) · [Ex 3 · `pipe`](#ex-3--connect-two-child-processes-with-a-unix-pipe) · [Ex 4 · Parser](#ex-4--parse-shell-commands-pipelines-and-redirections) · [Ex 5 · Built-ins](#ex-5--implement-shell-built-ins-for-directories-and-environment-variables) · [Ex 6 · ELF & maps](#ex-6--inspect-elf-loading-and-process-memory-maps-on-linux) · [Ex 7 · Job control *(opt)*](#ex-7--implement-foreground-and-background-job-control-optional) · [Ex 8 · Trace `ls` *(opt)*](#ex-8--trace-directory-enumeration-and-path-lookup-in-ls-optional) · [Ex 9 · Syntax tree *(opt)*](#ex-9--build-a-shell-syntax-tree-from-postfix-tokens-optional) · [Final Project · `msh`](#final-project--combine-shell-built-ins-redirection-and-pipelines-in-msh)

---

## Ex 1 · Launch and wait for a child process with `fork` and `exec`

**Create:** `run.c`

**Goal:** Write `run` (`./build/run <cmd> [args...]`). Spawn a child process with `fork`, replace its image with `execvp`, wait for it in the parent with `waitpid`, and report how the child finished (`exit <code>` or `signal <sig>`).
- Also test launching a small helper child that inspects its inherited file descriptors: verify that an unrelated parent file opened with `O_CLOEXEC` is **absent** in the child after a successful `exec`.

**Example:**
```console
$ ./build/run echo hello
hello
exit 0
$ ./build/run false
exit 1
$ ./build/run nonexistent_cmd
execvp: No such file or directory
exit 127
```

**Expected behavior:**
- Normal exit prints `exit <code>` (distinguishing `WIFEXITED` from `WIFSIGNALED` and failed launch).
- A failed `execvp` in the child prints an error to `stderr` and exits the child with `_exit(127)` (or `126`) without flushing the parent's stdio buffers twice.
- A parent fd marked close-on-exec does not leak into the exec'd child.

**Requirements & edge cases to think about:**
- Flush `stdout` before `fork()` (or observe why buffered stdio output can print twice!).
- Use `_exit()` (not `exit()`) in the child if `execvp` fails.
- Decode `waitpid` status with `WIFEXITED`/`WEXITSTATUS` and `WIFSIGNALED`/`WTERMSIG` — `waitpid`'s status integer is **not** the raw exit code.
- Handle `EINTR` on `waitpid`, missing arguments (`argc < 2`), and `fork()` failure.

**Scope:** Single command and its arguments; no shell parsing yet.

**Sources:** *TLPI* §§6.1–6.2, 24.2, 26.1.2–26.1.3, 27.1–27.2.1 · `man 2 fork` · `man 3 execvp` · `man 2 waitpid` · `man 2 _exit`

---

## Ex 2 · Redirect file descriptors with `dup2`

**Create:** `redirect.c`

**Goal:** Write `redirect` (`./build/redirect <in_file> <out_file> <cmd> [args...]`). Launch `<cmd>` in a child process with `stdin` redirected from `<in_file>` and `stdout` redirected to `<out_file>` (created/truncated), leaving the parent's own `stdin`/`stdout` untouched.

**Example:**
```console
$ printf 'hello\n' > in.txt
$ ./build/redirect in.txt out.txt cat
$ cat out.txt
hello
```

**Expected behavior:**
- `<cmd>` (`cat` with no filename arguments) reads from `in.txt` and writes to `out.txt` without ever knowing either filename.
- If opening `<out_file>` fails (e.g., path inside a nonexistent directory), report that path with its OS error on `stderr`, close the already-opened `<in_file>`, and **do not** launch `<cmd>`.

**Requirements & edge cases to think about:**
- Use a centralized **`goto` cleanup chain** releasing acquired fds in reverse order, saving `errno` before `close()` calls so diagnostics report the true error.
- Close the original opened fds after `dup2` so extra descriptors don't leak across `exec`.
- Guard the rare case where an opened fd is already `STDIN_FILENO` or `STDOUT_FILENO` before closing.
- Verify the parent's own `stdin` and `stdout` remain unchanged after the child exits.

**Scope:** One child and two distinct files in a scratch directory; only `redirect` sees the filenames.

**Sources:** *CS:APP* §§10.8–10.9 · *TLPI* §§5.4–5.5, 27.4 · *Beej's Guide to C* §31.5 (`goto` cleanup) · `man 2 dup2` · `man 2 open` · `man 2 close` · `man 3 errno`

---

## Ex 3 · Connect two child processes with a Unix pipe

**Create:** `runpipe.c`

**Goal:** Write `runpipe`. Create a kernel pipe, launch two children **concurrently** so the first program's `stdout` feeds the second program's `stdin`, and wait for **both** children to finish.

**Example:**
```console
$ ./build/runpipe
2
```
*(With fixed commands `printf 'one two\n'` piped into `wc -w`.)*

**Expected behavior:**
- Running `printf 'one two\n'` into `wc -w` prints `2` and exits cleanly.
- Running a producer that writes **more than the kernel pipe buffer** (e.g., > 64 KiB, such as `yes | head -n 5` or `dd` into `wc -c`) completes without deadlocking!

**Requirements & edge cases to think about:**
- **Close every unused pipe end** in child 1, child 2, **and the parent** — a single forgotten write-end fd in the parent will keep the reader hanging forever waiting for EOF!
- Launch **both** children before calling `waitpid` on either (waiting for child 1 first deadlocks as soon as output exceeds the ~64 KiB pipe capacity!).
- Handle `fork()` / `pipe()` failures cleanly without leaking descriptors or leaving zombie children.

**Scope:** Two fixed command argument lists; test both small output and output larger than the pipe buffer.

**Sources:** *TLPI* §§44.1–44.2, 44.4, 44.10 · `man 2 pipe` · `man 7 pipe` · `man 2 dup2`

---

## Ex 4 · Parse shell commands, pipelines and redirections

**Create:** `parse.c`

**Goal:** Build a shell line tokenizer and parser (do **not** execute commands). Read command lines from `stdin`, tokenize them into a **tagged union** (`enum` kind + `union` holding either a borrowed word view or an operator code), parse into a structured pipeline description, and print each command's `argv`, `<` input file, `>` output file, and whether the pipeline runs in the background (`&`).

**Example:**
```console
$ printf 'cat < in.txt | wc -w > count.txt\n' | ./build/parse
pipeline (background=0):
  cmd 0: argv=["cat"] in="in.txt" out=none
  cmd 1: argv=["wc", "-w"] in=none out="count.txt"
```

**Expected behavior:**
- `cat < in.txt | wc -w > count.txt` parses into two commands: the first reads `in.txt`, the second writes `count.txt`.
- Operators (`<`, `>`, `|`, `&`) work both with spaces around them and adjacent to words (e.g., `cat<in.txt|wc -w>out.txt`).
- Invalid syntax (`| ls`, `ls |`, `cat <`, `ls > | wc`, `& ls`, empty command between pipes `ls || wc`) is rejected cleanly with an error on `stderr` and zero memory leaks.

**Requirements & edge cases to think about:**
- Represent each token with a tagged union (`enum` + `union`) and inspect it with `switch`.
- Keep redirection filenames and operators strictly out of each command's `argv` array (and terminate each `argv` with `NULL` ready for `execvp`).
- Keep the input line buffer alive for the lifetime of any borrowed token views.
- Reject duplicate/conflicting redirections or handle them explicitly, and free all allocations on both success and syntax error under ASan/UBSan.

**Scope:** Support `<`, `>`, `|`, and a trailing `&`. Leave quoting, escaping, and variable expansion out.

**Sources:** *CS:APP* §8.4.6 · *TLPI* §§6.6, 27.2 · *CII* §16.1 · *Beej's Guide to C* §§20.9, 22.2 · `man 1 dash`

---

## Ex 5 · Implement shell built-ins for directories and environment variables

**Create:** `builtins.c`

**Goal:** Build a minimal interactive prompt loop that recognizes five built-in commands dispatched via a command table whose callbacks receive `(argc, argv, struct shell_state *state)`:
- `cd <dir>` — change the shell's working directory
- `pwd` — print the shell's current working directory
- `set <NAME> <VALUE>` — set an environment variable in the shell process
- `get <NAME>` — print the value of an environment variable (or report unset)
- `exit [code]` — flag the shell state to stop the prompt loop cleanly after finishing cleanup

**Example:**
```console
$ printf 'set COLOR blue\nget COLOR\ncd /\npwd\nexit\n' | ./build/builtins
blue
/
```

**Expected behavior:**
- `set COLOR blue` followed by `get COLOR` prints `blue` (and any child launched afterward would inherit `COLOR=blue`).
- `cd /` changes what a subsequent `pwd` prints (proving built-ins run inside the shell process itself, not in a child!).
- `exit` terminates the prompt cleanly after releasing all allocated memory (zero leaks under ASan/LSan).

**Requirements & edge cases to think about:**
- Pass a typed `struct shell_state *` to every built-in callback (borrowed for the duration of the call, no globals).
- Handle bad argument counts, `chdir` failures (nonexistent directory), `getcwd` buffer sizing, and `setenv` invalid names (e.g., containing `=`).
- Only print an interactive prompt when `isatty(STDIN_FILENO)` is true (or keep non-interactive piped output clean so scripts/tests match stdout easily).
- Cleanly handle EOF (`Ctrl-D`) on the prompt loop as well as `exit`.

**Scope:** Single prompt loop with simple whitespace splitting and the process environment (`setenv` / `getenv`). Skip `$VAR` expansion.

**Sources:** *TLPI* §§6.7, 18.10, 25.1 · *CS:APP* §8.4.6 · *Beej's Guide to C* §23.7 · *CII* §2.4 · `man 2 chdir` · `man 3 getcwd` · `man 3 setenv` · `man 3 getenv`

---

## Ex 6 · Inspect ELF loading and process memory maps on Linux

**Create:** `mapview.c`, `target.c`

**Goal:** Write `mapview <pid>` to read `/proc/<pid>/maps` on Linux and print a clean summary of the process's memory mappings (address ranges, permissions, file offset, and backing pathname — identifying the executable, dynamic loader `ld-linux`, shared libraries like `libc`, `[heap]`, and `[stack]`).
- Write a small helper `target.c` that prints its PID and the runtime addresses of:
  1. an initialized writable global (`.data`)
  2. a zero-initialized global (`.bss`)
  3. a live stack local variable
  4. a heap allocation (`malloc`)
  and stays alive so you can inspect it with `mapview`.

**Example:**
```console
$ ./build/target &
pid=12345  data=0x...  bss=0x...  stack=0x...  heap=0x...
$ ./build/mapview 12345
```

**Expected behavior:**
- Starting `sleep 60 &` (dynamically linked) and running `./build/mapview $!` displays its executable mapping, permissions, file offset, and filename matching the `LOAD` segments in `readelf -l $(which sleep)`.
- Each address printed by `target` falls inside its expected mapping, and running `target` twice shows ASLR shifting the base addresses while preserving relative offsets within each image.

**Requirements & edge cases to think about:**
- Validate `<pid>` before opening `/proc/<pid>/maps` and handle permission/missing-PID errors cleanly.
- In `target.c`, flush `stdout` before `pause()` (avoid blocking on `stdin`, which stops a backgrounded job with `SIGTTIN`).
- Handle arbitrarily long lines in `/proc/<pid>/maps` (long file paths).
- Compare `readelf -l` program headers (`PT_LOAD`, `PT_INTERP`) against the live mappings reported by `mapview`.

**Scope:** Linux dynamically linked executable; parse `/proc/<pid>/maps` and cross-check with `readelf -l`.

**Sources:** *CS:APP* §§7.7–7.10, 9.7.2 · *TLPI* §§6.3–6.4, 12.1, 41.12 · `man 5 proc_pid_maps` · `man 8 ld.so` · `man 1 readelf`

---

## Ex 7 · Implement foreground and background job control *(optional)*

**Create:** `jobctl.c`

**Goal:** Build a small interactive job-control runner that places each launched job in its own **process group** (`setpgid`), hands foreground terminal control to it (`tcsetpgrp`), and supports stopping (`Ctrl-Z` / `SIGTSTP`), resuming in the background (`bg`), bringing back to the foreground (`fg`), and interrupting (`Ctrl-C` / `SIGINT`) while keeping the shell itself alive.

**Expected behavior:**
- Start `sleep 30`: `Ctrl-Z` stops the job and returns the prompt. `bg` resumes it in the background, `fg` brings it back to the foreground, and `Ctrl-C` terminates the job while the prompt survives.

**Requirements & edge cases to think about:**
- Call `setpgid` in **both** the parent and child to avoid the classic parent/child race before `exec`.
- Ignore `SIGTTOU` (or block it) when the shell calls `tcsetpgrp` to reclaim the terminal, and restore default signal dispositions in the child before `exec`.
- Use `waitpid(..., WUNTRACED)` and `WIFSTOPPED` so stopped children are tracked as stopped rather than discarded as exited.

**Scope:** One interactive terminal session; start with a single foreground job, then add stop/resume (`bg`/`fg`).

**Sources:** *TLPI* §§20.1–20.2, 26.1.2–26.1.3, 34.2, 34.7.2–34.7.3, 62.5–62.6, 64.2–64.4 · `man 7 signal` · `man 2 setpgid` · `man 3 tcsetpgrp` · `man 2 waitpid` · `man 7 pty`

---

## Ex 8 · Trace directory enumeration and path lookup in `ls` *(optional)*

**Create:** `list.c`

**Goal:** Write `list [dir]` using `opendir` / `readdir` / `closedir` to print each entry's name and file type (`file`, `dir`, `symlink`, etc., skipping `.` and `..`), falling back to `lstat` when `d_type` is `DT_UNKNOWN`.
- Trace both `./build/list` and `ls -l` with `strace`, locate the `getdents64` and `statx`/`newfstatat` syscalls in each, and compare why `ls -l` makes significantly more syscalls.

**Expected behavior:**
- In a directory containing `notes` (regular file) and `src/` (directory), prints `notes` as a file and `src` as a directory.

**Requirements & edge cases to think about:**
- On Linux glibc, `d_type` / `DT_UNKNOWN` requires `_DEFAULT_SOURCE` under `-std=c17` (or inspect entries via `lstat`).
- Reset `errno = 0` before `readdir()` to distinguish end-of-directory (`NULL` with `errno == 0`) from a read error (`NULL` with `errno != 0`).
- Always call `closedir()` on every exit path and never retain pointers to `struct dirent` across calls.
- Construct full paths safely when falling back to `lstat` for a non-current directory.

**Scope:** Single directory (default `.`), skip `.` and `..`, compare `strace` output against `ls -l`.

**Sources:** *TLPI* §§14.5, 18.8 · *CS:APP* §10.7 · *LKD* Ch. 13 · `man 3 opendir` · `man 3 readdir` · `man 2 getdents` · `man 1 strace`

---

## Ex 9 · Build a shell syntax tree from postfix tokens *(optional)*

**Create:** `plan.c`

**Goal:** Read a postfix command line from `stdin` where words are single-word commands and binary operators (`|` and `&&`) follow their two operands. Build a binary syntax tree using a stack of node indices (backed by a bounded node array) and print the fully parenthesized infix form without executing anything.

**Example:**
```console
$ printf 'list filter | count &&\n' | ./build/plan
((list | filter) && count)
```

**Expected behavior:**
- `list filter | count &&` prints `((list | filter) && count)`.
- Invalid inputs (`list |`, `list count`, empty operator stack, or multiple leftover roots) are rejected with an error on `stderr` and zero leaked memory.

**Requirements & edge cases to think about:**
- Operand order matters when popping a binary operator: the **first** popped node is the **right** child, and the **second** popped node is the **left** child!
- Bound maximum tokens and tree depth; check both underflow (< 2 operands) and leftover stack items (!= 1 root at end).
- Verify that a postorder traversal of your tree recovers the exact original postfix tokens.

**Scope:** One word per command; `|` and `&&` operators only; bounded node array with stable indices.

**Sources:** *ODS* §§2.1, 6.1 · Princeton Algorithms §1.3 (stacks & expression evaluation)

---

## Final Project · Combine shell built-ins, redirection and pipelines in `msh`

**Work in:** `msh/`

**Goal:** Combine your parser, built-ins, redirection, and multi-stage pipes into a working Linux shell **`build/msh`** supporting:
- Built-ins (`cd`, `pwd`, `set`, `get`, `exit`) running in the shell process
- External commands searched via `PATH` (`execvp`)
- Input (`<`) and output (`>`) redirections
- Multi-stage foreground pipelines (`cmd1 | cmd2 | ... | cmdN`)

**Example:**
```console
$ ./build/msh
msh> ls | wc -l
3
msh> cat < in.txt | grep blue > out.txt
msh> exit
```

**Expected behavior:**
- In a directory containing three ordinary files, `ls | wc -l` prints `3` (any shell diagnostics go to `stderr`, never polluting `stdout`).
- A producer writing more than the pipe buffer (e.g., `yes | head -n 5` or large data into `wc -c`) completes cleanly and returns the prompt — both when the consumer reads everything **and** when the consumer exits early (`SIGPIPE` / `EPIPE`).
- Syntax errors, missing redirection files, and unknown commands report clear errors on `stderr` and return to the prompt without crashing or leaking fds/memory.

**Requirements:**
1. **Multi-stage pipeline descriptor hygiene:** every child closes all pipe fds except its own stdin/stdout, and the parent closes every pipe fd as soon as children are forked, then waits for **all** stages in the pipeline.
2. **No zombies, no fd leaks:** verify under `strace -f` and `/proc/<pid>/fd` (or repeated commands in one session) that no file descriptors leak and every child is reaped.
3. **Reject `&` cleanly** unless you also wire in the optional Ex 7 job control (`jobs`, `fg`, `bg`, `SIGCHLD`).
4. **Build & tests:** `Makefile` with separate `.c`/`.h` modules, sanitizer build, and `make test` covering built-ins, redirections, 2- and 3-stage pipelines, producer > pipe capacity, early-exiting consumer (`yes | head -n 5`), missing command/file errors, and zero memory leaks.

**Scope:** Standalone built-ins, foreground multi-stage pipelines, `<` and `>` redirections. Leave quoting, globbing, and scripting out.

**Sources:** *TLPI* §§5.4, 24.2, 26.3, 27.1–27.4, 34.7.2, 44.4, 44.10 · *CS:APP* §§7.9, 8.4.6 · *Systems Performance* §5.5.4 · `man 1 strace` · `man 2 waitpid` · `man 7 pipe`
