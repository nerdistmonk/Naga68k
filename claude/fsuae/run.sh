#!/bin/sh
# FSUAE=fs-uae-main.tar.bz2 [PRESETS="Default BASIC ..."] claude/fsuae/run.sh [work dir]
# Compares Naga68k's 68020 with FS-UAE's: first which opcodes each accepts,
# then the result of every test FS-UAE's cputest generator makes for it.
# PRESETS names test sets in cputestgen.ini (default: Default).
# The archive is in nerdistmonk/MonkDevKit. Takes several minutes.
# Each NAGA line is a kind of difference: instruction, what differs, how often,
# and one example.
set -e
K=$(cd "$(dirname "$0")" && pwd)
N=$K/../../src
W=${1:-/tmp/fsuae}
[ -f "$FSUAE" ] || {
	echo "usage: FSUAE=fs-uae-main.tar.bz2 $0 [work dir]"
	exit 2
}
if [ -e "$W" ]; then
	echo "$W exists: remove it first"
	exit 2
fi
mkdir -p "$W"
tar -xjf "$FSUAE" -C "$W" --strip-components=1
cd "$W"
patch -p1 -s <"$K/fsuae.patch"
mkdir tg tg/run
cp "$K"/naga* "$K"/compat.h "$K"/shim.cpp "$K"/decode.c "$K"/illcmp.cpp tg/

# Exceptions must land at 0x00D00000 + 4 * vector, where naga_cpu.c looks.
sed -e 's/get_long(4 \* 3 + V_regs.vbr)/0x00D00000 + 4 * 3/' \
	-e '/ExceptionTo(get_long(4 \* nr$/,/^\t\t)$/c\	ExceptionTo(0x00D00000 + 4 * nr' \
	"$N/MINEM68K.c" >tg/MINEM68K.c
[ "$(grep -c '0x00D00000 + 4' tg/MINEM68K.c)" = 2 ] || {
	echo "MINEM68K.c's vector reads have changed: update $0"
	exit 1
}

cd tg
CXXF="-w -O2 -fpermissive -include compat.h -I. -I../od-unix -I../include -I.."
g++ $CXXF ../gencpu.cpp ../readcpu.cpp ../cpudefs.cpp ../od-unix/charset.cpp \
	shim.cpp -o gencpu
./gencpu >gencpu.log
for f in cpuemu_9[0-5]_test.cpp cpustbl_test.cpp ../cputest.cpp \
	../cputest_support.cpp ../od-unix/charset.cpp ../cpudefs.cpp \
	../disasm.cpp ../fpp.cpp ../fpp_softfloat.cpp ../ini.cpp \
	../newcpu_common.cpp ../readcpu.cpp ../softfloat/*.cpp shim.cpp; do
	echo "$f"
done | CXXF="$CXXF -DCPU_TESTER -DCPUEMU_90 -DCPUEMU_91 -DCPUEMU_92 -DCPUEMU_93 -DCPUEMU_94 -DCPUEMU_95" \
	xargs -P "$(nproc)" -I{} sh -c 'g++ $CXXF -c {} -o "$(basename {} .cpp).o"'

CF="-O2 -fno-common -I. -I$N -I$N/cfg"
gcc $CF -c naga_cpu.c -o naga_cpu.n
gcc $CF -c "$N/M68KITAB.c" -o itab.n
gcc $CF -c naga_stubs.c -o stubs.n

gcc $CF decode.c itab.n -o decode
g++ $CXXF illcmp.cpp readcpu.o cpudefs.o -o illcmp
echo "opcodes accepted by only one of the two:"
./decode | ./illcmp

# only naga_run is visible: the two CPU cores share names
ld -r naga_cpu.n itab.n stubs.n -o naga_all.o
objcopy --keep-global-symbol=naga_run naga_all.o
g++ ./*.o -lz -o cputestgen
cd run
for p in ${PRESETS:-Default}; do
	echo "== $p"
	sed "/^\[test=$p\]/,/^enabled/s/^enabled=0/enabled=1/" \
		"$K/cputestgen.ini" >cputestgen.ini
	grep -q '^enabled=1' cputestgen.ini || {
		echo "no test set named $p in cputestgen.ini"
		exit 1
	}
	rm -rf data
	mkdir data
	rc=0
	../cputestgen >"out-$p.log" 2>&1 || rc=$?
	rm -rf data
	grep '^NAGA' "out-$p.log" || echo "no result, exit $rc: see $PWD/out-$p.log"
done
