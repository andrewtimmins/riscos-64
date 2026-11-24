// Copyright 2026 RISC OS Developments Ltd
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// glibc's front door (Doc.Plans.LinuxBinaries 2.2): names glibc exports
// that are another name of ours, each a branch to it, so every argument
// register and the stack arrive as they were.  In libc.so only (ldso/
// riscos64 is linked into libc.so and not libc.a): a static native
// program never sees them.  Names and their meanings are glibc's ABI;
// nothing of glibc's code.
//
// Not here, though glibc has them, because musl keeps an internal symbol
// of the same name (a second definition would not link): __clone and
// __wait (whose musl meanings differ), __libc_malloc, __libc_calloc,
// __libc_realloc, __libc_free, __lseek, __sigaction, __stpcpy, __stpncpy,
// __gmtime_r, __strftime_l, __dn_expand, __res_mkquery, __res_send,
// __pthread_key_create, __pthread_once, __pthread_mutex_lock, _trylock,
// _unlock, __pthread_rwlock_rdlock, _tryrdlock, _wrlock, _trywrlock,
// _unlock.

	.text
	.macro	alias	new, old
	.global	\new
	.type	\new, %function
	.p2align 2
\new:	b	\old
	.size	\new, . - \new
	.endm

// Large-file names: glibc keeps the 64 names beside the plain ones, which
// are the same calls on AArch64 (off_t is 64-bit).  musl 1.2.4 took them
// out of the dynamic table; the loader's own fallback (get_lfs64) finds
// most at relocation, but not through dlsym, and not for a strict reader.
	alias	fopen64, fopen
	alias	freopen64, freopen
	alias	open64, open
	alias	openat64, openat
	alias	creat64, creat
	alias	lseek64, lseek
	alias	stat64, stat
	alias	lstat64, lstat
	alias	fstat64, fstat
	alias	fstatat64, fstatat
	alias	fcntl64, fcntl
	alias	fallocate64, fallocate
	alias	posix_fallocate64, posix_fallocate
	alias	posix_fadvise64, posix_fadvise
	alias	pread64, pread
	alias	pwrite64, pwrite
	alias	preadv64, preadv
	alias	pwritev64, pwritev
	alias	preadv64v2, preadv2
	alias	pwritev64v2, pwritev2
	alias	mmap64, mmap
	alias	ftruncate64, ftruncate
	alias	truncate64, truncate
	alias	getrlimit64, getrlimit
	alias	setrlimit64, setrlimit
	alias	prlimit64, prlimit
	alias	readdir64, readdir
	alias	readdir64_r, readdir_r
	alias	scandir64, scandir
	alias	alphasort64, alphasort
	alias	versionsort64, versionsort
	alias	glob64, glob
	alias	globfree64, globfree
	alias	ftw64, ftw
	alias	nftw64, nftw
	alias	fgetpos64, fgetpos
	alias	fsetpos64, fsetpos
	alias	fseeko64, fseeko
	alias	ftello64, ftello
	alias	tmpfile64, tmpfile
	alias	mkstemp64, mkstemp
	alias	mkostemp64, mkostemp
	alias	mkstemps64, mkstemps
	alias	mkostemps64, mkostemps
	alias	statfs64, statfs
	alias	fstatfs64, fstatfs
	alias	statvfs64, statvfs
	alias	fstatvfs64, fstatvfs
	alias	lockf64, lockf
	alias	sendfile64, sendfile
	alias	getdents64, getdents
	alias	aio_read64, aio_read
	alias	aio_write64, aio_write
	alias	aio_error64, aio_error
	alias	aio_return64, aio_return
	alias	aio_cancel64, aio_cancel
	alias	aio_fsync64, aio_fsync
	alias	aio_suspend64, aio_suspend
	alias	lio_listio64, lio_listio
	alias	__xstat64, __xstat
	alias	__lxstat64, __lxstat
	alias	__fxstat64, __fxstat
	alias	__fxstatat64, __fxstatat
	alias	__open64, open
	alias	__open, open
	alias	__pread64, pread
	alias	__pwrite64, pwrite

