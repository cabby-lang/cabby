/* gui_snap.h -- a picture of what's on a screen now (cabbar's workspace
 * carousel shows one of each workspace). Included by gui.c, after
 * gui_drag.h (whose shared memory this uses).
 *
 * On Wayland it's wlr-screencopy (Sway, Hyprland, river, labwc and
 * Cabpatch have it): a frame asked of the compositor for a screen, which
 * says what buffer it wants (its size and format); one's made in shared
 * memory and handed over; the compositor copies the screen into it at its
 * next frame and says it's ready. Version 1 is all that's asked for:
 * those four events, no damage and no dmabuf.
 *
 * What's copied is made smaller here as it's read, each pixel of the
 * picture the average of those it covers (so a 1920 by 1080 screen read to
 * 320 wide is 6 by 6 pixels a pixel), and handed to the images library as
 * a picture. Elsewhere (X11, a Mac, a test's offscreen window, a
 * compositor without screencopy) the picture is empty. */

#ifdef HAVE_LAYER_SHELL

/* the protocol's two interfaces (wlr-screencopy-unstable-v1.xml), as
 * wayland-scanner would write them */
static const struct wl_interface snap_frame_i;
static const struct wl_interface *snap_types[] = {
	NULL, NULL, NULL, NULL,   /* 0-3: numbers */
	&snap_frame_i,            /* 4: capture_output: the new frame */
	NULL,                     /* 5:   overlay_cursor */
	NULL,                     /* 6:   the wl_output (filled in when it's first used) */
	&snap_frame_i,            /* 7: capture_output_region: the new frame */
	NULL,                     /* 8:   overlay_cursor */
	NULL,                     /* 9:   the wl_output */
	NULL, NULL, NULL, NULL,   /* 10-13: the region */
	NULL,                     /* 14: copy's wl_buffer */
};
static const struct wl_message snap_manager_requests[] = {
	{ "capture_output", "nio", snap_types + 4 },
	{ "capture_output_region", "nioiiii", snap_types + 7 },
	{ "destroy", "", snap_types },
};
static const struct wl_interface snap_manager_i = { "zwlr_screencopy_manager_v1", 1, 3, snap_manager_requests, 0, NULL };
static const struct wl_message snap_frame_requests[] = {
	{ "copy", "o", snap_types + 14 },
	{ "destroy", "", snap_types },
};
static const struct wl_message snap_frame_events[] = {
	{ "buffer", "uuuu", snap_types },
	{ "flags", "u", snap_types },
	{ "ready", "uuu", snap_types },
	{ "failed", "", snap_types },
};
static const struct wl_interface snap_frame_i = { "zwlr_screencopy_frame_v1", 1, 2, snap_frame_requests, 4,
						  snap_frame_events };

static struct {
	int looked;
	struct wl_proxy *registry, *manager;
} sn;

/* what a frame's said: kept on the heap, as the listener's told of it */
typedef struct {
	uint32_t format, width, height, stride, flags;
	int buffered, ready, failed;
} SnapNews;

static void snap_buffer(void *d, struct wl_proxy *f, uint32_t format, uint32_t w, uint32_t h, uint32_t stride)
{
	SnapNews *n = d;
	n->format = format;
	n->width = w;
	n->height = h;
	n->stride = stride;
	n->buffered = 1;
}
static void snap_flags(void *d, struct wl_proxy *f, uint32_t flags) { ((SnapNews *)d)->flags = flags; }
static void snap_ready(void *d, struct wl_proxy *f, uint32_t hi, uint32_t lo, uint32_t ns) { ((SnapNews *)d)->ready = 1; }
static void snap_failed(void *d, struct wl_proxy *f) { ((SnapNews *)d)->failed = 1; }
static void (*snap_listener[])(void) = { (void (*)(void))snap_buffer, (void (*)(void))snap_flags,
					 (void (*)(void))snap_ready, (void (*)(void))snap_failed };

static void snap_global(void *d, struct wl_proxy *reg, uint32_t name, const char *iface, uint32_t version)
{
	if (strcmp(iface, "zwlr_screencopy_manager_v1") == 0 && !sn.manager)
		sn.manager = wl.marshal_flags(reg, 0, &snap_manager_i, 1, 0, name, snap_manager_i.name, 1, NULL);
}
static void snap_global_removed(void *d, struct wl_proxy *reg, uint32_t name) { }
static void (*snap_registry_listener[])(void) = { (void (*)(void))snap_global, (void (*)(void))snap_global_removed };

/* the compositor's screencopy, once (and the screens, and shared memory) */
static int snap_able(void)
{
	if (sn.looked)
		return sn.manager != NULL;
	sn.looked = 1;
	layer_shell();   /* (the screens, by name) */
	drag_ready();    /* (wl_shm) */
	if (!wl.ok || !way.display || !dr.shm || !dr.pool_i || !dr.buffer_i)
		return 0;
	snap_types[6] = snap_types[9] = wl.output_i;
	snap_types[14] = dr.buffer_i;
	sn.registry = wl.marshal_flags(way.display, 1, wl.registry_i, wl.version(way.display), 0, NULL);
	if (!sn.registry)
		return 0;
	wl.add_listener(sn.registry, snap_registry_listener, NULL);
	wl.roundtrip(way.display);
	return sn.manager != NULL;
}

/* the compositor asked until n says so, or a second's gone by */
static void snap_wait(SnapNews *n, int buffer)
{
	for (int i = 0; i < 500; i++) {
		if (n->failed || (buffer ? n->buffered : n->ready))
			return;
		wl.roundtrip(way.display);
		if (n->failed || (buffer ? n->buffered : n->ready))
			return;
		SDL_Delay(2);
	}
	n->failed = 1;
}

