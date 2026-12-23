/* pdfs.h — use pdfs: PDF files read, with Poppler (its GLib face, found
 * when it's first needed: libpoppler-glib on Linux, Homebrew's poppler on
 * a Mac), and drawn with cairo, which Poppler draws with. On Android, with
 * Android's own PDF renderer (pdfs_android.h). Included by
 * images.c, as a page drawn is an images.picture.
 *
 * Pages are counted from 0. Places on a page are in points (1/72 of an
 * inch), from its top left corner (PDF's own run up from the bottom: turned
 * over here). A document can be read on any thread, one thread at a time:
 * each holds a lock of its own as it's used. */

#include <dlfcn.h>
#include <unistd.h>

int64_t cby_json_read(const char *text);

/* text handed to Cabby: its length, then cby_pdf_take copies it (this
 * thread's own) */
static _Thread_local char *pdf_given;

static void pdf_given_ends(void)
{
	free(pdf_given);
	pdf_given = NULL;
}

static int64_t pdf_give(const char *t)
{
	static _Thread_local int hooked;
	if (!hooked) {
		hooked = 1;
		rt_on_thread_end(pdf_given_ends);
	}
	free(pdf_given);
	pdf_given = strdup(t ? t : "");
	return (int64_t)strlen(pdf_given);
}

void cby_pdf_take(char *dst)
{
	if (pdf_given)
		memcpy(dst, pdf_given, strlen(pdf_given));
}

#ifdef __ANDROID__
/* (a phone has no Poppler: Android's own PDF renderer, through JNI) */
#include "pdfs_android.h"
#else

typedef struct { double x1, y1, x2, y2; } PdfRect;
typedef struct { PdfRect area; void *action; } PdfLinkMapping;
typedef struct { int type; char *title; } PdfActionAny;
typedef struct { int type; char *title; void *dest; } PdfActionGoto;
typedef struct { int type; char *title; char *uri; } PdfActionUri;
typedef struct { int type; int page_num; double left, bottom, right, top, zoom; char *named_dest; } PdfDest;
typedef struct PdfList { void *data; struct PdfList *next, *prev; } PdfList;
typedef struct { unsigned domain; int code; char *message; } PdfError;

enum { PDF_ACTION_GOTO_DEST = 2, PDF_ACTION_URI = 5, PDF_DEST_NAMED = 9 };

static struct {
	int tried, ok;
	void *(*doc_from_file)(const char *uri, const char *password, PdfError **error);
	int (*n_pages)(void *doc);
	void *(*get_page)(void *doc, int index);
	char *(*doc_title)(void *doc);
	char *(*doc_author)(void *doc);
	void *(*find_dest)(void *doc, const char *name);
	void (*dest_free)(void *dest);
	void (*page_size)(void *page, double *w, double *h);
	void (*page_render)(void *page, void *cr);
	char *(*page_text)(void *page);
	PdfList *(*find_text)(void *page, const char *text);
	void (*rect_free)(void *rect);
	PdfList *(*link_mapping)(void *page);
	void (*free_link_mapping)(PdfList *list);
	void *(*index_new)(void *doc);
	void *(*index_child)(void *iter);
	int (*index_next)(void *iter);
	void *(*index_action)(void *iter);
	void (*index_free)(void *iter);
	void (*action_free)(void *action);
	char *(*filename_to_uri)(const char *name, const char *host, PdfError **error);
	void (*g_free)(void *p);
	void (*g_list_free)(PdfList *l);
	void (*g_error_free)(PdfError *e);
	void (*unref)(void *obj);
	void *(*surface_create)(int format, int w, int h);
	void *(*cairo_create)(void *surface);
	void (*cairo_scale)(void *cr, double x, double y);
	void (*cairo_set_source_rgb)(void *cr, double r, double g, double b);
	void (*cairo_paint)(void *cr);
	void (*cairo_destroy)(void *cr);
	void (*surface_flush)(void *surface);
	unsigned char *(*surface_data)(void *surface);
	int (*surface_stride)(void *surface);
	void (*surface_destroy)(void *surface);
} pdf;
static pthread_mutex_t pdf_load_lock = PTHREAD_MUTEX_INITIALIZER;

