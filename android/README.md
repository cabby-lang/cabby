# Cabby for Android

A Cabby program can be built as an Android app: a `.apk` to put on a phone.

    cabby -c hello.cby --android

That makes `hello.apk`, which runs on phones (arm64) and in Android's
emulator (x86_64). The app's name on the phone is the file's name
(`Hello`). Its id is `org.cabby.hello`. Both can be given:

    cabby -c cabmail.cby --android --app-name CabMail --app-id org.cabby.cabmail

If there's a picture beside the program with its name (`hello.png`, square,
192×192 is plenty), that's the app's icon. Otherwise it's Cabby's cabbage.

A phone has no command line, so a file comes to an app as "Open with"
does it (from Files, Downloads, a mail). `--app-opens` names the kinds of
file it's offered for, and the file comes to the program as its first
argument (`Argv[1]`), as a file named on a computer's command line does:

    cabby -c cabread.cby --android --app-opens "application/pdf"
    cabby -c cabview.cby --android --app-opens "image/*"

(The file is copied into the app's cache first: another app's file is
lent, not a path. Opened while the app is running, the app starts again
with it.)

`--app-shared` puts the app in Android's Share list for those kinds of
file (a photo shared from Photos, a PDF from a mail): one or several at
once, each an argument (`Argv[1]`, `Argv[2]` ...), copied in the same way.
A file browser takes any (CabRider, to save what's shared somewhere):

    cabby -c cabrider.cby --android --app-shared "*/*"

`--app-home` makes it a home screen: offered when Home's pressed, and
choosable as the phone's own (Settings, Apps, Default apps, Home app). It
sees every app with a launcher icon (`desktop.apps`), may take one off
the phone (asked first), pull the status bar down, and read whether Wi-Fi
and Bluetooth are on:

    cabby -c cabhome.cby --android --app-home --app-name "Cabpatch Home"

Its version is 1.0.0 unless it's given: `--app-version 1.2.3`. Android
compares versions by a number made from it (10203), so each must be higher
than the last for one to install over it.

### Signing it for release

An app is signed with the computer's debug key unless it's built with
`--release`. A release is signed with a key of your own, which every later
version must be signed with too, so keep it, and its password, safe. Make
one once:

    keytool -genkeypair -keystore ~/android-release.keystore -alias release -keyalg RSA -keysize 4096 -validity 10000

Then build with it. `$CABBY_ANDROID_KEY_ALIAS` names the key if it isn't
`release`, and apksigner asks for the password:

    CABBY_ANDROID_KEYSTORE=~/android-release.keystore cabby -c cabmail.cby --android --release --app-version 1.0.0

That's the app to share, or to put in a store that takes `.apk` files
(F-Droid, or your own). Google Play wants an `.aab` instead, which isn't
made yet.

## What it needs

Android's own tools, once.

1. **Java and cmake.** On Debian: `sudo apt install default-jdk-headless cmake git`.
   On Arch: `sudo pacman -S jdk-openjdk cmake git`.
2. **The Android SDK's command-line tools.** Get "Command line tools only"
   from <https://developer.android.com/studio#command-line-tools-only>.
   Unpack it so that `~/Android/Sdk/cmdline-tools/latest/bin/sdkmanager` is there.
3. **The parts Cabby uses**, with that sdkmanager:

       ~/Android/Sdk/cmdline-tools/latest/bin/sdkmanager "platform-tools" \
           "build-tools;35.0.0" "platforms;android-35" "ndk;27.2.12479018"

4. **Cabby's runtime built for Android.** In the cabby folder:

       make android

   This builds SDL 3 from its source (fetched with git), then Cabby's runtime
   and its gui and game libraries for both kinds of processor. It puts them in
   `lib/android`, and `make install` installs them with the rest. If you
   install Cabby as a Debian package, `packaging/debian/build-deb.sh` runs
   `make android` itself when the SDK is there, and the package has them.

Cabby finds the SDK in `~/Android/Sdk`, or wherever `$ANDROID_HOME` says. It
finds the NDK in the SDK's `ndk` folder, or wherever `$ANDROID_NDK_HOME` says.

An app is signed with the computer's debug key, `~/.android/debug.keystore`.
Cabby makes one with Java's keytool the first time, as Android Studio does.
A phone accepts an app signed this way when it's installed by hand. The same
key must sign every version of an app for one to install over the last.

## Putting it on the phone

Either of these:

- **Over USB.** On the phone, turn on Developer options (tap Settings →
  About phone → Build number seven times). Then turn on USB debugging under
  Settings → System → Developer options. Plug the phone in and run:

      ~/Android/Sdk/platform-tools/adb install -r hello.apk

- **As a file.** Copy `hello.apk` to the phone (a cable, a cloud folder, an
  email to yourself) and open it there. Android asks once to allow apps
  from wherever it was opened.

## What's different on a phone

- **One window, the whole screen.** A program's main window fills the screen,
  turned whichever way the phone is. `set_size` has no effect. Menus,
  drop-downs and dialogs are drawn inside it, as everywhere.
- **Sizes are in points, as on a computer.** The phone's screen scale
  (2.5–3 on most phones) makes them the same size to the eye. A touch is a
  click.
- **Typing.** A text box brings up the phone's keyboard when it's touched.
  Back is Escape.
- **Its own folder.** A program starts in the app's own folder, which is
  also `$HOME`. `files.write "notes.txt", ...` keeps a file there, and it's
  still there the next time the app opens. Android empties the cache
  (`$TMPDIR`) when it wants.
- **PDFs.** `use pdfs` is Android's own PDF renderer (phones don't have
  Poppler): pages drawn, and their sizes. A page's text, finding words and
  its links come from Android 15 on (before that, "" and empty lists). A
  document's title, author and contents aren't given: "" and an empty
  list.
