/* glibc's front door: argp (argp.h), the option parser aghermann, hannah,
 * yoshimi, Qt Creator, sysprof and others call (abicheck, 14/12/2026).
 * The structures are glibc's published layouts (struct argp, argp_option,
 * argp_child, argp_state); the keys, flags and help flags are the header's
 * values.  Parsing follows the manual ("Argp"): options before arguments
 * unless ARGP_IN_ORDER or POSIXLY_CORRECT, the parsers of a tree of argps
 * called parent first for ARGP_KEY_INIT and children first for the keys
 * that end a parse, --help, --usage and --version given unless asked not
 * to.  The help text is laid out as glibc's is (options from column 2,
 * their documentation from 29, lines to 79) but is not byte for byte the
 * same: nothing depends on its exact form.  Written from glibc's manual
 * and header; nothing of glibc's code.  In libc.so only (ldso/riscos64). */

#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- glibc's layouts and values (argp.h) ---------------------------------- */

struct g_argp_state;
struct g_argp;

struct g_argp_option {
	const char *name;
	int key;
	const char *arg;
	int flags;
	const char *doc;
	int group;
};
#define OPTION_ARG_OPTIONAL 0x1
#define OPTION_HIDDEN       0x2
#define OPTION_ALIAS        0x4
#define OPTION_DOC          0x8
#define OPTION_NO_USAGE     0x10

typedef int (*g_argp_parser_t)(int key, char *arg, struct g_argp_state *state);

struct g_argp_child {
	const struct g_argp *argp;
	int flags;
	const char *header;
	int group;
};

struct g_argp {
	const struct g_argp_option *options;
	g_argp_parser_t parser;
	const char *args_doc;
	const char *doc;
	const struct g_argp_child *children;
	char *(*help_filter)(int key, const char *text, void *input);
	const char *argp_domain;
};

struct g_argp_state {
	const struct g_argp *root_argp;
	int argc;
	char **argv;
	int next;
	unsigned flags;
	unsigned arg_num;
	int quoted;
	void *input;
	void **child_inputs;
	void *hook;
	char *name;
	FILE *err_stream;
	FILE *out_stream;
	void *pstate;
};

#define ARGP_ERR_UNKNOWN      E2BIG
#define ARGP_KEY_ARG          0
#define ARGP_KEY_ARGS         0x1000006
#define ARGP_KEY_END          0x1000001
#define ARGP_KEY_NO_ARGS      0x1000002
#define ARGP_KEY_INIT         0x1000003
#define ARGP_KEY_FINI         0x1000007
#define ARGP_KEY_SUCCESS      0x1000004
#define ARGP_KEY_ERROR        0x1000005
#define ARGP_KEY_HELP_PRE_DOC   0x2000001
#define ARGP_KEY_HELP_POST_DOC  0x2000002
#define ARGP_KEY_HELP_HEADER    0x2000003
#define ARGP_KEY_HELP_EXTRA     0x2000004
#define ARGP_KEY_HELP_DUP_ARGS_NOTE 0x2000005
#define ARGP_KEY_HELP_ARGS_DOC  0x2000006

#define ARGP_PARSE_ARGV0 0x01
#define ARGP_NO_ERRS     0x02
#define ARGP_NO_ARGS     0x04
#define ARGP_IN_ORDER    0x08
#define ARGP_NO_HELP     0x10
#define ARGP_NO_EXIT     0x20
#define ARGP_LONG_ONLY   0x40

#define ARGP_HELP_USAGE       0x01
#define ARGP_HELP_SHORT_USAGE 0x02
#define ARGP_HELP_SEE         0x04
#define ARGP_HELP_LONG        0x08
#define ARGP_HELP_PRE_DOC     0x10
#define ARGP_HELP_POST_DOC    0x20
#define ARGP_HELP_DOC         (ARGP_HELP_PRE_DOC | ARGP_HELP_POST_DOC)
#define ARGP_HELP_BUG_ADDR    0x40
#define ARGP_HELP_LONG_ONLY   0x80
#define ARGP_HELP_EXIT_ERR    0x100
#define ARGP_HELP_EXIT_OK     0x200
#define ARGP_HELP_STD_ERR     (ARGP_HELP_SEE | ARGP_HELP_EXIT_ERR)
#define ARGP_HELP_STD_USAGE   (ARGP_HELP_SHORT_USAGE | ARGP_HELP_SEE | ARGP_HELP_EXIT_ERR)
#define ARGP_HELP_STD_HELP    (ARGP_HELP_SHORT_USAGE | ARGP_HELP_LONG | ARGP_HELP_EXIT_OK | \
                               ARGP_HELP_DOC | ARGP_HELP_BUG_ADDR)

