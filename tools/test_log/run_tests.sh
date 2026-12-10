#!/bin/bash
# Test r_log.c tren PC (flash + PFDL gia lap). Can python co goi ziglang (pip install ziglang).
# Dung: bash tools/test_log/run_tests.sh [duong_dan_python_co_ziglang]
PY="${1:-python}"
D="$(cd "$(dirname "$0")" && pwd)"; SRC="$D/../../src"; W="$D/work"
rm -rf "$W"; mkdir -p "$W/b"; cp "$SRC/r_log.c" "$SRC/r_log.h" "$SRC/r_cg_userdefine.h" "$W/b/"
"$PY" -m ziglang cc -std=c99 -O1 -Wall -Wno-unknown-pragmas -Wno-unused-function -I "$W/b" -I "$D/inc" \
	-include "$D/inc/host_df.h" "$D/sim.c" "$W/b/r_log.c" -o "$W/sim.exe" || exit 1
cd "$W"; fail=0
t(){ ./sim.exe "$1" "$2" > out.txt; r=$?; v=$(grep -o "violations=[0-9]*" out.txt | tail -1); echo "$2 ($1): $v"; [ $r -ne 0 ] && fail=1; }
t a.bin normal; t a.bin reboot
t b.bin latch
t c.bin deadpp; t c.bin bootlvd; t c.bin offlvd; t c.bin offwdt
t d.bin faults
t e.bin wrap; t e.bin reboot; t e.bin wrap
t f.bin cutmid; t f.bin normal
cp a.bin g.bin; t g.bin testmode; cmp -s a.bin g.bin || { echo "LOI: che do test van ghi flash"; fail=1; }
cp e.bin h.bin; t h.bin dump; grep -q "dump OK" out.txt || { echo "LOI: dump"; fail=1; }
cp e.bin i.bin; t i.bin clear
t j.bin dumppwm; cat out.txt | grep -v "^violations"
# bao AQ yeu (cat 0x03 som / dat) / inverter hong, chuyen doi bo dem 32 -> 64 B
for s in bweak bdeep; do t k.bin $s; grep -v "^violations" out.txt; done
t q.bin bweak > /dev/null; t q.bin brestore; grep -v "^violations" out.txt
t u.bin bweak > /dev/null; t u.bin bsmall; grep -v "^violations" out.txt
t r.bin cntdis; grep -v "^violations" out.txt
t s.bin cntrate; grep -v "^violations" out.txt
t n.bin bexcl; grep -v "^violations" out.txt
t o.bin bauto; grep -v "^violations" out.txt
t p.bin invauto; grep -v "^violations" out.txt
t l.bin inv; grep -v "^violations" out.txt
t m.bin migrate; grep -v "^violations" out.txt
n=$(python "$D/../ups_log.py" e.bin | grep -c "^#"); echo "vong su kien sau 140 loi: giu $n ban"; [ "$n" -lt 32 ] && fail=1
[ $fail -eq 0 ] && echo "TAT CA OK" || echo "CO LOI"
exit $fail
