# settings — a program's own settings, and Cabby's

```cabby
use settings
```

A program's settings, kept where Cabsettings can show them and change
them too: learned once, the same in every Cabby program. Each program's
are in `~/.config/PROGRAM/settings`, a line each (`zoom 125`), so the
program and Cabsettings read and write the same file. A program
describes them in a file it installs, and Cabsettings' Programs page
shows them, with a switch, a slider, a choice or a box for each.

And Cabby's own, every program's: the icon theme, which cabbar, CabRider
and any program that shows programs' icons use.

<!-- check -->
```cabby
use settings

int main {
	int Zoom = settings.number("cabrider", "zoom", 100)
	bool Hidden = settings.yes("cabrider", "hidden", false)
	settings.set "cabrider", "zoom", "125"
	println "icons from", settings.icon_theme
	for P in settings.programs {
		println P.name, "has", P.items.length, "settings"
	}
	return 0
}
```

## A program's own

| Call | What it gives, or does |
|---|---|
| `settings.get Program, Name, Default` | a setting, as text; `Default` if it isn't set |
| `settings.number Program, Name, Default` | a number setting; `Default` if it isn't set, or isn't a number |
| `settings.yes Program, Name, Default` | a yes-or-no one: `yes`, `true`, `on` or `1` are yes |
| `settings.set Program, Name, Value` | keeps one (the rest as they were); `false` if it couldn't |
| `settings.forget Program, Name` | forgets one: it's as it is till it's set, again |
| `settings.file Program` | where they're kept: `~/.config/cabrider/settings` |

`Program` is the program's own short name, as its folder in `~/.config`
is: `"cabrider"`, `"cabemu"`, `"cabview"`. A program reads its settings as
it starts (and, if it likes, again when its window gets the keys), so
what Cabsettings changes is there the next time.

## Described, for Cabsettings

A program installs `PROGRAM.settings` in `PREFIX/share/cabby/settings`
(`/usr/local/share/cabby/settings`), or a person's own in
`~/.local/share/cabby/settings`:

```
// CabRider's settings, as Cabsettings shows them
name CabRider
icon folder
zoom | choice 75 100 125 150 200 250 | 100 | The tiles' size (%)
hidden | switch | no | Hidden files shown
start | folder | ~ | The folder it opens in
size | number 8 32 | 13 | The text's size
shell | text | | The shell it runs
```

`name` and `icon` (a theme icon's name, or the look's) say what it is;
each other line is a setting: its name, its kind, what it is till it's
set, and its words, apart by `|`. The kinds: `switch` (yes or no),
`number LEAST MOST`, `choice A B C ...`, `text` and `folder` (a path).

| Call | What it gives |
|---|---|
| `settings.programs` | the programs installed that describe their settings, each a `settings.program` |
| `P.id`, `P.name`, `P.icon` | its short name, its name, its icon |
| `P.items` | its settings, each a `settings.item`: `name`, `kind`, `least`, `most`, `choices`, `first` (what it is till it's set), `words` |
| `P.value Name` | a setting as it is now |

`CABBY_SETTINGS_DIRS` (folders, `:` between them) is where to look in
their place, for tests.

## Cabby's own

| Call | What it gives, or does |
|---|---|
| `settings.icon_theme` | the icon theme programs show icons from: Cabby's own (Cabsettings sets it), else the desktop's (GNOME's), else `"hicolor"` |
| `settings.set_icon_theme Name` | sets it |
| `settings.icon_themes` | the icon themes installed that have programs' icons: `{"Adwaita", "Papirus", "Papirus-Dark"}` |
| `settings.icon_folders` | where icon themes are looked for |

Cabby's own are kept as a program's are, as the program `"cabby"`:
`~/.config/cabby/settings` (`icons Papirus-Dark`).
