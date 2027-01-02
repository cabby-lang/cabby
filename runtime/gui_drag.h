/* gui_drag.h -- files dragged out of a gui window, into another program
 * (CabRider's, into Firefox or Cabemu). Included by gui.c, after
 * gui_layer.h (whose Wayland library this uses).
 *
 * SDL can take a drop, but not start a drag. On Wayland, a drag is the
 * seat's data device's start_drag: a data source offering what's dragged
 * (text/uri-list: the files), the surface it starts from (the window's,
 * which SDL made), and the serial of the press of the mouse's that's
 * dragging it, which the compositor checks. SDL keeps its own seat and
 * pointer to itself, so we bind our own on its connection: the compositor
 * sends a press to every pointer a program has, so ours hears the same
 * serial SDL's does. Our objects are on the connection's usual queue,
 * which SDL reads as it reads its own, so their events come as SDL's do.
 *
 * What's offered is the files as text/uri-list (file:///home/me/a%20b.txt,
 * a line each), as file browsers drag them.
 *
 * The icon dragged is a page (two, for more than one), drawn here into
 * shared memory: the number of files on a badge at its foot.
 *
 * On a Mac, AppKit's dragging session does it (gui_drag_mac.m). Elsewhere
 * (X11, a test's offscreen window) there's no drag: the call says it
 * didn't begin. */

/* CABBY_DEBUG=drags: each drag out, whether it began, and if not, why
 * (on stderr): a drag to another program that doesn't go, followed */
static int debug_drags(void)
{
	static int known = -1;
	if (known < 0) {
		const char *d = getenv("CABBY_DEBUG");
		known = d && (strstr(d, "drags") || strstr(d, "all"));
	}
	return known;
}

#define DRAGS_SAY(...) do { if (debug_drags()) { \
	fprintf(stderr, "[%.3f] cabby drags: ", SDL_GetTicks() / 1000.0); \
	fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

#ifdef HAVE_LAYER_SHELL

static struct {
	int looked, ok;
	const struct wl_interface *seat_i, *pointer_i, *ddm_i, *dd_i, *ds_i, *compositor_i, *shm_i, *pool_i, *buffer_i;
	struct wl_proxy *registry, *seat, *pointer, *manager, *compositor, *shm;
	uint32_t press_serial;       /* the last press of a button: what a drag's begun with */
	struct wl_proxy *press_surface;
	/* the drag going on (one at a time) */
	struct wl_proxy *device, *source, *icon, *icon_buffer;
	char *uris;                  /* text/uri-list: file:///... each, \r\n after each */
	char *paths;                 /* text/plain: the paths, a line each */
	int64_t canvas;              /* told when it's over */
	int action;                  /* what was taken: 1 copy, 2 move (0: nothing yet) */
	int over;                    /* 1: done, the canvas to be told */
	int dropped;                 /* dropped on something that took it */
} dr;

enum { DND_COPY = 1, DND_MOVE = 2 };

/* ---- what the compositor tells us */

static void pointer_enter(void *d, struct wl_proxy *p, uint32_t serial, struct wl_proxy *surface, int32_t x, int32_t y) { }
static void pointer_leave(void *d, struct wl_proxy *p, uint32_t serial, struct wl_proxy *surface) { }
static void pointer_motion(void *d, struct wl_proxy *p, uint32_t time, int32_t x, int32_t y) { }
static void pointer_button(void *d, struct wl_proxy *p, uint32_t serial, uint32_t time, uint32_t button, uint32_t state)
{
	if (state == 1) {
		dr.press_serial = serial;
		DRAGS_SAY("a press heard (serial %u)", serial);
	}
}
static void pointer_axis(void *d, struct wl_proxy *p, uint32_t time, uint32_t axis, int32_t value) { }
static void pointer_frame(void *d, struct wl_proxy *p) { }
static void pointer_axis_source(void *d, struct wl_proxy *p, uint32_t source) { }
static void pointer_axis_stop(void *d, struct wl_proxy *p, uint32_t time, uint32_t axis) { }
static void pointer_axis_discrete(void *d, struct wl_proxy *p, uint32_t axis, int32_t discrete) { }
static void (*pointer_listener[])(void) = {
	(void (*)(void))pointer_enter, (void (*)(void))pointer_leave, (void (*)(void))pointer_motion,
	(void (*)(void))pointer_button, (void (*)(void))pointer_axis, (void (*)(void))pointer_frame,
	(void (*)(void))pointer_axis_source, (void (*)(void))pointer_axis_stop, (void (*)(void))pointer_axis_discrete,
};

