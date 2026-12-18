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

static struct {
	int looked;
	void *(*context_new)(int);
	void *(*keymap_new)(void *, const struct vk_rule_names *, int);
	char *(*as_string)(void *, int);
	void (*keymap_unref)(void *);
	void (*context_unref)(void *);
	int (*syms_by_level)(void *, uint32_t, uint32_t, uint32_t, const uint32_t **);
	int (*to_utf8)(uint32_t, char *, size_t);
	int (*sym_name)(uint32_t, char *, size_t);
} xk;

#define XK_FN(field, name) do { void *p_ = dlsym(lib, name); memcpy(&xk.field, &p_, sizeof p_); } while (0)

/* libxkbcommon (SDL has it loaded already): 1 if it's there */
static int xk_ready(void)
{
	if (xk.looked)
		return xk.context_new != NULL;
	xk.looked = 1;
	void *lib = dlopen("libxkbcommon.so.0", RTLD_NOW | RTLD_NOLOAD);
	if (!lib)
		lib = dlopen("libxkbcommon.so.0", RTLD_NOW);
	if (!lib)
		return 0;
	XK_FN(context_new, "xkb_context_new");
	XK_FN(keymap_new, "xkb_keymap_new_from_names");
	XK_FN(as_string, "xkb_keymap_get_as_string");
	XK_FN(keymap_unref, "xkb_keymap_unref");
	XK_FN(context_unref, "xkb_context_unref");
	XK_FN(syms_by_level, "xkb_keymap_key_get_syms_by_level");
	XK_FN(to_utf8, "xkb_keysym_to_utf8");
	XK_FN(sym_name, "xkb_keysym_get_name");
	if (!xk.context_new || !xk.keymap_new || !xk.as_string || !xk.keymap_unref || !xk.context_unref || !xk.syms_by_level ||
	    !xk.to_utf8 || !xk.sym_name) {
		xk.context_new = NULL;
		return 0;
	}
	return 1;
}

/* a layout's keymap ("us", "gr(polytonic)", "cabby(greek)": a variant in
 * parentheses), and its context, to let go of with xk_done (NULL: none) */
static void *xk_keymap(const char *layout, void **context)
{
	*context = NULL;
	if (!xk_ready())
		return NULL;
	*context = xk.context_new(0);
	if (!*context)
		return NULL;
	char name[64] = "us", variant[64] = "";
	if (layout && *layout) {
		snprintf(name, sizeof name, "%s", layout);
		char *open = strchr(name, '(');
		if (open) {
			*open = '\0';
			snprintf(variant, sizeof variant, "%s", open + 1);
			char *close = strchr(variant, ')');
			if (close)
				*close = '\0';
		}
	}
	/* (AltGr as the third level, as most layouts have it already: Latin's,
	 * Old English's own say so too) */
	struct vk_rule_names names = { NULL, NULL, name, variant, "lv3:ralt_switch" };
	return xk.keymap_new(*context, &names, 0);
}

static void xk_done(void *keymap, void *context)
{
	if (keymap)
		xk.keymap_unref(keymap);
	if (context)
		xk.context_unref(context);
}

