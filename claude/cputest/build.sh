#!/bin/sh
# build.sh [out dir]: assemble the test apps into MacBinary files (default /tmp/cputest).
set -e
K=$(cd "$(dirname "$0")" && pwd); OUT=${1:-/tmp/cputest}
mkdir -p "$OUT"
for p in "cputest CPUTest" "cputest2 CPUTest2" "cputest3 CPUTest3" "cputest4 CPUTest4" "cputest5 CPUTest5" "cputest6 CPUTest6" "fputest2 FPUTest2" "fputest3 FPUTest3" "fputest4 FPUTest4 2048" "fputest5 FPUTest5 2048" "fputest6 FPUTest6 2048" "fputest7 FPUTest7" "fputest8 FPUTest8" "cputest7 CPUTest7" "cputest8 CPUTest8 72000" "cputest9 CPUTest9" "cputest10 CPUTest10" "cputest11 CPUTest11" "cputest12 CPUTest12" "cputest13 CPUTest13"; do
	set -- $p
	arch="-m68020 -m68881"
	case $1 in fputest5|fputest6) arch=-m68040 ;; esac # 68040-only FPU ops
	m68k-linux-gnu-as $arch -o "$OUT/$1.o" "$K/$1.s"
	m68k-linux-gnu-objcopy -O binary "$OUT/$1.o" "$OUT/$1.code"
	python3 "$K/mkapp.py" "$OUT/$1.code" "$2" "$OUT/$1.bin" $3
	echo "$OUT/$1.bin"
done