/* glibc's variables (bound at run time: glibc/dynamic.list), which a
 * program sets or defines itself.  EX_USAGE is 64. */
const char *argp_program_version;
void (*argp_program_version_hook)(FILE *, struct g_argp_state *);
const char *argp_program_bug_address;
int argp_err_exit_status = 64;

extern char *program_invocation_short_name;

void argp_state_help(const struct g_argp_state *state, FILE *stream, unsigned flags);

/* --- the default options (glibc's keys for them) --------------------------- */

#define KEY_USAGE   -3
#define KEY_PROGNAME -2
#define KEY_HANG    -4

static const struct g_argp_option default_options[] = {
	{ "help", '?', 0, 0, "Give this help list", -1 },
	{ "usage", KEY_USAGE, 0, 0, "Give a short usage message", 0 },
	{ "program-name", KEY_PROGNAME, "NAME", OPTION_HIDDEN, "Set the program name", 0 },
	{ "HANG", KEY_HANG, "SECS", OPTION_ARG_OPTIONAL | OPTION_HIDDEN,
	  "Hang for SECS seconds (default 3600)", 0 },
	{ 0, 0, 0, 0, 0, 0 }
};

static int default_parser(int key, char *arg, struct g_argp_state *state)
{
	switch (key) {
	case '?':
		argp_state_help(state, state->out_stream, ARGP_HELP_STD_HELP);
		return 0;
	case KEY_USAGE:
		argp_state_help(state, state->out_stream, ARGP_HELP_USAGE | ARGP_HELP_EXIT_OK);
		return 0;
	case KEY_PROGNAME: {
		char *s = strrchr(arg, '/');
		state->name = s ? s + 1 : arg;
		if ((state->flags & (ARGP_PARSE_ARGV0 | ARGP_NO_ERRS)) == ARGP_NO_ERRS)
			state->argv[0] = arg;
		return 0;
	}
	case KEY_HANG:
		return 0;
	}
	return ARGP_ERR_UNKNOWN;
}

static const struct g_argp default_argp = { default_options, default_parser, 0, 0, 0, 0, 0 };

static const struct g_argp_option version_options[] = {
	{ "version", 'V', 0, 0, "Print program version", -1 },
	{ 0, 0, 0, 0, 0, 0 }
};

static int version_parser(int key, char *arg, struct g_argp_state *state)
{
	(void)arg;
	if (key != 'V')
		return ARGP_ERR_UNKNOWN;
	if (argp_program_version_hook)
		argp_program_version_hook(state->out_stream, state);
	else if (argp_program_version)
		fprintf(state->out_stream, "%s\n", argp_program_version);
	else
		fprintf(state->err_stream, "%s: (PROGRAM ERROR) No version known!?\n", state->name);
	if (!(state->flags & ARGP_NO_EXIT))
		exit(0);
	return 0;
}

static const struct g_argp version_argp = { version_options, version_parser, 0, 0, 0, 0, 0 };

/* --- the tree of argps, flattened ------------------------------------------ */

struct group {
	const struct g_argp *argp;
	int parent;                 /* index, or -1 */
	int child_index;            /* which of the parent's children */
	int depth;
	const char *header;         /* the argp_child's header */
	void *input;
	void **child_inputs;
	int nchildren;
	void *hook;
	unsigned args;              /* arguments it has taken */
};

struct opt {
	const struct g_argp_option *o;  /* the entry as written */
	const struct g_argp_option *real; /* the non-alias it belongs to */
	int group;
	int key;                    /* what the parser is given */
};

struct parser {
	struct group *groups;
	int ngroups, cap;
	struct opt *opts;
	int nopts;
};

static int is_short(const struct g_argp_option *o)
{
	return !(o->flags & OPTION_DOC) && o->key > 0 && o->key <= 255 && isprint(o->key);
}

static int is_end(const struct g_argp_option *o)
{
	return !o->name && !o->key && !o->doc && !o->group;
}

