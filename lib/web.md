# web — web pages in a window

```cabby
use gtk
use web
```

A page from the web, in a window of the program's own: a browser's tabs,
a help page, a site's sign-in. Each view goes in a [gtk](gui.md) window,
row or column, as gtk's own widgets do, and fills the room it's given.
What's around it (an address bar, tabs, buttons) is the program's.

The pages are drawn by WebKitGTK, the engine GNOME Web is built on: the
same WebKit as Safari's, kept up to date by the system (`webkitgtk-6.0` on
Arch, `libwebkitgtk-6.0-dev` on Debian). It isn't on a Mac yet.

**In gui windows.** After `use gui` instead, `use web` is the same
library for [gui](gui.md) windows: the same `web.view`, `web.session` and
everything below, so a program goes from one to the other with its `use
gtk` (and its `gtk.` names) changed alone. There the pages are drawn by
WPE WebKit (WebKit for things without a desktop of their own) off screen,
and gui shows them and hands them the mouse and the keys. It needs WPE
WebKit 2.52 or later, with its WPE Platform: `wpewebkit` on Arch. Debian
13's is older, so there it's gtk windows for now.

On Android (an app, `cabby -c --android`), gui's pages are the phone's own
WebView, laid over the window where the page's place is: the same
`web.view` again. What's different there is in
[android/README.md](../android/README.md).

What's different in gui windows:

- A page's drop-down lists, its alerts and questions (`alert`,
  `confirm`, `prompt`), and its file picker are gui's own, over the
  window.
- Its right-click menu is the library's own (WPE shows none of WebKit's):
  on a link, "Open link in new tab" (the view's `on_open`), "Copy link
  address" and "Download link"; the same for a picture; Cut, Copy, Paste
  and Select all in a field, or on words chosen; elsewhere Back, Forward
  and Reload.
- Typing goes to the page as keys, each as the character it made: the
  keyboard's layout, a dead key (´ then e) or an input method (Chinese,
  Japanese) decides it; an input method's word is put in all at once. A
  word an input method is still composing shows
  by where the page was last clicked, underlined, until it's done.
- What a page copies is put on the clipboard, and Ctrl+V pastes what's
  there; copying pictures, or dragging between programs, isn't yet.
- A page is drawn by the computer's processor or its graphics card, as
  WPE finds; its picture is copied into the window each time it changes.

```cabby
use gtk
use web

object reader : gtk.window {
	web.view Page

	void build {
		set_title "Cabby"
		set_margin 0
		set_size 1000, 700
		Page = web.add_view self
		Page.on_change changed
		Page.go "https://github.com/cabby-lang"
	}

	void changed {
		set_title Page.title
	}
}

int main {
	reader r
	r.run
}
```

