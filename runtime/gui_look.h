/* gui_look.h -- the look: the colors, the roundness and the rest that every
 * window's drawn with, gui's own parts (buttons, boxes to type in, lists)
 * and a program's canvases alike. Included by gui.c.
 *
 * It starts as gui's own: light, or dark when the desktop is (CABBY_THEME
 * says which, if it's set; a test script's always light). Then a look file
 * says what it changes: $CABBY_LOOK, else ~/.config/cabby/look (or under
 * $XDG_CONFIG_HOME), a line for each, "name value":
 *
 *	accent #89b4fa
 *	card #1e1e2e
 *	cards yes
 *	card_radius 12
 *
 * A desktop writes it for every Cabby program on it (Cabpatch does, for
 * its Cabby style, or its minimal one); a program can change a value for
 * itself too (gui.set_look), which the file doesn't change back. The file's
 * read as a program starts, and again when it's changed (looked at, at
 * most every two seconds, when something's happening anyway).
 *
 * A color of the look is "@name" anywhere a color's taken ("@accent",
 * "@card"), and "@name/40" is it 40% opaque: a canvas drawn with them
 * changes as the look does. */

#include <sys/stat.h>
#ifdef __APPLE__
#define LOOK_MTIME(st) ((st).st_mtimespec)   /* (a Mac's name for it) */
#else
#define LOOK_MTIME(st) ((st).st_mtim)
#endif

/* gui's own parts' colors, as drawn */
static SDL_FColor C_WINDOW, C_TEXT, C_DIM, C_FIELD, C_BORDER, C_BUTTON, C_BUTTON_HOVER, C_BUTTON_DOWN, C_ACCENT,
	C_SELECTION, C_TRACK, C_SHADOW, C_BAR, C_ON_ACCENT;
static const SDL_FColor C_WHITE = { 1, 1, 1, 1 };
static int dark = -1;
static double look_radius = 6;

/* the look's values, by name: colors as 0xRRGGBB and an opacity; numbers */
enum { L_COLOR, L_NUMBER };
typedef struct {
	const char *name;
	int kind;
	uint32_t rgb;
	double alpha;       /* (a color's) */
	double number;      /* (a number's: yes 1, no 0) */
	int set_here;       /* set by the program: the file doesn't change it */
	const char *says;   /* what it is, for the docs and gui.look_names */
} LookValue;

static LookValue look_values[] = {
	{ "background", L_COLOR, 0, 1, 0, 0, "a window's background (behind its cards, if it has them)" },
	{ "card", L_COLOR, 0, 1, 0, 0, "a card, or a panel" },
	{ "field", L_COLOR, 0, 1, 0, 0, "a box to type in" },
	{ "border", L_COLOR, 0, 1, 0, 0, "a line round something, a divider, and something under the pointer" },
	{ "button", L_COLOR, 0, 1, 0, 0, "a button" },
	{ "track", L_COLOR, 0, 1, 0, 0, "a slider's track, a switch that's off" },
	{ "text", L_COLOR, 0, 1, 0, 0, "text" },
	{ "subtext", L_COLOR, 0, 1, 0, 0, "less important text" },
	{ "faint", L_COLOR, 0, 1, 0, 0, "what can't be used now" },
	{ "accent", L_COLOR, 0, 1, 0, 0, "the one accent: what's chosen, what's on" },
	{ "on_accent", L_COLOR, 0, 1, 0, 0, "text and icons on the accent" },
	{ "good", L_COLOR, 0, 1, 0, 0, "all's well" },
	{ "needs_you", L_COLOR, 0, 1, 0, 0, "something to look at" },
	{ "danger", L_COLOR, 0, 1, 0, 0, "something wrong, or that can't be undone" },
	{ "warm", L_COLOR, 0, 1, 0, 0, "a warm color, for what's changed" },
	{ "radius", L_NUMBER, 0, 1, 6, 0, "a button's, a box's corners" },
	{ "card_radius", L_NUMBER, 0, 1, 8, 0, "a card's corners" },
	{ "gap", L_NUMBER, 0, 1, 0, 0, "between cards" },
	{ "cards", L_NUMBER, 0, 1, 0, 0, "whether a window's parts are cards, apart (1), or one window, with lines between (0)" },
	{ "see_through", L_NUMBER, 0, 1, 1, 0, "how opaque a window's background is (1 solid, 0 not there)" },
	{ "animations", L_NUMBER, 0, 1, 1, 0, "whether things move (1) or simply change (0)" },
};
#define NLOOK ((int)(sizeof look_values / sizeof look_values[0]))

