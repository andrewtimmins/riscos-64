/* glibc's front door: fts (fts.h), the file hierarchy walk KDE
 * Frameworks (KIO, KCoreAddons) and Python's tools use (Doc.Plans.
 * DebianApps-Compat 3).  musl has none.  FTS and FTSENT are glibc's
 * published layout (4.4BSD's), which callers read directly; the 64 names
 * are the same functions (glibc_alias.s).
 *
 * Behaviour is fts(3)'s, with one simplification: the walk never changes
 * directory, as if FTS_NOCHDIR were always given, so fts_accpath is
 * fts_path for every entry (allowed: a caller must use fts_accpath, and
 * FTS_NOCHDIR is a caller's choice we may make for it).  Each entry's
 * path is its own, so it stays valid while the entry does.  Written
 * from the manual page; nothing of glibc's or BSD's code.  In libc.so
 * only (ldso/riscos64). */

#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct glibc_ftsent {
	struct glibc_ftsent *fts_cycle;
	struct glibc_ftsent *fts_parent;
	struct glibc_ftsent *fts_link;
	long fts_number;
	void *fts_pointer;
	char *fts_accpath;
	char *fts_path;
	int fts_errno;
	int fts_symfd;
	unsigned short fts_pathlen;
	unsigned short fts_namelen;
	ino_t fts_ino;
	dev_t fts_dev;
	nlink_t fts_nlink;
	short fts_level;
	unsigned short fts_info;
	unsigned short fts_flags;
	unsigned short fts_instr;
	struct stat *fts_statp;
	char fts_name[1];
} FTSENT;

typedef int (*fts_compar_t)(const FTSENT **, const FTSENT **);

typedef struct {
	FTSENT *fts_cur;
	FTSENT *fts_child;
	FTSENT **fts_array;
	dev_t fts_dev;
	char *fts_path;
	int fts_rfd;
	int fts_pathlen;
	int fts_nitems;
	fts_compar_t fts_compar;
	int fts_options;
} FTS;

#ifdef __aarch64__                  /* glibc's AArch64 layout (a host test may differ) */
_Static_assert(offsetof(FTSENT, fts_pathlen) == 64, "FTSENT layout");
_Static_assert(offsetof(FTSENT, fts_ino) == 72, "FTSENT layout");
_Static_assert(offsetof(FTSENT, fts_level) == 92, "FTSENT layout");
_Static_assert(offsetof(FTSENT, fts_statp) == 104, "FTSENT layout");
_Static_assert(offsetof(FTSENT, fts_name) == 112, "FTSENT layout");
_Static_assert(offsetof(FTS, fts_compar) == 56, "FTS layout");
_Static_assert(offsetof(FTS, fts_options) == 64, "FTS layout");
#endif

/* fts.h's values. */
#define FTS_COMFOLLOW 0x0001
#define FTS_LOGICAL   0x0002
#define FTS_NOCHDIR   0x0004
#define FTS_NOSTAT    0x0008
#define FTS_PHYSICAL  0x0010
#define FTS_SEEDOT    0x0020
#define FTS_XDEV      0x0040
#define FTS_WHITEOUT  0x0080
#define FTS_OPTIONMASK 0x00ff
#define FTS_NAMEONLY  0x0100
#define FTS_STOP      0x0200

#define FTS_ROOTPARENTLEVEL -1
#define FTS_ROOTLEVEL 0

#define FTS_D       1
#define FTS_DC      2
#define FTS_DEFAULT 3
#define FTS_DNR     4
#define FTS_DOT     5
#define FTS_DP      6
#define FTS_ERR     7
#define FTS_F       8
#define FTS_INIT    9
#define FTS_NS      10
#define FTS_NSOK    11
#define FTS_SL      12
#define FTS_SLNONE  13
#define FTS_W       14

#define FTS_DONTCHDIR 0x01
#define FTS_SYMFOLLOW 0x02

#define FTS_AGAIN    1
#define FTS_FOLLOW   2
#define FTS_NOINSTR  3
#define FTS_SKIP     4

/* Every entry carries a header linking it into its walk's list, so
 * fts_close frees whatever the caller has not walked past. */
struct ent {
	struct ent *next, *prev;
	FTSENT e;
};

struct walk {
	FTS fts;                    /* what the caller sees: first */
	struct ent all;             /* every live entry */
	FTSENT *rootparent;         /* the dummy above the roots */
	FTSENT *roots;              /* the roots not yet visited */
	int started;
	int built;                  /* fts_child holds the children of fts_cur */
};

