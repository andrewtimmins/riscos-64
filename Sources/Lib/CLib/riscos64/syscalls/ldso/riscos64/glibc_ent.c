/* glibc's front door: the reentrant database walks (*ent_r), gshadow,
 * the reentrant random number generator, scandirat, the new mount API,
 * and a few spawn and I/O extensions, which KDE Frameworks, Pidgin's
 * libpurple, SANE (simple-scan), Qt and GLib import (Doc.Plans.
 * DebianApps-Compat 3, measured over the sweep 24/11/2026).  Each is
 * written from glibc's manual and headers; nothing of glibc's code.  In
 * libc.so only (ldso/riscos64). */

#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <netdb.h>
#include <pthread.h>
#include <pwd.h>
#include <spawn.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/uio.h>
#include <unistd.h>

/* --- copying into the caller's buffer ---------------------------------- */
struct room {
	char *p;
	size_t left;
};

static char *put_str(struct room *r, const char *s)
{
	size_t n;
	char *d;
	if (!s)
		return 0;
	n = strlen(s) + 1;
	if (n > r->left) {
		r->left = 0;
		r->p = 0;
		return 0;
	}
	d = r->p;
	memcpy(d, s, n);
	r->p += n;
	r->left -= n;
	return d;
}

/* A null-terminated vector of strings, pointers first (aligned). */
static char **put_vec(struct room *r, char *const *v)
{
	size_t n = 0, pad;
	char **d;
	if (!r->p)
		return 0;
	if (!v)
		v = (char *const[]){ 0 };
	while (v[n])
		n++;
	pad = (-(uintptr_t)r->p) & (sizeof(char *) - 1);
	if (pad + (n + 1) * sizeof(char *) > r->left) {
		r->p = 0;
		return 0;
	}
	r->p += pad;
	d = (char **)r->p;
	r->p += (n + 1) * sizeof(char *);
	r->left -= pad + (n + 1) * sizeof(char *);
	for (size_t i = 0; i < n; i++) {
		d[i] = put_str(r, v[i]);
		if (!r->p)
			return 0;
	}
	d[n] = 0;
	return d;
}

/* glibc's getpwent_r and kin share the stream of getpwent and kin; a
 * lock keeps two threads from copying out of one static record. */
static pthread_mutex_t ent_lock = PTHREAD_MUTEX_INITIALIZER;

static int copy_pw(const struct passwd *s, struct passwd *d, char *buf, size_t len)
{
	struct room r = { buf, len };
	d->pw_name = put_str(&r, s->pw_name);
	d->pw_passwd = put_str(&r, s->pw_passwd);
	d->pw_gecos = put_str(&r, s->pw_gecos);
	d->pw_dir = put_str(&r, s->pw_dir);
	d->pw_shell = put_str(&r, s->pw_shell);
	d->pw_uid = s->pw_uid;
	d->pw_gid = s->pw_gid;
	return r.p ? 0 : ERANGE;
}

static int copy_gr(const struct group *s, struct group *d, char *buf, size_t len)
{
	struct room r = { buf, len };
	d->gr_mem = put_vec(&r, s->gr_mem);
	d->gr_name = put_str(&r, s->gr_name);
	d->gr_passwd = put_str(&r, s->gr_passwd);
	d->gr_gid = s->gr_gid;
	return r.p ? 0 : ERANGE;
}

/* The walk's next record into the caller's; ENOENT at the end.  A record
 * too big for buf is ERANGE, and the next call gives it again (glibc's
 * promise), so it is held back here. */
#define ENT_R(name, type, next, copy)                                         \
	static type *name##_held;                                             \
	int name(type *res, char *buf, size_t len, type **out)                \
	{                                                                     \
		int e;                                                        \
		type *s;                                                      \
		pthread_mutex_lock(&ent_lock);                                \
		s = name##_held ? name##_held : next;                         \
		name##_held = 0;                                              \
		if (!s) {                                                     \
			*out = 0;                                             \
			pthread_mutex_unlock(&ent_lock);                      \
			return ENOENT;                                        \
		}                                                             \
		e = copy(s, res, buf, len);                                   \
		if (e)                                                        \
			name##_held = s;                                      \
		*out = e ? 0 : res;                                           \
		pthread_mutex_unlock(&ent_lock);                              \
		return e;                                                     \
	}