extern int64_t cby_image_from_rgba(int64_t w, int64_t h, const uint8_t *px) __attribute__((weak));

/* the screen named so (empty: the first) as a picture width wide (0 for
 * the screen's own size; its shape kept): 0 if it can't be had */
static int64_t snapshot(const char *screen, int width)
{
	if (!cby_image_from_rgba || !snap_able() || way.nscreens == 0)
		return 0;
	struct wl_proxy *output = screen && *screen ? screen_named(screen) : way.screens[0].output;
	if (!output)
		return 0;
	SnapNews *n = calloc(1, sizeof *n);
	if (!n)
		return 0;
	int64_t picture = 0;
	struct wl_proxy *frame = wl.marshal_flags(sn.manager, 0, &snap_frame_i, 1, 0, NULL, 0, output);
	struct wl_proxy *buffer = NULL;
	uint8_t *px = MAP_FAILED;
	size_t size = 0;
	if (!frame)
		goto done;
	wl.add_listener(frame, snap_listener, n);
	snap_wait(n, 1);
	/* (the 32-bit formats: ARGB/XRGB8888 are 0 and 1, the others by their fourcc) */
	int bgr = n->format == 0 || n->format == 1, rgb = n->format == 0x34324241 || n->format == 0x34324258;
	if (n->failed || (!bgr && !rgb) || n->width == 0 || n->height == 0 || n->stride < n->width * 4)
		goto done;
	size = (size_t)n->stride * n->height;
	const char *dir = getenv("XDG_RUNTIME_DIR");
	char name[512];
	snprintf(name, sizeof name, "%s/cabby-snap-XXXXXX", dir && *dir ? dir : "/tmp");
	int fd = mkstemp(name);
	if (fd < 0)
		goto done;
	unlink(name);
	if (ftruncate(fd, (off_t)size) != 0) {
		close(fd);
		goto done;
	}
	px = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	struct wl_proxy *pool = px == MAP_FAILED ? NULL : wl.marshal_flags(dr.shm, 0, dr.pool_i, wl.version(dr.shm), 0, NULL, fd, (int32_t)size);
	close(fd);
	if (!pool)
		goto done;
	buffer = wl.marshal_flags(pool, 0, dr.buffer_i, wl.version(pool), 0, NULL, 0, (int32_t)n->width, (int32_t)n->height,
				  (int32_t)n->stride, n->format);
	wl.marshal_flags(pool, 1, NULL, wl.version(pool), WL_MARSHAL_FLAG_DESTROY);   /* wl_shm_pool.destroy */
	if (!buffer)
		goto done;
	wl.marshal_flags(frame, 0, NULL, 1, 0, buffer);   /* copy */
	snap_wait(n, 0);
	if (!n->ready)
		goto done;
	/* made smaller as it's read: each pixel the average of the screen's it covers */
	int sw = (int)n->width, sh = (int)n->height;
	int w = width > 0 && width < sw ? width : sw;
	int h = (int)((int64_t)sh * w / sw);
	if (h < 1)
		h = 1;
	uint8_t *out = malloc((size_t)w * (size_t)h * 4);
	if (!out)
		goto done;
	int upside_down = n->flags & 1;   /* (y_invert) */
	for (int y = 0; y < h; y++) {
		int y0 = (int)((int64_t)y * sh / h), y1 = (int)((int64_t)(y + 1) * sh / h);
		if (y1 <= y0)
			y1 = y0 + 1;
		for (int x = 0; x < w; x++) {
			int x0 = (int)((int64_t)x * sw / w), x1 = (int)((int64_t)(x + 1) * sw / w);
			if (x1 <= x0)
				x1 = x0 + 1;
			uint32_t r = 0, g = 0, b = 0, count = 0;
			for (int yy = y0; yy < y1; yy++) {
				const uint8_t *row = px + (size_t)(upside_down ? sh - 1 - yy : yy) * n->stride;
				for (int xx = x0; xx < x1; xx++) {
					const uint8_t *p = row + (size_t)xx * 4;
					/* (little-endian: ARGB8888 is B, G, R, A in memory; ABGR8888 R, G, B, A) */
					r += bgr ? p[2] : p[0];
					g += p[1];
					b += bgr ? p[0] : p[2];
					count++;
				}
			}
			uint8_t *o = out + ((size_t)y * w + x) * 4;
			o[0] = (uint8_t)(r / count);
			o[1] = (uint8_t)(g / count);
			o[2] = (uint8_t)(b / count);
			o[3] = 255;
		}
	}
	picture = cby_image_from_rgba(w, h, out);
	free(out);
done:
	if (px != MAP_FAILED)
		munmap(px, size);
	if (buffer)
		wl.marshal_flags(buffer, 0, NULL, wl.version(buffer), WL_MARSHAL_FLAG_DESTROY);   /* wl_buffer.destroy */
	if (frame)
		wl.marshal_flags(frame, 1, NULL, 1, WL_MARSHAL_FLAG_DESTROY);   /* zwlr_screencopy_frame_v1.destroy */
	free(n);   /* (the frame's gone: nothing's told it any more) */
	return picture;
}

#else

static int64_t snapshot(const char *screen, int width) { return 0; }

#endif

/* what's on a screen now, as a picture (images.picture's id; 0: empty) */
int64_t cby_gui_snapshot(const char *screen, int64_t width)
{
	if (width < 0 || width > 32768)
		width = 0;
	return snapshot(screen, (int)width);
}
