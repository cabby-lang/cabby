#!/usr/bin/env bash
# A finger on a gui window (swipe, tap): taps click, swipes pan and
# fling on a canvas with on_pan, a pinch reaches on_pinch, and a finger
# held still reaches on_hold (not a tap); a long text area scrolled by
# a finger. Skipped
# without the gui library.
#
# Usage: run_touch_tests.sh ./cabby [run|compile]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
MODE=${2:-run}
needs "$CLI"
LIBDIR=${CABBY_LIB:-$(dirname "$CLI")/lib}
if [[ ! -f "$LIBDIR/libcabbygui.so" && ! -f "$LIBDIR/libcabbygui.dylib" ]]; then
	echo "touch ($MODE): skipped (no gui library)"
	exit 0
fi
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
prog=("$CLI" "$ROOT/tests/touch/touch.cby")
if [[ "$MODE" == compile ]]; then
	if ! "$CLI" -c "$ROOT/tests/touch/touch.cby" -o "$TMP/touch" > "$TMP/err" 2>&1; then
		echo "FAIL touch (compile)"; head -10 "$TMP/err" | sed 's/^/  | /'
		echo "touch ($MODE): 0 passed, 1 failed"
		exit 1
	fi
	prog=("$TMP/touch")
fi
(export CABBY_GUI_SCRIPT="wait 50; tap 120 80; longtap 60 40; hold 1 30 20; tap 120 250; swipe 200 180 0 -200; pause 1200; pinch 1 200 100 1.25; close"; timeout 60 "${prog[@]}") > "$TMP/out" 2> "$TMP/err"
pass=0; fail=0
check() {
	if grep -qF -- "$1" "$TMP/out"; then
		pass=$((pass+1))
	else
		fail=$((fail+1)); echo "FAIL touch ($MODE): $2"; sed 's/^/  | /' "$TMP/out" | head -8; head -3 "$TMP/err" | sed 's/^/  ! /'
	fi
}
check "tapped at 120 80" "a tap on it: a click, where it was"
check "held at 60 40" "a finger held still: a long press, where it was"
check "held at 30 20" "the script's hold: a long press"
if grep -q "tapped at 60 40" "$TMP/out"; then fail=$((fail+1)); echo "FAIL touch ($MODE): a long press was a tap too"; else pass=$((pass+1)); fi
check "plain clicked" "a tap on a plain canvas: the mouse's click"
check "panned past the finger in many steps" "a swipe pans it, and it goes on after (a fling)"
check "pinched 1.25" "a pinch reaches on_pinch"
# a finger drawn up a long text area scrolls it (not the caret moved); a tap's still the caret's
scroll=("$CLI" "$ROOT/tests/touch/scroll.cby")
if [[ "$MODE" == compile ]]; then
	"$CLI" -c "$ROOT/tests/touch/scroll.cby" -o "$TMP/scroll" > "$TMP/err" 2>&1 && scroll=("$TMP/scroll")
fi
(export CABBY_GUI_SCRIPT="wait 50; tap 100 40; click Where; swipe 100 120 0 -100; pause 600; tap 100 40; click Where; close"; timeout 60 "${scroll[@]}") > "$TMP/out" 2> "$TMP/err"
check "caret on line 1" "a tap on a text area: the caret there"
# (the second tap's line: well past the first's, however far a fling goes here)
if [[ $(grep "^caret on line" "$TMP/out" | tail -1 | awk '{ print $4 }') -ge 4 ]]; then pass=$((pass+1)); else
	fail=$((fail+1)); echo "FAIL touch ($MODE): a finger drawn up a long text area scrolls it"; sed 's/^/  | /' "$TMP/out"; fi
# on a phone, a second window's shown over the first, and Back hides it
stack=("$CLI" "$ROOT/tests/phone/stack.cby")
if [[ "$MODE" == compile ]]; then
	"$CLI" -c "$ROOT/tests/phone/stack.cby" -o "$TMP/stack" > "$TMP/err" 2>&1 && stack=("$TMP/stack")
fi
(export CABBY_GUI_PHONE=412x860 CABBY_GUI_SCRIPT="wait 50; click Open; wait 50; shot $TMP/over.png; type 1 Tom; press-key Escape; wait 50; shot $TMP/back.png; click Say; click Open; wait 50; type 1 Ann; click Done; wait 50; click Say; close"; timeout 60 "${stack[@]}") > "$TMP/out" 2> "$TMP/err"
check "one window: yes" "a pretend phone: one window"
check "first's button: the second hidden" "Back hides the window shown over the first"
check "done: Ann" "the window shown over: its own buttons, its entry typed in"
if [[ -s "$TMP/over.png" && -s "$TMP/back.png" ]] && ! cmp -s "$TMP/over.png" "$TMP/back.png"; then pass=$((pass+1)); else
	fail=$((fail+1)); echo "FAIL touch ($MODE): the first window drawn again after Back"; fi
echo "touch ($MODE): $pass passed, $fail failed"
[[ $fail -eq 0 ]]