#define ENT(p) ((struct ent *)((char *)(p) - offsetof(struct ent, e)))

static FTSENT *ent_new(struct walk *w, const char *name, size_t nlen, const char *dir)
{
	size_t dlen = dir ? strlen(dir) : 0;
	int slash = dir && dlen && dir[dlen - 1] != '/';
	size_t plen = dir ? dlen + slash + nlen : nlen;
	size_t head = (offsetof(struct ent, e) + offsetof(FTSENT, fts_name) + nlen + 1 + 15) & ~(size_t)15;
	struct ent *x;
	FTSENT *p;
	if (nlen > 0xffff || plen > 0xffff) {
		errno = ENAMETOOLONG;
		return 0;
	}
	x = calloc(1, head + sizeof(struct stat) + plen + 1);
	if (!x)
		return 0;
	p = &x->e;
	memcpy(p->fts_name, name, nlen);
	p->fts_name[nlen] = 0;
	p->fts_namelen = nlen;
	p->fts_statp = (struct stat *)((char *)x + head);
	p->fts_path = (char *)p->fts_statp + sizeof(struct stat);
	if (dir) {
		memcpy(p->fts_path, dir, dlen);
		if (slash)
			p->fts_path[dlen] = '/';
		memcpy(p->fts_path + dlen + slash, name, nlen);
	} else {
		memcpy(p->fts_path, name, nlen);
	}
	p->fts_path[plen] = 0;
	p->fts_pathlen = plen;
	p->fts_accpath = p->fts_path;
	p->fts_symfd = -1;
	p->fts_instr = FTS_NOINSTR;
	x->next = w->all.next;
	x->prev = &w->all;
	w->all.next->prev = x;
	w->all.next = x;
	return p;
}

static void ent_free(FTSENT *p)
{
	struct ent *x;
	if (!p)
		return;
	x = ENT(p);
	x->prev->next = x->next;
	x->next->prev = x->prev;
	free(x);
}

static void list_free(FTSENT *p)
{
	while (p) {
		FTSENT *n = p->fts_link;
		ent_free(p);
		p = n;
	}
}

/* Stat p and say what it is: follow says whether a link is followed. */
static unsigned short classify(struct walk *w, FTSENT *p, int follow)
{
	struct stat *st = p->fts_statp;
	p->fts_errno = 0;
	if (follow) {
		if (stat(p->fts_accpath, st) < 0) {
			int e = errno;
			if (lstat(p->fts_accpath, st) == 0) {
				errno = 0;
				return FTS_SLNONE;
			}
			p->fts_errno = e;
			memset(st, 0, sizeof *st);
			return FTS_NS;
		}
	} else if (lstat(p->fts_accpath, st) < 0) {
		p->fts_errno = errno;
		memset(st, 0, sizeof *st);
		return FTS_NS;
	}
	p->fts_ino = st->st_ino;
	p->fts_dev = st->st_dev;
	p->fts_nlink = st->st_nlink;
	if (S_ISDIR(st->st_mode)) {
		if (p->fts_name[0] == '.' && (!p->fts_name[1] || (p->fts_name[1] == '.' && !p->fts_name[2]))
		    && p->fts_level > FTS_ROOTLEVEL)
			return FTS_DOT;
		/* A directory that is one of its own ancestors is a cycle. */
		for (FTSENT *a = p->fts_parent; a && a->fts_level >= FTS_ROOTLEVEL; a = a->fts_parent) {
			if (a->fts_ino == p->fts_ino && a->fts_dev == p->fts_dev) {
				p->fts_cycle = a;
				return FTS_DC;
			}
		}
		return FTS_D;
	}
	(void)w;
	if (S_ISLNK(st->st_mode))
		return FTS_SL;
	if (S_ISREG(st->st_mode))
		return FTS_F;
	return FTS_DEFAULT;
}

static int cmp_trampoline_compar(const void *a, const void *b, void *f);

static FTSENT *sort_list(struct walk *w, FTSENT *head, int n)
{
	FTSENT **v;
	if (!w->fts.fts_compar || n < 2)
		return head;
	v = malloc(n * sizeof *v);
	if (!v)
		return head;            /* unsorted, as fts does when short of memory */
	for (int i = 0; head; head = head->fts_link)
		v[i++] = head;
	qsort_r(v, n, sizeof *v, cmp_trampoline_compar, (void *)w->fts.fts_compar);
	for (int i = 0; i < n - 1; i++)
		v[i]->fts_link = v[i + 1];
	v[n - 1]->fts_link = 0;
	head = v[0];
	free(v);
	return head;
}

