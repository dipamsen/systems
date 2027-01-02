# ARCH-2 · An Assembler and Static Linker

[← Progress](../../PROGRESS.md) · [References](../REFERENCES.md)

Build a two-pass assembler and multi-module static linker targeting the 16-bit teaching CPU — starting with numeric instruction translation, resolving single-module forward and backward labels, emitting relocatable object modules with symbol and relocation tables, placing modules and applying byte-field fixups in a linker, and running the linked image end to end.

- **Platform:** Linux (`x86_64`), C17 (`gcc`) or C++20 (`g++`)
- **Default flags (C17):** `gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -g -O0` (add `-fsanitize=address,undefined` in sanitizer builds)
- **Build dir:** `build/` (gitignored)

**Exercises:** [Ex 1 · Numeric assembler](#ex-1--translate-assembly-with-numeric-operands) · [Ex 2 · Single-module labels](#ex-2--resolve-forward-and-backward-labels) · [Ex 3 · Relocatable object files](#ex-3--emit-symbols-and-relocation-records) · [Ex 4 · Linker placement & fixups](#ex-4--place-modules-and-apply-fixups) · [Final Project · Link & execute](#final-project--link-two-modules-and-run-the-resulting-image)

### Assembly & ISA Contract

All exercises target the 16-bit word machine (`ARCH-1`):

- **Word encoding (LSB = bit 0):** bits `15..12` = opcode, bits `11..10` = `x` (`0..3`), bits `9..8` = `y` (`0..3`), bits `7..0` = unsigned byte `n` (`0..255`). Every unused bit must be `0`.

| Mnemonic | Opcode (`15..12`) | Operands | Encoding |
| --- | --- | --- | --- |
| `NOP` | `0x0` | *(none)* | `0x0000` |
| `LDI x n` | `0x1` | `r0`–`r3`, `0..255` | `(1<<12) \| (x<<10) \| n` |
| `ADD x y` | `0x2` | `r0`–`r3`, `r0`–`r3` | `(2<<12) \| (x<<10) \| (y<<8)` |
| `LD x n` | `0x3` | `r0`–`r3`, `0..255` | `(3<<12) \| (x<<10) \| n` |
| `ST x n` | `0x4` | `r0`–`r3`, `0..255` | `(4<<12) \| (x<<10) \| n` |
| `JZ x target` | `0x5` | `r0`–`r3`, `0..255` or `label` | `(5<<12) \| (x<<10) \| target` |
| `HALT` | `0xF` | *(none)* | `0xF000` |

- **Assembly syntax:** one instruction **or** one label definition per line; ignore blank lines. Labels are case-sensitive `[A-Za-z][A-Za-z0-9]*:` (global scope; every label must precede an instruction in its own module — no trailing orphan labels). Mnemonics are uppercase; registers are `r0`–`r3`; numeric literals are unsigned decimal `0..255`; symbolic labels are allowed **only** as the target of `JZ`. Every module must emit `1..256` words, and the final linked image holds at most `256` words.

---

## Ex 1 · Translate assembly with numeric operands

**Create:** `asm_num.c` (or `asm_num.cpp`)

**Goal:** Write a numeric-only assembler that splits each non-blank input line on ASCII whitespace, validates mnemonic, exact operand count, register names (`r0`–`r3`), and unsigned decimal range (`0..255`), and emits 16-bit machine words according to the [Assembly & ISA Contract](#assembly--isa-contract). Report the first failing 1-based line number and reason on error, and include a single-line CLI mode printing four lowercase hex digits or `error`.

**Example:**
```console
$ printf 'LDI r2 255\n' | ./build/asm_num
18ff
$ printf 'ADD r2 r1\n' | ./build/asm_num
2900
$ printf 'LDI r1 256\n' | ./build/asm_num
error
```

**Expected behavior:**
- Valid translations: `LDI r2 255 -> 18ff`, `ADD r2 r1 -> 2900`, `JZ r3 0 -> 5c00`, `HALT -> f000`.
- Rejections: `LDI r2 256` (overflow), `ADD r4 r1` (bad register), `HALT 0` (extra operand), `LD r0 2x` (trailing junk), `ST r4 0` (bad register).

**Requirements & edge cases to think about:**
- Parse decimal literals with a checked accumulator — never blindly mask with `& 0xff` (which silently turns invalid `256` into legal `0`!).
- Reject negative numbers (`-1`), empty tokens, lowercase mnemonics (`ldi`), and trailing non-digit characters cleanly while preserving the offending source token and line number for diagnostics.

**Scope:** Numeric operands only (no labels yet); report the first error cleanly.

**Sources:** Nand2Tetris (Project 6: Assembler Contract) · EECS 370 (Project 1 spec: Assembly Errors & Translation)

---

## Ex 2 · Resolve forward and backward labels

**Create:** `asm_labels.c` (or `asm_labels.cpp`)

**Goal:** Extend your assembler into a **two-pass single-module assembler**: pass 1 scans all lines and records each label's 0-based word offset (plus its defining line number), while pass 2 encodes instructions and substitutes resolved label offsets into `JZ` targets. Reject duplicate labels, undefined labels, trailing labels with no following instruction, empty modules (`0` words), and modules exceeding `256` words.

**Example:**
```console
$ printf 'JZ r0 done\nagain:\nJZ r1 again\n\ndone:\nHALT\n' | ./build/asm_labels
5002 5401 f000
```

**Expected behavior:**
- `JZ r0 done`, `again:`, `JZ r1 again`, `done:`, `HALT` produces `5002 5401 f000` (blank lines before `done:` do not change any offset).
- Multiple labels pointing to the same instruction (e.g., `a:` then `b:` before `HALT`) both receive that instruction's offset, whereas a label at EOF with no following instruction is rejected.
- Duplicate labels report both defining line numbers; referencing an undefined label in `JZ` fails with its line number.

**Requirements & edge cases to think about:**
- Verify labels are disallowed everywhere except the target operand of `JZ` (e.g., `LDI r0 done` must fail).
- Check that no label looks like an instruction line with extra tokens (`foo: HALT` on one line violates the one-label-or-instruction-per-line rule).
- Track module word count in a wider integer (`size_t`) so a `257`-word module fails cleanly instead of wrapping an 8-bit counter.

**Scope:** Single module starting at address `0`, maximum `256` words, in-memory symbol table.

**Sources:** ELF Specification (Symbol Names & Values) · EECS 370 (Project 1 spec: Symbolic Addresses & Labels)

---

## Ex 3 · Emit symbols and relocation records

**Create:** `obj_emit.c` (or `obj_emit.cpp`)

**Goal:** Convert your assembler to emit an in-memory **relocatable object module** (`ObjectModule`) containing: (1) the array of encoded 16-bit words (with symbolic `JZ` targets left as `0x00` in the low byte, while numeric `JZ` targets stay literal), (2) the exported symbol table `(name, local_offset, line)`, and (3) the relocation table `(local_word_offset, symbol_name, line)`. Allow references to external symbols defined in other modules, while still rejecting duplicate local definitions and trailing orphan labels.

**Example:**
```console
$ printf 'start:\nJZ r1 start\nJZ r2 next\nJZ r3 4\n' | ./build/obj_emit
words:   5400 5800 5c04
symbols: start=0
relocs:  (word=0, sym=start) (word=1, sym=next)
```

**Expected behavior:**
- `start:`, `JZ r1 start`, `JZ r2 next`, `JZ r3 4` produces words `5400 5800 5c04`, symbol definition `start=0`, and relocation records `(0, start)` and `(1, next)` — with **no** relocation for the literal `JZ r3 4`.
- Even though `start` is defined locally at offset `0` in the same module, its jump still emits a relocation record `(0, start)` because the module's final base address is unknown until link time!

**Requirements & edge cases to think about:**
- Keep each relocation's `local_word_offset` (which word to patch) strictly separate from the target symbol's offset, and verify the low byte of every relocated word starts at `0x00` while preserving its opcode (`0x5`) and register bits (`11..10`).
- Reject empty modules (`0` emitted words) and duplicate labels within the same module.

**Scope:** Single code section, single 8-bit absolute-address relocation kind, in-memory `ObjectModule` representation.

**Sources:** EECS 370 (Project 2 spec: Object File & Relocation Table) · ELF Specification (Relocation Records)

---

## Ex 4 · Place modules and apply fixups

**Create:** `linker.c` (or `linker.cpp`)

**Goal:** Write a static linker `link_modules(modules, count, &image, &link_map)` that concatenates relocatable modules in input order, assigns each module its base address (`sum` of preceding module lengths), builds the global absolute symbol table, validates every relocation record, and patches each symbolic `JZ` target byte into a fresh output image without mutating the caller's input modules.

**Example:**
```console
$ ./build/linker
mod0 (base=0, len=2): 0000 0000
mod1 (base=2, len=1): here: JZ r1 here -> sym here=2, patch word[2]: 5400 -> 5402
linked image (3 words): 0000 0000 5402
oversized image (257 words): REJECTED before publication
```

**Expected behavior:**
- Placing a 2-word module before a module containing `here: JZ r1 here` assigns `base = 2` and `here = 2`, patching word `2` from `5400` to `5402`.
- Rejects: (1) total linked size `== 0` or `> 256` words, (2) duplicate global symbol definitions across modules, (3) unresolved symbol references, (4) relocation offsets outside their owning module, (5) two relocations targeting the same word, and (6) a relocation targeting a non-`JZ` instruction or a `JZ` whose low byte is non-zero!

**Requirements & edge cases to think about:**
- Use `size_t` / `uint32_t` for total length and base computation — `256` words is a valid image size (addresses `0..255`), whereas `257` words must fail cleanly before publishing any output.
- After applying a patch (`word = (word & 0xFF00u) | (uint16_t)abs_addr`), verify that the opcode (`0x5`) and register field (`x`) are completely unchanged.
- Treat input `ObjectModule` structs as `const` so linking never corrupts caller data.

**Scope:** Multi-module static placement, validation, and 8-bit absolute `JZ` fixups into a fresh output array.

**Sources:** EECS 370 (Project 2 spec: Linker Layout) · ELF Specification (Relocation Types & Application)

---

## Final Project · Link two modules and run the resulting image

**Work in:** `asmlink/` (`isa.h/.c`, `asm.h/.c`, `link.h/.c`, `cpu.h/.c`, `main.c`, `test_asmlink.c`, `Makefile`)

**Goal:** Combine your relocatable assembler, multi-module static linker, and a 16-bit CPU runner (reusing ARCH-1's runner or implementing the 7-opcode contract above) into **`build/asmlink`**. Assemble multiple `.asm` files, link them into a single image, print the **link map** (module bases, local→absolute symbol table, and applied patches), print the linked hex words, and execute the image to verify both the raw bytes and architectural trace.

**Example:**
```console
$ ./build/asmlink launcher.asm worker.asm
=== Link Map ===
mod 0 (launcher.asm): base=0 len=2
mod 1 (worker.asm):   base=2 len=3
symbols: work = 2 (mod 1 + 0)
patches: word[0] (mod 0 + 0) <- work (0x02): 5000 -> 5002
image:   5002 f000 1807 4809 f000
=== Run ===
000: 5002 JZ r0, 2    | branch taken
002: 1807 LDI r2, 7   | r2=0007
003: 4809 ST r2, 9    | data[9]=0007
004: f000 HALT
STOP=HALT retired=4 PC=4 data[9]=0007
```

**Expected behavior:**
- Linking `launcher.asm` (`JZ r0 work`, `HALT`) with `worker.asm` (`work:`, `LDI r2 7`, `ST r2 9`, `HALT`) produces `5002 f000 1807 4809 f000`, visits PCs `0, 2, 3, 4`, and leaves `data[9] = 7`.
- Inserting a 1-word `NOP` module between them shifts `work` to `3`, changes word `0` to `5003`, produces `5003 f000 0000 1807 4809 f000`, and still leaves `data[9] = 7`!
- **Boundary check:** placing `work:` (`HALT`) at address `255` (via `255` preceding words) encodes `JZ r0 work` as `50ff` and runs cleanly; adding `1` more word (`257` total) fails at link time with a size error.

**Requirements:**
1. **Complete link map output:** print each module's base and length, every symbol's `(module, local_offset, abs_addr)`, and every applied patch `(abs_word_idx, symbol, before_word -> after_word)` so any jump in the finished image can be traced back to its source line.
2. **Placement invariance & raw-byte checks:** test both the linked hex words *and* final CPU state when shifting a module's placement (checking only the final register/data value could hide an accidental extra `NOP` or wrong target!).
3. **Strict error handling:** test duplicate symbols across files, undefined external symbols, corrupted/double relocations, non-`JZ` relocation targets, and `256` vs `257` word boundary images.
4. **Build & tests:** `Makefile` with normal and ASan/UBSan builds + `make test` covering Ex 1–4 unit tests, 2-module and 3-module linked execution, and the 255/256/257 boundary check with zero memory leaks.

**Scope:** First module starts at entry point `0`, static linking of flat code modules, no library archives or dynamic loading.

**Sources:** EECS 370 (Project 2 spec: Linking Multiple Files) · Nand2Tetris (Project 6: Comparing Assembled Programs) · ELF Specification (Symbol Table & Relocations)
