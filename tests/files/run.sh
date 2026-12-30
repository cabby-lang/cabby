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
# the name's box as a text box: clicked, the caret there (its very start);
# dragged across, all of it chosen, and typing takes its place; Home, then
# Shift+End, all chosen; a double click, all before the extension
NY=$((12 + 576 - 60 + 30))
run "click Save; wait 50; mouse 84 $NY; text my-; press-key Return;"
echo "$out" | grep -qx "saved: $H/my-notes.txt" || fail "a click in the name: the caret where it's clicked (its start)"
run "click Save; wait 50; drag 84 $NY 600 $NY; text all; press-key Return;"
echo "$out" | grep -qx "saved: $H/all" || fail "dragged across the name: all of it chosen, typing took its place"
run "click Save; press-key Home; press-key Shift+End; text plan.md; press-key Return;"
echo "$out" | grep -qx "saved: $H/plan.md" || fail "Home, Shift+End: all chosen"
run "click Save; press-key End; wait 50; double 100 $NY; text song; press-key Return;"
echo "$out" | grep -qx "saved: $H/song.txt" || fail "a double click in the name: all before its extension"
echo "ok   saving: over a file asks first, a name typed over the suggested one, the caret, Escape"
echo "ok   the name's box: clicked, dragged across, Shift+End, a double click"

# a network drive the desktop's connected to (GVFS's, in XDG_RUNTIME_DIR):
# among the places, by its share and server; clicked, its files; saved in
R=$WORK/run
SHARE="$R/gvfs/smb-share:server=nas,share=pool"
mkdir -p "$SHARE"
echo x >"$SHARE/lesson.pdf"
# (its place: after Home, Documents and Music, and any network drive
# mounted here already that can be opened; no USB drive's, as USER's a
# made-up one)
mounted=0
for D in $(awk '$3 ~ /^(nfs|nfs4|cifs|smb3|smbfs|fuse.sshfs|sshfs|davfs|fuse.rclone|9p|afs|ceph|glusterfs)$/ { print $2 }' /proc/mounts); do
	D=$(printf '%b' "$D")
	if [ -r "$D" ] && [ -x "$D" ]; then mounted=$((mounted + 1)); fi
done
Y=$((87 + 32 * (3 + mounted)))
run() { out=$(HOME=$H USER=cabby-test-nobody XDG_RUNTIME_DIR=$R CABBY_FILE_DIALOG=sheet CABBY_GUI_SCRIPT="wait 100; $1 wait 50; close" env -u SDL_VIDEO_DRIVER "$WORK/chooser" 2>&1); }
run "click Open; wait 50; mouse 90 $Y; wait 50; press-key Down; press-key Return;"
echo "$out" | grep -qx "opened: $SHARE/lesson.pdf" || fail "a network drive's place (pool on nas), clicked: its file opened"
run "click Save; wait 50; mouse 90 $Y; wait 50; press-key Return;"
echo "$out" | grep -qx "saved: $SHARE/notes.txt" || fail "saved on a network drive, its place clicked"
echo "ok   network drives among the places: opened from, saved to"

# (Linux's alone: Cabpatch runs nowhere else)
if [ "$(uname)" = Linux ]; then
# under Cabpatch: CabRider's chooser (here, one standing in for it, named
# by CABBY_CHOOSER), asked to save with the name suggested, or to open; the
# path it gives back, the answer
cat >"$WORK/fake-chooser" <<'F'
#!/bin/sh
echo "$@" >>"$0.args"
echo /somewhere/picked.txt
F
chmod +x "$WORK/fake-chooser"
run() { out=$(HOME=$H CABBY_CHOOSER="$WORK/fake-chooser" CABBY_GUI_SCRIPT="wait 100; $1 pause 300; wait 50; close" "$WORK/chooser" 2>&1); }
run "click Save;"
echo "$out" | grep -qx "saved: /somewhere/picked.txt" || fail "the chooser's path: saved there"
grep -qx -- "--choose --save --name notes.txt" "$WORK/fake-chooser.args" || fail "the chooser asked to save, with the name suggested"
run "click Open;"
echo "$out" | grep -qx "opened: /somewhere/picked.txt" || fail "the chooser's path: opened"
printf '#!/bin/sh\nexit 1\n' >"$WORK/fake-chooser"
run "click Open;"
echo "$out" | grep -q "opened" && fail "the chooser closed without choosing: nothing opened"
echo "ok   CabRider's chooser, under Cabpatch: saved to, opened from, closed"
fi
