#!/usr/bin/env bash
# Builds Cabby's Arch package from this folder: makes the tarball, fills in
# the version, and runs makepkg. Then: sudo pacman -U cabby-*.pkg.tar.zst
#     packaging/arch/build.sh            (or with -i, to install it too)
# With Android's SDK and NDK installed (android/README.md), it builds
# Cabby's runtime for Android first (make android, here: quick after the
# first time) and the package has it, for cabby -c --android.
# CABBY_ANDROID=0 leaves it out.
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VERSION=$(sed -n 's/.*CABBY_VERSION "\(.*\)".*/\1/p' "$ROOT/version.h")
# (with when its newest commit was made, in UTC, as Debian's is, so a
# package built from newer code is always newer to pacman, even before
# version.h goes up: 1.115.0.202612261430; with no git, when it's built)
WHEN=$(TZ=UTC git -C "$ROOT" log -1 --date=format-local:%Y%m%d%H%M --format=%cd 2> /dev/null || true)
VERSION="$VERSION.${WHEN:-$(date -u +%Y%m%d%H%M)}"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
SDK=${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}}
ANDROID_NOTE=""
if [ "${CABBY_ANDROID:-1}" = 0 ]; then
	ANDROID_NOTE="left out (CABBY_ANDROID=0)"
elif [ -d "$SDK/ndk" ] || [ -n "${ANDROID_NDK_HOME:-}" ]; then
	echo "building Cabby's runtime for Android (make android)"
	make -C "$ROOT" android || ANDROID_NOTE="make android didn't finish: the messages above say why"
else
	ANDROID_NOTE="Android's SDK and NDK aren't installed here (android/README.md, 'What it needs')"
fi
# (only one built just now: an old one isn't packaged)
NO_ANDROID=()
[ -z "$ANDROID_NOTE" ] || NO_ANDROID=(--exclude='*/lib/android')
(cd "$ROOT/.." && tar czf "$WORK/cabby-$VERSION.tar.gz" --exclude='*/build' --exclude='*/bench/build' \
	--exclude='*.o' --exclude='*/lib/libcabby*' --exclude='*/lib/*.link' --exclude='*/lib/gtk.hby' \
	--exclude='*/lib/tgame.hby' --exclude='*/lib/sdlgui.hby' --exclude='__pycache__' \
	--exclude='*/machine-results.txt' --exclude='*/packaging/*/out' "${NO_ANDROID[@]}" \
	--transform "s,^$(basename "$ROOT"),cabby," "$(basename "$ROOT")")
sed "s/@VERSION@/$VERSION/" "$ROOT/packaging/arch/PKGBUILD" > "$WORK/PKGBUILD"
(cd "$WORK" && makepkg -f "$@")
mkdir -p "$ROOT/packaging/arch/out"
cp "$WORK"/cabby-*.pkg.tar.* "$ROOT/packaging/arch/out/"
echo "built: $(ls "$ROOT"/packaging/arch/out/cabby-"$VERSION"-*.pkg.tar.*)"
if [ -n "$ANDROID_NOTE" ]; then
	echo
	echo "note: apps for Android (cabby -c --android) aren't in this package: $ANDROID_NOTE."
fi
