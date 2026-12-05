/* bind.c -- cabby bind: a C library's headers, as Cabby declarations.
 *
 *     cabby bind [options] HEADER... [-- clang's flags]
 *
 * clang reads the headers (clang -Xclang -ast-dump=json: every declaration
 * it saw, as JSON), and what's declared in them is written out as Cabby
 * says it: each struct and union, laid out as C lays it out (a struct
 * inside one with no name of its own is named for where it is:
 * wlr_output_events); each C function a pointer to which is kept or passed
 * as a callback; each enum's names as constants; and each function the
 * library has as an extern. What they need from other headers comes too
 * (a struct inside one of theirs), and nothing else from them.
 *
 *     -o FILE           write it there (FILE.hby), not to stdout
 *     --library NAME    and the extern library line: "wlroots-0.19"
 *     --pkg NAME        pkg-config's flags for NAME, and its library
 *     --from TEXT       also what's declared in files whose path has TEXT
 *     --check FILE.c    a C file that checks each place and size written:
 *                       compiled with the same flags, it fails if any is
 *                       wrong
 *
 * A struct holding C's bitfields has them as the bytes they're in
 * (unsigned char BitsN[k]); a function that takes or gives a struct
 * itself (not its address), or anything else Cabby can't give C, is left
 * out, with a line saying so. */

#include "arena.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* ---- JSON, as clang writes it ---- */

typedef struct J J;
struct J {
	char kind;   /* 'o' object, 'a' array, 's' string, 'n' number, 't' true, 'f' false, 'z' null */
	int n;
	const char **keys;
	J **vals;
	const char *s;
};

typedef struct {
	const char *p, *end;
	Arena *A;
	bool bad;
} JP;

static void j_space(JP *P)
{
	while (P->p < P->end && (*P->p == ' ' || *P->p == '\n' || *P->p == '\r' || *P->p == '\t'))
		P->p++;
}

static const char *j_string(JP *P)
{
	P->p++;   /* (the opening quote) */
	const char *start = P->p;
	bool plain = true;
	while (P->p < P->end && *P->p != '"') {
		if (*P->p == '\\') {
			plain = false;
			P->p++;
		}
		P->p++;
	}
	size_t len = (size_t)(P->p - start);
	P->p++;
	if (plain) {
		char *s = arena_alloc(P->A, len + 1);
		memcpy(s, start, len);
		s[len] = 0;
		return s;
	}
	char *s = arena_alloc(P->A, len + 1), *o = s;
	for (const char *q = start; q < start + len; q++) {
		if (*q != '\\') {
			*o++ = *q;
			continue;
		}
		q++;
		switch (*q) {
		case 'n': *o++ = '\n'; break;
		case 't': *o++ = '\t'; break;
		case 'u': *o++ = '?'; q += 4; break;
		default: *o++ = *q; break;
		}
	}
	*o = 0;
	return s;
}

static J *j_value(JP *P)
{
	j_space(P);
	if (P->p >= P->end) {
		P->bad = true;
		return NULL;
	}
	J *v = arena_alloc(P->A, sizeof *v);
	memset(v, 0, sizeof *v);
	char c = *P->p;
	if (c == '{' || c == '[') {
		bool obj = c == '{';
		v->kind = obj ? 'o' : 'a';
		P->p++;
		int cap = 0;
		for (;;) {
			j_space(P);
			if (P->p < P->end && *P->p == (obj ? '}' : ']')) {
				P->p++;
				break;
			}
			const char *key = NULL;
			if (obj) {
				if (P->p >= P->end || *P->p != '"') {
					P->bad = true;
					return v;
				}
				key = j_string(P);
				j_space(P);
				if (P->p < P->end && *P->p == ':')
					P->p++;
			}
			J *x = j_value(P);
			if (P->bad)
				return v;
			if (v->n == cap) {
				int nc = cap ? cap * 2 : 8;
				const char **nk = obj ? arena_alloc(P->A, sizeof *nk * (size_t)nc) : NULL;
				J **nv = arena_alloc(P->A, sizeof *nv * (size_t)nc);
				if (cap) {
					if (obj)
						memcpy(nk, v->keys, sizeof *nk * (size_t)cap);
					memcpy(nv, v->vals, sizeof *nv * (size_t)cap);
				}
				v->keys = nk, v->vals = nv, cap = nc;
			}
			if (obj)
				v->keys[v->n] = key;
			v->vals[v->n++] = x;
			j_space(P);
			if (P->p < P->end && *P->p == ',')
				P->p++;
		}
		return v;
	}
	if (c == '"') {
		v->kind = 's';
		v->s = j_string(P);
		return v;
	}
	const char *start = P->p;
	while (P->p < P->end && !strchr(",}] \n\r\t", *P->p))
		P->p++;
	size_t len = (size_t)(P->p - start);
	char *s = arena_alloc(P->A, len + 1);
	memcpy(s, start, len);
	s[len] = 0;
	v->s = s;
	v->kind = s[0] == 't' ? 't' : s[0] == 'f' ? 'f' : s[0] == 'n' ? 'z' : 'n';
	return v;
}

static J *jget(const J *o, const char *key)
{
	if (!o || o->kind != 'o')
		return NULL;
	for (int i = 0; i < o->n; i++)
		if (strcmp(o->keys[i], key) == 0)
			return o->vals[i];
	return NULL;
}

static const char *jstr(const J *o, const char *key)
{
	J *v = jget(o, key);
	return v && (v->kind == 's' || v->kind == 'n') ? v->s : NULL;
}

/* ---- where each declaration is: clang writes a file only when it
 * changes from the last one written, so they're followed in order ---- */

static const char *cur_file = "";

static void follow(const J *v)
{
	if (!v)
		return;
	if (v->kind == 'o') {
		for (int i = 0; i < v->n; i++) {
			if (strcmp(v->keys[i], "includedFrom") == 0)
				continue;   /* (the file that included it: not where it is) */
			if (strcmp(v->keys[i], "file") == 0 && v->vals[i]->kind == 's')
				cur_file = v->vals[i]->s;
			else
				follow(v->vals[i]);
		}
	} else if (v->kind == 'a') {
		for (int i = 0; i < v->n; i++)
			follow(v->vals[i]);
	}
}

/* the file a declaration is in (its "loc": where it was expanded, for one
 * made by a macro), then the rest of it followed */
