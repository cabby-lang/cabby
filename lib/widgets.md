# widgets — a program's own window on the desktop

```cabby
use widgets
```

A *widget* is a small window of a program's own on the desktop, under the
windows: a clock, a note, a month's calendar, how full the disk is. It's a
[panel](gui.md#panels-bars-launchers-and-backgrounds) on the bottom layer,
in a corner or along an edge, keeping no room from the windows, and given
the keys only when it's clicked.

Where it goes is said by the program, and by whoever starts it: Cabpatch,
from its config (`cabpatch.widget "clock", "top right"`), sets
`CABBY_WIDGET_AT`, which `widgets.place` follows when it's set.

```cabby
use widgets
use time

object clock : gui.window {
	gui.canvas C

	void build {
		widgets.place self, "top right"
		set_size 240, 110
		C = add_canvas 0, 0
		C.on_draw draw
		every time.seconds(1), tick
	}

	void tick {
		C.redraw
	}

	void draw {
		double W = (double)C.width
		double H = (double)C.height
		look.card_at C, 0.0, 0.0, W, H
		C.set_font "Sans Bold 40"
		C.set_color "@text"
		C.write 20.0, 24.0, time.now.local.format("H:mm")
	}
}

int main {
	clock Clock
	Clock.run
	return 0
}
```

A place is the edges it's against, then, if wanted, the space from them
in pixels: one number for every edge, two for above and below and then the
sides, or four (top, right, bottom, left).

| | |
|---|---|
| `void widgets.place gui.window &W, const str &Where` | the window made a widget, where `widgets.where` says (in `build`, before it's shown): a panel against those edges, on the bottom layer, no room kept, the keys when clicked, see-through round what it draws |
| `str widgets.where const str &Where` | `CABBY_WIDGET_AT` if it's set, else `Where` |
| `str widgets.edges const str &Place` | a place's edges: `"top right"` of `"top right 40"` |
| `list int widgets.margins const str &Place` | its space from them: top, right, bottom and left (three of the look's gaps, if it doesn't say) |
