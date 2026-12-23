# desktop — notifications, and opening things

```cabby
use desktop
```

What a desktop does for a program, the same way on Linux and on a Mac:
showing a notification, and opening a file, a folder or a web address in
whatever the computer opens it with. The program is the same on both;
`desktop` does each one's own way:

| | Linux | macOS |
|---|---|---|
| notifications | the desktop's notification server (mako, dunst, GNOME's, a shell's), over D-Bus | Notification Center (through `osascript`) |
| opening | `xdg-open` | `open` |

<!-- check -->
```cabby
use desktop

int main {
	if !desktop.notify("Backup", "All 2,341 files copied.") {
		println "(nothing showed it: no notification server is running)"
	}
	desktop.open "https://en.wiktionary.org/wiki/salve"
	desktop.open "notes.txt"            // in the text editor
	return 0
}
```

| Call | What it does |
|---|---|
| `desktop.notify Title, Body` | Shows a notification: `true` if it was shown, `false` if nothing showed it (no notification server running, or no bus). |
| `desktop.notify_numbered Title, Body` | The same, giving back its number (0: not shown), to change it with `notify_again`. |
| `desktop.set_app_name Name` | The name notifications say they're from. Without it, a compiled program's is the `Name=` of its `.desktop` file (`cabmail.desktop` gives "CabMail"), or else its file's name; a program the interpreter runs is "Cabby". `$CABBY_APP_NAME` says too. On Linux the notification also says its `.desktop` file (the `desktop-entry` hint), where a notification centre finds its icon. |
| `desktop.notify_again Number, Title, Body` | The notification `Number`, changed where it is (a progress "37%"); its number. On a Mac each is a new one: Notification Center can't change one. |
| `desktop.open What` | Opens a file, a folder or a web address (`https://...`, `mailto:...`): `true` if it was. |
| `desktop.on_a_mac` | `true` on a Mac: for the rare thing that has to differ. |
| `desktop.add_to_home Name, Address, Icon` | Puts a page (anything the program opens, given as its argument) on the home screen as an icon of its own, `Name` under it, `Icon` a PNG (`""`: the program's own); running it runs the program with `Address`. On a phone it's a shortcut pinned to the home screen (Android asks first); on Linux, a `.desktop` file in `~/.local/share/applications` (`$XDG_DATA_HOME`), so launchers list it, its icon copied beside it. `true` if it was put there; `false` on a Mac and for a program the interpreter runs. |
| `desktop.next_opened` | What's been opened with the program while it runs, one at a time (`""`: nothing): on a phone, a page on the home screen tapped while it's open. Asked for now and then (a timer); until it is, a phone's app starts again with it instead. On a computer it's always `""`: each one opened is a program of its own.|

On a Mac the notifications are shown as from Script Editor (it's
`osascript` that asks for them); the first one may ask whether Script
Editor may show notifications.

For more than this, on Linux, the [dbus](dbus.md) library talks to the
notification server directly: actions (buttons), icons, urgency, and
hearing when one's closed.
