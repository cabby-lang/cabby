/* gui_layer.h -- a gui window as a panel: a bar, a dock, a launcher, a
 * notification, a background. Included by gui.c.
 *
 * On Wayland a panel is a layer-shell surface (wlr-layer-shell, which
 * Sway, Hyprland, river, labwc, Cabpatch and most others have): it sits
 * at an edge of a screen, or over or under every window, and can keep
 * room for itself that windows stay out of. SDL makes the window's
 * surface and draws in it as usual; it's handed to us with no role
 * (SDL_PROP_WINDOW_CREATE_WAYLAND_SURFACE_ROLE_CUSTOM_BOOLEAN), and we
 * make it a layer surface.
 *
 * Wayland's own library is loaded when it's wanted (SDL loads it too, so
 * it's already there), and the two layer-shell interfaces are written out
 * here as wayland-scanner would write them from the protocol's XML. So
 * the gui library needs no Wayland headers to build, and runs the same
 * on a computer without Wayland: elsewhere (X11, a Mac, a test's
 * offscreen window) a panel is an ordinary window without a frame.
 *
 * A panel on the "lock" layer is a lock screen's (ext-session-lock-v1, as
 * swaylock's): the first one asks the compositor to lock, and each is a
 * lock surface on its screen, over everything, with the keys; gui.unlock
 * ends it. Unlike a panel, it's never a window instead: if the compositor
 * won't lock, it isn't shown at all (gui.locked says so). */

/* where a panel sits: the edges it's against, its layer, its room */
enum { EDGE_TOP = 1, EDGE_BOTTOM = 2, EDGE_LEFT = 4, EDGE_RIGHT = 8 };   /* (as the protocol's anchors) */
enum { LAYER_BACKGROUND, LAYER_BOTTOM, LAYER_TOP, LAYER_OVERLAY, LAYER_LOCK };
enum { KEYS_NONE, KEYS_ALWAYS, KEYS_ON_CLICK };                       /* (exclusive, on demand) */
#define ROOM_AUTO (-2)                                                  /* room as big as it is, at its one edge */

#if defined(__linux__) && !defined(__EMSCRIPTEN__) && !defined(__wasi__)
#define HAVE_LAYER_SHELL 1

/* Wayland's library: what's used of it, as libwayland-client.so.0 has it */
struct wl_proxy;
struct wl_message {
	const char *name;
	const char *signature;
	const struct wl_interface **types;
};
struct wl_interface {
	const char *name;
	int version;
	int method_count;
	const struct wl_message *methods;
	int event_count;
	const struct wl_message *events;
};
#define WL_MARSHAL_FLAG_DESTROY 1

static struct {
	int tried, ok;
	struct wl_proxy *(*marshal_flags)(struct wl_proxy *, uint32_t, const struct wl_interface *, uint32_t, uint32_t, ...);
	int (*add_listener)(struct wl_proxy *, void (**)(void), void *);
	uint32_t (*version)(struct wl_proxy *);
	int (*roundtrip)(struct wl_proxy *);   /* (a wl_display is a wl_proxy, as far as we need) */
	int (*flush)(struct wl_proxy *);
	const struct wl_interface *registry_i, *surface_i, *output_i;
} wl;