static const char *decl_file(const J *d)
{
	const char *f = cur_file;
	for (int i = 0; i < d->n; i++) {
		if (strcmp(d->keys[i], "loc") == 0) {
			const J *loc = d->vals[i];
			J *ex = jget(loc, "expansionLoc");
			follow(ex ? jget(loc, "spellingLoc") : loc);
			if (ex)
				follow(ex);
			f = cur_file;
		} else {
			follow(d->vals[i]);
		}
	}
	return f;
}

/* ---- what's declared ---- */

typedef struct Rec Rec;
typedef struct Field {
	const char *name;      /* C's (NULL: an anonymous member) */
	const char *type;      /* C's, as clang writes it */
	int bits;              /* a bitfield's width, or -1 */
	Rec *anon;             /* a struct or union of its own, declared just before it */
} Field;

struct Rec {
	const char *tag;       /* C's tag, or NULL */
	const char *name;      /* Cabby's name for it */
	bool is_union;
	bool by_typedef;       /* (C names it only by a typedef: no tag of its own) */
	bool complete;
	bool from_wanted;
	bool used;
	int state;             /* (written: 0 not yet, 1 being, 2 done) */
	Field *fields;
	int nfields;
	J *decl;
	/* its layout, as C has it */
	uint64_t size, align;
	uint64_t *offs;        /* each field's byte (bitfields: the first byte of their run) */
	bool laid;
};

typedef struct {
	const char *name;
	const char *type;      /* what it names, as clang writes it */
	Rec *anon;             /* typedef struct { ... } name */
	bool from_wanted;
} Tdef;

typedef struct {
	const char *name;
	int64_t value;
	bool from_wanted;
} Konst;

typedef struct {
	const char *name;
	J *decl;
} Fn;

typedef struct {
	const char *name;
	char *sig;             /* "void address, address" */
	bool written;
} Cb;

static Arena BA;
static Rec **recs;
static int nrecs, cap_recs;
static Tdef *tdefs;
static int ntdefs, cap_tdefs;
static Konst *konsts;
static int nkonsts, cap_konsts;
static Fn *fns;
static int nfns, cap_fns;
static Cb *cbs;
static int ncbs, cap_cbs;

#define GROW(arr, n, cap) do { if ((n) == (cap)) { (cap) = (cap) ? (cap) * 2 : 64; \
	(arr) = realloc((arr), sizeof *(arr) * (size_t)(cap)); } } while (0)

static const char **froms;
static int nfroms;

static bool wanted_file(const char *f)
{
	for (int i = 0; i < nfroms; i++)
		if (strstr(f, froms[i]))
			return true;
	return false;
}

static Rec *find_rec(const char *tag, bool is_union)
{
	for (int i = 0; i < nrecs; i++)
		if (recs[i]->tag && strcmp(recs[i]->tag, tag) == 0 && recs[i]->is_union == is_union)
			return recs[i];
	return NULL;
}

static Tdef *find_tdef(const char *name)
{
	for (int i = 0; i < ntdefs; i++)
		if (strcmp(tdefs[i].name, name) == 0)
			return &tdefs[i];
	return NULL;
}

static const char *quiet(const char *n);
static const char *cabby_name(const char *tag);

static char *dupf(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	char buf[2048];
	vsnprintf(buf, sizeof buf, fmt, ap);
	va_end(ap);
	size_t n = strlen(buf);
	char *s = arena_alloc(&BA, n + 1);
	memcpy(s, buf, n + 1);
	return s;
}

/* a record's declaration: its fields, a struct or union with no name of
 * its own declared just before the field that is one */
static Rec *read_record(J *d, const char *outer, bool wanted)
{
	Rec *r = arena_alloc(&BA, sizeof *r);
	memset(r, 0, sizeof *r);
	const char *tag = jstr(d, "name");
	r->tag = tag && *tag ? tag : NULL;
	r->name = r->tag ? cabby_name(r->tag) : NULL;
	r->is_union = jstr(d, "tagUsed") && strcmp(jstr(d, "tagUsed"), "union") == 0;
	r->complete = jget(d, "completeDefinition") != NULL;
	r->from_wanted = wanted;
	r->decl = d;
	J *in = jget(d, "inner");
	Rec *last_anon = NULL;
	int cap = 0;
	for (int i = 0; in && i < in->n; i++) {
		J *x = in->vals[i];
		const char *k = jstr(x, "kind");
		if (!k)
			continue;
		if (strcmp(k, "RecordDecl") == 0) {
			last_anon = read_record(x, NULL, wanted);
			if (last_anon->tag) {
				/* (a struct with a name of its own, declared inside: C's is
				 * the same as one declared outside) */
				GROW(recs, nrecs, cap_recs);
				recs[nrecs++] = last_anon;
				last_anon = NULL;
			}
			continue;
		}
		if (strcmp(k, "FieldDecl") != 0)
			continue;
		if (r->nfields == cap) {
			cap = cap ? cap * 2 : 8;
			Field *nf = arena_alloc(&BA, sizeof *nf * (size_t)cap);
			if (r->nfields)
				memcpy(nf, r->fields, sizeof *nf * (size_t)r->nfields);
			r->fields = nf;
		}
		Field *f = &r->fields[r->nfields++];
		memset(f, 0, sizeof *f);
		const char *fname = jstr(x, "name");
		f->name = fname && *fname ? fname : NULL;
		f->type = jstr(jget(x, "type"), "qualType");
		f->bits = -1;
		if (jget(x, "isBitfield")) {
			J *w = jget(x, "inner");
			const char *v = w && w->n ? jstr(w->vals[0], "value") : NULL;
			f->bits = v ? atoi(v) : 0;
		}
		if (f->type && (strstr(f->type, "(unnamed ") || strstr(f->type, "(anonymous ")) && last_anon) {
			f->anon = last_anon;
			if (!last_anon->name) {
				const char *base = outer ? outer : "anon";
				last_anon->name = dupf("%s_%s", base, f->name ? quiet(f->name) : "part");
			}
		}
	}
	(void)outer;
	return r;
}

/* a C name written in capitals (WLR_PRIVATE) in lower case, for building Cabby names from it */
static const char *quiet(const char *n)
{
	for (const char *p = n; *p; p++)
		if (islower((unsigned char)*p))
			return n;
	char *o = dupf("%s", n);
	for (char *p = o; *p; p++)
		*p = (char)tolower((unsigned char)*p);
	return o;
}