static int cmp_trampoline_compar(const void *a, const void *b, void *f)
{
	return ((fts_compar_t)f)((const FTSENT **)a, (const FTSENT **)b);
}

/* The children of directory p, sorted; null with errno 0 for none, or
 * with p->fts_errno set when it cannot be read. */
static FTSENT *build(struct walk *w, FTSENT *p, int nameonly)
{
	DIR *d = opendir(p->fts_accpath);
	FTSENT *head = 0, *tail = 0;
	struct dirent *de;
	int n = 0, opts = w->fts.fts_options;
	if (!d) {
		p->fts_errno = errno;
		return 0;
	}
	while ((errno = 0, de = readdir(d))) {
		FTSENT *c;
		int dot = de->d_name[0] == '.' && (!de->d_name[1] || (de->d_name[1] == '.' && !de->d_name[2]));
		if (dot && !(opts & FTS_SEEDOT))
			continue;
		c = ent_new(w, de->d_name, strlen(de->d_name), p->fts_path);
		if (!c) {
			int e = errno;
			list_free(head);
			closedir(d);
			p->fts_errno = e;
			errno = e;
			return 0;
		}
		c->fts_parent = p;
		c->fts_level = p->fts_level + 1;
		if (nameonly) {
			c->fts_info = FTS_NSOK;
		} else if ((opts & FTS_NOSTAT) && de->d_type != DT_DIR && de->d_type != DT_UNKNOWN
		           && !(de->d_type == DT_LNK && (opts & FTS_LOGICAL))) {
			c->fts_info = FTS_NSOK;
		} else {
			c->fts_info = classify(w, c, opts & FTS_LOGICAL);
		}
		if (tail)
			tail->fts_link = c;
		else
			head = c;
		tail = c;
		n++;
	}
	if (errno)
		p->fts_errno = errno;
	closedir(d);
	errno = 0;
	return sort_list(w, head, n);
}

FTS *fts_open(char *const *argv, int options, fts_compar_t compar)
{
	struct walk *w;
	FTSENT *tail = 0;
	int n = 0;
	if (options & ~FTS_OPTIONMASK) {
		errno = EINVAL;
		return 0;
	}
	w = calloc(1, sizeof *w);
	if (!w)
		return 0;
	w->all.next = w->all.prev = &w->all;
	/* Neither LOGICAL nor PHYSICAL: PHYSICAL, as fts does. */
	if (!(options & (FTS_LOGICAL | FTS_PHYSICAL)))
		options |= FTS_PHYSICAL;
	if (options & FTS_LOGICAL)
		options &= ~FTS_PHYSICAL;
	w->fts.fts_options = options | FTS_NOCHDIR;
	w->fts.fts_compar = compar;
	w->fts.fts_rfd = -1;
	w->rootparent = ent_new(w, "", 0, 0);
	if (!w->rootparent)
		goto fail;
	w->rootparent->fts_level = FTS_ROOTPARENTLEVEL;
	for (; argv && *argv; argv++) {
		size_t len = strlen(*argv);
		FTSENT *p;
		if (len == 0) {
			errno = ENOENT;
			goto fail;
		}
		p = ent_new(w, *argv, len, 0);
		if (!p)
			goto fail;
		p->fts_parent = w->rootparent;
		p->fts_level = FTS_ROOTLEVEL;
		p->fts_info = classify(w, p, options & (FTS_LOGICAL | FTS_COMFOLLOW));
		if (tail)
			tail->fts_link = p;
		else
			w->roots = p;
		tail = p;
		n++;
	}
	w->roots = sort_list(w, w->roots, n);
	return &w->fts;
fail:
	{
		int e = errno;
		list_free(w->roots);
		ent_free(w->rootparent);
		free(w);
		errno = e;
	}
	return 0;
}

/* Leave p: its next sibling, or its parent in post-order, or the end. */
static FTSENT *next_after(struct walk *w, FTSENT *p)
{
	FTSENT *n = p->fts_link, *parent = p->fts_parent;
	ent_free(p);
	if (n) {
		if (n->fts_level == FTS_ROOTLEVEL)
			w->roots = n->fts_link;
		return n;
	}
	if (parent == w->rootparent || !parent)
		return 0;
	parent->fts_info = FTS_DP;
	parent->fts_instr = FTS_NOINSTR;
	return parent;
}

