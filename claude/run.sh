#!/bin/sh
# ROM=MacII.ROM DISK=startup.img claude/run.sh test...
# Boots the Mac II with a disk of test apps, runs them and shuts the Mac down.
# DISK is a System 6.0.8 "System Startup" floppy image; a copy is booted.
# EMU: the emulator (build/naga68k). OUT: results (/tmp/naga68k-tests).
# Needs root, a user "macemutest", Xvfb, xdotool, ImageMagick, hfsutils and
# binutils-m68k-linux-gnu.
K=$(cd "$(dirname "$0")" && pwd)
EMU=${EMU:-$K/../build/naga68k}
OUT=${OUT:-/tmp/naga68k-tests}
[ -f "$ROM" ] && [ -f "$DISK" ] && [ -x "$EMU" ] && [ $# -gt 0 ] || {
	echo "usage: ROM=MacII.ROM DISK=startup.img $0 test..."
	exit 2
}
export OUT DISPLAY=:77
mkdir -p "$OUT"
rm -f "$OUT"/*.bin
sh "$K/cputest/build.sh" "$OUT" >/dev/null || exit 1

d=$(mktemp -d /tmp/naga.XXXXXX)
cp "$EMU" "$d/naga68k"
cp "$ROM" "$d/MacII.ROM"
cp "$DISK" "$d/disk1.dsk"
dd if=/dev/zero of="$d/disk2.dsk" bs=1024 count=4096 status=none
hformat -l Tests "$d/disk2.dsk" >/dev/null || exit 1
for a in "$OUT"/*.bin; do hcopy -m "$a" :; done
humount
# the clicks below expect a window at twice the Mac's size, and no capture
mkdir "$d/naga68k-config" "$d/naga68k-config/naga68k"
printf 'scale 2\nnevergrab 1\n' >"$d/naga68k-config/naga68k/settings"
chown -R macemutest: "$d"; chmod 755 "$d"

Xvfb :77 -screen 0 1280x960x24 >"$OUT/xvfb.log" 2>&1 &
xpid=$!
sleep 2
(cd "$d" && exec runuser -u macemutest -- env SDL_AUDIO_DRIVER=dummy \
	LD_LIBRARY_PATH="$LD_LIBRARY_PATH" HOME="$d" XDG_CONFIG_HOME="$d/naga68k-config" \
	./naga68k --no-gui --speed 6 >"$OUT/emu.log" 2>&1) &
epid=$!
click() { xdotool mousedown 1; sleep 0.1; xdotool mouseup 1; sleep 0.1; }
sleep 30
# open the Tests disk and zoom its window
xdotool mousemove 1200 215; sleep 1; click; click; sleep 6
xdotool mousemove 808 104; sleep 1; click; sleep 4
python3 "$K/drive.py" "$@"
# the last app waits a while before it quits
sleep 70
# Special menu, Shut Down
xdotool mousemove 368 19; sleep 1; xdotool mousedown 1; sleep 1.5
xdotool mousemove 390 150; sleep 0.3; xdotool mousemove 400 246; sleep 1; xdotool mouseup 1
sleep 20
if pgrep -u macemutest -x naga68k >/dev/null; then
	import -window root "$OUT/running.png"
	echo "STILL RUNNING; Xvfb $xpid left up, folder $d"
	exit 1
fi
wait $epid
echo "emulator exit $?"
kill $xpid
rm -rf "$d"