/* the layer-shell protocol's two interfaces (protocols/wlr-layer-shell-unstable-v1.xml, version 4) */
static const struct wl_interface layer_surface_i;
static const struct wl_interface xdg_popup_stub = { "xdg_popup", 1, 0, NULL, 0, NULL };   /* (get_popup isn't used) */
static const struct wl_interface *layer_types[] = {
	NULL, NULL, NULL, NULL,   /* 0-3: numbers */
	&layer_surface_i,         /* 4: get_layer_surface: the new layer surface */
	NULL,                     /* 5:   its wl_surface (filled in once the library is loaded) */
	NULL,                     /* 6:   its wl_output */
	NULL, NULL,               /* 7-8: its layer, its namespace */
	&xdg_popup_stub,          /* 9: get_popup */
};
static const struct wl_message layer_shell_requests[] = {
	{ "get_layer_surface", "no?ous", layer_types + 4 },
	{ "destroy", "3", layer_types },
};
static const struct wl_interface layer_shell_i = { "zwlr_layer_shell_v1", 4, 2, layer_shell_requests, 0, NULL };
static const struct wl_message layer_surface_requests[] = {
	{ "set_size", "uu", layer_types },
	{ "set_anchor", "u", layer_types },
	{ "set_exclusive_zone", "i", layer_types },
	{ "set_margin", "iiii", layer_types },
	{ "set_keyboard_interactivity", "u", layer_types },
	{ "get_popup", "o", layer_types + 9 },
	{ "ack_configure", "u", layer_types },
	{ "destroy", "", layer_types },
	{ "set_layer", "2u", layer_types },
};
static const struct wl_message layer_surface_events[] = {
	{ "configure", "uuu", layer_types },
	{ "closed", "", layer_types },
};
static const struct wl_interface layer_surface_i = { "zwlr_layer_surface_v1", 4, 9, layer_surface_requests, 2,
						    layer_surface_events };
enum { LS_SET_SIZE, LS_SET_ANCHOR, LS_SET_EXCLUSIVE_ZONE, LS_SET_MARGIN, LS_SET_KEYBOARD, LS_GET_POPUP, LS_ACK_CONFIGURE,
       LS_DESTROY };

/* the session lock's three interfaces (staging/ext-session-lock/ext-session-lock-v1.xml, version 1) */
static const struct wl_interface lock_i, lock_surface_i;
static const struct wl_interface *lock_types[] = {
	NULL,              /* 0: a number */
	&lock_i,           /* 1: lock: the new lock */
	&lock_surface_i,   /* 2: get_lock_surface: the new lock surface */
	NULL,              /* 3:   its wl_surface (filled in once the library is loaded) */
	NULL,              /* 4:   its wl_output */
};
static const struct wl_message lock_manager_requests[] = {
	{ "destroy", "", lock_types },
	{ "lock", "n", lock_types + 1 },
};
static const struct wl_interface lock_manager_i = { "ext_session_lock_manager_v1", 1, 2, lock_manager_requests, 0, NULL };
static const struct wl_message lock_requests[] = {
	{ "destroy", "", lock_types },
	{ "get_lock_surface", "noo", lock_types + 2 },
	{ "unlock_and_destroy", "", lock_types },
};
static const struct wl_message lock_events[] = {
	{ "locked", "", lock_types },
	{ "finished", "", lock_types },
};
static const struct wl_interface lock_i = { "ext_session_lock_v1", 1, 3, lock_requests, 2, lock_events };
static const struct wl_message lock_surface_requests[] = {
	{ "destroy", "", lock_types },
	{ "ack_configure", "u", lock_types },
};
static const struct wl_message lock_surface_events[] = {
	{ "configure", "uuu", lock_types },
};
static const struct wl_interface lock_surface_i = { "ext_session_lock_surface_v1", 1, 2, lock_surface_requests, 1,
						   lock_surface_events };
enum { LOCK_NONE, LOCK_ASKED, LOCK_HELD, LOCK_REFUSED, LOCK_ENDED };

static int load_wayland(void)
{
	if (wl.tried)
		return wl.ok;
	wl.tried = 1;
	void *lib = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_NOLOAD);
	if (!lib)
		lib = dlopen("libwayland-client.so.0", RTLD_NOW);
	if (!lib)
		return 0;
	*(void **)&wl.marshal_flags = dlsym(lib, "wl_proxy_marshal_flags");
	*(void **)&wl.add_listener = dlsym(lib, "wl_proxy_add_listener");
	*(void **)&wl.version = dlsym(lib, "wl_proxy_get_version");
	*(void **)&wl.roundtrip = dlsym(lib, "wl_display_roundtrip");
	*(void **)&wl.flush = dlsym(lib, "wl_display_flush");
	wl.registry_i = dlsym(lib, "wl_registry_interface");
	wl.surface_i = dlsym(lib, "wl_surface_interface");
	wl.output_i = dlsym(lib, "wl_output_interface");
	wl.ok = wl.marshal_flags && wl.add_listener && wl.version && wl.roundtrip && wl.flush && wl.registry_i &&
		wl.surface_i && wl.output_i;
	if (wl.ok) {
		layer_types[5] = wl.surface_i;
		layer_types[6] = wl.output_i;
		lock_types[3] = wl.surface_i;
		lock_types[4] = wl.output_i;
	}
	return wl.ok;
}

