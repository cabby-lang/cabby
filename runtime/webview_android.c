/* webview_android.c — the web library for gui windows on Android (`use web`
 * after `use gui`, lib/guiweb.hby), with Android's own WebView in place of
 * WPE WebKit (runtime/webview.c, on a computer).
 *
 * Each web.view is a WebView laid over SDL's surface, where the gui window
 * has its page (the gui library tells it, through page_source.h's place).
 * The WebViews live on Android's UI thread and the program on SDL's, so
 * this side asks CabbyWeb.java for things through JNI (CabbyActivity's
 * cabbyWebMake and cabbyWebCall, which post them to the UI thread), and
 * what a WebView says comes back as events (cabbyWebEvent, registered here)
 * that are queued and handed to the program's handlers as the window looks
 * for them (pump), on its own thread. What the program asks about a view
 * (its address, its title, whether it can go back) is what the events last
 * said.
 *
 * What Android's WebView doesn't do, as WebKit does: a private session
 * keeping its cookies apart (all of an app's views share one store; a
 * private view keeps nothing in its cache, at least), a proxy, whether a
 * page is playing sound. */

#include "page_source.h"

#include <dlfcn.h>
#include <jni.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------- gui.c's */

static int64_t (*host_window_of)(int64_t id);
static void (*host_call)(void *obj, void *fn, int64_t win);
static int64_t (*host_add_page)(int64_t box, void *page);
static int64_t (*host_add_page_beside)(int64_t id, void *page);
static void (*host_remove_page)(int64_t id);
static void (*host_focus)(int64_t id);