static void *pdf_open_lib(const char *const *names)
{
	void *h = NULL;
	for (int i = 0; names[i] && !h; i++)
		h = dlopen(names[i], RTLD_NOW | RTLD_GLOBAL);
	return h;
}

static int have_poppler(void)
{
	pthread_mutex_lock(&pdf_load_lock);
	if (!pdf.tried) {
		pdf.tried = 1;
		static const char *const poppler_names[] = {
			"libpoppler-glib.so.8", "libpoppler-glib.so", "libpoppler-glib.8.dylib",
			"/opt/homebrew/opt/poppler/lib/libpoppler-glib.8.dylib",
			"/usr/local/opt/poppler/lib/libpoppler-glib.8.dylib", NULL };
		static const char *const cairo_names[] = {
			"libcairo.so.2", "libcairo.so", "libcairo.2.dylib", "/opt/homebrew/opt/cairo/lib/libcairo.2.dylib",
			"/usr/local/opt/cairo/lib/libcairo.2.dylib", NULL };
		static const char *const glib_names[] = {
			"libglib-2.0.so.0", "libglib-2.0.0.dylib", "/opt/homebrew/opt/glib/lib/libglib-2.0.0.dylib",
			"/usr/local/opt/glib/lib/libglib-2.0.0.dylib", NULL };
		static const char *const gobject_names[] = {
			"libgobject-2.0.so.0", "libgobject-2.0.0.dylib", "/opt/homebrew/opt/glib/lib/libgobject-2.0.0.dylib",
			"/usr/local/opt/glib/lib/libgobject-2.0.0.dylib", NULL };
		void *p = pdf_open_lib(poppler_names), *c = pdf_open_lib(cairo_names), *g = pdf_open_lib(glib_names),
		     *o = pdf_open_lib(gobject_names);
		if (p && c && g && o) {
#define LOAD(h, field, name) do { void *p_ = dlsym(h, name); memcpy(&pdf.field, &p_, sizeof p_); } while (0)
			LOAD(p, doc_from_file, "poppler_document_new_from_file");
			LOAD(p, n_pages, "poppler_document_get_n_pages");
			LOAD(p, get_page, "poppler_document_get_page");
			LOAD(p, doc_title, "poppler_document_get_title");
			LOAD(p, doc_author, "poppler_document_get_author");
			LOAD(p, find_dest, "poppler_document_find_dest");
			LOAD(p, dest_free, "poppler_dest_free");
			LOAD(p, page_size, "poppler_page_get_size");
			LOAD(p, page_render, "poppler_page_render");
			LOAD(p, page_text, "poppler_page_get_text");
			LOAD(p, find_text, "poppler_page_find_text");
			LOAD(p, rect_free, "poppler_rectangle_free");
			LOAD(p, link_mapping, "poppler_page_get_link_mapping");
			LOAD(p, free_link_mapping, "poppler_page_free_link_mapping");
			LOAD(p, index_new, "poppler_index_iter_new");
			LOAD(p, index_child, "poppler_index_iter_get_child");
			LOAD(p, index_next, "poppler_index_iter_next");
			LOAD(p, index_action, "poppler_index_iter_get_action");
			LOAD(p, index_free, "poppler_index_iter_free");
			LOAD(p, action_free, "poppler_action_free");
			LOAD(g, filename_to_uri, "g_filename_to_uri");
			LOAD(g, g_free, "g_free");
			LOAD(g, g_list_free, "g_list_free");
			LOAD(g, g_error_free, "g_error_free");
			LOAD(o, unref, "g_object_unref");
			LOAD(c, surface_create, "cairo_image_surface_create");
			LOAD(c, cairo_create, "cairo_create");
			LOAD(c, cairo_scale, "cairo_scale");
			LOAD(c, cairo_set_source_rgb, "cairo_set_source_rgb");
			LOAD(c, cairo_paint, "cairo_paint");
			LOAD(c, cairo_destroy, "cairo_destroy");
			LOAD(c, surface_flush, "cairo_surface_flush");
			LOAD(c, surface_data, "cairo_image_surface_get_data");
			LOAD(c, surface_stride, "cairo_image_surface_get_stride");
			LOAD(c, surface_destroy, "cairo_surface_destroy");
#undef LOAD
			pdf.ok = pdf.doc_from_file && pdf.n_pages && pdf.get_page && pdf.page_size && pdf.page_render &&
				 pdf.filename_to_uri && pdf.g_free && pdf.unref && pdf.surface_create && pdf.cairo_create &&
				 pdf.surface_data && pdf.surface_destroy && pdf.find_text && pdf.link_mapping && pdf.page_text;
		}
	}
	pthread_mutex_unlock(&pdf_load_lock);
	return pdf.ok;
}

