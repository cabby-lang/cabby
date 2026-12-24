#!/bin/sh
# Choosing a file (ask_open_file, ask_save_file): gui's own dialog, drawn
# over the window, chosen with the keys (a script, with no screen):
# what's typed finds a file; a path typed; Backspace, up a folder; hidden
# files with Ctrl+H; saving over a file asks first; Escape, nothing.
#
#   tests/files/run.sh ./cabby
set -eu
CABBY=${1:-./cabby}
case $CABBY in /*) ;; *) CABBY=$PWD/$CABBY ;; esac
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
fail() { echo "FAIL: files: $*"; echo "$out"; exit 1; }
H=$WORK/home
mkdir -p "$H/Documents/Lessons" "$H/Music" "$H/.secret"
echo hi >"$H/Documents/song.txt"
echo a >"$H/Documents/scales.pdf"
echo b >"$H/notes.txt"
"$CABBY" -c "$HERE/chooser.cby" -o "$WORK/chooser"
run() { out=$(HOME=$H CABBY_FILE_DIALOG=sheet CABBY_GUI_SCRIPT="wait 100; $1 wait 50; close" env -u SDL_VIDEO_DRIVER "$WORK/chooser" 2>&1); }

run "click Open; text Doc; press-key Return; text song; press-key Return;"
echo "$out" | grep -qx "opened: $H/Documents/song.txt" || fail "typed, found, Enter: into the folder, then the file"
run "click Open; text ~/notes.txt; press-key Return;"
echo "$out" | grep -qx "opened: $H/notes.txt" || fail "a path typed"
run "click Open; text Doc; press-key Return; press-key Backspace; press-key Down; press-key Down; press-key Return;"
echo "$out" | grep -qx "opened: $H/notes.txt" || fail "Backspace: up a folder, the one come out of picked (Documents, then Music, then notes.txt)"
run "click Open; press-key Ctrl+H; press-key Down; press-key Return; press-key Escape;"
echo "$out" | grep -q "opened" && fail "Ctrl+H, then into .secret (empty), then Escape: nothing chosen"
run "click Open; press-key Escape;"
[ -z "$(echo "$out" | grep opened)" ] || fail "Escape: nothing chosen"
echo "ok   opening: typed and found, a path, Backspace, hidden files, Escape"

run "click Save; press-key Return;"
echo "$out" | grep -q "saved" && fail "saving over notes.txt: asked first, not saved at once"
run "click Save; press-key Return; press-key Return;"
echo "$out" | grep -qx "saved: $H/notes.txt" || fail "saving over it: Enter again's yes"
run "click Save; text plans; press-key Return;"
echo "$out" | grep -qx "saved: $H/plans.txt" || fail "the name suggested: what's typed takes the place of all but its extension"
run "click Save; press-key Right; press-key Right; press-key Right; press-key Right; press-key Right; press-key Backspace; press-key Backspace; press-key Backspace; text md; press-key Return;"
echo "$out" | grep -qx "saved: $H/notes.md" || fail "the name typed: the caret moved to its end, its extension changed"
run "click Save; text x; press-key Ctrl+A; press-key Escape;"
echo "$out" | grep -q saved && fail "Escape: nothing saved"
echo "ok   saving: over a file asks first, a name typed over the suggested one, the caret, Escape"
