# Cabby for Android

A Cabby program can be built as an Android app: a `.apk` to put on a phone.

    cabby -c hello.cby --android

That makes `hello.apk`, which runs on phones (arm64) and in Android's
emulator (x86_64). The app's name on the phone is the file's name
(`Hello`). Its id is `org.cabby.hello`. Both can be given:

    cabby -c cabmail.cby --android --app-name CabMail --app-id org.cabby.cabmail

If there's a picture beside the program with its name (`hello.png`, square,
192×192 is plenty), that's the app's icon. Otherwise it's Cabby's cabbage.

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
   `lib/android`, and `make install` (or the packages) installs them with the
   rest.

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
- **Notifications.** `desktop.notify` shows one in the phone's
  notifications, in a channel of the app's own. The first time, Android
  13 and later ask whether the app may; until it's allowed, `notify`
  says no. Touching one opens the app.
- **Sound.** The sound library plays through the phone's own sound
  (AAudio): sound files, music, notes and MIDI. Recording isn't there
  yet.
- **What it prints** goes to Android's log. To read it while the app runs:

      adb logcat -s cabby

- **Not there on a phone yet:** the camera, recording sound, and the web
  library's pages (Cabweb's, which need Android's own WebView). Not there
  at all: other programs (processes, the shell), D-Bus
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