static void seat_capabilities(void *d, struct wl_proxy *seat, uint32_t caps)
{
	if ((caps & 1) && !dr.pointer) {   /* (1: a pointer) */
		dr.pointer = wl.marshal_flags(seat, 0, dr.pointer_i, wl.version(seat), 0, NULL);
		if (dr.pointer)
			wl.add_listener(dr.pointer, pointer_listener, NULL);
	}
}
static void seat_name(void *d, struct wl_proxy *seat, const char *name) { }
static void (*seat_listener[])(void) = { (void (*)(void))seat_capabilities, (void (*)(void))seat_name };

static void drag_global(void *d, struct wl_proxy *reg, uint32_t name, const char *iface, uint32_t version)
{
	if (strcmp(iface, "wl_seat") == 0 && !dr.seat) {
		uint32_t v = version < 5 ? version : 5;
		dr.seat = wl.marshal_flags(reg, 0, dr.seat_i, v, 0, name, dr.seat_i->name, v, NULL);
		if (dr.seat)
			wl.add_listener(dr.seat, seat_listener, NULL);
	} else if (strcmp(iface, "wl_data_device_manager") == 0 && !dr.manager) {
		uint32_t v = version < 3 ? version : 3;
		dr.manager = wl.marshal_flags(reg, 0, dr.ddm_i, v, 0, name, dr.ddm_i->name, v, NULL);
	} else if (strcmp(iface, "wl_compositor") == 0 && !dr.compositor) {
		uint32_t v = version < 4 ? version : 4;
		dr.compositor = wl.marshal_flags(reg, 0, dr.compositor_i, v, 0, name, dr.compositor_i->name, v, NULL);
	} else if (strcmp(iface, "wl_shm") == 0 && !dr.shm) {
		dr.shm = wl.marshal_flags(reg, 0, dr.shm_i, 1, 0, name, dr.shm_i->name, 1, NULL);
	}
}
static void drag_global_removed(void *d, struct wl_proxy *reg, uint32_t name) { }
static void (*drag_registry_listener[])(void) = { (void (*)(void))drag_global, (void (*)(void))drag_global_removed };

/* our own seat and pointer on SDL's connection, once: made as the first
 * window's shown, so the press that begins a drag is heard */
static int drag_ready(void)
{
	if (dr.looked)
		return dr.ok;
	dr.looked = 1;
	const char *driver = SDL_GetCurrentVideoDriver();
	if (!driver || strcmp(driver, "wayland") != 0 || !load_wayland())
		return 0;
	void *lib = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_NOLOAD);
	if (!lib)
		return 0;
	dr.seat_i = dlsym(lib, "wl_seat_interface");
	dr.pointer_i = dlsym(lib, "wl_pointer_interface");
	dr.ddm_i = dlsym(lib, "wl_data_device_manager_interface");
	dr.dd_i = dlsym(lib, "wl_data_device_interface");
	dr.ds_i = dlsym(lib, "wl_data_source_interface");
	dr.compositor_i = dlsym(lib, "wl_compositor_interface");
	dr.shm_i = dlsym(lib, "wl_shm_interface");
	dr.pool_i = dlsym(lib, "wl_shm_pool_interface");
	dr.buffer_i = dlsym(lib, "wl_buffer_interface");
	if (!dr.seat_i || !dr.pointer_i || !dr.ddm_i || !dr.dd_i || !dr.ds_i)
		return 0;
	struct wl_proxy *display = SDL_GetPointerProperty(SDL_GetGlobalProperties(), SDL_PROP_GLOBAL_VIDEO_WAYLAND_WL_DISPLAY_POINTER, NULL);
	if (!display)
		return 0;
	dr.registry = wl.marshal_flags(display, 1, wl.registry_i, wl.version(display), 0, NULL);
	if (!dr.registry)
		return 0;
	wl.add_listener(dr.registry, drag_registry_listener, NULL);
	wl.roundtrip(display);   /* the globals */
	wl.roundtrip(display);   /* the seat's capabilities: its pointer */
	/* (a pointer can come later: a mouse plugged in, the seat says so) */
	dr.ok = dr.seat && dr.manager;
	return dr.ok;
}