/* the compositor's: its layer shell, and its screens by name */
#define MOST_SCREENS 16
static struct {
	int looked;
	struct wl_proxy *display, *registry, *shell;
	struct wl_proxy *lock_manager, *lock;   /* (the session lock, once a lock panel asks) */
	int lock_state;                        /* LOCK_NONE ... LOCK_ENDED */
	struct {
		struct wl_proxy *output;
		uint32_t global;
		char name[64];
	} screens[MOST_SCREENS];
	int nscreens;
} way;

static void output_geometry(void *d, struct wl_proxy *o, int32_t x, int32_t y, int32_t pw, int32_t ph, int32_t sub,
			    const char *make, const char *model, int32_t transform) { }
static void output_mode(void *d, struct wl_proxy *o, uint32_t flags, int32_t w, int32_t h, int32_t refresh) { }
static void output_done(void *d, struct wl_proxy *o) { }
static void output_scale(void *d, struct wl_proxy *o, int32_t factor) { }
static void output_name(void *d, struct wl_proxy *o, const char *name)
{
	for (int i = 0; i < way.nscreens; i++)
		if (way.screens[i].output == o)
			snprintf(way.screens[i].name, sizeof way.screens[i].name, "%s", name);
}
static void output_description(void *d, struct wl_proxy *o, const char *what) { }
static void (*output_listener[])(void) = {
	(void (*)(void))output_geometry, (void (*)(void))output_mode, (void (*)(void))output_done,
	(void (*)(void))output_scale, (void (*)(void))output_name, (void (*)(void))output_description,
};

static void global_added(void *d, struct wl_proxy *reg, uint32_t name, const char *iface, uint32_t version)
{
	if (strcmp(iface, "ext_session_lock_manager_v1") == 0 && !way.lock_manager) {
		way.lock_manager = wl.marshal_flags(reg, 0, &lock_manager_i, 1, 0, name, lock_manager_i.name, 1, NULL);
	} else if (strcmp(iface, "zwlr_layer_shell_v1") == 0 && !way.shell) {
		uint32_t v = version < 4 ? version : 4;
		way.shell = wl.marshal_flags(reg, 0, &layer_shell_i, v, 0, name, layer_shell_i.name, v, NULL);
	} else if (strcmp(iface, "wl_output") == 0 && way.nscreens < MOST_SCREENS) {
		uint32_t v = version < 4 ? version : 4;   /* (4: its name, "HDMI-A-1") */
		struct wl_proxy *o = wl.marshal_flags(reg, 0, wl.output_i, v, 0, name, wl.output_i->name, v, NULL);
		if (!o)
			return;
		int i = way.nscreens++;
		way.screens[i].output = o;
		way.screens[i].global = name;
		snprintf(way.screens[i].name, sizeof way.screens[i].name, "screen %d", i + 1);
		wl.add_listener(o, output_listener, NULL);
	}
}

static void global_removed(void *d, struct wl_proxy *reg, uint32_t name)
{
	for (int i = 0; i < way.nscreens; i++)
		if (way.screens[i].global == name) {
			/* (the proxy is left: a panel may still name it, and the
			 * compositor closes that panel itself) */
			way.screens[i] = way.screens[--way.nscreens];
			return;
		}
}
static void (*registry_listener[])(void) = { (void (*)(void))global_added, (void (*)(void))global_removed };

/* the compositor's layer shell, if SDL is on Wayland and it has one (once);
 * its session lock manager is looked for at the same time */