- **Videos.** `use videos` is Android's own reader
  (MediaMetadataRetriever), phones having no FFmpeg: a video's size,
  length and frame rate, whether it has a picture and sound, and a
  picture from any moment in it (`picture_at`, `picture_fitted`), the
  right way up. Playing one in a window, and saving its sound, aren't
  there yet.
- **Databases.** The databases library's SQLite is built for Android
  with the rest (`make android`) and put in the app of a program that
  uses it (Android's own SQLite isn't one apps can load). PostgreSQL
  isn't there.
- **Notifications.** `desktop.notify` shows one in the phone's
  notifications, in a channel of the app's own. The first time, Android
  13 and later ask whether the app may; until it's allowed, `notify`
  says no. Touching one opens the app.
- **Alarms.** `desktop.set_alarm` is Android's alarm clock: at its time
  the phone's woken, the app opened over the lock screen with the alarm
  tone playing, and `desktop.alarm_ringing` says which (desktop.md,
  "Alarms").
- **Sound.** The sound library plays through the phone's own sound
  (AAudio, or OpenSL ES before Android 8.1): sound files, music, notes and MIDI; and records from its
  microphone (Android asks first, as the first recording starts), its
  pitch heard as a tuner hears it. Only a program that records
  (`sound.record`) asks for the microphone; one that just plays doesn't.
- **Web pages.** `use web` after `use gui` is the phone's own WebView,
  laid over the window where the page's place is: the same `web.view` as
  on a computer, so Cabweb's code is the same. A view can't be drawn
  over, so it's hidden while the window shows a menu or a dialog of its
  own. Downloads go to the phone's Downloads, through Android's download
  manager. Not as on a computer: a private session can't keep its
  cookies apart (all of an app's pages share one store; a private one's
  pages keep nothing in their cache), there's no proxy, and
  `playing_sound` is always false.
- **The camera.** `camera.cameras` are the phone's, by Android's ids
  ("0", "1"), named for the way they face ("Back camera"). Their
  pictures come upright, as the phone is held, and the front camera's as
  a mirror shows. Settings: `brightness`, `auto_exposure` and `torch`.
  The first time one's opened, Android asks whether the app may.
- **Permissions.** An app that uses web pages or the camera asks for the
  camera (and for pages, the microphone and location) only when it's
  used, as Android asks.
