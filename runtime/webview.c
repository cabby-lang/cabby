/* webview.c — the C side of Cabby's `web` library (`use web`): web pages in
 * a gtk window, drawn by WebKitGTK, the engine GNOME Web is built on (the
 * same WebKit as Safari's).
 *
 * A view is a WebKitWebView, put in a window, row or column by gtk.c (as
 * its own widgets are: cby_gtk_add_widget), so the program's gtk.widget
 * methods work on it too. What happens in it (its title or address
 * changes, a page has loaded, it asks for the screen) calls the program's
 * handlers through gtk.c's cby_gtk_call. gtk.c's three functions are found
 * by name, as the gtk library is always there with this one (`use web`
 * uses gtk), and so neither library has to be linked before the other.
 *
 * Sessions: where a view keeps its cookies, logins, caches and storage. The
 * usual one is kept on disk (under ~/.local/share/<name>, ~/.cache/<name>);
 * a private one only in memory, gone when the program ends, its views
 * sharing it with each other and nothing with the usual one. Each session
 * may have a proxy of its own (a VPN's, or Tor's), so a private window's
 * pages can go a way the rest don't.
 *
 * Screen sharing, the camera and the microphone are turned on (the page
 * still has to ask, and the program says yes or no): sharing the screen
 * goes through the desktop portal and PipeWire, which a Wayland desktop
 * (Cabpatch) gives it.
 *
 * Built a second time with CABBY_WEB_WPE, it's the web library for gui
 * windows (`use web` after `use gui`): the same WebKit, in WPE (WebKit for
 * things without a desktop of their own; 2.52 or later, with its WPE
 * Platform). There each page is drawn off screen, on WPE's headless
 * display, and handed to gui.c as a CbyPageSource (page_source.h): gui.c
 * shows its picture and hands back the mouse and the keys. Everything else
 * is as with WebKitGTK: WebKit's API is the same in both. */
#ifdef CABBY_WEB_WPE
#include <wpe/webkit.h>
#include <wpe/wpe-platform.h>
#include <wpe/headless/wpe-headless.h>
#include "page_source.h"
#else
#include <webkit/webkit.h>
#endif
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* ------------------------------------------------------------- gtk.c's (or gui.c's) */

static int64_t (*host_window_of)(int64_t id);
static void (*host_call)(void *obj, void *fn, int64_t win);
#ifdef CABBY_WEB_WPE
static int64_t (*host_add_page)(int64_t box, void *page);
static int64_t (*host_add_page_beside)(int64_t id, void *page);
static void (*host_remove_page)(int64_t id);
static void (*host_focus)(int64_t id);
static const char *(*host_clipboard)(void);
static void (*host_set_clipboard)(const char *text);
static void (*host_menu)(int64_t id, const char *const *labels, const char *off, int n, int selected, int x, int y, int w,
			 int h);
static void (*host_menu_close)(int64_t id);
static void (*host_dialog)(int64_t id, int ask, const char *text);
static void (*host_file)(int64_t id);
static void (*host_cursor)(int64_t id, const char *name);
static void (*host_prompt)(int64_t id, const char *text, const char *initial);