static const char *const NO_POPPLER =
	"use pdfs needs Poppler, to read PDF files: on Debian, sudo apt install libpoppler-glib8t64; on Arch, "
	"sudo pacman -S poppler-glib; on a Mac, brew install poppler";

typedef struct {
	void *doc;
	int pages;
	double *w, *h;   /* each page's size, in points */
	pthread_mutex_t lock;
} PdfDoc;

static PdfDoc **pdf_docs;
static int64_t npdf_docs;
static char pdf_problem[1024];

static PdfDoc *pdf_doc(int64_t id)
{
	pthread_mutex_lock(&table);
	PdfDoc *d = id >= 1 && id <= npdf_docs ? pdf_docs[id - 1] : NULL;
	pthread_mutex_unlock(&table);
	if (!d)
		rt_panic(NULL, 0, 0, "%s", "that PDF has been closed, or was never opened");
	return d;
}

/* (NULL, saying why in pdf_problem, if it can't be read) */
static PdfDoc *pdf_read(const char *path)
{
	pdf_problem[0] = 0;
	if (!have_poppler()) {
		snprintf(pdf_problem, sizeof pdf_problem, "%s", NO_POPPLER);
		return NULL;
	}
	char full[4096];
	if (path[0] != '/' && getcwd(full, sizeof full))
		snprintf(full + strlen(full), sizeof full - strlen(full), "/%s", path);
	else
		snprintf(full, sizeof full, "%s", path);
	PdfError *err = NULL;
	char *uri = pdf.filename_to_uri(full, NULL, &err);
	if (!uri) {
		snprintf(pdf_problem, sizeof pdf_problem, "'%s' isn't a file's name", path);
		if (err)
			pdf.g_error_free(err);
		return NULL;
	}
	void *doc = pdf.doc_from_file(uri, NULL, &err);
	pdf.g_free(uri);
	if (!doc) {
		const char *why = err && err->message ? err->message : "it isn't a PDF";
		if (access(full, R_OK) != 0)
			why = "it isn't there, or can't be read";
		snprintf(pdf_problem, sizeof pdf_problem, "'%s' can't be read: %s", path, why);
		if (err)
			pdf.g_error_free(err);
		return NULL;
	}
	PdfDoc *d = calloc(1, sizeof *d);
	d->doc = doc;
	d->pages = pdf.n_pages(doc);
	d->w = calloc((size_t)(d->pages > 0 ? d->pages : 1), sizeof *d->w);
	d->h = calloc((size_t)(d->pages > 0 ? d->pages : 1), sizeof *d->h);
	for (int i = 0; i < d->pages; i++) {
		void *page = pdf.get_page(doc, i);
		if (page) {
			pdf.page_size(page, &d->w[i], &d->h[i]);
			pdf.unref(page);
		}
	}
	pthread_mutex_init(&d->lock, NULL);
	return d;
}

static int64_t pdf_add(PdfDoc *d)
{
	pthread_mutex_lock(&table);
	int64_t i = 0;
	while (i < npdf_docs && pdf_docs[i])
		i++;
	if (i == npdf_docs) {
		pdf_docs = realloc(pdf_docs, sizeof *pdf_docs * (size_t)(npdf_docs + 1));
		npdf_docs++;
	}
	pdf_docs[i] = d;
	pthread_mutex_unlock(&table);
	return i + 1;
}

int64_t cby_pdf_open(const char *path)
{
	PdfDoc *d = pdf_read(path);
	if (!d)
		rt_panic(NULL, 0, 0, "%s", pdf_problem);
	return pdf_add(d);
}

