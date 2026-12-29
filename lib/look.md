# look — the suite's one look

```cabby
use look
```

The look Cabpatch's programs share: cabbar, CabRider, Cabemu, CabRead, CabLife, CabTune, CabBus and the rest draw their windows with it, so they look as one. They change as one when the desktop's look does: Cabpatch's Cabby style (cards apart, rounded), its minimal style (one square window), and a light or dark scheme.

Its colors and sizes are the look's own (`gui.look_value`, read from the look file that Cabpatch and Cabsettings write, `~/.config/cabby/look`, or `CABBY_LOOK`). So a program drawn with them follows the desktop without asking. They are read again when the file changes.

```cabby
use look

object viewer : gui.window {
	gui.canvas C

	void build {
		set_background "transparent"
		C = add_canvas 0, 0
		C.on_draw draw
	}

	void draw {
		C.fill_with look.window_fill                  // the desktop between the cards
		double W = (double)C.width
		look.card_at C, 0.0, 0.0, W, 56.0             // a card along the top
		look.icon C, "search", 16.0, 16.0, 24.0, SUBTEXT
		look.button C, W - 116.0, 12.0, 100.0, "Open", ACCENT, ON_ACCENT
		C.set_color TEXT
		C.write 52.0, 18.0, look.fitted(C, "A long title cut short to fit", W - 180.0)
	}
}
```

## Colors

Each is the look's color by name (`"@card"` and the like), so `C.set_color CARD` draws in whatever the look's card color is now.

| | |
|---|---|
| `DESKTOP` | the desktop, behind the cards |
| `CARD` | a card |
| `BORDER` | a card's edge; a control under the pointer |
| `TRACK` | a slider's track; a switch that's off |
| `FIELD` | a box to type in, inside a card; a button |
| `TEXT`, `SUBTEXT` | text; text that says less |
| `FAINT` | what can't be used now (Forward with nowhere to go) |
| `ACCENT` | the one accent: what's chosen, what's on |
| `ON_ACCENT` | text and icons on the accent |
| `GOOD`, `NEEDS_YOU`, `DANGER`, `WARM` | done or well; wants a look; can't be undone; a warning |

## Sizes

| | |
|---|---|
| `double look.card_radius`, `double look.control_radius` | a card's corners, a control's |
| `double look.gap`, `int look.gap_px` | the gap between cards |
| `bool look.cards` | whether a window's parts are cards apart (Cabby style) or one window, its parts with lines between (minimal) |
| `str look.window_fill` | what a window's filled with under its cards: nothing when they're apart (the desktop shows), the look's background when it's one |
| `BAR_HEIGHT`, `ISLAND_HEIGHT` | cabbar's panel, and its islands |
| `LINE` | an icon's lines, at 24 points |

## Drawing

| | |
|---|---|
| `void look.card_at gui.canvas &C, double X, double Y, double Width, double Height` | A card: its color, its edge, its corners. |
| `void look.card_edged gui.canvas &C, double X, double Y, double Width, double Height, const str &Edge` | A card with an edge of its own color (`ACCENT` for the one with the keys). In the minimal style, no card is lit. |
| `void look.button gui.canvas &C, double X, double Y, double Width, const str &Words, const str &Fill, const str &Ink` | A button, 32 high: `Fill` behind, `Ink` the words. |
| `void look.switch gui.canvas &C, double X, double Y, bool On` | A switch, 36 by 20. |
| `void look.hover gui.canvas &C, double X, double Y, double Width, double Height` | What the mouse is over, lit: drawn over a button, row or tab once it's drawn (the look's words' colour, faint, so it shows on dark and light looks). Keep which part the mouse is over in `on_mouse_move` (the mouse leaving gives -1, -1) and draw this over it, so every clickable thing shows it's clickable. |
| `void look.hover_round gui.canvas &C, double X, double Y, double Radius` | The same, round, for a round button. |
| `void look.caps_lock_sign gui.canvas &C, double X, double Y, double Size` | The sign that Caps Lock is on: an arrow up in a rounded square, in the needs-you color, Size square. Drawn at the end of a password's box while it's typed in and `gui.caps_lock` (a text box for a password draws it itself). |
| `void look.icon gui.canvas &C, const str &Name, double X, double Y, double Size, const str &Color` | An icon by name, in a `Size` square, its lines one weight. |
| `str look.icon_path const str &Name` | An icon's SVG path data, on a 24-point square (`""` for a name that isn't one). |
| `void look.write_centered gui.canvas &C, double X, double Y, const str &Text` | Text with its middle at `X`. |
| `str look.fitted gui.canvas &C, const str &Text, double Width` | Text cut short with "…" to fit `Width`, in the font set now (never inside a letter). |

## A box typed into, on a canvas

`look.text_box` is a box typed into that a program draws on its own
canvas (an address bar, a search, a name being changed), working as a
text box does: the caret put where it's clicked; the words chosen by
dragging across them, or with Shift and the arrows, Home and End; a
double click choosing all of them; Ctrl+A, Ctrl+C, Ctrl+X and Ctrl+V;
what's typed taking the place of what's chosen; and its words moved
along to keep the caret in sight when they're longer than the box. Every
Cabby app's boxes use it, so they all work the same way. (A program with
`use gtk` has `use gtklook`, the same library made for GTK's canvases.) The program
draws the box round it, and hands it the canvas's clicks, moves, releases
and keys:

| | |
|---|---|
| `str Text`, `long Caret`, `long Anchor` | its words; where what's typed goes, a byte of them; the other end of what's chosen (-1, or `Caret`: nothing) |
| `bool Secret` | a password's: drawn as dots, and not copied |
| `str Dot` | each letter's dot, a password's: `"•"` to begin with (`"●"`, bigger, as Cabgreet's and the lock screen's are) |
| `double Size` | the font's size in pixels, as the program set it (14 to begin with): the caret's height |
| `void set const str &Words` | its words, the caret at their end |
| `void choose_all` | all of it chosen: a box opened to be typed over |
| `str chosen_text const` | what's chosen (`""`: nothing) |
| `void insert const str &Words` | words put in at the caret, in place of what's chosen |
| `void draw gui.canvas &C, double X, double Y, double Width, double Height, bool Focused` | its words, in the canvas's font and color as they're set, at `X`, `Y`, in `Width` by `Height` (in its middle, up and down); lit where chosen, and with a caret, while `Focused`. Only in `on_draw`. |
| `bool press double X, double Y, int Clicks` | a click on the canvas there: whether it was in the box. The caret's put there (with Shift held: what's chosen goes to there); 2 clicks: all of it chosen. |
| `bool drag double X` | the mouse moved, its button held since a press in it: what's chosen goes to there. Whether it did. |
| `void release` | the button let go |
| `bool Wrap` | its words over several lines (a message being written), from the top of the box: a tap puts the caret there, Up and Down move a line, Shift chooses across lines; `str Ink` is its words' colour, and a line more shows as the caret goes past the foot |
| `int Showing` | (with `Wrap`) how many of its lines showed, as it was last drawn |
| `int rows_for gui.canvas &C, double Width` | (with `Wrap`) how many lines its words take, that wide, in the canvas's font: to size the box. Only in `on_draw`. |
| `bool drag_to double X, double Y` | as `drag`, for a box of several lines: dragged above its top or below its foot, its lines scroll on, a line at a time |
| `bool scroll int N` | (with `Wrap`) its lines scrolled by `N` (more than 0: to those below), as a finger drawn up it: `true` if they moved. They stay where they're put until the caret moves. |
| `bool key const str &Key` | a key, as the canvas's `key` names it: whether it took it (what's typed, the arrows, Home and End, Backspace and Delete, Ctrl+A, C, X, V and Ctrl+Backspace). Enter, Escape, Tab and the rest it leaves to the program. |

<!-- gui: wait 50; press 1 25 40; key x; key end; key shift+left; key shift+left; key Z; key ctrl+a; key ctrl+c; key end; key ctrl+v; close -->
```cabby
use gui
use look

object search : gui.window {
	gui.canvas C
	look.text_box Field

	void build {
		set_size 360, 80
		C = add_canvas 0, 0
		C.on_draw draw
		C.on_click clicked
		C.on_mouse_move moved
		C.on_release released
		C.on_key keyed
		Field.set "hello world"
	}

	void draw {
		C.fill_with "white"
		C.set_font "Sans 14"
		C.set_color "black"
		Field.draw C, 20.0, 25.0, 200.0, 30.0, true
	}

	void clicked {
		if Field.press((double)C.mouse_x, (double)C.mouse_y, C.clicks) {
			C.redraw
		}
	}

	void moved {
		if Field.drag((double)C.mouse_x) {
			C.redraw
		}
	}

	void released {
		Field.release
	}

	void keyed {
		if Field.key C.key {
			println Field.Text
			C.redraw
		}
	}
}

int main {
	search S
	S.run
	return 0
}
```

```text
hxello world
hxello world
hxello world
hxello world
hxello worZ
hxello worZ
hxello worZ
hxello worZ
hxello worZhxello worZ
```

## Time

| | |
|---|---|
| `long look.now_ms` | Now, in milliseconds. |
| `bool look.settled long Since` | Whether a window shown at `Since` should take keys yet: not in its first moment, while keys from the shortcut that showed it may still come. |

## Icons

`overview`, `launcher`, `keyboard`, `bell`, `wifi`, `bluetooth`, `volume`, `muted`, `brightness`, `battery`, `settings`, `power`, `reboot`, `logout`, `lock`, `quiet`, `zoom in`, `zoom out`, `sidebar`, `fit width`, `fit page`, `open`, `search`, `printer`, `screen`, `music`, `play`, `pause`, `next`, `previous`, `close`, `folder`, `file`, `doc`, `image`, `audio`, `video`, `archive`, `code`, `home`, `downloads`, `trash`, `network`, `computer`, `check`, `up`, `down`, `left`, `right`, `plus`, `sun`, `partly`, `cloud`, `fog`, `rain`, `snow`, `storm`, `refresh`, `terminal`, `write`, `reply`, `reply_all`, `forward`, `inbox`, `send`, `drafts`, `junk`, `paperclip`, `sync`, `account`, `looks`, `rules`, `camera`, `mouse`, `person`, `warning`, `zoom-in`, `zoom-out`, `turn-left`, `turn-right`, `copy`, `info`, `expand`, `shrink`

Each is drawn with lines, on a 24-point square, like the rest. A program wanting one more draws its own path with `C.path`, or adds it here, so every program has it.
