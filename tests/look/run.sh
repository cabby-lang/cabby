#!/bin/sh
# The look (gui.look): gui's own, a look file's over it, a program's over
# that; "@accent" as a color; the file changed while the program runs, read
# again. With no screen (a script).
#
#   tests/look/run.sh ./cabby
set -eu
CABBY=${1:-./cabby}
case $CABBY in /*) ;; *) CABBY=$PWD/$CABBY ;; esac
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
fail() { echo "FAIL: look: $*"; echo "$out"; exit 1; }
cp "$HERE/look.file" "$WORK/look"
out=$(CABBY_LOOK=$WORK/look CABBY_GUI_SCRIPT="wait 600; pause 2500; wait 3000; close" env -u SDL_VIDEO_DRIVER "$CABBY" "$HERE/look.cby" 2>&1)
echo "$out" | grep -qx "accent: #89b4fa card: #1e1e2e on accent: #11111b" || fail "the file's colors"
echo "$out" | grep -qx "cards: true card radius: 12.0 gap: 10.0 see-through: 0.92" || fail "the file's numbers, and yes"
echo "$out" | grep -qx "own text color, not in the file: #2e3336" || fail "what the file doesn't say: gui's own (light, in a script)"
echo "$out" | grep -qx "a bad value, left as it was: 6" || fail "a value that isn't one: left as it was"
echo "$out" | grep -qx "set: true not a name: false not a color: false" || fail "the program's own"
echo "$out" | grep -qx "card now: #123456" || fail "the program's own, kept"
echo "$out" | grep -qx "@accent drawn: 137 180 250" || fail "@accent, a color wherever colors are taken"
echo "$out" | grep -qx "@warm/50, the light look's own: 200 162 39" || fail "@warm/50"
echo "$out" | grep -qx "after the file changed: #ff0000 false #123456" || fail "the file changed while it ran: read again (the program's own kept)"
echo "look: 9 passed (gui's own, a file's, a program's, @names, and the file changed)"
