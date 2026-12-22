# schemes — the desktop's colour schemes, shared

```cabby
use schemes
```

The colour schemes the Cabby desktop's programs share, kept in one place:
Cabpatch's `cabpatch.scheme` writes them into the look every Cabby
program is drawn with, and Cabsettings' Looks page shows and chooses them.
Each program that names a scheme gets the same colours from here, so a
new scheme is added once. Plain data: it has no runtime of its own.

A scheme is colours alone, a line each as Cabby's look file has them
(`accent #89b4fa`), and four of a window manager's own: the desktop
behind the windows, a window's border, the focused window's, and a
header's. The light ones: "daylight" (the Mac's), "silver" (the Mac's
light greys), "latte" (Catppuccin Latte) and "paper" (GNOME's). The dark
ones: "mocha" (Catppuccin Mocha, Cabby style's own), "graphite" (the
Mac's), "slate" (GNOME's) and "i3" (the minimal style's own).

<!-- run -->
```cabby
use schemes

int main {
	for Name in schemes.light_names {
		println schemes.title(Name) + ":", schemes.color(Name, "accent"), "-", schemes.about(Name)
	}
	println "Cabby style's focused border:", schemes.frame("mocha")[2]
	return 0
}
```

```
Daylight: #007aff - the Mac's light colours
Silver: #6e6e73 - the Mac's light greys, its graphite accent
Latte: #1e66f5 - Catppuccin Latte: Mocha's light one
Paper: #3584e4 - GNOME's light colours
Cabby style's focused border: #89b4fa
```

| | |
|---|---|
| `list str schemes.names` | every scheme, the light ones first |
| `list str schemes.light_names`, `schemes.dark_names` | the light ones, and the dark |
| `bool schemes.is Name`, `bool schemes.is_light Name` | whether it's one, and whether it's light |
| `str schemes.title Name` | what it's called where it's chosen: "Daylight", "Cabby" (for Mocha) |
| `str schemes.about Name` | where it's from, in a few words |
| `str schemes.colors Name` | its colours, a line each (`"background #ececef\ncard #ffffff\n..."`); `""` for a name that isn't one |
| `str schemes.color Name, Part` | one of them: `schemes.color "paper", "accent"` is `"#3584e4"` |
| `list str schemes.frame Name` | a window manager's four: the desktop, a border, the focused window's, a header's |
| `str schemes.style_look Style` | a style's whole look, colours and shapes: `"cabby"`, `"desktop"` (cards apart, round, moving; Mocha) or `"minimal"` (one window, square, still; i3's) |