ENT_R(getpwent_r, struct passwd, getpwent(), copy_pw)
ENT_R(getgrent_r, struct group, getgrent(), copy_gr)

static int copy_proto(const struct protoent *s, struct protoent *d, char *buf, size_t len)
{
	struct room r = { buf, len };
	d->p_aliases = put_vec(&r, s->p_aliases);
	d->p_name = put_str(&r, s->p_name);
	d->p_proto = s->p_proto;
	return r.p ? 0 : ERANGE;
}

ENT_R(getprotoent_r, struct protoent, getprotoent(), copy_proto)

/* No hosts, networks or services databases are walked here (musl's
 * gethostent, getnetent and getservent give none; name lookups go
 * through getaddrinfo and getservbyname): the walks end at once. */
int gethostent_r(struct hostent *res, char *buf, size_t len, struct hostent **out, int *herr)
{
	(void)res; (void)buf; (void)len;
	*out = 0;
	if (herr) *herr = HOST_NOT_FOUND;
	return ENOENT;
}

int getnetent_r(struct netent *res, char *buf, size_t len, struct netent **out, int *herr)
{
	(void)res; (void)buf; (void)len;
	*out = 0;
	if (herr) *herr = HOST_NOT_FOUND;
	return ENOENT;
}

int getnetbyname_r(const char *name, struct netent *res, char *buf, size_t len,
                   struct netent **out, int *herr)
{
	(void)name;
	return getnetent_r(res, buf, len, out, herr);
}

int getnetbyaddr_r(uint32_t net, int type, struct netent *res, char *buf, size_t len,
                   struct netent **out, int *herr)
{
	(void)net; (void)type;
	return getnetent_r(res, buf, len, out, herr);
}

int getservent_r(struct servent *res, char *buf, size_t len, struct servent **out)
{
	(void)res; (void)buf; (void)len;
	*out = 0;
	return ENOENT;
}

/* /etc/ttys is a BSD file Linux never has: getttynam finds nothing. */
void *getttynam(const char *name)
{
	(void)name;
	return 0;
}

/* --- gshadow (gshadow.h): name:password:admins:members ------------------- */
struct sgrp {
	char *sg_namp;
	char *sg_passwd;
	char **sg_adm;
	char **sg_mem;
};

/* Split a comma list in place into a vector in the room. */
static char **split_list(struct room *r, char *s)
{
	size_t n = *s ? 1 : 0, pad;
	char **v;
	for (char *p = s; *p; p++)
		n += *p == ',';
	pad = (-(uintptr_t)r->p) & (sizeof(char *) - 1);
	if (!r->p || pad + (n + 1) * sizeof(char *) > r->left) {
		r->p = 0;
		return 0;
	}
	r->p += pad;
	v = (char **)r->p;
	r->p += (n + 1) * sizeof(char *);
	r->left -= pad + (n + 1) * sizeof(char *);
	for (size_t i = 0; i < n; i++) {
		v[i] = s;
		s = strchrnul(s, ',');
		if (*s)
			*s++ = 0;
	}
	v[n] = 0;
	return v;
}

/* line parsed into sg, its strings and vectors in buf: 0, ERANGE, or
 * EINVAL for a line that is not a record. */
static int parse_sg(const char *line, struct sgrp *sg, char *buf, size_t len)
{
	size_t n = strcspn(line, "\n");
	char *f[4], *s;
	struct room r;
	if (n + 1 > len)
		return ERANGE;
	memcpy(buf, line, n);
	buf[n] = 0;
	s = buf;
	for (int i = 0; i < 4; i++) {
		f[i] = s;
		s = strchrnul(s, ':');
		if (i < 3) {
			if (!*s)
				return EINVAL;
			*s++ = 0;
		}
	}
	r.p = buf + n + 1;
	r.left = len - n - 1;
	sg->sg_namp = f[0];
	sg->sg_passwd = f[1];
	sg->sg_adm = split_list(&r, f[2]);
	sg->sg_mem = split_list(&r, f[3]);
	return r.p ? 0 : ERANGE;
}