static void find_host(void)
{
	if (host_call)
		return;
	host_add_page = (int64_t (*)(int64_t, void *))dlsym(RTLD_DEFAULT, "cby_gui_add_page");
	host_add_page_beside = (int64_t (*)(int64_t, void *))dlsym(RTLD_DEFAULT, "cby_gui_add_page_beside");
	host_remove_page = (void (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_remove_page");
	host_focus = (void (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_focus_item");
	host_window_of = (int64_t (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_window_of");
	host_call = (void (*)(void *, void *, int64_t))dlsym(RTLD_DEFAULT, "cby_gui_call");
	if (!host_add_page || !host_add_page_beside || !host_remove_page || !host_focus || !host_window_of || !host_call) {
		fprintf(stderr, "web: the gui library isn't loaded (a web view goes in a gui window: use gui)\n");
		exit(1);
	}
}

/* ------------------------------------------------------------- Java's */

static JNIEnv *(*get_env)(void);
static jobject (*get_activity)(void);
static jmethodID m_make, m_call;

static void JNICALL web_event(JNIEnv *env, jclass cls, jint id, jstring what, jstring a, jstring b, jdouble n);

/* SDL's JNI, CabbyActivity's methods, and the event registered (once) */
static int java_ready(void)
{
	static int tried, ok;
	if (tried)
		return ok;
	tried = 1;
	void *sdl = dlopen("libSDL3.so", RTLD_NOW | RTLD_NOLOAD);
	get_env = sdl ? (JNIEnv * (*)(void)) dlsym(sdl, "SDL_GetAndroidJNIEnv") : NULL;
	get_activity = sdl ? (jobject(*)(void))dlsym(sdl, "SDL_GetAndroidActivity") : NULL;
	if (!get_env || !get_activity)
		return 0;
	JNIEnv *env = get_env();
	jobject act = get_activity();
	if (!env || !act)
		return 0;
	jclass cls = (*env)->GetObjectClass(env, act);
	m_make = (*env)->GetMethodID(env, cls, "cabbyWebMake", "(Z)I");
	m_call = (*env)->GetMethodID(env, cls, "cabbyWebCall",
				     "(ILjava/lang/String;Ljava/lang/String;Ljava/lang/String;D)Ljava/lang/String;");
	JNINativeMethod ev = { "cabbyWebEvent", "(ILjava/lang/String;Ljava/lang/String;Ljava/lang/String;D)V",
			       (void *)web_event };
	ok = m_make && m_call && (*env)->RegisterNatives(env, cls, &ev, 1) == 0;
	if ((*env)->ExceptionCheck(env))
		(*env)->ExceptionClear(env);
	(*env)->DeleteLocalRef(env, cls);
	(*env)->DeleteLocalRef(env, act);
	if (!ok)
		fprintf(stderr, "web: this app's activity has no web views (its classes.dex is older than Cabby: make android)\n");
	return ok;
}

/* Java's answer, kept here until the next (NULL: none) */
static char *answer;

static const char *jcall(int64_t id, const char *what, const char *a, const char *b, double n)
{
	if (!java_ready())
		return "";
	JNIEnv *env = get_env();
	jobject act = get_activity();
	jstring jw = (*env)->NewStringUTF(env, what);
	jstring ja = (*env)->NewStringUTF(env, a ? a : "");
	jstring jb = (*env)->NewStringUTF(env, b ? b : "");
	jstring r = (jstring)(*env)->CallObjectMethod(env, act, m_call, (jint)id, jw, ja, jb, (jdouble)n);
	if ((*env)->ExceptionCheck(env)) {
		(*env)->ExceptionClear(env);
		r = NULL;
	}
	free(answer);
	answer = NULL;
	if (r) {
		const char *s = (*env)->GetStringUTFChars(env, r, NULL);
		answer = strdup(s ? s : "");
		if (s)
			(*env)->ReleaseStringUTFChars(env, r, s);
		(*env)->DeleteLocalRef(env, r);
	}
	(*env)->DeleteLocalRef(env, jw);
	(*env)->DeleteLocalRef(env, ja);
	(*env)->DeleteLocalRef(env, jb);
	(*env)->DeleteLocalRef(env, act);
	return answer ? answer : "";
}

static int jmake(int private_)
{
	if (!java_ready())
		return 0;
	JNIEnv *env = get_env();
	jobject act = get_activity();
	int id = (*env)->CallIntMethod(env, act, m_make, (jboolean)(private_ != 0));
	if ((*env)->ExceptionCheck(env)) {
		(*env)->ExceptionClear(env);
		id = 0;
	}
	(*env)->DeleteLocalRef(env, act);
	return id;
}

/* ------------------------------------------------------------- events (any thread to SDL's) */

typedef struct Event {
	int id;
	char *what, *a, *b;
	double n;
	struct Event *next;
} Event;

static pthread_mutex_t queue_lock = PTHREAD_MUTEX_INITIALIZER;
static Event *queue_first, *queue_last;

static char *jdup(JNIEnv *env, jstring s)
{
	if (!s)
		return strdup("");
	const char *c = (*env)->GetStringUTFChars(env, s, NULL);
	char *d = strdup(c ? c : "");
	if (c)
		(*env)->ReleaseStringUTFChars(env, s, c);
	return d;
}

static void JNICALL web_event(JNIEnv *env, jclass cls, jint id, jstring what, jstring a, jstring b, jdouble n)
{
	(void)cls;
	Event *e = calloc(1, sizeof *e);
	e->id = id;
	e->what = jdup(env, what);
	e->a = jdup(env, a);
	e->b = jdup(env, b);
	e->n = n;
	pthread_mutex_lock(&queue_lock);
	if (queue_last)
		queue_last->next = e;
	else
		queue_first = e;
	queue_last = e;
	pthread_mutex_unlock(&queue_lock);
}

/* ------------------------------------------------------------- views */

typedef struct Handler {
	void *obj, *fn;
} Handler;

typedef struct View {
	CbyPageSource src;
	int jid;               /* CabbyWeb's number for it */
	int64_t gid;           /* its id in gui.c's table */
	int64_t session;
	Handler changed, loaded, open, ask, message;
	Handler opened_view, closing;
	int64_t last_opened;
	char *address, *title, *wanted, *message_text, *asked, *asked_by, *icon;
	double progress, zoom;
	int loading, can_back, can_forward, insecure, crashed, found, finding;
	int using_camera, using_microphone, muted;
	int px, py, pw, ph, placed;   /* where it was last said to be */
	int shown, closed;
	int dirty;                    /* its on_change, at the end of this look */
} View;

/* (each kept where it is: gui.c holds a pointer to its src) */
static View **views;
static int nviews;

static View *view(int64_t id)
{
	if (id < 1 || id > nviews) {
		fprintf(stderr, "web: a view used before it was added to a window\n");
		exit(1);
	}
	return views[id - 1];
}

static int64_t view_of_java(int jid)
{
	for (int i = 0; i < nviews; i++)
		if (views[i]->jid == jid)
			return i + 1;
	return 0;
}

static int64_t calling;

static void call(int64_t id, Handler h)
{
	if (!h.fn)
		return;
	int64_t was = calling;
	calling = id;
	host_call(h.obj, h.fn, host_window_of(view(id)->gid));
	calling = was;
}

int cby_page_is_calling(int64_t id) { return calling == id; }

static void set_str(char **p, const char *s)
{
	free(*p);
	*p = strdup(s ? s : "");
}

/* ---- downloads (Android's download manager has them) */

typedef struct Download {
	long long n;
	char *name, *path, *address;
	long long received, size;
	int done, failed, cancelled;
} Download;

static Download *downloads;
static int ndownloads;
static Handler on_download;

static void download_poll(void)
{
	static int every;
	if (++every % 30)
		return;   /* (about twice a second) */
	int changed = 0;
	for (int i = 0; i < ndownloads; i++) {
		Download *d = &downloads[i];
		if (d->done || d->failed || d->cancelled)
			continue;
		long long got = 0, size = 0;
		int st = 0;
		if (sscanf(jcall(0, "download_state", "", "", (double)d->n), "%lld %lld %d", &got, &size, &st) != 3)
			continue;
		if (got != d->received || size != d->size || st) {
			d->received = got;
			d->size = size;
			d->done = st == 1;
			d->failed = st == 2;
			d->cancelled = st == 3;
			changed = 1;
		}
	}
	if (changed && on_download.fn)
		host_call(on_download.obj, on_download.fn, 0);
}

/* what the WebViews said, handed to the program (SDL's thread, from the
 * window's look); the same for every view */
static void pump(void)
{
	pthread_mutex_lock(&queue_lock);
	Event *e = queue_first;
	queue_first = queue_last = NULL;
	pthread_mutex_unlock(&queue_lock);
	while (e) {
		Event *next = e->next;
		int64_t id = e->id ? view_of_java(e->id) : 0;
		if (!strcmp(e->what, "download")) {
			downloads = realloc(downloads, sizeof *downloads * (size_t)(ndownloads + 1));
			Download *d = &downloads[ndownloads++];
			memset(d, 0, sizeof *d);
			d->n = (long long)e->n;
			d->name = strdup(e->a);
			char *nl = strchr(e->b, '\n');
			d->address = strdup(nl ? nl + 1 : "");
			if (nl)
				*nl = 0;
			d->path = strdup(e->b);
			if (on_download.fn)
				host_call(on_download.obj, on_download.fn, 0);
		} else if (id && !view(id)->closed) {
			View *v = view(id);
			const char *w = e->what;
			if ((!strcmp(w, "address") || !strcmp(w, "started")) && !strncmp(e->a, "data:", 5)) {
				free(e->a);
				e->a = strdup("about:blank");   /* (the program's own page) */
			}
			if (!strcmp(w, "address")) {
				if (strcmp(v->address ? v->address : "", e->a)) {
					set_str(&v->address, e->a);
					v->dirty = 1;
				}
			} else if (!strcmp(w, "title")) {
				set_str(&v->title, e->a);
				v->dirty = 1;
			} else if (!strcmp(w, "progress")) {
				v->progress = e->n;
				v->dirty = 1;
			} else if (!strcmp(w, "history")) {
				int nb = ((int)e->n & 1) != 0, nf = ((int)e->n & 2) != 0;
				if (nb != v->can_back || nf != v->can_forward) {
					v->can_back = nb;
					v->can_forward = nf;
					v->dirty = 1;
				}
			} else if (!strcmp(w, "started")) {
				v->loading = 1;
				v->insecure = 0;
				v->crashed = 0;
				v->using_camera = v->using_microphone = 0;
				set_str(&v->address, e->a);
				v->dirty = 1;
			} else if (!strcmp(w, "loaded")) {
				v->loading = 0;
				v->progress = 1;
				call(id, v->loaded);
				v = view(id);
				v->dirty = 1;
			} else if (!strcmp(w, "insecure")) {
				v->insecure = 1;
				v->dirty = 1;
			} else if (!strcmp(w, "crashed")) {
				v->crashed = 1;
				v->loading = 0;
				v->dirty = 1;
			} else if (!strcmp(w, "found")) {
				v->found = v->finding ? (int)e->n : 0;
				v->dirty = 1;
			} else if (!strcmp(w, "icon")) {
				set_str(&v->icon, e->a);
				v->dirty = 1;
			} else if (!strcmp(w, "using_camera")) {
				v->using_camera = 1;
				v->dirty = 1;
			} else if (!strcmp(w, "using_microphone")) {
				v->using_microphone = 1;
				v->dirty = 1;
			} else if (!strcmp(w, "changed")) {
				v->dirty = 1;
			} else if (!strcmp(w, "focused")) {
				host_focus(v->gid);   /* (touched: the window's focus on it too) */
			} else if (!strcmp(w, "wanted")) {
				set_str(&v->wanted, e->a);
				call(id, v->open);
			} else if (!strcmp(w, "message")) {
				set_str(&v->message_text, e->a);
				call(id, v->message);
			} else if (!strcmp(w, "ask")) {
				set_str(&v->asked, e->a);
				set_str(&v->asked_by, e->b);
				if (v->ask.fn)
					call(id, v->ask);
				else
					jcall(v->jid, "answer", "", "", 0);   /* (no one to ask: no) */
			} else if (!strcmp(w, "close")) {
				call(id, v->closing);
			} else if (!strcmp(w, "opened")) {
				int64_t nid = 0;
				extern int64_t cby_page_adopt(int jid, int64_t beside, int64_t sess);
				nid = cby_page_adopt((int)e->n, v->gid, v->session);
				v = view(id);
				v->last_opened = nid;
				call(id, v->opened_view);
			}
		}
		free(e->what);
		free(e->a);
		free(e->b);
		free(e);
		e = next;
	}
	for (int64_t id = 1; id <= nviews; id++)
		if (views[id - 1]->dirty && !views[id - 1]->closed) {
			views[id - 1]->dirty = 0;
			call(id, views[id - 1]->changed);
		}
	download_poll();
}

/* ---- what gui.c asks of a page (page_source.h) */

static const uint8_t *src_picture(void *self, int *w, int *h)
{
	(void)self;
	*w = *h = 0;
	return NULL;   /* (the WebView shows itself) */
}

static int64_t src_serial(void *self)
{
	(void)self;
	return 0;
}

static void src_resize(void *self, int w, int h, double scale) { (void)self, (void)w, (void)h, (void)scale; }

static void src_shown(void *self, int on)
{
	View *v = self;
	v->shown = on;
	if (!v->closed)
		jcall(v->jid, "shown", "", "", on);
}

/* the window's keys given to the page, or taken back (the WebView's
 * Android focus, to SDL's surface) */
static void src_focus(void *self, int in)
{
	View *v = self;
	if (!v->closed)
		jcall(v->jid, in ? "focus" : "unfocus", "", "", 0);
}

static void src_place(void *self, int x, int y, int w, int h)
{
	View *v = self;
	if (v->closed || (v->placed && x == v->px && y == v->py && w == v->pw && h == v->ph))
		return;
	v->placed = 1;
	v->px = x, v->py = y, v->pw = w, v->ph = h;
	char where[96];
	snprintf(where, sizeof where, "%d %d %d %d", x, y, w, h);
	jcall(v->jid, "place", where, "", 0);
}

/* (the mouse, the keys and the window's own dialogs: the WebView has its own) */
static void src_pointer(void *self, int what, double x, double y, int button, unsigned mods, int clicks)
{
	(void)self, (void)what, (void)x, (void)y, (void)button, (void)mods, (void)clicks;
}
static void src_scroll(void *self, double x, double y, double dx, double dy, unsigned mods)
{
	(void)self, (void)x, (void)y, (void)dx, (void)dy, (void)mods;
}
static void src_key(void *self, int down, uint32_t keysym, uint32_t keycode, unsigned mods)
{
	(void)self, (void)down, (void)keysym, (void)keycode, (void)mods;
}
static void src_chosen(void *self, int index) { (void)self, (void)index; }
static void src_answered(void *self, int yes) { (void)self, (void)yes; }
static void src_file(void *self, const char *path) { (void)self, (void)path; }
static void src_prompted(void *self, const char *text) { (void)self, (void)text; }
static void src_insert(void *self, const char *text) { (void)self, (void)text; }

static int64_t new_view(int jid, int64_t sess, int64_t box, int64_t beside)
{
	find_host();
	View *v = calloc(1, sizeof *v);
	v->jid = jid;
	v->session = sess;
	v->zoom = 1;
	v->src = (CbyPageSource){ .magic = CBY_PAGE_MAGIC, .self = v, .pump = pump, .picture = src_picture,
				  .serial = src_serial, .resize = src_resize, .shown = src_shown, .focus = src_focus,
				  .pointer = src_pointer, .scroll = src_scroll, .key = src_key, .chosen = src_chosen,
				  .answered = src_answered, .file = src_file, .prompted = src_prompted, .insert = src_insert,
				  .place = src_place };
	views = realloc(views, sizeof *views * (size_t)(nviews + 1));
	views[nviews++] = v;
	int64_t id = nviews;
	v->gid = beside ? host_add_page_beside(beside, &v->src) : host_add_page(box, &v->src);
	return id;
}

/* a view a page opened (CabbyWeb made its WebView already), beside its opener */
int64_t cby_page_adopt(int jid, int64_t beside, int64_t sess) { return new_view(jid, sess, 0, beside); }

/* ------------------------------------------------------------- sessions */

static int private_sessions[64];   /* [i]: session i is private */
static int nsessions = 1;

void cby_page_set_storage(const char *name) { (void)name; }   /* (one store for the app's views) */

int64_t cby_page_private_session(void)
{
	if (nsessions >= 64)
		return 1;
	private_sessions[nsessions] = 1;
	return nsessions++;
}

void cby_page_session_set_proxy(int64_t id, const char *proxy) { (void)id, (void)proxy; }
int cby_page_session_private(int64_t id) { return id > 0 && id < nsessions && private_sessions[id]; }
void cby_page_session_set_other_sites_cookies(int64_t id, int allow) { (void)id, (void)allow; }
void cby_page_session_forget(int64_t id)
{
	(void)id;
	jcall(0, "forget", "", "", 0);
}

/* ------------------------------------------------------------- views, for the program */

int64_t cby_page_add_view(int64_t box, int64_t sess)
{
	find_host();
	int jid = jmake(cby_page_session_private(sess));
	return new_view(jid, sess, box, 0);
}

void cby_page_close(int64_t id)
{
	View *v = view(id);
	if (v->closed)
		return;
	v->changed = v->loaded = v->open = v->ask = v->message = v->opened_view = v->closing = (Handler){ NULL, NULL };
	jcall(v->jid, "close", "", "", 0);
	v->closed = 1;
	host_remove_page(v->gid);
}

int64_t cby_page_widget(int64_t id) { return view(id)->gid; }

void cby_page_go(int64_t id, const char *address)
{
	View *v = view(id);
	set_str(&v->address, address);
	v->loading = 1;
	jcall(v->jid, "go", address, "", 0);
}

void cby_page_show_html(int64_t id, const char *html, const char *base)
{
	View *v = view(id);
	set_str(&v->address, base && *base ? base : "about:blank");   /* (at once, as WebKit has it) */
	jcall(v->jid, "html", html, base, 0);
}
void cby_page_back(int64_t id) { jcall(view(id)->jid, "back", "", "", 0); }
void cby_page_forward(int64_t id) { jcall(view(id)->jid, "forward", "", "", 0); }
void cby_page_reload(int64_t id) { jcall(view(id)->jid, "reload", "", "", 0); }
void cby_page_reload_fresh(int64_t id) { jcall(view(id)->jid, "reload_fresh", "", "", 0); }
void cby_page_stop(int64_t id)
{
	view(id)->loading = 0;
	jcall(view(id)->jid, "stop", "", "", 0);
}
int cby_page_can_go_back(int64_t id) { return view(id)->can_back; }
int cby_page_can_go_forward(int64_t id) { return view(id)->can_forward; }
int cby_page_loading(int64_t id) { return view(id)->loading; }
double cby_page_progress(int64_t id) { return view(id)->progress; }
int cby_page_crashed(int64_t id) { return view(id)->crashed; }
int64_t cby_page_session_of(int64_t id) { return view(id)->session; }
void cby_page_set_zoom(int64_t id, double z)
{
	view(id)->zoom = z;
	jcall(view(id)->jid, "zoom", "", "", z);
}
double cby_page_zoom(int64_t id) { return view(id)->zoom; }
void cby_page_focus(int64_t id) { host_focus(view(id)->gid); }
int cby_page_secure(int64_t id)
{
	View *v = view(id);
	return v->address && !strncmp(v->address, "https://", 8) && !v->insecure;
}
int cby_page_playing_sound(int64_t id) { (void)id; return 0; }
void cby_page_set_muted(int64_t id, int on)
{
	view(id)->muted = on;
	jcall(view(id)->jid, "muted", "", "", on);
}
int cby_page_muted(int64_t id) { return view(id)->muted; }
int cby_page_sharing_screen(int64_t id) { (void)id; return 0; }
int cby_page_using_camera(int64_t id) { return view(id)->using_camera; }
int cby_page_using_microphone(int64_t id) { return view(id)->using_microphone; }
void cby_page_stop_sharing(int64_t id)
{
	/* (the page's own streams stopped, by its script) */
	View *v = view(id);
	jcall(v->jid, "run",
	      "document.querySelectorAll('video,audio').forEach(function(e){var s=e.srcObject;"
	      "if(s&&s.getTracks)s.getTracks().forEach(function(t){t.stop()})})",
	      "", 0);
	v->using_camera = v->using_microphone = 0;
}
void cby_page_snapshot(int64_t id, const char *path, int64_t width) { jcall(view(id)->jid, "snapshot", path, "", (double)width); }
void cby_page_answer(int64_t id, int yes) { jcall(view(id)->jid, "answer", "", "", yes); }

void cby_page_find(int64_t id, const char *text)
{
	View *v = view(id);
	v->finding = text && *text;
	if (!v->finding)
		v->found = 0;
	jcall(v->jid, "find", text, "", 0);
}
void cby_page_find_next(int64_t id) { jcall(view(id)->jid, "find_next", "", "", 0); }
void cby_page_find_previous(int64_t id) { jcall(view(id)->jid, "find_previous", "", "", 0); }
int cby_page_found(int64_t id) { return view(id)->found; }
void cby_page_add_script(int64_t id, const char *js) { jcall(view(id)->jid, "script", js, "", 0); }
void cby_page_run_script(int64_t id, const char *js) { jcall(view(id)->jid, "run", js, "", 0); }

int cby_page_save_icon(int64_t id, const char *path)
{
	View *v = view(id);
	if (!v->icon || !*v->icon)
		return 0;
	FILE *in = fopen(v->icon, "rb");
	if (!in)
		return 0;
	FILE *out = fopen(path, "wb");
	if (!out) {
		fclose(in);
		return 0;
	}
	char buf[8192];
	size_t n;
	int ok = 1;
	while ((n = fread(buf, 1, sizeof buf, in)) > 0)
		if (fwrite(buf, 1, n, out) != n)
			ok = 0;
	fclose(in);
	if (fclose(out) != 0)
		ok = 0;
	return ok;
}

void cby_page_on_change(int64_t id, void *obj, void *fn) { view(id)->changed = (Handler){ obj, fn }; }
void cby_page_on_loaded(int64_t id, void *obj, void *fn) { view(id)->loaded = (Handler){ obj, fn }; }
void cby_page_on_open(int64_t id, void *obj, void *fn)
{
	view(id)->open = (Handler){ obj, fn };
	jcall(view(id)->jid, "open_handler", "", "", fn != NULL);
}
void cby_page_on_ask(int64_t id, void *obj, void *fn) { view(id)->ask = (Handler){ obj, fn }; }
void cby_page_on_message(int64_t id, void *obj, void *fn) { view(id)->message = (Handler){ obj, fn }; }
void cby_page_on_new_view(int64_t id, void *obj, void *fn)
{
	view(id)->opened_view = (Handler){ obj, fn };
	jcall(view(id)->jid, "new_views", "", "", fn != NULL);
}
void cby_page_on_close(int64_t id, void *obj, void *fn) { view(id)->closing = (Handler){ obj, fn }; }
int64_t cby_page_last_opened(int64_t id) { return view(id)->last_opened; }

/* ------------------------------------------------------------- text out */

static char *out;

static int64_t give(const char *s)
{
	free(out);
	out = strdup(s ? s : "");
	return (int64_t)strlen(out);
}

int64_t cby_page_text(int64_t id, const char *what)
{
	View *v = view(id);
	if (!strcmp(what, "address"))
		return give(v->address);
	if (!strcmp(what, "title"))
		return give(v->title);
	if (!strcmp(what, "wanted"))
		return give(v->wanted);
	if (!strcmp(what, "message"))
		return give(v->message_text);
	if (!strcmp(what, "asked"))
		return give(v->asked);
	if (!strcmp(what, "asked_by"))
		return give(v->asked_by);
	return give("");
}

char cby_page_char(int64_t i) { return out[i]; }

/* ------------------------------------------------------------- downloads, for the program */

static Download *dl(int64_t i)
{
	if (i < 0 || i >= ndownloads) {
		fprintf(stderr, "web: no download %lld\n", (long long)i);
		exit(1);
	}
	return &downloads[i];
}

void cby_page_on_download(void *obj, void *fn) { on_download = (Handler){ obj, fn }; }
int cby_page_downloads(void) { return ndownloads; }
int64_t cby_page_download_name(int64_t i) { return give(dl(i)->name); }
int64_t cby_page_download_path(int64_t i) { return give(dl(i)->path); }
double cby_page_download_progress(int64_t i)
{
	Download *d = dl(i);
	return d->done ? 1.0 : d->size > 0 ? (double)d->received / (double)d->size : 0.0;
}
int cby_page_download_done(int64_t i) { return dl(i)->done; }
int cby_page_download_failed(int64_t i) { return dl(i)->failed; }
void cby_page_download_cancel(int64_t i)
{
	Download *d = dl(i);
	jcall(0, "download_cancel", "", "", (double)d->n);
	d->cancelled = 1;
}
int cby_page_download_cancelled(int64_t i) { return dl(i)->cancelled; }
int64_t cby_page_download_address(int64_t i) { return give(dl(i)->address); }
int64_t cby_page_download_received(int64_t i) { return dl(i)->received; }
int64_t cby_page_download_size(int64_t i) { return dl(i)->size; }