FTSENT *fts_read(FTS *sp)
{
	struct walk *w = (struct walk *)sp;
	FTSENT *p = sp->fts_cur, *c;
	int instr;
	if (!w || (sp->fts_options & FTS_STOP))
		return 0;
	if (!w->started) {
		w->started = 1;
		p = w->roots;
		if (!p)
			return 0;
		w->roots = p->fts_link;
		goto visit;
	}
	if (!p)
		return 0;
	instr = p->fts_instr;
	p->fts_instr = FTS_NOINSTR;
	if (instr == FTS_AGAIN) {
		p->fts_info = classify(w, p, (sp->fts_options & FTS_LOGICAL) ||
		                       (p->fts_level == FTS_ROOTLEVEL && (sp->fts_options & FTS_COMFOLLOW)));
		return p;
	}
	if (instr == FTS_FOLLOW && (p->fts_info == FTS_SL || p->fts_info == FTS_SLNONE)) {
		p->fts_info = classify(w, p, 1);
		if (p->fts_info == FTS_D)
			p->fts_flags |= FTS_SYMFOLLOW;
		return p;
	}
	if (p->fts_info == FTS_D) {
		if (instr == FTS_SKIP || ((sp->fts_options & FTS_XDEV) && p->fts_dev != sp->fts_dev)) {
			if (w->built) {
				list_free(sp->fts_child);
				sp->fts_child = 0;
				w->built = 0;
			}
			p->fts_info = FTS_DP;
			return p;
		}
		if (w->built == 1) {
			c = sp->fts_child;
			sp->fts_child = 0;
			w->built = 0;
		} else {
			if (w->built) {
				list_free(sp->fts_child);
				sp->fts_child = 0;
				w->built = 0;
			}
			c = build(w, p, 0);
		}
		if (c) {
			sp->fts_cur = c;
			return c;
		}
		p->fts_info = p->fts_errno ? FTS_DNR : FTS_DP;
		if (p->fts_errno)
			errno = p->fts_errno;
		return p;
	}
	if (w->built) {
		list_free(sp->fts_child);
		sp->fts_child = 0;
		w->built = 0;
	}
	p = next_after(w, p);
	if (!p) {
		sp->fts_cur = 0;
		errno = 0;
		return 0;
	}
	if (p->fts_info == FTS_DP) {
		sp->fts_cur = p;
		return p;
	}
visit:
	sp->fts_cur = p;
	if (p->fts_level == FTS_ROOTLEVEL)
		sp->fts_dev = p->fts_dev;
	return p;
}

FTSENT *fts_children(FTS *sp, int options)
{
	struct walk *w = (struct walk *)sp;
	FTSENT *p = sp->fts_cur;
	if (options & ~FTS_NAMEONLY) {
		errno = EINVAL;
		return 0;
	}
	errno = 0;
	if (sp->fts_options & FTS_STOP)
		return 0;
	if (!w->started)
		return w->roots;        /* before the first fts_read: the roots */
	if (!p || p->fts_info != FTS_D)
		return 0;
	if (w->built) {
		list_free(sp->fts_child);
		sp->fts_child = 0;
		w->built = 0;
	}
	sp->fts_child = build(w, p, options & FTS_NAMEONLY);
	/* 1: the children, stat'd, which fts_read descends into; 2: names
	 * only, which fts_read builds again.  Either way the walk owns them. */
	w->built = sp->fts_child ? ((options & FTS_NAMEONLY) ? 2 : 1) : 0;
	if (!sp->fts_child && p->fts_errno)
		errno = p->fts_errno;
	return sp->fts_child;
}

int fts_set(FTS *sp, FTSENT *p, int instr)
{
	(void)sp;
	if (instr != 0 && instr != FTS_AGAIN && instr != FTS_FOLLOW && instr != FTS_NOINSTR && instr != FTS_SKIP) {
		errno = EINVAL;
		return 1;
	}
	p->fts_instr = instr;
	return 0;
}

int fts_close(FTS *sp)
{
	struct walk *w = (struct walk *)sp;
	if (!w)
		return 0;
	while (w->all.next != &w->all) {
		struct ent *x = w->all.next;
		x->prev->next = x->next;
		x->next->prev = x->prev;
		free(x);
	}
	free(w);
	return 0;
}
