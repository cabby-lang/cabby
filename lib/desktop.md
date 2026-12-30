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
| `desktop.notify_with Title, Body, Actions, Replaces` | A notification that does something: `Actions` are each a key and its label, one after the other (`{"default", "Open", "reply", "Reply", "call", "Call back"}`). `"default"` is a click on the notification itself; the rest are its buttons. `Replaces`: the number of one to change in place (0: a new one). Its number. On a phone the buttons are Android's (three at most), and a tap opens the app first. A Mac's has none. |
| `desktop.next_action` | The action chosen on one of the program's notifications since it last asked: a `desktop.notice_action`, with `Number` (0: none was) and `Key` (`"default"`: it was clicked). Ask now and then, from a window's timer or a loop. On a computer, the program must still be running when it's chosen (a background one, as `cabmessage --watch` is, can be); on a phone, choosing it opens the app, which is then told. |
| `desktop.open What` | Opens a file, a folder or a web address (`https://...`, `mailto:...`): `true` if it was. On a phone, a file goes to the app Android opens its kind with (Android asks which, if there are several), handed over so only that app may read it; an `.apk` goes to CabInstall, if it's on the phone (an installer of its own, made with `--app-installer`), or else opens its folder in the phone's own Files app, where a tap installs it (an app from outside the Play Store that sees every file and may install apps is blocked by Play Protect, so a file browser doesn't ask to). A picture lends those beside it in its folder too (up to 1000, the nearest first; and any named in the folder's `.coming`, a line each, which are fetched on demand: one read that isn't there yet is put at the head of the folder's `.wanted`, for the program fetching them, and waited for). A Cabby app opened with them fetches them as its program wants them: their names in its folder's `.coming`, so a viewer lists them all, and those it wants now (the one it shows and those round it, a line each, nearest first) in the folder's `.wanted`; each appears whole as it comes, and those no longer wanted are taken away again. A program that never writes a `.wanted` gets them all, in order., and a Cabby app opened with them copies them in beside it, after it starts with the one opened (nearest first, each appearing whole), so a viewer can go through them. |
| `desktop.share Path, Title` | Hands a file to what the person chooses, to send or keep: on a phone, Android's share sheet (an email, a message, Drive, a printer, whichever apps take its kind), `Title` its subject; on a computer, where there's no share sheet, it's opened as `desktop.open` opens it (what opens it can send or print it; `$CABBY_SHARER` names a program to give its path to instead). `true` if it was. |
| `desktop.is_default Role` | Whether this app is the phone's default for a role: `"browser"`, `"sms"`, `"home"`, `"dialer"` or `"assistant"`. On a computer, whether `$CABBY_DEFAULT_APPS` names it (a test's, `"browser sms"`). |
| `desktop.ask_default Role` | Asks the person to make this app the default for that role: Android's own question (for the assistant, its page of default apps). `true` if it already is; ask `is_default` again once they've answered. An app is offered as a browser when it's made with `--app-browser`, as a messages app with `--app-sms` (the [messages](messages.md) library says what that brings), and as a home screen with `--app-home`. |
| `desktop.on_a_mac` | `true` on a Mac: for the rare thing that has to differ. |
| `desktop.add_to_home Name, Address, Icon` | Puts a page (anything the program opens, given as its argument) on the home screen as an icon of its own, `Name` under it, `Icon` a PNG (`""`: the program's own); running it runs the program with `Address`. On a phone it's a shortcut pinned to the home screen (Android asks first); on Linux, a `.desktop` file in `~/.local/share/applications` (`$XDG_DATA_HOME`), so launchers list it, its icon copied beside it. `true` if it was put there; `false` on a Mac and for a program the interpreter runs. |
| `desktop.next_opened` | What's been opened with the program while it runs, one at a time (`""`: nothing): on a phone, a page on the home screen tapped while it's open. Asked for now and then (a timer); until it is, a phone's app starts again with it instead. On a computer it's always `""`: each one opened is a program of its own.|

## Alarms

An alarm rings at its time though the program's closed: more than a
notification, for what mustn't be missed.

```cabby
long At = (long)time.now / 1000000000 + 3600         // in an hour
desktop.set_alarm "lesson-ada", At, "Lesson with Ada"
...
str Ringing = desktop.alarm_ringing                  // a phone's: the app opened by it
if Ringing != "" {
	show_alarm Ringing                               // Stop, Snooze...
}
```

| Call | What it does |
|---|---|
| `desktop.set_alarm Id, At, Title` | An alarm at `At` (seconds since 1970, UTC), `Id` the program's own name for it (set again, it's moved), `Title` what it says. `true` if it was kept. |
| `desktop.cancel_alarm Id` | Takes it away: `true` if there was one. |
| `desktop.alarms` | The program's alarms still to ring, their Ids. |
| `desktop.alarm_ringing` | On a phone, the alarm the app was opened by (or that rang while it ran), its Id, taken as it's asked (`""`: none). The alarm tone plays till `desktop.stop_alarm` (ten minutes at most). On a computer, always `""`. |
| `desktop.stop_alarm` | The phone's alarm tone stopped (Stop; or Snooze, with the alarm set again). |
| `desktop.alarms_ring` | Whether alarms ring here: on a phone, always; on a computer, while the desktop's ringer runs. |