static int layer_shell(void)
{
	if (way.looked)
		return way.shell != NULL;
	way.looked = 1;
	const char *driver = SDL_GetCurrentVideoDriver();
	if (!driver || strcmp(driver, "wayland") != 0 || !load_wayland())
		return 0;
	way.display = SDL_GetPointerProperty(SDL_GetGlobalProperties(), SDL_PROP_GLOBAL_VIDEO_WAYLAND_WL_DISPLAY_POINTER,
					    NULL);
	if (!way.display)
		return 0;
	way.registry = wl.marshal_flags(way.display, 1, wl.registry_i, wl.version(way.display), 0, NULL);
	if (!way.registry)
		return 0;
	wl.add_listener(way.registry, registry_listener, NULL);
	wl.roundtrip(way.display);   /* the globals */
	wl.roundtrip(way.display);   /* the screens' names */
	return way.shell != NULL;
}

/* what the compositor has said of a layer surface: kept apart from the
 * Layer (on the heap, where it stays put), as the compositor can say it
 * whenever events are read, and the Layer is in a window's item, which
 * moves when the list of items grows (realloc): a listener given the Layer
 * itself wrote into freed memory, and the program crashed later, anywhere
 * (cabbar's bar, as its launcher and control centre were first shown) */
typedef struct {
	uint32_t width, height;
	int configured, closed, resized;
} LayerNews;

/* one panel's layer surface */
typedef struct {
	struct wl_proxy *surface;
	struct wl_proxy *wl_surface;   /* the window's own, which commits what's asked */
	LayerNews *news;               /* what the listener's heard (layer_heard copies it here) */
	uint32_t width, height;   /* as the compositor last said (0: as asked) */
	int configured, closed, resized;
	int is_lock;              /* a lock surface (the "lock" layer), not a layer surface */
} Layer;

static void layer_configure(void *d, struct wl_proxy *s, uint32_t serial, uint32_t w, uint32_t h)
{
	LayerNews *n = d;
	wl.marshal_flags(s, LS_ACK_CONFIGURE, NULL, wl.version(s), 0, serial);
	if (w != n->width || h != n->height)
		n->resized = 1;
	n->width = w;
	n->height = h;
	n->configured = 1;
}

static void layer_closed(void *d, struct wl_proxy *s) { ((LayerNews *)d)->closed = 1; }

/* what's been heard, into the Layer (before its fields are looked at) */
static void layer_heard(Layer *l)
{
	LayerNews *n = l->news;
	if (!n)
		return;
	l->width = n->width;
	l->height = n->height;
	l->configured = n->configured;
	l->closed |= n->closed;
	if (l->is_lock && way.lock_state == LOCK_ENDED)
		l->closed = 1;   /* (the compositor ended the lock) */
	l->resized |= n->resized;
	n->resized = 0;
}
static void (*layer_listener[])(void) = { (void (*)(void))layer_configure, (void (*)(void))layer_closed };

/* the session lock's news: locked (it's held), or finished (refused: another
 * program has it; or ended by the compositor) */
static void lock_locked(void *d, struct wl_proxy *l) { way.lock_state = LOCK_HELD; }
static void lock_finished(void *d, struct wl_proxy *l)
{
	way.lock_state = way.lock_state == LOCK_HELD ? LOCK_ENDED : LOCK_REFUSED;
}
static void (*lock_listener[])(void) = { (void (*)(void))lock_locked, (void (*)(void))lock_finished };

static void lock_configure(void *d, struct wl_proxy *s, uint32_t serial, uint32_t w, uint32_t h)
{
	LayerNews *n = d;
	wl.marshal_flags(s, 1, NULL, 1, 0, serial);   /* ack_configure */
	if (w != n->width || h != n->height)
		n->resized = 1;
	n->width = w;
	n->height = h;
	n->configured = 1;
}
static void (*lock_surface_listener[])(void) = { (void (*)(void))lock_configure };

/* the session locked (once: every lock panel shares it); false if the
 * compositor won't */
static int session_lock(void)
{
	if (!layer_shell() && !way.lock_manager)
		return 0;
	if (!way.lock_manager)
		return 0;
	if (way.lock_state == LOCK_HELD)
		return 1;
	if (way.lock_state != LOCK_NONE)
		return 0;
	way.lock = wl.marshal_flags(way.lock_manager, 1, &lock_i, 1, 0, NULL);
	if (!way.lock)
		return 0;
	way.lock_state = LOCK_ASKED;
	wl.add_listener(way.lock, lock_listener, NULL);
	for (int i = 0; i < 10 && way.lock_state == LOCK_ASKED; i++)
		wl.roundtrip(way.display);
	return way.lock_state == LOCK_HELD;
}

