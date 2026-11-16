#!/bin/bash
# Tools/posix/build.sh SUITE OUT: cross-build the Open POSIX Test Suite
# (LTP's testcases/open_posix_testsuite) on CLib, with Tools/mk/sdk.mk's flags
# and riscos64.specs.  Never changes the tree.  Writes
#   OUT/tests.txt   id kind source   (kind: run | buildonly)
#   OUT/bin/<id>    the program (run) ; OUT/log/<id>.log the compiler's words
#   OUT/build.txt   id OK | id FAIL class detail   (class: header, symbol, other)
# An id is the test's place flattened: conformance/interfaces/pthread_create/1-1.c
# is pthread_create_1-1, .../mq_open/speculative/3-1.c is mq_open_speculative_3-1,
# definitions are def_<header>_<n>, functional and stress are func_/stress_.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
TREE=$(cd "$HERE/../.." && pwd)
SDK=${SDK:-$TREE/Sources/Lib/CLib/work/sdk}
CC=${CC:-aarch64-elf-gcc}
FLAGS="-B$SDK/ -specs=riscos64.specs -std=c11 -O2 -g0 -D_GNU_SOURCE -w"

if [ "${1:-}" = one ]; then
	# one <suite> <out> <id> <kind> <src>
	SUITE=$2; OUT=$3; id=$4; kind=$5; src=$6
	dir=$(dirname "$src")
	cf=; ll=
	[ -f "$dir/CFLAGS" ] && cf=$(eval echo $(cat "$dir/CFLAGS"))
	[ -f "$dir/LDLIBS" ] && ll=$(cat "$dir/LDLIBS")
	log=$OUT/log/$id.log
	if [ "$kind" = buildonly ]; then
		$CC $FLAGS -I"$SUITE/include" -I"$dir" $cf -c "$src" -o "$OUT/bin/$id.o" >"$log" 2>&1; rc=$?
		rm -f "$OUT/bin/$id.o"
	else
		$CC $FLAGS -I"$SUITE/include" -I"$dir" $cf "$src" -o "$OUT/bin/$id" -L"$OUT" -lcommon $ll >"$log" 2>&1; rc=$?
		[ $rc = 0 ] && aarch64-elf-strip "$OUT/bin/$id" 2>/dev/null
	fi
	if [ $rc = 0 ]; then echo "$id OK"; exit 0; fi
	rm -f "$OUT/bin/$id"
	if h=$(grep -m1 -o "fatal error: [^:]*: No such file" "$log"); then
		echo "$id FAIL header ${h#fatal error: }"
	elif s=$(grep -o "undefined reference to \`[^']*'" "$log" | sort -u | sed "s/undefined reference to \`//; s/'//" | tr '\n' ' ') && [ -n "$s" ]; then
		echo "$id FAIL symbol $s"
	else
		echo "$id FAIL other $(grep -m1 -E 'error|Error' "$log" | cut -c1-160)"
	fi
	exit 0
fi

SUITE=$(cd "$1" && pwd); OUT=$2
mkdir -p "$OUT/bin" "$OUT/log"; OUT=$(cd "$OUT" && pwd)
$CC $FLAGS -I"$SUITE/include" -c "$SUITE/lib/common.c" -o "$OUT/common.o" &&
	aarch64-elf-ar rc "$OUT/libcommon.a" "$OUT/common.o" || exit 1
cd "$SUITE"
{
	find conformance stress -type f -name '*.c' | grep -E '[0-9]\.c$' | grep -v buildonly | sed 's/^/run /'
	find conformance -type f -name '*-buildonly.c' | sed 's/^/buildonly /'
	find functional -type f -name '*.c' | sed 's/^/run /'
} | sort -k2 | while read kind src; do
	id=${src%.c}
	case $src in
	conformance/interfaces/*) id=${id#conformance/interfaces/};;
	conformance/definitions/*) id=def_${id#conformance/definitions/};;
	conformance/behavior/*) id=beh_${id#conformance/behavior/};;
	functional/*) id=func_${id#functional/};;
	stress/*) id=stress_${id#stress/};;
	esac
	id=${id//\//_}
	echo "$id $kind $src"
done > "$OUT/tests.txt"
awk '{print $1}' "$OUT/tests.txt" | sort | uniq -d | head
grep -v '^$' "$OUT/tests.txt" | xargs -P "${JOBS:-8}" -L1 sh -c 'exec "$0" one "$1" "$2" "$3" "$4" "$5"' "$HERE/build.sh" "$SUITE" "$OUT" 2>&1 | sort > "$OUT/build.txt"
echo "built OK: $(grep -c ' OK$' "$OUT/build.txt")  failed: $(grep -c ' FAIL ' "$OUT/build.txt")"
