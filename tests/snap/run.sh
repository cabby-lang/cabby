#!/bin/sh
# What's on a screen read back (gui.snapshot), as on a desktop: Sway with
# no screen, 800 by 600, a window filling it. Skipped without sway.
#
#   tests/snap/run.sh ./cabby
set -eu
CABBY=${1:-./cabby}
case $CABBY in /*) ;; *) CABBY=$PWD/$CABBY ;; esac
HERE=$(cd "$(dirname "$0")" && pwd)
command -v sway >/dev/null || { echo "snap: skipped (no sway)"; exit 0; }
WORK=$(mktemp -d)
SWAY=
finish() {
	[ -n "$SWAY" ] && kill "$SWAY" 2>/dev/null || true
	rm -rf "$WORK"
}
trap finish EXIT
fail() { echo "FAIL: snap: $*"; cat "$WORK/out" 2>/dev/null; tail -20 "$WORK/sway.log"; exit 1; }

"$CABBY" -c "$HERE/shot.cby" -o "$WORK/shot"
export XDG_RUNTIME_DIR=$WORK/run
mkdir -m 700 "$XDG_RUNTIME_DIR"
printf 'output HEADLESS-1 resolution 800x600\ndefault_border none\n' >"$WORK/sway.cfg"
unset WAYLAND_DISPLAY DISPLAY SWAYSOCK
WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 sway -c "$WORK/sway.cfg" >"$WORK/sway.log" 2>&1 &
SWAY=$!
n=0
until ls "$XDG_RUNTIME_DIR" | grep -q '^wayland-[0-9]*$'; do
	[ "$n" -lt 50 ] || fail "sway didn't start"
	sleep 0.1
	n=$((n + 1))
done
export WAYLAND_DISPLAY=$(ls "$XDG_RUNTIME_DIR" | grep '^wayland-[0-9]*$' | head -1)
export LIBGL_ALWAYS_SOFTWARE=1 SDL_VIDEO_DRIVER=wayland
timeout 30 "$WORK/shot" >"$WORK/out" 2>&1 || fail "it didn't finish"
grep -qx "small: 200 150" "$WORK/out" || fail "the screen read 200 wide, its shape kept"
grep -qx "corner: 0 64 255" "$WORK/out" || fail "the blue square, its colors the right way round"
grep -qx "beyond: 255 128 0" "$WORK/out" || fail "the orange beyond it"
grep -qx "whole: 800 600" "$WORK/out" || fail "a screen by name, at its own size"
grep -qx "none: true" "$WORK/out" || fail "a screen there isn't: empty"
echo "snap: 5 passed (a screen read back, on Sway)"
