#!/bin/sh
# Keys typed for a person (gui.type_key), as an on-screen keyboard types
# them: Sway with no screen, a window that says what it's given, and a
# panel along the bottom that never takes the keyboard, typing into it.
# Skipped without sway.
#
#   tests/keys/run.sh ./cabby
set -eu
CABBY=${1:-./cabby}
case $CABBY in /*) ;; *) CABBY=$PWD/$CABBY ;; esac
HERE=$(cd "$(dirname "$0")" && pwd)
# (first, with no screen: Shift's characters, as the layout makes them,
# given to a window's on_key. SDL's keys come unshifted: Shift+; came as
# ";", so "smb://" typed into CabRider's drives card was "smb;//")
SHIFTED=$(mktemp -d)
"$CABBY" -c "$HERE/shifted.cby" -o "$SHIFTED/shifted"
SDL_VIDEO_DRIVER=offscreen CABBY_GUI_SCRIPT="wait 50; press-key Shift+Semicolon; press-key Shift+2; key A; press-key Shift+Tab; key a; close" \
	timeout 20 "$SHIFTED/shifted" >"$SHIFTED/out" 2>&1 || true
for K in ":" "@" "A" "shift+tab" "a"; do
	grep -qxF "key: $K" "$SHIFTED/out" || { echo "FAIL: keys: Shift's character: no '$K'"; cat "$SHIFTED/out"; rm -rf "$SHIFTED"; exit 1; }
done
rm -rf "$SHIFTED"
echo "keys: Shift's characters given to a window (: @ A), Shift+Tab by name"

command -v sway >/dev/null || { echo "keys: the rest skipped (no sway)"; exit 0; }
WORK=$(mktemp -d)
SWAY=
finish() {
	[ -n "$SWAY" ] && kill "$SWAY" 2>/dev/null || true
	pkill -f "$WORK/" 2>/dev/null || true
	rm -rf "$WORK"
}
trap finish EXIT
fail() { echo "FAIL: keys: $*"; for F in taker typer; do echo "--- $F"; cat "$WORK/$F.log" 2>/dev/null; done; tail -20 "$WORK/sway.log"; exit 1; }

"$CABBY" -c "$HERE/taker.cby" -o "$WORK/taker"
"$CABBY" -c "$HERE/typer.cby" -o "$WORK/typer"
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
"$WORK/taker" >"$WORK/taker.log" 2>&1 &
TAKER=$!
sleep 1
timeout 20 "$WORK/typer" >"$WORK/typer.log" 2>&1 || fail "the typer didn't finish"
wait "$TAKER" || true
grep -q "typed escape true" "$WORK/typer.log" || fail "each key typed"
grep -q "unknown: false" "$WORK/typer.log" || fail "a key it doesn't know: not typed"
grep -qx "typed: hi! A" "$WORK/taker.log" || fail "what's typed, Shift's characters and all, in the window with the keyboard"
grep -qx "key: ctrl+a" "$WORK/taker.log" || fail "Ctrl held for a key"
grep -qx "key: f2" "$WORK/taker.log" && grep -qx "key: left" "$WORK/taker.log" || fail "keys with names: F2, Left"
echo "keys: 5 passed (keys typed into another window, as an on-screen keyboard types them, on Sway)"
