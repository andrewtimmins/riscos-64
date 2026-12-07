#!/bin/sh
# compare.sh BEFORE AFTER: two run.sh outputs side by side, figure by figure,
# with the ratio (after over before; for pread, before over after, so that
# bigger is better throughout).
awk 'FNR == NR && /^fileio: [a-z0-9+-]+ [0-9.]+ / { b[$2] = $3; u[$2] = $4; next }
     /^fileio: [a-z0-9+-]+ [0-9.]+ / {
       r = ($2 ~ /^pread/) ? (($3 > 0) ? b[$2] / $3 : 0) : ((b[$2] > 0) ? $3 / b[$2] : 0)
       printf "%-12s %10s %10s %-8s x%.1f\n", $2, b[$2], $3, $4, r
     }' "$1" "$2"