/* a struct's Cabby name: C's, but one C keeps for itself (_IO_FILE) or
 * writes in capitals is written as Cabby's are (io_file) */
static const char *cabby_name(const char *tag)
{
	const char *n = tag;
	while (*n == '_')
		n++;
	if (n == tag && quiet(n) == n)
		return tag;
	char *low = dupf("%s", n);
	for (char *p = low; *p; p++)
		*p = (char)tolower((unsigned char)*p);
	return low;
}

/* the anonymous records inside one get their names once its own name is known */
static void name_inside(Rec *r)
{
	for (int i = 0; i < r->nfields; i++) {
		Rec *a = r->fields[i].anon;
		if (!a)
			continue;
		const char *fn = r->fields[i].name ? quiet(r->fields[i].name) : "part";
		if (!a->tag)
			a->name = dupf("%s_%s", r->name, fn);
		name_inside(a);
	}
}

/* ---- C's types, as Cabby has them ---- */

typedef enum { T_BAD, T_NUM, T_PTR, T_REC, T_ARRAY, T_FNPTR, T_VOID } TKind;

typedef struct {
	TKind kind;
	const char *cabby;     /* Cabby's spelling (an array: of its element) */
	uint64_t size, align;
	uint64_t len;          /* an array's */
	Rec *rec;              /* a struct or union itself */
	bool is_char_ptr;      /* char *, const or not */
	bool is_const_char_ptr;
	const char *why;       /* T_BAD: why not */
} CT;

static char *trim(char *s)
{
	while (isspace((unsigned char)*s))
		s++;
	size_t n = strlen(s);
	while (n && isspace((unsigned char)s[n - 1]))
		s[--n] = 0;
	return s;
}

/* C's qualifiers, and its attributes, gone */
static char *plain_type(const char *t)
{
	char *s = dupf("%s", t);
	char *o = arena_alloc(&BA, strlen(s) + 1), *q = o;
	for (char *p = s; *p;) {
		if (isalpha((unsigned char)*p) || *p == '_') {
			char *w = p;
			while (isalnum((unsigned char)*p) || *p == '_')
				p++;
			size_t n = (size_t)(p - w);
			if ((n == 5 && !strncmp(w, "const", 5)) || (n == 8 && !strncmp(w, "volatile", 8)) ||
			    (n == 8 && !strncmp(w, "restrict", 8)) || (n == 10 && !strncmp(w, "__restrict", 10)) ||
			    (n == 8 && !strncmp(w, "_Nonnull", 8)) || (n == 9 && !strncmp(w, "_Nullable", 9)))
				continue;
			memcpy(q, w, n);
			q += n;
		} else {
			*q++ = *p++;
		}
	}
	*q = 0;
	/* (spaces: one at most, none before '*' or '[') */
	char *r = arena_alloc(&BA, strlen(o) + 1), *w = r;
	for (char *p = o; *p; p++) {
		if (isspace((unsigned char)*p)) {
			if (w > r && w[-1] != ' ' && w[-1] != '(')
				*w++ = ' ';
			continue;
		}
		if ((*p == '*' || *p == '[' || *p == ')' || *p == ',') && w > r && w[-1] == ' ')
			w--;
		*w++ = *p;
	}
	*w = 0;
	return trim(r);
}

static CT map_type(const char *t, const char *ctx, int depth);
static void lay_out(Rec *r);
static int pointee;   /* (mapping what a pointer points at: its name, not its layout) */

static CT num(const char *cabby, uint64_t size)
{
	return (CT){ T_NUM, cabby, size, size, 0, NULL, false, false, NULL };
}

static CT bad(const char *why)
{
	CT c;
	memset(&c, 0, sizeof c);
	c.kind = T_BAD;
	c.why = why;
	return c;
}

static CT base_type(const char *s, const char *ctx, int depth)
{
	if (!strcmp(s, "void"))
		return (CT){ T_VOID, "void", 0, 1, 0, NULL, false, false, NULL };
	if (!strcmp(s, "_Bool") || !strcmp(s, "bool"))
		return num("bool", 1);
	if (!strcmp(s, "char") || !strcmp(s, "signed char"))
		return num("char", 1);
	if (!strcmp(s, "unsigned char"))
		return num("unsigned char", 1);
	if (!strcmp(s, "short") || !strcmp(s, "short int") || !strcmp(s, "signed short"))
		return num("short", 2);
	if (!strcmp(s, "unsigned short") || !strcmp(s, "unsigned short int"))
		return num("unsigned short", 2);
	if (!strcmp(s, "int") || !strcmp(s, "signed") || !strcmp(s, "signed int"))
		return num("int", 4);
	if (!strcmp(s, "unsigned int") || !strcmp(s, "unsigned"))
		return num("unsigned int", 4);
	if (!strcmp(s, "long") || !strcmp(s, "long int") || !strcmp(s, "long long") || !strcmp(s, "long long int") ||
	    !strcmp(s, "signed long"))
		return num("long", 8);
	if (!strcmp(s, "unsigned long") || !strcmp(s, "unsigned long int") || !strcmp(s, "unsigned long long") ||
	    !strcmp(s, "unsigned long long int"))
		return num("unsigned long", 8);
	if (!strcmp(s, "float"))
		return num("float", 4);
	if (!strcmp(s, "double"))
		return num("double", 8);
	if (!strncmp(s, "enum ", 5))
		return num("int", 4);   /* (an enum: its names are constants, below) */
	if (!strncmp(s, "union ", 6) || !strncmp(s, "struct ", 7) || strchr(s, ' ') == NULL ||
	    !strncmp(s, "(unnamed", 8) || !strncmp(s, "(anonymous", 10)) {
		bool un = !strncmp(s, "union ", 6);
		const char *tag = un ? s + 6 : !strncmp(s, "struct ", 7) ? s + 7 : s;
		Rec *r = NULL;
		if (strncmp(tag, "(unnamed", 8) && strncmp(tag, "(anonymous", 10))
			r = find_rec(tag, un);
		if (!r && !un && strncmp(s, "struct ", 7)) {
			Tdef *td = find_tdef(tag);
			if (td) {
				if (td->anon)
					r = td->anon;
				else
					return map_type(td->type, td->name, depth + 1);
			}
		}
		if (!r)
			return bad(dupf("'%s' isn't known here", s));
		if (!r->complete)
			return bad(dupf("'%s' is only named, not laid out, in these headers", s));
		/* (one whose layout this one is part of may be half laid out: a
		 * pointer to it needs only its name) */
		if (!pointee)
			lay_out(r);
		r->used = true;
		CT c = { T_REC, r->name, r->size, r->align, 0, r, false, false, NULL };
		return c;
	}
	(void)ctx;
	return bad(dupf("C's '%s'", s));
}

