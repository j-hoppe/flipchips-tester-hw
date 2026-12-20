#!/bin/bash
# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-01; change history: git.
# firmware-jh regression check: compare firmware-vince (dos.c stubbed, no GPIO)
# against firmware-jh --mock for the "1 read test file / 9 exit" flow on every test file.
set -u
ROOT=~/flipchiptester
JH=$ROOT/tester-hw/stearns/firmware-jh
VINCE=$ROOT/tester-hw/stearns/firmware-vince
STUB=/tmp/vince-stub
mkdir -p $STUB
cp $VINCE/tester.c $VINCE/conio.c $VINCE/conio.h $VINCE/dos.h $STUB/
cat > $STUB/dos.c <<'EOF'
#include <dos.h>
#include <ctype.h>
static int stub_inp(unsigned short port) { (void)port; return 0; }
static void stub_outp(unsigned short port, int val) { (void)port; (void)val; }
int (*_inp)(unsigned short port) = stub_inp;
void (*_outp)(unsigned short port, int val) = stub_outp;
char *_strupr(char *str) { char *p; for (p = str; *p; p++) { *p = toupper(*p); if (*p == '\\') *p = '/'; } return str; }
EOF
echo "--- building stubbed firmware-vince"
(cd $STUB && gcc -O2 -I. -o tester tester.c conio.c dos.c 2>&1 | grep -c -e warning) 
ls -la $STUB/tester || exit 1
TESTS_SRC=$ROOT/mirrors/so-much-stuff-tester/RasPi/TESTS   # Vince's original set incl. 74xx/selftests
ln -sfn $TESTS_SRC $STUB/TESTS
ln -sfn $TESTS_SRC $JH/TESTS

filter() {
  sed -e '/^Main menu   /d' -e '/^tester-   /d' -e '/^tester - DEC flipchip/d' \
      -e '/^firmware-jh C++ port/d' \
      -e '/^\$Id: tester.c/d' -e '/^(simulated tester hardware)/d' \
      -e '/^UUT power is okay    /d'
}

# Known intentional divergences of firmware-jh from firmware-vince, applied to
# the firmware-vince log so that everything else must still match byte for byte.
#   Q31: channel 54 (BA2, chip C bit 2) is an input in firmware-jh, an output
#        in firmware-vince -> the "direction bits" summary line differs in word 3.
#   Q1:  the four probe pullups (channels 72-75 = chip 4 bits 4-7 = 0x00F0) are
#        enabled by default in firmware-jh (tester.c's '&=' no-op fixed to '|=')
#        -> the "pullup bits" summary line differs in word 5.
vince_expected() {
  awk '
    fix { if (match($0, /^   0x[0-9A-F]{4} 0x[0-9A-F]{4} 0x[0-9A-F]{4} /)) {
            w = substr($0, 20, 4); v = 0
            for (i = 1; i <= 4; i++) v = v * 16 + index("0123456789ABCDEF", substr(w, i, 1)) - 1
            if (int(v / 4) % 2 == 0) v += 4
            $0 = substr($0, 1, 19) sprintf("%04X", v) substr($0, 24)
          }
          fix = 0 }
    pufix { if (match($0, /^   0x[0-9A-F]{4} 0x[0-9A-F]{4} 0x[0-9A-F]{4} 0x[0-9A-F]{4} 0x[0-9A-F]{4}/)) {
            w = substr($0, 34, 4); v = 0
            for (i = 1; i <= 4; i++) v = v * 16 + index("0123456789ABCDEF", substr(w, i, 1)) - 1
            for (b = 16; b <= 128; b *= 2) if (int(v / b) % 2 == 0) v += b
            $0 = substr($0, 1, 33) sprintf("%04X", v) substr($0, 38)
          }
          pufix = 0 }
    /^direction bits \(1=input\)/ { fix = 1 }
    /^pullup bits \(1=pullup\)/ { pufix = 1 }
    { print }'
}

pass=0; fail=0; failed=""
for f in $(cd $TESTS_SRC && ls | grep -v -e '\.pbm$' -e '\.md$'); do
  rm -f $STUB/tester.log $JH/tester.log
  (cd $STUB && printf '1%s\n9' "$f" | timeout 120 ./tester >/dev/null 2>&1)
  (cd $JH   && printf '1%s\n9' "$f" | timeout 120 ./tester --mock >/dev/null 2>&1)
  if diff <(filter < $STUB/tester.log | vince_expected) <(filter < $JH/tester.log) > /tmp/diff_$f.txt; then
    pass=$((pass+1)); rm -f /tmp/diff_$f.txt
  else
    fail=$((fail+1)); failed="$failed $f"
  fi
done
echo "PARSE-FLOW PASS=$pass FAIL=$fail"
echo "FAILED:$failed"
for f in $failed; do echo "=== $f"; head -30 /tmp/diff_$f.txt; done

echo "--- --check exit codes (0=ok 1=bad) per file"
cd $JH
ok=0; bad=0; badlist=""
for f in $(cd $TESTS_SRC && ls | grep -v -e '\.pbm$' -e '\.md$'); do
  if ./tester --check -f "$f" -l /tmp/check.log >/dev/null 2>&1; then ok=$((ok+1)); else bad=$((bad+1)); badlist="$badlist $f"; fi
done
echo "CHECK ok=$ok bad=$bad"
echo "BAD:$badlist"

echo "--- mock run of M113.TST (runner smoke test), tail of log"
rm -f /tmp/run.log
./tester --mock -f M113.TST --run -l /tmp/run.log > /dev/null 2>&1; echo "exit=$?"
grep -c '^step' /tmp/run.log
tail -22 /tmp/run.log

echo "--- usage"
./tester -h | head -3
./tester --bogus; echo "exit=$?"
rm -f $JH/tester.log