static LookValue *look_value(const char *name)
{
	for (int i = 0; i < NLOOK; i++)
		if (strcmp(look_values[i].name, name) == 0)
			return &look_values[i];
	return NULL;
}

static SDL_FColor look_fcolor(const char *name)
{
	LookValue *v = look_value(name);
	return (SDL_FColor){ ((v->rgb >> 16) & 255) / 255.0f, ((v->rgb >> 8) & 255) / 255.0f, (v->rgb & 255) / 255.0f,
			     (float)v->alpha };
}

static void look_set_color(const char *name, uint32_t rgb, double alpha, int program)
{
	LookValue *v = look_value(name);
	if (!v || (v->set_here && !program))
		return;
	v->rgb = rgb;
	v->alpha = alpha;
	if (program)
		v->set_here = 1;
}

static void look_set_number(const char *name, double n, int program)
{
	LookValue *v = look_value(name);
	if (!v || (v->set_here && !program))
		return;
	v->number = n;
	if (program)
		v->set_here = 1;
}

/* a color mixed: share of b in a (0 to 1) */
static uint32_t look_mix(uint32_t a, uint32_t b, double share)
{
	uint32_t out = 0;
	for (int s = 16; s >= 0; s -= 8) {
		double x = (double)((a >> s) & 255), y = (double)((b >> s) & 255);
		out |= (uint32_t)(x + (y - x) * share + 0.5) << s;
	}
	return out;
}

static uint32_t look_rgb(const char *name) { return look_value(name)->rgb; }

/* gui's own look, light or dark: where every look starts */
static void look_defaults(int is_dark)
{
	struct { const char *name; uint32_t light, dark; } own[] = {
		{ "background", 0xf6f5f4, 0x242424 }, { "card", 0xf6f5f4, 0x242424 }, { "field", 0xffffff, 0x303030 },
		{ "border", 0xccc7c2, 0x525252 },     { "button", 0xedebe8, 0x3a3a3a }, { "track", 0xd9d6d4, 0x4d4d4d },
		{ "text", 0x2e3336, 0xf5f5f5 },       { "subtext", 0x919494, 0x8c8c8c }, { "faint", 0xb8b8b8, 0x5c5c5c },
		{ "accent", 0x3685e3, 0x3685e3 },     { "on_accent", 0xffffff, 0xffffff }, { "good", 0x2e9e4f, 0x57c26f },
		{ "needs_you", 0xd9822b, 0xf0a050 },  { "danger", 0xd23b3b, 0xf06060 }, { "warm", 0xc8a227, 0xe8c547 },
	};
	for (size_t i = 0; i < sizeof own / sizeof own[0]; i++)
		look_set_color(own[i].name, is_dark ? own[i].dark : own[i].light, 1, 0);
	look_set_number("radius", 6, 0);
	look_set_number("card_radius", 8, 0);
	look_set_number("gap", 0, 0);
	look_set_number("cards", 0, 0);
	look_set_number("see_through", 1, 0);
	look_set_number("animations", 1, 0);
}