// glibc's internal names that programs and libraries built on it import:
// the same calls under a second name.
	alias	__close, close
	alias	__read, read
	alias	__write, write
	alias	__connect, connect
	alias	__send, send
	alias	__fcntl, fcntl
	alias	__poll, poll
	alias	__pipe, pipe
	alias	__dup2, dup2
	alias	__select, select
	alias	__nanosleep, nanosleep
	alias	__waitpid, waitpid
	alias	__fork, fork
	alias	__vfork, vfork
	alias	__getpid, getpid
	alias	__getpgid, getpgid
	alias	__setpgid, setpgid
	alias	__sbrk, sbrk
	alias	__gettimeofday, gettimeofday
	alias	__sigsuspend, sigsuspend
	alias	__sigaddset, sigaddset
	alias	__sigdelset, sigdelset
	alias	__sigismember, sigismember
	alias	__statfs, statfs
	alias	__sysconf, sysconf
	alias	__getpagesize, getpagesize
	alias	__strdup, strdup
	alias	__strndup, strndup
	alias	__mempcpy, mempcpy
	alias	__strtok_r, strtok_r
	alias	__strcasecmp, strcasecmp
	alias	__strcasestr, strcasestr
	alias	__strverscmp, strverscmp
	alias	__bzero, bzero
	alias	__ffs, ffs
	alias	__mbrlen, mbrlen
	alias	__mbrtowc, mbrtowc
	alias	__iswctype, iswctype
	alias	__towctrans, towctrans
	alias	__wcscasecmp_l, wcscasecmp_l
	alias	__wcsncasecmp_l, wcsncasecmp_l
	alias	__strfmon_l, strfmon_l
	alias	__vsnprintf, vsnprintf
	alias	__vfscanf, vfscanf
	alias	__vsscanf, vsscanf
	alias	__asprintf, asprintf
	alias	__memcmpeq, memcmp
	alias	__libc_memalign, memalign
	alias	__libc_valloc, valloc
	alias	cfree, free
	alias	__sched_cpufree, free
	alias	__sched_getparam, sched_getparam
	alias	__sched_setscheduler, sched_setscheduler
	alias	__sched_getscheduler, sched_getscheduler
	alias	__sched_yield, sched_yield
	alias	__sched_get_priority_max, sched_get_priority_max
	alias	__sched_get_priority_min, sched_get_priority_min
	alias	__pthread_mutex_init, pthread_mutex_init
	alias	__pthread_mutex_destroy, pthread_mutex_destroy
	alias	__pthread_mutexattr_init, pthread_mutexattr_init
	alias	__pthread_mutexattr_destroy, pthread_mutexattr_destroy
	alias	__pthread_mutexattr_settype, pthread_mutexattr_settype
	alias	__pthread_getspecific, pthread_getspecific
	alias	__pthread_setspecific, pthread_setspecific
	alias	__pthread_rwlock_init, pthread_rwlock_init
	alias	__pthread_rwlock_destroy, pthread_rwlock_destroy
	alias	pthread_yield, sched_yield
	alias	gsignal, raise
	alias	ssignal, signal
	alias	sysv_signal, __sysv_signal
	alias	gamma, lgamma
	alias	gammaf, lgammaf
	alias	gammal, lgammal
	alias	timelocal, mktime
	alias	strtoq, strtoll
	alias	strtouq, strtoull
	alias	wcstoq, wcstoll
	alias	wcstouq, wcstoull
	alias	__xpg_sigpause, sigpause
	alias	_tolower, tolower
	alias	_toupper, toupper
	alias	__res_init, res_init
	alias	__res_query, res_query
	alias	__res_search, res_search
	alias	__res_querydomain, res_querydomain
	alias	__dn_comp, dn_comp
	alias	__dn_skipname, dn_skipname

// Calls that take a locale, or glibc's grouping flag, as their last
// argument, which ours do not need: the plain call, the extra register
// unread.
	alias	strtol_l, strtol
	alias	strtoul_l, strtoul
	alias	strtoll_l, strtoll
	alias	strtoull_l, strtoull
	alias	__strtol_l, strtol
	alias	__strtoul_l, strtoul
	alias	__strtoll_l, strtoll
	alias	__strtoull_l, strtoull
	alias	wcstol_l, wcstol
	alias	wcstoul_l, wcstoul
	alias	wcstoll_l, wcstoll
	alias	wcstoull_l, wcstoull
	alias	__wcstol_l, wcstol
	alias	__wcstoul_l, wcstoul
	alias	__wcstoll_l, wcstoll
	alias	__wcstoull_l, wcstoull
	alias	wcstod_l, wcstod
	alias	wcstof_l, wcstof
	alias	wcstold_l, wcstold
	alias	__wcstod_l, wcstod
	alias	__wcstof_l, wcstof
	alias	__wcstold_l, wcstold
	alias	__strtod_internal, strtod
	alias	__strtof_internal, strtof
	alias	__strtold_internal, strtold
	alias	__wcstod_internal, wcstod
	alias	__wcstof_internal, wcstof
	alias	__wcstold_internal, wcstold
	alias	__wcstol_internal, wcstol
	alias	__wcstoul_internal, wcstoul
	alias	__wcstoll_internal, wcstoll
	alias	__wcstoull_internal, wcstoull
	alias	strptime_l, strptime
	alias	__toascii_l, toascii
	alias	__isascii_l, isascii
	alias	__register_atfork, pthread_atfork
	alias	__longjmp_chk, siglongjmp
	alias	__cxa_at_quick_exit, at_quick_exit

// dlvsym: dlsym, the version not looked at (one provider per name), with
// the caller's address for RTLD_NEXT as musl's own dlsym gives it.
	.global	dlvsym
	.type	dlvsym, %function
	.p2align 2
dlvsym:	mov	x2, x30
	b	__dlsym
	.size	dlvsym, . - dlvsym

// fts (glibc_fts.c): FTSENT64 is FTSENT on AArch64 (struct stat64 is
// struct stat), so the 64 names are the same functions.
	alias	fts64_open, fts_open
	alias	fts64_read, fts_read
	alias	fts64_children, fts_children
	alias	fts64_set, fts_set
	alias	fts64_close, fts_close
	alias	scandirat64, scandirat