/* a function's parameters, as clang writes them, "a, b, c", each mapped
 * as a callback takes it; NULL if one can't be */
static char *callback_sig(const char *ret, const char *params, const char *ctx, int depth)
{
	char sig[1024];
	size_t n = 0;
	CT r = map_type(ret, ctx, depth + 1);
	if (r.kind == T_VOID)
		n += (size_t)snprintf(sig + n, sizeof sig - n, "void");
	else if (r.kind == T_NUM && r.size >= 4 && strcmp(r.cabby, "float"))
		n += (size_t)snprintf(sig + n, sizeof sig - n, "%s", r.cabby);
	else if (r.kind == T_NUM)
		n += (size_t)snprintf(sig + n, sizeof sig - n, "int");   /* (smaller: C gives it in a whole register) */
	else if (r.kind == T_PTR)
		n += (size_t)snprintf(sig + n, sizeof sig - n, "address");
	else
		return NULL;
	char *p = dupf("%s", params);
	if (!strcmp(trim(p), "void") || !*trim(p))
		return dupf("%s", sig);
	int depth_paren = 0, first = 1;
	char *start = p;
	for (char *q = p;; q++) {
		if (*q == '(')
			depth_paren++;
		else if (*q == ')')
			depth_paren--;
		if ((*q == ',' && depth_paren == 0) || !*q) {
			char save = *q;
			*q = 0;
			char *one = trim(start);
			if (!strcmp(one, "..."))
				return NULL;
			CT a = map_type(one, ctx, depth + 1);
			const char *as = a.kind == T_PTR || a.kind == T_FNPTR ? "address" :
					 a.kind == T_NUM && !strcmp(a.cabby, "double") ? "double" :
					 a.kind == T_NUM && a.size == 8 ? a.cabby :
					 a.kind == T_NUM && !strcmp(a.cabby, "float") ? NULL :
					 a.kind == T_NUM ? (strstr(a.cabby, "unsigned") ? "unsigned int" : "int") : NULL;
			if (!as)
				return NULL;
			n += (size_t)snprintf(sig + n, sizeof sig - n, "%s%s", first ? ";" : ",", as);
			first = 0;
			if (!save)
				break;
			start = q + 1;
		}
	}
	return dupf("%s", sig);
}

static const char *callback_named(const char *name, const char *sig)
{
	for (int i = 0; i < ncbs; i++)
		if (!strcmp(cbs[i].sig, sig) && (!name || !strcmp(cbs[i].name, name)))
			return cbs[i].name;
	for (int i = 0; i < ncbs; i++)
		if (!strcmp(cbs[i].name, name))
			return dupf("%s_%d", name, i);   /* (another shape under the same name) */
	GROW(cbs, ncbs, cap_cbs);
	cbs[ncbs++] = (Cb){ dupf("%s", name), dupf("%s", sig), false };
	return cbs[ncbs - 1].name;
}

static CT map_type(const char *t0, const char *ctx, int depth)
{
	if (!t0 || depth > 40)
		return bad("too deep");
	char *t = plain_type(t0);
	size_t n = strlen(t);
	/* an array: T[N] */
	if (n && t[n - 1] == ']') {
		char *lb = strrchr(t, '[');
		uint64_t len = (uint64_t)strtoull(lb + 1, NULL, 10);
		*lb = 0;
		CT e = map_type(t, ctx, depth + 1);
		if (e.kind == T_BAD)
			return e;
		if (e.kind == T_ARRAY || e.kind == T_VOID)
			return bad("an array of arrays");
		if (e.kind == T_FNPTR)
			e = (CT){ T_PTR, "address", 8, 8, 0, NULL, false, false, NULL };
		CT c = e;
		c.kind = T_ARRAY;
		c.len = len;
		c.size = e.size * len;
		c.rec = e.rec;
		c.cabby = e.cabby;
		return c;
	}
	/* a pointer to a function: RET (*)(PARAMS) */
	char *star = strstr(t, "(*");
	if (star) {
		int stars = 0;
		for (char *q = star + 1; *q == '*'; q++)
			stars++;
		char *close = strchr(star, ')');
		if (stars != 1 || !close || close[1] != '(')
			return (CT){ T_PTR, "address", 8, 8, 0, NULL, false, false, NULL };
		*star = 0;
		char *params = close + 2;
		size_t pl = strlen(params);
		if (pl && params[pl - 1] == ')')
			params[pl - 1] = 0;
		char *sig = callback_sig(trim(t), params, ctx, depth);
		if (!sig)
			return (CT){ T_PTR, "address", 8, 8, 0, NULL, false, false, NULL };
		CT c = { T_FNPTR, callback_named(ctx ? ctx : "c_function", sig), 8, 8, 0, NULL, false, false, NULL };
		return c;
	}
	/* a pointer: T * */
	if (n && t[n - 1] == '*') {
		t[n - 1] = 0;
		char *inner = trim(t);
		CT c = { T_PTR, "address", 8, 8, 0, NULL, false, false, NULL };
		if (strchr(inner, '*') || strchr(inner, '('))
			return c;   /* (to a pointer: an address, as C's void *) */
		/* a typedef for a function: a pointer to it is that callback */
		Tdef *td = find_tdef(inner);
		if (td && strstr(td->type, ")(") && !strstr(td->type, "(*")) {
			char *ft = plain_type(td->type);
			char *lp = strchr(ft, '(');
			if (lp) {
				*lp = 0;
				char *params = lp + 1;
				size_t pl = strlen(params);
				if (pl && params[pl - 1] == ')')
					params[pl - 1] = 0;
				char *sig = callback_sig(trim(ft), params, td->name, depth);
				if (sig)
					return (CT){ T_FNPTR, callback_named(td->name, sig), 8, 8, 0, NULL, false, false, NULL };
			}
			return c;
		}
		pointee++;
		CT p = map_type(inner, ctx, depth + 1);
		pointee--;
		if (p.kind == T_NUM && !strcmp(p.cabby, "char")) {
			c.cabby = "address char";
			c.is_char_ptr = true;
			c.is_const_char_ptr = strstr(t0, "const") != NULL && strstr(t0, "const") < strrchr(t0, '*');
		} else if (p.kind == T_NUM) {
			c.cabby = dupf("address %s", p.cabby);
		} else if (p.kind == T_REC) {
			c.cabby = dupf("address %s", p.rec->name);
		}
		return c;   /* (to anything else: an address, as C's void *) */
	}
	/* a typedef: what it names (C's own names for numbers first) */
	if (!strchr(t, ' ') && strcmp(t, "int") && strcmp(t, "char") && strcmp(t, "void")) {
		Tdef *td = find_tdef(t);
		if (td && !td->anon)
			return map_type(td->type, td->name, depth + 1);
	}
	return base_type(t, ctx, depth);
}