static int fgetsgent_into(FILE *fp, struct sgrp *sg, char *buf, size_t len)
{
	char line[1024];
	while (fgets(line, sizeof line, fp)) {
		int e;
		if (line[0] == '#' || line[0] == '\n')
			continue;
		e = parse_sg(line, sg, buf, len);
		if (e != EINVAL)
			return e;
	}
	return ENOENT;
}

int fgetsgent_r(FILE *fp, struct sgrp *sg, char *buf, size_t len, struct sgrp **out)
{
	int e = fgetsgent_into(fp, sg, buf, len);
	*out = e ? 0 : sg;
	return e;
}

struct sgrp *fgetsgent(FILE *fp)
{
	static struct sgrp sg;
	static char buf[2048];
	struct sgrp *out;
	int e = fgetsgent_r(fp, &sg, buf, sizeof buf, &out);
	if (e)
		errno = e == ENOENT ? errno : e;
	return out;
}

int getsgnam_r(const char *name, struct sgrp *sg, char *buf, size_t len, struct sgrp **out)
{
	FILE *fp = fopen("/etc/gshadow", "re");
	int e;
	*out = 0;
	if (!fp)
		return errno == EACCES ? EACCES : ENOENT;
	while (!(e = fgetsgent_into(fp, sg, buf, len)))
		if (!strcmp(sg->sg_namp, name)) {
			*out = sg;
			break;
		}
	fclose(fp);
	return *out ? 0 : e;
}

struct sgrp *getsgnam(const char *name)
{
	static struct sgrp sg;
	static char buf[2048];
	struct sgrp *out;
	int e = getsgnam_r(name, &sg, buf, sizeof buf, &out);
	if (e && e != ENOENT)
		errno = e;
	return out;
}

int putsgent(const struct sgrp *sg, FILE *fp)
{
	int bad = 0;
	if (!sg || !fp || !sg->sg_namp) {
		errno = EINVAL;
		return -1;
	}
	flockfile(fp);
	bad |= fprintf(fp, "%s:%s:", sg->sg_namp, sg->sg_passwd ? sg->sg_passwd : "") < 0;
	for (int i = 0; sg->sg_adm && sg->sg_adm[i]; i++)
		bad |= fprintf(fp, "%s%s", i ? "," : "", sg->sg_adm[i]) < 0;
	bad |= putc_unlocked(':', fp) == EOF;
	for (int i = 0; sg->sg_mem && sg->sg_mem[i]; i++)
		bad |= fprintf(fp, "%s%s", i ? "," : "", sg->sg_mem[i]) < 0;
	bad |= putc_unlocked('\n', fp) == EOF;
	funlockfile(fp);
	return bad ? -1 : 0;
}

/* --- random_r and kin (stdlib.h, struct random_data): the additive
 * feedback generator of random(3), on the caller's state, which a type
 * word precedes as initstate(3) describes. */
struct random_data {
	int32_t *fptr;
	int32_t *rptr;
	int32_t *state;
	int rand_type;
	int rand_deg;
	int rand_sep;
	int32_t *end_ptr;
};

_Static_assert(sizeof(struct random_data) == 48, "random_data layout");

#define MAX_TYPES 5
static const struct { int deg, sep; } rtypes[MAX_TYPES] = {
	{ 0, 0 }, { 7, 3 }, { 15, 1 }, { 31, 3 }, { 63, 1 }
};

int random_r(struct random_data *b, int32_t *result)
{
	int32_t *s;
	if (!b || !result) {
		errno = EINVAL;
		return -1;
	}
	s = b->state;
	if (b->rand_type == 0) {
		s[0] = ((uint32_t)s[0] * 1103515245u + 12345u) & 0x7fffffff;
		*result = s[0];
		return 0;
	}
	*b->fptr = (uint32_t)*b->fptr + (uint32_t)*b->rptr;
	*result = ((uint32_t)*b->fptr >> 1) & 0x7fffffff;
	if (++b->fptr >= b->end_ptr) {
		b->fptr = s;
		++b->rptr;
	} else if (++b->rptr >= b->end_ptr) {
		b->rptr = s;
	}
	return 0;
}