/* gui's own parts' colors, from the look */
static void look_apply(void)
{
	C_WINDOW = look_fcolor("background");
	C_TEXT = look_fcolor("text");
	C_DIM = look_fcolor("subtext");
	C_FIELD = look_fcolor("field");
	C_BORDER = look_fcolor("border");
	C_BUTTON = look_fcolor("button");
	C_ACCENT = look_fcolor("accent");
	C_ON_ACCENT = look_fcolor("on_accent");
	C_TRACK = look_fcolor("track");
	C_BAR = look_fcolor("card");
	uint32_t button = look_rgb("button"), back = look_rgb("background"), text = look_rgb("text");
	/* (under the pointer a little toward the text's color, pressed toward the background's) */
	uint32_t hover = look_mix(button, text, 0.06), down = look_mix(button, back, 0.5);
	C_BUTTON_HOVER = (SDL_FColor){ ((hover >> 16) & 255) / 255.0f, ((hover >> 8) & 255) / 255.0f, (hover & 255) / 255.0f, 1 };
	C_BUTTON_DOWN = (SDL_FColor){ ((down >> 16) & 255) / 255.0f, ((down >> 8) & 255) / 255.0f, (down & 255) / 255.0f, 1 };
	C_SELECTION = C_ACCENT;
	C_SELECTION.a = dark ? 0.45f : 0.30f;
	C_SHADOW = (SDL_FColor){ 0, 0, 0, dark ? 0.40f : 0.12f };
	look_radius = look_value("radius")->number;
}

/* ---- the look file */

static char look_path[1024];
static struct timespec look_file_time;
static off_t look_file_size = -1;
static Uint64 look_checked;

static void look_where(void)
{
	const char *own = getenv("CABBY_LOOK"), *xdg = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
	if (own && *own)
		snprintf(look_path, sizeof look_path, "%s", own);
	else if (xdg && *xdg)
		snprintf(look_path, sizeof look_path, "%s/cabby/look", xdg);
	else if (home && *home)
		snprintf(look_path, sizeof look_path, "%s/.config/cabby/look", home);
}

/* a value from the file, or a program: false if it isn't one */
static int look_take(const char *name, const char *value, int program)
{
	LookValue *v = look_value(name);
	if (!v)
		return 0;
	if (v->kind == L_COLOR) {
		/* (a color the colors library knows; a bad one's left as it was) */
		char low[64];
		snprintf(low, sizeof low, "%s", value);
		if (low[0] != '#' && strncmp(low, "rgb", 3) != 0) {
			int known = 0;
			for (size_t i = 0; i < sizeof color_names / sizeof *color_names; i++)
				if (strcmp(color_names[i].name, low) == 0)
					known = 1;
			if (!known && strcmp(low, "transparent") != 0)
				return 0;
		}
		if (low[0] == '#') {
			size_t n = strlen(low + 1);
			for (size_t i = 1; i <= n; i++)
				if (hex_digit(low[i]) < 0)
					return 0;
			if (n != 3 && n != 4 && n != 6 && n != 8)
				return 0;
		}
		double a;
		uint32_t c = color_of(low, &a);
		look_set_color(name, c, a, program);
	} else {
		double n;
		if (strcmp(value, "yes") == 0 || strcmp(value, "true") == 0 || strcmp(value, "on") == 0)
			n = 1;
		else if (strcmp(value, "no") == 0 || strcmp(value, "false") == 0 || strcmp(value, "off") == 0)
			n = 0;
		else {
			char *end;
			n = strtod(value, &end);
			if (end == value)
				return 0;
		}
		look_set_number(name, n, program);
	}
	return 1;
}

static void look_read_file(void)
{
	struct stat st;
	if (!look_path[0] || stat(look_path, &st) != 0) {
		look_file_size = -1;
		return;
	}
	look_file_time = LOOK_MTIME(st);
	look_file_size = st.st_size;
	FILE *f = fopen(look_path, "r");
	if (!f)
		return;
	char line[256];
	while (fgets(line, sizeof line, f)) {
		char *p = line;
		while (*p == ' ' || *p == '\t')
			p++;
		if (*p == '#' || *p == '\n' || *p == '\0')
			continue;
		char name[64], value[128];
		if (sscanf(p, "%63s %127s", name, value) == 2)
			look_take(name, value, 0);
	}
	fclose(f);
}