static int add_group(struct parser *p, const struct g_argp *a, int parent, int child_index,
                     int depth, const char *header)
{
	int me;
	if (p->ngroups == p->cap) {
		int cap = p->cap ? p->cap * 2 : 8;
		struct group *g = realloc(p->groups, cap * sizeof *g);
		if (!g)
			return -1;
		p->groups = g;
		p->cap = cap;
	}
	me = p->ngroups++;
	memset(&p->groups[me], 0, sizeof p->groups[me]);
	p->groups[me].argp = a;
	p->groups[me].parent = parent;
	p->groups[me].child_index = child_index;
	p->groups[me].depth = depth;
	p->groups[me].header = header;
	if (a->children) {
		const struct g_argp_child *c;
		int n = 0, i;
		for (c = a->children; c->argp; c++)
			n++;
		p->groups[me].nchildren = n;
		if (n) {
			void **ci = calloc(n, sizeof(void *));
			if (!ci)
				return -1;
			p->groups[me].child_inputs = ci;
		}
		for (i = 0; i < n; i++)
			if (add_group(p, a->children[i].argp, me, i, depth + 1, a->children[i].header) < 0)
				return -1;
	}
	return 0;
}

static int build(struct parser *p, const struct g_argp *top, unsigned flags)
{
	int i, extra = 0;
	if (top && add_group(p, top, -1, 0, 0, 0) < 0)
		return -1;
	if (!(flags & ARGP_NO_HELP)) {
		if (add_group(p, &default_argp, -1, 0, 0, 0) < 0)
			return -1;
		if (argp_program_version || argp_program_version_hook)
			if (add_group(p, &version_argp, -1, 0, 0, 0) < 0)
				return -1;
	}
	for (i = 0; i < p->ngroups; i++) {
		const struct g_argp_option *o = p->groups[i].argp->options;
		for (; o && !is_end(o); o++)
			extra++;
	}
	p->opts = calloc(extra ? extra : 1, sizeof *p->opts);
	if (!p->opts)
		return -1;
	for (i = 0; i < p->ngroups; i++) {
		const struct g_argp_option *o = p->groups[i].argp->options, *real = 0;
		for (; o && !is_end(o); o++) {
			struct opt *e;
			if (!(o->flags & OPTION_ALIAS))
				real = o;
			if (o->flags & OPTION_DOC)
				continue;
			if (!real)
				real = o;
			e = &p->opts[p->nopts++];
			e->o = o;
			e->real = real;
			e->group = i;
			e->key = o->key ? o->key : real->key;
		}
	}
	return 0;
}

static void release(struct parser *p)
{
	int i;
	for (i = 0; i < p->ngroups; i++)
		free(p->groups[i].child_inputs);
	free(p->groups);
	free(p->opts);
}

static const char *opt_arg(const struct opt *e)
{
	return e->o->arg ? e->o->arg : e->real->arg;
}

static int opt_flags(const struct opt *e)
{
	return e->o->flags | (e->real->flags & OPTION_ARG_OPTIONAL);
}

/* One parser call, with the state as that group sees it. */
static int call(struct parser *p, struct g_argp_state *st, int g, int key, char *arg)
{
	struct group *gr = &p->groups[g];
	int err;
	if (!gr->argp->parser)
		return ARGP_ERR_UNKNOWN;
	st->input = gr->input;
	st->child_inputs = gr->child_inputs;
	st->hook = gr->hook;
	st->arg_num = gr->args;
	err = gr->argp->parser(key, arg, st);
	gr->hook = st->hook;
	return err;
}

/* Every group, in tree order (forward) or children first (backward), with a
 * key that ends the parse: an unknown key is no error. */
static int call_all(struct parser *p, struct g_argp_state *st, int key, int backward, int only_no_args)
{
	int i, err = 0;
	for (i = 0; i < p->ngroups; i++) {
		int g = backward ? p->ngroups - 1 - i : i;
		int e;
		if (only_no_args && p->groups[g].args)
			continue;
		e = call(p, st, g, key, 0);
		if (e && e != ARGP_ERR_UNKNOWN && !err) {
			err = e;
			if (key != ARGP_KEY_FINI && key != ARGP_KEY_ERROR)
				break;
		}
	}
	return err;
}

static int usage_error(struct g_argp_state *st, const char *fmt, ...)
{
	va_list ap;
	if (!(st->flags & ARGP_NO_ERRS)) {
		fprintf(st->err_stream, "%s: ", st->name);
		va_start(ap, fmt);
		vfprintf(st->err_stream, fmt, ap);
		va_end(ap);
		fputc('\n', st->err_stream);
		argp_state_help(st, st->err_stream, ARGP_HELP_STD_ERR);
	}
	return EINVAL;
}

static int give_option(struct parser *p, struct g_argp_state *st, const struct opt *e, char *arg)
{
	int err = call(p, st, e->group, e->key, arg);
	if (err == ARGP_ERR_UNKNOWN) {
		if (e->o->name)
			return usage_error(st, "unrecognized option '--%s'", e->o->name);
		return usage_error(st, "invalid option -- '%c'", e->key);
	}
	return err;
}

