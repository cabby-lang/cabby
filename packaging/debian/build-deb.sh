#!/usr/bin/env bash
# Builds Cabby's Debian package (.deb) from this folder, for this
# computer's processor, then: sudo apt install (the .deb it says)
#     packaging/debian/build-deb.sh
# It needs what building Cabby needs (build-essential, libffi-dev, clang,
# pkg-config, and the -dev packages of SDL 3, GTK 4, WebKitGTK and FFmpeg
# for what uses them), and dpkg-dev, for dpkg-shlibdeps. A library whose
# -dev package isn't installed is left out of the package: it says which
# at the end.
#
# With Android's SDK and NDK installed (android/README.md), it builds
# Cabby's runtime for Android too (make android, here: SDL, OpenSSL and
# the rest are kept in build/android, so it's quick after the first time),
# and the package has it, for cabby -c prog.cby --android. CABBY_ANDROID=0
# leaves it out.
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VERSION=$(sed -n 's/.*CABBY_VERSION "\(.*\)".*/\1/p' "$ROOT/version.h")
# (with when its newest commit was made, in UTC, so a package built from
# newer code is always newer to apt, even before version.h goes up, and
# even from a clone with no history (--depth 1), whose count of commits
# was always 1: 1.115.0+202612261430; and the time it's built, when there
# are changes not committed yet; with no git, the time it's built)
if WHEN=$(TZ=UTC git -C "$ROOT" log -1 --date=format-local:%Y%m%d%H%M --format=%cd 2> /dev/null) && [ -n "$WHEN" ]; then
	VERSION="$VERSION+$WHEN"
	if [ -n "$(git -C "$ROOT" status --porcelain --untracked-files=no 2> /dev/null)" ]; then
		VERSION="$VERSION.$(date -u +%Y%m%d%H%M)"
	fi
else
	VERSION="$VERSION+$(date -u +%Y%m%d%H%M)"
fi
ARCH=$(dpkg --print-architecture)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
PKG=$WORK/cabby_${VERSION}_$ARCH

# for Android, where its SDK is: built here, in lib/android, which goes
# into the package with the rest
SDK=${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}}
ANDROID_NOTE=""
if [ "${CABBY_ANDROID:-1}" = 0 ]; then
	ANDROID_NOTE="left out (CABBY_ANDROID=0)"
elif [ -d "$SDK/ndk" ] || [ -n "${ANDROID_NDK_HOME:-}" ]; then
	echo "building Cabby's runtime for Android (make android)"
	if ! make -C "$ROOT" android; then
		ANDROID_NOTE="make android didn't finish: the messages above say why"
	fi
else
	ANDROID_NOTE="Android's SDK and NDK aren't installed here (android/README.md, 'What it needs')"
fi
# (only one built just now: an old one, from another Cabby, isn't packaged)
NO_ANDROID=()
[ -z "$ANDROID_NOTE" ] || NO_ANDROID=(--exclude='./lib/android')

# built afresh, for /usr
SRC=$WORK/src
mkdir -p "$SRC"
(cd "$ROOT" && tar cf - --exclude='./build' --exclude='./bench/build' --exclude='*.o' --exclude='./lib/libcabby*' \
	--exclude='./lib/*.link' --exclude='./lib/gtk.hby' --exclude='./lib/tgame.hby' --exclude='./lib/sdlgui.hby' \
	--exclude='./packaging/*/out' --exclude='./machine-results.txt' "${NO_ANDROID[@]}" .) | (cd "$SRC" && tar xf -)
make -C "$SRC" PREFIX=/usr -j"$(nproc)"
make -C "$SRC" install install-extras PREFIX=/usr DESTDIR="$PKG"
install -Dm644 "$SRC/LICENSE" "$PKG/usr/share/doc/cabby/copyright"

