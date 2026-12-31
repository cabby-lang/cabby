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
# (on a Mac, for the processor the cabby that loads it is built for: a
# terminal, or a cmake, run under Rosetta builds an Intel one otherwise,
# which an Apple processor's cabby can't load)
ARCH=()
if [ "$(uname -s)" = Darwin ]; then
	want=""
	if command -v cabby >/dev/null && command -v lipo >/dev/null; then
		want=$(lipo -archs "$(command -v cabby)" 2>/dev/null | awk '{ print $1 }')
	fi
	if [ -z "$want" ]; then
		[ "$(sysctl -n hw.optional.arm64 2>/dev/null)" = 1 ] && want=arm64 || want=x86_64
	fi
	ARCH=(-DCMAKE_OSX_ARCHITECTURES="$want")
	echo "(for $want)"
	if [ "$(sysctl -n sysctl.proc_translated 2>/dev/null)" = 1 ]; then
		echo "(this terminal runs under Rosetta, as an Intel Mac's would: built for $want all the same)"
	fi
fi
# (no Kerberos: HAVE_LIBKRB5 and the GSSAPI header said off up front, as
# libsmb2 looks only for krb5/krb5.h, which a Mac has, and then calls its
# Kerberos code, which ENABLE_LIBKRB5=OFF left out: the link failed)
cmake -S "$WORK/src" -B "$WORK/build" -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON \
	-DENABLE_LIBKRB5=OFF -DHAVE_LIBKRB5=0 -DHAVE_GSSAPI_GSSAPI_H=0 -DENABLE_EXAMPLES=OFF -DENABLE_UTILS=OFF \
	-DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_INSTALL_NAME_DIR="$PREFIX/lib" ${ARCH[@]+"${ARCH[@]}"} >"$WORK/cmake.log" 2>&1 \
	|| { tail -30 "$WORK/cmake.log"; exit 1; }
cmake --build "$WORK/build" -j"$cpus" >"$WORK/build.log" 2>&1 || { tail -30 "$WORK/build.log"; exit 1; }

echo "installing it into $PREFIX"
# (as you if it can be: else with sudo. A folder of yours can still hold
# root's, as an Intel Homebrew's /usr/local does after an install with
# sudo, so tried as you, then with sudo)
if ! cmake --install "$WORK/build" >"$WORK/install.log" 2>&1; then
	echo "(some of $PREFIX isn't yours: installing it with sudo)"
	sudo cmake --install "$WORK/build" >"$WORK/install.log" 2>&1 || { tail -10 "$WORK/install.log"; exit 1; }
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