static const struct opt *find_long(struct parser *p, const char *name, size_t len, int *ambiguous)
{
	const struct opt *found = 0;
	int i;
	*ambiguous = 0;
	for (i = 0; i < p->nopts; i++) {
		const char *n = p->opts[i].o->name;
		if (!n || strncmp(n, name, len))
			continue;
		if (strlen(n) == len)
			return &p->opts[i];
		if (found && (found->group != p->opts[i].group || found->key != p->opts[i].key))
			*ambiguous = 1;
		else if (!found)
			found = &p->opts[i];
	}
	return *ambiguous ? 0 : found;
}

static const struct opt *find_short(struct parser *p, int c)
{
	int i;
	for (i = 0; i < p->nopts; i++)
		if (is_short(p->opts[i].o) && p->opts[i].o->key == c)
			return &p->opts[i];
	return 0;
}

/* How many argv entries an option starting argv[i] spans (1 or 2). */
static int span(struct parser *p, char **argv, int argc, int i, unsigned flags)
{
	const char *a = argv[i];
	int amb;
	if (a[1] == '-' || ((flags & ARGP_LONG_ONLY) && a[1] && a[2])) {
		const char *n = a + (a[1] == '-' ? 2 : 1);
		const char *eq = strchr(n, '=');
		const struct opt *e = find_long(p, n, eq ? (size_t)(eq - n) : strlen(n), &amb);
		if (e && !eq && opt_arg(e) && !(opt_flags(e) & OPTION_ARG_OPTIONAL) && i + 1 < argc)
			return 2;
		if (e || a[1] == '-')
			return 1;
	}
	for (a++; *a; a++) {
		const struct opt *e = find_short(p, (unsigned char)*a);
		if (e && opt_arg(e)) {
			if (a[1] || (opt_flags(e) & OPTION_ARG_OPTIONAL))
				return 1;
			return i + 1 < argc ? 2 : 1;
		}
	}
	return 1;
}

/* Options first, then the arguments, as GNU getopt arranges them; a "--"
 * goes before the arguments it was among, and what follows it stays last. */
static void permute(struct parser *p, struct g_argp_state *st)
{
	int argc = st->argc, i = st->next, o = st->next, k, n = 0;
	char **argv = st->argv, **rest = malloc((argc + 1) * sizeof *rest);
	if (!rest)
		return;
	while (i < argc) {
		char *a = argv[i];
		if (!strcmp(a, "--")) {
			argv[o++] = a;
			for (k = 0; k < n; k++)
				argv[o++] = rest[k];
			st->quoted = o - n;
			for (i++; i < argc; i++)
				argv[o++] = argv[i];
			free(rest);
			return;
		}
		if (a[0] == '-' && a[1]) {
			int s = span(p, argv, argc, i, st->flags);
			while (s--)
				argv[o++] = argv[i++];
		} else
			rest[n++] = argv[i++];
	}
	for (k = 0; k < n; k++)
		argv[o++] = rest[k];
	free(rest);
}

/* An argument: ARGP_KEY_ARG to each group, then ARGP_KEY_ARGS. */
static int give_arg(struct parser *p, struct g_argp_state *st, int *taken)
{
	int g, err = ARGP_ERR_UNKNOWN, at = st->next;
	*taken = 0;
	for (g = 0; g < p->ngroups && err == ARGP_ERR_UNKNOWN; g++) {
		st->next = at + 1;
		err = call(p, st, g, ARGP_KEY_ARG, st->argv[at]);
		if (err != ARGP_ERR_UNKNOWN) {
			p->groups[g].args++;
			*taken = 1;
			if (st->next <= at)     /* put back: taken all the same */
				st->next = at + 1;
		}
	}
	for (g = 0; g < p->ngroups && err == ARGP_ERR_UNKNOWN; g++) {
		st->next = at;
		err = call(p, st, g, ARGP_KEY_ARGS, 0);
		if (err != ARGP_ERR_UNKNOWN) {
			/* Not advanced: all of them were taken (the manual). */
			if (st->next == at)
				st->next = st->argc;
			p->groups[g].args += st->next - at;
			*taken = 1;
		}
	}
	if (err == ARGP_ERR_UNKNOWN)
		st->next = at;
	return err;
}

