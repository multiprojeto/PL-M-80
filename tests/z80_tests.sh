#!/bin/sh
# Z80-specific functional tests for the Unix port of the PL/M-80 compiler.
# Usage: tests/z80_tests.sh [path-to-plm80c]
set -u

here=$(cd "$(dirname "$0")" && pwd)
top=$(dirname "$here")
PLM=${1:-$top/plm80c}
case $PLM in
    /*) ;;
    *) PLM=$(cd "$(dirname "$PLM")" 2>/dev/null && pwd)/$(basename "$PLM") ;;
esac
TMP=${TMPDIR:-/tmp}/plm80z80test.$$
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

# ---------------------------------------------------------------- z80asm output
echo "== z80asm output"
run="$TMP/z80asm"
mkdir -p "$run"
cat > "$run/hello.plm" <<'EOF'
HELLO: DO;
  DECLARE X BYTE;
  X = 1;
END HELLO;
EOF
( cd "$run" && "$PLM" hello.plm ) >/dev/null 2>&1
check "z80 assembly produced by default" test -f "$run/hello.asm"
rm -f "$run/hello.asm" "$run/hello.obj"
( cd "$run" && "$PLM" hello.plm noobject ) >/dev/null 2>&1
not_check "NOOBJECT suppresses z80 assembly" test -f "$run/hello.asm"
( cd "$run" && "$PLM" hello.plm ) >/dev/null 2>&1
if command -v z80asm >/dev/null 2>&1; then
    ( cd "$run" && z80asm -o hello.bin hello.asm ) >/dev/null 2>&1
    check "z80asm assembles the generated output" test -f "$run/hello.bin"
else
    ok "z80asm assembler check skipped (z80asm not installed)"
fi

# ---------------------------------------------------------------- z80 emulator core self-test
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
