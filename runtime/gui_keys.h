/* gui_keys.h -- keys typed for a person, into whatever window has the
 * keyboard: what an on-screen keyboard does (cabbar's). Included by gui.c,
 * after gui_drag.h (whose seat this uses).
 *
 * On Wayland it's a virtual keyboard (zwp_virtual_keyboard_v1: Sway,
 * Cabpatch and most wlroots compositors have it): made for the seat, told
 * its keymap (an XKB one, made by libxkbcommon, which SDL has loaded
 * already, for the layout asked: "us" if none), then sent keys as a real
 * keyboard sends them, by their evdev numbers, and its modifiers. The
 * compositor hands them to the window with the keyboard, as if typed.
 *
 * A key's named as the gui's keys are ("a", "enter", "f2", "left"), or as
 * the character it types ("A", "!", "?": Shift's added, as on a US
 * keyboard); "ctrl+", "shift+", "alt+" and "super+" in front hold those.
 * Elsewhere (X11, a Mac, a test's offscreen window) nothing's typed. */

#ifdef HAVE_LAYER_SHELL

/* the protocol's two interfaces (virtual-keyboard-unstable-v1.xml) */
static const struct wl_interface vk_keyboard_i;
static const struct wl_interface *vk_types[] = {
	NULL, NULL, NULL, NULL,   /* 0-3: numbers, and keymap's fd */
	NULL,                     /* 4: create_virtual_keyboard's seat (filled in when it's used) */
	&vk_keyboard_i,           /* 5:   the new keyboard */
};
static const struct wl_message vk_manager_requests[] = {
	{ "create_virtual_keyboard", "on", vk_types + 4 },
};
static const struct wl_interface vk_manager_i = { "zwp_virtual_keyboard_manager_v1", 1, 1, vk_manager_requests, 0, NULL };
static const struct wl_message vk_keyboard_requests[] = {
	{ "keymap", "uhu", vk_types },
	{ "key", "uuu", vk_types },
	{ "modifiers", "uuuu", vk_types },
	{ "destroy", "", vk_types },
};
static const struct wl_interface vk_keyboard_i = { "zwp_virtual_keyboard_v1", 1, 4, vk_keyboard_requests, 0, NULL };
enum { VK_KEYMAP, VK_KEY, VK_MODIFIERS, VK_DESTROY };

static struct {
	int looked;
	struct wl_proxy *registry, *manager, *keyboard;
	char layout[64];
} vk;

static void vk_global(void *d, struct wl_proxy *reg, uint32_t name, const char *iface, uint32_t version)
{
	if (strcmp(iface, "zwp_virtual_keyboard_manager_v1") == 0 && !vk.manager)
		vk.manager = wl.marshal_flags(reg, 0, &vk_manager_i, 1, 0, name, vk_manager_i.name, 1, NULL);
}
static void vk_global_removed(void *d, struct wl_proxy *reg, uint32_t name) { }
static void (*vk_registry_listener[])(void) = { (void (*)(void))vk_global, (void (*)(void))vk_global_removed };

/* libxkbcommon's, as much as is used: a keymap for a layout, as text */
struct vk_rule_names {
	const char *rules, *model, *layout, *variant, *options;
};

static char *vk_keymap_text(const char *layout)
{
	void *lib = dlopen("libxkbcommon.so.0", RTLD_NOW | RTLD_NOLOAD);
	if (!lib)
		lib = dlopen("libxkbcommon.so.0", RTLD_NOW);
	if (!lib)
		return NULL;
	void *(*context_new)(int) = (void *(*)(int))dlsym(lib, "xkb_context_new");
	void *(*keymap_new)(void *, const struct vk_rule_names *, int) =
		(void *(*)(void *, const struct vk_rule_names *, int))dlsym(lib, "xkb_keymap_new_from_names");
	char *(*as_string)(void *, int) = (char *(*)(void *, int))dlsym(lib, "xkb_keymap_get_as_string");
	void (*keymap_unref)(void *) = (void (*)(void *))dlsym(lib, "xkb_keymap_unref");
	void (*context_unref)(void *) = (void (*)(void *))dlsym(lib, "xkb_context_unref");
	if (!context_new || !keymap_new || !as_string || !keymap_unref || !context_unref)
		return NULL;
	void *context = context_new(0);
	if (!context)
		return NULL;
	struct vk_rule_names names = { NULL, NULL, layout && *layout ? layout : "us", NULL, NULL };
	void *keymap = keymap_new(context, &names, 0);
	char *text = keymap ? as_string(keymap, 1) : NULL;   /* (1: XKB_KEYMAP_FORMAT_TEXT_V1) */
	if (keymap)
		keymap_unref(keymap);
	context_unref(context);
	return text;
}