/* ---- C's layout of a record ---- */

static uint64_t up(uint64_t x, uint64_t a)
{
	return a ? (x + a - 1) / a * a : x;
}

static void lay_out(Rec *r)
{
	if (r->laid || r->state == 1)
		return;
	r->state = 1;
	r->offs = arena_alloc(&BA, sizeof *r->offs * (size_t)(r->nfields + 1));
	uint64_t bit = 0, size = 0, align = 1;
	for (int i = 0; i < r->nfields; i++) {
		Field *f = &r->fields[i];
		CT c = f->anon ? (lay_out(f->anon), f->anon->used = true,
				 (CT){ T_REC, f->anon->name, f->anon->size, f->anon->align, 0, f->anon, false, false, NULL })
			       : map_type(f->type, dupf("%s_%s", r->name ? r->name : "anon", f->name ? quiet(f->name) : "part"), 0);
		if (f->anon && f->type && f->type[strlen(f->type) - 1] == ']') {
			/* (an array of them) */
			const char *lb = strrchr(f->type, '[');
			uint64_t len = (uint64_t)strtoull(lb + 1, NULL, 10);
			c.kind = T_ARRAY, c.len = len, c.size = f->anon->size * len;
		}
		uint64_t fa = c.align ? c.align : 1, fs = c.size;
		if (c.kind == T_BAD) {
			fa = 1, fs = 0;
		}
		if (f->bits >= 0) {
			uint64_t unit = fs * 8;
			if (f->bits == 0) {
				bit = up(bit, unit);
			} else {
				if (unit && bit / unit != (bit + (uint64_t)f->bits - 1) / unit)
					bit = up(bit, unit);
				r->offs[i] = bit / 8;
				bit += (uint64_t)f->bits;
			}
			if (fa > align)
				align = fa;
			if (r->is_union) {
				if ((uint64_t)up((uint64_t)f->bits, 8) / 8 > size)
					size = up((uint64_t)f->bits, 8) / 8;
				bit = 0;
			}
			continue;
		}
		bit = up(bit, 8);
		uint64_t at = r->is_union ? 0 : up(bit / 8, fa);
		r->offs[i] = at;
		if (fa > align)
			align = fa;
		if (r->is_union) {
			if (fs > size)
				size = fs;
		} else {
			bit = (at + fs) * 8;
		}
	}
	if (!r->is_union)
		size = up(bit, 8) / 8;
	r->size = up(size, align);
	r->align = align;
	r->laid = true;
	r->state = 0;
}

/* ---- names, as Cabby writes them ---- */

static const char *keywords[] = { "auto", "break", "case", "char", "const", "continue", "default", "do", "double",
				  "else", "enum", "extern", "float", "for", "goto", "if", "int", "long", "register",
				  "return", "short", "signed", "sizeof", "static", "struct", "switch", "typedef", "union",
				  "unsigned", "void", "volatile", "while", "str", "object", "bool", "true", "false", "self",
				  "use", "in", "to", "down", "by", "list", "link", "lookup", "aka", "is", "not", "and", "or",
				  "until", "inner", "callback", "address", "main", "every", "after", "print", "println",
				  "worker", "work", "handler", NULL };

static const char *safe(const char *n)
{
	for (int i = 0; keywords[i]; i++)
		if (!strcmp(n, keywords[i]))
			return dupf("%s_", n);
	return n;
}

/* a field's or a parameter's: a capital at the start of each word */
static const char *camel(const char *n)
{
	n = quiet(n);
	char buf[256];
	size_t o = 0;
	bool cap = true;
	for (const char *p = n; *p && o + 1 < sizeof buf; p++) {
		if (*p == '_') {
			cap = true;
			continue;
		}
		buf[o++] = cap ? (char)toupper((unsigned char)*p) : *p;
		cap = false;
	}
	buf[o] = 0;
	if (!o)
		return "X";
	return dupf("%s", buf);
}

/* ---- writing ---- */

static FILE *out, *check;
static char *rec_text;
static size_t rec_len, rec_cap;

static void put(const char *fmt, ...)
{
	char buf[4096];
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(buf, sizeof buf, fmt, ap);
	va_end(ap);
	if (n < 0)
		return;
	if (rec_len + (size_t)n + 1 > rec_cap) {
		rec_cap = (rec_len + (size_t)n + 1) * 2;
		rec_text = realloc(rec_text, rec_cap);
	}
	memcpy(rec_text + rec_len, buf, (size_t)n + 1);
	rec_len += (size_t)n;
}

static void write_rec(Rec *r);

