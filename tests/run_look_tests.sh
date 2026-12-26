#!/usr/bin/env bash
# The look library (use look): the look's sizes and icons, and a card, a
# button, an icon and a switch drawn in its colors (a look file of the
# test's own, CABBY_LOOK). (gui.look's own tests are tests/look/run.sh.)
# Skipped without the gui library.
#
# Usage: run_look_tests.sh ./cabby [run|compile]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
MODE=${2:-run}
needs "$CLI"
LIBDIR=${CABBY_LIB:-$(dirname "$CLI")/lib}
if [[ ! -f "$LIBDIR/libcabbygui.so" && ! -f "$LIBDIR/libcabbygui.dylib" ]]; then
	echo "look ($MODE): skipped (no gui library)"
	exit 0
fi
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
prog=("$CLI" "$ROOT/tests/look/library.cby")
if [[ "$MODE" == compile ]]; then
	if ! "$CLI" -c "$ROOT/tests/look/library.cby" -o "$TMP/look" > "$TMP/err" 2>&1; then
		echo "FAIL look (compile)"; head -10 "$TMP/err" | sed 's/^/  | /'
		echo "look ($MODE): 0 passed, 1 failed"
		exit 1
	fi
	prog=("$TMP/look")
fi
(export CABBY_LOOK="$ROOT/tests/look/library.look" CABBY_GUI_SCRIPT="wait 50; pixel 100 60; pixel 10 60; pixel 25 145; pixel 238 160; pixel 143 155; pixel 155 155; pixel 185 155; pixel 260 113; close"; timeout 60 "${prog[@]}") > "$TMP/out" 2> "$TMP/err"
pass=0; fail=0
check() {
	if grep -qF -- "$1" "$TMP/out"; then
		pass=$((pass+1))
	else
		fail=$((fail+1)); echo "FAIL look ($MODE): $2"; sed 's/^/  | /' "$TMP/out" | head -8; head -3 "$TMP/err" | sed 's/^/  ! /'
	fi
}
check "sizes: 12.0 8.0 8 true" "the look's sizes: its cards' corners, a control's, the gap, cards apart"
check "icons: true M5 12.5l4.5 4.5L19 7.5 0" "its icons, by name (none: nothing)"
check "pixel 100 60: #1e1e2e" "a card: its inside, the look's card color"
check "pixel 10 60: #313244" "its edge, the look's border"
check "pixel 25 145: #89b4fa" "a button, in the accent"
check "pixel 238 160: #89b4fa" "a switch that's on, in the accent"
check "pixel 185 155: #89b4fa" "a filled path of one part"
check "pixel 143 155: #89b4fa" "a filled path of two parts: filled"
if grep -qF "pixel 155 155: #89b4fa" "$TMP/out"; then
	fail=$((fail+1)); echo "FAIL look ($MODE): a filled path's inner part, the other way round: a hole, not filled"
else
	pass=$((pass+1))
fi
check "pixel 260 113: #fab387" "the sign that Caps Lock is on, in the look's needs-you color"
# a password's text box: the sign at its end with Caps Lock on, not off
pprog=("$CLI" "$ROOT/tests/look/password.cby")
if [[ "$MODE" == compile ]]; then
	"$CLI" -c "$ROOT/tests/look/password.cby" -o "$TMP/password" > "$TMP/err" 2>&1 && pprog=("$TMP/password")
fi
(export CABBY_LOOK="$ROOT/tests/look/library.look" CABBY_GUI_SCRIPT="wait 50; caps on; pixel 269 28; caps off; pixel 269 28; close"; timeout 60 "${pprog[@]}") > "$TMP/out" 2> "$TMP/err"
if [[ "$(grep -c "pixel 269 28: #fab387" "$TMP/out")" == 1 ]] && grep -q "caps lock: false" "$TMP/out"; then
	pass=$((pass+1))
else
	fail=$((fail+1)); echo "FAIL look ($MODE): a password's box: Caps Lock's sign while it's on, not when off"; sed 's/^/  | /' "$TMP/out" | head -5; head -3 "$TMP/err" | sed 's/^/  ! /'
fi
echo "look ($MODE): $pass passed, $fail failed"
[[ $fail -eq 0 ]]
