#!/bin/sh
# Checks the shared folder disk.  Needs hfsutils.  From the repository root:
#   sh claude/foldertest.sh
set -u
here=$(pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export HOME="$work"		# where hfsutils keeps its state
fail=0

${CC:-gcc} -std=gnu11 -g -Wall -Wextra -fsanitize=address,undefined \
	-fno-sanitize-recover=all -Isdl claude/foldertest.c sdl/folderdisk.c \
	sdl/hfs.c -o "$work/foldertest" || exit 1

check() {	# description, test
	if ! eval "$2"; then
		echo "FAIL: $1"
		fail=1
	fi
}

fresh() {
	rm -rf "$work/f"
	mkdir -p "$work/f/Sub/Deep" "$work/f/.macos/meta/.rsrc" \
		"$work/f/.macos/meta/.finf"
	printf 'hello\n' > "$work/f/readme.txt"
	printf 'keep\n' > "$work/f/Sub/keep.txt"
	printf 'inner\n' > "$work/f/Sub/Deep/inner.txt"
	head -c 3000000 /dev/urandom > "$work/f/big.bin"
	printf 'RESOURCE' > "$work/f/.macos/meta/.rsrc/app"
	printf 'APPLmine\040\000\000\000\000\000\000\000' \
		> "$work/f/.macos/meta/.finf/app"
	: > "$work/f/app"
	printf 'x' > "$work/f/A very long file name that no Mac would accept.txt"
	printf 'y' > "$work/f/caf$(printf '\303\251') 1:2"
	: > "$work/f/.hidden"
	ln -s /etc/passwd "$work/f/link"
}

run() {		# clean, commands for hfsutils
	printf 'set -e\nhmount "%s" >/dev/null\n%s\nhumount\n' \
		"$work/disk" "$2" > "$work/mac.sh"
	"$work/foldertest" "$work/f" "$work/disk" "$1" "sh $work/mac.sh" \
		> "$work/out" 2>&1
	status=$?
	check "exit status $status: $(cat "$work/out")" "[ $status = 0 ]"
}

trashed() {	# name
	find "$work/f/.macos/trash" -name "$1" 2>/dev/null | grep -q .
}

# what the Mac sees
fresh
run 1 "hls -alR > '$work/list'; hcopy -r ':Sub:Deep:inner.txt' '$work/copy'
hcopy -r ':big.bin' '$work/bigcopy'; hattrib -t TEXT -c ttxt ':readme.txt'"
cat "$work/list"
if command -v fsck.hfs >/dev/null; then
	run 1 "cp '$work/disk' '$work/fsckcopy'"
	check "disk passes fsck" \
		"fsck.hfs -f -n '$work/fsckcopy' | grep -q 'appears to be OK'"
fi
check "nested file" "cmp -s '$work/copy' '$work/f/Sub/Deep/inner.txt'"
check "big file" "cmp -s '$work/bigcopy' '$work/f/big.bin'"
check "resource fork and type" "grep -q 'APPL/mine.*8.*app' '$work/list'"
check "long name" "grep -q 'A very long file name th.*\.txt' '$work/list'"
check "nothing else changed" "[ ! -e '$work/f/.macos/trash' ]"
check "no message" "[ ! -s '$work/out' ]"

# edits, new files, deletes, renames, moves
fresh
echo changed > "$work/new"
run 1 "hcopy -r '$work/new' ':readme.txt'
hcopy -r '$work/new' ':Sub:added'
hmkdir ':New Folder'
hcopy -r '$work/new' ':New Folder:a/b'
hdel ':big.bin'
hrename ':Sub:keep.txt' ':kept.txt'
hrename ':Sub' ':Moved'
hrename ':app' ':Moved:Deep:app2'"
check "edit" "cmp -s '$work/new' '$work/f/readme.txt'"
check "new file" "cmp -s '$work/new' '$work/f/Moved/added'"
check "slash in name" "cmp -s '$work/new' '$work/f/New Folder/a:b'"
check "delete goes to trash" "[ ! -e '$work/f/big.bin' ] && trashed big.bin"
check "rename" "[ -e '$work/f/kept.txt' ] && [ ! -e '$work/f/Sub' ]"
check "folder rename" "[ -e '$work/f/Moved/Deep/inner.txt' ]"
check "resource fork moves" \
	"[ -e '$work/f/Moved/Deep/app2' ] && [ -e '$work/f/.macos/meta/Moved/Deep/.rsrc/app2' ] && [ ! -e '$work/f/.macos/meta/.rsrc/app' ]"
check "hidden and links untouched" "[ -e '$work/f/.hidden' ] && [ -L '$work/f/link' ]"
check "staging removed" "[ ! -e '$work/f/.macos/staging' ]"
check "no message" "[ ! -s '$work/out' ]"

# replace a folder's contents: delete it with everything inside
fresh
run 1 "hdel ':Sub:Deep:inner.txt'; hrmdir ':Sub:Deep'; hdel ':Sub:keep.txt'; hrmdir ':Sub'"
check "folder delete" "[ ! -e '$work/f/Sub' ] && trashed inner.txt && trashed keep.txt"

# a file added to a folder on Linux saves it from being removed
fresh
run 1 "echo linux > '$work/f/Sub/linux-only'; hdel ':Sub:Deep:inner.txt'; hrmdir ':Sub:Deep'; hdel ':Sub:keep.txt'; hrmdir ':Sub'"
check "host file survives folder delete" "[ -e '$work/f/Sub/linux-only' ]"

# changed on both sides
fresh
run 1 "echo linux > '$work/f/readme.txt'; hcopy -r '$work/new' ':readme.txt'
echo linux2 > '$work/f/Sub/keep.txt'; hdel ':Sub:keep.txt'
echo linux3 > '$work/f/Sub/Deep/inner.txt'"
check "host version kept" "[ \"\$(cat '$work/f/readme.txt')\" = linux ]"
check "Mac version beside it" "cmp -s '$work/new' '$work/f/readme (from Mac).txt'"
check "changed file not deleted" "[ -e '$work/f/Sub/keep.txt' ]"
check "host-only change left" "[ \"\$(cat '$work/f/Sub/Deep/inner.txt')\" = linux3 ]"
check "conflict reported" "grep -q 'changed both' '$work/out'"

# not ejected: nothing removed or replaced
fresh
run 0 "hcopy -r '$work/new' ':readme.txt'; hdel ':big.bin'; hrename ':Sub' ':Moved'; hcopy -r '$work/new' ':fresh'"
check "unclean keeps host file" "[ \"\$(cat '$work/f/readme.txt')\" = hello ]"
check "unclean saves beside" "cmp -s '$work/new' '$work/f/readme (from Mac).txt'"
check "unclean new file" "cmp -s '$work/new' '$work/f/fresh (from Mac)'"
check "unclean no delete or rename" "[ -e '$work/f/big.bin' ] && [ -d '$work/f/Sub' ]"

# erased on the Mac
fresh
"$work/foldertest" "$work/f" "$work/disk" 1 "hformat -l Blank '$work/disk' >/dev/null && humount" > "$work/out" 2>&1
check "erased disk changes nothing" "[ -e '$work/f/readme.txt' ] && [ ! -e '$work/f/.macos/trash' ]"
check "erased disk saved" "ls '$work'/f/.macos/recovered*.dsk >/dev/null 2>&1"

# damaged disk
fresh
"$work/foldertest" "$work/f" "$work/disk" 1 "dd if=/dev/urandom of='$work/disk' bs=512 seek=4 count=400 conv=notrunc status=none" > "$work/out" 2>&1
check "damaged disk changes nothing" "[ -e '$work/f/big.bin' ] && [ ! -e '$work/f/.macos/trash' ]"

# copying back fails, then is tried again.  Files stand where folders are
# needed, which stops even root.
retry() {	# Linux command to break it, Mac commands, Linux command to fix it
	printf 'set -e\nhmount "%s" >/dev/null\n%s\nhumount\n%s\n' \
		"$work/disk" "$2" "$1" > "$work/mac.sh"
	"$work/foldertest" "$work/f" "$work/disk" 1 "sh $work/mac.sh" "$3" \
		> "$work/out" 2>&1
	status=$?
	check "exit status $status: $(cat "$work/out")" "[ $status = 0 ]"
	check "failure reported" "grep -q 'disk kept' '$work/out'"
	check "retry succeeds: $(cat "$work/out")" "! grep -q 'second pass' '$work/out'"
}

fresh
echo changed > "$work/new"
retry "mv '$work/f/Sub' '$work/aside'; : > '$work/f/Sub'" \
	"hcopy -r '$work/new' ':Sub:keep.txt'; hcopy -r '$work/new' ':Sub:added'
hmkdir ':Sub:Made'; hcopy -r '$work/new' ':Sub:Made:in'" \
	"rm '$work/f/Sub' && mv '$work/aside' '$work/f/Sub'"
check "failed edit retried" "cmp -s '$work/new' '$work/f/Sub/keep.txt'"
check "failed new file retried" "cmp -s '$work/new' '$work/f/Sub/added'"
check "failed new folder retried" "cmp -s '$work/new' '$work/f/Sub/Made/in'"

fresh
retry ": > '$work/f/.macos/trash'" "hdel ':big.bin'" "rm '$work/f/.macos/trash'"
check "failed delete retried" "[ ! -e '$work/f/big.bin' ] && trashed big.bin"

fresh
retry ": > '$work/f/.macos/staging'" "hrename ':readme.txt' ':renamed'" \
	"rm '$work/f/.macos/staging'"
check "failed rename retried" "[ -e '$work/f/renamed' ] && [ ! -e '$work/f/readme.txt' ]"

# no room in the folder for the backup: it goes in the home folder
fresh
mv "$work/f/.macos" "$work/dotmacos"; : > "$work/f/.macos"
"$work/foldertest" "$work/f" "$work/disk" 1 "hformat -l Blank '$work/disk' >/dev/null && humount" > "$work/out" 2>&1
check "backup in home folder" "ls '$work'/Naga68k\ recovered*.dsk >/dev/null 2>&1"

cd "$here" || exit 1
[ $fail = 0 ] && echo "All shared folder checks passed."
exit $fail