/* the look, from the start: gui's own (light or dark), then the file's */
static void choose_look(void)
{
	const char *t = getenv("CABBY_THEME");
	if (t && !strcmp(t, "dark"))
		dark = 1;
	else if (t && !strcmp(t, "light"))
		dark = 0;
	else if (getenv("CABBY_GUI_SCRIPT"))
		dark = 0;
	else
		dark = SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK;
	look_defaults(dark);
	look_where();
	look_read_file();
	look_apply();
}

/* whether the file's changed since it was read (at most every two seconds:
 * a stat): if so, the look again, and every window drawn again */
static int look_file_changed(void)
{
	Uint64 now = SDL_GetTicks();
	if (!look_path[0] || now - look_checked < 2000)
		return 0;
	look_checked = now;
	struct stat st;
	int there = stat(look_path, &st) == 0;
	if (!there && look_file_size < 0)
		return 0;
	if (there && st.st_size == look_file_size && LOOK_MTIME(st).tv_sec == look_file_time.tv_sec &&
	    LOOK_MTIME(st).tv_nsec == look_file_time.tv_nsec)
		return 0;
	choose_look();
	return 1;
}

/* "@accent", "@card/40": a color of the look (for colors.h, for every
 * library that takes colors): 0 if it isn't one */
int cby_look_color(const char *spec, uint32_t *rgb, double *alpha)
{
	if (dark < 0)
		choose_look();
	char name[64];
	const char *slash = strchr(spec, '/');
	size_t n = slash ? (size_t)(slash - spec) : strlen(spec);
	if (n >= sizeof name)
		return 0;
	memcpy(name, spec, n);
	name[n] = '\0';
	LookValue *v = look_value(name);
	if (!v || v->kind != L_COLOR)
		return 0;
	*rgb = v->rgb;
	*alpha = v->alpha;
	if (slash) {
		double percent = atof(slash + 1);
		*alpha *= (percent < 0 ? 0 : percent > 100 ? 100 : percent) / 100.0;
	}
	return 1;
}

/* ---- for Cabby: gui.look, gui.set_look */

/* a value of the look, as text: a color "#rrggbb" ("#rrggbbaa" if it's see-
 * through), a number as it is; "" for a name that isn't one */
const char *cby_gui_look_get(const char *name)
{
	if (dark < 0)
		choose_look();
	static char out[32];
	LookValue *v = look_value(name);
	if (!v)
		return "";
	if (v->kind == L_COLOR) {
		if (v->alpha < 1)
			snprintf(out, sizeof out, "#%06x%02x", v->rgb, (int)(v->alpha * 255 + 0.5));
		else
			snprintf(out, sizeof out, "#%06x", v->rgb);
	} else {
		snprintf(out, sizeof out, "%g", v->number);
	}
	return out;
}

/* a value of the look changed, for this program (the file doesn't change it
 * back): false if the name or the value isn't one */
bool cby_gui_look_set(const char *name, const char *value)
{
	if (dark < 0)
		choose_look();
	if (!look_take(name, value, 1))
		return false;
	look_apply();
	return true;
}

/* text handed to Cabby a byte at a time: its length (kept), then each byte */
static const char *look_out = "";
int64_t cby_gui_look_length(const char *name) { look_out = cby_gui_look_get(name); return (int64_t)strlen(look_out); }
char cby_gui_look_char(int64_t i) { return look_out[i]; }

/* the look's names, a line each: "accent  color  the one accent: ..." */
const char *cby_gui_look_names(void)
{
	static char *out;
	if (!out) {
		size_t size = 4096, used = 0;
		out = malloc(size);
		out[0] = '\0';
		for (int i = 0; i < NLOOK; i++)
			used += (size_t)snprintf(out + used, size - used, "%s %s %s\n", look_values[i].name,
						 look_values[i].kind == L_COLOR ? "color" : "number", look_values[i].says);
	}
	return out;
}

int64_t cby_gui_look_names_length(void) { look_out = cby_gui_look_names(); return (int64_t)strlen(look_out); }
