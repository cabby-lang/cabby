#!/bin/bash
# tools/build-libsmb2.sh — libsmb2 (Ronnie Sahlberg's, LGPL 2.1), built from
# its source and installed, for the shares library (network drives reached
# directly: CabRider's on a Mac). For a computer with no package of it: a
# Mac (Homebrew hasn't one). Arch and Debian have theirs (libsmb2;
# libsmb2-6 or libsmb2-4), and the Android build builds its own.
#   tools/build-libsmb2.sh                    into /usr/local (sudo asked)
#   PREFIX=$HOME/.local tools/build-libsmb2.sh   somewhere of yours
#   SMB2_TAG=v6.0.0                           the version (this one's tested)
# Needs git, cmake and a C compiler (on a Mac: brew install cmake, and
# Apple's command line tools).

set -eu
PREFIX="${PREFIX:-/usr/local}"
SMB2_TAG="${SMB2_TAG:-v6.0.0}"
WORK="${TMPDIR:-/tmp}/cabby-libsmb2.$$"

command -v cmake >/dev/null || { echo "cmake isn't installed (on a Mac: brew install cmake)."; exit 1; }
command -v git >/dev/null || { echo "git isn't installed."; exit 1; }
trap 'rm -rf "$WORK"' EXIT

echo "libsmb2 $SMB2_TAG: getting it"
git -c advice.detachedHead=false clone -q --depth 1 --branch "$SMB2_TAG" https://github.com/sahlberg/libsmb2.git "$WORK/src"

echo "building it"
cpus=$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)
cmake -S "$WORK/src" -B "$WORK/build" -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON \
	-DENABLE_LIBKRB5=OFF -DENABLE_EXAMPLES=OFF -DENABLE_UTILS=OFF \
	-DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_INSTALL_NAME_DIR="$PREFIX/lib" >"$WORK/cmake.log" 2>&1 \
	|| { tail -30 "$WORK/cmake.log"; exit 1; }
cmake --build "$WORK/build" -j"$cpus" >"$WORK/build.log" 2>&1 || { tail -30 "$WORK/build.log"; exit 1; }

echo "installing it into $PREFIX"
if [ -w "$PREFIX" ] || { mkdir -p "$PREFIX/lib" 2>/dev/null && [ -w "$PREFIX/lib" ]; }; then
	cmake --install "$WORK/build" >/dev/null
else
	sudo cmake --install "$WORK/build" >/dev/null
fi

lib=$(ls "$PREFIX"/lib/libsmb2*.dylib "$PREFIX"/lib/libsmb2.so* 2>/dev/null | head -1)
if [ -z "$lib" ]; then
	echo "It built, but no libsmb2 was installed in $PREFIX/lib."
	exit 1
fi
echo "Done: $lib"
case "$PREFIX" in
	/usr/local | /opt/homebrew) ;;
	*) echo "(Not one of the places Cabby looks: run programs with CABBY_LIBSMB2=$lib)" ;;
esac
