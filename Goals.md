# Cabby: goals

Tick a box by changing `[ ]` to `[x]`. Text in *italics* under a goal is
planning notes; everything else is the goal as first written.

*Rebuilt on 27 November 2026 from TIMELINE.md and our conversations, after
the last copy was lost with a workspace, and kept in git from then on.
What's done is kept short here (TIMELINE.md has each version's story);
what's still to come has the detail.*

---

## Done, in short

- [x] The language, to 1.0.0 (14 to 21 November): types, objects with
  multiple inheritance, ownership as Rust's, `link T`, `else` after a
  statement, lists, lookups, sorting, text tools; the interpreter (with
  bytecode), the compiler (LLVM), `--check`, `--style`, the interactive
  session; the manual (tutorials 001 onwards) and its tests.
- [x] *Speed: the benchmarks in `bench/` against Python, C and Rust
  (0.43.1: compiled objects quicker than C's).*
- [x] *The libraries: gui (SDL, with GTK as `use gtk`), tui, game and
  tgame, shell, processes, threads, networks (web servers, WebSockets,
  HTTPS), emails, secrets, os and linux, users, images, sound, MIDI,
  speech, videos, archives, databases, csv, json, bluetooth, screens,
  mouse, keyboard, brightness, printing, desktop and power, accessibility
  (AT-SPI).*
- [x] *Packages: Arch, a Debian `.deb`, Homebrew; the website, with the
  manual a page per chapter.*
- [x] *Cabby in a browser (1.1.0 to 1.3.1): the interpreter as
  WebAssembly, `cabby -c --wasm`, windows and games on a page; the
  playground.*
- [x] *The playground takes arguments (the website's PR #1, 27 November):
  an Arguments box, in shared links too, and "Try it" fills it from a
  code block's `// args:` line.*
- [x] *3D, `use world` (0.10.0 on): shapes, light, a camera, text over it,
  models from Blender (glTF) with their bones and animations, shadows
  (1.4.0), physics (1.5.0), wedges (1.15.0), glowing shapes (1.20.0),
  models' colors as Blender shows them, and older materials (1.26.0); a
  model solid where its meshes are, two boxes in one file with a gap a
  hero walks through (1.72.0).*
- [x] *Cabby Quest in 2D (tutorials 077 to 088).*
- [x] *Cabby Quest in 3D, parts 1 to 18 (tutorials 108 to 125, 1.6.0 to
  1.30.0): the town, areas joined edge to edge, people, the hills,
  battles, Rufus, the baker's spoon and saving, the title and menus, the
  lake and swimming, the day and the rain, the cave, sound, the coast,
  Ember following, arriving by train, trains every three minutes and
  waking beside the elder, and the models (Ember the fox, Bruno the black
  dog, the elder the old man, the field mouse, the hill crow, the gulls),
  credited in `tutorials/models/CREDITS.md`.*

---

## Cabby Quest in 3D: still to come

- [x] Cabbyballs: after a few quests, the elder gives the hero Cabbyballs
  to catch wild ones, and the book that lists what's been caught.
  - [x] *The menu shows the book, the Cabbymon in the party, and the
    bag (what's carried). Done (1.32.0, tutorial 126).*
  - [x] *The first in the party follows the hero (Ember, until then).
    Done (1.33.0, tutorial 127): who leads chosen in the menu; the
    party battles, the next sent out when one's worn out.*
  - [x] *Switching who's out in a battle, and the experience shared
    among all who battled. Done (1.36.0, tutorial 129).*
  - [x] *The Cabbyball thrown: the wild one shrinking in, wobbles, and
    caught or bursting open. Done (1.38.0, tutorial 131).*
  - [x] *New Cabbymon from your models: the bear, the border collie, the
    bison, the cow. Done (1.37.0, tutorial 130): in the woods and the
    meadow, which grow tall grass.*
  - [ ] *One day a fishing one (the anglerfish).*
- [x] The town living through the day: the baker can't open the bakery
  until the spoon is found, and the spoon can only be found by day.
  *Done (1.34.0, tutorial 128): the baker keeps hours, her shop opens
  once the spoon's back; a bed, and the days counted.*
- [ ] Choosing the hero at the start: Majd the Boy or Majd the Girl, and
  the rival is the one not chosen.
  - [ ] *Both have far too many triangles (the girl 25,000, the boy
    82,500): you're decimating them in Blender (to about 3,000 each)
    first.*
- [x] Townspeople from your models: the bearded man (walk, run, idle,
  fight, death), the low-poly dude, male and female (walking).
  *Done (1.39.0, tutorial 132): the baker (the casual woman), the farmer
  (the bearded man), the traveller (the low-poly man). The low-poly
  woman's sportswear didn't suit the baker; the dude isn't used yet.*
- [x] Buildings and things from your models: the barn, the old building,
  the double bed (the hero's home), a fire (the bakery's oven, a camp
  fire); the yacht for the coast's boats; a few trees from the tree pack
  (split into a file each).
  - [x] *The double bed, the fire (the oven, campfires), the yacht, and
    the long table. Done (1.42.0, tutorial 135).*
  - [x] *The barn, the old building, and trees from the tree pack. Done
    (1.44.0, tutorial 137): a farm in the meadow, and Pinewood's store.*
  - [ ] *Make the big pictures smaller first: the bus station (5 MB), the
    old house (17 MB).*
    *(`tools/prepare-model.py --pictures 1024` does it now, 1.42.0.)*
- [x] A credits screen in the game, from `tutorials/models/CREDITS.md`.
  *Done (1.41.0, tutorial 134): on the title, rolling up over the town.*
- [ ] The elder walking: the old man's model has no walk animation (he
  stands idle as he moves). *Another model, or one made in Blender.*
- [x] A ticket, bought later in the game, to take the train to new areas
  without the long way round. *Done (1.40.0, tutorial 133): to the coast
  and back, once Rufus is beaten there; denarii, won in battles.*
- [x] A forest, entered by a way as the cave is, dimmer outside but not
  as dark as a cave, with lots of grass to go through, and a new town on
  the other side. *Done (1.43.0, tutorial 136): the Deep Forest, and
  Pinewood.*
- [x] Fly, with a bird in the party, but only to towns been to. *Done
  (1.45.0, tutorial 138): up and away, and a fade.*
- [x] Flying to a place on a Cabbymon: not off the screen with a fade,
  but across the whole map, the world seen passing below. *Done (1.48.0,
  tutorial 141): a map of the world (`quest/world.txt`), and the
  treetops between the woods and Pinewood.*
  - [x] *Up with the crow, the world seen below, and down out of the sky
    over the other town. Done (1.46.0, tutorial 139). Between the two,
    it was still a fade, the towns not on one map, until 1.48.0.*
- [x] Mountains: levels one above another, with stairs up from every
  side, not only from the south as in the hills. *Done (1.49.0, tutorial
  142): the mountain east of the meadow, three levels high; behind a
  cliff, the camera rises to see over it. Joined to the coast to its
  south, the beach down its east side (1.50.0).*
- [x] The mountain's top worth the climb: a collectible, and a rare
  Cabbymon. *Done (1.51.0, tutorial 144): an edelweiss, a post, and the
  sentinel, battled once.*
- [x] Trainers along the routes, a couple of them on the mountain, who
  battle the hero when they see them; a rematch after, by talking to
  them. *Done (1.52.0, tutorial 145): Hiker Dana and Climber Ines.*
- [x] A cave in the mountain, joined to the cave by the lake: a ledge
  lets the hero go from the mountain's to the lake's, not back. *Done
  (1.53.0, tutorial 146): the hollow.*
- [x] Crossing the sea from the coast to an island: a boat (the yacht),
  or a Cabbymon that swims. *Done (1.54.0, tutorial 147): the sailor's
  boat to the isle. A Cabbymon that swims is still to come.*
- [x] Pinewood's own quest: the forester, lost in the Deep Forest.
  *Done (1.55.0, tutorial 148): found, he thanks the hero, and his store
  sells Cabbyballs.*
- [ ] The 3D quest in a browser (using Cabby's own drawing).
- [ ] *Small ones: let the crow flap, not hop (its model has "flap" and
  "glide") (done, 1.41.0: as it follows); Ember running after the hero
  when they're far ahead (done, 1.47.0, tutorial 140: the hero runs with
  Shift, and she runs to catch up).*

## Kiln: a 3D modeller, written in Cabby

A small modeller, as Blender is, with only what's needed at first, and
more as it's needed; `.glb` in and out, and scripted in Cabby, as Blender
is in Python. Its own repository now: [cabby-lang/Kiln](https://github.com/cabby-lang/Kiln)
(moved from `apps/kiln/` in 1.59.1, with its history; its CI builds the
newest Cabby and runs its tests).

- [x] The ground, in the libraries: shapes of your own (`add_mesh`,
  `set_mesh`), lines, where a place is in the window, the mouse's buttons
  and wheel; `bytes`'s floats. *Done (1.56.0).*
- [x] The model, in Cabby: corners and faces; a cube, plane, cylinder,
  cone, sphere and grid; moving, turning and scaling what's chosen,
  extruding, adding a corner, a face from corners, merging, deleting,
  undo; `.glb` read and written. *Done (1.57.0): Kiln's `model`.*
- [x] The editor: orbiting, panning and zooming the view; a grid; objects,
  and editing one (Tab); corners, edges, faces; G, R, S, with X, Y, Z;
  E to extrude; Shift-A to add; Ctrl-S, Ctrl-Z. *Done (1.58.0).*
  - [ ] *Typed amounts (G X 2 Enter), snapping to the grid, a 3D cursor,
    loop cuts, choosing by dragging a box.*
- [x] Scripting: `use local kiln/model` in your own Cabby programs, and F5
  in the editor running one on the model. *Done (1.58.0): a model's own
  script, house.cby for house.glb.*
- [x] Rigging: an armature, bones, weights, posing; skins in `.glb`.
  *Done (1.59.0): B, Ctrl-P, P.*
  - [ ] *Weights painted by hand; bones turned at rest (their roll).*
- [x] Animation: a timeline, keys, playing; animations in `.glb`. *Done
  (1.59.0): one animation for now; moving the root bone, not only
  turning, still to come.*
- [x] Toolbars, with hints: every shortcut a button too. *Done (1.60.0:
  the world library's panels): the modes and saving across the top, each
  mode's tools down the left, and a hint when the mouse rests on one.*
  - [ ] *Icons on the buttons; bones drawn in front of the parts.*

## A third kind of game: open world, and physics

- [ ] A tutorial series in an open-world style (as in Assassin's Creed or
  Pokémon Scarlet): the hero moves anywhere, on X and Z, with W, A, S and
  D, and jumps; the camera moves with the arrow keys. With 2D, and 3D on
  tiles, that's three kinds of game, each its own series, going into much
  more detail, every small step shown.
  - [x] *Physics for an open world (1.75.0): shapes solid where their
    triangles are (ramps, hills made in Blender, arches), slopes and
    steps, rays, shapes that tumble (crates that tip, balls that roll),
    water that holds up what floats, and fluids that pour.*
  - [x] *More physics (1.76.0): a hero shaped like a capsule
    (`set_capsule`), cylinders that roll, joints (pins, hinges with
    motors and limits, ropes) for doors, lanterns and wheels, cloth
    (flags, curtains, capes) and shapes that shatter.*
  - [x] *What playing it found (1.77.0): a hero no longer thrown up by
    crates it runs into, nor stepping back onto a box in the air; finer
    drops (`set_drop_size`) that a hero jumping in doesn't fling out;
    water's current (`set_current`), and a waterfall into the pond.*
  - [x] *Glass that breaks into shards (1.78.0), cracking out from where
    it's hit (`set_shards false` for blocks); capes pulled free, not
    stretched, when caught; ramps walked up again.*
  - [x] *Water that ripples and glints (1.79.0), shapes that melt into
    fluid and ground that soaks it up, and hundreds of crates at speed.*
  - [x] *Fluids that look like water (1.80.0), one smooth surface round
    their drops, and drops that cling to each other and to a finger.*
  - [ ] *Your `play.cby` is the seed of it: Majd the Boy walking and
    running (Shift, from 1.31.0), a phoenix on his shoulder, coins to
    collect.*

## The language and its tools

- [x] What writing Kiln asked of the language (1.69.0): `?:`, defaults
  for fields (`int Legs = 4`), and `.copy` made by Cabby for structs and
  objects, a field at a time.
- [x] Generics (1.70.0): `object stack<T>`, `T lesser<T> T A, T B`.
- [x] Enums whose cases carry data, taken apart by `switch` (1.71.0).
- [x] Enums carrying data made for types, `enum option<T>` (1.73.0).
- [x] Borrowing that tells `Parts[I]` from `Parts[J]` as it runs
  (1.74.0).

- [x] C files of your own, seen by Cabby without making a library first:
  `use local mylib` with `mylib.c` beside `mylib.hby`.
  - [x] *The interpreter compiles it to a `.so` (kept, and made again
    only when the `.c` changes) and loads it; `cabby -c` compiles it into
    the program. Done (1.35.0): kept in `~/.cache/cabby` (or
    `$CABBY_CACHE`); flags in `mylib.link`; manual chapter 33.*
  - [x] *Built ahead of time, beside its header: `libcabbymylib.so`
    (for the interpreter) and `.a` (for `-c`), found by `use local`
    without `CABBY_LIB` (1.133.0).*
- [x] Libraries written in Cabby, compiled once, used from the
  interpreter and the interactive session at compiled speed: a library
  for Project X, used again in Project Y while trying things out.
  - [x] *`cabby -c --library`: a library built from Cabby code, loaded
    as a native library is. Begun (1.133.0): its free functions of
    numbers, `bool`, `char` and `str`, each given a C function and
    wrapped in its header; the interpreter, the interactive session and
    compiled programs run them compiled (manual chapter 33).*
  - [x] *Lists, structs and objects across: the interpreter's values and
    the compiled code agreeing on how data is laid out; a library's
    types and methods in its header; a panic inside it caught by `else`.
    Done (1.134.0): `extern cabby`, a function taking and giving Cabby's
    own values as compiled code lays them out; the header's structs,
    enums and constants as written, and each object one holding the
    library's own, its methods calling the library's.*
  - [x] *Lookups, objects made from others or into others, and lists of
    a library's objects. Done (1.136.0): a lookup made again on the other
    side by the runtime's own lookups; the header's objects made from
    each other as the library's are, each method the one of what the
    object is, each dropped as what it is; a list of its objects as a
    list of their addresses.*
  - [x] *Objects of other libraries' (json's), one made from more than
    one, and a list of its objects lent for changing. Done (1.140.0):
    another library's object with a C node to share (json's shared_node
    and adopt) crosses by it, held on each side; the header's objects all
    made from one holding the library's own, so one made from two holds
    one; a list lent for changing made the header's ones again as it
    comes back.*
- [ ] WebAssembly on the Mac: wasi-sdk (arm64-macos) into `~/tools`, then
  `xattr -dr com.apple.quarantine ~/tools/wasi-sdk-*`; `make wasm`.

## Tools written in Cabby

- [x] The main Linux command-line tools, made again in Cabby, each a
  small program (and a tutorial): `cp`, `mv`, `rm`, `ls`, `cat`, `grep`,
  `find`, `wc`, `head` and `tail`; and `scp`, copying over SSH.
  - [x] *`cat`, `head`, `tail` and `wc`. Done (1.61.0, tutorials 149 to
    152, Part XX of the manual).*
  - [x] *`grep`. Done (1.62.0, tutorial 153).*
  - [x] *`ls` and `find`. Done (1.63.0, tutorials 154 and 155).*
  - [x] *`cp`, `mv` and `rm`. Done (1.64.0, tutorials 156 to 158).*
  - [x] *`scp`, copying over SSH. Done (1.140.0, tutorial 160): the ssh
    library (libssh's) first, its host keys checked as OpenSSH checks
    them, then scp made with it (`-rpqv -P`), a new host asked about, a
    changed one refused, a password typed unseen.*
- [x] A terminal emulator: a window that runs a shell (through a
  pseudo-terminal), with the colors, cursor movement and screen-clearing
  a terminal program expects; in a gui window, and with `use tui` inside
  another terminal too, as `tmux` runs.
  - [x] *Cabemu (cabby-lang/cabemu), in cabbar's look: each command a
    card, the input line apart. Pseudo-terminals (`in_terminal`), text
    typed as text (`on_text`) and the clipboard: 1.86.0.*
  - [x] The input card kept for a program that marks its prompt (OSC
    133, as Cabemu's bash does): Cabby's REPL marking its own, and a
    shell over ssh whose `.bashrc` has the marks (Cabemu offering the
    line), each line sent to it a command with its own time, the session
    round them. Full-screen programs (vim, top) stay in the output card.
    *Done (1.134.0): Cabemu's sessions, cabby-lang/cabemu.*
- [x] A chord chart generator, written entirely in Cabby: a chord's name
  (G, Am7, D/F#, Cadd9...) to its diagram (the strings and frets, the
  fingers, open and muted strings, a barre, the fret it starts at),
  several shapes for each, other tunings and capo; a song's chords as a
  sheet of charts, printed or saved (PDF, PNG, SVG). For music students.
  *CabChord (cabby-lang/cabchord), on the desktop and Android.*
- [x] A guitar tuner and a metronome, written entirely in Cabby, on the
  desktop and as Android apps, in the suite's look. The tuner: the
  microphone heard, its note and how far off it is (cents), standard
  tuning and others, a string at a time or any note; the needle steady,
  not jumping. The metronome: tempo (tapped in too), beats to a bar, the
  first beat marked, subdivisions, sounds to choose, and a light for each
  beat; its timing exact (the sound library's own clock, not timers).
  The tuner needs recording sound (the sound library on Linux and a Mac,
  and on Android, below). For music students. The model: Soundcorset's
  tuner and metronome (Android), Thomas's favourite. *CabTune
  (cabby-lang/cabtune), on the desktop and Android; its needle steadied
  (Cabby 1.124.0).*

## Bigger programs in Cabby

In this order: each one shows what Cabby still lacks, and the language
grows to meet it.

- [x] Cabpatch (first called Cabman), a tiling window manager for Wayland,
  in its own repository (cabby-lang/cabpatch): light and quick, with
  very simple animations (a window sliding to its place, a fade), but
  everything a tiling window manager needs (tiling, workspaces, floating
  windows, fullscreen, several screens, keys of your own).
  - [x] *Cabby programs and scripts as its widgets (a bar, a clock, a
    launcher) and its settings: a settings window, which most tiling
    window managers lack, changing what's on screen as it's changed.
    Done (1.134.0): `use widgets` and `cabpatch.widget` (Cabpatch's
    clock, month, note and system, and your own), Cabsettings' Widgets
    page; and Cabpatch Home's widgets on a phone, a search bar for CabWeb
    among them.*
  - [x] *What it asks of Cabby (1.81.0): a C library of the system's
    (`extern library "wlroots-0.19"`); callbacks C keeps (a listener's
    `notify`, a struct's field); structs as C lays them out, `offsetof`,
    and a struct found from a field inside it; C's text as a `str`
    (`addresses.text`); and `cabby bind`, a library's headers written as
    Cabby declarations, each place checked by a C compiler.*
  - [x] *wlroots' own bindings and a `wayland` library in Cabby (its
    lists and signals as handlers); a way for scripts to talk to it (a
    socket, as Sway's `swaymsg`): `cabpatch msg` (1.81.1, and Cabpatch's
    first milestone: it tiles, focuses, has workspaces and keys, tested
    headless with real windows).*
  - [x] *A settings script run at start (config.cby), and bars
    (layer-shell: Waybar, fuzzel).*
  - [x] *Several screens, animations (Cabpatch's own), and rules for
    windows.*
  - [x] *cabbar, a bar for it in Cabby, in one look (cabby-lang/cabbar):
    gui windows as panels (1.82.0), then the bar, launcher, calendar,
    control centre, notifications and keybinding help (popups that grow
    and shrink, sliders dragged: 1.84.0; SVG icons for its launcher, and
    the Wi-Fi's name without a scan: 1.85.0). Since: its workspace
    carousel (each workspace's snapshot) and an on-screen keyboard (the
    keyboard still being tried out), screenshots, alarms.*
  - [x] *Its first run: Minimal or Cabby style, and a short tutorial
    (a few slides, skippable).*
  - [ ] Accessibility: a desktop a screen reader's user can use, from
    one setting in config.cby (12 December 2026).
    - [x] *`cabpatch.accessibility true`: Orca started, programs asked to
      be readable (the accessibility bus, GNOME's toolkit-accessibility,
      QT_ACCESSIBILITY, ACCESSIBILITY_ENABLED), a sound when the desktop's
      ready, no animations.*
    - [x] *Orca's own keys: Cabpatch as org.freedesktop.a11y.Manager
      (KeyboardMonitor), passing keys to it and keeping those it grabs.*
    - [ ] *The mouse's place, for the reader (PointerLocator).*
    - [x] *A canvas read part by part (Cabby's gui, 1.88.0): `C.part`,
      with its role, name, state and place, and `focus_part` for which
      has the keys, given to AT-SPI as the widgets are.*
    - [ ] *cabbar's bar, launcher, control centre and notifications said
      part by part; then Kiln and Music Bus.*
    - [ ] *High contrast, larger text and cursor, sticky and slow keys,
      and a magnifier.*
- [x] CabRider, a file browser in Cabby for Cabpatch (cabby-lang/cabrider),
  in cabbar's look: cards with the wallpaper between them, a path bar with
  back and forward, folders first, a search through every folder below,
  network drives in one floating card, no close button and no
  preferences. *See-through windows and what its canvas needs (1.83.0);
  its first milestone. Renaming, dragging, drives' passwords, and every
  program's Open and Save dialogs (cabrider --choose, through Cabpatch's
  portal and Cabby's own ask_open_file, 1.116.0) since.*
  - [x] *Files shown as they look: photos, PDFs' first pages, office
    documents' own pictures, text, a picture from a video, and a sound's
    waveform (sound.levels, picture_fitted, and videos on Android:
    1.138.0).*
  - [ ] *Videos played in its preview card.*
  - [x] *On Android, for SMB drives above all: an `smb` library (libsmb2,
    a small C SMB client, built in) connecting to them directly, as GIO
    does on Linux; files copied between the phone and a drive both ways,
    with their progress; Android's "All files access".*
- [x] A web browser, and a server, both in Cabby: the browser syncs its
  settings, bookmarks, history and passwords with the server, on your own
  computer, so every computer has the same.
  - [x] *The browser: Cabby's own window, tabs and settings round an
    engine that draws web pages (WebKitGTK, through `extern`); a page
    drawn by Cabby's own code is far off.*
  - [x] *The server: HTTP(S), an account, and the passwords encrypted
    before they leave the browser (a real cryptography library, such as
    libsodium, not one of our own).*
  - [x] *Cabweb (cabby-lang/cabweb) and cabweb-sync: bookmarks that
    can be reordered, syncing through your own server (reached anywhere
    by Tailscale), on Linux, the Mac and Android.*
  - [x] Tabs remembered between sessions: Cabweb opening again with
    the tabs it had (29 December), each loaded as it's looked at.
- [x] A tiling window manager in a terminal (as `tmux` and `dvtm` are), for
  SSH sessions: panes, each a shell through a pseudo-terminal, sharing
  Cabman's tiling and its settings; the terminal emulator (in "Tools
  written in Cabby") is half of it.

*CabMux (cabby-lang/cabmux), the terminal tiling window manager above,
got far; to be come back to.*

## The suite: done, and still to come

The programs round Cabpatch, each in its own repository under
cabby-lang, in one look, most on the desktop and Android alike.

- [x] CabMail (email, staying with the mail provider), CabLife (a
  calendar, a household's, with alarms), CabView (photos), CabRead
  (PDFs), CabText (text), CabBus (a DAW), CabStave (sight-reading),
  CabApp (a software centre), Cabsettings, Cabgreet (a login screen).
- [x] On Android: Cabpatch Home (the home screen), CabMessage (texts,
  which can be the phone's own messages app), CabCall (calls, with
  its own call screen, below), CabInstall (installs an .apk from
  CabRider), and CabRider's network drives, photos fetched on demand.
- [x] CabMessage and CabCall on the desktop too (29 December, 1.127.0):
  the phone linked over the Wi-Fi with a code, no server between; its
  texts read, sent and told of, its calls and contacts, a call started
  on it, and who's ringing it shown. CabRider's Trash emptied, and
  Cabpatch Home's dock arranged, the same day.
- [x] CabCall's own call screen (29 December, 1.128.0): the phone's
  default phone app, Android's calls handed to it; ringing, Answer and
  Decline (over the lock screen too); going, Mute, Keypad, Speaker,
  Hold, Swap and Hang up. Android as Cabby as it can be, and the design
  and workings there already for a phone that runs Linux.
- [x] A notification's click doing something (opening CabMessage at the
  text, CabCall at the call), and its buttons (Reply, Call back), on the
  desktop and in Cabpatch's notification centre.
- [ ] Cabpatch Home's own view of recent apps (parked, to think about).
- [ ] A digital assistant app.
  - [x] *CabAsk, begun (29 December): offline by default (the time,
    timers, alarms, CabLife's calendar, texts and calls asked first,
    apps, the volume, brightness and torch), Gemini for the rest; heard
    with the phone's own speech recognizer, or Whisper; the phone's
    assistant, opened by holding Home (Cabby 1.132.0).*
- [ ] A Latin conversation companion that keeps track of what you know
  (later Ancient Greek and Old English), to read ancient texts more by
  feel.
  - [x] *Cabtalk, begun (29 December): Gemini or your own model,
    restored classical pronunciation with elision shown and said, your
    Latin put right, the words you know kept; on the desktop and a
    phone.*
- [ ] A drum machine for teaching and practice (CabDrum), on the desktop
  and a phone: beats to play along with (rock, shuffle, swing, bossa,
  waltz ...), a count-in, a big beat counter, a tempo that rises as you
  practise, a drum muted for the student to play; patterns of steps to
  change or make; working with CabBus (its beats as MIDI and WAV, and
  CabBus opening them as a drum track).
  - [x] *What it asks of Cabby (1.131.0): `sound.sequencer`, every hit
    played by the mix at its exact moment, and a drum kit of Cabby's own
    for a phone, which has no SoundFont.*

## Further off

- [ ] Android.
  - [x] Programs built as apps (`cabby -c --android`): the runtime, gui,
    game, files, secrets, networks and emails, tested in the emulator.
  - [x] A web view for Cabweb (Android's WebView, from the gui library).
  - [x] Notifications (through the app's activity) and sound (AAudio).
  - [x] The camera (permission asked at runtime).
  - [x] Recording sound (and its pitch, for a tuner), #178.
  - [x] Signing for release (a key of one's own), and an app's version.
  - [ ] The Play Store's format (.aab).
  - [ ] Cabpatch Home: a recent apps view of its own (27 December 2026),
    to think more about. *Android keeps the recents button (and the
    swipe up and hold) for the phone maker's own launcher, so a home
    screen can't take it over; Home's view would open from Home itself (a
    swipe, say), listing the apps used last (UsageStatsManager, once the
    person allows usage access), each tapped to go back to it.*
- [ ] Microcontrollers.
- [ ] Cabby on Docker, reached through a web browser.
- [ ] CabOS (31 December 2026, a thought experiment): the Cabby suite as
  a Linux distro. Its board: https://claude.ai/artifact/UDwvDrQoA2DjUtUELPzXru
  - *The base: Debian stable, for the kernel, drivers, graphics and
    security updates. A stable, slow-moving base means a new bug is far
    more likely to be Cabby's than the base's (on Arch, a rolling base
    can bring bugs of its own that look like ours). On top, the Cabby
    layer: CabGreet, Cabpatch, CabBar, CabSettings, CabApp and the apps.*
  - *Its package manager, cab, from GitHub directly: each repo carries a
    manifest (cab.cby: its version, what it needs, `cabby >= 1.136` and
    the system's packages by `cabby --missing`'s names, and how it's
    built); one registry repo lists each package's repo and each
    version's commit and checksum, so a rewritten tag changes nothing.
    It builds from source, or takes the binary CI already builds.*
  - *Dependencies stay shallow: each app carries Cabby's runtime, so it
    needs the Cabby it was built with and a few system libraries, little
    else. The newest version meeting every minimum is chosen (no solver
    needed); when Cabby updates, everything built with it is rebuilt.
    Versions sit side by side (/cab/store/name/version, a "current"
    link), so an update is undone by switching back.*
  - [ ] 1. cab on Debian machines, replacing cabby-update.sh and the rest.
  - [ ] 2. A cabos package: Debian's base, cab's layer, Cabpatch's first run.
  - [ ] 3. A live, installable USB image (Debian's live-build).
  - *Still open: Debian stable or testing; binaries, source or both;
    whether cab is written in Cabby itself.*
- [ ] *The name: cabby.readthedocs.io is EclecticIQ's Cabby, a Python
  client for TAXII (sharing cyber-security data), years old. A different
  field: no need to rename. A trademark search would settle it, if ever
  wanted.*
