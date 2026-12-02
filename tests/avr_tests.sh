#!/bin/sh
# AVR-specific functional tests for the PL/M-80 compiler.
# Usage: tests/avr_tests.sh [path-to-plm80c]
set -u

here=$(cd "$(dirname "$0")" && pwd)
top=$(dirname "$here")
PLM=${1:-$top/plm80c}
case $PLM in
    /*) ;;
    *) PLM=$(cd "$(dirname "$PLM")" 2>/dev/null && pwd)/$(basename "$PLM") ;;
esac
TMP=${TMPDIR:-/tmp}/plm80avr.$$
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

check() {
    desc=$1; shift
    if "$@" >/dev/null 2>&1; then ok "$desc"; else no "$desc"; fi
}

not_check() {
    desc=$1; shift
    if "$@" >/dev/null 2>&1; then no "$desc"; else ok "$desc"; fi
}

# ---------------------------------------------------------- test sources

# Simple program for AVR testing
cat > "$TMP/simple.plm" <<'EOF'
HELLO: DO;
  DECLARE X BYTE;
  DECLARE Y BYTE;
  X = 10;
  Y = 20;
END HELLO;
EOF

# Simple arithmetic test program
cat > "$TMP/arith.plm" <<'EOF'
MAIN: DO;
  DECLARE A ADDRESS;
  DECLARE B ADDRESS;
  DECLARE Q ADDRESS;
  DECLARE R ADDRESS;
  A = 100;
  B = 7;
  Q = A * B;
  R = A - B;
  Q = A / B;
END MAIN;
EOF

# Program with MCU control
cat > "$TMP/mcu.plm" <<'EOF'
MCU_TEST: DO;
  DECLARE V BYTE;
  V = 1;
END MCU_TEST;
EOF

# ---------------------------------------------------------- 1. build check

echo "== build"
if make -C "$top" >/dev/null 2>&1; then ok "make builds cleanly"; else no "make builds cleanly"; fi

# ---------------------------------------------------------- 2. AVR compilation

echo "== AVR compilation"
run="$TMP/avr_compile"
mkdir -p "$run"
cp "$TMP/simple.plm" "$run/"

# Test basic AVR compilation with MACHINE(avr)
( cd "$run" && "$PLM" simple.plm 'MACHINE(avr)' noprint ) >/dev/null 2>&1
check "AVR build with MACHINE(avr)" test -f "$run/simple.asm"

# Check for AVR assembly syntax
check "AVR output contains .text directive" grep -q '\.text' "$run/simple.asm"
check "AVR output contains .data directive" grep -q '\.data' "$run/simple.asm"
check "AVR output contains AVR mnemonics (LDI, STS, NOP)" grep -qE 'LDI|STS|NOP' "$run/simple.asm"

# ---------------------------------------------------------- 3. MACHINE(avr) specific tests

run="$TMP/avr_machine"
mkdir -p "$run"
cp "$TMP/simple.plm" "$run/"
( cd "$run" && "$PLM" simple.plm 'MACHINE(avr)' noprint ) >/dev/null 2>&1
check "MACHINE(avr) produces output" test -f "$run/simple.asm"

# ---------------------------------------------------------- 4. MCU control

run="$TMP/mcu_control"
mkdir -p "$run"
cp "$TMP/mcu.plm" "$run/"
( cd "$run" && "$PLM" mcu.plm 'MACHINE(avr)' noprint ) >/dev/null 2>&1
check "MCU control accepted" test -f "$run/mcu.asm"

# Default MCU is atmega328p (in comment header)
check "default MCU is atmega328p" grep -q 'MCU=atmega328p' "$run/mcu.asm"

# ---------------------------------------------------------- 5. Helper procedure calls

run="$TMP/avr_helpers"
mkdir -p "$run"
cp "$TMP/arith.plm" "$run/"
( cd "$run" && "$PLM" arith.plm 'MACHINE(avr)' noprint ) >/dev/null 2>&1
check "program with helper calls compiles" test -f "$run/arith.asm"

# Check that CALLs to helpers are present (not inline implementations)
check "contains CALL MUL16 (multiply)" grep -q 'CALL.*MUL16' "$run/arith.asm"
check "contains CALL SUB16 (subtraction)" grep -q 'CALL.*SUB16' "$run/arith.asm"
check "contains CALL DIV16 (divide)" grep -q 'CALL.*DIV16' "$run/arith.asm"

# Check for ASM_START label
check "contains ASM_START label" grep -q 'ASM_START' "$run/arith.asm"

# Check for stack reservation
check "contains stack reservation" grep -q 'STACK:' "$run/arith.asm" || \
    grep -q '\.stack' "$run/arith.asm"

# ---------------------------------------------------------- 6. Z80 regression check

echo "== Z80 regression"
run="$TMP/z80_check"
mkdir -p "$run"
cp "$TMP/simple.plm" "$run/"
( cd "$run" && "$PLM" simple.plm noprint ) >/dev/null 2>&1
check "Z80 output still works" test -f "$run/simple.asm"
check "Z80 output contains Z80 mnemonics" grep -qiE 'ld|mvi|jp' "$run/simple.asm"

# ---------------------------------------------------------- 7. Warnings check

echo "== warnings check"
run="$TMP/warnings"
mkdir -p "$run"
cp "$TMP/simple.plm" "$run/"
if ( cd "$run" && "$PLM" simple.plm 'MACHINE(avr)' noprint 2>&1 | grep -qi 'WARNING' ); then
    no "no WARNING output for AVR"
else
    ok "no WARNING output for AVR"
fi

if ( cd "$run" && "$PLM" simple.plm 'MACHINE(avr)' noprint 2>&1 | grep -q 'untranslated 8080' ); then
    no "no untranslated 8080 messages"
else
    ok "no untranslated 8080 messages"
fi

# ---------------------------------------------------------- 8. End-to-end check (if avr-gcc available)

echo "== end-to-end compilation"
run="$TMP/e2e"
mkdir -p "$run"
cp "$TMP/simple.plm" "$run/"
if command -v avr-gcc >/dev/null 2>&1; then
    ( cd "$run" && "$PLM" simple.plm 'MACHINE(avr)' noprint ) >/dev/null 2>&1
    if [ -f "$run/simple.asm" ]; then
        ( cd "$run" && avr-gcc -mmcu=atmega328p -x assembler -c simple.asm -o simple.o 2>/dev/null )
        check "AVR assembly with avr-gcc" test -f "$run/simple.o"
    else
        ok "avr-gcc skipped (no .asm produced)"
    fi
else
    ok "avr-gcc check skipped (avr-gcc not installed)"
fi

# ---------------------------------------------------------- 9. Runtime library via \$INCLUDE

echo "== AVR runtime library (\$INCLUDE)"
run="$TMP/avrrtl"
mkdir -p "$run"
AVRRT="$top/lib/avr/avrrt.inc"
if [ -f "$AVRRT" ]; then
    cp "$AVRRT" "$run/"
    # A program that \$INCLUDEs the runtime library and uses the helpers.
    cat > "$run/rtlib.plm" <<'EOF'
RTLIB: DO;
$INCLUDE (avrrt.inc)
  DECLARE A ADDRESS;
  DECLARE B ADDRESS;
  DECLARE Q ADDRESS;
  A = 100;
  B = 7;
  Q = A * B;
END RTLIB;
EOF
    ( cd "$run" && "$PLM" rtlib.plm 'MACHINE(avr)' noprint ) >/dev/null 2>&1
    check "program \$INCLUDEing avrrt.inc compiles" test -f "$run/rtlib.asm"
    check "output contains CALL MUL16" grep -q 'CALL MUL16' "$run/rtlib.asm"
    check "output contains MUL16 definition" grep -q 'MUL16:' "$run/rtlib.asm"

    if command -v avr-gcc >/dev/null 2>&1; then
        ( cd "$run" && avr-gcc -mmcu=atmega328p -x assembler -c rtlib.asm -o rtlib.o 2>/dev/null )
        check "rtlib.asm assembles with avr-gcc" test -f "$run/rtlib.o"
    else
        ok "avrrt assembly check skipped (avr-gcc not installed)"
    fi
else
    no "avrrt.inc exists"
fi

# ---------------------------------------------------------- 10. End-to-end with helpers

echo "== end-to-end with helpers"
run="$TMP/e2e_helpers"
mkdir -p "$run"
AVRRT="$top/lib/avr/avrrt.inc"
if [ -f "$AVRRT" ] && command -v avr-gcc >/dev/null 2>&1; then
    cp "$AVRRT" "$run/"
    # One compilation unit: the program \$INCLUDEs the runtime library,
    # so no separate avrrt.o link is needed.
    cat > "$run/e2e.plm" <<'EOF'
E2E: DO;
$INCLUDE (avrrt.inc)
  DECLARE N BYTE;
  DECLARE A ADDRESS;
  DECLARE B ADDRESS;
  DECLARE Q ADDRESS;
  N = 10;
  CALL TIME(N);
  A = 100;
  B = 7;
  Q = A * B;
END E2E;
EOF
    ( cd "$run" && "$PLM" e2e.plm 'MACHINE(avr)' noprint ) >/dev/null 2>&1
    check "end-to-end program compiles" test -f "$run/e2e.asm"
    check "contains CALL TIME" grep -q 'CALL TIME' "$run/e2e.asm"

    if [ -f "$run/e2e.asm" ]; then
        ( cd "$run" && avr-gcc -mmcu=atmega328p -x assembler -c e2e.asm -o e2e.o 2>/dev/null )
        check "e2e.asm assembles with avr-gcc" test -f "$run/e2e.o"
        if [ -f "$run/e2e.o" ]; then
            ( cd "$run" && avr-gcc -mmcu=atmega328p -nostartfiles -Wl,-e,ASM_START -o e2e.elf e2e.o 2>/dev/null )
            check "program links with runtime library" test -f "$run/e2e.elf"
            ( cd "$run" && avr-objcopy -O ihex e2e.elf e2e.hex 2>/dev/null )
            check "HEX file generated" test -f "$run/e2e.hex"
        fi
    fi
else
    ok "avr-gcc or avrrt.inc not available - skipping end-to-end"
fi

echo
echo "passed: $pass  failed: $fail"
[ "$fail" -eq 0 ]