#!/bin/sh
# Printing a file (ask_print): gui's own dialog, drawn over the window,
# with pretend printers (lpstat and lp here, as CUPS's): the default one
# chosen; copies, some pages and both sides, sent to lp, and the job's
# name told; Escape, nothing; no printer, said, and Print does nothing.
#
#   tests/print/run.sh ./cabby
set -eu
CABBY=${1:-./cabby}
case $CABBY in /*) ;; *) CABBY=$PWD/$CABBY ;; esac
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
fail() { echo "FAIL: print: $*"; echo "$out"; exit 1; }
mkdir -p "$WORK/bin"
cat >"$WORK/bin/lpstat" <<'LPSTAT'
#!/bin/sh
[ -n "${NO_PRINTERS:-}" ] && exit 0
case "$1" in -e) echo Office; echo Kitchen_Laser ;; -d) echo "system default destination: Kitchen_Laser" ;; esac
LPSTAT
cat >"$WORK/bin/lp" <<'LP'
#!/bin/sh
echo "$@" >>"$LP_LOG"
echo "request id is Kitchen_Laser-7 (1 file(s))"
LP
chmod +x "$WORK/bin/lpstat" "$WORK/bin/lp"
export LP_LOG=$WORK/lp.log PATH=$WORK/bin:$PATH
"$CABBY" -c "$HERE/printer.cby" -o "$WORK/printer"
run() { out=$(CABBY_GUI_SCRIPT="wait 200; $1 wait 50; close" env -u SDL_VIDEO_DRIVER "$WORK/printer" 2>&1); }

# (in an 800 by 560 window: + copies at 686 160, both sides at 684 250,
# some pages at 640 204, Print at 656 465)
run "mouse 686 160; mouse 684 250; mouse 640 204; text 1-2; mouse 656 465;"
echo "$out" | grep -qx "job: Kitchen_Laser-7" || fail "printed: the job's name told"
grep -qx -- "-d Kitchen_Laser -n 2 -t My Song.pdf -o sides=two-sided-long-edge -o page-ranges=1-2 -- /tmp/My Song.pdf" "$LP_LOG" || fail "lp told: $(cat "$LP_LOG")"
echo "ok   the default printer, two copies, pages 1-2, both sides: sent to lp, the job told"

rm -f "$LP_LOG"
run "press-key Down; press-key Up; press-key Return;"
grep -q -- "^-d Office -n 1 " "$LP_LOG" || fail "Up: the printer before, Enter prints: $(cat "$LP_LOG" 2>/dev/null)"
run "press-key Escape;"
echo "$out" | grep -q "job:" && fail "Escape: nothing printed"
echo "ok   the keys: another printer, Enter, and Escape"

rm -f "$LP_LOG"
out=$(NO_PRINTERS=1 CABBY_GUI_SCRIPT="wait 200; mouse 656 465; wait 50; close" env -u SDL_VIDEO_DRIVER "$WORK/printer" 2>&1)
[ ! -f "$LP_LOG" ] && ! echo "$out" | grep -q "job:" || fail "no printer: nothing sent"
echo "ok   no printer: Print does nothing"
