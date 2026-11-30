# Agent Operating Instructions — PL/M-80 Compiler (AVR Port)

This file tells agents how to work in this repo: build, test, commit conventions, and AVR-specific guidance.

## Repo identity

Host-resident Intel PL/M-80 (v3.x) compiler, Unix/Linux port of ISIS-II PLM80 v4.0. Builds with `gcc` on the PC; emits Z80 assembly by default, AVR/ATmega328P assembly under `MACHINE(avr)`.

## Build & test commands (run these before and after changes)

```sh
make            # builds ./plm80c  (gcc -Wall -ansi -pedantic, ISO C90)
make check      # builds + Z80 functional suite via tests/run_tests.sh (expect 71/71 pass)
make clean
make CC=clang   # alternate compiler
```

The build must introduce **no new warnings** under `-Wall -ansi -pedantic`. Pre-existing warnings: two `-Wformat-overflow` on LHLD/SHLD (`avrasm.c:1059,1068`) and two `-Wpedantic` unnamed-struct notes in `plm.h:485,492`. Do not add to this list.

## AVR target workflow

Compile PL/M → AVR assembly:
```sh
./plm80c <prog>.plm 'MACHINE(avr)' NOPRINT    # → <prog>.asm
```

Assemble + link + hex (example with runtime library):
```sh
./plm80c avrrt.plm 'MACHINE(avr)' NOPRINT      # → avrrt.asm
avr-gcc -mmcu=atmega328p -x assembler -c <prog>.asm -o <prog>.o
avr-gcc -mmcu=atmega328p -x assembler -c avrrt.asm -o avrrt.o
avr-gcc -mmcu=atmega328p -nostartfiles -Wl,-e,ASM_START -o <prog>.elf <prog>.o avrrt.o
avr-objcopy -O ihex <prog>.elf <prog>.hex
```

AVR sample sources live outside the repo (e.g. `/tmp/avrmtest/m.plm`, `/tmp/avrtest3/t.plm`).

## AVR-specific rules

1. **ISO C90 only** in new/edited C: no `//` comments, no `snprintf`/`vsnprintf`, no mixed declarations and code, no `for` initial declarations. Use `sprintf`.
2. **`LXI rp,symbol`** must route through the literal pool (`avr_pool_add`) so `avr-gas` (no `low()/high()`) can load a 16-bit address via `.word` + two `LDS`.
3. **Symbol prefixing**: pool entries must resolve names via `z80_ref()` so the `AVRRT_` module prefix is applied (`VAL` → `AVRRT_VAL`). See `avr_pool_symbol()` in `avrasm.c`.
4. **Helper labels**: `@Pnnn` inline bodies are suppressed for AVR; `CALL DIV16/MOD16/MUL16` (unqualified) resolve to `avrrt.o` at link time.
5. **PUBLIC labels** get `.global` so cross-module `CALL`s match `avrrt.o` definitions.
6. **Link** is freestanding: `-nostartfiles -Wl,-e,ASM_START`.
7. **Language reference**: `LANG.md` is the implementation source for the PL/M-80 language subset. Consult it before adding or changing codegen for any PL/M construct.

## Critical files

| File | Role |
|------|------|
| `plm.h` | `MACHINE_Z80`/`MACHINE_AVR`, `AVR_MCU_DEFAULT`, `extern char avrMcu[16]`, `extern byte machineTarget` |
| `data.c` | Defines `machineTarget` and `avrMcu` |
| `plm0b.c` | `OptMcu()` handler, `MCU` control entry, `ParseControlExtra case 26` |
| `asmdef.c` / `asmdef.h` | Symbol table: `z80_ref()` (name resolution + `AVRRT_` prefixing), `z80_find_code()`, `zent_t` |
| `z80asm.c` | Z80 backend (default target — do not break) |
| `avrasm.c` / `avrasm.h` | **AVR backend**: `AVR_Code`, `AVR_Label`, `AVR_End`, literal pool, `LXI`→`LDS` |
| `avrrt.plm` | AVR runtime library in PL/M (DIV16 divide, MOD16 modulo, MUL16 multiply) |
| `Makefile` | `CFLAGS := -Wall -ansi -pedantic`; `SRC` includes `avrasm.c` |
| `tests/run_tests.sh` | Z80 suite (`make check`) |

## Commit conventions

- One logical change per commit.
- Descriptive message body; keep it under ~72 chars for the subject line.
- End the message with:
  ```
  Co-Authored-By: Claude Code <noreply@anthropic.com>
  ```
- Do not commit build artifacts (`*.o`, `plm80c`) — they're git-ignored via `.gitignore`.
- If on `main`, create a feature branch first.

## When in doubt

Run `make` and `make check`. If `make check` is red, fix before proceeding. For AVR behavior not covered by the Z80 suite, verify manually with a sample PL/M program through the full assemble/link/hex pipeline above.
