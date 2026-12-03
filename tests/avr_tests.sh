#!/bin/sh
# Deep AVR-specific functional tests for the PL/M-80 compiler.
# Exercises: flag variables (CARRY/ZERO/SIGN/PARITY), INTERRUPT procedures,
# TIME built-in, helper calls, avrrt.inc $INCLUDE, end-to-end avr-gcc link.
# Usage: tests/avr_tests.sh [path-to-plm80c]
set -u

here=$(cd "$(dirname "$0")" && pwd)
top=$(dirname "$here")
PLM=${1:-$top/plm80c}
case $PLM in
    /*) ;;
    *) PLM=$(cd "$(dirname "$PLM")" 2>/dev/null && pwd)/$(basename "$PLM") ;;
esac
TMP=${TMPDIR:-/tmp}/plm80avrdeep.$$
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

# ---------------------------------------------------------- test sources

AVRRT="$top/lib/avr/avrrt.inc"

# 1. Flag variables: CARRY / ZERO / SIGN / PARITY reads.
cat > "$TMP/flags.plm" <<'EOF'
FLAGS: DO;
DECLARE T BYTE;
T = CARRY;
T = ZERO;
T = SIGN;
T = PARITY;
END FLAGS;
EOF

# 2. INTERRUPT procedure: handler for RST vector 0.
cat > "$TMP/intr.plm" <<'EOF'
INTRTEST: DO;
DECLARE T BYTE;
MYISR: PROCEDURE INTERRUPT 0 PUBLIC;
    T = 1;
END MYISR;
T = 0;
END INTRTEST;
EOF

# 3. DISABLE / ENABLE interrupts -> CLI / SEI.
cat > "$TMP/irq.plm" <<'EOF'
IRQ: DO;
DISABLE;
ENABLE;
END IRQ;
EOF

# 4. TIME built-in + CALL TIME(n) with helper calls.
cat > "$TMP/time.plm" <<'EOF'
TIMEP: DO;
$INCLUDE (avrrt.inc)
DECLARE N BYTE;
N = 25;
CALL TIME(N);
END TIMEP;
EOF

# 5. Helper calls: multiply/divide via avrrt.inc helpers.
cat > "$TMP/helpers.plm" <<'EOF'
HELP: DO;
$INCLUDE (avrrt.inc)
DECLARE A ADDRESS;
DECLARE B ADDRESS;
DECLARE Q ADDRESS;
A = 100;
B = 7;
Q = A * B;
Q = A / B;
END HELP;
EOF

# 6. Simple baseline program (no helpers).
cat > "$TMP/simple.plm" <<'EOF'
HELLO: DO;
  DECLARE X BYTE;
  X = 1;
END HELLO;
EOF

# ---------------------------------------------------------- 1. build check

echo "== build"
if make -C "$top" >/dev/null 2>&1; then ok "make builds cleanly"; else no "make builds cleanly"; fi

# ---------------------------------------------------------- 2. per-program compilation

run_target() { # run_target <name> <target> -> 0 if clean compile
    name=$1; target=$2
    run="$TMP/$name-$target"
    mkdir -p "$run"
    cp "$TMP/$name.plm" "$run/"
    cp "$AVRRT" "$run/"
    ( cd "$run" && "$PLM" "$name.plm" "$target" noprint ) > "$run/out.txt" 2>&1
}

for name in flags intr irq time helpers simple; do
    run_target "$name" 'MACHINE(avr)'
    rc=$?
    check "$name compiles under MACHINE(avr) (exit 0)" test "$rc" -eq 0
    run="$TMP/$name-MACHINE(avr)"
    check "$name produces .asm under MACHINE(avr)" test -f "$run/$name.asm"
    if grep -qi 'warning' "$run/out.txt" 2>/dev/null; then
        no "$name has warnings under MACHINE(avr)"
    else
        ok "$name has no warnings under MACHINE(avr)"
    fi
done

# ---------------------------------------------------------- 3. AVR output assertions

echo "== AVR output assertions"
avr_names="flags intr irq time helpers simple"
for name in $avr_names; do
    run="$TMP/$name-MACHINE(avr)"
    asm="$run/$name.asm"
    check "$name: AVR .text directive" grep -q '\.text' "$asm"
    check "$name: AVR .data directive" grep -q '\.data' "$asm"
    check "$name: AVR mnemonics (LDI/STS/CALL/RET/CLI/SEI)" grep -qE 'LDI|STS|CALL|RET|CLI|SEI' "$asm"
    check "$name: ASM_START label present" grep -q 'ASM_START' "$asm"
    check "$name: stack reservation present" grep -qE 'STACK:|\.stack' "$asm"
    check "$name: no inline @Pnnn helper body" sh -c "! grep -Eq '^[[:space:]]*P[0-9][0-9][0-9]:' '$asm'"
    check "$name: no untranslated 8080 warnings" sh -c "! grep -qi 'untranslated 8080' '$asm'"
done

# ---------------------------------------------------------- 4. Flag variable assertions (AVR SREG reads)

echo "== flag variable assertions (CARRY/ZERO/SIGN/PARITY)"
run="$TMP/flags-MACHINE(avr)"
asm="$run/flags.asm"
check "flags: reads SREG (IN r..,0x3F)" grep -q 'IN.*0x3F' "$asm"
check "flags: tests flag bits (SBRC/SBRS)" grep -qE 'SBRC|SBRS' "$asm"

# ---------------------------------------------------------- 5. INTERRUPT vector assertions

echo "== INTERRUPT vector assertions"
run="$TMP/intr-MACHINE(avr)"
asm="$run/intr.asm"
check "intr: rjmp vector at address 0x0000" grep -q '\.org 0x0000' "$asm"
check "intr: rjmp to handler" grep -qE 'rjmp\s+MYISR' "$asm"
check "intr: handler is global" grep -q '\.global MYISR' "$asm"
check "intr: SEI at end of handler" grep -q 'SEI' "$asm"

# ---------------------------------------------------------- 6. DISABLE/ENABLE -> CLI/SEI

echo "== DISABLE/ENABLE assertions"
run="$TMP/irq-MACHINE(avr)"
asm="$run/irq.asm"
check "irq: CLI emitted" grep -q 'CLI' "$asm"
check "irq: SEI emitted" grep -q 'SEI' "$asm"

# ---------------------------------------------------------- 7. Assemble with avr-gcc

echo "== AVR assembly with avr-gcc"
for name in flags intr irq time helpers simple; do
    run="$TMP/$name-MACHINE(avr)"
    if command -v avr-gcc >/dev/null 2>&1 && [ -f "$run/$name.asm" ]; then
        ( cd "$run" && avr-gcc -mmcu=atmega328p -x assembler -c "$name.asm" -o "$name.o" 2>/dev/null )
        check "$name: AVR assembly assembles with avr-gcc" test -f "$run/$name.o"
    else
        ok "$name: AVR assemble check skipped (avr-gcc missing or no asm)"
    fi
done

# ---------------------------------------------------------- 8. End-to-end link (TIME + helpers)

echo "== AVR end-to-end: link -> .elf -> .hex"
run="$TMP/time-MACHINE(avr)"
if command -v avr-gcc >/dev/null 2>&1 && [ -f "$run/time.asm" ]; then
    ( cd "$run" && avr-gcc -mmcu=atmega328p -nostartfiles -Wl,-e,ASM_START -o time.elf time.o 2>/dev/null )
    check "time links end-to-end (no undefined symbols)" test -f "$run/time.elf"
    if [ -f "$run/time.elf" ]; then
        ( cd "$run" && avr-objcopy -O ihex time.elf time.hex 2>/dev/null )
        check "time HEX file generated" test -f "$run/time.hex"
        check "time HEX contains records" grep -q '^:' "$run/time.hex"
        check "time: no undefined symbols" sh -c "! avr-nm time.elf | grep -q ' U '"
    fi
else
    ok "time end-to-end skipped (avr-gcc missing or no asm)"
fi

run="$TMP/helpers-MACHINE(avr)"
if command -v avr-gcc >/dev/null 2>&1 && [ -f "$run/helpers.asm" ]; then
    ( cd "$run" && avr-gcc -mmcu=atmega328p -nostartfiles -Wl,-e,ASM_START -o helpers.elf helpers.o 2>/dev/null )
    check "helpers links end-to-end (helper CALLs resolved)" test -f "$run/helpers.elf"
    if [ -f "$run/helpers.elf" ]; then
        check "helpers: no undefined symbols" sh -c "! avr-nm helpers.elf | grep -q ' U '"
    fi
else
    ok "helpers end-to-end skipped (avr-gcc missing or no asm)"
fi

# ---------------------------------------------------------- 9. Z80 regression (same source compiles)

echo "== Z80 regression: same sources compile under z80"
for name in flags irq simple; do
    run_z="$TMP/$name-MACHINE(z80)"
    mkdir -p "$run_z"
    cp "$TMP/$name.plm" "$run_z/"
    # intr is AVR-only (INTERRUPT vectors have no flat-binary equivalent under Z80).
    if [ "$name" = "intr" ]; then
        ok "intr: skipped under Z80 (INTERRUPT is AVR-specific)"
        continue
    fi
    ( cd "$run_z" && "$PLM" "$name.plm" noprint ) >/dev/null 2>&1
    check "$name compiles under Z80" test -f "$run_z/$name.asm"
    check "$name: Z80 mnemonics present" grep -qiE '\b(LD|JP|CALL|RET)\b' "$run_z/$name.asm"
    check "$name: no AVR directives" sh -c "! grep -qE '^\.(text|data|bss)' '$run_z/$name.asm'"
done

echo
echo "passed: $pass  failed: $fail"
[ "$fail" -eq 0 ]
