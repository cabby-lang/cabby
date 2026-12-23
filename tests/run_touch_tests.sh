#!/usr/bin/env bash
# A finger on a gui window (swipe, tap): taps click, swipes pan and
# fling on a canvas with on_pan, and a pinch reaches on_pinch. Skipped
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
(export CABBY_GUI_SCRIPT="wait 50; tap 120 80; tap 120 250; swipe 200 180 0 -200; pause 1200; pinch 1 200 100 1.25; close"; timeout 60 "${prog[@]}") > "$TMP/out" 2> "$TMP/err"
pass=0; fail=0
check() {
	if grep -qF -- "$1" "$TMP/out"; then
		pass=$((pass+1))
	else
		fail=$((fail+1)); echo "FAIL touch ($MODE): $2"; sed 's/^/  | /' "$TMP/out" | head -8; head -3 "$TMP/err" | sed 's/^/  ! /'
	fi
}
check "tapped at 120 80" "a tap on it: a click, where it was"
check "plain clicked" "a tap on a plain canvas: the mouse's click"
check "panned past the finger in many steps" "a swipe pans it, and it goes on after (a fling)"
check "pinched 1.25" "a pinch reaches on_pinch"
echo "touch ($MODE): $pass passed, $fail failed"
[[ $fail -eq 0 ]]