int srandom_r(unsigned int seed, struct random_data *b)
{
	int32_t *s, word, discard;
	if (!b || (unsigned)b->rand_type >= MAX_TYPES) {
		errno = EINVAL;
		return -1;
	}
	s = b->state;
	s[0] = seed ? (int32_t)seed : 1;
	if (b->rand_type == 0)
		return 0;
	word = s[0];
	for (int i = 1; i < b->rand_deg; i++) {
		/* 16807 * word mod (2^31 - 1), without overflow (Schrage). */
		long hi = word / 127773, lo = word % 127773;
		word = 16807 * lo - 2836 * hi;
		if (word < 0)
			word += 2147483647;
		s[i] = word;
	}
	b->fptr = &s[b->rand_sep];
	b->rptr = &s[0];
	for (int i = 0; i < 10 * b->rand_deg; i++)
		random_r(b, &discard);
	return 0;
}

/* The type word: the type, and for the others where rptr is. */
static void save_type(struct random_data *b)
{
	b->state[-1] = b->rand_type == 0 ? 0 : MAX_TYPES * (int32_t)(b->rptr - b->state) + b->rand_type;
}

int initstate_r(unsigned int seed, char *statebuf, size_t n, struct random_data *b)
{
	int type;
	int32_t *s;
	if (!b || !statebuf || n < 8) {
		errno = EINVAL;
		return -1;
	}
	type = n < 32 ? 0 : n < 64 ? 1 : n < 128 ? 2 : n < 256 ? 3 : 4;
	s = &((int32_t *)statebuf)[1];
	b->rand_type = type;
	b->rand_deg = rtypes[type].deg;
	b->rand_sep = rtypes[type].sep;
	b->state = s;
	b->end_ptr = &s[b->rand_deg];
	srandom_r(seed, b);
	save_type(b);
	return 0;
}

int setstate_r(char *statebuf, struct random_data *b)
{
	int32_t *s = &((int32_t *)statebuf)[1];
	int type, rear;
	if (!b || !statebuf) {
		errno = EINVAL;
		return -1;
	}
	if (b->state)
		save_type(b);
	type = s[-1] % MAX_TYPES;
	rear = s[-1] / MAX_TYPES;
	if (type < 0 || type >= MAX_TYPES) {
		errno = EINVAL;
		return -1;
	}
	b->rand_type = type;
	b->rand_deg = rtypes[type].deg;
	b->rand_sep = rtypes[type].sep;
	b->state = s;
	if (type) {
		b->rptr = &s[rear];
		b->fptr = &s[(rear + b->rand_sep) % b->rand_deg];
	}
	b->end_ptr = &s[b->rand_deg];
	return 0;
}