int argp_parse(const struct g_argp *argp, int argc, char **argv, unsigned flags, int *arg_index,
               void *input)
{
	struct parser p = { 0, 0, 0, 0, 0 };
	struct g_argp_state st;
	int err = 0, i, stopped = 0;

	memset(&st, 0, sizeof st);
	st.root_argp = argp;
	st.argc = argc;
	st.argv = argv;
	st.flags = flags;
	st.err_stream = stderr;
	st.out_stream = stdout;
	st.next = (flags & ARGP_PARSE_ARGV0) ? 0 : 1;
	st.pstate = &p;
	if (argv && argc > 0 && argv[0] && !(flags & ARGP_PARSE_ARGV0)) {
		char *s = strrchr(argv[0], '/');
		st.name = s ? s + 1 : argv[0];
	} else
		st.name = program_invocation_short_name;

	if (build(&p, argp, flags) < 0) {
		release(&p);
		return ENOMEM;
	}
	/* ARGP_KEY_INIT, parents first, each child's input its parent's choice. */
	for (i = 0; i < p.ngroups && !err; i++) {
		struct group *g = &p.groups[i];
		g->input = g->parent < 0 ? input : p.groups[g->parent].child_inputs[g->child_index];
		err = call(&p, &st, i, ARGP_KEY_INIT, 0);
		if (err == ARGP_ERR_UNKNOWN)
			err = 0;
	}
	if (!err && !(flags & ARGP_IN_ORDER) && !getenv("POSIXLY_CORRECT"))
		permute(&p, &st);

	while (!err && st.next < st.argc) {
		char *a = st.argv[st.next];
		if (st.quoted && st.next >= st.quoted)
			goto argument;
		if (!strcmp(a, "--")) {
			st.next++;
			if (!st.quoted)
				st.quoted = st.next;
			continue;
		}
		if (a[0] == '-' && a[1]) {
			int amb = 0;
			if (a[1] == '-' || ((flags & ARGP_LONG_ONLY) && a[2])) {
				char *n = a + (a[1] == '-' ? 2 : 1), *eq = strchr(n, '=');
				const struct opt *e = find_long(&p, n, eq ? (size_t)(eq - n) : strlen(n), &amb);
				if (e || a[1] == '-') {
					char *val = eq ? eq + 1 : 0;
					st.next++;
					if (amb) {
						err = usage_error(&st, "option '%s' is ambiguous", a);
						break;
					}
					if (!e) {
						err = usage_error(&st, "unrecognized option '%s'", a);
						break;
					}
					if (!opt_arg(e) && val) {
						err = usage_error(&st, "option '--%s' doesn't allow an argument", e->o->name);
						break;
					}
					if (opt_arg(e) && !val && !(opt_flags(e) & OPTION_ARG_OPTIONAL)) {
						if (st.next >= st.argc) {
							err = usage_error(&st, "option '--%s' requires an argument", e->o->name);
							break;
						}
						val = st.argv[st.next++];
					}
					err = give_option(&p, &st, e, val);
					continue;
				}
			}
			/* A cluster of short options. */
			st.next++;
			for (a++; *a && !err; a++) {
				const struct opt *e = find_short(&p, (unsigned char)*a);
				char *val = 0;
				if (!e) {
					err = usage_error(&st, "invalid option -- '%c'", *a);
					break;
				}
				if (opt_arg(e)) {
					if (a[1])
						val = a + 1;
					else if (!(opt_flags(e) & OPTION_ARG_OPTIONAL)) {
						if (st.next >= st.argc) {
							err = usage_error(&st, "option requires an argument -- '%c'", *a);
							break;
						}
						val = st.argv[st.next++];
					}
					err = give_option(&p, &st, e, val);
					break;
				}
				err = give_option(&p, &st, e, 0);
			}
			continue;
		}
	argument:
		{
			int taken;
			if (flags & ARGP_NO_ARGS) {
				stopped = 1;
				break;
			}
			err = give_arg(&p, &st, &taken);
			if (err == ARGP_ERR_UNKNOWN) {
				if (arg_index) {
					err = 0;
					stopped = 1;
					break;
				}
				err = usage_error(&st, "Too many arguments");
				break;
			}
		}
	}

	/* As glibc orders them: ARGP_KEY_NO_ARGS and ARGP_KEY_ERROR parents
	 * first, the rest children first; ARGP_KEY_END only when every argument
	 * was parsed; *arg_index set only on success. */
	if (!err && !stopped) {
		err = call_all(&p, &st, ARGP_KEY_NO_ARGS, 0, 1);
		if (!err)
			err = call_all(&p, &st, ARGP_KEY_END, 1, 0);
	}
	if (!err)
		err = call_all(&p, &st, ARGP_KEY_SUCCESS, 1, 0);
	else
		call_all(&p, &st, ARGP_KEY_ERROR, 0, 0);
	call_all(&p, &st, ARGP_KEY_FINI, 1, 0);
	if (arg_index && !err)
		*arg_index = st.next;
	release(&p);
	return err;
}

