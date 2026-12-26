# Installing Cabby as a package

Each script builds a package from this folder, for the version in
`version.h`, so the system's package manager can install it, upgrade it
and take it away again. Debian's and Arch's are numbered with when the
newest commit was made, too (`1.115.0+202612261430`,
`1.115.0.202612261430`), so a package built from newer code is always
newer to apt and pacman, even from a clone with no history. They're run from anywhere, and leave what they
make in an `out` folder next to them.

| System | Build it with | Install it with | Remove it with |
|---|---|---|---|
| Arch | `packaging/arch/build.sh` | `sudo pacman -U packaging/arch/out/cabby-*.pkg.tar.zst` | `sudo pacman -R cabby` |
| Debian | `packaging/debian/build-deb.sh` | `sudo apt install ./packaging/debian/out/cabby_*.deb` | `sudo apt remove cabby` |
| Mac | `packaging/homebrew/build-tap.sh` | (it installs it too) | `brew uninstall cabby` |

Everything goes under `/usr` (Arch and Debian) or Homebrew's own folders
(the Mac):

- `cabby` itself
- the headers, runtime and libraries, in `lib/cabby`
- the manual and tutorials, in `share/doc/cabby`
- the Vim files, in `share/vim/vimfiles`, which Vim finds by itself on Arch
  and Debian. On a Mac, add the line the install prints to `~/.vimrc`.
- on Arch and Debian, the file icons and the `.cby` and `.hby` file types

## Arch

`build.sh` needs `base-devel`. It makes the source tarball, fills in the
`PKGBUILD`'s version, and runs `makepkg`. `makepkg` builds Cabby and runs
the program and tutorial tests (`--nocheck` skips them). Anything given to
`build.sh` goes to `makepkg`: `packaging/arch/build.sh -i` installs the
package as well.

The `PKGBUILD` also works on its own, next to a `cabby-X.Y.Z.tar.gz` with a
`cabby` folder inside (as the release tarballs have).

## Debian

`build-deb.sh` needs what building Cabby needs, plus `dpkg-dev`:

    sudo apt install build-essential dpkg-dev pkg-config libffi-dev clang

A library is only in the package if what it's built with was installed
when the package was built. For all of them:

    sudo apt install libsdl3-dev libsdl3-ttf-dev libgtk-4-dev libwebkitgtk-6.0-dev \
        libavformat-dev libavcodec-dev libswscale-dev libswresample-dev

`build-deb.sh` says at the end which libraries it left out, and what to
install for each. Then a program using one says so too, when it's run or
compiled.

The package's dependencies come from what it's linked with:

- **Depends:** libffi, and clang for `cabby -c`.
- **Recommends:** SDL 3, GTK 4, WebKitGTK and FFmpeg, if they were
  installed when it was built, and SQLite, OpenSSL, curl and libsecret
  (the desktop's keyring, which Cabweb keeps its passwords' key in). The libraries that use them are
  only loaded when a program asks for them.
- **Suggests:** the rest (PostgreSQL, eSpeak NG, CUPS, BlueZ,
  NetworkManager for VPNs).

For `cabby -c --wasm` (compiling for a browser, `wasm/README.md`), run
`make wasm` first: the package then takes in the runtime for WebAssembly
too (`/usr/lib/cabby/wasm`).

For `cabby -c --android` (apps for a phone, `android/README.md`), install
Android's SDK and NDK once, as its "What it needs" says. Then
`build-deb.sh` (and Arch's `build.sh`) runs `make android` itself and the package has the runtime
for Android (`/usr/lib/cabby/android`). SDL 3, OpenSSL, curl and SQLite
for Android are kept in `build/android`, so only the first time is slow.
Without the SDK, it says at the end that Android isn't in the package.
`CABBY_ANDROID=0 packaging/debian/build-deb.sh` leaves it out even with
the SDK installed. (The Arch and Mac packages are built from a
fresh copy, without it: there, `CABBY_LIB` points `cabby` at a folder
where `make wasm` was run.)

## Mac

`build-tap.sh` needs Homebrew. It makes the source tarball and a formula
for it, `out/cabby.rb`, and puts the formula in a tap of its own,
`cabby/local`. Then it installs Cabby from there and runs the formula's
test, which runs a program and compiles it.

- SDL 3 comes with it.
- FFmpeg and GTK 4 are optional:
  `brew reinstall cabby/local/cabby --with-ffmpeg`.
- `--no-install` only makes the formula.
- `brew untap cabby/local` takes the tap away again, after
  `brew uninstall cabby`.

Compiling with `cabby -c` uses the clang of Apple's Command Line Tools
(`xcode-select --install`).

On a Mac with an Apple processor, it uses the Homebrew for that processor
(`/opt/homebrew`), and builds for it even from a terminal opened with
Rosetta. An Intel Homebrew (`/usr/local`) on such a Mac would build an
Intel Cabby against the Apple processor's libraries, which can't be
linked, so it says so instead.

## Without a package

`sudo make install` still works on all three, into `/usr/local`, and
`sudo make uninstall` takes it away (README §14).

Moving from `sudo make install` to a package: run `sudo make uninstall`
first. `/usr/local/bin` comes before `/usr/bin` on the path, so the Cabby
installed by hand stays the one `cabby` runs, at its old version, however
new the package is (`build-deb.sh` warns when it finds one).
