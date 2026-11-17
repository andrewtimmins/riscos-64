#!/bin/bash
# Tools/posix/batches.sh OUT [SIZE]: OUT/batches/bNN.list ("id /POSIX/path"), the
# tests of OUT/areas/*.list not yet in OUT/results, packed SIZE (default 100)
# to a batch in the order of OUT/areas.txt, so a session pays the board's fixed
# cost once per batch and not once per area.
OUT=$1; SIZE=${2:-100}; P=/FatFS/HardDisc/Scratch/POSIX
rm -rf "$OUT/batches.old"; [ -d "$OUT/batches" ] && mv "$OUT/batches" "$OUT/batches.old"
mkdir -p "$OUT/batches"
cat "$OUT"/results/*.txt 2>/dev/null | awk '{print $1}' | sort -u > "$OUT/done.ids"
n=0; b=0; cur=
for a in $(awk '{print $1}' "$OUT/areas.txt"); do
	while read id path; do
		grep -qx "$id" "$OUT/done.ids" && continue
		if [ $n -ge $SIZE ] || [ -z "$cur" ]; then b=$((b+1)); cur=$(printf 'b%02d' $b); n=0; fi
		echo "$id $P/run/$cur/$id" >> "$OUT/batches/$cur.list"; n=$((n+1))
	done < "$OUT/areas/$a.list"
done
wc -l "$OUT"/batches/*.list | tail -1