/* --- help ------------------------------------------------------------------ */

#define DOC_COL 29
#define RMARGIN 79

struct out {
	FILE *f;
	int col;
};

static void put(struct out *o, const char *s, size_t n)
{
	size_t i;
	for (i = 0; i < n; i++) {
		fputc(s[i], o->f);
		o->col = s[i] == '\n' ? 0 : o->col + 1;
	}
}

static void puts_(struct out *o, const char *s)
{
	put(o, s, strlen(s));
}

static void indent(struct out *o, int col)
{
	if (o->col > col)
		put(o, "\n", 1);
	while (o->col < col)
		put(o, " ", 1);
}

/* Words of text filled from column col to the right margin. */
static void fill(struct out *o, const char *t, int col)
{
	while (*t) {
		const char *w;
		size_t n;
		if (*t == '\n') {
			put(o, "\n", 1);
			t++;
			if (*t && *t != '\n')
				indent(o, col);
			continue;
		}
		if (*t == ' ') {
			t++;
			continue;
		}
		for (w = t; *w && *w != ' ' && *w != '\n'; w++)
			;
		n = w - t;
		if (o->col > col && o->col + 1 + (int)n > RMARGIN)
			put(o, "\n", 1);
		if (o->col < col)
			indent(o, col);
		else if (o->col > col)
			put(o, " ", 1);
		put(o, t, n);
		t = w;
	}
}

static const char *filtered(const struct g_argp *a, int key, const char *text, void *input, char **mine)
{
	*mine = 0;
	if (a->help_filter) {
		char *f = a->help_filter(key, text, input);
		if (f != text)
			*mine = f;
		return f;
	}
	return text;
}

static void doc_part(struct out *o, const struct g_argp *a, int post, void *input)
{
	const char *d = a->doc, *v;
	char *mine, *part = 0;
	const char *t;
	const struct g_argp_child *c;
	if (d) {
		v = strchr(d, '\v');
		if (post)
			part = v ? strdup(v + 1) : 0;
		else
			part = v ? strndup(d, v - d) : strdup(d);
	}
	t = filtered(a, post ? ARGP_KEY_HELP_POST_DOC : ARGP_KEY_HELP_PRE_DOC, part, input, &mine);
	if (t && *t) {
		if (o->col)
			put(o, "\n", 1);
		fill(o, t, 0);
		put(o, "\n", 1);
	}
	free(mine);
	free(part);
	if (post) {
		t = filtered(a, ARGP_KEY_HELP_EXTRA, 0, input, &mine);
		if (t && *t) {
			fill(o, t, 0);
			put(o, "\n", 1);
		}
		free(mine);
	}
	for (c = a->children; c && c->argp; c++)
		if (!post)
			doc_part(o, c->argp, post, 0);
}

static void usage_lines(struct out *o, const struct g_argp *a, const char *name)
{
	const char *ad = a ? a->args_doc : 0;
	char *mine = 0;
	int first = 1;
	if (a)
		ad = filtered(a, ARGP_KEY_HELP_ARGS_DOC, ad, 0, &mine);
	do {
		const char *nl = ad ? strchr(ad, '\n') : 0;
		puts_(o, first ? "Usage: " : "  or:  ");
		puts_(o, name);
		puts_(o, " [OPTION...]");
		if (ad && *ad) {
			put(o, " ", 1);
			put(o, ad, nl ? (size_t)(nl - ad) : strlen(ad));
		}
		put(o, "\n", 1);
		ad = nl ? nl + 1 : 0;
		first = 0;
	} while (ad);
	free(mine);
}

/* The full usage: every short option without an argument in one bracket,
 * then the rest one by one, filled to the margin. */