**On a phone** an alarm is Android's alarm clock (`setAlarmClock`): its
icon in the status bar, the next one on the lock screen. At its time it
rings as the phone's own alarm clock does: a notification ringing the
phone's alarm tone on the alarm volume, again and again, with **Stop**;
on a locked or sleeping phone it opens the app over the lock screen at
once (in use, it's a card at the top, which opens it). The app hears which
with `desktop.alarm_ringing`; `desktop.stop_alarm` puts the ringing away.
It needs notifications allowed (Android 13 and later ask, as the first
alarm's set). `cabby -c --android`
gives the app its permission (`USE_EXACT_ALARM`, asked of no one) when the
program sets alarms. Android forgets alarms when the phone starts again,
so set them again as the program starts (setting one again moves it).

**On a computer** each is a file in `$XDG_DATA_HOME/alarms` (or
`~/.local/share/alarms`), for the desktop's ringer to ring: Cabpatch's
`cabbar`, which shows a card with Stop and Snooze, and plays a sound, at
its time. The ringer's side:

| Call | What it does |
|---|---|
| `desktop.ring_alarms` | This program rings them (its pid kept beside them, for `alarms_ring`). |
| `desktop.every_alarm` | Every program's, a `desktop.alarm` each: `File`, `At`, `Program`, `Title`. |
| `desktop.snooze_alarm Alarm, At` | Its time moved. |
| `desktop.alarm_done Alarm` | Taken away: rung, and stopped. |

On a Mac they're kept, but nothing rings them yet.

On a Mac the notifications are shown as from Script Editor (it's
`osascript` that asks for them); the first one may ask whether Script
Editor may show notifications.

For more than this, on Linux, the [dbus](dbus.md) library talks to the
notification server directly: actions (buttons), icons, urgency, and
hearing when one's closed.

## A home screen

A home screen's apps, and what it asks of the phone. On a phone they're
Android's (an app that uses `desktop.apps` sees every app; `--app-home`
makes it a home screen, android/README.md);
on a computer the apps are the desktop's own, from its `.desktop` files,
and the rest is the phone's alone (false, or nothing, there).

| Call | What it does |
|---|---|
| `desktop.apps` | Every app that can be opened, A to Z: a `desktop.app` each, with `Name`, `Id` (`"package/activity"` on a phone; the `.desktop` file's name on a computer) and `Icon` (a PNG drawn once from the app's icon, or the desktop's icon file; `""` if none is found). |
| `desktop.launch Id` | That app opened: `true` if it was. |
| `desktop.launch_with Id, What` | That app opened with something: a web address it shows (`desktop.launch_with "org.cabby.cabweb", "https://duckduckgo.com/?q=lute"`, a browser given a search), or a file it opens. On a phone the app's asked to view it (and if it can't, whatever Android opens it with); on a computer its `.desktop` file's command is run with it. `true` if it was. |
| `desktop.app_info Id` | Android's page for it (storage, permissions, Force stop). |
| `desktop.uninstall Id` | Taken off the phone, Android asking first. |
| `desktop.read_package Path` | An app's file (an `.apk`) read, as a `desktop.package_file`: its `Name`, `Id`, `Version` (and its `Number`), `Icon` (a PNG file), whether it's `Installed` already (`InstalledVersion`, `InstalledNumber`), and `SameSigner`: `"yes"` if it's signed by the same as the one on the phone, so it can go over it; `"no"` if not, so Android won't; `""` if it can't be told. An empty `Id` if it isn't one. |
| `desktop.install Path` | An `.apk` handed to Android's own installer, which asks the person (and the first time, whether this app may install apps): only an app made with `--app-installer`. |
| `desktop.open_system Which` | One of Android's panels or pages: `"wifi"`, `"internet"`, `"bluetooth"`, `"display"`, `"sound"`, `"battery"`, `"do not disturb"`, `"wallpaper"`, `"home"`, `"apps"`, `"notifications"` and `"quick settings"` (the status bar pulled down), or `"settings"`. |
| `desktop.has_torch`, `desktop.torch_on`, `desktop.set_torch On` | The camera's flash, as a torch. |
| `desktop.volume`, `desktop.set_volume Level` | The media volume, 0 to 100 (`-1` on a computer). |
| `desktop.wifi` | `"off"`, `"on"` (not connected) or `"connected"`. |
| `desktop.bluetooth` | `"on"` or `"off"` (`""` where it can't be told). |
| `desktop.do_not_disturb` | Whether it's on. Android lets only its own page change it. |

| `desktop.notices_allowed` | Whether the app may see the phone's notifications: the person gives it notification access (`desktop.open_system "notification access"` shows the page). Apps made with `--app-home`, or that use `desktop.notices`, can ask for it. |
| `desktop.notices` | The phone's notifications, newest first: a `desktop.notice` each, with `Key`, `App` (its id), `AppName`, `Title`, `Text`, `When` (seconds since 1970) and `Clearable`. |
| `desktop.open_notice Key` | What it opens, opened (as if it were tapped in Android's own shade). |
| `desktop.dismiss_notice Key`, `desktop.dismiss_notices` | One cleared, or every one that can be. |

On a computer there are no notices; a test can pretend, with
`$CABBY_NOTICES` naming a file of them, a line each as a phone gives them
(key, app id, app name, title, words, when and `1` if it can be cleared,
between tabs), and what's done with them added to that file's `.done`.

When Home is pressed while a home screen is showing, the program gets the
`"home"` key, to go back to its first page.

## A few words shared between the Cabby apps

`desktop.publish App, Name, Words` shares a few words by a name, for the
other Cabby apps to read with `desktop.published App, Name` (`""` if
there's nothing). CabLife shares its next event as `"next"`, and Cabpatch
Home shows it on its clock. App is the sharing app's short name
(`"cablife"`; `"org.cabby.cablife"` also reads). On a phone, only apps
signed with the same key can read them: the Cabby apps built on the same
computer. On a computer they're files in `~/.local/share/cabby/shared/APP/`.
Empty words: no longer shared.

The screen's brightness is the [brightness](brightness.md) library's: on a
phone, `brightness.set` works once the person has let the app change system
settings (the first time, Android's page for that is shown instead).

```cabby
use desktop

int main {
	for A in desktop.apps {
		println A.Name
	}
	return 0
}
```

