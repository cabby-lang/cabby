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
| `void look.caps_lock_sign gui.canvas &C, double X, double Y, double Size` | The sign that Caps Lock is on: an arrow up in a rounded square, in the needs-you color, Size square. Drawn at the end of a password's box while it's typed in and `gui.caps_lock` (a text box for a password draws it itself). |
| `void look.icon gui.canvas &C, const str &Name, double X, double Y, double Size, const str &Color` | An icon by name, in a `Size` square, its lines one weight. |
| `str look.icon_path const str &Name` | An icon's SVG path data, on a 24-point square (`""` for a name that isn't one). |
| `void look.write_centered gui.canvas &C, double X, double Y, const str &Text` | Text with its middle at `X`. |
| `str look.fitted gui.canvas &C, const str &Text, double Width` | Text cut short with "…" to fit `Width`, in the font set now (never inside a letter). |

## Time

| | |
|---|---|
| `long look.now_ms` | Now, in milliseconds. |
| `bool look.settled long Since` | Whether a window shown at `Since` should take keys yet: not in its first moment, while keys from the shortcut that showed it may still come. |

## Icons

`overview`, `launcher`, `keyboard`, `bell`, `wifi`, `bluetooth`, `volume`, `muted`, `brightness`, `battery`, `settings`, `power`, `reboot`, `logout`, `lock`, `quiet`, `zoom in`, `zoom out`, `sidebar`, `fit width`, `fit page`, `open`, `search`, `printer`, `screen`, `music`, `play`, `pause`, `next`, `previous`, `close`, `folder`, `file`, `doc`, `image`, `audio`, `video`, `archive`, `code`, `home`, `downloads`, `trash`, `network`, `computer`, `check`, `up`, `down`, `left`, `right`, `plus`, `sun`, `partly`, `cloud`, `fog`, `rain`, `snow`, `storm`, `refresh`, `terminal`, `write`, `reply`, `reply_all`, `forward`, `inbox`, `send`, `drafts`, `junk`, `paperclip`, `sync`, `account`, `looks`, `rules`, `camera`, `mouse`, `person`, `warning`, `zoom-in`, `zoom-out`, `turn-left`, `turn-right`, `copy`, `info`, `expand`, `shrink`

Each is drawn with lines, on a 24-point square, like the rest. A program wanting one more draws its own path with `C.path`, or adds it here, so every program has it.
