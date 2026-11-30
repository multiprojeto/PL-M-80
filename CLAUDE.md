# PL/M-80 Compiler — AVR/Arduino Uno Port

This is the Intel PL/M-80 (v3.x) compiler, a Unix/Linux port of Intel's ISIS-II PLM80 v4.0. It builds with `gcc` on the host and emits **AVR/ATmega328P assembly** (avr-gas dialect) for the Arduino Uno when told to — it is a **host-resident cross compiler**; it does not run on the Arduino itself.

## Build

```sh
make            # builds ./plm80c  (gcc -Wall -ansi -pedantic, ISO C90)
make check      # builds and runs the Z80 functional test suite (71/71 pass)
make clean
make CC=clang   # override the C compiler
```

Requires a C compiler; no external dependencies. For AVR assembly you additionally need `avr-gcc`/`avr-objcopy` to assemble and link the emitted `.asm`.

## Usage (AVR target)

```sh
./plm80c source.plm 'MACHINE(avr)' NOPRINT   # emits source.asm (avr-gas syntax)
```

The default codegen target is Z80 (`z80asm`). `MACHINE(avr)` switches to AVR output.

- Default MCU: **ATmega328P**. Override with the `MCU()` control, e.g. `'MACHINE(avr)' MCU(atmega2560)`.
- Entry point label: `ASM_START` (pass `-Wl,-e,ASM_START` when linking).
- Stack: reserved as `<mod>_STACK` (16 bytes minimum); `LXI SP,@STACK$ORIGIN` is left as a comment since AVR hardware resets SP to RAMEND.

### End-to-end example (multiply via runtime library)

```sh
# 1. Compile PL/M source to AVR assembly
./plm80c m.plm 'MACHINE(avr)' NOPRINT          # → m.asm

# 2. Compile the AVR runtime library (PL/M source → AVR assembly)
./plm80c avrrt.plm 'MACHINE(avr)' NOPRINT      # → avrrt.asm

# 3. Assemble both
avr-gcc -mmcu=atmega328p -x assembler -c m.asm -o m.o
avr-gcc -mmcu=atmega328p -x assembler -c avrrt.asm -o avrrt.o

# 4. Link (freestanding; entry ASM_START)
avr-gcc -mmcu=atmega328p -nostartfiles -Wl,-e,ASM_START -o m.elf m.o avrrt.o

# 5. Emit Intel HEX
avr-objcopy -O ihex m.elf m.hex
```

Exit status: `0` success, `1` source errors, `2` command-line/environment failure.

## AVR port status

| Item | Status |
|------|--------|
| AVR codegen backend (`avrasm.c`) | Complete — emits avr-gas `.text`/`.data`/`.bss` |
| Calling convention | X(operand1=r27:r26), Y(operand2/result=r29:r28), result in Y |
| Helper labels `@Pnnn` | Inline bodies suppressed; `CALL P0029/P0030/P0034/P0095/P0098/P0101` resolve to avrrt.o; MIN/MAX are named procedures |
| Runtime library | `avrrt.plm` — P0029 divide, P0030 modulo, P0034 multiply, P0095 subtract, P0098 compare, P0101 test-not-zero, MIN, MAX (written in PL/M) |
| Literal pool for `LXI rp,symbol` | `.word` entries + `LDS` pairs (avr-gas has no `low()/high()`) |
| MCU control | `MCU()`; default `atmega328p` |
| Link | `-nostartfiles -Wl,-e,ASM_START` (freestanding, no crt) |
| `make check` (Z80 regression) | 71/71 pass — no regressions from AVR work |
| Upload integration | None — codegen/assemble/link only; no avrdude |

## Key files

| File | Role |
|------|------|
| `plm.h` | Common header: `MACHINE_Z80`/`MACHINE_AVR`, `AVR_MCU_DEFAULT`, `extern char avrMcu[16]`, `extern byte machineTarget` |
| `data.c` | Defines `machineTarget` and `avrMcu` |
| `plm0b.c` | `OptMcu()` handler + `MCU` control-table entry + `ParseControlExtra case 26` |
| `asmdef.c` / `asmdef.h` | Shared symbol table: `z80_ref()` (name resolution + `AVRRT_` prefixing), `z80_find_code()`, `zent_t` |
| `z80asm.c` / `z80asm.h` | Z80 backend (unchanged default target) |
| `avrasm.c` / `avrasm.h` | **AVR backend** (new): `AVR_Code`, `AVR_Label`, `AVR_End`, literal pool, `LXI`→`LDS` |
| `avrrt.plm` | AVR runtime library in PL/M source (P0029 divide, P0030 modulo, P0034 multiply, P0095 subtract, P0098 compare, P0101 test-not-zero, MIN, MAX) |
| `avrrt.inc` | `$INCLUDE`-compatible runtime library (no `PUBLIC` qualifier, no module wrapper; `$INCLUDE (avrrt.inc)` inside a module) |
| `Makefile` | `CFLAGS := -Wall -ansi -pedantic`; `SRC` includes `avrasm.c` |
| `tests/run_tests.sh` | Z80 functional suite (run via `make check`) |

## AVR codegen notes

- Compile under ISO C90 (`-ansi -pedantic`): no `//` comments, no `snprintf`/`vsnprintf`, no mixed declarations and code, no for-loop initial declarations. Use `sprintf` only.
- `avr-gas` has no `low()`/`high()` operator → `LXI rp,symbol` loads a 16-bit address via a literal pool (`.word symbol`) and two `LDS` instructions; `+disp` is preserved, `H` radix suffix is stripped.
- Symbol names in pool entries are resolved through `z80_ref()` so the `AVRRT_` module prefix is applied (`VAL` → `AVRRT_VAL`).
- PUBLIC procedure labels are emitted with `.global` so `CALL P0034` from any module matches the `P0034:` definition in avrrt.o.
- `$INCLUDE (avrrt.inc)` brings the helpers into the same compilation unit (no `PUBLIC`, no module wrapper needed). Place `$INCLUDE` in column 1 inside the module body: `name: DO; $INCLUDE (avrrt.inc) ... END name;`.

## Contributing

1. Make a change, then run `make` and `make check` (Z80 suite must stay green).
2. For AVR changes, compile a sample under `MACHINE(avr)`, assemble with `avr-gcc -mmcu=atmega328p -x assembler -c`, link with `avrrt.o`, and produce a `.hex`.
3. Keep C90 clean: build should introduce no new `-Wall -ansi -pedantic` warnings.
4. Commit with a descriptive message; end with `Co-Authored-By: Claude Code <noreply@anthropic.com>` when AI-assisted.