/* the virtual keyboard, made once, with the layout's keymap */
static int vk_ready(const char *layout)
{
	if (vk.keyboard && strcmp(vk.layout, layout && *layout ? layout : "us") == 0)
		return 1;
	if (!vk.looked) {
		vk.looked = 1;
		drag_ready();   /* (the seat) */
		if (!wl.ok || !dr.seat)
			return 0;
		struct wl_proxy *display = SDL_GetPointerProperty(SDL_GetGlobalProperties(),
								  SDL_PROP_GLOBAL_VIDEO_WAYLAND_WL_DISPLAY_POINTER, NULL);
		if (!display)
			return 0;
		vk_types[4] = dr.seat_i;
		vk.registry = wl.marshal_flags(display, 1, wl.registry_i, wl.version(display), 0, NULL);
		if (!vk.registry)
			return 0;
		wl.add_listener(vk.registry, vk_registry_listener, NULL);
		wl.roundtrip(display);
	}
	if (!vk.manager || !dr.seat)
		return 0;
	if (!vk.keyboard)
		vk.keyboard = wl.marshal_flags(vk.manager, 0, &vk_keyboard_i, 1, 0, dr.seat, NULL);
	if (!vk.keyboard)
		return 0;
	/* its keymap, in shared memory */
	char *text = vk_keymap_text(layout);
	if (!text)
		return 0;
	size_t size = strlen(text) + 1;
	const char *dir = getenv("XDG_RUNTIME_DIR");
	char name[512];
	snprintf(name, sizeof name, "%s/cabby-keymap-XXXXXX", dir && *dir ? dir : "/tmp");
	int fd = mkstemp(name);
	if (fd < 0) {
		free(text);
		return 0;
	}
	unlink(name);
	int ok = write(fd, text, size) == (ssize_t)size;
	free(text);
	if (ok)
		wl.marshal_flags(vk.keyboard, VK_KEYMAP, NULL, 1, 0, 1u, fd, (uint32_t)size);   /* (1: XKB v1) */
	close(fd);
	if (!ok)
		return 0;
	snprintf(vk.layout, sizeof vk.layout, "%s", layout && *layout ? layout : "us");
	/* (no modifiers held: the compositor makes it the keyboard now, handing
	 * the window with the keys its keymap, before the first key, which
	 * would otherwise come with the keymap and be lost) */
	wl.marshal_flags(vk.keyboard, VK_MODIFIERS, NULL, 1, 0, 0u, 0u, 0u, 0u);
	struct wl_proxy *display = SDL_GetPointerProperty(SDL_GetGlobalProperties(),
							  SDL_PROP_GLOBAL_VIDEO_WAYLAND_WL_DISPLAY_POINTER, NULL);
	if (display)
		wl.roundtrip(display);
	return 1;
}

