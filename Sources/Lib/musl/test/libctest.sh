#!/bin/bash
# libctest.sh <libc-test checkout> <out dir>: builds libc-test's functional
# tests (those that need neither dlopen, /bin, System V IPC, named
# semaphores nor robust mutexes) into one program, lt_run, whose driver
# (lt_run.c) forks for each test and reports its status.  Run on the
# board as *WimpTask lt_run <output> <scratch directory>.
set -e
LT=$1; OUT=$2; HERE=$(cd $(dirname $0) && pwd)
SPECS=${SPECS:-$HERE/../work/sdk/riscos64-musl.specs}; CCSDK=${CCSDK:--specs=$SPECS}
TESTS="argv basename clock_gettime dirname env fcntl fdopen fnmatch fscanf inet_pton
 mbc memstream pthread_cancel pthread_cancel-points pthread_cond pthread_mutex
 pthread_mutex_pi pthread_tsd qsort random search_hsearch search_insque search_lsearch
 search_tsearch sem_init setjmp snprintf socket sscanf sscanf_long stat strftime string
 string_memcpy string_memmem string_memset string_strchr string_strcspn string_strstr
 strptime strtod strtod_long strtod_simple strtof strtol strtold swprintf tgmath time
 tls_init tls_local_exec udiv ungetc utime"
mkdir -p $OUT/o
CC="aarch64-elf-gcc $CCSDK -O1 -w -D_GNU_SOURCE -I$LT/src/common"
objs=""
for c in print rand path setrlim vmfill memfill fdfill utf8 mtest; do
  [ -e $LT/src/common/$c.c ] || continue
  $CC -c -o $OUT/o/common_$c.o $LT/src/common/$c.c; objs="$objs $OUT/o/common_$c.o"
done
list=""; decl=""
for t in $TESTS; do
  id=$(echo $t | tr -- '-' '_')
  $CC -Dmain=lt_$id -c -o $OUT/o/$id.o $LT/src/functional/$t.c
  objs="$objs $OUT/o/$id.o"
  decl="$decl int lt_$id(int, char **);"
  list="$list { \"$t\", lt_$id },"
done
printf '%s\n#define LT_TESTS %s\n' "$decl" "$list" > $OUT/o/list.h
$CC -I$OUT/o -o $OUT/lt_run.elf $HERE/lt_run.c $objs -lm -lcrypt
aarch64-elf-strip -o $OUT/lt_run,e1f $OUT/lt_run.elf
echo built $(echo $TESTS | wc -w) tests