# what it needs: what the programs and libraries are linked with, and clang
# for `cabby -c`; the libraries that use SDL, GTK or FFmpeg are only loaded
# when a program asks for them, so what they're linked with is recommended
mkdir -p "$WORK/debian"
printf 'Source: cabby\n\nPackage: cabby\nArchitecture: any\n' > "$WORK/debian/control"
needs() {
	(cd "$WORK" && dpkg-shlibdeps --ignore-missing-info -l"$PKG/usr/lib/cabby" -O "$@" 2> /dev/null | sed -n 's/^shlibs:Depends=//p')
}
DEPENDS=$(needs "$PKG/usr/bin/cabby")
# (one at a time: a library built against something not from a package,
# SDL built by hand, say, is left out rather than spoiling the rest)
RECOMMENDS=$(for f in "$PKG"/usr/lib/cabby/*.so; do needs "$f" | tr ',' '\n'; done \
	| sed 's/^ *//; /^$/d; /^libc6 /d' | sort -u | paste -sd, | sed 's/,/, /g')
DEPENDS="${DEPENDS:+$DEPENDS, }clang"
RECOMMENDS="${RECOMMENDS:+$RECOMMENDS, }libsqlite3-0, libssl3 | libssl3t64, libcurl4 | libcurl4t64, libsecret-1-0, libpoppler-glib8t64 | libpoppler-glib8"
SIZE=$(du -sk "$PKG/usr" | cut -f1)

mkdir -p "$PKG/DEBIAN"
cat > "$PKG/DEBIAN/control" <<CONTROL
Package: cabby
Version: $VERSION
Architecture: $ARCH
Maintainer: Thomas Paul Whalan
Installed-Size: $SIZE
Depends: $DEPENDS
Recommends: $RECOMMENDS
Suggests: libpq5, espeak-ng, cups-client, bluez, dbus, xvfb, network-manager
Section: devel
Priority: optional
Description: a natively compiled, C-like programming language
 Cabby is tab-indented, with objects, multiple inheritance and ownership
 as Rust has it. It runs programs straight away (an interpreter, with an
 interactive session), or compiles them through LLVM. Its libraries cover
 files, windows, games, 3D, sound, videos, networks, email, databases,
 the desktop and more.
CONTROL

# the libraries left out, because what they're built with wasn't
# installed here: said where it's seen, at the end
LEFT_OUT=""
left_out() {
	if [ ! -f "$PKG/usr/lib/cabby/libcabby$1.so" ]; then
		LEFT_OUT="$LEFT_OUT    $2: sudo apt install $3\n"
	fi
}
left_out gui "windows (use gui)" "libsdl3-dev libsdl3-ttf-dev"
left_out game "games (use game)" "libsdl3-dev"
left_out world "3D (use world)" "libsdl3-dev"
left_out gtk "gtk windows (use gtk)" "libgtk-4-dev"
left_out web "web pages (use web: Cabweb)" "libwebkitgtk-6.0-dev"
left_out videos "videos (use videos)" "libavformat-dev libavcodec-dev libswscale-dev libswresample-dev"

# (only this one in out/: an older one beside it, picked by a wildcard,
# would install that Cabby instead)
mkdir -p "$ROOT/packaging/debian/out"
rm -f "$ROOT"/packaging/debian/out/cabby_*.deb
dpkg-deb --root-owner-group --build "$PKG" "$ROOT/packaging/debian/out/" > /dev/null
echo "built: $ROOT/packaging/debian/out/cabby_${VERSION}_$ARCH.deb"
echo "install it with: sudo apt install $ROOT/packaging/debian/out/cabby_${VERSION}_$ARCH.deb"
if [ -n "$LEFT_OUT" ]; then
	echo
	echo "note: these libraries aren't in this package, because what they're built with isn't installed here."
	echo "Install it, then run build-deb.sh again, for a package with them:"
	printf "$LEFT_OUT"
fi
if [ -n "$ANDROID_NOTE" ]; then
	echo
	echo "note: apps for Android (cabby -c --android) aren't in this package: $ANDROID_NOTE."
fi
# (a Cabby installed before by `sudo make install` is in /usr/local, which
# comes first: `cabby` would still be that one, whatever the package is)
if [ -e /usr/local/bin/cabby ]; then
	echo
	echo "note: /usr/local/bin/cabby ($(/usr/local/bin/cabby --version 2>/dev/null | head -1)) is from 'sudo make install',"
	echo "and is found before the package's /usr/bin/cabby. Take it out first, from this folder:"
	echo "    sudo make uninstall"
fi