static void full_usage(struct out *o, struct parser *p, const char *name)
{
	char shorts[257];
	int i, n = 0;
	const struct g_argp *top = p->ngroups ? p->groups[0].argp : 0;
	const char *ad = top ? top->args_doc : 0;
	char buf[512];
	for (i = 0; i < p->nopts; i++) {
		const struct opt *e = &p->opts[i];
		if (is_short(e->o) && !opt_arg(e) && !(opt_flags(e) & (OPTION_HIDDEN | OPTION_NO_USAGE)) &&
		    n < 256)
			shorts[n++] = (char)e->o->key;
	}
	shorts[n] = 0;
	puts_(o, "Usage: ");
	puts_(o, name);
	if (n) {
		snprintf(buf, sizeof buf, "[-%s]", shorts);
		fill(o, buf, 7 + (int)strlen(name) + 1);
	}
	for (i = 0; i < p->nopts; i++) {
		const struct opt *e = &p->opts[i];
		const char *arg = opt_arg(e);
		int f = opt_flags(e);
		if (f & (OPTION_HIDDEN | OPTION_NO_USAGE))
			continue;
		if (is_short(e->o) && arg)
			snprintf(buf, sizeof buf, f & OPTION_ARG_OPTIONAL ? "[-%c[%s]]" : "[-%c %s]", e->o->key, arg);
		else if (e->o->name && arg)
			snprintf(buf, sizeof buf, f & OPTION_ARG_OPTIONAL ? "[--%s[=%s]]" : "[--%s=%s]",
			         e->o->name, arg);
		else if (e->o->name)
			snprintf(buf, sizeof buf, "[--%s]", e->o->name);
		else
			continue;
		fill(o, buf, 7 + (int)strlen(name) + 1);
	}
	if (ad && *ad) {
		const char *nl = strchr(ad, '\n');
		snprintf(buf, sizeof buf, "%.*s", nl ? (int)(nl - ad) : (int)strlen(ad), ad);
		fill(o, buf, 7 + (int)strlen(name) + 1);
	}
	put(o, "\n", 1);
}

/* One help entry: an option and its aliases, or a header. */
static void entry(struct out *o, const struct g_argp *a, const struct g_argp_option *opt, void *input)
{
	const struct g_argp_option *e;
	const char *arg = opt->arg;
	int optional = opt->flags & OPTION_ARG_OPTIONAL, any = 0;
	const char *doc;
	char *mine;

	if (!opt->name && !opt->key) {
		/* A header. */
		if (opt->doc) {
			doc = filtered(a, opt->key, opt->doc, input, &mine);
			if (doc && *doc) {
				if (o->col)
					put(o, "\n", 1);
				put(o, "\n", 1);
				indent(o, 1);
				fill(o, doc, 1);
				put(o, "\n", 1);
			}
			free(mine);
		}
		return;
	}
	/* Short names first, then long, over this entry and its aliases. */
	indent(o, 2);
	for (e = opt; e == opt || (e->flags & OPTION_ALIAS && !is_end(e)); e++) {
		if (e->flags & OPTION_HIDDEN || !is_short(e))
			continue;
		if (any)
			puts_(o, ", ");
		fprintf(o->f, "-%c", e->key);
		o->col += 2;
		if (arg && !opt->name) {
			if (optional)
				fprintf(o->f, "[%s]", arg), o->col += (int)strlen(arg) + 2;
			else
				fprintf(o->f, " %s", arg), o->col += (int)strlen(arg) + 1;
		}
		any = 1;
	}
	for (e = opt; e == opt || (e->flags & OPTION_ALIAS && !is_end(e)); e++) {
		if (e->flags & OPTION_HIDDEN || !e->name)
			continue;
		if (opt->flags & OPTION_DOC) {
			if (any)
				puts_(o, ", ");
			puts_(o, e->name);
		} else {
			if (any)
				puts_(o, ", ");
			else
				indent(o, 6);
			puts_(o, "--");
			puts_(o, e->name);
		}
		any = 1;
	}
	if (arg && opt->name && !(opt->flags & OPTION_DOC)) {
		if (optional)
			puts_(o, "[="), puts_(o, arg), puts_(o, "]");
		else
			puts_(o, "="), puts_(o, arg);
	}
	doc = filtered(a, opt->key, opt->doc, input, &mine);
	if (doc && *doc) {
		if (o->col >= DOC_COL)
			put(o, "\n", 1);
		indent(o, DOC_COL);
		fill(o, doc, DOC_COL);
	}
	put(o, "\n", 1);
	free(mine);
}

static void long_help(struct out *o, struct parser *p, int with_defaults)
{
	int g;
	for (g = 0; g < p->ngroups; g++) {
		const struct g_argp *a = p->groups[g].argp;
		const struct g_argp_option *opt;
		if (!with_defaults && (a == &default_argp || a == &version_argp))
			continue;
		if (p->groups[g].header && *p->groups[g].header) {
			if (o->col)
				put(o, "\n", 1);
			put(o, "\n", 1);
			indent(o, 1);
			fill(o, p->groups[g].header, 1);
			put(o, "\n", 1);
		}
		if (a == &default_argp && g > 0) {
			put(o, "\n", 1);
		}
		for (opt = a->options; opt && !is_end(opt); opt++) {
			if (opt->flags & (OPTION_HIDDEN | OPTION_ALIAS))
				continue;
			entry(o, a, opt, p->groups[g].input);
		}
	}
}