/* each field's type, those it needs written first */
static void write_rec(Rec *r)
{
	if (r->state == 2 || !r->complete)
		return;
	lay_out(r);
	r->state = 2;
	for (int i = 0; i < r->nfields; i++)
		if (r->fields[i].anon)
			write_rec(r->fields[i].anon);
	for (int i = 0; i < r->nfields; i++) {
		Field *f = &r->fields[i];
		if (f->anon || f->bits >= 0)
			continue;
		CT c = map_type(f->type, dupf("%s_%s", r->name, f->name ? quiet(f->name) : "part"), 0);
		if (c.rec)
			write_rec(c.rec);
	}
	put("%s %s {\n", r->is_union ? "union" : "struct", safe(r->name));
	int nbits = 0;
	uint64_t at = 0;
	for (int i = 0; i < r->nfields; i++) {
		Field *f = &r->fields[i];
		const char *fname = f->name ? camel(f->name) : dupf("Part%d", i);
		if (f->bits >= 0) {
			/* a run of bitfields: the bytes they're in, to the next field (or
			 * the end) */
			int j = i;
			uint64_t first = r->offs[i];
			while (j < r->nfields && r->fields[j].bits >= 0)
				j++;
			uint64_t next = j < r->nfields ? r->offs[j] : r->size;
			uint64_t k = next > first ? next - first : 1;
			if (r->is_union)
				k = r->size;
			put("\tunsigned char Bits%d[%llu]   // C's bitfields:", nbits++, (unsigned long long)k);
			for (int q = i; q < j; q++)
				if (r->fields[q].name)
					put(" %s", r->fields[q].name);
			put("\n");
			at = first + k;
			i = j - 1;
			continue;
		}
		CT c;
		if (f->anon) {
			c = (CT){ T_REC, f->anon->name, f->anon->size, f->anon->align, 0, f->anon, false, false, NULL };
			if (f->type[strlen(f->type) - 1] == ']') {
				const char *lb = strrchr(f->type, '[');
				c.kind = T_ARRAY;
				c.len = (uint64_t)strtoull(lb + 1, NULL, 10);
			}
		} else {
			c = map_type(f->type, dupf("%s_%s", r->name, f->name ? quiet(f->name) : "part"), 0);
		}
		if (r->offs[i] > at && !r->is_union) {
			/* (room C leaves that Cabby's rules wouldn't: none, normally) */
		}
		switch (c.kind) {
		case T_NUM: case T_PTR: case T_FNPTR: case T_REC:
			put("\t%s %s\n", c.kind == T_REC ? safe(c.cabby) : c.cabby, fname);
			break;
		case T_ARRAY:
			put("\t%s %s[%llu]\n", c.rec ? safe(c.cabby) : c.cabby, fname, (unsigned long long)c.len);
			break;
		default:
			put("\tunsigned char %s[%llu]   // C's '%s': %s\n", fname, (unsigned long long)(c.size ? c.size : 8),
			    f->type, c.why ? c.why : "not one Cabby has");
			break;
		}
		at = r->offs[i] + c.size;
		if (check && f->name && r->tag && !r->is_union && f->bits < 0)
			fprintf(check, "_Static_assert(offsetof(%s%s, %s) == %llu, \"%s.%s\");\n",
				r->by_typedef ? "" : r->is_union ? "union " : "struct ", r->tag, f->name,
				(unsigned long long)r->offs[i], r->tag, f->name);
	}
	put("}\n\n");
	if (check && r->tag)
		fprintf(check, "_Static_assert(sizeof(%s%s) == %llu, \"%s's size\");\n",
			r->by_typedef ? "" : r->is_union ? "union " : "struct ", r->tag, (unsigned long long)r->size, r->tag);
}

static bool run_clang(const char *src, char **clang_args, int nclang, char **json, size_t *len)
{
	char cmd[16384];
	size_t n = (size_t)snprintf(cmd, sizeof cmd, "clang -Xclang -ast-dump=json -fsyntax-only -fno-color-diagnostics");
	for (int i = 0; i < nclang; i++) {
		n += (size_t)snprintf(cmd + n, sizeof cmd - n, " '");
		for (const char *p = clang_args[i]; *p && n + 8 < sizeof cmd; p++) {
			if (*p == '\'')
				n += (size_t)snprintf(cmd + n, sizeof cmd - n, "'\\''");
			else
				cmd[n++] = *p;
		}
		n += (size_t)snprintf(cmd + n, sizeof cmd - n, "'");
	}
	snprintf(cmd + n, sizeof cmd - n, " '%s'", src);
	FILE *p = popen(cmd, "r");
	if (!p)
		return false;
	size_t cap = 1 << 20;
	*json = malloc(cap);
	*len = 0;
	size_t got;
	while ((got = fread(*json + *len, 1, cap - *len, p)) > 0) {
		*len += got;
		if (*len == cap)
			*json = realloc(*json, cap *= 2);
	}
	int rc = pclose(p);
	return rc == 0 && *len > 0;
}

static void usage_bind(FILE *f)
{
	fputs("usage: cabby bind [options] HEADER... [-- clang's flags]\n"
	      "  a C library's headers, as Cabby declarations (structs laid out as C's,\n"
	      "  callbacks, constants, extern functions), for 'use local'\n"
	      "  -o FILE          write them to FILE (a .hby), not to stdout\n"
	      "  --library NAME   with 'extern library \"NAME\"' (as -l takes it: \"wlroots-0.19\")\n"
	      "  --pkg NAME       pkg-config's flags for NAME, and its library\n"
	      "  --from TEXT      also what's in headers whose path has TEXT\n"
	      "  --check FILE.c   a C file that fails to compile if a place or size is wrong\n", f);
}

