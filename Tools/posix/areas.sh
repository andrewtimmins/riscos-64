#!/bin/bash
# Tools/posix/areas.sh OUT: OUT/areas/<area>.list ("id /POSIX/path" per built test
# to run) and OUT/areas.txt (area, tests built to run), from build.sh's tests.txt
# and build.txt.  The area is the interface's directory under
# conformance/interfaces, else behavior_<dir>, functional_<dir> or stress_<dir>.
OUT=$1; P=/FatFS/HardDisc/Scratch/POSIX
rm -rf "$OUT/areas"; mkdir -p "$OUT/areas"
awk -v P=$P -v ok="$OUT/build.txt" 'BEGIN{while((getline l < ok)>0){split(l,a," "); if(a[2]=="OK") good[a[1]]=1}}
$2=="run" && ($1 in good){
	n=split($3,p,"/"); 
	if(p[2]=="interfaces") area=p[3]; else area=p[1] "_" p[2]
	if(p[1]=="conformance" && p[2]!="interfaces") area=p[2] "_" p[3]
	print $1, P "/run/" area "/" $1 > ("'$OUT'/areas/" area ".list")
}' "$OUT/tests.txt"
for f in "$OUT"/areas/*.list; do echo "$(basename $f .list) $(wc -l < $f)"; done | sort -k2 -n > "$OUT/areas.txt"
