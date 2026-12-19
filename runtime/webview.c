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
 * (Cabpatch) gives it. */
#include <webkit/webkit.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* ------------------------------------------------------------- gtk.c's */

static int64_t (*gtk_add_widget)(int64_t box, void *widget);
static int64_t (*gtk_add_widget_beside)(int64_t id, void *widget);
static int64_t (*gtk_window_of)(int64_t id);
static void (*gtk_call)(void *obj, void *fn, int64_t win);

static void find_gtk(void)
{
	if (gtk_call)
		return;
	gtk_add_widget = (int64_t (*)(int64_t, void *))dlsym(RTLD_DEFAULT, "cby_gtk_add_widget");
	gtk_add_widget_beside = (int64_t (*)(int64_t, void *))dlsym(RTLD_DEFAULT, "cby_gtk_add_widget_beside");
	gtk_window_of = (int64_t (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gtk_window_of");
	gtk_call = (void (*)(void *, void *, int64_t))dlsym(RTLD_DEFAULT, "cby_gtk_call");
	if (!gtk_add_widget || !gtk_add_widget_beside || !gtk_window_of || !gtk_call) {
		fprintf(stderr, "web: the gtk library isn't loaded (a web view goes in a gtk window: use gtk)\n");
		exit(1);
	}
}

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

/* everything a session keeps (cookies, caches, storage, logins) forgotten */
void cby_page_session_forget(int64_t id)
{
	WebKitWebsiteDataManager *m = webkit_network_session_get_website_data_manager(session(id)->s);
	webkit_website_data_manager_clear(m, WEBKIT_WEBSITE_DATA_ALL, 0, NULL, NULL, NULL);
}

/* ------------------------------------------------------------- views */

typedef struct View {
	WebKitWebView *v;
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
	gtk_call(h->obj, h->fn, gtk_window_of(v->gid));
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

static void load_changed(WebKitWebView *w, WebKitLoadEvent ev, gpointer data)
{
	(void)w;
	View *v = view((int64_t)(intptr_t)data);
	if (ev == WEBKIT_LOAD_STARTED)
		v->crashed = 0;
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
static GtkWidget *create(WebKitWebView *w, WebKitNavigationAction *a, gpointer data)
{
	int64_t id = (int64_t)(intptr_t)data;
	View *v = view(id);
	if (v->opened_view.fn) {
		WebKitUserContentManager *ucm = webkit_user_content_manager_new();
		WebKitWebView *n = g_object_new(WEBKIT_TYPE_WEB_VIEW, "related-view", w, "user-content-manager", ucm, NULL);
		g_object_unref(ucm);
		int64_t gid = gtk_add_widget_beside(v->gid, n);
		int64_t nid = setup_view(n, v->session, gid);
		v = view(id);   /* (moved, perhaps, by the view added) */
		v->last_opened = nid;
		call(v, &v->opened_view);
		return GTK_WIDGET(n);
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
	} else if (WEBKIT_IS_CLIPBOARD_PERMISSION_REQUEST(r)) {
		what = "clipboard";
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
	find_gtk();
	Session *s = session(sess);
	WebKitUserContentManager *ucm = webkit_user_content_manager_new();
	WebKitWebView *w = g_object_new(WEBKIT_TYPE_WEB_VIEW, "network-session", s->s, "user-content-manager", ucm, NULL);
	g_object_unref(ucm);

	return setup_view(w, sess, gtk_add_widget(box, w));
}

/* a view made (by add_view, or as a page opened it): its settings, and
 * WebKit's signals to its handlers */
static int64_t setup_view(WebKitWebView *w, int64_t sess, int64_t gid)
{
	WebKitSettings *set = webkit_web_view_get_settings(w);
	webkit_settings_set_enable_media_stream(set, TRUE);
	webkit_settings_set_enable_webrtc(set, TRUE);
	webkit_settings_set_enable_mediasource(set, TRUE);
	webkit_settings_set_enable_back_forward_navigation_gestures(set, TRUE);
	webkit_settings_set_enable_developer_extras(set, TRUE);   /* (Inspect Element, on the right click) */
	webkit_settings_set_javascript_can_open_windows_automatically(set, FALSE);
	views = realloc(views, sizeof *views * (size_t)(nviews + 1));
	View *v = &views[nviews++];
	*v = (View){ .v = w, .session = sess, .gid = gid };
	gpointer id = (gpointer)(intptr_t)nviews;

	const char *props[] = { "notify::title", "notify::uri", "notify::estimated-load-progress", "notify::is-loading",
				"notify::favicon", "notify::display-capture-state", "notify::camera-capture-state",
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
	GtkWidget *w = GTK_WIDGET(v->v);
	GtkWidget *parent = gtk_widget_get_parent(w);
	if (parent && GTK_IS_BOX(parent))
		gtk_box_remove(GTK_BOX(parent), w);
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
void cby_page_focus(int64_t id) { gtk_widget_grab_focus(GTK_WIDGET(view(id)->v)); }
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
int cby_page_save_icon(int64_t id, const char *path)
{
	GdkTexture *t = webkit_web_view_get_favicon(view(id)->v);
	return t && gdk_texture_save_to_png(t, path);
}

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
	int done, failed;
} Download;

static Download *downloads;
static int ndownloads;
static Handler on_download;

static void tell_download(void)
{
	if (on_download.fn)
		gtk_call(on_download.obj, on_download.fn, 0);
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
	(void)e;
	(void)data;
	int i = download_index(d);
	if (i >= 0)
		downloads[i].failed = 1;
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