int cby_pdf_can_open(const char *path)
{
	PdfDoc *d = pdf_read(path);
	if (!d)
		return 0;
	pdf.unref(d->doc);
	free(d->w);
	free(d->h);
	pthread_mutex_destroy(&d->lock);
	free(d);
	return 1;
}

/* why the last can_open said no ("" if it said yes) */
int64_t cby_pdf_problem(void) { return pdf_give(pdf_problem); }

void cby_pdf_close(int64_t id)
{
	PdfDoc *d = pdf_doc(id);
	pthread_mutex_lock(&table);
	pdf_docs[id - 1] = NULL;
	pthread_mutex_unlock(&table);
	pthread_mutex_lock(&d->lock);
	pdf.unref(d->doc);
	pthread_mutex_unlock(&d->lock);
	pthread_mutex_destroy(&d->lock);
	free(d->w);
	free(d->h);
	free(d);
}

int64_t cby_pdf_pages(int64_t id) { return pdf_doc(id)->pages; }

static void pdf_page_check(PdfDoc *d, int64_t page)
{
	if (page < 0 || page >= d->pages) {
		char what[96];
		snprintf(what, sizeof what, "there's no page %lld: this PDF's pages are 0 to %d", (long long)page, d->pages - 1);
		rt_panic(NULL, 0, 0, "%s", what);
	}
}

double cby_pdf_page_width(int64_t id, int64_t page)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	return d->w[page];
}

double cby_pdf_page_height(int64_t id, int64_t page)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	return d->h[page];
}

static int64_t pdf_text_of(char *t)
{
	int64_t s = pdf_give(t);
	if (t)
		pdf.g_free(t);
	return s;
}

int64_t cby_pdf_title(int64_t id)
{
	PdfDoc *d = pdf_doc(id);
	pthread_mutex_lock(&d->lock);
	char *t = pdf.doc_title ? pdf.doc_title(d->doc) : NULL;
	pthread_mutex_unlock(&d->lock);
	return pdf_text_of(t);
}

int64_t cby_pdf_author(int64_t id)
{
	PdfDoc *d = pdf_doc(id);
	pthread_mutex_lock(&d->lock);
	char *t = pdf.doc_author ? pdf.doc_author(d->doc) : NULL;
	pthread_mutex_unlock(&d->lock);
	return pdf_text_of(t);
}

/* a page drawn as a picture, scale pixels to a point, on white */
int64_t cby_pdf_page_picture(int64_t id, int64_t page, double scale)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	if (!(scale > 0))
		rt_panic(NULL, 0, 0, "%s", "a page is drawn at a scale more than 0 (1: a pixel to a point)");
	int w = (int)(d->w[page] * scale + 0.5), h = (int)(d->h[page] * scale + 0.5);
	if (w < 1)
		w = 1;
	if (h < 1)
		h = 1;
	if (w > 16384 || h > 16384)
		rt_panic(NULL, 0, 0, "%s", "a page drawn that big would be more than 16384 pixels across: a smaller scale");
	Picture *p = make(w, h);
	void *surface = pdf.surface_create(0 /* CAIRO_FORMAT_ARGB32 */, w, h);
	void *cr = pdf.cairo_create(surface);
	pdf.cairo_set_source_rgb(cr, 1, 1, 1);
	pdf.cairo_paint(cr);
	pdf.cairo_scale(cr, scale, scale);
	pthread_mutex_lock(&d->lock);
	void *pg = pdf.get_page(d->doc, (int)page);
	if (pg) {
		pdf.page_render(pg, cr);
		pdf.unref(pg);
	}
	pthread_mutex_unlock(&d->lock);
	pdf.cairo_destroy(cr);
	pdf.surface_flush(surface);
	/* (cairo's: a word a pixel, its blue first in memory on this computer, on white so opaque) */
	unsigned char *src = pdf.surface_data(surface);
	int stride = pdf.surface_stride(surface);
	for (int y = 0; y < h; y++) {
		const uint32_t *row = (const uint32_t *)(src + (size_t)y * (size_t)stride);
		uint8_t *out = p->px + (size_t)y * (size_t)w * 4;
		for (int x = 0; x < w; x++) {
			uint32_t v = row[x];
			out[x * 4] = (uint8_t)(v >> 16);
			out[x * 4 + 1] = (uint8_t)(v >> 8);
			out[x * 4 + 2] = (uint8_t)v;
			out[x * 4 + 3] = 255;
		}
	}
	pdf.surface_destroy(surface);
	return add(p);
}

