#!/bin/sh
# Files dragged out of one gui window into another (drag_out, on_drop), as
# on a desktop: Sway with no screen, a virtual mouse (vptr.c, which keeps a
# zwlr_virtual_pointer_v1 while it reads what to do), two windows side by
# side, the left one's button pressed and dragged past its right edge,
# let go on the other. Skipped without sway, grim's not needed.
#
#   tests/drag/run.sh ./cabby
set -eu
CABBY=${1:-./cabby}
case $CABBY in /*) ;; *) CABBY=$PWD/$CABBY ;; esac
HERE=$(cd "$(dirname "$0")" && pwd)
command -v sway >/dev/null || { echo "drag: skipped (no sway)"; exit 0; }
pkg-config --exists wayland-client || { echo "drag: skipped (no wayland-client to build the mouse with)"; exit 0; }
WORK=$(mktemp -d)
SWAY=
MOUSE=
finish() {
	[ -n "$MOUSE" ] && kill "$MOUSE" 2>/dev/null || true
	[ -n "$SWAY" ] && kill "$SWAY" 2>/dev/null || true
	pkill -f "$WORK/" 2>/dev/null || true
	rm -rf "$WORK"
}
trap finish EXIT
fail() { echo "FAIL: drag: $*"; for F in sway source taker mouse; do echo "--- $F"; tail -20 "$WORK/$F.log" 2>/dev/null || true; done; exit 1; }

cc -O2 "$HERE/vptr.c" -o "$WORK/vptr" $(pkg-config --cflags --libs wayland-client)
"$CABBY" -c "$HERE/source.cby" -o "$WORK/source"
"$CABBY" -c "$HERE/taker.cby" -o "$WORK/taker"
export XDG_RUNTIME_DIR=$WORK/run DRAG_FROM=$WORK/files
mkdir -m 700 "$XDG_RUNTIME_DIR"
mkdir "$DRAG_FROM"
touch "$DRAG_FROM/hello.txt" "$DRAG_FROM/b c.txt"
printf 'output HEADLESS-1 resolution 1000x700\ndefault_border none\nfocus_follows_mouse no\n' >"$WORK/sway.cfg"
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
mkfifo "$WORK/mouse"
"$WORK/vptr" <"$WORK/mouse" >"$WORK/mouse.log" 2>&1 &
MOUSE=$!
exec 3>"$WORK/mouse"
echo "abs 900 650 1000 700" >&3
sleep 0.5
"$WORK/source" >"$WORK/source.log" 2>&1 &
sleep 1.5
"$WORK/taker" >"$WORK/taker.log" 2>&1 &
sleep 1.5
for Step in "abs 250 350 1000 700" down "abs 300 350 1000 700" "abs 450 350 1000 700" "abs 520 350 1000 700" "abs 600 350 1000 700" "abs 700 360 1000 700"; do
	echo "$Step" >&3
	sleep 0.3
done
echo up >&3
n=0
until grep -q "dropped:" "$WORK/taker.log" 2>/dev/null && grep -q "drag over:" "$WORK/source.log" 2>/dev/null; do
	[ "$n" -lt 50 ] || fail "the drop never came"
	sleep 0.1
	n=$((n + 1))
done
exec 3>&-
grep -q "drag began: true" "$WORK/source.log" || fail "the drag began, out past the window's edge"
grep -qF "dropped: $DRAG_FROM/hello.txt | $DRAG_FROM/b c.txt" "$WORK/taker.log" || fail "both files dropped on the other window, a space in a name and all"
grep -q "drag over: copy" "$WORK/source.log" || fail "the drag over, taken as a copy"
echo "drag: 3 passed (a drag out of one window, dropped on another, on Sway)"
