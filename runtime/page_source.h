/* page_source.h — a web page, as something to show: what the web library
 * for gui windows (runtime/webview.c built on WPE WebKit, `use web` with
 * `use gui`) hands a window (the gui library's page item, runtime/gui.c),
 * so that neither needs the other to be linked. The window asks it for
 * the picture to show, tells it its size, and passes on the mouse and the
 * keys; the page is drawn by WebKit, off screen.
 *
 * The window finds nothing else of WebKit's: GLib's own loop, which WebKit
 * runs on, is turned by pump, from the window's. */
#ifndef CABBY_PAGE_SOURCE_H
#define CABBY_PAGE_SOURCE_H

#include <stdint.h>

#define CBY_PAGE_MAGIC 0x43425750u   /* "CBWP" */

/* what the mouse did: as WPE's own events are numbered */
enum { CBY_PAGE_DOWN = 1, CBY_PAGE_UP = 2, CBY_PAGE_MOVE = 3, CBY_PAGE_ENTER = 4, CBY_PAGE_LEAVE = 5 };

/* the keys held: as WPE's modifiers are numbered */
enum { CBY_PAGE_CTRL = 1, CBY_PAGE_SHIFT = 2, CBY_PAGE_ALT = 4, CBY_PAGE_META = 8, CBY_PAGE_BUTTON1 = 256 };

typedef struct CbyPageSource {
	uint32_t magic;
	void *self;
	/* GLib's loop turned, without waiting (the same for every page) */
	void (*pump)(void);
	/* the picture now: w * h * 4 bytes, ARGB8888 (B, G, R, A in memory),
	 * no gaps between rows; NULL before there's one. w and h are in the
	 * screen's own pixels (its size times the scale). */
	const uint8_t *(*picture)(void *self, int *w, int *h);
	/* changes when the picture does */
	int64_t (*serial)(void *self);
	/* its size in the window (as the window measures), and the screen's scale */
	void (*resize)(void *self, int w, int h, double scale);
	/* shown or not (a tab behind another isn't drawn at all) */
	void (*shown)(void *self, int on);
	void (*focus)(void *self, int in);
	/* the mouse, at x, y in the page: button 1 left, 2 middle, 3 right */
	void (*pointer)(void *self, int what, double x, double y, int button, unsigned mods, int clicks);
	/* the wheel: steps, up and right positive */
	void (*scroll)(void *self, double x, double y, double dx, double dy, unsigned mods);
	/* a key: keysym is X's (XKB's) name for it, as the layout makes it with
	 * the keys held; keycode the key's own number (Linux's, plus 8) */
	void (*key)(void *self, int down, uint32_t keysym, uint32_t keycode, unsigned mods);
	/* answers to what the page asked the window (cby_gui_page_menu,
	 * cby_gui_page_dialog, cby_gui_page_file): the choice from its
	 * drop-down list (-1: none), yes or no to its question, the file
	 * chosen (NULL: none) */
	void (*chosen)(void *self, int index);
	void (*answered)(void *self, int yes);
	void (*file)(void *self, const char *path);
	/* the words its prompt was answered with (cby_gui_page_prompt; NULL:
	 * cancelled) */
	void (*prompted)(void *self, const char *text);
	/* text put in where the page's cursor is, all at once (an input
	 * method's word: one change to the field, not a key a character) */
	void (*insert)(void *self, const char *text);
	/* NULL, for a page the window draws (WPE's). Otherwise the page is a
	 * view of the system's own, over the window (Android's WebView): it's
	 * told its place, in the screen's pixels, each time the window's drawn,
	 * and picture gives nothing. It can't be drawn over, so while the
	 * window shows a menu or a dialog of its own it's told it isn't shown. */
	void (*place)(void *self, int x, int y, int w, int h);
} CbyPageSource;

#endif