static void find_host(void)
{
	if (host_call)
		return;
	host_add_page = (int64_t (*)(int64_t, void *))dlsym(RTLD_DEFAULT, "cby_gui_add_page");
	host_add_page_beside = (int64_t (*)(int64_t, void *))dlsym(RTLD_DEFAULT, "cby_gui_add_page_beside");
	host_remove_page = (void (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_remove_page");
	host_focus = (void (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_focus_item");
	host_clipboard = (const char *(*)(void))dlsym(RTLD_DEFAULT, "cby_gui_page_clipboard");
	host_set_clipboard = (void (*)(const char *))dlsym(RTLD_DEFAULT, "cby_gui_set_clipboard");
	host_menu = (void (*)(int64_t, const char *const *, const char *, int, int, int, int, int, int))dlsym(RTLD_DEFAULT,
														  "cby_gui_page_menu");
	host_menu_close = (void (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_page_menu_close");
	host_dialog = (void (*)(int64_t, int, const char *))dlsym(RTLD_DEFAULT, "cby_gui_page_dialog");
	host_file = (void (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_page_file");
	host_cursor = (void (*)(int64_t, const char *))dlsym(RTLD_DEFAULT, "cby_gui_page_cursor");
	host_prompt = (void (*)(int64_t, const char *, const char *))dlsym(RTLD_DEFAULT, "cby_gui_page_prompt");
	host_window_of = (int64_t (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_window_of");
	host_call = (void (*)(void *, void *, int64_t))dlsym(RTLD_DEFAULT, "cby_gui_call");
	if (!host_add_page || !host_add_page_beside || !host_remove_page || !host_focus || !host_clipboard ||
	    !host_set_clipboard || !host_window_of || !host_call || !host_menu || !host_menu_close || !host_dialog || !host_file ||
	    !host_cursor || !host_prompt) {
		fprintf(stderr, "web: the gui library isn't loaded (a web view goes in a gui window: use gui)\n");
		exit(1);
	}
}
#else
static int64_t (*gtk_add_widget)(int64_t box, void *widget);
static int64_t (*gtk_add_widget_beside)(int64_t id, void *widget);

static void find_host(void)
{
	if (host_call)
		return;
	gtk_add_widget = (int64_t (*)(int64_t, void *))dlsym(RTLD_DEFAULT, "cby_gtk_add_widget");
	gtk_add_widget_beside = (int64_t (*)(int64_t, void *))dlsym(RTLD_DEFAULT, "cby_gtk_add_widget_beside");
	host_window_of = (int64_t (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gtk_window_of");
	host_call = (void (*)(void *, void *, int64_t))dlsym(RTLD_DEFAULT, "cby_gtk_call");
	if (!gtk_add_widget || !gtk_add_widget_beside || !host_window_of || !host_call) {
		fprintf(stderr, "web: the gtk library isn't loaded (a web view goes in a gtk window: use gtk)\n");
		exit(1);
	}
}
#endif

typedef struct Handler {
	void *obj, *fn;
} Handler;

/* ------------------------------------------------------------- sessions */

typedef struct Session {
	WebKitNetworkSession *s;
	int private_;
} Session;

static Session *sessions;   /* [0]: the usual one, made when first needed */
static int nsessions;
static char *storage_name;

static void download_started(WebKitNetworkSession *s, WebKitDownload *d, gpointer data);

static void session_setup(WebKitNetworkSession *s)
{
	/* (the trackers that follow people from site to site: kept apart) */
	webkit_network_session_set_itp_enabled(s, TRUE);
	WebKitWebsiteDataManager *m = webkit_network_session_get_website_data_manager(s);
	webkit_website_data_manager_set_favicons_enabled(m, TRUE);
	g_signal_connect(s, "download-started", G_CALLBACK(download_started), NULL);
}

static Session *session(int64_t id)
{
	if (nsessions == 0) {
		sessions = calloc(16, sizeof *sessions);
		nsessions = 1;
	}
	if (id == 0 && !sessions[0].s) {
		const char *name = storage_name ? storage_name : "cabby-web";
		char *data = g_build_filename(g_get_user_data_dir(), name, NULL);
		char *cache = g_build_filename(g_get_user_cache_dir(), name, NULL);
		sessions[0].s = webkit_network_session_new(data, cache);
		g_free(data);
		g_free(cache);
		/* cookies kept between runs, as a browser does */
		char *jar = g_build_filename(g_get_user_data_dir(), name, "cookies.sqlite", NULL);
		webkit_cookie_manager_set_persistent_storage(webkit_network_session_get_cookie_manager(sessions[0].s),
							     jar, WEBKIT_COOKIE_PERSISTENT_STORAGE_SQLITE);
		g_free(jar);
		session_setup(sessions[0].s);
	}
	if (id < 0 || id >= nsessions || !sessions[id].s) {
		fprintf(stderr, "web: no such session\n");
		exit(1);
	}
	return &sessions[id];
}

/* where the usual session keeps what it keeps: ~/.local/share/<name> and
 * ~/.cache/<name> (before the first view's made) */
void cby_page_set_storage(const char *name)
{
	free(storage_name);
	storage_name = strdup(name);
}

/* a private session: in memory only */
int64_t cby_page_private_session(void)
{
	session(0);
	if (nsessions % 16 == 0)
		sessions = realloc(sessions, sizeof *sessions * (size_t)(nsessions + 16));
	sessions[nsessions] = (Session){ webkit_network_session_new_ephemeral(), 1 };
	session_setup(sessions[nsessions].s);
	return nsessions++;
}

/* pages fetched through a proxy: "socks5://127.0.0.1:1080" (a VPN's own,
 * or Tor's: "socks5://127.0.0.1:9050"), "http://host:port"; "" the
 * system's way again */
void cby_page_session_set_proxy(int64_t id, const char *proxy)
{
	Session *s = session(id);
	if (!*proxy) {
		webkit_network_session_set_proxy_settings(s->s, WEBKIT_NETWORK_PROXY_MODE_DEFAULT, NULL);
		return;
	}
	const char *none[] = { "localhost", "127.0.0.1", "::1", NULL };
	WebKitNetworkProxySettings *p = webkit_network_proxy_settings_new(proxy, none);
	webkit_network_session_set_proxy_settings(s->s, WEBKIT_NETWORK_PROXY_MODE_CUSTOM, p);
	webkit_network_proxy_settings_free(p);
}

int cby_page_session_private(int64_t id) { return session(id)->private_; }

/* cookies (and storage) of sites shown inside another one, as a page's
 * embedded parts: kept apart from trackers (the usual way: Intelligent
 * Tracking Prevention, and no cookies but the page's own site's), or
 * allowed, for sites that won't work without them (an embedded sign-in, a
 * preview from another address) */
void cby_page_session_set_other_sites_cookies(int64_t id, int allow)
{
	Session *s = session(id);
	webkit_network_session_set_itp_enabled(s->s, allow ? FALSE : TRUE);
	webkit_cookie_manager_set_accept_policy(webkit_network_session_get_cookie_manager(s->s),
						allow ? WEBKIT_COOKIE_POLICY_ACCEPT_ALWAYS : WEBKIT_COOKIE_POLICY_ACCEPT_NO_THIRD_PARTY);
}

/* everything a session keeps (cookies, caches, storage, logins) forgotten */
void cby_page_session_forget(int64_t id)
{
	WebKitWebsiteDataManager *m = webkit_network_session_get_website_data_manager(session(id)->s);
	webkit_website_data_manager_clear(m, WEBKIT_WEBSITE_DATA_ALL, 0, NULL, NULL, NULL);
}

/* ------------------------------------------------------------- views */

#ifdef CABBY_WEB_WPE
typedef struct Page Page;
#endif

typedef struct View {
	WebKitWebView *v;
#ifdef CABBY_WEB_WPE
	Page *page;            /* what gui.c shows (kept where it is: views move) */
	uint8_t *icon;         /* the site's icon, BGRA as WebKit gives it (premultiplied) */
	int icon_w, icon_h;
#endif
	int64_t gid;           /* its id in gtk.c's table */
	int64_t session;
	Handler changed, loaded, open, ask, message;
	Handler opened_view, closing;   /* a page it opened (a pop-up); the page closing itself */
	int64_t last_opened;            /* the view of the page it opened last */
	char *wanted;          /* the address a link or script wanted opened in a new tab */
	char *message_text;    /* the last message a page's script sent */
	char *asked, *asked_by;
	WebKitPermissionRequest *pending;
	unsigned found;        /* how many times what's being found is on the page */
	int finding;
	int crashed;
	int loaded_once;
} View;

static View *views;
static int nviews;

static View *view(int64_t id)
{
	if (id < 1 || id > nviews) {
		fprintf(stderr, "web: a view used before it was added to a window\n");
		exit(1);
	}
	return &views[id - 1];
}

static int64_t calling;   /* the view whose handler is running (0: none) */

/* (a handler may add views, which moves them: v isn't used after) */
static void call(View *v, Handler *h)
{
	if (!h->fn)
		return;
	int64_t was = calling;
	calling = (v - views) + 1;
	host_call(h->obj, h->fn, host_window_of(v->gid));
	calling = was;
}

/* whether the handler running is this view's (one handler for many tabs) */
int cby_page_is_calling(int64_t id) { return calling == id; }

static void set_str(char **p, const char *s)
{
	free(*p);
	*p = strdup(s ? s : "");
}

static void changed(GObject *o, GParamSpec *ps, gpointer data)
{
	(void)o;
	(void)ps;
	View *v = view((int64_t)(intptr_t)data);
	call(v, &v->changed);
}

static void list_changed(WebKitBackForwardList *l, WebKitBackForwardListItem *added, gpointer removed, gpointer data)
{
	(void)l;
	(void)added;
	(void)removed;
	View *v = view((int64_t)(intptr_t)data);
	call(v, &v->changed);
}

#ifdef CABBY_WEB_WPE
static void ask_icon(int64_t id);
#endif

static void load_changed(WebKitWebView *w, WebKitLoadEvent ev, gpointer data)
{
	(void)w;
	View *v = view((int64_t)(intptr_t)data);
	if (ev == WEBKIT_LOAD_STARTED)
		v->crashed = 0;
#ifdef CABBY_WEB_WPE
	if (ev == WEBKIT_LOAD_COMMITTED || ev == WEBKIT_LOAD_FINISHED)
		ask_icon((int64_t)(intptr_t)data);
#endif
	if (ev == WEBKIT_LOAD_FINISHED) {
		v->loaded_once = 1;
		call(v, &v->loaded);
		v = view((int64_t)(intptr_t)data);   /* (the handler may have added views: they move) */
	}
	call(v, &v->changed);
}

/* a link (or a script) that wants a new tab: the program's to open */
static void wants(View *v, WebKitNavigationAction *a)
{
	WebKitURIRequest *r = webkit_navigation_action_get_request(a);
	set_str(&v->wanted, webkit_uri_request_get_uri(r));
	call(v, &v->open);
}

static gboolean decide(WebKitWebView *w, WebKitPolicyDecision *d, WebKitPolicyDecisionType type, gpointer data)
{
	(void)w;
	View *v = view((int64_t)(intptr_t)data);
	if (type == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION) {
		if (v->opened_view.fn)
			return FALSE;   /* (on to "create": a view of its own, still the opener's) */
		wants(v, webkit_navigation_policy_decision_get_navigation_action(WEBKIT_NAVIGATION_POLICY_DECISION(d)));
		webkit_policy_decision_ignore(d);
		return TRUE;
	}
	if (type == WEBKIT_POLICY_DECISION_TYPE_RESPONSE &&
	    !webkit_response_policy_decision_is_mime_type_supported(WEBKIT_RESPONSE_POLICY_DECISION(d))) {
		webkit_policy_decision_download(d);   /* (what it can't show is saved) */
		return TRUE;
	}
	return FALSE;
}

static int64_t setup_view(WebKitWebView *w, int64_t sess, int64_t gid);

/* a page opening another (a link to a new tab, a sign-in's pop-up): with
 * on_new_view, a view of its own, beside it, still its opener's (a sign-in
 * with Google answers its opener, then closes itself), handed to the
 * program; without, its address for on_open; without either, nothing */
#ifdef CABBY_WEB_WPE
static WPEDisplay *the_display(void);
static int64_t add_page(WebKitWebView *w, int64_t sess, int64_t beside, int64_t box);
static WebKitWebView *create(WebKitWebView *w, WebKitNavigationAction *a, gpointer data)
#else
static GtkWidget *create(WebKitWebView *w, WebKitNavigationAction *a, gpointer data)
#endif
{
	int64_t id = (int64_t)(intptr_t)data;
	View *v = view(id);
	if (v->opened_view.fn) {
		WebKitUserContentManager *ucm = webkit_user_content_manager_new();
#ifdef CABBY_WEB_WPE
		WebKitWebView *n = g_object_new(WEBKIT_TYPE_WEB_VIEW, "related-view", w, "user-content-manager", ucm,
						"display", the_display(), NULL);
		g_object_unref(ucm);
		int64_t nid = add_page(n, v->session, v->gid, 0);
#else
		WebKitWebView *n = g_object_new(WEBKIT_TYPE_WEB_VIEW, "related-view", w, "user-content-manager", ucm, NULL);
		g_object_unref(ucm);
		int64_t gid = gtk_add_widget_beside(v->gid, n);
		int64_t nid = setup_view(n, v->session, gid);
#endif
		v = view(id);   /* (moved, perhaps, by the view added) */
		v->last_opened = nid;
		call(v, &v->opened_view);
#ifdef CABBY_WEB_WPE
		return n;   /* (WebKit takes no reference: it stays ours) */
#else
		return GTK_WIDGET(n);
#endif
	}
	if (v->open.fn)
		wants(v, a);
	return NULL;
}

/* window.close() in the page: the program's to close (a pop-up done) */
static void closing(WebKitWebView *w, gpointer data)
{
	(void)w;
	View *v = view((int64_t)(intptr_t)data);
	call(v, &v->closing);
}

/* the site a page is from: its host */
static char *site_of(const char *uri)
{
	GUri *u = uri ? g_uri_parse(uri, G_URI_FLAGS_NONE, NULL) : NULL;
	char *h = strdup(u && g_uri_get_host(u) ? g_uri_get_host(u) : (uri ? uri : ""));
	if (u)
		g_uri_unref(u);
	return h;
}

static gboolean permission(WebKitWebView *w, WebKitPermissionRequest *r, gpointer data)
{
	View *v = view((int64_t)(intptr_t)data);
	const char *what = NULL;
	if (WEBKIT_IS_USER_MEDIA_PERMISSION_REQUEST(r)) {
		WebKitUserMediaPermissionRequest *m = WEBKIT_USER_MEDIA_PERMISSION_REQUEST(r);
		if (webkit_user_media_permission_is_for_display_device(m))
			what = "screen";
		else if (webkit_user_media_permission_is_for_video_device(m) && webkit_user_media_permission_is_for_audio_device(m))
			what = "camera and microphone";
		else if (webkit_user_media_permission_is_for_video_device(m))
			what = "camera";
		else
			what = "microphone";
	} else if (WEBKIT_IS_GEOLOCATION_PERMISSION_REQUEST(r)) {
		what = "location";
	} else if (WEBKIT_IS_NOTIFICATION_PERMISSION_REQUEST(r)) {
		what = "notifications";
#ifndef CABBY_WEB_WPE
	} else if (WEBKIT_IS_CLIPBOARD_PERMISSION_REQUEST(r)) {
		what = "clipboard";   /* (WPE has no such question) */
#endif
	} else if (WEBKIT_IS_DEVICE_INFO_PERMISSION_REQUEST(r)) {
		/* (only whether there's a camera or microphone, and their names
		 * once one's been allowed: what every browser tells) */
		webkit_permission_request_allow(r);
		return TRUE;
	}
	if (!what || !v->ask.fn)
		return FALSE;   /* (WebKit's answer: no) */
	if (v->pending) {
		webkit_permission_request_deny(v->pending);
		g_object_unref(v->pending);
	}
	v->pending = g_object_ref(r);
	set_str(&v->asked, what);
	char *site = site_of(webkit_web_view_get_uri(w));
	set_str(&v->asked_by, site);
	free(site);
	call(v, &v->ask);
	return TRUE;
}

static void message(WebKitUserContentManager *m, JSCValue *value, gpointer data)
{
	(void)m;
	View *v = view((int64_t)(intptr_t)data);
	char *s = jsc_value_to_string(value);
	set_str(&v->message_text, s);
	g_free(s);
	call(v, &v->message);
}

static void counted(WebKitFindController *f, guint n, gpointer data)
{
	(void)f;
	View *v = view((int64_t)(intptr_t)data);
	v->found = v->finding ? n : 0;
	call(v, &v->changed);
}

static void not_found(WebKitFindController *f, gpointer data)
{
	(void)f;
	View *v = view((int64_t)(intptr_t)data);
	v->found = 0;
	call(v, &v->changed);
}

static void crashed(WebKitWebView *w, WebKitWebProcessTerminationReason why, gpointer data)
{
	(void)w;
	(void)why;
	View *v = view((int64_t)(intptr_t)data);
	v->crashed = 1;
	call(v, &v->changed);
}

/* a view in the window, row or column box, in the session (0: the usual) */
int64_t cby_page_add_view(int64_t box, int64_t sess)
{
	find_host();
	Session *s = session(sess);
	WebKitUserContentManager *ucm = webkit_user_content_manager_new();
#ifdef CABBY_WEB_WPE
	WebKitWebView *w = g_object_new(WEBKIT_TYPE_WEB_VIEW, "network-session", s->s, "user-content-manager", ucm,
					"display", the_display(), NULL);
	g_object_unref(ucm);
	return add_page(w, sess, 0, box);
#else
	WebKitWebView *w = g_object_new(WEBKIT_TYPE_WEB_VIEW, "network-session", s->s, "user-content-manager", ucm, NULL);
	g_object_unref(ucm);

	return setup_view(w, sess, gtk_add_widget(box, w));
#endif
}

/* a view made (by add_view, or as a page opened it): its settings, and
 * WebKit's signals to its handlers */
static int64_t setup_view(WebKitWebView *w, int64_t sess, int64_t gid)
{
	WebKitSettings *set = webkit_web_view_get_settings(w);
	webkit_settings_set_enable_media_stream(set, TRUE);
	webkit_settings_set_enable_webrtc(set, TRUE);
	webkit_settings_set_enable_mediasource(set, TRUE);
#ifndef CABBY_WEB_WPE
	webkit_settings_set_enable_back_forward_navigation_gestures(set, TRUE);
#endif
	webkit_settings_set_enable_developer_extras(set, TRUE);   /* (Inspect Element, on the right click) */
	webkit_settings_set_javascript_can_open_windows_automatically(set, FALSE);
	views = realloc(views, sizeof *views * (size_t)(nviews + 1));
	View *v = &views[nviews++];
	*v = (View){ .v = w, .session = sess, .gid = gid };
	gpointer id = (gpointer)(intptr_t)nviews;

	const char *props[] = { "notify::title", "notify::uri", "notify::estimated-load-progress", "notify::is-loading",
#ifndef CABBY_WEB_WPE
				"notify::favicon",   /* (WPE has no favicon: its icon's asked for as a page loads) */
#endif
				"notify::display-capture-state", "notify::camera-capture-state",
				"notify::microphone-capture-state", "notify::zoom-level", "notify::is-playing-audio",
				"notify::is-muted", NULL };
	for (const char **p = props; *p; p++)
		g_signal_connect(w, *p, G_CALLBACK(changed), id);
	g_signal_connect(webkit_web_view_get_back_forward_list(w), "changed", G_CALLBACK(list_changed), id);
	g_signal_connect(w, "load-changed", G_CALLBACK(load_changed), id);
	g_signal_connect(w, "decide-policy", G_CALLBACK(decide), id);
	g_signal_connect(w, "create", G_CALLBACK(create), id);
	g_signal_connect(w, "permission-request", G_CALLBACK(permission), id);
	g_signal_connect(w, "web-process-terminated", G_CALLBACK(crashed), id);
	g_signal_connect(w, "close", G_CALLBACK(closing), id);
	WebKitFindController *f = webkit_web_view_get_find_controller(w);
	g_signal_connect(f, "counted-matches", G_CALLBACK(counted), id);
	g_signal_connect(f, "failed-to-find-text", G_CALLBACK(not_found), id);
	WebKitUserContentManager *ucm = webkit_web_view_get_user_content_manager(w);
	webkit_user_content_manager_register_script_message_handler(ucm, "cabby", NULL);
	g_signal_connect(ucm, "script-message-received::cabby", G_CALLBACK(message), id);
	return nviews;
}

/* a view taken out of its window, its page gone (a tab closed): it's
 * not to be used again */
void cby_page_close(int64_t id)
{
	View *v = view(id);
	if (v->pending) {
		webkit_permission_request_deny(v->pending);
		g_object_unref(v->pending);
		v->pending = NULL;
	}
	v->changed = v->loaded = v->open = v->ask = v->message = v->opened_view = v->closing = (Handler){ NULL, NULL };
	webkit_web_view_stop_loading(v->v);
#ifdef CABBY_WEB_WPE
	host_remove_page(v->gid);
	WPEView *wv = webkit_web_view_get_wpe_view(v->v);
	if (wv) {
		wpe_view_focus_out(wv);
		wpe_view_unmap(wv);
	}
#else
	GtkWidget *w = GTK_WIDGET(v->v);
	GtkWidget *parent = gtk_widget_get_parent(w);
	if (parent && GTK_IS_BOX(parent))
		gtk_box_remove(GTK_BOX(parent), w);
#endif
}

/* the gtk widget's id, for gtk.widget's methods */
int64_t cby_page_widget(int64_t id) { return view(id)->gid; }

void cby_page_go(int64_t id, const char *address) { webkit_web_view_load_uri(view(id)->v, address); }
void cby_page_show_html(int64_t id, const char *html, const char *base) { webkit_web_view_load_html(view(id)->v, html, *base ? base : NULL); }
void cby_page_back(int64_t id) { webkit_web_view_go_back(view(id)->v); }
void cby_page_forward(int64_t id) { webkit_web_view_go_forward(view(id)->v); }
void cby_page_reload(int64_t id) { webkit_web_view_reload(view(id)->v); }
void cby_page_reload_fresh(int64_t id) { webkit_web_view_reload_bypass_cache(view(id)->v); }
void cby_page_stop(int64_t id) { webkit_web_view_stop_loading(view(id)->v); }
int cby_page_can_go_back(int64_t id) { return webkit_web_view_can_go_back(view(id)->v); }
int cby_page_can_go_forward(int64_t id) { return webkit_web_view_can_go_forward(view(id)->v); }
int cby_page_loading(int64_t id) { return webkit_web_view_is_loading(view(id)->v); }
double cby_page_progress(int64_t id) { return webkit_web_view_get_estimated_load_progress(view(id)->v); }
int cby_page_crashed(int64_t id) { return view(id)->crashed; }
int64_t cby_page_session_of(int64_t id) { return view(id)->session; }
void cby_page_set_zoom(int64_t id, double z) { webkit_web_view_set_zoom_level(view(id)->v, z); }
double cby_page_zoom(int64_t id) { return webkit_web_view_get_zoom_level(view(id)->v); }
#ifdef CABBY_WEB_WPE
void cby_page_focus(int64_t id) { host_focus(view(id)->gid); }
#else
void cby_page_focus(int64_t id) { gtk_widget_grab_focus(GTK_WIDGET(view(id)->v)); }
#endif
int cby_page_secure(int64_t id)
{
	GTlsCertificateFlags errors = 0;
	GTlsCertificate *c = NULL;
	const char *uri = webkit_web_view_get_uri(view(id)->v);
	if (!uri || strncmp(uri, "https://", 8) != 0)
		return 0;
	return webkit_web_view_get_tls_info(view(id)->v, &c, &errors) && errors == 0;
}
int cby_page_playing_sound(int64_t id) { return webkit_web_view_is_playing_audio(view(id)->v); }
void cby_page_set_muted(int64_t id, int on) { webkit_web_view_set_is_muted(view(id)->v, on); }
int cby_page_muted(int64_t id) { return webkit_web_view_get_is_muted(view(id)->v); }

/* what it's sharing or using now */
int cby_page_sharing_screen(int64_t id) { return webkit_web_view_get_display_capture_state(view(id)->v) == WEBKIT_MEDIA_CAPTURE_STATE_ACTIVE; }
int cby_page_using_camera(int64_t id) { return webkit_web_view_get_camera_capture_state(view(id)->v) == WEBKIT_MEDIA_CAPTURE_STATE_ACTIVE; }
int cby_page_using_microphone(int64_t id) { return webkit_web_view_get_microphone_capture_state(view(id)->v) == WEBKIT_MEDIA_CAPTURE_STATE_ACTIVE; }
void cby_page_stop_sharing(int64_t id)
{
	WebKitWebView *w = view(id)->v;
	webkit_web_view_set_display_capture_state(w, WEBKIT_MEDIA_CAPTURE_STATE_NONE);
	webkit_web_view_set_camera_capture_state(w, WEBKIT_MEDIA_CAPTURE_STATE_NONE);
	webkit_web_view_set_microphone_capture_state(w, WEBKIT_MEDIA_CAPTURE_STATE_NONE);
}

/* ---- a picture of the page: what's showing of it, Width pixels across
 * (its shape kept), saved as a PNG a moment later (WebKit draws it in the
 * background); the view's on_change runs when it's there. A browser's tab
 * cards show them. (Not in a gui window's WPE pages: there, nothing's
 * saved.) */

#ifndef CABBY_WEB_WPE
typedef struct Snap {
	int64_t id;
	char *path;
	int width;
} Snap;

static void snapped(GObject *o, GAsyncResult *r, gpointer data)
{
	Snap *s = data;
	GError *e = NULL;
	GdkTexture *t = webkit_web_view_get_snapshot_finish(WEBKIT_WEB_VIEW(o), r, &e);
	if (e)
		g_error_free(e);
	if (t) {
		int w = gdk_texture_get_width(t), h = gdk_texture_get_height(t);
		cairo_surface_t *full = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
		cairo_surface_flush(full);
		gdk_texture_download(t, cairo_image_surface_get_data(full), (gsize)cairo_image_surface_get_stride(full));
		cairo_surface_mark_dirty(full);
		g_object_unref(t);
		int sw = s->width > 0 && s->width < w ? s->width : w;
		int sh = (int)((double)h * sw / (w > 0 ? w : 1) + 0.5);
		cairo_surface_t *small = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, sw, sh > 0 ? sh : 1);
		cairo_t *cr = cairo_create(small);
		cairo_scale(cr, (double)sw / (w > 0 ? w : 1), (double)sw / (w > 0 ? w : 1));
		cairo_set_source_surface(cr, full, 0, 0);
		cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
		cairo_paint(cr);
		cairo_destroy(cr);
		char part[4200];
		snprintf(part, sizeof part, "%s.part", s->path);
		if (cairo_surface_write_to_png(small, part) == CAIRO_STATUS_SUCCESS)
			rename(part, s->path);
		else
			unlink(part);
		cairo_surface_destroy(small);
		cairo_surface_destroy(full);
		if (s->id >= 1 && s->id <= nviews && views[s->id - 1].v == WEBKIT_WEB_VIEW(o)) {
			View *v = &views[s->id - 1];
			call(v, &v->changed);
		}
	}
	free(s->path);
	free(s);
}
#endif

void cby_page_snapshot(int64_t id, const char *path, int64_t width)
{
#ifdef CABBY_WEB_WPE
	(void)id, (void)path, (void)width;
#else
	View *v = view(id);
	Snap *s = calloc(1, sizeof *s);
	s->id = id;
	s->path = strdup(path);
	s->width = (int)width;
	webkit_web_view_get_snapshot(v->v, WEBKIT_SNAPSHOT_REGION_VISIBLE, WEBKIT_SNAPSHOT_OPTIONS_NONE, NULL, snapped, s);
#endif
}

/* the answer to what a page asked for */
void cby_page_answer(int64_t id, int yes)
{
	View *v = view(id);
	if (!v->pending)
		return;
	if (yes)
		webkit_permission_request_allow(v->pending);
	else
		webkit_permission_request_deny(v->pending);
	g_object_unref(v->pending);
	v->pending = NULL;
}

/* finding words on the page */
void cby_page_find(int64_t id, const char *text)
{
	View *v = view(id);
	WebKitFindController *f = webkit_web_view_get_find_controller(v->v);
	if (!*text) {
		v->finding = 0;
		v->found = 0;
		webkit_find_controller_search_finish(f);
		return;
	}
	v->finding = 1;
	guint32 how = WEBKIT_FIND_OPTIONS_CASE_INSENSITIVE | WEBKIT_FIND_OPTIONS_WRAP_AROUND;
	webkit_find_controller_count_matches(f, text, how, G_MAXUINT);
	webkit_find_controller_search(f, text, how, G_MAXUINT);
}
void cby_page_find_next(int64_t id) { webkit_find_controller_search_next(webkit_web_view_get_find_controller(view(id)->v)); }
void cby_page_find_previous(int64_t id) { webkit_find_controller_search_previous(webkit_web_view_get_find_controller(view(id)->v)); }
int cby_page_found(int64_t id) { return (int)view(id)->found; }

/* scripts of the program's own: one put in every page (and every frame of
 * it) as it loads, or one run once in the page that's there. A page's
 * script sends the program a message with
 * window.webkit.messageHandlers.cabby.postMessage("...") */
void cby_page_add_script(int64_t id, const char *js)
{
	WebKitUserScript *s = webkit_user_script_new(js, WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
						     WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_END, NULL, NULL);
	webkit_user_content_manager_add_script(webkit_web_view_get_user_content_manager(view(id)->v), s);
	webkit_user_script_unref(s);
}

void cby_page_run_script(int64_t id, const char *js)
{
	webkit_web_view_evaluate_javascript(view(id)->v, js, -1, NULL, NULL, NULL, NULL, NULL);
}

/* the site's icon, saved as a PNG; false if it has none (yet) */
#ifdef CABBY_WEB_WPE
static int save_png(const char *path, const uint8_t *bgra, int w, int h);
int cby_page_save_icon(int64_t id, const char *path)
{
	View *v = view(id);
	return v->icon && save_png(path, v->icon, v->icon_w, v->icon_h);
}
#else
int cby_page_save_icon(int64_t id, const char *path)
{
	GdkTexture *t = webkit_web_view_get_favicon(view(id)->v);
	return t && gdk_texture_save_to_png(t, path);
}
#endif

void cby_page_on_change(int64_t id, void *obj, void *fn) { view(id)->changed = (Handler){ obj, fn }; }
void cby_page_on_loaded(int64_t id, void *obj, void *fn) { view(id)->loaded = (Handler){ obj, fn }; }
void cby_page_on_open(int64_t id, void *obj, void *fn) { view(id)->open = (Handler){ obj, fn }; }
void cby_page_on_ask(int64_t id, void *obj, void *fn) { view(id)->ask = (Handler){ obj, fn }; }
void cby_page_on_message(int64_t id, void *obj, void *fn) { view(id)->message = (Handler){ obj, fn }; }
void cby_page_on_new_view(int64_t id, void *obj, void *fn) { view(id)->opened_view = (Handler){ obj, fn }; }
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

/* a view's text: "address", "title", "wanted", "message", "asked", "asked_by" */
int64_t cby_page_text(int64_t id, const char *what)
{
	View *v = view(id);
	if (!strcmp(what, "address"))
		return give(webkit_web_view_get_uri(v->v));
	if (!strcmp(what, "title"))
		return give(webkit_web_view_get_title(v->v));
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

/* ------------------------------------------------------------- downloads */

typedef struct Download {
	WebKitDownload *d;
	char *name, *path;
	int done, failed, cancelled;
} Download;

static Download *downloads;
static int ndownloads;
static Handler on_download;

static void tell_download(void)
{
	if (on_download.fn)
		host_call(on_download.obj, on_download.fn, 0);
}

static int download_index(WebKitDownload *d)
{
	for (int i = 0; i < ndownloads; i++)
		if (downloads[i].d == d)
			return i;
	return -1;
}

/* into the Downloads folder, its name made unique: "notes (2).pdf" */
static gboolean destination(WebKitDownload *d, const char *suggested, gpointer data)
{
	(void)data;
	const char *dir = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);
	char *fallback = g_build_filename(g_get_home_dir(), "Downloads", NULL);
	if (!dir || !strcmp(dir, g_get_home_dir()))
		dir = fallback;
	g_mkdir_with_parents(dir, 0755);
	char *base = g_path_get_basename(suggested && *suggested ? suggested : "download");
	char *path = g_build_filename(dir, base, NULL);
	const char *dot = strrchr(base, '.');
	size_t stem = dot && dot != base ? (size_t)(dot - base) : strlen(base);
	for (int n = 2; g_file_test(path, G_FILE_TEST_EXISTS) && n < 1000; n++) {
		g_free(path);
		char *name = g_strdup_printf("%.*s (%d)%s", (int)stem, base, n, base + stem);
		path = g_build_filename(dir, name, NULL);
		g_free(name);
	}
	webkit_download_set_destination(d, path);
	int i = download_index(d);
	if (i >= 0) {
		free(downloads[i].path);
		downloads[i].path = strdup(path);
		free(downloads[i].name);
		downloads[i].name = g_path_get_basename(path);
	}
	g_free(path);
	g_free(base);
	g_free(fallback);
	tell_download();
	return TRUE;
}

static void download_progress(GObject *o, GParamSpec *p, gpointer data) { (void)o; (void)p; (void)data; tell_download(); }

static void download_finished(WebKitDownload *d, gpointer data)
{
	(void)data;
	int i = download_index(d);
	if (i >= 0 && !downloads[i].failed)
		downloads[i].done = 1;
	tell_download();
}

static void download_failed(WebKitDownload *d, GError *e, gpointer data)
{
	(void)data;
	int i = download_index(d);
	if (i >= 0) {
		downloads[i].failed = 1;
		if (e && g_error_matches(e, WEBKIT_DOWNLOAD_ERROR, WEBKIT_DOWNLOAD_ERROR_CANCELLED_BY_USER))
			downloads[i].cancelled = 1;
	}
	tell_download();
}

static void download_started(WebKitNetworkSession *s, WebKitDownload *d, gpointer data)
{
	(void)s;
	(void)data;
	downloads = realloc(downloads, sizeof *downloads * (size_t)(ndownloads + 1));
	downloads[ndownloads++] = (Download){ .d = g_object_ref(d), .name = strdup(""), .path = strdup("") };
	g_signal_connect(d, "decide-destination", G_CALLBACK(destination), NULL);
	g_signal_connect(d, "notify::estimated-progress", G_CALLBACK(download_progress), NULL);
	g_signal_connect(d, "finished", G_CALLBACK(download_finished), NULL);
	g_signal_connect(d, "failed", G_CALLBACK(download_failed), NULL);
	tell_download();
}

void cby_page_on_download(void *obj, void *fn) { on_download = (Handler){ obj, fn }; }
int cby_page_downloads(void) { return ndownloads; }
static Download *dl(int64_t i)
{
	if (i < 0 || i >= ndownloads) {
		fprintf(stderr, "web: no download %lld\n", (long long)i);
		exit(1);
	}
	return &downloads[i];
}
int64_t cby_page_download_name(int64_t i) { return give(dl(i)->name); }
int64_t cby_page_download_path(int64_t i) { return give(dl(i)->path); }
double cby_page_download_progress(int64_t i) { return dl(i)->done ? 1.0 : webkit_download_get_estimated_progress(dl(i)->d); }
int cby_page_download_done(int64_t i) { return dl(i)->done; }
int cby_page_download_failed(int64_t i) { return dl(i)->failed; }
void cby_page_download_cancel(int64_t i) { webkit_download_cancel(dl(i)->d); }
int cby_page_download_cancelled(int64_t i) { return dl(i)->cancelled; }
/* where it's from (the address asked for) */
int64_t cby_page_download_address(int64_t i)
{
	WebKitURIRequest *r = webkit_download_get_request(dl(i)->d);
	return give(r && webkit_uri_request_get_uri(r) ? webkit_uri_request_get_uri(r) : "");
}
int64_t cby_page_download_received(int64_t i) { return (int64_t)webkit_download_get_received_data_length(dl(i)->d); }
/* its size, as the server said it (0: not said, or not yet) */
int64_t cby_page_download_size(int64_t i)
{
	WebKitURIResponse *r = webkit_download_get_response(dl(i)->d);
	return r ? (int64_t)webkit_uri_response_get_content_length(r) : 0;
}

#ifdef CABBY_WEB_WPE
/* ------------------------------------------------------------- WPE: pages drawn off screen */

/* what gui.c has of a page: kept where it is (views move as they're added) */
struct Page {
	CbyPageSource src;
	int64_t id;           /* its view */
	uint8_t *px;          /* its picture, ARGB8888, w * h * 4 */
	int w, h;
	int64_t serial;
	double x, y;          /* where the mouse was */
	int clicks;
	int focus, shown;
	WebKitOptionMenu *menu;            /* its drop-down list, open */
	WebKitScriptDialog *dialog;        /* its question, waiting for an answer */
	WebKitFileChooserRequest *chooser; /* its file picker, waiting for a file */
	int menu_shown;                    /* its right-click menu is open: what's in it, below */
	int actions[16];
	int nactions;
	char *link, *picture;              /* the link, and the picture, it was opened on */
};

static WPEDisplay *display;
static WPEClipboard *clipboard;

/* CABBY_WEB_DEBUG=1: what's handed to WPE, and what it asks, told on stderr */
static int debugging(void)
{
	static int on = -1;
	if (on < 0)
		on = getenv("CABBY_WEB_DEBUG") != NULL;
	return on;
}
#define SAY(...) (debugging() ? (fprintf(stderr, "web: " __VA_ARGS__), fputc('\n', stderr)) : 0)
static gint64 clipboard_seen = -1;

/* WPE's headless display: nothing of its own on screen, its pages drawn
 * into buffers gui.c shows */
static WPEDisplay *the_display(void)
{
	if (display)
		return display;
	display = wpe_display_headless_new();
	GError *e = NULL;
	if (!wpe_display_connect(display, &e)) {
		fprintf(stderr, "web: WPE's display didn't start: %s\n", e ? e->message : "(no reason given)");
		exit(1);
	}
	wpe_display_set_primary(display);
	clipboard = wpe_display_get_clipboard(display);
	return display;
}

static WPEView *wpe_of(Page *p) { return webkit_web_view_get_wpe_view(view(p->id)->v); }

static guint32 now_ms(void) { return (guint32)(g_get_monotonic_time() / 1000); }

static void deliver(WPEView *wv, WPEEvent *e)
{
	if (!e)
		return;
	wpe_view_event(wv, e);
	wpe_event_unref(e);
}

/* the keys to the page that has them in its window, and not to the rest
 * (WPE's headless view takes them, unasked, as it's made) */
static void apply_focus(Page *p)
{
	WPEView *wv = wpe_of(p);
	int want = p->focus && p->shown;
	if (!wv || !wpe_view_get_has_focus(wv) == !want)
		return;
	if (want)
		wpe_view_focus_in(wv);
	else
		wpe_view_focus_out(wv);
}

/* GLib's loop turned (WebKit's fetching, drawing and answering), from the
 * gui window's own */
static void page_pump(void)
{
	for (int i = 0; i < 200 && g_main_context_iteration(NULL, FALSE); i++)
		;
	for (int i = 0; i < nviews; i++)
		if (views[i].page)
			apply_focus(views[i].page);
	/* what a page copied: on the clipboard, for pasting anywhere */
	if (clipboard) {
		gint64 c = wpe_clipboard_get_change_count(clipboard);
		if (c != clipboard_seen) {
			clipboard_seen = c;
			gsize n = 0;
			char *t = wpe_clipboard_read_text(clipboard, "text/plain;charset=utf-8", &n);
			if (t) {
				char *z = g_strndup(t, n);
				host_set_clipboard(z);
				g_free(z);
				g_free(t);
			}
		}
	}
}

static const uint8_t *page_picture(void *self, int *w, int *h)
{
	Page *p = self;
	*w = p->w;
	*h = p->h;
	return p->px;
}

static int64_t page_serial(void *self) { return ((Page *)self)->serial; }

static void page_resize(void *self, int w, int h, double scale)
{
	WPEView *wv = wpe_of(self);
	WPEToplevel *t = wv ? wpe_view_get_toplevel(wv) : NULL;
	if (!t || w < 1 || h < 1)
		return;
	if (scale > 0 && scale != wpe_toplevel_get_scale(t))
		wpe_toplevel_scale_changed(t, scale);
	wpe_toplevel_resize(t, w, h);
}

/* a page not shown (a tab behind another) isn't drawn at all */
static void page_shown(void *self, int on)
{
	Page *p = self;
	p->shown = on;
	WPEView *wv = wpe_of(p);
	if (!wv)
		return;
	if (on)
		wpe_view_map(wv);
	else
		wpe_view_unmap(wv);
	apply_focus(p);
}

static void page_focus(void *self, int in)
{
	Page *p = self;
	p->focus = in;
	apply_focus(p);
}

static void page_pointer(void *self, int what, double x, double y, int button, unsigned mods, int clicks)
{
	Page *p = self;
	WPEView *wv = wpe_of(p);
	if (!wv)
		return;
	WPEEvent *e;
	if (what == CBY_PAGE_DOWN || what == CBY_PAGE_UP) {
		if (what == CBY_PAGE_DOWN)
			p->clicks = clicks > 0 ? clicks : 1;
		e = wpe_event_pointer_button_new(what == CBY_PAGE_DOWN ? WPE_EVENT_POINTER_DOWN : WPE_EVENT_POINTER_UP, wv,
						 WPE_INPUT_SOURCE_MOUSE, now_ms(), (WPEModifiers)mods, (guint)button, x, y,
						 what == CBY_PAGE_DOWN ? (guint)p->clicks : 0);   /* (as Wayland's: none for letting go) */
	} else {
		WPEEventType t = what == CBY_PAGE_ENTER ? WPE_EVENT_POINTER_ENTER
				 : what == CBY_PAGE_LEAVE ? WPE_EVENT_POINTER_LEAVE
							  : WPE_EVENT_POINTER_MOVE;
		double dx = what == CBY_PAGE_MOVE ? x - p->x : 0, dy = what == CBY_PAGE_MOVE ? y - p->y : 0;
		e = wpe_event_pointer_move_new(t, wv, WPE_INPUT_SOURCE_MOUSE, now_ms(), (WPEModifiers)mods, x, y, dx, dy);
	}
	if (what != CBY_PAGE_LEAVE) {
		p->x = x;
		p->y = y;
	}
	if (what != CBY_PAGE_MOVE)
		SAY("pointer %d at %.0f, %.0f, button %d, held %u, clicks %d", what, x, y, button, mods, p->clicks);
	deliver(wv, e);
}

/* the wheel, in steps: up positive (as WPE has it); right positive here,
 * left in WPE */
static void page_scroll(void *self, double x, double y, double dx, double dy, unsigned mods)
{
	WPEView *wv = wpe_of(self);
	if (wv)
		deliver(wv, wpe_event_scroll_new(wv, WPE_INPUT_SOURCE_MOUSE, now_ms(), (WPEModifiers)mods, -dx, dy, FALSE, FALSE, x, y));
}

/* what's on the desktop's clipboard (another program's, perhaps) handed
 * to WPE's, for pasting */
static void paste_from_desktop(void)
{
	if (!clipboard)
		return;
	WPEClipboardContent *c = wpe_clipboard_content_new();
	wpe_clipboard_content_set_text(c, host_clipboard());
	wpe_clipboard_set_content(clipboard, c);
	wpe_clipboard_content_unref(c);
	clipboard_seen = wpe_clipboard_get_change_count(clipboard);
}

static void page_key(void *self, int down, uint32_t sym, uint32_t code, unsigned mods)
{
	WPEView *wv = wpe_of(self);
	if (!wv)
		return;
	/* pasting: what's on the clipboard (another program's, perhaps) handed
	 * to WPE's first */
	int paste = ((mods & CBY_PAGE_CTRL) && (sym == 'v' || sym == 'V')) || ((mods & CBY_PAGE_SHIFT) && sym == 0xff63);
	if (down && paste)
		paste_from_desktop();
	deliver(wv, wpe_event_keyboard_new(down ? WPE_EVENT_KEYBOARD_KEY_DOWN : WPE_EVENT_KEYBOARD_KEY_UP, wv,
					   WPE_INPUT_SOURCE_KEYBOARD, now_ms(), (WPEModifiers)mods, code, sym));
}

/* WebKit has drawn the page: its picture kept for gui.c */
static void rendered(WPEView *wv, WPEBuffer *b, gpointer data)
{
	(void)wv;
	Page *p = data;
	GError *e = NULL;
	GBytes *bytes = wpe_buffer_import_to_pixels(b, &e);
	if (!bytes) {
		static int told;
		if (!told++)
			fprintf(stderr, "web: a page's picture couldn't be read: %s\n", e ? e->message : "(no reason given)");
		g_clear_error(&e);
		return;
	}
	int w = wpe_buffer_get_width(b), h = wpe_buffer_get_height(b);
	gsize n = 0;
	const uint8_t *d = g_bytes_get_data(bytes, &n);
	if (w < 1 || h < 1 || !d || n < (gsize)w * (gsize)h * 4)
		return;
	if (w != p->w || h != p->h) {
		free(p->px);
		p->px = malloc((size_t)w * (size_t)h * 4);
		p->w = w;
		p->h = h;
	}
	if (p->px) {
		memcpy(p->px, d, (size_t)w * (size_t)h * 4);
		p->serial++;
	}
}

/* ---- what WebKitGTK shows by itself, and WPE leaves to the program: a
 * page's drop-down lists, its alerts and questions, its file picker. gui
 * shows them over the window. */

static void menu_closed(WebKitOptionMenu *m, gpointer data)
{
	Page *p = data;
	SAY("the list closed");
	if (p->menu != m)
		return;
	p->menu = NULL;
	host_menu_close(view(p->id)->gid);
	g_object_unref(m);
}

static gboolean show_menu(WebKitWebView *w, WebKitOptionMenu *m, WebKitRectangle *r, gpointer data)
{
	(void)w;
	Page *p = data;
	SAY("a drop-down list at %d, %d", r->x, r->y);
	p->menu_shown = 0;
	if (p->menu) {
		WebKitOptionMenu *was = p->menu;
		p->menu = NULL;
		webkit_option_menu_close(was);
		g_object_unref(was);
	}
	p->menu = g_object_ref(m);
	g_signal_connect(m, "close", G_CALLBACK(menu_closed), p);
	guint n = webkit_option_menu_get_n_items(m);
	const char **labels = calloc(n ? n : 1, sizeof *labels);
	char **made = calloc(n ? n : 1, sizeof *made);
	char *off = calloc(n ? n : 1, 1);
	int selected = -1;
	for (guint i = 0; i < n; i++) {
		WebKitOptionMenuItem *it = webkit_option_menu_get_item(m, i);
		const char *l = webkit_option_menu_item_get_label(it);
		/* (a group's choices under its heading, set in) */
		made[i] = g_strdup_printf("%s%s", webkit_option_menu_item_is_group_child(it) ? "    " : "", l ? l : "");
		labels[i] = made[i];
		off[i] = webkit_option_menu_item_is_group_label(it) || !webkit_option_menu_item_is_enabled(it);
		if (webkit_option_menu_item_is_selected(it))
			selected = (int)i;
	}
	host_menu(view(p->id)->gid, labels, off, (int)n, selected, r->x, r->y, r->width, r->height);
	for (guint i = 0; i < n; i++)
		g_free(made[i]);
	free(made);
	free(labels);
	free(off);
	return TRUE;
}

/* ---- the right-click menu: Cabweb's own choices for where it was opened
 * (a link, a picture, words chosen, a field), shown by gui as a page's
 * list is. (WPE shows none of WebKit's.) */

enum { DO_OPEN_LINK, DO_COPY_LINK, DO_SAVE_LINK, DO_OPEN_PICTURE, DO_COPY_PICTURE, DO_SAVE_PICTURE, DO_COPY, DO_CUT,
       DO_PASTE, DO_SELECT_ALL, DO_BACK, DO_FORWARD, DO_RELOAD };

static const char *const action_names[] = { "Open link in new tab", "Copy link address", "Download link",
					     "Open picture in new tab", "Copy picture address", "Download picture",
					     "Copy", "Cut", "Paste", "Select all", "Back", "Forward", "Reload" };

static void paste_from_desktop(void);

static void context_action(Page *p, int what)
{
	View *v = view(p->id);
	const char *link = p->link ? p->link : "", *picture = p->picture ? p->picture : "";
	switch (what) {
	case DO_OPEN_LINK:
	case DO_OPEN_PICTURE:
		set_str(&v->wanted, what == DO_OPEN_LINK ? link : picture);
		call(v, &v->open);
		break;
	case DO_COPY_LINK: host_set_clipboard(link); break;
	case DO_COPY_PICTURE: host_set_clipboard(picture); break;
	case DO_SAVE_LINK: webkit_web_view_download_uri(v->v, link); break;
	case DO_SAVE_PICTURE: webkit_web_view_download_uri(v->v, picture); break;
	case DO_COPY: webkit_web_view_execute_editing_command(v->v, WEBKIT_EDITING_COMMAND_COPY); break;
	case DO_CUT: webkit_web_view_execute_editing_command(v->v, WEBKIT_EDITING_COMMAND_CUT); break;
	case DO_PASTE:
		paste_from_desktop();
		webkit_web_view_execute_editing_command(v->v, WEBKIT_EDITING_COMMAND_PASTE);
		break;
	case DO_SELECT_ALL: webkit_web_view_execute_editing_command(v->v, WEBKIT_EDITING_COMMAND_SELECT_ALL); break;
	case DO_BACK: webkit_web_view_go_back(v->v); break;
	case DO_FORWARD: webkit_web_view_go_forward(v->v); break;
	case DO_RELOAD: webkit_web_view_reload(v->v); break;
	}
}

static gboolean context_menu(WebKitWebView *w, WebKitContextMenu *m, WebKitHitTestResult *hit, gpointer data)
{
	(void)m;
	Page *p = data;
	int n = 0, acts[16];
	char off[16] = { 0 };
	free(p->link);
	free(p->picture);
	p->link = p->picture = NULL;
	if (webkit_hit_test_result_context_is_link(hit) && webkit_hit_test_result_get_link_uri(hit)) {
		p->link = strdup(webkit_hit_test_result_get_link_uri(hit));
		acts[n++] = DO_OPEN_LINK;
		acts[n++] = DO_COPY_LINK;
		acts[n++] = DO_SAVE_LINK;
	}
	if (webkit_hit_test_result_context_is_image(hit) && webkit_hit_test_result_get_image_uri(hit)) {
		p->picture = strdup(webkit_hit_test_result_get_image_uri(hit));
		acts[n++] = DO_OPEN_PICTURE;
		acts[n++] = DO_COPY_PICTURE;
		acts[n++] = DO_SAVE_PICTURE;
	}
	int editable = webkit_hit_test_result_context_is_editable(hit);
	if (editable)
		acts[n++] = DO_CUT;
	if (editable || webkit_hit_test_result_context_is_selection(hit))
		acts[n++] = DO_COPY;
	if (editable) {
		acts[n++] = DO_PASTE;
		acts[n++] = DO_SELECT_ALL;
	}
	if (!n) {
		/* (on the page itself) */
		off[n] = !webkit_web_view_can_go_back(w);
		acts[n++] = DO_BACK;
		off[n] = !webkit_web_view_can_go_forward(w);
		acts[n++] = DO_FORWARD;
		acts[n++] = DO_RELOAD;
		acts[n++] = DO_SELECT_ALL;
	}
	const char *labels[16];
	for (int i = 0; i < n; i++)
		labels[i] = action_names[acts[i]];
	SAY("a right-click menu at %.0f, %.0f: %d choices", p->x, p->y, n);
	/* (shown first: a menu open before, closed by it, is told so first) */
	host_menu(view(p->id)->gid, labels, off, n, -1, (int)p->x, (int)p->y, 0, 0);
	memcpy(p->actions, acts, sizeof acts);
	p->nactions = n;
	p->menu_shown = 1;
	return TRUE;
}

static void page_chosen(void *self, int i)
{
	Page *p = self;
	if (p->menu_shown && !p->menu) {
		p->menu_shown = 0;
		SAY("chosen from the right-click menu: %d", i);
		if (i >= 0 && i < p->nactions)
			context_action(p, p->actions[i]);
		return;
	}
	WebKitOptionMenu *m = p->menu;
	SAY("chosen from the list: %d%s", i, m ? "" : " (no list)");
	if (!m)
		return;
	g_object_ref(m);
	if (i >= 0 && (guint)i < webkit_option_menu_get_n_items(m))
		webkit_option_menu_activate_item(m, (guint)i);
	webkit_option_menu_close(m);
	if (p->menu == m) {   /* (closed, but not by its "close") */
		p->menu = NULL;
		g_object_unref(m);
	}
	g_object_unref(m);
}

static void page_answered(void *self, int yes)
{
	Page *p = self;
	WebKitScriptDialog *d = p->dialog;
	if (!d)
		return;
	p->dialog = NULL;
	webkit_script_dialog_confirm_set_confirmed(d, yes);
	webkit_script_dialog_close(d);
	webkit_script_dialog_unref(d);
}

/* text put in at the page's cursor all at once: an input method's word */
static void page_insert(void *self, const char *text)
{
	Page *p = self;
	SAY("text put in: %s", text);
	webkit_web_view_execute_editing_command_with_argument(view(p->id)->v, "InsertText", text);
}

/* a prompt answered: its words (NULL: cancelled, and the page hears null) */
static void page_prompted(void *self, const char *text)
{
	Page *p = self;
	WebKitScriptDialog *d = p->dialog;
	if (!d)
		return;
	p->dialog = NULL;
	if (text)
		webkit_script_dialog_prompt_set_text(d, text);
	webkit_script_dialog_close(d);
	webkit_script_dialog_unref(d);
}

static gboolean script_dialog(WebKitWebView *w, WebKitScriptDialog *d, gpointer data)
{
	(void)w;
	Page *p = data;
	WebKitScriptDialogType type = webkit_script_dialog_get_dialog_type(d);
	const char *text = webkit_script_dialog_get_message(d);
	SAY("a script's dialog, %d: %s", (int)type, text ? text : "");
	if (type == WEBKIT_SCRIPT_DIALOG_ALERT) {
		host_dialog(view(p->id)->gid, 0, text ? text : "");
		return TRUE;
	}
	if (p->dialog)
		page_answered(p, 0);
	p->dialog = webkit_script_dialog_ref(d);
	if (type == WEBKIT_SCRIPT_DIALOG_PROMPT) {
		const char *was = webkit_script_dialog_prompt_get_default_text(d);
		host_prompt(view(p->id)->gid, text ? text : "", was ? was : "");
		return TRUE;
	}
	if (type == WEBKIT_SCRIPT_DIALOG_BEFORE_UNLOAD_CONFIRM)
		text = "Leave this page? What you've typed in it may not be kept.";
	host_dialog(view(p->id)->gid, 1, text ? text : "");
	return TRUE;
}

static void page_file(void *self, const char *path)
{
	Page *p = self;
	WebKitFileChooserRequest *r = p->chooser;
	if (!r)
		return;
	p->chooser = NULL;
	if (path) {
		const char *files[] = { path, NULL };
		webkit_file_chooser_request_select_files(r, files);
	} else {
		webkit_file_chooser_request_cancel(r);
	}
	g_object_unref(r);
}

static gboolean file_chooser(WebKitWebView *w, WebKitFileChooserRequest *r, gpointer data)
{
	(void)w;
	Page *p = data;
	SAY("a file picker");
	if (p->chooser)
		page_file(p, NULL);
	p->chooser = g_object_ref(r);
	host_file(view(p->id)->gid);
	return TRUE;
}

/* the mouse pointer's shape a page wants (a hand over a link): WPE's
 * headless view keeps it to itself, so its class is given this */
static void cursor_named(WPEView *wv, const char *name)
{
	for (int i = 0; i < nviews; i++)
		if (views[i].page && webkit_web_view_get_wpe_view(views[i].v) == wv)
			host_cursor(views[i].gid, name);
}

/* a view made (by add_view, or as a page opened it), put in the gui
 * window: in the box, or beside the item beside */
static int64_t add_page(WebKitWebView *w, int64_t sess, int64_t beside, int64_t box)
{
	WPEView *wv = webkit_web_view_get_wpe_view(w);
	if (!wv) {
		fprintf(stderr, "web: WebKit made the page without a WPE view (the web library for gui windows needs "
				"WPE WebKit 2.52 or later, with its WPE Platform)\n");
		exit(1);
	}
	Page *p = calloc(1, sizeof *p);
	p->src = (CbyPageSource){ CBY_PAGE_MAGIC, p,          page_pump,   page_picture,  page_serial, page_resize,
				  page_shown,     page_focus, page_pointer, page_scroll, page_key,  page_chosen,
				  page_answered,  page_file,  page_prompted, page_insert };
	p->id = nviews + 1;
	int64_t gid = beside ? host_add_page_beside(beside, &p->src) : host_add_page(box, &p->src);
	int64_t id = setup_view(w, sess, gid);
	view(id)->page = p;
	g_signal_connect(wv, "buffer-rendered", G_CALLBACK(rendered), p);
	WPEViewClass *k = WPE_VIEW_GET_CLASS(wv);
	if (k->set_cursor_from_name != cursor_named)
		k->set_cursor_from_name = cursor_named;
	g_signal_connect(w, "show-option-menu", G_CALLBACK(show_menu), p);
	g_signal_connect(w, "script-dialog", G_CALLBACK(script_dialog), p);
	g_signal_connect(w, "run-file-chooser", G_CALLBACK(file_chooser), p);
	g_signal_connect(w, "context-menu", G_CALLBACK(context_menu), p);
	return id;
}

/* ---- the site's icon: WPE has no favicon property, so it's asked for as
 * a page loads, and saved as a PNG when the program wants it */

static void icon_got(GObject *o, GAsyncResult *r, gpointer data)
{
	int64_t id = (int64_t)(intptr_t)data;
	WebKitImageList *l = webkit_favicon_database_get_page_icons_finish(WEBKIT_FAVICON_DATABASE(o), r, NULL);
	if (!l)
		return;
	/* the nearest to 32 wide (a tab's, at twice the size) */
	WebKitImage *best = NULL;
	int best_w = 0;
	for (gsize i = 0; i < webkit_image_list_get_length(l); i++) {
		WebKitImage *im = webkit_image_list_get(l, i);
		int w = im ? webkit_image_get_width(im) : 0;
		if (w > 0 && (!best || abs(w - 32) < abs(best_w - 32))) {
			best = im;
			best_w = w;
		}
	}
	if (best && id >= 1 && id <= nviews) {
		int w = webkit_image_get_width(best), h = webkit_image_get_height(best);
		guint stride = webkit_image_get_stride(best);
		gsize n = 0;
		GBytes *b = webkit_image_as_bytes(best);
		const uint8_t *d = b ? g_bytes_get_data(b, &n) : NULL;
		uint8_t *px = d && h > 0 && n >= (gsize)stride * (gsize)(h - 1) + (gsize)w * 4 ? malloc((size_t)w * (size_t)h * 4) : NULL;
		if (px) {
			for (int y = 0; y < h; y++)
				memcpy(px + (size_t)y * (size_t)w * 4, d + (size_t)y * stride, (size_t)w * 4);
			View *v = view(id);
			free(v->icon);
			v->icon = px;
			v->icon_w = w;
			v->icon_h = h;
			call(v, &v->changed);
		}
	}
	webkit_image_list_unref(l);
}

static void ask_icon(int64_t id)
{
	View *v = view(id);
	const char *uri = webkit_web_view_get_uri(v->v);
	if (!uri || !*uri)
		return;
	WebKitWebsiteDataManager *m = webkit_network_session_get_website_data_manager(session(v->session)->s);
	WebKitFaviconDatabase *db = webkit_website_data_manager_get_favicon_database(m);
	if (db)
		webkit_favicon_database_get_page_icons(db, uri, NULL, icon_got, (gpointer)(intptr_t)id);
}

/* a PNG of the picture, as plainly as PNG goes: its pixels stored, not
 * squeezed (an icon's a few kilobytes) */
static uint32_t crc_of(uint32_t c, const uint8_t *d, size_t n)
{
	static uint32_t table[256];
	if (!table[1])
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t k = i;
			for (int j = 0; j < 8; j++)
				k = (k & 1) ? 0xedb88320u ^ (k >> 1) : k >> 1;
			table[i] = k;
		}
	c ^= 0xffffffffu;
	while (n--)
		c = table[(c ^ *d++) & 255] ^ (c >> 8);
	return c ^ 0xffffffffu;
}

static void be32(uint8_t *b, uint32_t v)
{
	b[0] = (uint8_t)(v >> 24);
	b[1] = (uint8_t)(v >> 16);
	b[2] = (uint8_t)(v >> 8);
	b[3] = (uint8_t)v;
}

static void png_chunk(FILE *f, const char *type, const uint8_t *d, uint32_t n)
{
	uint8_t b[4];
	be32(b, n);
	fwrite(b, 1, 4, f);
	fwrite(type, 1, 4, f);
	if (n)
		fwrite(d, 1, n, f);
	be32(b, crc_of(crc_of(0, (const uint8_t *)type, 4), d, n));
	fwrite(b, 1, 4, f);
}

static int save_png(const char *path, const uint8_t *bgra, int w, int h)
{
	size_t row = (size_t)w * 4 + 1, raw_n = row * (size_t)h;
	uint8_t *raw = malloc(raw_n);
	if (!raw)
		return 0;
	for (int y = 0; y < h; y++) {
		uint8_t *o = raw + row * (size_t)y;
		*o++ = 0;   /* (no filter) */
		for (int x = 0; x < w; x++) {
			const uint8_t *s = bgra + ((size_t)y * (size_t)w + (size_t)x) * 4;
			unsigned a = s[3];
			/* (WebKit's premultiplied: undone) */
			o[0] = (uint8_t)(a ? (s[2] * 255 + a / 2) / a : 0);
			o[1] = (uint8_t)(a ? (s[1] * 255 + a / 2) / a : 0);
			o[2] = (uint8_t)(a ? (s[0] * 255 + a / 2) / a : 0);
			o[3] = (uint8_t)a;
			o += 4;
		}
	}
	/* zlib's stream, in stored blocks */
	size_t blocks = raw_n / 65535 + 1, z_n = 2 + raw_n + blocks * 5 + 4;
	uint8_t *z = malloc(z_n), *o = z;
	if (!z) {
		free(raw);
		return 0;
	}
	*o++ = 0x78;
	*o++ = 0x01;
	uint32_t a1 = 1, a2 = 0;
	for (size_t at = 0; at < raw_n;) {
		size_t len = raw_n - at > 65535 ? 65535 : raw_n - at;
		*o++ = at + len >= raw_n ? 1 : 0;
		*o++ = (uint8_t)len;
		*o++ = (uint8_t)(len >> 8);
		*o++ = (uint8_t)~len;
		*o++ = (uint8_t)(~len >> 8);
		memcpy(o, raw + at, len);
		for (size_t i = 0; i < len; i++) {
			a1 = (a1 + raw[at + i]) % 65521;
			a2 = (a2 + a1) % 65521;
		}
		o += len;
		at += len;
	}
	be32(o, (a2 << 16) | a1);
	o += 4;
	uint8_t ihdr[13];
	be32(ihdr, (uint32_t)w);
	be32(ihdr + 4, (uint32_t)h);
	ihdr[8] = 8;   /* (8 bits a channel) */
	ihdr[9] = 6;   /* (red, green, blue and alpha) */
	ihdr[10] = ihdr[11] = ihdr[12] = 0;
	FILE *f = fopen(path, "wb");
	int ok = f != NULL;
	if (f) {
		static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
		fwrite(sig, 1, 8, f);
		png_chunk(f, "IHDR", ihdr, 13);
		png_chunk(f, "IDAT", z, (uint32_t)(o - z));
		png_chunk(f, "IEND", NULL, 0);
		ok = fclose(f) == 0;
	}
	free(z);
	free(raw);
	return ok;
}
#endif