/* --- scandirat: scandir with the directory relative to dirfd. */
int scandirat(int dirfd, const char *path, struct dirent ***res,
              int (*sel)(const struct dirent *), int (*cmp)(const struct dirent **, const struct dirent **))
{
	int fd = openat(dirfd, path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	DIR *d;
	struct dirent *de, **names = 0, **tmp;
	size_t cnt = 0, len = 0;
	int old = errno;
	if (fd < 0)
		return -1;
	d = fdopendir(fd);
	if (!d) {
		close(fd);
		return -1;
	}
	while ((errno = 0), (de = readdir(d))) {
		if (sel && !sel(de))
			continue;
		if (cnt >= len) {
			len = 2 * len + 1;
			if (len > SIZE_MAX / sizeof *names)
				break;
			tmp = realloc(names, len * sizeof *names);
			if (!tmp)
				break;
			names = tmp;
		}
		names[cnt] = malloc(de->d_reclen);
		if (!names[cnt])
			break;
		memcpy(names[cnt++], de, de->d_reclen);
	}
	closedir(d);
	if (errno) {
		while (cnt-- > 0)
			free(names[cnt]);
		free(names);
		return -1;
	}
	errno = old;
	if (cmp)
		qsort(names, cnt, sizeof *names, (int (*)(const void *, const void *))cmp);
	*res = names;
	return cnt;
}

/* --- gettext's catalogue counter: libintl users (ki18n) read it to see
 * that catalogues changed; ours never change under a program. */
int _nl_msg_cat_cntr;

/* --- the new mount API (Linux 5.2, glibc 2.36): system calls the kernel
 * here does not have, so each fails with ENOSYS, as glibc's do on a
 * kernel without them; callers (libmount, KDE's Solid) fall back to
 * mount(2) and /proc/self/mountinfo. */
int fsopen(const char *fs, unsigned int flags)
{
	(void)fs; (void)flags;
	errno = ENOSYS;
	return -1;
}

int fsmount(int fd, unsigned int flags, unsigned int attr)
{
	(void)fd; (void)flags; (void)attr;
	errno = ENOSYS;
	return -1;
}

int move_mount(int fromfd, const char *from, int tofd, const char *to, unsigned int flags)
{
	(void)fromfd; (void)from; (void)tofd; (void)to; (void)flags;
	errno = ENOSYS;
	return -1;
}

int fsconfig(int fd, unsigned int cmd, const char *key, const void *value, int aux)
{
	(void)fd; (void)cmd; (void)key; (void)value; (void)aux;
	errno = ENOSYS;
	return -1;
}

int fspick(int dfd, const char *path, unsigned int flags)
{
	(void)dfd; (void)path; (void)flags;
	errno = ENOSYS;
	return -1;
}

int open_tree(int dfd, const char *path, unsigned int flags)
{
	(void)dfd; (void)path; (void)flags;
	errno = ENOSYS;
	return -1;
}

int mount_setattr(int dfd, const char *path, unsigned int flags, void *attr, size_t size)
{
	(void)dfd; (void)path; (void)flags; (void)attr; (void)size;
	errno = ENOSYS;
	return -1;
}

/* --- spawning (glibc 2.34, 2.39) --------------------------------------
 * pidfd_spawn, pidfd_spawnp: no process file descriptors here (as
 * pidfd_open): ENOSYS, returned as posix_spawn returns errors; GLib and
 * KDE fall back to posix_spawn. */
int pidfd_spawn(int *pidfd, const char *path, const posix_spawn_file_actions_t *fa,
                const posix_spawnattr_t *attr, char *const argv[], char *const envp[])
{
	(void)pidfd; (void)path; (void)fa; (void)attr; (void)argv; (void)envp;
	return ENOSYS;
}

int pidfd_spawnp(int *pidfd, const char *file, const posix_spawn_file_actions_t *fa,
                 const posix_spawnattr_t *attr, char *const argv[], char *const envp[])
{
	(void)pidfd; (void)file; (void)fa; (void)attr; (void)argv; (void)envp;
	return ENOSYS;
}

/* The control group a child starts in: there are none here.  The value
 * is taken; it would act only with POSIX_SPAWN_SETCGROUP, which
 * posix_spawnattr_setflags refuses (EINVAL), so a caller learns it is
 * not available where it asks for it. */
int posix_spawnattr_setcgroup_np(posix_spawnattr_t *attr, int cgroup)
{
	(void)attr; (void)cgroup;
	return 0;
}

int posix_spawnattr_getcgroup_np(const posix_spawnattr_t *attr, int *cgroup)
{
	(void)attr;
	*cgroup = -1;
	return 0;
}

/* Close every descriptor from 'from' up in the child: a close action for
 * each one open now (a descriptor opened between this call and the
 * spawn is not closed). */
int posix_spawn_file_actions_addclosefrom_np(posix_spawn_file_actions_t *fa, int from)
{
	struct rlimit rl;
	int max = 1024;
	if (from < 0)
		return EBADF;
	if (!getrlimit(RLIMIT_NOFILE, &rl) && rl.rlim_cur != RLIM_INFINITY)
		max = rl.rlim_cur > 4096 ? 4096 : (int)rl.rlim_cur;
	for (int fd = from; fd < max; fd++)
		if (fcntl(fd, F_GETFD) >= 0) {
			int e = posix_spawn_file_actions_addclose(fa, fd);
			if (e)
				return e;
		}
	return 0;
}