static void help(const struct g_argp *argp, const struct g_argp_state *state, FILE *stream,
                 unsigned flags, const char *name)
{
	struct parser p = { 0, 0, 0, 0, 0 };
	struct out o = { stream, 0 };
	int anything = 0;

	if (!stream)
		return;
	if (build(&p, argp, state ? state->flags : 0) == 0) {
		if (state) {
			/* The inputs the parse gave each group, for the filters. */
			struct parser *sp = state->pstate;
			int i;
			for (i = 0; sp && i < p.ngroups && i < sp->ngroups; i++)
				p.groups[i].input = sp->groups[i].input;
		}
		if (flags & ARGP_HELP_USAGE) {
			full_usage(&o, &p, name);
			anything = 1;
		}
		if (flags & ARGP_HELP_SHORT_USAGE) {
			usage_lines(&o, argp, name);
			anything = 1;
		}
		if (flags & ARGP_HELP_PRE_DOC && argp) {
			doc_part(&o, argp, 0, p.ngroups ? p.groups[0].input : 0);
			anything = 1;
		}
		if (flags & ARGP_HELP_SEE) {
			fprintf(stream, "Try '%s --help' or '%s --usage' for more information.\n", name, name);
			anything = 1;
		}
		if (flags & ARGP_HELP_LONG) {
			if (anything)
				put(&o, "\n", 1);
			long_help(&o, &p, 1);
			anything = 1;
		}
		if (flags & ARGP_HELP_POST_DOC && argp) {
			const char *v = argp->doc ? strchr(argp->doc, '\v') : 0;
			if (v && v[1])
				put(&o, "\n", 1);
			doc_part(&o, argp, 1, p.ngroups ? p.groups[0].input : 0);
		}
		if (flags & ARGP_HELP_BUG_ADDR && argp_program_bug_address) {
			if (anything)
				put(&o, "\n", 1);
			fprintf(stream, "Report bugs to %s.\n", argp_program_bug_address);
		}
	}
	release(&p);
	fflush(stream);
	if (!state || !(state->flags & ARGP_NO_EXIT)) {
		if (flags & ARGP_HELP_EXIT_ERR)
			exit(argp_err_exit_status);
		if (flags & ARGP_HELP_EXIT_OK)
			exit(0);
	}
}

void argp_help(const struct g_argp *argp, FILE *stream, unsigned flags, char *name)
{
	help(argp, 0, stream, flags, name ? name : program_invocation_short_name);
}

void argp_state_help(const struct g_argp_state *state, FILE *stream, unsigned flags)
{
	if (state && (state->flags & ARGP_NO_ERRS) && stream == state->err_stream)
		return;
	help(state ? state->root_argp : 0, state, stream, flags,
	     state && state->name ? state->name : program_invocation_short_name);
}

void argp_usage(const struct g_argp_state *state)
{
	argp_state_help(state, state ? state->err_stream : stderr, ARGP_HELP_STD_USAGE);
}

void argp_error(const struct g_argp_state *state, const char *fmt, ...)
{
	FILE *f = state ? state->err_stream : stderr;
	va_list ap;
	if (state && (state->flags & ARGP_NO_ERRS))
		return;
	if (!f)
		return;
	fprintf(f, "%s: ", state && state->name ? state->name : program_invocation_short_name);
	va_start(ap, fmt);
	vfprintf(f, fmt, ap);
	va_end(ap);
	fputc('\n', f);
	argp_state_help(state, f, ARGP_HELP_STD_ERR);
}

void argp_failure(const struct g_argp_state *state, int status, int errnum, const char *fmt, ...)
{
	FILE *f = state ? state->err_stream : stderr;
	va_list ap;
	if (!(state && (state->flags & ARGP_NO_ERRS)) && f) {
		fprintf(f, "%s", state && state->name ? state->name : program_invocation_short_name);
		if (fmt) {
			fputs(": ", f);
			va_start(ap, fmt);
			vfprintf(f, fmt, ap);
			va_end(ap);
		}
		if (errnum)
			fprintf(f, ": %s", strerror(errnum));
		fputc('\n', f);
	}
	if (status && (!state || !(state->flags & ARGP_NO_EXIT)))
		exit(status);
}
