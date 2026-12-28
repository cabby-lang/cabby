# calls — the phone's calls

```cabby
use calls
```

The phone's calls: those made and taken, the contacts with their
numbers and who's a favourite, a call made, and a contact starred,
opened in the phone's own editor, or begun there. CabCall is made with
it.

On an Android phone they're the phone's own. Any app may read them and
make calls once the person allows it (`calls.ask` shows Android's
question; the app asks to read the calls, make calls, and read and change
contacts). A call made goes to Android's own call screen, so the app
needn't be the phone's default. An app that uses this library is offered
for `tel:` links and the phone's own Call button: the number comes as its
first argument (`"tel:0412345678"`).

On a computer linked to the phone over the Wi-Fi (`lib/phonelink.md`),
they're the phone's: its calls and contacts read, and a call made on it.
`calls.ringing` says who's calling it.

On a computer with none linked there are none, but pretend ones, to try a program or test
it: `$CABBY_CALLS` names a folder with `calls.tsv` (a line for each call:
number, kind, when, seconds, between tabs, the newest last) and
`contacts.tsv` (id, name, number, label, a photo's file, `1` if
starred). Calls made are added to `calls.tsv` as `out`, and a star
changes `contacts.tsv`.

| Call | What it does |
|---|---|
| `calls.allowed` | Whether the app may read and make calls and read the contacts. |
| `calls.ask` | Android's question, asked (`true` if it's already allowed). |
| `calls.recent Most` | The calls made and taken, newest first, `Most` at most: a `calls.call` each, with `Number`, `Name` and `Photo` (its contact's, `""` if none), `Kind` (`"in"`, `"out"`, `"missed"`, `"rejected"`, `"blocked"`, `"voicemail"`), `When` (seconds since 1970) and `Seconds` (how long it lasted). |
| `calls.contacts` | Every contact's numbers, A to Z: a `calls.contact` each, with `Id`, `Name`, `Number`, `Label` (`"Mobile"`, `"Work"`), `Photo` and `Starred` (a favourite). |
| `calls.place Number` | A call made, through Android's own call screen (not allowed to call: its dialler, the number typed in). `true` if it went. |
| `calls.ringing` | Who's calling the phone now: its number and name (`""` if not a contact), or an empty list. |
| `calls.set_starred Id, On` | A contact made a favourite, or not. |
| `calls.edit_contact Id` | A contact opened in the phone's own editor (its names, numbers and photo). |
| `calls.add_contact Number` | A new contact begun in the phone's own editor, with this number. |
| `calls.changes` | A number that changes whenever a call's made or taken, or a contact changes: look at it now and then, to know when to read them again. |

```cabby
use calls

int main {
	if !calls.allowed {
		calls.ask
	}
	for C in calls.recent(20) {
		str Who = C.Name.length > 0 ? C.Name : C.Number
		println Who + ": " + C.Kind
	}
	return 0
}
```
