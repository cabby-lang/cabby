# gui — windows and everything in them

```cabby
use gui
```

Windows, buttons, text boxes, check boxes, drop-down lists, sliders,
lists, pictures, a canvas to draw on, timers and dialogs. Cabby draws them
itself, with SDL 3 underneath, the same on Linux and on a Mac, light or dark
as the desktop is. All of the library's names start with `gui.`, so they
never clash with yours.

Tutorials 51 to 55 and chapters 51 to 55 of the manual teach it step by
step. This page is the complete reference.

The [tui](tui.md) library has the same objects and methods, drawn in a
terminal: change `gui` to `tui` and the same program runs without a
desktop. This page is its reference too; `tui.md` covers what is
particular to the terminal.

The gtk library has them too, drawn by GTK 4 with its own widgets: change
`gui` to `gtk` (see [Drawn by GTK](#drawn-by-gtk-use-gtk)).

For games, the [game](game.md) library is built the same way: a window
with a stage, sprites and frames, drawn with SDL.

* [How a gui program works](#how-a-gui-program-works)
* [gui.window](#guiwindow)
* [Containers: windows, rows and columns](#containers-windows-rows-and-columns)
* [Every widget](#every-widget)
* [The widgets](#the-widgets)
* [gui.canvas: drawing](#guicanvas-drawing)
* [Menus and shortcuts](#menus-and-shortcuts)
* [Handlers](#handlers)
* [Timers](#timers)
* [Dialogs](#dialogs)
* [Several windows](#several-windows)
* [Testing a window without a person](#testing-a-window-without-a-person)
* [Building and running](#building-and-running)
* [Not in gui yet](#not-in-gui-yet)

## How a gui program works

```cabby
use gui

object greeter : gui.window {
	gui.label Message                // things handlers need later are fields
	gui.entry Name

	void build {                     // what is in the window
		set_title "Greeter"
		Message = add_label "What's your name?"
		Name = add_entry
		gui.button Hello = add_button "Say hello"
		Hello.on_click say_hello     // a handler: called on each click
	}

	void say_hello {
		Message.set_text "Hello, " + Name.text + "!"
	}
}

int main {
	greeter g
	g.run                            // returns when the window is closed
}
```

1. **Make your own window object** from `gui.window`.
2. **Fill it in `build`**: add widgets, keep the ones handlers need as
   fields, and attach handlers.
3. **Call `run`.** It calls `build` (once), shows the window, and then the
   program sleeps, using no processor time, until something happens. Then
   it calls your handler, the way an interrupt calls its service routine.
   `run` returns when the window is closed.

There is no event loop to write. Everything that happens in a window is
either a handler (a click, a key, a timer, a dialog's answer) or something
`build` set up.

## gui.window

A window. Inherits everything [containers](#containers-windows-rows-and-columns) have.

| Member | What it does |
|---|---|
| `void build` | Override it: add the window's contents and handlers. `run` calls it once. |
| `void run` | Builds the window (the first time), shows it, and handles what happens in it. Returns when it is closed. |
| `void set_title const str &Title` | The title in the window's title bar. |
| `void set_margin int Pixels` | The room round what's in it, in pixels (12 unless it's set): `0`, and what's in it goes to its edges, as a photo viewer's picture does. |
| `void set_size int Width, int Height` | The size it opens at, in pixels (420 × 300 if not set). A panel's changes while it shows, too: a stack of notifications growing. |
| `void close` | Closes the window, so `run` returns (a shown window is hidden). |
| `void show` | Builds the window (the first time) and shows it, but carries on, where `run` waits: it's handled while another window runs. See [Several windows](#several-windows). |
| `void hide` | Takes a shown window off the screen; `show` brings it back as it was. |
| `void prepare` | A panel made ready to show without showing it: its window made and drawn once out of sight, so the first `show` is as quick as the next (a bar does it with its panels as it starts, and after each is hidden) |
| `bool showing const` | Whether it's on the screen. |
| `bool has_focus const` | Whether it has the keyboard: it's the window in front. |
| `void on_focus handler h` | Calls `h` when it gets the keyboard, or loses it (to draw what has it differently). |
| `int width`, `int height` | Its size now, in pixels: a [panel](#panels-bars-launchers-and-backgrounds)'s as the screen made it. |
| `void set_panel const str &Edges` | Makes it a [panel](#panels-bars-launchers-and-backgrounds) against those edges of the screen. |
| `void set_layer`, `set_margins`, `set_room`, `set_keyboard`, `set_screen` | A panel's layer, margins, room, keyboard and screen: see [Panels](#panels-bars-launchers-and-backgrounds). |
| `void every duration Wait, handler h` | Calls `h` every so often: `every time.seconds(1), tick`. See [Timers](#timers). |
| `void after duration Wait, handler h` | Calls `h` once, after a while. |
| `void stop_timers` | Stops all of this window's timers. |
| `void show_message const str &Text` | Shows a message with an OK button. See [Dialogs](#dialogs). |
| `void ask const str &Question, handler h` | Asks a yes/no question; calls `h` if the answer is yes. |
| `void ask_open_file handler h` | Lets the person choose a file to open; calls `h` once one is chosen. (On a phone, Android's own picker: what's chosen is copied into the app's cache, and `chosen_file` is that copy; whatever the program writes to it is written back to the file it came from.) |
| `void ask_save_file const str &Suggested, handler h` | Lets the person choose where to save, suggesting a file name; calls `h` once chosen. (On a phone, Android's own picker: `chosen_file` is a file in the app's cache, and what the program writes there, then or later, is written to the place chosen.) |
| `str chosen_file const` | The full path of the file the last file dialog chose. |
| `void ask_print const str &Path, handler h` | Asks how to print a file (the printer, copies, pages, both sides, black and white, sideways); prints it and calls `h` once it's sent. |
| `str print_job const` | The job `ask_print` sent: `"Office-12"` (the printing library's `printing.done` and `cancel` take it). |
| `gui.menu add_menu const str &Title` | A menu on the window's menu bar. See [Menus and shortcuts](#menus-and-shortcuts). |
| `void add_shortcut const str &Keys, handler h` | Calls `h` when these keys are pressed: `"Ctrl+S"`, `"F5"`. |
| `void on_key handler h` | Calls `h` for a key nothing in the window uses: not typed into a text box, not a shortcut, not Tab. The arrow keys come here too, once there's an `on_key` (Tab still moves between things, unless there's nothing to move between: then it comes here too). See [Keys of the window's own](#keys-of-the-windows-own). |
| `void on_text handler h` | Calls `h` with what's typed, as text, when nothing that takes text (a text box) has the keys: a window that takes typing itself, as a terminal does. It's what the person meant to type: `"A"` with Shift, `"é"` or `"{"` as their keyboard's layout makes it, a word from an input method. Keys that type a character then come here only, not to `on_key`; the rest (Enter, the arrows, Ctrl+C, and Tab, which then doesn't move between things) still go to `on_key`. |
| `str typed_text const` | What `on_text` was called for. |
| `str key const` | The key `on_key` was called for, named as `read_key` names keys: `"q"`, `"Q"`, `" "`, `"up"`, `"enter"`, `"escape"`, `"f5"`, and `"ctrl+r"` or `"alt+x"` with those held; Shift with a key named so is said too (`"shift+enter"`, `"shift+page_up"`), and with a character is in it (`"Q"`). |

A `gui.window` can also be used directly, without an object of your own,
when nothing needs a handler:

```cabby
gui.window w
w.set_title "Note"
w.add_label "Nothing to click here."
w.run
```

When a window object is dropped, its window is destroyed with it, along with
its timers. A window cannot be run again after it has been closed; one
that was shown and hidden can be shown (or run) again.

## Containers: windows, rows and columns

Windows, rows and columns all hold widgets and have the same `add_...`
methods. Each returns the new widget, to keep in a variable if you need it
later.

| Method | Adds | Returns |
|---|---|---|
| `add_label const str &Text` | a line of text | `gui.label` |
| `add_button const str &Text` | a button | `gui.button` |
| `add_entry` | a one-line text box | `gui.entry` |
| `add_check const str &Text` | a check box with a label | `gui.check` |
| `add_choice` | a drop-down list | `gui.choice` |
| `add_text_area` | a box for several lines of text, scrolling | `gui.text_area` |
| `add_list` | a list of items to pick from, scrolling | `gui.list` |
| `add_slider int Min, int Max` | a slider for a whole number from min to max | `gui.slider` |
| `add_number int Min, int Max` | a box for a whole number from min to max, with buttons for one more or less | `gui.number` |
| `add_color_button` | a button to choose a color with | `gui.color_button` |
| `add_font_button` | a button to choose a font with | `gui.font_button` |
| `add_progress` | a progress bar | `gui.progress` |
| `add_image const str &Path` | a picture from a file (`""` for none yet) | `gui.image` |
| `add_video long Source` | a video playing (`use videos`): `add_video Film.source` | `gui.video` |
| `add_canvas int Width, int Height` | a canvas of that many pixels, to draw on (0 by 0: as big as the room it's given; 0 wide: as wide as its room, that tall, as a bar) | `gui.canvas` |
| `add_separator` | a dividing line | nothing |
| `add_row` | a row: what is added to it goes side by side | `gui.row` |
| `add_column` | a column: what is added to it stacks top to bottom | `gui.column` |
| `add_scrolling_column` | a column with a scroll bar, for more than fits | `gui.column` |
| `add_tabs` | pages shown one at a time, chosen by tabs | `gui.tabs` |
| `add_table const list str &Headings` | rows and columns of text, under these headings | `gui.table` |

**Layout.** A window stacks things top to bottom in the order they are
added. A row puts them side by side; a column inside a row stacks them
again. Rows and columns nest as deeply as needed, so a form with labels on
the left and boxes on the right is a row holding two columns:

```cabby
gui.row Form = add_row
gui.column Labels = Form.add_column
gui.column Boxes = Form.add_column
Labels.add_label "Name:"
gui.entry Name = Boxes.add_entry
```

Text boxes, sliders, progress bars, text areas and lists stretch to fill the
width they are given; text areas, lists, tabs and scrolling columns also
share any spare height.

**Scrolling.** A column made with `add_scrolling_column` scrolls when
what's in it doesn't fit, with a scroll bar at its side: for a long form,
or a hundred check boxes. Fill it as any other column.

**Tabs.** `add_tabs` gives a `gui.tabs`: pages shown one at a time, each
chosen by its tab along the top. `add_tab "General"` adds a page and gives
back its column to fill:

<!-- gui: tab 1 Sound; close -->
```cabby
use gui

object settings : gui.window {
	gui.tabs Pages

	void build {
		set_title "Settings"
		Pages = add_tabs
		gui.column General = Pages.add_tab "General"
		General.add_label "Your name:"
		General.add_entry
		gui.column Sound = Pages.add_tab "Sound"
		Sound.add_check "Sounds on"
		Sound.add_slider 0, 10
		Pages.on_change changed
	}

	void changed {
		println "showing", Pages.text
	}
}

int main {
	settings s
	s.run
}
```

```text
showing Sound
```

| Member of `gui.tabs` | What it does |
|---|---|
| `gui.column add_tab const str &Title` | A page with its tab, after the others; fill the column it gives. |
| `int selected const` | The page showing, counting from 0. |
| `void set_selected int Index` | Shows another page (this calls `on_change`'s handler too). |
| `int count const` | How many pages there are. |
| `str text const` | The tab of the page showing. |
| `void on_change handler h` | Calls `h` each time a different page is shown. |

## Every widget

Every widget (`gui.label`, `gui.button`, `gui.entry`, `gui.check`,
`gui.choice`, `gui.text_area`, `gui.list`, `gui.slider`, `gui.number`,
`gui.color_button`, `gui.font_button`, `gui.progress`, `gui.image`,
`gui.canvas`, `gui.tabs`, `gui.table`) is a `gui.widget`, and has:

| Member | What it does |
|---|---|
| `void set_text const str &Text` | Changes its text: a label's words, a button's or check box's label, a text box's or text area's contents. |
| `str text const` | Its text, as above. For a drop-down or list, the chosen entry ("" if none). |
| `void set_enabled bool On` | `false` grays it out so it can't be used; `true` makes it usable again. |
| `void set_visible bool On` | `false` hides it (it takes no space); `true` shows it again. |
| `void set_description const str &Text` | What a screen reader says it is, when its text doesn't say: `"Our logo"` for a picture, `"The board"` for a canvas. (Said after the text, for something that has some.) |
| `void set_minimum_size int Width, int Height` | The smallest size it may be, in pixels; -1 for no minimum that way. |
| `void set_text_color const str &Color` | The color its text is written in: `"darkred"`, `"#3366cc"`, as for a canvas's `set_color`. `""` for the usual again. |
| `void set_background const str &Color` | The color behind it: a button's or text box's own color, or behind a label. `""` for the usual again. |
| `void set_edge const str &Color, int Width` | A lined edge, `Width` pixels, just inside it and over what it shows: a web page's card lit while it has the keys (`"@accent", 2`). `""` or 0 for none again. |

Rows, columns and windows have `set_text_color` and `set_background` too,
for everything in them: a window's `set_background "navy"` is the whole
window, and its buttons and text boxes, unless one has a color of its own.
A background with no text color given gets black or white text, whichever
reads on it. What has the keys still shows the usual blue ring, and a
grayed-out widget still looks grayed out.

<!-- gui: pixel 5 5; close -->
```cabby
use gui

object warning : gui.window {
	void build {
		set_title "Careful"
		set_background "darkred"
		gui.label Big = add_label "The disk is nearly full."
		Big.set_text_color "gold"
		add_button "OK"
	}
}

int main {
	warning W
	W.run
	return 0
}
```

```text
pixel 5 5: #8b0000
```

## The widgets

### gui.label

A line of text, which wraps onto more lines if it is long. Just the members
every widget has.

### gui.button

| Member | |
|---|---|
| `void on_click handler h` | Calls `h` each time the button is clicked. |

### gui.entry

A one-line text box. `text` is what is typed in it.

| Member | |
|---|---|
| `void on_change handler h` | Calls `h` every time the text changes (each key typed). |
| `void on_enter handler h` | Calls `h` when Enter is pressed in the box. |
| `void set_input str Kind` | What it's for, which a phone's keyboard follows: `"password"` (shown as dots, never copied out of the box, and a keyboard with no suggestions, corrections or capitals), `"email"`, `"url"`, `"number"`, `"name"` (each word's first letter a capital), `"plain"` (no corrections or suggestions: a server's name, a user name, a code), `"sentences"` (a capital where each sentence starts, as a message is written), or `"text"`, as it begins (a phone's keyboard suggests and corrects words). In gtk, a password's hidden too, and the input method's told the rest. |

On a phone, the keyboard starts again on each text box the keys go to,
when the cursor's put somewhere else in it with a tap, and when the
program changes the text of the one being typed into: it never brings
back words of another box's, or changes a word where the cursor was.

### gui.check

A check box with a label: on or off.

| Member | |
|---|---|
| `bool checked const` | Whether it is ticked. |
| `void set_checked bool On` | Ticks or unticks it (this calls `on_toggle`'s handler too). |
| `void on_toggle handler h` | Calls `h` each time it is ticked or unticked. |

### gui.choice

A drop-down list: one choice out of several. The first option added is
chosen to begin with. `text` is the chosen option.

| Member | |
|---|---|
| `void add_option const str &Text` | Adds an option at the end. |
| `int selected const` | The chosen option, counting from 0 (-1 if there are none). |
| `void set_selected int Index` | Chooses an option by its number. |
| `int count const` | How many options there are. |
| `void on_change handler h` | Calls `h` each time a different option is chosen. |

### gui.text_area

Several lines of text, with a scroll bar when needed. `text` is all of it,
with `"\n"` between the lines; `set_text` replaces it all.

| Member | |
|---|---|
| `void on_change handler h` | Calls `h` whenever the text changes. |
| `void set_editable bool On` | `false`: the text can be read and copied but not changed. |
| `void set_cursor long Byte` | Puts the cursor at that byte of its text, nothing chosen, and scrolls its line into sight, a third of the way down: a line gone to (`focus` gives it the keys too). |
| `long cursor const` | Where the cursor is, as a byte of its text. |
| `void focus` | Gives it the keys: what's typed goes into it. |

### gui.list

A list of items to pick from, with a scroll bar when needed. `text` is the
selected item ("" if none).

| Member | |
|---|---|
| `void add_item const str &Text` | Adds an item at the end. |
| `void clear` | Removes every item. |
| `int count const` | How many items there are. |
| `int selected const` | The selected item, counting from 0 (-1 if none is). |
| `void set_selected int Index` | Selects an item by its number (-1: none). |
| `void on_select handler h` | Calls `h` each time the selection changes, including to nothing (when the list is cleared, say), so check `selected >= 0`. |

### gui.table

Rows and columns of text, with a heading over each column, and a scroll
bar when there are more rows than fit. Clicking a heading sorts the rows
by that column, numbers as numbers (9 before 10) and text ignoring
capitals; clicking it again sorts the other way. Rows count from 0 **in
the order they were added**, however they're sorted, so `selected` and
`cell` always mean the same row. `text` is the selected row's first cell.

```cabby
gui.table Scores = add_table {"Name", "Score"}
Scores.add_row {"Ada", "1200"}
Scores.add_row {"Tom", "95"}
Scores.on_select picked              // Scores.cell(Scores.selected, 1) in picked
```

| Member | |
|---|---|
| `void add_row const list str &Cells` | Adds a row at the end: one text for each column (missing ones are empty). |
| `str cell int Row, int Column const` | One cell's text. |
| `void set_cell int Row, int Column, const str &Text` | Changes one cell. |
| `void remove_row int Row` | Takes a row out; the rows after it move up one. |
| `void clear` | Takes every row out (the headings stay). |
| `int count const` | How many rows. |
| `int columns const` | How many columns. |
| `int selected const` | The selected row (-1 if none is). |
| `void set_selected int Row` | Selects a row (-1: none). |
| `void on_select handler h` | Calls `h` each time the selection changes, including to none (when the selected row is taken out), so check `selected >= 0`. |

A row or column that isn't there is a panic.

### gui.slider

A slider for choosing a whole number between the two limits it was added
with. It starts at the lower limit.

| Member | |
|---|---|
| `int value const` | Its value. |
| `void set_value int v` | Moves it (this calls `on_change`'s handler too). |
| `void on_change handler h` | Calls `h` each time the value changes. |

### gui.number

A box for a whole number between the two limits it was added with, with
buttons to make it one more or one less; it can be typed in too, and the
arrow keys and mouse wheel change it. It starts at the lower limit. Use it
where the exact number matters more than dragging: a count, an age, a size.

| Member | |
|---|---|
| `int value const` | Its value. |
| `void set_value int v` | Changes it, kept between the limits (this calls `on_change`'s handler too). |
| `void on_change handler h` | Calls `h` each time the value changes. |

### gui.color_button

A button showing a color. Clicking it opens the desktop's color chooser;
what's chosen shows on the button. It starts black.

| Member | |
|---|---|
| `str color const` | The color chosen, as `"#rrggbb"` (`"#rrggbbaa"` if it's see-through): ready for a canvas's `set_color`. |
| `void set_color const str &Color` | Changes it: `"steelblue"`, `"#3366cc"`, `"rgb(51,102,204)"`, as for a canvas. |
| `void on_change handler h` | Calls `h` each time a different color is chosen. |

### gui.font_button

A button showing a font. Clicking it opens the desktop's font chooser. It
starts as `"Sans 12"`.

| Member | |
|---|---|
| `str font const` | The font chosen: its family, its style if any, and its size, as `"Serif Bold 16"`. |
| `void set_font const str &Font` | Changes it, written the same way. |
| `void on_change handler h` | Calls `h` each time a different font is chosen. |

A canvas's `set_font` takes the font just as it comes: `Card.set_font
Font.font`.

### gui.progress

A bar showing how much of something is done. It starts empty.

| Member | |
|---|---|
| `void set_fraction double Done` | From 0.0 (nothing) to 1.0 (all done). |

### gui.image

A picture from a file: PNG, JPEG, SVG and the other formats your desktop can
show. It is scaled to fit its space, keeping its shape.

| Member | |
|---|---|
| `void set_file const str &Path` | Shows a different file; `""` clears the picture. |

A relative path is relative to the folder the program was started from.

### gui.video

A video playing, from the [videos](videos.md) library: `add_video
Film.source`, where `Film` is a `videos.video`. Its picture fills the
widget's space, keeping its shape (black bars fill the rest), and its
sound plays. The video itself plays, pauses and seeks (`Film.play`,
`Film.seek 30`); the widget shows it.

| Member | |
|---|---|
| `void show_controls` | a play button, a track to go to any place along, and the time, under it |
| `void hide_controls` | (hidden, to begin with) |
| `void on_end handler h` | `h` runs each time the video comes to its end |

A click on the picture plays or pauses it. With it chosen, space does
too, left and right go back and on five seconds, and Home and End go to
its start and end. Under a test script it plays by the script's clock,
without sound, so `wait 1500` is a second and a half of it.


### The clipboard

| Function | |
|---|---|
| `bool gui.caps_lock` | Whether Caps Lock is on now, for a password typed in a canvas to say so (`look.caps_lock_sign`). A text box for a password (`set_input "password"`) shows the sign itself while it has the keys. A window is drawn again when Caps Lock is pressed. (A script's `caps on` and `caps off` set it, for tests.) |
| `str gui.clipboard` | The clipboard's text: what was last copied, here or in any program (`""` if it has none, or has something that isn't text). |
| `void gui.set_clipboard const str &Text` | Puts text on the clipboard, to paste anywhere. |
| `void gui.set_clipboard_files const list str &Paths, bool Cut` | Puts files on the clipboard, as a file browser does (`text/uri-list`, GNOME's `x-special/gnome-copied-files`, and their paths as text): another CabRider window, or Nautilus, pastes them. `Cut`: to be moved. |
| `list str gui.clipboard_files` | The files on the clipboard (none if it has none), as a file browser put them there. |
| `bool gui.clipboard_cut` | Whether those are to be moved (cut), not copied. |

## gui.canvas: drawing

A canvas is a part of a window to draw on: lines, shapes, text and
pictures, in any color. It's drawn by a handler: give it one with
`on_draw`, and the canvas calls it whenever it needs drawing (when the
window first shows, and when it's uncovered or changes size), and after
`redraw`. The handler draws everything, from the program's fields, every
time. To change the picture, change the fields and call `redraw`.

<!-- gui: press 1 30 30; key right; close -->
```cabby
use gui

object sunny : gui.window {
	gui.canvas Sky
	int SunX

	void build {
		set_title "Sunny"
		SunX = 60
		Sky = add_canvas 240, 160
		Sky.on_draw draw_sky
		Sky.on_click clicked
		Sky.on_key pressed
	}

	void draw_sky {
		Sky.fill_with "lightskyblue"
		Sky.set_color "gold"
		Sky.fill_circle SunX, 50, 24
		Sky.set_color "forestgreen"
		Sky.fill_rectangle 0, 120, 240, 40
		Sky.set_color "black"
		Sky.write 8, 136, "a canvas"
	}

	void clicked {
		println "clicked at", Sky.mouse_x, Sky.mouse_y
	}

	void pressed {
		if Sky.key == "right" {
			SunX += 20
			Sky.redraw
			println "the sun moves to", SunX
		}
	}
}

int main {
	sunny s
	s.run
}
```

```text
clicked at 30 30
the sun moves to 80
```

**Positions** are in pixels from the canvas's top left corner: `x` counts
to the right, and `y` counts *down*, so `0, 0` is the top left and `Width,
Height` the bottom right. Each drawing starts on white, in black, with
lines 1 pixel wide and text 14 pixels high. A canvas stays the size it was
added with, unless it was added at `0, 0`: then it fills the room it's
given, and grows and shrinks with the window (`width` and `height` say how
big it is now). That's how a bar is drawn: one canvas, as big as the bar.

**Colors** are written as on web pages: a name (`"red"`, `"steelblue"`,
`"lightyellow"`: the 148 CSS names), `"#rrggbb"` in hexadecimal
(`"#3366cc"`), `"#rgb"` for short, or `"rgb(51, 102, 204)"`. An `a` on the
end makes it see-through: `"rgba(0, 0, 0, 0.5)"`, `"#3366cc80"`. A color
that isn't one is a panic that says so.

| Member | What it does |
|---|---|
| `void on_draw handler h` | Calls `h` to draw the canvas, whenever it needs drawing. |
| `void redraw` | Draws it again soon (calls `on_draw`'s handler), to show what changed. |
| `int width const`, `int height const` | Its size, in pixels: as it was added, or as it is now if it was added at 0 by 0. |
| `void set_color const str &Color` | The color for what's drawn next. |
| `void fill_with const str &Color` | The whole canvas in one color, in place of what was there: `"transparent"` clears it, for a see-through panel (the drawing color stays as it was). |
| `void set_line_width double Width` | How wide lines are, in pixels (1 to begin with). |
| `void set_font_size double Size` | How high text is, in pixels (14 to begin with). |
| `void set_font const str &Font` | The font for text, written as a font button gives it: `"Serif Bold 16"`, its size in pixels (`"Sans 14"` to begin with). In tui only the size counts. |
| `void line double X1, double Y1, double X2, double Y2` | A line between two points. |
| `void rectangle double X, double Y, double Width, double Height` | A rectangle's outline; `X, Y` is its top left corner. |
| `void fill_rectangle ...` | The same, filled in. |
| `void round_rectangle double X, double Y, double Width, double Height, double Radius` | A rectangle with round corners, `Radius` across. |
| `void fill_round_rectangle ...` | The same, filled in: a card, a button, a bar's island. |
| `void circle double X, double Y, double Radius` | A circle's outline; `X, Y` is its center. |
| `void fill_circle ...` | The same, filled in. |
| `void ellipse double X, double Y, double Across, double Down` | An ellipse (an oval), `Across` and `Down` from its center to its edges. |
| `void fill_ellipse ...` | The same, filled in. |
| `void arc double X, double Y, double Radius, double From, double To` | Part of a circle, from one angle to another, in degrees *as on a clock*: 0 at the top, 90 at the right, going clockwise. |
| `void polygon const list double &Corners` | A shape through its corners, given as `x, y, x, y ...`: `{10, 10, 90, 10, 50, 80}` is a triangle. |
| `void fill_polygon ...` | The same, filled in. |
| `void write double X, double Y, const str &Text` | Text, its top left corner at `X, Y`. |
| `double text_width const str &Text` | How wide `Text` would be, written now (in `on_draw`, in its font and size): to center it, or put it at the right. |
| `void path double X, double Y, double Scale, const str &Data` | SVG path data (`"M4 9h4l5-4v14l-5-4H4z"`: an icon as a designer drew it, or as an SVG file has it), its `0, 0` at `X, Y` and `Scale` times as big, outlined in the line width, round at its ends and corners. Every command SVG has is read (`M L H V C S Q T A Z`, and the small ones); data that isn't path data is a panic that says why. |
| `void fill_path ...` | The same, filled in (each part of it on its own, so a hole in it is filled too). |
| `void clip double X, double Y, double Width, double Height` | What's drawn from now on shows only inside this rectangle (and inside the one before, if there is one), until `unclip`: rows scrolled past a card's edge. |
| `void unclip` | The clipping before the last `clip`'s again. |
| `void image double X, double Y, const str &Path` | A picture from a file (PNG, JPEG, BMP, GIF or SVG, an SVG at the size it says it is), its top left corner at `X, Y`. It's read once, and kept. For an icon from an icon theme, `images.load_fitted` draws an SVG sharp at the size wanted, for `picture`. |
| `void image_fitted double X, double Y, double Width, double Height, const str &Path` | The same, as big as fits in `Width` by `Height`, in their middle, its shape kept: a preview. `gui.is_picture Path` says first whether a file is one (its first bytes are looked at, not the whole of it). |
| `gui.forget_picture Path` | A picture file drawn with `image` or `image_fitted` is kept in memory, so it's quick to draw again; this lets it go. For many pictures each shown for a while, as a file browser's thumbnails are: forgotten as it leaves the folder. Drawn again, it's read again. |
| `double density` | The canvas's window's pixels for each of its points: 2 on a high-density screen, 1 on most others. A picture made for it (a PDF's page, a photo) is made that many times its size, to be sharp, and drawn with `picture_scaled` at its size in points. |
| `void picture double X, double Y, const images.picture &Picture` | A picture in memory ([images](images.md)), its top left corner at `X, Y`: one a worker drew, say. Its pixels go to the screen again only when they've changed, so it can be shown on every redraw. |
| `void picture_scaled double X, double Y, double Width, double Height, const images.picture &Picture` | The same, drawn `Width` by `Height`: made bigger or smaller by the screen's own hardware, so a photo of millions of pixels fits a window at once, with no scaled copy made. |
| `void picture_part double FromX, double FromY, double FromWidth, double FromHeight, double X, double Y, double Width, double Height, const images.picture &Picture` | A part of it (`FromWidth` by `FromHeight` of its pixels, from `FromX, FromY`) drawn `Width` by `Height` at `X, Y`: a photo zoomed in, only what shows of it drawn. |
| `void save const str &Path` | Saves what `on_draw` draws as a PNG picture. |
| `void on_click handler h` | Calls `h` when the canvas is clicked (with any mouse button). |
| `void on_mouse_move handler h` | Calls `h` each time the mouse moves over it, and once when it leaves (then `mouse_x` and `mouse_y` are -1): for something lit while the mouse is over it (call `redraw` when what's lit changes: moving the mouse doesn't draw it again by itself). `gui.mouse_held` says whether its button is held down: dragging a slider. |
| `int clicks const` | The last click's: 1, or 2 for a double click. `gui.ctrl_held` and `gui.shift_held` say whether those keys are held, to choose several things with clicks. |
| `void on_wheel handler h` | Calls `h` when the mouse wheel turns over it; `double wheel_steps const` says how far (up: more than 0), and `mouse_x` and `mouse_y` where. |
| `void on_right_click handler h` | Calls `h` when the canvas is clicked with the right button; `mouse_x` and `mouse_y` say where: a menu of what can be done there, drawn on the canvas. |
| `void set_size int Width, int Height` | The size it asks for, as `add_canvas`'s was (`0`: that way, as it is; a bar's width is still its room's): a bar made taller or shorter as what it shows changes, the window laid out again round it. |
| `void on_release handler h` | Calls `h` when the button pressed on the canvas is let go, wherever the mouse is then (`mouse_x` and `mouse_y`, which can be outside it): the end of something dragged. |
| `void on_drop handler h` | Calls `h` when files are dropped on the canvas from another program (a file browser's); `list str dropped const` says which, by their paths, and `mouse_x` and `mouse_y` where. |
| `void on_drag_over handler h` | Calls `h` as files from another program are dragged over the canvas (`mouse_x` and `mouse_y`: where), and once more when they leave it or are dropped, with both `-1`: to light where they'd go. |
| `bool drag_out const list str &Paths` | Files dragged out of the window, to another program (a file browser's, to Firefox): called from `on_mouse_move` while the button pressed on the canvas is held (out past the window's edge, say). `true` if the drag began: the desktop has the pointer then, and shows a little card with how many, and the program they're dropped on takes them. `false` where it can't be: on Wayland and on a Mac (AppKit's dragging session), not yet on X11. `CABBY_DEBUG=drags` says on stderr whether each began, and if not, why. |
| `void on_dragged_out handler h` | Calls `h` when a drag out of the canvas is over; `str dragged_as const` says how it was taken: `"copy"`, `"move"`, or `""` (let go where nothing took it). |
| `int mouse_x const`, `int mouse_y const` | Where the mouse was then, in the canvas's pixels. |
| `void on_key handler h` | Calls `h` when a key is pressed while the canvas has the keys (after it's been clicked, or Tab has moved to it). Tab still moves on. |
| `void set_typing bool On` | Says it's being typed into (an address bar drawn on it), or not: while it has the keys, a phone shows its keyboard, as for a text box. |
| `void set_typing_at double X, double Y, double W, double H` | Where its box being typed into is, in its own points, said as it's drawn: on a phone, a touch there brings the keyboard back, and a touch elsewhere on it (a menu, a switch, the card round the box) doesn't. Said again for another box, just after a touch on it (the app moved to it as the touch came), the keyboard comes back then. Never said (or 0, 0, 0, 0): a touch anywhere on it. |
| `void fresh_typing` | What's typed now goes into another box drawn on it, or the program changed the box's text itself: a phone's keyboard starts again on nothing, so its suggestions and corrections don't bring back what was in the box before. (On a computer, nothing to do.) |
| `void set_input str Kind` | What the box drawn on it that's typed into is for, as a text box's `set_input` says (`"password"`, `"url"`, `"email"`, `"plain"`...): a phone's keyboard for it, a password's with no capitals or suggestions. As it begins, `"text"`: a keyboard with no suggestions and no capitals of its own (code, a chord chart). `"sentences"`: a capital where each sentence starts, as a message is written; `"name"`: one at each word (a title, a person's name). Neither suggests words: a canvas can't follow a word taken back. On a phone, what's typed into a canvas comes as the characters its keyboard made (each to `on_key`, by itself), not the keys Android guesses for them. |
| `str key const` | The key, named as `read_key` names keys: a character as itself (`"a"`, `" "`), the others by name (`"up"`, `"down"`, `"left"`, `"right"`, `"enter"`, `"escape"`, `"backspace"`, `"delete"`, `"home"`, `"end"`, `"page_up"`, `"page_down"`, `"f1"`...). |

The drawing methods work only while `on_draw`'s handler runs: drawing
from a click's handler is a panic that says to call `redraw` instead.
That's what keeps a canvas right when it's covered and uncovered: it can
always be drawn again from the program's fields.

**Shapes are drawn in order**, each over what's already there, so draw the
background first and the details last.

### Floating over the window

A card under a button (a menu, what's downloading) floats over what's in
the window, rather than pushing it down. `add_floating_canvas Width,
Height` makes one: it isn't laid out with the rest, `float_at X, Y,
Width, Height` puts its top left corner in the window and sizes it to fit
what it shows (0, 0 keeps its size), and it starts hidden, so `set_visible
true` shows it. It's drawn over everything in the window and takes the
clicks there; hidden, the clicks go to what's under it. `focus` gives it
the keys, so Escape can close it. `on_click_away handler` calls the
handler when there's a press anywhere else in the window while it shows,
a web page under it included, so a menu's card can be put away (it's
called on the press, before what was pressed hears of it).

```cabby
Menu = add_floating_canvas 260, 320
Menu.on_draw draw_menu
Menu.on_click menu_clicked
Menu.on_key menu_keyed
Menu.on_click_away close_menu
...
void open_menu {
	Menu.float_at Bar.width - 270, 52, 260, 44 * Items.length + 16   // under the menu's button
	Menu.set_visible true
	Menu.focus
}
```

On a phone a web page can't be drawn over, so a page under a floating
canvas is hidden while it shows.

### Fingers: swipes, pinches and long presses

A canvas that scrolls or zooms what it shows (a document, a photo, a
map) can take a finger as a phone's apps do, on a phone and on a
touch screen:

```cabby
	C.on_pan panned       // a finger drawn across it
	C.on_pinch pinched    // two fingers apart or together
	C.on_hold held        // a finger held still: a long press

	void panned {
		ScrollY -= C.pan_dy   // (the finger up: less than 0, so what's below comes up)
		C.redraw
	}

	void pinched {
		Zoom *= C.pinch_scale   // about C.pinch_x, C.pinch_y
		C.redraw
	}
```

`pan_dx` and `pan_dy` are how far the finger moved since the last call,
in points; lifted while it's moving, it goes on a little, slowing (a
fling), with more calls. `pinch_scale` is how much the fingers moved
apart since the last call (more than 1: apart, to zoom in). `flinging` says
whether a call is the fling's (the finger lifted), `pan_speed_x` and
`pan_speed_y` how fast it's going (points a second), and `stop_fling` ends
it: a page snapped into place as the finger leaves, say. A finger
held still for half a second is a long press (`on_hold`, with `mouse_x`
and `mouse_y` where it is), given while it's still down, as a phone's
are: the tap it would have been isn't given then, and it doesn't pan
from there. A tap is
still a click (`on_click`, as the finger lifts), and the mouse and the
wheel are as they were. A canvas with neither handler takes a finger as
the mouse, as before: a drag on it is a mouse drag (one with only
`on_hold` takes a finger as its own, so a drag doesn't drag). (gtk windows: not
yet; their canvases take a finger as the mouse.)

Lists, text areas, tables and scrolling columns longer than they show
scroll by a finger, with no handler: drawn up or down, what's in them
moves with it (and flings, lifted while moving). A tap is still a click
(the caret put there, in a text area), and a finger held still on a text
area for half a second, then drawn, chooses words, as the mouse dragged
across them does.

### Right clicks, drags and drops

A file browser's canvas: a right click for a menu, something dragged
from one place to another (pressed, moved with the button held, let go),
and files dropped on it from another program.

<!-- gui: right 1 40 50; press 1 10 20; drag 1 120 40; release 1 150 60; drop 1 60 70 /tmp/notes.txt|/tmp/photo.jpg; close -->
```cabby
use gui

object board : gui.window {
	gui.canvas C

	void build {
		C = add_canvas 200, 100
		C.on_right_click menu
		C.on_click pressed
		C.on_mouse_move moved
		C.on_release let_go
		C.on_drop dropped
	}

	void menu {
		println "a menu at", C.mouse_x, C.mouse_y
	}

	void pressed {
		println "pressed at", C.mouse_x, C.mouse_y
	}

	void moved {
		if gui.mouse_held {
			println "dragged to", C.mouse_x, C.mouse_y
		}
	}

	void let_go {
		println "let go at", C.mouse_x, C.mouse_y
	}

	void dropped {
		println "dropped at", C.mouse_x, C.mouse_y, C.dropped.join(", ")
	}
}

int main {
	board B
	B.run
	return 0
}
```

```text
a menu at 40 50
pressed at 10 20
dragged to 120 40
let go at 150 60
dropped at 60 70 /tmp/notes.txt, /tmp/photo.jpg
```

Dragging files *out* to another program is `drag_out`, from `on_mouse_move`
while the button's held: on Wayland (SDL, which gui draws with, can take a
drop but not start one, so gui starts it itself, on SDL's connection).

```cabby
	void moved {
		// (dragged past the window's edge: out to another program)
		if gui.mouse_held && (C.mouse_x < 0 || C.mouse_x >= C.width) {
			list str Paths = {"/home/me/notes.txt"}
			if C.drag_out(Paths) {
				println "the desktop has it"
			}
		}
	}
```

## Menus and shortcuts

`add_menu` puts a menu on the window's menu bar (which appears with the
first one), and the menu's `add_item` adds the things to choose in it.
Each item has a handler, called when it's chosen, and can have a keyboard
**shortcut**, shown beside it, that chooses it from anywhere in the
window:

<!-- gui: menu Edit > Shout; shortcut Ctrl+L; shortcut F1; close -->
```cabby
use gui

object shouter : gui.window {
	gui.entry Words

	void build {
		set_title "Shouter"
		gui.menu Edit = add_menu "Edit"
		Edit.add_item "Shout", "Ctrl+U", shout
		Edit.add_item "Whisper", "Ctrl+L", whisper
		Edit.add_separator
		Edit.add_item "Clear", "", clear_words          // "": no shortcut
		gui.menu Help = add_menu "Help"
		Help.add_item "About", "F1", about
		Words = add_entry
		Words.set_text "Hello there"
	}

	void shout {
		Words.set_text Words.text.upper
		println Words.text
	}

	void whisper {
		Words.set_text Words.text.lower
		println Words.text
	}

	void clear_words {
		Words.set_text ""
	}

	void about {
		println "Shouter, made with Cabby"
	}
}

int main {
	shouter s
	s.run
}
```

```text
HELLO THERE
hello there
Shouter, made with Cabby
```

| Member | What it does |
|---|---|
| `gui.menu add_menu const str &Title` (a window's) | A menu on the menu bar, after those already there. |
| `gui.menu_item add_item const str &Text, const str &Keys, handler h` (a menu's) | An item that calls `h` when it's chosen. `Keys` is its shortcut, or `""` for none. |
| `void add_separator` (a menu's) | A line between items, to group them. |
| `void set_enabled bool On` (an item's) | `false` grays it out: it, and its shortcut, can't be used until it's `true` again. |
| `void add_shortcut const str &Keys, handler h` (a window's) | A shortcut on its own, with no menu item. |

**Shortcuts** are written as menus show them: `"Ctrl+S"`, `"Ctrl+Shift+Z"`,
`"Alt+X"`, `"F5"`, `"Ctrl+Enter"`. Before the key go `Ctrl`, `Shift` and
`Alt`, joined with `+`; the key is a letter, a digit or another character,
`F1` to `F12`, or `Enter`, `Escape`, `Space`, `Tab`, `Backspace`, `Delete`,
`Insert`, `Home`, `End`, `PageUp`, `PageDown`, `Up`, `Down`, `Left` or
`Right` (capitals don't matter). Something else is a panic that says so.
The usual ones: `Ctrl+N` new, `Ctrl+O` open, `Ctrl+S` save, `Ctrl+Q` quit,
`Ctrl+Z` undo, `F1` help.

## Keys of the window's own

A window can take keys itself, for a program that's driven from the
keyboard: Space to play and pause, the arrows to move through photos, q
to quit. `on_key` is called for each key that nothing in the window uses,
and `key` says which:

<!-- gui: press-key Right; press-key Space; press-key Shift+Q; close -->
```cabby
use gui

object viewer : gui.window {
	gui.label Shown
	int At

	void build {
		set_title "Photos"
		Shown = add_label "photo 1"
		on_key pressed
	}

	void pressed {
		if key == "right" {
			At += 1
		} else if key == "left" && At > 0 {
			At -= 1
		} else if key == "q" || key == "Q" {
			close
		}
		Shown.set_text "photo " + (At + 1).text
		println key, "->", Shown.text
	}
}

int main {
	viewer V
	V.run
	return 0
}
```

```text
right -> photo 2
  -> photo 2
Q -> photo 2
```

What a text box has the keys for (typing, the arrows inside it) stays the
text box's, and a shortcut (`add_shortcut`, a menu's) comes before
`on_key`. In tui, Esc and Ctrl+Q still close the window.

Tab moves between the things in a window that take the keys. A window
with nothing to move between (a canvas alone, or nothing at all) and an
`on_key` has Tab itself, and Shift+Tab: a photo viewer going through its
own tools, drawn on its canvas.

<!-- gui: press-key Tab; press-key Shift+Tab; close -->
```cabby
use gui

object pad : gui.window {
	gui.canvas C

	void build {
		C = add_canvas 200, 100
		on_key pressed
	}

	void pressed {
		println key
	}
}

int main {
	pad P
	P.run
	return 0
}
```

```text
tab
shift+tab
```

## Handlers

A handler is the name of one of the window's own methods, given without
parentheses:

```cabby
SaveButton.on_click save        // save is a method of this window
```

It isn't called there: it is called later, each time the event happens.
The rules, all checked before the program runs:

* It must be a method of the window (or of an object made from it) whose
  handler you are setting, named on its own: `save`, not `save()` or
  `other.save`.
* It takes no parameters and returns nothing (`void save { ... }`). To share
  work between handlers, have small handlers call a method that does take
  parameters (tutorial 52 does this with `tip_10` and `choose`).
* The `handler` type can only be a parameter, passed straight on; it can't
  be stored in a variable or field.

Because handlers belong to their window, they live exactly as long as the
widgets that call them. A handler is never called after its window has
closed.

## Timers

```cabby
every time.milliseconds(100), tick   // tick is called ten times a second
after time.seconds(2), reset         // reset is called once, two seconds from now
stop_timers              // stops them all
```

Timers are handlers that the clock calls, with the same rules as other
handlers. They run only while their window is open and stop when it closes.
A busy computer may call a timer a little late, so for exact timing count
the calls rather than trusting each to be on time (tutorial 54).

A timer's handler, and `on_mouse_move`'s, don't draw the window again by
themselves, as a click's or a key's do: a canvas that changes in one calls
`redraw` (a part whose text is set is drawn again anyway). A timer ten times
a second that changes nothing then costs nothing to draw.

`gui.now_ms` is the time in milliseconds, counted from some start, for how
long since something (the mouse last moved, a slideshow's last picture).
Under a test script it's the script's clock, which `wait` moves on, so
timings like those can be tested without waiting for them.

## Dialogs

Dialogs don't stop the program to wait for an answer: like everything in
`gui`, they call a handler when the answer comes. If the person cancels,
the handler is not called at all.

```cabby
show_message "Saved."                     // an OK button; no handler
ask "Delete this item?", delete_it        // delete_it runs only on Yes
ask_open_file opened                      // opened runs once a file is chosen
ask_save_file "notes.txt", save_to        // save_to runs once a place is chosen

void opened {
	str Path = chosen_file                // the full path of the chosen file
}
```

`ask_print Path, printed` asks how to print a file (a PDF, a picture,
text), drawn over the window as the file dialog is: the printers there
are (CUPS's, the default one chosen), how many copies (− and +), all the
pages or some (typed: `1-3, 7`), both sides of the paper, black and white,
sideways. Print sends it to the printer (`lp`) and calls `printed`, with
`print_job` its job's name; Cancel or Escape, nothing. Up and Down choose
the printer, + and − the copies, Enter prints. With no printer, it says
so, and Print does nothing. A program needn't start another to print.

On Linux the file dialog is gui's own, drawn over the window as its
questions are, in the look (the desktop's, if it has one): it's there at
once, with no other program started to ask (the desktop's portal, which
took seconds on a slow computer). Places down the left (home and its
folders, drives plugged in, network drives connected to, the whole computer), the folder's files beside
them, folders first. The keys: Up and Down; Enter, into a folder or the
file chosen; typing, opening, finds the files with it in their names, and,
saving, is the name (the suggested one's shown picked, all but its
extension, so what's typed first takes its place: `untitled.txt`, typed
`notes`, is `notes.txt`; Left and Right move along it); a path typed (`~/notes.txt`, `/etc`) goes there;
Backspace with nothing typed, up a folder; Ctrl+H, hidden files; Escape,
nothing. Saving over a file asks first: Save again to replace it. It
starts where the last one was. On a Mac it's the Mac's own;
`CABBY_FILE_DIALOG=portal` asks the desktop's instead. A test script
answers one with `pick PATH` or `cancel`, unless `CABBY_FILE_DIALOG=sheet`,
when it's gui's own, chosen with the script's keys.

## Several windows

A handler can make and run another window. Its `run` returns when that
window is closed, and the first window carries on:

```cabby
void show_settings {
	settings_window s
	s.run                                 // waits here until it is closed
	Status.set_text "settings closed"
}
```

Or `show` it: it's shown and the handler carries on at once, and the
window that's running handles both. `hide` takes it away again, and
`show` brings it back as it was, built once (a palette of tools, a bar's
calendar):

```cabby
void toggle_calendar {
	if Calendar.showing {
		Calendar.hide
	} else {
		Calendar.show
	}
}
```

On a phone the screen shows one window at a time, the whole screen:
`gui.one_window` is true there (false on a computer). A program that would
open another window, such as a private one or a second document, does it
in the one it has.

If it does show another window anyway (a settings window, a message being
written), it's shown over the first, filling the screen, with the first's
timers still running; the phone's Back (Escape) hides it, unless the window
takes keys itself (`on_key`), and the first is shown again. `hide` does the
same. One over another over another works too.

## Panels: bars, launchers and backgrounds

A window can be a *panel*: a bar along an edge of the screen, a dock, a
launcher over everything, a notification in a corner, the picture behind
the windows. `set_panel` says which edges of the screen it's against;
against two opposite edges, it stretches between them:

```cabby
use gui

object bar : gui.window {
	gui.canvas C

	void build {
		set_panel "top left right"        // along the top, the screen's width
		set_size 0, 40                    // (0: as wide as the screen)
		set_background "transparent"
		C = add_canvas 0, 0               // as big as the bar
		C.on_draw draw
	}

	void draw {
		C.fill_with "transparent"
		C.set_color "#1e1e2e"
		C.fill_round_rectangle 8, 4, 120, 32, 12
		C.set_color "#cdd6f4"
		C.set_line_width 1.75
		C.path 20, 8, 1, "M4 9h4l5-4v14l-5-4H4z M16.5 9a4 4 0 0 1 0 6"
		C.write 52, 13, "64%"
	}
}

int main {
	bar b
	b.run
}
```

On Wayland (Sway, Hyprland, river, labwc, Cabpatch and most other
compositors) a panel is a *layer surface*, as Waybar's bar is: the
compositor keeps it in place, and keeps the room it asks for. It's drawn
with OpenGL there (every desktop has it; Mesa's software one will do).
Elsewhere (X11, a Mac, a test's window) it's a window without a frame, at
those edges as well as a window can be.

| Member | What it does |
|---|---|
| `void set_panel const str &Edges` | The edges it's against: `"top"`, `"bottom left right"`, `"top right"` (a corner), `"all"` (the whole screen), or `""` (the middle). |
| `void set_layer const str &Layer` | `"background"` (behind everything: a wallpaper), `"bottom"` (under windows), `"top"` (over them: where a panel starts), `"overlay"` (over fullscreen windows too), or `"lock"`: a lock screen's (below). |
| `void set_margins int Top, int Right, int Bottom, int Left` | The space between it and the edges it's against: a popup under a bar is `set_panel "top right"` with a top margin. |
| `void set_room int Pixels` | The room it keeps at its edge, which windows stay out of. A panel along one edge keeps its own height (or width) unless told; `0` keeps none, and `-1` goes over the room other panels keep too (a launcher over the whole screen). |
| `void set_keyboard const str &How` | `"none"` (a bar: the windows keep the keys), `"always"` while it's shown (a launcher you type into), or `"on_click"`. Set again once the panel is made, it changes from when it's next shown. |
| `void set_screen const str &Name` | The screen it's on, as `gui.screens` names them (`""`: the one the compositor chooses). Two screens, two bars: one window each. |

An ordinary window can be seen through too: `set_background "transparent"`
(or a color with its opacity, `"#1e1e2ecc"`) before it's shown, and a
canvas that clears itself with `fill_with "transparent"`, and what's
behind the window shows wherever nothing is drawn: cards with the
wallpaper between them.

They're set before the panel is shown (in `build`). `width` and `height`
say how big the screen made it; a canvas added at `0, 0` fills it.

`gui.screens` is the screens' names, as a `list str`: Wayland's
(`"HDMI-A-1"`, `"eDP-1"`) where panels are layer surfaces.

### A lock screen

A panel on the `"lock"` layer locks the session, as swaylock does (the
compositor's ext-session-lock: Sway, Cabpatch, Hyprland, niri and most
others have it). The first one shown asks the compositor to lock; each is
then the lock screen on its screen (`set_screen`; one a screen for every
screen), over everything, with the keys going to it. `gui.locked` is
`true` while the lock's held, and `gui.unlock` lets it go, once the
password's right ([password](password.md) checks it): the program then
closes its windows and ends. If it dies first, the session stays locked,
and another lock program can take over.

A lock screen that can't lock (another program has, or there's no Wayland
compositor with the protocol: X11, a Mac) isn't shown at all, never as an
ordinary window that would look locked and not be: `gui.locked` stays
`false`, and the window's `run` comes straight back. A test's script shows
it as an ordinary window, to be drawn and clicked.

The compositor may lock the screen, or turn it off, while a program's
windows are open: no key pressed or mouse moved for a while (Cabpatch's
`cabpatch.idle`, or swayidle). `gui.keep_screen_on true` holds that off
while a film plays, or a game's played with a gamepad, which the
compositor doesn't see; `gui.keep_screen_on false` lets it idle again, and
`gui.screen_kept_on` says which. (On Wayland, the compositor's idle
inhibitor.)

```cabby
void play {
	gui.keep_screen_on true
	...
}
```

`gui.snapshot(Screen, Width)` is what's on a screen now, as an
`images.picture` `Width` wide (`0`: the screen's own size), its shape
kept: a bar's workspace chooser shows one of each workspace. `""` is the
first screen. On Wayland it's the compositor's screencopy (Sway, Cabpatch
and most others have it), read once a window's shown; elsewhere, and for
a screen there isn't, the picture's empty (`is_empty`). It's made small as
it's read, so a 1920 by 1080 screen read 320 wide costs a few
milliseconds, not a picture's worth of memory.

```cabby
images.picture Now = gui.snapshot("", 320)
if !Now.is_empty {
	Now.save Dir + "/workspace-" + Number.text + ".png"
}
```

`gui.type_key(Key)` types a key into whatever window has the keyboard, as
if on a keyboard: an on-screen keyboard's keys (a panel with
`set_keyboard "none"`, so the window being typed into keeps the keys).
Keys are named as `key` names them (`"a"`, `"enter"`, `"f2"`, `"left"`,
`"ctrl+c"`, `"shift+tab"`), or as the character typed (`"A"`, `"!"`,
`"?"`: Shift's held for it, as on a US keyboard). On Wayland it's the
compositor's virtual keyboard (Sway, Cabpatch and most others have it),
with a US keymap; `false` where it can't type, or for a key it doesn't
know.

`gui.type_key_in(Key, Layout)` types with another layout's keymap
(`"gr(polytonic)"`, `"de"`, `"cabby(greek)"`): `"code:16"` is the key where
a US keyboard's q is (its evdev number), typing whatever the layout puts
there, its dead keys working as on a keyboard, and `"altgr+"` holds AltGr.
`gui.layout_keys(Layout)` says what each of a layout's keys types, for an
on-screen keyboard to show: a line a key, its number, then what it types
alone, with Shift, with AltGr, and with both, apart by tabs
(`"30\tα\tΑ\t\t"`; a dead key as its mark, `"´"`). Both need
libxkbcommon, which SDL has on Linux.

```cabby
void pressed_key {
	gui.type_key Shifted ? Label.upper : Label
}
```

## Testing a window without a person

With the environment variable `CABBY_GUI_SCRIPT` set, windows follow a
script instead of waiting for a person. Commands are separated by `;`:

| Command | Does |
|---|---|
| `click <button text>` | clicks the button with that label |
| `type <n> <text>` | types into the n-th text box (counting from 1), a character at a time |
| `enter <n>` | presses Enter in the n-th text box |
| `write <n> <text>` | sets the n-th text area's text (`\n` for a new line) |
| `check <label>` | ticks or unticks the check box with that label |
| `choose <n> <option>` | chooses an option in the n-th drop-down |
| `select <n> <item>` | selects an item in the n-th list |
| `slide <n> <value>` | moves the n-th slider |
| `number <n> <value>` | sets the n-th number box |
| `color <n> <color>` | chooses a color with the n-th color button |
| `font <n> <font>` | chooses a font with the n-th font button |
| `press <n> <x> <y>` | clicks the n-th canvas, at that pixel |
| `double <n> <x> <y>` | double-clicks the n-th canvas there |
| `drag <n> <x> <y>` | moves the mouse there over the n-th canvas, its button held |
| `release <n> <x> <y>` | lets the button go there (its `on_release`), after a press on the n-th canvas |
| `right <n> <x> <y>` | clicks the n-th canvas with the right button, at that pixel |
| `drop <n> <x> <y> <path>\|<path>...` | drops files from another program on the n-th canvas there (dragged over it first) |
| `wheel <n> <x> <y> <steps>` | turns the mouse wheel over it (up: more than 0) |
| `pan <n> <dx> <dy>` | a finger drawn across the n-th canvas, `dx`, `dy` points (its `on_pan`) |
| `hold <n> <x> <y>` | a finger held still on the n-th canvas there: a long press (its `on_hold`) |
| `pinch <n> <x> <y> <scale>` | two fingers on it, apart (`scale` more than 1) or together, about `x`, `y` (its `on_pinch`) |
| `point <n> <x> <y>` | moves the mouse over the n-th canvas, to that pixel |
| `key <name>` | presses a key in the first canvas that takes keys (`space` for a space), or else gives it to the window's `on_key` |
| `menu <Menu> > <Item>` | chooses an item from a menu: `menu File > Save` |
| `tab <n> <title>` | shows that tab of the n-th set of tabs |
| `row <n> <first cell>` | selects the row of the n-th table whose first cell is that |
| `sort <n> <heading>` | sorts the n-th table by that column, as a click on its heading does |
| `shortcut <keys>` | presses a shortcut: `shortcut Ctrl+S` |
| `mouse <x> <y>` | clicks there in the window, as a person would (gui only) |
| `hover <x> <y>` | moves the mouse there, nothing pressed: what's under it lit (gui only) |
| `tap <x> <y>` | a finger put down there and lifted, as SDL gives a touch (gui only) |
| `longtap <x> <y>` | a finger put down there, held still for most of a second (a long press, on a canvas with `on_hold`), then lifted (gui only) |
| `swipe <x> <y> <dx> <dy>` | a finger put down there and drawn `dx`, `dy` in a tenth of a second, then lifted: a fling, if the canvas pans (gui only) |
| `double <x> <y>`, `triple <x> <y>` | a double click (a word) or a triple click (a line) there (gui only) |
| `drag <x1> <y1> <x2> <y2>` | presses the mouse at one place and lets go at the other (gui only) |
| `press-key <key>` | presses a key in the window, as SDL names it: `Return`, `Left`, `Ctrl+Z`, `Alt+Left` (gui only) |
| `text <words>` | types the words into what has the keys; into a web page, as each one's key pressed (gui only) |
| `right-click <x> <y>` | a right click there in the window, as a person would make it (gui only) |
| `commit <text>` | an input method's word, done: typed as it sends it, with no keys (gui only) |
| `compose <text>` | an input method composing (shown underlined, not yet typed); `compose` alone ends it (gui only) |
| `wait <ms>` | lets the window run (and its timers fire) for that long |
| `pause <ms>` | really waits that long, answering what's asked meanwhile: a screen reader's questions, another program's D-Bus calls (gui only) |
| `answer yes` / `answer no` | answers the question `ask` asked |
| `pick <Path>` / `cancel` | answers a file dialog |
| `shot <file.png>` | saves a picture of the window |
| `pixel <x> <y>` | prints the color drawn at that place in the window: `pixel 5 5: #8b0000` (gui only) |
| `close` | closes the window |

Dialogs are not shown while a script runs; `answer`, `pick` and `cancel`
answer them. Each `close` ends one window; the rest of the script goes to
the next window that runs. For example:

```sh
CABBY_GUI_SCRIPT="type 1 Ada; click Say hello; shot greeter.png; close" cabby greeter.cby
```

Under a script, gui draws its windows off screen, so no display is needed,
and always in the light look. Cabby's own tests run its window tutorials
this way (and with gtk, on a virtual display, `xvfb-run`).


**How long drawing takes.** `CABBY_GUI_TIMES=1` says, as the program ends, how many times its canvases were drawn, how long that took on average, the slowest, and how many took over 16 ms (a frame missed, at 60 a second). `CABBY_GUI_TIMES=/tmp/times` adds that line to the file instead, for a program whose output is caught (its tests').

**As a phone.** `CABBY_GUI_PHONE=412x860` runs a program as if on a phone: `gui.one_window` is true, and its window is the phone's screen's size, whatever `set_size` asks. A program's phone layout can be tested, and pictured, on a computer.

## The look

Every window's drawn with one look: its colors, how round its corners are,
whether its parts are cards apart or one window with lines between. It
starts as gui's own, light, or dark when the desktop is (`CABBY_THEME=dark`
or `light` says which; a test script's always light). Then a **look file**
changes what it says: `~/.config/cabby/look` (under `$XDG_CONFIG_HOME` if
that's set, or wherever `$CABBY_LOOK` says), a line for each:

```
# Cabpatch's Cabby style
background #11111b
card #1e1e2e
accent #89b4fa
cards yes
card_radius 12
gap 10
```

A desktop writes it for every Cabby program on it: Cabpatch writes one for
its Cabby style and another for its minimal one, so its programs, and
gui's own buttons and boxes in them, look as the desktop does. Without one,
a program looks as gui's own. The file's read as a program starts, and
again when it changes (looked at every two seconds at most, while the
program's doing something anyway), and every window's drawn again with it.

| Name | What it is |
|------|------------|
| `background` | a window's background (behind its cards, if it has them) |
| `card` | a card, or a panel |
| `field`, `button`, `track` | a box to type in; a button; a slider's track, a switch that's off |
| `border` | a line round something, a divider, something under the pointer |
| `text`, `subtext`, `faint` | text; less important text; what can't be used now |
| `accent`, `on_accent` | the one accent, what's chosen and what's on; text and icons on it |
| `good`, `needs_you`, `danger`, `warm` | all's well; something to look at; something wrong; what's changed |
| `radius`, `card_radius` | a button's or a box's corners; a card's |
| `gap` | between cards |
| `cards` | `yes`: a window's parts as cards, apart; `no`: one window, with lines between |
| `see_through` | how opaque a window's background is (`1` solid) |
| `animations` | `yes` things move; `no` they simply change |

Any color a canvas, a widget or a picture takes can be one of the look's:
`"@accent"`, `"@card"`, and `"@accent/40"` for it 40% opaque. Drawn with
those, a program changes with the look.

```cabby
void draw {
	gui_look L = gui.look
	C.fill_with "@background"
	C.set_color "@card"
	C.fill_round_rectangle 10, 10, 200, 120, L.CardRadius
	C.set_color "@text"
	C.write 24, 24, "A card"
}
```

| | |
|---|---|
| `gui_look gui.look` | The look as it is now: `Background`, `Card`, ... `Warm` as colors (`"#89b4fa"`, `"#11111bcc"` see-through), `Radius`, `CardRadius`, `Gap`, `SeeThrough` as numbers, `Cards` and `Animations` as `bool`. |
| `str gui.look_value const str &Name` | One of them by its name in a look file (`"accent"`), as text; `""` for a name that isn't one. |
| `bool gui.set_look const str &Name, const str &Value` | One changed, for this program only (a look file doesn't change it back): `false` if the name, or the value, isn't one. |
| `str gui.look_names` | The names, a line each: the name, `color` or `number`, and what it is. |

## Building and running

Window programs run both ways: `cabby app.cby`, or `cabby -c app.cby` for a
native program. The library (`libcabbygui`) is built with Cabby when SDL 3
is installed: `sdl3` on Arch, `libsdl3-dev` on Debian, `brew install sdl3`
on a Mac. Without it, `use gui` stops with a message saying what to install.
Pictures are read, and text drawn, by code built into Cabby (stb_image,
nanosvg and stb_truetype), with the computer's own fonts.

## Typing in text boxes

Text boxes and text areas work as text does elsewhere:

* **Undo:** Ctrl+Z undoes, Ctrl+Shift+Z or Ctrl+Y does it again. Letters
  typed one after another undo together, up to a space.
* **Selecting:** drag across text, double click a word, triple click a
  line; Shift with the arrow keys; Ctrl+A for everything.
* **Words:** Ctrl+Left and Ctrl+Right move a word at a time, Ctrl+Backspace
  and Ctrl+Delete delete one.
* **Copying:** Ctrl+C, Ctrl+X and Ctrl+V.
* **Accents and other alphabets:** dead keys, Compose and input methods
  work; what's being composed shows underlined at the cursor until it's
  done. A character the font doesn't have (Greek with breathings, þ and ƿ,
  arrows and symbols) is drawn from another font that does.

On a Mac, Cmd does what Ctrl does here (Cmd+Z, Cmd+C, and a `"Ctrl+S"`
shortcut is Cmd+S), Option+Left and Option+Right move a word, and
Cmd+Left and Cmd+Right go to the line's start and end. Menus show
shortcuts as a Mac's do: `"Ctrl+S"` as ⌘S, `"Ctrl+Shift+S"` as ⇧⌘S,
`"Alt+Left"` as ⌥←. The program still writes them the one way, `"Ctrl+S"`,
for both.

## Text in any language, and emoji

Text is shown as it's written, in any script, everywhere a window shows
text: labels, buttons, lists, text boxes, a canvas's `write`. Tutorial 61
is a phrasebook of them.

* **Right to left:** Hebrew and Arabic go right to left, with numbers and
  words of left-to-right languages in them left to right, in their
  places, as Unicode's bidirectional rules say (the usual part of them:
  explicit marks such as U+202B aren't followed). A paragraph's
  direction is its first letter's. In a text box, the cursor goes where
  the next letter will appear, and arrows move through the text in the
  order it's written.
* **Joined:** Arabic's letters join, and marks (Hebrew's points, Arabic's
  vowels) sit on their letters; the Indian scripts, Thai and the rest are
  shaped as they're written.
* **Emoji:** drawn in color, from the computer's color emoji font: Noto
  Color Emoji on Linux (the package `noto-fonts-emoji` on Arch,
  `fonts-noto-color-emoji` on Debian), Apple Color Emoji on a Mac. An emoji
  made of several (👨‍👩‍👧, a flag, 👍🏽 with a skin tone) is one picture.
  Without an emoji font, an emoji is drawn as the other fonts draw it.

The shaping is HarfBuzz's, the library GTK and the web browsers use,
loaded when text first needs it: every Linux desktop has it, and a Mac
has it with Homebrew (`brew install harfbuzz`). Without it, Cabby joins
Arabic's letters itself, and puts the text in order itself; what's then
missing is the Indian scripts' shaping, and an emoji made of several,
whose parts are drawn one by one.

Text that's all Latin, Greek and Cyrillic letters is drawn as it always
was, a letter at a time, which is quickest; other text is laid out once
and kept, so a window drawing it again and again does no more work.

`CABBY_HARFBUZZ=none` lays text out without HarfBuzz, and
`CABBY_EMOJI_FONT=file.ttf` (or `none`) chooses the emoji font: to see the
difference. `CABBY_TEXT_ORDER=file` writes each text laid out, and its
characters in the order they're shown, to the file: Cabby's tests check
that order (`tests/run_text_tests.sh`).

## Screen readers

A gui window can be read aloud, and used, by a screen reader: on Linux,
Orca (on GNOME, Super+Alt+S turns it on). Nothing needs doing for it. The
reader is told what's in each window, in order: what each thing is (a
button, a text box, a check box, a menu), what it's called, whether it's
ticked, chosen, grayed out or has the keys; and as the program runs, it's
told what changes. So as a person tabs around, the reader says "Your
name, text", "Loud, check box, not checked"; it reads what's typed, the
drop-down's choice, and a message or question when one shows. It can
press buttons and choose options itself.

What each thing is called comes from its text: a button's or check box's
label, a menu's items, a window's title. A text box, drop-down, list or
slider is called by the label just before it, as a person reading the
window would take it:

```cabby
add_label "Your name:"
Name = add_entry            // read as "Your name:, text"
```

What has no text needs telling, with `set_description`: a picture, or a
canvas (drawn by the program, so a reader sees only that it's there).

```cabby
gui.image Logo = add_image "logo.png"
Logo.set_description "The Cabby logo"    // otherwise just "image"
gui.canvas Board = add_canvas 400, 400
Board.set_description "The board"
```

A canvas drawn as a program's own controls (a bar, a launcher, a control
centre) can say what's on it, part by part, as it's drawn: each part's
role, name and place, and which has the keys. The reader then reads them
as it would a window's buttons, and can press one (it's clicked in its
middle, as the mouse would).

```cabby
void draw {
	C.fill_with "#1e1e2e"
	look.button C, 16, 16, 120, "Lock"
	C.part "button", "Lock", 16, 16, 120, 40
	int Wifi = C.part "switch", "Wi-Fi", 16, 64, 200, 48
	C.part_checked Wifi, WifiOn
	C.part_detail Wifi, "Home network"
	for i in Found.length {
		int Row = C.part "item", Found[i].Name, 16, 120 + i * 48, 360, 48
		C.part_selected Row, i == Chosen
	}
	C.focus_part Chosen >= 0 ? 2 + Chosen : -1   // (moved by Up and Down)
}
```

| `int C.part Role, Name, X, Y, W, H` | a part (its number, from 0): its role is "button", "toggle", "switch", "check", "item", "tab", "slider", "label", "text", "heading", "link", "image", "menu item", "entry", "progress", "notification", "status", "list", "toolbar" or "panel" |
|---|---|
| `C.part_detail Part, Text` | what's said after its name |
| `C.part_checked Part, On` | a toggle, switch or check, on or off |
| `C.part_selected Part, On` | an item or tab that's chosen |
| `C.part_value Part, Value` | a slider's or progress's value, 0 to 100 |
| `C.focus_part Part` | the part with the keys (-1: none) |
| `C.parts` | how many, as last drawn |
| `C.clickable X, Y, W, H` | a place that does something when clicked: lit with the mouse over it, as a pressable part is, but not said to a screen reader |
| `C.set_hover On` | whether the part under the mouse is lit (true to begin with); false for a canvas that lights its own |

A part a person presses (a "button", "toggle", "switch", "check",
"item", "tab", "link", "menu item" or "notification") is also lit while the mouse is over
it: the look's words' colour, faint, drawn over it once the canvas is
drawn, and drawn again as the mouse moves on to another. So every
clickable thing a program marks as a part shows it's clickable, the same
way in every program, with nothing more to write. (Not on a phone: a
finger doesn't hover.)

A screen reader started after the program finds it when a window's next
shown.

The window's contents go to the reader over AT-SPI, the desktop's
accessibility bus, as GTK's and Qt's do, and only while a screen reader
is running: without one, nothing's sent and nothing's slower.
`CABBY_ACCESSIBILITY=1` sends them anyway, and `CABBY_ACCESSIBILITY=0`
never. (Cabby's tests read a window this way, with a stand-in for the
reader: `tests/run_accessibility_tests.sh`.)

On a Mac, VoiceOver doesn't read gui's windows yet: use gtk for that, or
the next version's gui.

## Drawn by GTK: `use gtk`

```cabby
use gtk
```

The gtk library has every object and method on this page, with `gtk.`
names: `gtk.window`, `gtk.button`, `add_button` ... Changing `gui` to
`gtk` (and `gui.` to `gtk.`) gives the same program drawn by GTK 4, with
GTK's own widgets and dialogs. Everything works the same, and the same
scripts test it, but for panels: GTK has no layer shell of its own, so in
gtk a panel is a window without a frame.

Use it for GTK's look. Its widgets are read by a screen reader as gui's
are, by GTK itself (`set_description` is passed on to it). It's built with Cabby when
GTK 4.10 or newer is installed (`gtk4` on Arch, `libgtk-4-dev` on Debian).

A gtk window takes **the look** as gui's do: `"@accent"`, `"@card/40"` and
the rest on a canvas or as a background, and `gtk.look`, from the same
look file (Cabpatch writes it). Its canvases have the clipboard, Ctrl and
Shift (`gtk.ctrl_held`), clipping, and one thing more than gui's: added
**0 wide** (and some height), a canvas is as wide as its window or row,
and that tall: a bar of the program's own across the top. A window can
also hold [web pages](web.md) (`use web`), as one more widget.

GTK sometimes prints warnings of its own when a program starts, such as
unknown keys in `~/.config/gtk-4.0/settings.ini` left over from GTK 3. They
come from the desktop's settings, not from your program, and are safe to
ignore.

## Not in gui yet

* Trees (rows inside rows), and tables whose cells can be edited in place
* Date pickers
* VoiceOver on a Mac (Linux's screen readers read gui; gtk's read on both)
* Right-to-left text boxes lined up on the right (they start on the left,
  as other text boxes do); bidirectional marks and embeddings
* Emoji fonts whose pictures are drawn as shapes (COLR, as Twemoji's
  are); the pictures of Noto Color Emoji and Apple Color Emoji are
