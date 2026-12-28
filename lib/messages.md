# messages — the phone's text messages

```cabby
use messages
```

The phone's texts (SMS): its conversations, their messages, those found by
their words, a text sent, and the contacts' names and photos. CabMessage
is made with it.

On an Android phone they're the phone's own. Any app may read them and
send texts once the person allows it (`messages.ask` shows Android's
question; the app asks to read and send texts and to read contacts). The
phone's default messages app still receives texts first and saves them,
and Android saves the texts sent here too. Picture messages (MMS) and
Google's chat features (RCS) aren't reached.

On a computer linked to the phone over the Wi-Fi (`lib/phonelink.md`),
they're the phone's: read and sent through it.

On a computer with none linked there are none, but pretend ones, to try a program or test
it: `$CABBY_MESSAGES` names a folder with `messages.tsv` (a line for each
message: id, thread, number, words, when, `1` if it's mine, `1` if it's
been read, between tabs) and `contacts.tsv` (name, number, a photo's
file). Texts sent are added to `messages.tsv`.

| Call | What it does |
|---|---|
| `messages.allowed` | Whether the app may read and send texts and read contacts. |
| `messages.ask` | Android's question, asked (`true` if it's already allowed). |
| `messages.conversations` | The conversations, newest first: a `messages.conversation` each, with `Thread`, `Number`, `Name` and `Photo` (the contact's, `""` if none), `Last` (its last words), `When`, `Unread` (how many came unread) and `LastMine`. |
| `messages.in_thread Thread` | A conversation's messages, oldest first: a `messages.message` each, with `Id`, `Thread`, `Number`, `Words`, `When` (seconds since 1970), `Mine`, `Read` and `How` (`"received"`, `"sent"`, `"sending"` or `"failed"`). |
| `messages.search Words` | The messages with those words in them, newest first (200 at most). |
| `messages.send Number, Words` | A text sent: `true` if it went. A long one goes as several parts, joined again on the other phone. |
| `messages.mark_read Thread` | A conversation's texts marked read: only the phone's default messages app may (an app made with `--app-sms`, chosen as the default with `desktop.ask_default "sms"`). `true` if they were. |
| `messages.delete Id`, `messages.delete_thread Thread` | A text taken out of the phone's store, or a whole conversation: only the phone's default messages app may. `true` if it went. |
| `messages.contacts` | Every contact's numbers, A to Z: a `messages.contact` each, with `Name`, `Number` and `Photo`. |
| `messages.changes` | A number that changes whenever a text comes, goes or changes: look at it now and then, to know when to read them again. |

<!-- check -->
```cabby
use messages

int main {
	if !messages.allowed {
		println "not allowed to read texts here"
		return 0
	}
	for C in messages.conversations {
		str Who = C.Name.length > 0 ? C.Name : C.Number
		println Who, ":", C.Last
	}
	return 0
}
```

## The phone's default messages app

An app made with `cabby -c --android --app-sms` can be the phone's default messages app. `desktop.ask_default "sms"` asks the person (Android's own question), and `desktop.is_default "sms"` says whether it is. Once it's the default:

- **Texts come to it first.** The runtime keeps each one in the phone's store, where `messages.conversations` reads it. It shows a notification of who it's from and what it says, and tapping the notification opens the app.
- **Texts it sends** are kept in the store as sent. Android does that only for other apps.
- **`messages.mark_read`** marks a conversation's texts read, and **`messages.delete`** and **`delete_thread`** take a text or a conversation away. Only the default may.
- **Other apps can hand it a text to write.** An `sms:` or `smsto:` address arrives as its first argument (or by `desktop.next_opened`).
- **"Respond with a message"** to a call turned down is sent by it.

Picture messages aren't fetched yet.