- **What it prints** goes to Android's log. A program's test hooks (an
  environment variable ending in `_TELL` or `_PRINT`, such as CabRead's
  `CABREAD_TELL`) can be given as it's started: `adb shell am start -e
  CABREAD_TELL 1 -n org.cabby.cabread/org.cabby.app.CabbyActivity`. Other
  names can't, so nothing else is changed from outside. To read it while the app runs:

      adb logcat -s cabby

- **Other programs.** The processes library runs them as on a computer,
  by the phone's own shell (`/system/bin/sh`, with Android's toybox
  commands: `ls`, `cat`, `grep`, `uname`...). There's no other app's
  program to start, and no `cabby` there.
- **One window.** A phone shows one at a time, the whole screen:
  `gui.one_window` is true, so a program that would open another window
  (a private one, a second document) does it in the one it has.
- **Every file.** An app built with `--app-all-files` (a file browser)
  may see every file on the phone, not just its own folder: Android
  asks the person in its settings as it first starts. Its files are in
  `/storage/emulated/0` (Download, Pictures, DCIM, Music...).
  `desktop.open` gives a file to whichever app the phone opens it with.
  An `.apk` goes to CabInstall instead, if it's on the phone, or else
  opens its folder in the phone's own Files app, where a tap installs it:
  Play Protect blocks an app from outside the Play Store that sees every
  file and may install apps, with no way past, so a file browser doesn't
  ask to.
- **Speech.** `speech.say` and a speaker's `save` use Android's own
  text-to-speech, eSpeak NG's engine first if it's installed (it has
  Latin and Ancient Greek, as espeak-ng does on a computer);
  `speech.can_speak_language "la"` says whether there's a voice for it.
  Hearing a recording (`speech.listener`, whisper.cpp) is a computer's
  only; on a phone, `speech.start_hearing` hears what's said as it's
  said, with the phone's own speech recognizer.
- **The assistant.** An app built with `--app-assist` (CabAsk) can be
  the phone's digital assistant app (Settings, Apps, Default apps), and
  is then opened by holding Home (or the assistant's gesture or button).
  `desktop.ask_default "assistant"` opens that page.
- **The phone app.** An app built with `--app-dialer` (CabCall) is
  listed in Android's Default apps as a phone app. Chosen, it's an
  InCallService: Android hands it each call and shows no call screen of
  its own, so the app draws one (`calls.in_call`, `calls.answer`,
  `calls.hang_up`...). A ringing call brings it up over the lock screen,
  with a full-screen notification that has Answer and Decline, and the
  screen goes off near the ear during a call.
- **A computer linked.** An app built with `--app-link` (CabMessage,
  CabCall) keeps a service in the foreground, with a notification, while
  its link is on: a computer on the same Wi-Fi reaches the phone's texts,
  calls and contacts through it (`lib/phonelink.md`). It answers only
  addresses on the network at home, and only what's locked with the key
  given to the computer while linking.
- **An installer.** An app built with `--app-installer` (CabInstall, in
  CabRider's repository) is offered for an `.apk`, which comes to it as
  its first argument; `desktop.read_package` reads it and
  `desktop.install` hands it to Android's installer. It may do that and
  little else: it has no network (an app that could fetch an app and
  install it is what Play Protect blocks), and it sees only the file it's
  handed.
- **Network drives.** The shares library reaches SMB shares (a NAS,
  Windows, Samba) directly, with libsmb2 built into the app.
- **Fingers.** A tap is a click. A canvas with `on_pan` scrolls with a
  swipe (and flings), one with `on_pinch` zooms with two fingers, and
  one with `on_hold` hears a long press
  (gui.md, "Fingers").
- **The home screen.** `desktop.add_to_home` pins a page there (Android
  asks first): tapped, it opens the app with its address. A program that
  asks `desktop.next_opened` now and then is told of one tapped while it
  runs; one that doesn't is started again with it.
- **Not there at all:** D-Bus
  and the desktop's parts, and C libraries of the computer's
  (`extern library`). A call to one of these says so when it's made (a
  panic: "… isn't here (on Android)"). The program still builds.

## How it works

The program is compiled for Android with the NDK's clang, as a library
(`libmain.so`). Cabby's runtime and the gui library are linked into it,
built for Android by `make android` (`tools/build-android.sh`).

SDL 3's activity starts it, with Cabby's small part of it in
`android/java/org/cabby/app/CabbyActivity.java`. The activity sets the
app's folders first, then calls the program's `main` on a thread of its
own, as a program's main is called on a computer. SDL draws the window
with OpenGL ES and hands on touches and keys.

The SDK's aapt2 makes the app around them, with its manifest (internet
access is allowed) and its icon. zipalign and apksigner finish it.

CI builds an app and runs it in Android's emulator on every pull request
(`tests/android`).