/* the drag's source: what's asked of it, and how it ends */
static void source_target(void *d, struct wl_proxy *s, const char *mime) { DRAGS_SAY("over something that takes %s", mime ? mime : "nothing"); }
static void source_send(void *d, struct wl_proxy *s, const char *mime, int32_t fd)
{
	const char *what = mime && strncmp(mime, "text/plain", 10) == 0 ? dr.paths : dr.uris;
	size_t n = what ? strlen(what) : 0, done = 0;
	/* (the taker may have stopped reading: SDL's waits a few milliseconds
	 * and closes its end. Writing then would kill this program, with
	 * SIGPIPE; it's let go instead) */
	struct sigaction ignore = { .sa_handler = SIG_IGN }, was;
	sigemptyset(&ignore.sa_mask);
	sigaction(SIGPIPE, &ignore, &was);
	while (done < n) {
		ssize_t w = write(fd, what + done, n - done);
		if (w <= 0)
			break;
		done += (size_t)w;
	}
	sigaction(SIGPIPE, &was, NULL);
	close(fd);
}
static void drag_over(int dropped);
static void source_cancelled(void *d, struct wl_proxy *s)
{
	DRAGS_SAY("over: dropped where nothing took it (or let go)");
	drag_over(0);
}
static void source_drop_performed(void *d, struct wl_proxy *s) { dr.dropped = 1; }
static void source_finished(void *d, struct wl_proxy *s)
{
	DRAGS_SAY("over: taken (%s)", dr.action == DND_MOVE ? "moved" : dr.action == DND_COPY ? "copied" : "as it chose");
	drag_over(1);
}
static void source_action(void *d, struct wl_proxy *s, uint32_t action) { dr.action = (int)action; }
static void (*source_listener[])(void) = {
	(void (*)(void))source_target, (void (*)(void))source_send, (void (*)(void))source_cancelled,
	(void (*)(void))source_drop_performed, (void (*)(void))source_finished, (void (*)(void))source_action,
};

/* its end: the source and the icon let go of, the canvas told (at the
 * loop's next turn: not from inside SDL's reading of events) */
static void drag_over(int dropped)
{
	if (!dr.source)
		return;
	wl.marshal_flags(dr.source, 1, NULL, wl.version(dr.source), WL_MARSHAL_FLAG_DESTROY);   /* destroy */
	dr.source = NULL;
	if (dr.icon) {
		wl.marshal_flags(dr.icon, 0, NULL, wl.version(dr.icon), WL_MARSHAL_FLAG_DESTROY);   /* wl_surface.destroy */
		dr.icon = NULL;
	}
	if (dr.icon_buffer) {
		wl.marshal_flags(dr.icon_buffer, 0, NULL, wl.version(dr.icon_buffer), WL_MARSHAL_FLAG_DESTROY);
		dr.icon_buffer = NULL;
	}
	if (dr.device) {
		/* (release: version 2 and later; before, it's left) */
		if (wl.version(dr.device) >= 2)
			wl.marshal_flags(dr.device, 2, NULL, wl.version(dr.device), WL_MARSHAL_FLAG_DESTROY);
		dr.device = NULL;
	}
	if (!dropped)
		dr.action = 0;
	dr.over = 1;
}

/* ---- the icon: a page (two, for more than one), how many on a badge */

/* a page at X, Y, Pw by Ph, its top right corner folded Fold across: its
 * edges and the fold the accent, the rest the card's color */