int bind_main(int argc, char **argv)
{
	arena_init(&BA);
	const char *output = NULL, *library = NULL, *check_path = NULL;
	char **headers = calloc((size_t)argc + 1, sizeof *headers), **clang_args = calloc((size_t)argc + 64, sizeof *clang_args);
	int nheaders = 0, nclang = 0;
	froms = calloc((size_t)argc + 64, sizeof *froms);
	for (int i = 1; i < argc; i++) {
		const char *a = argv[i];
		if (!strcmp(a, "--")) {
			for (i++; i < argc; i++)
				clang_args[nclang++] = argv[i];
			break;
		}
		if (!strcmp(a, "-o") && i + 1 < argc)
			output = argv[++i];
		else if (!strcmp(a, "--library") && i + 1 < argc)
			library = argv[++i];
		else if (!strcmp(a, "--from") && i + 1 < argc)
			froms[nfroms++] = argv[++i];
		else if (!strcmp(a, "--check") && i + 1 < argc)
			check_path = argv[++i];
		else if (!strcmp(a, "--pkg") && i + 1 < argc) {
			const char *pkg = argv[++i];
			char cmd[1024], line[8192];
			snprintf(cmd, sizeof cmd, "pkg-config --cflags '%s'", pkg);
			FILE *p = popen(cmd, "r");
			if (p && fgets(line, sizeof line, p)) {
				for (char *w = strtok(line, " \n"); w && nclang < argc + 60; w = strtok(NULL, " \n"))
					clang_args[nclang++] = strdup(w);
			}
			if (!p || pclose(p) != 0) {
				fprintf(stderr, "cabby bind: pkg-config doesn't know '%s'\n", pkg);
				return 1;
			}
			if (!library) {
				snprintf(cmd, sizeof cmd, "pkg-config --libs-only-l '%s'", pkg);
				p = popen(cmd, "r");
				if (p && fgets(line, sizeof line, p) && !strncmp(line, "-l", 2)) {
					char *w = strtok(line + 2, " \n");
					if (w)
						library = strdup(w);
				}
				if (p)
					pclose(p);
			}
		} else if (!strcmp(a, "--help") || !strcmp(a, "-h")) {
			usage_bind(stdout);
			return 0;
		} else if (a[0] == '-') {
			fprintf(stderr, "cabby bind: unknown option '%s'\n", a);
			usage_bind(stderr);
			return 2;
		} else {
			headers[nheaders++] = (char *)a;
		}
	}
	if (!nheaders) {
		usage_bind(stderr);
		return 2;
	}
	/* a C file including them, for clang */
	char src[] = "/tmp/cabby-bind-XXXXXX.c";
	int fd = mkstemps(src, 2);
	if (fd < 0) {
		perror("cabby bind");
		return 1;
	}
	FILE *sf = fdopen(fd, "w");
	const char **included = calloc((size_t)nheaders + 1, sizeof *included);
	for (int i = 0; i < nheaders; i++) {
		if (access(headers[i], R_OK) == 0) {
			char *full = realpath(headers[i], NULL);
			included[i] = full ? full : headers[i];
			fprintf(sf, "#include \"%s\"\n", included[i]);
		} else {
			included[i] = headers[i];
			fprintf(sf, "#include <%s>\n", headers[i]);
		}
		froms[nfroms++] = included[i];
	}
	fclose(sf);
	char *json;
	size_t len;
	bool ok = run_clang(src, clang_args, nclang, &json, &len);
	unlink(src);
	if (!ok) {
		fprintf(stderr, "cabby bind: clang couldn't read the headers (see its messages above)\n");
		return 1;
	}
	JP P = { json, json + len, &BA, false };
	J *tu = j_value(&P);
	if (P.bad || !tu) {
		fprintf(stderr, "cabby bind: clang's JSON couldn't be read\n");
		return 1;
	}
	/* every declaration, top to bottom */
	J *in = jget(tu, "inner");
	Rec *last_anon = NULL;
	for (int i = 0; in && i < in->n; i++) {
		J *d = in->vals[i];
		const char *k = jstr(d, "kind");
		const char *file = decl_file(d);
		bool wanted = wanted_file(file);
		if (!k)
			continue;
		if (!strcmp(k, "RecordDecl")) {
			Rec *r = read_record(d, jstr(d, "name"), wanted);
			if (!r->tag) {
				last_anon = r;
				continue;
			}
			/* (declared again, with its fields this time: that one) */
			Rec *old = find_rec(r->tag, r->is_union);
			if (old && !old->complete && r->complete) {
				*old = *r;
				r = old;
			} else if (old) {
				if (wanted)
					old->from_wanted = true;
				continue;
			} else {
				GROW(recs, nrecs, cap_recs);
				recs[nrecs++] = r;
			}
			name_inside(r);
		} else if (!strcmp(k, "TypedefDecl")) {
			const char *name = jstr(d, "name");
			const char *t = jstr(jget(d, "type"), "qualType");
			if (!name || !t || find_tdef(name))
				continue;
			GROW(tdefs, ntdefs, cap_tdefs);
			Tdef td = { name, t, NULL, wanted };
			/* typedef struct { ... } name: clang writes its type "struct
			 * (unnamed ...)", or (newer) "struct name" */
			bool names_it = last_anon && !strstr(t, "enum ") &&
					(strstr(t, "(unnamed ") || strstr(t, "(anonymous ") ||
					 (!strncmp(t, "struct ", 7) && !strcmp(t + 7, name) && !last_anon->is_union) ||
					 (!strncmp(t, "union ", 6) && !strcmp(t + 6, name) && last_anon->is_union));
			if (names_it) {
				td.anon = last_anon;
				last_anon->name = cabby_name(name);
				last_anon->tag = name;
				last_anon->by_typedef = true;
				last_anon->from_wanted = wanted;
				GROW(recs, nrecs, cap_recs);
				recs[nrecs++] = last_anon;
				name_inside(last_anon);
				last_anon = NULL;
			}
			tdefs[ntdefs++] = td;
		} else if (!strcmp(k, "EnumDecl")) {
			J *cs = jget(d, "inner");
			int64_t v = -1;
			for (int c = 0; cs && c < cs->n; c++) {
				J *e = cs->vals[c];
				if (!jstr(e, "name"))
					continue;
				J *ein = jget(e, "inner");
				const char *val = ein && ein->n ? jstr(ein->vals[0], "value") : NULL;
				v = val ? strtoll(val, NULL, 10) : v + 1;
				GROW(konsts, nkonsts, cap_konsts);
				konsts[nkonsts++] = (Konst){ jstr(e, "name"), v, wanted };
			}
		} else if (!strcmp(k, "FunctionDecl") && wanted) {
			const char *sc = jstr(d, "storageClass");
			if (sc && !strcmp(sc, "static"))
				continue;   /* (static inline: not in the library) */
			const char *name = jstr(d, "name");
			bool seen = false;
			for (int f = 0; f < nfns && !seen; f++)
				seen = !strcmp(fns[f].name, name);
			if (!seen) {
				GROW(fns, nfns, cap_fns);
				fns[nfns++] = (Fn){ name, d };
			}
		}
	}
	/* C's structs and functions have names of their own; Cabby's are one
	 * set: a struct named as a function is renamed (the function is the
	 * library's own name) */
	for (int i = 0; i < nrecs; i++) {
		if (!recs[i]->name)
			continue;
		for (int f = 0; f < nfns; f++)
			if (!strcmp(recs[i]->name, fns[f].name)) {
				recs[i]->name = dupf("%s_struct", recs[i]->name);
				break;
			}
	}
	out = output ? fopen(output, "w") : stdout;
	if (!out) {
		perror(output);
		return 1;
	}
	if (check_path) {
		check = fopen(check_path, "w");
		if (!check) {
			perror(check_path);
			return 1;
		}
		fprintf(check, "/* written by cabby bind: each place and size it wrote, checked */\n#include <stddef.h>\n");
		for (int i = 0; i < nheaders; i++)
			fprintf(check, access(headers[i], R_OK) == 0 ? "#include \"%s\"\n" : "#include <%s>\n", included[i]);
	}
	/* the functions: each written, or why not */
	char *fn_text = NULL;
	size_t fn_len = 0, fn_cap = 0;
#define FPUT(...) do { char b_[4096]; int n_ = snprintf(b_, sizeof b_, __VA_ARGS__); \
	if (fn_len + (size_t)n_ + 1 > fn_cap) { fn_cap = (fn_len + (size_t)n_ + 1) * 2; fn_text = realloc(fn_text, fn_cap); } \
	memcpy(fn_text + fn_len, b_, (size_t)n_ + 1); fn_len += (size_t)n_; } while (0)
	int skipped = 0;
	for (int i = 0; i < nfns; i++) {
		J *d = fns[i].decl;
		const char *ft = jstr(jget(d, "type"), "qualType");
		if (!ft)
			continue;
		/* its return type: what's before its parameters */
		char *rt = dupf("%s", ft);
		int depth = 0;
		char *open = NULL;
		for (char *q = rt + strlen(rt) - 1; q >= rt; q--) {
			if (*q == ')')
				depth++;
			else if (*q == '(' && --depth == 0) {
				open = q;
				break;
			}
		}
		if (!open) {
			skipped++;
			continue;
		}
		*open = 0;
		CT r = map_type(trim(rt), fns[i].name, 0);
		const char *why = NULL;
		const char *rs = NULL;
		if (r.kind == T_VOID)
			rs = "void";
		else if (r.kind == T_NUM)
			rs = r.cabby;
		else if (r.kind == T_PTR || r.kind == T_FNPTR)
			rs = r.kind == T_PTR ? r.cabby : "address";
		else
			why = r.kind == T_REC ? dupf("gives a '%s' itself", r.cabby) : r.why ? r.why : "its return";
		char params[2048];
		size_t pn = 0;
		params[0] = 0;
		J *pin = jget(d, "inner");
		int np = 0;
		for (int p = 0; pin && p < pin->n && !why; p++) {
			J *pv = pin->vals[p];
			if (!jstr(pv, "kind") || strcmp(jstr(pv, "kind"), "ParmVarDecl"))
				continue;
			const char *pt = jstr(jget(pv, "type"), "qualType");
			const char *pname = jstr(pv, "name");
			CT c = map_type(pt, dupf("%s_%s", fns[i].name, pname ? pname : "fn"), 0);
			const char *cs = NULL;
			if (c.kind == T_NUM)
				cs = c.cabby;
			else if (c.kind == T_PTR)
				cs = c.is_const_char_ptr ? "str" : c.cabby;
			else if (c.kind == T_FNPTR)
				cs = c.cabby;
			else if (c.kind == T_ARRAY)
				cs = "address";
			else
				why = c.kind == T_REC ? dupf("takes a '%s' itself", c.cabby) : c.why ? c.why : "a parameter";
			if (cs)
				pn += (size_t)snprintf(params + pn, sizeof params - pn, "%s %s %s", np ? "," : "", cs,
						       pname && *pname ? camel(pname) : dupf("P%d", np + 1));
			np++;
		}
		if (jget(d, "variadic"))
			pn += (size_t)snprintf(params + pn, sizeof params - pn, "%s ...", np ? "," : "");
		if (why) {
			FPUT("// %s: left out (%s)\n", fns[i].name, why);
			skipped++;
			continue;
		}
		FPUT("extern %s %s%s\n", rs, safe(fns[i].name), params);
	}
	/* the records: those wanted, and those they need */
	for (int i = 0; i < nrecs; i++)
		if (recs[i]->from_wanted && recs[i]->complete && recs[i]->name)
			write_rec(recs[i]);
	for (bool more = true; more;) {   /* (those the functions' types need: used, while mapping them) */
		more = false;
		for (int i = 0; i < nrecs; i++)
			if (recs[i]->used && recs[i]->complete && recs[i]->state != 2 && recs[i]->name) {
				write_rec(recs[i]);
				more = true;
			}
	}
	fprintf(out, "// written by cabby bind, from %s", headers[0]);
	for (int i = 1; i < nheaders; i++)
		fprintf(out, ", %s", headers[i]);
	fprintf(out, ": C's declarations, as Cabby has them. Changed by hand, it's\n// best written again (the layout"
		     " must be the installed library's).\n\nuse addresses\n\n");
	if (library)
		fprintf(out, "extern library \"%s\"\n\n", library);
	if (ncbs) {
		for (int i = 0; i < ncbs; i++) {
			/* "unsigned int;address,address" -> "callback unsigned int name
			 * address A, address B" */
			char *sig = dupf("%s", cbs[i].sig);
			char *sp = strchr(sig, ';');
			if (sp)
				*sp = 0;
			fprintf(out, "callback %s %s", sig, safe(cbs[i].name));
			if (sp) {
				int k = 0;
				for (char *w = strtok(sp + 1, ","); w; w = strtok(NULL, ","), k++)
					fprintf(out, "%s %s %c", k ? "," : "", trim(w), 'A' + k);
			}
			fprintf(out, "\n");
		}
		fprintf(out, "\n");
	}
	if (rec_len)
		fwrite(rec_text, 1, rec_len, out);
	bool any_k = false;
	for (int i = 0; i < nkonsts; i++)
		if (konsts[i].from_wanted) {
			fprintf(out, "const %s %s = %lld\n", konsts[i].value > 2147483647LL || konsts[i].value < -2147483648LL ? "long" : "int",
				konsts[i].name, (long long)konsts[i].value);
			any_k = true;
		}
	if (any_k)
		fprintf(out, "\n");
	if (fn_len)
		fwrite(fn_text, 1, fn_len, out);
	if (output)
		fclose(out);
	if (check)
		fclose(check);
	int nwritten = 0;
	for (int i = 0; i < nrecs; i++)
		nwritten += recs[i]->state == 2;
	fprintf(stderr, "cabby bind: %d structs and unions, %d callbacks, %d functions (%d left out)\n", nwritten, ncbs,
		nfns - skipped, skipped);
	free(json);
	for (int i = 0; i < nheaders; i++)
		if (included[i] != headers[i])
			free((char *)included[i]);
	free(included), free(headers), free(clang_args), free(froms);
	free(recs), free(tdefs), free(konsts), free(fns), free(cbs), free(rec_text), free(fn_text);
	arena_free(&BA);
	return 0;
}