static char *vk_keymap_text(const char *layout)
{
	void *context;
	void *keymap = xk_keymap(layout, &context);
	char *text = keymap ? xk.as_string(keymap, 1) : NULL;   /* (1: XKB_KEYMAP_FORMAT_TEXT_V1) */
	xk_done(keymap, context);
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
	/* a key by where it is: code:N, its evdev number (code:16 is where a US
	 * keyboard's q is), whatever the layout puts there */
	if (strncmp(key, "code:", 5) == 0) {
		int n = atoi(key + 5);
		return n > 0 && n < 248 ? n : 0;
	}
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
		else if (n == 5 && strncmp(k, "altgr", 5) == 0)
			mods |= 128;   /* (Mod5: the third level, AltGr's) */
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

/* ---- a layout's keys, for an on-screen keyboard to show: a line for each
 * key a US keyboard types a character with (its evdev number, then what
 * it types alone, with Shift, with AltGr, and with AltGr and Shift, apart
 * by tabs). A dead key's shown as its mark (´ for dead_acute). Read from
 * the layout's keymap, by libxkbcommon. */

static const int layout_codes[] = { 2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 16, 17, 18, 19,
				    20, 21, 22, 23, 24, 25, 26, 27, 30, 31, 32, 33, 34, 35, 36, 37,
				    38, 39, 40, 41, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53 };

/* a dead key's mark (NULL: not a dead key) */
static const char *dead_mark(const char *name)
{
	static const char *const marks[][2] = {
		{ "dead_grave", "`" }, { "dead_acute", "\u00b4" }, { "dead_circumflex", "^" }, { "dead_tilde", "~" },
		{ "dead_perispomeni", "\u1fc0" }, { "dead_macron", "\u00af" }, { "dead_breve", "\u02d8" },
		{ "dead_abovedot", "\u02d9" }, { "dead_diaeresis", "\u00a8" }, { "dead_abovering", "\u02da" },
		{ "dead_doubleacute", "\u02dd" }, { "dead_caron", "\u02c7" }, { "dead_cedilla", "\u00b8" },
		{ "dead_ogonek", "\u02db" }, { "dead_iota", "\u037a" }, { "dead_psili", "\u1fbf" },
		{ "dead_dasia", "\u1ffe" }, { "dead_stroke", "/" }, { "dead_belowdot", "." }, { "dead_hook", "\u02c0" },
		{ "dead_horn", "\u031b" }, { "dead_greek", "\u00b5" },
	};
	for (size_t i = 0; i < sizeof marks / sizeof marks[0]; i++)
		if (strcmp(name, marks[i][0]) == 0)
			return marks[i][1];
	return NULL;
}

static char *layout_keys_text;
static size_t layout_keys_size;

int64_t cby_gui_layout_keys_length(const char *layout)
{
	free(layout_keys_text);
	layout_keys_text = NULL;
	layout_keys_size = 0;
	void *context;
	void *keymap = xk_keymap(layout, &context);
	if (!keymap) {
		xk_done(keymap, context);
		return 0;
	}
	size_t room = 64 * sizeof layout_codes / sizeof layout_codes[0] * 4;
	layout_keys_text = malloc(room);
	if (!layout_keys_text) {
		xk_done(keymap, context);
		return 0;
	}
	size_t at = 0;
	for (size_t i = 0; i < sizeof layout_codes / sizeof layout_codes[0]; i++) {
		at += (size_t)snprintf(layout_keys_text + at, room - at, "%d", layout_codes[i]);
		for (uint32_t level = 0; level < 4; level++) {
			const uint32_t *syms = NULL;
			char got[64] = "";
			if (xk.syms_by_level(keymap, (uint32_t)layout_codes[i] + 8, 0, level, &syms) > 0) {
				char name[64];
				const char *mark = xk.sym_name(syms[0], name, sizeof name) > 0 ? dead_mark(name) : NULL;
				if (mark)
					snprintf(got, sizeof got, "%s", mark);
				else if (xk.to_utf8(syms[0], got, sizeof got) <= 0 || (unsigned char)got[0] < 32 || got[0] == 127)
					got[0] = '\0';
			}
			at += (size_t)snprintf(layout_keys_text + at, room - at, "\t%s", got);
		}
		at += (size_t)snprintf(layout_keys_text + at, room - at, "\n");
	}
	xk_done(keymap, context);
	layout_keys_size = at;
	return (int64_t)at;
}

char cby_gui_layout_keys_char(int64_t i) { return layout_keys_text && i >= 0 && (size_t)i < layout_keys_size ? layout_keys_text[i] : 0; }

#else

static int vk_type(const char *key, const char *layout) { return 0; }
int64_t cby_gui_layout_keys_length(const char *layout) { return 0; }
char cby_gui_layout_keys_char(int64_t i) { return 0; }

#endif

/* a key typed into the window with the keyboard, as if on a keyboard */
bool cby_gui_type_key(const char *key, const char *layout) { return vk_type(key, layout) != 0; }
