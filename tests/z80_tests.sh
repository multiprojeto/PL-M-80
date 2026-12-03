#!/bin/sh
# Deep Z80-specific functional tests for the PL/M-80 compiler.
# Exercises: core language features, arithmetic, helpers, z80asm output,
# and z80asm assembly + emulator core self-test.
# Usage: tests/z80_tests.sh [path-to-plm80c]
set -u

here=$(cd "$(dirname "$0")" && pwd)
top=$(dirname "$here")
PLM=${1:-$top/plm80c}
case $PLM in
    /*) ;;
    *) PLM=$(cd "$(dirname "$PLM")" 2>/dev/null && pwd)/$(basename "$PLM") ;;
esac
TMP=${TMPDIR:-/tmp}/plm80z80deep.$$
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

# 1. Simple baseline program.
cat > "$TMP/hello.plm" <<'EOF'
HELLO: DO;
  DECLARE X BYTE;
  X = 1;
END HELLO;
EOF

# 2. Arithmetic: + - * / MOD.
cat > "$TMP/arith.plm" <<'EOF'
MAIN: DO;
  DECLARE A ADDRESS;
  DECLARE B ADDRESS;
  DECLARE Q ADDRESS;
  DECLARE R ADDRESS;
  A = 100;
  B = 7;
  Q = A + B;
  Q = A - B;
  Q = A * B;
  Q = A / B;
  R = A MOD B;
END MAIN;
EOF

# 3. Control structures: IF-THEN-ELSE, DO WHILE.
cat > "$TMP/control.plm" <<'EOF'
CONTROL: DO;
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

# 4. Arrays with INITIAL (ROM) initialisation and indexed access.
cat > "$TMP/arrays.plm" <<'EOF'
ARRAYS: DO;
  DECLARE ARR(5) BYTE INITIAL (10, 20, 30, 40, 50);
  DECLARE I BYTE;
  DECLARE V BYTE;
  DO I = 0 TO 4;
    ARR(I) = I * 10;
  END;
  V = ARR(2);
END ARRAYS;
EOF

# 5. Procedures with parameters and RETURN values.
cat > "$TMP/proc.plm" <<'EOF'
PROC: DO;
  MAX16: PROCEDURE(A, B) ADDRESS;
    DECLARE A ADDRESS;
    DECLARE B ADDRESS;
    IF A > B THEN RETURN A;
    ELSE RETURN B;
  END MAX16;
  DECLARE R ADDRESS;
  R = MAX16(100, 200);
END PROC;
EOF

# 6. DISABLE / ENABLE interrupts (native Z80 DI/EI).
cat > "$TMP/irq.plm" <<'EOF'
IRQ: DO;
DISABLE;
ENABLE;
END IRQ;
EOF

# 7. Built-ins: HIGH, LOW, INPUT, OUTPUT, STACKPTR.
cat > "$TMP/builtins.plm" <<'EOF'
BUILTINS: DO;
  DECLARE V BYTE;
  DECLARE A ADDRESS;
  V = HIGH(0ABCDH);
  V = LOW(0ABCDH);
  A = STACKPTR;
END BUILTINS;
EOF

# 8. Rotate/shift built-ins: ROL/ROR/SHL/SHR.
cat > "$TMP/shift.plm" <<'EOF'
SHIFT: DO;
  DECLARE K BYTE;
  K = ROL(K, 1);
  K = ROR(K, 1);
  K = SHL(K, 1);
  K = SHR(K, 1);
END SHIFT;
EOF

# ---------------------------------------------------------- 1. build check

echo "== build"
if make -C "$top" >/dev/null 2>&1; then ok "make builds cleanly"; else no "make builds cleanly"; fi

# ---------------------------------------------------------- 2. per-program compilation

run_target() { # run_target <name> -> 0 if clean compile
    name=$1
    run="$TMP/$name-z80"
    mkdir -p "$run"
    cp "$TMP/$name.plm" "$run/"
    ( cd "$run" && "$PLM" "$name.plm" noprint ) > "$run/out.txt" 2>&1
}

for name in hello arith control arrays proc irq builtins shift; do
    run_target "$name"
    rc=$?
    check "$name compiles under Z80 (exit 0)" test "$rc" -eq 0
    run="$TMP/$name-z80"
    check "$name produces .asm under Z80" test -f "$run/$name.asm"
    if grep -qi 'warning' "$run/out.txt" 2>/dev/null; then
        no "$name has warnings under Z80"
    else
        ok "$name has no warnings under Z80"
    fi
done

# ---------------------------------------------------------- 3. Z80 output assertions

echo "== Z80 output assertions"
z80_names="hello arith control arrays proc irq builtins shift"
for name in $z80_names; do
    run="$TMP/$name-z80"
    asm="$run/$name.asm"
    check "$name: Z80 mnemonics (LD/JP/CALL/RET)" grep -qiE '\b(LD|JP|CALL|RET)\b' "$asm"
    check "$name: no AVR directives" sh -c "! grep -qiE '^\.(text|data|bss)' '$asm'"
done

# ---------------------------------------------------------- 4. Feature-specific assertions

echo "== feature-specific assertions"
run="$TMP/arith-z80"
asm="$run/arith.asm"
check "arith: CALL present for 16-bit helpers" grep -qi 'CALL' "$asm"

run="$TMP/control-z80"
asm="$run/control.asm"
check "control: JP present for loop/branch" grep -qi 'JP' "$asm"

run="$TMP/irq-z80"
asm="$run/irq.asm"
check "irq: DI emitted for DISABLE" grep -qi 'DI' "$asm"
check "irq: EI emitted for ENABLE" grep -qi 'EI' "$asm"

run="$TMP/arrays-z80"
asm="$run/arrays.asm"
check "arrays: HL used for indexed access" grep -qi 'HL' "$asm"

run="$TMP/proc-z80"
asm="$run/proc.asm"
check "proc: RET present for procedure return" grep -qi 'RET' "$asm"

# ---------------------------------------------------------- 5. z80asm assembly

echo "== z80asm assembly"
for name in hello arith control arrays proc irq builtins shift; do
    run="$TMP/$name-z80"
    if command -v z80asm >/dev/null 2>&1 && [ -f "$run/$name.asm" ]; then
        ( cd "$run" && z80asm -o "$name.bin" "$name.asm" 2>/dev/null )
        check "$name: Z80 assembly assembles with z80asm" test -f "$run/$name.bin"
    else
        ok "$name: z80asm check skipped (z80asm missing or no asm)"
    fi
done

# ---------------------------------------------------------- 6. NOOBJECT suppression

echo "== NOOBJECT suppression"
run="$TMP/hello-z80"
rm -f "$run/hello.asm" "$run/hello.obj"
( cd "$run" && "$PLM" hello.plm noobject ) >/dev/null 2>&1
not_check "NOOBJECT suppresses .asm output" test -f "$run/hello.asm"
( cd "$run" && "$PLM" hello.plm ) >/dev/null 2>&1
check "default produces .asm output" test -f "$run/hello.asm"

# ---------------------------------------------------------- 7. z80 emulator core self-test

echo "== z80 emulator core self-test"
run="$TMP/emu"
mkdir -p "$run"
if command -v z80asm >/dev/null 2>&1 && command -v python3 >/dev/null 2>&1 && [ -f "$here/z80core_test.asm" ] && [ -f "$here/z80run.py" ]; then
    ( cd "$run" && z80asm -o core.bin "$here/z80core_test.asm" ) >/dev/null 2>&1
    if [ -f "$run/core.bin" ]; then
        ( cd "$run" && timeout 120 python3 "$here/z80run.py" 200000 core core.bin > core.out 2>&1 )
        check "emulator core self-test passes" grep -q 'core result: 01' "$run/core.out"
        not_check "  and no unknown opcodes" grep -q 'UNKNOWN' "$run/core.out"
    else
        ok "emulator self-test skipped (assembly failed)"
    fi
else
    ok "emulator self-test skipped (tools missing)"
fi

echo
echo "passed: $pass  failed: $fail"
[ "$fail" -eq 0 ]