/* unlocked: the lock let go of, as the password's right */
static void session_unlock(void)
{
	if (way.lock && way.lock_state == LOCK_HELD) {
		wl.marshal_flags(way.lock, 2, NULL, 1, WL_MARSHAL_FLAG_DESTROY);   /* unlock_and_destroy */
		way.lock = NULL;
		way.lock_state = LOCK_NONE;
		wl.roundtrip(way.display);
	}
}

static int session_locked(void) { return way.lock_state == LOCK_HELD; }
static int lock_manager_here(void) { layer_shell(); return way.lock_manager != NULL; }

/* the screen named so (NULL: none of that name) */
static struct wl_proxy *screen_named(const char *name)
{
	if (!name || !*name)
		return NULL;
	for (int i = 0; i < way.nscreens; i++)
		if (strcmp(way.screens[i].name, name) == 0)
			return way.screens[i].output;
	return NULL;
}

/* window's surface made a lock surface, on its screen (the first, if it
 * names none), the session locked first if it isn't (false: it can't be) */
static int lock_start(Layer *l, struct wl_proxy *surface, const char *screen)
{
	if (!session_lock())
		return 0;
	memset(l, 0, sizeof *l);
	l->is_lock = 1;
	l->news = calloc(1, sizeof *l->news);
	if (!l->news)
		return 0;
	struct wl_proxy *output = screen_named(screen);
	if (!output && way.nscreens > 0)
		output = way.screens[0].output;
	l->surface = wl.marshal_flags(way.lock, 1, &lock_surface_i, 1, 0, NULL, surface, output);
	if (!l->surface) {
		free(l->news);
		l->news = NULL;
		return 0;
	}
	l->wl_surface = surface;
	wl.add_listener(l->surface, lock_surface_listener, l->news);
	for (int i = 0; i < 5 && !l->news->configured; i++)
		wl.roundtrip(way.display);
	layer_heard(l);
	return l->configured;
}

/* window's surface made a layer surface (false: it can't be) */
static int layer_start(Layer *l, SDL_Window *window, const char *title, const char *screen, int layer, int edges,
		       int width, int height, const int margin[4], int room, int keys)
{
	struct wl_proxy *surface = SDL_GetPointerProperty(SDL_GetWindowProperties(window),
							  SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, NULL);
	if (surface && layer == LAYER_LOCK)
		return lock_start(l, surface, screen);
	if (!surface || !way.shell)
		return 0;
	memset(l, 0, sizeof *l);
	l->news = calloc(1, sizeof *l->news);
	if (!l->news)
		return 0;
	l->surface = wl.marshal_flags(way.shell, 0, &layer_surface_i, wl.version(way.shell), 0, NULL, surface,
				      screen_named(screen), (uint32_t)layer, title && *title ? title : "cabby");
	if (!l->surface) {
		free(l->news);
		l->news = NULL;
		return 0;
	}
	l->wl_surface = surface;
	wl.add_listener(l->surface, layer_listener, l->news);
	uint32_t v = wl.version(l->surface);
	/* stretched between two opposite edges, its size that way is the screen's (0) */
	int wide = (edges & EDGE_LEFT) && (edges & EDGE_RIGHT), tall = (edges & EDGE_TOP) && (edges & EDGE_BOTTOM);
	wl.marshal_flags(l->surface, LS_SET_SIZE, NULL, v, 0, (uint32_t)(wide ? 0 : width), (uint32_t)(tall ? 0 : height));
	wl.marshal_flags(l->surface, LS_SET_ANCHOR, NULL, v, 0, (uint32_t)edges);
	wl.marshal_flags(l->surface, LS_SET_MARGIN, NULL, v, 0, margin[0], margin[1], margin[2], margin[3]);
	wl.marshal_flags(l->surface, LS_SET_EXCLUSIVE_ZONE, NULL, v, 0, room);
	uint32_t k = keys == KEYS_ALWAYS ? 1 : keys == KEYS_ON_CLICK ? (v >= 4 ? 2 : 0) : 0;
	wl.marshal_flags(l->surface, LS_SET_KEYBOARD, NULL, v, 0, k);
	wl.marshal_flags(surface, 6, NULL, wl.version(surface), 0);   /* wl_surface.commit: asking for its first configure */
	for (int i = 0; i < 5 && !l->news->configured && !l->news->closed; i++)
		wl.roundtrip(way.display);
	layer_heard(l);
	if (!l->configured) {
		wl.marshal_flags(l->surface, LS_DESTROY, NULL, v, WL_MARSHAL_FLAG_DESTROY);
		l->surface = NULL;
		free(l->news);
		l->news = NULL;
		return 0;
	}
	return 1;
}