/* drawn as big as fits in width by height, its shape kept */
int64_t cby_pdf_page_fitted(int64_t id, int64_t page, int64_t width, int64_t height)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	double pw = d->w[page] > 0 ? d->w[page] : 1, ph = d->h[page] > 0 ? d->h[page] : 1;
	double s = fmin((double)width / pw, (double)height / ph);
	return cby_pdf_page_picture(id, page, s > 0 ? s : 1);
}

int64_t cby_pdf_page_text(int64_t id, int64_t page)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	pthread_mutex_lock(&d->lock);
	void *pg = pdf.get_page(d->doc, (int)page);
	char *t = pg ? pdf.page_text(pg) : NULL;
	if (pg)
		pdf.unref(pg);
	pthread_mutex_unlock(&d->lock);
	return pdf_text_of(t);
}

/* ---- JSON text, built up */

typedef struct { char *s; size_t n, cap; } PdfOut;

static void pdf_put(PdfOut *o, const char *s, size_t n)
{
	if (o->n + n + 1 > o->cap) {
		o->cap = (o->n + n + 1) * 2;
		o->s = realloc(o->s, o->cap);
	}
	memcpy(o->s + o->n, s, n);
	o->n += n;
	o->s[o->n] = 0;
}

static void pdf_puts(PdfOut *o, const char *s) { pdf_put(o, s, strlen(s)); }

static void pdf_putf(PdfOut *o, const char *fmt, double a, double b, double c, double e)
{
	char buf[160];
	int n = snprintf(buf, sizeof buf, fmt, a, b, c, e);
	pdf_put(o, buf, (size_t)n);
}

static void pdf_put_string(PdfOut *o, const char *s)
{
	pdf_puts(o, "\"");
	for (const unsigned char *c = (const unsigned char *)(s ? s : ""); *c; c++) {
		if (*c == '"' || *c == '\\') {
			char e[2] = { '\\', (char)*c };
			pdf_put(o, e, 2);
		} else if (*c < 0x20) {
			char e[8];
			snprintf(e, sizeof e, "\\u%04x", *c);
			pdf_puts(o, e);
		} else
			pdf_put(o, (const char *)c, 1);
	}
	pdf_puts(o, "\"");
}

/* a box on a page, turned over to run down from its top: x, y, width, height */
static void pdf_put_box(PdfOut *o, const PdfRect *r, double page_h)
{
	double x1 = fmin(r->x1, r->x2), x2 = fmax(r->x1, r->x2);
	double y1 = fmin(r->y1, r->y2), y2 = fmax(r->y1, r->y2);
	pdf_putf(o, "\"x\":%.2f,\"y\":%.2f,\"width\":%.2f,\"height\":%.2f", x1, page_h - y2, x2 - x1, y2 - y1);
}

/* where an action goes: its page (-1: none), or its web address */
static void pdf_action_target(PdfDoc *d, void *action, int *page, const char **uri)
{
	*page = -1;
	*uri = NULL;
	if (!action)
		return;
	PdfActionAny *any = action;
	if (any->type == PDF_ACTION_URI) {
		*uri = ((PdfActionUri *)action)->uri;
	} else if (any->type == PDF_ACTION_GOTO_DEST) {
		PdfDest *dest = ((PdfActionGoto *)action)->dest;
		if (!dest)
			return;
		if (dest->type == PDF_DEST_NAMED && dest->named_dest && pdf.find_dest) {
			PdfDest *found = pdf.find_dest(d->doc, dest->named_dest);
			if (found) {
				*page = found->page_num - 1;
				if (pdf.dest_free)
					pdf.dest_free(found);
			}
		} else
			*page = dest->page_num - 1;
	}
}