/* a key's evdev number by its name (0: none), and whether it's Shift's on a US keyboard */
static int vk_code(const char *key, int *shifted)
{
	static const struct {
		const char *name;
		int code;
	} named[] = {
		{ "escape", 1 }, { "backspace", 14 }, { "tab", 15 }, { "enter", 28 }, { "return", 28 }, { "space", 57 },
		{ "capslock", 58 }, { "f1", 59 }, { "f2", 60 }, { "f3", 61 }, { "f4", 62 }, { "f5", 63 }, { "f6", 64 },
		{ "f7", 65 }, { "f8", 66 }, { "f9", 67 }, { "f10", 68 }, { "f11", 87 }, { "f12", 88 }, { "home", 102 },
		{ "up", 103 }, { "pageup", 104 }, { "left", 105 }, { "right", 106 }, { "end", 107 }, { "down", 108 },
		{ "pagedown", 109 }, { "insert", 110 }, { "delete", 111 }, { "menu", 127 },
	};
	*shifted = 0;
	if (strlen(key) > 1) {
		for (size_t i = 0; i < sizeof named / sizeof named[0]; i++)
			if (strcmp(key, named[i].name) == 0)
				return named[i].code;
		return 0;
	}
	/* one character: its key on a US keyboard, Shift's or not */
	static const char plain[] = "1234567890-=qwertyuiop[]asdfghjkl;'`\\zxcvbnm,./ ";
	static const char shift[] = "!@#$%^&*()_+QWERTYUIOP{}ASDFGHJKL:\"~|ZXCVBNM<>? ";
	static const int codes[] = { 2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 16, 17, 18, 19,
				     20, 21, 22, 23, 24, 25, 26, 27, 30, 31, 32, 33, 34, 35, 36, 37,
				     38, 39, 40, 41, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 57 };
	char c = key[0];
	for (int i = 0; plain[i]; i++) {
		if (plain[i] == c)
			return codes[i];
		if (shift[i] == c) {
			*shifted = c != ' ';
			return codes[i];
		}
	}
	return 0;
}

/* Key ("ctrl+shift+t", "A", "enter") typed: pressed and let go. 1 if it was */
static int vk_type(const char *key, const char *layout)
{
	if (!key || !*key)
		return 0;
	if (!vk_ready(layout)) {
		KEYS_SAY("can't type for a person: no virtual keyboard (%s)", vk.manager ? "its keymap" : "the compositor hasn't one");
		return 0;
	}
	/* (the modifiers in front, each up to its "+"; a key that's "+" itself kept) */
	uint32_t mods = 0;
	const char *k = key;
	for (;;) {
		const char *plus = strchr(k, '+');
		if (!plus || plus == k)
			break;
		size_t n = (size_t)(plus - k);
		if (n == 4 && strncmp(k, "ctrl", 4) == 0)
			mods |= 4;
		else if (n == 5 && strncmp(k, "shift", 5) == 0)
			mods |= 1;
		else if (n == 3 && strncmp(k, "alt", 3) == 0)
			mods |= 8;
		else if (n == 5 && strncmp(k, "super", 5) == 0)
			mods |= 64;
		else
			break;
		k = plus + 1;
	}
	int shifted = 0;
	int code = vk_code(k, &shifted);
	KEYS_SAY("typed for a person (virtual keyboard): %s, key %d, modifiers %u", key, code, mods | (shifted ? 1u : 0u));
	if (!code)
		return 0;
	if (shifted)
		mods |= 1;
	uint32_t now = (uint32_t)SDL_GetTicks();
	wl.marshal_flags(vk.keyboard, VK_MODIFIERS, NULL, 1, 0, mods, 0u, 0u, 0u);
	wl.marshal_flags(vk.keyboard, VK_KEY, NULL, 1, 0, now, (uint32_t)code, 1u);
	wl.marshal_flags(vk.keyboard, VK_KEY, NULL, 1, 0, now + 1, (uint32_t)code, 0u);
	if (mods)
		wl.marshal_flags(vk.keyboard, VK_MODIFIERS, NULL, 1, 0, 0u, 0u, 0u, 0u);
	wl.flush(way.display ? way.display : SDL_GetPointerProperty(SDL_GetGlobalProperties(),
								    SDL_PROP_GLOBAL_VIDEO_WAYLAND_WL_DISPLAY_POINTER, NULL));
	return 1;
}

#else

static int vk_type(const char *key, const char *layout) { return 0; }

#endif

/* a key typed into the window with the keyboard, as if on a keyboard */
bool cby_gui_type_key(const char *key, const char *layout) { return vk_type(key, layout) != 0; }