/* a panel shown, a new size asked for (its size along edges it's stretched
 * between stays the screen's), and the room it keeps (-1: as it was): the
 * compositor answers with a configure */
static void layer_resize(Layer *l, int edges, int width, int height, int room)
{
	if (!l->surface || l->is_lock)
		return;
	struct wl_proxy *surface = l->wl_surface;
	uint32_t v = wl.version(l->surface);
	int wide = (edges & EDGE_LEFT) && (edges & EDGE_RIGHT), tall = (edges & EDGE_TOP) && (edges & EDGE_BOTTOM);
	wl.marshal_flags(l->surface, LS_SET_SIZE, NULL, v, 0, (uint32_t)(wide ? 0 : width), (uint32_t)(tall ? 0 : height));
	if (room >= 0)
		wl.marshal_flags(l->surface, LS_SET_EXCLUSIVE_ZONE, NULL, v, 0, room);
	wl.marshal_flags(surface, 6, NULL, wl.version(surface), 0);   /* wl_surface.commit */
	wl.flush(way.display);
}

/* who has the keys, changed on a panel already made (set_keyboard again,
 * as a control centre that takes the keys once a screen reader's on): from
 * its next commit, as it's shown again */
static void layer_set_keys(Layer *l, int keys)
{
	if (!l->surface || l->is_lock)
		return;
	uint32_t v = wl.version(l->surface);
	uint32_t k = keys == KEYS_ALWAYS ? 1 : keys == KEYS_ON_CLICK ? (v >= 4 ? 2 : 0) : 0;
	wl.marshal_flags(l->surface, LS_SET_KEYBOARD, NULL, v, 0, k);
	wl.marshal_flags(l->wl_surface, 6, NULL, wl.version(l->wl_surface), 0);   /* wl_surface.commit */
	wl.flush(way.display);
}

static void layer_end(Layer *l)
{
	if (l->surface && l->is_lock) {
		wl.marshal_flags(l->surface, 0, NULL, 1, WL_MARSHAL_FLAG_DESTROY);   /* (a lock surface's destroy) */
		l->surface = NULL;
		wl.flush(way.display);
	} else if (l->surface) {
		wl.marshal_flags(l->surface, LS_DESTROY, NULL, wl.version(l->surface), WL_MARSHAL_FLAG_DESTROY);
		l->surface = NULL;
		wl.flush(way.display);
	}
	free(l->news);   /* (its listener gone with it: nothing writes there now) */
	l->news = NULL;
}

static int layer_screen_count(void) { return layer_shell() ? way.nscreens : -1; }
static const char *layer_screen_name(int i) { return i >= 0 && i < way.nscreens ? way.screens[i].name : ""; }

#else
/* (no Wayland here: a panel is a window without a frame) */
typedef struct {
	int width, height, configured, closed, resized, is_lock;
} Layer;
static int layer_shell(void) { return 0; }
static void session_unlock(void) { }
static int session_locked(void) { return 0; }
static int lock_manager_here(void) { return 0; }
static int layer_start(Layer *l, SDL_Window *window, const char *title, const char *screen, int layer, int edges,
		       int width, int height, const int margin[4], int room, int keys) { return 0; }
static void layer_end(Layer *l) { }
static void layer_set_keys(Layer *l, int keys) { }
static void layer_heard(Layer *l) { }
static void layer_resize(Layer *l, int edges, int width, int height, int room) { }
static int layer_screen_count(void) { return -1; }
static const char *layer_screen_name(int i) { return ""; }
#endif