* [Views](#views)
* [What happens](#what-happens)
* [Sessions and private pages](#sessions-and-private-pages)
* [What a page asks for](#what-a-page-asks-for)
* [Finding words](#finding-words)
* [Scripts of the program's own](#scripts-of-the-programs-own)
* [Downloads](#downloads)
* [Testing](#testing)

## Views

| | |
|---|---|
| `web.view web.add_view Where` | a view in the window, row or column `Where` (`self` in a window's `build`) |
| `web.view web.add_view_in Where, Session` | one in a session of its own choosing: a [private](#sessions-and-private-pages) one |
| `Page.go Address` | shows the page: `"https://example.com"`, `"file:///home/me/notes.html"` |
| `Page.show_html Html, Base` | shows a page made of this HTML (its links and pictures found from `Base`, an address, or `""`) |
| `Page.back`, `forward`, `reload`, `stop` | as a browser's buttons do |
| `Page.reload_fresh` | reloaded with nothing taken from the cache |
| `bool Page.can_go_back`, `can_go_forward` | whether there's anywhere to go |
| `Page.close` | taken out of its window, its page gone (a tab closed): not to be used again |
| `str Page.address`, `str Page.title` | what it shows now |
| `bool Page.loading`, `double Page.progress` | whether it's loading, and how far it's got (0 to 1) |
| `bool Page.is_secure` | whether it came over https, its certificate good |
| `bool Page.crashed` | whether the page's process stopped (`reload` brings it back) |
| `Page.set_zoom Zoom`, `double Page.zoom` | 1.0 as the page is, 1.25 a quarter bigger |
| `bool Page.save_icon Path` | the site's icon, saved as a PNG; false if it has none (or not yet) |
| `Page.focus` | typing goes to the page |
| `bool Page.playing_sound`, `Page.set_muted On`, `bool Page.muted` | sound |

A view is a `gtk.widget` too: `set_visible false` hides one (a browser's
tabs are views, only one shown), and `set_minimum_size` gives it a size.

## What happens

| | |
|---|---|
| `Page.on_change h` | h runs whenever anything about it changes: its address, title, loading, back and forward, what's found, what it's sharing |
| `Page.on_loaded h` | h runs once each page has loaded |
| `Page.on_open h`, `str Page.wanted` | h runs when a link (or a page's script) wants a new tab or window: `wanted` is its address. Without `on_open`, such links do nothing |
| `Page.on_new_view h`, `web.view Page.opened_view` | h runs when the page opens another (a link to a new tab, a sign-in's pop-up): `opened_view` is it, a view of its own beside this one, still this page's to talk to, for the program to show as a tab and give handlers to. With it, `on_open` isn't used |
| `Page.on_close h` | h runs when the page closes itself (`window.close()`: a pop-up that's done) |
| `bool Page.is_calling` | whether the handler that's running is this view's: when one handler serves many views (a browser's tabs), which one it's for |

A browser wants `on_new_view` rather than `on_open`: a sign-in with
Google, Apple or Microsoft opens a pop-up that answers the page that
opened it, and a page opened from its address alone (as `on_open` would
have it) has no one to answer, so the sign-in stops at a blank page.

A page's title can come a moment after it's loaded, so a history that
keeps titles is best kept up to date in `on_change`.

## Sessions and private pages

A session is where pages keep what they keep: cookies (and so being signed
in), caches, a site's own storage. Views share their session's.

| | |
|---|---|
| `web.session web.usual_session` | the one views have unless they're given another: kept on disk |
| `web.set_storage Name` | its folders: `~/.local/share/<Name>` and `~/.cache/<Name>` (`"cabby-web"` unless it's said; said before the first view's added) |
| `web.session web.private_session` | a new private one: kept only in memory, and gone when the program ends |
| `Session.set_proxy Proxy` | its pages fetched through a proxy: `"socks5://127.0.0.1:1080"` (a VPN's own), `"socks5://127.0.0.1:9050"` (Tor's), `"http://host:port"`; `""` the system's way again |
| `bool Session.is_private`, `bool Page.is_private` | |
| `Session.forget` | everything it keeps forgotten |
| `web.session Page.session` | a view's |

A private window's views share one private session, and nothing with the
usual one or any other window's: signed in there, signed in nowhere else.

```cabby
web.session Private = web.private_session
Private.set_proxy "socks5://127.0.0.1:9050"      // through Tor
web.view Page = web.add_view_in self, Private
```

In every session, trackers that follow people from site to site are kept
apart (WebKit's Intelligent Tracking Prevention).

## What a page asks for

A page asks before it shares the screen, or uses the camera, microphone
or location, or sends notifications. The program says yes or no:

| | |
|---|---|
| `Page.on_ask h` | h runs when it asks |
| `str Page.asked` | what: `"screen"`, `"camera"`, `"microphone"`, `"camera and microphone"`, `"location"`, `"notifications"`, `"clipboard"` |
| `str Page.asked_by` | which site: `"meet.jit.si"` |
| `Page.answer Yes` | the answer |
| `bool Page.sharing_screen`, `using_camera`, `using_microphone` | what it's using now |
| `Page.stop_sharing` | stops all three |
| `Page.snapshot Path, Width` | a picture of what's showing of the page, `Width` pixels across (its shape kept), saved as a PNG at `Path` a moment later: WebKit draws it in the background, and `on_change` runs when it's there. A browser's tab cards show them. (In a gui window's page, nothing's saved.) |

Without `on_ask`, every page is told no. Sharing the screen goes through
the desktop portal and PipeWire, which choose what's shared: on a Wayland
desktop with them (Cabpatch, Sway with xdg-desktop-portal-wlr, GNOME) it
works with nothing more to install or turn on.

## Finding words

| | |
|---|---|
| `Page.find Text` | finds it on the page (any case), marked and scrolled to; `""` stops finding |
| `Page.find_next`, `find_previous` | the next or last one |
| `int Page.found` | how many times it's there (`on_change` says when it's known) |

## Scripts of the program's own

| | |
|---|---|
| `Page.add_script Js` | JavaScript put in every page, and every frame of it, as it loads |
| `Page.run_script Js` | JavaScript run once in the page that's there |
| `Page.on_message h`, `str Page.message` | h runs when a page's script sends the program a message |

A script sends one with
`window.webkit.messageHandlers.cabby.postMessage("...")`. A browser fills
in sign-ins this way: its script finds the password box and says so, and
the program sends the saved password back with `run_script`.

## Downloads

What a page can't show is saved in the Downloads folder (a name already
there gets " (2)" added).

| | |
|---|---|
| `web.on_download h` | h runs as each starts, goes on and ends |
| `int web.downloads` | how many there have been: 0 to `downloads - 1` |
| `str web.download_name I`, `str web.download_path I` | its name and where it's saved |
| `double web.download_progress I` | 0 to 1 |
| `bool web.download_done I`, `bool web.download_failed I` | |
| `web.download_cancel I`, `bool web.download_cancelled I` | (a cancelled one has failed too) |
| `str web.download_address I` | where it's from |
| `long web.download_received I`, `long web.download_size I` | bytes so far, and its size as the server said it (0: not said) |

## Testing

A window with web views follows `CABBY_GUI_SCRIPT` as gtk's do; pages load
in their own time, so a test waits for them (`wait 2000`) or ends the
window itself from `on_loaded`. In gui windows a `wait` with pages is a
real one; `text Hello` and `press-key Ctrl+A` press keys in the page
that has them, as a keyboard would; `mouse X Y` clicks and `pixel X Y`
says what's drawn there. `CABBY_WEB_DEBUG=1` tells on stderr what's
handed to WPE (clicks) and what a page asks for (lists, questions, files). `tests/web` has examples, their pages
served by a small web server on the same computer.