/* where the words are on a page: a box each time they're there */
int64_t cby_pdf_find(int64_t id, int64_t page, const char *words)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	PdfOut o = { 0 };
	pdf_puts(&o, "[");
	if (words && *words) {
		pthread_mutex_lock(&d->lock);
		void *pg = pdf.get_page(d->doc, (int)page);
		PdfList *found = pg ? pdf.find_text(pg, words) : NULL;
		int first = 1;
		for (PdfList *l = found; l; l = l->next) {
			pdf_puts(&o, first ? "{" : ",{");
			first = 0;
			pdf_put_box(&o, l->data, d->h[page]);
			pdf_puts(&o, "}");
			if (pdf.rect_free)
				pdf.rect_free(l->data);
		}
		if (found)
			pdf.g_list_free(found);
		if (pg)
			pdf.unref(pg);
		pthread_mutex_unlock(&d->lock);
	}
	pdf_puts(&o, "]");
	int64_t j = cby_json_read(o.s);
	free(o.s);
	return j;
}

/* a page's links: a box each, with the page it goes to (-1 if it's a web
 * address) and the address ("" if it's a page) */
int64_t cby_pdf_links(int64_t id, int64_t page)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	PdfOut o = { 0 };
	pdf_puts(&o, "[");
	pthread_mutex_lock(&d->lock);
	void *pg = pdf.get_page(d->doc, (int)page);
	PdfList *links = pg ? pdf.link_mapping(pg) : NULL;
	int first = 1;
	for (PdfList *l = links; l; l = l->next) {
		PdfLinkMapping *m = l->data;
		int to;
		const char *uri;
		pdf_action_target(d, m->action, &to, &uri);
		if (to < 0 && !uri)
			continue;
		pdf_puts(&o, first ? "{" : ",{");
		first = 0;
		pdf_put_box(&o, &m->area, d->h[page]);
		pdf_putf(&o, ",\"page\":%.0f,\"address\":", (double)to, 0, 0, 0);
		pdf_put_string(&o, uri ? uri : "");
		pdf_puts(&o, "}");
	}
	if (links && pdf.free_link_mapping)
		pdf.free_link_mapping(links);
	if (pg)
		pdf.unref(pg);
	pthread_mutex_unlock(&d->lock);
	pdf_puts(&o, "]");
	int64_t j = cby_json_read(o.s);
	free(o.s);
	return j;
}

static void pdf_put_outline(PdfDoc *d, PdfOut *o, void *iter, int depth)
{
	int first = 1;
	do {
		void *action = pdf.index_action(iter);
		int to;
		const char *uri;
		pdf_action_target(d, action, &to, &uri);
		const char *title = action ? ((PdfActionAny *)action)->title : NULL;
		pdf_puts(o, first ? "{\"title\":" : ",{\"title\":");
		first = 0;
		pdf_put_string(o, title ? title : "");
		pdf_putf(o, ",\"page\":%.0f,\"inside\":[", (double)to, 0, 0, 0);
		void *child = depth < 16 ? pdf.index_child(iter) : NULL;
		if (child) {
			pdf_put_outline(d, o, child, depth + 1);
			pdf.index_free(child);
		}
		pdf_puts(o, "]}");
		if (action && pdf.action_free)
			pdf.action_free(action);
	} while (pdf.index_next(iter));
}

/* its contents (the outline a PDF can have): a list of {title, page, inside} */
int64_t cby_pdf_outline(int64_t id)
{
	PdfDoc *d = pdf_doc(id);
	PdfOut o = { 0 };
	pdf_puts(&o, "[");
	pthread_mutex_lock(&d->lock);
	void *iter = pdf.index_new ? pdf.index_new(d->doc) : NULL;
	if (iter && pdf.index_action && pdf.index_child && pdf.index_next && pdf.index_free) {
		pdf_put_outline(d, &o, iter, 0);
	}
	if (iter && pdf.index_free)
		pdf.index_free(iter);
	pthread_mutex_unlock(&d->lock);
	pdf_puts(&o, "]");
	int64_t j = cby_json_read(o.s);
	free(o.s);
	return j;
}

#endif /* not __ANDROID__ */
