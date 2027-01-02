/* gui.c — the gui library (`use gui`): windows and everything in them,
 * drawn by Cabby itself with SDL 3. The same objects and methods are drawn
 * by GTK 4 in gtk.c (`use gtk`), kept as an option.
 *
 * SDL gives a window, the keys, the mouse and a renderer, but no buttons:
 * every widget is drawn here, text in the computer's own fonts, shapes as
 * triangles, from sdl_common.h, which the game library shares.
 *
 * The model is gtk.c's: widgets are numbered items in one table, boxes
 * (columns and rows) hold them, and handlers are a Cabby object and one
 * of its methods. Sizes are in pixels; on a high-density screen everything
 * is drawn at the screen's own size, so it stays sharp. */

#define SDL_LIB_NAME "gui"
#define SVG_OWNER gui
#include "sdl_common.h"

#ifdef __ANDROID__
#include <jni.h>
/* A phone's screen: SDL gives its size in pixels, with a pixel density of
 * 1. Cabby lays a window out in points, as on a computer, each the
 * screen's scale in pixels (2.75 on many phones): so a window's size is
 * the screen's in points, its density the screen's scale, and a touch's
 * place (in pixels) is made a place in points as it comes (handle) */
static Uint64 phone_touched_at;   /* (when the screen was last touched: handle) */
static float phone_touched_x, phone_touched_y;   /* (where, in the window's points) */

/* (a timer's: the window drawn again, as if uncovered) */
static Uint32 phone_redraw(void *id, SDL_TimerID timer, Uint32 interval)
{
	(void)timer, (void)interval;
	SDL_Event e = { 0 };
	e.type = SDL_EVENT_WINDOW_EXPOSED;
	e.window.windowID = (SDL_WindowID)(uintptr_t)id;
	SDL_PushEvent(&e);
	return 0;
}

static float phone_scale(SDL_Window *w)
{
	float s = w ? SDL_GetWindowDisplayScale(w) : 0;
	return s > 0.5f ? s : 1;
}

static float phone_density(SDL_Window *w)
{
	return phone_scale(w);
}

static bool phone_window_size(SDL_Window *w, int *ww, int *wh)
{
	bool ok = SDL_GetWindowSize(w, ww, wh);
	float s = phone_scale(w);
	if (ww)
		*ww = (int)(*ww / s);
	if (wh)
		*wh = (int)(*wh / s);
	return ok;
}
#define SDL_GetWindowPixelDensity phone_density
#define SDL_GetWindowSize phone_window_size
#endif
#include "sdl_browser.h"
#include "video_source.h"
#include "page_source.h"
#include <ctype.h>
#include <stddef.h>
#include <dlfcn.h>
#include <unistd.h>
#include <poll.h>
#include <signal.h>
#include "gui_layer.h"
#include <sys/mman.h>
#include "path_data.h"

/* (the runtime's: a worker thread runs Cabby only while it holds the lock
 * the main program lets go of as it waits for the window's next event) */
bool rt_gil_drop(void);
void rt_gil_take(bool was);

/* the window's next event, waited for with that lock let go: a worker
 * (an email program's, fetching mail) carries on meanwhile. Waited for
 * holding it, a worker started from a timer never ran until something
 * else woke the window. */
#ifdef __ANDROID__
static void write_back_now(int force);
#endif

static bool gui_wait_event(SDL_Event *e, Sint32 wait)
{
#ifdef __ANDROID__
	/* (a file chosen in Android's picker, written since: written back) */
	write_back_now(0);
#endif
	bool held = rt_gil_drop();
	bool got = SDL_WaitEventTimeout(e, wait);
	rt_gil_take(held);
	return got;
}

/* ------------------------------------------------------------- the look */

#define UI_SIZE 14            /* text */
#define SPACING 8             /* between things in a column or row */
#define MARGIN 12             /* round a window's contents */
#define FIELD_H 34            /* buttons, text boxes, drop-downs */
#define ROW_H 30              /* a list's rows */
#define RADIUS look_radius   /* (the look's: gui_look.h) */
#define TAB_H 36              /* the tabs along the top of a set of tabs */
#define BAR_H 30              /* the menu bar */

#include "gui_look.h"

static int ui_font = -1;

static int uifont(void)
{
	if (ui_font < 0)
		ui_font = font_for("Sans", 0, 0);
	return ui_font;
}

/* ------------------------------------------------------------- items */

enum {
	K_WINDOW = 1, K_BOX, K_LABEL, K_BUTTON, K_ENTRY, K_CHECK, K_CHOICE, K_TEXT_AREA, K_LIST, K_SLIDER,
	K_PROGRESS, K_IMAGE, K_SEPARATOR, K_CANVAS, K_MENU, K_MENU_ITEM, K_SHORTCUT, K_TABS, K_TABLE, K_NUMBER,
	K_COLOR, K_FONT, K_VIDEO, K_PAGE
};

typedef struct TRow {
	char **cell;
	int n;
} TRow;

typedef struct Timer {
	Uint64 next, every;   /* milliseconds (every 0: once) */
	Handler h;
	int alive;
} Timer;

/* a text as it was, to go back to */
typedef struct Snap {
	char *text;
	int cursor, anchor;
} Snap;

/* a part of a canvas, as a screen reader's told of it (canvas.part): a
 * button, a switch, a list's item... drawn on the canvas, with where it is
 * on it; made again each time the canvas is drawn */
typedef struct CanvasPart {
	int role;             /* AT-SPI's (accessibility.h's R_...) */
	char *name, *detail;
	int x, y, w, h;
	int checkable, checked, selected;
	int has_value;
	double value;         /* a slider's, 0 to 100 */
	int pressable;        /* a button, a tab, a list's item...: lit with the mouse over it */
} CanvasPart;

typedef struct Item {
	int kind;
	int64_t win;          /* the window it's in */
	int64_t parent;       /* the box it's in */
	int64_t *kids;        /* boxes: what's in them, in order */
	int nkids;
	int is_row;
	int x, y, w, h;       /* where it was placed, in the window */
	int min_w, min_h;     /* set_min_size (-1: none) */
	int hidden, disabled;
	char *text;           /* labels, buttons, text boxes, check boxes, text areas */
	int input;            /* text boxes: what's typed into it (IN_ below: set_input), for a phone's keyboard */
	char *cache;          /* the last text handed out */
	int checked;
	int value, min, max;  /* sliders */
	double fraction;      /* progress bars */
	char **opts;          /* drop-downs and lists */
	int nopts, selected;
	double scroll;        /* lists and text areas: pixels scrolled down; text boxes: across */
	int follow;           /* text areas: its cursor brought into sight as it is next drawn (set_cursor) */
	int cursor, anchor;   /* text boxes and text areas: bytes */
	struct Snap *undo, *redo;   /* text boxes and text areas: what Ctrl+Z goes back to */
	int nundo, nredo;
	int typing_end;       /* where the last letter typed went (-1: the last change wasn't typing) */
	int read_only;
	char *described;      /* set_description: what a screen reader says it is */
	int picture;          /* images: (index; -1: none) */
	Handler on_click, on_change, on_enter, on_toggle, on_select;
	int has_ink, has_paper;   /* colors of the program's own (set_text_color, set_background) */
	SDL_FColor ink, paper;
	int edge_w;               /* a lined edge of the program's own (set_edge): how wide (0: none), its color */
	SDL_FColor edge;
	/* canvases (and a window's own keys: keyed and key) */
	int cw, ch;
	int fills;            /* added at 0 by 0: as big as the room it's given */
	int fills_across;     /* added 0 wide (and some height): as wide as the room */
	Handler draw, clicked, moved, keyed;
	int typing;           /* a canvas typed into (set_typing): on a phone, the keyboard */
	double type_x, type_y, type_w, type_h;   /* its box typed into (set_typing_at; type_w 0: not said) */
	uint64_t type_touched;   /* (the touch that last brought its keyboard back, by set_typing_at: once each) */
	Handler wheeled;      /* canvases: on_wheel */
	Handler panned;       /* canvases: on_pan (a finger drawn across it) */
	Handler pinched;      /* canvases: on_pinch (two fingers apart or together) */
	Handler hold;         /* canvases: on_hold (a finger held still: a long press) */
	double pan_dx, pan_dy;               /* canvases: how far, since the last on_pan */
	double pinch_scale, pinch_x, pinch_y; /* canvases: how much, since the last on_pinch, and about where */
	Handler right_clicked;   /* canvases: on_right_click */
	Handler released;        /* canvases: on_release (the button let go, after a press on it) */
	Handler away;            /* floating canvases: on_click_away (a press in the window, outside it) */
	Handler dropped_on;      /* canvases: on_drop (files dropped on it) */
	Handler drag_over;       /* canvases: on_drag_over (files dragged over it, from another program) */
	Handler dragged_out;     /* canvases: on_dragged_out (a drag out of it, to another program, over) */
	int drag_action;         /* canvases: what it was taken as (1: copied, 2: moved; 0: not taken) */
	char **drops;         /* canvases: the paths dropped, the last time */
	int ndrops;
	int clicks;           /* canvases: 1, or 2 for a double click */
	double steps;         /* canvases: how far the wheel turned (up: more than 0) */
	int mouse_x, mouse_y;
	char key[32];
	CanvasPart *parts;    /* canvases: what's drawn on them, for a screen reader */
	int nparts, partsroom;
	int part_focus;       /* the part with the keys, + 1 (0: none) */
	int hover_x, hover_y; /* where the mouse is over it (-1: it isn't), for the part under it lit */
	int hover_lit;        /* that part, + 1 (or a clickable place: - its number - 1; 0: none), as last drawn */
	SDL_FRect *hots;      /* the places that do something when clicked (canvas.clickable), as last drawn */
	int nhots, hotsroom;
	int hover_off;        /* (canvas.set_hover false: it lights its own) */
	/* windows: what's typed, for a window that takes text itself (a terminal) */
	Handler texted;
	char *typed;
	/* windows */
	SDL_Window *sw;
	SDL_Renderer *r;
	char *title;
	int width, height;    /* asked for with set_size */
	int64_t box, focus, hover, pressed, popup;
	int open, destroyed, closing, dirty;
	Timer *timers;
	int ntimers;
	char *chosen;
	float density;
	int dragging;         /* the mouse button is down on `pressed` */
	int dialog;           /* windows: a message or question showing over them (D_...) */
	/* windows as panels (set_panel, set_layer...): a bar, a launcher, a
	 * background. edges: EDGE_..., layer: LAYER_..., room: kept for it
	 * (ROOM_AUTO, or pixels; -1: over others' room too), keys: KEYS_... */
	int panel, edges, layer, pmargin[4], room, pkeys;
	int sized;            /* set_size was called */
	int running;          /* run's loop is this window's (shown ones are handled by it) */
	int is_layer;         /* drawn as a layer surface (Wayland), not a window */
	int lock_refused;     /* a lock panel the compositor wouldn't lock with: not shown */
	int margin;           /* windows: the room round their contents, as set (set_margin), plus 1 (0: the usual) */
	int was_hidden;       /* shown, then hidden: its timers start again when it's shown */
	int see_through;      /* its background can be seen through (set_background "transparent") */
	int has_keys;         /* windows: it has the keyboard (the one in front) */
	int64_t under, over;  /* windows, on a phone (one window): the one this is shown over, and the one shown over it */
	SDL_Keycode held[8];  /* windows: keys pressed in it and not yet let go (a key repeated must be one) */
	int nheld;
	Handler focus_h;      /* windows: on_focus */
	char *screen;
	Layer ls;
	char *dialog_text;
	char *dialog_input;   /* a question's answer, typed (a web page's prompt) */
	Handler dialog_h;
	int dialog_button;    /* the button with the keys: 0 the first */
	int64_t *menus;       /* windows: their menus, in order on the bar */
	int nmenus;
	int64_t *floats;      /* windows: canvases floating over the rest, in the order they're drawn */
	int nfloats;
	int floating, fx, fy; /* canvases: one floating over the window, at fx, fy (its own size) */
	/* menus: their items (kids); menu items and shortcuts */
	double bar_x, bar_w;  /* menus: where their title is on the bar */
	char keys[48];        /* the shortcut, written one way: "ctrl+shift+s" ("": none) */
	char *keys_label;     /* as it was given: "Ctrl+Shift+S" */
	int separator;        /* a menu's dividing line */
	int64_t in_menu;
	/* scrolling columns */
	int scrolls, content_h;
	/* tables: the rows as added, the order they're shown in, the column
	 * they're sorted by */
	TRow *rows;
	int nrows, *order, sort_col, sort_down, adding;
	/* videos: what's shown (the videos library's, by video_source.h), and
	 * the picture of it last drawn */
	CbyVideoSource *video;
	SDL_Texture *vtex;
	SDL_Renderer *vtex_r;
	int vtw, vth, controls;
	int64_t vserial, vends;
	SDL_AudioStream *vsound;
	Handler ended;
	/* web pages: what's shown (the web library's, by page_source.h); its
	 * picture uses vtex, vtw, vth and vserial, as a video's does */
	CbyPageSource *page;
	int page_w, page_h, page_shown, page_focus;
	double page_scale;
	unsigned page_mods;   /* the mouse buttons held over it */
	char *page_off;       /* its drop-down list's choices that can't be chosen (opts: the choices) */
	int menu_x, menu_y, menu_w, menu_h;   /* where on the page the list drops from */
	int page_asking;      /* what it's asked the window: a question (1), or for a file (2) */
	int page_cursor;      /* the mouse pointer's shape over it (an SDL_SystemCursor) */
	int page_click_x, page_click_y;   /* where it was last clicked (an input method's choices shown by it) */
} Item;

#ifdef __ANDROID__
/* whether the last touch was on a canvas's box being typed into, where it
 * said where (set_typing_at): on a phone, only that brings its keyboard
 * back. Not said: anywhere on it, as before. */
static int touched_typing_box(const Item *it)
{
	if (it->type_w <= 0)
		return 1;
	double x = phone_touched_x - it->x, y = phone_touched_y - it->y;
	return x >= it->type_x && x < it->type_x + it->type_w && y >= it->type_y && y < it->type_y + it->type_h;
}
#endif

/* (videos: below) */
static void videos_end(int64_t win);
static void draw_video(int64_t id, struct Item *it, int focused);
static void video_click(struct Item *it, double mx, double my);
static int video_key(struct Item *it, SDL_Keycode k);
static int videos_tick(int64_t win);
/* (pages: below) */
static void draw_page(struct Item *it);
static int pages_tick(void);
static void (*page_pump)(void);   /* GLib's loop turned (0: no pages yet) */
static void page_mouse(int64_t id, int what, double mx, double my, int button);
static int page_focused(int64_t win);
static void page_key(int64_t id, int down, SDL_Keycode k, SDL_Keymod mods);
static void page_text(int64_t id, const char *text);
static unsigned mod_bits(SDL_Keymod m);
static void pages_focus_now(int64_t win);

static Item *items;
static int nitems;

/* ---- what a text box is for (entry.set_input): on a phone, the keyboard
 * for it (an email address's, a number's), and no corrections, capitals
 * or suggestions where they'd change what's meant; a password's shown as
 * dots, one for each character */
enum { IN_TEXT, IN_PASSWORD, IN_EMAIL, IN_URL, IN_NUMBER, IN_NAME, IN_PLAIN, IN_SENTENCES };

static int is_password(const Item *it) { return it->kind == K_ENTRY && it->input == IN_PASSWORD; }

/* Android's kind of keyboard for what's typed into it (EditorInfo's
 * inputType). What the phone's keyboard suggests, it sends a word at a
 * time and takes back again, which only a text box of its own follows:
 * so a canvas, and anything that isn't words to be corrected, has none */
static int android_input_type(const Item *it)
{
	enum { TEXT = 1, NUMBER = 2, EMAIL = 0x20, URI = 0x10, PASSWORD = 0x80, PERSON = 0x60,
	       CAP_WORDS = 0x2000, CAP_SENTENCES = 0x4000, AUTO_CORRECT = 0x8000, MULTI_LINE = 0x20000,
	       NO_SUGGESTIONS = 0x80000 };
	if (!it)
		return TEXT | NO_SUGGESTIONS;
	if (it->kind == K_NUMBER)
		return NUMBER;
	if (it->kind == K_WINDOW || (it->kind == K_CANVAS && it->input == IN_TEXT))
		return TEXT | NO_SUGGESTIONS;
	/* (a box drawn on a canvas: a capital where a sentence or a name
	 * starts, still with no suggestions, which a canvas can't follow) */
	if (it->kind == K_CANVAS && it->input == IN_SENTENCES)
		return TEXT | CAP_SENTENCES | NO_SUGGESTIONS;
	if (it->kind == K_CANVAS && it->input == IN_NAME)
		return TEXT | CAP_WORDS | NO_SUGGESTIONS;
	if (it->kind == K_TEXT_AREA)
		return TEXT | CAP_SENTENCES | AUTO_CORRECT | MULTI_LINE;
	switch (it->input) {
	case IN_PASSWORD: return TEXT | PASSWORD | NO_SUGGESTIONS;
	case IN_EMAIL: return TEXT | EMAIL | NO_SUGGESTIONS;
	case IN_URL: return TEXT | URI | NO_SUGGESTIONS;
	case IN_NUMBER: return NUMBER;
	case IN_NAME: return TEXT | PERSON | CAP_WORDS;
	case IN_PLAIN: return TEXT | NO_SUGGESTIONS;
	case IN_SENTENCES: return TEXT | CAP_SENTENCES | AUTO_CORRECT;
	default: return TEXT | CAP_SENTENCES | AUTO_CORRECT;
	}
}

/* typing begun in a window, for what has its keys: the kind of keyboard a
 * phone shows for it (and a password's kept out of an input method's
 * memory elsewhere) */
static void fresh_typing(int android_type);

static bool start_typing(SDL_Window *sw)
{
	const Item *it = NULL;
	for (int i = 0; i < nitems; i++)
		if (items[i].kind == K_WINDOW && items[i].sw == sw) {
			int64_t f = items[i].focus;
			it = f >= 1 && f <= nitems ? &items[f - 1] : NULL;
			break;
		}
	SDL_PropertiesID p = SDL_CreateProperties();
	SDL_SetNumberProperty(p, SDL_PROP_TEXTINPUT_ANDROID_INPUTTYPE_NUMBER, android_input_type(it));
	int pw = it && is_password(it);
	SDL_SetNumberProperty(p, SDL_PROP_TEXTINPUT_TYPE_NUMBER, pw ? SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN : SDL_TEXTINPUT_TYPE_TEXT);
	SDL_SetBooleanProperty(p, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, it && it->kind == K_TEXT_AREA);
	bool ok = SDL_StartTextInputWithProperties(sw, p);
	SDL_DestroyProperties(p);
	return ok;
}

static Item *item(int64_t id, int kind)
{
	if (id < 1 || id > nitems)
		fail("%s", "this widget hasn't been added to a window yet");
	Item *it = &items[id - 1];
	if (kind && it->kind != kind)
		fail("%s", "this isn't that kind of widget");
	return it;
}

static int64_t add_item(int kind, int64_t win, int64_t parent)
{
	items = realloc(items, sizeof *items * (size_t)(nitems + 1));
	items[nitems] = (Item){ .kind = kind, .win = win, .parent = parent, .min_w = -1, .min_h = -1, .picture = -1,
				.selected = -1, .sort_col = -1 };
	int64_t id = ++nitems;
	if (parent) {
		Item *p = &items[parent - 1];
		p->kids = realloc(p->kids, sizeof *p->kids * (size_t)(p->nkids + 1));
		p->kids[p->nkids++] = id;
	}
	return id;
}

static int window_alive(int64_t win) { return win >= 1 && win <= nitems && !items[win - 1].destroyed; }

typedef struct Item Item;
static int hover_part(Item *it);

static void dirty(int64_t id)
{
	if (id >= 1 && id <= nitems) {
		int64_t w = items[id - 1].win;
		if (w >= 1 && w <= nitems)
			items[w - 1].dirty = 1;
	}
}

/* (a page's question or file dialog: answered to the page, not to Cabby) */
static int page_tag;
static void page_answered(int64_t id, int64_t win, int yes);

static void call(Handler h, int64_t win)
{
	if (h.obj == &page_tag) {
		page_answered((int64_t)(intptr_t)h.fn, win, 1);
		dirty(win);
		return;
	}
	if (h.fn && window_alive(win))
		invoke(h);
	dirty(win);
}

/* a handler called for what the person didn't do just now (a timer, the
 * mouse moving): the window's drawn again only if it asks (redraw, or a
 * part's text set). Drawn again after every one of these, a file browser
 * with a timer every 40 milliseconds was drawn 25 times a second doing
 * nothing, and a bar with one every 100, 10: a second's CPU on a slow
 * computer's software drawing, every second. */
static void call_quietly(Handler h, int64_t win)
{
	if (h.fn && window_alive(win))
		invoke(h);
}

static void set_str(char **s, const char *v)
{
	char *n = strdup(v ? v : "");
	free(*s);
	*s = n;
}

/* Text is handed to Cabby a byte at a time: its length, then each byte. */
static int64_t hand_out(Item *it, const char *t)
{
	set_str(&it->cache, t);
	return (int64_t)strlen(it->cache);
}

static int scripted(void) { return getenv("CABBY_GUI_SCRIPT") != NULL; }

/* ------------------------------------------------------------- shapes */

static void fill_rect(double x, double y, double w, double h, SDL_FColor c)
{
	SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
	SDL_FRect r = { (float)x, (float)y, (float)w, (float)h };
	SDL_RenderFillRect(renderer, &r);
}

static void fill_round(double x, double y, double w, double h, double r, SDL_FColor c)
{
	/* on whole pixels: its strips, rounded each on its own, would otherwise
	 * leave a seam between them (a box as wide as text, say) */
	double x2 = floor(x + w + 0.5), y2 = floor(y + h + 0.5);
	x = floor(x + 0.5);
	y = floor(y + 0.5);
	w = x2 - x;
	h = y2 - y;
	if (w <= 0 || h <= 0)
		return;
	if (r * 2 > h)
		r = h / 2;
	if (r * 2 > w)
		r = w / 2;
	fill_rect(x + r, y, w - 2 * r, h, c);
	fill_rect(x, y + r, r, h - 2 * r, c);
	fill_rect(x + w - r, y + r, r, h - 2 * r, c);
	if (r > 0) {
		/* the corners: quarter circles */
		double cx[4] = { x + r, x + w - r, x + w - r, x + r }, cy[4] = { y + r, y + r, y + h - r, y + h - r };
		double from[4] = { M_PI, 1.5 * M_PI, 0, 0.5 * M_PI };
		for (int k = 0; k < 4; k++) {
			int n = 8;
			float xy[2 * 10];
			int ix[3 * 8];
			xy[0] = (float)cx[k];
			xy[1] = (float)cy[k];
			for (int i = 0; i <= n; i++) {
				double a = from[k] + 0.5 * M_PI * i / n;
				xy[2 + 2 * i] = (float)(cx[k] + r * cos(a));
				xy[3 + 2 * i] = (float)(cy[k] + r * sin(a));
			}
			for (int i = 0; i < n; i++) {
				ix[3 * i] = 0;
				ix[3 * i + 1] = 1 + i;
				ix[3 * i + 2] = 2 + i;
			}
			triangles(xy, n + 2, ix, n * 3, c);
		}
	}
}

/* a rounded box with a border: the border's color, then the inside */
static void boxed(double x, double y, double w, double h, double r, SDL_FColor border, SDL_FColor inside, double bw)
{
	fill_round(x, y, w, h, r, border);
	fill_round(x + bw, y + bw, w - 2 * bw, h - 2 * bw, r > bw ? r - bw : 0, inside);
}

/* just the edge of a rounded box, bw wide (for showing where the keys go) */
static void outline(double x, double y, double w, double h, double r, SDL_FColor c, double bw)
{
	fill_rect(x + r, y, w - 2 * r, bw, c);
	fill_rect(x + r, y + h - bw, w - 2 * r, bw, c);
	fill_rect(x, y + r, bw, h - 2 * r, c);
	fill_rect(x + w - bw, y + r, bw, h - 2 * r, c);
	double rr = r - bw / 2;
	ring(x + r, y + r, rr, rr, bw, M_PI, 1.5 * M_PI, c);
	ring(x + w - r, y + r, rr, rr, bw, 1.5 * M_PI, 2 * M_PI, c);
	ring(x + w - r, y + h - r, rr, rr, bw, 0, 0.5 * M_PI, c);
	ring(x + r, y + h - r, rr, rr, bw, 0.5 * M_PI, M_PI, c);
}

/* clipping, inside what's clipped already (a scrolling column's) */
static SDL_Rect clips[16];
static int nclips;

static void clip(int x, int y, int w, int h)
{
	SDL_Rect r = { x, y, w < 0 ? 0 : w, h < 0 ? 0 : h };
	if (nclips > 0) {
		SDL_Rect in;
		if (!SDL_GetRectIntersection(&r, &clips[nclips - 1], &in))
			in = (SDL_Rect){ x, y, 0, 0 };
		r = in;
	}
	if (nclips < 16)
		clips[nclips++] = r;
	SDL_SetRenderClipRect(renderer, &r);
}

static void unclip(void)
{
	if (nclips > 0)
		nclips--;
	SDL_SetRenderClipRect(renderer, nclips ? &clips[nclips - 1] : NULL);
}

/* ------------------------------------------------------------- text, in lines */

static double lh(void) { return line_height(uifont(), UI_SIZE); }
static double tw(const char *s) { return text_width(uifont(), UI_SIZE, s); }
static double twn(const char *s, int n) { return text_width_n(uifont(), UI_SIZE, s, n); }

/* where the text cursor goes before byte `at` of a line (its first n
 * bytes; n < 0: all of it): in Hebrew or Arabic, from the right */
static double tcx(const char *s, int n, int at) { return text_caret(uifont(), UI_SIZE, s, n, at); }

/* the widest of the text's lines, and how many there are */
static void text_size(const char *s, double *w, int *lines)
{
	*w = 0;
	*lines = 1;
	const char *start = s;
	for (const char *p = s;; p++)
		if (*p == '\n' || !*p) {
			double lw = twn(start, (int)(p - start));
			if (lw > *w)
				*w = lw;
			if (!*p)
				break;
			(*lines)++;
			start = p + 1;
		}
}

static void draw_lines(const char *s, double x, double y, SDL_FColor c)
{
	const char *start = s;
	for (const char *p = s;; p++)
		if (*p == '\n' || !*p) {
			draw_text_n(uifont(), UI_SIZE, x, y, start, (int)(p - start), c);
			if (!*p)
				break;
			y += lh();
			start = p + 1;
		}
}

/* A text area's text, wrapped to a width: where each shown line starts and
 * ends (bytes). Long lines break at spaces, or anywhere a word won't fit. */
typedef struct Wrapped {
	int *start, *end;
	int n;
} Wrapped;

static Wrapped wrap(const char *s, double width)
{
	Wrapped w = { 0 };
	int cap = 0, len = (int)strlen(s), i = 0;
	for (;;) {
		int line_end = i;
		while (line_end < len && s[line_end] != '\n')
			line_end++;
		int a = i;
		do {
			/* as much of a..line_end as fits */
			int b = a, last_space = -1;
			while (b < line_end) {
				int nb = b + 1;
				while (nb < line_end && (s[nb] & 0xC0) == 0x80)
					nb++;
				if (twn(s + a, nb - a) > width && b > a)
					break;
				if (s[b] == ' ')
					last_space = b;
				b = nb;
			}
			if (b < line_end && last_space > a)
				b = last_space + 1;
			if (w.n == cap) {
				cap = cap ? cap * 2 : 16;
				w.start = realloc(w.start, sizeof *w.start * (size_t)cap);
				w.end = realloc(w.end, sizeof *w.end * (size_t)cap);
			}
			w.start[w.n] = a;
			w.end[w.n] = b;
			w.n++;
			a = b;
		} while (a < line_end);
		if (line_end >= len)
			break;
		i = line_end + 1;
		if (i == len) {   /* a new line at the very end: an empty line after it */
			if (w.n == cap) {
				cap = cap * 2;
				w.start = realloc(w.start, sizeof *w.start * (size_t)cap);
				w.end = realloc(w.end, sizeof *w.end * (size_t)cap);
			}
			w.start[w.n] = w.end[w.n] = len;
			w.n++;
			break;
		}
	}
	return w;
}

static void unwrap(Wrapped *w)
{
	free(w->start);
	free(w->end);
}

/* ------------------------------------------------------------- layout
 *
 * As GTK's boxes do it: a column gives everything its whole width and its
 * own height, and shares spare height out to what can grow taller (text
 * areas, lists); a row gives everything its own width and the row's
 * height, and shares spare width out to what can grow wider (text boxes,
 * sliders, progress bars). */

static double slider_value_h(void) { return lh() + 2; }

#define VIDEO_BAR 36   /* a video's controls, under it: their height */

static void natural(int64_t id, int *w, int *h)
{
	Item *it = &items[id - 1];
	double t;
	int lines;
	switch (it->kind) {
	case K_LABEL:
		text_size(it->text, &t, &lines);
		*w = (int)ceil(t);
		*h = (int)ceil(lines * lh());
		break;
	case K_BUTTON:
		*w = (int)ceil(tw(it->text)) + 32;
		*h = FIELD_H;
		break;
	case K_ENTRY:
		*w = 160;
		*h = FIELD_H;
		break;
	case K_CHECK:
		*w = 20 + 8 + (int)ceil(tw(it->text));
		*h = 24;
		break;
	case K_CHOICE: {
		double m = 40;
		for (int i = 0; i < it->nopts; i++)
			if (tw(it->opts[i]) > m)
				m = tw(it->opts[i]);
		*w = (int)ceil(m) + 52;
		*h = FIELD_H;
		break;
	}
	case K_TEXT_AREA:
		*w = 160;
		*h = 100;
		break;
	case K_LIST:
		*w = 160;
		*h = 120;
		break;
	case K_SLIDER:
		*w = 160;
		*h = (int)ceil(slider_value_h()) + 24;
		break;
	case K_PROGRESS:
		*w = 160;
		*h = 8;
		break;
	case K_PAGE:
		*w = 320;
		*h = 240;
		break;
	case K_VIDEO: {
		/* its picture's shape, up to 480 wide to begin with, and its
		 * controls under it */
		int vw = 0, vh = 0;
		if (!it->video->size(it->video->self, &vw, &vh) || vw < 1 || vh < 1) {
			vw = 320;
			vh = it->controls ? 0 : 40;
		}
		if (vw > 480) {
			vh = (int)lround((double)vh * 480 / vw);
			vw = 480;
		}
		*w = vw;
		*h = vh + (it->controls ? VIDEO_BAR : 0);
		break;
	}
	case K_IMAGE:
		if (it->picture >= 0) {
			*w = pictures[it->picture].w;
			*h = pictures[it->picture].h;
		} else {
			*w = *h = 0;
		}
		break;
	case K_SEPARATOR:
		*w = *h = 1;
		break;
	case K_CANVAS:
		*w = it->fills ? 1 : it->cw;
		*h = it->fills ? 1 : it->ch;
		break;
	case K_TABS: {
		int mw = 0, mh = 0;
		double strip = 0;
		for (int i = 0; i < it->nkids; i++) {
			int kw, kh;
			natural(it->kids[i], &kw, &kh);
			if (kw > mw) mw = kw;
			if (kh > mh) mh = kh;
			strip += tw(it->opts[i]) + 28;
		}
		*w = (int)fmax(mw + 2 * SPACING + 2, strip + 4);
		*h = mh + 2 * SPACING + TAB_H + 2;
		break;
	}
	case K_TABLE:
		*w = 0;
		for (int i = 0; i < it->nopts; i++)
			*w += (int)ceil(tw(it->opts[i])) + 40;
		if (*w < 200)
			*w = 200;
		*h = 160;
		break;
	case K_NUMBER: {
		char a[24], b[24];
		snprintf(a, sizeof a, "%d", it->min);
		snprintf(b, sizeof b, "%d", it->max);
		*w = (int)ceil(fmax(tw(a), tw(b))) + 24 + 2 * FIELD_H;
		*h = FIELD_H;
		break;
	}
	case K_COLOR:
		*w = 64;
		*h = FIELD_H;
		break;
	case K_FONT:
		*w = (int)ceil(tw(it->text)) + 32;
		*h = FIELD_H;
		break;
	case K_BOX: {
		int tw_ = 0, th = 0, n = 0;
		for (int i = 0; i < it->nkids; i++) {
			Item *k = &items[it->kids[i] - 1];
			if (k->hidden)
				continue;
			int kw, kh;
			natural(it->kids[i], &kw, &kh);
			if (it->is_row) {
				tw_ += kw;
				if (kh > th)
					th = kh;
			} else {
				th += kh;
				if (kw > tw_)
					tw_ = kw;
			}
			n++;
		}
		if (n > 1) {
			if (it->is_row)
				tw_ += SPACING * (n - 1);
			else
				th += SPACING * (n - 1);
		}
		*w = tw_;
		*h = th;
		if (it->scrolls) {   /* a scrolling column: as tall as asked, the rest scrolls */
			*w += 12 + 10;
			*h = 120;
		}
		break;
	}
	default:
		*w = *h = 0;
	}
	if (it->min_w > *w)
		*w = it->min_w;
	if (it->min_h > *h)
		*h = it->min_h;
}

static int grows_wide(int64_t id)
{
	Item *it = &items[id - 1];
	if (it->kind == K_CANVAS && (it->fills || it->fills_across))
		return 1;
	switch (it->kind) {
	case K_ENTRY: case K_TEXT_AREA: case K_LIST: case K_SLIDER: case K_PROGRESS: case K_TABS: case K_TABLE:
	case K_VIDEO: case K_PAGE:
		return 1;
	case K_BOX:
		if (it->is_row || it->scrolls)
			return 1;
		for (int i = 0; i < it->nkids; i++)
			if (!items[it->kids[i] - 1].hidden && grows_wide(it->kids[i]))
				return 1;
		return 0;
	}
	return 0;
}

static int grows_tall(int64_t id)
{
	Item *it = &items[id - 1];
	if (it->kind == K_CANVAS && it->fills)
		return 1;
	switch (it->kind) {
	case K_TEXT_AREA: case K_LIST: case K_TABS: case K_TABLE: case K_VIDEO: case K_PAGE:
		return 1;
	case K_BOX:
		if (it->scrolls)
			return 1;
		for (int i = 0; i < it->nkids; i++)
			if (!items[it->kids[i] - 1].hidden && grows_tall(it->kids[i]))
				return 1;
		return 0;
	}
	return 0;
}

/* things that keep their own width (and height, in a row): canvases,
 * pictures, number boxes, color and font buttons */
static int own_size(int kind)
{
	return kind == K_CANVAS || kind == K_IMAGE || kind == K_NUMBER || kind == K_COLOR || kind == K_FONT;
}

static void place(int64_t id, int x, int y, int w, int h);

static void place_kids(Item *it, int x, int y, int w, int h)
{
	int n = 0, natural_total = 0, growers = 0;
	for (int i = 0; i < it->nkids; i++) {
		int64_t k = it->kids[i];
		if (items[k - 1].hidden)
			continue;
		int kw, kh;
		natural(k, &kw, &kh);
		natural_total += it->is_row ? kw : kh;
		if (it->is_row ? grows_wide(k) : grows_tall(k))
			growers++;
		n++;
	}
	int spare = (it->is_row ? w : h) - natural_total - (n > 1 ? SPACING * (n - 1) : 0);
	if (spare < 0)
		spare = 0;
	int at = it->is_row ? x : y, given = 0;
	for (int i = 0; i < it->nkids; i++) {
		int64_t k = it->kids[i];
		Item *ki = &items[k - 1];
		if (ki->hidden)
			continue;
		int kw, kh;
		natural(k, &kw, &kh);
		int extra = 0;
		if (growers && (it->is_row ? grows_wide(k) : grows_tall(k))) {
			extra = spare / growers;
			if (++given == growers)
				extra = spare - extra * (growers - 1);   /* (the last takes what's left over) */
		}
		int across = ki->kind == K_CANVAS && ki->fills_across;
		int own = own_size(ki->kind) && !(ki->kind == K_CANVAS && ki->fills) && !across;
		if (it->is_row) {
			int ch = own || across ? kh : h;
			place(k, at, y, kw + extra, ch);
			at += kw + extra + SPACING;
		} else {
			int cw = own ? kw : w;
			place(k, x, at, cw, kh + extra);
			at += kh + extra + SPACING;
		}
	}
}

static void place(int64_t id, int x, int y, int w, int h)
{
	Item *it = &items[id - 1];
	it->x = x;
	it->y = y;
	it->w = w;
	it->h = h;
	if (it->kind == K_CANVAS && it->fills && (it->cw != (w < 1 ? 1 : w) || it->ch != (h < 1 ? 1 : h))) {
		it->cw = w < 1 ? 1 : w;
		it->ch = h < 1 ? 1 : h;
	}
	if (it->kind == K_CANVAS && it->fills_across)
		it->cw = w < 1 ? 1 : w;
	if (it->kind == K_TABS) {
		/* the page showing, under the tabs; the others nowhere */
		for (int i = 0; i < it->nkids; i++) {
			if (i == it->selected)
				place(it->kids[i], x + 1 + SPACING, y + TAB_H + 1 + SPACING, w - 2 - 2 * SPACING,
				      h - TAB_H - 2 - 2 * SPACING);
			else
				items[it->kids[i] - 1].w = items[it->kids[i] - 1].h = 0;
		}
		return;
	}
	if (it->kind != K_BOX)
		return;
	if (it->scrolls) {
		int cw, ch;
		it->scrolls = 0;   /* (its natural size inside, not the size it shows) */
		natural(id, &cw, &ch);
		it->scrolls = 1;
		int inner = h - 12;
		it->content_h = ch;
		if (it->scroll > ch - inner)
			it->scroll = ch - inner;
		if (it->scroll < 0)
			it->scroll = 0;
		place_kids(it, x + 6, y + 6 - (int)it->scroll, w - 12 - 10, ch > inner ? ch : inner);
		return;
	}
	place_kids(it, x, y, w, h);
}

static int bar_h(int64_t win) { return items[win - 1].nmenus ? BAR_H : 0; }

/* the room round a window's contents (none in a panel: a bar is all its own) */
static int margin_of(int64_t win) { return items[win - 1].margin ? items[win - 1].margin - 1 : items[win - 1].panel ? 0 : MARGIN; }

static void layout(int64_t win)
{
	Item *w = &items[win - 1];
	int ww, wh;
	SDL_GetWindowSize(w->sw, &ww, &wh);
	int top = bar_h(win), m = margin_of(win);
#ifdef __ANDROID__
	/* (a phone that draws the app under its status bar and its buttons,
	 * as Android 15 does: the contents kept clear of them, between the
	 * safe area's top and foot. Its sides, which say where Android's Back
	 * gesture is, aren't room taken) */
	{
		SDL_Rect safe;
		if (w->sw && SDL_GetWindowSafeArea(w->sw, &safe)) {
			float s = phone_scale(w->sw);
			int above = (int)(safe.y / s + 0.5f);
			int below = safe.h > 0 ? wh - (int)((safe.y + safe.h) / s + 0.5f) : 0;
			if (above > 0 && above < wh / 4)
				top += above;
			if (below > 0 && below < wh / 4)
				wh -= below;
		}
	}
#endif
	place(w->box, m, top + m, ww - 2 * m, wh - top - 2 * m);
	for (int i = 0; i < w->nfloats; i++) {
		Item *f = &items[w->floats[i] - 1];
		place(w->floats[i], f->fx, f->fy, f->cw, f->ch);
	}
	double x = 6;
	for (int i = 0; i < w->nmenus; i++) {
		Item *m = &items[w->menus[i] - 1];
		m->bar_x = x;
		m->bar_w = tw(m->text) + 20;
		x += m->bar_w;
	}
}

/* ------------------------------------------------------------- windows */

int64_t cby_gui_window_new(void)
{
	int64_t id = add_item(K_WINDOW, 0, 0);
	items[id - 1].win = id;
	items[id - 1].width = 420;
	items[id - 1].height = 300;
	items[id - 1].title = strdup("");
	items[id - 1].layer = LAYER_TOP;
	items[id - 1].room = ROOM_AUTO;
	int64_t box = add_item(K_BOX, id, 0);
	items[id - 1].box = box;
	return id;
}

int64_t cby_gui_window_box(int64_t win) { return item(win, K_WINDOW)->box; }

/* the room round its contents, in pixels (12 if not set; 0: they go to
 * its edges, as a photo viewer's) */
void cby_gui_window_set_margin(int64_t win, int pixels)
{
	Item *w = item(win, K_WINDOW);
	w->margin = (pixels < 0 ? 0 : pixels) + 1;
	w->dirty = 1;
}

void cby_gui_window_set_title(int64_t win, const char *title)
{
	Item *w = item(win, K_WINDOW);
	set_str(&w->title, title);
	if (w->sw)
		SDL_SetWindowTitle(w->sw, title);
}

static int auto_room(int edges, int w, int h);

static int pretend_phone(void);
static int phone_w, phone_h;

void cby_gui_window_set_size(int64_t win, int width, int height)
{
	Item *w = item(win, K_WINDOW);
	/* (a pretend phone: its screen's size, whatever's asked) */
	if (pretend_phone()) {
		width = phone_w;
		height = phone_h;
	}
	w->width = width;
	w->height = height;
	w->sized = 1;
	if (w->sw && w->is_layer) {
		/* a panel showing: asked of the compositor, and the window's
		 * size follows when it answers (in the loop, as ls.resized) */
		layer_resize(&w->ls, w->edges, width, height, w->room == ROOM_AUTO ? auto_room(w->edges, width, height) : -1);
	} else if (w->sw) {
		SDL_SetWindowSize(w->sw, width, height);
		w->dirty = 1;
	}
}

/* ---- panels: a window that's a bar, a launcher, a background
 *
 * Set before it's shown. On Wayland it's a layer surface (gui_layer.h);
 * elsewhere a window without a frame, placed at its edges as well as a
 * window can be. */

/* "top", "bottom left right", "all", "" (none: the middle of the screen) */
void cby_gui_window_set_panel(int64_t win, const char *edges)
{
	Item *w = item(win, K_WINDOW);
	w->panel = 1;
	w->edges = 0;
	char word[16];
	int n = 0;
	for (const char *p = edges;; p++) {
		if (*p && *p != ' ' && *p != ',') {
			if (n < (int)sizeof word - 1)
				word[n++] = (char)tolower((unsigned char)*p);
			continue;
		}
		word[n] = 0;
		if (strcmp(word, "top") == 0)
			w->edges |= EDGE_TOP;
		else if (strcmp(word, "bottom") == 0)
			w->edges |= EDGE_BOTTOM;
		else if (strcmp(word, "left") == 0)
			w->edges |= EDGE_LEFT;
		else if (strcmp(word, "right") == 0)
			w->edges |= EDGE_RIGHT;
		else if (strcmp(word, "all") == 0)
			w->edges |= EDGE_TOP | EDGE_BOTTOM | EDGE_LEFT | EDGE_RIGHT;
		else if (n)
			fail("set_panel: '%s' isn't an edge (top, bottom, left, right or all)", word);
		n = 0;
		if (!*p)
			break;
	}
}

/* "background", "bottom" (under windows), "top" (over them), "overlay" (over fullscreen ones too) */
void cby_gui_window_set_layer(int64_t win, const char *layer)
{
	Item *w = item(win, K_WINDOW);
	w->panel = 1;
	if (strcmp(layer, "background") == 0)
		w->layer = LAYER_BACKGROUND;
	else if (strcmp(layer, "bottom") == 0)
		w->layer = LAYER_BOTTOM;
	else if (strcmp(layer, "top") == 0)
		w->layer = LAYER_TOP;
	else if (strcmp(layer, "overlay") == 0)
		w->layer = LAYER_OVERLAY;
	else if (strcmp(layer, "lock") == 0)
		w->layer = LAYER_LOCK;
	else
		fail("set_layer: '%s' isn't a layer (background, bottom, top, overlay or lock)", layer);
}

/* the screen kept on (not locked, not off) while a window's open: a film
 * playing, a game played with a gamepad; false, as it starts, lets it idle */
static int keep_screen_on;

void cby_gui_keep_screen_on(bool on)
{
	keep_screen_on = on;
	if (!SDL_WasInit(SDL_INIT_VIDEO))
		return;
	if (on)
		SDL_DisableScreenSaver();
	else
		SDL_EnableScreenSaver();
}

bool cby_gui_screen_kept_on(void) { return keep_screen_on; }

/* whether the screen shows one window at a time (a phone's); on a
 * computer, CABBY_GUI_PHONE=412x860 makes it one, for a program's tests
 * and pictures of how it looks there */
static int pretend_phone(void)
{
	static int known = -1;
	if (known < 0) {
		const char *p = getenv("CABBY_GUI_PHONE");
		known = p && sscanf(p, "%dx%d", &phone_w, &phone_h) == 2 && phone_w > 0 && phone_h > 0;
	}
	return known;
}

bool cby_gui_one_window(void)
{
#ifdef __ANDROID__
	return true;
#else
	return pretend_phone();
#endif
}

/* the session locked by a lock panel (ext-session-lock): true while it's held */
bool cby_gui_locked(void) { return session_locked(); }

/* the session unlocked: the password was right */
void cby_gui_unlock(void) { session_unlock(); }

/* the space between it and the edges it's against */
void cby_gui_window_set_margins(int64_t win, int top, int right, int bottom, int left)
{
	Item *w = item(win, K_WINDOW);
	w->panel = 1;
	w->pmargin[0] = top;
	w->pmargin[1] = right;
	w->pmargin[2] = bottom;
	w->pmargin[3] = left;
}

/* the room it keeps at its edge, that windows stay out of: pixels, or -1
 * to go over what other panels keep too (a launcher over the whole screen) */
void cby_gui_window_set_room(int64_t win, int pixels)
{
	Item *w = item(win, K_WINDOW);
	w->panel = 1;
	w->room = pixels < -1 ? -1 : pixels;
}

/* whether it has the keyboard: "none", "always" (while it's shown), "on_click" */
void cby_gui_window_set_keyboard(int64_t win, const char *how)
{
	Item *w = item(win, K_WINDOW);
	w->panel = 1;
	if (strcmp(how, "none") == 0)
		w->pkeys = KEYS_NONE;
	else if (strcmp(how, "always") == 0)
		w->pkeys = KEYS_ALWAYS;
	else if (strcmp(how, "on_click") == 0)
		w->pkeys = KEYS_ON_CLICK;
	else
		fail("set_keyboard: '%s' isn't one (none, always or on_click)", how);
	if (w->is_layer)
		layer_set_keys(&w->ls, w->pkeys);   /* (a panel already made: changed, from when it's next shown) */
}

/* the screen it's on, by name ("HDMI-A-1"; "": the compositor chooses) */
static void hide_window(int64_t win);
void cby_gui_window_set_screen(int64_t win, const char *name)
{
	Item *w = item(win, K_WINDOW);
	w->panel = 1;
	/* (made ready on another screen, not shown: let go of, to be made on
	 * this one as it's shown) */
	if (w->sw && !w->open && (!w->screen || strcmp(w->screen, name) != 0))
		hide_window(win);
	w = &items[win - 1];
	set_str(&w->screen, name);
}

/* its size now (as the compositor made it, for a panel) */
int cby_gui_window_width(int64_t win)
{
	Item *w = item(win, K_WINDOW);
	int ww = w->width, wh;
	if (w->sw)
		SDL_GetWindowSize(w->sw, &ww, &wh);
	return ww;
}

int cby_gui_window_height(int64_t win)
{
	Item *w = item(win, K_WINDOW);
	int ww, wh = w->height;
	if (w->sw)
		SDL_GetWindowSize(w->sw, &ww, &wh);
	return wh;
}

bool cby_gui_window_showing(int64_t win) { return item(win, K_WINDOW)->open; }

static int drag_ready(void);
static void start_sdl(void);

/* the screens, by name: Wayland's ("HDMI-A-1", "eDP-1") where panels are
 * layer surfaces, SDL's elsewhere */
static const char *screen_name(int64_t i)
{
	start_sdl();
	if (!scripted() && layer_screen_count() >= 0)
		return layer_screen_name((int)i);
	int n = 0;
	SDL_DisplayID *all = SDL_GetDisplays(&n);
	static char name[128];
	name[0] = 0;
	if (all && i >= 0 && i < n && SDL_GetDisplayName(all[i]))
		snprintf(name, sizeof name, "%s", SDL_GetDisplayName(all[i]));
	SDL_free(all);
	return name;
}

int64_t cby_gui_screen_count(void)
{
	start_sdl();
	int n = scripted() ? -1 : layer_screen_count();
	if (n >= 0)
		return n;
	SDL_DisplayID *all = SDL_GetDisplays(&n);
	SDL_free(all);
	return n;
}

int64_t cby_gui_screen_name_length(int64_t i) { return (int64_t)strlen(screen_name(i)); }

char cby_gui_screen_name_char(int64_t i, int64_t k)
{
	const char *t = screen_name(i);
	return k >= 0 && k < (int64_t)strlen(t) ? t[k] : 0;
}

static void stop_timers(Item *w)
{
	for (int i = 0; i < w->ntimers; i++)
		w->timers[i].alive = 0;
}

void cby_gui_window_close(int64_t win)
{
	Item *w = item(win, K_WINDOW);
	if (w->open)
		w->closing = 1;
}

/* CABBY_DEBUG=pictures: what's done with pictures, said on stderr (windows
 * opened and hidden, with their renderers; each picture's texture made,
 * and any that couldn't be made or drawn) */
static int debug_pictures(void)
{
	static int known = -1;
	if (known < 0) {
		const char *d = getenv("CABBY_DEBUG");
		known = d && (strstr(d, "pictures") || strstr(d, "all"));
	}
	return known;
}

#define PICTURES_SAY(...) do { if (debug_pictures()) { \
	fprintf(stderr, "[%.3f] cabby pictures: ", SDL_GetTicks() / 1000.0); \
	fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static void forget_pictures_shown(SDL_Renderer *r);

/* CABBY_DEBUG=keys: each key as it comes (which window it's for, and
 * where it goes), and each window's gaining and losing the keys: said on
 * stderr, to see why keys go missing. Only while debugging: keys typed
 * are said too. */
static int debug_keys(void)
{
	static int known = -1;
	if (known < 0) {
		const char *d = getenv("CABBY_DEBUG");
		known = d && (strstr(d, "keys") || strstr(d, "all"));
	}
	return known;
}

#define KEYS_SAY(...) do { if (debug_keys()) { \
	fprintf(stderr, "[%.3f] cabby keys: ", SDL_GetTicks() / 1000.0); \
	fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

/* CABBY_DEBUG=drops: each drop SDL gives (what, where, for which window),
 * on stderr: a drop that doesn't arrive, followed */
static int debug_drops(void)
{
	static int known = -1;
	if (known < 0) {
		const char *d = getenv("CABBY_DEBUG");
		known = d && (strstr(d, "drops") || strstr(d, "all"));
	}
	return known;
}

#define DROPS_SAY(...) do { if (debug_drops()) { \
	fprintf(stderr, "[%.3f] cabby drops: ", SDL_GetTicks() / 1000.0); \
	fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

/* its SDL window gone; it can be shown again (show, run) */
static void hide_window(int64_t win)
{
	Item *w = &items[win - 1];
	videos_end(win);
	if (w->under) {
		/* (shown over another, on a phone: the window's the other's, and
		 * it's drawn again) */
		Item *u = &items[w->under - 1];
		u->over = w->over;
		if (w->over)
			items[w->over - 1].under = w->under;
		u->dirty = 1;
		u->has_keys = 1;
		if (u->texted.fn)
			start_typing(u->sw);
		else
			SDL_StopTextInput(u->sw);
		w->sw = NULL;
		w->r = NULL;
		w->under = w->over = 0;
	} else if (w->sw) {
		PICTURES_SAY("'%s' hidden: renderer %p", w->title ? w->title : "(untitled)", (void *)w->r);
		forget_textures(w->r);
		forget_pictures_shown(w->r);
		layer_end(&w->ls);
		w->is_layer = 0;
		SDL_DestroyRenderer(w->r);
		SDL_DestroyWindow(w->sw);
		w->sw = NULL;
		w->r = NULL;
		/* Let the window system hear that it's gone, now: on macOS (and
		 * Wayland) it only goes when events are next looked at, and the
		 * program may not look again (the interactive session waits for
		 * typing instead), leaving a frozen window on the screen. */
		int looked_at = 0;   /* (a window running: its loop will look at what's come) */
		for (int64_t i = 1; i <= nitems; i++)
			if (items[i - 1].kind == K_WINDOW && items[i - 1].running && i != win)
				looked_at = 1;
		for (int i = 0; i < 10; i++) {
			SDL_PumpEvents();
			/* Only when nothing will: otherwise what's come for the other
			 * windows is kept (keys typed, a panel shown that's to be
			 * drawn), and what's for this one is passed over, as its
			 * window is gone */
			if (!looked_at)
				SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
			SDL_Delay(5);
		}
		w = &items[win - 1];
	}
	w->open = 0;
	w->closing = 0;
	w->was_hidden = 1;
	/* (the keys held in it forgotten: shown again, a key still repeating
	 * from before, as Enter that started a program from a launcher, is
	 * passed over, not taken as pressed again) */
	w->nheld = 0;
}

/* when each key was last heard of (pressed, repeated, let go), in any
 * window or none; returns whether this one, a key down, comes long after
 * (more than a second: longer than keys wait before they repeat), so is a
 * key pressed, not repeating, whatever SDL says */
static struct { SDL_Keycode key; Uint64 at; } key_heard[32];
static int key_seen(const SDL_Event *e)
{
	int slot = -1, oldest = 0;
	for (int i = 0; i < 32; i++) {
		if (key_heard[i].at && key_heard[i].key == e->key.key) {
			slot = i;
			break;
		}
		if (key_heard[i].at < key_heard[oldest].at)
			oldest = i;
	}
	int fresh = slot < 0 || e->key.timestamp - key_heard[slot].at > 1000000000ull;
	if (slot < 0)
		slot = oldest;
	key_heard[slot].key = e->key.key;
	key_heard[slot].at = e->key.timestamp ? e->key.timestamp : 1;
	return e->type == SDL_EVENT_KEY_DOWN && fresh;
}

static void end_window(int64_t win)
{
	hide_window(win);
	items[win - 1].destroyed = 1;
	stop_timers(&items[win - 1]);
}

void cby_gui_window_destroy(int64_t win)
{
	Item *w = item(win, K_WINDOW);
	if (!w->destroyed)
		end_window(win);
}

/* ------------------------------------------------------------- adding */

static int64_t add_to(int64_t box, int kind, const char *text)
{
	Item *b = item(box, K_BOX);
	int64_t id = add_item(kind, b->win, box);
	items[id - 1].text = strdup(text ? text : "");
	items[id - 1].typing_end = -1;
	dirty(id);
	return id;
}

int64_t cby_gui_add_label(int64_t box, const char *text) { return add_to(box, K_LABEL, text); }
int64_t cby_gui_add_button(int64_t box, const char *text) { return add_to(box, K_BUTTON, text); }
int64_t cby_gui_add_entry(int64_t box) { return add_to(box, K_ENTRY, ""); }
int64_t cby_gui_add_check(int64_t box, const char *text) { return add_to(box, K_CHECK, text); }
int64_t cby_gui_add_choice(int64_t box) { return add_to(box, K_CHOICE, ""); }
int64_t cby_gui_add_text_area(int64_t box) { return add_to(box, K_TEXT_AREA, ""); }
int64_t cby_gui_add_list(int64_t box) { return add_to(box, K_LIST, ""); }
int64_t cby_gui_add_progress(int64_t box) { return add_to(box, K_PROGRESS, ""); }
void cby_gui_add_separator(int64_t box) { add_to(box, K_SEPARATOR, ""); }

static int64_t add_box(int64_t box, int row)
{
	int64_t id = add_to(box, K_BOX, "");
	items[id - 1].is_row = row;
	return id;
}

int64_t cby_gui_add_row(int64_t box) { return add_box(box, 1); }
int64_t cby_gui_add_column(int64_t box) { return add_box(box, 0); }

int64_t cby_gui_add_slider(int64_t box, int min, int max)
{
	int64_t id = add_to(box, K_SLIDER, "");
	Item *it = &items[id - 1];
	it->min = min < max ? min : max;
	it->max = min < max ? max : min;
	if (it->max == it->min)
		it->max = it->min + 1;
	it->value = it->min;
	return id;
}

int64_t cby_gui_add_image(int64_t box, const char *path)
{
	int64_t id = add_to(box, K_IMAGE, "");
	if (path && *path)
		items[id - 1].picture = picture(path);
	return id;
}

int64_t cby_gui_add_canvas(int64_t box, int width, int height)
{
	int64_t id = add_to(box, K_CANVAS, "");
	items[id - 1].fills = width <= 0 && height <= 0;
	items[id - 1].fills_across = width <= 0 && height > 0;   /* (0 wide, so tall: as wide as its room, that tall: a bar) */
	items[id - 1].cw = width < 1 ? 1 : width;
	items[id - 1].ch = height < 1 ? 1 : height;
	items[id - 1].hover_x = items[id - 1].hover_y = -1;
	return id;
}

/* a canvas floating over the window, its own size, where it's put
 * (float_at), over everything in it: a menu, a card under a button. It
 * isn't laid out with the rest, and starts hidden (set_visible shows it). */
int64_t cby_gui_add_floating_canvas(int64_t win, int width, int height)
{
	item(win, K_WINDOW);
	int64_t id = add_item(K_CANVAS, win, 0);
	Item *it = &items[id - 1];
	it->floating = 1;
	it->hidden = 1;
	it->hover_x = it->hover_y = -1;
	it->cw = width < 1 ? 1 : width;
	it->ch = height < 1 ? 1 : height;
	Item *w = &items[win - 1];
	w->floats = realloc(w->floats, sizeof *w->floats * (size_t)(w->nfloats + 1));
	w->floats[w->nfloats++] = id;
	return id;
}

/* where it floats, and how big it is: its top left corner, in the window */
void cby_gui_canvas_float_at(int64_t id, int x, int y, int width, int height)
{
	Item *it = item(id, K_CANVAS);
	it->fx = x;
	it->fy = y;
	if (width > 0)
		it->cw = width;
	if (height > 0)
		it->ch = height;
	if (it->win > 0)
		items[it->win - 1].dirty = 1;
	dirty(id);
}

/* a canvas's own size changed (0: that way, as it is; a bar's width is its
 * room's still): laid out again, a bar made taller or shorter */
void cby_gui_canvas_set_size(int64_t id, int width, int height)
{
	Item *it = item(id, K_CANVAS);
	if (width > 0)
		it->cw = width;
	if (height > 0)
		it->ch = height;
	if (it->win > 0)
		items[it->win - 1].dirty = 1;
	dirty(id);
}

/* ------------------------------------------------------------- every widget */

void cby_gui_set_description(int64_t id, const char *text) { set_str(&item(id, 0)->described, text); }

void cby_gui_set_enabled(int64_t id, int on) { item(id, 0)->disabled = !on; dirty(id); }
static void set_focus(int64_t win, int64_t id);
void cby_gui_focus_item(int64_t id);

void cby_gui_set_visible(int64_t id, int on)
{
	Item *it = item(id, 0);
	it->hidden = !on;
	dirty(id);
	/* (hidden with the keys, or holding what has them: they're nobody's,
	 * not a hidden thing's, which would take them and do nothing) */
	if (!on && it->win > 0 && it->win <= nitems) {
		int64_t f = items[it->win - 1].focus;
		for (int64_t k = f; k > 0 && k <= nitems; k = items[k - 1].parent)
			if (k == id) {
				set_focus(it->win, 0);
				break;
			}
	}
}

/* a canvas given the window's keys (what's typed goes to its on_key) */
void cby_gui_canvas_focus(int64_t id)
{
	item(id, K_CANVAS);
	cby_gui_focus_item(id);
}

/* colors of the program's own ("": the usual again); rows, columns and
 * windows pass them on to what's in them */
void cby_gui_set_text_color(int64_t id, const char *c)
{
	Item *it = item(id, 0);
	it->has_ink = c && *c;
	if (it->has_ink)
		it->ink = fcolor(color(c));
	dirty(id);
}

void cby_gui_set_background(int64_t id, const char *c)
{
	Item *it = item(id, 0);
	it->has_paper = c && *c;
	if (it->has_paper)
		it->paper = fcolor(color(c));
	dirty(id);
}

/* a lined edge, Width pixels, inside it ("" or 0: none) */
void cby_gui_set_edge(int64_t id, const char *c, int width)
{
	Item *it = item(id, 0);
	it->edge_w = c && *c && width > 0 ? width : 0;
	if (it->edge_w)
		it->edge = fcolor(color(c));
	dirty(id);
}

/* the window's own keys: those nothing in it uses */
void cby_gui_window_on_key(int64_t win, void *obj, void *fn) { item(win, K_WINDOW)->keyed = (Handler){ obj, fn }; }
int64_t cby_gui_window_key_length(int64_t win) { return (int64_t)strlen(item(win, K_WINDOW)->key); }

char cby_gui_window_key_char(int64_t win, int64_t i)
{
	const char *t = item(win, K_WINDOW)->key;
	return i >= 0 && i < (int64_t)strlen(t) ? t[i] : 0;
}

void cby_gui_set_min_size(int64_t id, int width, int height)
{
	Item *it = item(id, 0);
	it->min_w = width;
	it->min_h = height;
	dirty(id);
}

static void forget_undo(Item *it);

static void changed(int64_t id)
{
	Item *it = &items[id - 1];
	call(it->on_change, it->win);
}

/* what a text box is for: "password" (shown as dots, and a phone's keyboard
 * with no suggestions or capitals), "email", "url", "number", "name",
 * "plain" (no corrections or suggestions: a server's name, a code), or
 * "text" */
static void set_input_of(Item *it, int64_t id, const char *kind);

void cby_gui_entry_set_input(int64_t id, const char *kind)
{
	set_input_of(item(id, K_ENTRY), id, kind);
}

/* a canvas's: what the box drawn on it that's typed into is for (its
 * address bar's "url", its password's "password"), for a phone's keyboard */
void cby_gui_canvas_set_input(int64_t id, const char *kind)
{
	set_input_of(item(id, K_CANVAS), id, kind);
}

static void set_input_of(Item *it, int64_t id, const char *kind)
{
	static const char *const names[] = { "text", "password", "email", "url", "number", "name", "plain", "sentences" };
	int k = -1;
	for (int i = 0; i < (int)(sizeof names / sizeof *names); i++)
		if (strcmp(kind, names[i]) == 0)
			k = i;
	if (k < 0)
		fail("a text box is for \"text\", \"password\", \"email\", \"url\", \"number\", \"name\", \"plain\" or \"sentences\": not \"%s\"", kind);
	if (it->input == k)
		return;
	it->input = k;
	if (it->win >= 1 && it->win <= nitems && items[it->win - 1].focus == id && items[it->win - 1].sw &&
	    SDL_TextInputActive(items[it->win - 1].sw)) {
		start_typing(items[it->win - 1].sw);
		fresh_typing(android_input_type(it));
	}
	dirty(id);
}

void cby_gui_set_text(int64_t id, const char *text)
{
	Item *it = item(id, 0);
	switch (it->kind) {
	case K_LABEL: case K_BUTTON: case K_CHECK:
		set_str(&it->text, text);
		break;
	case K_ENTRY: case K_TEXT_AREA: {
		int same = it->text && strcmp(it->text, text) == 0;
		set_str(&it->text, text);
		forget_undo(it);
		it->cursor = it->anchor = (int)strlen(it->text);
		it->scroll = 0;
#ifdef __ANDROID__
		/* (the text box being typed into, changed by the program: the
		 * keyboard starts again on it, or it took back what it last made) */
		if (!same && it->win >= 1 && it->win <= nitems && items[it->win - 1].focus == id)
			fresh_typing(android_input_type(it));
#else
		(void)same;
#endif
		changed(id);
		break;
	}
	case K_WINDOW:
		cby_gui_window_set_title(id, text);
		break;
	}
	dirty(id);
}

int64_t cby_gui_text_length(int64_t id)
{
	Item *it = item(id, 0);
	switch (it->kind) {
	case K_CHOICE: case K_LIST: case K_TABS:
		return hand_out(it, it->selected >= 0 && it->selected < it->nopts ? it->opts[it->selected] : "");
	case K_TABLE:
		return hand_out(it, it->selected >= 0 ? (it->selected < it->nrows && it->rows[it->selected].n ? it->rows[it->selected].cell[0] : "") : "");
	case K_WINDOW:
		return hand_out(it, it->title);
	}
	return hand_out(it, it->text ? it->text : "");
}

char cby_gui_text_char(int64_t id, int64_t i)
{
	Item *it = item(id, 0);
	return it->cache && i >= 0 && i < (int64_t)strlen(it->cache) ? it->cache[i] : 0;
}

/* ------------------------------------------------------------- particular widgets */

int cby_gui_check_get(int64_t id) { return item(id, K_CHECK)->checked; }

void cby_gui_check_set(int64_t id, int on)
{
	Item *it = item(id, K_CHECK);
	if (it->checked != (on != 0)) {
		it->checked = on != 0;
		call(it->on_toggle, it->win);
	}
	dirty(id);
}

void cby_gui_choice_add(int64_t id, const char *text)
{
	Item *it = item(id, K_CHOICE);
	it->opts = realloc(it->opts, sizeof *it->opts * (size_t)(it->nopts + 1));
	it->opts[it->nopts++] = strdup(text);
	if (it->selected < 0) {   /* the first is chosen to begin with */
		it->selected = 0;
		changed(id);
	}
	dirty(id);
}

int cby_gui_selected(int64_t id)
{
	Item *it = item(id, 0);
	return it->kind == K_CHOICE || it->kind == K_LIST || it->kind == K_TABS || it->kind == K_TABLE ? it->selected : -1;
}

static void list_into_view(Item *it);
static void show_tab(int64_t id, int i);
static void select_row(int64_t id, int row);

void cby_gui_select(int64_t id, int index)
{
	Item *it = item(id, 0);
	if (it->kind == K_TABS) {
		show_tab(id, index);
		return;
	}
	if (it->kind == K_TABLE) {
		select_row(id, index);
		return;
	}
	if (it->kind != K_CHOICE && it->kind != K_LIST)
		return;
	if (index < 0 || index >= it->nopts)
		index = -1;
	if (index == it->selected)
		return;
	it->selected = index;
	if (it->kind == K_LIST) {
		list_into_view(it);
		call(it->on_select, it->win);
	} else {
		changed(id);
	}
	dirty(id);
}

int cby_gui_count(int64_t id) { return item(id, 0)->nopts; }

void cby_gui_list_add(int64_t id, const char *text)
{
	Item *it = item(id, K_LIST);
	it->opts = realloc(it->opts, sizeof *it->opts * (size_t)(it->nopts + 1));
	it->opts[it->nopts++] = strdup(text);
	dirty(id);
}

void cby_gui_list_clear(int64_t id)
{
	Item *it = item(id, K_LIST);
	for (int i = 0; i < it->nopts; i++)
		free(it->opts[i]);
	it->nopts = 0;
	it->scroll = 0;
	int had = it->selected >= 0;
	it->selected = -1;
	if (had)
		call(it->on_select, it->win);
	dirty(id);
}

void cby_gui_text_area_set_editable(int64_t id, int on) { item(id, K_TEXT_AREA)->read_only = !on; }

/* a text area's cursor put at a byte (nothing chosen), and its line
 * brought into sight as it's next drawn, a third of the way down: a line
 * gone to (an editor's handler, a search's find) */
void cby_gui_text_area_set_cursor(int64_t id, int64_t byte)
{
	Item *it = item(id, K_TEXT_AREA);
	int64_t n = it->text ? (int64_t)strlen(it->text) : 0;
	if (byte < 0)
		byte = 0;
	if (byte > n)
		byte = n;
	it->cursor = it->anchor = (int)byte;
	it->follow = 1;
	dirty(id);
}

int64_t cby_gui_text_area_cursor(int64_t id) { return item(id, K_TEXT_AREA)->cursor; }

int cby_gui_slider_get(int64_t id) { return item(id, K_SLIDER)->value; }

static void set_slider(Item *it, int v)
{
	if (v < it->min)
		v = it->min;
	if (v > it->max)
		v = it->max;
	if (v != it->value) {
		it->value = v;
		call(it->on_change, it->win);
	}
	dirty((int64_t)(it - items) + 1);
}

void cby_gui_slider_set(int64_t id, int value) { set_slider(item(id, K_SLIDER), value); }

void cby_gui_progress_set(int64_t id, double fraction)
{
	Item *it = item(id, K_PROGRESS);
	it->fraction = fraction < 0 ? 0 : fraction > 1 ? 1 : fraction;
	dirty(id);
}

void cby_gui_image_set(int64_t id, const char *path)
{
	Item *it = item(id, K_IMAGE);
	it->picture = path && *path ? picture(path) : -1;
	dirty(id);
}

/* ------------------------------------------------------------- handlers */

void cby_gui_on_click(int64_t id, void *obj, void *fn) { item(id, K_BUTTON)->on_click = (Handler){ obj, fn }; }
void cby_gui_on_enter(int64_t id, void *obj, void *fn) { item(id, K_ENTRY)->on_enter = (Handler){ obj, fn }; }
void cby_gui_on_toggle(int64_t id, void *obj, void *fn) { item(id, K_CHECK)->on_toggle = (Handler){ obj, fn }; }
void cby_gui_on_select(int64_t id, void *obj, void *fn)
{
	Item *it = item(id, 0);
	if (it->kind != K_LIST && it->kind != K_TABLE)
		fail("%s", "on_select works on lists and tables");
	it->on_select = (Handler){ obj, fn };
}

void cby_gui_on_change(int64_t id, void *obj, void *fn)
{
	Item *it = item(id, 0);
	switch (it->kind) {
	case K_ENTRY: case K_TEXT_AREA: case K_CHOICE: case K_SLIDER: case K_TABS: case K_NUMBER: case K_COLOR: case K_FONT:
		it->on_change = (Handler){ obj, fn };
		break;
	default:
		fail("%s", "on_change works on text boxes, text areas, drop-down lists, sliders and tabs");
	}
}

/* ------------------------------------------------------------- timers
 *
 * By the clock; under a test script, by the script's own clock, which only
 * moves when it says (`wait 500`). */

static Uint64 fake_now;

static Uint64 now_ms(void) { return scripted() ? fake_now : SDL_GetTicks(); }

static void add_timer(int64_t win, int ms, int once, void *obj, void *fn)
{
	Item *w = item(win, K_WINDOW);
	if (ms < 1)
		ms = 1;
	w->timers = realloc(w->timers, sizeof *w->timers * (size_t)(w->ntimers + 1));
	w->timers[w->ntimers++] = (Timer){ now_ms() + (Uint64)ms, once ? 0 : (Uint64)ms, { obj, fn }, 1 };
}

void cby_gui_every(int64_t win, int ms, void *obj, void *fn) { add_timer(win, ms, 0, obj, fn); }
void cby_gui_after(int64_t win, int ms, void *obj, void *fn) { add_timer(win, ms, 1, obj, fn); }
void cby_gui_stop_timers(int64_t win) { stop_timers(item(win, K_WINDOW)); }

/* runs the timers that are due, in time order; the time of the next one,
 * or 0 if none is waiting */
static Uint64 run_timers(Uint64 now)
{
	for (;;) {
		int64_t best_w = 0;
		int best_i = -1;
		Uint64 best = 0;
		for (int64_t w = 1; w <= nitems; w++) {
			Item *it = &items[w - 1];
			if (it->kind != K_WINDOW || !it->open)
				continue;
			for (int i = 0; i < it->ntimers; i++)
				if (it->timers[i].alive && (best_i < 0 || it->timers[i].next < best)) {
					best = it->timers[i].next;
					best_w = w;
					best_i = i;
				}
		}
		if (best_i < 0)
			return 0;
		if (best > now)
			return best;
		Timer *t = &items[best_w - 1].timers[best_i];
		Handler h = t->h;
		if (t->every)
			t->next += t->every;
		else
			t->alive = 0;
		call_quietly(h, best_w);
	}
}

/* ------------------------------------------------------------- dialogs */

enum { D_NONE, D_ASK, D_OPEN, D_SAVE };
static struct {
	int kind;
	Handler h;
	int64_t win;
} pending;

static void set_chosen(int64_t win, const char *path)
{
	set_str(&item(win, K_WINDOW)->chosen, path);
}

/* A message, or a yes-or-no question, is drawn over the window itself
 * (as GTK's are, attached to it), and the program goes on: the question's
 * handler is called when it's answered yes. */
enum { D_MESSAGE = 10, D_PROMPT = 11 };

/* words typed (or pasted) on the end of a prompt's answer */
static void add_to_answer(struct Item *w, const char *more)
{
	size_t a = w->dialog_input ? strlen(w->dialog_input) : 0, b = strlen(more);
	char *both = malloc(a + b + 1);
	if (!both)
		return;
	memcpy(both, w->dialog_input ? w->dialog_input : "", a);
	memcpy(both + a, more, b + 1);
	free(w->dialog_input);
	w->dialog_input = both;
}

/* a question answered with Yes or No (or OK or Cancel), not OK alone */
static int two_buttons(int kind) { return kind == D_ASK || kind == D_PROMPT; }

static void open_dialog(int64_t win, int kind, const char *text, Handler h)
{
	Item *w = item(win, K_WINDOW);
	w->dialog = kind;
	set_str(&w->dialog_text, text);
	w->dialog_h = h;
	w->dialog_button = two_buttons(kind) ? 1 : 0;   /* (Yes, or OK) */
	w->dirty = 1;
}

void cby_gui_show_message(int64_t win, const char *text)
{
	item(win, K_WINDOW);
	if (scripted())
		return;   /* nobody to read it */
	open_dialog(win, D_MESSAGE, text, (Handler){ 0 });
}

void cby_gui_ask(int64_t win, const char *question, void *obj, void *fn)
{
	item(win, K_WINDOW);
	if (scripted()) {
		pending.kind = D_ASK;
		pending.h = (Handler){ obj, fn };
		pending.win = win;
		return;
	}
	open_dialog(win, D_ASK, question, (Handler){ obj, fn });
}

/* the dialog answered: button 1 of a question is Yes */
static void answer_dialog(int64_t win, int button)
{
	Item *w = &items[win - 1];
	int kind = w->dialog;
	Handler h = w->dialog_h;
	w->dialog = 0;
	w->dirty = 1;
	if (h.obj == &page_tag && two_buttons(kind))
		page_answered((int64_t)(intptr_t)h.fn, win, button == 1);
	else if (kind == D_ASK && button == 1)
		call(h, win);
}

/* A file dialog answers later (perhaps from another thread): its answer
 * waits here, and the window's loop calls the handler. */
static SDL_Mutex *answer_lock;
static struct {
	int ready;
	char *path;
	Handler h;
	int64_t win;
	int saving;     /* (a place to save to, not a file to open) */
} answer;
static Uint32 answer_event;

static void SDLCALL on_file(void *data, const char *const *files, int filter)
{
	(void)data;
	(void)filter;
	SDL_LockMutex(answer_lock);
	free(answer.path);
	answer.path = files && files[0] ? strdup(files[0]) : NULL;
	answer.ready = 1;
	SDL_UnlockMutex(answer_lock);
	SDL_Event e = { 0 };
	e.type = answer_event;
	SDL_PushEvent(&e);
}

static void files_open(int64_t win, int saving, const char *suggested, Handler h);

/* ---- choosing a file with CabRider: under Cabpatch, where it's
 * installed, the same chooser every program has (Firefox's too, through
 * the desktop's portal), with CabRider's drives and all, run straight
 * (cabrider --choose), so it's there at once. $CABBY_CHOOSER names
 * another chooser that takes the same words (CABBY_FILE_DIALOG=sheet:
 * Cabby's own, always). */

#if defined(__linux__) && !defined(__ANDROID__)
#include <sys/wait.h>
#define HAS_CHOOSER 1
#else
#define HAS_CHOOSER 0
#endif

/* (the chooser's whole path: "" if there's none, or not Cabpatch) */
static const char *chooser_program(void)
{
	static char found[1024];
	if (!HAS_CHOOSER || IN_BROWSER)
		return "";
	const char *want = getenv("CABBY_FILE_DIALOG");
	if (want && (strcmp(want, "sheet") == 0 || strcmp(want, "portal") == 0))
		return "";
	const char *own = getenv("CABBY_CHOOSER");
	if (own && *own)
		return access(own, X_OK) == 0 ? own : "";
	const char *desk = getenv("XDG_CURRENT_DESKTOP");
	if (!desk || (!strstr(desk, "cabpatch") && !strstr(desk, "Cabpatch")))
		return "";
	const char *path = getenv("PATH");
	if (!path)
		return "";
	for (const char *p = path; *p;) {
		size_t n = strcspn(p, ":");
		snprintf(found, sizeof found, "%.*s/cabrider", (int)n, p);
		if (n && access(found, X_OK) == 0)
			return found;
		p += n;
		if (*p == ':')
			p++;
	}
	return "";
}

typedef struct {
	char program[1024];
	int saving;
	char name[1024];
	char folder[2048];
} ChooserJob;

/* (on a thread of its own: the chooser run, and its first line, the path
 * chosen, answered as a dialog's is; nothing, if it was closed without) */
static int SDLCALL chooser_run(void *data)
{
	ChooserJob *j = data;
	char *argv[12];
	int n = 0;
	argv[n++] = j->program;
	argv[n++] = "--choose";
	if (j->saving) {
		argv[n++] = "--save";
		if (j->name[0]) {
			argv[n++] = "--name";
			argv[n++] = j->name;
		}
	}
	if (j->folder[0]) {
		argv[n++] = "--in";
		argv[n++] = j->folder;
	}
	argv[n] = NULL;
	char chosen[4096] = "";
#if HAS_CHOOSER
	int fd[2];
	if (pipe(fd) == 0) {
		pid_t pid = fork();
		if (pid == 0) {
			dup2(fd[1], 1);
			close(fd[0]);
			close(fd[1]);
			execv(argv[0], argv);
			_exit(127);
		}
		close(fd[1]);
		size_t got = 0;
		ssize_t r;
		while (pid > 0 && got + 1 < sizeof chosen && (r = read(fd[0], chosen + got, sizeof chosen - 1 - got)) > 0)
			got += (size_t)r;
		chosen[got] = 0;
		close(fd[0]);
		int status = 0;
		if (pid > 0)
			waitpid(pid, &status, 0);
		if (pid <= 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
			chosen[0] = 0;
		chosen[strcspn(chosen, "\n")] = 0;
	}
#endif
	const char *one[2] = { chosen, NULL };
	on_file(NULL, chosen[0] ? one : NULL, 0);
	free(j);
	return 0;
}

static int chooser_open(int64_t win, int saving, const char *suggested, Handler h)
{
	const char *program = chooser_program();
	if (!program[0])
		return 0;
	if (!answer_lock) {
		answer_lock = SDL_CreateMutex();
		answer_event = SDL_RegisterEvents(1);
	}
	answer.h = h;
	answer.win = win;
	ChooserJob *j = calloc(1, sizeof *j);
	snprintf(j->program, sizeof j->program, "%s", program);
	j->saving = saving;
	/* (a suggested path: its folder to begin in, and its name) */
	const char *slash = suggested ? strrchr(suggested, '/') : NULL;
	if (slash) {
		snprintf(j->folder, sizeof j->folder, "%.*s", (int)(slash - suggested), suggested);
		snprintf(j->name, sizeof j->name, "%s", slash + 1);
	} else if (suggested)
		snprintf(j->name, sizeof j->name, "%s", suggested);
	SDL_Thread *t = SDL_CreateThread(chooser_run, "cabby-chooser", j);
	if (!t) {
		free(j);
		return 0;
	}
	SDL_DetachThread(t);
	return 1;
}

/* which dialog: ours, drawn over the window (Linux's, unless
 * CABBY_FILE_DIALOG=portal); the Mac's own; a test script's (answered by
 * its pick and cancel), unless it asks for ours (CABBY_FILE_DIALOG=sheet) */
static int files_ours(void)
{
	const char *want = getenv("CABBY_FILE_DIALOG");
	if (want && strcmp(want, "sheet") == 0)
		return 1;
	if (scripted() || IN_BROWSER || (want && strcmp(want, "portal") == 0))
		return 0;
#ifdef __APPLE__
	return 0;
#else
	return 1;
#endif
}

static void file_dialog(int64_t win, int kind, const char *suggested, void *obj, void *fn)
{
	Item *w = item(win, K_WINDOW);
	/* (a test's script: only a chooser it names, CABBY_CHOOSER) */
	if ((!scripted() || getenv("CABBY_CHOOSER")) && chooser_open(win, kind == D_SAVE, suggested, (Handler){ obj, fn }))
		return;
	/* (on a phone, a file to open or a place to save to: Android's own
	 * picker, which reaches all of the phone's files, its Downloads and
	 * its other apps' (cloud drives); ours sees only the app's own folder
	 * there) */
	int phone_open = 0;
#ifdef __ANDROID__
	phone_open = !scripted() && !(getenv("CABBY_FILE_DIALOG") && strcmp(getenv("CABBY_FILE_DIALOG"), "sheet") == 0);
#endif
	if (!phone_open && files_ours()) {
		files_open(win, kind == D_SAVE, suggested, (Handler){ obj, fn });
		return;
	}
	if (scripted()) {
		pending.kind = kind;
		pending.h = (Handler){ obj, fn };
		pending.win = win;
		return;
	}
	if (!answer_lock) {
		answer_lock = SDL_CreateMutex();
		answer_event = SDL_RegisterEvents(1);
	}
	answer.h = (Handler){ obj, fn };
	answer.win = win;
	answer.saving = kind == D_SAVE;
	if (kind == D_OPEN)
		SDL_ShowOpenFileDialog(on_file, NULL, w->sw, NULL, 0, NULL, false);
	else
		SDL_ShowSaveFileDialog(on_file, NULL, w->sw, NULL, 0, suggested && *suggested ? suggested : NULL);
}

#ifdef __ANDROID__
/* CabbyActivity asked, a static method taking one or two strings: its
 * answer (a String's, or "1" for a boolean true), or NULL */
static char *phone_java(const char *method, const char *a, const char *b, int boolean)
{
	void *sdl = dlopen("libSDL3.so", RTLD_NOW | RTLD_NOLOAD);
	void *(*get_env)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidJNIEnv") : NULL;
	void *(*get_activity)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidActivity") : NULL;
	JNIEnv *env = get_env ? get_env() : NULL;
	jobject act = env && get_activity ? get_activity() : NULL;
	if (!act)
		return NULL;
	char *out = NULL;
	char sig[96];
	snprintf(sig, sizeof sig, "(Ljava/lang/String;%s)%s", b ? "Ljava/lang/String;" : "", boolean ? "Z" : "Ljava/lang/String;");
	jclass cls = (*env)->GetObjectClass(env, act);
	jmethodID m = (*env)->GetStaticMethodID(env, cls, method, sig);
	if (m) {
		jstring ja = (*env)->NewStringUTF(env, a);
		jstring jb = b ? (*env)->NewStringUTF(env, b) : NULL;
		if (boolean) {
			jboolean r = b ? (*env)->CallStaticBooleanMethod(env, cls, m, ja, jb) : (*env)->CallStaticBooleanMethod(env, cls, m, ja);
			if (!(*env)->ExceptionCheck(env) && r)
				out = strdup("1");
		} else {
			jstring r = (jstring)(b ? (*env)->CallStaticObjectMethod(env, cls, m, ja, jb) : (*env)->CallStaticObjectMethod(env, cls, m, ja));
			if (!(*env)->ExceptionCheck(env) && r) {
				const char *c = (*env)->GetStringUTFChars(env, r, NULL);
				out = c ? strdup(c) : NULL;
				if (c)
					(*env)->ReleaseStringUTFChars(env, r, c);
				(*env)->DeleteLocalRef(env, r);
			}
		}
		(*env)->DeleteLocalRef(env, ja);
		if (jb)
			(*env)->DeleteLocalRef(env, jb);
	}
	if ((*env)->ExceptionCheck(env))
		(*env)->ExceptionClear(env);
	(*env)->DeleteLocalRef(env, cls);
	(*env)->DeleteLocalRef(env, act);
	return out;
}

/* Files chosen in Android's picker are content:// addresses, not paths:
 * the program's given a copy in the cache, and whatever it writes there
 * is written back to where the person chose (looked for each time the
 * window waits for its next event: after a Save, say). */
static struct { char *path, *uri; long long mtime, size; } written_back[16];
static int nwritten_back;
static Uint64 written_back_at;

static void file_stamp(const char *path, long long *mtime, long long *size)
{
	struct stat st;
	if (stat(path, &st) == 0) {
		*mtime = (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec;
		*size = (long long)st.st_size;
	} else
		*mtime = *size = -1;
}

static void write_back_later(const char *path, const char *uri)
{
	int i;
	for (i = 0; i < nwritten_back; i++)
		if (strcmp(written_back[i].path, path) == 0)
			break;
	if (i == nwritten_back) {
		if (nwritten_back == (int)(sizeof written_back / sizeof *written_back)) {
			free(written_back[0].path);
			free(written_back[0].uri);
			memmove(written_back, written_back + 1, sizeof *written_back * (size_t)(nwritten_back - 1));
			i = --nwritten_back;
		}
		nwritten_back++;
		written_back[i].path = strdup(path);
		written_back[i].uri = NULL;
	}
	free(written_back[i].uri);
	written_back[i].uri = strdup(uri);
	file_stamp(path, &written_back[i].mtime, &written_back[i].size);
}

static void write_back_now(int force)
{
	if (!nwritten_back || (!force && SDL_GetTicks() - written_back_at < 250))
		return;
	written_back_at = SDL_GetTicks();
	for (int i = 0; i < nwritten_back; i++) {
		long long mt, sz;
		file_stamp(written_back[i].path, &mt, &sz);
		if (mt < 0 || (mt == written_back[i].mtime && sz == written_back[i].size))
			continue;
		char *ok = phone_java("cabbyCopiedOut", written_back[i].path, written_back[i].uri, 1);
		free(ok);
		written_back[i].mtime = mt;
		written_back[i].size = sz;
	}
}
#endif

static void file_answered(void)
{
	SDL_LockMutex(answer_lock);
	char *path = answer.ready ? answer.path : NULL;
	answer.path = NULL;
	answer.ready = 0;
	SDL_UnlockMutex(answer_lock);
#ifdef __ANDROID__
	int phone_saving = 0;
	if (path && strncmp(path, "content://", 10) == 0) {
		char *uri = path;
		if (answer.saving) {
			/* (a place to save to: a new, empty copy in the cache, with
			 * the name the person gave it, written back once written) */
			char *name = phone_java("cabbyNameOf", uri, NULL, 0);
			const char *cache = getenv("XDG_CACHE_HOME");
			char dir[4096];
			snprintf(dir, sizeof dir, "%s/saving/%llu", cache ? cache : "/tmp", (unsigned long long)SDL_GetTicks());
			char *p = strdup(dir);
			for (char *c = p + 1; *c; c++)
				if (*c == '/') {
					*c = 0;
					mkdir(p, 0700);
					*c = '/';
				}
			mkdir(p, 0700);
			free(p);
			for (char *c = name; c && *c; c++)
				if (*c == '/')
					*c = '_';
			size_t n = strlen(dir) + (name ? strlen(name) : 8) + 2;
			path = malloc(n);
			snprintf(path, n, "%s/%s", dir, name && *name ? name : "saved");
			free(name);
			phone_saving = 1;
		} else
			path = phone_java("cabbyCopiedIn", uri, NULL, 0);
		if (path)
			write_back_later(path, uri);
		free(uri);
	}
#endif
	if (path && window_alive(answer.win)) {
		set_chosen(answer.win, path);
		call(answer.h, answer.win);
	}
#ifdef __ANDROID__
	/* (what was saved, as the handler saved it: written there now) */
	if (phone_saving)
		write_back_now(1);
#endif
	free(path);
}

#include "gui_files.h"
#include "gui_print.h"

void cby_gui_ask_open_file(int64_t win, void *obj, void *fn) { file_dialog(win, D_OPEN, NULL, obj, fn); }
void cby_gui_ask_save_file(int64_t win, const char *suggested, void *obj, void *fn)
{
	file_dialog(win, D_SAVE, suggested, obj, fn);
}

int64_t cby_gui_chosen_length(int64_t win)
{
	Item *w = item(win, K_WINDOW);
	return hand_out(w, w->chosen ? w->chosen : "");
}

char cby_gui_chosen_char(int64_t win, int64_t i) { return cby_gui_text_char(win, i); }

/* ------------------------------------------------------------- canvases
 *
 * A canvas is drawn by its on_draw handler whenever its window is drawn.
 * The drawing calls work only while that handler runs, on the canvas's
 * own part of the window (0, 0 is its top left corner). Each drawing
 * starts on white, in black, with lines 1 pixel wide. */

static int64_t drawing;        /* the canvas being drawn (0: none) */
static SDL_FColor pen;
static float pen_width = 1, font_size = 14;
static int pen_font;

static Item *pen_for(int64_t id)
{
	Item *it = item(id, K_CANVAS);
	if (drawing != id || !renderer)
		fail("%s", "a canvas can only be drawn on in its on_draw handler (to draw again, call its redraw)");
	return it;
}

/* a canvas's clipping: drawn only inside a rectangle (inside the one
 * before, if there is one), until unclip */
static SDL_Rect canvas_clips[16];
static int ncanvas_clips;

void cby_gui_canvas_clip(int64_t id, double x, double y, double w, double h)
{
	pen_for(id);
	SDL_Rect r = { (int)floor(x), (int)floor(y), w < 0 ? 0 : (int)ceil(w), h < 0 ? 0 : (int)ceil(h) };
	if (ncanvas_clips > 0) {
		SDL_Rect in;
		if (!SDL_GetRectIntersection(&r, &canvas_clips[ncanvas_clips - 1], &in))
			in = (SDL_Rect){ r.x, r.y, 0, 0 };
		r = in;
	}
	if (ncanvas_clips < 16)
		canvas_clips[ncanvas_clips++] = r;
	SDL_SetRenderClipRect(renderer, &r);
}

void cby_gui_canvas_unclip(int64_t id)
{
	pen_for(id);
	if (ncanvas_clips > 0)
		ncanvas_clips--;
	SDL_SetRenderClipRect(renderer, ncanvas_clips ? &canvas_clips[ncanvas_clips - 1] : NULL);
}


/* how long canvases take to draw (CABBY_GUI_TIMES set: said as the program
 * ends): a draw over 16 ms is a frame missed, at 60 a second */
static uint64_t times_n, times_total, times_most, times_slow;
static int times_on = -1;
static void say_times(void)
{
	const char *to = getenv("CABBY_GUI_TIMES");
	FILE *f = to && to[0] == '/' ? fopen(to, "a") : NULL;   /* (a file named: added to it) */
	fprintf(f ? f : stderr, "draw times: %llu draws, %.2f ms on average, the slowest %.2f ms, %llu over 16 ms\n",
		(unsigned long long)times_n, times_n ? times_total / 1e6 / (double)times_n : 0.0,
		times_most / 1e6, (unsigned long long)times_slow);
	if (f)
		fclose(f);
}
static void draw_timed(uint64_t ns)
{
	if (times_on < 0) {
		times_on = getenv("CABBY_GUI_TIMES") != NULL;
		if (times_on)
			atexit(say_times);
	}
	if (!times_on)
		return;
	times_n++;
	times_total += ns;
	if (ns > times_most)
		times_most = ns;
	if (ns > 16000000)
		times_slow++;
}

/* Draws the canvas on its own texture, `scale` pixels for each of its
 * own, kept with it to put in the window (and to save). */
static SDL_Texture *paint_canvas(int64_t id, float scale)
{
	Item *it = &items[id - 1];
	int pw = (int)ceil(it->cw * scale), ph = (int)ceil(it->ch * scale);
	SDL_Texture *t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, pw, ph);
	if (!t)
		return NULL;
	SDL_Texture *was_t = SDL_GetRenderTarget(renderer);
	float was_d = density;
	SDL_SetRenderTarget(renderer, t);
	SDL_SetRenderScale(renderer, scale, scale);
	density = scale;
	SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
	fill_rect(0, 0, it->cw, it->ch, C_WHITE);
	pen = (SDL_FColor){ 0, 0, 0, 1 };
	pen_width = 1;
	font_size = 14;
	pen_font = font_for("Sans", 0, 0);
	int64_t was = drawing;
	drawing = id;
	/* (the canvas's own clipping, from nothing: what the window clips is in
	 * the window's places, not the canvas's) */
	SDL_Rect outer;
	bool clipped = SDL_RenderClipEnabled(renderer);
	if (clipped)
		SDL_GetRenderClipRect(renderer, &outer);
	SDL_SetRenderClipRect(renderer, NULL);
	ncanvas_clips = 0;
	/* (its parts, made again as it's drawn) */
	for (int i = 0; i < it->nparts; i++) {
		free(it->parts[i].name);
		free(it->parts[i].detail);
	}
	it->nparts = 0;
	it->nhots = 0;
	Handler h = it->draw;
	uint64_t began = SDL_GetTicksNS();
	if (h.fn)
		invoke(h);
	draw_timed(SDL_GetTicksNS() - began);
	it = &items[id - 1];   /* (the handler may have made more items) */
	if (it->part_focus > it->nparts)
		it->part_focus = 0;
	/* what the mouse is over, lit: a part a person presses (a button, a
	 * tab, a list's item...), the same way in every program */
	SDL_SetRenderClipRect(renderer, NULL);
	it->hover_lit = hover_part(it);
	if (it->hover_lit > 0) {
		CanvasPart *p = &it->parts[it->hover_lit - 1];
		fill_round(p->x, p->y, p->w, p->h, RADIUS, fcolor(color("@text/12")));
	} else if (it->hover_lit < 0) {
		SDL_FRect *r = &it->hots[-it->hover_lit - 1];
		fill_round(r->x, r->y, r->w, r->h, RADIUS, fcolor(color("@text/12")));
	}
	ncanvas_clips = 0;
	SDL_SetRenderClipRect(renderer, clipped ? &outer : NULL);
	drawing = was;
	SDL_SetRenderTarget(renderer, was_t);
	density = was_d;
	return t;
}

/* ---- a canvas's parts, for a screen reader */

static int part_role(const char *r);

/* the part a person presses under the mouse, + 1 (0: none); the last drawn
 * that's there (on top) */
static int hover_part(Item *it)
{
#ifdef __ANDROID__
	(void)it;
	return 0;   /* (a finger doesn't hover: a tap would leave it lit) */
#else
	if (it->hover_off || it->hover_x < 0)
		return 0;
	/* (a place marked clickable, drawn after the parts: on top) */
	for (int i = it->nhots - 1; i >= 0; i--) {
		SDL_FRect *r = &it->hots[i];
		if (it->hover_x >= r->x && it->hover_x < r->x + r->w && it->hover_y >= r->y && it->hover_y < r->y + r->h)
			return -(i + 1);
	}
	for (int i = it->nparts - 1; i >= 0; i--) {
		CanvasPart *p = &it->parts[i];
		if (it->hover_x < p->x || it->hover_x >= p->x + p->w || it->hover_y < p->y || it->hover_y >= p->y + p->h)
			continue;
		if (p->pressable)
			return i + 1;
	}
	return 0;
#endif
}

/* the mouse over a canvas (or gone from it: -1): drawn again when it's
 * over another part than it was */
static void canvas_hover(int64_t id, double x, double y)
{
	Item *it = &items[id - 1];
	if (it->kind != K_CANVAS)
		return;
	it->hover_x = x < 0 ? -1 : (int)floor(x);
	it->hover_y = y < 0 ? -1 : (int)floor(y);
	if (hover_part(it) != it->hover_lit)
		dirty(id);
}

/* a place that does something when it's clicked, as the canvas is drawn:
 * lit with the mouse over it (not said to a screen reader: canvas.part is) */
void cby_gui_canvas_clickable(int64_t id, double x, double y, double w, double h)
{
	Item *it = item(id, K_CANVAS);
	if (it->nhots == it->hotsroom) {
		it->hotsroom = it->hotsroom ? it->hotsroom * 2 : 16;
		it->hots = realloc(it->hots, sizeof *it->hots * (size_t)it->hotsroom);
	}
	it->hots[it->nhots++] = (SDL_FRect){ (float)x, (float)y, (float)w, (float)h };
}

void cby_gui_canvas_set_hover(int64_t id, int on)
{
	Item *it = item(id, K_CANVAS);
	it->hover_off = !on;
	dirty(id);
}

/* a part, while the canvas is drawn: its index (from 0) */
int64_t cby_gui_canvas_part(int64_t id, const char *role, const char *name, double x, double y, double w, double h)
{
	Item *it = item(id, K_CANVAS);
	if (it->nparts == it->partsroom) {
		it->partsroom = it->partsroom ? it->partsroom * 2 : 16;
		it->parts = realloc(it->parts, sizeof *it->parts * (size_t)it->partsroom);
	}
	CanvasPart *p = &it->parts[it->nparts];
	memset(p, 0, sizeof *p);
	p->role = part_role(role);
	static const char *const pressed[] = { "button", "toggle", "switch", "check", "item", "tab", "link", "menu item", "notification" };
	for (size_t k = 0; k < sizeof pressed / sizeof *pressed; k++)
		if (strcmp(role, pressed[k]) == 0)
			p->pressable = 1;
	p->name = strdup(name);
	p->detail = strdup("");
	p->x = (int)floor(x);
	p->y = (int)floor(y);
	p->w = (int)ceil(w);
	p->h = (int)ceil(h);
	return it->nparts++;
}

static CanvasPart *part_of(int64_t id, int64_t i)
{
	Item *it = item(id, K_CANVAS);
	return i >= 0 && i < it->nparts ? &it->parts[i] : NULL;
}

void cby_gui_canvas_part_detail(int64_t id, int64_t i, const char *detail)
{
	CanvasPart *p = part_of(id, i);
	if (p) {
		free(p->detail);
		p->detail = strdup(detail);
	}
}

void cby_gui_canvas_part_checked(int64_t id, int64_t i, int on)
{
	CanvasPart *p = part_of(id, i);
	if (p) {
		p->checkable = 1;
		p->checked = on != 0;
	}
}

void cby_gui_canvas_part_selected(int64_t id, int64_t i, int on)
{
	CanvasPart *p = part_of(id, i);
	if (p)
		p->selected = on != 0;
}

void cby_gui_canvas_part_value(int64_t id, int64_t i, double v)
{
	CanvasPart *p = part_of(id, i);
	if (p) {
		p->has_value = 1;
		p->value = v < 0 ? 0 : v > 100 ? 100 : v;
	}
}

/* the part with the keys (-1: none) */
void cby_gui_canvas_focus_part(int64_t id, int64_t i)
{
	Item *it = item(id, K_CANVAS);
	it->part_focus = i >= 0 ? (int)i + 1 : 0;
}

int64_t cby_gui_canvas_parts(int64_t id) { return item(id, K_CANVAS)->nparts; }

int cby_gui_canvas_width(int64_t id) { return item(id, K_CANVAS)->cw; }
int cby_gui_canvas_height(int64_t id) { return item(id, K_CANVAS)->ch; }
void cby_gui_canvas_on_draw(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->draw = (Handler){ obj, fn }; dirty(id); }
void cby_gui_canvas_redraw(int64_t id) { item(id, K_CANVAS); dirty(id); }
void cby_gui_canvas_set_color(int64_t id, const char *c) { pen_for(id); pen = fcolor(color(c)); }

void cby_gui_canvas_fill_with(int64_t id, const char *c)
{
	Item *it = pen_for(id);
	SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);   /* (in place of what's there: "transparent" clears it) */
	fill_rect(0, 0, it->cw, it->ch, fcolor(color(c)));
	SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
}

void cby_gui_canvas_set_line_width(int64_t id, double w) { pen_for(id); pen_width = (float)(w > 0 ? w : 1); }
void cby_gui_canvas_set_font_size(int64_t id, double size) { pen_for(id); font_size = (float)(size > 0 ? size : 14); }

void cby_gui_canvas_set_font(int64_t id, const char *spec)
{
	pen_for(id);
	double size;
	pen_font = font_named(spec, &size);
	if (size > 0)
		font_size = (float)size;
}

void cby_gui_canvas_line(int64_t id, double x1, double y1, double x2, double y2)
{
	pen_for(id);
	thick_line(x1, y1, x2, y2, pen_width, pen);
}

void cby_gui_canvas_rectangle(int64_t id, double x, double y, double w, double h, int filled)
{
	pen_for(id);
	if (filled) {
		fill_rect(x, y, w, h, pen);
		return;
	}
	double pw = pen_width / 2;
	fill_rect(x - pw, y - pw, w + 2 * pw, pen_width, pen);
	fill_rect(x - pw, y + h - pw, w + 2 * pw, pen_width, pen);
	fill_rect(x - pw, y + pw, pen_width, h - 2 * pw, pen);
	fill_rect(x + w - pw, y + pw, pen_width, h - 2 * pw, pen);
}

void cby_gui_canvas_ellipse(int64_t id, double x, double y, double rx, double ry, int filled)
{
	pen_for(id);
	if (rx <= 0 || ry <= 0)
		return;
	if (filled)
		fill_ellipse(x, y, rx, ry, pen);
	else
		ring(x, y, rx, ry, pen_width, 0, 2 * M_PI, pen);
}

void cby_gui_canvas_arc(int64_t id, double x, double y, double r, double from, double to)
{
	pen_for(id);
	if (r <= 0)
		return;
	while (to < from)
		to += 360;
	ring(x, y, r, r, pen_width, (from - 90) * M_PI / 180, (to - 90) * M_PI / 180, pen);
}

static double *corners;
static int ncorners, capcorners;

void cby_gui_canvas_corner(int64_t id, double x, double y)
{
	(void)id;
	if (ncorners == capcorners) {
		capcorners = capcorners ? capcorners * 2 : 16;
		corners = realloc(corners, sizeof *corners * (size_t)capcorners * 2);
	}
	corners[2 * ncorners] = x;
	corners[2 * ncorners + 1] = y;
	ncorners++;
}

void cby_gui_canvas_polygon(int64_t id, int filled, int64_t numbers)
{
	int n = ncorners;
	ncorners = 0;
	pen_for(id);
	if (numbers % 2 != 0 || numbers < 6)
		fail("%s", numbers % 2 != 0 ? "a polygon's corners come in pairs: {x, y, x, y, ...}"
					    : "a polygon needs at least 3 corners: {x, y, x, y, x, y}");
	if (filled)
		fill_polygon(corners, n, pen);
	else
		for (int i = 0; i < n; i++) {
			int j = (i + 1) % n;
			thick_line(corners[2 * i], corners[2 * i + 1], corners[2 * j], corners[2 * j + 1], pen_width, pen);
		}
}

void cby_gui_canvas_text(int64_t id, double x, double y, const char *text)
{
	pen_for(id);
	draw_text(pen_font, font_size, x, y, text, pen);
}

/* how wide text is, drawn as it would be now (in on_draw: its font and size) */
double cby_gui_canvas_text_width(int64_t id, const char *text)
{
	item(id, K_CANVAS);
	if (drawing == id)
		return text_width(pen_font, font_size, text);
	return text_width(font_for("Sans", 0, 0), 14, text);
}

/* a rectangle with rounded corners, R across */
void cby_gui_canvas_round_rectangle(int64_t id, double x, double y, double w, double h, double r, int filled)
{
	pen_for(id);
	if (r * 2 > w)
		r = w / 2;
	if (r * 2 > h)
		r = h / 2;
	if (r < 0)
		r = 0;
	if (filled) {
		fill_round(x, y, w, h, r, pen);
		return;
	}
	/* its outline, as a path: sides, and quarter circles at the corners */
	double xy[2 * 4 * 9];
	int n = 0;
	double cx[4] = { x + w - r, x + w - r, x + r, x + r }, cy[4] = { y + r, y + h - r, y + h - r, y + r };
	for (int k = 0; k < 4; k++)
		for (int i = 0; i <= 8; i++) {
			double a = -M_PI / 2 + (k + i / 8.0) * M_PI / 2;
			xy[n++] = cx[k] + r * cos(a);
			xy[n++] = cy[k] + r * sin(a);
		}
	for (int i = 0; i < n / 2; i++) {
		int j = (i + 1) % (n / 2);
		thick_line(xy[2 * i], xy[2 * i + 1], xy[2 * j], xy[2 * j + 1], pen_width, pen);
		if (pen_width > 1)
			fill_ellipse(xy[2 * i], xy[2 * i + 1], pen_width / 2, pen_width / 2, pen);
	}
}

/* SVG path data, drawn with its 0, 0 at X, Y and Scale times as big:
 * outlined, as an icon's lines are (round at their ends and corners), or filled */
/* (an edge of a filled path, for fill_nonzero) */
typedef struct {
	double x0, y0, x1, y1;
	int dir;
} FillEdge;

static int fill_cross_cmp(const void *a, const void *b)
{
	double d = ((const double *)a)[0] - ((const double *)b)[0];
	return d < 0 ? -1 : d > 0 ? 1 : 0;
}

static int fill_edge_cmp(const void *a, const void *b)
{
	double d = ((const FillEdge *)a)->y0 - ((const FillEdge *)b)->y0;
	return d < 0 ? -1 : d > 0 ? 1 : 0;
}

/* a path of more than one part, filled as SVG and cairo fill it: all its
 * parts together, a point inside if they wind round it (nonzero), so a
 * part inside another, the other way round, is a hole (a letter's, a
 * music glyph's); a row of pixels at a time, looking only at the
 * edges that cross the row (sorted by their tops: those begun and not yet
 * ended) */
static void fill_nonzero(const PathData *p, SDL_FColor c)
{
	int ne = 0, cap = 0;
	FillEdge *e = NULL;
	double top = 1e30, foot = -1e30;
	for (int i = 0; i < p->n; i++) {
		const PathPart *part = &p->parts[i];
		for (int k = 0; k < part->n; k++) {
			int j = (k + 1) % part->n;
			double ax = part->xy[2 * k], ay = part->xy[2 * k + 1], bx = part->xy[2 * j], by = part->xy[2 * j + 1];
			top = fmin(top, ay);
			foot = fmax(foot, ay);
			if (ay == by)
				continue;
			if (ne == cap) {
				cap = cap ? cap * 2 : 64;
				e = realloc(e, sizeof *e * (size_t)cap);
			}
			e[ne++] = ay < by ? (FillEdge){ ax, ay, bx, by, 1 } : (FillEdge){ bx, by, ax, ay, -1 };
		}
	}
	if (ne < 2) {
		free(e);
		return;
	}
	qsort(e, (size_t)ne, sizeof *e, fill_edge_cmp);
	/* (a row each of the screen's pixels: a renderer may draw nothing of a
	 * row thinner than one, and so none falls between two) */
	const double step = density > 0 ? 1.0 / density : 1.0;
	double *cross = malloc(sizeof *cross * (size_t)ne * 2);
	int *active = malloc(sizeof *active * (size_t)ne);
	int nactive = 0, next = 0;
	int nq = 0, qcap = 256;
	SDL_FRect *rows = malloc(sizeof *rows * (size_t)qcap);
	for (double y = floor(top / step) * step + step / 2; y < foot; y += step) {
		/* (edges begun by now joined; those ended let go) */
		while (next < ne && e[next].y0 <= y)
			active[nactive++] = next++;
		int nc = 0, keep = 0;
		for (int a = 0; a < nactive; a++) {
			FillEdge *g = &e[active[a]];
			if (y >= g->y1)
				continue;
			active[keep++] = active[a];
			cross[2 * nc] = g->x0 + (y - g->y0) * (g->x1 - g->x0) / (g->y1 - g->y0);
			cross[2 * nc + 1] = g->dir;
			nc++;
		}
		nactive = keep;
		qsort(cross, (size_t)nc, sizeof *cross * 2, fill_cross_cmp);
		int wind = 0;
		for (int i = 0; i + 1 < nc; i++) {
			wind += (int)cross[2 * i + 1];
			if (wind == 0 || cross[2 * i + 2] <= cross[2 * i])
				continue;
			if (nq == qcap) {
				qcap *= 2;
				rows = realloc(rows, sizeof *rows * (size_t)qcap);
			}
			rows[nq++] = (SDL_FRect){ (float)cross[2 * i], (float)(y - step / 2), (float)(cross[2 * i + 2] - cross[2 * i]), (float)step };
		}
	}
	/* (as rectangles: drawn alike by every renderer) */
	if (nq) {
		SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
		SDL_RenderFillRects(renderer, rows, nq);
	}
	free(rows);
	free(active);
	free(cross);
	free(e);
}

void cby_gui_canvas_path(int64_t id, double x, double y, double scale, const char *data, int filled)
{
	pen_for(id);
	PathData p;
	path_read(data, x, y, scale, &p);
	if (p.error) {
		const char *why = p.error;
		path_free(&p);
		fail("path: %s", why);
	}
	/* (more than one part, filled: together, so a part inside is a hole) */
	if (filled && p.n > 1) {
		fill_nonzero(&p, pen);
		path_free(&p);
		return;
	}
	for (int i = 0; i < p.n; i++) {
		PathPart *part = &p.parts[i];
		if (filled) {
			if (part->n >= 3)
				fill_polygon(part->xy, part->n, pen);
			continue;
		}
		int ends = part->closed ? part->n : part->n - 1;
		for (int k = 0; k < ends; k++) {
			int j = (k + 1) % part->n;
			thick_line(part->xy[2 * k], part->xy[2 * k + 1], part->xy[2 * j], part->xy[2 * j + 1], pen_width, pen);
		}
		/* round joins and ends (a lone point, "h.01", is a dot) */
		if (pen_width > 1)
			for (int k = 0; k < part->n; k++)
				fill_ellipse(part->xy[2 * k], part->xy[2 * k + 1], pen_width / 2, pen_width / 2, pen);
	}
	path_free(&p);
}

void cby_gui_canvas_image(int64_t id, double x, double y, const char *path)
{
	pen_for(id);
	int pic = picture(path);
	SDL_Texture *t = picture_texture(pic);
	SDL_FRect r = { (float)x, (float)y, (float)pictures[pic].w, (float)pictures[pic].h };
	if (t)
		SDL_RenderTexture(renderer, t, NULL, &r);
}

/* a picture from a file, as big as fits in Width by Height and in their
 * middle, its shape kept (a preview) */
void cby_gui_canvas_image_fitted(int64_t id, double x, double y, double w, double h, const char *path)
{
	pen_for(id);
	int pic = picture(path);
	SDL_Texture *t = picture_texture(pic);
	double pw = pictures[pic].w, ph = pictures[pic].h;
	if (!t || pw <= 0 || ph <= 0)
		return;
	double k = fmin(w / pw, h / ph);
	SDL_FRect r = { (float)(x + (w - pw * k) / 2), (float)(y + (h - ph * k) / 2), (float)(pw * k), (float)(ph * k) };
	SDL_RenderTexture(renderer, t, NULL, &r);
}

/* A picture file let go of: its pixels, kept since it was first drawn, and
 * the copy on the graphics card, freed (a file browser's thumbnails, as it
 * leaves a folder). Drawn again, it's read again. */
void cby_gui_forget_picture(const char *path)
{
	for (int i = 0; i < npictures; i++) {
		Picture *p = &pictures[i];
		if (!p->path || strcmp(p->path, path) != 0)
			continue;
		if (p->texture)
			SDL_DestroyTexture(p->texture);
		free(p->rgba);
		free(p->path);
		/* (the place kept, as an image's item may count it: matched by no name) */
		*p = (Picture){ strdup("\001forgotten"), 0, 0, NULL, NULL, NULL, 0, 0, 0, 0 };
	}
}

/* whether a file is a picture that can be drawn (its header read, not its pixels) */
bool cby_gui_is_picture(const char *path)
{
	int w, h, n;
	return stbi_info(path, &w, &h, &n) != 0 || svg_file(path);
}

/* its window's pixels for each of its points: 2 on a high-density screen
 * (1 before it's shown, or with no screen) */
double cby_gui_canvas_density(int64_t id)
{
	Item *it = item(id, K_CANVAS);
	if (it->win < 1 || it->win > nitems)
		return 1;
	float d = items[it->win - 1].density;
	return d > 0 ? d : 1;
}

int cby_gui_canvas_clicks(int64_t id) { return item(id, K_CANVAS)->clicks; }
double cby_gui_canvas_wheel_steps(int64_t id) { return item(id, K_CANVAS)->steps; }
void cby_gui_canvas_on_wheel(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->wheeled = (Handler){ obj, fn }; }

static int script_held;   /* a test script's "drag": the button held as the mouse moves */

/* whether the mouse's main button is held down now: dragging, as the mouse moves */
/* the time in ms, from some start: the script's clock under a test script */
int64_t cby_gui_now_ms(void) { return (int64_t)now_ms(); }

bool cby_gui_mouse_held(void) { return (SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_LMASK) != 0 || script_held; }

/* the keys held now (with a click: Ctrl to add to what's chosen, Shift for a run of them) */
bool cby_gui_ctrl_held(void) { return (SDL_GetModState() & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0; }
bool cby_gui_shift_held(void) { return (SDL_GetModState() & SDL_KMOD_SHIFT) != 0; }

/* whether Caps Lock is on (a script's "caps on" or "caps off" says, for
 * tests; a phone's keyboard shows it itself) */
static int caps_said = -1;
bool cby_gui_caps_lock(void)
{
	if (caps_said >= 0)
		return caps_said;
#ifdef __ANDROID__
	return 0;
#else
	return (SDL_GetModState() & SDL_KMOD_CAPS) != 0;
#endif
}

/* the sign that Caps Lock is on, S square, its top left at X, Y: an arrow
 * up in a rounded square, in the look's "needs you" color */
static void caps_sign(double x, double y, double s)
{
	SDL_FColor c = fcolor(color("@needs_you"));
	outline(x, y, s, s, s * 0.22, c, fmax(1.5, s * 0.08));
	double a[14] = { 0.5, 0.18, 0.82, 0.52, 0.64, 0.52, 0.64, 0.8, 0.36, 0.8, 0.36, 0.52, 0.18, 0.52 };
	for (int i = 0; i < 14; i += 2) {
		a[i] = x + a[i] * s;
		a[i + 1] = y + a[i + 1] * s;
	}
	fill_polygon(a, 7, c);
}

/* whether the window has the keyboard, and a handler for when that changes */
bool cby_gui_window_has_focus(int64_t win) { return item(win, K_WINDOW)->has_keys; }
void cby_gui_window_on_focus(int64_t win, void *obj, void *fn) { item(win, K_WINDOW)->focus_h = (Handler){ obj, fn }; }

/* a picture of the images library's (runtime/images.c), drawn: a texture
 * kept for each picture shown, its pixels sent again only once they've
 * changed, so one shown every frame costs no more than a file's */
extern const uint8_t *cby_image_pixels(int64_t id, int *w, int *h, uint64_t *serial, uint64_t *version)
	__attribute__((weak));

typedef struct {
	uint64_t serial, version, used;
	SDL_Renderer *owner;
	SDL_Texture *texture;
	int w, h;
} PictureShown;

static PictureShown pictures_shown[64];
static uint64_t pictures_clock;


/* a window's renderer is going (hidden): its pictures' textures go with it.
 * Kept, they'd be found again by a renderer made later at the same address
 * (a window shown again), and drawn from textures that were gone: nothing */
static void forget_pictures_shown(SDL_Renderer *r)
{
	int n = 0;
	for (int i = 0; i < 64; i++)
		if (pictures_shown[i].owner == r) {
			pictures_shown[i] = (PictureShown){ 0 };
			n++;
		}
	PICTURES_SAY("renderer %p gone: %d picture%s forgotten", (void *)r, n, n == 1 ? "" : "s");
}

/* a picture's texture, made (or brought up to date) for the window being
 * drawn: kept for the next draw, the 64 last shown */
static SDL_Texture *texture_of_picture(int64_t id, int64_t pic, int *pw, int *ph)
{
	static int failures_said;
	(void)failures_said;
	const char *where = debug_pictures() ? items[items[id - 1].win - 1].title : NULL;
	where = where ? where : "(untitled)";
	int w = 0, h = 0;
	uint64_t serial = 0, version = 0;
	const uint8_t *px = cby_image_pixels ? cby_image_pixels(pic, &w, &h, &serial, &version) : NULL;
	if (!px)
		fail("%s", "that picture is empty: it was handed on, or never made");
	PictureShown *s = NULL, *oldest = &pictures_shown[0];
	for (int i = 0; i < 64; i++) {
		if (pictures_shown[i].texture && pictures_shown[i].serial == serial && pictures_shown[i].owner == renderer) {
			s = &pictures_shown[i];
			break;
		}
		if (pictures_shown[i].used < oldest->used)
			oldest = &pictures_shown[i];
	}
	if (s && (s->w != w || s->h != h)) {
		SDL_DestroyTexture(s->texture);
		s->texture = NULL;
	}
	if (!s || !s->texture) {
		if (!s) {
			s = oldest;
			if (s->texture && s->owner == renderer)
				SDL_DestroyTexture(s->texture);   /* (another window's goes with its window) */
		}
		*s = (PictureShown){ serial, version - 1, 0, renderer, NULL, w, h };
		s->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h);
		if (!s->texture) {
			PICTURES_SAY("picture %llu (%dx%d) in '%s': no texture made, on renderer %p: %s",
				(unsigned long long)serial, w, h, where, (void *)renderer, SDL_GetError());
			return NULL;
		}
		PICTURES_SAY("picture %llu (%dx%d) in '%s': texture %p made, on renderer %p (slot %d)",
			(unsigned long long)serial, w, h, where, (void *)s->texture, (void *)renderer, (int)(s - pictures_shown));
		SDL_SetTextureBlendMode(s->texture, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(s->texture, SDL_SCALEMODE_LINEAR);
		/* (the screen's memory kept to 512 MB of them: a photo viewer's
		 * photos, 48 MB each, would fill it; those shown longest ago go) */
		for (;;) {
			int64_t bytes = 0;
			PictureShown *lru = NULL;
			for (int i = 0; i < 64; i++) {
				PictureShown *o = &pictures_shown[i];
				if (!o->texture || o->owner != renderer)
					continue;
				bytes += (int64_t)o->w * o->h * 4;
				if (o != s && (!lru || o->used < lru->used))
					lru = o;
			}
			if (bytes <= 512ll * 1024 * 1024 || !lru)
				break;
			SDL_DestroyTexture(lru->texture);
			lru->texture = NULL;
			lru->serial = 0;
		}
	}
	if (s->version != version) {
		SDL_UpdateTexture(s->texture, NULL, px, w * 4);
		s->version = version;
	}
	s->used = ++pictures_clock;
	*pw = w;
	*ph = h;
	return s->texture;
}

/* a picture's part (Sx, Sy, Sw by Sh of its pixels: all of it if Sw is 0)
 * drawn at X, Y, W by H on the canvas: made bigger or smaller by the
 * screen's own hardware, so a photo of millions of pixels is shown at any
 * size, zoomed in or fitted, at once */
static void draw_picture(int64_t id, int64_t pic, double sx, double sy, double sw, double sh,
			 double x, double y, double w, double h)
{
	static int failures_said;
	int pw = 0, ph = 0;
	SDL_Texture *t = texture_of_picture(id, pic, &pw, &ph);
	if (!t)
		return;
	if (w < 0)
		w = pw, h = ph;
	SDL_FRect from = { (float)sx, (float)sy, (float)(sw > 0 ? sw : pw), (float)(sh > 0 ? sh : ph) };
	SDL_FRect r = { (float)x, (float)y, (float)w, (float)h };
	if (!SDL_RenderTexture(renderer, t, &from, &r) && debug_pictures() && failures_said < 200) {
		failures_said++;
		PICTURES_SAY("picture (%dx%d) at %.0f,%.0f: NOT DRAWN (texture %p, renderer %p): %s",
			pw, ph, x, y, (void *)t, (void *)renderer, SDL_GetError());
	}
}

void cby_gui_canvas_picture(int64_t id, double x, double y, int64_t pic)
{
	pen_for(id);
	draw_picture(id, pic, 0, 0, 0, 0, x, y, -1, -1);
}

void cby_gui_canvas_picture_scaled(int64_t id, double x, double y, double w, double h, int64_t pic)
{
	pen_for(id);
	if (w > 0 && h > 0)
		draw_picture(id, pic, 0, 0, 0, 0, x, y, w, h);
}

void cby_gui_canvas_picture_part(int64_t id, double sx, double sy, double sw, double sh,
				 double x, double y, double w, double h, int64_t pic)
{
	pen_for(id);
	if (sw > 0 && sh > 0 && w > 0 && h > 0)
		draw_picture(id, pic, sx, sy, sw, sh, x, y, w, h);
}

/* what on_draw draws, saved as a PNG file */
void cby_gui_canvas_save(int64_t id, const char *path)
{
	Item *it = item(id, K_CANVAS);
	if (drawing)
		fail("%s", "a canvas can't be saved while it's being drawn (save it from another handler)");
	Item *w = &items[it->win - 1];
	if (!w->r)
		fail("%s", "a canvas can only be saved while its window is open");
	SDL_Renderer *was_r = renderer;
	renderer = w->r;
	SDL_Texture *t = paint_canvas(id, 1);
	int ok = 0;
	if (t) {
		SDL_Texture *was_t = SDL_GetRenderTarget(renderer);
		SDL_SetRenderTarget(renderer, t);
		SDL_Surface *s = SDL_RenderReadPixels(renderer, NULL);
		SDL_SetRenderTarget(renderer, was_t);
		SDL_DestroyTexture(t);
		if (s) {
			ok = save_png(s, path);
			SDL_DestroySurface(s);
		}
	}
	renderer = was_r;
	if (!ok)
		fail("can't save the canvas as '%s'", path);
}

int cby_gui_canvas_mouse_x(int64_t id) { return item(id, K_CANVAS)->mouse_x; }
int cby_gui_canvas_mouse_y(int64_t id) { return item(id, K_CANVAS)->mouse_y; }

int64_t cby_gui_canvas_key_length(int64_t id)
{
	Item *it = item(id, K_CANVAS);
	return hand_out(it, it->key);
}

void cby_gui_canvas_on_click(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->clicked = (Handler){ obj, fn }; }
void cby_gui_canvas_on_mouse_move(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->moved = (Handler){ obj, fn }; }
void cby_gui_canvas_on_key(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->keyed = (Handler){ obj, fn }; }
void cby_gui_canvas_on_click_away(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->away = (Handler){ obj, fn }; }

/* the phone's keyboard started again on nothing typed (CabbyActivity's
 * cabbyFreshTyping): its suggestions and corrections are of what's typed
 * from here on, not of a box typed into before */
static char *canvas_sent;

static void fresh_typing(int android_type)
{
	/* (the word the keyboard was making is over: what it sends next is
	 * new, not a change to that word. Kept, the keyboard's first word after
	 * its restart was taken as that word changed, and the letters it had
	 * "lost" were taken back: "Text" chosen, copied, and pasted over came
	 * out "Tex") */
	free(canvas_sent);
	canvas_sent = NULL;
#ifdef __ANDROID__
	JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
	jobject activity = (jobject)SDL_GetAndroidActivity();
	if (!env || !activity)
		return;
	jclass cls = (*env)->GetObjectClass(env, activity);
	jmethodID m = (*env)->GetStaticMethodID(env, cls, "cabbyFreshTyping", "(I)V");
	if (m)
		(*env)->CallStaticVoidMethod(env, cls, m, (jint)android_type);
	if ((*env)->ExceptionCheck(env))
		(*env)->ExceptionClear(env);
	(*env)->DeleteLocalRef(env, cls);
	(*env)->DeleteLocalRef(env, activity);
#else
	(void)android_type;
#endif
}

/* what's typed into a canvas now goes somewhere else (another box drawn on
 * it), or its text was changed by the program: on a phone, the keyboard
 * starts again (its suggestions were of what was there before) */
void cby_gui_canvas_fresh_typing(int64_t id)
{
	Item *it = item(id, K_CANVAS);
	if (it->typing)
		fresh_typing(android_input_type(it));
}

/* (a phone's keyboard, typing into a canvas: the word it's making, sent as
 * it's made, so its letters show at once, not when the word's done:
 * canvas_sent, above) */

/* a canvas being typed into (a browser's address bar drawn on it), or not:
 * while it has the keys a phone shows its keyboard, as for a text box */
void cby_gui_canvas_set_typing(int64_t id, int on)
{
	Item *it = item(id, K_CANVAS);
	/* (asked again while it's being typed into: on a phone, its keyboard
	 * shown again, as a tap on a box does; after the phone's been locked
	 * and unlocked, Android has put it away, and nothing else brings it back) */
	if (it->typing == !!on && !on)
		return;
	it->typing = !!on;
	free(canvas_sent);
	canvas_sent = NULL;
#ifdef __ANDROID__
	Item *w = &items[it->win - 1];
	if (w->sw && w->focus == id) {
		/* (asked again, after a touch somewhere other than its box: a
		 * keyboard put away stays away; a menu or a switch touched on a
		 * card with a box on it brought it back) */
		int again = it->typing && on && SDL_TextInputActive(w->sw) == 0 && phone_touched_at &&
			    SDL_GetTicks() - phone_touched_at <= 600 && !touched_typing_box(it);
		if (on && !again) {
			start_typing(w->sw);
			fresh_typing(android_input_type(it));
		} else if (!on && !w->texted.fn)
			SDL_StopTextInput(w->sw);
	}
#endif
}

/* where on a canvas its box being typed into is, in its own points: on a
 * phone, a touch there brings the keyboard back, and a touch elsewhere on
 * it doesn't (a menu, a switch, the card around the box). 0 0 0 0: not
 * said, anywhere on it, as before. */
void cby_gui_canvas_set_typing_at(int64_t id, double x, double y, double w, double h)
{
	Item *it = item(id, K_CANVAS);
	it->type_x = x, it->type_y = y, it->type_w = w > 0 ? w : 0, it->type_h = h > 0 ? h : 0;
#ifdef __ANDROID__
	/* (a box just touched, and now the one typed in: another than the box
	 * before, as the touch came; its keyboard back, if it was put away) */
	Item *win = &items[it->win - 1];
	if (it->typing && it->type_w > 0 && win->sw && win->focus == id && phone_touched_at &&
	    it->type_touched != phone_touched_at && SDL_GetTicks() - phone_touched_at <= 600 &&
	    !SDL_TextInputActive(win->sw) && touched_typing_box(it)) {
		it->type_touched = phone_touched_at;
		start_typing(win->sw);
		fresh_typing(android_input_type(it));
	}
#endif
}

/* The window takes what's typed itself, as text (with Shift, the
 * keyboard's layout and an input method's say: "A", "é", "{"), when
 * nothing in it that takes text has the keys: a terminal. Keys that type
 * a character then come as text, not keys. */
void cby_gui_window_on_text(int64_t win, void *obj, void *fn)
{
	Item *w = item(win, K_WINDOW);
	w->texted = (Handler){ obj, fn };
	if (w->sw)
		start_typing(w->sw);
}

int64_t cby_gui_window_text_length(int64_t win)
{
	Item *w = item(win, K_WINDOW);
	return w->typed ? (int64_t)strlen(w->typed) : 0;
}

char cby_gui_window_text_char(int64_t win, int64_t i)
{
	Item *w = item(win, K_WINDOW);
	return w->typed && i >= 0 && i < (int64_t)strlen(w->typed) ? w->typed[i] : 0;
}

/* the clipboard's text ("" if none), and text put there */
static char *clip_text;
int64_t cby_gui_clipboard_length(void)
{
	start_sdl();
	free(clip_text);
	char *t = SDL_HasClipboardText() ? SDL_GetClipboardText() : NULL;
	clip_text = strdup(t ? t : "");
	SDL_free(t);
	return (int64_t)strlen(clip_text);
}

char cby_gui_clipboard_char(int64_t i) { return clip_text && i >= 0 && i < (int64_t)strlen(clip_text) ? clip_text[i] : 0; }

void cby_gui_set_clipboard(const char *text)
{
	start_sdl();
	SDL_SetClipboardText(text);
}

/* Files on the clipboard, as file browsers put them: text/uri-list (a
 * file:// URI a line), x-special/gnome-copied-files ("copy" or "cut", then
 * the URIs: GNOME's, Nautilus's and others'), and their paths as plain
 * text. Another CabRider window, or Nautilus, pastes them. */
typedef struct {
	char *uris, *gnome, *plain;
} ClipFiles;

static const char *clip_file_kinds[] = { "text/uri-list", "x-special/gnome-copied-files", "text/plain;charset=utf-8", "text/plain", "UTF8_STRING" };

static const void *clip_files_give(void *data, const char *mime, size_t *size)
{
	ClipFiles *f = data;
	const char *what = !mime ? NULL : strcmp(mime, "text/uri-list") == 0 ? f->uris : strcmp(mime, "x-special/gnome-copied-files") == 0 ? f->gnome : f->plain;
	*size = what ? strlen(what) : 0;
	return what;
}

static void clip_files_done(void *data)
{
	ClipFiles *f = data;
	free(f->uris);
	free(f->gnome);
	free(f->plain);
	free(f);
}

/* a path as a file:// URI (its odd bytes as %XX) */
static void file_uri_add(char **out, size_t *len, const char *path, const char *after)
{
	static const char hex[] = "0123456789ABCDEF";
	*out = realloc(*out, *len + strlen(path) * 3 + 16);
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
	o += sprintf(o, "%s", after);
	*len = (size_t)(o - *out);
}

/* paths (a line each) put on the clipboard as files; cut: to be moved */
#ifdef __APPLE__
/* (gui_drag_mac.m: the pasteboard's own file URLs, which SDL's mime types
 * don't reach, so Finder and another program see them) */
void cby_mac_set_clipboard_files(const char **paths, int n, int cut);
char *cby_mac_clipboard_files(void);
#endif

void cby_gui_set_clipboard_files(const char *paths, int cut)
{
	start_sdl();
#ifdef __APPLE__
	{
		char *copy = strdup(paths ? paths : "");
		const char **list = NULL;
		int n = 0;
		for (char *save = NULL, *p = strtok_r(copy, "\n", &save); p; p = strtok_r(NULL, "\n", &save)) {
			list = realloc(list, sizeof *list * (size_t)(n + 1));
			list[n++] = p;
		}
		cby_mac_set_clipboard_files(list, n, cut);
		free(list);
		free(copy);
		return;
	}
#endif
	ClipFiles *f = calloc(1, sizeof *f);
	size_t ulen = 0, glen = 0;
	f->gnome = strdup(cut ? "cut" : "copy");
	glen = strlen(f->gnome);
	f->plain = strdup(paths ? paths : "");
	char *copy = strdup(paths ? paths : "");
	for (char *save = NULL, *p = strtok_r(copy, "\n", &save); p; p = strtok_r(NULL, "\n", &save)) {
		file_uri_add(&f->uris, &ulen, p, "\r\n");
		f->gnome = realloc(f->gnome, glen + 2);
		f->gnome[glen++] = '\n';   /* (each on a line of its own, after "copy" or "cut") */
		f->gnome[glen] = 0;
		file_uri_add(&f->gnome, &glen, p, "");
	}
	free(copy);
	if (!f->uris)
		f->uris = strdup("");
	SDL_SetClipboardData(clip_files_give, clip_files_done, f, clip_file_kinds, SDL_arraysize(clip_file_kinds));
}

static int hex_value(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0; }

/* the files on the clipboard, if it has any: "cut" or "copy", then their
 * paths, a line each ("" if it has none); given as the clipboard's text
 * is, a character at a time */
int64_t cby_gui_clipboard_files(void)
{
	start_sdl();
	free(clip_text);
	clip_text = NULL;
#ifdef __APPLE__
	{
		char *mac = cby_mac_clipboard_files();
		if (!mac) {
			clip_text = strdup("");
			return 0;
		}
		clip_text = mac;
		return (int64_t)strlen(mac);
	}
#endif
	size_t n = 0;
	int cut = 0;
	char *got = NULL;
	if (SDL_HasClipboardData("x-special/gnome-copied-files")) {
		got = SDL_GetClipboardData("x-special/gnome-copied-files", &n);
		cut = got && n >= 3 && strncmp(got, "cut", 3) == 0;
	}
	if ((!got || !n) && SDL_HasClipboardData("text/uri-list")) {
		SDL_free(got);
		got = SDL_GetClipboardData("text/uri-list", &n);
	}
	size_t room = n + 8, len = 0;
	char *out = malloc(room);
	len = (size_t)sprintf(out, "%s", cut ? "cut" : "copy");
	int found = 0;
	char *text = malloc(n + 1);
	memcpy(text, got ? got : "", n);
	text[n] = 0;
	SDL_free(got);
	for (char *save = NULL, *line = strtok_r(text, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save)) {
		if (strncmp(line, "file://", 7) != 0)
			continue;   /* (gnome's first line, "copy" or "cut"; a comment; another kind) */
		const char *p = line + 7;
		if (*p != '/') {
			p = strchr(p, '/');   /* (file://host/path) */
			if (!p)
				continue;
		}
		out[len++] = '\n';
		for (; *p; p++) {
			if (*p == '%' && p[1] && p[2]) {
				out[len++] = (char)(hex_value(p[1]) * 16 + hex_value(p[2]));
				p += 2;
			} else
				out[len++] = *p;
		}
		found++;
	}
	out[len] = 0;
	free(text);
	if (!found) {
		free(out);
		clip_text = strdup("");
		return 0;
	}
	clip_text = out;
	return (int64_t)len;
}

static void canvas_event(int64_t id, int which, double x, double y)
{
	Item *it = &items[id - 1];
	if (which != 2) {
		it->mouse_x = (int)floor(x);
		it->mouse_y = (int)floor(y);
	}
	if (which == 1)
		call_quietly(it->moved, it->win);   /* (moving: drawn again only if it asks) */
	else
		call(which == 0 ? it->clicked : it->keyed, it->win);
}

static int phone_canvas_typing(int64_t win);

static void canvas_key(int64_t id, const char *name)
{
	snprintf(items[id - 1].key, sizeof items[id - 1].key, "%s", name);
	canvas_event(id, 2, 0, 0);
}

/* ------------------------------------------------------------- menus and shortcuts
 *
 * A window's menus are on a bar along its top; each opens a list of its
 * items when clicked (or with F10). An item, or a shortcut on its own,
 * runs its handler when its keys are pressed anywhere in the window. */

int64_t cby_gui_add_menu(int64_t win, const char *title)
{
	Item *w = item(win, K_WINDOW);
	int64_t id = add_item(K_MENU, win, 0);
	items[id - 1].text = strdup(title);
	w = &items[win - 1];
	w->menus = realloc(w->menus, sizeof *w->menus * (size_t)(w->nmenus + 1));
	w->menus[w->nmenus++] = id;
	w->dirty = 1;
	return id;
}

/* shortcuts shown as a Mac shows them (⇧⌘S), on a Mac, or when
 * CABBY_DESKTOP_AS=macos says to (for the tests) */
static int shown_as_mac(void)
{
	const char *as = getenv("CABBY_DESKTOP_AS");
	if (as && !strcmp(as, "macos"))
		return 1;
	if (as && !strcmp(as, "linux"))
		return 0;
#if defined(__APPLE__)
	return 1;
#else
	return 0;
#endif
}

/* "ctrl+shift+s" as a Mac's menus write it: ⇧⌘S. Ctrl is Cmd there (as
 * the keys are), Alt is Option, and the modifiers go in the Mac's own
 * order, then the key. */
static void mac_label(const char *norm, char *out, size_t size)
{
	static const struct { const char *name, *shown; } keys[] = {
		{ "enter", "↩" }, { "return", "↩" }, { "escape", "⎋" }, { "tab", "⇥" }, { "backspace", "⌫" },
		{ "delete", "⌦" }, { "up", "↑" }, { "down", "↓" }, { "left", "←" }, { "right", "→" },
		{ "home", "↖" }, { "end", "↘" }, { "page_up", "⇞" }, { "page_down", "⇟" }, { "space", "Space" },
		{ "plus", "+" }, { "minus", "-" },
	};
	int shift = 0, alt = 0, cmd = 0;
	const char *key = norm;
	for (;;) {
		if (!strncmp(key, "ctrl+", 5)) { cmd = 1; key += 5; }
		else if (!strncmp(key, "shift+", 6)) { shift = 1; key += 6; }
		else if (!strncmp(key, "alt+", 4)) { alt = 1; key += 4; }
		else break;
	}
	char k[48];
	snprintf(k, sizeof k, "%s", key);
	for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++)
		if (!strcmp(key, keys[i].name))
			snprintf(k, sizeof k, "%s", keys[i].shown);
	if (k[0] >= 'a' && k[0] <= 'z' && (!k[1] || (k[0] == 'f' && k[1] >= '1' && k[1] <= '9')))
		k[0] = (char)(k[0] - 'a' + 'A');   /* (S, and F5) */
	snprintf(out, size, "%s%s%s%s", alt ? "⌥" : "", shift ? "⇧" : "", cmd ? "⌘" : "", k);
}

static void shortcut_keys(Item *it, const char *keys)
{
	it->keys[0] = '\0';
	set_str(&it->keys_label, keys);
	if (keys && *keys && !parse_keys(keys, it->keys, sizeof it->keys))
		fail("'%s' isn't a shortcut: write it like \"Ctrl+S\", \"Ctrl+Shift+Z\", \"Alt+X\" or \"F5\"", keys);
	if (keys && *keys && shown_as_mac()) {
		char shown[64];
		mac_label(it->keys, shown, sizeof shown);
		set_str(&it->keys_label, shown);
	}
}

int64_t cby_gui_menu_add_item(int64_t menu, const char *label, const char *keys, void *obj, void *fn)
{
	Item *m = item(menu, K_MENU);
	int64_t win = m->win;
	char norm[48];
	if (keys && *keys && !parse_keys(keys, norm, sizeof norm))
		fail("'%s' isn't a shortcut: write it like \"Ctrl+S\", \"Ctrl+Shift+Z\", \"Alt+X\" or \"F5\"", keys);
	int64_t id = add_item(K_MENU_ITEM, win, menu);
	Item *it = &items[id - 1];
	it->text = strdup(label);
	it->in_menu = menu;
	it->on_click = (Handler){ obj, fn };
	shortcut_keys(it, keys);
	return id;
}

void cby_gui_menu_add_separator(int64_t menu)
{
	Item *m = item(menu, K_MENU);
	int64_t id = add_item(K_MENU_ITEM, m->win, menu);
	items[id - 1].separator = 1;
	items[id - 1].text = strdup("");
	items[id - 1].in_menu = menu;
}

void cby_gui_menu_item_set_enabled(int64_t id, int on)
{
	item(id, K_MENU_ITEM)->disabled = !on;
	dirty(id);
}

void cby_gui_add_shortcut(int64_t win, const char *keys, void *obj, void *fn)
{
	item(win, K_WINDOW);
	char norm[48];
	if (!parse_keys(keys, norm, sizeof norm))
		fail("'%s' isn't a shortcut: write it like \"Ctrl+S\", \"Ctrl+Shift+Z\", \"Alt+X\" or \"F5\"", keys);
	int64_t id = add_item(K_SHORTCUT, win, 0);
	items[id - 1].on_click = (Handler){ obj, fn };
	shortcut_keys(&items[id - 1], keys);
}

/* runs the menu item or shortcut for these keys ("ctrl+s"); 1 if there was one */
static int run_shortcut(int64_t win, const char *norm)
{
	for (int i = 0; i < nitems; i++) {
		Item *it = &items[i];
		if ((it->kind == K_MENU_ITEM || it->kind == K_SHORTCUT) && it->win == win && it->keys[0] &&
		    !strcmp(it->keys, norm)) {
			if (!it->disabled)
				call(it->on_click, win);
			return 1;
		}
	}
	return 0;
}

/* ------------------------------------------------------------- tabs and scrolling columns */

int64_t cby_gui_add_tabs(int64_t box) { return add_to(box, K_TABS, ""); }

int64_t cby_gui_tabs_add_tab(int64_t tabs, const char *title)
{
	Item *t = item(tabs, K_TABS);
	int64_t win = t->win;
	t->opts = realloc(t->opts, sizeof *t->opts * (size_t)(t->nopts + 1));
	t->opts[t->nopts++] = strdup(title);
	int64_t page = add_item(K_BOX, win, tabs);
	t = &items[tabs - 1];
	if (t->selected < 0)
		t->selected = 0;   /* (the first page shows, quietly) */
	dirty(tabs);
	return page;
}

static void show_tab(int64_t id, int i)
{
	Item *t = &items[id - 1];
	if (i < 0 || i >= t->nopts || i == t->selected)
		return;
	t->selected = i;
	call(t->on_change, t->win);
}

int64_t cby_gui_add_scrolling_column(int64_t box)
{
	int64_t id = add_to(box, K_BOX, "");
	items[id - 1].scrolls = 1;
	return id;
}

/* ------------------------------------------------------------- tables
 *
 * Rows count from 0 in the order they were added; sorting only changes
 * the order they're shown in (`order`), so `selected` and `cell` always
 * mean the same row. */

int64_t cby_gui_add_table(int64_t box) { return add_to(box, K_TABLE, ""); }

void cby_gui_table_heading(int64_t id, const char *heading)
{
	Item *t = item(id, K_TABLE);
	t->opts = realloc(t->opts, sizeof *t->opts * (size_t)(t->nopts + 1));
	t->opts[t->nopts++] = strdup(heading);
	dirty(id);
}

static const char *cell(Item *t, int row, int col)
{
	return row >= 0 && row < t->nrows && col >= 0 && col < t->rows[row].n ? t->rows[row].cell[col] : "";
}

static int compare_text(const char *a, const char *b)
{
	char *ea, *eb;
	double x = strtod(a, &ea), y = strtod(b, &eb);
	if (*a && *b && !*ea && !*eb)   /* numbers as numbers */
		return x < y ? -1 : x > y;
	return strcasecmp(a, b);
}

static Item *sorting;

static int compare_rows(const void *pa, const void *pb)
{
	int a = *(const int *)pa, b = *(const int *)pb;
	int c = compare_text(cell(sorting, a, sorting->sort_col), cell(sorting, b, sorting->sort_col));
	if (sorting->sort_down)
		c = -c;
	return c ? c : a - b;   /* (rows that are the same stay in the order they were added) */
}

/* the order the rows are shown in, again */
static void table_order(Item *t)
{
	t->order = realloc(t->order, sizeof *t->order * (size_t)(t->nrows ? t->nrows : 1));
	for (int i = 0; i < t->nrows; i++)
		t->order[i] = i;
	if (t->sort_col >= 0) {
		sorting = t;
		qsort(t->order, (size_t)t->nrows, sizeof *t->order, compare_rows);
	}
	dirty((int64_t)(t - items) + 1);
}

static void sort_table(int64_t id, int col, int down)
{
	Item *t = &items[id - 1];
	t->sort_col = col;
	t->sort_down = down;
	table_order(t);
}

void cby_gui_table_row_start(int64_t id)
{
	Item *t = item(id, K_TABLE);
	t->rows = realloc(t->rows, sizeof *t->rows * (size_t)(t->nrows + 1));
	t->rows[t->nrows++] = (TRow){ NULL, 0 };
}

void cby_gui_table_row_cell(int64_t id, const char *text)
{
	Item *t = item(id, K_TABLE);
	TRow *r = &t->rows[t->nrows - 1];
	r->cell = realloc(r->cell, sizeof *r->cell * (size_t)(r->n + 1));
	r->cell[r->n++] = strdup(text);
}

void cby_gui_table_row_end(int64_t id) { table_order(item(id, K_TABLE)); }

static void table_fail(const char *what, int row)
{
	char n[24];
	snprintf(n, sizeof n, "%d", row);
	fail(what, n);
}

void cby_gui_table_set_cell(int64_t id, int row, int col, const char *text)
{
	Item *t = item(id, K_TABLE);
	if (row < 0 || row >= t->nrows)
		table_fail("the table has no row %s (rows count from 0)", row);
	if (col < 0 || col >= t->nopts)
		table_fail("the table has no column %s (columns count from 0)", col);
	TRow *r = &t->rows[row];
	while (r->n <= col) {
		r->cell = realloc(r->cell, sizeof *r->cell * (size_t)(r->n + 1));
		r->cell[r->n++] = strdup("");
	}
	set_str(&r->cell[col], text);
	table_order(t);
}

int64_t cby_gui_table_cell_length(int64_t id, int row, int col)
{
	Item *t = item(id, K_TABLE);
	if (row < 0 || row >= t->nrows)
		table_fail("the table has no row %s (rows count from 0)", row);
	return hand_out(t, cell(t, row, col));
}

char cby_gui_table_cell_char(int64_t id, int64_t i) { return cby_gui_text_char(id, i); }

void cby_gui_table_remove_row(int64_t id, int row)
{
	Item *t = item(id, K_TABLE);
	if (row < 0 || row >= t->nrows)
		table_fail("the table has no row %s (rows count from 0)", row);
	for (int i = 0; i < t->rows[row].n; i++)
		free(t->rows[row].cell[i]);
	free(t->rows[row].cell);
	memmove(&t->rows[row], &t->rows[row + 1], sizeof *t->rows * (size_t)(t->nrows - row - 1));
	t->nrows--;
	int had = t->selected == row;
	if (t->selected > row)
		t->selected--;
	else if (had)
		t->selected = -1;
	table_order(t);
	if (had)   /* the selected row went: nothing is selected now */
		call(t->on_select, t->win);
}

void cby_gui_table_clear(int64_t id)
{
	Item *t = item(id, K_TABLE);
	for (int r = 0; r < t->nrows; r++) {
		for (int i = 0; i < t->rows[r].n; i++)
			free(t->rows[r].cell[i]);
		free(t->rows[r].cell);
	}
	t->nrows = 0;
	t->scroll = 0;
	int had = t->selected >= 0;
	t->selected = -1;
	table_order(t);
	if (had)
		call(t->on_select, t->win);
}

int cby_gui_table_rows(int64_t id) { return item(id, K_TABLE)->nrows; }
int cby_gui_table_columns(int64_t id) { return item(id, K_TABLE)->nopts; }

static void table_into_view(Item *t)
{
	int at_ = -1;
	for (int i = 0; i < t->nrows; i++)
		if (t->order[i] == t->selected)
			at_ = i;
	if (at_ < 0)
		return;
	double top = at_ * ROW_H, inner = t->h - 2 - ROW_H;
	if (top < t->scroll)
		t->scroll = top;
	if (top + ROW_H - t->scroll > inner)
		t->scroll = top + ROW_H - inner;
	if (t->scroll < 0)
		t->scroll = 0;
}

static void select_row(int64_t id, int row)
{
	Item *t = &items[id - 1];
	if (row < -1 || row >= t->nrows)
		row = -1;
	if (row == t->selected)
		return;
	t->selected = row;
	table_into_view(t);
	call(t->on_select, t->win);
}

/* ------------------------------------------------------------- number boxes, colors and fonts */

int64_t cby_gui_add_number(int64_t box, int min, int max)
{
	int64_t id = add_to(box, K_NUMBER, "");
	Item *it = &items[id - 1];
	it->min = min < max ? min : max;
	it->max = min < max ? max : min;
	it->value = it->min;
	return id;
}

int cby_gui_number_get(int64_t id) { return item(id, K_NUMBER)->value; }

static void set_number(Item *it, long v)
{
	if (v < it->min)
		v = it->min;
	if (v > it->max)
		v = it->max;
	if (v != it->value) {
		it->value = (int)v;
		call(it->on_change, it->win);
	}
	dirty((int64_t)(it - items) + 1);
}

void cby_gui_number_set(int64_t id, int value) { set_number(item(id, K_NUMBER), value); }

int64_t cby_gui_add_color_button(int64_t box) { return add_to(box, K_COLOR, "#000000"); }

int64_t cby_gui_color_length(int64_t id)
{
	Item *it = item(id, K_COLOR);
	return hand_out(it, it->text);
}

void cby_gui_color_set(int64_t id, const char *spec)
{
	Item *it = item(id, K_COLOR);
	double a;
	uint32_t c = color_of(spec, &a);
	char buf[16];
	if (a < 1)
		snprintf(buf, sizeof buf, "#%06x%02x", c, (int)(a * 255 + 0.5));
	else
		snprintf(buf, sizeof buf, "#%06x", c);
	if (strcmp(buf, it->text) != 0) {
		set_str(&it->text, buf);
		call(it->on_change, it->win);
	}
	dirty(id);
}

int64_t cby_gui_add_font_button(int64_t box) { return add_to(box, K_FONT, "Sans 12"); }

int64_t cby_gui_font_length(int64_t id)
{
	Item *it = item(id, K_FONT);
	return hand_out(it, it->text);
}

void cby_gui_font_set(int64_t id, const char *font)
{
	Item *it = item(id, K_FONT);
	if (strcmp(font, it->text) != 0) {
		set_str(&it->text, font);
		call(it->on_change, it->win);
	}
	dirty(id);
}

/* what a color or font button's list offers */
static const char *const offered_colors[] = {
	"#000000", "#3d3846", "#77767b", "#9a9996", "#c0bfbc", "#deddda", "#f6f5f4", "#ffffff",
	"#a51d2d", "#e01b24", "#ff7800", "#f6d32d", "#33d17a", "#26a269", "#1c71d8", "#613583",
	"#63452c", "#986a44", "#f66151", "#ffbe6f", "#f9f06b", "#8ff0a4", "#99c1f1", "#dc8add",
	"#4682b4", "#dc143c", "#ffd700", "#228b22", "#008080", "#000080", "#800080", "#ffc0cb", NULL };
static const char *const offered_fonts[] = {
	"Sans 12", "Sans Bold 12", "Serif 12", "Serif Italic 12", "Monospace 12", "Sans 16", "Serif 16",
	"Monospace 16", "Sans 24", "Serif 24", NULL };
#define SWATCH 28
#define SWATCHES_ACROSS 8

static int count_of(const char *const *list)
{
	int n = 0;
	while (list[n])
		n++;
	return n;
}

/* ------------------------------------------------------------- what's where */

static int shown(int64_t id)   /* it, and the boxes it's in, aren't hidden (or on a tab that isn't showing) */
{
	for (; id; id = items[id - 1].parent) {
		if (items[id - 1].hidden)
			return 0;
		int64_t p = items[id - 1].parent;
		if (p && items[p - 1].kind == K_TABS && items[p - 1].kids[items[p - 1].selected] != id)
			return 0;
	}
	return 1;
}

static int usable(int64_t id)   /* shown, and it and its boxes aren't greyed out */
{
	if (!shown(id))
		return 0;
	for (int64_t p = id; p; p = items[p - 1].parent)
		if (items[p - 1].disabled)
			return 0;
	return 1;
}

static int takes_focus(int64_t id)
{
	switch (items[id - 1].kind) {
	case K_BUTTON: case K_ENTRY: case K_CHECK: case K_CHOICE: case K_TEXT_AREA: case K_LIST: case K_SLIDER:
	case K_TABS: case K_TABLE: case K_NUMBER: case K_COLOR: case K_FONT: case K_VIDEO: case K_PAGE:
		return usable(id);
	case K_CANVAS:
		return usable(id) && (items[id - 1].keyed.fn || items[id - 1].clicked.fn);
	}
	return 0;
}

/* the deepest usable thing at x, y in the box */
static int64_t at(int64_t box, double x, double y)
{
	Item *b = &items[box - 1];
	for (int i = b->nkids - 1; i >= 0; i--) {
		int64_t k = b->kids[i];
		Item *it = &items[k - 1];
		if (it->hidden || x < it->x || y < it->y || x >= it->x + it->w || y >= it->y + it->h)
			continue;
		if (it->kind == K_BOX) {
			int64_t in = at(k, x, y);
			return in ? in : (it->scrolls ? k : 0);
		}
		if (it->kind == K_TABS && y >= it->y + TAB_H && it->selected >= 0) {
			int64_t in = at(it->kids[it->selected], x, y);
			return in ? in : k;
		}
		return k;
	}
	return 0;
}

/* what's at x, y in a window: a floating canvas over the rest first (the
 * last drawn, the top one), then what's under it */
static int64_t at_top(int64_t win, double x, double y)
{
	Item *w = &items[win - 1];
	for (int i = w->nfloats - 1; i >= 0; i--) {
		Item *f = &items[w->floats[i] - 1];
		if (!f->hidden && x >= f->x && y >= f->y && x < f->x + f->w && y < f->y + f->h)
			return w->floats[i];
	}
	return at(w->box, x, y);
}

/* in order, everything in the window that takes the keys */
static int focus_order(int64_t box, int64_t *out, int n)
{
	Item *b = &items[box - 1];
	for (int i = 0; i < b->nkids; i++) {
		int64_t k = b->kids[i];
		if (items[k - 1].kind == K_BOX)
			n = focus_order(k, out, n);
		else if (takes_focus(k)) {
			out[n++] = k;
			if (items[k - 1].kind == K_TABS && items[k - 1].selected >= 0)
				n = focus_order(items[k - 1].kids[items[k - 1].selected], out, n);
		}
	}
	return n;
}

/* ---- text being composed: an accent waiting for its letter, or an input
 * method's word not yet chosen. It's shown at the cursor, underlined, but
 * isn't in the text until it's done (then it comes as typed text). */
static char *composing;      /* (NULL or "": nothing) */
static int composing_cursor; /* bytes into it */
static int64_t composing_win;

static void composing_done(int64_t win)
{
	if (composing && composing[0] && win > 0 && win <= nitems)
		items[win - 1].dirty = 1;
	free(composing);
	composing = NULL;
	composing_win = 0;
}

static void composing_now(int64_t win, const char *text, int start_chars)
{
	free(composing);
	composing = strdup(text ? text : "");
	composing_win = win;
	int b = 0;
	for (int c = 0; c < start_chars && composing[b]; c++) {
		b++;
		while (composing[b] && (composing[b] & 0xC0) == 0x80)
			b++;
	}
	composing_cursor = start_chars < 0 ? (int)strlen(composing) : b;
	items[win - 1].dirty = 1;
}

static void set_focus(int64_t win, int64_t id)
{
	Item *w = &items[win - 1];
	if (w->focus == id) {
#ifdef __ANDROID__
		/* (a text box that had the keys, touched: the keyboard, if it's gone) */
		Item *it = id ? &items[id - 1] : NULL;
		if (it && w->sw && phone_touched_at && SDL_GetTicks() - phone_touched_at <= 600 && !SDL_TextInputActive(w->sw) &&
		    (it->kind == K_ENTRY || it->kind == K_TEXT_AREA || it->kind == K_NUMBER || it->kind == K_PAGE ||
		     (it->kind == K_CANVAS && it->typing && touched_typing_box(it))))
			start_typing(w->sw);
#endif
		return;
	}
	if (composing_win == win)
		composing_done(win);
	w->focus = id;
	pages_focus_now(win);
	w = &items[win - 1];
	/* in a scrolling column, scrolled to */
	for (int64_t p = id ? items[id - 1].parent : 0; p; p = items[p - 1].parent) {
		Item *b = &items[p - 1];
		if (!b->scrolls)
			continue;
		Item *it = &items[id - 1];
		double inner = b->h - 12, top = it->y - (b->y + 6) + b->scroll;
		if (top < b->scroll)
			b->scroll = top;
		if (top + it->h > b->scroll + inner)
			b->scroll = top + it->h - inner;
	}
	int editing = id && (items[id - 1].kind == K_ENTRY || items[id - 1].kind == K_TEXT_AREA || items[id - 1].kind == K_NUMBER ||
			     items[id - 1].kind == K_PAGE);
#ifdef __APPLE__
	/* (a Mac's page, WKWebView, takes the keys itself: SDL's typing on as
	 * well, its keys were read twice, so a page's password box, which
	 * macOS gives the keys to in a way of its own, had every letter twice) */
	if (id && items[id - 1].kind == K_PAGE)
		editing = 0;
#endif
#ifdef __ANDROID__
	if (id && items[id - 1].kind == K_CANVAS && items[id - 1].typing)
		editing = 1;   /* (typed into: the phone's keyboard, as for a text box) */
#endif
	editing |= w->texted.fn != NULL;   /* (a window that takes what's typed itself) */
#ifdef __ANDROID__
	/* (a phone's keyboard comes up for a text box touched, not for one
	 * given the keys as the window opens, where it would cover half the
	 * screen before anything's been done) */
	if (editing && (!phone_touched_at || SDL_GetTicks() - phone_touched_at > 600) && !w->texted.fn)
		editing = 0;
#endif
	if (w->sw) {
		if (editing) {
			start_typing(w->sw);
			/* (the keyboard's own copy of what's typed, and its kind, for
			 * this box: not the last one's) */
			fresh_typing(android_input_type(id ? &items[id - 1] : NULL));
		} else
			SDL_StopTextInput(w->sw);
	}
	w->dirty = 1;
}

/* how many things in a window Tab can go to */
static int focusables(int64_t win)
{
	int64_t *order = malloc(sizeof *order * (size_t)(nitems + 1));
	int n = focus_order(items[win - 1].box, order, 0);
	free(order);
	return n;
}

static void move_focus(int64_t win, int by)
{
	int64_t *order = malloc(sizeof *order * (size_t)(nitems + 1));
	int n = focus_order(items[win - 1].box, order, 0);
	if (n) {
		int at_ = -1;
		for (int i = 0; i < n; i++)
			if (order[i] == items[win - 1].focus)
				at_ = i;
		at_ = at_ < 0 ? (by > 0 ? 0 : n - 1) : (at_ + by + n) % n;
		set_focus(win, order[at_]);
	}
	free(order);
}

/* ------------------------------------------------------------- text boxes and text areas */

static int prev_char(const char *s, int i)
{
	if (i <= 0)
		return 0;
	i--;
	while (i > 0 && (s[i] & 0xC0) == 0x80)
		i--;
	return i;
}

static int next_char_at(const char *s, int i)
{
	int n = (int)strlen(s);
	if (i >= n)
		return n;
	i++;
	while (i < n && (s[i] & 0xC0) == 0x80)
		i++;
	return i;
}

static void sel_range(Item *it, int *a, int *b)
{
	*a = it->cursor < it->anchor ? it->cursor : it->anchor;
	*b = it->cursor < it->anchor ? it->anchor : it->cursor;
}

/* takes out the selection (if any); 1 if there was one */
static int cut_selection(Item *it)
{
	int a, b;
	sel_range(it, &a, &b);
	if (a == b)
		return 0;
	memmove(it->text + a, it->text + b, strlen(it->text + b) + 1);
	it->cursor = it->anchor = a;
	return 1;
}

/* ---- undo and redo: the text is kept as it was before each change (a run
 * of letters typed counts as one change, up to a space) */

#define UNDO_STEPS 100

static void push_snap(Snap **list, int *n, Item *it)
{
	if (*n == UNDO_STEPS) {
		free((*list)[0].text);
		memmove(*list, *list + 1, sizeof **list * (UNDO_STEPS - 1));
		(*n)--;
	}
	*list = realloc(*list, sizeof **list * (size_t)(*n + 1));
	(*list)[(*n)++] = (Snap){ strdup(it->text), it->cursor, it->anchor };
}

static void forget_redo(Item *it)
{
	for (int i = 0; i < it->nredo; i++)
		free(it->redo[i].text);
	it->nredo = 0;
}

static void forget_undo(Item *it)
{
	for (int i = 0; i < it->nundo; i++)
		free(it->undo[i].text);
	it->nundo = 0;
	forget_redo(it);
	it->typing_end = -1;
}

/* before a change: typing letters on from the last ones joins their change */
static void remember(Item *it, int typing)
{
	if (!(typing && it->typing_end >= 0 && it->typing_end == it->cursor && it->cursor == it->anchor))
		push_snap(&it->undo, &it->nundo, it);
	forget_redo(it);
	it->typing_end = -1;
}

/* back (or forward again): 0 if there's nothing to go to */
static int undo_redo(int64_t id, int back)
{
	Item *it = &items[id - 1];
	Snap **from = back ? &it->undo : &it->redo, **to = back ? &it->redo : &it->undo;
	int *nfrom = back ? &it->nundo : &it->nredo, *nto = back ? &it->nredo : &it->nundo;
	if (it->read_only || *nfrom == 0)
		return 0;
	push_snap(to, nto, it);
	Snap sn = (*from)[--*nfrom];
	free(it->text);
	it->text = sn.text;
	it->cursor = sn.cursor;
	it->anchor = sn.anchor;
	it->typing_end = -1;
	changed(id);
	return 1;
}

static void insert_text_as(int64_t id, const char *s, int typing)
{
	Item *it = &items[id - 1];
	if (it->read_only)
		return;
	remember(it, typing && strcmp(s, " ") != 0 && strcmp(s, "\n") != 0);
	cut_selection(it);
	size_t n = strlen(s), len = strlen(it->text);
	if (it->kind == K_ENTRY) {   /* one line: new lines become spaces */
		char *t = strdup(s);
		for (char *c = t; *c; c++)
			if (*c == '\n' || *c == '\r')
				*c = ' ';
		it->text = realloc(it->text, len + n + 1);
		memmove(it->text + it->cursor + n, it->text + it->cursor, len - (size_t)it->cursor + 1);
		memcpy(it->text + it->cursor, t, n);
		free(t);
	} else {
		it->text = realloc(it->text, len + n + 1);
		memmove(it->text + it->cursor + n, it->text + it->cursor, len - (size_t)it->cursor + 1);
		memcpy(it->text + it->cursor, s, n);
	}
	it->cursor += (int)n;
	it->anchor = it->cursor;
	if (typing)
		it->typing_end = it->cursor;
	changed(id);
}

static void insert_text(int64_t id, const char *s) { insert_text_as(id, s, 0); }

static void delete_around(int64_t id, int forward)
{
	Item *it = &items[id - 1];
	if (it->read_only)
		return;
	remember(it, 0);
	if (!cut_selection(it)) {
		int a = forward ? it->cursor : prev_char(it->text, it->cursor);
		int b = forward ? next_char_at(it->text, it->cursor) : it->cursor;
		if (a == b)
			return;
		memmove(it->text + a, it->text + b, strlen(it->text + b) + 1);
		it->cursor = it->anchor = a;
	}
	changed(id);
}

static char *selected_text(Item *it)
{
	int a, b;
	sel_range(it, &a, &b);
	char *t = malloc((size_t)(b - a) + 1);
	memcpy(t, it->text + a, (size_t)(b - a));
	t[b - a] = '\0';
	return t;
}

/* the text area's inside: where its text goes */
static void area_inside(Item *it, double *x, double *y, double *w, double *h)
{
	*x = it->x + 8;
	*y = it->y + 6;
	*w = it->w - 16 - 8;   /* (room for the scroll bar) */
	*h = it->h - 12;
}

/* which wrapped line the byte is on */
static int line_of(Wrapped *wr, int byte)
{
	for (int i = 0; i < wr->n; i++)
		if (byte >= wr->start[i] && (byte < wr->end[i] || (byte == wr->end[i] && (i == wr->n - 1 || wr->start[i + 1] != byte))))
			return i;
	return wr->n ? wr->n - 1 : 0;
}

/* the byte nearest x along a line */
static int byte_at_x(const char *s, int a, int b, double x)
{
	int best = a;
	double bestd = 1e9;
	for (int i = a;; i = next_char_at(s, i)) {
		double d = fabs(tcx(s + a, b - a, i - a) - x);
		if (d < bestd) {
			bestd = d;
			best = i;
		}
		if (i >= b)
			break;
	}
	return best;
}


/* (a password's dots: "•" for each character, in a buffer of their own) */
static const char *dots_for(const char *t)
{
	static char *buf;
	static size_t room;
	size_t n = 0;
	for (const char *c = t; *c; c++)
		if ((*c & 0xC0) != 0x80)
			n++;
	if (n * 3 + 1 > room) {
		room = n * 3 + 64;
		buf = realloc(buf, room);
	}
	for (size_t i = 0; i < n; i++)
		memcpy(buf + i * 3, "\xE2\x80\xA2", 3);
	buf[n * 3] = 0;
	return buf;
}

/* a place in a password, in its dots (and back) */
static int dots_at(const char *t, int byte)
{
	int n = 0;
	for (int i = 0; i < byte && t[i]; i++)
		if ((t[i] & 0xC0) != 0x80)
			n++;
	return n * 3;
}

static int text_at_dot(const char *t, int dot_byte)
{
	int want = dot_byte / 3, n = 0, i = 0;
	for (; t[i]; i++)
		if ((t[i] & 0xC0) != 0x80) {
			if (n == want)
				return i;
			n++;
		}
	return i;
}

/* how far into a text box a place in its text is drawn */
static double entry_x(const Item *it, int byte)
{
	if (is_password(it))
		return tcx(dots_for(it->text), -1, dots_at(it->text, byte));
	return tcx(it->text, -1, byte);
}

static void keep_cursor_in_view(Item *it)
{
	if (it->kind == K_ENTRY) {
		double inner = it->w - 20, cx = entry_x(it, it->cursor);
		if (cx - it->scroll > inner)
			it->scroll = cx - inner;
		if (cx < it->scroll)
			it->scroll = cx;
		if (it->scroll < 0)
			it->scroll = 0;
	} else if (it->kind == K_TEXT_AREA) {
		double x, y, w, h;
		area_inside(it, &x, &y, &w, &h);
		Wrapped wr = wrap(it->text, w);
		double top = line_of(&wr, it->cursor) * lh();
		if (top - it->scroll > h - lh())
			it->scroll = top - (h - lh());
		if (top < it->scroll)
			it->scroll = top;
		unwrap(&wr);
	}
}

/* where a click at x, y puts the cursor */
static int hit_text(Item *it, double mx, double my)
{
	if (it->kind == K_ENTRY && is_password(it)) {
		const char *d = dots_for(it->text);
		return text_at_dot(it->text, byte_at_x(d, 0, (int)strlen(d), mx - (it->x + 10) + it->scroll));
	}
	if (it->kind == K_ENTRY)
		return byte_at_x(it->text, 0, (int)strlen(it->text), mx - (it->x + 10) + it->scroll);
	double x, y, w, h;
	area_inside(it, &x, &y, &w, &h);
	Wrapped wr = wrap(it->text, w);
	int line = (int)floor((my - y + it->scroll) / lh());
	if (line < 0)
		line = 0;
	if (line >= wr.n)
		line = wr.n - 1;
	int b = byte_at_x(it->text, wr.start[line], wr.end[line], mx - x);
	unwrap(&wr);
	return b;
}

/* words, for moving by a word and double clicks: letters and digits (and
 * any letter beyond ASCII), or else a run of anything else but spaces */
static int word_char(const char *s, int i)
{
	unsigned char c = (unsigned char)s[i];
	return c >= 0x80 || isalnum(c) || c == '_' || c == '\'';
}

static int word_start(const char *s, int i)
{
	while (i > 0 && isspace((unsigned char)s[prev_char(s, i)]))
		i = prev_char(s, i);
	if (i > 0) {
		int w = word_char(s, prev_char(s, i));
		while (i > 0 && !isspace((unsigned char)s[prev_char(s, i)]) && word_char(s, prev_char(s, i)) == w)
			i = prev_char(s, i);
	}
	return i;
}

static int word_end(const char *s, int i)
{
	int n = (int)strlen(s);
	while (i < n && isspace((unsigned char)s[i]))
		i = next_char_at(s, i);
	if (i < n) {
		int w = word_char(s, i);
		while (i < n && !isspace((unsigned char)s[i]) && word_char(s, i) == w)
			i = next_char_at(s, i);
	}
	return i;
}

/* the word round byte i (a double click), or the line (a triple click) */
static void select_word_at(Item *it, int i)
{
	const char *s = it->text;
	int n = (int)strlen(s), a = i, b = i;
	if (i < n && !isspace((unsigned char)s[i])) {
		int w = word_char(s, i);
		while (a > 0 && !isspace((unsigned char)s[prev_char(s, a)]) && word_char(s, prev_char(s, a)) == w)
			a = prev_char(s, a);
		while (b < n && !isspace((unsigned char)s[b]) && word_char(s, b) == w)
			b = next_char_at(s, b);
	}
	it->anchor = a;
	it->cursor = b;
}

static void select_line_at(Item *it, int i)
{
	const char *s = it->text;
	int n = (int)strlen(s), a = i, b = i;
	while (a > 0 && s[a - 1] != '\n')
		a--;
	while (b < n && s[b] != '\n')
		b++;
	it->anchor = a;
	it->cursor = b;
}

static int edit_key(int64_t id, SDL_Keycode k, SDL_Keymod mods)
{
	Item *it = &items[id - 1];
	int shift = (mods & SDL_KMOD_SHIFT) != 0, ctrl = (mods & SDL_KMOD_CTRL) != 0;
#if defined(__APPLE__)
	int by_word = (mods & SDL_KMOD_ALT) != 0;   /* Option+arrow, as on a Mac */
#else
	int by_word = ctrl;
#endif
	int len = (int)strlen(it->text);
	if (ctrl && (k == SDLK_Z || k == SDLK_Y)) {
		undo_redo(id, k == SDLK_Z && !shift);
	} else if (by_word && (k == SDLK_BACKSPACE || k == SDLK_DELETE) && !it->read_only) {
		/* a word at a time */
		if (it->cursor == it->anchor)
			it->cursor = k == SDLK_BACKSPACE ? word_start(it->text, it->cursor) : word_end(it->text, it->cursor);
		delete_around(id, 0);
	} else if (by_word && (k == SDLK_LEFT || k == SDLK_RIGHT)) {
		it->cursor = k == SDLK_LEFT ? word_start(it->text, it->cursor) : word_end(it->text, it->cursor);
		if (!shift)
			it->anchor = it->cursor;
#if defined(__APPLE__)
	} else if (ctrl && (k == SDLK_LEFT || k == SDLK_RIGHT)) {   /* Cmd+arrow: the line's start or end */
		return edit_key(id, k == SDLK_LEFT ? SDLK_HOME : SDLK_END, mods & ~SDL_KMOD_CTRL);
	} else if (ctrl && (k == SDLK_UP || k == SDLK_DOWN)) {   /* Cmd+up or down: the start or end */
		return edit_key(id, k == SDLK_UP ? SDLK_HOME : SDLK_END, mods);
#endif
	} else if (ctrl && k == SDLK_A) {
		it->anchor = 0;
		it->cursor = len;
	} else if (ctrl && (k == SDLK_C || k == SDLK_X) && is_password(it)) {
		/* (a password isn't copied out of its box) */
	} else if (ctrl && (k == SDLK_C || k == SDLK_X)) {
		char *t = selected_text(it);
		if (*t)
			SDL_SetClipboardText(t);
		free(t);
		if (k == SDLK_X && !it->read_only) {
			int a, b;
			sel_range(it, &a, &b);
			if (a != b) {
				remember(it, 0);
				cut_selection(it);
				changed(id);
			}
		}
	} else if (ctrl && k == SDLK_V) {
		char *t = SDL_GetClipboardText();
		if (t && *t)
			insert_text(id, t);
		SDL_free(t);
	} else if (k == SDLK_BACKSPACE) {
		delete_around(id, 0);
	} else if (k == SDLK_DELETE) {
		delete_around(id, 1);
	} else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
		int a, b;
		sel_range(it, &a, &b);
		if (!shift && a != b)
			it->cursor = k == SDLK_LEFT ? a : b;
		else
			it->cursor = k == SDLK_LEFT ? prev_char(it->text, it->cursor) : next_char_at(it->text, it->cursor);
		if (!shift)
			it->anchor = it->cursor;
	} else if (k == SDLK_HOME || k == SDLK_END || ((k == SDLK_UP || k == SDLK_DOWN) && it->kind == K_TEXT_AREA)) {
		if (it->kind == K_ENTRY || (ctrl && (k == SDLK_HOME || k == SDLK_END))) {
			it->cursor = k == SDLK_HOME ? 0 : len;
		} else {
			double x, y, w, h;
			area_inside(it, &x, &y, &w, &h);
			Wrapped wr = wrap(it->text, w);
			int line = line_of(&wr, it->cursor);
			if (k == SDLK_HOME) {
				it->cursor = wr.start[line];
			} else if (k == SDLK_END) {
				it->cursor = wr.end[line];
				if (it->cursor > wr.start[line] && line < wr.n - 1 && wr.end[line] == wr.start[line + 1] &&
				    it->text[it->cursor - 1] == ' ')
					it->cursor = prev_char(it->text, it->cursor);   /* (before a wrapped line's last space) */
			} else {
				int to = line + (k == SDLK_UP ? -1 : 1);
				if (to >= 0 && to < wr.n) {
					double cx = tcx(it->text + wr.start[line], wr.end[line] - wr.start[line], it->cursor - wr.start[line]);
					it->cursor = byte_at_x(it->text, wr.start[to], wr.end[to], cx);
				} else {
					it->cursor = to < 0 ? 0 : len;
				}
			}
			unwrap(&wr);
		}
		if (!shift)
			it->anchor = it->cursor;
	} else if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && it->kind == K_TEXT_AREA) {
		insert_text(id, "\n");
	} else if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && it->kind == K_ENTRY) {
		call(it->on_enter, it->win);
	} else if (k == SDLK_TAB && it->kind == K_TEXT_AREA && ctrl) {
		insert_text(id, "\t");
	} else {
		return 0;
	}
	if (id <= nitems) {
		keep_cursor_in_view(&items[id - 1]);
		dirty(id);
	}
	return 1;
}

/* ------------------------------------------------------------- lists */

static void list_into_view(Item *it)
{
	if (it->selected < 0)
		return;
	double top = it->selected * ROW_H, inner = it->h - 2;
	if (top < it->scroll)
		it->scroll = top;
	if (top + ROW_H - it->scroll > inner)
		it->scroll = top + ROW_H - inner;
	if (it->scroll < 0)
		it->scroll = 0;
}

static void scroll_by(Item *it, double dy)
{
	double content = 0, inner = it->h - 2;
	if (it->kind == K_LIST) {
		content = it->nopts * ROW_H;
	} else if (it->kind == K_TEXT_AREA) {
		double x, y, w, h;
		area_inside(it, &x, &y, &w, &h);
		Wrapped wr = wrap(it->text, w);
		content = wr.n * lh();
		inner = h;
		unwrap(&wr);
	}
	it->scroll += dy;
	if (it->scroll > content - inner)
		it->scroll = content - inner;
	if (it->scroll < 0)
		it->scroll = 0;
	dirty((int64_t)(it - items) + 1);
}

/* how far a list, text area, table or scrolling column can scroll: its
 * content's height and the height it shows (0 0 for anything else) */
static void scroll_room(Item *it, double *content, double *inner)
{
	*content = *inner = 0;
	if (it->kind == K_LIST) {
		*content = it->nopts * ROW_H;
		*inner = it->h - 2;
	} else if (it->kind == K_TEXT_AREA) {
		double x, y, w, h;
		area_inside(it, &x, &y, &w, &h);
		Wrapped wr = wrap(it->text, w);
		*content = wr.n * lh();
		*inner = h;
		unwrap(&wr);
	} else if (it->kind == K_TABLE) {
		*content = it->nrows * ROW_H;
		*inner = it->h - ROW_H - 2;
	} else if (it->kind == K_BOX && it->scrolls) {
		*content = it->content_h;
		*inner = it->h - 12;
	}
}

/* a list, text area, table or scrolling column scrolled dy down */
static void scroll_item(Item *it, double dy)
{
	if (it->kind == K_LIST || it->kind == K_TEXT_AREA) {
		scroll_by(it, dy);
		return;
	}
	double content, inner;
	scroll_room(it, &content, &inner);
	it->scroll += dy;
	if (it->scroll > content - inner)
		it->scroll = content - inner;
	if (it->scroll < 0)
		it->scroll = 0;
	items[it->win - 1].dirty = 1;
}

/* what a finger drawn up or down from here scrolls: the innermost list,
 * text area, table or scrolling column under it that's longer than it
 * shows (0: none) */
static int64_t scroll_target(int64_t id)
{
	for (; id; id = items[id - 1].parent) {
		Item *it = &items[id - 1];
		double content, inner;
		scroll_room(it, &content, &inner);
		if (inner > 0 && content > inner + 0.5)
			return id;
	}
	return 0;
}

/* ------------------------------------------------------------- drawing */

static int focus_visible = 0;   /* show where the keys go (after Tab) */

static void scroll_bar(double x, double y, double h, double content, double scroll)
{
	if (content <= h)
		return;
	double bar = h * h / content, top = y + (h - bar) * scroll / (content - h);
	fill_round(x, top, 6, bar, 3, (SDL_FColor){ 0, 0, 0, 0.25f });
}

static void draw_check_mark(double x, double y, SDL_FColor c)
{
	thick_line(x + 4, y + 9, x + 8, y + 13, 2.2, c);
	thick_line(x + 8, y + 13, x + 14, y + 5, 2.2, c);
}

/* the composed text's place in what's drawn (bytes; -1: none) */
static int compose_a = -1, compose_b = -1;

static void draw_item_now(int64_t id, int64_t win);

/* Draws an item; a text box with text being composed in it is drawn with
 * that text put in at the cursor for the while. */
static void draw_item_composed(int64_t id, int64_t win);
static int ink_given;   /* a text color of the program's own is in force */

static SDL_FColor shade(SDL_FColor c, float by)
{
	SDL_FColor o = c;
	o.r = by > 0 ? c.r + (1 - c.r) * by : c.r * (1 + by);
	o.g = by > 0 ? c.g + (1 - c.g) * by : c.g * (1 + by);
	o.b = by > 0 ? c.b + (1 - c.b) * by : c.b * (1 + by);
	return o;
}

/* An item, in the program's own colors if it (or what it's in) has
 * them: its text in its text color, and its background (a button's, a
 * field's) in its own. What has the keys still shows the accent. */
static void draw_item_inked(int64_t id, int64_t win);

/* drawn, with its own edge over it (set_edge), lined inside it */
static void draw_item(int64_t id, int64_t win)
{
	draw_item_inked(id, win);
	Item *it = &items[id - 1];
	if (!it->hidden && it->edge_w > 0) {
		double e = it->edge_w;
		fill_rect(it->x, it->y, it->w, e, it->edge);
		fill_rect(it->x, it->y + it->h - e, it->w, e, it->edge);
		fill_rect(it->x, it->y + e, e, it->h - 2 * e, it->edge);
		fill_rect(it->x + it->w - e, it->y + e, e, it->h - 2 * e, it->edge);
	}
}

static void draw_item_inked(int64_t id, int64_t win)
{
	Item *it = &items[id - 1];
	if (it->hidden || (!it->has_ink && !it->has_paper)) {
		draw_item_composed(id, win);
		return;
	}
	SDL_FColor text = C_TEXT, field = C_FIELD, button = C_BUTTON, hover = C_BUTTON_HOVER, down = C_BUTTON_DOWN, window = C_WINDOW;
	int had_ink = ink_given;
	if (it->has_ink) {
		C_TEXT = it->ink;
		ink_given = 1;
	} else if (it->has_paper && !ink_given) {
		/* a background with no text color: black or white, whichever reads */
		float light = 0.299f * it->paper.r + 0.587f * it->paper.g + 0.114f * it->paper.b;
		C_TEXT = light < 0.5f ? (SDL_FColor){ 0.96f, 0.96f, 0.96f, 1 } : (SDL_FColor){ 0.10f, 0.10f, 0.10f, 1 };
	}
	if (it->has_paper) {
		C_FIELD = C_BUTTON = C_WINDOW = it->paper;
		C_BUTTON_HOVER = shade(it->paper, 0.10f);
		C_BUTTON_DOWN = shade(it->paper, -0.12f);
		if (it->kind == K_BOX || it->kind == K_LABEL || it->kind == K_CHECK || it->kind == K_SLIDER ||
		    it->kind == K_PROGRESS || it->kind == K_IMAGE || it->kind == K_SEPARATOR)
			fill_rect(it->x, it->y, it->w, it->h, it->paper);
	}
	draw_item_composed(id, win);
	ink_given = had_ink;
	C_TEXT = text;
	C_FIELD = field;
	C_BUTTON = button;
	C_BUTTON_HOVER = hover;
	C_BUTTON_DOWN = down;
	C_WINDOW = window;
}

static void draw_item_composed(int64_t id, int64_t win)
{
	Item *it = &items[id - 1];
	if (!(composing && composing[0] && composing_win == win && items[win - 1].focus == id &&
	      (it->kind == K_ENTRY || it->kind == K_TEXT_AREA))) {
		draw_item_now(id, win);
		return;
	}
	char *was = it->text;
	int cur = it->cursor, anc = it->anchor, a = cur < anc ? cur : anc, b = cur < anc ? anc : cur;
	size_t n = strlen(composing), len = strlen(was);
	char *shown = malloc(len - (size_t)(b - a) + n + 1);   /* (what's selected is replaced) */
	memcpy(shown, was, (size_t)a);
	memcpy(shown + a, composing, n);
	strcpy(shown + a + n, was + b);
	it->text = shown;
	it->cursor = it->anchor = a + composing_cursor;
	compose_a = a;
	compose_b = a + (int)n;
	draw_item_now(id, win);
	compose_a = compose_b = -1;
	it->text = was;
	it->cursor = cur;
	it->anchor = anc;
	free(shown);
}

/* tells the input method where the cursor is, so its choices show by it */
static void tell_input_area(Item *w, double x, double y, double h, double cursor_x)
{
	static int lx = -1, ly = -1, lh_ = -1, lc = -1;
	SDL_Rect r = { (int)x, (int)y, 1, (int)h };
	int c = (int)cursor_x;
	if (r.x == lx && r.y == ly && r.h == lh_ && c == lc)
		return;
	lx = r.x; ly = r.y; lh_ = r.h; lc = c;
	r.x = c;
	SDL_SetTextInputArea(w->sw, &r, 0);
}

static void draw_item_now(int64_t id, int64_t win)
{
	Item *it = &items[id - 1];
	Item *w = &items[win - 1];
	if (it->hidden)
		return;
	int ok = usable(id), focused = w->focus == id;
	SDL_FColor text = ok ? C_TEXT : C_DIM;
	int hover = w->hover == id && ok, down = w->pressed == id && w->dragging && hover;
	switch (it->kind) {
	case K_BOX:
		if (it->scrolls) {
			outline(it->x, it->y, it->w, it->h, RADIUS, C_BORDER, 1);
			clip(it->x + 1, it->y + 1, it->w - 2, it->h - 2);
		}
		for (int i = 0; i < it->nkids; i++)
			draw_item(it->kids[i], win);
		if (it->scrolls) {
			scroll_bar(it->x + it->w - 10, it->y + 4, it->h - 8, it->content_h + 12, it->scroll);
			unclip();
		}
		break;
	case K_TABS: {
		/* the tabs along the top, the page showing framed below */
		outline(it->x, it->y + TAB_H, it->w, it->h - TAB_H, RADIUS, C_BORDER, 1);
		double x = it->x + 4;
		for (int i = 0; i < it->nopts; i++) {
			double w_ = tw(it->opts[i]) + 28;
			int sel = i == it->selected;
			if (sel)
				fill_rect(x, it->y + TAB_H - 3, w_, 3, ok ? C_ACCENT : C_DIM);
			draw_text(uifont(), UI_SIZE, x + 14, it->y + (TAB_H - lh()) / 2 - 1, it->opts[i], sel ? text : C_DIM);
			if (sel && focused && focus_visible)
				outline(x, it->y + 2, w_, TAB_H - 6, RADIUS, C_ACCENT, 2);
			x += w_;
		}
		if (it->selected >= 0 && it->selected < it->nkids)
			draw_item(it->kids[it->selected], win);
		break;
	}
	case K_TABLE: {
		boxed(it->x, it->y, it->w, it->h, RADIUS, focused ? C_ACCENT : C_BORDER, ok ? C_FIELD : C_WINDOW, focused ? 2 : 1);
		int cols = it->nopts ? it->nopts : 1;
		double cw = (it->w - 2) / (double)cols;
		clip(it->x + 2, it->y + 2, it->w - 4, it->h - 4);
		fill_rect(it->x + 1, it->y + 1, it->w - 2, ROW_H, C_BAR);
		for (int c = 0; c < it->nopts; c++) {
			double cx = it->x + 1 + c * cw;
			clip((int)cx, it->y, (int)cw - 4, ROW_H + 2);
			draw_text(uifont(), UI_SIZE, cx + 10, it->y + 1 + (ROW_H - lh()) / 2, it->opts[c], text);
			unclip();
			if (c == it->sort_col) {
				double ax = cx + cw - 16, ay = it->y + 1 + ROW_H / 2.0;
				if (it->sort_down) {
					thick_line(ax - 4, ay - 2, ax, ay + 2, 1.6, text);
					thick_line(ax, ay + 2, ax + 4, ay - 2, 1.6, text);
				} else {
					thick_line(ax - 4, ay + 2, ax, ay - 2, 1.6, text);
					thick_line(ax, ay - 2, ax + 4, ay + 2, 1.6, text);
				}
			}
			if (c > 0)
				fill_rect(cx, it->y + 6, 1, ROW_H - 10, C_BORDER);
		}
		fill_rect(it->x + 1, it->y + ROW_H, it->w - 2, 1, C_BORDER);
		unclip();
		clip(it->x + 2, it->y + ROW_H + 1, it->w - 4, it->h - ROW_H - 3);
		for (int i = 0; i < it->nrows; i++) {
			int row = it->order[i];
			double ry = it->y + ROW_H + 1 + i * ROW_H - it->scroll;
			if (ry + ROW_H < it->y || ry > it->y + it->h)
				continue;
			int sel = row == it->selected;
			if (sel)
				fill_rect(it->x + 1, ry, it->w - 2, ROW_H, ok ? C_ACCENT : C_DIM);
			for (int c = 0; c < it->nopts; c++) {
				double cx = it->x + 1 + c * cw;
				clip((int)cx, (int)ry, (int)cw - 4, ROW_H);
				draw_text(uifont(), UI_SIZE, cx + 10, ry + (ROW_H - lh()) / 2, cell(it, row, c), sel ? C_ON_ACCENT : text);
				unclip();
			}
		}
		scroll_bar(it->x + it->w - 10, it->y + ROW_H + 4, it->h - ROW_H - 8, it->nrows * ROW_H + 8, it->scroll);
		unclip();
		break;
	}
	case K_NUMBER: {
		boxed(it->x, it->y, it->w, it->h, RADIUS, focused ? C_ACCENT : C_BORDER, ok ? C_FIELD : C_WINDOW, focused ? 2 : 1);
		char v[24];
		snprintf(v, sizeof v, "%d", it->value);
		draw_text(uifont(), UI_SIZE, it->x + 10, it->y + (it->h - lh()) / 2, v, text);
		double bx = it->x + it->w - 2 * FIELD_H, cy = it->y + it->h / 2.0;
		fill_rect(bx, it->y + 1, 1, it->h - 2, C_BORDER);
		fill_rect(bx + FIELD_H, it->y + 1, 1, it->h - 2, C_BORDER);
		SDL_FColor minus = it->value > it->min && ok ? text : C_DIM, plus = it->value < it->max && ok ? text : C_DIM;
		thick_line(bx + FIELD_H / 2.0 - 5, cy, bx + FIELD_H / 2.0 + 5, cy, 1.6, minus);
		thick_line(bx + FIELD_H * 1.5 - 5, cy, bx + FIELD_H * 1.5 + 5, cy, 1.6, plus);
		thick_line(bx + FIELD_H * 1.5, cy - 5, bx + FIELD_H * 1.5, cy + 5, 1.6, plus);
		break;
	}
	case K_COLOR: case K_FONT: {
		SDL_FColor bg = !ok ? C_WINDOW : w->popup == id ? C_BUTTON_DOWN : hover ? C_BUTTON_HOVER : C_BUTTON;
		boxed(it->x, it->y, it->w, it->h, RADIUS, C_BORDER, bg, 1);
		if (focused && focus_visible)
			outline(it->x - 2, it->y - 2, it->w + 4, it->h + 4, RADIUS + 2, C_ACCENT, 2);
		if (it->kind == K_COLOR)
			boxed(it->x + 8, it->y + 8, it->w - 16, it->h - 16, 3, C_BORDER, fcolor(color(it->text)), 1);
		else
			draw_text(uifont(), UI_SIZE, it->x + 16, it->y + (it->h - lh()) / 2, it->text, text);
		break;
	}
	case K_LABEL: {
		double tw_;
		int lines;
		text_size(it->text, &tw_, &lines);
		double x = it->x + (it->w - tw_) / 2, y = it->y + (it->h - lines * lh()) / 2;
		draw_lines(it->text, x, y, text);
		break;
	}
	case K_BUTTON: {
		SDL_FColor bg = !ok ? C_WINDOW : down ? C_BUTTON_DOWN : hover ? C_BUTTON_HOVER : C_BUTTON;
		boxed(it->x, it->y, it->w, it->h, RADIUS, C_BORDER, bg, 1);
		if (focused && focus_visible)
			outline(it->x - 2, it->y - 2, it->w + 4, it->h + 4, RADIUS + 2, C_ACCENT, 2);
		draw_text(uifont(), UI_SIZE, it->x + (it->w - tw(it->text)) / 2, it->y + (it->h - lh()) / 2, it->text, text);
		break;
	}
	case K_ENTRY: {
		boxed(it->x, it->y, it->w, it->h, RADIUS, focused ? C_ACCENT : C_BORDER, ok ? C_FIELD : C_WINDOW, focused ? 2 : 1);
		/* (a password being typed with Caps Lock on: its sign at the box's end) */
		double caps = focused && is_password(it) && cby_gui_caps_lock() ? fmin(it->h - 12, 20) : 0;
		if (caps > 0)
			caps_sign(it->x + it->w - caps - 8, it->y + (it->h - caps) / 2, caps);
		clip(it->x + 4, it->y, it->w - 8 - (caps > 0 ? caps + 8 : 0), it->h);
		double tx = it->x + 10 - it->scroll, ty = it->y + (it->h - lh()) / 2;
		if (focused) {
			int a, b;
			sel_range(it, &a, &b);
			if (a != b) {
				double xa = entry_x(it, a), xb = entry_x(it, b);
				fill_rect(tx + fmin(xa, xb), ty, fabs(xb - xa), lh(), C_SELECTION);
			}
		}
		draw_text(uifont(), UI_SIZE, tx, ty, is_password(it) ? dots_for(it->text) : it->text, text);
		if (compose_a >= 0)   /* text being composed: underlined */
			fill_rect(tx + fmin(entry_x(it, compose_a), entry_x(it, compose_b)), ty + lh() - 1,
				  fabs(entry_x(it, compose_b) - entry_x(it, compose_a)), 1, text);
		if (focused) {
			fill_rect(floor(tx + entry_x(it, it->cursor)), ty, 1.5, lh(), C_TEXT);
			tell_input_area(w, it->x, it->y, it->h, tx + entry_x(it, it->cursor));
		}
		unclip();
		break;
	}
	case K_CHECK: {
		double bx = it->x, by = it->y + (it->h - 20) / 2;
		if (it->checked)
			fill_round(bx, by, 20, 20, 4, ok ? C_ACCENT : C_DIM);
		else
			boxed(bx, by, 20, 20, 4, hover ? C_DIM : C_BORDER, C_FIELD, 1.5);
		if (it->checked)
			draw_check_mark(bx + 1, by + 1, C_ON_ACCENT);
		if (focused && focus_visible)
			outline(bx - 3, by - 3, 26, 26, 6, C_ACCENT, 2);
		draw_text(uifont(), UI_SIZE, it->x + 28, it->y + (it->h - lh()) / 2, it->text, text);
		break;
	}
	case K_CHOICE: {
		SDL_FColor bg = !ok ? C_WINDOW : w->popup == id ? C_BUTTON_DOWN : hover ? C_BUTTON_HOVER : C_BUTTON;
		boxed(it->x, it->y, it->w, it->h, RADIUS, C_BORDER, bg, 1);
		if (focused && focus_visible)
			outline(it->x - 2, it->y - 2, it->w + 4, it->h + 4, RADIUS + 2, C_ACCENT, 2);
		const char *t = it->selected >= 0 && it->selected < it->nopts ? it->opts[it->selected] : "";
		clip(it->x, it->y, it->w - 30, it->h);
		draw_text(uifont(), UI_SIZE, it->x + 12, it->y + (it->h - lh()) / 2, t, text);
		unclip();
		double cx = it->x + it->w - 18, cy = it->y + it->h / 2.0;
		thick_line(cx - 4, cy - 2, cx, cy + 2, 1.6, text);
		thick_line(cx, cy + 2, cx + 4, cy - 2, 1.6, text);
		break;
	}
	case K_TEXT_AREA: {
		boxed(it->x, it->y, it->w, it->h, RADIUS, focused ? C_ACCENT : C_BORDER, ok ? C_FIELD : C_WINDOW, focused ? 2 : 1);
		double x, y, ww, h;
		area_inside(it, &x, &y, &ww, &h);
		Wrapped wr = wrap(it->text, ww);
		if (it->follow && h > 0) {
			/* (set_cursor's line, a third of the way down) */
			double top = line_of(&wr, it->cursor) * lh() - h / 3;
			double most = wr.n * lh() - h;
			it->scroll = top > most ? most : top;
			if (it->scroll < 0)
				it->scroll = 0;
			it->follow = 0;
		}
		clip(it->x + 2, it->y + 2, it->w - 4, it->h - 4);
		int a, b;
		sel_range(it, &a, &b);
		for (int i = 0; i < wr.n; i++) {
			double ly = y + i * lh() - it->scroll;
			if (ly + lh() < it->y || ly > it->y + it->h)
				continue;
			int s0 = wr.start[i], s1 = wr.end[i];
			if (focused && a != b && b > s0 && a < s1 + (i < wr.n - 1 && wr.end[i] != wr.start[i + 1] ? 1 : 0)) {
				int sa = a > s0 ? a : s0, sb = b < s1 ? b : s1;
				double xa = x + tcx(it->text + s0, s1 - s0, sa - s0), xb = x + tcx(it->text + s0, s1 - s0, sb - s0);
				if (b > s1)
					xb += 6;
				fill_rect(fmin(xa, xb), ly, fabs(xb - xa), lh(), C_SELECTION);
			}
			int n = s1 - s0;
			while (n > 0 && it->text[s0 + n - 1] == '\t')
				n--;
			draw_text_n(uifont(), UI_SIZE, x, ly, it->text + s0, n, text);
			if (compose_a >= 0 && compose_b > s0 && compose_a < s1) {   /* text being composed: underlined */
				int ca = compose_a > s0 ? compose_a : s0, cb = compose_b < s1 ? compose_b : s1;
				double xa = x + tcx(it->text + s0, s1 - s0, ca - s0), xb = x + tcx(it->text + s0, s1 - s0, cb - s0);
				fill_rect(fmin(xa, xb), ly + lh() - 1, fabs(xb - xa), 1, text);
			}
		}
		if (focused && !it->read_only) {
			int line = line_of(&wr, it->cursor);
			double cx = x + tcx(it->text + wr.start[line], wr.end[line] - wr.start[line], it->cursor - wr.start[line]);
			double cy = y + line * lh() - it->scroll;
			fill_rect(floor(cx), cy, 1.5, lh(), C_TEXT);
			tell_input_area(w, it->x, cy, lh(), cx);
		}
		scroll_bar(it->x + it->w - 10, it->y + 4, it->h - 8, wr.n * lh() + 12, it->scroll);
		unwrap(&wr);
		unclip();
		break;
	}
	case K_LIST: {
		boxed(it->x, it->y, it->w, it->h, RADIUS, focused ? C_ACCENT : C_BORDER, ok ? C_FIELD : C_WINDOW, focused ? 2 : 1);
		clip(it->x + 2, it->y + 2, it->w - 4, it->h - 4);
		for (int i = 0; i < it->nopts; i++) {
			double ry = it->y + 1 + i * ROW_H - it->scroll;
			if (ry + ROW_H < it->y || ry > it->y + it->h)
				continue;
			int sel = i == it->selected;
			if (sel)
				fill_rect(it->x + 1, ry, it->w - 2, ROW_H, ok ? C_ACCENT : C_DIM);
			draw_text(uifont(), UI_SIZE, it->x + 10, ry + (ROW_H - lh()) / 2, it->opts[i], sel ? C_ON_ACCENT : text);
		}
		scroll_bar(it->x + it->w - 10, it->y + 4, it->h - 8, it->nopts * ROW_H + 8, it->scroll);
		unclip();
		break;
	}
	case K_SLIDER: {
		double vh = slider_value_h(), ty = it->y + vh + 12;
		double x0 = it->x + 10, x1 = it->x + it->w - 10;
		double f = (double)(it->value - it->min) / (it->max - it->min), kx = x0 + (x1 - x0) * f;
		fill_round(x0, ty - 2, x1 - x0, 4, 2, C_TRACK);
		fill_round(x0, ty - 2, kx - x0, 4, 2, ok ? C_ACCENT : C_DIM);
		fill_ellipse(kx, ty, 10, 10, (focused && focus_visible) || hover || down ? C_ACCENT : C_BORDER);
		fill_ellipse(kx, ty, 8.5, 8.5, C_WHITE);
		char v[32];
		snprintf(v, sizeof v, "%d", it->value);
		double vw = tw(v), vx = kx - vw / 2;
		if (vx < it->x)
			vx = it->x;
		if (vx + vw > it->x + it->w)
			vx = it->x + it->w - vw;
		draw_text(uifont(), UI_SIZE, vx, it->y, v, text);
		break;
	}
	case K_PROGRESS:
		fill_round(it->x, it->y + (it->h - 8) / 2.0, it->w, 8, 4, C_TRACK);
		if (it->fraction > 0)
			fill_round(it->x, it->y + (it->h - 8) / 2.0, it->w * it->fraction, 8, 4, C_ACCENT);
		break;
	case K_VIDEO:
		draw_video(id, it, focused);
		break;
	case K_PAGE:
		draw_page(it);
		break;
	case K_IMAGE:
		if (it->picture >= 0) {
			Picture *p = &pictures[it->picture];
			double k = fmin((double)it->w / p->w, (double)it->h / p->h);
			if (k > 1)
				k = 1;
			SDL_FRect r = { (float)(it->x + (it->w - p->w * k) / 2), (float)(it->y + (it->h - p->h * k) / 2),
					(float)(p->w * k), (float)(p->h * k) };
			SDL_Texture *t = picture_texture(it->picture);
			if (t)
				SDL_RenderTexture(renderer, t, NULL, &r);
		}
		break;
	case K_SEPARATOR: {
		Item *p = &items[it->parent - 1];
		if (p->is_row)
			fill_rect(it->x + it->w / 2.0, it->y, 1, it->h, C_BORDER);
		else
			fill_rect(it->x, it->y + it->h / 2.0, it->w, 1, C_BORDER);
		break;
	}
	case K_CANVAS: {
		SDL_Texture *t = paint_canvas(id, density);
		if (t) {
			SDL_FRect r = { (float)it->x, (float)it->y, (float)it->cw, (float)it->ch };
			SDL_RenderTexture(renderer, t, NULL, &r);
			SDL_DestroyTexture(t);
		}
		if (focused && focus_visible)
			outline(it->x - 2, it->y - 2, it->cw + 4, it->ch + 4, 2, C_ACCENT, 2);
		break;
	}
	}
}

/* ---- what opens over the window: a drop-down's list, a color or font
 * button's choices, or a menu */

static int popup_hover = -1;
static int popup_top;   /* (a long list scrolled: its first row shown) */

/* the menu's rows: an item is ROW_H tall, a dividing line 9 */
static double menu_row_y(Item *m, int i)
{
	double y = 4;
	for (int k = 0; k < i; k++)
		y += items[m->kids[k] - 1].separator ? 9 : ROW_H;
	return y;
}

static int popup_count(Item *p)
{
	switch (p->kind) {
	case K_COLOR: return count_of(offered_colors);
	case K_FONT: return count_of(offered_fonts);
	case K_MENU: return p->nkids;
	}
	return p->nopts;
}

static void popup_rect(int64_t win, double *x, double *y, double *w, double *h)
{
	Item *wi = &items[win - 1], *p = &items[wi->popup - 1];
	int ww, wh;
	SDL_GetWindowSize(wi->sw, &ww, &wh);
	int n = popup_count(p);
	double ax = p->x, ay = p->y + p->h + 4, above = p->y - 4;
	if (p->kind == K_MENU) {
		double widest = 120, keys = 0;
		for (int i = 0; i < p->nkids; i++) {
			Item *k = &items[p->kids[i] - 1];
			if (tw(k->text) > widest)
				widest = tw(k->text);
			if (k->keys_label && tw(k->keys_label) > keys)
				keys = tw(k->keys_label);
		}
		*w = widest + (keys ? keys + 40 : 0) + 40;
		*h = menu_row_y(p, n) + 4;
		ax = p->bar_x;
		ay = BAR_H;
		above = -1;
	} else if (p->kind == K_COLOR) {
		*w = SWATCHES_ACROSS * (SWATCH + 6) + 12;
		*h = ((n + SWATCHES_ACROSS - 1) / SWATCHES_ACROSS) * (SWATCH + 6) + 12;
	} else if (p->kind == K_FONT) {
		*w = 240;
		*h = n * ROW_H + 8;
	} else if (p->kind == K_PAGE) {
		/* (from where the page's own list is: under it, or over it) */
		double widest = p->menu_w;
		for (int i = 0; i < n; i++)
			if (tw(p->opts[i]) + 52 > widest)
				widest = tw(p->opts[i]) + 52;
		*w = widest;
		*h = n * ROW_H + 8;
		ax = p->x + p->menu_x;
		ay = p->y + p->menu_y + p->menu_h + 2;
		above = p->y + p->menu_y - 2;
	} else {
		*w = p->w;
		*h = n * ROW_H + 8;
	}
	if (*h > wh - 8)
		*h = wh - 8;
	*x = ax + *w > ww - 4 ? ww - 4 - *w : ax;
	if (*x < 4)
		*x = 4;
	*y = ay;
	if (*y + *h > wh - 4)
		*y = above >= 0 && above - *h >= 4 ? above - *h : wh - 4 - *h;
}

/* which of the popup's choices is at mx, my (-1: none) */
static int popup_at(int64_t win, double mx, double my)
{
	double x, y, w, h;
	popup_rect(win, &x, &y, &w, &h);
	if (mx < x || mx >= x + w || my < y || my >= y + h)
		return -1;
	Item *p = &items[items[win - 1].popup - 1];
	if (p->kind == K_COLOR) {
		int c = (int)floor((mx - x - 6) / (SWATCH + 6)), r = (int)floor((my - y - 6) / (SWATCH + 6));
		int i = r * SWATCHES_ACROSS + c;
		return c >= 0 && c < SWATCHES_ACROSS && i >= 0 && i < popup_count(p) ? i : -1;
	}
	if (p->kind == K_MENU) {
		for (int i = 0; i < p->nkids; i++) {
			double ry = y + menu_row_y(p, i), rh = items[p->kids[i] - 1].separator ? 9 : ROW_H;
			if (my >= ry && my < ry + rh)
				return items[p->kids[i] - 1].separator ? -1 : i;
		}
		return -1;
	}
	int i = (int)floor((my - y - 4) / ROW_H) + popup_top;
	if (p->kind == K_PAGE && i >= 0 && i < p->nopts && p->page_off && p->page_off[i])
		return -1;
	return i >= 0 && i < popup_count(p) ? i : -1;
}

/* how many of a list's rows show at once */
static int popup_rows(int64_t win)
{
	double x, y, w, h;
	popup_rect(win, &x, &y, &w, &h);
	int rows = (int)floor((h - 8) / ROW_H);
	return rows < 1 ? 1 : rows;
}

/* a long list scrolled so that its row i shows */
static void popup_show_row(int64_t win, int i)
{
	int rows = popup_rows(win), n = popup_count(&items[items[win - 1].popup - 1]);
	if (i >= 0 && i < popup_top)
		popup_top = i;
	if (i >= popup_top + rows)
		popup_top = i - rows + 1;
	if (popup_top > n - rows)
		popup_top = n - rows;
	if (popup_top < 0)
		popup_top = 0;
}

static void draw_popup(int64_t win)
{
	Item *p = &items[items[win - 1].popup - 1];
	double x, y, w, h;
	popup_rect(win, &x, &y, &w, &h);
	fill_round(x - 1, y + 1, w + 2, h + 2, RADIUS + 1, C_SHADOW);
	boxed(x, y, w, h, RADIUS, C_BORDER, C_FIELD, 1);
	clip((int)x, (int)y, (int)w, (int)h);
	if (p->kind == K_COLOR) {
		for (int i = 0; offered_colors[i]; i++) {
			double sx = x + 6 + (i % SWATCHES_ACROSS) * (SWATCH + 6), sy = y + 6 + (i / SWATCHES_ACROSS) * (SWATCH + 6);
			if (i == popup_hover || !strcmp(offered_colors[i], p->text))
				outline(sx - 2, sy - 2, SWATCH + 4, SWATCH + 4, 5, i == popup_hover ? C_ACCENT : C_TEXT, 2);
			boxed(sx, sy, SWATCH, SWATCH, 4, C_BORDER, fcolor(color(offered_colors[i])), 1);
		}
	} else if (p->kind == K_MENU) {
		for (int i = 0; i < p->nkids; i++) {
			Item *k = &items[p->kids[i] - 1];
			double ry = y + menu_row_y(p, i);
			if (k->separator) {
				fill_rect(x + 8, ry + 4, w - 16, 1, C_BORDER);
				continue;
			}
			if (i == popup_hover && !k->disabled)
				fill_rect(x + 1, ry, w - 2, ROW_H, C_SELECTION);
			SDL_FColor c = k->disabled ? C_DIM : C_TEXT;
			draw_text(uifont(), UI_SIZE, x + 14, ry + (ROW_H - lh()) / 2, k->text, c);
			if (k->keys_label && *k->keys_label)
				draw_text(uifont(), UI_SIZE, x + w - 14 - tw(k->keys_label), ry + (ROW_H - lh()) / 2, k->keys_label, C_DIM);
		}
	} else {
		int n = popup_count(p);
		for (int i = popup_top; i < n; i++) {
			double ry = y + 4 + (i - popup_top) * ROW_H;
			if (ry > y + h)
				break;
			if (i == popup_hover)
				fill_rect(x + 1, ry, w - 2, ROW_H, C_SELECTION);
			if (p->kind == K_FONT) {
				double size;
				int f = font_named(offered_fonts[i], &size);
				draw_text(f, 15, x + 12, ry + (ROW_H - line_height(f, 15)) / 2, offered_fonts[i], C_TEXT);
				if (!strcmp(offered_fonts[i], p->text))
					draw_check_mark(x + w - 28, ry + (ROW_H - 18) / 2, C_TEXT);
			} else {
				int off = p->kind == K_PAGE && p->page_off && p->page_off[i];
				draw_text(uifont(), UI_SIZE, x + 12, ry + (ROW_H - lh()) / 2, p->opts[i], off ? C_DIM : C_TEXT);
				if (i == p->selected)
					draw_check_mark(x + w - 28, ry + (ROW_H - 18) / 2, C_TEXT);
			}
		}
	}
	unclip();
}

/* where the dialog's card and buttons are */
static void dialog_rects(int64_t win, double *x, double *y, double *w, double *h, Wrapped *lines, double bx[2], double *by,
			 double *bw)
{
	Item *wi = &items[win - 1];
	int ww, wh;
	SDL_GetWindowSize(wi->sw, &ww, &wh);
	*w = ww - 40 < 400 ? ww - 40 : 400;
	*lines = wrap(wi->dialog_text, *w - 48);
	*bw = 90;
	*h = 24 + lines->n * lh() + 24 + FIELD_H + 20 + (wi->dialog == D_PROMPT ? FIELD_H + 12 : 0);
	*x = (ww - *w) / 2;
	*y = (wh - *h) / 2;
	*by = *y + *h - 20 - FIELD_H;
	bx[1] = *x + *w - 24 - *bw;
	bx[0] = two_buttons(wi->dialog) ? bx[1] - 8 - *bw : bx[1];
}

static void draw_dialog(int64_t win)
{
	Item *wi = &items[win - 1];
	int ww, wh;
	SDL_GetWindowSize(wi->sw, &ww, &wh);
	fill_rect(0, 0, ww, wh, (SDL_FColor){ 0, 0, 0, dark ? 0.45f : 0.25f });
	double x, y, w, h, bx[2], by, bw;
	Wrapped lines;
	dialog_rects(win, &x, &y, &w, &h, &lines, bx, &by, &bw);
	fill_round(x - 2, y + 2, w + 4, h + 4, 14, C_SHADOW);
	boxed(x, y, w, h, 12, C_BORDER, C_WINDOW, 1);
	for (int i = 0; i < lines.n; i++)
		draw_text_n(uifont(), UI_SIZE, x + 24, y + 24 + i * lh(), wi->dialog_text + lines.start[i],
			    lines.end[i] - lines.start[i], C_TEXT);
	double field_y = y + 24 + lines.n * lh() + 12;
	unwrap(&lines);
	if (wi->dialog == D_PROMPT) {
		/* the answer's field, the cursor at its end */
		const char *t = wi->dialog_input ? wi->dialog_input : "";
		boxed(x + 24, field_y, w - 48, FIELD_H, RADIUS, C_ACCENT, C_FIELD, 1);
		clip((int)(x + 30), (int)field_y, (int)(w - 60), FIELD_H);
		double over = tw(t) > w - 70 ? tw(t) - (w - 70) : 0;
		draw_text(uifont(), UI_SIZE, x + 34 - over, field_y + (FIELD_H - lh()) / 2, t, C_TEXT);
		fill_rect(x + 34 - over + tw(t) + 1, field_y + 7, 2, FIELD_H - 14, C_TEXT);
		unclip();
	}
	const char *labels[2] = { wi->dialog == D_PROMPT ? "Cancel" : "No", wi->dialog == D_ASK ? "Yes" : "OK" };
	for (int b = two_buttons(wi->dialog) ? 0 : 1; b < 2; b++) {
		int on = (two_buttons(wi->dialog) ? b : 0) == wi->dialog_button;
		boxed(bx[b], by, bw, FIELD_H, RADIUS, on ? C_ACCENT : C_BORDER, on ? C_ACCENT : C_BUTTON, 1);
		draw_text(uifont(), UI_SIZE, bx[b] + (bw - tw(labels[b])) / 2, by + (FIELD_H - lh()) / 2, labels[b],
			  on ? C_ON_ACCENT : C_TEXT);
	}
}

static void draw_menu_bar(int64_t win)
{
	Item *w = &items[win - 1];
	if (!w->nmenus)
		return;
	int ww, wh;
	SDL_GetWindowSize(w->sw, &ww, &wh);
	fill_rect(0, 0, ww, BAR_H, C_BAR);
	fill_rect(0, BAR_H - 1, ww, 1, C_BORDER);
	for (int i = 0; i < w->nmenus; i++) {
		Item *m = &items[w->menus[i] - 1];
		if (w->popup == w->menus[i])
			fill_round(m->bar_x, 3, m->bar_w, BAR_H - 6, 4, C_BUTTON_DOWN);
		draw_text(uifont(), UI_SIZE, m->bar_x + 10, (BAR_H - lh()) / 2, m->text, C_TEXT);
	}
}

static void draw_window(int64_t win)
{
	Item *w = &items[win - 1];
	if (!w->r)
		return;
	renderer = w->r;
	density = w->density;
	layout(win);
	SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
	Item *box = &items[w->box - 1];
	SDL_FColor bg = box->has_paper ? box->paper : C_WINDOW;   /* (set_background on the window: all of it) */
	SDL_SetRenderDrawColorFloat(renderer, bg.r, bg.g, bg.b, w->panel || w->see_through ? bg.a : 1);   /* (a panel, or a window set so, can be see-through) */
	SDL_RenderClear(renderer);
	draw_item(w->box, win);
	for (int i = 0; i < w->nfloats; i++)
		if (!items[w->floats[i] - 1].hidden)
			draw_item(w->floats[i], win);
	draw_menu_bar(win);
	if (w->popup)
		draw_popup(win);
	if (w->dialog == D_FILES)
		files_draw(win);
	else if (w->dialog == D_PRINT)
		print_draw(win);
	else if (w->dialog)
		draw_dialog(win);
	w->dirty = 0;
}

static int64_t top_of(int64_t win)
{
	while (win && items[win - 1].kind == K_WINDOW && items[win - 1].over)
		win = items[win - 1].over;
	return win;
}

static void show(int64_t win)
{
	win = top_of(win);
	draw_window(win);
	if (items[win - 1].r) {
		/* (a frame that waited long to be shown: said, on stderr, as a
		 * window that seems frozen may be waiting on its compositor to
		 * say it can draw again; once a second at most) */
		static Uint64 said_at;
		Uint64 t0 = SDL_GetTicks();
		SDL_RenderPresent(items[win - 1].r);
		Uint64 took = SDL_GetTicks() - t0;
		if (took >= 400 && !scripted() && SDL_GetTicks() - said_at >= 1000) {
			said_at = SDL_GetTicks();
			fprintf(stderr, "cabby gui: a frame waited %llu ms to be shown (window \"%s\"): waiting on the compositor?\n",
				(unsigned long long)took, items[win - 1].title ? items[win - 1].title : "");
		}
	}
}

/* a picture of the whole window, saved as a PNG file */
static int screenshot(int64_t win, const char *path)
{
	Item *w = &items[win - 1];
	if (!w->r)
		return 0;
	int ww, wh;
	SDL_GetWindowSize(w->sw, &ww, &wh);
	renderer = w->r;
	SDL_Texture *t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, ww, wh);
	if (!t)
		return 0;
	SDL_SetRenderTarget(renderer, t);
	float was = w->density;
	w->density = 1;
	SDL_SetRenderScale(renderer, 1, 1);
	draw_window(win);
	SDL_Surface *s = SDL_RenderReadPixels(renderer, NULL);
	SDL_SetRenderTarget(renderer, NULL);
	w->density = was;
	SDL_SetRenderScale(renderer, was, was);
	SDL_DestroyTexture(t);
	int ok = 0;
	if (s) {
		ok = save_png(s, path);
		SDL_DestroySurface(s);
	}
	return ok;
}

/* ------------------------------------------------------------- the mouse and keys */

static void open_popup(int64_t win, int64_t id)
{
	Item *p = &items[id - 1];
	if (popup_count(p) == 0)
		return;
	items[win - 1].popup = id;
	popup_hover = -1;
	popup_top = 0;
	if (p->kind == K_CHOICE || p->kind == K_PAGE)
		popup_hover = p->selected;
	if (popup_hover >= 0)
		popup_show_row(win, popup_hover);
	else if (p->kind == K_FONT)
		for (int i = 0; offered_fonts[i]; i++)
			if (!strcmp(offered_fonts[i], p->text))
				popup_hover = i;
	items[win - 1].dirty = 1;
}

static void close_popup(int64_t win)
{
	int64_t id = items[win - 1].popup;
	items[win - 1].popup = 0;
	items[win - 1].dirty = 1;
	/* (a page's list closed with nothing chosen: the page is told) */
	if (id && items[id - 1].kind == K_PAGE && items[id - 1].page)
		items[id - 1].page->chosen(items[id - 1].page->self, -1);
}

/* the popup's choice i, chosen */
static void choose(int64_t win, int i)
{
	int64_t id = items[win - 1].popup;
	if (id && items[id - 1].kind == K_PAGE) {
		if (i >= 0 && i < items[id - 1].nopts && items[id - 1].page_off && items[id - 1].page_off[i])
			return;   /* (a group's heading: not a choice) */
		items[win - 1].popup = 0;
		items[win - 1].dirty = 1;
		if (items[id - 1].page)
			items[id - 1].page->chosen(items[id - 1].page->self, i);
		return;
	}
	close_popup(win);
	if (i < 0)
		return;
	Item *p = &items[id - 1];
	switch (p->kind) {
	case K_CHOICE: cby_gui_select(id, i); break;
	case K_COLOR: cby_gui_color_set(id, offered_colors[i]); break;
	case K_FONT: cby_gui_font_set(id, offered_fonts[i]); break;
	case K_MENU: {
		Item *k = &items[p->kids[i] - 1];
		if (!k->separator && !k->disabled)
			call(k->on_click, win);
		break;
	}
	}
}

/* the menu whose title is at x on the bar (0: none) */
static int64_t menu_at(int64_t win, double x)
{
	Item *w = &items[win - 1];
	for (int i = 0; i < w->nmenus; i++) {
		Item *m = &items[w->menus[i] - 1];
		if (x >= m->bar_x && x < m->bar_x + m->bar_w)
			return w->menus[i];
	}
	return 0;
}

static void slide_to(Item *it, double mx)
{
	double x0 = it->x + 10, x1 = it->x + it->w - 10, f = (mx - x0) / (x1 - x0);
	if (f < 0)
		f = 0;
	if (f > 1)
		f = 1;
	set_slider(it, it->min + (int)floor(f * (it->max - it->min) + 0.5));
}

static int tab_at(Item *t, double mx)
{
	double x = t->x + 4;
	for (int i = 0; i < t->nopts; i++) {
		double w = tw(t->opts[i]) + 28;
		if (mx >= x && mx < x + w)
			return i;
		x += w;
	}
	return -1;
}

static int clicks = 1;   /* 2: a double click, 3: a triple one */

static void mouse_down(int64_t win, double mx, double my)
{
	Item *w = &items[win - 1];
	focus_visible = 0;
	if (w->dialog == D_FILES) {
		files_click(win, mx, my, clicks);
		w->dirty = 1;
		return;
	}
	if (w->dialog == D_PRINT) {
		print_click(win, mx, my);
		w->dirty = 1;
		return;
	}
	if (w->dialog) {
		double x, y, dw, dh, bx[2], by, bw;
		Wrapped lines;
		dialog_rects(win, &x, &y, &dw, &dh, &lines, bx, &by, &bw);
		unwrap(&lines);
		for (int b = two_buttons(w->dialog) ? 0 : 1; b < 2; b++)
			if (mx >= bx[b] && mx < bx[b] + bw && my >= by && my < by + FIELD_H)
				answer_dialog(win, two_buttons(w->dialog) ? b : 0);
		return;
	}
	if (my < bar_h(win)) {
		int64_t m = menu_at(win, mx);
		if (m && w->popup == m)
			close_popup(win);
		else if (m)
			open_popup(win, m);
		return;
	}
	if (w->popup) {
		choose(win, popup_at(win, mx, my));
		return;
	}
	int64_t id = at_top(win, mx, my);
	/* (a canvas floating over the window, told of a press outside it: a
	 * menu's card put away, wherever the click was, a web page's too) */
	for (int f = 0; f < w->nfloats; f++) {
		int64_t fid = w->floats[f];
		Item *fl = &items[fid - 1];
		if (fid != id && !fl->hidden && fl->away.fn) {
			call(fl->away, win);
			w = &items[win - 1];
		}
	}
	if (!id || !usable(id))
		return;
	if (takes_focus(id))
		set_focus(win, id);
	w = &items[win - 1];
	w->pressed = id;
	w->dragging = 1;
	w->dirty = 1;
	Item *it = &items[id - 1];
	switch (it->kind) {
	case K_CHOICE: case K_COLOR: case K_FONT:
		open_popup(win, id);
		break;
	case K_SLIDER:
		slide_to(it, mx);
		break;
	case K_LIST: {
		int i = (int)floor((my - it->y - 1 + it->scroll) / ROW_H);
		if (i >= 0 && i < it->nopts)
			cby_gui_select(id, i);
		break;
	}
	case K_TABS:
		if (my < it->y + TAB_H)
			show_tab(id, tab_at(it, mx));
		break;
	case K_TABLE:
		if (my < it->y + ROW_H + 1) {
			int cols = it->nopts ? it->nopts : 1, c = (int)floor((mx - it->x - 1) / ((it->w - 2) / (double)cols));
			if (c >= 0 && c < it->nopts)
				sort_table(id, c, it->sort_col == c ? !it->sort_down : 0);
		} else {
			int i = (int)floor((my - it->y - ROW_H - 1 + it->scroll) / ROW_H);
			if (i >= 0 && i < it->nrows)
				select_row(id, it->order[i]);
		}
		break;
	case K_NUMBER: {
		double bx = it->x + it->w - 2 * FIELD_H;
		if (mx >= bx + FIELD_H)
			set_number(it, (long)it->value + 1);
		else if (mx >= bx)
			set_number(it, (long)it->value - 1);
		break;
	}
	case K_ENTRY: case K_TEXT_AREA: {
		int at_ = hit_text(it, mx, my);
		if (clicks == 2)
			select_word_at(it, at_);
		else if (clicks >= 3)
			select_line_at(it, at_);
		else
			it->cursor = it->anchor = at_;
		it->typing_end = -1;
#ifdef __ANDROID__
		/* (the cursor put somewhere else: the keyboard, which was making a
		 * word where it was, starts again, or it changed the word there) */
		fresh_typing(android_input_type(it));
#endif
		break;
	}
	case K_CANVAS:
		it->clicks = clicks;
		canvas_event(id, 0, mx - it->x, my - it->y);
		break;
	case K_VIDEO:
		video_click(it, mx, my);
		break;
	case K_PAGE:
		page_mouse(id, CBY_PAGE_DOWN, mx, my, 1);
		break;
	}
}

static void mouse_up(int64_t win, double mx, double my)
{
	Item *w = &items[win - 1];
	fs.name_drag = 0;
	int64_t id = w->pressed;
	w->dragging = 0;
	w->pressed = 0;
	w->dirty = 1;
	if (!id || !usable(id))
		return;
	Item *it = &items[id - 1];
	int inside = mx >= it->x && my >= it->y && mx < it->x + it->w && my < it->y + it->h;
	if (it->kind == K_PAGE) {
		page_mouse(id, CBY_PAGE_UP, mx, my, 1);
		return;
	}
	if (it->kind == K_CANVAS && it->released.fn) {
		/* (where, in its pixels, inside it or not: a drag ended) */
		it->mouse_x = (int)floor(mx - it->x);
		it->mouse_y = (int)floor(my - it->y);
		call(it->released, win);
		return;
	}
	if (it->kind == K_BUTTON && inside)
		call(it->on_click, win);
	else if (it->kind == K_CHECK && inside)
		cby_gui_check_set(id, !it->checked);
}

static void mouse_move(int64_t win, double mx, double my)
{
	Item *w = &items[win - 1];
	if (w->dialog == D_FILES) {
		files_drag(win, mx);
		w->dirty = 1;
		return;
	}
	if (w->dialog)
		return;
	if (w->popup) {
		/* over another menu's title, with a menu open: that one opens */
		if (items[w->popup - 1].kind == K_MENU && my < bar_h(win)) {
			int64_t m = menu_at(win, mx);
			if (m && m != w->popup)
				open_popup(win, m);
			return;
		}
		int i = popup_at(win, mx, my);
		if (i != popup_hover) {
			popup_hover = i;
			w->dirty = 1;
		}
		return;
	}
	/* a canvas pressed and dragged: told where the mouse is, inside it or
	 * not (out of the window: a drag going to another program) */
	if (w->dragging && w->pressed && items[w->pressed - 1].kind == K_CANVAS && items[w->pressed - 1].moved.fn) {
		Item *it = &items[w->pressed - 1];
		canvas_event(w->pressed, 1, mx - it->x, my - it->y);
		return;
	}
	/* a page pressed and dragged (choosing words in it): it has the mouse
	 * till it's let go */
	if (w->dragging && w->pressed && items[w->pressed - 1].kind == K_PAGE) {
		page_mouse(w->pressed, CBY_PAGE_MOVE, mx, my, 0);
		return;
	}
	int64_t h = at_top(win, mx, my);
	if (h != w->hover) {
		int64_t was = w->hover;
		w->hover = h;
		w->dirty = 1;
		/* (a canvas the mouse has left is told: mouse_x and mouse_y are -1) */
		if (was && items[was - 1].kind == K_CANVAS)
			canvas_hover(was, -1, -1);
		if (was && items[was - 1].kind == K_CANVAS && items[was - 1].moved.fn)
			canvas_event(was, 1, -1, -1);
		if (was && items[was - 1].kind == K_PAGE)
			page_mouse(was, CBY_PAGE_LEAVE, -1, -1, 0);
		if (h && items[h - 1].kind == K_PAGE)
			page_mouse(h, CBY_PAGE_ENTER, mx, my, 0);
	}
	if (h && items[h - 1].kind == K_PAGE)
		page_mouse(h, CBY_PAGE_MOVE, mx, my, 0);
	if (w->dragging && w->pressed) {
		Item *it = &items[w->pressed - 1];
		if (it->kind == K_SLIDER)
			slide_to(it, mx);
		else if (it->kind == K_ENTRY || it->kind == K_TEXT_AREA) {
			it->cursor = hit_text(it, mx, my);
			keep_cursor_in_view(it);
			w->dirty = 1;
		}
	}
	if (h && items[h - 1].kind == K_CANVAS)
		canvas_hover(h, mx - items[h - 1].x, my - items[h - 1].y);
	if (h && items[h - 1].kind == K_CANVAS && items[h - 1].moved.fn)
		canvas_event(h, 1, mx - items[h - 1].x, my - items[h - 1].y);
}

static double wheel_dx;   /* (the wheel's sideways steps, for a page) */

static void wheel(int64_t win, double mx, double my, double dy)
{
	if (items[win - 1].popup && items[items[win - 1].popup - 1].kind != K_MENU) {
		/* (a long list, scrolled) */
		popup_top -= (int)(dy > 0 ? ceil(dy) : floor(dy)) * 3;
		popup_show_row(win, -1);
		items[win - 1].dirty = 1;
		return;
	}
	if (items[win - 1].dialog == D_FILES) {
		files_wheel(dy);
		items[win - 1].dirty = 1;
		return;
	}
	if (items[win - 1].dialog == D_PRINT)
		return;
	if (items[win - 1].dialog)
		return;
	int64_t id = at_top(win, mx, my);
	for (; id; id = items[id - 1].parent) {
		Item *it = &items[id - 1];
		if (it->kind == K_PAGE) {
			if (it->page)
				it->page->scroll(it->page->self, mx - it->x, my - it->y, wheel_dx, dy, mod_bits(SDL_GetModState()));
			return;
		}
		if (it->kind == K_CANVAS && it->wheeled.fn) {
			it->steps = dy;
			it->mouse_x = (int)floor(mx - it->x);
			it->mouse_y = (int)floor(my - it->y);
			call(it->wheeled, it->win);
			return;
		}
		if (it->kind == K_LIST || it->kind == K_TEXT_AREA) {
			scroll_by(it, -dy * 3 * lh());
			return;
		}
		if (it->kind == K_TABLE || (it->kind == K_BOX && it->scrolls)) {
			scroll_item(it, -dy * 3 * lh());
			return;
		}
	}
}

/* the gui library's name for a key: a character as itself, others by name */
static SDL_Scancode key_scancode;   /* (the key being handled: a page needs it) */

static void gui_key_name(SDL_Keycode k, SDL_Keymod mods, char *out, size_t size)
{
	sdl_key_name(k, out, size);
	if (strcmp(out, "space") == 0)
		snprintf(out, size, " ");
	else if (out[0] >= 'a' && out[0] <= 'z' && !out[1] && (mods & SDL_KMOD_SHIFT))
		out[0] = (char)(out[0] - 'a' + 'A');
	else if (out[0] && !out[1] && (mods & SDL_KMOD_SHIFT) && !(mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT))) {
		/* (another character with Shift: what the keyboard's layout makes
		 * of it, as SDL's keys come unshifted. Shift+; was ";", so an
		 * address typed into a canvas came as "smb;//") */
		SDL_Scancode sc = key_scancode != SDL_SCANCODE_UNKNOWN ? key_scancode : SDL_GetScancodeFromKey(k, NULL);
		SDL_Keycode made = SDL_GetKeyFromScancode(sc, SDL_KMOD_SHIFT, false);
		if (!(made & SDLK_SCANCODE_MASK) && made > ' ' && made < 127 && made != (SDL_Keycode)(unsigned char)out[0])
			out[0] = (char)made;
		else {
			/* (a layout that says nothing of Shift, as a screenless one's:
			 * a US (and Australian) keyboard's) */
			static const char plain[] = "1234567890-=[]\\;',./`", shifted[] = "!@#$%^&*()_+{}|:\"<>?~";
			const char *at = strchr(plain, out[0]);
			if (at)
				out[0] = shifted[at - plain];
		}
	}
}

static int takes_text(int64_t id)
{
	int k = id ? items[id - 1].kind : 0;
	return k == K_ENTRY || k == K_TEXT_AREA || k == K_NUMBER || k == K_PAGE;
}

/* whether what has the keys does something with this key (so it isn't
 * the window's own) */
static int uses_key(int64_t id, SDL_Keycode k)
{
	if (!id || !usable(id))
		return 0;
	Item *it = &items[id - 1];
	int activate = k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE;
	int arrows = k == SDLK_UP || k == SDLK_DOWN || k == SDLK_LEFT || k == SDLK_RIGHT;
	int moves = arrows || k == SDLK_HOME || k == SDLK_END || k == SDLK_PAGEUP || k == SDLK_PAGEDOWN;
	switch (it->kind) {
	case K_ENTRY: case K_TEXT_AREA:
		return k != SDLK_ESCAPE && !(k >= SDLK_F1 && k <= SDLK_F12);
	case K_NUMBER:
		return moves || k == SDLK_BACKSPACE || k == SDLK_MINUS || (k >= SDLK_0 && k <= SDLK_9);
	case K_BUTTON: case K_CHECK:
		return activate;
	case K_CHOICE: case K_COLOR: case K_FONT:
		return activate || k == SDLK_DOWN;
	case K_SLIDER: case K_LIST: case K_TABLE:
		return moves;
	case K_TABS:
		return k == SDLK_LEFT || k == SDLK_RIGHT;
	case K_CANVAS:
		return it->keyed.fn != NULL;
	case K_PAGE:
		return 1;   /* (a page takes every key: its own fields, its own shortcuts) */
	}
	return 0;
}

/* a menu's items, up or down from i, past dividing lines */
static int next_menu_row(Item *m, int i, int by)
{
	for (int k = 0; k < m->nkids; k++) {
		i = (i + by + m->nkids) % m->nkids;
		if (!items[m->kids[i] - 1].separator)
			return i;
	}
	return -1;
}

static void popup_key(int64_t win, SDL_Keycode k)
{
	Item *w = &items[win - 1], *p = &items[w->popup - 1];
	int n = popup_count(p), across = p->kind == K_COLOR ? SWATCHES_ACROSS : 1;
	if (k == SDLK_ESCAPE) {
		close_popup(win);
	} else if (p->kind == K_MENU && (k == SDLK_UP || k == SDLK_DOWN)) {
		popup_hover = next_menu_row(p, popup_hover < 0 ? (k == SDLK_DOWN ? -1 : 0) : popup_hover, k == SDLK_DOWN ? 1 : -1);
	} else if (p->kind == K_MENU && (k == SDLK_LEFT || k == SDLK_RIGHT)) {
		for (int i = 0; i < w->nmenus; i++)
			if (w->menus[i] == w->popup) {
				open_popup(win, w->menus[(i + (k == SDLK_RIGHT ? 1 : -1) + w->nmenus) % w->nmenus]);
				break;
			}
	} else if (k == SDLK_UP) {
		popup_hover = popup_hover < 0 ? 0 : popup_hover - across >= 0 ? popup_hover - across : popup_hover;
	} else if (k == SDLK_DOWN) {
		popup_hover = popup_hover < 0 ? 0 : popup_hover + across < n ? popup_hover + across : popup_hover;
	} else if (k == SDLK_LEFT && across > 1) {
		popup_hover = popup_hover > 0 ? popup_hover - 1 : 0;
	} else if (k == SDLK_RIGHT && across > 1) {
		popup_hover = popup_hover < n - 1 ? popup_hover + 1 : n - 1;
	} else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) {
		choose(win, popup_hover);
	}
	if (items[win - 1].popup && across == 1 && p->kind != K_MENU)
		popup_show_row(win, popup_hover);
	items[win - 1].dirty = 1;
}

void cby_gui_window_hide(int64_t win);

static void key_down(int64_t win, SDL_Keycode k, SDL_Keymod mods)
{
	Item *w = &items[win - 1];
	w->dirty = 1;
	if (w->dialog == D_FILES) {
		files_key(win, k, mods);
		return;
	}
	if (w->dialog == D_PRINT) {
		print_key(win, k, mods);
		return;
	}
	if (w->dialog == D_PROMPT) {
		/* its answer typed: Backspace takes a character back, Ctrl+V pastes */
		char *t = w->dialog_input;
		if (k == SDLK_BACKSPACE && t && *t) {
			size_t n = strlen(t);
			while (n > 0 && (t[n - 1] & 0xC0) == 0x80)
				n--;
			t[n > 0 ? n - 1 : 0] = 0;
		} else if (k == SDLK_V && (mods & SDL_KMOD_CTRL)) {
			cby_gui_clipboard_length();
			if (clip_text)
				add_to_answer(w, clip_text);
		} else if (k == SDLK_ESCAPE) {
			answer_dialog(win, 0);
		} else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
			answer_dialog(win, w->dialog_button);
		} else if (k == SDLK_TAB) {
			w->dialog_button = !w->dialog_button;
		}
		return;
	}
	if (w->dialog) {
		if (k == SDLK_ESCAPE)
			answer_dialog(win, 0);
		else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE)
			answer_dialog(win, w->dialog_button);
		else if (two_buttons(w->dialog) && (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_TAB))
			w->dialog_button = !w->dialog_button;
		return;
	}
	if (w->popup) {
		popup_key(win, k);
		return;
	}
	if (k == SDLK_F10 && w->nmenus) {
		open_popup(win, w->menus[0]);
		popup_hover = next_menu_row(&items[w->menus[0] - 1], -1, 1);
		return;
	}
	/* a shortcut: with Ctrl or Alt, an F key, or (when the keys aren't
	 * going to something typed in) a key on its own */
	char name[16];
	sdl_key_name(k, name, sizeof name);
	int fkey = name[0] == 'f' && name[1] >= '1' && name[1] <= '9';
	if (name[0] && ((mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT)) || fkey || !takes_text(w->focus))) {
		char norm[48];
		snprintf(norm, sizeof norm, "%s%s%s%s", (mods & SDL_KMOD_CTRL) ? "ctrl+" : "", (mods & SDL_KMOD_SHIFT) ? "shift+" : "",
			 (mods & SDL_KMOD_ALT) ? "alt+" : "", name);
		if (run_shortcut(win, norm)) {
			KEYS_SAY("  a shortcut: %s", norm);
			return;
		}
	}
	/* (on a phone, a window shown over another: Back, Escape, hides it,
	 * unless it takes keys itself) */
	if (w->under && k == SDLK_ESCAPE && !w->keyed.fn) {
		KEYS_SAY("  Back: hidden, the window under it shown again");
		cby_gui_window_hide(win);
		return;
	}
	if (k == SDLK_TAB && !(mods & SDL_KMOD_CTRL) && !(w->texted.fn && !takes_text(w->focus)) && !(w->keyed.fn && focusables(win) <= 1) &&
	    !page_focused(win)) {
		/* (with nothing else to move to, one canvas alone, a window with
		 * on_key has Tab itself: a photo viewer's own tools) */
		/* (a window taking text itself has Tab too: a terminal's completion) */
		focus_visible = 1;
		move_focus(win, (mods & SDL_KMOD_SHIFT) ? -1 : 1);
		KEYS_SAY("  Tab: to the next item");
		return;
	}
	int64_t id = w->focus;
	if (w->keyed.fn && !uses_key(id, k)) {
		/* a key nothing used: the window's own */
		char kn[16], full[32];
		gui_key_name(k, mods, kn, sizeof kn);
		/* (a window taking text: a key that types a character comes as
		 * text, with Shift and the layout's say, not as a key too) */
		int types = kn[0] && !kn[1] && kn[0] >= ' ' && kn[0] < 127 && !(mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT));
		if (w->texted.fn && types)
			return;
		/* (a phone's keyboard, typing into a canvas: a character comes as
		 * the text it made, not as the key Android guesses for it, which was
		 * often the wrong one: "192.168.1.5" came as "192//;;;//1") */
		if (types && phone_canvas_typing(win))
			return;
		if (kn[0]) {
			/* (Shift with a key by name, as Shift+Enter or Shift+Page Up: said;
			 * with a character it's in the character, "Q") */
			int shifted = (mods & SDL_KMOD_SHIFT) && kn[1];
			snprintf(full, sizeof full, "%s%s%s%s", (mods & SDL_KMOD_CTRL) ? "ctrl+" : "", (mods & SDL_KMOD_ALT) ? "alt+" : "",
				 shifted ? "shift+" : "", kn);
			snprintf(w->key, sizeof w->key, "%s", full);
			KEYS_SAY("  the window's on_key: \"%s\"", full);
			call(w->keyed, win);
			return;
		}
	}
	KEYS_SAY("  to the item with the keys: %lld%s%s", (long long)id, w->keyed.fn ? "" : " (the window has no on_key)",
		 w->keyed.fn && uses_key(id, k) ? " (it uses the key)" : "");
	if (!id || !usable(id))
		return;
	Item *it = &items[id - 1];
	int activate = k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE;
	switch (it->kind) {
	case K_PAGE:
		page_key(id, 1, k, mods);
		break;
	case K_VIDEO:
		if (video_key(it, k))
			dirty(id);
		break;
	case K_BUTTON:
		if (activate) {
			focus_visible = 1;
			call(it->on_click, win);
		}
		break;
	case K_CHECK:
		if (activate)
			cby_gui_check_set(id, !it->checked);
		break;
	case K_CHOICE: case K_COLOR: case K_FONT:
		if (activate || k == SDLK_DOWN)
			open_popup(win, id);
		break;
	case K_SLIDER:
		if (k == SDLK_LEFT || k == SDLK_DOWN) set_slider(it, it->value - 1);
		else if (k == SDLK_RIGHT || k == SDLK_UP) set_slider(it, it->value + 1);
		else if (k == SDLK_PAGEDOWN) set_slider(it, it->value - 10);
		else if (k == SDLK_PAGEUP) set_slider(it, it->value + 10);
		else if (k == SDLK_HOME) set_slider(it, it->min);
		else if (k == SDLK_END) set_slider(it, it->max);
		break;
	case K_NUMBER:
		if (k == SDLK_DOWN) set_number(it, (long)it->value - 1);
		else if (k == SDLK_UP) set_number(it, (long)it->value + 1);
		else if (k == SDLK_PAGEDOWN) set_number(it, (long)it->value - 10);
		else if (k == SDLK_PAGEUP) set_number(it, (long)it->value + 10);
		else if (k == SDLK_HOME) set_number(it, it->min);
		else if (k == SDLK_END) set_number(it, it->max);
		else if (k == SDLK_BACKSPACE) set_number(it, it->value / 10);
		else if (k == SDLK_MINUS) set_number(it, -(long)it->value);
		break;
	case K_TABS:
		if (k == SDLK_LEFT) show_tab(id, it->selected - 1);
		else if (k == SDLK_RIGHT) show_tab(id, it->selected + 1);
		break;
	case K_LIST: {
		int n = it->nopts, s = it->selected;
		if (!n)
			break;
		if (k == SDLK_UP) s = s <= 0 ? 0 : s - 1;
		else if (k == SDLK_DOWN) s = s < 0 ? 0 : s + 1 < n ? s + 1 : s;
		else if (k == SDLK_HOME) s = 0;
		else if (k == SDLK_END) s = n - 1;
		else if (k == SDLK_PAGEUP) s = s - 5 < 0 ? 0 : s - 5;
		else if (k == SDLK_PAGEDOWN) s = s + 5 >= n ? n - 1 : s + 5;
		cby_gui_select(id, s);
		break;
	}
	case K_TABLE: {
		int n = it->nrows, at_ = -1;
		if (!n)
			break;
		for (int i = 0; i < n; i++)
			if (it->order[i] == it->selected)
				at_ = i;
		if (k == SDLK_UP) at_ = at_ <= 0 ? 0 : at_ - 1;
		else if (k == SDLK_DOWN) at_ = at_ < 0 ? 0 : at_ + 1 < n ? at_ + 1 : at_;
		else if (k == SDLK_HOME) at_ = 0;
		else if (k == SDLK_END) at_ = n - 1;
		else if (k == SDLK_PAGEUP) at_ = at_ - 5 < 0 ? 0 : at_ - 5;
		else if (k == SDLK_PAGEDOWN) at_ = at_ + 5 >= n ? n - 1 : at_ + 5;
		else break;
		select_row(id, it->order[at_]);
		break;
	}
	case K_ENTRY: case K_TEXT_AREA:
		edit_key(id, k, mods);
		break;
	case K_CANVAS:
		if (it->keyed.fn) {
			char cname[16];
			gui_key_name(k, mods, cname, sizeof cname);
			/* (a phone's keyboard, typing into it: a character comes as
			 * the text it made (text_typed), not as this key too, which
			 * gave each letter twice: "eexxaammppllee") */
			int types = cname[0] && !cname[1] && cname[0] >= ' ' && cname[0] < 127 && !(mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT));
			if (types && phone_canvas_typing(it->win))
				break;
			if (cname[0])
				canvas_key(id, cname);
		}
		break;
	}
}

/* a phone's keyboard typing into a canvas that has the keys (set_typing):
 * its characters are taken from the text it makes, not from keys */
static int phone_canvas_typing(int64_t win)
{
#ifdef __ANDROID__
	int64_t id = items[win - 1].focus;
	return id && usable(id) && items[id - 1].kind == K_CANVAS && items[id - 1].typing &&
	       (items[id - 1].keyed.fn || items[win - 1].keyed.fn);
#else
	(void)win;
	return 0;
#endif
}

static void canvas_send(int64_t win, const char *one)
{
	Item *w = &items[win - 1];
	int64_t id = w->focus;
	if (id && usable(id) && items[id - 1].keyed.fn)
		canvas_key(id, one);
	else if (w->keyed.fn) {
		snprintf(w->key, sizeof w->key, "%s", one);
		call(w->keyed, win);
	}
}

/* what's been sent of the word, made into Now: the letters after where they
 * part taken back (Backspace), and the rest sent (Now NULL: it's done) */
static void canvas_word(int64_t win, const char *now)
{
	const char *was = canvas_sent ? canvas_sent : "";
	const char *to = now ? now : "";
	size_t same = 0;
	while (was[same] && was[same] == to[same])
		same++;
	while (same > 0 && ((unsigned char)was[same] & 0xC0) == 0x80)
		same--;   /* (a whole letter: not half of one) */
	for (const char *c = was + same; *c; c++)
		if (((unsigned char)*c & 0xC0) != 0x80)
			canvas_send(win, "backspace");
	for (const char *c = to + same; *c;) {
		int n = 1;
		while (c[n] && ((unsigned char)c[n] & 0xC0) == 0x80)
			n++;
		char one[8];
		snprintf(one, sizeof one, "%.*s", n, c);
		c += n;
		canvas_send(win, one);
	}
	free(canvas_sent);
	canvas_sent = now && now[0] ? strdup(now) : NULL;
}

static void text_typed(int64_t win, const char *text)
{
	if (items[win - 1].dialog == D_PRINT) {
		print_text(text);
		items[win - 1].dirty = 1;
		return;
	}
	if (items[win - 1].dialog == D_FILES) {
		files_text(text);
		items[win - 1].dirty = 1;
		return;
	}
	if (items[win - 1].dialog == D_PROMPT) {
		add_to_answer(&items[win - 1], text);
		items[win - 1].dirty = 1;
		return;
	}
	if (items[win - 1].dialog)
		return;
	int64_t id = items[win - 1].focus;
	if (page_focused(win)) {
		page_text(id, text);   /* (what the keys made, or an input method) */
		return;
	}
	if (id && usable(id) && items[id - 1].kind == K_NUMBER) {
		/* digits on the end of the number */
		Item *it = &items[id - 1];
		for (const char *c = text; *c; c++)
			if (*c >= '0' && *c <= '9') {
				long v = (long)it->value * 10 + (it->value < 0 ? -(*c - '0') : *c - '0');
				if (v > it->max || v < it->min)
					v = *c - '0';
				set_number(it, v);
			}
		return;
	}
	composing_done(win);
	Item *w = &items[win - 1];
	if (phone_canvas_typing(win) && !w->texted.fn) {
		/* (a phone's keyboard, typing into a canvas: each character the
		 * text made, as a key by its name, as a computer's keys come; the
		 * word it was making, sent already, made into what it chose) */
		canvas_word(win, text);
		free(canvas_sent);
		canvas_sent = NULL;
		return;
	}
	if (w->texted.fn && !(id && usable(id) && (items[id - 1].kind == K_ENTRY || items[id - 1].kind == K_TEXT_AREA))) {
		free(w->typed);
		w->typed = strdup(text);
		call(w->texted, win);
		return;
	}
	if (id && usable(id) && (items[id - 1].kind == K_ENTRY || items[id - 1].kind == K_TEXT_AREA)) {
		insert_text_as(id, text, 1);
		if (id <= nitems)
			keep_cursor_in_view(&items[id - 1]);
		dirty(id);
	}
}

/* ------------------------------------------------------------- processes
 *
 * Cabby's event loop (in its runtime): while a window is open, what it
 * watches (processes' output) is looked at every few milliseconds, and
 * their handlers called. */

static int (*ev_fds)(int *, int);
static void (*ev_step)(int);
static int (*display_flush)(void *);   /* (Wayland's: what's asked sent before a wait) */
static int (*display_prepare_read)(void *);   /* (Wayland's: -1 while events read already wait on its queue) */
static void (*display_cancel_read)(void *);
static int (*display_read_events)(void *);
static void *display;                  /* Wayland's connection, when the window's on it */

/* Round the wait on the window's connection (rt.c's events wait): about
 * to read it, said first, as Wayland asks of each thread reading one
 * connection. SDL 3.4's cursor thread reads all that comes on it, and
 * handles only its own: the rest was left on the window's queue, the
 * connection with nothing new on it, and the wait slept its whole time (a
 * quarter of a second) with the window's news there. A drag's taker, SDL
 * 3.4's, waits a tenth of a second for the files: it got none. Said to be
 * about to read, the other thread's reading waits for this one's, so
 * what comes wakes the wait; and news already read is seen at once (-1) */
static int display_before_wait(void)
{
	return display_prepare_read(display) != 0;
}

static void display_after_wait(int readable)
{
	if (readable)
		display_read_events(display);
	else
		display_cancel_read(display);
}

static void find_events(void)
{
	static int looked;
	if (looked)
		return;
	looked = 1;
	ev_fds = (int (*)(int *, int))dlsym(RTLD_DEFAULT, "cby_events_fds");
	ev_step = (void (*)(int))dlsym(RTLD_DEFAULT, "cby_events_step");
	if (!ev_fds || !ev_step)
		ev_fds = NULL, ev_step = NULL;
}

/* what the program's files have for it read, before the window's drawn,
 * while there's more and for a few milliseconds at most: a terminal's
 * program printing fast came a few thousand bytes a frame, each frame
 * waiting for the screen (a sixtieth of a second), so a hundred thousand
 * lines took seconds; now a frame shows what's come in its time */
static void read_on(void)
{
	if (!ev_fds || !ev_step)
		return;
	Uint64 until = SDL_GetTicksNS() + 8000000;
	int fds[64];
	struct pollfd p[64];
	while (SDL_GetTicksNS() < until) {
		int n = ev_fds(fds, 64);
		if (n <= 0)
			return;
		for (int i = 0; i < n; i++)
			p[i] = (struct pollfd){ fds[i], POLLIN, 0 };
		if (poll(p, (nfds_t)n, 0) <= 0)
			return;
		ev_step(0);
		if (SDL_HasEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST))
			return;   /* (the person's done something: that first) */
	}
}

static void look_for_display(void)
{
	static int looked;
	if (looked || !SDL_WasInit(SDL_INIT_VIDEO))
		return;
	looked = 1;
	/* On Wayland, the wait for the program's files waits on the window's
	 * connection too, so it ends as soon as there's something for the
	 * window: otherwise it's looked at every 10 milliseconds, a hundred
	 * times a second with nothing happening, which keeps a laptop's
	 * processor from resting */
	void (*also)(int) = (void (*)(int))dlsym(RTLD_DEFAULT, "cby_events_also_wait_on");
	void (*also_with)(int, int (*)(void), void (*)(int)) =
		(void (*)(int, int (*)(void), void (*)(int)))dlsym(RTLD_DEFAULT, "cby_events_also_wait_on_with");
	const char *driver = SDL_GetCurrentVideoDriver();
	if (also && driver && strcmp(driver, "wayland") == 0) {
		display = SDL_GetPointerProperty(SDL_GetGlobalProperties(), SDL_PROP_GLOBAL_VIDEO_WAYLAND_WL_DISPLAY_POINTER, NULL);
		void *lib = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_NOLOAD);
		int (*get_fd)(void *) = lib ? (int (*)(void *))dlsym(lib, "wl_display_get_fd") : NULL;
		*(void **)&display_flush = lib ? dlsym(lib, "wl_display_flush") : NULL;
		*(void **)&display_prepare_read = lib ? dlsym(lib, "wl_display_prepare_read") : NULL;
		*(void **)&display_cancel_read = lib ? dlsym(lib, "wl_display_cancel_read") : NULL;
		*(void **)&display_read_events = lib ? dlsym(lib, "wl_display_read_events") : NULL;
		if (display && get_fd && display_flush) {
			/* (with Wayland's way for two threads to share a connection,
			 * where it's there: SDL 3.4's cursor thread reads it too) */
			if (also_with && display_prepare_read && display_cancel_read && display_read_events)
				also_with(get_fd(display), display_before_wait, display_after_wait);
			else
				also(get_fd(display));
		} else {
			display = NULL;
		}
	}
}

/* how long the wait for the program's files can be: as long as the next
 * timer, on Wayland (the window's connection is waited on too), but short
 * while a key's held (SDL repeats it as it's asked for events) and a
 * quarter of a second at most (SDL's own threads can have news: a screen
 * reader's, a device plugged in); elsewhere, 10 milliseconds */
static Sint32 events_wait(Sint32 wait)
{
	look_for_display();
	if (!display)
		return wait < 0 || wait > 10 ? 10 : wait;
	int n = 0;
	const bool *keys = SDL_GetKeyboardState(&n);
	for (int i = 0; keys && i < n; i++)
		if (keys[i])
			return wait < 0 || wait > 10 ? 10 : wait;
	if (display_flush)
		display_flush(display);
	return wait < 0 || wait > 250 ? 250 : wait;
}

static void settle_processes(void)
{
	find_events();
	int fds[64];
	while (ev_fds && ev_fds(fds, 64) > 0)
		ev_step(50);
}

/* ------------------------------------------------------------- running */


/* While the interactive session waits for typing, the window system is
 * still answered (see rt_idle_hook in the runtime). */
static void keep_in_touch(void)
{
	SDL_PumpEvents();
	SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
}

static void set_idle_hook(void)
{
	void (**hook)(void) = (void (**)(void))dlsym(RTLD_DEFAULT, "rt_idle_hook");
	if (hook)
		*hook = keep_in_touch;
}

static void start_sdl(void)
{
	static int started;
	if (started)
		return;
	if (scripted() || IN_BROWSER) {
		/* (in a browser, drawn the same way, and shown by the page: sdl_browser.h) */
		SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");   /* drawn, but not shown */
		/* and by SDL's own drawing, which needs no graphics library (a Mac
		 * has no OpenGL ES for the offscreen driver to find) and draws the
		 * same on every computer */
		SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
	}
	else if (getenv("WAYLAND_DISPLAY") && !getenv("SDL_VIDEO_DRIVER"))
		/* Wayland's, where there is one: SDL itself chooses X11 (XWayland)
		 * when the compositor hasn't the protocols games want for their
		 * timing (fifo-v1), and a panel (a bar, a launcher: a layer
		 * surface) can only be a Wayland one. Under Cabpatch with XWayland,
		 * cabbar's bar and background came as X windows, tiled. */
		SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11");
#ifdef __ANDROID__
	/* (a phone: one window, the whole screen, turned either way; the
	 * keyboard on the screen comes up for a text box, as SDL's text input
	 * starts; a touch is a click, as SDL makes it) */
	SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait");
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
	SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
#endif
#if defined(__linux__) && !defined(__ANDROID__)
	/* the program's name as its app id (Wayland's, and X11's class), as
	 * window managers' rules match it (`rule cabrider borderless`): said
	 * outright, not left to what SDL's version works out ($SDL_APP_ID
	 * still says another) */
	if (!getenv("SDL_APP_ID")) {
		char exe[4096];
		ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
		if (n > 0) {
			exe[n] = 0;
			const char *name = strrchr(exe, '/');
			SDL_SetHint(SDL_HINT_APP_ID, name ? name + 1 : exe);
		}
	}
#endif
	/* Under Cabpatch, no libdecor: told to draw its own title (Cabpatch's
	 * minimal style tells every window so), SDL's libdecor (its GTK
	 * plugin, as Debian 13 has it) never showed the window at all, the
	 * program running with nothing on the screen. A Cabby program draws its
	 * own look; without libdecor it's a window with no title, as tiled
	 * windows are anyway. Elsewhere (GNOME, which has no titles of its
	 * own) libdecor's title stays. ($SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR still
	 * says.) */
	const char *desktop = getenv("XDG_CURRENT_DESKTOP");
	if (!getenv("SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR") && (getenv("CABPATCH_VERSION") || (desktop && strstr(desktop, "cabpatch"))))
		SDL_SetHint(SDL_HINT_VIDEO_WAYLAND_ALLOW_LIBDECOR, "0");
	SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");   /* text being composed is drawn in the text box */
	/* (the screen may lock, or go off, while a window's open: SDL's own
	 * choice is a game's, kept on, which on Wayland holds every window's
	 * compositor back from idling: a bar open for good, and nothing ever
	 * locked. gui.keep_screen_on asks for it, while a film plays.) */
	SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
	if (!SDL_Init(SDL_INIT_VIDEO)) {
		fprintf(stderr, "gui: can't open a window: %s\n", SDL_GetError());
		ssh_instead("gui", "tui");
		exit(1);
	}
	if (keep_screen_on)
		SDL_DisableScreenSaver();
	ssh_note("gui", "tui");
	started = 1;
	/* (our own pointer, on Wayland, from the start: a press that may begin
	 * a drag out of a window is heard, its serial kept) */
	if (!scripted())
		drag_ready();
	choose_look();
	set_idle_hook();
}

static int64_t window_of(SDL_WindowID id)
{
	for (int64_t i = 1; i <= nitems; i++)
		if (items[i - 1].kind == K_WINDOW && items[i - 1].sw && !items[i - 1].over && SDL_GetWindowID(items[i - 1].sw) == id)
			return i;   /* (on a phone, the one in front: those under it share its window) */
	return 0;
}

/* On a Mac, Cmd does what Ctrl does elsewhere: Cmd+C copies, Cmd+Z undoes,
 * and a "Ctrl+S" shortcut is Cmd+S. (Ctrl itself then does nothing extra.) */
static SDL_Keymod mac_keys(SDL_Keymod m)
{
#if defined(__APPLE__)
	SDL_Keymod out = (SDL_Keymod)(m & ~(SDL_KMOD_CTRL | SDL_KMOD_GUI));
	if (m & SDL_KMOD_GUI)
		out |= SDL_KMOD_CTRL;
	return out;
#else
	return m;
#endif
}

/* Asked to end: by the system (SIGTERM, Ctrl+C in the terminal it was
 * started from, both made a quit event by SDL), or the window system gone
 * (the compositor ended, as at logging out). Every window closes, so the
 * window running returns and the program ends as it would: before, it was
 * passed over, and a bar went on running with nothing to show, after its
 * session had ended, and couldn't be stopped with kill. */
static int quit_asked;

static void quit_all(void)
{
	quit_asked = 1;
	for (int64_t i = 1; i <= nitems; i++)
		if (items[i - 1].kind == K_WINDOW && items[i - 1].open)
			items[i - 1].closing = 1;
}

#include "gui_drag.h"
#include "gui_snap.h"
#include "gui_keys.h"

/* files dragged out of a canvas's window, to another program: Paths, a
 * line each. 1 if the drag began (on Wayland, with the mouse's button
 * held from a press in the window) */
int cby_gui_canvas_drag_out(int64_t id, const char *paths)
{
	item(id, K_CANVAS);
	char *copy = strdup(paths ? paths : "");
	char **list = NULL;
	int n = 0;
	for (char *save = NULL, *p = strtok_r(copy, "\n", &save); p; p = strtok_r(NULL, "\n", &save)) {
		list = realloc(list, sizeof *list * (size_t)(n + 1));
		list[n++] = p;
	}
	int began = drag_out(id, list, n);
	free(list);
	free(copy);
	if (began) {
		/* (the compositor has the pointer now: the press is over, for the window) */
		Item *w = &items[items[id - 1].win - 1];
		w->dragging = 0;
		w->pressed = 0;
	}
	return began;
}

void cby_gui_canvas_on_dragged_out(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->dragged_out = (Handler){ obj, fn }; }
int cby_gui_canvas_dragged_as(int64_t id) { return item(id, K_CANVAS)->drag_action; }

/* ---- a right click, and files dropped from another program */

/* the canvas at a point of a window with a handler of that kind (0: none) */
static int64_t canvas_with(int64_t win, double mx, double my, size_t which)
{
	int64_t id = at_top(win, mx, my);
	for (; id; id = items[id - 1].parent) {
		Item *it = &items[id - 1];
		Handler *h = (Handler *)(void *)((char *)it + which);
		if (it->kind == K_CANVAS && h->fn)
			return id;
	}
	return 0;
}

static void right_click(int64_t win, double mx, double my)
{
	Item *w = &items[win - 1];
	if (w->dialog || w->popup || my < bar_h(win))
		return;
	int64_t id = canvas_with(win, mx, my, offsetof(Item, right_clicked));
	if (!id)
		return;
	Item *it = &items[id - 1];
	it->mouse_x = (int)floor(mx - it->x);
	it->mouse_y = (int)floor(my - it->y);
	w->dirty = 1;
	call(it->right_clicked, it->win);
}

/* the paths being dropped: gathered as they come, handed on at the end */
static char **drop_paths;
static int ndrop_paths;
static int64_t drop_window;   /* the window a drop's on (its end may not say) */
static int64_t drag_canvas;   /* the canvas told files are over it (0: none) */

static void drops_clear(void)
{
	for (int i = 0; i < ndrop_paths; i++)
		free(drop_paths[i]);
	free(drop_paths);
	drop_paths = NULL;
	ndrop_paths = 0;
}

static void drops_add(const char *path)
{
	if (!path)
		return;
	drop_paths = realloc(drop_paths, sizeof *drop_paths * (size_t)(ndrop_paths + 1));
	drop_paths[ndrop_paths++] = strdup(path);
}

/* text dropped: its file:// URIs, a line each, as files (%XX decoded);
 * text that isn't any, left */
static void drops_add_uris(const char *text)
{
	if (!text)
		return;
	char *copy = strdup(text);
	for (char *save = NULL, *line = strtok_r(copy, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save)) {
		if (strncmp(line, "file://", 7) != 0)
			continue;
		const char *p = line + 7;
		p = strchr(p, '/');   /* (past the host, if there is one) */
		if (!p)
			continue;
		char *path = malloc(strlen(p) + 1), *o = path;
		for (; *p; p++) {
			if (*p == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
				char hex[3] = { p[1], p[2], 0 };
				*o++ = (char)strtol(hex, NULL, 16);
				p += 2;
			} else
				*o++ = *p;
		}
		*o = 0;
		drops_add(path);
		free(path);
	}
	free(copy);
}

/* files dragged over a window, at x, y (its own pixels), or dropped there
 * (done): the canvas under them told (on_drag_over as they move, and once
 * with -1, -1 as they leave it; on_drop with the paths) */
static double drop_last_x = -1, drop_last_y = -1;   /* where it was last over */

static void drop_at(int64_t win, double mx, double my, int done)
{
	/* (its end said nowhere in the window, by some SDLs: where it was last) */
	if (done && !canvas_with(win, mx, my, offsetof(Item, dropped_on)) && drop_last_x >= 0) {
		mx = drop_last_x;
		my = drop_last_y;
	}
	if (!done) {
		drop_last_x = mx;
		drop_last_y = my;
	}
	int64_t over = canvas_with(win, mx, my, offsetof(Item, drag_over));
	int64_t onto = canvas_with(win, mx, my, offsetof(Item, dropped_on));
	if (drag_canvas && (drag_canvas != over || done)) {
		Item *was = &items[drag_canvas - 1];
		was->mouse_x = was->mouse_y = -1;
		drag_canvas = 0;
		call(was->drag_over, was->win);
	}
	if (done) {
		if (onto && ndrop_paths) {
			Item *it = &items[onto - 1];
			for (int i = 0; i < it->ndrops; i++)
				free(it->drops[i]);
			free(it->drops);
			it->drops = drop_paths;
			it->ndrops = ndrop_paths;
			drop_paths = NULL;
			ndrop_paths = 0;
			it->mouse_x = (int)floor(mx - it->x);
			it->mouse_y = (int)floor(my - it->y);
			call(it->dropped_on, it->win);
		}
		drops_clear();
		drop_last_x = drop_last_y = -1;
	} else if (over) {
		Item *it = &items[over - 1];
		it->mouse_x = (int)floor(mx - it->x);
		it->mouse_y = (int)floor(my - it->y);
		drag_canvas = over;
		call(it->drag_over, it->win);
	}
	items[win - 1].dirty = 1;
}

void cby_gui_canvas_on_release(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->released = (Handler){ obj, fn }; }
void cby_gui_canvas_on_right_click(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->right_clicked = (Handler){ obj, fn }; }
void cby_gui_canvas_on_drop(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->dropped_on = (Handler){ obj, fn }; }
void cby_gui_canvas_on_drag_over(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->drag_over = (Handler){ obj, fn }; }
long cby_gui_canvas_drop_count(int64_t id) { return item(id, K_CANVAS)->ndrops; }
long cby_gui_canvas_drop_length(int64_t id, long i)
{
	Item *it = item(id, K_CANVAS);
	return i >= 0 && i < it->ndrops ? (long)strlen(it->drops[i]) : 0;
}
char cby_gui_canvas_drop_char(int64_t id, long i, long k)
{
	Item *it = item(id, K_CANVAS);
	return i >= 0 && i < it->ndrops && k >= 0 && k < (long)strlen(it->drops[i]) ? it->drops[i][k] : 0;
}

static int64_t page_pressed_other;   /* the page pressed with the right or middle button */
static SDL_Keymod key_mod;

/* the page at x, y in the window (0: none) */
static int64_t page_at(int64_t win, double x, double y)
{
	Item *w = &items[win - 1];
	if (w->dialog || w->popup || y < bar_h(win))
		return 0;
	int64_t id = at_top(win, x, y);
	return id && items[id - 1].kind == K_PAGE && items[id - 1].page ? id : 0;
}

/* ------------------------------------------------------------- touch
 *
 * A finger on a canvas that has on_pan or on_pinch: drawn across it, it
 * pans (and goes on a little once it's lifted, slowing: a fling); two
 * pinch; held still for half a second, on a canvas with on_hold, it's a
 * long press (and not a tap). A tap is still a click, given as the finger lifts. (Elsewhere,
 * and on a canvas without them, a finger is the mouse, as SDL makes it.) */

static int64_t touch_on;           /* the canvas touched (0: none) */
static int64_t touch_win;
static double touch_x0, touch_y0;  /* where it went down */
static double touch_lx, touch_ly;  /* where it was last */
static int touch_panning, touch_pinched;
static double fling_vx, fling_vy;  /* points a second */
static Uint64 touch_at;            /* when it moved last */
static Uint64 touch_down_at;       /* when it went down */
static int touch_held;             /* held still long enough: a long press, given */
/* (a finger on a list, text area, table or scrolling column longer than
 * it shows: drawn up or down, it scrolls it, and flings; a tap is still a
 * click; on a text area held still first, it's the mouse from then on,
 * choosing words, as a mouse dragged across them does) */
static int touch_scrolls;          /* touch_on is one of those, not a canvas */
static int touch_choosing;         /* held still on a text area: the mouse's now */
#define HOLD_MS 500
static int64_t fling_on;
static int in_fling;               /* (a pan the fling made, not a finger) */
static struct { SDL_FingerID id; double x, y; } fingers[2];
static int nfingers;
static double pinch_last;          /* the fingers' distance, last */

static int touch_takes(int64_t id)
{
	return id && items[id - 1].kind == K_CANVAS && (items[id - 1].panned.fn || items[id - 1].pinched.fn || items[id - 1].hold.fn);
}

static void pan_by(int64_t id, double dx, double dy)
{
	Item *it = &items[id - 1];
	if (!it->panned.fn || (dx == 0 && dy == 0))
		return;
	it->pan_dx = dx;
	it->pan_dy = dy;
	call(it->panned, it->win);
}

/* a finger as the mouse: 1 if it's touch's (and done with) */
static int touch_mouse(int64_t win, SDL_Event *e)
{
	if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.which == SDL_TOUCH_MOUSEID && e->button.button == SDL_BUTTON_LEFT) {
		int64_t id = at_top(win, e->button.x, e->button.y);
		fling_on = 0;
		touch_scrolls = touch_choosing = 0;
		if (!touch_takes(id)) {
			if (items[win - 1].popup || items[win - 1].dialog || !(id = scroll_target(id)))
				return 0;
			touch_scrolls = 1;
		}
		touch_on = id;
		touch_win = win;
		touch_x0 = touch_lx = e->button.x;
		touch_y0 = touch_ly = e->button.y;
		touch_panning = touch_pinched = touch_held = 0;
		fling_vx = fling_vy = 0;
		touch_at = touch_down_at = SDL_GetTicks();
		return 1;
	}
	if (e->type == SDL_EVENT_MOUSE_MOTION && e->motion.which == SDL_TOUCH_MOUSEID && touch_on && touch_choosing)
		return 0;
	if (e->type == SDL_EVENT_MOUSE_MOTION && e->motion.which == SDL_TOUCH_MOUSEID && touch_on) {
		double x = e->motion.x, y = e->motion.y;
		if (touch_pinched || nfingers > 1) {
			touch_lx = x;
			touch_ly = y;
			return 1;
		}
		if (!touch_panning && !touch_held && hypot(x - touch_x0, y - touch_y0) > 10.0)
			touch_panning = 1;
		if (touch_panning) {
			Uint64 now = SDL_GetTicks();
			double dt = (double)(now - touch_at) / 1000.0;
			double dx = x - touch_lx, dy = y - touch_ly;
			if (dt > 0.001) {
				fling_vx = fling_vx * 0.4 + dx / dt * 0.6;
				fling_vy = fling_vy * 0.4 + dy / dt * 0.6;
			}
			touch_at = now;
			touch_lx = x;
			touch_ly = y;
			if (touch_scrolls) {
				scroll_item(&items[touch_on - 1], -dy);
				return 1;
			}
			/* (where the finger is, as the mouse would say) */
			items[touch_on - 1].mouse_x = (int)floor(x - items[touch_on - 1].x);
			items[touch_on - 1].mouse_y = (int)floor(y - items[touch_on - 1].y);
			pan_by(touch_on, dx, dy);
		}
		return 1;
	}
	if (e->type == SDL_EVENT_MOUSE_BUTTON_UP && e->button.which == SDL_TOUCH_MOUSEID && e->button.button == SDL_BUTTON_LEFT && touch_on) {
		int64_t id = touch_on;
		touch_on = 0;
		if (touch_choosing) {
			touch_choosing = 0;
			return 0;              /* (the mouse's: let go where it is) */
		}
		if (touch_scrolls && !touch_panning)
			touch_held = 0;        /* (held, then lifted, on a list: still a tap) */
		if (touch_panning) {
			/* (lifted while moving: it goes on, slowing; held still first: not) */
			if (SDL_GetTicks() - touch_at < 80 && hypot(fling_vx, fling_vy) > 150.0) {
				fling_on = id;
				touch_at = SDL_GetTicks();
			}
		} else if (!touch_pinched && !touch_held) {
			mouse_down(win, touch_x0, touch_y0);
			mouse_up(win, touch_x0, touch_y0);
		}
		return 1;
	}
	return 0;
}

/* two fingers: a pinch, on a canvas with on_pinch */
static void touch_finger(SDL_Event *e)
{
	double x = e->tfinger.x, y = e->tfinger.y;
#ifndef __ANDROID__
	/* (made points: a phone's were made them as they came) */
	SDL_Window *sw = SDL_GetWindowFromEvent(e);
	int ww = 0, wh = 0;
	if (sw)
		SDL_GetWindowSize(sw, &ww, &wh);
	x *= ww;
	y *= wh;
#endif
	if (e->type == SDL_EVENT_FINGER_DOWN) {
		if (nfingers < 2) {
			fingers[nfingers].id = e->tfinger.fingerID;
			fingers[nfingers].x = x;
			fingers[nfingers].y = y;
			nfingers++;
		}
		if (nfingers == 2) {
			pinch_last = hypot(fingers[0].x - fingers[1].x, fingers[0].y - fingers[1].y);
			fling_on = 0;
		}
		return;
	}
	int k = -1;
	for (int i = 0; i < nfingers; i++)
		if (fingers[i].id == e->tfinger.fingerID)
			k = i;
	if (k < 0)
		return;
	if (e->type == SDL_EVENT_FINGER_UP || e->type == SDL_EVENT_FINGER_CANCELED) {
		fingers[k] = fingers[--nfingers];
		return;
	}
	fingers[k].x = x;
	fingers[k].y = y;
	if (nfingers < 2 || !touch_on || !items[touch_on - 1].pinched.fn)
		return;
	double d = hypot(fingers[0].x - fingers[1].x, fingers[0].y - fingers[1].y);
	if (pinch_last < 1.0 || d < 1.0) {
		pinch_last = d;
		return;
	}
	double scale = d / pinch_last;
	if (fabs(scale - 1.0) < 0.01)
		return;
	pinch_last = d;
	touch_pinched = 1;
	touch_panning = 0;
	Item *it = &items[touch_on - 1];
	it->pinch_scale = scale;
	it->pinch_x = (fingers[0].x + fingers[1].x) / 2.0 - it->x;
	it->pinch_y = (fingers[0].y + fingers[1].y) / 2.0 - it->y;
	call(it->pinched, it->win);
}

/* a fling going on, or a finger that may be held long enough: 1 while
 * there is (to be looked at again soon) */
static int touch_tick(void)
{
	/* (held still on a text area: put down there, as the mouse is, so the
	 * finger chooses words as it's drawn on) */
	if (touch_on && touch_scrolls && !touch_panning && !touch_choosing && nfingers <= 1 &&
	    touch_on <= nitems && items[touch_on - 1].kind == K_TEXT_AREA) {
		if (SDL_GetTicks() - touch_down_at < HOLD_MS)
			return 1;
		touch_choosing = touch_held = 1;
		mouse_down(touch_win, touch_x0, touch_y0);
		return 0;
	}
	if (touch_on && !touch_scrolls && !touch_panning && !touch_pinched && !touch_held && nfingers <= 1 &&
	    touch_on <= nitems && items[touch_on - 1].hold.fn) {
		if (SDL_GetTicks() - touch_down_at < HOLD_MS)
			return 1;
		Item *it = &items[touch_on - 1];
		touch_held = 1;
		it->mouse_x = (int)floor(touch_x0 - it->x);
		it->mouse_y = (int)floor(touch_y0 - it->y);
		items[it->win - 1].dirty = 1;
		call(it->hold, it->win);
	}
	if (!fling_on)
		return 0;
	if (fling_on > nitems || items[fling_on - 1].hidden) {
		fling_on = 0;
		return 0;
	}
	Uint64 now = SDL_GetTicks();
	double dt = (double)(now - touch_at) / 1000.0;
	if (dt < 0.008)
		return 1;
	touch_at = now;
	double slow = exp(-dt / 0.33);
	in_fling = 1;
	if (items[fling_on - 1].kind == K_CANVAS)
		pan_by(fling_on, fling_vx * dt, fling_vy * dt);
	else
		scroll_item(&items[fling_on - 1], -fling_vy * dt);
	in_fling = 0;
	fling_vx *= slow;
	fling_vy *= slow;
	if (hypot(fling_vx, fling_vy) < 20.0)
		fling_on = 0;
	return fling_on != 0;
}

void cby_gui_canvas_on_pan(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->panned = (Handler){ obj, fn }; }
void cby_gui_canvas_on_pinch(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->pinched = (Handler){ obj, fn }; }
void cby_gui_canvas_on_hold(int64_t id, void *obj, void *fn) { item(id, K_CANVAS)->hold = (Handler){ obj, fn }; }
double cby_gui_canvas_pan_dx(int64_t id) { return item(id, K_CANVAS)->pan_dx; }
/* whether this pan is the fling's, the finger lifted; and how fast it's
 * going (points a second); the fling stopped, for a canvas that settles
 * by itself (a page snapped into place) */
int cby_gui_canvas_flinging(int64_t id) { item(id, K_CANVAS); return in_fling && fling_on == id; }
double cby_gui_canvas_pan_speed(int64_t id, int y) { item(id, K_CANVAS); return y ? fling_vy : fling_vx; }
void cby_gui_canvas_stop_fling(int64_t id) { item(id, K_CANVAS); if (fling_on == id) fling_on = 0; }
double cby_gui_canvas_pan_dy(int64_t id) { return item(id, K_CANVAS)->pan_dy; }
double cby_gui_canvas_pinch_scale(int64_t id) { return item(id, K_CANVAS)->pinch_scale; }
double cby_gui_canvas_pinch_x(int64_t id) { return item(id, K_CANVAS)->pinch_x; }
double cby_gui_canvas_pinch_y(int64_t id) { return item(id, K_CANVAS)->pinch_y; }

static void handle(SDL_Event *e)
{
#ifdef __ANDROID__
	{
		/* (a touch's place, in pixels, made one in points) */
		SDL_Window *sw = SDL_GetWindowFromEvent(e);
		SDL_Renderer *r = sw ? SDL_GetRenderer(sw) : NULL;
		if (r)
			SDL_ConvertEventToRenderCoordinates(r, e);
		if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_FINGER_DOWN)
			phone_touched_at = SDL_GetTicks();
		if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN)
			phone_touched_x = e->button.x, phone_touched_y = e->button.y;
		/* (a canvas being typed into, touched: the caret may be put
		 * elsewhere in its box, so the keyboard starts again on nothing,
		 * not adding to the word it thinks it's beside, which it isn't:
		 * that garbled what was typed next) */
		if (sw && e->type == SDL_EVENT_MOUSE_BUTTON_DOWN)
			for (int i = 0; i < nitems; i++)
				if (items[i].kind == K_WINDOW && items[i].sw == sw) {
					int64_t f = items[i].focus;
					if (f >= 1 && f <= nitems && items[f - 1].kind == K_CANVAS && items[f - 1].typing)
						fresh_typing(android_input_type(&items[f - 1]));
					break;
				}
		/* (the screen's size changed, as the keyboard comes and goes: drawn
		 * again over the whole of it, and again a moment later, once
		 * Android's surface has its new size; drawn once, at the change,
		 * it was drawn with the old height, a third of the screen too low) */
		if (r && e->type == SDL_EVENT_WINDOW_RESIZED) {
			SDL_SetRenderViewport(r, NULL);
			SDL_AddTimer(150, phone_redraw, (void *)(uintptr_t)e->window.windowID);
			SDL_AddTimer(500, phone_redraw, (void *)(uintptr_t)e->window.windowID);
		}
		/* (the phone's Back: Escape, which closes a menu, a dialog) */
		if ((e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) && e->key.key == SDLK_AC_BACK) {
			e->key.key = SDLK_ESCAPE;
			e->key.scancode = SDL_SCANCODE_ESCAPE;
		}
	}
#endif
	if (e->type == SDL_EVENT_QUIT) {
		quit_all();
		return;
	}
	if (answer_event && e->type == answer_event) {
		file_answered();
		return;
	}
	if (e->type == SDL_EVENT_SYSTEM_THEME_CHANGED) {   /* the desktop went dark, or light */
		choose_look();
		for (int64_t i = 1; i <= nitems; i++)
			if (items[i - 1].kind == K_WINDOW)
				items[i - 1].dirty = 1;
		return;
	}
	/* (Caps Lock pressed: drawn again, for a password's sign) */
	if ((e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) && e->key.key == SDLK_CAPSLOCK)
		for (int64_t i = 1; i <= nitems; i++)
			if (items[i - 1].kind == K_WINDOW)
				items[i - 1].dirty = 1;
	/* (gone before key_was_pressed_again: whether it's a key's own repeating) */
	int fresh_press = 0;
	if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP)
		fresh_press = key_seen(e);
	if (e->type == SDL_EVENT_FINGER_DOWN || e->type == SDL_EVENT_FINGER_MOTION || e->type == SDL_EVENT_FINGER_UP || e->type == SDL_EVENT_FINGER_CANCELED) {
		touch_finger(e);
		return;
	}
	int64_t win = 0;
	switch (e->type) {
	case SDL_EVENT_WINDOW_CLOSE_REQUESTED: case SDL_EVENT_WINDOW_RESIZED: case SDL_EVENT_WINDOW_EXPOSED:
	case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
	case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: case SDL_EVENT_WINDOW_MOUSE_LEAVE:
	case SDL_EVENT_WINDOW_FOCUS_GAINED: case SDL_EVENT_WINDOW_FOCUS_LOST:
		win = window_of(e->window.windowID);
		break;
	case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
		win = window_of(e->key.windowID);
		break;
	case SDL_EVENT_TEXT_INPUT:
		win = window_of(e->text.windowID);
		break;
	case SDL_EVENT_TEXT_EDITING:
		win = window_of(e->edit.windowID);
		break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
		win = window_of(e->button.windowID);
		break;
	case SDL_EVENT_MOUSE_MOTION:
		win = window_of(e->motion.windowID);
		break;
	case SDL_EVENT_MOUSE_WHEEL:
		win = window_of(e->wheel.windowID);
		break;
	case SDL_EVENT_DROP_BEGIN: case SDL_EVENT_DROP_FILE: case SDL_EVENT_DROP_TEXT:
	case SDL_EVENT_DROP_COMPLETE: case SDL_EVENT_DROP_POSITION:
		/* (a drop's end may come without its window, from a newer SDL: the
		 * one it began on, then) */
		win = window_of(e->drop.windowID);
		DROPS_SAY("%s, SDL window %u (ours %lld), at %.0f, %.0f: %s",
			  e->type == SDL_EVENT_DROP_BEGIN ? "begin" : e->type == SDL_EVENT_DROP_FILE ? "file" :
			  e->type == SDL_EVENT_DROP_TEXT ? "text" : e->type == SDL_EVENT_DROP_COMPLETE ? "complete" : "position",
			  (unsigned)e->drop.windowID, (long long)win, e->drop.x, e->drop.y, e->drop.data ? e->drop.data : "-");
		if (win)
			drop_window = win;
		else
			win = drop_window;
		break;
	}
	if (debug_keys() && (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP))
		KEYS_SAY("%s %s%s, for SDL window %u: ours %lld (%s)%s", SDL_GetKeyName(e->key.key),
			 e->type == SDL_EVENT_KEY_DOWN ? "down" : "up", e->key.repeat ? " (repeat)" : "",
			 (unsigned)e->key.windowID, (long long)win, win ? items[win - 1].title ? items[win - 1].title : "?" : "none",
			 win && !items[win - 1].open ? ", not open: passed over" : "");
	if (debug_keys() && (e->type == SDL_EVENT_WINDOW_FOCUS_GAINED || e->type == SDL_EVENT_WINDOW_FOCUS_LOST))
		KEYS_SAY("window %lld (%s) %s the keys", (long long)win, win && items[win - 1].title ? items[win - 1].title : "?",
			 e->type == SDL_EVENT_WINDOW_FOCUS_GAINED ? "has" : "lost");
	if (!win || !items[win - 1].open)
		return;
	if (touch_mouse(win, e))
		return;
	Item *w = &items[win - 1];
	switch (e->type) {
	case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
		w->closing = 1;
		if (!w->under)
			SDL_HideWindow(w->sw);
		break;
	case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
		w->density = SDL_GetWindowPixelDensity(w->sw);
		SDL_SetRenderScale(w->r, w->density, w->density);
		w->dirty = 1;
		break;
	case SDL_EVENT_WINDOW_RESIZED: case SDL_EVENT_WINDOW_EXPOSED: case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
		w->dirty = 1;
		break;
	case SDL_EVENT_WINDOW_MOUSE_LEAVE: {
		int64_t was = w->hover;
		w->hover = 0;
		w->dirty = 1;
		if (was && items[was - 1].kind == K_CANVAS)
			canvas_hover(was, -1, -1);
		if (was && items[was - 1].kind == K_CANVAS && items[was - 1].moved.fn)
			canvas_event(was, 1, -1, -1);
		break;
	}
	case SDL_EVENT_KEY_UP:
		for (int i = 0; i < w->nheld; i++)
			if (w->held[i] == e->key.key)
				w->held[i--] = w->held[--w->nheld];
		if (page_focused(win)) {
			key_scancode = e->key.scancode;
			page_key(w->focus, 0, e->key.key, e->key.mod);
		}
		break;
	case SDL_EVENT_WINDOW_FOCUS_GAINED: case SDL_EVENT_WINDOW_FOCUS_LOST:
		w->has_keys = e->type == SDL_EVENT_WINDOW_FOCUS_GAINED;
		w->nheld = 0;
		w->dirty = 1;
		if (w->focus_h.fn)
			call(w->focus_h, win);
		break;
	case SDL_EVENT_KEY_DOWN:
		if (composing && composing[0] && composing_win == win) {
			KEYS_SAY("  the input method's (composing)");
			break;   /* (the keys are the input method's while it's composing) */
		}
		if (e->key.repeat) {
			/* A key repeated that wasn't pressed here is passed over. On
			 * Wayland, SDL repeats keys itself, and a key pressed in a panel
			 * that then closed (Escape, in a launcher) is never let go of
			 * as far as SDL knows: the panel's gone when it's released, so
			 * the release goes elsewhere. It went on repeating into the next
			 * panel shown, which closed as soon as nothing changed the key
			 * (Super, held, made it Super+Escape). */
			/* But SDL calls a key "repeated" whenever it thinks it's still
			 * down, and a key that closed a panel stays down as far as SDL
			 * knows: pressed again, after a while, in the panel shown again
			 * (Escape, to close the launcher a second time), it was passed
			 * over, and only the press after worked. A key's own repeating
			 * comes in a stream, quickly; a "repeat" long after the key was
			 * last heard of is a key pressed again. */
			int known = 0;
			for (int i = 0; i < w->nheld; i++)
				known |= w->held[i] == e->key.key;
			if (!known && !fresh_press) {
				KEYS_SAY("  a repeat of a key not pressed here: passed over");
				break;
			}
			if (!known && w->nheld < 8)
				w->held[w->nheld++] = e->key.key;
		} else if (w->nheld < 8) {
			w->held[w->nheld++] = e->key.key;
		}
		key_scancode = e->key.scancode;
		key_mod = e->key.mod;
		key_down(win, e->key.key, mac_keys(e->key.mod));
		break;
	case SDL_EVENT_TEXT_INPUT:
		text_typed(win, e->text.text);
		break;
	case SDL_EVENT_TEXT_EDITING:
		if (phone_canvas_typing(win) && !items[win - 1].texted.fn) {
			/* (into a canvas: sent as it's made, its letters showing at once) */
			canvas_word(win, e->edit.text);
			break;
		}
		composing_now(win, e->edit.text, e->edit.start);
		break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
		if (e->button.button == SDL_BUTTON_LEFT) {
			clicks = e->button.clicks;
			mouse_down(win, e->button.x, e->button.y);
			clicks = 1;
		} else if (page_at(win, e->button.x, e->button.y)) {
			page_pressed_other = page_at(win, e->button.x, e->button.y);
			page_mouse(page_pressed_other, CBY_PAGE_DOWN, e->button.x, e->button.y, e->button.button == SDL_BUTTON_RIGHT ? 3 : 2);
		} else if (e->button.button == SDL_BUTTON_RIGHT)
			right_click(win, e->button.x, e->button.y);
		break;
	case SDL_EVENT_DROP_BEGIN:
		drops_clear();
		break;
	case SDL_EVENT_DROP_FILE:
		drops_add(e->drop.data);
		drop_at(win, e->drop.x, e->drop.y, 0);
		break;
	case SDL_EVENT_DROP_TEXT:
		/* (files offered as text, a file:// URI a line, as some programs
		 * and SDLs give them: files too) */
		drops_add_uris(e->drop.data);
		drop_at(win, e->drop.x, e->drop.y, 0);
		break;
	case SDL_EVENT_DROP_POSITION:
		drop_at(win, e->drop.x, e->drop.y, 0);
		break;
	case SDL_EVENT_DROP_COMPLETE:
		drop_at(win, e->drop.x, e->drop.y, 1);
		break;
	case SDL_EVENT_MOUSE_BUTTON_UP:
		if (e->button.button == SDL_BUTTON_LEFT)
			mouse_up(win, e->button.x, e->button.y);
		else if (page_pressed_other && page_pressed_other <= nitems && items[page_pressed_other - 1].win == win) {
			/* (let go where it was pressed, whatever's open over it now: the
			 * page's right-click menu) */
			page_mouse(page_pressed_other, CBY_PAGE_UP, e->button.x, e->button.y, e->button.button == SDL_BUTTON_RIGHT ? 3 : 2);
			page_pressed_other = 0;
		}
		break;
	case SDL_EVENT_MOUSE_MOTION:
		mouse_move(win, e->motion.x, e->motion.y);
		break;
	case SDL_EVENT_MOUSE_WHEEL:
		wheel_dx = e->wheel.x;
		wheel(win, e->wheel.mouse_x, e->wheel.mouse_y, e->wheel.y);
		break;
	}
}

/* draws every open window that has changed */
static void a11y_tick(void);
static void a11y_start(void);

static void show_changed(void)
{
	a11y_tick();
	drag_tick();
	for (int64_t i = 1; i <= nitems; i++)
		if (items[i - 1].kind == K_WINDOW && items[i - 1].open && items[i - 1].dirty && !items[i - 1].closing && !items[i - 1].over)
			show(i);
}

static void run_script(int64_t win);
static char *script_left;
static char *script_all;      /* (kept, so it's freed with the program, not lost) */
static int script_loaded;

/* the room a panel keeps for itself when it's told nothing: its height
 * along a top or bottom edge (stretched along it, or not), its width along
 * a left or right one; none in a corner, the middle, or over everything */
static int auto_room(int edges, int w, int h)
{
	int tb = edges & (EDGE_TOP | EDGE_BOTTOM), lr = edges & (EDGE_LEFT | EDGE_RIGHT);
	int one_tb = tb == EDGE_TOP || tb == EDGE_BOTTOM, one_lr = lr == EDGE_LEFT || lr == EDGE_RIGHT;
	if (one_tb && (lr == 0 || lr == (EDGE_LEFT | EDGE_RIGHT)))
		return h;
	if (one_lr && (tb == 0 || tb == (EDGE_TOP | EDGE_BOTTOM)))
		return w;
	return 0;
}

/* a panel's window: one SDL makes with no role, for us to give one, and
 * made for OpenGL as its renderer will want it (OpenGL ES 2, else OpenGL
 * 2.1): otherwise SDL makes the window again for the renderer, and the
 * new one is an ordinary window, not ours to make a panel */
static SDL_Window *panel_window(Item *w, int es, SDL_Renderer **r)
{
	SDL_GL_ResetAttributes();
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, es ? SDL_GL_CONTEXT_PROFILE_ES : 0);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, es ? 0 : 1);
	SDL_PropertiesID props = SDL_CreateProperties();
	SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_WAYLAND_SURFACE_ROLE_CUSTOM_BOOLEAN, true);
	SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, true);
	SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_TRANSPARENT_BOOLEAN, true);
	SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_OPENGL_BOOLEAN, true);
	SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, w->title);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, w->sized && w->width > 0 ? w->width : 1);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, w->sized && w->height > 0 ? w->height : 1);
	SDL_Window *sw = SDL_CreateWindowWithProperties(props);
	SDL_DestroyProperties(props);
	*r = sw ? SDL_CreateRenderer(sw, es ? "opengles2" : "opengl") : NULL;
	SDL_GL_ResetAttributes();
	if (sw && !*r) {
		SDL_DestroyWindow(sw);
		sw = NULL;
	}
	return sw;
}

/* a panel as a layer surface, on Wayland (nothing done: it can't be) */
static void open_layer(int64_t win)
{
	if (scripted() || IN_BROWSER)
		return;
	int shell = layer_shell();
	Item *w = &items[win - 1];
	if (w->layer == LAYER_LOCK && !lock_manager_here()) {
		fprintf(stderr, "gui: the screen can't be locked here (no Wayland compositor with ext-session-lock)\n");
		w->lock_refused = 1;
		return;
	}
	if (!shell && w->layer != LAYER_LOCK)
		return;
	SDL_Renderer *r = NULL;
	SDL_Window *sw = panel_window(w, 1, &r);
	if (!sw)
		sw = panel_window(w, 0, &r);
	if (!sw) {
		fprintf(stderr, "gui: a panel needs OpenGL, and there's none (%s): it's a window instead\n", SDL_GetError());
		return;
	}
	renderer = r;
	density = 1;
	int nw, nh;
	natural(w->box, &nw, &nh);   /* (how big it would be: what it's asked to be, unless set) */
	int pw = w->sized ? w->width : nw, ph = w->sized ? w->height : nh;
	int room = w->room == ROOM_AUTO ? auto_room(w->edges, pw, ph) : w->room;
	if (!layer_start(&w->ls, sw, w->title, w->screen, w->layer, w->edges, pw, ph, w->pmargin, room, w->pkeys)) {
		SDL_DestroyRenderer(r);
		SDL_DestroyWindow(sw);
		if (w->layer == LAYER_LOCK) {
			/* (a lock screen that can't lock isn't shown as a window: it
			 * would look locked and not be) */
			fprintf(stderr, "gui: the screen can't be locked here (another program has locked it, or the compositor has no ext-session-lock)\n");
			w->lock_refused = 1;
		}
		return;
	}
	w->sw = sw;
	w->r = r;
	w->is_layer = 1;
	PICTURES_SAY("'%s' opened as a panel: renderer %p (%s)", w->title ? w->title : "(untitled)", (void *)r, SDL_GetRendererName(r));
	SDL_SetWindowSize(sw, w->ls.width ? (int)w->ls.width : pw, w->ls.height ? (int)w->ls.height : ph);
	/* (now, before anything's drawn: a lock surface's first picture must be
	 * the size it was told, exactly) */
	SDL_SyncWindow(sw);
	w->ls.resized = 0;
}

/* a panel that isn't a layer surface: a window without a frame, as big as
 * it's asked to be and placed at its edges of the screen */
static void place_panel(int64_t win, int nw, int nh)
{
	Item *w = &items[win - 1];
	SDL_Rect b = { 0, 0, 1280, 720 };
	SDL_DisplayID d = SDL_GetPrimaryDisplay();
	int n = 0;
	SDL_DisplayID *all = SDL_GetDisplays(&n);
	for (int i = 0; all && i < n; i++)
		if (w->screen && *w->screen && SDL_GetDisplayName(all[i]) && strcmp(SDL_GetDisplayName(all[i]), w->screen) == 0)
			d = all[i];
	SDL_free(all);
	if (d)
		SDL_GetDisplayBounds(d, &b);
	const int *m = w->pmargin;   /* top, right, bottom, left */
	int pw = w->sized ? w->width : nw, ph = w->sized ? w->height : nh;
	if ((w->edges & EDGE_LEFT) && (w->edges & EDGE_RIGHT))
		pw = b.w - m[3] - m[1];
	if ((w->edges & EDGE_TOP) && (w->edges & EDGE_BOTTOM))
		ph = b.h - m[0] - m[2];
	int x = w->edges & EDGE_LEFT ? b.x + m[3] : w->edges & EDGE_RIGHT ? b.x + b.w - pw - m[1] : b.x + (b.w - pw) / 2;
	int y = w->edges & EDGE_TOP ? b.y + m[0] : w->edges & EDGE_BOTTOM ? b.y + b.h - ph - m[2] : b.y + (b.h - ph) / 2;
	SDL_SetWindowSize(w->sw, pw < 1 ? 1 : pw, ph < 1 ? 1 : ph);
	SDL_SetWindowPosition(w->sw, x, y);
}

/* a window's SDL window made, sized, shown and drawn */
static void open_window(int64_t win)
{
	start_sdl();
	Item *w = &items[win - 1];
	if (!w->sw && w->panel)
		open_layer(win);
	w = &items[win - 1];
	if (w->lock_refused) {
		w->lock_refused = 0;
		return;
	}
	/* On a phone there's one window: another's shown over the one in
	 * front, filling it, until it's hidden (Back hides it) */
	int64_t front = 0;
	if (!w->sw && !w->panel && cby_gui_one_window())
		for (int64_t i = 1; i <= nitems; i++)
			if (i != win && items[i - 1].kind == K_WINDOW && items[i - 1].open && items[i - 1].sw &&
			    !items[i - 1].over && !items[i - 1].panel && !items[i - 1].closing)
				front = i;
	if (front) {
		Item *f = &items[front - 1];
		w->sw = f->sw;
		w->r = f->r;
		w->density = f->density;
		w->under = front;
		f->over = win;
		f->has_keys = 0;
		w->has_keys = 1;
	} else if (!w->sw) {
		SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN;
		/* (a background that can be seen through: the window's made so) */
		Item *b = &items[w->box - 1];
		w->see_through = b->has_paper && b->paper.a < 1;
		if (w->see_through)
			flags |= SDL_WINDOW_TRANSPARENT;
		if (w->panel)
			flags = SDL_WINDOW_BORDERLESS | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN | SDL_WINDOW_TRANSPARENT |
				(w->layer >= LAYER_TOP ? SDL_WINDOW_ALWAYS_ON_TOP : 0);
		if (!make_window(w->title, w->width, w->height, flags, scripted() || IN_BROWSER, &w->sw, &w->r)) {
			fprintf(stderr, "gui: can't open a window: %s\n", SDL_GetError());
			ssh_instead("gui", "tui");
			exit(1);
		}
		w = &items[win - 1];
		PICTURES_SAY("'%s' opened: renderer %p (%s)", w->title ? w->title : "(untitled)", (void *)w->r, SDL_GetRendererName(w->r));
		w->density = SDL_GetWindowPixelDensity(w->sw);
		if (w->density <= 0)
			w->density = 1;
		SDL_SetRenderScale(w->r, w->density, w->density);
		if (!scripted())
			SDL_SetRenderVSync(w->r, 1);   /* (not for a test's: SDL would wait a 60th of a second a frame) */
	} else if (w->is_layer) {
		w->density = SDL_GetWindowPixelDensity(w->sw);
		if (w->density <= 0)
			w->density = 1;
		SDL_SetRenderScale(w->r, w->density, w->density);
	}
	/* big enough for what's in it */
	renderer = w->r;
	density = w->density;
	int nw, nh, m = margin_of(win);
	natural(w->box, &nw, &nh);
	nw += 2 * m;
	nh += 2 * m + bar_h(win);
	if (w->panel) {
		if (!w->is_layer)
			place_panel(win, nw, nh);
	} else if (w->under) {
		/* (the window's the one under it: its size, as it is) */
	} else {
		SDL_SetWindowMinimumSize(w->sw, nw, nh);
		SDL_SetWindowSize(w->sw, w->width > nw ? w->width : nw, w->height > nh ? w->height : nh);
	}
	w->open = 1;
	w->closing = 0;
	w->dirty = 1;
	w->nheld = 0;
	/* (a window shown again: its timers start again from now, as they've waited) */
	if (w->was_hidden) {
		Uint64 now = SDL_GetTicks();
		for (int i = 0; i < w->ntimers; i++)
			if (w->timers[i].alive && w->timers[i].every)
				w->timers[i].next = now + w->timers[i].every;
		w->was_hidden = 0;
	}
	if (!w->under) {
		SDL_ShowWindow(w->sw);
#ifdef __APPLE__
		/* (on a Mac, a program started from the Terminal isn't brought to
		 * the front by SDL since macOS 14: the Terminal kept the keys, and
		 * what was typed went there. Raised, it's the app in front, its
		 * window the one typed into) */
		if (!scripted())
			SDL_RaiseWindow(w->sw);
#endif
	}
	if (w->texted.fn)
		start_typing(w->sw);
	if (!w->focus)
		move_focus(win, 1);
	show(win);
	a11y_start();
	a11y_tick();
}

/* windows shown beside the one running: closed ones hidden; panels the
 * compositor closed, or made another size */
static void tend_windows(void)
{
	for (int64_t i = 1; i <= nitems; i++) {
		Item *w = &items[i - 1];
		if (w->kind != K_WINDOW || !w->open)
			continue;
		if (w->is_layer)
			layer_heard(&w->ls);
		if (w->is_layer && w->ls.closed)
			w->closing = 1;
		if (w->is_layer && w->ls.resized && !w->closing) {
			w->ls.resized = 0;
			int ww, wh;
			SDL_GetWindowSize(w->sw, &ww, &wh);
			SDL_SetWindowSize(w->sw, w->ls.width ? (int)w->ls.width : ww, w->ls.height ? (int)w->ls.height : wh);
			w->dirty = 1;
		}
		if (w->closing && !w->running)
			hide_window(i);
	}
}

/* Shows the window and carries on: it's handled while another window runs
 * (a bar's calendar, while the bar runs). */
void cby_gui_window_show(int64_t win)
{
	Item *w = item(win, K_WINDOW);
	if (w->destroyed || w->open)
		return;
	open_window(win);
}

/* A panel made ready to show, without showing it: its window, renderer
 * and layer surface made (unmapped, so nothing's seen and nothing takes the
 * keys), and drawn once off the screen, so its fonts, pictures and the
 * graphics driver's work are ready too. Show is then as quick as it can
 * be. Nothing for a window that isn't a panel, one shown, or a test's. */
void cby_gui_window_prepare(int64_t win)
{
	Item *w = item(win, K_WINDOW);
	if (w->destroyed || w->open || w->sw || !w->panel || scripted() || IN_BROWSER)
		return;
	start_sdl();
	open_layer(win);
	w = &items[win - 1];
	if (w->lock_refused) {
		w->lock_refused = 0;
		return;
	}
	if (!w->sw || !w->r)
		return;
	renderer = w->r;
	w->density = SDL_GetWindowPixelDensity(w->sw);
	if (w->density <= 0)
		w->density = 1;
	density = w->density;
	SDL_SetRenderScale(w->r, w->density, w->density);
	int ww, wh;
	SDL_GetWindowSize(w->sw, &ww, &wh);
	if (ww <= 0 || wh <= 0)
		return;
	/* (drawn into a picture of its own, never shown: what it draws, made ready) */
	SDL_Texture *t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET,
		(int)(ww * w->density), (int)(wh * w->density));
	if (!t)
		return;
	SDL_SetRenderTarget(renderer, t);
	draw_window(win);
	SDL_SetRenderTarget(renderer, NULL);
	SDL_DestroyTexture(t);
}

/* Takes it off the screen; show (or run) brings it back as it was. */
void cby_gui_window_hide(int64_t win)
{
	Item *w = item(win, K_WINDOW);
	if (!w->open)
		return;
	if (w->running)
		w->closing = 1;   /* (its run returns) */
	else
		hide_window(win);
}

void cby_gui_window_run(int64_t win)
{
	Item *w = item(win, K_WINDOW);
	if (w->destroyed || w->running || quit_asked)
		return;
	if (!w->open)
		open_window(win);
	w = &items[win - 1];
	w->running = 1;
	if (scripted()) {
		if (!script_loaded) {
			script_loaded = 1;
			script_left = script_all = strdup(getenv("CABBY_GUI_SCRIPT"));
		}
		run_script(win);
	} else {
		find_events();
		while (!items[win - 1].closing && !items[win - 1].destroyed) {
			Uint64 next = run_timers(SDL_GetTicks());
			Sint32 wait = -1;
			if (next) {
				Uint64 now = SDL_GetTicks();
				wait = next > now ? (Sint32)(next - now) : 0;
			}
			if (ev_step)
				wait = events_wait(wait);
			if (videos_tick(win) && (wait < 0 || wait > 5))
				wait = 5;
			/* (a page's WebKit runs on GLib's loop: turned often while
			 * there are pages, so they load and draw) */
			if (pages_tick() && (wait < 0 || wait > 8))
				wait = 8;
			/* (a fling, going on after the finger's lifted) */
			if (touch_tick() && (wait < 0 || wait > 8))
				wait = 8;
			SDL_Event e;
			if (ev_step) {
				/* The wait is on the program's own files (a screen
				 * reader's questions, a process's output): it ends as soon
				 * as one has something, and is answered at once. Waiting on
				 * the window system instead, each of a screen reader's
				 * questions waited for the wait to end, and a window
				 * drawn: Orca, asking dozens of things for each part it
				 * says, said it a second and a half after the keys moved. */
				if (SDL_PollEvent(&e)) {
					handle(&e);
					while (SDL_PollEvent(&e))
						handle(&e);
					ev_step(0);
				} else {
					ev_step(wait);
				}
				read_on();
			} else if (gui_wait_event(&e, wait)) {
				handle(&e);
				while (SDL_PollEvent(&e))
					handle(&e);
			}
			tend_windows();
			if (look_file_changed())   /* (the look changed: every window drawn again with it) */
				for (int64_t i = 1; i <= nitems; i++)
					if (items[i - 1].kind == K_WINDOW)
						items[i - 1].dirty = 1;
			show_changed();
		}
	}
	items[win - 1].running = 0;
	if (!items[win - 1].destroyed)
		end_window(win);
	fflush(stdout);
}

/* ------------------------------------------------------------- videos
 *
 * What's shown comes from the videos library, through video_source.h: the
 * widget asks it for the picture for now, as it's drawn, and plays its
 * sound (SDL's, on a thread of its own, asking it for more as it goes). It
 * plays by the window's clock: under a test script, the script's (and
 * without its sound). */

static double video_clock(void) { return (double)now_ms() / 1000.0; }

int64_t cby_gui_add_video(int64_t box, int64_t source)
{
	CbyVideoSource *v = (CbyVideoSource *)(intptr_t)source;
	if (!v || v->magic != CBY_VIDEO_MAGIC)
		fail("%s", "add_video needs a video's source: Window.add_video Film.source (use videos)");
	int64_t id = add_to(box, K_VIDEO, "");
	items[id - 1].video = v;
	items[id - 1].vends = v->ends(v->self);
	v->attach(v->self, video_clock);
	return id;
}

void cby_gui_video_controls(int64_t id, int show)
{
	item(id, K_VIDEO)->controls = show;
	dirty(id);
}

void cby_gui_video_on_end(int64_t id, void *obj, void *fn) { item(id, K_VIDEO)->ended = (Handler){ obj, fn }; }

/* "1:05", or "1:02:05" */
static void clock_text(double t, char *out, size_t n)
{
	long s = t > 0 ? (long)floor(t + 1e-6) : 0;
	if (s >= 3600)
		snprintf(out, n, "%ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60);
	else
		snprintf(out, n, "%ld:%02ld", s / 60, s % 60);
}

/* where its controls' parts are: the play button, then the track to seek
 * along, then the time */
static void video_parts(Item *it, double *bar_y, double *track_x, double *track_w)
{
	*bar_y = it->y + it->h - VIDEO_BAR;
	char t[32];
	clock_text(it->video->duration(it->video->self), t, sizeof t);
	double timew = 2 * tw(t) + tw(" / ");
	*track_x = it->x + VIDEO_BAR + 8;
	*track_w = it->x + it->w - 12 - timew - 12 - *track_x;
	if (*track_w < 20)
		*track_w = 20;
}

static void draw_video(int64_t id, Item *it, int focused)
{
	CbyVideoSource *v = it->video;
	double ph = it->h - (it->controls ? VIDEO_BAR : 0);
	fill_rect(it->x, it->y, it->w, ph, (SDL_FColor){ 0, 0, 0, 1 });
	int w = 0, h = 0;
	int64_t serial = 0;
	const uint8_t *px = v->picture(v->self, &w, &h, &serial);
	if (px && w > 0 && h > 0) {
		if (it->vtex && (it->vtex_r != renderer || it->vtw != w || it->vth != h)) {
			if (it->vtex_r == renderer)
				SDL_DestroyTexture(it->vtex);
			it->vtex = NULL;
		}
		if (!it->vtex) {
			it->vtex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h);
			it->vtex_r = renderer;
			it->vtw = w;
			it->vth = h;
			it->vserial = 0;
		}
		if (it->vtex && serial != it->vserial) {
			SDL_UpdateTexture(it->vtex, NULL, px, w * 4);
			it->vserial = serial;
		}
		if (it->vtex) {
			double k = fmin(it->w / (double)w, ph / (double)h);
			SDL_FRect r = { (float)(it->x + (it->w - w * k) / 2), (float)(it->y + (ph - h * k) / 2), (float)(w * k),
					(float)(h * k) };
			SDL_RenderTexture(renderer, it->vtex, NULL, &r);
		}
	}
	if (it->controls) {
		double by, track_x, track_w;
		video_parts(it, &by, &track_x, &track_w);
		fill_rect(it->x, by, it->w, VIDEO_BAR, C_BAR);
		/* play (a triangle), or pause (two bars) */
		double cx = it->x + VIDEO_BAR / 2.0, cy = by + VIDEO_BAR / 2.0;
		if (v->playing(v->self)) {
			fill_rect(cx - 6, cy - 7, 4, 14, C_TEXT);
			fill_rect(cx + 2, cy - 7, 4, 14, C_TEXT);
		} else {
			float xy[6] = { (float)(cx - 5), (float)(cy - 8), (float)(cx - 5), (float)(cy + 8), (float)(cx + 8), (float)cy };
			int ix[3] = { 0, 1, 2 };
			triangles(xy, 3, ix, 3, C_TEXT);
		}
		double pos = v->position(v->self), len = v->duration(v->self);
		char a[32], b[32], both[80];
		clock_text(pos, a, sizeof a);
		clock_text(len, b, sizeof b);
		snprintf(both, sizeof both, "%s / %s", a, b);
		draw_text(uifont(), UI_SIZE, track_x + track_w + 12, by + (VIDEO_BAR - lh()) / 2 - 1, both, C_TEXT);
		double f = len > 0 ? pos / len : 0;
		if (f > 1)
			f = 1;
		fill_round(track_x, cy - 3, track_w, 6, 3, C_TRACK);
		if (f > 0)
			fill_round(track_x, cy - 3, track_w * f, 6, 3, C_ACCENT);
		fill_round(track_x + track_w * f - 6, cy - 6, 12, 12, 6, C_ACCENT);
	}
	if (focused && focus_visible)
		outline(it->x, it->y, it->w, it->h, RADIUS, C_ACCENT, 2);
	(void)id;
}

/* a click on it: on its picture, playing or pausing; on its controls, the
 * button does the same, and the track goes to that place */
static void video_click(Item *it, double mx, double my)
{
	CbyVideoSource *v = it->video;
	double by, track_x, track_w;
	if (it->controls) {
		video_parts(it, &by, &track_x, &track_w);
		if (my >= by && mx >= track_x - 6 && mx <= track_x + track_w + 6) {
			double f = (mx - track_x) / track_w;
			f = f < 0 ? 0 : f > 1 ? 1 : f;
			v->seek(v->self, f * v->duration(v->self));
			return;
		}
		if (my >= by && mx >= it->x + VIDEO_BAR)
			return;
	}
	if (v->playing(v->self))
		v->pause(v->self);
	else
		v->play(v->self);
}

/* its keys: space plays or pauses; left and right go back and on five
 * seconds; Home and End go to its start and end */
static int video_key(Item *it, SDL_Keycode k)
{
	CbyVideoSource *v = it->video;
	double pos = v->position(v->self);
	if (k == SDLK_SPACE || k == SDLK_K) {
		if (v->playing(v->self))
			v->pause(v->self);
		else
			v->play(v->self);
	} else if (k == SDLK_LEFT) {
		v->seek(v->self, pos - 5);
	} else if (k == SDLK_RIGHT) {
		v->seek(v->self, pos + 5);
	} else if (k == SDLK_HOME) {
		v->seek(v->self, 0);
	} else if (k == SDLK_END) {
		v->seek(v->self, v->duration(v->self));
	} else {
		return 0;
	}
	return 1;
}

/* CABBY_SOUND_REPORT=1: what a video's sound did, on stderr (for finding
 * out why one can't be heard) */
static struct {
	int on;
	long long calls, frames, heard;
	float peak;
	double most_ahead;
} vreport;

static void SDLCALL video_sound(void *data, SDL_AudioStream *stream, int wanted, int total)
{
	CbyVideoSource *v = data;
	int frames = wanted / 8;
	if (frames <= 0)
		return;
	float buf[2 * 1024];
	vreport.calls++;
	while (frames > 0) {
		int n = frames > 1024 ? 1024 : frames;
		double ahead = SDL_GetAudioStreamQueued(stream) / 8.0 / CBY_VIDEO_RATE + 0.02;
		v->sound(v->self, buf, n, ahead);
		if (vreport.on) {
			if (ahead > vreport.most_ahead)
				vreport.most_ahead = ahead;
			for (int i = 0; i < 2 * n; i++) {
				float a = buf[i] < 0 ? -buf[i] : buf[i];
				if (a > vreport.peak)
					vreport.peak = a;
				if (a > 0.001f) {
					vreport.heard++;
					break;
				}
			}
			long long before = vreport.frames;
			vreport.frames += n;
			if (vreport.frames / (2 * CBY_VIDEO_RATE) != before / (2 * CBY_VIDEO_RATE))
				fprintf(stderr, "sound report: %.0f seconds given, %lld blocks with sound in them, loudest %.3f\n",
					vreport.frames / (double)CBY_VIDEO_RATE, vreport.heard, vreport.peak);
		}
		SDL_PutAudioStreamData(stream, buf, n * 8);
		frames -= n;
	}
	(void)total;
}

/* each of the window's videos: its sound playing (once it plays), drawn
 * again when its picture changes, and on_end when it's come to its end.
 * True if one is playing (so the window keeps looking). */
static int videos_tick(int64_t win)
{
	int any = 0;
	for (int i = 0; i < nitems; i++) {
		Item *it = &items[i];
		if (it->kind != K_VIDEO || it->win != win || !it->video)
			continue;
		CbyVideoSource *v = it->video;
		int playing = v->playing(v->self);
		if (playing && !it->vsound && v->has_sound(v->self) && !scripted()) {
			static int sound_ready;
			if (!sound_ready) {
				sound_ready = SDL_InitSubSystem(SDL_INIT_AUDIO) ? 1 : -1;
				vreport.on = getenv("CABBY_SOUND_REPORT") != NULL;
				if (vreport.on)
					fprintf(stderr, "sound report: SDL %d.%d.%d, audio driver %s%s%s\n", SDL_MAJOR_VERSION,
						SDL_MINOR_VERSION, SDL_MICRO_VERSION, sound_ready > 0 ? SDL_GetCurrentAudioDriver() : "(none)",
						sound_ready > 0 ? "" : ": ", sound_ready > 0 ? "" : SDL_GetError());
			}
			if (sound_ready > 0) {
				SDL_AudioSpec spec = { SDL_AUDIO_F32, 2, CBY_VIDEO_RATE };
				it->vsound = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, video_sound, v);
				if (it->vsound && !SDL_ResumeAudioStreamDevice(it->vsound) && vreport.on)
					fprintf(stderr, "sound report: it didn't start: %s\n", SDL_GetError());
				if (vreport.on && !it->vsound)
					fprintf(stderr, "sound report: no sound device: %s\n", SDL_GetError());
				if (vreport.on && it->vsound) {
					SDL_AudioSpec dev;
					int frames = 0;
					SDL_AudioDeviceID id = SDL_GetAudioStreamDevice(it->vsound);
					if (SDL_GetAudioDeviceFormat(id, &dev, &frames))
						fprintf(stderr, "sound report: playing to \"%s\": %d a second, %d channels, %d frames at a time\n",
							SDL_GetAudioDeviceName(id) ? SDL_GetAudioDeviceName(id) : "?", dev.freq, dev.channels, frames);
					fprintf(stderr, "sound report: its gain %.2f, the device's %.2f\n", SDL_GetAudioStreamGain(it->vsound),
						SDL_GetAudioDeviceGain(id));
				}
			}
		}
		if (playing && !it->hidden) {
			int w, h;
			int64_t serial = 0;
			v->picture(v->self, &w, &h, &serial);
			if (serial != it->vserial || it->controls)
				dirty(i + 1);
			any = 1;
		}
		int64_t ends = v->ends(v->self);
		if (ends != it->vends) {
			it->vends = ends;
			dirty(i + 1);
			call(it->ended, win);
			it = &items[i];   /* (the handler may have added widgets) */
		}
	}
	return any;
}

/* a window closing: its videos pause, and their sound stops */
static void videos_end(int64_t win)
{
	for (int i = 0; i < nitems; i++) {
		Item *it = &items[i];
		if (it->kind != K_VIDEO || it->win != win || !it->video)
			continue;
		it->video->pause(it->video->self);
		if (it->vsound) {
			if (vreport.on)
				fprintf(stderr, "sound report: asked for sound %lld times, %lld frames (%.1f seconds), %lld blocks of them with sound in them"
					", loudest %.3f, at most %.3f seconds ahead\n", vreport.calls, vreport.frames,
					vreport.frames / (double)CBY_VIDEO_RATE, vreport.heard, vreport.peak, vreport.most_ahead);
			SDL_DestroyAudioStream(it->vsound);
			it->vsound = NULL;
		}
		if (it->vtex && it->vtex_r == items[win - 1].r)
			SDL_DestroyTexture(it->vtex);
		it->vtex = NULL;
		it->vtex_r = NULL;
	}
}

/* ------------------------------------------------------------- test scripts
 *
 * CABBY_GUI_SCRIPT: `;` between commands, as for the GTK gui library. The
 * window is drawn off screen, and the clock is the script's: `wait 500`
 * moves it on, running the timers that fall due. */

static Item *nth(int kind, int n)
{
	int k = 0;
	for (int i = 0; i < nitems; i++)
		if (items[i].kind == kind && window_alive(items[i].win) && items[items[i].win - 1].open && ++k == n)
			return &items[i];
	return NULL;
}

static int number_and_text(const char *s, const char **text)
{
	int n = atoi(s);
	const char *sp = strchr(s, ' ');
	*text = sp ? sp + 1 : "";
	return n;
}

static int64_t id_of(Item *it) { return (int64_t)(it - items) + 1; }

static void type_into(Item *e, const char *text)
{
	int64_t id = id_of(e);
	if (*e->text)
		cby_gui_set_text(id, "");
	for (const char *c = text; *c;) {
		int len = 1;
		while ((c[len] & 0xC0) == 0x80)
			len++;
		char one[8];
		memcpy(one, c, (size_t)len);
		one[len] = '\0';
		items[id - 1].cursor = items[id - 1].anchor = (int)strlen(items[id - 1].text);
		insert_text(id, one);
		c += len;
	}
}

static void wait_ms(int64_t win, int ms)
{
	Uint64 until = fake_now + (Uint64)(ms < 0 ? 0 : ms);
	/* With web pages, the wait is a real one: WebKit fetches and draws
	 * them meanwhile, in its own time, as the script's clock goes on with
	 * it (till the window's closed: a test done) */
	while (page_pump && fake_now < until && !items[win - 1].closing && !items[win - 1].destroyed) {
		Uint64 step = until - fake_now < 10 ? until - fake_now : 10;
		Uint64 began = SDL_GetTicks();
		fake_now += step;
		run_timers(fake_now);
		pages_tick();
		draw_window(win);
		Uint64 took = SDL_GetTicks() - began;
		if (took < step) {
			bool held = rt_gil_drop();
			SDL_Delay((Uint32)(step - took));
			rt_gil_take(held);
		}
	}
	for (;;) {
		Uint64 next = run_timers(fake_now);
		if (!next || next > until || items[win - 1].closing)
			break;
		fake_now = next;
	}
	fake_now = until;
	run_timers(fake_now);
	videos_tick(win);
	/* (a file chooser's answer, come meanwhile: given to the program) */
	if (answer_event) {
		SDL_Event got;
		while (SDL_PeepEvents(&got, 1, SDL_GETEVENT, answer_event, answer_event) > 0)
			file_answered();
	}
	find_events();
	if (ev_step)
		ev_step(0);
	a11y_tick();
}

static void run_script_steps(int64_t win);

/* a key pressed in the window by the script (and let go: a page is told) */
static void script_key(int64_t win, SDL_Keycode key, SDL_Keymod mods)
{
	key_scancode = SDL_GetScancodeFromKey(key, NULL);
	key_mod = mods;
	key_down(win, key, mods);
	if (page_focused(win)) {
		/* (and the text it makes, as SDL sends it after the key) */
		SDL_Keycode made = SDL_GetKeyFromScancode(key_scancode, mods, false);
		if (!(made & SDLK_SCANCODE_MASK) && made >= 0x20 && made != 0x7f && !(mods & (SDL_KMOD_CTRL | SDL_KMOD_GUI | SDL_KMOD_LALT))) {
			char buf[8] = { 0 };
			SDL_UCS4ToUTF8((Uint32)made, buf);
			text_typed(win, buf);
		}
		page_key(items[win - 1].focus, 0, key, mods);
	}
}

/* the script's commands, until it ends or the window closes; at its end,
 * the copy of it is freed */
static void run_script(int64_t win)
{
	run_script_steps(win);
	if (!script_left || !*script_left) {
		free(script_all);
		script_all = script_left = NULL;
	}
}

static void run_script_steps(int64_t script_win)
{
	while (script_left && *script_left && !items[script_win - 1].closing && !items[script_win - 1].destroyed) {
		char *cmd = script_left, *semi = strchr(cmd, ';');
		if (semi) {
			*semi = '\0';
			script_left = semi + 1;
		} else {
			script_left = NULL;
		}
		while (*cmd == ' ')
			cmd++;
		char *end = cmd + strlen(cmd);
		while (end > cmd && end[-1] == ' ')
			*--end = '\0';
		look_file_changed();   /* (as the window's loop does) */
		/* (on a phone, what's done is done in the window in front) */
		int64_t win = top_of(script_win);
		draw_window(win);   /* (laid out, as it would be on screen) */
		const char *text;
		if (strncmp(cmd, "click ", 6) == 0) {
			int found = 0;
			for (int i = 0; i < nitems && !found; i++)
				if (items[i].kind == K_BUTTON && window_alive(items[i].win) && items[items[i].win - 1].open &&
				    strcmp(items[i].text, cmd + 6) == 0) {
					found = 1;
					if (usable(i + 1))
						call(items[i].on_click, items[i].win);
				}
			if (!found)
				fprintf(stderr, "gui script: no button '%s'\n", cmd + 6);
		} else if (strncmp(cmd, "check ", 6) == 0) {
			int found = 0;
			for (int i = 0; i < nitems && !found; i++)
				if (items[i].kind == K_CHECK && window_alive(items[i].win) && items[items[i].win - 1].open &&
				    strcmp(items[i].text, cmd + 6) == 0) {
					found = 1;
					cby_gui_check_set(i + 1, !items[i].checked);
				}
			if (!found)
				fprintf(stderr, "gui script: no check box '%s'\n", cmd + 6);
		} else if (strncmp(cmd, "type ", 5) == 0) {
			Item *e = nth(K_ENTRY, number_and_text(cmd + 5, &text));
			if (window_alive(win) && (items[win - 1].dialog == D_FILES || items[win - 1].dialog == D_PRINT))
				text_typed(win, text);   /* (into the dialog: a name to save as) */
			else if (e)
				type_into(e, text);
			else
				fprintf(stderr, "gui script: no text box %s\n", cmd + 5);
		} else if (strncmp(cmd, "enter ", 6) == 0) {
			Item *e = nth(K_ENTRY, atoi(cmd + 6));
			if (e)
				call(e->on_enter, e->win);
		} else if (strncmp(cmd, "write ", 6) == 0) {
			Item *a = nth(K_TEXT_AREA, number_and_text(cmd + 6, &text));
			if (a) {
				char *t = strdup(text), *o = t;
				for (const char *c = text; *c; c++) {
					if (c[0] == '\\' && c[1] == 'n') {
						*o++ = '\n';
						c++;
					} else {
						*o++ = *c;
					}
				}
				*o = '\0';
				cby_gui_set_text(id_of(a), t);
				free(t);
			} else {
				fprintf(stderr, "gui script: no text area %s\n", cmd + 6);
			}
		} else if (strncmp(cmd, "choose ", 7) == 0 || strncmp(cmd, "select ", 7) == 0) {
			int kind = cmd[1] == 'h' ? K_CHOICE : K_LIST;
			Item *it = nth(kind, number_and_text(cmd + 7, &text));
			int i = -1;
			for (int k = 0; it && k < it->nopts; k++)
				if (strcmp(it->opts[k], text) == 0) {
					i = k;
					break;
				}
			if (i >= 0)
				cby_gui_select(id_of(it), i);
			else
				fprintf(stderr, "gui script: no %s entry '%s'\n", kind == K_CHOICE ? "drop-down" : "list", text);
		} else if (strncmp(cmd, "slide ", 6) == 0) {
			Item *s = nth(K_SLIDER, number_and_text(cmd + 6, &text));
			if (s)
				set_slider(s, atoi(text));
		} else if (strncmp(cmd, "press ", 6) == 0 || strncmp(cmd, "point ", 6) == 0) {
			int n = 0;
			double x = 0, y = 0;
			Item *c = sscanf(cmd + 6, "%d %lf %lf", &n, &x, &y) == 3 ? nth(K_CANVAS, n) : NULL;
			if (c) {
				c->clicks = 1;
				canvas_event(id_of(c), cmd[1] == 'r' ? 0 : 1, x, y);
			} else {
				fprintf(stderr, "gui script: no canvas for '%s'\n", cmd);
			}
		} else if (strncmp(cmd, "right ", 6) == 0 || strncmp(cmd, "release ", 8) == 0 || strncmp(cmd, "hold ", 5) == 0) {
			/* right N X Y: a right click on the Nth canvas; release N X Y:
			 * the button let go there, after a press on it; hold N X Y: a
			 * finger held still there (a long press) */
			int n = 0;
			double x = 0, y = 0;
			int r = cmd[1] == 'i', hd = cmd[0] == 'h';
			Item *c = sscanf(cmd + (r ? 6 : hd ? 5 : 8), "%d %lf %lf", &n, &x, &y) == 3 ? nth(K_CANVAS, n) : NULL;
			Handler h = c ? (r ? c->right_clicked : hd ? c->hold : c->released) : (Handler){ 0 };
			if (c && h.fn) {
				c->mouse_x = (int)floor(x);
				c->mouse_y = (int)floor(y);
				items[c->win - 1].dirty = 1;
				call(h, c->win);
			} else {
				fprintf(stderr, "gui script: no canvas for '%s'\n", cmd);
			}
		} else if (strncmp(cmd, "drop ", 5) == 0) {
			/* drop N X Y PATH|PATH...: files dropped from another program on
			 * the Nth canvas there (dragged over it first) */
			int n = 0, used = 0;
			double x = 0, y = 0;
			Item *c = sscanf(cmd + 5, "%d %lf %lf %n", &n, &x, &y, &used) == 3 ? nth(K_CANVAS, n) : NULL;
			if (c) {
				int64_t w = c->win;
				drops_clear();
				char *list = strdup(cmd + 5 + used);
				for (char *save = NULL, *p = strtok_r(list, "|", &save); p; p = strtok_r(NULL, "|", &save))
					drops_add(p);
				free(list);
				drop_at(w, c->x + x, c->y + y, 0);
				drop_at(w, c->x + x, c->y + y, 1);
			} else {
				fprintf(stderr, "gui script: no canvas for '%s'\n", cmd);
			}
		} else if (strncmp(cmd, "drag ", 5) == 0 && sscanf(cmd + 5, "%*f %*f %*f %lf", &(double){ 0 }) != 1) {
			/* drag N X Y: the mouse moved over the Nth canvas, its button held
			 * (four numbers: the window's own drag, from one place to another) */
			int n = 0;
			double x = 0, y = 0;
			Item *c = sscanf(cmd + 5, "%d %lf %lf", &n, &x, &y) == 3 ? nth(K_CANVAS, n) : NULL;
			if (c) {
				script_held = 1;
				canvas_event(id_of(c), 1, x, y);
				script_held = 0;
			} else {
				fprintf(stderr, "gui script: no canvas for '%s'\n", cmd);
			}
		} else if (strncmp(cmd, "double ", 7) == 0 && sscanf(cmd + 7, "%*d %*f %lf", &(double){ 0 }) == 1) {
			/* double N X Y: a double click on the Nth canvas (two numbers:
			 * the window's own double click, there) */
			int n = 0;
			double x = 0, y = 0;
			Item *c = sscanf(cmd + 7, "%d %lf %lf", &n, &x, &y) == 3 ? nth(K_CANVAS, n) : NULL;
			if (c) {
				c->clicks = 2;
				canvas_event(id_of(c), 0, x, y);
			} else {
				fprintf(stderr, "gui script: no canvas for '%s'\n", cmd);
			}
		} else if (strncmp(cmd, "pan ", 4) == 0 || strncmp(cmd, "pinch ", 6) == 0) {
			/* pan N DX DY: a finger drawn across the Nth canvas; pinch N X
			 * Y SCALE: two fingers on it, apart (SCALE more than 1) or
			 * together, about X, Y */
			int pinch = cmd[1] == 'i';
			int n = 0;
			double a = 0, b = 0, c = 1;
			if (pinch)
				sscanf(cmd + 6, "%d %lf %lf %lf", &n, &a, &b, &c);
			else
				sscanf(cmd + 4, "%d %lf %lf", &n, &a, &b);
			Item *ci = nth(K_CANVAS, n);
			int64_t cv = ci ? (int64_t)(ci - items) + 1 : 0;
			if (cv && pinch && items[cv - 1].pinched.fn) {
				items[cv - 1].pinch_scale = c;
				items[cv - 1].pinch_x = a;
				items[cv - 1].pinch_y = b;
				call(items[cv - 1].pinched, items[cv - 1].win);
			} else if (cv && !pinch && items[cv - 1].panned.fn) {
				pan_by(cv, a, b);
			} else {
				fprintf(stderr, "gui script: no canvas with on_%s for '%s'\n", pinch ? "pinch" : "pan", cmd);
			}
		} else if (strncmp(cmd, "wheel ", 6) == 0) {
			/* wheel N X Y STEPS: the wheel turned over the Nth canvas (up: more than 0) */
			int n = 0;
			double x = 0, y = 0, steps = 0;
			Item *c = sscanf(cmd + 6, "%d %lf %lf %lf", &n, &x, &y, &steps) == 4 ? nth(K_CANVAS, n) : NULL;
			if (c && c->wheeled.fn) {
				c->steps = steps;
				c->mouse_x = (int)x;
				c->mouse_y = (int)y;
				call(c->wheeled, c->win);
			} else {
				fprintf(stderr, "gui script: no canvas with on_wheel for '%s'\n", cmd);
			}
		} else if (strncmp(cmd, "key ", 4) == 0) {
			int found = 0;
			for (int i = 0; i < nitems && !found; i++)
				if (items[i].kind == K_CANVAS && window_alive(items[i].win) && items[i].keyed.fn) {
					canvas_key(i + 1, strcmp(cmd + 4, "space") == 0 ? " " : cmd + 4);
					found = 1;
				}
			if (!found && window_alive(win) && items[win - 1].keyed.fn) {
				/* the window's own keys */
				snprintf(items[win - 1].key, sizeof items[win - 1].key, "%s", strcmp(cmd + 4, "space") == 0 ? " " : cmd + 4);
				call(items[win - 1].keyed, win);
				found = 1;
			}
			if (!found)
				fprintf(stderr, "gui script: nothing takes keys\n");
		} else if (strncmp(cmd, "wait ", 5) == 0) {
			wait_ms(win, atoi(cmd + 5));
		} else if (strcmp(cmd, "processes") == 0) {
			settle_processes();
		} else if (strncmp(cmd, "pause ", 6) == 0) {
			/* pause <ms>: really waits that long, answering what's asked
			 * meanwhile (a screen reader's questions, say) */
			Uint64 until = SDL_GetTicks() + (Uint64)atoi(cmd + 6);
			find_events();
			while (SDL_GetTicks() < until) {
				if (ev_step) {
					ev_step(10);
				} else {
					bool held = rt_gil_drop();   /* (workers carry on while a script pauses) */
					SDL_Delay(10);
					rt_gil_take(held);
				}
				a11y_tick();
				touch_tick();   /* (a fling going on, as it would) */
			}
		} else if (strncmp(cmd, "answer ", 7) == 0 || strncmp(cmd, "pick ", 5) == 0 || strcmp(cmd, "cancel") == 0) {
			int kind = pending.kind;
			Handler h = pending.h;
			int64_t pw = pending.win;
			pending.kind = D_NONE;
			if (kind == D_NONE) {
				fprintf(stderr, "gui script: '%s' but no dialog is open\n", cmd);
			} else if (h.obj == &page_tag && strcmp(cmd, "cancel") == 0) {
				page_answered((int64_t)(intptr_t)h.fn, pw, 0);
			} else if (cmd[0] == 'a' && kind == D_PROMPT && h.obj == &page_tag) {
				/* answer <words>: what's typed as a page's prompt's answer */
				set_str(&items[pw - 1].dialog_input, cmd + 7);
				page_answered((int64_t)(intptr_t)h.fn, pw, 1);
			} else if (cmd[0] == 'a') {
				if (kind == D_ASK && h.obj == &page_tag)
					page_answered((int64_t)(intptr_t)h.fn, pw, strcmp(cmd + 7, "yes") == 0);
				else if (kind == D_ASK && strcmp(cmd + 7, "yes") == 0)
					call(h, pw);
			} else if (cmd[0] == 'p' && kind != D_ASK) {
				set_chosen(pw, cmd + 5);
				call(h, pw);
			}
		} else if (strncmp(cmd, "pixel ", 6) == 0) {
			/* pixel <x> <y>: the color drawn there, as #rrggbb */
			int px = 0, py = 0;
			sscanf(cmd + 6, "%d %d", &px, &py);
			draw_window(win);
			Item *w = &items[win - 1];
			SDL_Rect r = { (int)(px * w->density), (int)(py * w->density), 1, 1 };
			SDL_Surface *got = w->r ? SDL_RenderReadPixels(w->r, &r) : NULL;
			if (got) {
				Uint8 cr = 0, cg = 0, cb = 0, ca = 0;
				SDL_ReadSurfacePixel(got, 0, 0, &cr, &cg, &cb, &ca);
				printf("pixel %d %d: #%02x%02x%02x\n", px, py, cr, cg, cb);
				SDL_DestroySurface(got);
			} else {
				fprintf(stderr, "gui script: could not read the pixel at %d %d\n", px, py);
			}
		} else if (strncmp(cmd, "shot ", 5) == 0) {
			if (!screenshot(win, cmd + 5))
				fprintf(stderr, "gui script: could not save %s\n", cmd + 5);
		} else if (strncmp(cmd, "swipe ", 6) == 0 || strncmp(cmd, "tap ", 4) == 0 || strncmp(cmd, "longtap ", 8) == 0) {
			/* swipe X Y DX DY: a finger put down at X, Y in the window and
			 * drawn DX, DY over a tenth of a second, then lifted (as SDL
			 * gives a touch: the mouse, its own); tap X Y: one put down and
			 * lifted; longtap X Y: one put down, held still a while (a long
			 * press), then lifted */
			int longtap = cmd[0] == 'l';
			int tap = cmd[0] == 't' || longtap;
			double x = 0, y = 0, dx = 0, dy = 0;
			if (tap)
				sscanf(cmd + (longtap ? 8 : 4), "%lf %lf", &x, &y);
			else
				sscanf(cmd + 6, "%lf %lf %lf %lf", &x, &y, &dx, &dy);
			SDL_Event t;
			memset(&t, 0, sizeof t);
			t.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
			t.button.windowID = SDL_GetWindowID(items[win - 1].sw);
			t.button.which = SDL_TOUCH_MOUSEID;
			t.button.button = SDL_BUTTON_LEFT;
			t.button.down = true;
			t.button.x = (float)x;
			t.button.y = (float)y;
			handle(&t);
			for (int k = 0; k < 40 && longtap; k++) {
				SDL_Delay(20);
				touch_tick();   /* (the finger's still there: held long enough, a long press) */
			}
			for (int k = 1; k <= 10 && !tap; k++) {
				SDL_Delay(10);
				SDL_Event m;
				memset(&m, 0, sizeof m);
				m.type = SDL_EVENT_MOUSE_MOTION;
				m.motion.windowID = t.button.windowID;
				m.motion.which = SDL_TOUCH_MOUSEID;
				m.motion.x = (float)(x + dx * k / 10.0);
				m.motion.y = (float)(y + dy * k / 10.0);
				handle(&m);
			}
			t.type = SDL_EVENT_MOUSE_BUTTON_UP;
			t.button.down = false;
			t.button.x = (float)(x + dx);
			t.button.y = (float)(y + dy);
			handle(&t);
		} else if (strncmp(cmd, "hover ", 6) == 0) {
			/* hover <x> <y>: the mouse moved there, nothing pressed (what's
			 * under it lit) */
			double x = 0, y = 0;
			sscanf(cmd + 6, "%lf %lf", &x, &y);
			mouse_move(win, x, y);
		} else if (strncmp(cmd, "mouse ", 6) == 0) {
			/* mouse <x> <y>: a click at that place in the window, as a person
			 * would make it (down, then up) */
			double x = 0, y = 0;
			sscanf(cmd + 6, "%lf %lf", &x, &y);
			mouse_move(win, x, y);
			mouse_down(win, x, y);
			/* (on a web page, held a moment, as a person's finger is: the
			 * page takes the press before it hears of the letting go) */
			if (page_at(win, x, y))
				wait_ms(win, 60);
			mouse_up(win, x, y);
		} else if (strncmp(cmd, "double ", 7) == 0 || strncmp(cmd, "triple ", 7) == 0) {
			/* double <x> <y>, triple <x> <y>: a double (or triple) click there */
			double x = 0, y = 0;
			sscanf(cmd + 7, "%lf %lf", &x, &y);
			mouse_move(win, x, y);
			clicks = cmd[0] == 'd' ? 2 : 3;
			mouse_down(win, x, y);
			clicks = 1;
			mouse_up(win, x, y);
		} else if (strncmp(cmd, "commit ", 7) == 0) {
			/* commit <text>: an input method's word, done: typed as it
			 * sends it (text, with no key of its own) */
			composing_done(win);
			text_typed(win, cmd + 7);
		} else if (strncmp(cmd, "right-click ", 12) == 0) {
			/* right-click <x> <y>: the right button pressed and let go there,
			 * as a person does it (a page's menu, a canvas's) */
			double x = 0, y = 0;
			sscanf(cmd + 12, "%lf %lf", &x, &y);
			mouse_move(win, x, y);
			int64_t pg = page_at(win, x, y);
			if (pg) {
				page_pressed_other = pg;
				page_mouse(pg, CBY_PAGE_DOWN, x, y, 3);
				wait_ms(win, 60);
				page_mouse(pg, CBY_PAGE_UP, x, y, 3);
				page_pressed_other = 0;
			} else {
				right_click(win, x, y);
			}
		} else if (strncmp(cmd, "compose", 7) == 0 && (cmd[7] == ' ' || !cmd[7])) {
			/* compose <text>: an input method composing (shown, not yet
			 * typed); compose alone: it stops, as when it's let go */
			if (cmd[7])
				composing_now(win, cmd + 8, -1);
			else
				composing_done(win);
		} else if (strncmp(cmd, "drag ", 5) == 0) {
			/* drag <x1> <y1> <x2> <y2> */
			double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
			sscanf(cmd + 5, "%lf %lf %lf %lf", &x1, &y1, &x2, &y2);
			mouse_down(win, x1, y1);
			draw_window(win);
			mouse_move(win, x2, y2);
			mouse_up(win, x2, y2);
		} else if (strncmp(cmd, "caps ", 5) == 0) {
			/* caps on, caps off: Caps Lock taken as on or off (caps auto: as it is) */
			caps_said = strcmp(cmd + 5, "on") == 0 ? 1 : strcmp(cmd + 5, "off") == 0 ? 0 : -1;
			for (int64_t i = 1; i <= nitems; i++)
				if (items[i - 1].kind == K_WINDOW)
					items[i - 1].dirty = 1;
		} else if (strncmp(cmd, "press-key ", 10) == 0) {
			/* press-key <name>: a key pressed in the window, as SDL names it
			 * ("Return", "Tab", "Left", "Ctrl+A" ...) */
			const char *k = cmd + 10;
			SDL_Keymod mods = 0;
			for (;;) {
				if (strncmp(k, "Ctrl+", 5) == 0) { mods |= SDL_KMOD_LCTRL; k += 5; }
				else if (strncmp(k, "Shift+", 6) == 0) { mods |= SDL_KMOD_LSHIFT; k += 6; }
				else if (strncmp(k, "Alt+", 4) == 0) { mods |= SDL_KMOD_LALT; k += 4; }
				else break;
			}
			/* (";" by name: in the script, ";" ends the command) */
			SDL_Keycode code = strcmp(k, "Semicolon") == 0 ? SDLK_SEMICOLON : SDL_GetKeyFromName(k);
			if (code == SDLK_UNKNOWN)
				fprintf(stderr, "gui script: no key '%s'\n", k);
			else
				script_key(win, code, mods);
		} else if (strncmp(cmd, "text ", 5) == 0 && page_focused(win)) {
			/* text <words>, to a web page: each character's key pressed (a
			 * page takes keys, and makes the text itself) */
			for (const char *c = cmd + 5; *c; c++) {
				int upper = *c >= 'A' && *c <= 'Z';
				SDL_Keymod mods = SDL_KMOD_NONE;
				SDL_Keycode key = upper ? (SDL_Keycode)(*c - 'A' + 'a') : (SDL_Keycode)(unsigned char)*c;
				SDL_GetScancodeFromKey(key, &mods);
				script_key(win, key, mods | (upper ? SDL_KMOD_LSHIFT : 0));
			}
		} else if (strncmp(cmd, "text ", 5) == 0) {
			/* text <words>: typed into what has the keys */
			text_typed(win, cmd + 5);
		} else if (strcmp(cmd, "close") == 0) {
			items[win - 1].closing = 1;
			break;
		} else if (strncmp(cmd, "menu ", 5) == 0) {
			/* menu <Menu> > <Item>: chooses that item */
			const char *sep = strstr(cmd + 5, " > ");
			int found = 0;
			for (int i = 0; sep && i < nitems && !found; i++) {
				Item *it = &items[i];
				if (it->kind != K_MENU_ITEM || it->separator || !window_alive(it->win))
					continue;
				Item *m = &items[it->in_menu - 1];
				size_t tl = (size_t)(sep - (cmd + 5));
				if (strlen(m->text) == tl && !strncmp(m->text, cmd + 5, tl) && !strcmp(it->text, sep + 3)) {
					found = 1;
					if (it->disabled)
						fprintf(stderr, "gui script: '%s' is greyed out\n", sep + 3);
					else
						call(it->on_click, it->win);
				}
			}
			if (!found)
				fprintf(stderr, "gui script: no menu item '%s'\n", cmd + 5);
		} else if (strncmp(cmd, "shortcut ", 9) == 0) {
			char norm[48];
			if (!parse_keys(cmd + 9, norm, sizeof norm) || !run_shortcut(win, norm))
				fprintf(stderr, "gui script: no shortcut '%s'\n", cmd + 9);
		} else if (strncmp(cmd, "tab ", 4) == 0) {
			Item *t = nth(K_TABS, number_and_text(cmd + 4, &text));
			int i = -1;
			for (int k = 0; t && k < t->nopts; k++)
				if (!strcmp(t->opts[k], text))
					i = k;
			if (i >= 0)
				show_tab(id_of(t), i);
			else
				fprintf(stderr, "gui script: no tab '%s'\n", text);
		} else if (strncmp(cmd, "row ", 4) == 0) {
			Item *t = nth(K_TABLE, number_and_text(cmd + 4, &text));
			int found = -1;
			for (int r = 0; t && r < t->nrows && found < 0; r++)
				if (!strcmp(cell(t, r, 0), text))
					found = r;
			if (found >= 0)
				select_row(id_of(t), found);
			else
				fprintf(stderr, "gui script: no row '%s'\n", text);
		} else if (strncmp(cmd, "sort ", 5) == 0) {
			Item *t = nth(K_TABLE, number_and_text(cmd + 5, &text));
			int i = -1;
			for (int k = 0; t && k < t->nopts; k++)
				if (!strcmp(t->opts[k], text))
					i = k;
			if (i >= 0)
				sort_table(id_of(t), i, 0);
			else
				fprintf(stderr, "gui script: no heading '%s'\n", text);
		} else if (strncmp(cmd, "number ", 7) == 0) {
			Item *n = nth(K_NUMBER, number_and_text(cmd + 7, &text));
			if (n)
				set_number(n, atol(text));
			else
				fprintf(stderr, "gui script: no number box %s\n", cmd + 7);
		} else if (strncmp(cmd, "color ", 6) == 0 || strncmp(cmd, "font ", 5) == 0) {
			int is_color = cmd[0] == 'c';
			Item *b = nth(is_color ? K_COLOR : K_FONT, number_and_text(cmd + (is_color ? 6 : 5), &text));
			if (b && is_color)
				cby_gui_color_set(id_of(b), text);
			else if (b)
				cby_gui_font_set(id_of(b), text);
			else
				fprintf(stderr, "gui script: no %s button for '%s'\n", is_color ? "color" : "font", cmd);
		} else if (*cmd) {
			fprintf(stderr, "gui script: unknown command '%s'\n", cmd);
		}
		if (win <= nitems && items[win - 1].open)
			draw_window(win);
	}
}

#include "accessibility.h"

/* ------------------------------------------------------------- web pages */

/* A page (`use web`, with `use gui`) is drawn by WebKit off screen, in WPE
 * (WebKit for things without a desktop of their own): the web library
 * hands each one in as a CbyPageSource (page_source.h), and the window
 * shows its picture and passes on the mouse and the keys. The web library
 * finds these functions by name, as gtk's are found for the gtk one. */

int64_t cby_gui_add_page(int64_t box, void *source)
{
	CbyPageSource *src = source;
	if (!src || src->magic != CBY_PAGE_MAGIC)
		fail("%s", "add_page needs a page (use web)");
	int64_t id = add_to(box, K_PAGE, "");
	items[id - 1].page = src;
	items[id - 1].page_shown = items[id - 1].page_focus = -1;   /* (told at once, either way) */
	page_pump = src->pump;
	return id;
}

/* the item given the keys (a page, focused by the program) */
void cby_gui_focus_item(int64_t id)
{
	if (id < 1 || id > nitems || !takes_focus(id))
		return;
	set_focus(items[id - 1].win, id);
	dirty(id);
}

/* another, in the same row or column as the item id (a page a page
 * opened: a sign-in's pop-up) */
int64_t cby_gui_add_page_beside(int64_t id, void *source)
{
	if (id < 1 || id > nitems || !items[id - 1].parent)
		return 0;
	return cby_gui_add_page(items[id - 1].parent, source);
}

/* a page taken out of its window (a tab closed): never drawn again */
void cby_gui_remove_page(int64_t id)
{
	Item *it = item(id, K_PAGE);
	it->page = NULL;
	it->hidden = 1;
	if (it->vtex && it->vtex_r == renderer)
		SDL_DestroyTexture(it->vtex);
	it->vtex = NULL;
	if (it->parent) {
		Item *p = &items[it->parent - 1];
		for (int i = 0; i < p->nkids; i++)
			if (p->kids[i] == id) {
				memmove(p->kids + i, p->kids + i + 1, sizeof *p->kids * (size_t)(p->nkids - i - 1));
				p->nkids--;
				break;
			}
	}
	Item *w = &items[it->win - 1];
	if (w->popup == id)
		w->popup = 0;
	if (w->focus == id)
		w->focus = 0;
	if (w->hover == id)
		w->hover = 0;
	if (w->pressed == id) {
		w->pressed = 0;
		w->dragging = 0;
	}
	w->dirty = 1;
}

int64_t cby_gui_window_of(int64_t id) { return id >= 1 && id <= nitems ? items[id - 1].win : 0; }

/* a window's own on a Mac (its NSWindow), for a page laid over it there
 * (runtime/webview_mac.m). NULL elsewhere, or for a window not on the
 * screen (one run by a test script, drawn off screen) */
void *cby_gui_window_native(int64_t win)
{
	if (win < 1 || win > nitems || !items[win - 1].sw)
		return NULL;
#ifdef __APPLE__
	return SDL_GetPointerProperty(SDL_GetWindowProperties(items[win - 1].sw), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL);
#else
	return NULL;
#endif
}

/* a Cabby handler called, as the gui library's own are (0 for the window:
 * one not of any window's, as a download's; every window drawn again) */
void cby_gui_call(void *obj, void *fn, int64_t win)
{
	Handler h = { obj, fn };
	if (win) {
		call(h, win);
		return;
	}
	if (fn)
		invoke(h);
	for (int64_t i = 1; i <= nitems; i++)
		if (items[i - 1].kind == K_WINDOW)
			items[i - 1].dirty = 1;
}

/* a page's own drop-down list (a <select>): its choices (off: those that
 * can't be chosen, as a group's heading), dropping from x, y, w, h on the
 * page. The page hears which was chosen (-1: none) */
void cby_gui_page_menu(int64_t id, const char *const *labels, const char *off, int n, int selected, int x, int y, int w,
		       int h)
{
	Item *it = item(id, K_PAGE);
	for (int i = 0; i < it->nopts; i++)
		free(it->opts[i]);
	free(it->opts);
	free(it->page_off);
	it->opts = calloc((size_t)(n > 0 ? n : 1), sizeof *it->opts);
	it->page_off = calloc((size_t)(n > 0 ? n : 1), 1);
	for (int i = 0; i < n; i++) {
		it->opts[i] = strdup(labels[i] ? labels[i] : "");
		it->page_off[i] = off ? off[i] : 0;
	}
	it->nopts = n;
	it->selected = selected;
	it->menu_x = x;
	it->menu_y = y;
	it->menu_w = w;
	it->menu_h = h;
	int64_t win = it->win;
	if (items[win - 1].popup)
		close_popup(win);
	if (n > 0)
		open_popup(win, id);
	else if (it->page)
		it->page->chosen(it->page->self, -1);
}

/* the page's list closed by the page itself (it went elsewhere) */
void cby_gui_page_menu_close(int64_t id)
{
	Item *it = item(id, K_PAGE);
	if (items[it->win - 1].popup == id) {
		items[it->win - 1].popup = 0;
		items[it->win - 1].dirty = 1;
	}
}

/* a page's alert (ask 0: a message), or its question (ask 1: OK or
 * Cancel), over the window: the page hears the answer */
void cby_gui_page_dialog(int64_t id, int ask, const char *text)
{
	Item *it = item(id, K_PAGE);
	it->page_asking = 1;
	if (!ask) {
		cby_gui_show_message(it->win, text);
		return;
	}
	cby_gui_ask(it->win, text, &page_tag, (void *)(intptr_t)id);
}

/* a page's file picker (an <input type=file>): the page hears the file */
void cby_gui_page_file(int64_t id)
{
	Item *it = item(id, K_PAGE);
	it->page_asking = 2;
	file_dialog(it->win, D_OPEN, NULL, &page_tag, (void *)(intptr_t)id);
}

static void page_answered(int64_t id, int64_t win, int yes)
{
	if (id < 1 || id > nitems || items[id - 1].kind != K_PAGE || !items[id - 1].page)
		return;
	Item *it = &items[id - 1];
	if (it->page_asking == 2)
		it->page->file(it->page->self, yes && items[win - 1].chosen ? items[win - 1].chosen : NULL);
	else if (it->page_asking == 3)
		it->page->prompted(it->page->self, yes ? (items[win - 1].dialog_input ? items[win - 1].dialog_input : "") : NULL);
	else
		it->page->answered(it->page->self, yes);
}

/* a page's prompt: a question answered in words (initial: what's in its
 * field to begin with); the page hears the words, or NULL (cancelled) */
void cby_gui_page_prompt(int64_t id, const char *text, const char *initial)
{
	Item *it = item(id, K_PAGE);
	it->page_asking = 3;
	int64_t win = it->win;
	set_str(&items[win - 1].dialog_input, initial ? initial : "");
	if (scripted()) {
		pending.kind = D_PROMPT;
		pending.h = (Handler){ &page_tag, (void *)(intptr_t)id };
		pending.win = win;
		return;
	}
	open_dialog(win, D_PROMPT, text, (Handler){ &page_tag, (void *)(intptr_t)id });
	if (items[win - 1].sw)
		start_typing(items[win - 1].sw);
}

/* the clipboard's text, for a page to paste ("" when there's none) */
const char *cby_gui_page_clipboard(void)
{
	cby_gui_clipboard_length();
	return clip_text ? clip_text : "";
}

/* the mouse pointer's shape: the page's over it, the usual elsewhere */
static void pointer_shape(int shape)
{
	static SDL_Cursor *made[SDL_SYSTEM_CURSOR_COUNT];
	static int now = -1;
	if (shape < 0 || shape >= SDL_SYSTEM_CURSOR_COUNT || shape == now || scripted())
		return;
	if (!made[shape])
		made[shape] = SDL_CreateSystemCursor((SDL_SystemCursor)shape);
	if (made[shape]) {
		SDL_SetCursor(made[shape]);
		now = shape;
	}
}

/* the shape a page wants (by CSS's names, as WebKit gives them) */
void cby_gui_page_cursor(int64_t id, const char *name)
{
	static const struct { const char *name; SDL_SystemCursor shape; } shapes[] = {
		{ "pointer", SDL_SYSTEM_CURSOR_POINTER }, { "text", SDL_SYSTEM_CURSOR_TEXT },
		{ "vertical-text", SDL_SYSTEM_CURSOR_TEXT }, { "wait", SDL_SYSTEM_CURSOR_WAIT },
		{ "progress", SDL_SYSTEM_CURSOR_PROGRESS }, { "crosshair", SDL_SYSTEM_CURSOR_CROSSHAIR },
		{ "cell", SDL_SYSTEM_CURSOR_CROSSHAIR }, { "move", SDL_SYSTEM_CURSOR_MOVE },
		{ "grab", SDL_SYSTEM_CURSOR_MOVE }, { "grabbing", SDL_SYSTEM_CURSOR_MOVE },
		{ "all-scroll", SDL_SYSTEM_CURSOR_MOVE }, { "not-allowed", SDL_SYSTEM_CURSOR_NOT_ALLOWED },
		{ "no-drop", SDL_SYSTEM_CURSOR_NOT_ALLOWED }, { "ew-resize", SDL_SYSTEM_CURSOR_EW_RESIZE },
		{ "col-resize", SDL_SYSTEM_CURSOR_EW_RESIZE }, { "e-resize", SDL_SYSTEM_CURSOR_E_RESIZE },
		{ "w-resize", SDL_SYSTEM_CURSOR_W_RESIZE }, { "ns-resize", SDL_SYSTEM_CURSOR_NS_RESIZE },
		{ "row-resize", SDL_SYSTEM_CURSOR_NS_RESIZE }, { "n-resize", SDL_SYSTEM_CURSOR_N_RESIZE },
		{ "s-resize", SDL_SYSTEM_CURSOR_S_RESIZE }, { "nesw-resize", SDL_SYSTEM_CURSOR_NESW_RESIZE },
		{ "ne-resize", SDL_SYSTEM_CURSOR_NE_RESIZE }, { "sw-resize", SDL_SYSTEM_CURSOR_SW_RESIZE },
		{ "nwse-resize", SDL_SYSTEM_CURSOR_NWSE_RESIZE }, { "nw-resize", SDL_SYSTEM_CURSOR_NW_RESIZE },
		{ "se-resize", SDL_SYSTEM_CURSOR_SE_RESIZE },
	};
	Item *it = item(id, K_PAGE);
	it->page_cursor = SDL_SYSTEM_CURSOR_DEFAULT;
	for (size_t i = 0; i < sizeof shapes / sizeof *shapes; i++)
		if (name && strcmp(name, shapes[i].name) == 0)
			it->page_cursor = shapes[i].shape;
	if (items[it->win - 1].hover == id)
		pointer_shape(it->page_cursor);
}

static unsigned mod_bits(SDL_Keymod m)
{
	return ((m & SDL_KMOD_CTRL) ? CBY_PAGE_CTRL : 0) | ((m & SDL_KMOD_SHIFT) ? CBY_PAGE_SHIFT : 0) |
	       ((m & SDL_KMOD_ALT) ? CBY_PAGE_ALT : 0) | ((m & SDL_KMOD_GUI) ? CBY_PAGE_META : 0);
}

static int page_focused(int64_t win)
{
	int64_t id = items[win - 1].focus;
	return id && items[id - 1].kind == K_PAGE && items[id - 1].page && usable(id);
}

static void page_mouse(int64_t id, int what, double mx, double my, int button)
{
	Item *it = &items[id - 1];
	if (!it->page)
		return;
	unsigned held = (unsigned)CBY_PAGE_BUTTON1 << (button > 0 ? button - 1 : 0);
	/* (the buttons held as they are after it: as Wayland tells them, and
	 * WebKit expects, a button let go isn't held in its own letting go) */
	if (what == CBY_PAGE_DOWN) {
		if (takes_focus(id))
			set_focus(it->win, id);
		it = &items[id - 1];
		it->page_mods |= held;
		it->page_click_x = (int)(mx - it->x);
		it->page_click_y = (int)(my - it->y);
	} else if (what == CBY_PAGE_UP) {
		it->page_mods &= ~held;
	}
	pointer_shape(what == CBY_PAGE_LEAVE ? SDL_SYSTEM_CURSOR_DEFAULT : it->page_cursor);
	double x = what == CBY_PAGE_LEAVE ? -1 : mx - it->x, y = what == CBY_PAGE_LEAVE ? -1 : my - it->y;
	it->page->pointer(it->page->self, what, x, y, button, mod_bits(SDL_GetModState()) | it->page_mods,
			  what == CBY_PAGE_DOWN && button == 1 ? clicks : 1);
}

/* Linux's number for the key (evdev's, plus 8, as X numbers keys) */
static uint32_t page_keycode(SDL_Scancode sc)
{
	static const unsigned char letters[26] = { 30, 48, 46, 32, 18, 33, 34, 35, 23, 36, 37, 38, 50,
						   49, 24, 25, 16, 19, 31, 20, 22, 47, 17, 45, 21, 44 };
	static const unsigned char from40[] = { 28, 1, 14, 15, 57, 12, 13, 26, 27, 43, 43, 39, 40, 41, 51, 52, 53, 58,
						59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 87, 88, 99, 70, 119, 110, 102, 104,
						111, 107, 109, 106, 105, 108, 103, 69, 98, 55, 74, 78, 96, 79, 80, 81, 75,
						76, 77, 71, 72, 73, 82, 83, 86, 127 };
	static const unsigned char mods[8] = { 29, 42, 56, 125, 97, 54, 100, 126 };
	unsigned e = 0;
	if (sc >= 4 && sc <= 29)
		e = letters[sc - 4];
	else if (sc >= 30 && sc <= 39)
		e = sc == 39 ? 11 : sc - 30 + 2;
	else if (sc >= 40 && sc < 40 + (int)sizeof from40)
		e = from40[sc - 40];
	else if (sc >= 224 && sc <= 231)
		e = mods[sc - 224];
	return e ? e + 8 : 0;
}

/* X's name for the key, as the layout makes it with Shift (and AltGr) held */
static uint32_t page_keysym(SDL_Keycode k, SDL_Scancode sc, SDL_Keymod mods)
{
	SDL_Keycode shifted = sc ? SDL_GetKeyFromScancode(sc, mods, false) : k;
	if (shifted != SDLK_UNKNOWN)
		k = shifted;
	if (!(k & SDLK_SCANCODE_MASK)) {
		switch (k) {
		case SDLK_RETURN: return 0xff0d;
		case SDLK_BACKSPACE: return 0xff08;
		case SDLK_TAB: return (mods & SDL_KMOD_SHIFT) ? 0xfe20 : 0xff09;   /* (Shift+Tab: ISO_Left_Tab) */
		case SDLK_ESCAPE: return 0xff1b;
		case SDLK_DELETE: return 0xffff;
		}
		if ((k >= 0x20 && k < 0x7f) || (k >= 0xa0 && k <= 0xff))
			return (uint32_t)k;
		return k ? 0x01000000u | (uint32_t)k : 0;
	}
	if (k >= SDLK_F1 && k <= SDLK_F12)
		return 0xffbe + (uint32_t)(k - SDLK_F1);
	if (k >= SDLK_KP_1 && k <= SDLK_KP_9)
		return 0xffb1 + (uint32_t)(k - SDLK_KP_1);
	switch (k) {
	case SDLK_LEFT: return 0xff51;
	case SDLK_UP: return 0xff52;
	case SDLK_RIGHT: return 0xff53;
	case SDLK_DOWN: return 0xff54;
	case SDLK_HOME: return 0xff50;
	case SDLK_END: return 0xff57;
	case SDLK_PAGEUP: return 0xff55;
	case SDLK_PAGEDOWN: return 0xff56;
	case SDLK_INSERT: return 0xff63;
	case SDLK_LCTRL: return 0xffe3;
	case SDLK_RCTRL: return 0xffe4;
	case SDLK_LSHIFT: return 0xffe1;
	case SDLK_RSHIFT: return 0xffe2;
	case SDLK_LALT: return 0xffe9;
	case SDLK_RALT: return 0xffea;
	case SDLK_LGUI: return 0xffeb;
	case SDLK_RGUI: return 0xffec;
	case SDLK_CAPSLOCK: return 0xffe5;
	case SDLK_NUMLOCKCLEAR: return 0xff7f;
	case SDLK_SCROLLLOCK: return 0xff14;
	case SDLK_PAUSE: return 0xff13;
	case SDLK_PRINTSCREEN: return 0xff61;
	case SDLK_APPLICATION: return 0xff67;
	case SDLK_KP_ENTER: return 0xff8d;
	case SDLK_KP_0: return 0xffb0;
	case SDLK_KP_PERIOD: return 0xffae;
	case SDLK_KP_DIVIDE: return 0xffaf;
	case SDLK_KP_MULTIPLY: return 0xffaa;
	case SDLK_KP_MINUS: return 0xffad;
	case SDLK_KP_PLUS: return 0xffab;
	}
	return 0;
}

/* Typing. A key that makes a character (no Ctrl, Alt or Super with it)
 * isn't handed on at once: it waits for the text it makes, which the
 * keyboard's layout, a dead key (´ then e: é) or an input method (Chinese,
 * Japanese) decides, and goes to the page as that character's key. Text
 * with no key of its own (an input method's word) goes as a key a
 * character. A key's letting go is the same key as its press. */
static struct {
	int64_t id;
	SDL_Scancode sc;
	uint32_t code;
	unsigned mods;
} page_waiting;                                    /* (id 0: none) */
static uint32_t page_sent[SDL_SCANCODE_COUNT];     /* the keysym each key held went as */
static uint32_t page_last_sent;                    /* (one sent at once, whose text may follow too: AltGr's) */

static int page_key_makes_text(uint32_t sym, SDL_Keymod mods)
{
	int character = (sym >= 0x20 && sym < 0x7f) || (sym >= 0xa0 && sym <= 0xff) || (sym & 0xff000000u) == 0x01000000u;
	return character && !(mods & (SDL_KMOD_CTRL | SDL_KMOD_GUI | SDL_KMOD_LALT));
}

static void page_key(int64_t id, int down, SDL_Keycode k, SDL_Keymod mods)
{
	Item *it = &items[id - 1];
	if (!it->page)
		return;
	SDL_Scancode sc = key_scancode < SDL_SCANCODE_COUNT ? key_scancode : SDL_SCANCODE_UNKNOWN;
	uint32_t code = page_keycode(sc);
	if (!down) {
		uint32_t was = page_sent[sc];
		if (page_waiting.id == id && page_waiting.sc == sc)
			page_waiting.id = 0;   /* (it made no text: nothing went) */
		if (was) {
			page_sent[sc] = 0;
			it->page->key(it->page->self, 0, was, code, mod_bits(mods));
		}
		return;
	}
	uint32_t sym = page_keysym(k, sc, key_mod);
	if (!sym)
		return;
	if (page_key_makes_text(sym, key_mod)) {
		page_waiting.id = id;
		page_waiting.sc = sc;
		page_waiting.code = code;
		page_waiting.mods = mod_bits(mods);
		return;
	}
	page_sent[sc] = sym;
	page_last_sent = sym;
	it->page->key(it->page->self, 1, sym, code, mod_bits(mods));
}

static uint32_t keysym_of_character(uint32_t c)
{
	return (c >= 0x20 && c < 0x7f) || (c >= 0xa0 && c <= 0xff) ? c : 0x01000000u | c;
}

static void page_text(int64_t id, const char *text)
{
	Item *it = &items[id - 1];
	if (!it->page)
		return;
	const char *rest = text;
	uint32_t c = SDL_StepUTF8(&rest, NULL);
	if (!c)
		return;
	uint32_t sym = keysym_of_character(c);
	if (page_waiting.id == id) {
		/* its first character, as the key that made it (let go when the
		 * key is) */
		page_sent[page_waiting.sc] = sym;
		it->page->key(it->page->self, 1, sym, page_waiting.code, page_waiting.mods);
		page_waiting.id = 0;
	} else if (page_last_sent != sym) {
		rest = text;   /* (no key of its own: all of it put in at once) */
	}
	page_last_sent = 0;
	if (*rest)
		it->page->insert(it->page->self, rest);
}

static void draw_page(Item *it)
{
	CbyPageSource *p = it->page;
	if (!p)
		return;
	double scale = items[it->win - 1].density > 0 ? items[it->win - 1].density : 1;
	if (p->place) {
		/* (a view over the window: only where it is) */
		p->place(p->self, (int)lround(it->x * scale), (int)lround(it->y * scale), (int)lround(it->w * scale),
			 (int)lround(it->h * scale));
		return;
	}
	if (it->w != it->page_w || it->h != it->page_h || scale != it->page_scale) {
		it->page_w = it->w;
		it->page_h = it->h;
		it->page_scale = scale;
		p->resize(p->self, it->w, it->h, scale);
	}
	int w = 0, h = 0;
	const uint8_t *px = p->picture(p->self, &w, &h);
	if (!px || w < 1 || h < 1) {
		fill_rect(it->x, it->y, it->w, it->h, (SDL_FColor){ 1, 1, 1, 1 });   /* (a page not yet drawn: blank) */
		return;
	}
	if (it->vtex && (it->vtex_r != renderer || it->vtw != w || it->vth != h)) {
		if (it->vtex_r == renderer)
			SDL_DestroyTexture(it->vtex);
		it->vtex = NULL;
	}
	if (!it->vtex) {
		it->vtex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
		it->vtex_r = renderer;
		it->vtw = w;
		it->vth = h;
		it->vserial = -1;
		if (it->vtex)
			SDL_SetTextureBlendMode(it->vtex, SDL_BLENDMODE_NONE);
	}
	int64_t serial = p->serial(p->self);
	if (it->vtex && serial != it->vserial) {
		SDL_UpdateTexture(it->vtex, NULL, px, w * 4);
		it->vserial = serial;
	}
	if (it->vtex) {
		/* (its picture as WebKit drew it, at the size it was drawn for:
		 * while the window's being made bigger, a moment too small) */
		SDL_FRect r = { (float)it->x, (float)it->y, (float)(w / scale), (float)(h / scale) };
		if (r.w < it->w || r.h < it->h)
			fill_rect(it->x, it->y, it->w, it->h, (SDL_FColor){ 1, 1, 1, 1 });
		SDL_FRect clip = r;
		if (clip.w > it->w)
			clip.w = (float)it->w;
		if (clip.h > it->h)
			clip.h = (float)it->h;
		SDL_FRect src = { 0, 0, (float)(clip.w * scale), (float)(clip.h * scale) };
		SDL_RenderTexture(renderer, it->vtex, &src, &clip);
	}
	/* an input method's word, still being composed: by where the page was
	 * clicked (its field, most likely), underlined, and its choices there */
	Item *wi = &items[it->win - 1];
	if (wi->focus == id_of(it)) {
		double cx = it->x + it->page_click_x, cy = it->y + it->page_click_y + 14;
		if (cx > it->x + it->w - 40)
			cx = it->x + it->w - 40;
		if (cy > it->y + it->h - FIELD_H)
			cy = it->y + it->h - FIELD_H;
		if (composing && composing[0] && composing_win == it->win) {
			double tw_ = tw(composing);
			boxed(cx, cy, tw_ + 16, FIELD_H, RADIUS, C_ACCENT, C_FIELD, 1);
			draw_text(uifont(), UI_SIZE, cx + 8, cy + (FIELD_H - lh()) / 2, composing, C_TEXT);
			fill_rect(cx + 8, cy + FIELD_H - 9, tw_, 1, C_TEXT);
		}
		tell_input_area(wi, cx, cy, FIELD_H, cx);
	}
}

/* each of the window's pages told at once whether it has the keys (before
 * the keys that follow a click go to it) */
static void page_tell_focus(int64_t id)
{
	Item *it = &items[id - 1];
	Item *w = &items[it->win - 1];
	int f = it->page_shown == 1 && w->focus == id && (w->has_keys || scripted());
	if (f != it->page_focus) {
		it->page_focus = f;
		it->page->focus(it->page->self, f);
	}
}

static void pages_focus_now(int64_t win)
{
	for (int64_t id = 1; id <= nitems; id++)
		if (items[id - 1].kind == K_PAGE && items[id - 1].page && items[id - 1].win == win)
			page_tell_focus(id);
}

/* GLib's loop turned for WebKit, and each page told whether it's shown and
 * has the keys, and drawn again when its picture's changed. True while
 * there are pages (so the window keeps looking). */
static int pages_tick(void)
{
	if (!page_pump)
		return 0;
	/* (a key that made no text by now: a dead key, or one an input method
	 * took; it goes nowhere) */
	page_waiting.id = 0;
	page_last_sent = 0;
	page_pump();
	for (int64_t id = 1; id <= nitems; id++) {
		if (items[id - 1].kind != K_PAGE || !items[id - 1].page)
			continue;
		CbyPageSource *p = items[id - 1].page;
		int64_t win = items[id - 1].win;
		Item *w = &items[win - 1];
		int on = w->open && !w->closing && !w->destroyed && shown(id);
		if (p->place && (w->popup || w->dialog))
			on = 0;   /* (a view over the window would hide its menu) */
		if (p->place && on)
			for (int f = 0; f < w->nfloats; f++) {
				Item *fl = &items[w->floats[f] - 1], *pg = &items[id - 1];
				if (!fl->hidden && fl->x < pg->x + pg->w && pg->x < fl->x + fl->w && fl->y < pg->y + pg->h &&
				    pg->y < fl->y + fl->h)
					on = 0;   /* (nor a canvas floating over it) */
			}
		if (on != items[id - 1].page_shown) {
			items[id - 1].page_shown = on;
			p->shown(p->self, on);
		}
		page_tell_focus(id);
		if (on && p->serial(p->self) != items[id - 1].vserial)
			dirty(id);
	}
	return 1;
}