static void drag_page(uint32_t *px, int W, int X, int Y, int Pw, int Ph, int Fold)
{
	for (int y = 0; y < Ph; y++)
		for (int x = 0; x < Pw; x++) {
			int fx = x - (Pw - Fold);   /* (into the folded corner) */
			if (fx > y)
				continue;               /* (cut off: the fold's beyond) */
			int edge = x < 2 || y < 2 || x >= Pw - 2 || y >= Ph - 2 || (fx >= 0 && fx >= y - 1) || (fx >= -1 && fx <= 0 && y <= Fold) || (y >= Fold - 1 && y <= Fold && fx >= 0);
			px[(Y + y) * W + X + x] = edge ? 0xff89b4fa : 0xff1e1e2e;
		}
}

/* a tiny digit font, 3 by 5 (enough for a count) */
static const char *const drag_digits[10] = {
	"111101101101111", "010110010010111", "111001111100111", "111001111001111", "101101111001001",
	"111100111001111", "111100111101111", "111001001001001", "111101111101111", "111101111001111",
};

static struct wl_proxy *drag_icon(int count)
{
	if (!dr.compositor || !dr.shm || !dr.pool_i || !dr.buffer_i)
		return NULL;
	enum { W = 44, H = 46 };
	int stride = W * 4, size = stride * H;
	/* (shared memory: a file in the runtime folder, gone from it at once) */
	const char *dir = getenv("XDG_RUNTIME_DIR");
	char name[512];
	snprintf(name, sizeof name, "%s/cabby-drag-XXXXXX", dir && *dir ? dir : "/tmp");
	int fd = mkstemp(name);
	if (fd < 0)
		return NULL;
	unlink(name);
	if (ftruncate(fd, size) != 0) {
		close(fd);
		return NULL;
	}
	uint32_t *px = mmap(NULL, (size_t)size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (px == MAP_FAILED) {
		close(fd);
		return NULL;
	}
	/* a page with its corner folded (two, one behind the other, for more
	 * than one): #1e1e2e, its edges the accent (#89b4fa); the count in a
	 * badge at its foot, the accent's, as the words by the pointer say
	 * in the window it came from. ARGB, premultiplied */
	memset(px, 0, (size_t)size);
	if (count > 1)
		drag_page(px, W, 16, 4, 22, 28, 7);
	drag_page(px, W, 10, 10, 22, 28, 7);
	char text[8];
	snprintf(text, sizeof text, "%d", count > 999 ? 999 : count);
	int n = (int)strlen(text), cell = 2, gw = 3 * cell, gap = 2, tw = n * gw + (n - 1) * gap;
	int bh = 16, bw = tw + 10 < bh ? bh : tw + 10, bx = W - bw - 1, by = H - bh - 1;
	for (int y = 0; y < bh; y++)
		for (int x = 0; x < bw; x++) {
			/* (a pill: round ends) */
			double r = bh / 2.0, cx = x < r ? r : x > bw - r ? bw - r : x + 0.5, dx = x + 0.5 - cx, dy = y + 0.5 - r;
			if (dx * dx + dy * dy <= r * r)
				px[(by + y) * W + bx + x] = 0xff89b4fa;
		}
	int x0 = bx + (bw - tw) / 2, y0 = by + (bh - 5 * cell) / 2;
	for (int i = 0; i < n; i++)
		for (int row = 0; row < 5; row++)
			for (int col = 0; col < 3; col++)
				if (drag_digits[text[i] - '0'][row * 3 + col] == '1')
					for (int yy = 0; yy < cell; yy++)
						for (int xx = 0; xx < cell; xx++)
							px[(y0 + row * cell + yy) * W + x0 + i * (gw + gap) + col * cell + xx] = 0xff1e1e2e;
	munmap(px, (size_t)size);
	struct wl_proxy *pool = wl.marshal_flags(dr.shm, 0, dr.pool_i, wl.version(dr.shm), 0, NULL, fd, size);
	close(fd);
	if (!pool)
		return NULL;
	/* (format 0: ARGB8888) */
	dr.icon_buffer = wl.marshal_flags(pool, 0, dr.buffer_i, wl.version(pool), 0, NULL, 0, W, H, stride, 0);
	wl.marshal_flags(pool, 1, NULL, wl.version(pool), WL_MARSHAL_FLAG_DESTROY);   /* wl_shm_pool.destroy */
	if (!dr.icon_buffer)
		return NULL;
	struct wl_proxy *surface = wl.marshal_flags(dr.compositor, 0, wl.surface_i, wl.version(dr.compositor), 0, NULL);
	if (!surface)
		return NULL;
	/* (attach, at a little off the pointer; damage; commit) */
	wl.marshal_flags(surface, 1, NULL, wl.version(surface), 0, dr.icon_buffer, 8, 8);
	wl.marshal_flags(surface, 2, NULL, wl.version(surface), 0, 0, 0, W, H);
	wl.marshal_flags(surface, 6, NULL, wl.version(surface), 0);
	return surface;
}

/* a path as a file:// URI: what isn't plain in a path written %XX */
static void uri_add(char **out, size_t *len, const char *path)
{
	static const char hex[] = "0123456789ABCDEF";
	size_t need = *len + 8 + strlen(path) * 3 + 3;
	*out = realloc(*out, need);
	char *o = *out + *len;
	o += sprintf(o, "file://");
	for (const unsigned char *p = (const unsigned char *)path; *p; p++) {
		if (isalnum(*p) || strchr("/-._~!$&'()*+,;=:@", *p))
			*o++ = (char)*p;
		else {
			*o++ = '%';
			*o++ = hex[*p >> 4];
			*o++ = hex[*p & 15];
		}
	}
	*o++ = '\r';
	*o++ = '\n';
	*o = 0;
	*len = (size_t)(o - *out);
}

/* files dragged out of a window, from its canvas: true if the drag began
 * (the compositor has it, and the pointer, until it's dropped) */
static int drag_out(int64_t canvas, char **paths, int n)
{
	Item *c = &items[canvas - 1];
	Item *w = &items[c->win - 1];
	if (n <= 0 || dr.source || !w->sw || !drag_ready() || !dr.pointer || !dr.press_serial) {
		DRAGS_SAY("not begun: %s", n <= 0 ? "nothing to drag" : dr.source ? "a drag already going" : !w->sw ? "no window" :
			  !drag_ready() ? "not on Wayland, or no seat or data device manager" : !dr.pointer ? "no pointer of our own" : "no press heard");
		return 0;
	}
	struct wl_proxy *origin = SDL_GetPointerProperty(SDL_GetWindowProperties(w->sw), SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, NULL);
	if (!origin) {
		DRAGS_SAY("not begun: the window has no Wayland surface");
		return 0;
	}
	free(dr.uris);
	free(dr.paths);
	dr.uris = NULL;
	dr.paths = NULL;
	size_t ulen = 0, plen = 0;
	for (int i = 0; i < n; i++) {
		uri_add(&dr.uris, &ulen, paths[i]);
		size_t add = strlen(paths[i]) + 2;
		dr.paths = realloc(dr.paths, plen + add + 1);
		plen += (size_t)sprintf(dr.paths + plen, "%s%s", i ? "\n" : "", paths[i]);
	}
	/* the source: what's offered, and that it can be copied or moved */
	dr.source = wl.marshal_flags(dr.manager, 0, dr.ds_i, wl.version(dr.manager), 0, NULL);   /* create_data_source */
	if (!dr.source)
		return 0;
	wl.add_listener(dr.source, source_listener, NULL);
	/* (the files alone, as text/uri-list, as file browsers drag them: offered
	 * plain text as well, SDL 3.4 saw files, then read the text, and found
	 * no file in it, as its paths weren't file:// URIs) */
	wl.marshal_flags(dr.source, 0, NULL, wl.version(dr.source), 0, "text/uri-list");   /* offer */
	if (wl.version(dr.source) >= 3)
		wl.marshal_flags(dr.source, 2, NULL, wl.version(dr.source), 0, DND_COPY | DND_MOVE);   /* set_actions */
	dr.device = wl.marshal_flags(dr.manager, 1, dr.dd_i, wl.version(dr.manager), 0, NULL, dr.seat);   /* get_data_device */
	if (!dr.device) {
		drag_over(0);
		dr.over = 0;
		return 0;
	}
	dr.icon = drag_icon(n);
	/* start_drag: the source, the window's surface, the icon, the press's serial */
	wl.marshal_flags(dr.device, 0, NULL, wl.version(dr.device), 0, dr.source, origin, dr.icon, dr.press_serial);
	struct wl_proxy *display = SDL_GetPointerProperty(SDL_GetGlobalProperties(), SDL_PROP_GLOBAL_VIDEO_WAYLAND_WL_DISPLAY_POINTER, NULL);
	if (display)
		wl.flush(display);
	dr.canvas = canvas;
	dr.action = 0;
	dr.dropped = 0;
	dr.over = 0;
	DRAGS_SAY("begun: %d file(s), from the press of serial %u", n, dr.press_serial);
	return 1;
}

/* at the loop's turn: a drag that's over told to its canvas */
static void drag_tick(void)
{
	if (!dr.over)
		return;
	dr.over = 0;
	int64_t id = dr.canvas;
	dr.canvas = 0;
	if (id < 1 || id > nitems || items[id - 1].kind != K_CANVAS)
		return;
	Item *it = &items[id - 1];
	it->drag_action = dr.action;
	items[it->win - 1].dirty = 1;
	if (it->dragged_out.fn)
		call(it->dragged_out, it->win);
}

#elif defined(__APPLE__)

/* On a Mac: AppKit's dragging session (gui_drag_mac.m), begun from the
 * window SDL made, and told here how it ended. */
int cby_mac_drag_out(void *window, const char **paths, int n);

static struct {
	int64_t canvas;   /* told when it's over */
	int action;       /* what was taken: 1 copy, 2 move (0: nothing) */
	int over;         /* 1: done, the canvas to be told */
} mdr;

void cby_mac_drag_over(int dropped, int action)
{
	DRAGS_SAY("over: %s", !dropped ? "dropped where nothing took it (or let go)" : action == 2 ? "taken, moved" : "taken, copied");
	mdr.action = dropped ? action : 0;
	mdr.over = 1;
}

static int drag_out(int64_t canvas, char **paths, int n)
{
	Item *c = &items[canvas - 1];
	Item *w = &items[c->win - 1];
	void *nswindow = w->sw ? SDL_GetPointerProperty(SDL_GetWindowProperties(w->sw), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL) : NULL;
	if (n <= 0 || !nswindow || mdr.canvas) {
		DRAGS_SAY("not begun: %s", n <= 0 ? "nothing to drag" : !nswindow ? "no Mac window" : "a drag already going");
		return 0;
	}
	if (!cby_mac_drag_out(nswindow, (const char **)paths, n)) {
		DRAGS_SAY("not begun: AppKit didn't begin it");
		return 0;
	}
	DRAGS_SAY("begun: %d file(s)", n);
	mdr.canvas = canvas;
	mdr.action = 0;
	mdr.over = 0;
	return 1;
}

/* at the loop's turn: a drag that's over told to its canvas */
static void drag_tick(void)
{
	if (!mdr.over)
		return;
	mdr.over = 0;
	int64_t id = mdr.canvas;
	mdr.canvas = 0;
	if (id < 1 || id > nitems || items[id - 1].kind != K_CANVAS)
		return;
	Item *it = &items[id - 1];
	it->drag_action = mdr.action;
	items[it->win - 1].dirty = 1;
	if (it->dragged_out.fn)
		call(it->dragged_out, it->win);
}

static int drag_ready(void) { return 1; }

#else

static int drag_out(int64_t canvas, char **paths, int n)
{
	DRAGS_SAY("not begun: no drags out here (not Wayland, or a Mac)");
	return 0;
}
static void drag_tick(void) { }
static int drag_ready(void) { return 0; }

#endif
