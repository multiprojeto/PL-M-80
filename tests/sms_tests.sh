#!/bin/sh
# Sega Master System (SMS) specific functional tests for the PL/M-80 compiler.
# Usage: tests/sms_tests.sh [path-to-plm80c]
set -u

here=$(cd "$(dirname "$0")" && pwd)
top=$(dirname "$here")
PLM=${1:-$top/plm80c}
case $PLM in
    /*) ;;
    *) PLM=$(cd "$(dirname "$PLM")" 2>/dev/null && pwd)/$(basename "$PLM") ;;
esac

if [ ! -x "$PLM" ]; then
    echo "compiler binary not found: $PLM (run 'make' first)" >&2
    exit 2
fi

TMP=${TMPDIR:-/tmp}/plm80sms.$$
cleanup() { rm -rf "$TMP"; }
trap cleanup EXIT INT TERM

mkdir -p "$TMP" || exit 2

pass=0
fail=0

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

cat > "$TMP/hello.plm" <<'EOF'
HELLO: DO;
  DECLARE X BYTE;
  X = 1;
END HELLO;
EOF

# ---------------------------------------------------------- 1. org() and smsheader controls

echo "== org() and smsheader controls"
run="$TMP/z80opt"
mkdir -p "$run"
cp "$TMP/hello.plm" "$run/"
( cd "$run" && "$PLM" hello.plm 'org(0100h)' ) >/dev/null 2>&1
check "org() sets the org address" grep -q '^	org	100H' "$run/hello.asm"
( cd "$run" && "$PLM" hello.plm 'org(xyz)' ) >/dev/null 2>&1
rc=$?
check "bad org() address exits nonzero" test "$rc" -ne 0
( cd "$run" && "$PLM" hello.plm smsheader ) >/dev/null 2>&1
check "smsheader adds the SMS header" grep -q 'TMR SEGA' "$run/hello.asm"
( cd "$run" && "$PLM" hello.plm -h ) >/dev/null 2>&1
rc=$?
check "legacy -h flag is rejected" test "$rc" -ne 0
if command -v z80asm >/dev/null 2>&1; then
    ( cd "$run" && z80asm -o hello.bin hello.asm ) >/dev/null 2>&1
    check "smsheader output assembles to a 32K ROM" test "$(wc -c < "$run/hello.bin")" -eq 32768
    magic=$(dd if="$run/hello.bin" bs=1 skip=32752 count=8 2>/dev/null)
    check "SMS magic sits at 7FF0" test "$magic" = "TMR SEGA"
else
    ok "z80asm header check skipped (z80asm not installed)"
fi
# -h must keep variables and the stack out of the read-only SMS ROM
cat > "$run/smsvar.plm" <<'PLM'
smsvar: do;
declare i byte;
do i = 0 to 3;
    output(7fh) = i;
end;
end;
PLM
( cd "$run" && "$PLM" smsvar.plm smsheader ) >/dev/null 2>&1
check "smsheader places variables in SMS RAM" \
    grep -qE 'SMSVAR_I:[[:space:]]+equ[[:space:]]+0C000H' "$run/smsvar.asm"
check "smsheader places the stack in SMS RAM" \
    grep -qE 'SMSVAR_STACK_ORIGIN:[[:space:]]+equ[[:space:]]+0DFF0H' "$run/smsvar.asm"
cat > "$run/smsinit.plm" <<'PLM'
smsinit: do;
declare t(2) byte initial (1, 2);
output(7fh) = t(1);
end;
PLM
( cd "$run" && "$PLM" smsinit.plm smsheader ) >/dev/null 2>&1
check "smsheader keeps INITIAL bytes in ROM" \
    grep -q 'SMSINIT_T_INIT:' "$run/smsinit.asm"
check "smsheader defines INITIAL variables in RAM" \
    grep -qE 'SMSINIT_T:[[:space:]]+equ[[:space:]]+0C000H' "$run/smsinit.asm"
check "smsheader copies INITIAL data to RAM at startup" \
    grep -q 'ldir' "$run/smsinit.asm"

echo
echo "passed: $pass  failed: $fail"
[ "$fail" -eq 0 ]