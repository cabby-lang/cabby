/* vptr: a virtual mouse for tests, kept while it reads commands from stdin:
 *   abs X Y W H   the pointer to X, Y of a W by H screen
 *   down / up     the left button
 *   wait MS */
#include <wayland-client.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static const struct wl_interface vp_i;
static const struct wl_interface *types[] = { NULL, NULL, NULL, NULL, NULL, &wl_seat_interface, &vp_i, &wl_seat_interface, &wl_output_interface, &vp_i };
static const struct wl_message vp_requests[] = {
	{ "motion", "uff", types }, { "motion_absolute", "uuuuu", types }, { "button", "uuu", types },
	{ "axis", "uuf", types }, { "frame", "", types }, { "axis_source", "u", types }, { "axis_stop", "uu", types },
	{ "axis_discrete", "uufi", types }, { "destroy", "", types },
};
static const struct wl_interface vp_i = { "zwlr_virtual_pointer_v1", 2, 9, vp_requests, 0, NULL };
static const struct wl_message mgr_requests[] = {
	{ "create_virtual_pointer", "?on", types + 5 }, { "destroy", "", types }, { "create_virtual_pointer_with_output", "2?o?on", types + 7 },
};
static const struct wl_interface mgr_i = { "zwlr_virtual_pointer_manager_v1", 2, 3, mgr_requests, 0, NULL };

static struct wl_proxy *mgr; static struct wl_seat *seat;
static void global(void *d, struct wl_registry *r, uint32_t name, const char *iface, uint32_t v) {
	if (!strcmp(iface, "zwlr_virtual_pointer_manager_v1")) mgr = wl_registry_bind(r, name, &mgr_i, 1);
	else if (!strcmp(iface, "wl_seat") && !seat) seat = wl_registry_bind(r, name, &wl_seat_interface, 1);
}
static void gone(void *d, struct wl_registry *r, uint32_t n) {}
static const struct wl_registry_listener rl = { global, gone };
static uint32_t ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }

int main(void) {
	struct wl_display *dpy = wl_display_connect(NULL);
	if (!dpy) { fprintf(stderr, "vptr: no display\n"); return 1; }
	struct wl_registry *reg = wl_display_get_registry(dpy);
	wl_registry_add_listener(reg, &rl, NULL);
	wl_display_roundtrip(dpy);
	if (!mgr) { fprintf(stderr, "vptr: no virtual pointer manager\n"); return 1; }
	struct wl_proxy *p = wl_proxy_marshal_flags(mgr, 0, &vp_i, 1, 0, seat, NULL);
	wl_display_roundtrip(dpy);
	char line[256];
	while (fgets(line, sizeof line, stdin)) {
		unsigned x, y, w, h; int n;
		if (sscanf(line, "abs %u %u %u %u", &x, &y, &w, &h) == 4) {
			wl_proxy_marshal_flags(p, 1, NULL, 1, 0, ms(), x, y, w, h);
			wl_proxy_marshal_flags(p, 4, NULL, 1, 0);
		} else if (!strncmp(line, "down", 4) || !strncmp(line, "up", 2)) {
			wl_proxy_marshal_flags(p, 2, NULL, 1, 0, ms(), 0x110, line[0] == 'd' ? 1 : 0);
			wl_proxy_marshal_flags(p, 4, NULL, 1, 0);
		} else if (sscanf(line, "wait %d", &n) == 1) {
			wl_display_flush(dpy);
			usleep(n * 1000);
			continue;
		}
		wl_display_roundtrip(dpy);
	}
	wl_proxy_marshal_flags(p, 8, NULL, 1, WL_MARSHAL_FLAG_DESTROY);
	wl_display_roundtrip(dpy);
	return 0;
}
