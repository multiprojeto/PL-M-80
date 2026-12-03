#!/bin/sh
# Deep test on the PL/M-80 compiler.
#
# Compiles a representative suite of PL/M-80 programs under BOTH targets:
#   MACHINE(z80)   (default, z80asm output)
#   MACHINE(avr)   (AVR/ATmega328P output, avr-gas)
#
# For each program it asserts:
#   - clean compilation (exit 0, .asm produced, no warnings)
#   - target-specific mnemonics/directives in the output
#   - AVR: zero "untranslated 8080", ASM_START + stack, no inline @Pnnn
#         helper bodies, assembles with avr-gcc, links -> .elf -> .hex
#   - Z80: Z80 mnemonics, assembles with z80asm
#   - the same source compiles cleanly under both targets (cross-check)
#   - the TIME(n) built-in compiles and links end-to-end under AVR
#
# Usage: tests/deep_tests.sh [path-to-plm80c]
set -u

here=$(cd "$(dirname "$0")" && pwd)
top=$(dirname "$here")
PLM=${1:-$top/plm80c}
case $PLM in
    /*) ;;
    *) PLM=$(cd "$(dirname "$PLM")" 2>/dev/null && pwd)/$(basename "$PLM") ;;
esac
TMP=${TMPDIR:-/tmp}/plm80deep.$$
pass=0
fail=0

if [ ! -x "$PLM" ]; then
    echo "compiler binary not found: $PLM (run 'make' first)" >&2
    exit 2
fi

cleanup() { rm -rf "$TMP"; }
trap cleanup EXIT INT TERM
mkdir -p "$TMP" || exit 2

ok() { pass=$((pass + 1)); echo "ok   - $1"; }
no() { fail=$((fail + 1)); echo "FAIL - $1"; }

check() { # check <description> <command...>
    desc=$1; shift
    if "$@" >/dev/null 2>&1; then ok "$desc"; else no "$desc"; fi
}

not_check() { # inverse
    desc=$1; shift
    if "$@" >/dev/null 2>&1; then no "$desc"; else ok "$desc"; fi
}

# ---------------------------------------------------------------- test sources

# Each program is written to $TMP/<name>.plm.  AVR programs that use helpers
# (* / MOD CALL TIME) $INCLUDE (avrrt.inc) so the runtime lives in the same
# compilation unit (no separate avrrt.o link).

cp "$top/lib/avr/avrrt.inc" "$TMP/"
cp "$top/tests/feat.plm" "$TMP/features.plm"
cp "$top/tests/intr.plm" "$TMP/intr.plm"

# 1. Arithmetic: multiply/divide/modulo/subtract -> 16-bit helpers
cat > "$TMP/arith.plm" <<'EOF'
ARITH: DO;
$INCLUDE (avrrt.inc)
  DECLARE A ADDRESS;
  DECLARE B ADDRESS;
  DECLARE Q ADDRESS;
  DECLARE R ADDRESS;
  DECLARE M ADDRESS;
  A = 100;
  B = 7;
  Q = A / B;
  R = A MOD B;
  M = A * B;
END ARITH;
EOF

# 2. Control structures: DO WHILE, IF-THEN-ELSE
cat > "$TMP/control.plm" <<'EOF'
CONTROL: DO;
$INCLUDE (avrrt.inc)
  DECLARE I BYTE;
  DECLARE S BYTE;
  I = 0;
  S = 0;
  DO WHILE I < 10;
    S = S + I;
    I = I + 1;
  END;
  IF S <> 0 THEN I = 1;
END CONTROL;
EOF

# 3. I/O and the TIME built-in: OUTPUT port, CALL TIME(n)
cat > "$TMP/io_time.plm" <<'EOF'
IO_TIME: DO;
$INCLUDE (avrrt.inc)
  DECLARE N BYTE;
  N = 25;
  CALL TIME(N);
  OUTPUT(5) = 1;
END IO_TIME;
EOF

# 4. Arrays and declarations: BYTE/ADDRESS types, indexed access
cat > "$TMP/arrays.plm" <<'EOF'
ARRAYS: DO;
  DECLARE ARR(5) BYTE;
  DECLARE I BYTE;
  DECLARE V BYTE;
  DO I = 0 TO 4;
    ARR(I) = I * 10;
  END;
  V = ARR(2);
END ARRAYS;
EOF

# 5. Tiny program (baseline, no helpers)
cat > "$TMP/hello.plm" <<'EOF'
HELLO: DO;
  DECLARE X BYTE;
  X = 1;
END HELLO;
EOF

# ---------------------------------------------------------------- helpers

run_target() { # run_target <name> <target> -> 0 if clean compile
    name=$1; target=$2
    run="$TMP/$name-$target"
    mkdir -p "$run"
    cp "$TMP/$name.plm" "$run/"
    cp "$TMP/avrrt.inc" "$run/"
    # features.plm $INCLUDEs lib/avr/avrrt.inc by path; set that up too.
    if [ "$name" = "features" ]; then
        mkdir -p "$run/lib/avr"
        cp "$TMP/avrrt.inc" "$run/lib/avr/avrrt.inc"
    fi
    ( cd "$run" && "$PLM" "$name.plm" "$target" noprint ) > "$run/out.txt" 2>&1
}

# ---------------------------------------------------------------- 0. build

echo "== build"
if make -C "$top" >/dev/null 2>&1; then ok "make builds cleanly"; else no "make builds cleanly"; fi

# ---------------------------------------------------------------- 1. per-program, per-target

echo "== deep compile: each program under both targets"
for name in arith control io_time arrays hello features; do
    for target in '' 'MACHINE(avr)' 'MACHINE(z80)'; do
        case $target in
            '')   tlabel="z80 (default)" ;;
            'MACHINE(avr)') tlabel="avr" ;;
            'MACHINE(z80)') tlabel="z80" ;;
        esac
        run_target "$name" "$target"
        rc=$?
        check "$name compiles under $tlabel (exit 0)" test "$rc" -eq 0
        run="$TMP/$name-$target"
        check "$name produces .asm under $tlabel" test -f "$run/$name.asm"
        # no compiler warnings (exit code 0 already proves no errors)
        if grep -qi 'warning' "$run/out.txt" 2>/dev/null; then
            no "$name has warnings under $tlabel"
        else
            ok "$name has no warnings under $tlabel"
        fi
    done
done

# ---------------------------------------------------------------- 2. AVR output assertions

echo "== AVR output assertions"
avr_names="arith control io_time arrays hello features"
for name in $avr_names; do
    run="$TMP/$name-MACHINE(avr)"
    asm="$run/$name.asm"
    check "$name: AVR .text directive" grep -q '\.text' "$asm"
    check "$name: AVR .data directive" grep -q '\.data' "$asm"
    check "$name: AVR mnemonics (LDI/STS/CALL/RET)" grep -qE 'LDI|STS|CALL|RET' "$asm"
    check "$name: ASM_START label present" grep -q 'ASM_START' "$asm"
    check "$name: stack reservation present" grep -qE 'STACK:|\.stack' "$asm"
    check "$name: no inline @Pnnn helper body" sh -c "! grep -Eq '^[[:space:]]*P[0-9][0-9][0-9]:' '$asm'"
    check "$name: no untranslated 8080 warnings" sh -c "! grep -qi 'untranslated 8080' '$asm'"

    # assemble with avr-gcc
    if command -v avr-gcc >/dev/null 2>&1; then
        ( cd "$run" && avr-gcc -mmcu=atmega328p -x assembler -c "$name.asm" -o "$name.o" 2>/dev/null )
        check "$name: AVR assembly assembles with avr-gcc" test -f "$run/$name.o"
    else
        ok "$name: AVR assemble check skipped (avr-gcc not installed)"
    fi
done

# ---------------------------------------------------------------- 3. AVR end-to-end (TIME + helpers)

echo "== AVR end-to-end: TIME built-in and helper linkage"
run="$TMP/io_time-MACHINE(avr)"
if command -v avr-gcc >/dev/null 2>&1 && [ -f "$run/io_time.asm" ]; then
    ( cd "$run" && avr-gcc -mmcu=atmega328p -nostartfiles -Wl,-e,ASM_START -o io_time.elf io_time.o 2>/dev/null )
    check "io_time links with \$INCLUDEd runtime (no separate avrrt.o)" test -f "$run/io_time.elf"
    if [ -f "$run/io_time.elf" ]; then
        ( cd "$run" && avr-objcopy -O ihex io_time.elf io_time.hex 2>/dev/null )
        check "io_time HEX file generated" test -f "$run/io_time.hex"
        check "io_time HEX contains records" grep -q '^:' "$run/io_time.hex"
    fi
    check "io_time output contains CALL TIME" grep -q 'CALL TIME' "$run/io_time.asm"
else
    ok "io_time end-to-end skipped (avr-gcc missing or no asm)"
fi

# ---------------------------------------------------------------- 3b. AVR end-to-end: features full-program link

run="$TMP/features-MACHINE(avr)"
if command -v avr-gcc >/dev/null 2>&1 && [ -f "$run/features.asm" ]; then
    ( cd "$run" && avr-gcc -mmcu=atmega328p -x assembler -c features.asm -o features.o 2>/dev/null )
    check "features: AVR assembly assembles with avr-gcc" test -f "$run/features.o"
    if [ -f "$run/features.o" ]; then
        ( cd "$run" && avr-gcc -mmcu=atmega328p -nostartfiles -Wl,-e,ASM_START -o features.elf features.o 2>/dev/null )
        check "features: links end-to-end with \$INCLUDEd runtime (no undefined symbols)" test -f "$run/features.elf"
        if [ -f "$run/features.elf" ]; then
            ( cd "$run" && avr-objcopy -O ihex features.elf features.hex 2>/dev/null )
            check "features: HEX file generated" test -f "$run/features.hex"
            check "features: HEX contains records" grep -q '^:' "$run/features.hex"
            check "features: no undefined symbols" sh -c "! avr-nm features.elf | grep -q ' U '"
        fi
    fi
else
    ok "features end-to-end skipped (avr-gcc missing or no asm)"
fi

# ---------------------------------------------------------------- 4. Z80 output assertions

echo "== Z80 output assertions"
z80_names="arith control arrays hello features"
for name in $z80_names; do
    run="$TMP/$name-MACHINE(z80)"
    asm="$run/$name.asm"
    check "$name: Z80 mnemonics (LD/JP/CALL/RET)" grep -qiE '\b(LD|JP|CALL|RET)\b' "$asm"
    check "$name: no AVR directives" sh -c "! grep -qE '^\.(text|data|bss)' '$asm'"
    if command -v z80asm >/dev/null 2>&1; then
        ( cd "$run" && z80asm -o "$name.bin" "$name.asm" 2>/dev/null )
        check "$name: Z80 assembly assembles with z80asm" test -f "$run/$name.bin"
    else
        ok "$name: Z80 assemble check skipped (z80asm not installed)"
    fi
done

# ---------------------------------------------------------------- 5. cross-check

echo "== cross-check: same source compiles under both targets"
for name in arith control arrays hello features; do
    run_a="$TMP/$name-MACHINE(avr)"
    run_z="$TMP/$name-MACHINE(z80)"
    if [ -f "$run_a/$name.asm" ] && [ -f "$run_z/$name.asm" ]; then
        ok "$name: both AVR and Z80 targets compile"
    else
        no "$name: both targets produce output"
    fi
done

# ---------------------------------------------------------------- summary

echo
echo "passed: $pass  failed: $fail"
[ "$fail" -eq 0 ]
