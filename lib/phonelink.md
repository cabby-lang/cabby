# phonelink — a phone's texts and calls, on a computer over the Wi-Fi

```cabby
use phonelink
```

A computer linked to an Android phone on the same Wi-Fi: `messages` and
`calls` on the computer then reach the phone's own texts, calls and
contacts, so CabMessage and CabCall work there as they do on the phone.
Nothing goes through a server: the computer talks to the phone directly,
and only on the network at home (the phone answers only addresses on its
own network: `192.168.…`, `10.…`, `172.16–31.…`).

**On the phone**, an app built with `--app-link` keeps a small service:
a notification says *Linked to your computer* while it's on, which lets it
answer with the app closed. `phonelink.start` turns it on (asking for what
it needs), and `phonelink.new_code` gives a code of nine digits, good for
five minutes, to type on the computer with the phone's address.

**On the computer**, `phonelink.join Address, Code` links it. The phone
gives it a key of 32 random bytes, locked with the code (PBKDF2 and
AES-256-GCM, as `secrets.lock`): a key no one else on the Wi-Fi sees, kept
in the computer's keyring (or, with none, in `~/.config/cabby/link-key`,
readable only by you). Each request and answer after that is locked with
it (`secrets.lock_with_key`), with the time in it: one more than five
minutes old is turned away, as is one not locked with the key.

| Call | What it does |
|---|---|
| `phonelink.start` | On the phone: the link turned on (its notification shown). `true` if it is. |
| `phonelink.stop` | On the phone: the link turned off. |
| `phonelink.new_code` | On the phone: a new code for a computer to type, nine digits (`""` if the link is off). |
| `phonelink.now` | On the phone: a `phonelink.status`, with `On`, `Address` (the phone's on the Wi-Fi, `""` if it's on none), `Code` (one waiting to be typed) and `Computer` (the name of the computer linked, `""` if none). |
| `phonelink.forget_computer` | On the phone: the computer linked forgotten (it must be linked again). |
| `phonelink.linked` | On a computer: whether it's linked to a phone (`false` on a phone). |
| `phonelink.join Address, Code` | On a computer: linked to the phone at that address, with the code it shows (spaces in it are fine). `""` if it's linked, or what went wrong, in words. |
| `phonelink.phone_name` | The phone linked's name (its maker's and model's). |
| `phonelink.phone_address` | Its address. |
| `phonelink.reachable` | Whether it answers now (the same Wi-Fi, its link on). Not at its address (the router gave it another), it's looked for, as `phonelink.find_phone` does. |
| `phonelink.find_phone` | The phone looked for on the network: each address with something listening where the link does is asked a question locked with the key, which only the phone linked can answer; the one that does is kept as its address, and given (`""` if none did). At most once in 20 seconds (`phonelink.find_phone_now`: now). |
| `phonelink.forget` | The computer's link forgotten: its key thrown away. |
| `phonelink.ask What, Arg` | A request to the phone, and its answer (`messages` and `calls` ask with it). |
| `phonelink.file PhonePath` | A file from the phone (a contact's photo), fetched once and kept in `~/.cache/cabby/link`. |

`messages` and `calls` use the phone linked by themselves, when there is
one and no pretend ones (`$CABBY_MESSAGES`, `$CABBY_CALLS`) are named:
a program needs nothing more. `calls.ringing` says who's calling the
phone, for a computer to show it.
