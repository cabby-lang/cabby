# Cabby: a timeline

What was added to Cabby, and when: only what was kept. Where an idea was
tried and then replaced, only the change to what stayed is shown (for
example, `typedef` becoming `aka`).

**About the dates.** From 30 October on, they come from the dated notes in
`Goals.md` and `bench/README.md`, written down as each thing was done.
The first few days have no notes, so their dates come from when the
oldest files in the source folder were last saved. They're right to within
a day or so, and some of that work may be older than the files show. A
few things have no record of when they happened at all; they're listed at
the end.

## Versions

Versions are numbered from 14 November: `cabby --version` says which one
is installed. The minor number goes up with each stage of new things, and
the patch number with fixes alone. From 1.0.0 (21 November 2026), the
major number goes up only with a change that a working program would need
changing for. From 1.79.0, a pull request that only fixes
things takes the next patch number and gets one line below, naming its
pull request (#114, say), where the change is told; only new things get
a section of their own.

| Version | Date | What it brought |
|---|---|---|
| 0.1.0 | 14 November | everything up to the end of 14 November: the first numbered |
| 0.2.0 | 15 November | named time zones, other languages and looser text for dates; zip64 and xz for archives |
| 0.2.1 | 15 November | a fix: the interactive session could crash after a panic inside a function; and `cabby --version` |
| 0.2.2 | 15 November | a fix: on a Mac, two tests of the system library failed, over the Mac's `.local` hostname |
| 0.2.3 | 15 November | a fix to the tests: two runs at once (at the Mac and over ssh) shared one folder for saved games |
| 0.3.0 | 15 November | networks: `POST` and every other method, with headers; progress for big transfers; Cabby programs talking to each other, with connections and servers |
| 0.3.1 | 15 November | the MIT License, with Thomas Paul Whalan's copyright: `LICENSE`, `cabby --license`, and a no-warranty line in `--version` and at the session's start |
| 0.4.0 | 15 November | sound: MIDI keyboards (played through an instrument, and told to handlers) and synthesizers; hearing a recording as it's made; sound from workers |
| 0.4.1 | 15 November | a fix: `listen_here` listened at IPv6's address alone where there is one, so a connection to 127.0.0.1 was refused (on Debian and the Mac); and the networks tests on a Mac without `timeout` |
| 0.5.0 | 15 November | pictures: `use images`, shown on a canvas, and painted by workers and handed to a window whole; tab completion for `cabby.version` and `cabby.license` |
| 0.6.0 | 15 November | text in windows in any language: right to left (Hebrew, Arabic), joined (Arabic), shaped by HarfBuzz; emoji in color |
| 0.6.1 | 15 November | a fix to the tests: the text tests ran on a Mac without `timeout` |
| 0.6.2 | 15 November | a fix to the tests: the text tests' lines are sorted by bytes, as a Mac sorts them differently |
| 0.7.0 | 15 November | zip files with a password: AES-256 made, AES and ZipCrypto read; AES and SHA-1 on the processor's own instructions |
| 0.7.1 | 15 November | an unknown name that's a library's (`archives` without `use archives`) says to add its `use` line |
| 0.8.0 | 16 November | making users and groups: `users.make`, `make_admin`, `set_password`, `remove`, groups, `users.all` |
| 0.8.1 | 16 November | a fix: on a Mac, a user just removed still showed as there (the directory service's cache) |
| 0.9.0 | 16 November | screen readers: gui's windows read aloud on Linux (AT-SPI), `set_description` |
| 0.10.0 | 16 November | 3D: `use world`, shapes, light, a camera, text over it; OpenGL, or Cabby's own drawing; tutorial 87 |
| 0.11.0 | 16 November | models from Blender: `add_model` (glTF), their pictures, bones and animations; tutorial 88 |
| 0.12.0 | 16 November | Bluetooth on Linux: `use bluetooth`, devices, searching, pairing, connecting, a watcher |
| 0.13.0 | 16 November | Bluetooth on a Mac: the same library, through the Mac's IOBluetooth |
| 0.14.0 | 16 November | a web server: `networks.web_server`, pages, JSON, files, forms and cookies |
| 0.15.0 | 16 November | email: `use emails`, messages with HTML and attachments, sent by SMTP |
| 0.16.0 | 16 November | secrets: `use secrets`, random codes, password hashes, locking with a password, signatures |
| 0.17.0 | 16 November | the small libraries: `use brightness`, `use printing`, `use speech`, and `system.set_hostname` |
| 0.18.0 | 16 November | videos: `use videos` on FFmpeg, and gui's `add_video`, with its sound and controls |
| 0.19.0 | 16 November | WebSockets, and HTTPS, `wss://` and encrypted connections of Cabby's own (TLS, through OpenSSL) |
| 0.20.0 | 16 November | `use os` (watching files, signals, disks, processors and memory, programs) and `use linux` (sensors, disks and partitions, USB, modules, settings, services) |
| 0.20.1 | 16 November | encrypted connections and secrets find Homebrew's OpenSSL 4 (or whichever "openssl" it has), not only 3 |
| 0.21.0 | 16 November | pictures changed: scaled, cropped, turned, mirrored, gray, blurred; and text on them |
| 0.22.0 | 16 November | reading email: `emails.mailbox` (IMAP) and `emails.received` |
| 0.23.0 | 16 November | speech heard: `speech.hear`, `hear_for` (Whisper, by whisper.cpp), and `sound.convert_to_wav` |
| 0.24.0 | 16 November | the smaller library items: patterns that look behind and name parts, public keys and Argon2, PostgreSQL, a `directory` held open, programs run with their arguments as a list, a process's errors apart, saving email to a folder, Greek months after a day |
| 0.24.1 | 16 November | a test that relied on how Linux's `ls` ends when it fails (a Mac's ends differently) |
| 0.24.2 | 16 November | on a Mac, a program's `command` is how it was started, its arguments too, as on Linux |
| 0.24.3 | 16 November | built without warnings again (Debian's and the Mac's), and shell.md's example on a Mac |
| 0.24.4 | 16 November | Tab after a library's name completes before its `use` too (`bluetooth.`) |
| 0.25.0 | 16 November | `else` after a statement: a panic caught where it happens (`files.read "notes.txt" else ""`, `else Why { }`); tutorial 90 |
| 0.25.1 | 17 November | `else` drops what the failed calls had made, destructors and all, in compiled programs as in the interpreter |
| 0.26.0 | 17 November | Cabby's own for what was `standard`'s: `Price.text 2`, `random 1 to 6`, `random_seed`, `abs` for every number, `exit`; `printf` follows `stderr` |
| 0.26.1 | 17 November | checks for each computer, of what the tests can only stand in for: `tests/machines/debian.sh`, `arch.sh` and `mac.sh` |
| 0.27.0 | 17 November | a base object's list (or variable) holds what's made from it, each still itself; `extended` and `quadruple` reserved |
| 0.28.0 | 17 November | install packages: an Arch package, a Debian `.deb` and a Homebrew formula, each built from the folder by one script |
| 0.28.1 | 17 November | gtk: a menu's shortcut works in a window with `on_key` too |
| 0.28.2 | 17 November | `CABBY_SOUND_REPORT`: what a video's sound did, for the Mac, where it couldn't be heard |
| 0.28.3 | 17 November | `os.disks` leaves out shares mounted in other people's home folders (they showed 0 GB) |
| 0.28.4 | 17 November | the test video beeps, the same in both channels, so a one-speaker Mac mini plays it |
| 0.29.0 | 18 November | the tutorials in a new order, each using only what came before it: fifteen parts, renumbered |
| 0.29.1 | 18 November | the Homebrew package uses the Apple processor's Homebrew, never an Intel one through Rosetta |
| 0.30.0 | 18 November | "More examples" in 26 chapters: what the libraries' tables list but the chapters didn't show |
| 0.31.0 | 18 November | `pad_left`, `pad_right` and `centered`; a number too big for a `long` is an `unsigned long`; the manual says which Cabby it's for |
| 0.32.0 | 18 November | sixteen new chapters (91 to 106): servers, a web server, WebSockets, encryption, email, the computer, and the desktop; one field read while another is lent |
| 0.33.0 | 18 November | a read-through: changing files in place after bytes, every chapter with "In short" and "Try this", links and appendices put right |
| 0.33.1 | 19 November | the interactive session: a `/*` comment carries on until its `*/`, and why `print` looks different there |
| 0.33.2 | 19 November | chapter 4 shows how to check that two floating-point numbers are close, with `abs` |
| 0.33.3 | 19 November | in the interactive session, a block comment's lines start ` * `, as in Vim |
| 0.34.0 | 19 November | `close_to`, and a warning for `==` on rounded floating-point numbers; chapter 6's comparisons and logic in two tables |
| 0.35.0 | 19 November | `use screens`, `use mouse` and `use keyboard`: the monitors, the pointer and cursor, and the layouts, each desktop's way; chapter 107 |
| 0.35.1 | 19 November | the interactive session: a comment after `{` no longer stops the next line's indent, and indentation messages count only the tabs typed |
| 0.36.0 | 19 November | conditions in symbols only: `is`, `is not`, `and`, `or` and `not` are taken out, for `==`, `!=`, `&&`, `\|\|` and `!` |
| 0.36.1 | 19 November | `keyboard.layouts` on Sway stopped when the tests' own list of layouts wasn't named |
| 0.37.0 | 20 November | who's on the network (`answering`, `pings`); a file's own name as a prefix for its functions; chapters 33, 34 and 51 put right |
| 0.37.1 | 20 November | `tests/machines/later.sh`: the checks still waiting on a real computer |
| 0.38.0 | 20 November | `use csv`; `callback`, a Cabby function for C to call; `cabby -c --checked`, with AddressSanitizer |
| 0.39.0 | 20 November | The last look at names: clearer library names, and messages that all say "can't" |
| 0.39.1 | 20 November | whisper-cli found off the PATH (Arch's ~/.local/bin); a Mac build skips an Intel Homebrew's libffi |
| 0.39.2 | 20 November | Pasting keeps (or gives) indentation; tutorials 28 and 40 show callbacks and CSV |
| 0.40.0 | 20 November | Lists of objects put in order: `.sort_by` a field or a function's key, `.sort_with` a function comparing two |
| 0.41.0 | 20 November | `.upper` and `.lower` for Latin, Greek (polytonic too), Cyrillic and Armenian |
| 0.42.0 | 20 November | Elements at positions written as numbers are borrowed separately: `Scores[0]` lent, `Scores[1]` changed |
| 0.43.0 | 20 November | `link T`: objects pointing at each other without owning, safely, caught when one is gone |
| 0.43.1 | 20 November | The speed check before 1.0: objects made with malloc itself (compiled `objects` 6× faster than C), `.upper`'s quick path back |
| 0.43.2 | 21 November | The last tests on the three computers: the test scripts on macOS's awk, a ping test's address, a warning on Arch |
| 0.43.3 | 21 November | `cabby -c --checked` catches a read past an array's end again: `-O1` at most, and `main` marked too |
| **1.0.0** | 21 November | **Cabby 1.0**: the language and its libraries settled, tested on Debian, Arch and an Apple-processor Mac, and packaged for each |
| 1.1.0 | 21 November | Cabby in a browser: the interpreter built for WebAssembly, with a page to try it |
| 1.1.1 | 21 November | The game page's testing section mended (and the manual tests now catch what broke it); `labs` and `strtol` 64-bit in a browser; wasi-sdk 33 builds it too |
| 1.2.0 | 21 November | `cabby -c --wasm`: programs compiled to WebAssembly, for a web page, as fast as native |
| 1.3.0 | 22 November | Windows and games in a browser: gui and game shown on the page, and played there |
| 1.3.1 | 22 November | `cabby -c --wasm` from an installed Cabby: where it looked for the runtime, and how to have it there |
| 1.4.0 | 22 November | Shadows in 3D (`use world`): the sun's, drawn by OpenGL and by Cabby alike |
| 1.5.0 | 22 November | Physics in 3D: falling, landing, bouncing, stacking and platforms; shapes joined together |
| 1.6.0 | 22 November | Cabby Quest in 3D, part 1: the town, its trees, houses and hero made of joined shapes, walked round tile by tile |
| 1.6.1 | 22 November | The tutorials' files numbered with three digits (`001-hello.cby` to `108-quest-3d.cby`), so they're listed in order |
| 1.7.0 | 22 November | Cabby Quest in 3D, part 2: the areas joined edge to edge, trees all round, the bakery's door and inside, the hills drawn |
| 1.7.1 | 22 November | The 3D hills' steps: six to a staircase, not three |
| 1.8.0 | 22 November | Cabby Quest in 3D, part 3: the townspeople, made of shapes, walking about and talking |
| 1.9.0 | 22 November | Cabby Quest in 3D, part 4: the hills climbed, their stairs, high ground, bridge and ledges |
| 1.10.0 | 22 November | Cabby Quest in 3D, part 5: a battle in the tall grass, in the world itself |
| 1.11.0 | 22 November | Cabby Quest in 3D, part 6: noticed, and Rufus's battle; experience and levels; world text over several lines |
| 1.12.0 | 22 November | Cabby Quest in 3D, part 7: the baker's spoon; questions, a thing to pick up, a quest, and saving |
| 1.13.0 | 22 November | Cabby Quest in 3D, part 8: a title over the world, the game's menu, and options |
| 1.14.0 | 22 November | Cabby Quest in 3D, part 9: the lake; the world moving; swimming |
| 1.15.0 | 22 November | `add_wedge` in `use world`; the 3D quest's ledges as wedges, feet on the stairs, the "!" upright, and one world across areas |
| 1.16.0 | 22 November | Cabby Quest in 3D, part 10: the day passing, the moon, lit windows, and rain |
| 1.17.0 | 22 November | `use world`: removed shapes' room used again (walking between areas no longer slows down), and models that can't be read say why; the 3D quest's day 24 minutes, the sun and moon fading through the horizon, and swimming smooth |
| 1.18.0 | 22 November | Cabby Quest in 3D, part 11: the cave, a lantern, crystals, bats and drips; `--style` no longer asks to drop a call's parentheses when its first argument starts with one |
| 1.19.0 | 22 November | Cabby Quest in 3D, part 12: music and sounds, the rain heard, thunder and lightning; `sound.track`'s methods no longer hang |
| 1.20.0 | 22 November | Cabby Quest in 3D, part 13: the coast, the sea, a pier, boats, palms, gulls, a lighthouse, and Rufus again; glowing shapes in `use world`; the cave's rock solid |
| 1.21.0 | 23 November | The 3D quest, from your testing: rain once every two or three days, smaller raindrop ripples, and the Elder no longer walks off after Rufus |
| 1.22.0 | 23 November | Cabby Quest in 3D, part 14: Ember follows the hero, a step behind, over ledges, up stairs, swimming, and into the next area |
| 1.23.0 | 23 November | Cabby Quest in 3D, part 15: arriving by train at Cabby Town Station, the elder, a home, and Ember given; lines in a map for the 3D quest only |
| 1.24.0 | 23 November | The 3D quest, from your testing: Ember's back legs and swaying tail, running out from behind the hero into a battle, room beside a ledge; one lighthouse, not four |
| 1.25.0 | 23 November | Cabby Quest in 3D, part 16: the train leaving, and coming every three minutes (no ticket); worn out in a battle, and waking beside the elder |
| 1.26.0 | 23 November | `use world`: a model's colors as Blender shows them (glTF's linear colors turned into sRGB), and materials of the older kind (specular-glossiness) read |
| 1.27.0 | 23 November | Cabby Quest in 3D, part 17: Ember a fox, Bruno a black dog, the elder an old man: models made by others (CC BY 4.0, credited), with their animations |
| 1.28.0 | 23 November | Cabby Quest in 3D, part 18: the field mouse and the hill crow as models |
| 1.29.0 | 23 November | Cabby Quest in 3D, part 18: the coast's gulls a model, flying |
| 1.30.0 | 23 November | From your testing: Ember three-quarters the size, and standing about with no jump as it goes round |
| 1.31.0 | 27 November | `key_hold "shift"` (and ctrl, alt) in games and worlds; world text the same on every computer under a script; `make wasm` says where to get wasi-sdk |
| 1.32.0 | 27 November | Cabby Quest in 3D, part 19: Cabbyballs; catching wild Cabbymon; the party, the bag and the book, in the menu |
| 1.33.0 | 27 November | Cabby Quest in 3D, part 20: the party; who leads, following and battling first; the next sent out when one's worn out; each one's level, wounds and experience |
| 1.34.0 | 27 November | Cabby Quest in 3D, part 21: the town through the day; the baker there by day, her shop open once the spoon's back; the spoon found only by day; a bed; the days counted |
| 1.35.0 | 27 November | C files of your own: `use local mylib` builds `mylib.c` beside it (a kept `.so` for the interpreter, compiled in by `cabby -c`), with `mylib.link`'s flags |
| 1.35.1 | 28 November | Cabby Quest fixes: the bakery a room again, not a cave, at night (its line is now `unlit`); a model stops running once it's out in a battle; the follower out of the way when a battle begins; the quest's tests given longer on slower computers; `make wasm` builds again |
| 1.36.0 | 28 November | Cabby Quest in 3D, part 22: switching who's out in a battle; the experience shared among all who battled |
| 1.37.0 | 28 November | Cabby Quest in 3D, part 23: new Cabbymon from your models (a border collie, a cow, a bison, a bear); tall grass in the woods and the meadow, each area saying what lives in it; `tools/prepare-model.py` |
| 1.37.1 | 28 November | `tools/build-sdl-wasm.sh` runs on a Mac (its bash, 3.2, took an empty list for a missing one) |
| 1.38.0 | 28 November | Cabby Quest in 3D, part 24: the Cabbyball thrown, the wild one shrinking in, wobbles, caught or bursting open; a switched-in one hit, not the one gone; the bear and bison centred, and smaller; models' animations moving every bone |
| 1.38.1 | 28 November | wasi-sdk: the one for this computer chosen, and one for another computer said to be |
| 1.39.0 | 28 November | Cabby Quest in 3D, part 25: townsfolk from your models (the baker; a farmer, walking by the pond; a traveller at the station), saying their lines in turn; `tools/prepare-model.py --color`, and smaller files |
| 1.40.0 | 28 November | Cabby Quest in 3D, part 26: denarii, won in battles; the ticket office, open once Rufus is beaten at the coast; a ticket, and the train east to a new halt on the coast, and back; a tutorial's test can start from a saved game |
| 1.41.0 | 28 November | Cabby Quest in 3D, part 27: the credits, read from models/CREDITS.md and rolling up over the town; the hill crow flapping after the hero |
| 1.42.0 | 28 November | Cabby Quest in 3D, part 28: things from your models (a double bed, a fire in the oven, long tables, yachts) and campfires; `tools/prepare-model.py` measures and fits a model, and makes its pictures smaller |
| 1.43.0 | 28 November | Cabby Quest in 3D, part 29: the Deep Forest, dim, its tall grass across it again and again; Pinewood beyond it, whose innkeeper heals; paths that go on beyond a map's edge; the hero facing on, after a wild battle |
| 1.44.0 | 28 November | Cabby Quest in 3D, part 30: a farm in the meadow (the barn, an oak, cypresses) and a store in Pinewood (the old building), from your models; `tools/prepare-model.py --only`, and measuring from every point |
| 1.45.0 | 28 November | Cabby Quest in 3D, part 31: flying, with a hill crow in the party, to any town been to; campfires' light kept with them over a map's edge (parts 28 to 30 too) |
| 1.46.0 | 28 November | Cabby Quest in 3D, part 32: the flight, seen: up over the town, the land below, and down out of the sky over the other town |
| 1.47.0 | 28 November | Cabby Quest in 3D, part 33: running, with Shift; the one following runs after the hero until it's caught up |
| 1.48.0 | 28 November | Cabby Quest in 3D, part 34: over the world, flying all the way, no fade; a map of where each area is; the treetops between the woods and Pinewood |
| 1.49.0 | 28 November | Cabby Quest in 3D, part 35: a mountain east of the meadow, three levels high, stairs on every side climbing whichever way; the camera rising over a cliff |
| 1.50.0 | 28 November | Cabby Quest in 3D, part 36: the whole world round the town on the title; no shadows high up; the mountain joined to the coast. `shapes_in` lists shapes in the order they were added, even in removed ones' places (the flight back from Pinewood) |
| 1.51.0 | 28 November | Cabby Quest in 3D, part 37: the summit, an edelweiss to pick, a post, and the sentinel, a rare Cabbymon battled once; things put at the ground's height. The world drawn from half as far as the nearest shape: no stripes far off |
| 1.52.0 | 28 November | Cabby Quest in 3D, part 38: trainers on the mountain, who see the hero and battle them, and battle again, stronger, when talked to |
| 1.53.0 | 28 November | Cabby Quest in 3D, part 39: the hollow, a cave in the mountain; its ledge, hopped down to a tunnel into the cave by the lake, one way only |
| 1.54.0 | 28 November | Cabby Quest in 3D, part 40: the isle, sailed to from the coast with the sailor, over the sea; sea gulls in its tall grass |
| 1.55.0 | 28 November | Cabby Quest in 3D, part 41: the forester, lost in the Deep Forest, found; his thanks, and his store, selling Cabbyballs for denarii |
| 1.56.0 | 28 November | For Kiln, a 3D modeller in Cabby: `world`'s shapes of your own (`add_mesh`, `set_mesh`), lines (`add_line`), where a place is in the window (`screen_x`, `screen_y`), the mouse's buttons as keys and its wheel; `bytes`'s 4-byte floats |
| 1.57.0 | 28 November | Kiln, stage 2: its model, in Cabby (`apps/kiln/model`): parts of corners and faces, six shapes to begin with, moving, turning, scaling, extruding, merging, deleting, undo; `.glb` files written and read |
| 1.58.0 | 28 November | Kiln, stages 3 and 4: the editor (`cabby kiln.cby model.glb`): the view dragged round and zoomed; object and edit modes; corners, edges and faces chosen; G, R, S with X, Y, Z; E, F, M, X; Shift-A, Shift-D; Ctrl-S, Ctrl-Z; and F5, the model's own script run on it |
| 1.59.0 | 28 November | Kiln, stages 5 and 6: rigging (bones added and extruded, parts skinned to them with automatic weights, posed) and animation (a timeline, keys, playing); skins and animations in `.glb`, written and read, played by the world library |
| 1.59.1 | 29 November | Kiln moved to its own repository, [cabby-lang/Kiln](https://github.com/cabby-lang/Kiln), with its history; and `os/facts` allows for memory changing between its reads |
| 1.60.0 | 29 November | Panels over the world (`add_panel`: boxes, rounded, see-through, in front of what came before), and a text's `width` and `height`: for Kiln's toolbars and their hints |
| 1.61.0 | 29 November | The Linux tools in Cabby, part 1 (tutorials 149 to 152, Part XX of the manual): `cat`, `head`, `tail` and `wc`; tutorials given files to work on, and standard input |
| 1.62.0 | 29 November | The Linux tools, part 2: `grep` (tutorial 153), with `-ivncwloFr`; and `patterns.problem`, what's wrong with a pattern, without a panic |
| 1.63.0 | 29 November | The Linux tools, part 3: `ls` (154) and `find` (155); a directory's modes, owners, links, link targets and disk sizes; `os.to_terminal` and `os.terminal_width` |
| 1.64.0 | 29 November | The Linux tools, part 4: `cp` (156), `mv` (157) and `rm` (158); a directory removes a link as itself |
| 1.65.0 | 29 November | The world library: a window's size as it is now (so a tiling window manager's resizing is followed); an orthographic camera; pictures over the world, from a file or from bytes; the number pad's keys. `bytes` in base64 |
| 1.66.0 | 29 November | File dialogs in the world library: where to save, and a file to open, the desktop's own, answered a frame at a time |
| 1.67.0 | 29 November | See-through shapes in the world library: a color with a fourth pair (`#33669980`), blended over what's behind it; and what's typed (`on_text`, `typed`) |
| 1.68.0 | 30 November | Big meshes, quick: `set_mesh` gives C a mesh's points and triangles all at once, and the world library's meshes grow by half again, not a point at a time |
| 1.69.0 | 4 December | Three for the language: `?:` (`Ready ? "go" : "wait"`), defaults for fields (`int Legs = 4`), and `.copy` made by Cabby for structs and objects, a field at a time |
| 1.70.0 | 4 December | Generics: `object stack<T>`, `struct pair<K, V>`, and `T lesser<T> T A, T B`, each made for the types it's used with (a function's worked out from what it's given) |
| 1.71.0 | 4 December | Enums whose cases carry data (`enum shape { circle double Radius ... }`), made as `shape.circle{2}` and taken apart by `switch S { case circle C: ... }`, every case handled |
| 1.72.0 | 4 December | A model that doesn't fall is solid where its meshes are (a box round each), not one box round all of it: two boxes in one .glb, and a hero walks between them; `touches` and the mouse the same |
| 1.73.0 | 4 December | Enums carrying data made for types: `enum option<T> { some T Value \n none }`, `option<int>.some{3}`, `option<T>.none` in a generic function |
| 1.74.0 | 4 December | Borrowing tells `Parts[I]` from `Parts[J]`: elements at positions that are variables are parts of their own, checked as it runs to differ (a panic if they're the same), the lent one's variable kept from changing |
| 1.75.0 | 5 December | Physics for an open world: shapes solid where their triangles are (a wedge a ramp, a hill from Blender a hill), slopes and steps (`set_climb`), rays (`ray_hit`), shapes that tumble (`set_tumbles`: crates tip and land on a face, balls roll, stacks stand), water (`add_pool`: what's lighter floats) and fluids in drops (`add_fluid`, `pour`) |
| 1.76.0 | 5 December | More physics: a hero shaped like a capsule (`set_capsule`), cylinders that roll, joints (`pin`, `hinge` with motors and limits, `rope`) for doors, lanterns and wheels, cloth (`add_cloth`: flags, curtains, capes) and shapes that shatter (`set_breaks`, `shatter`) |
| 1.77.0 | 5 December | What playing the physics found: a hero not thrown up by crates or stepping back onto a box in the air, finer drops (`set_drop_size`) not flung out by a hero jumping in, water's current (`set_current`), drops joining water, and a waterfall in the playground |
| 1.78.0 | 5 December | Shapes that break into shards, cut at random (a pane cracking out from where it's hit; `set_shards false` for blocks), capes tethered so they're pulled free rather than stretched, and heroes walking up ramps again |
| 1.79.0 | 5 December | Water that ripples (what falls in, wades through or splashes in rings it; `top_at`), a shine (`set_shine`: the sun glinting off water), shapes that melt into fluid (`set_melts`, `melt`) and ground that soaks it up (`set_soaks`), and many crates without slowing down; water's flicker gone |
| 1.80.0 | 5 December | Fluids drawn as one smooth surface (metaballs; `set_smooth`), drops that cling to each other and to what they touch (`set_stickiness`: a drop on a dipped finger), melting in bigger drops so it's quick, and nothing pushing a drop through a floor |
| 1.80.1 | 6 December | See-through shapes (glass, water, fluids) cast no shadow: no stripes on water in a glass (#117) |
| 1.81.0 | 6 December | C libraries: `extern library`, callbacks kept as values (a struct's field, a variable), `offsetof` and a struct found from a field inside it, `addresses.text`, and `cabby bind` (a library's headers as Cabby declarations, checked by a C compiler) |
| 1.81.1 | 6 December | `cabby bind` fixes from binding wlroots: a struct behind a pointer no longer half laid out, callbacks giving `unsigned int`, a struct named as a function, names in capitals (#119) |
| 1.82.0 | 6 December | Panels: a gui window as a bar, launcher, popup or background (a layer surface on Wayland), `show` and `hide` beside the window running, canvases that fill their window, round rectangles, `text_width`, and SVG path data drawn (`path`) |
| 1.83.0 | 6 December | See-through windows (`set_background "transparent"`), pictures fitted into a box (`image_fitted`, `gui.is_picture`), double clicks, the mouse wheel and the mouse leaving a canvas, a window's focus (`has_focus`, `on_focus`), and Ctrl and Shift held with a click |
| 1.84.0 | 7 December | A panel's size changed while it shows (and a bar's room with it), dragging (`gui.mouse_held`, and `drag` in test scripts), and thin slanted lines that show |
| 1.85.0 | 7 December | SVG pictures (nanosvg): an icon theme's icons on a canvas and in `images`, drawn sharp at the size wanted (`images.load_fitted`); a photo scaled twice as fast; the Wi-Fi's name read without a scan for networks; a crash in panels mended (a layer surface's news written into freed memory) |
| 1.85.1 | 7 December | A key repeated into a window that never saw it pressed is passed over: Escape, pressed in a panel that closed, went on repeating into the next one shown, which closed at once (#124) |
| 1.86.0 | 7 December | Processes in a terminal of their own (`in_terminal`, `resize`, `on_output`, `read_output`: a pseudo-terminal, for a terminal emulator), a window that takes what's typed as text (`on_text`), the clipboard (`gui.clipboard`, `gui.set_clipboard`), and a canvas's clipping (`clip`, `unclip`) |
| 1.86.1 | 7 December | A panel shown again forgets the keys held in it before: Enter, still repeating after it started a program from cabbar's launcher, started it again the next time the launcher showed; a gui program asked to end (kill, or its session over) ends: before, cabbar's bars went on running, unseen, after Cabpatch had (#126) |
| 1.86.2 | 11 December | Building a program whose library's native code isn't there is an error that says so (it linked without it, and the linker listed every function missing); the panel test waits for Sway to say a bar's taller |
| 1.86.3 | 11 December | A window hidden and shown again draws its pictures again (they'd gone: their textures were found for a renderer that had gone, at the same address) |
| 1.86.4 | 12 December | `CABBY_DEBUG=pictures`: what a program does with its pictures, said on stderr |
| 1.87.0 | 12 December | A D-Bus signal for one program only (`dbus.signal_to`), 16-bit values (`add_short`, `add_ushort`), and Cabby's loop's files for a loop of a program's own (`events.fds`, `events.step_now`); `use json` with a C library's struct of structs: for Cabpatch's screen-reader keys |
| 1.88.0 | 12 December | A canvas read part by part by a screen reader (`part`, `part_detail`, `part_checked`, `part_selected`, `part_value`, `focus_part`); a reader started after the program finds it |
| 1.88.1 | 13 December | A key that closed a panel works the first time it's pressed in the panel shown again (it was taken as repeating) |
| 1.88.2 | 13 December | Programs come quickly with a screen reader on (they drew themselves before each of its questions); a panel's `set_keyboard` changed once it's made |
| 1.88.3 | 13 December | Windows and panels are Wayland's where there's Wayland (SDL chose XWayland under Cabpatch, and cabbar's bar came as tiled X windows) |
| 1.88.4 | 14 December | A window shown again is activated again, for a screen reader (Orca kept the arrows for the window beneath cabbar's control centre) |
| 1.88.5 | 14 December | `CABBY_DEBUG=keys`: each key as it comes, which window it's for and where it goes |
| 1.88.6 | 14 December | A screen reader's questions answered at once: Orca says a part as the keys reach it, not a second and a half after; tests/orca, the real Orca reading a canvas |
| 1.89.0 | 15 December | A canvas draws a picture in memory at any size, or a part of it zoomed (`picture_scaled`, `picture_part`): by the screen's hardware, for Cabview |
| 1.89.1 | 15 December | Photos read quickly: a JPEG by libjpeg-turbo when it's there, read smaller as it's read (`images.load_near`, and `load_fitted`); a big picture halved, turned and mirrored many times quicker; a file's size from its first bytes; a gui program's app id said outright (its name); a worker started again from its own message handler kept its messages |
| 1.89.2 | 15 December | Tab comes to a window's `on_key` when there's nothing in it to move between (a canvas alone): Cabview's tools, with the keys |
| 1.90.0 | 15 December | A canvas's right click (`on_right_click`), its button let go (`on_release`), and files dropped on it from another program (`on_drop`, `dropped`, `on_drag_over`): for CabRider's menu and its dragging and dropping |
| 1.91.0 | 15 December | Files dragged out of a window into another program (`drag_out`, `on_dragged_out`, `dragged_as`), on Wayland: gui starts the drag itself, on SDL's connection; a canvas pressed and dragged is told where the mouse is outside it too |
| 1.92.0 | 16 December | What's on a screen, as a picture (`gui.snapshot`), by the compositor's screencopy; and keys typed for a person into the window with the keyboard (`gui.type_key`), by a virtual keyboard: for cabbar's workspace carousel and on-screen keyboard. And quicker: no drawing after a timer or a mouse move unless asked, waiting on Wayland's connection, fonts' files kept |
| 1.93.0 | 16 December | Choosing a file, gui's own (drawn over the window, at once). The look: one set of colors, roundness and the rest that every window is drawn with, gui's own parts and a program's canvases alike (`"@accent"`), from a look file a desktop writes (`~/.config/cabby/look`), and a program's own (`gui.set_look`) |
| 1.94.0 | 18 December | A lock screen: a panel on the `"lock"` layer locks the session (ext-session-lock), `gui.locked` and `gui.unlock`; the login's own password checked as logging in checks it (`secrets.login_password_right`, PAM's), for cablock. Cabpatch's mouse settings (`mouse.can_change` there), and `dbus.try_system` |
| 1.95.0 | 18 December | A D-Bus call answered later (`Bus.answer_later`, `reply_later`, `fail_later`), once the person's answered: for cabbar's polkit agent |
| 1.96.0 | 18 December | Windows no longer keep the screen from locking or turning off (`gui.keep_screen_on` asks for it, while a film plays) |
| 1.97.0 | 18 December | The keyboard library knows Cabpatch; `gui.layout_keys` and `gui.type_key_in`, for an on-screen keyboard in any layout |
| 1.98.0 | 18 December | `use camera`: cameras, their settings, pictures and live views; the camera chosen, and settings kept |
| 1.99.0 | 18 December | A print dialog of gui's own (`ask_print`); `use settings`: programs' own settings, described for Cabsettings, and Cabby's icon theme |
| 1.99.1 | 19 December | Under Cabpatch, gui's windows without libdecor: in its minimal style they never came; a process's terminal output read without waiting (`read_output_now`) |
| 1.100.0 | 19 December | `use web`: web pages in gtk windows (WebKitGTK), private sessions, proxies, screen sharing; the look in gtk; `use vpn`; secrets locked with a key, and kept in the keyring |
| 1.100.1 | 20 December | A library that wasn't built (WebKitGTK or FFmpeg missing when Cabby was) says what to install, compiling or running, and `make` says so last |
| 1.100.2 | 20 December | A page's pop-ups (a sign-in with Google) are views of their own, still talking to the page that opened them (`on_new_view`, `on_close`) |
| 1.101.0 | 20 December | `use web` in gui windows too: the same web views, drawn by WPE WebKit off screen and shown by gui |
| 1.102.0 | 20 December | In gui windows, a page's right-click menu, its prompt, and input methods; under Cabpatch, gtk windows have no GTK title bar, and their on_focus is heard |
| 1.103.0 | 21 December | A web session can allow cookies to sites shown inside another page (`allow_other_sites_cookies`), for sites that won't work without them |
| 1.104.0 | 21 December | `set_edge`: a lined edge of a widget's own, drawn over what it shows (a web page's card lit while it has the keys) |
| 1.104.1 | 22 December | `screens.desktop` under Cabpatch is "cabpatch" (it panicked: tutorial 107 failed there); Bluetooth asks whether BlueZ is running before asking it, not waiting 25 seconds where it can't start |
| 1.105.0 | 22 December | `emails.mailbox.latest_headers`: the newest messages with only their headers, quick, for a list (CabMail's); gui windows let workers run while they wait |
| 1.106.0 | 22 December | A download's address, bytes so far and size, and whether it was cancelled (`web.download_address`, `download_received`, `download_size`, `download_cancelled`): Cabweb's downloads strip |
| 1.107.0 | 22 December | A mailbox waits for new mail (`wait_for_change`, IMAP's IDLE), searches on the server (`search_headers`, Gmail's own search there), finds messages by a header (`with_header`), and fetches a list's headers in one go; a message's own headers (`set_header`) |
| 1.108.0 | 22 December | `use schemes`: the desktop's colour schemes, kept once for every program that shows or writes them (Cabpatch, Cabsettings) |
| 1.109.0 | 22 December | A panel made ready to show without showing it (`window.prepare`): cabbar's first clicks as quick as its next |
| 1.110.0 | 22 December | Cabby for Android: `cabby -c prog.cby --android` makes an app (`make android` builds the runtime, gui, game, SDL 3, OpenSSL and libcurl for it), tested in the emulator |
| 1.111.0 | 23 December | `use pdfs`: PDF files read with Poppler (pages drawn as pictures, their text, words found, links, contents); `gui.forget_picture`; `web.view.snapshot`, a picture of a page; a canvas's `density` |
| 1.112.0 | 23 December | Android: notifications, sound, an app's version, and signing for release |
| 1.113.0 | 23 December | Android: web pages in a gui window (Android's WebView), and the camera; `cabby --missing` and `cabby --get` |
| 1.114.0 | 24 December | the web library in gui windows on a Mac (its own WebKit); QR codes read and made; a save dialog's name typed; worlds that rest when idle; a phone's keyboard fresh for each box drawn |
| 1.115.0 | 26 December | a Mac's Keychain as the keyring; filled paths keep their holes; Caps Lock's sign on passwords; a phone's typing into a canvas as the text it makes; files opened on a phone with their kind (an .apk to the installer); Debian's package numbered by its newest commit's time |
| 1.116.0 | 26 December | a mailbox's failures reported, not a panic (report_failures); apps in Android's Share list (--app-shared), several files at once; Open and Save under Cabpatch: CabRider's chooser; on a phone, the login check asks the phone's own lock |
| 1.117.0 | 26 December | a home screen: desktop.apps (icons and all), launch, app info, uninstall, Android's panels, the torch, the volume and the brightness on a phone; --app-home; a phone's status bar and buttons kept clear of; Android's own picker for a file to open; a Mac's page password box typed into once |
| 1.118.0 | 27 December | the messages library (a phone's texts); the phone's notifications; words shared between the Cabby apps; Android's picker to save; Home pressed on a home screen; a fling told (flinging, pan_speed, stop_fling) |
| 1.119.0 | 27 December | desktop.share: a file handed to Android's share sheet (opened, on a computer); the phone's default apps (desktop.is_default, ask_default, --app-browser, --app-sms: texts received, kept and told of; messages.mark_read); a Mac's computer password checked on a thread (a forked child crashed) |
| 1.119.1 | 27 December | fixes (#209): a phone's apps (desktop.apps) given at once when none has changed, not each looked up again; on a phone, a picture wanted small (images.load_near, CabRider's thumbnails) read by Android at a fraction of its size, and HEIC and WebP read |
| 1.120.0 | 27 December | a phone's keyboard with capitals for a canvas (set_input "sentences", "name"); emoji drawn on a phone; a picture opened from another Cabby app seen in its own folder; messages.delete and delete_thread; a Mac's programs signed ad hoc, so the keychain remembers them |
| 1.121.0 | 27 December | look.text_box: a box typed into on a canvas that works as a text box does (clicked, dragged across, Shift and the arrows, Ctrl+A, C, X, V), for every app's boxes; the save dialog's name box the same; a floating canvas's on_click_away; a text area's set_cursor, cursor and focus; a tab drawn as four spaces' room (it was a box) |
| 1.122.0 | 28 December | gtklook: the look library for a GTK program (Cabweb's boxes); look.text_box's Shift and Ctrl seen as held, as GTK's canvases name keys; on a phone, a picture opened lends those beside it, and a Cabby app keeps them with it; the calls library (CabCall's) |
| 1.123.0 | 28 December | a phone's keyboard's letters into a canvas as they're typed (not a word at a time); its keyboard back when a box is tapped after the phone's locked; look.text_box over several lines (Wrap: a tap puts the caret there, Up and Down a line); a messages app's conversations read quickly; a file browser no longer asks to install apps (Play Protect blocked it): an .apk opens in the phone's Files app; a phone's calls read quickly (each number looked up once) |
| 1.123.1 | 28 December | an Android app asks for the microphone only if it records (sound.record), not whenever it plays sound; a picture handed over with those beside it starts the app at once, the others copied in behind it; the phone's keyboard no longer comes back with an app (a home screen) that isn't being typed into; what's typed after Delete no longer garbled (Delete sent as a key taken out of the keyboard's copy too; a tap restarts the keyboard); a messages app's contacts quickly; a text box of several lines shows all of a two-line message |
| 1.124.0 | 28 December | sound's pitch found to a cent or so: looked for again at the whole rate, and over sixteen waves of a low note |
| 1.125.0 | 28 December | --app-installer (an app that may install an .apk, with no network), desktop.read_package and desktop.install; a file browser's .apk handed to CabInstall, or opened in the phone's Files app (Samsung's My Files too) |
| 1.130.0 | 29 December | desktop.notify_with and desktop.next_action: a notification clicked, and its buttons (Reply, Call back), on a computer (the notification server's actions) and a phone (Android's); a text's notification on a phone opens its conversation, with Reply typed in it and Mark as read; dbus: signals read when asked; speech.listener's set_quick |
| 1.131.0 | 29 December | drums: sound.play_drum, a drum kit of Cabby's own where there's no SoundFont (a phone), and sound.sequencer: patterns of steps played by the mix at their exact moments, an order of patterns, swing, a count-in and a click, saved as WAV or as a song (MIDI); tutorial 159 |
| 1.132.0 | 29 December | speech.start_hearing: a phone's own speech recognizer, what's said heard as it's said (speech.hearing, heard_all); --app-assist: the phone's digital assistant app, opened by holding Home; CabAsk built on them |
| 1.133.0 | 30 December | cabby -c --library: a library of Cabby code compiled once (libcabby<name>.so, .a and its header), run compiled by the interpreter, the interactive session and compiled programs; use local finds a built library beside its header; extern functions give back a str (C's text, copied); the part under the mouse lit, the same in every program (each pressable canvas part; look.hover for the rest) |
| 1.133.1 | 30 December | the file dialog's test of a network drive's place: right on a computer with a USB drive in it, or a network drive it can't open |
| 1.140.0 | 1 January 2027 | libraries of Cabby code: objects made from more than one, lists of them lent for changing, and json, cross; the ssh library (libssh's: host keys checked as OpenSSH checks them, commands, SFTP); tutorial 160, scp |
| 1.140.1 | 2 January 2027 | a window run by a test's script (CABBY_GUI_SCRIPT) draws the usual fonts (sans, serif, monospace) with DejaVu's, where it's installed: what a test presses is where it was, whatever the computer's own fonts |
| 1.140.2 | 2 January 2027 | a gui window's wait shares Wayland's connection with SDL 3.4's cursor thread (a drag's files reached the window they were dropped on, not only sometimes); CABBY_SOUND_IN's file heard by a test script's clock; tests/os/signals.cby looks for its sleep until it's there |
| 1.140.3 | 2 January 2027 | files dragged out of a gui window on Wayland: a page by the pointer (two, one behind the other, for more than one), how many on a badge at its foot |
| 1.140.4 | 2 January 2027 | tutorials/mandelbrot.png (what tutorial 66 makes as it runs) out of the repository, and ignored: a pull no longer stops over the one running the tests made |
| 1.139.2 | 1 January 2027 | shell.run, shell.status and shell.program let the lock go while their command runs: a worker's commands no longer hold up the window's thread |
| 1.139.1 | 1 January 2027 | files on the clipboard on a Mac: the pasteboard's own file URLs, so Finder and another program see them |
| 1.139.0 | 1 January 2027 | files dragged out of a window on a Mac; files on the clipboard; CABBY_DEBUG=drags; Mac programs signed by Cabby's own identity (their kept secrets stay theirs through rebuilds); the packages tests beside a real libsmb2 |
| 1.138.0 | 31 December | sound.levels (a waveform's bars); videos' picture_fitted (a thumbnail, never a panic); videos on Android (what one is, and a picture from it, by MediaMetadataRetriever) |
| 1.137.2 | 31 December | shares: a connection gone (a phone's app behind another) connected again as it's next used, not said to have no such folder |
| 1.137.1 | 31 December | tools/build-libsmb2.sh: installed with sudo when some of the place it goes isn't yours (an Intel Homebrew's /usr/local holding root's include/smb2); Shift's characters given to a window's on_key as the layout makes them (Shift+; was ";": "smb;//", and a password with "#" didn't work) |
| 1.137.0 | 31 December | canvas.set_typing_at: on a phone, only a touch on the box typed into brings the keyboard back; build-libsmb2.sh on a Mac: no Kerberos said up front, built for the cabby's processor |
| 1.136.1 | 31 December | tools/build-libsmb2.sh: libsmb2 built from its source, for a Mac (Homebrew hasn't one), by cabby --get there; an unknown package left out, not stopping the rest |
| 1.136.0 | 31 December | a compiled library's lookups, objects made from each other, and lists of its objects cross; CABBY_KEYRING=none; a Mac's alarms by their program's name |
| 1.135.1 | 30 December | the desktop libraries' questions (wpctl, nmcli, lpstat...) stopped after 2 s unanswered, said, and rested a minute; a crash's backtrace; a frame that waits long to be shown, said |
| 1.135.0 | 30 December | a finger drawn up or down a text area, list, table or scrolling column scrolls it (and flings); a tap is still the caret's, held still first it chooses words |
| 1.134.0 | 30 December | a compiled library's lists, structs and objects cross: extern cabby (Cabby's own values, as compiled code lays them out); the header's structs, enums and constants as written, its objects holding the library's own; a panic inside it caught by else; in Cabemu, the interactive session's inputs marked (OSC 133), each a card; use widgets (a window on the desktop, under the windows); desktop.launch_with |
| 1.129.0 | 29 December | speech on a phone: Android's text-to-speech, eSpeak NG's engine first (Latin, Ancient Greek); speech.can_speak_language |
| 1.128.0 | 29 December | --app-dialer: the phone's default phone app, with its own call screen (calls.in_call, calls.answer, calls.decline, calls.hang_up, calls.set_muted, calls.set_speaker, calls.set_held, calls.press_key, calls.swap); a ringing call full screen over the lock screen, the screen off near the ear |
| 1.127.1 | 29 December | phonelink: the phone found again on the network when the router gives it another address; a text box's dot can be chosen (look.text_box.Dot) |
| 1.127.0 | 29 December | phonelink and --app-link: a computer linked to a phone on the same Wi-Fi, with a code; messages and calls on the computer reach the phone's texts, calls and contacts; calls.ringing; a phone's keyboard's word forgotten when typing starts afresh (text chosen, copied and pasted over no longer lost a letter) |
| 1.126.1 | 29 December | images.exif_thumbnail: a photo's own small picture, from its first bytes |
| 1.126.0 | 29 December | a picture's neighbours on demand: all of them lent (up to 1000), fetched as the viewer wants them (.coming, .wanted), those it's gone past taken away; a phone's symbols (▾ ✓ ⌄) from its own symbol fonts, not boxes; look.text_box's scroll, and a drag past its edge scrolls it |
| 1.125.1 | 29 December | a phone's apps (desktop.apps) kept in a file: a home screen started again has them at once; a picture lends up to 100 beside it, and those still coming (a folder's .coming) |

---

## Late October 2026: the beginnings

### 27 October (or a little before): the language itself

- **Cabby**: a compiled language written in C, inspired by C. A single
  program, `cabby`, holds both a compiler and an interpreter. Programs
  are `.cby` files and headers are `.hby` files. (`.cab` was passed over:
  it's Microsoft's Cabinet format. The program was first `lang_cli`, then
  `cabbyc`, and finally just `cabby`.)
- Blocks are marked by indentation, with tabs only, and there are no
  semicolons. Control flow needs no parentheses: `if X > 3 {`.
- `&&` for "and" and `&` for bits are kept firmly apart.
- **Objects** with methods and **multiple inheritance**. In a diamond,
  the shared parent is one copy, as in Python, not two, as in C++.
- **Ownership**, after Rust: values are moved and dropped (freed)
  automatically, and this is checked before the program runs. References
  (`T &`, `const T &`) are borrows that can't be returned or kept in
  fields.
- String literals can be used as borrowed `&str`, or copied into an owned
  `str`.
- Interpreting is the default (`cabby prog.cby`). `-c` compiles to a
  native program through LLVM.

### 28 October: the interactive session

- Running `cabby` with no file starts an interactive session, as Python
  does. On leaving, it offers to save what was typed as a program.
- The first tests: the session's own (tests/repl), and programs split
  into several files.

### 29 October: Vim, and programs in several files

- Vim support: syntax highlighting, auto-indenting, and recognizing
  `.cby` files.
- Headers come in with `use` (replacing `#use x.hby`: no `#` and no
  ending needed), and a program's own files with `use local`.

### By the end of October (dates not recorded)

- **Bare calls**: everything after a call's name is its arguments
  (`print (a + b) * 2` prints the product); `name(...)` is simply the
  same call in parentheses. Comparisons inside arguments simply work out
  (`2 == 2` gives `true`).
- **For loops in words**: `for i in n`, `for i in a to b`,
  `for i in a down to b`, `by step`; `in`, `to`, `down` and `by` reserved.
- **String tools as methods**: `.length`, `.copy`.
- **Conditions in words**: `is`, `is not`, `and`, `or`, `not`, beside the
  symbols. Loops: `until` and `do ... until`.
- **`aka`** for another name for a type (`double aka celsius`), in place
  of `typedef`.
- **The gui library** (`use gui`), on GTK4: a window, its title, buttons,
  and handlers in the style of hardware interrupts (`Ok.on_click say_hello`).
  Names are namespaced (`gui.window`) so that `tui` could come later
  without clashing.
- **The tutorials and the manual**: a `.cby` tutorial for each feature,
  gathered into one book, `tutorials/tutorials.md`, with contents and
  links.
- `sudo make install`, so `cabby` runs from anywhere.

---

## 30 October

- **The style guide**: `STYLE.md` and the manual's Appendix J. Types and
  functions are lower case with `_`, variables and fields capitalized
  (`DateOfBirth`), constants in capitals. `cabby --style` checks names,
  and `make test` keeps the tutorials, manual, libraries and benchmarks
  following it.
- **A reference page for each library** (`gui.md`, `math.md`, `strings.md`
  and the rest), installed next to the headers.
- **More of the gui**: check boxes, drop-down lists, multi-line text,
  lists, sliders, progress bars, pictures; dialogs (messages, yes/no
  questions, opening and saving files); columns inside rows, separators,
  graying out and hiding; several windows, and timers.
- **Benchmarks**: seven programs, each written in Cabby, Python, C and Rust
  (start-up, calls, loops and arrays, floating point, sorting, strings,
  objects). Time and memory are measured by `bench/run.py`, and a bug was
  found and fixed along the way.

## 31 October

- **Speed, compiled**: objects allocated with `malloc` and zeroed in
  place (the objects benchmark went from 1.8× C's time to level with C);
  `s[i]` checked and read inline; numbers turned into text without
  `printf`; `a + b + c` joined in one allocation (strings went from 1.8× C
  to level).
- **Speed, interpreted**: local variables come from a reusable stack and
  temporaries are recycled (about 30% fewer instructions in code heavy on
  calls).
- Found: fib's gap to C is gcc's own trick. C compiled with clang, as
  Cabby is, takes the same time as Cabby.
- **Streams**: `stdout` and `stderr`. A stream goes in front of a call
  (`stderr report "disk full", 28`) and catches everything that call
  prints, so functions are written once with plain `println`.
- **Input**: `read_line` (a line, without its Enter) and `input "Name: "`.
- **`list`**: `.add`, `.insert`, `.remove_at`, `.take_last`, `.clear`,
  `.contains`, `.find`, `.copy`, slices `L[a to b]`, and `for X in L`
  (over arrays and strings too).
- **String tools**: `.contains`, `.starts_with`, `.ends_with`, `.find`,
  `.replace`, `.trim`, `.upper`, `.lower`, `.repeat`, slices `s[a to b]`,
  `<` and `>` for dictionary order, `.split` and `.join`.
- `cement` reserved, for build-time choices later.

## 1 November

- **Tab completion** in the interactive session: `files.` then Tab lists
  what's there, as do variables' fields and methods, and partial names.
- **`use tui`**: the gui's windows in a terminal, with the same shape
  (`tui.window`, `build`, handlers), focus, shortcuts, colors and boxes.
  Manual chapter 39.
- **`use files`**: `read`, `lines`, `write`, `append`, `exists`, `size`,
  `copy`, `rename`, `delete`. Files are also streams
  (`files.open_to_add`, `open_to_write`, `open` with `read_line` and
  `at_end`), closed when dropped. A missing file is a panic that says
  why; check first with `files.exists`.
- **`use directories`**: `list`, `all_files` (the whole tree), `exists`,
  `make`, `remove`, `rename`, `current`, `change_to`, `home`.
- **`use shell`**: `shell.run`, `shell.status`, and environment variables.
- **Lists**: printed whole with `println`, `.sort` (numbers, `bool`,
  `char`, `str`), and `.reverse`.
- **`lookup`**, Cabby's dictionary: `lookup str int Ages = {"Ada": 36}`,
  `contains`, `remove`, `keys`, `values`, `for Name, Age in Ages` in the
  order added. Manual chapter 17.
- The C headers tidied: `string` renamed `strings`, and `stdio` and
  `stdlib` merged into `standard`. What Cabby's built-ins already do
  (`puts`, `atoi`...) was dropped, and using an old name says what to use
  instead.

## 2 November

- **`use processes`**: start programs, talk to them through pipes, and
  handlers for each line they print and for when they end. Manual chapter
  41.
- **`inner`**: fields and methods for the object and its children only.
- **Made and dropped**: `rocket { }` runs when a rocket is made, pairing
  with `~rocket { }`.
- **Handlers on any object** (`handler` fields, `.call`, `.is_set`,
  `.clear`), not only on windows.
- **One event loop for everything** (`use events`: `timer`, `events.run`),
  so windows, processes and timers all live in one program.
- **`use addresses`**: pointers, by choice, in words (`address int`, no
  `*`): `addresses.of`, `at`, `none`, `.value`, `[i]`, stepping and C
  functions. Memory by hand (`allocate`, `reallocate`, `free`), with the
  interpreter catching use after free, going past the end, double frees
  and leaks.

## 3 November

- **`use dates`**: dates, times of day, weekdays and months, patterns in
  the style of a spreadsheet, days between, `add_months`, and local time
  with daylight saving.
- **`use time`**: `moment`, `duration`, `time.now`, `time.since`,
  `time.sleep`. Built on a new language feature, **kinds**
  (`long kind duration`): numbers of their own that don't mix. Timers
  take durations (`every time.seconds(1)`).
- **`use json`**: `json.read`, `J["name"]`, `J[i]`, `for X in J`, `.str`,
  `.double` and their `_or` forms, `.text` and `.pretty`.
- **Addresses made safer**: one kept after its value is gone is a panic
  when interpreted. `addresses.of_text` and `of_items` give the addresses
  of strings and lists.

## 6 November

- `cabby --style` also flags parentheses that calls don't need.
- **Session commands under `cabby.`**: `cabby.exit`, `clear`, `preserve`,
  `restore`, `remove`, `sessions` and `help`, so the session takes no
  names from programs.
- **JSON to structs and back**: `json.from S` and `J.fill S`.
- **`use networks`**: `download`, `download_to`, `can_reach` and `status`,
  through libcurl. Manual chapter 46.
- **`use html` and `use xml`**: reading (forgiving for HTML, strict for
  XML), CSS selectors, and building pages. Manual chapters 47 and 48.
- **`use bytes`**: binary data, with numbers in either byte order;
  `files.read_bytes`, `write_bytes` and `append_bytes`; and
  `files.open_to_change` to read and write the same file, moving around
  in it. Manual chapters 49 and 50.
- **`read_char`** (one character, leaving nothing behind) and
  **`read_key`** (one key the moment it's pressed, for menus and games).
- `use local util` finds `util.cby` by itself: a library of plain
  functions needs no header.
- **`auto` taken out**: a type is always written, so the reader sees it.
  Writing `auto` gives an error that names the type to write.
- **`#!/usr/bin/env cabby`** as a first line, so a `.cby` file can be run
  directly.

## 7 November

- **The gui grows**, in gui and tui alike:
  - drawing: `add_canvas`, shapes, colors by name, mouse and keys, and
    saving as PNG (chapter 51);
  - menus and shortcuts (52);
  - tabs and scrolling columns (53);
  - tables, sorted by a heading (54);
  - number boxes, and color and font choosers (55).
- **`use game`**: sprites, `on_frame` 60 times a second with the loop out
  of sight, `key_press`, `key_hold` and `key_release`, collisions and
  groups, a bigger world with a camera that follows the hero. Manual
  chapters 56 to 59.
- **The game library on SDL 3**: drawn with the graphics card, resizable
  or full screen; stb_image, stb_truetype and stb_image_write built in.
- **`use sound`**: Cabby's own sound library: sound files, notes, chords
  and instruments made by the library, and MIDI files through
  TinySoundFont and the desktop's SoundFont. Chapter 60.
- **Tutorial 57**: a character walking a small town, tile by tile.
- **A gui drawn by Cabby itself with SDL 3**, built alongside the GTK one
  with the same names and tested by the same scripts. By the evening it
  had every widget, menus, tabs, tables and choosers, and a dark look that
  follows the desktop's.
- **Cabby on macOS** (Apple processor): the interpreter, compiled programs,
  gui, game and sound, with SDL 3 from Homebrew. Window programs run on
  the first thread there.

## 8 November

- **The switch**: `use gui` became the SDL gui, the standard one, and the
  GTK one became `use gtk`, with the same names and usage ("learn once,
  apply to many"). Without SDL 3, a clear message says to install it, or
  to `use gtk`. Every window tutorial runs with both.
- Before the switch, the SDL gui learned:
  - characters a font lacks drawn from another font (accented Greek,
    þ ð æ ƿ, symbols);
  - typing accents and other scripts;
  - undo and redo;
  - double and triple clicks;
  - moving and deleting by words;
  - Cmd for Ctrl on a Mac.
- **`use tgame`**: games in the terminal, drawn with half blocks, with
  real text and exact keys where the terminal allows.
- **A world in files** (tutorial and chapter 61): maps read from files,
  with their signs, doors and people; layers and depth (`set_layer`,
  `sort_by_depth`), so the hero walks behind trees and roofs; people who
  turn to face the hero.

## 9 November

- **Cabby Quest** begins (manual Part XII): one game built a part at a
  time, in sections of at most ten lines, from the map through walking,
  signs, music, people, conversations and a quest, things to carry,
  saving, and menus.
- **Areas joined edge to edge**, as in Pokémon: the area next door drawn
  beyond the edge, walked into with no fade (`set_world_area`, and
  `change_music` and `crossfade_music` in `sound`).
- **Writing MIDI files**: `sound.part` and `sound.song`, in beats at a
  tempo (tutorial 72). `tools/make-music.cby` writes the Quest's music.
- **Recording**: `sound.record`, a choice of inputs, the level for a
  meter, trimming silence, and saving WAV files (tutorial 73).

## 10 November

- **Cabby Quest, part 9** (tutorial 70): people who notice the hero, by a
  watched tile or by line of sight, with a "!" bubble, and Rufus the
  rival with music of his own.
- **Part 10** (tutorial 71): ground at two heights, as in FireRed:
  ledges, high ground, cliffs, stairs and bridges.
- **`use patterns`**: regular expressions (`matches`, `find_all`,
  `replace_all`, `split`...), with `\d`, `\w` and `\s`, in UTF-8. Tutorial
  74.
- **`use hashes`**: SHA-256, SHA-1 and MD5, written from the standards.
  Tutorial 75.
- **Web addresses**, in `networks`: `read_url`, `networks.url`, the query
  as a lookup, `encode` and `decode`. Tutorial 76.
- **`use archives`**: zip, tar and .tar.gz files made and unpacked (safely:
  nothing outside the folder), and one .gz file. Tutorial 77.
- **`use databases`**: SQLite, with values through `?`s, rows as lookups,
  and transactions. Tutorial 78.
- **`use threads`, step 1**: workers (`threads.worker`, `start`, `wait`,
  `is_done`, `threads.cores`), safe by the ownership rules, and checked.
  Real threads when compiled. Tutorial 79.

## 13 November

- **Threads, steps 2 and 3**: `on_done`, called from a window's or a
  game's own loop, so the window carries on (tutorial 80); and messages
  (`tell`, `on_message`) and stopping (`ask_to_stop`, `stopping`) for a
  progress bar with a Cancel button (tutorial 81).
- **The interpreter's bytecode** (`interpreter_bytecode.c`), in three
  stages in one day:
  - each function is made into bytecode the first time it's called;
  - fields, methods, strings and lookups were added;
  - each instruction jumps straight to the next.

  By the end, interpreted Cabby was ahead of Python at all ten
  benchmarks.
- **Arrays of numbers stored compactly**, as C stores them: sieve's 2
  million `bool`s take 2 MB instead of 32, and the whole program 4.8 MB
  against Python's 26.

## 14 November

- **`use dbus`**: D-Bus, which much of the Linux desktop talks. Cabby
  speaks it itself, with no libdbus to install:
  - calls and properties, and lists, dictionaries, variants and structs;
  - signals, with a handler;
  - answering calls, owning a name and sending signals, enough for the
    start of a notification server.
- **Compiled lookups level with C**: whole-number keys are searched inside
  the compiled program itself, with Fibonacci hashing (693 ms against C's
  675).
- **More in bytecode**: `switch` (five times faster in a loop), and making
  an object whose fields are given numbers.
- **`make test` passes on the Mac mini**. To get there:
  - the test scripts were taught macOS's bash 3.2 and BSD tools;
  - workers' message handlers were fixed for ARM64's way of passing
    structs;
  - off-screen test windows were made without OpenGL or vsync.
- **Cabby Quest, part 11** (tutorial 82, manual Part XVI): tall grass,
  wild creatures, and a battle screen in the style of FireRed, with health
  bars, moves and battle music. The creatures and pictures are Cabby's
  own.
- **Part 12** (tutorial 83): Rufus's battle, which can't be run from,
  experience and levels, and the elder who heals.
- **The same on Linux and macOS**, with no `#if`s in the program:
  - `use desktop`: notifications, and opening files, folders and web
    addresses;
  - `use power`: the battery;
  - `use volume`: level, set, up, down, mute;
  - `use media`: what's playing, and play, pause, next, previous; MPRIS
    on Linux (written in Cabby on `dbus`), Spotify and Music on a Mac;
  - `use system`: the system's name and version, hostname, kernel,
    processors, memory and uptime;
  - `use users`: who's running the program, their groups, and anyone by
    name;
  - `use mime`: what kind of file a file is, by what's in it;
  - in `networks`: `connected`, `local_address` and `wifi_name`.
- **Highlighting caught up**, in Vim and the interactive session: every
  library's calls (`archives.make` among them), library types
  (`threads.worker`), the handler members, and `typedef` shown as
  reserved.
- **patterns matches by itself**, the same on Linux and a Mac, in place of
  the system's regular expressions:
  - `\b` and `\B`, the edges of words;
  - lazy repeats (`+?`, `*?`, `{2,4}?`);
  - `\1` inside a pattern;
  - `(?:`, `(?=` and `(?!`.

  Repeats of letters stay quick on any length of text, and a pattern
  that would run for years is stopped with a panic.
- **html and xml selectors** gained pseudo-classes:
  - `:first-child`, `:nth-child(2n+1)` and the `-of-type` ones;
  - `:not()`, `:is()` and `:has()`;
  - `:empty`, `:root`, `:checked` and `:disabled`.

  Also new: the `+` and `~` combinators, and attribute tests like
  `[href^=https]`.
- **Colors and keys of the program's own**, the same in gui, gtk and tui:
  `set_text_color` and `set_background` on any widget, row, column or
  window, and a window's `on_key` and `key`.
- **databases**:
  - statements made once (`prepare`), whose `?`s take text, numbers,
    bytes or nothing;
  - `records`, rows as JSON, for `Row.fill` into a struct;
  - `bytes_value`, a column read back as bytes.
- **dbus**: an object's properties answered by themselves (Get and
  GetAll, with PropertiesChanged sent), and open files passed over the bus
  (`h`).
- **Menus on a Mac** show shortcuts as a Mac's do (⌘S, ⇧⌘S).
- In the interpreter, addresses of a great many strings are watched
  without slowing it down. Before, each new one was slower than the last.
- A struct can now share its name with a method of a library's object
  (a struct called `item`, with json's `item` method).


## 15 November

*Version 0.2.0:*

- **Named time zones** in dates: `M.in_zone "Europe/Berlin"`, `M.text_in`,
  `M.abbreviation_in` (CET, AEDT), `DT.moment_in`, `dates.zones` and
  `dates.zone_here`. They're read from the system's own zone files by
  Cabby itself, so it's the same on Linux and a Mac, and they agree with
  Python's zoneinfo for every zone from 1900 to 2100.
- **Month and weekday names in 13 languages**: `format_in`, `read_in` and
  `text_in`, Latin, Greek and Old English among them.
- **Looser text**: `dates.read_loosely` reads "tomorrow", "next friday",
  "in 2 weeks", "25 Dec" and "friday at 5pm".
- **Zip files of any size**: read and written a piece at a time, with
  zip64's records past 4 GB. A 4.5 GB file goes in and out in ten
  seconds.
- **xz**: `.tar.xz` archives, and single `.xz` files.

*Version 0.2.1:*

- **Version numbers**: `cabby --version`, and the interactive session
  says which Cabby it is as it starts.
- **Fixed**: after a panic inside a function, the interactive session
  freed values through the function's frames after they'd gone, which
  could crash it (as on Debian, in the session tests); it frees them from
  the interpreter's own stack of values instead.

*Version 0.2.2:*

- **Fixed**: `system.hostname` takes a Mac's `.local` off its name
  whichever system's ways are being used, so the tests that use Linux's
  ways pass on a Mac too.

*Version 0.2.3:*

- **Fixed, in the tests**: each test script keeps its saved games in a
  folder of its own, so two runs at once can't empty each other's (as
  when tutorial 69's saved game went, over ssh).

*Version 0.3.0:*

- **Sending to web services**: `networks.post`, `post_json` and
  `post_form`, and `networks.request_to Url` for any method (`PUT`,
  `PATCH`, `DELETE`...), headers, a body of text, JSON, a form or bytes,
  and a time limit. Its answer: `status`, `worked`, `answer`,
  `answer_json`, `answer_bytes`, `answer_header`, `error`.
- **Progress for big transfers**: `on_progress` calls a method as a
  request goes (`received`, `total`, `fraction`), and `save_to` saves
  what comes back as it comes.
- **Programs talking to each other**: `networks.connect Host, Port`
  (`send_line`, `read_line`, `on_line`, `on_close`) and
  `networks.server` (`listen`, `listen_here`, `on_connect`, `on_line`,
  `on_close`, `reply`, `send_line_to_all`), over TCP, through the event
  loop. A Cabby program talks to another, or to `nc` or a Python script.
- **`events.step`**: the event loop gone round once, for a program with
  a loop of its own; and `events.waiting`.
- **The networks tests**: a small web server of their own (in Python) for
  the requests, and two Cabby programs talking for the connections.

*Version 0.3.1:*

- **The MIT License**: Cabby is free to use, change and share, in open or
  closed programs, and comes as it is, with no warranty. `LICENSE` has
  it, with the copyright of Thomas Paul Whalan; `cabby --license` and the
  session's `cabby.license` show it; `cabby --version` and the session's
  first lines say there's no warranty. The session also has
  `cabby.version`.

*Version 0.4.0:*

- **MIDI keyboards**: `sound.open_keyboard` (or `open_keyboard_named`),
  and `sound.midi_inputs`. `play_through "piano"` plays a keyboard through
  one of sound's instruments, heard at once from a thread of its own, the
  sustain pedal and the bend wheel too; `on_note`, `on_control` and
  `on_bend` tell the program's handlers, from the event loop. Through
  ALSA's sequencer on Linux and Core MIDI on a Mac, both loaded when
  they're first needed. Tutorial 84 plays a keyboard as a piano and writes
  down what's played, as a MIDI file.
- **MIDI synthesizers**: `sound.open_synthesizer`: `play_note`,
  `start_note`, `start_key`, `set_instrument`, `set_channel`,
  `set_velocity`, `set_control`, `bend`; and a keyboard's `send_to`, which
  sends what's played straight on.
- **Monitoring**: `sound.set_monitoring true` hears what's being recorded
  as it comes in, mixed with what's playing, and `set_monitor_volume`.
- **Sound from workers**: a worker can play, write songs and record while
  the main program does, checked with a race checker. Cabby's own
  synthesizer has a sustain pedal too.
- **The tests' keyboard and synthesizer**: `CABBY_MIDI_IN` plays a MIDI
  file as the keyboard, and `CABBY_MIDI_OUT` saves what a synthesizer is
  sent as one.

*Version 0.4.1:*

- **Fixed**: `listen_here` listens at both of this computer's addresses,
  IPv4's 127.0.0.1 and IPv6's ::1, since "localhost" may be either; it
  had listened at ::1 alone where there's IPv6 (as on Debian and the
  Mac), so a connection to 127.0.0.1 was refused. A connection from IPv4
  to `listen` is told as its IPv4 address (192.168.1.20, not
  ::ffff:192.168.1.20).
- **Fixed, in the tests**: the networks tests' second program started on
  a Mac without `timeout` (the tests' own is a shell function, which
  `exec` can't run).

*Version 0.5.0:*

- **Pictures: `use images`**: pictures in memory, `images.new` and
  `images.load`; pixels (`set_pixel_rgb`, `pixel`, `red`, `green`,
  `blue`), lines, rectangles and circles, `draw` one on another, and
  `save` as PNG, JPEG or BMP. Colors mean what they mean to the windows
  (one `colors.h` for both).
- **On a canvas**: `picture X, Y, P` in gui, gtk and tui; a window keeps
  what it's shown of each picture, and sends the pixels again only when
  they've changed.
- **Windows from workers, by pictures**: a worker paints pictures of its
  own and hands each to the main program with `tell_picture`, moved and
  not copied; the window's `on_message` handler takes it with `picture`
  (and `has_picture`). Tutorial 85 paints the Mandelbrot set a strip at a
  time, shown as it comes.
- **The session**: tab completion offers `cabby.version` and
  `cabby.license`.
- **The tests**: a window tutorial's `// leaves:` line names a file it
  saves, which the tests tidy away.

*Version 0.6.0:*

- **Right to left**: Hebrew and Arabic in a gui window go right to left,
  numbers and English words in them left to right, by Unicode's
  bidirectional rules (the usual part of them); the text cursor, and
  selections, go where the text is shown.
- **Shaped**: Arabic's letters joined, marks on their letters, and the
  other scripts shaped as they're written, by HarfBuzz, loaded when it's
  first needed; without it (a Mac without Homebrew's harfbuzz), Cabby
  joins Arabic itself, from Unicode's joined forms.
- **Emoji in color**: from the pictures in Noto Color Emoji (CBDT) and
  Apple Color Emoji (sbix), read by Cabby (the font mapped, not read in:
  Apple's is near 200 MB); an emoji of several, a family or a flag, is
  one picture.
- Plain Latin, Greek and Cyrillic text is drawn as before, and other text
  laid out once and kept, so windows stay as quick.
- Tutorial 86, a phrasebook in seven languages; `tests/run_text_tests.sh`
  checks the order text is shown in, and emoji in color, from two tiny
  fonts cut from Noto Color Emoji.

*Version 0.6.1:*

- **Fixed, in the tests**: the text tests run on a Mac without `timeout`
  (the tests' own is a shell function, which `env` can't run), and the
  networks tests no longer say "Terminated" as their web server stops.

*Version 0.6.2:*

- **Fixed, in the tests**: the text tests sort their lines by bytes
  (`LC_ALL=C`): a Mac's `sort` put Hebrew and Arabic in another order.

*Version 0.7.0:*

- **Zips with a password**: `archives.make_with_password`,
  `unpack_with_password`, `read_with_password` and `needs_password`. Made
  with WinZip's AES-256 (as 7-Zip and WinZip read it): a key from the
  password by PBKDF2, a fresh salt for each file, and an HMAC that catches
  a wrong password or a changed file. Read: AES-128 and -192 too, and the
  old ZipCrypto that `zip -e` makes. Checked against an implementation of
  its own (Python's), both ways, for every strength.
- **Quicker hashing**: AES and SHA-1 on the processor's own instructions
  where it has them (AES-NI and the SHA extensions; Apple's processors'
  crypto extension), checked against the standards' examples before
  they're used; SHA-1 of a file is twice as quick, and quicker still in
  C, written out by its phases.
- **Fixed, in the tests**: a case left a file (xzcase-a.txt) in the cabby
  folder.

*Version 0.7.1:*

- **A clearer error**: a library's name without its `use` line
  (`archives.unpack` with no `use archives`) says "add 'use archives' at
  the top of the file", for every library, not only some.

## 16 November

*Version 0.8.0:*

- **Making users**: `users.make` and `users.make_admin` (a login name,
  a full name and a password, and a home folder), `users.set_password`,
  `users.remove` and `remove_keeping_home`; run with `sudo`, and a panic
  that says so without. Linux's useradd, chpasswd and userdel (the
  password read by chpasswd, never on a command line), and a Mac's
  sysadminctl. Cabby won't remove root, or whoever runs the program.
- **Groups**: `users.make_group`, `remove_group`, `add_to_group`,
  `remove_from_group` (groupadd and gpasswd; a Mac's dseditgroup).
- **Everyone**: `users.all` (who can log in) and `users.all_groups`.
- Tried for real on Linux (the password checked against what the system
  keeps), and in the tests with stand-ins for both systems' programs.

*Version 0.8.1:*

- **Fixed**: on a Mac, `users.exists` said a user just removed was still
  there: the Mac's directory service answers from a cache for a moment.
  Cabby now clears it (`dscacheutil -flushcache`) and waits until the
  change shows, after making or removing a user or group.

*Version 0.9.0:*

- **Screen readers**: a gui window is read by Linux's screen reader
  (Orca), with nothing to do in the program. Each window's contents go
  to it over AT-SPI, the desktop's accessibility bus, as GTK's and Qt's
  do: what each thing is, what it's called (a text box by the label
  before it), and whether it's ticked, chosen, grayed out or has the
  keys; menus, a drop-down's and list's options, tabs, and a message or
  question showing. As the program runs, the reader is told what
  changes (the keys moving, text typed, a box ticked), and it can press
  buttons and choose options itself.
- Sent only while a screen reader is running (the desktop says so), so
  a program is no slower without one; `CABBY_ACCESSIBILITY=1` sends it
  anyway, `=0` never. Written with Cabby's own D-Bus: nothing more to
  install.
- **`set_description`** on every widget (gui and gtk): what a reader
  says a picture or canvas is.
- The name "readers" was thought of for a library of its own, and left:
  a screen reader needs nothing from the program, so there's nothing for
  it to hold. ("speech" is kept for reading text aloud, if it comes.)
- A test with a stand-in for the reader, on a bus of its own
  (`tests/run_accessibility_tests.sh`), and a script command, `pause`,
  that really waits, answering what's asked meanwhile.
- A Mac's VoiceOver is next: it can't be tried here.
- Tried on Debian and the Mac: all tests pass. Noted for later: on a Mac,
  `users.exists` still says true for a user just removed.

*Version 0.10.0:*

- **3D: `use world`**, a library of its own, with the game library's
  flow: an object made from `world.window`, `build`, and `on_frame` 60
  times a second, with game's keys, timers, shortcuts and test scripts.
- **Shapes**: boxes, balls, planes, cylinders and cones, in metres, y up,
  each placed by its middle; turned, tilted and rolled in degrees,
  `move_forward` and `move_sideways` the way they face, sized and scaled,
  colored or with pictures on them (repeated, with `set_picture_size`);
  groups, `touches` (the boxes round them), `distance_to`, `top`.
- **Light**: the sun (its way and color), the light all round, and lamps
  whose light falls off with distance, lit at every pixel.
- **A camera**: moved, pointed, turned, walked; `follow` keeps it behind a
  shape, as most 3D games do; `lock_mouse` and `mouse_moved_x` for looking
  round, first person. `shape_at_mouse` for clicking on things.
- **Text over the world**: `add_text`, for a score.
- **Drawn with OpenGL 3.3** (a Mac's 4.1), its functions looked up when
  the window opens, so nothing new to install. Where there's none, and
  under test scripts, **Cabby draws it itself**: triangles cut at the
  camera, filled a pixel at a time and lit the same way, with no fused
  multiply-adds, so it's the same picture on every computer. On Linux the
  tests draw it both ways and check they agree.
- The name: "world", for now; tutorial 87, a walk round a field picking up
  coins; `lib/world.md`.
- Next: models made in Blender (glTF), with their pictures and animations.
- `make test` passed on Debian and on the Mac (over SSH); tutorial 87 tried
  in a window on Debian. "world" kept as the name. A 3D Cabby Quest added
  to the goals.

*Version 0.11.0:*

- **Models from Blender**: `add_model "hero.glb", X, Y, Z`, a model in
  glTF 2.0 (`.glb`, or `.gltf` with its `.bin` and pictures beside it),
  read with cgltf (MIT, in `runtime/third_party`). Each mesh as it hangs
  from its node; its material's color and picture (in the file or beside
  it; Blender's Closest kept sharp); see-through where its picture is.
- **Bones**: a skinned mesh bent to its joints each frame, on the
  processor, so both kinds of drawing show the same.
- **Animations**, by Blender's action names: `play` (looped, and carrying
  on if already playing), `play_once`, `stop_animation`,
  `set_animation_speed` (backwards too), `playing`, `animation_time`,
  `animations`. Smooth, stepped and cubic keyframes (the last as smooth).
- A model faces Blender's front, which becomes -z, the way shapes face,
  and stands with its origin (its feet) at its place.
- Tested with a model made by `tools/make-test-model.py` (a body with a
  picture, a head, a skinned arm, three animations), drawn both ways;
  tutorial 88 walks it round.
- `make test` passed on Debian and the Mac (over SSH). Free models were
  looked for, but none with a license that fits Cabby.

*Version 0.12.0:*

- **Bluetooth: `use bluetooth`**, on Linux's BlueZ, over the dbus
  library. Written mostly in Cabby itself (`lib/bluetooth.hby`), with a
  little C (`runtime/bluetooth.c`): the shared connection, and the agent.
- The computer's Bluetooth: `available`, `is_on`, `turn_on`, `turn_off`,
  `set_visible`.
- Devices: `bluetooth.devices`, `paired_devices`, `connected_devices`,
  `device_named` (by name or address); each with its name, address,
  kind, `paired`, `connected`, `trusted`, signal `strength` and
  `battery`; and `pair`, `connect`, `disconnect`, `set_trusted`,
  `forget`, each true if it worked, `bluetooth.error` saying why not.
- Searching: `bluetooth.search` (for a while, nearest first), or
  `start_search` and `stop_search` for a window.
- Pairing: an agent of the library's own, answering BlueZ from C at once,
  even while the program waits in its call to pair: a keyboard's code is
  shown, a code on both sides agreed to. Paired devices are trusted, as
  the desktop's settings do.
- `bluetooth.watcher`: told when a device is found, connects,
  disconnects, is forgotten, or its battery changes.
- The dbus library's calls can now wait longer than 25 seconds (pairing
  waits for a person).
- Tested against a stand-in for BlueZ, written in Cabby with the dbus
  library, on a bus of its own. A Mac's Bluetooth is still to come.

*Version 0.13.0:*

- **Bluetooth on a Mac**: the same `use bluetooth`, the same programs,
  through the Mac's own IOBluetooth: on and off and visible (the plain C
  functions IOBluetooth has), the paired and recent devices, searching (an
  inquiry, waited for in the run loop), pairing (a delegate made at run
  time, answering codes and confirmations as the Linux agent does),
  connecting, disconnecting and forgetting.
- Reached through the Objective-C runtime from C (`objc_msgSend`, cast to
  each call's exact shape, as an Apple processor needs), everything
  looked up with `dlopen` when first needed: nothing more to link, and it
  compiles on Linux too.
- A watcher on a Mac looks each second at what's changed.
- `CABBY_BLUETOOTH=bluez` uses BlueZ even on a Mac (so the tests' stand-in
  works there), and `CABBY_BLUETOOTH_REAL=1` has the tests look at the
  computer's own Bluetooth too.
- Written without a Mac to try it on: to be tried at the Mac mini.
- 0.12.0's tests passed on Debian. The Mac's Bluetooth is on the goals,
  to try when the Mac's free.

*Version 0.14.0:*

- **A web server: `networks.web_server`**, for browsers (and programs
  fetching pages). Each request is told to `on_request`'s handler, from
  the event loop, as a server's lines are; the handler answers with
  `send_page`, `send_text`, `send_json`, `send` (any status and type),
  `send_status`, `redirect`, `send_file` or `send_from_folder` (a folder
  of a site's files, its `index.html` for a folder, nothing outside it
  ever sent). Unanswered: "404 Not Found".
- The request: `method`, `path` (decoded), `query`, `query_value`,
  `form_value` (a form sent), `body`, `body_json`, `header`, `cookie`,
  `address`; and `add_header` and `set_cookie` for the answer.
- HTTP/1.1, written in C (`runtime/web.h`, beside the connections it
  uses): keep-alive, requests sent one after another on one connection,
  bodies by their length, HEAD, a bad request answered "400". A file's
  type from its name.
- Tested by a Cabby program asking a Cabby web server, through libcurl, as
  a browser would.
- The rest of `networks.hby` tidied to the style guide's parentheses.

*Version 0.15.0:*

- **Email: `use emails`.** An `emails.message`: from, to, Cc, Bcc,
  reply-to, subject, text, an HTML version, attachments; `text` is the
  whole message as it's sent, and `save` writes it as an `.eml` file.
- An `emails.account` (`emails.account_at Server, Login, Password`)
  sends it by SMTP: encrypted from the start (port 465) or with STARTTLS
  (587); `send` gives true if the server took it, and `error` says why
  not.
- The message is made in C (`runtime/emails.c`), as RFC 5322 and MIME say:
  plain text as it is, other text quoted-printable, attachments in base64,
  names and subjects in other languages as RFC 2047 says; sent with
  libcurl, as `networks` downloads.
- Tested against a stand-in email server written in Cabby (with
  `networks.server`), which logs in, takes the message, and writes it to
  a file.

*Version 0.16.0:*

- **Secrets: `use secrets`** (the name for the cryptography goal: what it's
  for, in a word). Random numbers, text, passwords and bytes from the
  system's own generator; passwords kept as PBKDF2-SHA256 hashes (600,000
  rounds, salted, as OWASP advises) and checked; text, bytes and files
  locked with a password (AES-256-GCM, the key from the password, and any
  change noticed); HMAC-SHA256 signatures, and comparing in constant time.
- Built on a well-tested library, as the goal said, never on Cabby's own
  cryptography: OpenSSL's libcrypto on Linux, CommonCrypto on a Mac (or
  Homebrew's OpenSSL), loaded when first needed.
- Tested against the standards' own examples: RFC 7914's PBKDF2, NIST's
  AES-GCM cases, RFC 4231's HMAC.

*Version 0.17.0:*

- **The screen's brightness: `use brightness`** (`level`, `set`, `up`,
  `down`, `can_set`). On Linux a laptop's backlight in
  /sys/class/backlight, written there where the program may, else by
  brightnessctl, else by logind (which lets the person at the computer);
  a desktop's monitor by ddcutil, down its cable. A Mac's own screen
  through DisplayServices, as its brightness keys set it.
- **Printing: `use printing`**, through CUPS's `lp`, `lpstat` and
  `cancel`, the same on Linux and macOS: printers and the default one,
  printing a file or text, `printing.settings` (printer, copies,
  two-sided, pages, landscape, black and white, title), and the jobs
  waiting, `done` and `cancel`.
- **Speech: `use speech`**: `speech.say`, and a `speech.speaker` with a
  voice, a language and a speed in words a minute; `save` into a WAV
  file; `voices`. espeak-ng (or espeak, or spd-say) on Linux, `say` on a
  Mac. espeak-ng speaks Latin (`"la"`) and Ancient Greek (`"grc"`).
- **`system.set_hostname`**: hostnamectl on Linux, scutil's three names
  on a Mac.
- printing and speech are written in Cabby, on a new
  `cby_desktop_capture` that runs any program (with what it's to read,
  if anything) and keeps what it prints.
- Tested with stand-ins for every program (lp, lpstat, cancel,
  espeak-ng, espeak, spd-say, say, brightnessctl, busctl, ddcutil,
  hostnamectl, scutil) and a pretend backlight folder, on both systems'
  ways.

*Version 0.18.0:*

- **Videos: `use videos`**, on FFmpeg's libraries (libavformat,
  libavcodec, libswscale, libswresample), built when they're found:
  `videos.open`, and what's in a video (its size, length, frame rate,
  codecs, title); `play`, `pause`, `seek`, `position`, `set_looping`,
  `set_volume`; `picture_at` (an `images.picture`, for thumbnails) and
  `save_sound` (a WAV file).
- **gui's `add_video`**: a video in a window, given its `source`, its
  picture scaled to fit and its sound played by SDL, kept to the video's
  clock; `show_controls` (a play button, a track, the time), clicks and
  keys, and `on_end`. The two libraries meet through a small table of C
  functions (`runtime/video_source.h`), so neither needs the other linked.
- Under a test script a video plays by the script's clock, so what it
  shows at each moment is the same every time. The test videos
  (`tools/make-test-video.py`) are lossless (FFV1 and FLAC), so their
  colors and samples are checked exactly; the sound's timing was checked
  through SDL's disk driver.
- Tutorial 89, a video player, and chapter 89 (Part XXI).

*Version 0.19.0:*

- **WebSockets** (RFC 6455, `runtime/websockets.h`): a web server's
  `wants_socket` and `accept_socket`, its WebSockets' messages to
  `on_message` (`message`, `reply`, `send_message`,
  `send_message_to_all`, `sockets`, `close_socket`, `on_socket_close`);
  and `networks.open_socket`, a program's own WebSocket to a server
  (`send`, `read_message`, or `on_message`). Pings, pongs, closes, and
  messages in pieces, as browsers send them.
- **HTTPS, `wss://` and encrypted connections** (`runtime/tls.h`): a web
  server's or a server's `set_certificate` (Let's Encrypt's
  `fullchain.pem` and `privkey.pem` as they are); `networks.
  connect_encrypted` and `wss://` addresses, the server's certificate
  checked as a browser checks a site's; `networks.trust_certificate`
  (for connections, WebSockets and downloads alike); and
  `networks.make_certificate`, a certificate of its own for trying it
  (P-256, with its names, for 825 days).
- OpenSSL's libssl, loaded when first needed (Homebrew's on a Mac). The
  sockets of encrypted connections don't wait, so a slow or half-finished
  handshake never holds the event loop up; OpenSSL's writes can't stop
  the program with SIGPIPE when the other end has gone (found when a
  server's session tickets went to a client that had closed).
- Tested with a peer program serving HTTPS, `wss://` and an encrypted
  line server (with a certificate it makes), checked untrusted then
  trusted; a chain from a root and an intermediate, as Let's Encrypt
  gives; and Chromium (TLS 1.3, a page and its `wss://` WebSocket).

*Version 0.20.0:*

- **`use os`**, what every system has, the same on Linux and macOS
  (`runtime/os.c`): an `os.watcher` (`watch`, `watch_all`, `on_change`,
  and `change`, `path`, `old_path`: "created", "changed", "deleted",
  "renamed"), by inotify on Linux and kqueue on a Mac, where a folder's
  looked at again and compared (`CABBY_WATCH_BY_LOOKING=1` does that on
  Linux, so the tests try both ways everywhere); `os.signals` (`catch`,
  `on_signal`, `signal`) and `os.catch_signal`, `got_signal`,
  `ignore_signal`, `usual_signal`, `send_signal`, `pid`; `os.disks`
  (`path`, `device`, `kind`, `name`, `size`, `free`, `used`, `read_only`,
  `removable`) and `free_space`; `os.cpu_use`, `memory_used`,
  `memory_available`, `swap_used`, `load`; `os.programs` and
  `programs_named` (`pid`, `name`, `command`, `user`, `memory`,
  `cpu_seconds`, `stop`, `kill`, `running`).
- Signals are caught by a handler that writes down a pipe, watched by the
  event loop "quietly" (`cby_events_watch_quietly`: it doesn't keep
  `events.run` waiting by itself).
- **`use linux`**, what only Linux has (`runtime/linux.c`):
  `linux.sensors`, `temperatures` and `fans` (hwmon, or the thermal zones
  on a board); `linux.block_devices`, `disks` and `partitions_of` (their
  models, sizes, labels, where they're mounted, SSD or not); USB devices;
  the kernel's modules (`module_loaded`, `load_module`); its settings
  (`linux.setting "net.ipv4.ip_forward"`, `set_setting`); and systemd's
  services, written in Cabby on systemctl (`services`, `service_named`,
  `start`, `stop`, `restart`, `enable`, `disable`, and this person's own).
- Tested with a pretend /sys, /proc and /dev (`CABBY_SYSFS`,
  `CABBY_PROCFS`, `CABBY_DEVFS`) and stand-ins for systemctl and modprobe;
  and on this computer as it is.

*Version 0.20.1:*

- On the Mac, HTTPS's test said OpenSSL wasn't there: Homebrew has moved
  on to openssl@4, and only openssl@3's place was looked in. Encrypted
  connections (and secrets, where CommonCrypto lacks something) now look
  for Homebrew's openssl@3, openssl@4, and whichever its "openssl" is, on
  an Apple processor or Intel; on Linux, libssl.so.4 too. libssl is taken
  from the same place as libcrypto.
- An OpenSSL that's found but lacks a function needed now says which;
  one that can't make certificates still encrypts (only
  make_certificate says it can't).

*Version 0.21.0:*

- **Pictures changed into new ones** (images): `scaled` (smooth: every
  pixel counted when made smaller, blended when made bigger),
  `scaled_to_fit`, `scaled_by`, `cropped`, `turned` (a quarter turn
  exactly; any angle, bigger to hold its corners), `mirrored`, `flipped`,
  `gray`, `blurred`; worked premultiplied, so see-through edges don't
  darken.
- **Text on pictures**: `text`, `images.set_font` (a font of the
  computer's by name, through fontconfig, or a font's file; stb_truetype
  draws it, with kerning) and `images.text_width`; a font built in, for
  no font at all and for the tests.

*Version 0.22.0:*

- **Reading email** (IMAP4rev1, `runtime/imap.h`, on the networks
  library's own connections, so encrypted with its TLS: 993, or STARTTLS
  on 143): `emails.mailbox_at`, `folders`, `open_folder`, `count`,
  `unread_count`, `unread`, `latest`, `all`, `from`, `with_subject`,
  `containing`, `message`, `mark_read`, `mark_unread`, `flag`, `unflag`,
  `move` (MOVE, or COPY and delete), `delete`, `can_connect`, `error`.
  Messages are fetched with PEEK, so reading one doesn't mark it read.
- **A message read** (`emails.received`, in `runtime/emails.c`): headers
  with RFC 2047's encoded words decoded, parts found however they nest,
  base64 and quoted-printable, character sets into UTF-8 (Latin-1,
  Windows-1252, ISO 8859-15, and the rest by iconv), attachments' names
  (RFC 2231's too), `save_attachment`; and `emails.read_message` for a
  saved `.eml`.
- Tested against a stand-in IMAP server written in Cabby
  (tests/emails/imap.cby), plain and (by hand) with TLS.

*Version 0.23.0:*

- **Speech to text** (speech): `speech.hear Path` and `hear_for Wait`
  (recording from the microphone with `sound.record`), and a
  `speech.listener` (`set_model`, `set_language`), by Whisper:
  whisper.cpp's `whisper-cli`, on the computer, nothing sent anywhere.
  Its model is found (`CABBY_WHISPER_MODEL`, Cabby's own folder, or
  whisper.cpp's packages' places), or fetched once from the web:
  `speech.get_model "base.en"`.
- **`sound.convert_to_wav`**: a WAV, MP3, FLAC or Ogg Vorbis file saved
  again as WAV at any rate and number of channels (miniaudio's decoder
  and resampler): 16000 a second, in one, is what Whisper hears.
- Tested with a stand-in whisper-cli (which checks what it's given is
  16 kHz mono WAV); and by hand with whisper.cpp itself, built from its
  source, and its test model.

*Version 0.24.0:*

- **Patterns** look behind, `(?<=\$)\d+` and `(?<!x)`, with any pattern
  inside (tried from the nearest start back); and parts have names,
  `(?<year>\d{4})`, for `P.part "year", Text`, `part_names`, `has_part`,
  `\k<year>` in the pattern, and `\k<year>` in a replacement.
- **Public keys** (secrets): `make_private_key`, `public_key`, `sign` and
  `check_signed`, Ed25519 by OpenSSL (Homebrew's on a Mac), checked
  against RFC 8032's examples. **Argon2id** passwords,
  `hash_password_argon2`, with OpenSSL 3.2 or later, in the format every
  program uses (`$argon2id$v=19$...`); `check_password` knows them, and
  is checked against hashes from Argon2's own reference program.
- **PostgreSQL** (databases): `databases.connect
  "postgresql://tom@localhost/shop"` gives the same
  `databases.database`, by libpq: its `?`s made `$1`, `$2` (left alone in
  quotes and comments), values sent apart, statements made once, records,
  bytes, `last_id` (a serial's) and `changes`. The tests start a server
  of their own.
- **A directory held open** (directories): `directory D =
  directories.open "photos"`, the same directory however it's moved or
  renamed: `next` and `name` an entry at a time, `names`, `has`,
  `is_file`, `read`, `write`, `add_to`, `make`, `remove`, `rename`,
  `open_inside`, `path`.
- **Running programs** (shell): `shell.run_with "sort", Text` gives a
  command input; `shell.run_program {"ls", "-l", Folder}` runs a program
  with its arguments as a list, quoted by no one, and
  `shell.run_program_with` and `shell.program_status` likewise.
- **A process's errors apart** (processes): `P.keep_errors_apart` before
  `start`, then `read_error_line`, `errors_at_end`, `error_line` and
  `on_error_line`; both outputs are read together, so neither fills and
  sticks. `P.write` sends text with no line end.
- **Saving email into a folder** (emails): `Mail.save Message, "Sent"`,
  `save_unread`, `save_text` (IMAP's APPEND).
- **Greek months after a day** (dates): `3 Νοεμβρίου`, but `Νοέμβριος
  2026`, and either read.
- The os and linux tests run on a Mac without GNU's `timeout` (they had
  called it through `env`, which can't see the tests' own stand-in).

*Version 0.24.1:*

- The shell test of a program failing runs `sh -c "exit 2"` rather than
  `ls` on a folder that isn't there, which ends with 2 on Linux but 1 on
  a Mac.

*Version 0.24.2:*

- **`os.program`'s `command` on a Mac** is how the program was started,
  `"sleep 30"`, read from the kernel (KERN_PROCARGS2), as Linux's
  `/proc/<pid>/cmdline` gives it; it was the program's file alone. (Another
  person's program, which can't be read, still gives its file.)

*Version 0.24.3:*

- Built without warnings again: a name in patterns.c and one in dbus.c
  (the Mac's alone) that hid another, and linux.c's room for a mount's
  path made as big as what's read into it (a Mac's `PATH_MAX` is 1024).
- shell.md's `wc -w` example trims what it prints: a Mac's `wc` puts
  spaces before the number.

*Version 0.24.4:*

- **Tab completion** in the interactive session lists a library's
  functions and types before `use` has been typed for it
  (`bluetooth.`, `secrets.`), read from its header's text: the same
  list as once it's used (checked for every library). It had listed
  only `files.`, `directories.`, `shell.`, `addresses.`, `events.` and
  `cabby.` without it. Those lists now have `directories.open` and
  shell's `run_with`, `run_program`, `run_program_with` and
  `program_status`.

*Version 0.25.0:*

- **`else` after a statement**: a panic in it is caught, and not shown,
  and its else part is done instead. `str Text = files.read "notes.txt"
  else ""` gives a declaration's variable a value; `Total += Prices[I]
  else 0` an assignment's; `else { }` runs a block, and `else Why { }`
  runs it with the panic's message in `Why`. After a declaration, a block
  has to leave (`return`, `break`, `continue`). It catches a panic
  anywhere in working the statement out, however deep, in every library
  at once (processes' own panics now go through Cabby's, so they're
  caught too). Underneath, the runtime's `rt_try_push` and `_setjmp`; the
  interpreter frees the abandoned calls' cells, temporaries and extern
  calls' working arrays, and values being built hold a cell of their own
  meanwhile; compiled programs leave the failed calls' locals behind,
  without destructors, as a panic always has. The files and directories
  functions' own copies of paths are freed by a caught panic.
- **Tutorial 90**, a class's marks with mistakes in them, and the manual's
  Part XXII, chapter 90.
- **examples/bluetooth-connect.cby**: finding Bluetooth devices, choosing
  one, pairing and connecting (Thomas's, tidied up), tried against the
  tests' stand-in BlueZ.

*Version 0.25.1:*

- **What a caught panic leaves is dropped**: the calls it jumped out of
  have their locals and temporaries dropped, the last made first, their
  destructors run (a file one had opened is closed), in compiled programs
  as in the interpreter. A compiled function with something to drop tells
  the runtime where each is (`cby_frame_enter`: its slot, its drop flag,
  and an `fdrop` helper for its type) when it starts while an else is
  waiting, and says it's gone as it returns; with no else waiting it
  costs a check of a thread's own counter. Drop flags written inside an
  else's statement are volatile, so they're as the panic left them, and
  its own temporaries are dropped by them. An object's fields that might
  panic are worked out before it's made, so none is left half made; the
  interpreter's values being made are freed, not dropped. Tried at -O0,
  -O2 and -O3, and valgrind-clean in both modes; the benchmarks are as
  they were.

*Version 0.26.0:*

- **`N.text Places`**: a number with that many decimal places, rounded:
  `Price.text 2` is `"4.50"`, `7.text 2` is `"7.00"` (and `-0.00` is
  `0.00`).
- **`random A to B`**: a whole number from A to B, each as likely, or a
  double from A up to B when either is one; **`random_seed N`** makes
  the numbers after it the same each time. xoshiro256**, seeded from the
  system's random numbers, each thread its own; the same numbers in both
  modes.
- **`abs`** for every kind of number, giving the same kind; **`exit
  Status`**, which writes out what open files hold first (and a function
  that ends in it needn't return).
- All four give way to a program's or header's own, so `use standard`'s
  `abs` and `exit` are still C's. **`printf`** (`use standard`) prints
  where Cabby's printing goes (`stderr printf ...`), through the
  runtime's `cby_printf`. Unknown `rand`, `srand`, `labs` and `fabs` say
  what Cabby has instead.
- **examples/bluetooth-connect.cby** offers to forget a paired device
  that won't connect (its keys gone stale) and pair it again.

*Version 0.26.1:*

- **Machine checks** (`tests/machines/`): a short series for each of
  Debian, Arch and the Mac, of what `make test` can only stand in for,
  run at the computer itself. Each check passes by itself, or shows
  what it did and asks whether it looked right; the answers are saved as
  `machine-results.txt`, to send back. Debian: Argon2, HTTPS to a real
  site, sensors and services, the computer's own facts, a notification,
  the volume, speech, a gtk window, a video with sound. Arch: PostgreSQL,
  Argon2, HTTPS, sensors, FFmpeg's videos, speech, gtk and gui windows
  under Sway. The Mac: HTTPS, its facts, a notification, the volume,
  Music, speech, a gui window with ⌘Q, a video's sound, 3D with its
  OpenGL, Bluetooth (looking only) and PostgreSQL.

*Version 0.27.0:*

- **A base type holds what's made from it**: `list shape Shapes` takes
  squares and circles (`shape Held = Square`, and a function's `shape`
  parameter, too), and each still answers as what it is, its fields
  found and its destructors run as what it is, in both modes, with
  multiple inheritance as well. An object that others are made from finds
  its fields through its classinfo and calls its methods through its
  table, as through a borrow (it was by its own type alone); its classinfo
  now has its drop. An object nothing is made from is as fast as before.
  The manual's chapter 25 has a list of animals.
- **`extended` and `quadruple`** are reserved, for types to come (a whole
  number larger than `long`, a floating-point number larger than
  `double`); `const` stays `const`. These were the 1.0 decisions.

*Version 0.28.0:*

- **Install packages**, so each system's package manager installs Cabby,
  upgrades it and takes it away again (`packaging/README.md`):
  `packaging/arch/build.sh` (a `PKGBUILD`, run with `makepkg`, which runs
  the program and tutorial tests), `packaging/debian/build-deb.sh` (a
  `.deb`, its dependencies worked out from what Cabby is linked with), and
  `packaging/homebrew/build-tap.sh` (a formula in a tap of its own,
  `cabby/local`, with a test that runs and compiles a program). They
  install under `/usr`, or Homebrew's folders, with the manual, the Vim
  files and, on Linux, the file icons and file types
  (`make install-extras`).
- **Cabby finds its libraries where it was built for**: `make
  PREFIX=/usr` builds a `cabby` that looks in `/usr/lib/cabby` too. On a
  Mac, `lib/` next to the `cabby` binary is found through a link as well
  (as on Linux), so Homebrew's `/opt/homebrew/bin/cabby` finds its own
  libraries.

*Version 0.28.1:*

- **gtk: shortcuts in a window that has `on_key`**: the window's key
  handler took every key, Ctrl+Q included, before the menu's shortcut
  saw it (found by the Arch machine check, under Sway). Shortcuts now
  go first, as a menu's shortcuts do in other programs, and the rest of
  the keys still go to `on_key`.

*Version 0.28.2:*

- **`CABBY_SOUND_REPORT`**: with it set, a video in a gui window says on
  stderr which sound system and device it's playing to, and every two
  seconds how much sound it has given and how loud. On the Mac, the
  machine check's video played but its clicks couldn't be heard; the
  machine checks now set it for the video, to find out why.

*Version 0.28.3:*

- **`os.disks` leaves out what can't be looked into**: on Debian, the
  network shares mounted in other people's home folders showed as 0 GB,
  since this person can't look inside those folders. They're left out
  now, as `df` leaves them out.
- The machine check's "processors busy" showed 2927%: `os.cpu_use` is
  already from 0 to 100, and the check multiplied it by 100 again.

*Version 0.28.4:*

- **The test video's sound** (`colors.mkv`, in the tutorials and the
  tests) is a beep as each color starts, the same way in both channels.
  It was a slow square wave, the right channel the left upside down: a
  Mac mini has one speaker, which adds the two together, so on it they
  cancelled out and nothing could be heard (the sound report showed the
  sound was given, at a quarter of full loudness). Elsewhere, only the
  edges could be heard, as clicks.

*Version 0.29.0:*

- **The tutorials in a new order**, so that each uses only what came
  before it, and what belongs together is together. Twenty-two parts
  became fifteen: the basics, control flow, functions and data, objects
  (with handlers), close to the machine (calling C, addresses, register
  and volatile, goto), programs in the world, when it fails (panics, then
  `else`), every day, windows (with menus, tables, drawing, text in every
  language, and the terminal), doing things at once, pictures and videos,
  games, sound and music, Cabby Quest (all twelve parts together), and
  three dimensions. Addresses come after objects, as part of what Cabby
  is rather than an afterthought. Every file, chapter and Quest section
  is renumbered, and so is every reference to them, in the manual, the
  README, the libraries' pages, Goals, the tests and the tools. (This
  timeline keeps the numbers they had at the time.)
- whisper.cpp's package on Arch is `whisper.cpp`, as `speech`'s message
  now says.

*Version 0.29.1:*

- **Homebrew on an Apple processor**: `packaging/homebrew/build-tap.sh`
  uses `/opt/homebrew`'s Homebrew, and runs as the Apple processor even
  from a terminal opened with Rosetta. On the Mac mini it had found an
  Intel Homebrew in `/usr/local`, which built for Intel and couldn't
  link. With only an Intel Homebrew there, it says so.

*Version 0.30.0:*

- **"More examples"** at the end of 26 chapters: what each library's
  reference tables list but its chapter and tutorial didn't show, from
  printf's `%ld` to time zones, dates in other languages, requests,
  servers, HTML's selectors, every size of number in bytes, zips with a
  password, rows as JSON, colored text, ovals and arcs, a changing table,
  pictures scaled and cropped, a video's frame rate and sound, sprites
  hidden and removed, and a 3D camera moved by hand. Each section can be
  skipped: nothing later depends on it. Every one is run by `make test`
  (or checked, where it needs the internet, a microphone or a MIDI
  keyboard).
- The chapters that pointed ahead after the reorder as if back (handlers
  to windows' buttons, processes to tui windows, the event loop to tui's
  timers, files in place to JSON) say so plainly now.
- **Fixes the examples found**: an HTML element's `raw_text` added spaces
  around paragraphs and list items inside it (only `text` should); a 3D
  camera's angle could be `-0.0`.
- The compiled programs' names in the tutorials' headers
  (`./26-your-own-handlers`) had kept their old numbers.

*Version 0.31.0:*

- **Columns**: `s.pad_left n`, `s.pad_right n` and `s.centered n` give
  text with spaces in front, after, or either side, to make it `n`
  characters wide (letters, not bytes: "Köln" is four). With `.text(2)`
  for decimals, that's what C's `printf "%-15s%7.2f"` was for, with
  nothing new to learn, and it works for labels and files as well as
  printing. Chapter 12 has a menu in columns.
- **Numbers past a long**: a whole number too big for a `long` but not
  for an `unsigned long` is one (`unsigned long Most =
  18446744073709551615`), as in C; it was an error. A number too big for
  what it's put in says so plainly (`3000000000 is too big for 'W', an
  'int'`), rather than suggesting a cast that couldn't help.
- **The manual and the tutorials say which Cabby they're for**, at the
  top, and `make test` checks it's this one.

*Version 0.32.0:*

- **Three new parts of the manual, chapters 91 to 106**, each with a
  tutorial:
  - *Talking over a network*: a chat server with visitors of its own, a
    recipe web site visited by a worker, a live scoreboard over
    WebSockets, an encrypted site and server with a certificate of their
    own, and a lesson reminder by email.
  - *The computer*: `system` and `os` (a folder watched, a signal caught),
    power, brightness and volume, `users`, `linux`, and `secrets`.
  - *The desktop*: notifications and file kinds, what's playing,
    printing, speech, Bluetooth, and D-Bus.
  The tutorials that would make a noise, print or change something only
  do it when asked (`cabby 101-desktop.cby show`); the ones whose output
  is the computer's own (`// output varies`) are checked to run cleanly,
  and show one computer's as an example.
- **A field read while another field is lent**: `Said.add Port.text`
  (inside an object) and `X.L.add X.N.text` were refused, as if reading
  `Port` read all of the object. Reading one field reads only that part
  of it now, as changing one already did.

*Version 0.33.0:*

- **A read-through of the manual and the tutorials**, before the one done
  together:
  - "Changing files in place" uses bytes, but came before them: it's
    chapter 46 now, after Bytes, and 33 to 45 each moved down one.
  - 53 links whose number said one chapter and led to another
    (Appendix C's table, mostly), put right; Appendix I lists all 45
    libraries' pages (ten were missing).
  - Every chapter has an "In short" and a "Try this" (34 were missing
    one or both), and every tutorial a "Try this" and its output marked
    as the rest are.
  - "Not in Cabby yet" no longer lists menus, tabs and tables; the
    hashes page points to `secrets` for passwords and random numbers;
    tutorial 64 no longer promises channels (chapter 65's `tell` is
    how).
  - More examples for chapters 92 to 106; US spelling (canceled,
    Notification Center); "parentheses", not "bracket".
- Comparing two `bytes` (or anything else with `same_as`) with `==`
  says to use `.same_as`.

*Version 0.33.1:*

- **From the read-through together:**
  - In the interactive session, a `/*` comment left open carries on, with
    the `...` prompt, until its `*/` (it was an error), and the lines
    inside it are colored as a comment.
  - The session starts a new line before each prompt, so a `print` typed
    a line at a time looks different there than in a program. "How to
    read this book", Chapter 1, Appendix B and the READMEs say so, and
    that lines typed between `{` and `}` run as one input.

*Version 0.33.2:*

- Chapter 4 said to check that floating-point results are close rather
  than equal, but not how: it shows `abs(A - B) < limit` now, for a
  `double` and a `float`, and how big the limit should be for each.

*Version 0.33.3:*

- In the interactive session, the lines of a `/*` comment that begins
  its line start ` * `, so the stars line up as they do in Vim, and a `/`
  typed straight after that closes the comment (` */`).

*Version 0.34.0:*

- **`close_to A, B`**, built in: true when two numbers are the same but
  for rounding, to about 9 significant digits (5 for two `float`s), with
  anything within 1e-12 (1e-6) of zero close to zero. `close_to A, B,
  Limit` is true when they're no more than `Limit` apart.
- **A warning for `==` and `!=`** on floating-point numbers when one side
  is arithmetic or a decimal with a fraction (`0.1 + 0.2 == 0.3`), which
  suggests `close_to`. Building closeness into `==` itself was thought
  about and left out: no one limit suits every size of number, and an
  `==` that isn't exact breaks lookups, sorting and `A == B == C`
  reasoning.
- Chapter 4 has "Close enough", and the manual's tests a
  `<!-- warning-main: TEXT -->` marker; chapter 6's table of comparisons
  and logic is two tables.

*Version 0.35.0:*

- **Three new libraries, for the desktop's settings**, each asking each
  desktop its own way (Sway by swaymsg; GNOME by Mutter over D-Bus and
  gsettings; KDE Plasma by kscreen-doctor; X11 by xrandr, xinput,
  setxkbmap and xset; a Mac by CoreGraphics):
  - `use screens`: each monitor's resolution, refresh, scale, rotation,
    place and modes, and changing them, or turning one off.
  - `use mouse`: the pointer's speed, natural scrolling and left-handed
    buttons, the touchpad's own and tapping to click, and the cursor's
    size and theme.
  - `use keyboard`: the layouts (`"us"`, `"de(neo)"`), how a held key
    repeats, and whether Caps Lock and Num Lock are on.
- Chapter 107, "Screens, the mouse and the keyboard", with tutorial
  107-screens.cby; the reference pages screens.md, mouse.md and
  keyboard.md.
- Tested against stand-ins for each desktop's programs, and a stand-in
  Mutter written in Cabby on a session bus of the test's own.

*Version 0.35.1:*

- **From the read-through together**, in the interactive session:
  - `if Count > 0 {    // why` opened its block, but the next line wasn't
    indented for it: the comment hid the `{`.
  - "this line should be indented by 2 tabs, not 1" counted the tab the
    session puts in front of each statement (they're inside `main`):
    it counts only the tabs typed now ("by 1 tab, not 0").
- **WebSockets on a Mac, now and then** (tutorial 93 aborting or hanging
  in GitHub's tests): a server in the main thread and a worker opening
  connections to it could both add to the table of connections at once,
  and one growing it with realloc could free it under the other. Two
  causes, both fixed:
  - Until the first worker, the main thread runs without taking the
    interpreter's lock, though it counts as holding it; when the worker
    started, it still didn't, so the two ran Cabby code together. It
    takes the lock for real when the first worker starts.
  - The tables of connections, servers, watched files and timers never
    move now (a fixed size, far more than a program needs), and a slot
    is claimed under a lock of their own, as library code runs in more
    than one thread at once.
  - Found with ThreadSanitizer, which is clean on tutorials 63, 91 to
    94 now; tutorial 93 ran 300 times without a fault.
- **The MIDI test keyboard's notes, now and then lost** (tutorial 76,
  "0 notes" on GitHub's Linux): `play_through` starts the test's file
  playing, which is read as fast as it can be, and its notes came before
  the next line's `on_note`, so they were told to no one. The test's file
  keeps its notes for the handler (a real keyboard's notes from before a
  handler still aren't told: no one could play them that soon).

*Version 0.36.0:*

- **Conditions in symbols only.** `is`, `is not`, `and`, `or` and `not`
  (since the early versions, as words for `==`, `!=`, `&&`, `||` and `!`)
  are taken out: two ways of writing each meant learning both to read
  Cabby's own code, which used both about equally, and `==` is known at a
  glance. Each is now an error saying what to write ("Cabby writes '==',
  not 'is'"), and stays reserved; the session shows them in red as
  they're typed.
  - `tools/words-to-symbols.py` rewrote the libraries, tutorials, manual,
    examples and tests (95 files), leaving strings and comments alone.
    `not` took the whole comparison after it, so `not Tries is 0`
    became `Tries != 0`, and `not files.exists P` became
    `!(files.exists P)`.
  - Chapter 6's "In words" became "`!` and a comparison"; the style
    guide's rule for words became one for writing the opposite
    comparison (`Tries != 0`, not `!(Tries == 0)`).
  - `for X in L` stays: `in` isn't another way of writing an operator.

*Version 0.36.1:*

- On a computer running Sway, `keyboard.layouts` (and tutorial 107)
  stopped with "the environment variable 'CABBY_XKB_RULES' isn't set":
  the tests name their own list of layouts with it, and asking for it
  with `shell.get` when it isn't there is a panic. It asks `shell.has`
  first, and the tests check the layouts without it too.

*Version 0.37.0:*

- **Who's on the network.** `networks.answering Hosts, Port, Wait` asks
  every one of `Hosts` at once whether a program's listening on `Port`
  (as `nmap` does), and takes `Wait` however many there are;
  `networks.nearby_addresses` is the other 253 addresses on a home or
  office network. `networks.pings Host, Wait` and `ping_time` send a
  ping, by an ICMP socket of the program's own where the system lets
  any program (a Mac; Linux with systemd's ping_group_range), and by the
  `ping` command otherwise. Chapter 41 has "Who's on the network".
- **A file's own name is a prefix for its functions**, as a library's
  is: `use local kit/tools` lets `tools.cby` define `tools.twice`, with
  nothing else declared. Chapter 33's Namespaces shows it.
- From the read-through together: chapter 34 has "A Cabby program on the
  other end", on input (`send`, `read_line`) and arguments (`Argv`) and
  what happens sending to a program that's ended; chapter 51 no longer
  says gui's windows can't be read by a screen reader (they can, on
  Linux).

*Version 0.37.1:*

- `tests/machines/later.sh screens | beeps | hearing`: the checks still
  waiting on a real computer, one at a time. A Mac's monitors read and
  set (to the mode and place they have, so nothing changes); a video's
  beeping sound; and, on Arch, what `speech.can_hear` finds and doesn't
  (whisper-cli on the PATH, its exit status, the models anywhere).

*Version 0.38.0:*

Three things for 1.0, from an outside review:

- **`use csv`**: tables as spreadsheets save them. `csv.read_file` gives
  rows (a `list list str`), `csv.records_of_file` each row after the
  first as a lookup by the first row's names, and `csv.write_file` and
  `csv.records_text` write them, quoting what needs it. RFC 4180's
  quoting, any line ending, Excel's byte order mark, and semicolons or
  tabs (`read_separated`). The parsing is C's (runtime/csv.c). Chapter 40
  has "Tables: CSV"; the reference is csv.md.
- **`callback`**: a C function pointer's shape, for the C functions that
  call one of yours (`qsort`'s comparison, a C library's events):
  `callback int comparer address A, address B`, then a function of that
  shape given by its name. Cabby checks the shape, and says what's
  different. Compiled, C gets the function itself; interpreted, a libffi
  closure that runs it in the interpreter, even from a thread of C's own.
  Chapter 28 has "C calling back".
- **`cabby -c --checked`**: a program built with clang's AddressSanitizer,
  so what the interpreter catches with addresses (past the end, used
  after it's freed, and on Linux never freed) is caught compiled too.
  For testing; `tests/run_checked_tests.sh`, skipped without the runtime.

*Version 0.39.0:* the last look at names before 1.0. Programs using the
old names need changing:

- `speech.get_model` is `speech.download_model`; `networks.encode` and
  `decode` are `networks.url_encode` and `url_decode`.
- `csv.records` and `csv.records_of_file` are `csv.read_records` and
  `csv.read_records_file`, to go with `csv.write_records_file`.
- `secrets.random_password_plain` is
  `secrets.random_password_without_symbols`; `secrets.signature` and
  `check_signature` (a key both sides know) are `secrets.shared_signature`
  and `check_shared_signature`, so they're not taken for `sign` and
  `check_signed` (a key pair).
- `system.memory` is gone: it was `os.memory_total` twice.
- A window's widgets have `set_minimum_size`, not `set_min_size`.
- Messages say "can't", never "cannot"; an index outside a string or an
  array is said the way a list's is: "index 4 is outside an array of
  length 4 (positions 0 to 3)"; a shift is "can't shift by 40: it must be
  0 to 31".

*Version 0.39.1:*

- `speech` finds `whisper-cli` where it's often put without being on the
  `PATH`: `~/.local/bin` (which Arch leaves off it), whisper.cpp's own
  `build/bin`, and Homebrew's `bin`. `CABBY_WHISPER` names it, if it's
  elsewhere. (On Arch it was in `~/.local/bin`, and `can_hear` said false.)
  `tests/machines/later.sh hearing` now also listens for five seconds and
  shows what it heard.
- Building on a Mac with an Apple processor: Homebrew in `/opt/homebrew`
  is asked first, and a libffi is only used if `lipo` says it's built for
  this processor. An Intel Homebrew in `/usr/local` (Rosetta's) had given
  an `x86_64` libffi, and the link failed with every `ffi_` call missing.
  The same Homebrew is asked for SDL 3 and FFmpeg.

*Version 0.39.2:*

- Pasting into the interactive session: a pasted line keeps its own
  indentation when it has some, has its spaces made tabs (the first
  indented line says how many a level is), and is indented as a typed one
  would be when it has none, as text copied from a page or a terminal
  often has. It had cleared the usual indentation and put nothing back.
- Tutorial 28's program sorts its readings with C's `qsort` and a
  `callback`; tutorial 40's saves its songs as a CSV table and reads them
  back. Twelve programs' "Or compile" lines named the program before the
  chapters were renumbered (`./41-json`), and now name their own.
- Appendix B shows the session's first lines as they are now.
- On a Mac with an Apple processor, SDL 3 and FFmpeg, like libffi, are
  only taken from a Homebrew built for it, and /opt/homebrew's
  pkg-config is asked first.

*Version 0.40.0:* the first of the known gaps before 1.0.

- **`L.sort_by Age`** puts a list of structs or objects in order by a
  field (a number, `bool`, `char` or `str`), smallest first.
  **`L.sort_by length_of`** goes by what a function gives each element
  (`long length_of const str &Word`), for any list.
  **`L.sort_with ahead`** takes a function saying, of two, whether the
  first goes first (`bool ahead const player &A, const player &B`).
- Both are stable: elements that come out the same keep their order, so
  sorting by one thing and then another sorts by the second, then the
  first. A float that isn't a number goes last, as `.sort` has it.
- The interpreter merge-sorts the positions, working each key out once;
  compiled, each call has its own small "goes before" function, and the
  runtime merge-sorts with it (`cby_list_sort_by`).
- Chapter 15 shows them on strings, and Chapter 22 has "Putting objects in
  order"; Appendix H no longer lists it as missing.

*Version 0.41.0:* the second known gap.

- `.upper` and `.lower` change more than A to Z: Latin with its accents
  and its extended letters (é, ā, æ, þ, ð, ƿ, ȝ, Vietnamese's), Greek
  with its accents and Ancient Greek's breathings, Cyrillic, Armenian,
  and the fullwidth letters.
- As Unicode has it: ß is SS (and ẞ lowers to ß); a capital Σ ending a
  word lowers to ς; a Greek letter with no capital of its own (ῆ, ῇ) is
  the capital and its accent as a mark (Η͂, Η͂Ι). So a string can come back
  a different length.
- Bytes that aren't UTF-8 are left as they are; A to Z keeps its quick
  path. The interpreter and compiled programs share `rt_str_case`.
- README §15 no longer lists this, or sorting objects (0.40.0's).

*Version 0.42.0:* the third known gap.

- Borrowing tells apart the elements of a list or an array at positions
  known before the program runs: while `Scores[0]` is borrowed,
  `Scores[1]` can be changed, and `add_to Totals[0], Totals[2]` lends
  one element and reads another. `Grid[0][1]` and `Pets[0].Name` are
  their own parts too.
- An element at a position worked out as it runs (`Scores[i]`) still
  counts as all of them, and `.add`, `.remove_at` and the rest change
  the whole list, since its elements can move. A lookup's values are all
  of it, since `Ages["Bob"] = 3` can add a key. Like the rest of the
  borrow checking, it only ever refuses; it never lets an unsafe program
  through.
- The note after a refusal names the part that's borrowed: "'Scores[0]'
  is borrowed here".

*Version 0.43.0:* the last known gap before 1.0: objects pointing at each
other freely.

- **`link person Best`** points at an object without owning it: a child at
  its parent, friends at each other, the stops of a route, in circles if
  need be, while each object still has one owner. `Ada.Best = Alan` links
  to Alan without moving him; `Ada.Best.Name` and `Ada.Best.describe`
  reach him through it; `.is_set` says whether he's still there; `.clear`
  points it nowhere; `==` says whether two links point at the same object.
  Links are 8 bytes, copied like numbers, in lists and fields alike, and a
  link to a `dog` is a link to an `animal`.
- **Gone is caught, never read**: each object that's been linked to has a
  place in the runtime's table (`rt.c`), with a generation that changes
  when the object is dropped; a link is the place and the generation it
  had. Using a link whose object has gone is a panic that names it ("the
  node 'Gone' pointed at is gone"), as is one that points nowhere. A place
  that's been through every generation is retired. Links to an object are
  gone after its destructor and before its fields are dropped, so a
  field's destructor that follows a link back finds it gone, not half
  taken apart. A link is used by the worker whose object it points at; on
  another, it's a panic.
- **Kept safe without the borrow checker seeing it**: since `Ada.Best` and
  `Alan` are one object it can't tell apart, a link reads anything;
  changes numbers, bools, chars, plain structs and links (strings, lists
  and lookups only through their owner, since changing them could free
  memory something else is reading); lends nothing (`.copy` first); and
  calls only `const` methods that take nothing borrowed. Each refusal says
  why and what to write instead.
- A compiled program's objects carry 16 bytes before the handle for their
  place in the table (`rt_obj_alloc`); the interpreter's objects carry it
  too.
- Chapter 23 has "Links: pointing without owning", and its program a step
  7; Appendices C and D, README §3 and §9. Appendix H and README §15 no
  longer list the gap: those lists now hold only what's planned after 1.0.

*Version 0.43.1:* the speed check before 1.0 (`bench/README.md`, "Before
1.0").

- Compiled objects are made with `malloc` and freed with `free` in the
  program itself, so LLVM knows what they are: one made, used and dropped
  in a loop doesn't touch the heap at all. The `objects` benchmark: 385 ms
  (level with C) to 64 ms, six times faster than C's.
- Dropping a compiled object tests in place whether it's been linked to,
  and calls the runtime only if it has (links had cost `objects` about
  9%).
- `.upper` and `.lower` change text that's all A to Z in one pass again,
  in the interpreter and the runtime; the Unicode mapping is for the rest.
  Interpreted `text` back to 0.65× Python's time, compiled level with C.
- Interpreted Cabby is ahead of Python at nine of the ten benchmarks, and
  level at lookups; compiled, within about 1.2× of C but for `fib` (gcc's
  trick), and far ahead at `objects`.

*Version 0.43.2:* from running `make test` on the Mac, Debian and Arch
before 1.0.

- The sema and program tests split their cases with awk, which kept every
  case's file open; macOS's awk can only have so many, and with 298 sema
  cases it ran out (252 ran). Each is closed when the next starts.
- `networks/who_is_there` pinged 10.255.255.1 expecting no answer, but
  some home networks answer it (on both the Mac and Debian). It pings
  192.0.2.1 now, an address kept for examples (RFC 5737).
- Newer gcc (Arch's) warned that a variable in the interpreter's `... else`
  might be lost by `longjmp`; it can't be, but it's `volatile` now.

*Version 0.43.3:* the checked builds' test `past` failed on the Mac and
Debian: reading one past an array's end ran and printed a sum instead of
being stopped.

- At `-O2`, LLVM split the small array into separate values before
  AddressSanitizer looked, and the read past its end became no read at
  all. `--checked` builds at `-O1` at most now, as AddressSanitizer is
  usually used, which keeps the read for it to catch.
- `main` itself wasn't marked for AddressSanitizer, only the program's own
  functions, so what was inlined into it went unchecked. Every function is
  marked now, and `--emit-llvm --checked` marks them too (it didn't).
- Tested here with clang compiling and GCC's AddressSanitizer linking, as
  this computer's clang has no runtime for it: all four checked tests
  pass.

*Version 1.0.0, Cabby 1.0:* the same Cabby as 0.43.3, now called settled.

What 1.0 is, from the plan agreed on 20 November:

- **The language**: C's syntax with tabs for blocks; `str`, lists and
  lookups; objects with inheritance (multiple too), made and dropped by
  their single owner, borrowed with every check before the program runs;
  `link`s between objects that own nothing; handlers; workers; `callback`s
  and `extern` for C; addresses, checked when interpreted and with
  `cabby -c --checked`.
- **Two ways to run it**: interpreted (`cabby prog.cby`, ahead of Python at
  nine of ten benchmarks and level at the tenth, in a quarter to a half of
  its memory), and compiled through LLVM (`cabby -c`, within about 1.2× of
  C's time).
- **Its libraries**: from files, text, dates, JSON, CSV and XML through
  networks, servers and encryption to windows (SDL and GTK), terminal
  windows, games in 2D and 3D, sound and MIDI, speech both ways, video, the
  desktop's own settings, D-Bus, Bluetooth, printing and email.
- **Its manual and tutorials**: 107 chapters, each with a program, and a
  reference page for every library; every example in them runs in the
  tests.
- **The last steps before it**: a look at every name (0.39.0); the known
  gaps closed (sorting objects, `.upper` beyond A to Z, elements borrowed
  separately, links: 0.40.0 to 0.43.0); the speed check (0.43.1); and
  `make test` passing on all three computers, with the packages built and
  installed on each (0.43.2 and 0.43.3).

What comes after is in `Goals.md`: microcontrollers, phones and
WebAssembly, and the rest of README §15.

*Version 1.1.0, Cabby in a browser:* the interpreter built for
WebAssembly, so a web page can run Cabby programs in the visitor's own
browser, with nothing installed and nothing sent anywhere. It's the first
of three steps: next, `cabby -c` making WebAssembly; then windows and
games (gui, game) in a browser.

- `make wasm-site` builds it with wasi-sdk (WASI preview 1) and puts in
  `build/wasm-site` what a page needs: `cabby.wasm` (1.7 MB, under 600 KB
  compressed), `cabby.js` to run it with its files in memory,
  `cabby-worker.js` to run it in a Web Worker (so the page carries on and
  a program can be stopped), the libraries' headers in one file, and a
  page to try it (`index.html`): examples, Run and Stop, what the program
  reads and what it prints. A new line keeps its indent and a `{` adds
  one, for phones, which have no Tab key.
- WebAssembly has no libffi, so each C function in the libraries' `extern`
  lines is called through a wrapper made for it beforehand
  (`tools/make-wasm-calls.py` makes `wasm/calls.c`): 35 of C's own and
  1,295 of Cabby's runtime. Those whose library isn't in the WebAssembly
  build (windows, sound, sockets) say so when called: *'rt_tcp_connect'
  isn't here (in a browser)*.
- What a browser hasn't: windows and games, sound and video, the network,
  threads, other programs, SQLite, zlib, OpenSSL, time zones, the
  interactive session and `-c`; and calls nest 1,000 deep, not 25,000.
  `wasm/README.md` has the list.
- Tested in Chromium (`tests/run_wasm_tests.cjs`, through Playwright):
  every tutorial and program test that needs nothing a browser hasn't
  gives the same output as on the computer: 43 tutorials and 146 program
  tests. (Node 22's V8 can crash collecting garbage around WebAssembly's
  exceptions, so the browser is what's tested.)
- Nothing changes for Cabby on a computer: `make test` passes as before.

*Version 1.1.1:* fixes.

- `lib/game.md`: a code block's closing fence had been joined to the
  paragraph after it, so the block ran on and swallowed the heading
  "Testing a game without a person", and the links to it (from the page's
  own contents, and from tgame's and world's pages) went nowhere. And an
  old find-and-replace of `and`, `or` and `is` had caught the words too:
  "sprites && all", "the stage == drawn". Both mended.
- The manual tests now catch both: headings inside code blocks don't
  count (a block ends only at a line of just three backticks, as on
  GitHub), links to a heading on another page (`game.md#...`) are
  checked too, and `&&`, `||` or `==` outside code fails.
- In a browser, `labs`, `atol`, `strtol` and `strtoul` are called as
  their `long long` twins, as a C `long` is 32 bits in WebAssembly and a
  Cabby `long` is 64: `labs(-5000000000)` was cut short (and warned of
  as `wasm/calls.c` was built).
- The browser build builds with wasi-sdk 33 as well as 34: 33's C
  library has no `pipe` (a worker's, for its messages), so it's declared
  for it, with a stand-in, weak, where the C library hasn't one.
- `.cabby_history` taken out of the repository: an interactive session's
  history from October, kept there by mistake (the session keeps it in
  `~/.cabby_history`).

*Version 1.2.0, compiled for a browser:* `cabby -c prog.cby --wasm` makes
`prog.wasm`, a program a web page runs as it runs the interpreter, but as
fast as a native program: 2 to 30 times faster than interpreted there
(fib 3 ms, against 88 interpreted). The second of the three WebAssembly
steps; windows and games in a browser are next.

- `make wasm` builds the runtime for WebAssembly too
  (`lib/wasm/libcabbyrt.a`, installed by `make install`), with a stand-in
  for each runtime function that isn't in it (1,008: windows, sound,
  sockets), so a program using one builds, and says so when it gets
  there: *'cby_gui_window_new' isn't here (in a browser)*, at its line.
- `cabby -c --wasm` finds wasi-sdk in `$CABBY_WASI_SDK`, where it was when
  Cabby was built, `~/tools` or `/opt/wasi-sdk`. Programs are small, with
  no names kept (only a debugger reads them): hello is 16 KB, 7 KB
  compressed.
- What changed in compiling, for wasm32, where a pointer is 4 bytes: the
  sizes and layouts of what holds a pointer (a lookup is 48 bytes there,
  not 64; an object's handle 4) follow the target; `malloc` takes a
  32-bit size; C's own functions (`strlen`, `qsort`) take a C `long` as 32
  bits, and `labs`, `strtol` and the like are their `long long` twins;
  `printf`'s `%ld` reads a Cabby long's 64 bits; `main` is WASI's
  `__main_argc_argv`; and `else`'s setjmp is WebAssembly's exceptions.
- Compiled, a browser has what the interpreter there hasn't: `printf`, and
  C calling back (`qsort`), so tutorials 27 and 28 run there too.
- `cabby-worker.js` runs a compiled program as well as source:
  `{ program: 'prog.wasm' }` (or its bytes), compiled once however often
  it runs, without fetching the interpreter. `runCabby` takes the
  program's `name`, and a browser's full call stack is the panic *stack
  overflow*, as on a computer.
- Tested in Chromium, each compiled with `-c --wasm`
  (`node tests/run_wasm_tests.cjs --compiled [--cases]`): 45 tutorials and
  134 program tests, the same output as on a computer.

*Version 1.3.0, windows and games in a browser:* a program's window
(`use gui`) or game (`use game`) shows on the web page, on a canvas, and
is played there with the keyboard and the mouse, interpreted or compiled,
at 60 frames a second. The last of the three WebAssembly steps.

- SDL 3, built for WebAssembly by `tools/build-sdl-wasm.sh` (with
  `tools/sdl-wasi.patch`: no threads, as Emscripten's SDL has none, and
  nothing loaded as it runs), draws in software and off screen, as it
  does for Cabby's tests; `runtime/sdl_browser.h` hands each frame to the
  page, and puts what the person does there into SDL's own events, so gui
  and game run as they do on a computer, their loops and message boxes
  and all. `make wasm` builds them (`lib/wasm/libcabbygui.a`,
  `libcabbygame.a`) once SDL is there, and puts them in `cabby.wasm`
  (now 2.9 MB, about 900 KB compressed).
- Waiting pauses the program, through JSPI (WebAssembly's promise
  integration, in every browser since 2026), so the worker hears the page
  while a game plays. `cabby-worker.js` takes a canvas with the program,
  says when a window opens and closes, and takes `{ input }`: keys, typed
  text, clicks, the mouse, the wheel, and closing (after which `main`
  carries on).
- The Try Cabby page shows a window or a game under the editor, with a
  game and a window among its examples, a "Close the window" button, and
  for a phone, arrow keys and a keyboard button.
- A window writes with DejaVu Sans (`wasm/fonts`, with its license),
  fetched when one first opens; in WebAssembly `fc-match` isn't asked,
  nor D-Bus (for accessibility).
- Mended on the way: a lookup written out in braces (`{"a": 1}`) was
  cleared as 64 bytes compiled for WebAssembly, where it's 48, which could
  stop a program (`unreachable`); a compiled program in a browser now
  starts in its folder (`CABBY_CWD`), as the interpreter does; and
  `runCabby` makes the folders a program starts in and calls home, and
  answers the WASI calls it hasn't with "not supported".
- Tested in Chromium: the gui and game tutorials, played by their scripts
  as on a computer (61 tutorials pass interpreted, 63 compiled), and the
  page played as a person would (`node tests/run_wasm_tests.cjs --play`):
  a window typed into, Enter and closed, a game played and closed, and a
  compiled window through the worker.

*Version 1.3.1:* an installed Cabby (from a package) has no runtime for
WebAssembly unless it was built before packaging, and `cabby -c --wasm`
only said to run `make wasm`, which an installed Cabby doesn't see. Now
it says where it looked, and the three ways to have it: `sudo make
install` after `make wasm`, the cabby folder's own `./cabby`, or
`CABBY_LIB` pointing at the folder's `lib`. `wasm/README.md` and
`packaging/README.md` say so too (a .deb built after `make wasm` takes
the runtime in).

*Version 1.4.0, shadows:* in a world (`use world`) the sun casts shadows:
what's in its way shades what's behind it, and where a picture is
see-through (leaves), its shadow is too. On to begin with;
`set_shadows false` turns them off, and `set_shadow_reach` says how far
round the camera they're cast (30 metres).

- The world is drawn first as the sun sees it, keeping only how far each
  place is: a shadow map, a square round the place ahead of the camera,
  snapped to its texels so the edges don't crawl as the camera moves.
  Each pixel is in the sun only if nothing in the map is nearer it,
  nudged off its surface (so a surface doesn't shadow itself), and
  looked at nine times round, for a softer edge.
- The same in both of world's ways of drawing: OpenGL's (a 2048 map, a
  depth texture) and Cabby's own (1024, for tests and where there's no
  OpenGL), which agree to the pixel on the new test
  (`tests/world/shadows.cby`).
- Mended on the way: compiled, a call to a C function taking a `bool`
  (or a `char` or `short`) wrote its argument's attribute into the call's
  type, which LLVM refuses; no library had such a function before.

*Version 1.5.0, physics and joined shapes:* in a world, a shape that
falls (`set_falls true`) is pulled down by gravity, lands on what's
solid, bounces (`set_bounce`), slows on the ground (`set_friction`) and is
stopped by what it runs into; `on_ground` says it's standing, and
`push 0, 5, 0` is a jump. A shape joined to another (`Wheel.join Car`)
moves and turns with it.

- Each frame, after its handlers: falling shapes moved by their velocity
  in steps no longer than half their size (so they can't pass through a
  thin plane), pushed out of what's solid the shortest way, their
  velocity turned back as much as they bounce (and not at all slower
  than a metre a second, so they come to rest). A ball is a ball; other
  shapes are the box round them, worked out in doubles from their place,
  size and angles, so a shape at rest stays where it is to the last
  digit.
- Two falling shapes push each other apart, and stack; one standing on
  something holds, as the ground does. A shape with a velocity that
  doesn't fall moves by it (a platform, a lift), and what stands on it
  rides along. `set_solid false`: fallen through, as a coin is.
  `set_gravity` for the world (9.8; the Moon's, 1.6).
- Joined: its place and angles counted from what it's joined to, along
  its directions; `world_x`, `world_y` and `world_z` where it is in the
  world; hiding or removing what it's joined to hides or removes it; and
  a falling shape lands on what's joined to it (a car on its wheels).
- In a browser, a `cabby.wasm` built without SDL now says so for `use gui`
  and `use game` (and how to put them in: `tools/build-sdl-wasm.sh`, then
  `make wasm-site`), where it said they weren't in a browser at all; and
  `make wasm-site` says when it's building without them.
- Tested by `tests/world/physics.cby` (a bounce coming to rest, a stack,
  a jump, a wall, a platform, a car and its wheels, a coin, friction,
  ice, the Moon's gravity), interpreted and compiled.

*Version 1.6.0, Cabby Quest in 3D, part 1:* tutorial 108, and chapter
108 of the manual (Part XIX, Cabby Quest in 3D). The quest's own map,
`quest/town.txt`, read as part 1 reads it, into a world: each tile a
metre of ground, the path and water laid on the grass, flowers, and what
stands there made of shapes joined together: a tree a trunk with its
leaves, a sign a post with its board, a house its walls with a door and
a sloping roof. The hero is a body with legs, a head and a hat joined to
it, turned as one and walking tile by tile as in part 2, legs swinging;
the camera above and behind, as FireRed's, not turning; signs read over
the world. Built of Cabby's own shapes, for now: models made in Blender
can take the place of the hero and the townspeople later.

*Version 1.6.1:* the tutorials' files renamed with three-digit numbers,
`01-hello.cby` becoming `001-hello.cby` and `68-games.cby`
`068-games.cby`, so that a list of them by name (GitHub's, a file
manager's) is in order, 100 to 108 after 99 rather than after 10. The
chapters keep their numbers; every mention of a file (the manual, the
READMEs, each tutorial's "Run it" line, the tests) was changed with it.
The names in this timeline's earlier entries are as they were then.

*Version 1.7.0, Cabby Quest in 3D, part 2:* tutorial 109, and chapter
109 of the manual. The town's `join` lines read as the 2D quest's are
(tutorial 79): the woods, the meadow and the hills built beyond its
edges, seen from the town (a long way, in 3D), and walked into with no
fade, the area's name at the top left; the areas at the corners built
too. A ring of trees three deep round every area, where no map reaches.
The bakery's door a way: the light (the sun, the light all round and the
sky) going down, the bakery built in the dark, and the light coming up
on the hero inside, its walls, floor, oven, table and doormat; out by
the mat. The hills drawn as they'll be climbed: high ground, cliffs,
steps, a bridge high enough to walk under, ledges and tall grass.

*Version 1.7.1:* in tutorial 109, a staircase up the hills is six steps,
not three (`STAIRS`): big steps for the hero's little legs, as you
said.

*Version 1.8.0, Cabby Quest in 3D, part 3:* tutorial 110, and chapter
110 of the manual. The town's people, from the `person` lines after its
map: walkers as the hero is, made of the same shapes and dressed as who
they are (the elder in a brown robe, with white hair and a beard; the
baker all in white, with a tall hat), those who wander taking a step a
random way now and then. Nobody walks through anybody; facing someone,
Space talks to them, and they turn to the hero.

*Version 1.9.0, Cabby Quest in 3D, part 4:* tutorial 111, and chapter
111 of the manual. The hills, climbed: each walker knows how high their
feet are, and a step goes from one height to the next a little each
frame, so the stairs are climbed and a hop over a ledge goes up and down
again. Up high the hero can't walk off the edge, and on the ground they
can't walk up the cliff; from up high they walk over the bridge, and
from the path, under it. The camera rises with the ground under them.

*Version 1.10.0, Cabby Quest in 3D, part 5:* tutorial 112, and chapter
112 of the manual. A battle in the hills' tall grass, in the world
itself, as you suggested: the camera comes down over the hero's
shoulder, the grass round about is flattened, and a field mouse or a
hill crow, made of shapes, pops up out of it; Ember, the hero's fox,
jumps out to meet it. The battle is the 2D quest's, a turn at a time,
with each lunging at the other, shaking when hit, and a health bar
floating over each; then the camera goes back up.

*Version 1.11.0, Cabby Quest in 3D, part 6:* tutorial 113, and chapter
113 of the manual. The people notice the hero (the baker sees them in
front of her, the elder when they're on the path north): a red "!" pops
up over their head, and they come over and talk; the elder sees to
Ember. In the meadow, Rufus, the rival, sees the hero, comes over, and
sends out his pup, Bruno, made of shapes: a battle that can't be run
from. Ember gains experience, and grows a level. And in `use world`, a
`world.text` starts a new line at each `"\n"` in it, so long words can
be wrapped (the world tests check a second line).

*Version 1.12.0, Cabby Quest in 3D, part 7:* tutorial 114, and chapter
114 of the manual. The elder asks the hero's name, and everyone uses it;
the baker asks for her wooden spoon, lost in the bakery, where it turns
slowly in the air until the hero picks it up; she gives them bread for
it. Everything the hero has done is in one struct, saved as JSON with S,
and the game carries on from it next time.

*Version 1.13.0, Cabby Quest in 3D, part 8:* tutorial 115, and chapter
115 of the manual. The game begins at a title, "Cabby Quest" over the
town, the camera slowly circling it: a new game, Continue, or the
options. Escape opens the game's menu: what the hero carries, saving,
the options, and back to the title. The options change how the world is
drawn: shadows on or off, the camera near or far.

*Version 1.14.0, Cabby Quest in 3D, part 9:* tutorial 116, and chapter
116 of the manual, from your ideas: the world moves, the water
shimmering in soft bands with waves drifting on it, the flowers and the
trees swaying in the wind, each a little out of step with the rest; and
swimming. Face the water and press Space, and it asks whether to swim;
the hero goes in up to their chest, ripples spreading behind them, and
climbs out onto land. A new area, the lake, east of the hills (a gap in
the hills' east edge, and `quest/lake.txt`), has an island in the
middle that only a swimmer can reach, and a shell on it.

*Version 1.15.0:* from your testing of the 3D quest.

* `use world` has a new shape, `add_wedge`: a box cut corner to corner,
  its bottom whole, a sheer face at its front (-z, the way shapes face),
  and a slope up to it from the back. The world tests draw one, and
  check two of its pixels (where a box would show its top, a wedge shows
  what's behind it).
* The ledges (tutorials 109 to 116) are wedges: a slope up from one
  side, and a drop on the other, not a block with a drop both ways.
* The hero's legs went through the top steps of the stairs (tutorials
  111 to 116): a step went straight from one height to the next, but the
  stairs are all the way up at their top edge, not half way. A step now
  goes to the height where the two tiles meet, half way through it, and
  on from there (`ground_at`, and `edge_height`, 111.12).
* The "!" over someone who notices the hero stands up straight
  (tutorials 113 to 116).
* Walking over an edge into the area next door, the next area was built
  counted from its own top left, so everything moved by the area's
  width at once: the camera too, so it didn't seem to, but the sun's
  shadows (drawn on a grid of their own) and the trees' swaying jumped a
  little. Tutorial 116 keeps where each area is in the world, and builds
  it there (`to_its_place`, 116.11), so nothing moves. Its ripples are
  cleared with the area, too (they were kept after their shapes had
  gone).

*Version 1.16.0, Cabby Quest in 3D, part 10:* tutorial 117, and
chapter 117 of the manual, from your idea. The day passes, two minutes
from midnight to midnight: the sun rises in the east, crosses the sky
and sets in the west, golden low down, the shadows long; then the light
is dim and blue, the moon shines (with shadows of its own), and the
houses' windows are lit, each with a lamp. Now and then it rains: the
light dims, the sky greys, drops fall round the hero, and ripple the
water. The time and the weather are saved with the game.

*Version 1.17.0:* from your testing.

* **Walking between areas got slower and slower** (back and forth, it
  slowed right down). In `use world`, a removed shape kept its room, so
  every area built added three thousand more to what each frame went
  through; and removing one looked through every shape there had ever
  been for what was joined to it. Now a removed shape's room is used
  again, each shape knows what's joined to it, and the room grows by
  doubling. Crossing between the hills and the lake took 12 ms the first
  time and 96 ms the thirteenth; now it's 6 to 8 every time. A shape's
  id carries how many times its room has been used, so one kept after
  the shape was removed still says it's removed, and reaches nothing
  (the world tests check that, and that removing a shape removes what's
  joined to it, but not what's been unjoined). And tutorial 117 reads
  the areas' maps once, as the game starts.
* **Models that can't be read say why.** One made with Draco or meshopt
  compression, or with KTX2 or WebP pictures, stops with what it is and
  how to export it again; a picture that can't be read is said once,
  and the model shows its colors.
* **Day and night** (tutorial 117): the sun fades out as it reaches the
  horizon, and the moon comes up on the other side from nothing, so the
  shadows fade rather than switching. A day is 24 minutes, 12 of day and
  12 of night; the options can make it two.
* **Swimming** (tutorials 116 and 117): the hero bounced up to the
  surface and back each stroke (the edge between two tiles of water was
  taken for the shore's); now only the shore is. In 117 they bob, a
  little, slowly.

*Version 1.18.0, Cabby Quest in 3D, part 11:* tutorial 118, and chapter
118 of the manual. A cave, in rocks at the lake's far corner (a cliff
with a way in, `quest/cave.txt`): dark, with no sun or moon, lit by a
lantern the hero holds up, flickering; uneven rock, stalagmites, pools,
and crystals glowing blue, each with a lamp; three bats flying round;
water dripping from the dark. A crystal to find at the back.

And `cabby --style` asked for `f((int)x, y)` to be written `f (int)x, y`,
which reads as `f(int)`: it doesn't, now, when a call's first argument
starts with a parenthesis of its own (the style tests check it).

*Version 1.19.0, Cabby Quest in 3D, part 12:* tutorial 119, and chapter
119 of the manual. Sound: each area's music, fading from one to the
next, Rufus's tune and a battle's; the 2D quest's sound effects; a
splash and strokes in the water; drips and bats in the cave, quieter
further off; the rain, louder as it's wetter; in a storm, thunder, and
a flash of lightning. New tunes for the lake and the cave
(`tools/make-music.cby`), and new sounds (`tools/make-sounds.py`: the
sounds before are as they were, to the byte). The options turn the
music, and the sounds, on and off.

And in `use sound`, every one of a `sound.track`'s methods (`play`,
`set_looping` ...) hung: each took the library's lock, then looked its
sound up with a function that took it again. Now that function expects
the lock held. A test in `tests/run_cases.cby` goes through them all.

*Version 1.20.0, Cabby Quest in 3D, part 13:* tutorial 120, and chapter
120 of the manual. The coast (`quest/coast.txt`), east of the lake along
its north shore: sand, foam lapping its edge, and the sea going on past
the map's edges, where elsewhere the woods do; a pier to walk out on,
boats rocking at anchor, palms, gulls overhead (any area can have them
now, as the cave has bats), and a lighthouse whose beam sweeps round at
night. The waves are heard there (a new sound, `surf`, with the gulls'
cry, `gull`). Rufus waits at the coast for a rematch, Bruno at level 8.

And `use world` has glowing shapes: `set_glow true` draws a shape in its
own color whatever the light, with no shading and no shadow (a bulb, a
lit window, a beam of light), by Cabby and by OpenGL alike. The shadows
test checks a glowing box's color and that it leaves none.

And in the cave (tutorials 118 to 120), its rock, stalagmites and
crystals could be walked through: they weren't in `BLOCKING`. Now they
are.

*Version 1.21.0, from your testing (23 November):* in the 3D quest
(tutorials 113 to 120):

* **Rain** came a few times a day: every 25 seconds, one time in three,
  it started or stopped. Now it starts about once in two and a half days
  (`RAIN_DAYS`), however long a day is, and a shower lasts a few minutes.
* **Raindrops' ripples** grew as big as a swimmer's. Now
  `small_ripple` makes one a size smaller: a raindrop's 0.3 as big, a
  drip's in the cave 0.5.
* **The Elder walked off east**, quickly, if the hero left the meadow
  while Rufus was walking away after their first battle: walking off was
  still going on in the town, and the one it moved was the Elder. Now
  it stops when the area changes.

*Version 1.22.0, Cabby Quest in 3D, part 14 (your idea):* tutorial 121,
and chapter 121 of the manual. Ember follows the hero, a step behind.
Each of the hero's moves is kept (a `footstep`: the way, a step or a
hop, and its heights), and when the next begins, she makes the one
before: so she hops the same ledges, climbs the same stairs, and swims,
her head up. Walking into the next area, she walks on behind; through a
door, she waits on the hero's tile, out of sight, until the hero steps
off it. The people don't walk into her; looked at, she swishes her tail;
in a battle she's hidden, being the one battling.

*Version 1.23.0, Cabby Quest in 3D, part 15 (your idea):* tutorial 122,
and chapter 122 of the manual. A new game begins on a train, pulling
in to Cabby Town Station (`quest/station.txt`, west of the town),
slowing, steam rising, its whistle blowing (a new sound). The hero steps
off; the elder, come to meet them, asks their name, and takes them home
(`quest/home.txt`, behind the town's locked door), where he gives them
Ember. The start is told a step at a time, the hero not yet free to
walk. The town's map joins the station on, and opens the door, with
"3d" lines, which only the 3D quest reads: the 2D quest's town is as it
was (but for its path, now running on to the west edge).

*Version 1.24.0, from your testing (23 November):* in the 3D quest:

* **Ember** (tutorials 121, 122) swings her back legs as she walks, and
  her tail sways all the time (its tip now joined to it). Into a battle,
  she runs out from where she's following, and back after it, instead
  of sinking out of sight and rising out of the ground.
* **Beside a ledge** (tutorials 112 to 122), Ember was put half inside
  it in a battle: now, if there's no room to the hero's right, she's on
  their left, or in front of them.
* **The lighthouse, doubled** (tutorials 120 to 122): built as part of
  an area next door (the coast, seen from the lake or the hills), each
  of its four tiles built a whole lighthouse. An area next door's tiles
  were built before it was one of the areas next door, so a tile
  couldn't see the tiles beside it. Now it's added first (tutorials 109
  to 122), and the coast's foam shows from next door too.

*Version 1.25.0, Cabby Quest in 3D, part 16 (your ideas):* tutorial 123,
and chapter 123 of the manual. The train pulls out once the hero is off,
and comes back every three minutes: pulling in, waiting, pulling out,
its whistle blowing. Where it is is worked out each frame from the time
alone (a timetable), so nothing needs keeping. Facing the rails while
it waits: "You don't have a ticket." And when Ember is worn out in a
battle, the hero hurries her back to the elder in the last town they
were in, and wakes beside him (the town's map says where, with a
"rest" line).

*Version 1.26.0 (23 November):* in `use world`, a model's plain colors
(a material's Base Color, and vertex colors) came out darker and redder
than in Blender or on Sketchfab: glTF keeps colors linear, as light
adds up, and Cabby drew them as if they were already as a screen shows
them. Now each is turned into sRGB, as `"#e8762c"` is (a picture's own
pixels already were). Found looking at a fox model you found for Ember:
orange, not red. The model test's gold is drawn paler, as Blender shows
it. And a material given the older way (KHR_materials_pbrSpecularGlossiness,
as some of Sketchfab's models are: a bear, a fish and a sand mouse you
found) drew white, without its picture: its "diffuse" color and picture
are now read as Base Color.

*Version 1.27.0, Cabby Quest in 3D, part 17 (your models):* tutorial
124, and chapter 124 of the manual. Ember is a low-poly fox, Bruno a
black dog, and the elder an old man: models you found on Sketchfab,
shared under CC BY 4.0, credited in `tutorials/models/CREDITS.md`. Each
was turned, put on the ground and sized in its file; the fox's one long
animation was cut into idle, walk and run, each going round and round
where it repeats. Ember walks as she follows and stands about when
still; in a battle she and Bruno run, or walk, out and back, and idle.
The elder is a walker whose body is the model.

*Version 1.28.0, Cabby Quest in 3D, part 18 (your models):* tutorial
125, and chapter 125 of the manual. The wild ones in the tall grass are
models: the field mouse a sand mouse (running out at Ember), the hill
crow a crow (hopping). The sand mouse's file keeps only the three of its
fourteen animations a battle needs (10 MB down to 2.6 MB). Both credited.

*Version 1.29.0 (23 November):* the coast's gulls (tutorial 125, chapter
125) are a model, a low-poly seagull, flying; credited.

*Version 1.30.0, from your testing (23 November):* Ember (tutorials 124
and 125) is three-quarters the size she was, a fox's size beside the
hero, her health bar lower to match. And standing about, she jumped
each time her idle went round: it was cut where her pose was only near
the same at both ends. Now it's cut where it's the same (and moving the
same way), from 1.7 to 5.1 seconds of the fox's long animation, about
75 times closer. Her file keeps only what's used (1.4 MB down to 573 KB).

*Version 1.31.0, from your week (27 November):*

* **Shift, Ctrl and Alt** held on their own had no names in `use game`
  and `use world`, so `key_hold "shift"` was never true (your open-world
  game's running). Now `"shift"`, `"ctrl"` and `"alt"` (either of each)
  can be held and pressed, as any key; they aren't keys typed (`on_key`),
  nor shortcuts. (A test script's `hold shift` always worked: it names
  the key itself, which is why the tests never saw it.)
* **The world test failed on Debian:** text over the world was drawn in
  the computer's own font (whatever `fc-match Sans` gives), and one of
  the scene test's pixels was inside a letter of it. Under a script,
  world text is now in Cabby's own 8 by 16 font, so the picture is the
  same on every computer, to the pixel, as the docs say.
* **`make wasm` on a Mac** failed with "/bin/clang: No such file": with
  no wasi-sdk found, it used `/bin/clang`. Now it stops and says where
  to get wasi-sdk (and `wasm/README.md` says how to let macOS run it).

*Version 1.32.0, Cabby Quest in 3D, part 19 (your idea):* tutorial 126,
and chapter 126 of the manual. Once the hero has done something for the
town (the baker's spoon, or Rufus at the coast), the elder gives them
five Cabbyballs and a book. In a battle with a wild one, "Ball" throws
one: the more worn out it is, the likelier it stays caught (from one in
five, to nearly always). Caught, it goes into a ball, left where it
was, and joins the party; every kind met is in the book. The game's
menu shows the party, the bag and the book. All kept in the saved game.

*Version 1.33.0, Cabby Quest in 3D, part 20 (your idea):* tutorial 127,
and chapter 127 of the manual. The party battles and follows. The menu's
"Party" chooses who leads: the leader follows the hero, as its own model
(a crow hopping, a mouse scurrying), and goes first into a battle. When
one is worn out, the next who can battle is sent out, running from
behind the hero; only when all are does the hero hurry back to the
elder, who heals them all. Each one caught has its own level, wounds and
experience, kept in the saved game as a line of text each.

*Version 1.34.0, Cabby Quest in 3D, part 21 (your idea):* tutorial 128,
and chapter 128 of the manual. The town lives through the day. The baker
stands outside her bakery by day, and goes home at night; she can't open
the bakery until her spoon is found, and the bakery has no lamps, so the
spoon can only be found by day. Once it's back, she keeps her shop by
day, with fresh bread once a day that makes every Cabbymon well. The bed
at home sleeps the hero until morning, or rests them until dark; the days
are counted, and the menu says which day it is. The areas' files gain
`shut`, `shop` and `unlit` lines.

*Version 1.35.0, C files of your own (your idea):* `use local mylib`,
with `mylib.c` beside `mylib.hby` (or beside a `mylib.cby` with no
header), needs no library built first. The interpreter builds the `.c`
with the system's C compiler (`$CABBY_CC`, or `cc`) into a `.so` kept in
`~/.cache/cabby` (or `$CABBY_CACHE`), named for where the `.c` is, and
builds it again only when the `.c`, or `mylib.link` beside it, changes.
`cabby -c` compiles it into the program (and into a WebAssembly one
too). Its functions are declared with `extern`; flags go in
`mylib.link`. Manual chapter 33 says how, with new multi-file tests.

*Version 1.35.1, Cabby Quest fixes (from your playing):* the bakery's
new `dark` line (part 21) was the line that already makes an area a
cave, so the bakery had no walls or furniture, only the lantern, and was
always dark: it's `unlit` now. Ember (or any model) kept playing her run
once she'd run out into a battle: `finish` plays "idle" again (tutorials
124 to 128). The follower no longer stands in front of a wild one as a
battle begins: she's out of sight until she's sent out (tutorial 128).
And a tutorial that plays itself through a script now has five minutes,
not one, to do it: the quest's longest took 45 seconds here, and more on
Debian. And `make wasm` builds again: 1.35.0's C files of your own
(which a browser can't build) were left in the WebAssembly interpreter.

*Version 1.36.0, Cabby Quest in 3D, part 22 (your idea):* tutorial 129,
and chapter 129 of the manual. In a battle, "Switch" calls the one out
back and sends out another of the party who can still battle; it takes
the turn, so the other one has its go. After a win, the experience is
shared out evenly among all who battled and can still battle, not only
whoever was out at the end.

*Version 1.37.0, Cabby Quest in 3D, part 23 (your idea, and your
models):* tutorial 130, and chapter 130 of the manual. A border collie,
a cow, a bison and a bear, each its own model with its own numbers and
moves. The woods and the meadow grow tall grass (`3d grass` lines, so
the 2D quest's maps stay as they were), and each area's `wild` lines say
what lives there and how often it's met. A wild one, its model, and one
caught are all made from its kind's name. `tools/prepare-model.py` makes
a model ready for a game: scaled, turned to face forwards, its
animations renamed or kept, and a still "idle" from a walk's first
moment.

*Version 1.37.1, SDL for WebAssembly on a Mac (from your Mac):*
`tools/build-sdl-wasm.sh` stopped at once with "generator[@]: unbound
variable": a Mac's bash is 3.2, which, with `set -u`, takes an empty
list (no Ninja) as one that isn't there. Without it, `make wasm` built
the interpreter without the gui and game libraries, and the playground
said `use gui` needed SDL.

*Version 1.38.0, Cabby Quest in 3D, part 24 (your idea, and fixes from
your playing):* tutorial 131, and chapter 131 of the manual. The
Cabbyball is thrown along an arc from the hero's hand; the wild one
shrinks into it, and it drops; it wobbles, three times and caught with a
click, or bursting open before then, the wild one growing back. Beats
can have no words: only something happening. Switching (part 22) hit
the one going back, not the one coming out, whose bar showed the other's
health: now the wild one's turn waits until it's out. The bear's and the
bison's heads reached the hero in a battle: each is moved back, its
middle where it stands, and made a little smaller (`--forward`, new in
`tools/prepare-model.py`). And each model's animations now move every
bone any of them moves: the border collie's, which didn't, left legs
where the last animation had them.

*Version 1.38.1, wasi-sdk for this computer (from your Arch computer):*
`make wasm` took whichever wasi-sdk in `~/tools` sorted last, and with
the one for an ARM computer there it stopped with "cannot execute binary
file". Now the Makefile, `tools/build-sdl-wasm.sh` and `cabby -c --wasm`
choose the one made for this computer (`wasi-sdk-*-x86_64-linux`,
`-arm64-macos` and so on) when there's one, and the Makefile says plainly
when the one it has is for another computer.

*Version 1.39.0, Cabby Quest in 3D, part 25 (your idea, and your
models):* tutorial 132, and chapter 132 of the manual. The baker is a
model (the casual woman), and two more live in the 3D quest: a farmer
(the bearded man), who wanders by the town's pond, walking as he goes,
and a traveller (the low-poly man, his clothes made blue) at the
station. What each says is in the areas' files (`3d says` lines), the
next line each time they're talked to. A person's model walks while
they step and stands when they stop. `tools/prepare-model.py` gains
`--color`, lists a model's materials, and keeps only what's still used.

*Version 1.40.0, Cabby Quest in 3D, part 26 (your idea):* tutorial 133,
and chapter 133 of the manual. Battles won earn denarii (a wild one's
level twice over; Rufus pays 25). The station's ticket office opens once
Rufus has been battled at the coast, with a clerk by its door, selling
tickets for 50 denarii. Shown at the platform while a train waits, a
ticket takes the hero aboard, and the train carries them east to Coast
Halt, a platform and sign laid on the coast's map (`3d tiles` lines);
waving at the halt's sign brings a train back. And a tutorial's test can
start from a saved game: a `// saved: FILE FOLDER` line puts FILE where
the game keeps its saved one.

*Version 1.41.0, Cabby Quest in 3D, part 27 (your idea):* tutorial 134,
and chapter 134 of the manual. The title has "Credits": who made the
game, and every model in it, by name and whose it is, rolling up over
the circling town. The game reads them from `models/CREDITS.md`, its
Markdown table taken apart a cell at a time, so a model added there is
in the credits too. And the hill crow flaps after the hero, rather than
hopping.

*Version 1.42.0, Cabby Quest in 3D, part 28 (your idea, and your
models):* tutorial 135, and chapter 135 of the manual. The hero's bed is
the double bed, over two tiles by two; the bakery's oven has the fire
in its front, glowing; the bakery's and the home's tables are the long
wooden one; the coast's boats are the yacht, rocking at anchor; and
campfires (a new tile, `F`), in the woods and on the coast, flicker in
the dark. New `3d lay` lines lay tiles for this part on. Part 27's test
shows the new models in the credits. `tools/prepare-model.py` measures a
model (its size in metres), and gains `--height`, `--center` and
`--pictures`.

*Version 1.43.0, Cabby Quest in 3D, part 29 (your idea):* tutorial 136,
and chapter 136 of the manual. A gap at the top of the woods leads, by a
`way` as the cave's does, into the Deep Forest: dim (a new `dim` line:
the sun and sky turned down, not off), with bands of tall grass right
across it, crossed one after another to reach its far end, and its own
wild ones. Beyond it is Pinewood, a village of two houses, a forester
(the low-poly dude) and an innkeeper (Kim) who heals every Cabbymon (a
`heals` line). A path at a map's edge now goes on into the trees beyond
it. And after a wild battle, the hero faces the way they were going.
Part 27's credits show the two new models.

*Version 1.44.0, Cabby Quest in 3D, part 30 (your models):* tutorial
137, and chapter 137 of the manual. The meadow has a farm: the thatched
barn over a block of four tiles by three, with an oak and cypresses from
the tree pack round it. Pinewood's other house is the forester's store,
the old building. Each building is one model over its block of tiles,
any size; trees sway as the others do. New `build` and `plant` lines.
`tools/prepare-model.py` gains `--only` (one part of a model: one tree
of the pack), lists a model's parts, and measures from every point of
it (the barn's file had its lowest point wrong, and floated). Part 27's
credits show the new models.

*Version 1.45.0, Cabby Quest in 3D, part 31 (your idea, and a fix from
your playing):* tutorial 138, and chapter 138 of the manual. With a hill
crow in the party, the menu's "Fly" lists the towns been to (`fly`
lines, kept in the saved game as they're visited): a crow carries the
hero up out of sight, and the fade sets them down there. And a
campfire's glow stayed where its area was first made: walking over an
edge into an area with one, its light was left behind. The fires' lamps
are moved with the rest now, in parts 28, 29 and 30 as well.

*Version 1.46.0, Cabby Quest in 3D, part 32 (your goal):* tutorial 139,
and chapter 139 of the manual. Flying is seen now: the camera rises with
the crow and the hero, the town and the areas round it shrinking below,
over land as far as can be seen; the crow glides off into the fade, and
at the other end comes down out of the sky over the town, sets the hero
down and flies off. Four stages counted in frames, eased in and out.
"Fly" is only offered outside.

*Version 1.47.0, Cabby Quest in 3D, part 33 (a goal from your list):*
tutorial 140, and chapter 140 of the manual. Shift held with an arrow,
the hero runs: each step in half the time, leaning into it. The one
following falls behind, and runs after them (its model's own run, if it
has one) until it's caught up.

*Version 1.48.0, Cabby Quest in 3D, part 34 (your idea):* tutorial 141,
and chapter 141 of the manual. The world has a map, `quest/world.txt`,
where each area outdoors is; and between the woods and Pinewood, the
treetops (`wilds.txt`), a map of trees only flown over. Flying, the areas
on the way are built, and the crow carries the hero all the way there in
a straight line, the camera turned behind them, with no fade.

*Version 1.49.0, Cabby Quest in 3D, part 35 (your idea):* tutorial 142,
and chapter 142 of the manual. The meadow's road east opens onto a
mountain: ground at levels (digits on its map), and stairs that climb
towards whichever side is higher, so they're climbed towards the camera,
across, or away from it, behind a cliff; there, the camera rises to see
over. New map words `open`, `signpost` and `mount`.

*Version 1.50.0, Cabby Quest in 3D, part 36 (from your playing):*
tutorial 143, and chapter 143 of the manual. Flying back from Pinewood,
Pinewood went blank and the hero landed among stray trees: the world
library's `shapes_in` listed shapes by their place, and a removed
shape's place is used again, so the flight moved the wrong ones. It
lists them in the order they were added now, as it said (and
`tests/world/api.cby` checks). The title shows the whole world round the
town, the coast and the mountain too; flying, there are no shadows high
up; and the mountain goes on south to the coast, the beach down its
east side (part 35's test walks the new mountain).

*Version 1.51.0, Cabby Quest in 3D, part 37 (your idea):* tutorial 144,
and chapter 144 of the manual. The mountain's top has an edelweiss to
pick, a post to read, and the sentinel (tutorial 90's robot), a rare
Cabbymon battled once when looked at, remembered in the saved game once
beaten or caught. Things to pick up and posts go at the ground's height,
on high ground too. And the world library draws from half as far as the
nearest shape (not always 5 cm), so far off, from high up, paths and
water aren't striped.

*Version 1.52.0, Cabby Quest in 3D, part 38 (your idea):* tutorial 145,
and chapter 145 of the manual. Hiker Dana and Climber Ines on the
mountain see the hero, come over and battle, as Rufus does, each with a
Cabbymon; beaten, they stay, and talked to again, battle again, a level
stronger each time. New mountain lines: `trainer`, `team`, `challenge`
and `beaten`. People on high ground stand on top of it.

*Version 1.53.0, Cabby Quest in 3D, part 39 (your idea):* tutorial 146,
and chapter 146 of the manual. The hollow, a dark cave in the mountain's
side, its mouth in the first level's south face; at its far end a ledge,
hopped down, and a tunnel beyond into the cave by the lake, under a
ledge there: from the mountain to the lake's cave, but not back. New
words `carve` and `tunnel`; ledges drawn in caves.

*Version 1.54.0, Cabby Quest in 3D, part 40 (your idea):* tutorial 147,
and chapter 147 of the manual. The isle, out at sea east of the coast:
the sailor at the coast's pier sails the hero across in his boat, the way
a flight goes (the areas between built, a straight line, eased), and
back. Sea gulls, a new kind, in its tall grass (the gull model, bigger);
the credits list it. New `ferry` lines.

*Version 1.55.0, Cabby Quest in 3D, part 41 (your idea):* tutorial 148,
and chapter 148 of the manual. Pinewood's own quest: the forester is
lost in the Deep Forest (the innkeeper's worried); found in a clearing,
he hurries home, thanks the hero with five Cabbyballs, and opens his
store, selling them for denarii. New lines `lost`, `home`, `astray`,
`worry` and `back`.

*Version 1.56.0, the ground for Kiln (your idea: a small 3D modeller, as
Blender is, written in Cabby):* the `world` library gains shapes of your
own, triangles from points (`add_mesh`, changed while shown with
`set_mesh`), lines between two places (`add_line`, `lay`), where a place
in the world is in the window (`screen_x`, `screen_y`), the mouse's
buttons read as keys (`key_hold "mouse left"`) and its wheel
(`mouse_wheel`); test scripts gain `wheel` and `hold mouse left`. `bytes`
reads and writes 4-byte floats (`float_at`, `add_float`), as `.glb`
files keep their numbers. `tests/world/mesh.cby` checks them, drawn by
Cabby and by OpenGL alike.

*Version 1.57.0, Kiln, stage 2:* `apps/kiln/model.hby` and `model.cby`,
the model, in Cabby, with no window: a scene of parts, each of corners
and faces of any number of corners; a cube, plane, grid, cylinder, cone
and sphere; corners moved, turned and scaled, faces extruded, corners
merged, corners and faces deleted, and undo. `.glb` files are written
(each face flat, its colour, its place; turned round, as the world
library turns a model) and read (corners in one place made one again,
a face's triangles joined back into it), in Cabby, with `bytes`'s floats
and `json`. Any Cabby program can use it to make or change a model:
Kiln's scripting. `tests/run_kiln_tests.sh` runs its tests.

*Version 1.58.0, Kiln, stages 3 and 4:* the editor, `apps/kiln/kiln.cby`
and `editor.hby`, mostly as Blender is: the middle mouse button (or Alt)
drags the view round, with Shift across, and the wheel zooms; a grid and
axes; a click chooses a part, Tab edits it; 1, 2, 3 choose corners, edges
or faces (Shift for more, A for all); G, R and S follow the mouse, X, Y or
Z keeping to an axis, Escape putting it back; E extrudes and pulls the
faces out along their way; F makes a face, M merges, X deletes; Shift-A
adds a shape, Shift-D copies a part, C colours it; Ctrl-S saves the
`.glb`, Ctrl-Z undoes. F5 runs the model's own script (`house.cby` for
`house.glb`) on it and reads it again: Kiln's scripting, in Cabby.
`tests/editor-test.cby` drives it all from a script.

*Version 1.59.0, Kiln, stages 5 and 6:* rigging and animation. The model
has bones (each from its head to its tail, hanging from another),
parts skinned to them (each corner moved by the two nearest, by weight),
poses (each bone turned round its head, a quaternion), and animations
(keys of bones' turns, turned between from one to the next). In the
editor: B for bones mode (Shift-A, E to extrude, G a tail, X), Ctrl-P to
skin a part, P for pose mode (R to turn a bone, Alt-R to rest it), and a
timeline (, and . a frame, I keys every bone, Space plays). Written to
`.glb` as its skin (joints, inverse bind matrices, weights) and
animations (a rotation channel for each bone), and read back; the world
library plays them (`play "action"`). `tests/rig-test.cby` and
`tests/pose-test.cby` check them.

*Version 1.59.1, Kiln in its own repository:* `apps/kiln` is now
[cabby-lang/Kiln](https://github.com/cabby-lang/Kiln), moved with its
history (`git subtree split`), with its own tests (`tests/run.sh`, as
`tests/run_kiln_tests.sh` was here) and its own CI, which builds the newest
Cabby and runs them on Linux and on a Mac. The world library's meshes,
lines and mouse, and `bytes`'s floats, which Kiln needed, stay in Cabby.
Before it, `tests/os/facts.cby` failed once on a Mac: a busy computer's
memory changes between reading what's used and what's available, so they
may now add up to a fiftieth more than the total, not only 4 KB.

*Version 1.60.0, panels over the world:* `add_panel X, Y, Width, Height,
Color` puts a box over the world, as `add_text` puts words: a toolbar, a
button, the box behind a hint. Its corners can be rounded (`set_round`),
its color see-through (`"#rrggbbaa"`), and it moves, changes size, hides
and goes as text does. Panels and texts are drawn into the same picture
over the world, in the order they were added, so a label added after its
button is in front of it. A text's `width` and `height` say how big it's
written, to fit a box round it. Moving, coloring or hiding one as it
already was no longer draws the picture again. `tests/world/panels.cby`
checks them, drawn by Cabby and by OpenGL. Kiln's toolbars (the modes,
the tools for each, a hint for each button) are made of them.

*Version 1.61.0, the Linux tools, part 1:* the first of the commands
used in a terminal every day, made again in Cabby, each a tutorial and a
chapter in a new Part XX of the manual: `cat` (149: files one after
another, or standard input; `-n`), `head` (150: the first lines, reading
no more than that; `-n 3`, `-3`), `tail` (151: the last lines, kept in a
ring; `-n +20`) and `wc` (152: lines, words, characters and bytes;
`-lwmc`; columns as GNU's). Each reads its options and names as the real
one does, says what went wrong on stderr in the real one's words, and
gives an exit status; and each was checked against GNU's, the same files
giving the same output, byte for byte. They work on the files in
`tutorials/tools`: a tutorial's `// files: FOLDER` line runs it in a
copy of that folder, and `// stdin: FILE` gives it that file as its
standard input (every tutorial's standard input is otherwise empty).

*Version 1.62.0, the Linux tools, part 2:* `grep` (tutorial 153): the
lines that match a pattern, in files, folders (`-r`) or standard input,
with `-i`, `-v`, `-n`, `-c`, `-l`, `-w`, `-o` and `-F`, and grep's three
exit statuses (0 found, 1 not, 2 something wrong) put together across
files. Its patterns are the patterns library's, read as `grep -E` reads
them, and it was checked against `grep -E` on the same files. A pattern
typed by whoever runs it shouldn't be a panic when it can't be used, so
the patterns library has `patterns.problem`: what's wrong with one, in
the words `make`'s panic would use, or `""`. It reads the pattern as
`make` does, but jumps back where the panic would be (and frees what was
read).

*Version 1.63.0, the Linux tools, part 3:* `ls` (tutorial 154: `-aAlh1rtS`;
`-l` lines as GNU's, with `total`; columns to a terminal, down then
across, laid out as GNU's are, the same at every width; a name a line
into a pipe) and `find` (155: `-name`, `-iname`, `-type`, `-maxdepth`,
`-mindepth`; folders gone down through by recursion, links not followed;
a shell's globs turned into patterns). Both were checked against GNU's on
the same folders. For `ls -l`, a `directory` now says what `ls` shows of
each thing in it: `mode` ("-rw-r--r--", setuid, setgid and sticky too),
`permissions`, `owner`, `group`, `links`, `is_link`, `link_target` and
`disk_size`, looking at a link itself, not what it points to; and the
ones that only look take "." and ".." as names. And the os library says
whether output goes to a terminal (`os.to_terminal`), and how wide it is
(`os.terminal_width`). The tools folder has a folder of notes in it now,
and a hidden file.

*Version 1.64.0, the Linux tools, part 4:* the tools that change things:
`cp` (tutorial 156: `-rnv`; never a file onto itself, compared by full
paths, or a folder into itself, which would never end), `mv` (157:
`-nv`; a new name, or place, for the same file) and `rm` (158: `-rdfv`;
a folder emptied from the inside out, by recursion; links removed, never
followed; `.`, `..` and `/` refused). Each says what can't be done in
GNU's words, does the rest, and gives the exit status; each was tried
against GNU's on the same files. `directory.remove` now removes a link
as itself, whatever it points to (a link to a folder was taken for the
folder, and a link to nothing for nothing there), and won't take "." or
"..".

*Version 1.65.0, the world library, for Kiln on Sway:* a window's
`width` and `height` gave the size it was made, not the size it was: in
Sway, which makes a window fill the screen, Kiln laid out its toolbars
for 800 by 600, and a click below or to the right of that was taken for
the toolbars'. They give its size now. The camera can be orthographic
(`set_orthographic Height`: no perspective, as a plan is drawn), drawn
the same by Cabby and by OpenGL, with `screen_x`, `screen_y` and
`shape_at_mouse` following it. Pictures go over the world as panels do
(`add_picture`, from a file; `add_picture_of`, from bytes held in the
program), drawn smoothly at any size, and tinted by a color. The number
pad's keys have names (`"keypad 7"`). And `bytes` reads and writes base64
(`bytes.from_base64`, `B.base64`), for pictures carried in a program as
text: Kiln's icons. `tests/world/ortho.cby` and `pictures.cby`, and a
case for base64, check them.

*Version 1.66.0, file dialogs in the world library:* a world's program
can ask where to save (`ask_save_file "untitled.glb", "3D models",
"glb"`) or which file to open (`ask_open_file`), with the desktop's own
dialog (SDL's, which on Linux goes through the desktop's portal: the GTK
file chooser, under Sway). As a world goes in frames, the program goes on
while it's open (`asking_file`), and in the frame after it's answered,
`file_answered` is true and `chosen_file` is the path (`""`: cancelled).
The answer can come on another thread, so it waits under a lock for the
window's loop. A script answers it with `pick PATH` or `cancel`;
`tests/world/dialogs.cby` does both. For Kiln: a model saved for the first
time asks where, not over `untitled.glb`.

*Version 1.67.0, see-through shapes:* a shape's color can be
see-through, as panels' are: `"#33669980"`, half. Both ways of drawing
the world draw the solid shapes first, then the see-through ones over
them, blended with what's there, and without hiding what's behind them
(OpenGL with its depth buffer left as it is; Cabby's own drawing the
same, a pixel at a time). Glass, water, a ghost; and Kiln's see-through
models, with a photo behind them to model from.
`tests/world/seethrough.cby` checks it, drawn both ways. And a world's
program can have what's typed, as it's typed (`on_text`, `typed`: SDL's
text input, so `"A"` with Shift, `"_"`, `"é"`, as the keyboard's layout
makes them), for Kiln's own file box, drawn in its window (a dialog
that's another program is a window of its own, which a tiling window
manager such as Sway tiles); a script types with `type TEXT`.

*Version 1.68.0, big meshes, quick:* `add_mesh` and `set_mesh` gave C a
mesh a point at a time, and a triangle at a time: a call for each, and,
interpreted, each call's working memory. For a model Kiln opened, of
thirty thousand corners, its edges drawn as one mesh of seven hundred
thousand triangles took gigabytes, and seconds, interpreted. Now the
points go to C in one call, and the triangles in another (each a list's
items, with `addresses.of_items`). And the world library's own meshes
grew one point at a time, made again each time (`realloc`, the memory
left between them too broken up to use again): now they grow by half
again. The same mesh: under 300 megabytes, and quick.

*Version 1.69.0, three for the language,* each from writing Kiln, where
the language was in the way:

- **`?:`**, C's: `C ? A : B` is `A` if `C` is true, else `B`, only the one
  chosen worked out; the loosest operator but assignment, grouped from
  the right (`N == 1 ? "one" : N == 2 ? "two" : "many"`). Both sides give
  one kind of value, two numbers made the same as `+` makes them. The side
  chosen is moved or copied as `=` would, but a `str` somewhere (a field,
  or a variable when the `?:` is only read) is copied, so `println Ready ?
  Name : "nobody"` doesn't move `Name`. Constant ones fold (`const int N =
  BIG ? 10 : 20`); the interpreter's bytecode works numbers' out itself,
  and compiled, LLVM's phi (or each side put where the value goes). It was
  "not in Cabby yet" since the start; five-line ifs choosing a string were
  all over Kiln.
- **Defaults for fields**: `int Legs = 4`, `str Name = "untitled"`,
  `point Where = {1, 2}`: a constant, as a global's value is. A value made
  without that field given (`animal A`, `animal{.Name = "cat"}`, `{}`, an
  array of them, a global) gets it; a struct or object inside, its own.
  Sema fills them in where the value's made (an initializer's missing
  fields), so neither back end changed. Kiln had to name a field
  `PosesChanged` for `false` to be its start.
- **`.copy`, made by Cabby**: a struct or object with no `copy` method of
  its own is copied a field at a time (a `str` copied, a list's or a
  lookup's elements, an object inside the same way: a new object), when
  every field can be: not one with a destructor (it says how), one others
  are made from (a value of it may be one of those), or a field that's a
  file or a handler; the error says which. Lists and lookups of such
  objects can be copied now too. Kiln wrote a `copy` for every object,
  each naming every field (one forgotten is a field lost on undo).

*Version 1.70.0, generics:* an object, a struct or a function written once
for any type, `<T>` (or `<K, V>`) after its name:
`object stack<T> { list T Items ... }`, used as `stack<int>`;
`T lesser<T> T A, T B { return A < B ? A : B }`, called as `lesser(3, 7)`.
Each set of types gets its own copy (as C++'s templates do, not as Java's
erased ones), checked as if written out for them, so an error inside says
where it is, with a note at the use it was made for. They're made by
reading the generic's text again with its names standing for the types:
the parser keeps each generic (where it's written, and its names), reads
it as written once (for what's wrong with it, its names as types for that
while), and makes every object's instance it reads a use of
(`stack<int>`, then the `node<int>` inside that, and so on); sema makes a
function's for each call, its types worked out from what's given
(`lesser(2.5, 9)` makes both doubles), named as Cabby writes types
(`lesser<double>`, `stack<pair<str, int>>`). Everything after sees
ordinary objects and functions, so neither back end changed. `.copy`
works on numbers too now (itself), so a generic can copy a `T` whatever it
is. Not yet: methods with types of their own, unions made for types, json
for a generic struct, and a generic object made only inside a generic
function (it needs a use outside too).

*Version 1.71.0, enums whose cases carry data* (Rust's enums, ML's and
Haskell's data types): `enum shape { circle double Radius \n box double
Width, double Height \n point }`. A value is one case, with its data,
made as `shape.circle{2}` (`shape.point` alone for a case carrying
nothing); `switch S { case circle C: ... }` goes to the case it is, `C` a
const borrow of the circle's data for its section. A switch on one handles
every case or has a default, checked before it runs: add a case, and each
switch that misses it says so. The parser makes it a struct (a hidden
" kind", then each case's struct, shape.circle, as a hidden field), so it
moves and copies as a struct does; sema makes a case's value a shape where
a shape is wanted, and a switch on it one on " kind", each case its
number, the name a borrow made first in its section (the last case, when
every one is handled, its default, so nothing gets past the switch as far
as returning goes). Not yet: made for types (`enum option<T>`), printed,
or compared.

*Version 1.72.0, a model solid where its meshes are.* Asked for with a
.glb of two boxes a couple of metres apart: brought in with `add_model`,
the hero couldn't walk between them, as a model was one box round all of
it. Now a model that doesn't fall is a box round each of its meshes (each
node with meshes, and each skin, their primitives' boxes together, at
rest, worked out once as the model's read), for what falls onto it or
runs into it, for `touches` and for the mouse; one that falls is still the
box round all of it, as a hero is better. The box round all of it is
looked at first, so a model far away costs no more than before.
tools/make-two-boxes.py makes the test's model.

*Version 1.73.0, enums carrying data made for types* (Rust's `Option`
and `Result`): `enum option<T> { some T Value \n none }`, used as
`option<int>`, a value made as `option<int>.some{3}` or
`option<int>.none`, and taken apart by `switch` as any enum carrying data
is. It's read as a generic object is: kept, and read again for each set of
types, as `option<int>` (and its cases' structs, `option<int>.some`), so
the switch, the checks that every case is handled and the copying all
work as they did. The parser knows an enum made for types from the start
(prescan), so `option<int>.none` is a case wherever it's written, even
above the enum. A generic function's instance needing an instance nothing
else uses (still not made, for now) says so once, and isn't checked
further, where before it could crash.

*Version 1.74.0, `Parts[I]` and `Parts[J]` told apart.* The last of what
writing Kiln asked of the language: `push Balls[I], Balls[J]`, two
elements lent at once, was refused, as an element at a position worked
out as it runs counted as all of them. Now a position that's a variable
of the function is its own part of the path the borrow checker keeps
("Balls[I]"), as a number was. Two such parts meet surely (the same
variable), surely not (two numbers, or a later position or field that
differs), or unless their positions differ: then the access is let
through, and its position is wrapped in a check (a builtin, `apart`, done
by the tree-walker and compiled to a call of `rt_check_apart`) that it
isn't the lent element's, a panic saying which two are the same if it is.
The lent element's variable is borrowed with it (read-only), so it can't
change while the element is lent and the check reads what it was. Reading
an element (`Parts[J].Size`) now reads only that part, as reading a field
did. At a position worked out otherwise (`Parts[I + 1]`) an element still
counts as all of them.

*Version 1.75.0, physics for an open world.* Asked for after the
language's goals were done: ramps and slopes a hero walks up, steps it
climbs, rays ("what's under my feet"), crates that tip over, and fluids.

* **Shapes solid where their triangles are.** What doesn't fall and isn't
  a plain box (a wedge, a cylinder, a cone, a box turned, a mesh shape, a
  model) is its own triangles, kept as they stand in the world in a tree
  of boxes (world_exact.h), made again only when it moves. What falls (a
  box or a ball) meets the deepest triangle a few times over, pushed out
  along its face, only from the front (so a box sliding over a seam
  between two isn't caught on its edge). A model's triangles at rest are
  kept as it's read. Rays, `touches` and the mouse use them too.
* **Slopes and steps.** On ground that slopes, a shape whose friction holds
  it (at least the slope's steepness) is pushed straight up, not along
  the slope's face, so it doesn't creep down; with less, or a ball, along
  the face, so it slides or rolls. `set_climb` lets a standing shape step
  up onto what it runs into, if it's no higher.
* **Tumbling** (world_tumble.h): a rigid body, a box or a ball, with a
  quaternion, a spin, a mass (its size times its density, 500 to begin
  with) and the inertia of a box. Its contacts: a ball's, as before;
  two boxes (or a box and one lined up with the world), the way
  they're least far into each other (the 15 separating axes, a face's
  preferred), and each one's corners in the other, as deep along it; the
  triangles' faces for a corner, and their corners in the box. Pushed
  apart at them ten times a step, two steps a frame, with friction (Erin
  Catto's sequential impulses); how far in it is put right by moving it,
  not by giving it speed, as the first try (giving speed) shot a crate
  tipping off a ledge four metres away. A box resting on another the
  same size, at first, fell through it: its corners were exactly on the
  other's edges, so inside neither; the separating axes fixed that, and a
  fall faster than a box's corner could stay inside. Asleep after half a
  second still. A hero meets one as it does what doesn't move, and
  pushes it.
* **Water and fluids** (world_fluid.h): water is a see-through box whose
  top moves in waves; what's in it is held up by the water it puts aside
  (a tumbling shape at 27 points, so it rights itself and rocks). A
  fluid is drops, position-based (Macklin and Müller, 2013): each step,
  its drops' neighbours found once (a hashed grid), then three times over
  each one's density pushed back to water's, then out of what's solid,
  and XSPH viscosity. A drop that moves more than half its size in a step
  is stopped where it first meets something (they went through 5 cm walls,
  and the ground, at first); `pour` skips a place a drop already is (the
  first tap made drops on top of each other, and they fountained).
  Drawn as small icosahedra, see-through, bigger than they are so they
  run together. Six thousand drops take about 17 milliseconds a frame.

*Version 1.76.0, more physics.* Asked for after trying 1.75.0: should
the hero be its model's shape, or stay a box? A box catches on edges and
can't be the model (the model's triangles move with its walk), so the
creator chooses a capsule instead.

* **A capsule hero** (`set_capsule`): a shape that falls can be a
  capsule, rounded at its ends, as wide as the radius given and as tall
  as its box. It meets what's around it as balls swept along its height,
  half a radius apart, so it slides along a wall's corner and rides up a
  kerb's edge where a box would stop.
* **Cylinders that roll.** A tumbling cylinder is its own rigid body,
  with a cylinder's inertia; its contacts are points around its two rims
  against what it meets, and what it meets's corners inside it. Rolling
  off a ramp, a barrel at first sank and stopped: a corner was pushed out
  through the wrong face of the ramp's triangles. Now the face it's least
  far behind is chosen, and only if a ray from the corner finds it.
* **Joints** (world_tumble.h): `pin` (two shapes held at a point),
  `hinge` (held at a point and turning only about an axis, with
  `set_motor` and `set_limits`, and `angle`), and `rope` (no further
  apart than its length). Solved with the contacts, ten times a step;
  what's joined doesn't collide with what it's joined to. A door, a
  lantern on a rope, a car driven by its wheels and a bridge of planks.
* **Cloth** (world_cloth.h): a grid of points 10 centimetres apart, held
  to their neighbours, their diagonals and the next but one; pinned to
  the world or to a shape (a cape to a hero), pushed by wind and kept
  out of what's solid the way drops of fluid are. Drawn as a mesh.
* **Shattering** (world_break.h): a shape with `set_breaks` breaks when
  something meets it faster than that, into pieces cut unevenly (the
  same way each time), which tumble, sent outward from where it was hit.
  What hit it goes on through. `shatter` breaks it now.
* `examples/physics.cby` has a capsule hero in a cape, a door, a flag in
  the wind, a window to throw a crate through and a barrel on a hill.

*Version 1.77.0, what playing it found.* Tried in the playground, the
physics had quirks:

* **A hero thrown in the air by crates.** The playground sets the hero's
  speed each frame. Pressed against a crate's tilted face, each frame's
  contact turned a little of its speed into speed upward, and that built
  up until it was thrown (3 metres, in a test running at a stack). Now a
  hero (a shape with `set_capsule` or `set_climb`) in the air isn't sent
  up by anything steeper than ground. And a crate rolling into a hero,
  deep, put it on top of the crate (the shortest way out was up): now,
  for anything higher than it can step, it's pushed aside.
* **Stepping back onto a box in the air.** Walking off a box and turning
  back, the capsule's round bottom met the box's edge and rode up it, as
  it rides up a kerb. In the air, now, an edge pushes it back, not up.
* **Fluids looked like balls in a box,** and a hero jumping in shot drops
  out every way: pushed out of the hero all at once, a drop was given
  all that speed. Drops are now 5 centimetres apart (8 to a litre), or
  what `set_drop_size` asks; and a drop gets faster by at most 5 metres a
  second each step.
* **Water's current** (`set_current`): what floats in it is dragged along,
  a hero in it carried as it wades, and its waves move with it. A drop
  that falls into water joins it, so a waterfall never fills a pond; and
  `pour` doesn't put a drop inside something solid (a crate floating by
  the edge had them shot out of it).
* `examples/physics.cby` has a stream above the pond, its current
  carrying crates over the edge, with a waterfall poured along it into
  the pond, which has a slower current of its own.

*Version 1.78.0, shards, capes and ramps.* More from playing it:

* **Ramps.** 1.77.0 broke them: a hero couldn't walk up the playground's
  ramp, and one landing on it was pushed off its side. Its new rule (a
  hero met by something higher than it steps is pushed aside, not lifted
  on top) took the ramp's top, a metre and a half up, as how high it
  was where the hero met it. It's for a crate rolling into a hero, so
  now it's only for shapes that tumble. A test walks up the ramp.
* **Shards.** Glass broke in squares. Now a shape breaks into shards to
  begin with: its box, as a convex solid (its faces, each a polygon), cut
  in two by a flat cut again and again, the biggest piece first, near its
  middle, across its longest way mostly; a pane's first three cuts go
  through all of it and through where it was hit, so it cracks out from
  there. Where it's hit changes the pattern. Each shard is drawn as it is
  (a mesh, its faces fanned into triangles) and tumbles as the box round
  it. `set_shards false` gives the blocks of before.
* **Capes.** A cape caught on a post stayed caught (each point is
  stopped where its way from the last frame first meets something), so
  its hero stretched it out behind (thirteen metres, in a test). Now each
  point is tethered to the pins, no further from each than it is across
  the cloth (and 8% more), and pulled back to that, free of what caught
  it.

*Version 1.79.0, ripples, melting and many crates.* Asked for after
playing 1.78.0:

* **Water flickered.** Its sides were where the pond's walls are, and the
  two were drawn by turns, frame to frame. Its sides and bottom are drawn
  a centimetre in now.
* **Ripples.** Water's top is a grid of points 25 centimetres apart, each
  with a height and a speed, pulled toward those beside it (the wave
  equation), slowly calmed, its sides walls that rings come back off.
  What falls in pushes it down where it lands, as fast as it was going;
  what moves through it leaves a wake; a drop falling in splashes it. Its
  level is kept as it was (the first try sank the whole pond: what each
  push took was never put back). What floats rides the ripples, and
  `top_at` says how high the top is anywhere.
* **A shine** (`set_shine`): the sun's highlight, where a face turned
  between the sun and the camera catches it (Blinn's), in the shaders and
  in the drawing done without a graphics card alike. Water's is 0.8, so
  ripples glint.
* **Melting** (`set_melts`, `melt`): touched by something that falls or
  tumbles, a shape is gone, and as much fluid as it was is in its place,
  its color, its drops filling its ball, cylinder or box. **Soaking**
  (`set_soaks`): a drop touching such a shape is gone now and then, the
  rate times a second; the ground drinks a melted ball of ice.
* **Many crates.** Throwing crates in the playground slowed it down: each
  body was tried against every other, each step (and the deepest point
  of each pair found among all the contacts). Now bodies are tried only
  where their boxes overlap, found by sorting them left to right; a
  pair's deepest point among its own contacts; what's asleep neither
  meets what doesn't move nor another asleep, and isn't written back; and
  each body's inertia, the world's way, is worked out once a step. Four
  hundred crates went from 21 milliseconds a frame to 6, two hundred
  settled from 6 to under 1. The playground clears thrown crates past
  the fortieth, oldest first, and has a ball of ice to touch.

*Version 1.80.0, water that looks and clings like water.* Asked for
after 1.79.0: a ball melting slowed everything down, the fluid still
looked like balls, and could drops stick to each other, and to a finger
poked in, as water does?

* **Melting quickly.** A big ball melted into 20000 drops five
  centimetres apart: 58 milliseconds a frame. Now a big shape melts in
  bigger drops, about fifteen hundred at most: 7.
* **One smooth surface.** Each drop is a ball of "density", fading out to
  twice its size; they're summed on a grid round the fluid (a little
  under a drop apart), and its surface is where the sum is 0.6, found in
  each cube of the grid cut in six tetrahedra along its long diagonal
  (marching tetrahedra: no table of 256 cases), each point where it
  crosses an edge made once and shared, its normal the way the sum falls
  away there. A drop with fewer than two near it is a bead of its own.
  The first try, on a hashed grid, took 14 milliseconds a frame for 2600
  drops; a plain grid round them, each point shared, and beads for spray
  (so the grid could be coarser) brought it to 2. `set_smooth false`
  draws a ball each, as before.
* **Clinging** (`set_stickiness`, 0.3 to begin with). Drops are drawn
  toward those a little way off and pushed from those very near
  (Akinci, Akinci and Teschner's cohesion, its strength first ten times
  too much: the water jumped out of the glass), so they gather into
  beads and hold together. A drop within half its size of something
  solid is drawn onto it and held from sliding along it, moving as it
  moves: a finger dipped in water and lifted out has a drop hanging from
  it (ten drops' worth; none, with no stickiness).
* **Through the floor.** With clinging, drops were found below the
  ground: a hero standing in the glass pushed a drop under it down into
  the floor, the floor having had its turn already. Now a drop meets what
  moves first, and what doesn't last.
* In the playground, the tap pours a stream (faster, so each pour has
  room), its glass holds fifteen hundred drops, and the waterfall's drops
  are eight centimetres, so it comes off the edge as a sheet.

*Version 1.81.0, C libraries.* Cabman, the window manager, became
Cabpatch (the name check found a Dutch taxi meter company called Cabman),
and is to be written in Cabby down to wlroots itself, with no C of its
own: so Cabby's low end grew to meet a C library that size.

* **`extern library "z"`**: a C library of the system's. The interpreter
  loads it (`dlopen`, `lib<name>.so`, or, without its "-dev" files, the
  versioned `lib<name>.so.<N>`); a compiled program is linked with it
  (`-l<name>`, or `-l:lib<name>.so.<N>`).
* **Callbacks as values.** A callback was only a parameter of an
  `extern`; C libraries keep the function they're to call (Wayland's
  `wl_listener.notify`), so now a callback is plain data: a struct's
  field, a variable, a parameter, a function's name given wherever its
  shape is wanted, and cast to an `address` and back. In the interpreter
  a callback field read back from C's memory had been lost (decode had no
  case for it): C called address 0.
* **C's layout.** Cabby's structs were already laid out as C lays them
  out (checked: nested structs, arrays, mixed sizes, the same offsets and
  size as clang's). New: `offsetof(T, A.B)`; and, in the interpreter,
  `addresses.of S[0].Field` on C's memory is where the field is (it had
  given the address of a copy); and a cast from one kind of address to
  another keeps the byte (it had kept the count of steps, now of a bigger
  kind): together, C's `container_of`, from a listener back to the struct
  it's in.
* **`addresses.text A`**: C's text, copied into a `str`.
* **`cabby bind`**: clang reads a library's headers (`-ast-dump=json`)
  and Cabby's declarations are written from them: each struct and union
  (one with no name, inside another, named for where it is), C's
  function pointers as callbacks, enums' names as constants, functions as
  externs (`const char *` parameters as `str`), and what they need from
  other headers. Clang writes a file name only when it changes, so the
  declarations are followed in order to know where each is. `--check`
  writes a C file of `_Static_assert`s, one for each place and size:
  for a test header (anonymous structs, a union, bitfields, a typedef of
  a struct with no tag, which clang 18 writes "struct point_t", not
  "unnamed", the first check caught) and for all of SDL3's headers (118
  structs and unions, 1192 functions), clang agrees with every one.
* Tested against the real libwayland-server: a display, a listener in a
  struct of ours, found from it again when the display is destroyed, and a
  timer on its event loop, interpreted and compiled (tests/run_c_tests.sh).

*Version 1.82.0, panels.* For cabbar, a bar for Cabpatch written in
Cabby: gui windows that are bars and popups, drawn with what a designer
draws in.

* **Panels.** `set_panel "top left right"` makes a window a bar along
  the top of the screen; `set_layer`, `set_margins`, `set_room` (the room
  it keeps, which windows stay out of), `set_keyboard` and `set_screen`
  make it a launcher, a popup under a bar, a dock, a wallpaper.
  `gui.screens` names the screens as Wayland does (`"HDMI-A-1"`). On
  Wayland it's a layer surface: SDL makes the window's surface with no
  role of its own (its "custom role" window), and gui makes it one.
  Wayland's library is loaded when a panel is first wanted (SDL has it
  loaded already) and the protocol's two interfaces are written out in
  C as wayland-scanner would write them, so gui still builds and runs
  without Wayland; there (X11, a Mac, a test) a panel is a window without
  a frame at its edges, as it is in gtk.
* **`show` and `hide`.** `run` shows a window and waits; `show` shows it
  and carries on, the running window's loop handling both; `hide` takes
  it away, built once and shown again as it was. A window's SDL window
  is now made in one place for `run` and `show`, and taken down in one
  place for `hide` and the end. Timers of a hidden window wait, and start
  again from when it's shown.
* **The canvas.** Added at `0, 0`, it fills the room it's given and
  grows with the window. `round_rectangle` and `fill_round_rectangle`;
  `text_width`, to center or right-align text; `fill_with` puts its
  color in place of what's there, so `"transparent"` clears it; and
  `path` and `fill_path` draw SVG path data (every command, arcs
  included, from the SVG standard's own way of finding an arc's center),
  outlined with round ends and corners: an icon as a designer drew it,
  drawn by gui and by gtk alike.
* Tested offscreen (a bar's canvas filling it, the island's and the
  icon's pixels, a popup shown, hidden and shown again, built once), and
  on a real compositor: Sway, headless, in CI, where the bar is a layer
  surface the screen's width, Sway's workspace starts below its room,
  and gets it back when the bar is gone (tests/run_panel_tests.sh).

*Version 1.83.0, for CabRider.* CabRider, a file browser in Cabby for
Cabpatch, is drawn as cards with the wallpaper between them, in the
look cabbar has: so an ordinary window could be seen through, and a
canvas learned what a file browser needs.

* **See-through windows.** A window whose background is set
  `"transparent"` (or any color with its opacity) before it's shown is
  made one the compositor shows through (`SDL_WINDOW_TRANSPARENT`), and
  its background is cleared to it, as a panel's was already.
* **Pictures in a box.** `image_fitted` draws a picture as big as fits,
  in the box's middle, its shape kept: a preview. `gui.is_picture` asks
  first, by stb_image's look at a file's first bytes, since drawing a
  file that isn't one is a panic.
* **The mouse.** A canvas's `clicks` is 2 for a double click; `on_wheel`
  and `wheel_steps` give it the wheel; and `on_mouse_move` is called once
  more when the mouse leaves it, `mouse_x` and `mouse_y` -1, so what's lit
  under the mouse goes out. Test scripts gained `double` and `wheel`.
* **Focus.** `has_focus` and `on_focus`: whether the window has the
  keyboard, and a handler for when that changes, to mark the card that
  has it.
* **Keys held with a click.** `gui.ctrl_held` and `gui.shift_held`, so a
  click can add to what's chosen, or choose a run of things.
* **A seam mended.** A filled round rectangle whose edges fell between
  pixels (a button as wide as its words) showed a dark line where its
  strips met, each rounded on its own; it's drawn on whole pixels now.

*Version 1.84.0, for cabbar's popups.* cabbar's notifications stack up
at the top right of the screen, a card each, and the stack grows and
shrinks as they come and go; and its control centre has sliders.

* **A panel's size, while it shows.** `set_size` on a panel that's
  showing asks the compositor for the new size (and, for a bar keeping
  room, that much room), and the window follows when it answers. Before,
  it waited until the panel was next shown.
* **Dragging.** `gui.mouse_held` says whether the mouse's button is held,
  so `on_mouse_move` can drag a slider; test scripts gained
  `drag N X Y`.
* **Thin lines that show.** A line a pixel wide (an icon's, drawn small)
  is drawn as SDL draws one, a pixel each step, whichever way it slants:
  as two triangles, a slanted one could fall between pixels' middles and
  not show at all (a 14-pixel ✕).
* Tested on Sway, headless, in CI: a bar made taller while it shows, and
  the workspace moved down below it.

*Version 1.85.0, for cabbar's launcher.* Most of an icon theme's icons
(Papirus's, and many a program's own) are SVG files, which Cabby couldn't
read: the launcher showed a letter for them.

* **SVG pictures.** nanosvg, built in as stb_image is, reads them:
  `images.load`, a canvas's `image` and `image_fitted`, `gui.image` and
  `gui.is_picture` take an SVG as they take a PNG. Each library keeps its
  own copy, under names of its own, so a program using two doesn't clash.
* **Pictures fitted as they're read.** `images.load_fitted Path, Width,
  Height` draws an SVG at that size, so a 16-pixel icon shown at 32 is
  sharp, and scales anything else to it; a file that can't be read gives
  an empty picture, not a panic, as an icon theme can have a broken one.
* **A photo scaled sooner.** `scaled` made a float copy of every pixel
  first (a 6000 by 4000 photo: 384 MB), and went down the picture a
  column at a time; it takes a row at a time now, both ways, in half the
  time (cabbar's wallpaper, made the screen's size as it starts).
* **A crash in panels mended.** What the compositor says of a layer
  surface (its size, that it's closed) was written straight into the
  window's item, and the list of items moves when it grows: a panel first
  shown after another (cabbar's launcher, its control centre) moved them,
  and the next word from the compositor went into freed memory. The
  program crashed later, wherever it happened to be: "free(): invalid
  pointer", "stack overflow (or invalid memory access)", or in Mesa as a
  panel was hidden. It's written apart now, where it stays put, and read
  from there. Seen in cabbar's CI, under gdb: its launcher, then its
  session's choices.
* **Keys kept as a panel's hidden.** Hiding a panel threw away every event
  waiting, other windows' too (keys being typed, a panel just shown that
  was to be drawn); with a window's loop running to look at them, they're
  kept.
* **The Wi-Fi's name, at once.** `networks.wifi_name` asked nmcli for its
  list of networks, and nmcli looked for them again if its list was more
  than half a minute old: seconds, and a bar waiting. It takes the list as
  it is now (`--rescan no`).

*Version 1.85.1, for cabbar's launcher.* After Escape closed the
launcher, it and the session's choices stayed only while Super was held.

* **A key repeated that wasn't pressed here.** On Wayland, SDL repeats a
  held key itself, and stops when it's let go. Escape closed the launcher
  as it went down, so its release went to the window behind, and SDL never
  heard of it: it went on repeating Escape into the next panel shown, and
  the panel closed as soon as Super (held from Super+d, making it
  Super+Escape) was let go. A window now passes over a repeated key it
  didn't see pressed.

*Version 1.86.0, for Cabemu.* Cabemu, a terminal emulator in Cabby, runs
a shell, and draws what it prints.

* **A process in a terminal of its own.** `in_terminal Columns, Rows`,
  before `start`, runs it in a pseudo-terminal, as a terminal emulator
  runs a shell: it shows its prompt, `ls` its colors, `vim` takes the
  screen. What it prints comes as it is, escape codes and all
  (`on_output` and `printed`, or `read_output`), never a character cut in
  two; `write` types into it; `resize` tells it the window's new size.
  Dropped, its terminal is closed, and the shell hung up on.
* **What's typed, as text.** A window's `on_text` is given what the
  person meant to type (`"A"` with Shift, `"é"` and `"{"` as their
  layout makes them, an input method's words), when nothing that takes
  text has the keys; keys that type a character then come there only, and
  the rest (Enter, Ctrl+C, the arrows) to `on_key`.
* **The clipboard.** `gui.clipboard` and `gui.set_clipboard`.
* **Clipping.** A canvas's `clip X, Y, Width, Height` draws only inside
  that rectangle until `unclip`: rows scrolled past a card's edge.

*Version 1.86.1, for cabbar's launcher.* Super+d after starting CabRider
from the launcher started more CabRiders; the session's choices flashed
and went.

* **Keys held, forgotten when a panel's hidden.** 1.85.1 passed over a
  key repeated into a window that never saw it pressed; but the launcher
  had seen Enter pressed (it started CabRider, and hid as it went down),
  and SDL went on repeating it, the release having gone to CabRider. Shown
  again, the launcher took the repeats as Enter, and started it again. A
  window hidden or shown again now forgets the keys held in it.
* **Asked to end, it ends.** SDL makes SIGTERM (`kill`), Ctrl+C in the
  terminal a program was started from, and the window system going away
  (the compositor ending, at logging out) into a quit event, which gui
  passed over: a program went on running with no windows to show, and
  `kill` couldn't stop it. Each time Cabpatch ended, its bars, wallpaper
  and their status readers (nmcli and wpctl, every few seconds) were left
  running, and the computer slowed. Now every window closes, the running
  one returns, and the program ends as it would.

*Version 1.86.2.* On an Arch computer, Cabpatch's programs wouldn't build:
the linker said every gui and processes function was missing.

* **A library's native code missing, said.** Building a program (`-c`),
  a library with C of its own (gui, processes, world...) whose
  `libcabby<name>.a` wasn't beside its header was passed over, and the
  linker listed each of its functions as missing. Now it's an error that
  names the file, and says to build and install Cabby again; if more than
  one cabby is installed, `which -a cabby` says which runs first.
* **The panel test waits.** A bar made taller is checked once Sway says
  so (up to three seconds), not at a set time: a slower computer's Sway
  hadn't yet.

*Version 1.86.3.* cabbar's launcher showed its programs' icons the first
time, and not after.

* **Pictures, in a window shown again.** A canvas's pictures are made
  into textures for its window's renderer, once, and kept. A window
  hidden loses its renderer, and its textures with it, but they were
  still kept as its; shown again, its new renderer was often made at the
  same address, so they were found, and drawn from textures that had
  gone: nothing. Now a window hidden forgets its pictures' textures, and
  they're made again when it's shown.

*Version 1.86.4.* For finding out why cabbar's launcher still showed its
icons only the first time on one computer:

* **`CABBY_DEBUG=pictures`.** A program run with it says on stderr what's
  done with its pictures: each window opened, with its renderer (and
  which: opengl, opengles2...), and hidden, with how many of its
  pictures' textures were forgotten; each picture's texture made, with
  its size, its window and its renderer; and any picture that couldn't
  be made into a texture, or drawn, with SDL's reason. (`CABBY_DEBUG=all`
  too.)

*Version 1.87.0.* For Orca, the screen reader, on Cabpatch: it's told
of keys by the compositor, over D-Bus (`org.freedesktop.a11y.Manager`),
and Cabpatch had no way to tell it.

* **`dbus.signal_to Destination, Path, Interface, Name`**: a signal for
  one program only, by its unique name. A key the screen reader's told of
  goes to it and no one else, however many listen.
* **`M.add_short`, `M.add_ushort`**: 16-bit values (`n`, `q`), as a
  key's code is in the screen reader's signal.
* **`events.fds`, `events.step_now`, `events.next_ms`**: for a program
  whose loop isn't Cabby's (a Wayland compositor's), the files Cabby's
  loop waits on (a D-Bus connection), to wait on in its own, and what's
  ready, handled without waiting.
* **A struct of a struct JSON can't hold** isn't given json.from and
  fill either (as wlroots' wl_signal, of a wl_list of addresses). Before,
  `use json` (or `use dbus`, which brings it) in a program with such a
  struct was an error: "unknown function 'json.from_struct_wl_list'".

*Version 1.88.0.* A canvas, to a screen reader, was a drawing and nothing
more: cabbar's bar, launcher, control centre and notifications, all drawn,
said nothing. Now a canvas can say what's on it as it's drawn.

* **`C.part Role, Name, X, Y, W, H`**: a part of what's drawn, a
  button, a toggle or switch, a list's item, a tab, a slider, a label, a
  heading..., with where it is on the canvas. `part_detail` is what's
  said after its name, `part_checked`, `part_selected` and `part_value`
  what it is now, and `focus_part` which has the keys, as the program's
  own keys move them (Up and Down through a launcher's list): the reader
  says it as it moves, and what it says when it changes. The reader can
  press one: it's clicked in its middle, as the mouse would.
* **A screen reader started after the program** (Orca after a desktop's
  bar) finds it when a window's next shown: it's looked for again, at
  most every five seconds.
* What's changed is drawn before a reader's question is answered, so a
  canvas's parts are as they are now.

*Version 1.88.1.* A key that closed a panel (Escape or Enter in cabbar's
launcher or session menu) went on being down as far as SDL knew: the panel
was gone when it was let go. Shown again, the panel took the key, pressed
again, as only that key repeating, and passed it over: it needed pressing
twice. Now a key "repeated" long after it was last heard of (more than a
second: longer than keys wait to repeat) is a key pressed. A key really
repeating comes quickly, one after another, and is still passed over if
it wasn't pressed in the panel.

*Version 1.88.2.* With a screen reader on, CabRider and Cabemu took
seconds to come. A reader asks a program hundreds of things as it starts,
and before each answer the program drew what had changed (so a canvas's
parts are as they are now), waiting for the screen each time; a window
always changing, as one with a blinking cursor, was drawn hundreds of
times. Now it's drawn before a question at most every tenth of a second.

* **`set_keyboard` on a panel already made** changes who has the keys,
  from when it's next shown: cabbar's control centre takes the keys when
  it opens once a screen reader's on, though accessibility was turned on
  after cabbar started.

*Version 1.88.3.* Once Cabpatch had XWayland, cabbar's bar and background
came as two windows, tiled. SDL 3 chooses X11 (XWayland) over Wayland when
the compositor hasn't wp_fifo_v1 (the timing games want), and as X
windows they couldn't be panels. A program's windows are now Wayland's
wherever there's Wayland (`SDL_VIDEO_DRIVER` still chooses, if it's set);
games (`use game`) are left to SDL's choice.

*Version 1.88.4.* With Orca on, the arrows in cabbar's control centre
moved about the window beneath it. A window was said to be active (to a
screen reader) only when it changed from the last one active: shown
again, the control centre was the same one, and wasn't said to be again.
Orca, still in the window beneath, took the arrows as its own (they're
its keys for moving about a page) and Cabpatch gave them to it. Now a
window that loses the keys, or is hidden, is said to be inactive, and
active again when it has them.

*Version 1.88.5.* `CABBY_DEBUG=keys` says on stderr each key as it comes
(which window SDL says it's for, and which of the program's that is),
where it goes (a shortcut, Tab to the next item, the window's `on_key`,
the item with the keys, or passed over, and why), and each window's
gaining and losing the keys: to find why keys go missing, as in cabbar's
control centre with a screen reader on.

*Version 1.88.6.* In cabbar's control centre, with Orca on, the arrows
moved from part to part, but Orca said only the keys pressed. Tried with
the real Orca (tests/orca/run.sh: Orca on an Xvfb screen and a bus of
its own, what it would say taken from its debug file), it said each
part, but a second and a half after it had the focus: by then the next
key had been pressed, and Orca says a key as it's pressed. Orca asks a
program dozens of things for each part it says, one after another, and
a window's program answered each only once its wait for the window
system had ended (10 ms) and its windows were drawn. Now the wait is on
the program's own files, a screen reader's bus among them, and ends as
soon as one has something: each part is said 0.02 s after it has the
focus.

*Version 1.89.0.* For Cabview, a photo viewer: a picture in memory (an
`images.picture`) drawn at any size, by the screen's own hardware, not by
a scaled copy made first. `C.picture_scaled X, Y, W, H, Picture` draws
it W by H (a photo of millions of pixels fitted to a window, at once);
`C.picture_part FromX, FromY, FromW, FromH, X, Y, W, H, Picture` draws a
part of it (a photo zoomed in: only what shows of it). With `use gtk`,
cairo does the same. And `set_margin` on a window: the room round what's in
it (12 unless it's set); 0, and a canvas goes to its edges. `gui.now_ms`:
the time, the script's clock under a test script.

*Version 1.89.1.* Cabview was slow from one photo to the next, where
fastview (C, SDL_image) went by like a film. A JPEG is now read by
libjpeg-turbo's TurboJPEG when the computer has it, found when it's first
needed (as zlib is for archives), else by stb_image as before: and it reads
a photo smaller as it reads it, at a half, a quarter or an eighth.
`images.load_near Path, W, H` reads a picture as big as fits or a little
bigger, as quickly as it can be (a 24-megapixel photo the size of a screen
in a fifth of the time), for one drawn scaled anyway; `load_fitted` reads
that way too. A big picture made smaller is halved first, in whole
numbers, before the finer scaling; a quarter turn is made in tiles, and a
mirror a row at a time. `images.file_width` and `file_height` give a
picture file's size from its first bytes. And a gui program on Linux says
its own name as its app id, outright, so a window manager's rules match it.

Cabview's readers found a bug in threads: a worker started again from its
own `on_message` handler, its last run done but its end not yet handed on,
lost every message after. What was left of the pipe's read was the last
run's, its end among it, and handing that on stopped the new run's pipe
being watched. Each start is counted now, and a read from before one is
left there.

*Version 1.89.2.* Cabview's tools are gone through with Tab, its ring
drawn on its canvas: in a test script's `key tab`, given straight to its
`on_key`, they were; on a real screen, gui kept Tab to move between the
window's things, and with only a canvas there that did nothing. A window
with an `on_key` and nothing to move between (a canvas alone, or nothing)
now has Tab and Shift+Tab itself.

*Version 1.90.0.* For CabRider: its menu, and dragging and dropping. A
canvas took only the left button; now `on_right_click` is called for the
right one (`mouse_x` and `mouse_y` where), `on_release` when the button
pressed on it is let go, wherever the mouse is (the end of a drag), and
`on_drop` when files are dropped on it from another program (`dropped`:
their paths), with `on_drag_over` as they're dragged over it (and -1, -1
as they leave). SDL gathers a drop's files one at a time and says when
it's done; they're handed on together. Test scripts have `right`,
`release` and `drop`. Dragging out to another program isn't there: SDL
can take a drop, not start one.

*Version 1.91.0.* Dragging out of a window, into another program: CabRider's
files into Firefox, Cabemu or another file browser. SDL takes a drop but
can't start a drag, so gui starts it, on Wayland, on SDL's own connection:
its own seat and pointer there (the compositor tells every pointer a
program has of a press, so ours hears the serial SDL's does, which a drag
must be begun with), a data source offering the files (text/uri-list alone:
with plain text offered too, SDL 3.4 took the text for the list, and
found no files), copied or moved as the program they're dropped on
says, and a little card with how many as the icon dragged, drawn into
shared memory. `C.drag_out Paths`, from on_mouse_move with the button
held; `on_dragged_out` and `dragged_as` when it's over. And a canvas pressed
and dragged is told where the mouse is when it's outside the canvas too
(out past the window's edge: where a drag out begins). Tried with Sway, a
virtual mouse, and two windows: the files arrived, a space in a name
and all.

*Version 1.92.0.* Two for cabbar: its workspace carousel, a picture of each
workspace, and its on-screen keyboard. `gui.snapshot(Screen, Width)` is
what's on a screen now, as a picture: wlr-screencopy, asked for a frame of
the screen, handed a buffer in shared memory, and the screen copied into it
at the compositor's next frame; it's made small as it's read (each pixel
the average of those it covers), so a picture of a big screen costs a few
milliseconds. `gui.type_key(Key)` types into whatever window has the
keyboard: a virtual keyboard (zwp_virtual_keyboard_v1) for the seat, its
keymap made by libxkbcommon (which SDL has loaded already), then keys sent
by their evdev numbers, with Shift added for a character that needs it
("!", "A") and Ctrl, Alt or Super in front where they're named. Both
written out as wayland-scanner would write them, as the layer shell is, so
gui needs no Wayland headers to build. Tried on Sway: a screen read back
with its colors the right way round, and keys typed from a panel that never
takes the keyboard into the window that has it.

And quicker, measured on Sway with software drawing (a slow computer's
worst case): a window was drawn again after every timer's handler and every
move of the mouse, whether anything had changed or not, so CabRider (a timer
every 40 milliseconds) drew itself 25 times a second doing nothing, at 140%
of a processor; now only what asks (`redraw`) is drawn, and it's 0.1%. A
window whose program watches files or processes looked at them every 10
milliseconds, a hundred wakes a second; on Wayland it now waits on the
window's connection too, and wakes for what's due (Cabemu: 4 a second).
What a program's processes print is read on before a frame's drawn (for up
to 8 milliseconds): Cabemu showing `seq 1 20000` took a second, now a
tenth. fc-match's answers are kept (~/.cache/cabby/fonts) while
fontconfig's settings are unchanged, so a program starting doesn't start it
for each font; and the sound's level and whether it's muted are read with
one wpctl, not two.

*Version 1.93.0.* The look. gui had a light look and a dark one of its
own; now its colors, and how round, how far apart and whether its parts
are cards, are a look, with names: gui's own to start with, then what a
look file says (`~/.config/cabby/look`, "accent #89b4fa", a line each),
then what the program says (`gui.set_look`), which the file doesn't change
back. A desktop writes the file for every Cabby program on it: Cabpatch's
Cabby style one look, its minimal style another, so a program, and the
buttons and boxes gui draws in it, look as the desktop does, and as gui's
own anywhere else. A color can be one of the look's wherever a color's
taken, `"@accent"`, `"@card/40"`, so a canvas drawn with them changes with
it; the file's looked at again (a stat, every two seconds at most, while
the program's doing something anyway), and the windows drawn again when
it's changed. For cabbar, CabRider, Cabemu, Cabview and Cabsettings, which
each had a copy of one look: now they share it, and look minimal in
Cabpatch's minimal style.

And choosing a file on Linux is gui's own: ask_open_file and ask_save_file
drew nothing of gui's, but asked the desktop's portal (a program of its
own, which took seconds on a slow computer); now a sheet's drawn over the
window, in the look, laid out as CabRider is (places, then the folder's
files, folders first), and chosen with the mouse or the keys: typing finds,
a path typed goes there, Backspace goes up, saving over a file asks first.

*Version 1.94.0.* A lock screen of Cabby's own. A panel on a new layer,
`"lock"`, locks the session as swaylock does: the compositor's
ext-session-lock, written out in gui as the layer shell is, so the first
lock panel shown asks to lock and each is then the lock screen on its
screen, over everything, with the keys. `gui.unlock` lets it go. A lock
screen that can't lock is never shown as a window instead, which would
look locked and not be. Whether what's typed is the user's own password
is PAM's question, as logging in asks it (`secrets.login_password_right`,
and `begin_login_check` to ask without waiting, as a wrong one can take
seconds): checked in a process of its own, the password written nowhere.
cabbar's cablock is made of the two.

And the mouse library knows Cabpatch: `mouse.can_change` was `false`
there, as nothing said how to change its settings; now `cabpatch msg
mouse` does, for the speed, natural scrolling, tapping, the buttons and
the cursor's theme and size. `dbus.try_system` is the system bus without
a panic when there's none, for Cabpatch's locking before the computer
sleeps (logind's PrepareForSleep, and a wait held till it's locked).

*Version 1.95.0.* A call to a program's D-Bus object was answered as its
handler returned (with nothing, if it said nothing). An answer that waits
on the person (polkit's BeginAuthentication: a password typed) can now be
kept: `Bus.answer_later` gives the call a number, and `reply_later` or
`fail_later` answers it from another handler, a button's or a timer's.
cabbar's polkit agent is made with it.

*Version 1.96.0.* SDL's own choice is a game's: the screen kept on while a
window's open, which on Wayland is an idle inhibitor for every window. So
a bar, open for as long as you're logged in, kept Cabpatch's idling (and
swayidle under Sway) from ever locking the screen or turning it off. Now
a window lets the screen idle, and `gui.keep_screen_on true` keeps it on
while a film plays, or a game's played with a gamepad, which the
compositor doesn't see.

*Version 1.97.0.* `keyboard.can_change` was `false` under Cabpatch, as
the mouse's had been: now `cabpatch msg keyboard?` says the layouts, the
one typed with, and how a held key repeats, and `cabpatch msg keyboard`
and `repeat` change them; `keyboard.next_layout` types with the next, as
Ctrl+Space would. For cabbar's on-screen keyboard in Greek, Latin, German
or Old English (Cabpatch's own keyboards among them), `gui.layout_keys`
reads a layout's keys from its keymap (what each types alone, with Shift
and with AltGr, a dead key as its mark), and `gui.type_key_in` types one
by where it is (`"code:16"`, `"altgr+code:30"`) with that layout's keymap,
so its dead keys work as they do on the keyboard.

*Version 1.98.0.* Cameras, by Video4Linux: `camera.cameras` lists them
(each one's name, where it is and the sizes its pictures come at), a
camera's settings (brightness, contrast, exposure, focus, as it names
them) are read and changed, `camera.take_picture` takes one, and
`camera.stream` gives one after another, YUYV or MJPEG (read by
libjpeg-turbo: `images` reads a JPEG from memory now, for it), for a live
view. The camera chosen to use, and settings kept for each by name (a
camera forgets them when it's unplugged), are Cabby's own, for
Cabsettings' Camera page; `camera.apply_kept` sets them again.
`CABBY_CAMERA_TEST=1` adds a pretend camera, coloured bars that move.

*Version 1.99.0.* Printing a file asked as a file to open is: gui's own
dialog, drawn over the window, `ask_print Path, printed`. The printers
(CUPS's), copies, all the pages or some, both sides, black and white and
sideways; Print sends it to `lp` and calls `printed`, with `print_job` the
job's name, for the printing library's `done` and `cancel`. A program
needn't start another to print.

`use settings` keeps a program's own settings where Cabsettings can show
and change them too, so they're learned once: `~/.config/PROGRAM/settings`,
a line each, read with `settings.get`, `number` and `yes` and kept with
`settings.set`. A program installs a description of them
(`share/cabby/settings/PROGRAM.settings`: each setting's kind, what it is
till it's set, and its words), which `settings.programs` reads for
Cabsettings' Programs page. And Cabby's own icon theme
(`settings.icon_theme`), for cabbar, CabRider and any program showing
programs' icons, chosen once for them all.

*Version 1.99.1.* Under Cabpatch's minimal style, a Cabby program's window
never came: told to draw its own title, SDL's libdecor (its GTK plugin,
as Debian 13 has it) never showed it, the program running with nothing
on the screen. Under Cabpatch (`$XDG_CURRENT_DESKTOP`), gui's windows are
without libdecor now: a Cabby program draws its own look, and has no
title of libdecor's, as tiled windows don't need one. Elsewhere, GNOME's
say, libdecor's title stays.

A process in a terminal of its own can be read without waiting, too:
`read_output_now` gives what it's printed since, or `""` if nothing's
come yet, for a program with a loop of its own reading several at once
(cabmux's panes, each a shell).

*Version 1.100.0.* What a browser stands on. **`use web`**: a web page in
a gtk window, as one more widget, drawn by WebKitGTK (the engine GNOME
Web is built on): going places, back and forward, finding words, zoom,
the site's icon, and handlers for what changes, what's loaded, and links
that want a new tab. A private session keeps nothing, and any session can
have a proxy of its own (a VPN's, Tor's). A page asks before it shares
the screen or uses the camera, and the program says yes or no; sharing
the screen needs nothing more turned on, the desktop portal and PipeWire
doing it under Cabpatch. What a page can't show is downloaded. A
program's scripts go into every page, and pages send it messages: how a
browser fills in a sign-in. The library's its own (libcabbyweb), so
other gtk programs don't need WebKit.

gtk's windows have **the look** now, as gui's do: `@accent`, `@card/40`
on a canvas, `gtk.look`, from the same look file, so a gtk program looks
like the rest of Cabpatch's. Their canvases have the clipboard, Ctrl and
Shift, and clipping, which were gui's alone; a canvas added 0 wide is as
wide as its window (a program's own bar); and text that isn't UTF-8 (a
title cut in the middle of a letter) no longer stops a canvas drawing.

A handler given to an object kept in a list (a browser's tab's page) was
refused when some other library had a method of the same name that keeps
its handler in Cabby: only the object's own family's methods count now.

**`use vpn`**: the computer's VPNs, as NetworkManager has them (WireGuard,
OpenVPN), turned on and off and added from a provider's file.
**secrets** locks with a key (`make_key`, `lock_with_key`), for a
program's own secrets, and keeps that key in the desktop's **keyring**
(`keep_in_keyring`, `from_keyring`: the Secret Service, through
libsecret), unlocked as one logs in. `shell.try_program` runs a program
and gives what it said, errors too, whatever happened.

*Version 1.100.1.* A library with C of its own that wasn't built, because
what it's built with wasn't installed when Cabby was (WebKitGTK for the
web library, FFmpeg for videos), now says so, and what to install, when a
program uses it: compiled or run. Before, running went on to a puzzling
error later, and compiling said only to build Cabby again, which without
the package changed nothing. `make` says which were left out last, where
it's seen.

*Version 1.100.2.* Signing in to a site with Google stopped at a blank
page: Google's pop-up answers the page that opened it, and a page opened
from its address alone, as a browser's new tab was, has no opener to
answer. `on_new_view` gives the program a view of the pop-up's own, put
beside the page and still linked to it, to show as a tab; and `on_close`
says when a page closes itself, as a pop-up does when it's done.

Where there's no desktop session (no D-Bus session bus, as in a plain
virtual display), using the keyring waited for ever: GLib tried to start
a bus on the display. `secrets.can_use_keyring` is false there now, at
once.

*Version 1.101.0.* `use web` after `use gui` is the web library for gui
windows: the same `web.view` and everything else, so a program goes from
gtk windows to gui ones with its `use gtk` changed. Its pages are drawn
by WPE WebKit (2.52 or later, with its WPE Platform: Arch has it, Debian
not yet) on WPE's headless display, off screen, and gui shows each one as
an item of its own, handing it the mouse, the wheel and the keys, and the
clipboard both ways. What WebKitGTK shows by itself and WPE leaves to the
program (a page's drop-down lists, its alerts and questions, its file
picker, the mouse pointer's shape) gui shows over the window. gui's
script presses keys in a page (`text`, `press-key`), and its `wait` is a
real one while there are pages. The tests run on Arch too now, for WPE.
A canvas added 0 wide fills its room's width in gui, as in gtk.

*Version 1.102.0.* What was still missing from web pages in gui windows:
a right-click menu (the library's own, as WPE shows none: a link opened in
a new tab, copied or downloaded, the same for a picture, Cut, Copy and
Paste, Back, Forward and Reload), a page's `prompt` (gui's question with a
field to answer in), and typing through an input method or a dead key:
a key that makes a character waits for the text it makes, and goes to
the page as that character; a word being composed shows by where the
page was clicked. gui's script has `right-click` and `commit` for them.

gtk windows under Cabpatch have none of GTK's own title bar and shadowed
edge (GTK draws them itself on Wayland, whatever Cabpatch's rules said),
and take the program's name as their app id, as gui's do, for Cabpatch's
rules to match. A gtk window's `on_focus` handler is called now (it never
was), so a program can light its cards while it has the keys.

*Version 1.103.0.* A web session's `allow_other_sites_cookies true` lets a
site shown inside another page (an embedded part from another address)
keep cookies and storage: some sites say "allow cookies" and go no further
without them (an embedded preview or sign-in). The usual, `false`, keeps
them apart from trackers as before.

*Version 1.104.0.* Any widget's `set_edge Color, Width` lines its edge, just
inside it and over what it shows, in gui and gtk windows alike (GTK's
outline): a web page's card can light up while it has the keys, as a
canvas's drawn cards do. `""` or 0 takes it away.

*Version 1.104.1.* Under Cabpatch, `screens.desktop` said nothing Cabby
knew and panicked (its list of names had no "cabpatch"), so tutorial 107
failed when run there; it's "cabpatch" now. And Bluetooth asks the bus
whether BlueZ is running before each call to it: where it isn't, and the
bus couldn't start it, every call waited 25 seconds for nothing (a control
centre took minutes to open).

*Version 1.105.0.* A mailbox's `latest_headers Count` fetches the newest
messages' headers alone (BODY.PEEK[HEADER]: who, to, the subject, the
date, read or not), not every message whole with its attachments: a list
of a folder's mail shows quickly, and `message` gets the one opened.
CabMail's list is made of them. And a gui window lets workers run while
it waits for its next event: holding the lock they need, one started from
a timer didn't run until something else woke the window.

*Version 1.106.0.* A download says more of itself: the address it's from
(`web.download_address`), the bytes that have come (`download_received`)
and its size as the server said it (`download_size`, 0 if it didn't), and
whether it failed because it was cancelled (`download_cancelled`). Cabweb
shows each as it comes, with how long it has left, and doesn't start one
again that's already coming.

*Version 1.107.0.* A mailbox can wait for new mail (`wait_for_change
Seconds`: IMAP's IDLE, the server telling of a message as it comes, so a
mail program needn't ask every few minutes), search the whole folder on
the server (`search_headers`: Gmail's own search where it's Gmail), and
find messages by a header (`with_header`: a draft saved before, to be
replaced). `latest_headers` fetches a list's headers in one command, not
one each: eighty messages in one wait for the server, not eighty. And a
message can have headers of its own (`set_header`): `In-Reply-To` and
`References` keep an answer with its conversation.

*Version 1.108.0.* `use schemes`: the desktop's colour schemes (light:
Daylight, Silver, Latte, Paper; dark: Mocha, Graphite, Slate, i3) and the
styles' own looks, kept in one place. Cabpatch and Cabsettings each had a
copy of every colour, kept in step by hand; they both read these now, so a
scheme's added once.

*Version 1.109.0.* A panel can be made ready to show without being shown
(`prepare`): its window and layer surface made, unmapped, and drawn once
out of sight, so its fonts, pictures and the graphics driver's first work
are done before it's asked for. cabbar's control centre took 183 ms to
show the first time and 52 after; made ready, 28 the first time too.

*Version 1.110.0.* Cabby for Android. `cabby -c prog.cby --android` builds
a program as an app, `prog.apk`, for a phone (arm64) and the emulator
(x86_64): compiled with the NDK's clang as a library, `libmain.so`, which
SDL 3's activity starts as a program's main, and put together and signed
with the SDK's own tools (aapt2, zipalign, apksigner) and the computer's
debug key. `make android` builds what it needs once: the runtime, the gui
and game libraries, SDL 3, OpenSSL and libcurl, from their source. On a
phone a window fills the screen, laid out in points (the screen's scale,
2.75 on a Pixel 6) so it's the size it is on a computer; a touch is a
click, a text box touched brings up the keyboard, Back is Escape; the
program starts in the app's own folder, keeps its keyring's secrets there
too, finds the phone's own fonts and certificates, and prints to
Android's log. CI builds an app on every pull request and runs it in the
emulator: a file kept, a password kept, an HTTPS page downloaded, a name
typed and a button tapped.

*Version 1.111.0.* `use pdfs` reads PDF files, for CabRider's thumbnails
and a PDF viewer: `pdfs.open` a document, its pages' sizes in points,
`page_picture` and `page_fitted` drawing a page as an `images.picture`,
`page_text`, `find` (where words are, as boxes), `links` (to a page or a
web address) and `outline` (its contents). Poppler reads them, loaded
when first needed, and a document can be read on a worker. And
`gui.forget_picture` lets go of a picture file a canvas has kept since it
was first drawn, for a file browser's many thumbnails; and a web page's
`snapshot`, a picture of what's showing of it saved as a PNG, for
Cabweb's tab cards; and a canvas's `density` (its pixels for each point),
for pictures made sharp on a high-density screen.

*Version 1.112.0.* More of Cabby on a phone. `desktop.notify` shows an
Android notification (the app's activity makes it, reached from the
runtime through SDL's JNI), asking the first time, as Android 13 does;
the sound library is built for Android, playing through AAudio; an app's
version is given with `--app-version`, and `--release` signs it with a key
of one's own (`$CABBY_ANDROID_KEYSTORE`) instead of the debug key. CI's
emulator check sees the notification in Android's list.

*Version 1.113.0.* Web pages on a phone, for Cabweb: `use web` after
`use gui` is, on Android, the phone's own WebView, laid over the window
where the page's place is, and the same `web.view` as on a computer (its
address and title, back and forward, finding, messages from a page's
script, pop-ups, permissions, downloads to the phone's Downloads). And the
camera library on Android, through the NDK's Camera2: the phone's cameras,
front and back, their pictures turned upright, brightness and the torch,
Android asked the first time. An app asks for the camera, microphone and
location only when it uses web pages or the camera. CI's emulator check
loads a page of the program's own and a site, and takes a picture from
the emulator's camera. A canvas typed into (`set_typing`, an address bar
drawn on it) brings up a phone's keyboard as a text box does. And `cabby --missing`: what Cabby's libraries need
from the system, whether it's here, and the package that has it for the
system's package manager (apt, pacman, dnf, zypper, Homebrew); `cabby
--get` installs it, asking first, then builds Cabby again (or its
package) when a library built into Cabby needed it. The interactive
session has them as `cabby.missing` and `cabby.get`.

Then (#175, #176) the packages: Debian's `build-deb.sh` and Arch's
`build.sh` build Cabby's runtime for Android themselves where Android's
SDK is, and the package has it. And `use pdfs` on Android, with the
phone's own PDF renderer, for CabRead on a phone; and `--app-opens`,
for an app that's offered in a phone's "Open with" (the file is its
first argument). Then (#178) the processes library on Android (by the
phone's own shell), and `gui.one_window`, true on a phone, for a program
that would otherwise open a second window; `canvas.focus` (the window's
keys given to a canvas), and an item hidden with the keys lets them go.
On a phone, a page hidden puts its keyboard away. And canvases that float
over the window (`add_floating_canvas`, `float_at`), in gui and gtk, for
menus and cards under a button. A page's own HTML on a phone has the address
`about:blank`, as on a computer. `desktop.add_to_home` (a page pinned
to a phone's home screen, or a `.desktop` file on Linux) and
`desktop.next_opened`, for one tapped while the program runs. And fingers on a canvas:
`on_pan` (a swipe, with a fling after), `on_pinch` and `on_hold` (a long
press), on a phone and a touch screen. Recording on a phone (its microphone),
and a recording's `pitch` and `clarity` (McLeod's method), with
`keep_only`, for a tuner. The shares library: network drives (SMB)
reached directly, with nothing mounted (libsmb2's, a phone's built in),
for CabRider on a phone. Then (#179) the look library (`use look`): the look
every Cabpatch program drew with, from a copy of its own in each
(thirteen, drifting apart), made one: the colors by name, the sizes,
cards, buttons, switches and all their icons, following the desktop's look. Alarms (`desktop.set_alarm`): Android's alarm clock on a phone, and on
a computer kept for the desktop's ringer (Cabpatch's cabbar), for CabLife.

*Version 1.114.0.* `use web` after `use gui` on a Mac (#189): the Mac's
own WebKit (WKWebView, Safari's engine), each page laid over the window
where its place is, as a phone's WebView is; nothing to install, and
Cabweb builds there. QR codes (#186): `P.qr_codes` reads the codes in a
picture, and `images.qr_code` makes one (quirc and qrcodegen built in),
for Cabweb's sync code scanned on a phone. The save dialog (#187): the
suggested name's stem chosen, so typing replaces it, and a caret moved
with the arrows. Worlds that rest (#188): `rest_when_idle`, waiting for
the next event instead of drawing sixty times a second while nothing
moves, and `wake`. And (#190) `canvas.fresh_typing`: a phone's keyboard
starts again on nothing when typing moves to another box drawn on a
canvas, or the program changes its text, so its suggestions don't bring
back the last box's. Debian's package is numbered with the commits since
too (1.114.0+N), so apt takes each build from newer code as newer.

*Version 1.115.0.* The keyring on a Mac (#197, #202): its Keychain,
the login keychain's generic passwords, so Cabweb's sync and saved
passwords, and CabMail's, CabLife's and CabRider's, work there; with no
keychain (a test's HOME), no keyring, said at once. Filled paths keep
their holes (#198): a path's parts filled together by the nonzero rule,
a row of pixels at a time, so a music sign's or a letter's inside is
empty, for CabStave's notes. Caps Lock's sign (#199): a password's text
box shows it while it's on, and `gui.caps_lock` and
`look.caps_lock_sign` for passwords typed in a canvas (CabGreet, the lock
screen, polkit's, Cabsettings', CabRider's). A phone's typing into a
canvas comes as the text its keyboard makes, not as keys guessed for it
(#196, #201: "192.168.1.5" had come as "192//;;;//1"), and a canvas's
`set_input` for its keyboard. Files opened on a phone (#200) go as a
content:// address with their kind, so Android offers the apps for it,
and an .apk its package installer. Opening and saving (#203) list the
network drives connected to among their places. Debian's package is numbered by its
newest commit's time (1.115.0+202612261430), so a build from newer code
is newer to apt even from a clone with no history.

*Version 1.116.0.* A mailbox's failures reported (#205): with
`report_failures`, a connection that drops part way (a phone asleep, or
changing network) gives nothing and `failed` says so, rather than a panic,
which no program could catch: CabMail on a phone stopped when it opened a
message as its connection went. And `--app-shared` (#205): an app in
Android's Share list for those kinds of file, one or several at once, each
an argument (CabRider, to save what's shared from Photos somewhere).
And under Cabpatch, where CabRider is installed, `ask_open_file` and
`ask_save_file` show CabRider's chooser (#205), the one Firefox and the
other programs get through the desktop's portal, with its drives: CabText
had Cabby's own, without them.
And on a phone, `secrets.begin_login_check` (#205), which had no PAM to
ask and so always said no, shows the phone's own lock instead (its
fingerprint, face, PIN or pattern), with `secrets.login_check_asks_itself`
to say so: Cabweb's Passwords page could never be opened on Android.

*Version 1.117.0.* A home screen (#206), for Cabpatch Home on a phone:
`desktop.apps`, every app that can be opened, with its name and its icon
(drawn once into a PNG); `desktop.launch`, `app_info` and `uninstall`;
`desktop.open_system` for Android's own panels (Wi-Fi, Bluetooth, the
volume, the status bar pulled down); the torch, the media volume, and
whether Wi-Fi, Bluetooth and Do not disturb are on; and the brightness
library on a phone. `--app-home` makes an app one Home can be. On a
computer, `desktop.apps` gives the desktop's own apps, from their
`.desktop` files.
And on a phone that draws apps under its status bar and its buttons
(Android 15), a window's contents are kept clear of them (CabRider's
network drives button was under the phone's own buttons); a file to open,
on a phone, is chosen in Android's own picker, which reaches all of the
phone's files (Cabweb's imports saw only its own folder); and on a Mac,
a page's password box had every letter typed twice (SDL's typing was on
as well as the page's).

*Version 1.118.0.* For CabMessage and Cabpatch Home (#207): `use
messages` reads a phone's texts (its conversations, their messages, those
found by their words), sends them, and gives the contacts' names and
photos; `desktop.notices` are the phone's notifications, opened and
cleared, once the person gives the app notification access;
`desktop.publish` and `desktop.published` share a few words between the
Cabby apps (CabLife's next event, for Home's clock); `ask_save_file` on a
phone is Android's own picker, and what's written is written back to the
place chosen (to a file opened with it, too); and Home pressed while a home
screen shows is the `"home"` key; and a canvas's `flinging`, `pan_speed_x`
and `pan_speed_y`, and `stop_fling`, so a page can snap into place as the
finger lifts, not after the fling's slow end; and on a phone, a program's own
page given to a view before it had its size (Cabweb's History, Sync and
Downloads, in a new tab) is given again once it has, not shown zoomed in.

*Version 1.119.0.* For CabChord (#208): `desktop.share Path, Title` hands
a file to Android's share sheet on a phone, to send or keep (an email, a
message, Drive, a printer), as a `content://` address only the app chosen
may read; on a computer, where there's no share sheet, the file's opened as
`desktop.open` opens it, or given to `$CABBY_SHARER`. The phone's
default apps: `desktop.is_default Role` and `desktop.ask_default Role`
(`"browser"`, `"sms"`, `"home"`, `"dialer"`, `"assistant"`: Android's own
question); `--app-browser` offers an app for web addresses, so it can be
the default browser (Cabweb); `--app-sms` makes it one that can be the
default messages app (CabMessage): a text received is kept in the
phone's store and told of with a notification, its own texts sent are
kept, `messages.mark_read` marks a conversation read, an `sms:` address
from another app is its argument, and a call turned down can be answered
with a text. And on a Mac,
`secrets.begin_login_check` checks the computer's password on a thread of
its own: it was checked in a child forked from the program, which a Mac
program with threads can't use its frameworks in, so the child crashed
(macOS said the program had quit, though its window was still there) and
the right password was taken as wrong (Cabweb's Passwords page).

*Version 1.120.0.* For CabChord, CabMessage, Cabview and Cabweb (#210):
a box drawn on a canvas can ask a phone's keyboard for a capital where a
sentence starts (`set_input "sentences"`) or at each word (`"name"`),
still with no suggestions; emoji drawn on a phone, from Android's own
colour font (its pictures, NotoColorEmojiLegacy on Android 13 and after,
or a Samsung's); a file opened from another Cabby app (CabRider's) given
as its own path when the app may read it there, so Cabview goes through
the pictures beside it, and an app that opens pictures asks once to read
the phone's pictures; each opening's copies kept in a folder of their own,
those before let go (Cabview had gone through every picture opened
before, from other folders); `messages.delete` and `delete_thread`, for
the default messages app; and on a Mac, a program built is signed again,
ad hoc, under its name: the linker's own signature gave the keychain
nothing to remember it by, so Cabweb's secrets were asked for at every
start, "Always Allow" or not.

*Version 1.121.0.* For Cabweb, the Cabby Development Center and every
app's boxes: `look.text_box`, a box typed into that a program draws on
its own canvas, working as a text box does: the caret put where it's
clicked, the words chosen by dragging across them, with Shift and the
arrows, Home and End, or a double click, Ctrl+A, Ctrl+C, Ctrl+X and
Ctrl+V, what's typed taking the place of what's chosen, and the words
moved along to keep the caret in sight; the save dialog's name box the
same (it couldn't be clicked in or chosen from, and a long name's end
went out of sight); a canvas floating over the window told of a press
anywhere else in it (`on_click_away`), a web page under it too, so a
menu's card is put away (on a Mac the page under it is a picture while it
shows, so Cabweb's menus stayed); and a text area's `set_cursor`,
`cursor` and `focus`, to go to a line (the Development Center's handlers).
A tab in text is drawn as four spaces' room, as code is indented: it
was the font's own glyph for it, often a box. A script's `drag` with four
numbers and `double` with two are the window's own again (they were
taken as a canvas's).

*Version 1.122.0.* For every app's boxes moving onto `look.text_box`:
`gtklook`, the look library made for a GTK program's canvases (as
gtk.hby is made from gui.hby), so Cabweb's address bar is the same box;
and the box takes Shift and Ctrl as held when a canvas names the key
alone (GTK's say "left" with Shift held, not "shift+left"). On a phone,
a picture opened (desktop.open) lends the pictures beside it in its
folder too (up to 30, the nearest first), and a Cabby app opened with
them copies them in beside it, so a viewer goes through them: CabView,
opened from CabRider with a network drive's photo, had only that one.
And `use calls`, for CabCall: a phone's calls (made, taken, missed), its
contacts' numbers with their favourites, a call made through Android's
own call screen, a contact starred or opened in the phone's editor; an
app that uses it is offered for `tel:` links and the phone's Call button.
On a computer, pretend ones ($CABBY_CALLS), for tests.

*Version 1.123.0.* From CabMessage on a phone: what's typed on a phone's
keyboard into a box an app draws itself came a word at a time, as the
keyboard finished each one (its "composing" word went nowhere); now its
letters are sent as they're typed, and the word made into what the
keyboard chose, if it changes it. After the phone was locked and
unlocked, a tap on the box no longer brought the keyboard back; now a
tap asks for it again. `look.text_box` has `Wrap`, for a box of several
lines (a message being written): its words over lines Width wide, a tap
putting the caret where it is, Up and Down moving a line, Shift choosing
across lines, and `rows_for` saying how many lines it takes. A messages
app's conversations come from the phone's own list of them (each one's
newest text) rather than every text there is, so they're read quickly
however many there are. And a file browser (`--app-all-files`) no longer
asks to install apps: Play Protect blocked CabRider for it, with no way
past. An `.apk` tapped in one opens its folder in the phone's own Files
app, where a tap installs it. A phone's calls (`calls.recent`) look each
number's contact up once, not once for each call, and a contact's photo
is only read when it has one, so CabCall opens quickly.

*Version 1.123.1.* An Android app asked for the microphone whenever it
used the sound library, even only to play (CabRider's previews): with
every file too, an app from outside the Play Store that Play Protect
frowns on. Now only a program that records (`sound.record`) asks for it.
And a picture handed to another Cabby app with those beside it (CabRider's
network drive to CabView) was copied in with all of them, up to 30, before
the app started; now it starts with the one opened, and the others are
copied in behind it, nearest first, each appearing whole.
SDL brought a phone's keyboard back whenever an app came to the front, if
it had been shown before and Android had put it away (behind another app),
though nothing was being typed: Cabpatch Home showed it as you went home.
Now SDL is built to bring it back only when something's being typed into.
What was typed after Delete was often garbled ("what daare coming"): some
keyboards (Samsung's) send Delete as a key, which took the letter out of
the app's box but not out of SDL's copy of what's typed, which the
keyboard makes its words from. SDL's Java is now built to take it out of
its copy too; and a tap on a canvas being typed into starts the keyboard
again, as the caret may have been put elsewhere. And a messages app's
contacts (CabMessage's +) read a photo only for those that have one.
`look.text_box` with `Wrap` showed one line too few when its height came
a hair short of a whole number of lines (CabMessage's message at two
lines hid its first); it now allows for that.

*Version 1.124.0.* From CabTune's needle, which moved about more than
another tuner's: a recording's `pitch` was found at a quarter of the rate,
where one step is half a semitone at a guitar's top E, and over a twelfth
of a second, only seven of its low E's waves. Now, found there, it's looked
for again close by at the whole rate, and over sixteen of a low note's
waves (up to a third of a second): to a cent or so.

*Version 1.125.0.* Installing an app from CabRider again, safely: CabRider
may not ask to install apps (Play Protect blocks it), so an app of its own
does. `--app-installer` makes one: offered for an `.apk`, it may install
it, and has no network (an app that could fetch one and install it is
what Play Protect blocks). `desktop.read_package` reads an `.apk` (its
name, version, icon, whether it's on the phone and signed by the same),
and `desktop.install` hands it to Android's installer. A file browser's
`.apk` goes to CabInstall, if it's there, or else its folder opens in the
phone's Files app: Samsung's My Files now, which it hadn't (only
Android's own Files, which a Samsung phone doesn't show).

*Version 1.125.1.* Cabpatch Home sometimes stayed black a while as it
started: Android ends a home screen behind a big app, and started again,
`desktop.apps` looked every app's name and icon up afresh. The list is
now kept in a file too, with Android's count of package changes and of
the phone's starts, and used at once if nothing's changed since.
And a picture opened lends up to 100 of those beside it (30, before),
and those named in its folder's `.coming`, on their way there: CabRider
fetches a network drive's photos behind the one opened, so CabView opens
at once and goes through them all as they come (each read when it's
come, the other app waiting for it).

*Version 1.126.0.* A picture's neighbours on demand, as a viewer goes
through them, so a folder of any size can be: all of them lent (up to
1000), their names in the opened folder's `.coming` so the viewer lists
them all, and only those it wants now (its `.wanted`: the one it shows
and those round it) fetched, each whole as it comes, and those it's gone
past taken away again. Asked for through the lending app's files, one
not there yet goes to the head of its folder's `.wanted`, for whatever
fetches them (CabRider, from a network drive) to fetch first.
On a phone, characters Roboto hasn't (▾, ✓, ⌄...) came out as boxes:
they're borrowed from the phone's own fonts for them (in /system/fonts:
its symbols, maths and the rest), as fontconfig finds them on a computer.
And `look.text_box` with `Wrap` can be scrolled (`scroll`, as a finger
drawn up it), staying where it's put until the caret moves, and a drag
past its top or foot scrolls it a line at a time.

*Version 1.126.1.* `images.exif_thumbnail`: a photo's own small picture
of itself, kept in its EXIF by the camera or phone that took it, from its
first half-megabyte only: CabRider's thumbnails of a network drive's
photos fetch that much, not all of each photo.

*Version 1.127.0.* CabMessage and CabCall on a computer: `phonelink`
links it to an Android phone on the same Wi-Fi. An app built with
`--app-link` keeps a service on the phone (a notification while it's on)
that answers only the network at home; the computer types the phone's
address and a code it shows, and is given a key, locked with the code.
Every request after that is locked with the key, and turned away if it's
old. `messages` and `calls` on the computer then reach the phone's texts,
calls and contacts through it, and `calls.ringing` says who's calling.
Not through a server: a phone answering only at home keeps it simple,
and keeps everyone's texts off one.
Also: text chosen in CabMessage, copied, and pasted over came out a
letter short. The keyboard's word, sent a letter at a time as it's made,
was kept when the keyboard was started again, and its next word was taken
as that one changed: the letters "gone" were taken back.

*Version 1.127.1.* A phone's address on the Wi-Fi is the router's to give,
and it gives another now and then. Not answering where it was, the phone
linked is looked for: each address on the network with something
listening where the link does is asked a question locked with the key,
which only the phone linked can answer, and the one that does is kept.

*Version 1.128.0.* CabCall's own call screen. An app built with
`--app-dialer` is an InCallService, so it's listed in Android's Default
apps as a phone app, and once chosen Android hands it each call and draws
none of its own. `calls.in_call` says what's going on (ringing,
dialling, going, held; who, since when, muted, on the speaker, a second
call), and `calls.answer`, `calls.decline`, `calls.hang_up`,
`calls.set_muted`, `calls.set_speaker`, `calls.set_held`,
`calls.press_key` and `calls.swap` handle it. A ringing call brings the
app up over the lock screen with a full-screen notification (Answer,
Decline), and the screen goes off near the ear. What the app draws is
Cabby's, so a phone that runs Linux can have the same screen.

*Version 1.129.0.* Speech on a phone. `speech.say` (and a speaker's
`save`) use Android's own text-to-speech there, eSpeak NG's engine first
when it's installed: Google's engine has no Latin, and eSpeak NG's says
it as espeak-ng does on a computer, in restored classical pronunciation.
`speech.can_speak_language` says whether there's a voice for a language,
on a computer (espeak-ng's list) or a phone (its engines). Cabtalk's
Latin is said aloud on a phone with it.

*Version 1.130.0.* A notification that does something. `desktop.notify_with`
gives one actions: a click on it ("default"), and buttons of its own
(Reply, Call back). `desktop.next_action` says which was chosen. On a
computer they're the notification server's actions (Cabpatch's
notification centre shows them), sent on a bus kept open and read when
the program asks, so a program with no window, as `cabmessage --watch`
is, hears them too; on a phone they're Android's, each opening the app,
which is then told. A text's own notification on a phone (a messages
app's, as CabMessage is) opens its conversation, with **Reply** typed in
the notification itself and sent at once, and **Mark as read**.

*Version 1.131.0.* Drums. `sound.sequencer` plays a drum machine's
patterns: a bar of steps, round and round, each drum a row of them and
each step a level (an accent at 1). The mix plays each hit itself, at its
exact frame, stopping at each step as it stops at each note, so the beat
is steady however busy the program is, on a phone as on a computer, and
every change is heard as it's made. Patterns go in an order (three bars
of a beat, a bar of a fill), with swing, a count-in and a click on each
beat; tracks can be muted (a part left to play) or be samples of one's
own; and it's saved as a WAV file, mixed as fast as it can be, or as a
song for a MIDI file. Without a SoundFont, as on a phone, drums are now
Cabby's own, made from sines, noise and metal as the old drum machines
made theirs, wherever drums play (`"drums"` notes and MIDI files too),
not tones. Tutorial 159 teaches it; CabDrum is built on it.

*Version 1.132.0.* An assistant on a phone. `speech.start_hearing`
listens with the phone's own speech recognizer (many hear without the
internet), and `speech.hearing` says what's been heard as it's said,
until a pause; the microphone's asked for the first time. An app built
with `--app-assist` can be the phone's digital assistant app, opened by
holding Home. CabAsk, the suite's assistant, is built on both.

*Version 1.133.0.* Libraries of Cabby code, compiled. `cabby -c
--library mylib.cby` compiles the file into `lib/`: `libcabbymylib.so`
for the interpreter, `libcabbymylib.a` for compiled programs, and
`mylib.hby`, which declares a C function for each of its free functions
of numbers, `bool`, `char` and `str` and wraps each in a Cabby function
of the same name and shape (with its comments). `use local lib/mylib`
then runs them compiled, in the interpreter and the interactive session
too: a prime count that took the interpreter 2.8 seconds took 0.3. What
can't cross yet (lists, structs, objects) is left out, and said. On the
way, `use local` finds a library built beside its header (no `.c`
needed, nor `CABBY_LIB`), and an `extern` function can give back a
`str`: C's text, copied as the call returns. And what the mouse is over is
lit, the same way in every program: each part of a canvas a person
presses (a button, a tab, a list's item, marked with `C.part` for screen
readers already) is lit by gui itself as the mouse comes over it
(`C.set_hover false` for a canvas that lights its own; `look.hover` to
light something by hand).

*Version 1.133.1.* The file dialog's test of a network drive's place
counted where it would be among the places as if no USB drive were in
(a USB drive's place comes first) and every network drive mounted could
be opened (one that can't isn't listed): on a computer with one in, the
test clicked the wrong place. It now counts only those it can open, and
the dialog's run as a made-up user, with no USB drives.

*Version 1.139.0.* From a morning of CabRider on a Mac.

Files dragged out of a window on a Mac: `drag_out` begins AppKit's
dragging session (runtime/gui_drag_mac.m, built into the gui library on
a Mac, with AppKit), the files as file URLs, each shown by its own icon,
and tells the canvas how it ended as on Wayland. Before, a Mac had none:
a drag into Safari, or between two CabRider windows, did nothing.
`CABBY_DEBUG=drags` says on stderr, for each drag out, whether it began
and if not why (no press heard, no Wayland surface, not Wayland), and how
it ended: a drag to another program that doesn't go, followed.

Files on the clipboard: `gui.set_clipboard_files Paths, Cut`,
`gui.clipboard_files` and `gui.clipboard_cut`, as file browsers put them
(`text/uri-list`, GNOME's `x-special/gnome-copied-files` with "copy" or
"cut", and the paths as text), so CabRider's Copy in one window pastes
in another, or in Nautilus. gtk's puts the paths as text.

On a Mac, the keychain knows a program by its signature, and Cabby signed
ad hoc: a signature new with each build. Since the programs are built
again with each newer Cabby (1.136), each update lost Cabweb's and
CabLife's kept sync token and key (asked for again, or refused: the sync
page came back). `tools/mac-signing.sh` makes Cabby's own code-signing
identity once ("Cabby Code Signing", in the login keychain, only codesign
may use its key), and `cabby -c` and `cabby-mac-app` sign with it when
it's there (or `CABBY_SIGN`'s), ad hoc only when it isn't: a program is
then the same program to the keychain, build after build.

The packages tests' check that libsmb2 wasn't installed (ls of four
places, failing if any one wasn't there) said it wasn't on the person's
Mac, which has it: each place is looked at alone now.


*Version 1.139.1.* Files put on the clipboard on a Mac
(`gui.set_clipboard_files`) went as SDL's mime types (text/uri-list and
GNOME's), which a Mac's pasteboard doesn't know: copied in one CabRider
window, another had nothing to paste, nor had Finder. On a Mac they're now
the pasteboard's own file URLs (gui_drag_mac.m), as Finder puts them, and
read back the same way, so a copy in Finder pastes in CabRider too. A cut
is marked with Cabby's own kind beside them (Finder, which has no cut,
pastes a copy).

*Version 1.139.2.* A worker's `shell.run`, `shell.status` and
`shell.program` held the runtime's lock while their command ran, so the
window's thread waited for it too: a bar asking the computer things on a
thread of its own was still frozen by a slow answer. They now let the
lock go while the command runs (as the desktop's questions, D-Bus calls
and waiting for events already did), and take it back before anything
of the program's is touched. tests/run_cases.cby's
threads_worker_commands: the main thread carries on while a worker's
commands run.

*Version 1.140.0.* The last of what couldn't cross a library of Cabby
code's edge, and SSH, with scp made from it.

Libraries (`cabby -c --library`): an object made from more than one of
the library's crosses by its one address, as one made from one did (a
parent's fields are found by the object's own table, and a method's slot
is the same for every object). The header's objects are all made from
one that holds the library's own (`LIB_held`, its `Native`), so one made
from two of them holds one address, not two, dropped once, as what it
is. A list of the library's objects lent for changing crosses as a list
of their addresses, the header's ones letting go of theirs while the
library has them; what comes back is held by the header's ones again, so
what the library took out it dropped, and nothing is dropped twice. And
an object of another library's with a C node to share crosses by it: a
`json`, given, lent or given back, is the same value on both sides, each
holding it (json's new `shared_node`, and its `adopt`). tests/library's
mixed.cby: all three, interpreted, compiled and in the interactive
session, and under valgrind, nothing lost.

The ssh library (`use ssh`, lib/ssh.md): another computer reached over
SSH, libssh's, loaded as it's first needed. The server's key is checked
against ~/.ssh/known_hosts, ssh's own; a changed key is refused, with
nothing to turn that off; a host not known yet isn't logged in to until
the program trusts it (`trust_host`, after showing its `fingerprint`).
`log_in` uses your keys (ssh-agent's, then ~/.ssh's), and
`log_in_with_password` a password, which isn't kept. `run` runs a
command (what it printed, what it said on stderr, its exit status, given
input if it's asked for); `upload`, `download` (whole, keeping times, or
a piece at a time), `entries`, `make_folder`, `rename` and `remove` work
on its files by SFTP. `CABBY_SSH_DIR` is another folder for ~/.ssh, so
the tests (tests/run_ssh_tests.sh, on an sshd of their own) touch
nothing of the computer's.

Tutorial 160 is `scp`, made with it (`-rpqv -P`): a new host asked about
as ssh asks, refused with nobody to ask; a changed one refused; your keys,
then a password typed unseen. And `cabby --missing` knows libssh.
*Version 1.138.0.* For CabRider's thumbnails of sounds and videos.
`sound.levels Path, Count`: how loud a sound file is through it, Count
numbers from 0 to 1, each the loudest moment in its part: a waveform's
bars, read by miniaudio (WAV, MP3, FLAC, Ogg Vorbis), on a computer and a
phone alike. `picture_fitted Seconds, Width, Height` on a video: a
picture as big as fits, made quickly, and an empty picture rather than a
panic where there's none (only sound, or a damaged file), so a thumbnail
maker isn't stopped by one bad file. And the videos library on Android,
which had none (a phone has no FFmpeg, and every call was a stand-in
that panicked): what a video is (its size, length, frame rate, picture
and sound) and a picture from any moment in it, by Android's own
MediaMetadataRetriever through CabbyVideo.java, as PDFs are by
PdfRenderer; `picture_fitted` asks the phone for that size, not a whole
4K frame shrunk, and a phone's video recorded on its side comes the right
way up. Playing one in a window on a phone, and saving its sound, are
still to come there. `make android` builds it as libcabbyvideos.a.

*Version 1.140.1.* A window run by a test's script (CABBY_GUI_SCRIPT)
drew its words in the computer's own fonts, so where a test pressed
depended on the computer it ran on: with a wider sans (Liberation Sans,
Open Sans, Fira Sans) a word in a button was longer, whatever came after
it moved along, and a press missed (CabLife's color dots, after its
Automatic button). With a test's script, the usual families (sans,
sans-serif, serif, mono, monospace) are now DejaVu's, as on the computers
the tests are written and checked on; a computer without DejaVu draws
them as before.

*Version 1.140.2.* Three things Thomas's Arch and Mac found.

A gui window's wait for the program's files (the events library's, with
a process or a timer of its own) waited on Wayland's connection too, so
it woke as soon as the window had news. SDL 3.4 (Arch's) reads that
connection on a thread of its own as well, for the mouse's cursor, and
handles only its own events: the window's were left on its queue, the
connection had nothing new, and the wait slept its whole quarter of a
second with them there. A drag's taker, SDL 3.4's, waits a tenth of a
second for the files: half the time it got none (tests/drag/run.sh, "the
drop never came"). The wait now says it's about to read the connection,
as Wayland asks of each thread that shares one, and reads it or lets go
after (rt.c's cby_events_also_wait_on_with): the cursor thread's reading
waits for it, and news already read ends the wait at once.

CABBY_SOUND_IN's file, "heard" as time passes, went by the real clock;
where a test script runs the window (CABBY_GUI_SCRIPT), it now goes by
the script's, as the program's timers do (gui.now_ms). On a slow or busy
computer the two drifted apart: CabStave heard its notes late, or not at
all (6% right, busy; 100% now).

tests/os/signals.cby looked for the sleep it started a fifth of a second
later, once: a Mac checking a program before it first runs it took
longer. It looks until it's there, three seconds at most.

*Version 1.140.3.* Files dragged out of a gui window on Wayland (drag_out)
were a little card with how many on it. They're a page with its corner
folded now, or two, one behind the other, for more than one, with how
many on a badge at its foot, as CabRider's own words by the pointer say
in its window ("Move 2 files"). A Mac's drag was each file's own icon,
and still is.

*Version 1.137.2.* A share whose connection had gone (on a phone, CabRider
in a drive while a photo was chosen in the gallery to share to it: Android
puts an app behind another to sleep, and the connection, left idle, was
ended) said "there's no folder" of the folder it was in, as any failure to
look at a folder was said so. The shares library keeps what it connected
with, and a failure that isn't the server's answer (libsmb2 names a status
in those, "STATUS_OBJECT_NAME_NOT_FOUND"; a connection gone comes as -1,
"Read from socket failed") connects again and asks again: listing, what's
there, making, removing, renaming, and opening a file to copy. Its tests
end the Samba process serving the connection and list a folder again.

*Version 1.137.1.* `tools/build-libsmb2.sh` used sudo only when
`/usr/local/lib` wasn't the person's own. An Intel Homebrew makes
`/usr/local`'s folders its user's, but an earlier install with sudo had
left `/usr/local/include/smb2` root's, so cmake couldn't set its
permissions and stopped (on the person's Mac mini). It's installed as the
person first now, and again with sudo if that fails.

And Shift's characters: SDL gives a key unshifted, and Cabby made a letter
a capital with Shift but left the rest, so Shift+; came to a window's
`on_key` as ";" and Shift+3 as "3". An address typed into CabRider's
drives card came as "smb;//", and a password with "#" in it was sent
without it, so the server said the password was wrong (on the person's
Mac, and on Linux; tried against Samba here). The character is now what
the keyboard's layout makes with Shift (SDL_GetKeyFromScancode), or, for
a layout that doesn't say, a US keyboard's. `press-key Shift+Semicolon`
in a gui script presses it (";" ends a script's command).

*Version 1.137.0.* `canvas.set_typing_at X, Y, W, H` says where a canvas's
box being typed into is: on a phone, a touch there brings the keyboard
back, and a touch elsewhere on the canvas doesn't. Before, with a box
being typed into, a touch anywhere (a menu on CabLife's event card, a
switch) brought back a keyboard put away. A canvas that doesn't say keeps
the old way. And `tools/build-libsmb2.sh` on a Mac: libsmb2 decides it
has Kerberos when it finds `krb5/krb5.h`, which a Mac has, then calls
Kerberos code that turning Kerberos off left out, so the link failed
(on the person's Mac mini). Kerberos is said off up front now
(`HAVE_LIBKRB5`, and the GSSAPI header), and it links where those headers
are (tried with Debian's libkrb5-dev, linked with `--no-undefined`).
On a Mac it's built for the processor the `cabby` that loads it is built
for (`lipo`), not whatever the terminal runs as: one under Rosetta built
an Intel libsmb2, which an Apple processor's cabby can't load.

*Version 1.136.1.* `tools/build-libsmb2.sh` builds libsmb2 from its source
(v6.0.0, as the Android build does) and installs it in `/usr/local`,
where the shares library finds it: Homebrew has no libsmb2, so a Mac had
none for CabRider's network drives, though the docs said Homebrew's.
`cabby --missing` says so on a Mac (built from its source), and `cabby
--get` installs cmake and runs the script, installed with Cabby in
`lib/cabby`. And a package the package manager doesn't know is said and
left out, not stopping the rest: one unknown name had Homebrew install
none of them (OpenSSL, asked for with libsmb2, wasn't installed). Tests:
`tests/run_packages_tests.sh`, with a stand-in Homebrew
(`CABBY_PACKAGE_MANAGER`).

*Version 1.136.0.* More crosses into a library compiled by Cabby. A
lookup crosses as it is, made again on the other side by the runtime's
own lookups (which the compiled code's are). The library's objects made
from each other cross too: its header's objects are made from each other
as the library's are, each method is the one of what the object is
(found in its classinfo's table, as a call in the library would), and
each is dropped as what it is. A list of its objects crosses as a list
of their addresses: given, lent to read, or given back. And an object of
the library's made from outside it is made as Cabby code makes one, its
fields' defaults given (the parser adds a maker for each, which the
library's own calls), and one given back isn't made and dropped first.
Still to cross: an object of another library's (json's), one made from
more than one, and a list of its objects lent for changing. From the
apps' tests on a Mac: `CABBY_KEYRING=none` turns the keyring off for any
program (a test's, so a Mac's Keychain, asked first, is never someone's
own); an alarm on a Mac is kept under its program's name (getprogname:
there's no /proc there), not "cabby"; and the tutorials' tests use
Bluetooth's stand-in on a Mac too (a Mac with Bluetooth of its own asked
the person to allow it, and the tutorial waited).

*Version 1.135.1.* A gui window's frame that
waits 400 ms or more to be shown is said on stderr (once a second at
most): a window that seems frozen while its program runs on may be
waiting on its compositor to say it can draw again.
A crash (an invalid memory access) says where it was, a backtrace after
its panic line. And the questions the desktop libraries ask by running a
program (the volume from wpctl, the brightness, the Wi-Fi, the printers
from lpstat) are stopped if there's no answer in 2 seconds, said on
stderr, and that program's not asked again for a minute: a stuck sound
server or print server had frozen cabbar's control centre, which asks
every couple of seconds, with its clicks unheard.

*Version 1.135.0.* A finger drawn up or down a text area, a list, a
table or a scrolling column longer than it shows scrolls it, flinging
when it's lifted while moving, as a phone's do. Before, a finger was the
mouse there, and a drag moved the caret: a long email in CabMail, being
written, couldn't be scrolled to its top on a phone. A tap still puts
the caret where it's tapped, and a finger held still on a text area for
half a second, then drawn, chooses words.

*Version 1.134.0.* A compiled library takes and gives most of what a
program passes about: lists (and lists of lists), structs with text,
lists and arrays inside, and its own objects. Its header has the file's
structs, enums and constants as written, and each object as one of the
same name holding the library's own (its address), each method calling
the library's; dropped, it drops the library's, and copied, it copies
it. Each is called through `extern cabby`, an `extern` taking and giving
Cabby's own values: the interpreter lays one out as compiled code does to
give it, and makes its own of one given back (and, for a reference, reads
it back after); a compiled program calls it as it calls its own
functions. A panic inside the library is caught by an `else` around the
call, what the library had made by then dropped. A million method calls
from the interpreter take a quarter of a second.
In Cabemu, the interactive session marks its prompts and each input as
bash marks its commands there (OSC 133: a prompt; a further line's; an
input running; done, and whether it worked), so each is a card of its own.
`use widgets` makes a program's own window a widget on the desktop, under
the windows, where Cabpatch puts it (`cabpatch.widget`, telling it with
`CABBY_WIDGET_AT`). `desktop.launch_with` opens an app with something: a web
address it shows (Cabpatch Home's search bar, searching in CabWeb), or a
file it opens.

## Along the way (dates not recorded)

- **Names**: plain whole words for libraries (`strings`, `directories`,
  `networks`, with no underscores where they can be avoided), and US
  spelling throughout (`set_color`).
- **`lookup`**, chosen over "dict" and "map", as a word of Cabby's own.
- **The icons**: green pages in the style of Papirus Dark, with white
  "cby" and "hby" lettering and the top corner folded over. (The first
  colors, yellow and blue, were replaced; the cabbage logo is kept for
  Cabby's website.)
- **Text to numbers**: `.to_int`, `.to_long` and `.to_double`, with
  `.is_int`, `.is_long` and `.is_number` to check first, and
  `end_of_input` to tell an empty line from no more input.
- **`extended`** decided as a fixed 16-byte integer (not built yet).
